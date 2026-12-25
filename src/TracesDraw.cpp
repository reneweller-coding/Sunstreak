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

#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <vector>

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

constexpr int    ShelfPixels = 256;       ///< a souvenir's picture is so wide and high
constexpr int    ShelfFine = 2;           ///< and worked out so many times finer, for smooth edges
constexpr size_t ShelfPictures = 60;      ///< so many are kept (a sheet shows 24)

/**
 * @brief The souvenirs' pictures made so far.
 * @return them by shape
 */
std::map<std::string, Texture2D> &shelfPictures()
{
    static std::map<std::string, Texture2D> pictures;
    return pictures;
}

/** @brief Lets go of the souvenirs' pictures. */
void dropShelfPictures()
{
    if ( shelfPictures().empty() ) return;
    rlDrawRenderBatchActive();   // (what this frame has drawn of them goes out first)
    for ( auto &[name, picture] : shelfPictures() )
        if ( picture.id ) UnloadTexture( picture );
    shelfPictures().clear();
}

/** @brief A triangle seen from the front of the shelf. */
struct ShelfTri
{
    Vector3 m_p[3];    ///< x to the right, y up, z towards the viewer
    Color   m_color;   ///< shaded
};

/**
 * @brief Paints triangles into a picture, the nearest in front.
 * @param[in] tris  the triangles, x and y in 0..1
 * @return the picture, clear where nothing is
 */
Image paintShelf( const std::vector<ShelfTri> &tris )
{
    constexpr int      N = ShelfPixels * ShelfFine;
    std::vector<float> depth( static_cast<size_t>( N * N ), -1.0e9f );
    std::vector<Color> colour( static_cast<size_t>( N * N ), Color{ 0, 0, 0, 0 } );
    for ( const ShelfTri &t : tris )
    {
        float x[3], y[3];
        for ( int k = 0; k < 3; ++k )
        {
            x[k] = t.m_p[k].x * static_cast<float>( N );
            y[k] = ( 1.0f - t.m_p[k].y ) * static_cast<float>( N );
        }
        const float area = ( x[1] - x[0] ) * ( y[2] - y[0] ) - ( x[2] - x[0] ) * ( y[1] - y[0] );
        if ( std::abs( area ) < 1.0e-6f ) continue;
        const int x0 = std::max( 0, static_cast<int>( std::min( { x[0], x[1], x[2] } ) ) ),
                  x1 = std::min( N - 1, static_cast<int>( std::max( { x[0], x[1], x[2] } ) ) ),
                  y0 = std::max( 0, static_cast<int>( std::min( { y[0], y[1], y[2] } ) ) ),
                  y1 = std::min( N - 1, static_cast<int>( std::max( { y[0], y[1], y[2] } ) ) );
        for ( int v = y0; v <= y1; ++v )
            for ( int u = x0; u <= x1; ++u )
            {
                const float px = static_cast<float>( u ) + 0.5f, py = static_cast<float>( v ) + 0.5f;
                const float b = ( ( px - x[0] ) * ( y[2] - y[0] ) - ( x[2] - x[0] ) * ( py - y[0] ) ) / area;
                const float c = ( ( x[1] - x[0] ) * ( py - y[0] ) - ( px - x[0] ) * ( y[1] - y[0] ) ) / area;
                if ( b < 0.0f || c < 0.0f || b + c > 1.0f ) continue;
                const float  z = ( 1.0f - b - c ) * t.m_p[0].z + b * t.m_p[1].z + c * t.m_p[2].z;
                const size_t at = static_cast<size_t>( v * N + u );
                if ( z <= depth[at] ) continue;
                depth[at] = z;
                colour[at] = t.m_color;
            }
    }
    Image  out = GenImageColor( ShelfPixels, ShelfPixels, Color{ 0, 0, 0, 0 } );
    Color *pixel = static_cast<Color *>( out.data );
    for ( int v = 0; v < ShelfPixels; ++v )
        for ( int u = 0; u < ShelfPixels; ++u )
        {
            int r = 0, g = 0, b = 0, n = 0;
            for ( int k = 0; k < ShelfFine * ShelfFine; ++k )
            {
                const Color &c = colour[static_cast<size_t>( ( v * ShelfFine + k / ShelfFine ) * N + u * ShelfFine +
                                                             k % ShelfFine )];
                if ( c.a ) r += c.r, g += c.g, b += c.b, ++n;
            }
            if ( n )
                pixel[v * ShelfPixels + u] = { static_cast<unsigned char>( r / n ), static_cast<unsigned char>( g / n ),
                                               static_cast<unsigned char>( b / n ),
                                               static_cast<unsigned char>( 255 * n / ( ShelfFine * ShelfFine ) ) };
        }
    return out;
}

/**
 * @brief The picture of a shape seen a little from the side and above, standing at its lower edge.
 * @param[in]     name  the shape
 * @param[in,out] make  so many may still be made this frame (each takes some milliseconds)
 * @return the picture (id 0 if there is no such shape, or not yet)
 */
