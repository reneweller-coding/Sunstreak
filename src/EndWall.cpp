/**
 * @file EndWall.cpp
 * @brief Finds the wall on a house's ends, reads data/walls.txt and builds what an end that shows is given.
 * @author Rene Weller
 */
#include "EndWall.h"

#include "Data.h"
#include "Homes.h"
#include "Life.h"
#include "MathUtil.h"
#include "WallFace.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <string>
#include <unordered_map>

namespace sunstreak
{
namespace
{

constexpr uint8_t EndWallCell = 1;   ///< the cell is wall from corner to corner
constexpr uint8_t EndPaneCell = 2;   ///< a window lies there

// ---- The shape of a house's ends -------------------------------------------------------------------------------------

/** @brief One triangle of a model. */
struct Tri
{
    Vector3 m_p[3];     ///< its corners
    Vector3 m_n;        ///< its normal (unit)
    Color   m_colour;   ///< its colour
};

/**
 * @brief A model's triangles.
 * @param[in] m  the model
 * @return them, those without area left out
 */
std::vector<Tri> trianglesOf( const MeshBuilder &m )
{
    const std::vector<float>         &pos = m.positions();
    const std::vector<unsigned char> &col = m.colors();
    std::vector<Tri>                  out;
    out.reserve( pos.size() / 9 );
    for ( size_t i = 0; i + 8 < pos.size(); i += 9 )
    {
        Tri t;
        for ( int k = 0; k < 3; ++k ) t.m_p[k] = Vector3{ pos[i + k * 3], pos[i + k * 3 + 1], pos[i + k * 3 + 2] };
        const Vector3 n = Vector3CrossProduct( Vector3Subtract( t.m_p[1], t.m_p[0] ), Vector3Subtract( t.m_p[2], t.m_p[0] ) );
        if ( Vector3Length( n ) < 1e-6f ) continue;
        t.m_n = Vector3Normalize( n );
        const size_t v = i / 3 * 4;
        t.m_colour = Color{ col[v], col[v + 1], col[v + 2], col[v + 3] };
        out.push_back( t );
    }
    return out;
}

/**
 * @brief Which key colour a colour is.
 * @param[in] c  the colour
 * @return 0 keyA, 1 keyB, 2 keyC, -1 none
 */
int keyOf( Color c )
{
    if ( c.g == 1 && c.r == c.b && c.r > 1 ) return 0;
    if ( c.r == 1 && c.g == c.b && c.g > 1 ) return 1;
    if ( c.b == 1 && c.r == c.g && c.r > 1 ) return 2;
    return -1;
}

/**
 * @brief Whether a point lies in a triangle seen along z.
 * @param[in] t  the triangle
 * @param[in] x  across
 * @param[in] y  up
 * @return true if it does
 */
bool holds( const Tri &t, float x, float y )
{
    auto turn = [&]( const Vector3 &a, const Vector3 &b ) { return ( b.x - a.x ) * ( y - a.y ) - ( b.y - a.y ) * ( x - a.x ); };
    const float a = turn( t.m_p[0], t.m_p[1] ), b = turn( t.m_p[1], t.m_p[2] ), c = turn( t.m_p[2], t.m_p[0] );
    return ( a >= -1e-5f && b >= -1e-5f && c >= -1e-5f ) || ( a <= 1e-5f && b <= 1e-5f && c <= 1e-5f );
}

/**
 * @brief One end of a house.
 * @param[in] tris  its triangles
 * @param[in] side  -1 or 1 along z
 * @return the face
 */
EndFace faceOf( const std::vector<Tri> &tris, float side )
{
    EndFace f;
    f.m_side = side;
    // The plane with the most upright surface looking along the row: the end wall.
    std::unordered_map<int, float> planes;
    for ( const Tri &t : tris )
    {
        const float p = side * t.m_p[0].z;
        if ( std::abs( t.m_n.z ) < 0.995f || p < 0.5f ) continue;
        if ( std::abs( side * t.m_p[1].z - p ) > 0.01f || std::abs( side * t.m_p[2].z - p ) > 0.01f ) continue;
        planes[static_cast<int>( std::lround( p * 100.0f ) )] +=
            Vector3Length( Vector3CrossProduct( Vector3Subtract( t.m_p[1], t.m_p[0] ), Vector3Subtract( t.m_p[2], t.m_p[0] ) ) );
    }
    int   best = 0;
    float most = 0.0f;
    for ( const auto &entry : planes )
        if ( entry.second > most || ( entry.second == most && entry.first > best ) ) best = entry.first, most = entry.second;
    if ( best == 0 ) return f;
    f.m_plane = static_cast<float>( best ) * 0.01f;
    auto onPlane = [&]( const Tri &t )
    {
        if ( std::abs( t.m_n.z ) < 0.995f ) return false;
        for ( const Vector3 &p : t.m_p )
            if ( std::abs( side * p.z - f.m_plane ) > 0.015f ) return false;
        return true;
    };
    // The wall's colour: what covers most of the plane.
    std::unordered_map<unsigned, float> colours;
    auto paintOf = []( Color c )
    { return keyOf( c ) >= 0 ? static_cast<unsigned>( keyOf( c ) + 1 ) : ( c.r << 24u ) | ( c.g << 16u ) | ( c.b << 8u ) | 0xFFu; };
    unsigned paint = 0;
    float    painted = 0.0f, left = 1e9f, right = -1e9f, top = 0.0f;
    for ( const Tri &t : tris )
    {
        if ( !onPlane( t ) ) continue;
        const float area =
            Vector3Length( Vector3CrossProduct( Vector3Subtract( t.m_p[1], t.m_p[0] ), Vector3Subtract( t.m_p[2], t.m_p[0] ) ) );
        float &sum = colours[paintOf( t.m_colour )];
        sum += area;
        if ( sum > painted ) painted = sum, paint = paintOf( t.m_colour ), f.m_wall = t.m_colour;
    }
    for ( const Tri &t : tris )
        if ( onPlane( t ) && paintOf( t.m_colour ) == paint )
            for ( const Vector3 &p : t.m_p )
                left = std::min( left, p.x ), right = std::max( right, p.x ), top = std::max( top, p.y );
    if ( right - left < EndCell || top < EndCell ) return f;
    f.m_left = left;
    f.m_columns = static_cast<int>( ( right - left ) / EndCell + 0.01f );
    f.m_rows = static_cast<int>( top / EndCell + 0.01f );
    // Which quarter points of each cell the wall covers.
    std::vector<uint8_t> quarters( static_cast<size_t>( f.m_columns * f.m_rows ), 0 );
    f.m_cells.assign( quarters.size(), 0 );
    auto column = [&]( float x ) { return std::clamp( static_cast<int>( std::floor( ( x - left ) / EndCell ) ), 0, f.m_columns - 1 ); };
    auto row = [&]( float y ) { return std::clamp( static_cast<int>( std::floor( y / EndCell ) ), 0, f.m_rows - 1 ); };
    for ( const Tri &t : tris )
    {
        if ( !onPlane( t ) || paintOf( t.m_colour ) != paint ) continue;
        const float x0 = std::min( { t.m_p[0].x, t.m_p[1].x, t.m_p[2].x } ), x1 = std::max( { t.m_p[0].x, t.m_p[1].x, t.m_p[2].x } );
        const float y0 = std::min( { t.m_p[0].y, t.m_p[1].y, t.m_p[2].y } ), y1 = std::max( { t.m_p[0].y, t.m_p[1].y, t.m_p[2].y } );
        for ( int r = row( y0 ); r <= row( y1 ); ++r )
            for ( int c = column( x0 ); c <= column( x1 ); ++c )
                for ( int q = 0; q < 4; ++q )
                {
                    const float x = left + ( static_cast<float>( c ) + ( q & 1 ? 0.75f : 0.25f ) ) * EndCell;
                    const float y = ( static_cast<float>( r ) + ( q & 2 ? 0.75f : 0.25f ) ) * EndCell;
                    if ( holds( t, x, y ) ) quarters[static_cast<size_t>( r * f.m_columns + c )] |= static_cast<uint8_t>( 1 << q );
                }
    }
    for ( size_t i = 0; i < quarters.size(); ++i )
        if ( quarters[i] == 15 ) f.m_cells[i] = EndWallCell;
    // What stands out of the face: windows that are there (barely), and everything else (the cell is no wall).
    for ( const Tri &t : tris )
    {
        const float p0 = side * t.m_p[0].z, p1 = side * t.m_p[1].z, p2 = side * t.m_p[2].z;
        const float out = std::max( { p0, p1, p2 } ) - f.m_plane;
        if ( out < 0.005f ) continue;
        const float x0 = std::min( { t.m_p[0].x, t.m_p[1].x, t.m_p[2].x } ), x1 = std::max( { t.m_p[0].x, t.m_p[1].x, t.m_p[2].x } );
        const float y0 = std::min( { t.m_p[0].y, t.m_p[1].y, t.m_p[2].y } ), y1 = std::max( { t.m_p[0].y, t.m_p[1].y, t.m_p[2].y } );
        if ( x1 <= left || x0 >= right || y0 >= top ) continue;
        const bool pane = out <= 0.07f && std::abs( t.m_n.z ) > 0.995f;
        f.m_paned = f.m_paned || pane;
        for ( int r = row( y0 + 0.01f ); r <= row( y1 - 0.01f ); ++r )
            for ( int c = column( x0 + 0.01f ); c <= column( x1 - 0.01f ); ++c )
            {
                uint8_t &cell = f.m_cells[static_cast<size_t>( r * f.m_columns + c )];
                if ( pane )
                    cell |= EndPaneCell;
                else
                    cell = static_cast<uint8_t>( cell & ~EndWallCell );
            }
    }
    return f;
}

// ---- data/walls.txt --------------------------------------------------------------------------------------------------

/** @brief The kinds as data/walls.txt names them. */
constexpr std::array<const char *, static_cast<size_t>( EndKindE::COUNT )> KindWords = {
    "WINDOWS", "PLAIN", "GHOST", "FIREWALL", "ADVERT", "TILES", "FLOWERS", "STAIRS", "FIGURES", "BOARD", "WAVES", "IVY",
    "GARDEN" };

/** @brief One "wall" line. */
struct WallLine
{
    LifeScene        m_where;     ///< where it counts
    std::vector<int> m_weights;   ///< one per kind
};

/** @brief All that is read. */
struct Walls
{
    std::vector<WallLine>                                  m_lines;        ///< in the file's order
    std::unordered_map<const BiomeDef *, const WallLine *> m_places;       ///< the line of every place
    std::unordered_map<const BiomeDef *, int> m_ranks;   ///< how particular its line is
    int                                                    m_errors = 0;   ///< wrong lines
};

/**
 * @brief Reads "KIND=N ..." into the weights.
 * @param[in]     text  the options
 * @param[in,out] line  the line
 * @return false if a kind or a weight is wrong
 */
bool readKinds( const std::string &text, WallLine &line )
{
    line.m_weights.assign( KindWords.size(), 0 );
    bool any = false;
    for ( const std::string &word : splitLine( text, ' ' ) )
    {
        if ( word.empty() ) continue;
        const size_t eq = word.find( '=' );
        const auto   at = std::find( KindWords.begin(), KindWords.end(), word.substr( 0, eq ) );
        const int    weight = eq == std::string::npos ? 0 : std::atoi( word.c_str() + eq + 1 );
        if ( at == KindWords.end() || weight < 1 || weight > 99 ) return false;
        line.m_weights[static_cast<size_t>( at - KindWords.begin() )] = weight;
        any = true;
    }
    return any;
}

/**
 * @brief The lines, read once and again after the data was reloaded.
 * @return what they say
 */
const Walls &walls()
{
    static DataCache<Walls> cache;
    return cache.get(
        []
        {
            Walls out;
            for ( const std::string &text : dataLines( dataText( "walls.txt" ) ) )
            {
                const std::vector<std::string> f = splitLine( text, '|' );
                if ( f.empty() ) continue;
                WallLine line;
                if ( f.size() != 3 || f[0] != "wall" || !lifeParseWhere( f[1], line.m_where, "walls.txt", text ) || !readKinds( f[2], line ) )
                {
                    ++out.m_errors;
                    continue;
                }
                out.m_lines.push_back( std::move( line ) );
            }
            for ( int b = 0; b < biomeCount(); ++b )
            {
                const BiomeDef &place = biomeDef( static_cast<BiomeE>( b ) );
                if ( !place.m_country ) continue;
                LifeContext ctx;
                lifeHere( ctx, place );
                ctx.m_climate = place.m_climate;
                ctx.m_altitude = place.m_altitude;
                int best = 0;
                for ( const WallLine &line : out.m_lines )
                {
                    const int fits = lifeParticular( line.m_where, ctx );
                    if ( fits <= best ) continue;
                    best = fits;
                    out.m_places[&place] = &line;
                    out.m_ranks[&place] = fits;
                }
            }
            return out;
        } );
}

// ---- Painting --------------------------------------------------------------------------------------------------------

constexpr Color Cream{ 236, 228, 204, 255 };    ///< faded lettering, frames of paintings
constexpr Color Metal{ 96, 98, 102, 255 };      ///< pipes and boxes
constexpr Color Shadow{ 44, 42, 46, 255 };      ///< dark paint

/** @brief An end wall being painted: its face close by and from afar, and what is left of the budgets. */
struct Painter
{
    Face           m_near;                    ///< close by; u to the right of who looks at it
    Face           m_far;                     ///< from afar
    const EndSite &m_site;                    ///< where and whose
    const EndFace &m_face;                    ///< where the wall is
    float          m_sign = 1.0f;             ///< u = m_sign * x
    float          m_base = 0.03f;            ///< how far out the first coat lies (before windows that are there)
    Dice           m_dice{ 1 };               ///< the wall's own dice
    size_t         m_nearFrom = 0;            ///< the near mesh's triangles before this wall
    size_t         m_farFrom = 0;             ///< and the far one's

