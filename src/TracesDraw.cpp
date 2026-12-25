/**
 * @file TracesDraw.cpp
 * @brief Building the meshes of the washes and stickers, and drawing the souvenirs' shelf.
 * @author Rene Weller
 */
#include "TracesDraw.h"

#include "CarBody.h"
#include "Data.h"
#include "MathUtil.h"
#include "MeshBuilder.h"
#include "Riders.h"
#include "UiCommon.h"
#include "VectorFont.h"
#include "Where.h"

#include <algorithm>
#include <cmath>

namespace sunstreak
{

using namespace ui;

namespace
{

/**
 * @brief A data shape by its name.
 * @param[in] name  what it is called
 * @return it, or nullptr
 */
const DataShape *shapeNamed( const std::string &name )
{
    for ( const DataShape &d : dataShapes() )
        if ( d.m_name == name ) return &d;
    return nullptr;
}

/** @brief One triangle of a souvenir as it stands on the shelf. */
struct ShelfTri
{
    Vector2 m_p[3];    ///< in a box of width -0.5..0.5 and height 0..1, y up
    Color   m_color;   ///< shaded
    float   m_near;    ///< the larger, the nearer
};

/**
 * @brief A shape seen a little from the side and above, shaded, fitted to its box, the far triangles first.
 * @param[in] name  the shape
 * @return the triangles (none if there is no such shape)
 */
const std::vector<ShelfTri> &shelfModel( const std::string &name )
{
    static std::map<std::string, std::vector<ShelfTri>> cache;
    static int                                          generation = -1;
    if ( generation != dataGeneration() ) cache.clear(), generation = dataGeneration();
    const auto it = cache.find( name );
    if ( it != cache.end() ) return it->second;
    std::vector<ShelfTri> &out = cache[name];
    const DataShape       *shape = shapeNamed( name );
    if ( !shape ) return out;
    MeshBuilder m;
    buildDataShape( m, *shape );
    const float cy = std::cos( 0.45f ), sy = std::sin( 0.45f ), cp = std::cos( 0.3f ), sp = std::sin( 0.3f );
    // Seen from +x, the right is -z.
    const auto turn = [&]( const float *p )
    {
        const float x = p[0] * cy - p[2] * sy, z = p[0] * sy + p[2] * cy;
        return Vector3{ -z, p[1] * cp - x * sp, x * cp + p[1] * sp };
    };
    const Vector3 light = Vector3Normalize( { -0.45f, 0.65f, 0.6f } );
    Vector2       lo{ 1.0e9f, 1.0e9f }, hi{ -1.0e9f, -1.0e9f };
    for ( size_t t = 0; t < m.triangleCount(); ++t )
    {
        const Vector3 a = turn( &m.positions()[t * 9] ), b = turn( &m.positions()[t * 9 + 3] ),
                      c = turn( &m.positions()[t * 9 + 6] );
        for ( const Vector3 &v : { a, b, c } )
        {
            lo = { std::min( lo.x, v.x ), std::min( lo.y, v.y ) };
            hi = { std::max( hi.x, v.x ), std::max( hi.y, v.y ) };
        }
        const Vector3 n = Vector3Normalize( Vector3CrossProduct( Vector3Subtract( b, a ), Vector3Subtract( c, a ) ) );
        if ( n.z <= 0.0f ) continue;   // turned away
        const unsigned char *col = &m.colors()[t * 12];
        const float          k = 0.55f + 0.55f * std::max( 0.0f, Vector3DotProduct( n, light ) );
        const auto           lit = [k]( unsigned char v )
        { return static_cast<unsigned char>( std::min( 255.0f, static_cast<float>( v ) * k ) ); };
        out.push_back( { { { a.x, a.y }, { b.x, b.y }, { c.x, c.y } },
                         { lit( col[0] ), lit( col[1] ), lit( col[2] ), 255 },
                         ( a.z + b.z + c.z ) / 3.0f } );
    }
    const float size = std::max( { hi.x - lo.x, hi.y - lo.y, 0.01f } );
    for ( ShelfTri &t : out )
        for ( Vector2 &p : t.m_p ) p = { ( p.x - 0.5f * ( lo.x + hi.x ) ) / size, ( p.y - lo.y ) / size };
    std::stable_sort( out.begin(), out.end(), []( const ShelfTri &a, const ShelfTri &b ) { return a.m_near < b.m_near; } );
    return out;
}

}   // namespace

void TraceGear::release()
{
    for ( auto &[name, mesh] : m_shapes )
        if ( mesh.vaoId ) UnloadMesh( mesh );
    m_shapes.clear();
    m_stationOf.clear();
    if ( m_stickerMesh.vaoId ) UnloadMesh( m_stickerMesh );
    m_stickerMesh = Mesh{};
    m_stickerKey.clear();
}

const Mesh *TraceGear::stickers( const Livery &livery, const std::vector<std::string> &countries )
{
    if ( countries.empty() ) return nullptr;
    const bool  bike = carSpec( livery.m_car ).m_bike;
    std::string key = std::to_string( livery.m_car ) + "|" + std::to_string( countries.size() ) + "|" +
                      countries.back() + "|" + std::to_string( dataGeneration() );
    if ( key != m_stickerKey )
    {
        if ( m_stickerMesh.vaoId ) UnloadMesh( m_stickerMesh );
        m_stickerMesh = Mesh{};
        m_stickerKey = key;
        MeshBuilder body, out;
        if ( bike )
            buildRide( body,
                       playerRide( carSpec( livery.m_car ).m_two, paintColor( livery.m_paint ), Color{ 40, 42, 48, 255 } ),
                       CarDetailE::PLAYER, false );
        else
        {
            Dress dress;
            buildCar( body, playerShape( std::clamp( livery.m_car, 0, CarCount - 1 ) ), paintColor( livery.m_paint ),
                      CarDetailE::PLAYER, dress, false );
        }
        const std::vector<StickerSpot> spots = stickerSpots( body, bike, StickerMost );
        // The newest nearest the plate.
        for ( size_t i = 0; i < spots.size() && i < countries.size(); ++i )
            if ( const char *letters = stickerOf( countries[countries.size() - 1 - i].c_str() ) )
                buildSticker( out, spots[i], letters );
        if ( out.triangleCount() ) m_stickerMesh = out.upload();
    }
    return m_stickerMesh.vaoId ? &m_stickerMesh : nullptr;
}

const Mesh *TraceGear::shape( const std::string &name )
{
    const auto it = m_shapes.find( name );
    if ( it != m_shapes.end() ) return it->second.vaoId ? &it->second : nullptr;
    Mesh &mesh = m_shapes[name];
    mesh = Mesh{};
    if ( const DataShape *d = shapeNamed( name ) )
    {
        MeshBuilder m;
        buildDataShape( m, *d );
        if ( m.triangleCount() ) mesh = m.upload();
    }
    return mesh.vaoId ? &mesh : nullptr;
}

const Mesh *TraceGear::stand( WashE kind )
{
    static const char *const names[] = { "WASH_BUCKETS", "WASH_ROLLERS", "WASH_LANCE" };
    return shape( names[static_cast<size_t>( kind ) % static_cast<size_t>( WashE::COUNT )] );
}

const Mesh *TraceGear::station( BiomeE place )
{
    auto it = m_stationOf.find( static_cast<int>( place ) );
    if ( it == m_stationOf.end() )
    {
        std::string   found;
        int           best = 2;   // its country's at least
        const PlaceIs is = placeIs( place );
        for ( const DataShape &d : dataShapes() )
        {
            if ( !d.m_name.starts_with( "PS_" ) ) continue;
            for ( const std::string &home : d.m_homes )
            {
                Where where;
                parseWhere( splitLine( home, '|' ).front(), where );
                const int rank = whereRank( where, is );
                if ( rank > best ) best = rank, found = d.m_name;
            }
        }
        it = m_stationOf.emplace( static_cast<int>( place ), found ).first;
    }
    return it->second.empty() ? nullptr : shape( it->second );
}

void drawShelf( float x, float y, float w, float h, float u, const std::vector<std::string> &owned, int &sheet )
{
    constexpr int Columns = 6, Rows = 4, Each = Columns * Rows;
    // Those there first, in the order received, then the empty places in the alphabet.
    std::vector<std::pair<std::string, bool>> items;
    const std::vector<std::string>           &all = shelfCountries();
    for ( const std::string &c : owned )
        if ( std::find( all.begin(), all.end(), c ) != all.end() ) items.emplace_back( c, true );
    const size_t have = items.size();
    for ( const std::string &c : all )
        if ( std::find( owned.begin(), owned.end(), c ) == owned.end() ) items.emplace_back( c, false );
    const int sheets = std::max( 1, ( static_cast<int>( items.size() ) + Each - 1 ) / Each );
    sheet = std::clamp( sheet, 0, sheets - 1 );
    const float cw = w / Columns, rh = h / Rows;
    for ( int row = 0; row < Rows; ++row )
    {
        // The wall behind and the board they stand on.
        const float top = y + rh * static_cast<float>( row ), board = top + rh - 22.0f * u;
        DrawRectangle( static_cast<int>( x ), static_cast<int>( top + 4.0f * u ), static_cast<int>( w ),
                       static_cast<int>( board - top - 4.0f * u ), Color{ 196, 178, 150, 70 } );
        DrawRectangle( static_cast<int>( x ), static_cast<int>( board ), static_cast<int>( w ), static_cast<int>( 6.0f * u ),
                       Color{ 140, 96, 52, 255 } );
        DrawRectangle( static_cast<int>( x ), static_cast<int>( board + 6.0f * u ), static_cast<int>( w ),
                       static_cast<int>( 2.0f * u ), Color{ 80, 52, 28, 255 } );
    }
    for ( int i = 0; i < Each; ++i )
    {
        const size_t at = static_cast<size_t>( sheet * Each + i );
        if ( at >= items.size() ) break;
        const auto &[country, there] = items[at];
        const float mid = x + cw * ( static_cast<float>( i % Columns ) + 0.5f ),
                    foot = y + rh * static_cast<float>( i / Columns ) + rh - 22.0f * u;
        const float size = std::min( cw * 0.82f, rh - 34.0f * u );
        for ( const ShelfTri &t : shelfModel( souvenirShape( country ) ) )
        {
            Vector2 a{ mid + t.m_p[0].x * size, foot - t.m_p[0].y * size };
            Vector2 b{ mid + t.m_p[1].x * size, foot - t.m_p[1].y * size };
            Vector2 c{ mid + t.m_p[2].x * size, foot - t.m_p[2].y * size };
            // (raylib wants them anticlockwise on the screen.)
            if ( ( b.x - a.x ) * ( c.y - a.y ) - ( b.y - a.y ) * ( c.x - a.x ) > 0.0f ) std::swap( b, c );
            DrawTriangle( a, b, c, there ? t.m_color : Color{ 24, 20, 18, 190 } );
        }
        const float room = cw - 8.0f * u, wide = textWidth( country, 10.0f * u );
        drawText( country, mid, foot + 10.0f * u, 10.0f * u * std::min( 1.0f, room / std::max( 1.0f, wide ) ),
                  there ? Gold : Dim, AlignE::CENTER );
    }
    drawText( format( "SHEET %d / %d     %d OF %d", sheet + 1, sheets, static_cast<int>( have ),
                      static_cast<int>( all.size() ) ),
              x + w, y + h + 8.0f * u, 11.0f * u, Dim, AlignE::RIGHT );
}

}   // namespace sunstreak