Texture2D shelfPicture( const std::string &name, int &make )
{
    static int generation = -1;
    if ( generation != dataGeneration() || shelfPictures().size() >= ShelfPictures )
        dropShelfPictures(), generation = dataGeneration();
    const auto it = shelfPictures().find( name );
    if ( it != shelfPictures().end() ) return it->second;
    if ( --make < 0 ) return Texture2D{};
    Texture2D       &picture = shelfPictures()[name];
    const DataShape *shape = shapeNamed( name );
    if ( !shape ) return picture;
    MeshBuilder m;
    buildDataShape( m, *shape );
    const float cy = std::cos( 0.45f ), sy = std::sin( 0.45f ), cp = std::cos( 0.3f ), sp = std::sin( 0.3f );
    // Seen from +x, the right is -z.
    const auto turn = [&]( const float *p )
    {
        const float x = p[0] * cy - p[2] * sy, z = p[0] * sy + p[2] * cy;
        return Vector3{ -z, p[1] * cp - x * sp, x * cp + p[1] * sp };
    };
    const Vector3         light = Vector3Normalize( { -0.45f, 0.65f, 0.6f } );
    Vector2               lo{ 1.0e9f, 1.0e9f }, hi{ -1.0e9f, -1.0e9f };
    std::vector<ShelfTri> tris;
    for ( size_t t = 0; t < m.triangleCount(); ++t )
    {
        ShelfTri tri{ { turn( &m.positions()[t * 9] ), turn( &m.positions()[t * 9 + 3] ),
                        turn( &m.positions()[t * 9 + 6] ) },
                      {} };
        for ( const Vector3 &v : tri.m_p )
        {
            lo = { std::min( lo.x, v.x ), std::min( lo.y, v.y ) };
            hi = { std::max( hi.x, v.x ), std::max( hi.y, v.y ) };
        }
        Vector3 n = Vector3Normalize( Vector3CrossProduct( Vector3Subtract( tri.m_p[1], tri.m_p[0] ),
                                                           Vector3Subtract( tri.m_p[2], tri.m_p[0] ) ) );
        // (The builder's boxes and cylinders are wound the other way round: the side one sees is the one that is lit.)
        if ( n.z < 0.0f ) n = Vector3Negate( n );
        const unsigned char *col = &m.colors()[t * 12];
        const float          k = 0.55f + 0.55f * std::max( 0.0f, Vector3DotProduct( n, light ) );
        const auto           lit = [k]( unsigned char v )
        { return static_cast<unsigned char>( std::min( 255.0f, static_cast<float>( v ) * k ) ); };
        tri.m_color = { lit( col[0] ), lit( col[1] ), lit( col[2] ), 255 };
        tris.push_back( tri );
    }
    const float size = std::max( { hi.x - lo.x, hi.y - lo.y, 0.01f } );
    for ( ShelfTri &t : tris )
        for ( Vector3 &p : t.m_p )
            p = { ( p.x - 0.5f * ( lo.x + hi.x ) ) / size + 0.5f, ( p.y - lo.y ) / size, p.z / size };
    Image image = paintShelf( tris );
    picture = LoadTextureFromImage( image );
    UnloadImage( image );
    GenTextureMipmaps( &picture );
    SetTextureFilter( picture, TEXTURE_FILTER_TRILINEAR );
    return picture;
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
    dropShelfPictures();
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
    int make = 6;   // (new pictures this frame: a sheet is complete after four)
    for ( int i = 0; i < Each; ++i )
    {
        const size_t at = static_cast<size_t>( sheet * Each + i );
        if ( at >= items.size() ) break;
        const auto &[country, there] = items[at];
        const float mid = x + cw * ( static_cast<float>( i % Columns ) + 0.5f ),
                    foot = y + rh * static_cast<float>( i / Columns ) + rh - 22.0f * u;
        const float size = std::min( cw * 0.82f, rh - 34.0f * u );
        if ( const Texture2D picture = shelfPicture( souvenirShape( country ), make ); picture.id )
            DrawTexturePro( picture,
                            Rectangle{ 0.0f, 0.0f, static_cast<float>( ShelfPixels ), static_cast<float>( ShelfPixels ) },
                            Rectangle{ mid - 0.5f * size, foot - size, size, size }, Vector2{ 0.0f, 0.0f }, 0.0f,
                            there ? WHITE : Color{ 0, 0, 0, 170 } );
        const float room = cw - 8.0f * u, wide = textWidth( country, 10.0f * u );
        drawText( country, mid, foot + 10.0f * u, 10.0f * u * std::min( 1.0f, room / std::max( 1.0f, wide ) ),
                  there ? Gold : Dim, AlignE::CENTER );
    }
    drawText( format( "SHEET %d / %d     %d OF %d", sheet + 1, sheets, static_cast<int>( have ),
                      static_cast<int>( all.size() ) ),
              x + w, y + h + 8.0f * u, 11.0f * u, Dim, AlignE::RIGHT );
}

}   // namespace sunstreak