    /**
     * @brief Whether so many triangles still fit close by.
     * @param[in] n  how many
     * @return true if they do
     */
    bool fits( size_t n ) const { return m_near.m_mesh.triangleCount() - m_nearFrom + n <= EndNearBudget; }

    /**
     * @brief The distance out of a layer of paint.
     * @param[in] layer  0 the coat, 1 on it, 2 on that...
     * @return metres
     */
    float d( int layer ) const { return m_base + 0.012f * static_cast<float>( layer ); }

    /**
     * @brief A rectangle, if it still fits.
     * @param[in] u0     left
     * @param[in] u1     right
     * @param[in] v0     foot
     * @param[in] v1     head
     * @param[in] layer  which coat
     * @param[in] col    colour
     * @param[in] mat    material
     */
    void rect( float u0, float u1, float v0, float v1, int layer, Color col, Mat mat = {} ) const
    {
        if ( fits( 2 ) && u1 > u0 && v1 > v0 ) m_near.rect( u0, u1, v0, v1, d( layer ), col, mat );
    }

    /**
     * @brief Four corners counted against the clock, if they still fit.
     * @param[in] a      first
     * @param[in] b      second
     * @param[in] c      third
     * @param[in] e      fourth
     * @param[in] layer  which coat
     * @param[in] col    colour
     */
    void quad( Vector2 a, Vector2 b, Vector2 c, Vector2 e, int layer, Color col ) const
    {
        const float out = d( layer );
        if ( fits( 2 ) )
            m_near.m_mesh.quad( m_near.at( a.x, a.y, out ), m_near.at( b.x, b.y, out ), m_near.at( c.x, c.y, out ),
                                m_near.at( e.x, e.y, out ), col );
    }

    /**
     * @brief A triangle, its corners counted against the clock.
     * @param[in] a      first
     * @param[in] b      second
     * @param[in] c      third
     * @param[in] layer  which coat
     * @param[in] col    colour
     */
    void tri( Vector2 a, Vector2 b, Vector2 c, int layer, Color col ) const
    {
        const float out = d( layer );
        if ( fits( 1 ) ) m_near.m_mesh.tri( m_near.at( a.x, a.y, out ), m_near.at( b.x, b.y, out ), m_near.at( c.x, c.y, out ), col );
    }

    /**
     * @brief A round form (or an oval one).
     * @param[in] cu     its middle
     * @param[in] cv     its middle
     * @param[in] ru     half its width
     * @param[in] rv     half its height
     * @param[in] sides  corners
     * @param[in] layer  which coat
     * @param[in] col    colour
     */
    void disc( float cu, float cv, float ru, float rv, int sides, int layer, Color col ) const
    {
        if ( !fits( static_cast<size_t>( sides - 2 ) ) ) return;
        auto at = [&]( int i )
        {
            const float a = 2.0f * PI * static_cast<float>( i ) / static_cast<float>( sides );
            return Vector2{ cu + std::cos( a ) * ru, cv + std::sin( a ) * rv };
        };
        for ( int i = 1; i + 1 < sides; ++i ) tri( at( 0 ), at( i ), at( i + 1 ), layer, col );
    }

    /**
     * @brief A rectangle of the far mesh (a wall has room for six).
     * @param[in] u0     left
     * @param[in] u1     right
     * @param[in] v0     foot
     * @param[in] v1     head
     * @param[in] layer  which coat
     * @param[in] col    colour
     */
    void farRect( float u0, float u1, float v0, float v1, int layer, Color col ) const
    {
        if ( m_far.m_mesh.triangleCount() - m_farFrom + 2 <= EndFarBudget && u1 > u0 && v1 > v0 )
            m_far.rect( u0, u1, v0, v1, m_base + 0.03f + 0.05f * static_cast<float>( layer ), col );
    }

    /**
     * @brief Whether a rectangle in u and v lies wholly on the wall.
     * @param[in] u0     left
     * @param[in] u1     right
     * @param[in] v0     foot
     * @param[in] v1     head
     * @param[in] panes  whether it may cover windows that are there
     * @return true if it does
     */
    bool free( float u0, float u1, float v0, float v1, bool panes ) const
    {
        const float a = m_sign * u0, b = m_sign * u1;
        return m_face.free( EndRect{ std::min( a, b ), std::max( a, b ), v0, v1 }, panes );
    }

    /**
     * @brief A word in filled letters, if it fits the budget.
     * @param[in] cu     its middle
     * @param[in] cv     its middle
     * @param[in] wide   the most it may take across
     * @param[in] high   and up
     * @param[in] layer  which coat
     * @param[in] col    colour
     * @param[in] seed   which word
     */
    void word( float cu, float cv, float wide, float high, int layer, Color col, uint64_t seed ) const
    {
        const size_t used = m_near.m_mesh.triangleCount() - m_nearFrom;
        if ( used >= EndNearBudget || !m_site.m_place ) return;
        const Letters *letters = shopWord( *m_site.m_place, seed, EndNearBudget - used );
        if ( letters ) m_near.word( *letters, cu, cv, wide, high, d( layer ), col, Mat{} );
    }
};

/**
 * @brief A frame of four strips round a rectangle.
 * @param[in] p      the wall
 * @param[in] u0     left
 * @param[in] u1     right
 * @param[in] v0     foot
 * @param[in] v1     head
 * @param[in] thick  the strips' width
 * @param[in] layer  which coat
 * @param[in] col    colour
 */
void border( const Painter &p, float u0, float u1, float v0, float v1, float thick, int layer, Color col )
{
    p.rect( u0, u1, v0, v0 + thick, layer, col );
    p.rect( u0, u1, v1 - thick, v1, layer, col );
    p.rect( u0, u0 + thick, v0 + thick, v1 - thick, layer, col );
    p.rect( u1 - thick, u1, v0 + thick, v1 - thick, layer, col );
}

/**
 * @brief The foot of a wall: a door or a window of the dwellings (Homes.h), a pipe, a meter box, a bin, and for a house
 *        with shops now and then a small shop window round the corner.
 * @param[in] p     the wall
 * @param[in] u0    the wall's left end
 * @param[in] u1    its right end
 */
void groundFloor( Painter &p, float u0, float u1 )
{
    const float wide = u1 - u0;
    if ( wide < 2.4f || !p.free( u0 + 0.1f, u1 - 0.1f, 0.0f, 3.1f, false ) ) return;
    // The half towards the road (the front is at m_sign * x large).
    const float frontU = p.m_sign > 0.0f ? u1 : u0, towards = p.m_sign > 0.0f ? -1.0f : 1.0f;
    const bool  shop = p.m_site.m_shops && wide >= 4.0f && p.m_dice.unit() < 0.45f;
    if ( shop )
    {
        const float a = frontU + towards * 0.5f, b = frontU + towards * std::min( 3.2f, wide * 0.55f );
        const float l = std::min( a, b ), r = std::max( a, b );
        p.rect( l - 0.1f, r + 0.1f, 0.35f, 2.55f, 0, Shadow );
        p.rect( l, r, 0.5f, 2.4f, 1, Color{ 214, 196, 150, 255 }, Mat{ 0.8f, 0.5f } );
        for ( int i = 0; i < 3; ++i )
        {
            const float     x = l + ( r - l ) * ( static_cast<float>( i ) + 0.15f ) / 3.0f;
            static const Color goods[4] = { { 186, 64, 52, 255 }, { 74, 120, 92, 255 }, { 70, 100, 150, 255 }, { 190, 140, 60, 255 } };
            p.rect( x, x + ( r - l ) * 0.22f, 0.6f, 0.95f + 0.5f * p.m_dice.unit(), 2, goods[p.m_dice.next() % 4] );
        }
        p.rect( l - 0.1f, r + 0.1f, 2.65f, 3.05f, 1, Color{ 62, 74, 66, 255 } );
        p.word( ( l + r ) * 0.5f, 2.85f, r - l - 0.2f, 0.3f, 2, Cream, p.m_dice.next() );
    }
    else if ( p.m_site.m_place )
    {
        // One bay of a dwelling's front, at the back half of the wall or in its middle.
        const float bay = std::min( 4.6f, wide - 0.4f );
        const float cu = ( u0 + u1 ) * 0.5f - towards * ( wide - bay - 0.4f ) * 0.3f;
        if ( p.free( cu - bay * 0.5f, cu + bay * 0.5f, 0.0f, 3.1f, false ) )
        {
            ShopFront front{ p.m_near.at( cu, 0.0f, 0.0f ), p.m_site.m_out, bay, 3.05f, p.m_dice.next(), p.m_site.m_place };
            HomeFront home{ front, p.m_dice.next(), HomeBayE::BESIDE };
            if ( homeChoice( home ).m_door == "STEPS" ) home.m_role = HomeBayE::SIDE;   // a stoop reaches too far out
            MeshBuilder near, far;
            buildHome( home, near, far );
            if ( p.fits( near.triangleCount() + 40 ) ) p.m_near.m_mesh.append( near, Vector3{}, 0.0f, 1.0f );
        }
    }
    // A drain pipe near the back corner, a meter box, a bin.
    const float back = p.m_sign > 0.0f ? u0 + 0.25f : u1 - 0.25f;
    if ( p.free( back - 0.1f, back + 0.1f, 0.0f, 3.1f, false ) && p.fits( 10 ) )
        p.m_near.box( back - 0.06f, back + 0.06f, 0.0f, 3.1f, 0.0f, 0.12f, Metal );
    const float boxAt = back - towards * 0.55f;
    if ( p.m_dice.unit() < 0.6f && p.free( boxAt - 0.25f, boxAt + 0.25f, 0.9f, 1.6f, false ) && p.fits( 10 ) )
        p.m_near.box( boxAt - 0.22f, boxAt + 0.22f, 0.95f, 1.5f, 0.0f, 0.16f, Color{ 150, 152, 148, 255 } );
    if ( p.m_dice.unit() < 0.5f && p.fits( 10 ) )
        p.m_near.box( boxAt - 0.3f, boxAt + 0.3f, 0.0f, 0.85f, 0.04f, 0.34f,
                      p.m_dice.unit() < 0.5f ? Color{ 56, 84, 60, 255 } : Color{ 70, 74, 80, 255 } );
    p.farRect( ( u0 + u1 ) * 0.5f - 0.6f, ( u0 + u1 ) * 0.5f + 0.6f, 0.0f, 2.4f, 0, Color{ 60, 56, 60, 255 } );
}

/**
 * @brief Windows in the storeys of the front, one to three across.
 * @param[in] p      the wall
 * @param[in] house  the house
 * @param[in] u0     the wall's left end
 * @param[in] u1     its right end
 */
void windows( Painter &p, const HouseEnds &house, float u0, float u1 )
{
    if ( p.m_face.m_paned ) return;   // the house brought its own
    std::vector<std::pair<float, float>> storeys = house.m_storeys;
    if ( storeys.empty() )
        for ( float v = 4.2f; v + 1.6f < house.m_top - 0.6f; v += 3.1f ) storeys.emplace_back( v, v + 1.6f );
    const float wide = u1 - u0;
    const int   across = std::clamp( static_cast<int>( wide / 3.0f ) - static_cast<int>( p.m_dice.next() % 2 ), 1, 3 );
    const FleetE fleet = p.m_site.m_place && p.m_site.m_place->m_country ? countryInfo( p.m_site.m_place->m_country ).m_fleet
                                                                          : FleetE::COUNT;
    const bool  south = fleet == FleetE::LATIN || fleet == FleetE::ARABIA || fleet == FleetE::SOUTH_ASIA ||
                       fleet == FleetE::AFRICA;
    const bool  shutters = p.m_dice.unit() < ( south ? 0.6f : 0.2f );
    const Color frame = p.m_dice.unit() < 0.7f ? Cream : tone( p.m_site.m_wall, 1.3f );
    static const Color Shutter[4] = { { 58, 96, 78, 255 }, { 66, 92, 128, 255 }, { 128, 62, 50, 255 }, { 96, 80, 62, 255 } };
    const Color shutter = Shutter[p.m_dice.next() % 4];
    for ( int c = 0; c < across; ++c )
    {
        const float cu = u0 + wide * ( static_cast<float>( c ) + 0.5f ) / static_cast<float>( across );
        const float half = 0.55f;
        float       low = 1e9f, high = -1e9f;
        for ( const auto &storey : storeys )
        {
            const float v0 = storey.first, v1 = std::min( storey.second, storey.first + 2.1f );
            const float side = shutters ? half + 0.6f : half + 0.12f;
            if ( v0 < 3.2f || !p.free( cu - side, cu + side, v0 - 0.2f, v1 + 0.15f, false ) || !p.fits( 14 ) ) continue;
            const bool  lit = p.m_dice.unit() < 0.22f;
            const Color glass = lit ? Color{ 140, 116, 84, 255 } : Color{ 62, 76, 92, 255 };
            const Mat   mat = lit ? Mat{ 0.85f, 0.6f } : Mat{ 0.0f, 0.85f };
            p.rect( cu - half - 0.09f, cu + half + 0.09f, v0 - 0.08f, v1 + 0.1f, 0, frame );
            p.rect( cu - half, cu - 0.03f, v0, v1, 1, glass, mat );
            p.rect( cu + 0.03f, cu + half, v0, v1, 1, glass, mat );
            p.rect( cu - half - 0.14f, cu + half + 0.14f, v0 - 0.18f, v0 - 0.06f, 2, tone( frame, 0.85f ) );
            if ( shutters )
                for ( float s : { -1.0f, 1.0f } )
                    p.rect( cu + s * ( half + 0.33f ) - 0.23f, cu + s * ( half + 0.33f ) + 0.23f, v0, v1, 1, shutter );
            low = std::min( low, v0 );
            high = std::max( high, v1 );
        }
        if ( high > low ) p.farRect( cu - half, cu + half, low, high, 0, Color{ 66, 74, 88, 255 } );
    }
}

/**
 * @brief Pipes, a patch of other plaster, vents and a chimney's breast.
 * @param[in] p  the wall
 * @param[in] r  the upper wall in u and v
 */
void plain( Painter &p, const EndRect &r )
{
    const float wide = r.width(), high = r.height();
    const float cu = r.m_x0 + wide * ( 0.25f + 0.5f * p.m_dice.unit() );
    const Color patch = tone( p.m_site.m_wall, p.m_dice.unit() < 0.5f ? 1.22f : 0.8f );
    // The patch: two rectangles that do not quite line up.
    const float pw = wide * 0.45f, ph = high * 0.3f, pu = r.m_x0 + ( wide - pw ) * p.m_dice.unit();
    const float pv = r.m_y0 + ( high - ph ) * p.m_dice.unit() * 0.7f;
    p.rect( pu, pu + pw * 0.8f, pv, pv + ph, 0, patch );
    p.rect( pu + pw * 0.45f, pu + pw, pv + ph * 0.3f, pv + ph * 1.25f > r.m_y1 ? r.m_y1 : pv + ph * 1.25f, 1, patch );
    // A chimney's breast up the whole wall.
    p.rect( cu - 0.55f, cu + 0.55f, r.m_y0, r.m_y1, 2, tone( p.m_site.m_wall, 0.88f ) );
    const float pipe = r.m_x0 + wide * ( p.m_dice.unit() < 0.5f ? 0.08f : 0.9f );
    p.rect( pipe - 0.07f, pipe + 0.07f, r.m_y0, r.m_y1, 3, Metal );
    for ( int i = 0; i < 3; ++i )
    {
        const float u = r.m_x0 + 0.3f + ( wide - 0.9f ) * p.m_dice.unit(), v = r.m_y0 + ( high - 0.5f ) * p.m_dice.unit();
        p.rect( u, u + 0.35f, v, v + 0.3f, 4, Shadow );
    }
    p.farRect( pu, pu + pw, pv, pv + ph, 0, patch );
    p.farRect( cu - 0.55f, cu + 0.55f, r.m_y0, r.m_y1, 1, tone( p.m_site.m_wall, 0.88f ) );
}

/**
 * @brief A faded advertisement painted on brick: a board in washed-out paint, one or two words.
 * @param[in] p  the wall
 * @param[in] r  the upper wall in u and v
 */
void ghost( Painter &p, const EndRect &r )
{
    static const Color Grounds[4] = { { 44, 62, 70, 255 }, { 226, 214, 184, 255 }, { 92, 40, 34, 255 }, { 62, 74, 56, 255 } };
    const Color ground = Grounds[p.m_dice.next() % 4];
    const Color faded = lerpColor( p.m_site.m_wall, ground, 0.78f );
    const bool  light = ground.r > 180;
    const Color ink = lerpColor( p.m_site.m_wall, light ? Color{ 64, 40, 34, 255 } : Cream, 0.85f );
    const float high = std::min( r.height() - 0.6f, r.width() * 1.1f );
    const float u0 = r.m_x0 + 0.35f, u1 = r.m_x1 - 0.35f, v1 = r.m_y1 - 0.4f, v0 = v1 - high;
    p.rect( u0, u1, v0, v1, 0, faded );
    border( p, u0 + 0.2f, u1 - 0.2f, v0 + 0.2f, v1 - 0.2f, 0.12f, 1, ink );
    const float cu = ( u0 + u1 ) * 0.5f, wide = u1 - u0 - 0.9f;
    p.word( cu, v0 + high * 0.68f, wide, high * 0.3f, 2, ink, p.m_dice.next() );
    p.rect( cu - wide * 0.3f, cu + wide * 0.3f, v0 + high * 0.46f, v0 + high * 0.5f, 2, ink );
    p.word( cu, v0 + high * 0.26f, wide * 0.8f, high * 0.2f, 2, ink, p.m_dice.next() );
    p.farRect( u0, u1, v0, v1, 0, faded );
    p.farRect( u0 + 0.6f, u1 - 0.6f, v0 + high * 0.6f, v0 + high * 0.78f, 1, ink );
    p.farRect( u0 + 1.0f, u1 - 1.0f, v0 + high * 0.2f, v0 + high * 0.32f, 1, ink );
}

/**
 * @brief The painted fire wall: a coat of colour with a few big forms.
 * @param[in] p  the wall
 * @param[in] r  the upper wall in u and v
 */
void firewall( Painter &p, const EndRect &r )
{
    static const Color Paints[6] = { { 232, 190, 72, 255 }, { 200, 84, 60, 255 }, { 62, 128, 140, 255 },
                                     { 232, 222, 196, 255 }, { 60, 70, 110, 255 }, { 130, 160, 96, 255 } };
    const size_t k = p.m_dice.next() % 6;
    const Color  ground = Paints[k], a = Paints[( k + 1 + p.m_dice.next() % 2 ) % 6], b = Paints[( k + 3 ) % 6],
                c = Paints[( k + 4 + p.m_dice.next() % 2 ) % 6];
    const float u0 = r.m_x0, u1 = r.m_x1, v0 = r.m_y0, v1 = r.m_y1, w = r.width(), h = r.height();
    p.rect( u0, u1, v0, v1, 0, ground );
    p.quad( { u0, v0 }, { u1, v0 }, { u1, v0 + h * 0.3f }, { u0, v0 + h * 0.55f }, 1, a );
    const float rad = std::min( w * 0.32f, h * 0.2f );
    const float cu = u0 + rad + ( w - 2.0f * rad ) * p.m_dice.unit();
    p.disc( cu, v1 - rad - h * 0.08f, rad, rad, 16, 2, b );
    p.disc( cu, v1 - rad - h * 0.08f, rad * 0.5f, rad * 0.5f, 12, 3, ground );
    p.tri( { u0 + w * 0.15f, v0 + h * 0.3f }, { u0 + w * 0.85f, v0 + h * 0.3f }, { u0 + w * 0.5f, v0 + h * 0.62f }, 3, c );
    for ( int i = 0; i < 3; ++i )
        p.rect( u0 + w * ( 0.1f + 0.3f * static_cast<float>( i ) ), u0 + w * ( 0.28f + 0.3f * static_cast<float>( i ) ),
                v0 + h * 0.06f, v0 + h * ( 0.14f + 0.07f * static_cast<float>( i ) ), 4, b );
    p.farRect( u0, u1, v0, v1, 0, ground );
    p.farRect( cu - rad * 0.8f, cu + rad * 0.8f, v1 - rad * 1.8f - h * 0.08f, v1 - rad * 0.2f - h * 0.08f, 1, b );
    p.farRect( u0, u1, v0, v0 + h * 0.35f, 1, a );
}

/**
 * @brief A faded painted advertisement of the old kind: a panel with a bottle or a sun and a word.
 * @param[in] p  the wall
 * @param[in] r  the upper wall in u and v
 */
void advert( Painter &p, const EndRect &r )
{
    static const Color Grounds[3] = { { 40, 66, 108, 255 }, { 176, 60, 48, 255 }, { 216, 168, 72, 255 } };
    const size_t k = p.m_dice.next() % 3;
    const Color  ground = lerpColor( p.m_site.m_wall, Grounds[k], 0.85f );
    const Color  cream = lerpColor( p.m_site.m_wall, Cream, 0.9f ), dark = lerpColor( p.m_site.m_wall, Grounds[( k + 1 ) % 3], 0.8f );
    const float  high = std::min( r.height() - 0.4f, r.width() * 1.5f );
    const float  u0 = r.m_x0 + 0.25f, u1 = r.m_x1 - 0.25f, v1 = r.m_y1 - 0.25f, v0 = v1 - high, cu = ( u0 + u1 ) * 0.5f;
    const float  w = u1 - u0;
    p.rect( u0, u1, v0, v1, 0, cream );
    p.rect( u0 + 0.25f, u1 - 0.25f, v0 + 0.25f, v1 - 0.25f, 1, ground );
    if ( p.m_dice.unit() < 0.5f )
    {   // A bottle.
        const float bw = std::min( w * 0.14f, 0.9f ), base = v0 + high * 0.3f;
        p.rect( cu - bw, cu + bw, base, base + high * 0.32f, 2, dark );
        p.quad( { cu - bw, base + high * 0.32f }, { cu + bw, base + high * 0.32f }, { cu + bw * 0.35f, base + high * 0.45f },
                { cu - bw * 0.35f, base + high * 0.45f }, 2, dark );
        p.rect( cu - bw * 0.35f, cu + bw * 0.35f, base + high * 0.45f, base + high * 0.56f, 2, dark );
        p.rect( cu - bw, cu + bw, base + high * 0.08f, base + high * 0.22f, 3, cream );
    }
    else
    {   // A sun with its rays.
        const float rad = std::min( w * 0.22f, high * 0.15f ), cv = v0 + high * 0.5f;
        for ( int i = 0; i < 9; ++i )
        {
            const float a = PI * ( static_cast<float>( i ) + 0.5f ) / 9.0f;
            p.tri( { cu + std::cos( a - 0.09f ) * rad, cv + std::sin( a - 0.09f ) * rad },
                   { cu + std::cos( a ) * rad * 2.0f, cv + std::sin( a ) * rad * 1.8f },
                   { cu + std::cos( a + 0.09f ) * rad, cv + std::sin( a + 0.09f ) * rad }, 2, cream );
        }
        p.disc( cu, cv, rad, rad, 14, 3, cream );
        p.rect( u0 + 0.25f, u1 - 0.25f, v0 + 0.25f, cv, 4, dark );
    }
    p.word( cu, v1 - high * 0.13f, w - 0.9f, high * 0.16f, 5, cream, p.m_dice.next() );
    p.word( cu, v0 + high * 0.14f, w - 1.2f, high * 0.13f, 5, cream, p.m_dice.next() );
    p.farRect( u0, u1, v0, v1, 0, ground );
    p.farRect( cu - w * 0.12f, cu + w * 0.12f, v0 + high * 0.3f, v0 + high * 0.65f, 1, dark );
    p.farRect( u0 + 0.5f, u1 - 0.5f, v1 - high * 0.19f, v1 - high * 0.08f, 1, cream );
}

/**
 * @brief A picture in glazed tiles: a blue frame, a ship on waves under a sun.
 * @param[in] p  the wall
 * @param[in] r  the upper wall in u and v
 */
void tiles( Painter &p, const EndRect &r )
{
    const Color white{ 232, 234, 232, 255 }, blue{ 38, 72, 140, 255 }, pale{ 120, 160, 205, 255 }, gold{ 224, 176, 60, 255 };
    const float high = std::min( r.height() - 0.6f, r.width() * 1.25f );
    const float u0 = r.m_x0 + 0.4f, u1 = r.m_x1 - 0.4f, v1 = r.m_y1 - 0.4f, v0 = v1 - high, w = u1 - u0, cu = ( u0 + u1 ) * 0.5f;
    p.rect( u0 - 0.25f, u1 + 0.25f, v0 - 0.25f, v1 + 0.25f, 0, blue );
    p.rect( u0, u1, v0, v1, 1, white );
    // Diamonds in the frame's corners and along its sides.
    for ( int i = 0; i <= 3; ++i )
        for ( float v : { v0 - 0.125f, v1 + 0.125f } )
        {
            const float u = u0 + w * static_cast<float>( i ) / 3.0f;
            p.quad( { u - 0.12f, v }, { u, v - 0.12f }, { u + 0.12f, v }, { u, v + 0.12f }, 2, gold );
        }
    // Sea in three bands of waves.
    for ( int band = 0; band < 3; ++band )
    {
        const float v = v0 + high * ( 0.3f - 0.1f * static_cast<float>( band ) );
        p.rect( u0, u1, v0, v - high * 0.03f, 2 + band, band % 2 ? pale : blue );
        for ( int i = 0; i < 5; ++i )
        {
            const float a = u0 + w * static_cast<float>( i ) / 5.0f;
            p.tri( { a, v - high * 0.03f }, { a + w / 5.0f, v - high * 0.03f }, { a + w / 10.0f, v + high * 0.03f }, 2 + band,
                   band % 2 ? pale : blue );
        }
    }
    // The ship: hull, mast, two sails.
    p.quad( { cu - w * 0.18f, v0 + high * 0.34f }, { cu + w * 0.2f, v0 + high * 0.34f }, { cu + w * 0.28f, v0 + high * 0.43f },
            { cu - w * 0.28f, v0 + high * 0.43f }, 5, blue );
    p.rect( cu - 0.05f, cu + 0.05f, v0 + high * 0.43f, v0 + high * 0.82f, 5, blue );
    p.tri( { cu + 0.15f, v0 + high * 0.47f }, { cu + w * 0.3f, v0 + high * 0.47f }, { cu + 0.15f, v0 + high * 0.8f }, 5, pale );
    p.tri( { cu - w * 0.26f, v0 + high * 0.47f }, { cu - 0.15f, v0 + high * 0.47f }, { cu - 0.15f, v0 + high * 0.72f }, 5, pale );
    const float sun = std::min( w * 0.09f, high * 0.12f );
    p.disc( u0 + w * 0.18f, v0 + high * 0.84f, sun, sun, 12, 5, gold );
    // The joints of the tiles.
    const Color joint{ 188, 192, 194, 255 };
    const float step = w / 6.0f;
    for ( int i = 1; i < 6; ++i ) p.rect( u0 + step * static_cast<float>( i ) - 0.015f, u0 + step * static_cast<float>( i ) + 0.015f, v0, v1, 6, joint );
    for ( float v = v0 + step; v < v1 - 0.1f; v += step ) p.rect( u0, u1, v - 0.015f, v + 0.015f, 7, joint );
    p.farRect( u0 - 0.25f, u1 + 0.25f, v0 - 0.25f, v1 + 0.25f, 0, blue );
    p.farRect( u0, u1, v0, v1, 1, white );
    p.farRect( u0, u1, v0, v0 + high * 0.3f, 2, pale );
    p.farRect( cu - w * 0.22f, cu + w * 0.22f, v0 + high * 0.36f, v0 + high * 0.75f, 2, blue );
}

/**
 * @brief Big folk flowers with leaves on a strong ground.
 * @param[in] p  the wall
 * @param[in] r  the upper wall in u and v
 */
void flowers( Painter &p, const EndRect &r )
{
    static const Color Grounds[4] = { { 30, 128, 150, 255 }, { 214, 60, 110, 255 }, { 240, 180, 40, 255 }, { 52, 66, 130, 255 } };
    static const Color Blooms[5] = { { 232, 60, 70, 255 }, { 250, 196, 40, 255 }, { 244, 120, 170, 255 }, { 250, 244, 230, 255 },
                                     { 244, 130, 30, 255 } };
    const Color leaf{ 40, 140, 76, 255 };
    const Color ground = Grounds[p.m_dice.next() % 4];
    const float u0 = r.m_x0, u1 = r.m_x1, v0 = r.m_y0, v1 = r.m_y1, w = r.width(), h = r.height();
    p.rect( u0, u1, v0, v1, 0, ground );
    border( p, u0, u1, v0, v1, 0.18f, 1, Blooms[3] );
    const int count = h > 7.0f ? 4 : 3;
    for ( int i = 0; i < count; ++i )
    {
        const float rad = std::min( w * 0.2f, h / static_cast<float>( count ) * 0.4f ) * ( 0.8f + 0.2f * p.m_dice.unit() );
        const float cu = u0 + w * ( i % 2 ? 0.68f : 0.32f );
        const float cv = v0 + h * ( static_cast<float>( i ) + 0.5f ) / static_cast<float>( count );
        const Color bloom = Blooms[( p.m_dice.next() % 5 )];
        p.quad( { u0 + w * 0.5f - 0.1f, cv - rad }, { u0 + w * 0.5f + 0.1f, cv - rad }, { cu + 0.1f, cv }, { cu - 0.1f, cv }, 2, leaf );
        for ( float s : { -1.0f, 1.0f } )
            p.quad( { cu, cv - rad }, { cu + s * rad * 0.8f, cv - rad * 1.25f }, { cu + s * rad * 1.5f, cv - rad * 0.75f },
                    { cu + s * rad * 0.7f, cv - rad * 0.45f }, 3, leaf );
        for ( int k = 0; k < 6; ++k )
        {
            const float a = 2.0f * PI * static_cast<float>( k ) / 6.0f;
            p.disc( cu + std::cos( a ) * rad * 0.62f, cv + std::sin( a ) * rad * 0.62f, rad * 0.4f, rad * 0.4f, 7, 4 + k % 2, bloom );
        }
        p.disc( cu, cv, rad * 0.38f, rad * 0.38f, 9, 6, Blooms[1 + ( bloom.g > 150 ? -1 : 0 )] );
        if ( i < 2 ) p.farRect( cu - rad * 0.8f, cu + rad * 0.8f, cv - rad * 0.8f, cv + rad * 0.8f, 1, bloom );
    }
    p.farRect( u0, u1, v0, v1, 0, ground );
}

/**
 * @brief Staircases of colour: flights climbing across the wall, little houses on the landings.
 * @param[in] p  the wall
 * @param[in] r  the upper wall in u and v
 */
void stairs( Painter &p, const EndRect &r )
{
    static const Color Steps[7] = { { 226, 60, 60, 255 }, { 240, 140, 40, 255 }, { 246, 206, 50, 255 }, { 70, 160, 84, 255 },
                                    { 40, 130, 180, 255 }, { 96, 76, 160, 255 }, { 222, 82, 140, 255 } };
    const float u0 = r.m_x0, u1 = r.m_x1, v0 = r.m_y0, w = r.width(), h = r.height();
    const Color sky{ 150, 204, 224, 255 };
    p.rect( u0, u1, v0, r.m_y1, 0, sky );
    const int    n = std::clamp( static_cast<int>( h / 0.65f ), 6, 16 );
    const float  rise = h * 0.82f / static_cast<float>( n );
    const bool   fromLeft = p.m_dice.unit() < 0.5f;
    const size_t first = p.m_dice.next() % 7;
    for ( int i = 0; i < n; ++i )
    {   // Each step a band from the far side to where its riser stands.
        const float run = w * ( 1.0f - 0.72f * static_cast<float>( i ) / static_cast<float>( n ) );
        const float a = fromLeft ? u1 - run : u0, b = fromLeft ? u1 : u0 + run;
        const float v = v0 + rise * static_cast<float>( i );
        p.rect( a, b, v, v + rise, 1, Steps[( first + static_cast<size_t>( i ) ) % 7] );
        p.rect( a, b, v + rise * 0.78f, v + rise, 2, Cream );
    }
    // Two little houses on top.
    for ( int i = 0; i < 2; ++i )
    {
        const float wide = w * 0.11f;
        const float run = w * 0.28f;
        const float eave = std::min( 0.05f, w * 0.01f );
        const float a = ( fromLeft ? u1 - run : u0 ) + w * 0.02f + static_cast<float>( i ) * ( wide + w * 0.03f );
        const float v = v0 + rise * static_cast<float>( n ), top = std::min( r.m_y1 - 0.25f, v + h * ( 0.08f + 0.03f * static_cast<float>( i ) ) );
        p.rect( a, a + wide, v, top, 1, Steps[( first + 3 + static_cast<size_t>( i ) * 2 ) % 7] );
        p.tri( { a - eave, top }, { a + wide + eave, top }, { a + wide * 0.5f, top + 0.22f }, 2, Color{ 150, 66, 50, 255 } );
        p.rect( a + wide * 0.3f, a + wide * 0.7f, v + ( top - v ) * 0.35f, v + ( top - v ) * 0.7f, 2, Shadow );
    }
    p.farRect( u0, u1, v0, r.m_y1, 0, sky );
    for ( int i = 0; i < 3; ++i )
    {
        const float run = w * ( 1.0f - 0.24f * static_cast<float>( i ) );
        p.farRect( fromLeft ? u1 - run : u0, fromLeft ? u1 : u0 + run, v0 + h * 0.27f * static_cast<float>( i ),
                   v0 + h * 0.27f * static_cast<float>( i + 1 ), 1, Steps[( first + static_cast<size_t>( i ) * 2 ) % 7] );
    }
}

/**
 * @brief Large abstract figures on blocks of colour.
 * @param[in] p  the wall
 * @param[in] r  the upper wall in u and v
 */
void figures( Painter &p, const EndRect &r )
{
    static const Color Paints[6] = { { 230, 160, 60, 255 }, { 40, 110, 130, 255 }, { 180, 70, 60, 255 },
                                     { 236, 214, 170, 255 }, { 92, 70, 120, 255 }, { 90, 140, 90, 255 } };
    const size_t k = p.m_dice.next() % 6;
    const float  u0 = r.m_x0, u1 = r.m_x1, v0 = r.m_y0, v1 = r.m_y1, w = r.width(), h = r.height();
    p.rect( u0, u1, v0, v1, 0, Paints[k] );
    p.quad( { u0, v0 + h * 0.6f }, { u1, v0 + h * 0.45f }, { u1, v1 }, { u0, v1 }, 1, Paints[( k + 1 ) % 6] );
    const float sun = std::min( w, h ) * 0.18f;
    p.disc( u0 + w * 0.7f, v0 + h * 0.8f, sun, sun, 14, 2, Paints[( k + 3 ) % 6] );
    const int n = w > 7.0f ? 3 : 2;
    for ( int i = 0; i < n; ++i )
    {
        const float cu = u0 + w * ( static_cast<float>( i ) + 0.5f ) / static_cast<float>( n );
        const float tall = std::min( h * ( 0.55f + 0.12f * p.m_dice.unit() ), w / static_cast<float>( n ) * 1.9f );
        const float half = tall * 0.17f;
        const Color body = Paints[( k + 2 + static_cast<size_t>( i ) ) % 6], skin = tone( Paints[( k + 4 + i ) % 6], 0.75f );
        p.quad( { cu - half, v0 }, { cu + half, v0 }, { cu + half * 0.55f, v0 + tall * 0.68f },
                { cu - half * 0.55f, v0 + tall * 0.68f }, 3, body );
        p.disc( cu, v0 + tall * 0.82f, tall * 0.1f, tall * 0.12f, 12, 4, skin );
        const float s = i % 2 ? -1.0f : 1.0f;
        p.quad( { cu + s * half * 0.45f, v0 + tall * 0.56f }, { cu + s * half * 1.5f, v0 + tall * 0.86f },
                { cu + s * half * 1.25f, v0 + tall * 0.92f }, { cu + s * half * 0.35f, v0 + tall * 0.66f }, 5, skin );
        if ( i < 2 ) p.farRect( cu - half * 0.8f, cu + half * 0.8f, v0, v0 + tall * 0.92f, 1, body );
    }
    p.farRect( u0, u1, v0, v1, 0, Paints[k] );
    p.farRect( u0, u1, v0 + h * 0.55f, v1, 1, Paints[( k + 1 ) % 6] );
}

/**
 * @brief A hand-painted board: a bright frame, a word or two and a simple thing.
 * @param[in] p  the wall
 * @param[in] r  the upper wall in u and v
 */
void board( Painter &p, const EndRect &r )
{
    static const Color Paints[5] = { { 250, 206, 40, 255 }, { 28, 108, 170, 255 }, { 206, 50, 44, 255 }, { 36, 138, 80, 255 },
                                     { 244, 240, 226, 255 } };
    const size_t k = p.m_dice.next() % 4;
    const Color  ground = Paints[k], rim = Paints[( k + 1 ) % 4];
    const Color  ink = ground.r > 200 && ground.g > 150 ? Color{ 40, 30, 60, 255 } : Paints[4];
    const float  high = std::min( r.height() - 0.6f, r.width() * 0.9f );
    const float  u0 = r.m_x0 + 0.3f, u1 = r.m_x1 - 0.3f, v1 = r.m_y1 - 0.4f, v0 = v1 - high, cu = ( u0 + u1 ) * 0.5f, w = u1 - u0;
    p.rect( u0, u1, v0, v1, 0, rim );
    p.rect( u0 + 0.22f, u1 - 0.22f, v0 + 0.22f, v1 - 0.22f, 1, ground );
    // A clay pot with a lid, or a wheel.
    const float rad = std::min( w * 0.14f, high * 0.17f ), cv = v0 + high * 0.42f;
    if ( p.m_dice.unit() < 0.5f )
    {
        p.disc( cu, cv, rad * 1.25f, rad, 14, 2, Color{ 176, 92, 56, 255 } );
        p.rect( cu - rad * 0.55f, cu + rad * 0.55f, cv + rad * 0.85f, cv + rad * 1.3f, 3, Color{ 150, 76, 48, 255 } );
        p.rect( cu - rad * 1.25f, cu + rad * 1.25f, cv - 0.06f, cv + 0.08f, 3, ink );
    }
    else
    {
        p.disc( cu, cv, rad, rad, 14, 2, Shadow );
        p.disc( cu, cv, rad * 0.62f, rad * 0.62f, 12, 3, Paints[4] );
        p.disc( cu, cv, rad * 0.2f, rad * 0.2f, 8, 4, Shadow );
    }
    p.word( cu, v1 - high * 0.2f, w - 0.8f, high * 0.22f, 5, ink, p.m_dice.next() );
    p.word( cu, v0 + high * 0.14f, w - 1.0f, high * 0.14f, 5, ink, p.m_dice.next() );
    p.farRect( u0, u1, v0, v1, 0, rim );
    p.farRect( u0 + 0.22f, u1 - 0.22f, v0 + 0.22f, v1 - 0.22f, 1, ground );
    p.farRect( u0 + 0.6f, u1 - 0.6f, v1 - high * 0.3f, v1 - high * 0.12f, 2, ink );
    p.farRect( cu - rad, cu + rad, cv - rad, cv + rad, 2, Shadow );
}

/**
 * @brief Waves and cranes under a red sun.
 * @param[in] p  the wall
 * @param[in] r  the upper wall in u and v
 */
void waves( Painter &p, const EndRect &r )
{
    const Color paper{ 232, 224, 204, 255 }, deep{ 30, 56, 96, 255 }, mid{ 62, 108, 150, 255 }, foam{ 244, 244, 238, 255 },
        red{ 200, 56, 44, 255 };
    const float u0 = r.m_x0, u1 = r.m_x1, v0 = r.m_y0, v1 = r.m_y1, w = r.width(), h = r.height();
    p.rect( u0, u1, v0, v1, 0, paper );
    const float sun = std::min( w * 0.22f, h * 0.14f );
    p.disc( u0 + w * 0.68f, v1 - sun * 1.4f, sun, sun, 16, 1, red );
    for ( int band = 0; band < 3; ++band )
    {
        const float v = v0 + h * ( 0.32f - 0.11f * static_cast<float>( band ) ), crest = h * 0.07f, one = w / 3.0f;
        const Color col = band % 2 ? mid : deep;
        p.rect( u0, u1, v0, v, 2 + band * 2, col );
        for ( int i = 0; i < 3; ++i )
        {
            const float a = u0 + one * static_cast<float>( i );
            p.tri( { a, v }, { a + one, v }, { a + one * 0.68f, v + crest }, 2 + band * 2, col );
            p.tri( { a + one * 0.5f, v + crest * 0.62f }, { a + one * 0.68f, v + crest }, { a + one * 0.75f, v + crest * 0.55f },
                   3 + band * 2, foam );
        }
    }
    for ( int i = 0; i < 2; ++i )
    {   // A crane: body, two wings, neck and a red crown.
        const float cu = u0 + w * ( i ? 0.66f : 0.36f ), cv = v0 + h * ( i ? 0.54f : 0.7f );
        const float s = std::min( w * 0.17f, h * 0.11f ) * ( i ? 0.75f : 1.0f );
        p.disc( cu, cv, s * 0.55f, s * 0.22f, 8, 8, foam );
        p.tri( { cu - s * 0.3f, cv }, { cu + s * 0.25f, cv }, { cu - s * 0.9f, cv + s * 0.95f }, 8, foam );
        p.tri( { cu - s * 0.15f, cv }, { cu + s * 0.35f, cv }, { cu + s * 0.3f, cv + s * 0.9f }, 8, foam );
        p.quad( { cu + s * 0.4f, cv }, { cu + s * 1.05f, cv + s * 0.22f }, { cu + s * 1.0f, cv + s * 0.32f },
                { cu + s * 0.4f, cv + s * 0.13f }, 9, foam );
        p.disc( cu + s * 1.05f, cv + s * 0.32f, s * 0.11f, s * 0.11f, 6, 10, red );
        p.tri( { cu - s * 0.5f, cv }, { cu - s * 1.1f, cv - s * 0.25f }, { cu - s * 0.45f, cv - s * 0.12f }, 9, deep );
        if ( i == 0 ) p.farRect( cu - s * 0.8f, cu + s, cv - s * 0.15f, cv + s * 0.5f, 1, foam );
    }
    p.farRect( u0, u1, v0, v1, 0, paper );
    p.farRect( u0, u1, v0, v0 + h * 0.3f, 1, deep );
    p.farRect( u0 + w * 0.68f - sun * 0.85f, u0 + w * 0.68f + sun * 0.85f, v1 - sun * 2.25f, v1 - sun * 0.55f, 1, red );
}

/**
 * @brief Ivy or creeper climbing from the foot, red in autumn; only on blank wall.
 * @param[in] p   the wall
 * @param[in] u0  the wall's left end
 * @param[in] u1  its right end
 * @param[in] top the highest it may climb
 */
void ivy( Painter &p, float u0, float u1, float top )
{
    const Color greens[3] = { { 56, 98, 46, 255 }, { 72, 116, 52, 255 }, { 46, 82, 42, 255 } };
    const Color reds[3] = { { 168, 52, 34, 255 }, { 196, 96, 36, 255 }, { 132, 34, 36, 255 } };
    const float turned = std::min( 1.0f, p.m_site.m_autumn * 1.3f );
    const float w = u1 - u0;
    float       highest = 0.0f;
    // A thick foot and three shoots that wander upwards; leaves as ragged clumps that overlap, thinning out.
    constexpr int Clumps = 50, Shoots = 3;
    float         shoot[Shoots], lean[Shoots], reach[Shoots];
    for ( int i = 0; i < Shoots; ++i )
    {
        shoot[i] = u0 + w * ( static_cast<float>( i ) + 0.2f + 0.6f * p.m_dice.unit() ) / static_cast<float>( Shoots );
        lean[i] = ( p.m_dice.unit() - 0.5f ) * w * 0.3f;
        reach[i] = top * ( 0.45f + 0.55f * p.m_dice.unit() );
    }
    for ( int n = 0; n < Clumps; ++n )
    {
        const int   i = n % Shoots;
        const float t = std::pow( p.m_dice.unit(), 1.35f );   // most of them low down
        const float v = 0.35f + t * reach[i];
        const float spread = 0.35f + 1.5f * ( 1.0f - t ) * ( 1.0f - t );
        const float size = ( 0.8f - 0.42f * t ) * ( 0.75f + 0.5f * p.m_dice.unit() );
        const float u = std::clamp( shoot[i] + lean[i] * t + ( p.m_dice.unit() - 0.5f ) * 2.0f * spread, u0,
                                    u1 );
        const size_t which = p.m_dice.next() % 3;
        Vector2      corner[6];
        for ( int k = 0; k < 6; ++k )
        {
            const float a = static_cast<float>( k ) * PI / 3.0f + static_cast<float>( n );
            const float r = size * ( 0.6f + 0.6f * p.m_dice.unit() );
            corner[k] = Vector2{ std::clamp( u + std::cos( a ) * r, u0, u1 ), std::max( 0.0f, v + std::sin( a ) * r ) };
        }
        if ( !p.free( std::max( u0, u - size * 1.2f ), std::min( u1, u + size * 1.2f ), std::max( 0.0f, v - size * 1.2f ), v + size * 1.2f, false ) ) continue;
        const Color leaf = lerpColor( greens[which], reds[which], turned );
        for ( int k = 1; k < 5; ++k ) p.tri( corner[0], corner[k], corner[k + 1], static_cast<int>( which ), leaf );
        highest = std::max( highest, v );
    }
    if ( highest <= 0.0f ) return;
    const Color body = lerpColor( greens[0], reds[0], turned );
    p.farRect( u0 + w * 0.1f, u1 - w * 0.1f, 0.0f, highest * 0.45f, 0, body );
    p.farRect( u0 + w * 0.25f, u1 - w * 0.3f, highest * 0.45f, highest * 0.75f, 0, body );
}

/**
 * @brief A garden on the wall: rows of planting in frames.
 * @param[in] p  the wall
 * @param[in] r  the upper wall in u and v
 */
void garden( Painter &p, const EndRect &r )
{
    static const Color Greens[5] = { { 58, 112, 54, 255 }, { 92, 140, 56, 255 }, { 40, 88, 52, 255 }, { 124, 156, 70, 255 },
                                     { 120, 70, 90, 255 } };
    const float u0 = r.m_x0 + 0.3f, u1 = r.m_x1 - 0.3f, v0 = r.m_y0, v1 = r.m_y1 - 0.3f, w = u1 - u0;
    const Color base{ 36, 70, 40, 255 };
    p.rect( u0, u1, v0, v1, 0, base );
    const int   across = std::clamp( static_cast<int>( w / 1.4f ), 2, 6 );
    const int   up = std::clamp( static_cast<int>( ( v1 - v0 ) / 1.3f ), 2, 9 );
    const float cw = w / static_cast<float>( across ), ch = ( v1 - v0 ) / static_cast<float>( up );
    for ( int row = 0; row < up; ++row )
        for ( int c = 0; c < across; ++c )
        {
            const size_t which = p.m_dice.next() % ( p.m_dice.unit() < 0.1f ? 5 : 4 );
            const float  cu = u0 + cw * ( static_cast<float>( c ) + 0.5f + 0.25f * ( p.m_dice.unit() - 0.5f ) );
            p.disc( cu, v0 + ch * ( static_cast<float>( row ) + 0.55f ), cw * 0.47f, ch * 0.43f, 5, 1 + ( row + c ) % 2,
                    Greens[which] );
        }
    for ( int row = 1; row < up; row += 2 )
        p.rect( u0, u1, v0 + ch * static_cast<float>( row ) - 0.05f, v0 + ch * static_cast<float>( row ) + 0.03f, 3, Metal );
    p.farRect( u0, u1, v0, v1, 0, base );
    p.farRect( u0, u0 + w * 0.55f, v0 + ( v1 - v0 ) * 0.2f, v0 + ( v1 - v0 ) * 0.45f, 1, Greens[1] );
    p.farRect( u0 + w * 0.3f, u1, v0 + ( v1 - v0 ) * 0.62f, v0 + ( v1 - v0 ) * 0.85f, 1, Greens[3] );
}

}   // namespace

bool EndFace::free( const EndRect &r, bool panes ) const
{
    const int c0 = static_cast<int>( std::floor( ( r.m_x0 - m_left ) / EndCell + 0.01f ) );
    const int c1 = static_cast<int>( std::ceil( ( r.m_x1 - m_left ) / EndCell - 0.01f ) );
    const int r0 = static_cast<int>( std::floor( r.m_y0 / EndCell + 0.01f ) );
    const int r1 = static_cast<int>( std::ceil( r.m_y1 / EndCell - 0.01f ) );
    if ( c0 < 0 || r0 < 0 || c1 > m_columns || r1 > m_rows || c1 <= c0 || r1 <= r0 ) return false;
    for ( int row = r0; row < r1; ++row )
        for ( int c = c0; c < c1; ++c )
        {
            const uint8_t cell = m_cells[static_cast<size_t>( row * m_columns + c )];
            if ( !( cell & EndWallCell ) || ( !panes && ( cell & EndPaneCell ) ) ) return false;
        }
    return true;
}

EndRect EndFace::largest( float from ) const
{
    EndRect          best;
    float            most = 0.0f;
    std::vector<int> tall( static_cast<size_t>( m_columns ), 0 );
    const int        first = std::max( 0, static_cast<int>( std::ceil( from / EndCell ) ) );
    for ( int row = first; row < m_rows; ++row )
    {
        for ( int c = 0; c < m_columns; ++c )
            tall[static_cast<size_t>( c )] =
                ( m_cells[static_cast<size_t>( row * m_columns + c )] & EndWallCell ) ? tall[static_cast<size_t>( c )] + 1 : 0;
        for ( int c = 0; c < m_columns; ++c )
        {
            int low = tall[static_cast<size_t>( c )];
            for ( int e = c; e < m_columns && low > 0; ++e )
            {
                low = std::min( low, tall[static_cast<size_t>( e )] );
                const float area = static_cast<float>( low * ( e - c + 1 ) );
                if ( area <= most ) continue;
                most = area;
                best = EndRect{ m_left + static_cast<float>( c ) * EndCell, m_left + static_cast<float>( e + 1 ) * EndCell,
                                static_cast<float>( row + 1 - low ) * EndCell, static_cast<float>( row + 1 ) * EndCell };
            }
        }
    }
    return best;
}

HouseEnds endsOf( const MeshBuilder &house )
{
    HouseEnds              out;
    const std::vector<Tri> tris = trianglesOf( house );
    out.m_end[0] = faceOf( tris, -1.0f );
    out.m_end[1] = faceOf( tris, 1.0f );
    // The front's windows above the ground floor tell where the storeys lie.
    std::vector<std::pair<float, float>> found;
    for ( const Tri &t : tris )
    {
        for ( const Vector3 &p : t.m_p ) out.m_top = std::max( out.m_top, p.y );
        if ( keyOf( t.m_colour ) != 2 || std::abs( t.m_n.x ) < 0.995f || t.m_p[0].x < 1.0f ) continue;
        const float y0 = std::min( { t.m_p[0].y, t.m_p[1].y, t.m_p[2].y } ), y1 = std::max( { t.m_p[0].y, t.m_p[1].y, t.m_p[2].y } );
        if ( y0 > 3.2f && y1 - y0 < 3.0f ) found.emplace_back( y0, y1 );
    }
    std::sort( found.begin(), found.end() );
    for ( const auto &row : found )
    {
        if ( !out.m_storeys.empty() && row.first < out.m_storeys.back().second + 0.4f )
            out.m_storeys.back().second = std::max( out.m_storeys.back().second, row.second );
        else
            out.m_storeys.push_back( row );
    }
    for ( const EndFace &f : out.m_end )
        out.m_front = std::max( out.m_front, f.m_left + static_cast<float>( f.m_columns ) * EndCell );
    return out;
}

std::vector<int> endKinds( const BiomeDef &place )
{
    const Walls &all = walls();
    const auto   at = all.m_places.find( &place );
    return at == all.m_places.end() ? std::vector<int>( KindWords.size(), 0 ) : at->second->m_weights;
}

int endWallErrors() { return walls().m_errors; }

Color endWallColour( Color c, const Color *keys, float bright )
{
    const int   which = keyOf( c );
    const float k = which < 0 ? 0.0f : static_cast<float>( which == 1 ? c.g : c.r ) / 250.0f;
    const Color raw = which < 0 || !keys ? c : tone( keys[which], k );
    return tone( raw, bright );
}

int wallRank( const BiomeDef &place )
{
    const auto &ranks = walls().m_ranks;
    const auto  it = ranks.find( &place );
    return it == ranks.end() ? 0 : it->second;
}

EndKindE buildEndWall( const HouseEnds &house, int end, const EndSite &site, MeshBuilder &near, MeshBuilder &far )
{
    const EndFace &face = house.m_end[end];
    if ( face.m_columns == 0 || !site.m_place || ( face.m_paned && house.m_top > EndTallest ) ) return EndKindE::COUNT;
    const Face   f{ near, site.m_origin, site.m_out };
    const float  sign = Vector3DotProduct( f.right(), site.m_front ) > 0.0f ? 1.0f : -1.0f;
    Painter      p{ f, Face{ far, site.m_origin, site.m_out }, site, face, sign, face.m_paned ? 0.075f : 0.02f,
               Dice{ hash64( site.m_seed ^ 0xE4D3A11ull ) }, near.triangleCount(), far.triangleCount() };
    const Walls &all = walls();
    const auto   at = all.m_places.find( site.m_place );
    if ( at == all.m_places.end() ) return EndKindE::COUNT;
    int total = 0;
    for ( int w : at->second->m_weights ) total += w;
    int      roll = static_cast<int>( p.m_dice.next() % static_cast<uint64_t>( std::max( 1, total ) ) );
    size_t   k = 0;
    while ( k + 1 < KindWords.size() && roll >= at->second->m_weights[k] ) roll -= at->second->m_weights[k++];
    EndKindE kind = static_cast<EndKindE>( k );
    // The whole face, and the largest piece of it above the ground floor.
    const float x0 = face.m_left, x1 = face.m_left + static_cast<float>( face.m_columns ) * EndCell;
    const float u0 = std::min( sign * x0, sign * x1 ), u1 = std::max( sign * x0, sign * x1 );
    const float from = static_cast<float>( face.m_rows ) * EndCell > 9.0f ? 3.5f : 0.6f;
    EndRect     upper = face.largest( from );
    upper.m_y1 = std::min( upper.m_y1, upper.m_y0 + 16.0f );
    const float a = sign * upper.m_x0, b = sign * upper.m_x1;
    const EndRect r{ std::min( a, b ), std::max( a, b ), upper.m_y0, upper.m_y1 };
    const bool  painted = kind != EndKindE::WINDOWS && kind != EndKindE::IVY;
    if ( painted && ( r.width() < 3.0f || r.height() < 2.5f ) ) kind = EndKindE::WINDOWS;
    if ( from > 1.0f || kind == EndKindE::WINDOWS ) groundFloor( p, u0, u1 );
    switch ( kind )
    {
    case EndKindE::WINDOWS: windows( p, house, u0, u1 ); break;
    case EndKindE::PLAIN: plain( p, r ); break;
    case EndKindE::GHOST: ghost( p, r ); break;
    case EndKindE::FIREWALL: firewall( p, r ); break;
    case EndKindE::ADVERT: advert( p, r ); break;
    case EndKindE::TILES: tiles( p, r ); break;
    case EndKindE::FLOWERS: flowers( p, r ); break;
    case EndKindE::STAIRS: stairs( p, r ); break;
    case EndKindE::FIGURES: figures( p, r ); break;
    case EndKindE::BOARD: board( p, r ); break;
    case EndKindE::WAVES: waves( p, r ); break;
    case EndKindE::IVY: ivy( p, u0, u1, std::min( 14.0f, static_cast<float>( face.m_rows ) * EndCell ) ); break;
    case EndKindE::GARDEN: garden( p, r ); break;
    case EndKindE::COUNT: break;
    }
    return kind;
}

}   // namespace sunstreak
