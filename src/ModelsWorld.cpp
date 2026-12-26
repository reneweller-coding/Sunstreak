/**
 * @file ModelsWorld.cpp
 * @brief The world tour's props: trees of every climate, landforms, regional houses and landmarks, boats, animals.
 *
 * Props with key colours (keyA/B/C) take their paint from the biome's rule, so one cottage serves Ireland and
 * Mexico; keyC marks windows that stay dark by day and glow where a night biome passes a warm colour. Fronts face +x
 * (FacingE::ROAD turns them to the road), boards face -z (FacingE::ALONG shows them to the driver).
 *
 * @author Rene Weller
 */
#include "Models.h"
#include "Where.h"

#include "Animals.h"
#include "Architecture.h"
#include "CarBody.h"
#include "Coachwork.h"

#include "Data.h"
#include "FieldDraw.h"
#include "Life.h"
#include "Riders.h"

#include "MathUtil.h"
#include "Rng.h"
#include "Rocks.h"
#include "Round.h"
#include "Trees.h"
#include "VectorFont.h"
#include "Vehicles.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <utility>

namespace sunstreak
{

namespace
{

/**
 * @brief Shorthand for an opaque colour.
 * @param[in] r  red
 * @param[in] g  green
 * @param[in] b  blue
 * @return the colour
 */
constexpr Color rgb( int r, int g, int b )
{
    return Color{ static_cast<unsigned char>( r ), static_cast<unsigned char>( g ), static_cast<unsigned char>( b ),
                  255 };
}

constexpr Mat Glow{ 1.0f, 0.0f };     ///< fully self-lit
constexpr Mat Lit{ 0.85f, 0.0f };     ///< a lit window (its colour decides how bright)
constexpr Mat Glass{ 0.0f, 0.95f };   ///< glass
constexpr Mat Shiny{ 0.0f, 0.6f };    ///< metal, glazed tiles
constexpr Mat Water{ 0.0f, 0.9f };    ///< wet

constexpr int MostFramed = 24;   ///< windows on a face up to which each has a frame of its own

/**
 * @brief Windows on one face: every one keyed (keyC), the unlit ones darker. A house's few have a pale frame and a bar
 *        down the middle; a block's many are bare panes.
 * @param[out] m        where the triangles go
 * @param[in]  origin   the face's lower left corner
 * @param[in]  across   unit vector along the face
 * @param[in]  out      the face's outward normal
 * @param[in]  width    face width
 * @param[in]  height   face height
 * @param[in]  seed     which windows are lit
 * @param[in]  lit      0..1 lit share
 * @param[in]  floor    storey height
 * @param[in]  first    sill of the lowest row
 */
void panes( MeshBuilder &m, Vector3 origin, Vector3 across, Vector3 out, float width, float height, uint64_t seed,
            float lit, float floor = 3.0f, float first = 1.0f )
{
    const int     cols = std::max( 1, static_cast<int>( width / 2.6f ) );
    const int     rows = std::max( 1, static_cast<int>( ( height - first - 0.4f ) / floor ) + 1 );
    const float   step = width / static_cast<float>( cols );
    const Vector3 lift = Vector3Add( origin, Vector3Scale( out, 0.05f ) );
    const bool    framed = cols * rows <= MostFramed && floor <= 4.5f;
    const Color   frame = rgb( 222, 218, 208 );
    for ( int r = 0; r < rows; ++r )
    {
        const float y0 = first + static_cast<float>( r ) * floor, y1 = y0 + std::min( 1.4f, floor * 0.5f );
        if ( y1 > height - 0.3f ) break;
        for ( int c = 0; c < cols; ++c )
        {
            const bool  on = hashFloat( seed, static_cast<uint64_t>( r * 131 + c ) ) < lit;
            const float x0 = step * ( static_cast<float>( c ) + 0.28f ),
                        x1 = step * ( static_cast<float>( c ) + 0.72f );
            auto        p = [&]( float x, float y )
            { return Vector3Add( lift, Vector3Add( Vector3Scale( across, x ), Vector3{ 0, y, 0 } ) ); };
            const Color glass = keyC( on ? 1.0f : 0.25f );
            const int   room = static_cast<int>( hash64( seed * 131 + static_cast<uint64_t>( r * 131 + c ) ) & 63 );
            if ( !framed )
            {
                m.pane( p( x0, y0 ), p( x1, y0 ), p( x1, y1 ), p( x0, y1 ), glass, on, room );
                continue;
            }
            // The frame lies between the wall and the two panes and shows round and between them.
            const Vector3 back = Vector3Scale( out, -0.025f );
            const float   mid = ( x0 + x1 ) * 0.5f, a0 = x0 - 0.1f, a1 = x1 + 0.1f, b0 = y0 - 0.14f, b1 = y1 + 0.1f;
            m.quad( Vector3Add( p( a0, b0 ), back ), Vector3Add( p( a1, b0 ), back ), Vector3Add( p( a1, b1 ), back ),
                    Vector3Add( p( a0, b1 ), back ), frame );
            // Both casements look into the same room.
            m.pane( p( x0, y0 ), p( mid - 0.035f, y0 ), p( mid - 0.035f, y1 ), p( x0, y1 ), glass, on, room, 0.0f, 0.5f );
            m.pane( p( mid + 0.035f, y0 ), p( x1, y0 ), p( x1, y1 ), p( mid + 0.035f, y1 ), glass, on, room, 0.5f, 1.0f );
        }
    }
}

/**
 * @brief A quad of a data shape that is one window (upright, window-sized, lit or glass) becomes a pane.
 * @param[out] m    where the triangles go
 * @param[in]  c    its corners: two at the sill and two at the head, in either order
 * @param[in]  col  its colour
 * @param[in]  mat  its material
 * @return false if it is no window (nothing was added)
 */
bool windowQuad( MeshBuilder &m, const Vector3 ( &c )[4], Color col, Mat mat )
{
    const bool lit = mat.m_emissive == Lit.m_emissive && mat.m_gloss == Lit.m_gloss;
    if ( !lit && !( mat.m_emissive == Glass.m_emissive && mat.m_gloss == Glass.m_gloss ) ) return false;
    if ( std::abs( c[0].y - c[1].y ) > 0.01f || std::abs( c[2].y - c[3].y ) > 0.01f ) return false;
    const float width = std::hypot( c[1].x - c[0].x, c[1].z - c[0].z ), height = std::abs( c[2].y - c[0].y );
    if ( width < 0.4f || width > 3.5f || height < 0.5f || height > 3.5f ) return false;
    const int room = static_cast<int>( hash64( static_cast<uint64_t>( std::abs( c[0].x * 131.0f + c[0].z * 977.0f ) ) * 31 +
                                               static_cast<uint64_t>( std::abs( c[0].y * 53.0f ) ) ) &
                                       63 );
    if ( c[0].y < c[2].y )
        m.pane( c[0], c[1], c[2], c[3], col, lit, room );
    else
        m.pane( c[3], c[2], c[1], c[0], col, lit, room );
    return true;
}

/**
 * @brief Windows on all four walls of a box standing on the ground.
 * @param[out] m       where the triangles go
 * @param[in]  c       the box's centre at ground level
 * @param[in]  hx      half its size along x
 * @param[in]  hz      half its size along z
 * @param[in]  height  its height
 * @param[in]  seed    which windows are lit
 * @param[in]  lit     lit share
 * @param[in]  floor   storey height
 * @param[in]  first   sill of the lowest row
 */
void boxPanes( MeshBuilder &m, Vector3 c, float hx, float hz, float height, uint64_t seed, float lit,
               float floor = 3.0f, float first = 1.0f )
{
    panes( m, Vector3{ c.x + hx, c.y, c.z - hz }, Vector3{ 0, 0, 1 }, Vector3{ 1, 0, 0 }, hz * 2.0f, height, seed, lit,
           floor, first );
    panes( m, Vector3{ c.x - hx, c.y, c.z + hz }, Vector3{ 0, 0, -1 }, Vector3{ -1, 0, 0 }, hz * 2.0f, height, seed + 1,
           lit, floor, first );
    panes( m, Vector3{ c.x - hx, c.y, c.z - hz }, Vector3{ 1, 0, 0 }, Vector3{ 0, 0, -1 }, hx * 2.0f, height, seed + 2,
           lit, floor, first );
    panes( m, Vector3{ c.x + hx, c.y, c.z + hz }, Vector3{ -1, 0, 0 }, Vector3{ 0, 0, 1 }, hx * 2.0f, height, seed + 3,
           lit, floor, first );
}

/**
 * @brief A gable roof with its ridge along z, and the gable walls under it.
 * @param[out] m     where the triangles go
 * @param[in]  c     centre of the roof's base (the top of the walls)
 * @param[in]  hx    half the walls' width
 * @param[in]  hz    half the walls' length
 * @param[in]  rise  ridge height above the base
 * @param[in]  over  overhang
 * @param[in]  roof  roof colour
 * @param[in]  wall  gable colour
 */
void gable( MeshBuilder &m, Vector3 c, float hx, float hz, float rise, float over, Color roof, Color wall )
{
    const float   x = hx + over, z = hz + over, y = c.y - over * rise / std::max( hx, 0.1f );
    const Vector3 e0 = { c.x - x, y, c.z - z }, e1 = { c.x + x, y, c.z - z }, e2 = { c.x + x, y, c.z + z },
                  e3 = { c.x - x, y, c.z + z };
    const Vector3 r0 = { c.x, c.y + rise, c.z - z }, r1 = { c.x, c.y + rise, c.z + z };
    m.quad( e0, r0, r1, e3, roof );
    m.quad( e1, e2, r1, r0, roof );
    m.tri( Vector3{ c.x - hx, c.y, c.z - hz }, Vector3{ c.x + hx, c.y, c.z - hz }, Vector3{ c.x, c.y + rise, c.z - hz },
           wall );
    m.tri( Vector3{ c.x - hx, c.y, c.z + hz }, Vector3{ c.x + hx, c.y, c.z + hz }, Vector3{ c.x, c.y + rise, c.z + hz },
           wall );
}

/**
 * @brief A hip roof (a frustum with a short ridge).
 * @param[out] m     where the triangles go
 * @param[in]  c     centre of its base
 * @param[in]  hx    half width
 * @param[in]  hz    half length
 * @param[in]  rise  height
 * @param[in]  over  overhang
 * @param[in]  roof  colour
 */
void hip( MeshBuilder &m, Vector3 c, float hx, float hz, float rise, float over, Color roof )
{
    m.taperedBox( c, Vector2{ hx + over, hz + over }, Vector3{ c.x, c.y + rise, c.z },
                  Vector2{ 0.05f, std::max( 0.05f, hz - hx ) }, roof );
}

/**
 * @brief A palm's crown of fronds.
 * @param[out] m      where the triangles go
 * @param[in]  top    where the fronds start
 * @param[in]  n      how many
 * @param[in]  len    their length
 * @param[in]  droop  how far the tips hang (m)
 * @param[in]  col    colour
 * @param[in]  phase  rotation
 */
void fronds( MeshBuilder &m, Vector3 top, int n, float len, float droop, Color col, float phase )
{
    for ( int i = 0; i < n; ++i )
    {
        const float   a = Tau * static_cast<float>( i ) / static_cast<float>( n ) + phase;
        const Vector3 d = { std::cos( a ), 0, std::sin( a ) }, s = { -d.z * 0.45f, 0, d.x * 0.45f };
        const Vector3 mid = { top.x + d.x * len * 0.5f, top.y + len * 0.18f, top.z + d.z * len * 0.5f };
        const Vector3 tip = { top.x + d.x * len, top.y - droop, top.z + d.z * len };
        m.tri( top, Vector3Add( mid, s ), mid, col );
        m.tri( top, mid, Vector3Subtract( mid, s ), paintShade( col, 0.85f ) );
        m.tri( Vector3Add( mid, s ), tip, mid, col );
        m.tri( mid, tip, Vector3Subtract( mid, s ), paintShade( col, 0.85f ) );
    }
}

/**
 * @brief Crenellations along the top of a wall.
 * @param[out] m    where the triangles go
 * @param[in]  a    one end of the wall's top centre line
 * @param[in]  b    the other end
 * @param[in]  w    wall half thickness
 * @param[in]  col  colour
 */
void merlons( MeshBuilder &m, Vector3 a, Vector3 b, float w, Color col )
{
    const float len = Vector3Distance( a, b );
    const int   n = std::max( 2, static_cast<int>( len / 1.4f ) );
    for ( int i = 0; i <= n; i += 2 )
    {
        const Vector3 p = Vector3Lerp( a, b, static_cast<float>( i ) / static_cast<float>( n ) );
        m.box( Vector3{ p.x, p.y + 0.45f, p.z }, Vector3{ w * 0.9f + 0.05f, 0.45f, w * 0.9f + 0.05f }, col );
    }
}

/**
 * @brief A colour of the shape language: RRGGBB, or A, B, C for the key colours, each with an optional ":shade".
 * @param[in]  word  the word
 * @param[out] ok    false if it is no colour
 * @return the colour
 */
Color shapeColor( const std::string &word, bool &ok )
{
    const size_t      colon = word.find( ':' );
    const std::string base = word.substr( 0, colon );
    const float       shade = colon == std::string::npos ? 1.0f : std::strtof( word.c_str() + colon + 1, nullptr );
    ok = true;
    if ( base == "A" ) return keyA( std::clamp( shade, 0.01f, 1.0f ) );
    if ( base == "B" ) return keyB( std::clamp( shade, 0.01f, 1.0f ) );
    if ( base == "C" ) return keyC( std::clamp( shade, 0.01f, 1.0f ) );
    char               *end = nullptr;
    const unsigned long v = std::strtoul( base.c_str(), &end, 16 );
    ok = base.size() == 6 && end && *end == 0;
    const Color c =
        rgb( static_cast<int>( v >> 16 ) & 255, static_cast<int>( v >> 8 ) & 255, static_cast<int>( v ) & 255 );
    return shade == 1.0f ? c : scaleColor( c, shade );
}

/**
 * @brief A material of the shape language.
 * @param[in]  word  glow, lit, glass, shiny or water
 * @param[out] mat   the material
 * @return false if it is none of them
 */
bool shapeMat( const std::string &word, Mat &mat )
{
    const std::pair<const char *, Mat> mats[] = {
        { "glow", Glow }, { "lit", Lit }, { "glass", Glass }, { "shiny", Shiny }, { "water", Water }
    };
    for ( const auto &[name, m] : mats )
        if ( word == name )
        {
            mat = m;
            return true;
        }
    return false;
}

namespace
{

/** @brief A car body built by `carbody`, kept to lay the lines after it onto its surface. */
struct DataCar
{
    float m_cell = 0.12f;   ///< the grid stripes are laid on the body with (m)
    std::vector<float> m_pos;   ///< its triangles, xyz per vertex (empty: the shape has no car)

    static constexpr int   Bins = 32;        ///< slices along the car the triangles are sorted into
    static constexpr float BinStep = 0.2f;   ///< how long one is
    std::vector<size_t>    m_bin[Bins];      ///< the triangles (their first float) that reach into each slice

    /**
     * @brief The slice a place along the car lies in.
     * @param[in] z  where
     * @return its number
     */
    static int bin( float z ) { return std::clamp( static_cast<int>( z / BinStep ) + Bins / 2, 0, Bins - 1 ); }

    /**
     * @brief Takes a car's triangles.
     * @param[in] pos  xyz per vertex
     */
    void take( const std::vector<float> &pos )
    {
        m_pos = pos;
        for ( std::vector<size_t> &b : m_bin ) b.clear();
        for ( size_t t = 0; t + 8 < m_pos.size(); t += 9 )
        {
            const float a = m_pos[t + 2], b = m_pos[t + 5], c = m_pos[t + 8];
            for ( int i = bin( std::min( { a, b, c } ) ); i <= bin( std::max( { a, b, c } ) ); ++i ) m_bin[i].push_back( t );
        }
    }

    /**
     * @brief The distance along a ray that runs straight along an axis to the first triangle.
     * @param[in] from  where it starts
     * @param[in] axis  0 across (x), 1 up (y)
     * @param[in] dir   +1 or -1
     * @return the distance, below 0 if it hits nothing
     */
    float hit( Vector3 from, int axis, float dir ) const
    {
        const float o[3] = { from.x, from.y, from.z };
        const int   u = axis == 0 ? 1 : 0, v = 2;
        float       best = -1.0f;
        Ray         ray{ from, { axis == 0 ? dir : 0.0f, axis == 1 ? dir : 0.0f, 0.0f } };
        for ( size_t t : m_bin[bin( from.z )] )
        {
            const float *p = &m_pos[t];
            if ( std::min( { p[u], p[u + 3], p[u + 6] } ) > o[u] || std::max( { p[u], p[u + 3], p[u + 6] } ) < o[u] ||
                 std::min( { p[v], p[v + 3], p[v + 6] } ) > o[v] || std::max( { p[v], p[v + 3], p[v + 6] } ) < o[v] )
                continue;
            const RayCollision c = GetRayCollisionTriangle( ray, { p[0], p[1], p[2] }, { p[3], p[4], p[5] },
                                                            { p[6], p[7], p[8] } );
            if ( c.hit && ( best < 0.0f || c.distance < best ) ) best = c.distance;
        }
        return best;
    }

    /**
     * @brief Lays a four-cornered patch onto the car, seen from a side or from above.
     * @param[out] mb    where the triangles go
     * @param[in]  c     the corners in turn: on a side only their y and z count, on top their x and z
     * @param[in]  axis  0 a flank, 1 bonnet or roof
     * @param[in]  side  the flank (+1 or -1); on top +1
     * @param[in]  lift  how far off the surface
     * @param[in]  col   its colour
     * @param[in]  mat   its material
     */
    void drape( MeshBuilder &mb, const Vector3 c[4], int axis, float side, float lift, Color col, Mat mat ) const
    {
        const int nu = std::clamp( static_cast<int>( std::ceil( Vector3Distance( c[0], c[1] ) / m_cell ) ), 1, 24 );
        const int nv = std::clamp( static_cast<int>( std::ceil( Vector3Distance( c[1], c[2] ) / m_cell ) ), 1, 24 );
        std::vector<Vector3> at;
        std::vector<char>    good;
        for ( int j = 0; j <= nv; ++j )
            for ( int i = 0; i <= nu; ++i )
            {
                const float fu = static_cast<float>( i ) / nu, fv = static_cast<float>( j ) / nv;
                Vector3     p = Vector3Lerp( Vector3Lerp( c[0], c[1], fu ), Vector3Lerp( c[3], c[2], fu ), fv );
                Vector3     from = p;
                ( axis == 0 ? from.x : from.y ) = side * 4.0f;
                const float d = hit( from, axis, -side );
                const float where = side * ( 4.0f - d ) + side * lift;
                ( axis == 0 ? p.x : p.y ) = where;
                at.push_back( p );
                // Through a wheel arch or past the end there is nothing to lie on.
                good.push_back( d >= 0.0f && ( axis == 0 ? std::abs( where ) > 0.6f : where > 0.55f ) );
            }
        for ( int j = 0; j < nv; ++j )
            for ( int i = 0; i < nu; ++i )
            {
                const int k = j * ( nu + 1 ) + i, l = k + nu + 1;
                if ( good[k] && good[k + 1] && good[l] && good[l + 1] )
                    mb.quad( at[k], at[k + 1], at[l + 1], at[l], col, mat );
            }
    }
};

/**
 * @brief The front of a lorry's cab: raked windscreen, side windows, grille, lamps and bumper.
 * @param[out] mb       where the triangles go
 * @param[in]  mid      the middle of the box it fills
 * @param[in]  half     half that box's size
 * @param[in]  col      its colour
 * @param[in]  windows  side windows per flank (1: the door's alone)
 * @param[in]  detail   how finely
 */
void cabFront( MeshBuilder &mb, Vector3 mid, Vector3 half, Color col, int windows, CarDetailE detail )
{
    const Color dark{ 34, 34, 38, 255 };
    const bool  far = detail == CarDetailE::FAR;
    const float z0 = mid.z - half.z, z1 = mid.z + half.z, yb = mid.y - half.y, top = mid.y + half.y;
    const float rake = std::min( 0.34f, half.z ), belt = top - std::min( 0.8f, half.y );
    const int   n = std::max( 1, windows );
    MeshBuilder cab;
    buildCabShell( cab, { 0.0f, mid.y, mid.z }, half, belt, top - 0.15f, rake * 0.8f, n,
                   n > 1 ? z0 + 0.18f : z1 - rake - 0.7f, col, detail );
    const float bow = std::min( 0.08f, half.x * 0.07f );
    // Grille, lamps, a bumper bent round the nose.
    if ( far )
        cab.box( { 0.0f, yb + 0.33f, z1 }, { half.x * 0.45f, 0.13f, 0.012f }, dark, Mat{ 0.0f, 0.75f } );
    else
        cab.roundBox( { 0.0f, yb + 0.33f, z1 - 0.022f }, { half.x * 0.45f, 0.13f, 0.035f }, 0.03f, dark, Mat{ 0.0f, 0.75f } );
    for ( float side : { -1.0f, 1.0f } )
    {
        const float x = side * half.x * 0.7f;
        const Vector3 at{ x, yb + 0.34f, bowed( z1, bow, x, half.x ) - 0.028f };
        if ( far )
            cab.box( at, { 0.12f, 0.08f, 0.045f }, Color{ 255, 246, 224, 255 }, Mat{ 0.7f, 0.3f } );
        else
            cab.roundBox( at, { 0.13f, 0.085f, 0.045f }, 0.04f, Color{ 255, 246, 224, 255 }, Mat{ 0.7f, 0.3f } );
    }
    // A bus (four windows or more) has its tail lamps here; a lorry's cab has its load behind it.
    for ( float side : { -1.0f, 1.0f } )
        if ( n >= 4 )
            cab.box( { side * half.x * 0.7f, yb + 0.34f, z0 + 0.012f }, { 0.11f, 0.07f, 0.032f }, Color{ 214, 40, 34, 255 },
                     Mat{ 0.5f, 0.3f } );
    if ( far )
    {
        cab.box( { 0.0f, yb + 0.07f, z1 - 0.06f }, { half.x * 1.012f, 0.09f, 0.11f }, dark );
        mb.append( cab, { mid.x, 0.0f, 0.0f }, 0.0f, 1.0f );
        return;
    }
    Shell bumper;
    bumper.m_front = std::min( 0.3f, half.x * 0.3f ), bumper.m_rear = 0.02f, bumper.m_bowFront = bow;
    const float a = z1 - 0.24f, b = z1 + 0.075f, h = half.x * 1.012f;
    bumper.m_levels = { { yb - 0.02f, a, b - 0.05f, h - 0.05f, dark, {} }, { yb + 0.03f, a, b, h, dark, {} },
                        { yb + 0.13f, a, b, h, dark, {} }, { yb + 0.17f, a, b - 0.04f, h - 0.04f, dark, {} } };
    buildShell( cab, bumper, detail );
    mb.append( cab, { mid.x, 0.0f, 0.0f }, 0.0f, 1.0f );
}

/**
 * @brief A boat's hull in the measures of the tapered box it replaces: a pointed bow to +z, a sheer line, a transom.
 * @param[out] mb      where the triangles go
 * @param[in]  bottom  the middle of its bottom
 * @param[in]  hb      half width and half length down there
 * @param[in]  top     the middle of its deck
 * @param[in]  ht      half width and half length of the deck
 * @param[in]  col     its colour
 * @param[in]  far     coarsely
 */
void buildHull( MeshBuilder &mb, Vector3 bottom, Vector2 hb, Vector3 top, Vector2 ht, Color col, bool far )
{
    const float sheer = std::min( 0.45f * ( top.y - bottom.y ), 0.11f * ht.y );
    const int   n = far ? 5 : 10;
    // Down one flank from the deck's edge to the keel: how far from the bottom's width to the deck's, and how high.
    // A round bilge, even where the sides stand upright.
    struct Turn
    {
        float m_out, m_width, m_up;
    };
    static const Turn fine[] = { { 1.0f, 1.0f, 1.0f },   { 1.0f, 0.97f, 0.86f }, { 0.99f, 0.84f, 0.55f },
                                 { 0.96f, 0.62f, 0.28f }, { 0.86f, 0.3f, 0.08f }, { 0.55f, 0.0f, -0.02f } };
    static const Turn coarse[] = { { 1.0f, 1.0f, 1.0f }, { 0.99f, 0.8f, 0.45f }, { 0.8f, 0.2f, 0.05f } };
    const Turn *turn = far ? coarse : fine;
    const int   m = far ? 3 : 6;
    std::vector<std::vector<Vector3>> rings;
    for ( int i = 0; i <= n; ++i )
    {
        const float u = 2.0f * static_cast<float>( i ) / static_cast<float>( n ) - 1.0f;
        // Narrower at the transom, drawn to a point at the stem.
        const float w = std::max( 0.03f, u < 0.0f ? 1.0f - 0.28f * u * u * u * u : 1.0f - std::pow( u, 2.4f ) );
        const float yt = top.y + sheer * u * u, yb = bottom.y + 0.35f * ( top.y - bottom.y ) * u * u * u * u;
        const float zt = top.z + ht.y * u, zb = bottom.z + hb.y * u * ( u > 0.0f ? 0.94f : 1.0f );
        const float tw = ht.x * w, bw = hb.x * w * w;
        auto point = [&]( const Turn &q, float side )
        {
            const float up = std::max( 0.0f, q.m_up );
            return Vector3{ lerpf( bottom.x, top.x, up ) + side * lerpf( bw, tw, q.m_width ) * q.m_out,
                            yb + ( yt - yb ) * q.m_up, lerpf( zb, zt, up ) };
        };
        std::vector<Vector3> ring{ point( turn[0], 1.0f ), { top.x, yt - 0.01f, zt } };
        for ( int k = 0; k < m; ++k ) ring.push_back( point( turn[k], -1.0f ) );
        ring.push_back( { bottom.x, yb - 0.06f, zb } );
        for ( int k = m - 1; k > 0; --k ) ring.push_back( point( turn[k], 1.0f ) );
        rings.push_back( std::move( ring ) );
    }
    mb.loft( rings, col, Mat{ 0.0f, 0.35f }, 50.0f );
}

/**
 * @brief The nose of a fast train: from the full section of the coach it draws down to its tip, its windscreen on top
 *        and a band along its side.
 * @param[out] mb     where the triangles go
 * @param[in]  base   the middle of the joint to the body, its y the section's middle
 * @param[in]  hw     half the width there
 * @param[in]  hh     half the height there
 * @param[in]  len    how long
 * @param[in]  body   its colour
 * @param[in]  glass  the windscreen's
 * @param[in]  band   the band's
 * @param[in]  far    coarsely
 */
void buildTrainNose( MeshBuilder &mb, Vector3 base, float hw, float hh, float len, Color body, Color glass, Color band,
                     bool far )
{
    const int                         n = far ? 5 : 12, seg = far ? 10 : 20;
    const float                       foot = base.y - hh;
    std::vector<std::vector<Vector3>> rings;
    for ( int i = 0; i <= n; ++i )
    {
        const float u = std::min( 0.985f, static_cast<float>( i ) / static_cast<float>( n ) );
        const float w = hw * std::sqrt( 1.0f - u * u * u ), h = std::max( 0.22f, hh * 2.0f * std::pow( 1.0f - u, 0.62f ) );
        std::vector<Vector3> ring;
        for ( int k = 0; k < seg; ++k )
        {
            // A rounded square: upright flanks, a round back.
            const float a = Tau * ( static_cast<float>( k ) + 0.5f ) / static_cast<float>( seg );
            const float c = std::cos( a ), s = std::sin( a );
            ring.push_back( { base.x + w * std::copysign( std::pow( std::abs( c ), 0.45f ), c ),
                              foot + h * 0.5f * ( 1.0f + std::copysign( std::pow( std::abs( s ), 0.55f ), s ) ),
                              base.z + len * u } );
        }
        rings.push_back( std::move( ring ) );
    }
    const size_t all = mb.vertexCount();
    for ( int r = 0; r < n; ++r )
        for ( int k = 0; k < seg; ++k )
        {
            const float a = Tau * ( static_cast<float>( k ) + 1.0f ) / static_cast<float>( seg );
            const float s = std::sin( a ), u = ( static_cast<float>( r ) + 0.5f ) / static_cast<float>( n );
            const bool  screen = s > 0.55f && u > 0.3f && u < 0.66f;
            const bool  stripe = s > -0.45f && s < -0.02f;
            mb.quad( rings[r][k], rings[r][( k + 1 ) % seg], rings[r + 1][( k + 1 ) % seg], rings[r + 1][k],
                     screen ? glass : stripe ? band : body, Mat{ 0.0f, screen ? 0.95f : 0.55f } );
        }
    mb.smoothNormals( all, 42.0f );
    Vector3 tip = { 0, 0, 0 };
    for ( const Vector3 &p : rings.back() ) tip = Vector3Add( tip, p );
    tip = Vector3Scale( tip, 1.0f / static_cast<float>( seg ) );
    tip.z += len * 0.012f;
    for ( int k = 0; k < seg; ++k ) mb.tri( tip, rings.back()[k], rings.back()[( k + 1 ) % seg], body, Mat{ 0.0f, 0.55f } );
}

/**
 * @brief The dark arch a wheel stands in, on a flat flank.
 * @param[out] mb    where the triangles go
 * @param[in]  at    the flank at the wheel's axle
 * @param[in]  side  -1 left, +1 right
 * @param[in]  r     the wheel's radius
 */
void wheelArch( MeshBuilder &mb, Vector3 at, float side, float r )
{
    const Color well{ 24, 24, 28, 255 }, lip{ 46, 46, 52, 255 };
    const Mat   dull{ 0.0f, 0.05f };
    const int   n = 12;
    for ( int i = 0; i < n; ++i )
    {
        auto p = [&]( int j, float rad, float out )
        {
            const float a = PI * static_cast<float>( j ) / static_cast<float>( n );
            return Vector3{ at.x + side * out, at.y + std::sin( a ) * rad, at.z + std::cos( a ) * rad };
        };
        mb.tri( { at.x + side * 0.030f, at.y, at.z }, p( i, r + 0.04f, 0.030f ), p( i + 1, r + 0.04f, 0.030f ), well, dull );
        mb.quad( p( i, r + 0.04f, 0.052f ), p( i + 1, r + 0.04f, 0.052f ), p( i + 1, r + 0.12f, 0.031f ),
                 p( i, r + 0.12f, 0.031f ), lip, dull );
    }
}

}   // namespace

/**
 * @brief A dome: a half sphere of stacked rings.
 * @param[out] m      where the triangles go
 * @param[in]  base   centre of its rim
 * @param[in]  r      radius
 * @param[in]  h      height
 * @param[in]  col    colour
 * @param[in]  mat    material
 * @param[in]     sides points round it
 */
void dome( MeshBuilder &m, Vector3 base, float r, float h, Color col, Mat mat, int sides = 16 )
{
    const int rings = std::clamp( sides / 4, 4, 7 );
    auto      at = [&]( int ring, int i, Vector3 &n )
    {
        const float up = 0.25f * Tau * static_cast<float>( ring ) / static_cast<float>( rings ),
                    round = Tau * static_cast<float>( i % sides ) / static_cast<float>( sides );
        const Vector3 d{ std::cos( up ) * std::cos( round ), std::sin( up ), std::cos( up ) * std::sin( round ) };
        n = Vector3Normalize( { d.x / std::max( 1e-3f, r ), d.y / std::max( 1e-3f, h ), d.z / std::max( 1e-3f, r ) } );
        return Vector3{ base.x + d.x * r, base.y + d.y * h, base.z + d.z * r };
    };
    for ( int k = 0; k < rings; ++k )
        for ( int i = 0; i < sides; ++i )
        {
            Vector3       na, nb, nc, nd;
            const Vector3 a = at( k, i, na ), b = at( k, i + 1, nb ), c = at( k + 1, i + 1, nc ), d = at( k + 1, i, nd );
            const Color   ring = k % 2 ? paintShade( col, 0.97f ) : col;
            m.triN( a, b, c, na, nb, nc, ring, mat );
            if ( k + 1 < rings ) m.triN( a, c, d, na, nc, nd, ring, mat );
        }
}

/**
 * @brief Reads the words of a `person` line after its place, its direction and its act.
 * @param[in]     w     the line's words
 * @param[in]     from  the first word to read
 * @param[in,out] s     the person
 * @param[out]    hands the words where a place for a hand starts
 * @return false if a word is none of these
 */
bool personWords( const std::vector<std::string> &w, size_t from, PersonSpec &s, std::vector<size_t> &hands )
{
    static const char *const tops[] = { "tshirt", "shirt", "jacket", "coat", "tunic", "sleeveless", "poncho" };
    static const char *const bottoms[] = { "trousers", "shorts", "skirt", "midiskirt", "longskirt", "wrap", "kilt" };
    static const char *const fulls[] = { "robe",      "widerobe", "kimono", "monk", "dress",
                                         "longdress", "hanbok",   "dirndl", "sari", "shuka" };
    static const char *const hats[] = { "cap",     "hat",   "cowboy",  "bowler",    "beret",    "conical",
                                        "straw",   "turban", "scarf",  "ushanka",   "chullo",   "fez",
                                        "kufi",    "keffiyeh", "beanie", "flatcap", "shaved",
                                        "hardhat" };
    static const char *const loads[] = { "bag", "backpack", "shopping", "basket", "bundle", "jar", "stick", "jerrycan",
                                         "camera", "tool", "pram", "dog" };
    static const std::pair<const char *, uint8_t> extras[] = { { "apron", ExtraApron }, { "sash", ExtraSash },
                                                               { "braces", ExtraBraces }, { "shawl", ExtraShawl },
                                                               { "vest", ExtraVest },   { "neckscarf", ExtraScarf } };
    bool   good = true;
    size_t i = from;
    auto   colour = [&]( Color &c )
    {
        bool ok = false;
        if ( i < w.size() ) c = shapeColor( w[i++], ok );
        good = good && ok;
    };
    auto number = [&]() { return i < w.size() ? std::strtof( w[i++].c_str(), nullptr ) : 0.0f; };
    // The kind that follows, as its place in a list counted from 1.
    auto kind = [&]( const char *const *names, size_t count )
    {
        const std::string word = i < w.size() ? w[i++] : std::string();
        for ( size_t k = 0; k < count; ++k )
            if ( word == names[k] ) return static_cast<int>( k ) + 1;
        good = false;
        return 0;
    };
    while ( i < w.size() )
    {
        const std::string word = w[i++];
        bool              extra = false;
        for ( const auto &e : extras )
            if ( word == e.first )
            {
                s.m_extras = static_cast<uint8_t>( s.m_extras | e.second );
                colour( s.m_accent );
                extra = true;
            }
        if ( extra ) continue;
        if ( word == "man" )
            s.m_female = false;
        else if ( word == "woman" )
            s.m_female = true;
        else if ( word == "child" )
            s.m_child = true, s.m_scale *= 0.72f;
        else if ( word == "elder" )
            s.m_old = true;
        else if ( word == "long" )
            s.m_longHair = true;
        else if ( word == "uniform" )
            s.m_uniform = true;
        else if ( word == "skin" )
            colour( s.m_skin );
        else if ( word == "hair" )
            colour( s.m_hair );
        else if ( word == "shoe" )
            colour( s.m_shoe );
        else if ( word == "helmet" )
            colour( s.m_helmet );
        else if ( word == "statue" )
            colour( s.m_statue );
        else if ( word == "top" )
        {
            s.m_top = static_cast<TopE>( kind( tops, std::size( tops ) ) );
            colour( s.m_topColor );
        }
        else if ( word == "bottom" )
        {
            s.m_bottom = static_cast<BottomE>( kind( bottoms, std::size( bottoms ) ) );
            colour( s.m_bottomColor );
        }
        else if ( word == "full" )
        {
            s.m_full = static_cast<FullE>( kind( fulls, std::size( fulls ) ) );
            colour( s.m_topColor );
            s.m_bottomColor = s.m_topColor;
        }
        else if ( word == "hat" )
        {
            s.m_head = static_cast<HeadE>( kind( hats, std::size( hats ) ) );
            colour( s.m_headColor );
        }
        else if ( word == "carry" )
            s.m_carry = static_cast<CarryE>( kind( loads, std::size( loads ) ) );
        else if ( word == "seat" )
            s.m_seat = number();
        else if ( word == "lean" )
            s.m_lean = number() * Tau / 360.0f;
        else if ( word == "scale" )
            s.m_scale *= number();
        else if ( word == "hand" && i + 3 <= w.size() && hands.size() < 2 )
        {
            hands.push_back( i );
            i += 3;
        }
        else
            good = false;
    }
    return good;
}

/**
 * @brief Reads the line of a `rock`, `cliff` or `dune`: x y z W H D COLOUR, then its words.
 * @param[in]  w     the line's words, the material taken off
 * @param[out] s     what it says (its place and size are the line's own numbers; its seed, unless one is named, is their
 *                   hash)
 * @return false if a word is unknown, a colour or a number is missing
 */
bool rockWords( const std::vector<std::string> &w, RockSpec &s )
{
    if ( w.size() < 8 ) return false;
    auto number = [&]( size_t i ) { return std::strtof( w[i].c_str(), nullptr ); };
    s.m_at = { number( 1 ), number( 2 ), number( 3 ) };
    s.m_size = { number( 4 ), number( 5 ), number( 6 ) };
    bool good = s.m_size.x > 0.0f && s.m_size.y > 0.0f && s.m_size.z > 0.0f, ok = false;
    s.m_col = shapeColor( w[7], ok );
    good = good && ok;
    const bool dune = w[0] == "dune";
    s.m_second = scaleColor( s.m_col, dune ? 0.74f : 0.88f );
    if ( s.m_col.r == 1 || s.m_col.g == 1 || s.m_col.b == 1 ) s.m_second = s.m_col;   // a key colour stays itself
    s.m_seed = 17;
    for ( size_t i = 1; i <= 6; ++i )
        s.m_seed = hash64( s.m_seed * 31 + static_cast<uint64_t>( static_cast<int64_t>( std::lround( number( i ) * 100.0f ) ) ) );
    for ( size_t i = 8; i < w.size() && good; ++i )
    {
        const std::string &word = w[i];
        const size_t       takes = word == "notch" ? 3 : 1;
        if ( i + takes >= w.size() ) return false;
        if ( word == "c2" || ( word == "top" && !dune ) )
        {
            const Color c = shapeColor( w[i + 1], ok );
            good = ok;
            ( word == "c2" ? s.m_second : s.m_top ) = c;
        }
        else if ( word == "seed" )
            s.m_seed = std::strtoull( w[i + 1].c_str(), nullptr, 10 );
        else if ( word == "strata" && !dune )
            s.m_strata = static_cast<int>( number( i + 1 ) );
        else if ( word == "table" && !dune )
            s.m_table = number( i + 1 );
        else if ( word == "rough" && !dune )
            s.m_rough = number( i + 1 );
        else if ( word == "notch" && w[0] == "cliff" )
        {
            s.m_notchAt = number( i + 1 );
            s.m_notchWide = number( i + 2 );
            s.m_notchHigh = number( i + 3 );
        }
        else
            good = false;
        i += takes;
    }
    return good;
}

}   // namespace

namespace
{

/**
 * @brief Whose people and machines a shape shows.
 * @param[in] country  the shape's country (may be empty or none)
 * @return its part of the world, North America where it names none
 */
FleetE shapeFleet( const std::string &country )
{
    return !country.empty() && countryIndex( country.c_str() ) >= 0
               ? static_cast<FleetE>( countryInfo( country.c_str() ).m_fleet )
               : FleetE::NORTH_AMERICA;
}

/**
 * @brief A motorcycle left on its side stand (`moto`): leaning to the rider's left, and from afar no more than its two
 *        wheels and its tank.
 * @param[in,out] out    the shape
 * @param[in]     ride   which machine
 * @param[in]     at     where its wheels touch the ground
 * @param[in]     yaw    rad: the way it faces (headingForward())
 */
void parkMotorcycle( MeshBuilder &out, const Ride &ride, Vector3 at, float yaw )
{
    constexpr float Lean = 0.17f;   // rad: as far as a side stand lets it
    const float     c = std::cos( Lean ), s = std::sin( Lean );
    MeshBuilder     upright, near, far;
    buildRide( upright, ride, CarDetailE::NEAR, false );
    near.appendBasis( upright, { c, s, 0.0f }, { -s, c, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 0.0f, 0.0f, 0.0f } );
    const Color steel{ 70, 72, 78, 255 }, rubber{ 26, 26, 28, 255 };
    roundRod( near, { -0.11f, 0.30f, -0.05f }, { -0.36f, 0.012f, 0.04f }, 0.016f, 6, steel );
    near.roundBox( { -0.36f, 0.008f, 0.04f }, { 0.035f, 0.008f, 0.045f }, 0.008f, steel );
    const float wheel = twoShape( ride.m_kind ).m_length * 0.34f;
    for ( float z : { -wheel, wheel } )
        ringOf( far, { -0.05f, 0.30f, z }, { 0.0f, 0.0f, 1.0f }, { -s, c, 0.0f }, 0.23f, 0.07f, 8, 3, rubber );
    far.ball( { -0.12f, 0.66f, 0.0f }, { 0.13f, 0.17f, wheel }, ride.m_paint, 0 );
    MeshBuilder placedNear, placedFar;
    placedNear.append( near, at, yaw, 1.0f );
    placedFar.append( far, at, yaw, 1.0f );
    out.stood( placedNear, placedFar );
}

/**
 * @brief A rocker standing by (`rocker`): the arms crossed, the thumbs in the belt or a mug in the hand, by the number.
 * @param[in,out] out     the shape
 * @param[in]     fleet   whose people
 * @param[in]     which   which of them
 * @param[in]     at      where the feet are
 * @param[in]     yaw     rad: the way they face (headingForward())
 * @param[in]     detail  how finely
 */
void buildRocker( MeshBuilder &out, FleetE fleet, uint64_t which, Vector3 at, float yaw, FigureDetailE detail )
{
    const Look look = rockerLook( fleet, hash64( which ) );
    PersonSpec who;
    who.m_key = hash64( which + 41 );
    who.m_pos = at;
    who.m_yaw = yaw;
    who.m_look = &look;
    who.m_female = look.m_female;
    // A place in front of them, from their own frame (+z the way they face).
    const Vector3 fwd = headingForward( yaw ), side{ fwd.z, 0.0f, -fwd.x };
    auto          own = [&]( float x, float y, float z )
    { return Vector3{ at.x + side.x * x + fwd.x * z, at.y + y, at.z + side.z * x + fwd.z * z }; };
    switch ( which % 3 )
    {
    case 0: who.m_act = ActE::WATCH; break;
    case 1: who.m_hands = { own( -0.12f, 1.0f, 0.13f ), own( 0.12f, 1.0f, 0.13f ) }; break;
    default:
        who.m_hands = { own( 0.2f, 1.12f, 0.27f ) };
        who.m_mug = true;
    }
    buildPerson( out, who, detail );
}

}   // namespace

bool drapedShape( const DataShape &shape )
{
    for ( std::string_view line : shape.m_lines )
        if ( line == "drape" ) return true;
    return false;
}

namespace
{

/**
 * @brief Whether a shape is a house of a closed row (data/architecture.txt).
 * @param[in] name  the shape's name
 * @return true if a line of a town's architecture names it
 */
bool buildingShape( const std::string &name )
{
    static std::mutex            lock;
    static std::set<std::string> houses;
    static int                   generation = -1;
    const std::lock_guard<std::mutex> hold( lock );
    if ( generation != dataGeneration() )
    {
        generation = dataGeneration();
        houses.clear();
        for ( const BuildingStyle *style : buildingStyles() )
            for ( const auto &which : style->m_shapes ) houses.insert( landmarkName( which.first ) );
    }
    return houses.count( name ) > 0;
}

}   // namespace

bool vehicleShape( const DataShape &shape )
{
    for ( std::string_view line : shape.m_lines )
        for ( const char *word : { "carbody ", "cabfront ", "vehicle", "car ", "busbody ", "bonnet ", "scooter ",
                                   "motorbike ", "bicycle ", "wheel ", "tyre ", "hull ", "trainnose ", "coach " } )
            if ( line.rfind( word, 0 ) == 0 ) return true;
    return false;
}

int buildDataShape( MeshBuilder &base, const DataShape &shape, std::vector<PartModel> *parts, bool rounded,
                    bool driven )
{
    // A vehicle standing in the scenery (it is built with its parts) is a vehicle still: round boxes and wheels.
    const bool scenery = parts != nullptr && !rounded;
    rounded = rounded || ( scenery && vehicleShape( shape ) );
    // Close by, round things get the sides their size asks for (Round.h). In the scenery the form from afar keeps what
    // the data wrote (stood()); a vehicle's far form is a build of its own.
    const bool   fine = rounded || scenery, split = scenery && !vehicleShape( shape );
    // A house of a closed row keeps the sides it was written with (there are many of them and each fills its lot to
    // the centimetre); its round things are only shaded round.
    const bool   house = buildingShape( shape.m_name );
    MeshBuilder *into = &base;   // where the primitives go: the shape, or the part being described
    bool         inPart = false;
    int      errors = 0;
    Vector3  origin = { 0, 0, 0 };
    int      repeat = 1, ring = 0, ringAxis = 0;   // ringAxis 1: about y (ring), 2: about x (vring)
    Vector3  step = { 0, 0, 0 };
    float    ringRadius = 0.0f, ringPhase = 0.0f;
    bool     mirrorZ = false, mirrorX = false;
    uint64_t seed = 0;
    std::map<std::string, int> clones;   // how many persons each wording has dressed
    DataCar  car;            // after `carbody`
    if ( driven ) car.m_cell = rounded ? 0.3f : 1.2f;
    float    flank = 0.0f;   // after `cabfront`: the half width of the widest box
    Vector3  cab = { 0, 0, 0 };   // the cab: its half width, rear and front z
    Vector3  keel{};              // after `hull`: the middle of its deck
    Vector2  deck{ -1.0f, -1.0f }; // and half its width and length
    float    shell = 0.0f;        // after `busbody`: its half width
    Color    shellCol{};          // and its colour (the pillars of its windows)
    for ( char ch : shape.m_name ) seed = hash64( seed * 131 + static_cast<unsigned char>( ch ) );
    // Where its people are from: one of the places of its "home" line, always the same one.
    std::string homeCountry, homeRegion;
    if ( !shape.m_homes.empty() )
    {
        const std::vector<std::string> fields = splitLine( shape.m_homes.front(), '|' );
        const std::vector<WhereWord> words = fields.empty() ? std::vector<WhereWord>() : whereWords( fields.front() );
        if ( !words.empty() )
        {   // A country or a region says where they are from; any other word says nothing of them.
            const WhereWord &word = words[seed % words.size()];
            const size_t     slash = word.m_name.find( '/' );
            if ( word.m_kind == WhereKindE::COUNTRY )
                homeCountry = word.m_name;
            else if ( word.m_kind == WhereKindE::REGION && slash != std::string::npos )
            {
                homeCountry = word.m_name.substr( 0, slash );
                homeRegion = word.m_name.substr( slash + 1 );
            }
            else
            {
                homeCountry = word.m_kind == WhereKindE::FLEET ? "fleet" : "place";
                homeRegion = word.m_name;
            }
        }
    }
    const bool vehicle = vehicleShape( shape );
    // Three animals or more are a herd: lighter, and each a little different.
    int animals = 0;
    for ( std::string_view line : shape.m_lines ) animals += line.rfind( "animal ", 0 ) == 0 ? 1 : 0;
    // The great crowns: green balls more than 3 m wide that stand free of the ground.
    int greatCrowns = 0;
    for ( std::string_view line : shape.m_lines )
    {
        const std::vector<std::string> w = splitLine( std::string( line ), ' ' );
        if ( w.size() < 8 || w[0] != "blob" ) continue;
        auto f = [&]( size_t i ) { return std::strtof( w[i].c_str(), nullptr ); };
        greatCrowns += std::max( { f( 4 ), f( 5 ), f( 6 ) } ) > 3.0f && f( 2 ) - f( 5 ) > 0.8f ? 1 : 0;
    }
    for ( std::string_view text : shape.m_lines )
    {
        const std::string        line( text );
        std::vector<std::string> w = splitLine( line, ' ' );
        const std::string        op = w.front();
        // Numbers first, then a colour or two, then a material.
        Mat mat{};
        if ( w.size() > 1 && shapeMat( w.back(), mat ) ) w.pop_back();
        bool plain = false;   // a blob that is no foliage, whatever its green
        if ( op == "blob" && w.back() == "plain" ) plain = true, w.pop_back();
        bool leafy = false;   // a blob that is foliage or blossom, whatever its colour
        if ( op == "blob" && w.back() == "leafy" ) leafy = true, w.pop_back();
        // "facet" after a round thing: its corners are meant (an octagonal minaret, a font).
        bool facet = false;
        if ( ( op == "cyl" || op == "spire" || op == "tube" || op == "dome" || op == "hoop" || op == "halo" ) && w.back() == "facet" )
            facet = true, w.pop_back();
        // One round primitive: finely close by, where that pays, and as written from afar.
        auto finely = [&]( float across, float tall, int written, const std::function<void( MeshBuilder &, int )> &build )
        {
            const int sides = fine && !facet && !house ? roundSides( 0.5f * across, written ) : written;
            if ( sides == written || !split )
            {
                build( *into, sides );
                return;
            }
            MeshBuilder close, lite;
            build( close, sides );
            // (what is smaller than this is not drawn from afar at all: MeshBuilder::simplified())
            if ( std::max( tall, across * std::sin( 0.5f * Tau / static_cast<float>( written ) ) ) >= 0.3f ) build( lite, written );
            into->stood( close, lite );
        };
        // A cylinder or a cone: smooth round it, unless it is written with corners.
        auto drum = [&]( Vector3 at, float rb, float rt, float h, int written, Color c )
        {
            const bool smooth = fine && !facet && written > FacetsMost;
            // A sunshade: a flat cone high on its pole keeps its panels, their edges curved.
            if ( smooth && !house && written <= 12 && rt < 0.12f * rb && h < 0.5f * rb && rb >= 0.55f && rb <= 1.9f && at.y > 1.3f && at.y < 3.4f )
            {
                sunshade( *into, at, rb, h, written, c, mat );
                return;
            }
            finely( 2.0f * std::max( rb, rt ), h, written,
                    [&]( MeshBuilder &m, int sides )
                    {
                        if ( smooth )
                            roundCylinder( m, at, rb, rt, h, sides, c, mat );
                        else
                            m.cylinder( at, rb, rt, h, sides, c, mat );
                    } );
        };
        auto f = [&]( size_t i ) { return i < w.size() ? std::strtof( w[i].c_str(), nullptr ) : 0.0f; };
        auto need = [&]( size_t n )
        {
            if ( w.size() >= n ) return true;
            ++errors;
            return false;
        };
        auto col = [&]( size_t i )
        {
            bool        ok = false;
            const Color c = i < w.size() ? shapeColor( w[i], ok ) : rgb( 255, 0, 255 );
            if ( !ok ) ++errors;
            if ( inPart && parts && i < w.size() && ( w[i][0] == 'A' || w[i][0] == 'B' || w[i][0] == 'C' ) &&
                 ( w[i].size() == 1 || w[i][1] == ':' ) )
                parts->back().m_keyed = true;
            return c;
        };
        if ( op == "vehicle" || op == "drape" ) continue;   // only says what the shape is (vehicleShape(), drapedShape())
        if ( op == "from" && need( 2 ) )
        {   // from COUNTRY: whose people and machines the lines after it are (a shape a place puts there has no home)
            homeCountry = w[1];
            for ( size_t i = 2; i < w.size(); ++i ) homeCountry += " " + w[i];
            homeRegion.clear();
            if ( countryIndex( homeCountry.c_str() ) < 0 ) ++errors;
            continue;
        }
        if ( op == "from" ) continue;
        TwoE parked = TwoE::CHOPPER;
        if ( op == "moto" )
        {
            if ( !need( 6 ) ) continue;
            if ( !twoNamed( w[5], parked ) )
            {
                ++errors;
                continue;
            }
        }
        if ( op == "rocker" && !need( 5 ) ) continue;
        PersonSpec          who;
        std::vector<size_t> hands;
        float               whoYaw = 0.0f;
        if ( op == "person" )
        {
            if ( !need( 6 ) ) continue;
            whoYaw = f( 4 );
            size_t act = 0;
            while ( act < std::size( ActNames ) && w[5] != ActNames[act] ) ++act;
            if ( act == std::size( ActNames ) || !personWords( w, 6, who, hands ) )
            {
                ++errors;
                continue;
            }
            who.m_act = static_cast<ActE>( act );
        }
        AnimalSpec beast;
        float      beastYaw = 0.0f;
        if ( op == "animal" )
        {
            if ( !need( 7 ) ) continue;
            beast.m_kind = w[1];
            beastYaw = f( 5 );
            size_t pose = 0;
            while ( pose < std::size( AnimalPoseNames ) && w[6] != AnimalPoseNames[pose] ) ++pose;
            auto colour = []( const std::string &word, Color &c )
            {
                bool        ok = false;
                const Color read = shapeColor( word, ok );
                if ( ok ) c = read;
                return ok;
            };
            if ( pose == std::size( AnimalPoseNames ) || !animalKnown( beast.m_kind ) || !animalWords( w, 7, beast, colour ) )
            {
                ++errors;
                continue;
            }
            beast.m_pose = static_cast<AnimalPoseE>( pose );
            beast.m_mat = mat;
        }
        RockSpec rock;
        if ( op == "rock" || op == "cliff" || op == "dune" )
        {
            if ( !rockWords( w, rock ) )
            {
                ++errors;
                continue;
            }
            rock.m_mat = mat;
        }
        if ( op == "at" && need( 4 ) )
        {
            origin = { f( 1 ), f( 2 ), f( 3 ) };
            continue;
        }
        if ( op == "part" && need( 9 ) )
        {   // part turn|nod|swing PX PY PZ AX AY AZ AMOUNT [PERIOD] [wind]: what follows (up to end) moves about the pivot
            PartModel p;
            if ( w[1] == "turn" )
                p.m_move = MoveE::TURN;
            else if ( w[1] == "nod" )
                p.m_move = MoveE::NOD;
            else if ( w[1] == "swing" )
                p.m_move = MoveE::SWING;
            else
                ++errors;
            p.m_pivot = Vector3Add( Vector3{ f( 2 ), f( 3 ), f( 4 ) }, origin );
            const Vector3 axis = { f( 5 ), f( 6 ), f( 7 ) };
            p.m_axis = Vector3Length( axis ) > 1e-4f ? Vector3Normalize( axis ) : Vector3{ 0, 1, 0 };
            p.m_amount = p.m_move == MoveE::TURN ? f( 8 ) * Tau / 60.0f : f( 8 ) * Tau / 360.0f;
            p.m_period = std::max( 0.2f, p.m_move == MoveE::TURN ? 1.0f : f( 9 ) );
            for ( const std::string &word : w ) p.m_wind = p.m_wind || word == "wind";
            if ( inPart ) ++errors;
            inPart = true;
            if ( parts )
            {
                parts->push_back( std::move( p ) );
                into = &parts->back().m_mesh;
            }
            continue;
        }
        // carbody also takes the kinds buildRoadsideModel() knows: a whole vehicle at the origin, nothing laid onto it.
        if ( op == "carbody" && need( 3 ) && w[1] != "hatch" && w[1] != "saloon" && w[1] != "estate" && w[1] != "van" &&
             w[1] != "beetle" )
        {
            const CarDetailE detail = scenery ? CarDetailE::PARKED : rounded ? CarDetailE::NEAR : CarDetailE::FAR;
            MeshBuilder      model;
            if ( !buildRoadsideModel( model, w[1], col( 2 ), w.size() > 3 ? col( 3 ) : Color{ 0, 0, 0, 0 }, detail ) )
                ++errors;
            into->append( model, origin, 0.0f, 1.0f );
            continue;
        }
        if ( op == "carbody" && need( 3 ) )
        {   // carbody hatch|saloon|estate|van|beetle COLOUR [ROOF]: a car in the place of body, greenhouse, lamps, wheels
            const CarShape form = w[1] == "hatch"    ? hatchShape()
                                  : w[1] == "estate" ? estateShape()
                                  : w[1] == "van"    ? vanShape()
                                  : w[1] == "beetle" ? beetleShape()
                                                     : saloonShape();
            bool  ok = false;
            Dress dress;
            const Color paint = shapeColor( w[2], ok );
            if ( !ok ) ++errors;
            if ( w.size() > 3 )
            {
                dress.m_cabin = shapeColor( w[3], ok );
                if ( !ok ) ++errors;
            }
            const CarDetailE detail = scenery ? CarDetailE::PARKED : rounded ? CarDetailE::NEAR : CarDetailE::FAR;
            MeshBuilder      body;
            buildCar( body, form, paint, detail, dress, false );
            car.take( body.positions() );
            into->append( body, origin, 0.0f, 1.0f );
            const float track = form.m_track > 0.0f ? form.m_track
                                                    : form.m_body[form.m_body.size() / 2].m_hw - 0.155f;
            for ( float z : { form.m_wheelFront, form.m_wheelRear } )
                for ( float side : { -1.0f, 1.0f } )
                    placeWheel( *into, Vector3Add( origin, { side * track, form.m_wheelR, z } ), form.m_wheelR,
                                Color{ 170, 172, 178, 255 }, rounded && !scenery ? ( driven ? 1 : 2 ) : 0, 0.27f, form.m_spokes,
                                scenery ? 10 : 0 );
            continue;
        }
        if ( op == "end" )
        {
            if ( !inPart ) ++errors;
            inPart = false;
            into = &base;
            continue;
        }
        if ( op == "repeat" && need( 5 ) )
        {
            repeat = std::max( 1, static_cast<int>( f( 1 ) ) );
            step = { f( 2 ), f( 3 ), f( 4 ) };
            continue;
        }
        if ( ( op == "ring" || op == "vring" ) && need( 3 ) )
        {
            ring = std::max( 1, static_cast<int>( f( 1 ) ) );
            ringAxis = op == "ring" ? 1 : 2;
            ringRadius = f( 2 );
            ringPhase = f( 3 ) * Tau / 360.0f;
            continue;
        }
        if ( op == "mirror" || op == "mirrorx" )
        {
            ( op == "mirror" ? mirrorZ : mirrorX ) = true;
            continue;
        }
        if ( op == "at" || op == "repeat" || op == "ring" || op == "vring" || op == "part" ) continue;
        if ( op == "load" && need( 5 ) )
        {   // load box|basket|crate|flowers x y z: what a two-wheeler carries, which tumbles off in a crash
            const LoadE kind = loadKind( w[1] );
            if ( kind == LoadE::NONE ) ++errors;
            buildLoad( *into, kind, Vector3{ f( 2 ), f( 3 ), f( 4 ) } );
            continue;
        }
        if ( op == "coach" && need( 8 ) )
        {   // coach HW LENGTH HEIGHT NOSE WHEEL PAINT ROOF [BAND [old|slope|high]]: a whole minibus or bus at the origin
            const CarDetailE detail = scenery ? CarDetailE::PARKED : rounded ? CarDetailE::NEAR : CarDetailE::FAR;
            const Color      paint = col( 6 ), top = col( 7 ), band = w.size() > 8 ? col( 8 ) : top;
            CoachE           style = CoachE::FLAT;
            if ( w.size() > 9 )
            {
                style = w[9] == "old" ? CoachE::OLD : w[9] == "slope" ? CoachE::SLOPE : CoachE::HIGH;
                if ( style == CoachE::HIGH && w[9] != "high" ) ++errors;
            }
            MeshBuilder      model;
            buildCoach( model, f( 1 ), f( 2 ), f( 3 ), f( 4 ), f( 5 ), paint, top, band,
                        !homeCountry.empty() && countryInfo( homeCountry.c_str() ).m_left, style, detail );
            into->append( model, origin, 0.0f, 1.0f );
            continue;
        }

        // The copies this line makes: repeated, turned round a ring (its points pushed out by the radius, then turned
        // about the origin), mirrored.
        struct Copy
        {
            Vector3 m_off;      ///< repeat offset
            float   m_angle;    ///< ring angle
            int     m_mirror;   ///< 1 z, 2 x, 3 both
        };
        std::vector<Copy> copies;
        const int         n = ring > 0 ? ring : repeat;
        for ( int k = 0; k < n; ++k )
        {
            const float   a = ringPhase + Tau * static_cast<float>( k ) / static_cast<float>( std::max( 1, ring ) );
            const Vector3 off = ring > 0 ? Vector3{ 0, 0, 0 } : Vector3Scale( step, static_cast<float>( k ) );
            copies.push_back( { off, a, 0 } );
            if ( mirrorZ ) copies.push_back( { off, a, 1 } );
            if ( mirrorX ) copies.push_back( { off, a, 2 } );
            if ( mirrorZ && mirrorX ) copies.push_back( { off, a, 3 } );
        }
        const int   axis = ring > 0 ? ringAxis : 0;
        const float radius = ringRadius;
        repeat = 1;
        ring = 0;
        mirrorZ = mirrorX = false;
        for ( const Copy &copy : copies )
        {
            const Vector3 off = copy.m_off;
            const int     mirror = copy.m_mirror;
            auto          p = [&]( size_t i )
            {
                Vector3     v = { f( i ), f( i + 1 ), f( i + 2 ) };
                const float cs = std::cos( copy.m_angle ), sn = std::sin( copy.m_angle );
                if ( axis == 1 )
                {
                    v.x += radius;
                    v = Vector3{ v.x * cs - v.z * sn, v.y, v.x * sn + v.z * cs };
                }
                else if ( axis == 2 )
                {
                    v.y += radius;
                    v = Vector3{ v.x, v.y * cs - v.z * sn, v.y * sn + v.z * cs };
                }
                v = Vector3Add( Vector3Add( v, origin ), off );
                if ( mirror & 1 ) v.z = -v.z;
                if ( mirror & 2 ) v.x = -v.x;
                return v;
            };
            ++seed;
            if ( op == "person" )
            {
                PersonSpec one = who;
                float      yaw = whoYaw + ( axis == 1 ? copy.m_angle * 360.0f / Tau : 0.0f );
                if ( mirror & 1 ) yaw = -yaw;
                if ( mirror & 2 ) yaw = 180.0f - yaw;
                one.m_yaw = ( yaw - 90.0f ) * Tau / 360.0f;   // 0: towards the road (+x), 90: +z
                one.m_pos = p( 1 );
                for ( size_t at : hands ) one.m_hands.push_back( p( at ) );
                // Those the same words dress are told apart by their number.
                std::string alike;
                for ( size_t i = 5; i < w.size(); ++i )
                    if ( w[i] == "hand" )
                        i += 3;
                    else
                        alike += w[i] + " ";
                one.m_copy = clones[alike]++;
                one.m_key = hash64( seed + 0x9E37ull * static_cast<uint64_t>( one.m_copy ) );
                one.m_country = homeCountry.empty() ? nullptr : homeCountry.c_str();
                one.m_region = homeRegion.empty() ? nullptr : homeRegion.c_str();
                // Beside the player's car they are seen from close by; a vehicle's lighter model is the far one.
                const FigureDetailE how = shape.m_name.rfind( "HITCHHIKER", 0 ) == 0 || shape.m_name.rfind( "COURIER", 0 ) == 0
                                              ? FigureDetailE::NEAR
                                          : !parts && !rounded && vehicle ? FigureDetailE::FAR
                                                                          : FigureDetailE::BAKED;
                buildPerson( *into, one, how );
            }
            else if ( op == "moto" || op == "rocker" )
            {
                float yaw = f( 4 ) + ( axis == 1 ? copy.m_angle * 360.0f / Tau : 0.0f );
                if ( mirror & 1 ) yaw = -yaw;
                if ( mirror & 2 ) yaw = 180.0f - yaw;
                const float turned = ( yaw - 90.0f ) * Tau / 360.0f;   // as for a person: 0 towards the road, 90 +z
                if ( op == "moto" )
                {
                    Ride ride = makeRide( parked, shapeFleet( homeCountry ),
                                          static_cast<int>( hash64( seed ) % RideVariants ) );
                    if ( w.size() > 6 ) ride.m_paint = col( 6 );
                    parkMotorcycle( *into, ride, p( 1 ), turned );
                }
                else
                    buildRocker( *into, shapeFleet( homeCountry ),
                                 w.size() > 5 ? static_cast<uint64_t>( f( 5 ) ) : seed, p( 1 ), turned,
                                 !parts && !rounded && vehicle ? FigureDetailE::FAR : FigureDetailE::BAKED );
            }
            else if ( op == "animal" )
            {
                AnimalSpec one = beast;
                float      yaw = beastYaw + ( axis == 1 ? copy.m_angle * 360.0f / Tau : 0.0f );
                if ( mirror & 1 ) yaw = -yaw;
                if ( mirror & 2 ) yaw = 180.0f - yaw;
                if ( mirror == 1 || mirror == 2 ) one.m_turn = -one.m_turn;
                one.m_yaw = ( yaw - 90.0f ) * Tau / 360.0f;   // 0: towards the road (+x), 90: +z
                one.m_pos = p( 2 );
                one.m_key = hash64( seed );
                // A rider or a harness wants its back where it was said: such a one is not varied.
                one.m_herd = one.m_backHeight <= 0.0f && ( animals >= 3 || copies.size() >= 3 );
                buildAnimal( *into, one, !parts && !rounded && vehicle ? AnimalDetailE::FAR : AnimalDetailE::BAKED );
            }
            else if ( op == "rock" || op == "cliff" || op == "dune" )
            {
                RockSpec one = rock;
                one.m_at = p( 1 );
                ( op == "rock" ? buildRock : op == "cliff" ? buildCliff : buildDune )( *into, one );
            }
            else if ( op == "box" && need( 8 ) )
            {
                const Vector3 half = { f( 4 ), f( 5 ), f( 6 ) };
                const float   least = std::min( { half.x, half.y, half.z } );
                Vector3       at = p( 1 );
                if ( !car.m_pos.empty() )
                {
                    // What lay on the old box car's sides, bonnet or roof is laid onto the body.
                    const float out = std::abs( at.x ), side = at.x < 0.0f ? -1.0f : 1.0f;
                    if ( half.x <= 0.012f && out >= 0.84f && out <= 0.93f )
                    {
                        const Vector3 c[4] = { { 0, at.y - half.y, at.z - half.z }, { 0, at.y - half.y, at.z + half.z },
                                               { 0, at.y + half.y, at.z + half.z }, { 0, at.y + half.y, at.z - half.z } };
                        car.drape( *into, c, 0, side, 0.016f + std::max( 0.0f, out - 0.88f ) * 2.0f, col( 7 ), mat );
                        continue;
                    }
                    if ( half.y <= 0.012f && at.y >= 0.85f && at.y <= 1.5f )
                    {
                        const Vector3 c[4] = { { at.x - half.x, 0, at.z - half.z }, { at.x + half.x, 0, at.z - half.z },
                                               { at.x + half.x, 0, at.z + half.z }, { at.x - half.x, 0, at.z + half.z } };
                        car.drape( *into, c, 1, 1.0f, 0.018f + std::max( 0.0f, at.y - 0.95f ) * 0.02f, col( 7 ), mat );
                        continue;
                    }
                    if ( at.y - half.y >= 1.36f )
                    {   // On the roof: as high above the new one as it was above the old (at 1.40).
                        const float d = car.hit( { 0.2f, 5.0f, at.z }, 1, -1.0f );
                        if ( d >= 0.0f ) at.y += 5.0f - d - 1.40f;
                    }
                }
                flank = std::max( flank, least >= 0.3f ? std::abs( at.x ) + half.x : 0.0f );
                if ( axis == 2 && std::abs( std::sin( copy.m_angle ) ) > 0.02f &&
                     std::max( half.y, half.z ) > 1.6f * std::min( half.y, half.z ) )
                {   // A sail or a paddle turns with its wheel; what is about as high as wide (a cabin, a bucket) stays level.
                    const float cs = std::cos( copy.m_angle ), sn = ( mirror & 1 ? -1.0f : 1.0f ) * std::sin( copy.m_angle );
                    const auto  corner = [&]( float x, float y, float z )
                    {
                        y *= half.y, z *= half.z;
                        return Vector3{ at.x + x * half.x, at.y + y * cs - z * sn, at.z + y * sn + z * cs };
                    };
                    // Each face by its two directions u x v = its outside.
                    static constexpr float Faces[6][9] = { { 1, 0, 0, 0, 1, 0, 0, 0, 1 },  { -1, 0, 0, 0, 0, 1, 0, 1, 0 },
                                                           { 0, 1, 0, 0, 0, 1, 1, 0, 0 },  { 0, -1, 0, 1, 0, 0, 0, 0, 1 },
                                                           { 0, 0, 1, 1, 0, 0, 0, 1, 0 },  { 0, 0, -1, 0, 1, 0, 1, 0, 0 } };
                    for ( const auto &q : Faces )
                    {
                        const auto at4 = [&]( float u, float v )
                        { return corner( q[0] + u * q[3] + v * q[6], q[1] + u * q[4] + v * q[7], q[2] + u * q[5] + v * q[8] ); };
                        into->quad( at4( -1, -1 ), at4( 1, -1 ), at4( 1, 1 ), at4( -1, 1 ), col( 7 ), mat );
                    }
                    continue;
                }
                // A vehicle's thick boxes get round edges; its thin stripes and panes stay as they are.
                const float most = std::max( { half.x, half.y, half.z } );
                if ( rounded && least >= 0.035f )
                    into->roundBox( at, half, std::min( 0.12f, 0.5f * least ), col( 7 ), mat,
                                    ( cab.x > 0.0f || shell > 0.0f ) && least >= 0.2f && !scenery ? 2 : 1 );
                else if ( scenery && least >= 0.18f && std::abs( at.x - keel.x ) <= deck.x && std::abs( at.z - keel.z ) <= deck.y &&
                          half.x <= deck.x + 0.1f )
                    into->roundBox( at, half, std::min( 0.14f, 0.5f * least ), col( 7 ), mat, 1 );   // a cabin aboard
                else if ( fine && !house && least >= 0.14f && most <= 0.9f && least >= 0.25f * most && at.y - half.y < 1.3f )
                {   // A thing by the road no bigger than a person (a bin, a machine, a case, a bale): its edges are
                    // soft close by. Walls, steps and planks are long and thin or large and stay sharp.
                    const Color c = col( 7 );
                    MeshBuilder close, lite;
                    close.roundBox( at, half, std::min( 0.05f, 0.35f * least ), c, mat );
                    if ( !split )
                        into->append( close, { 0.0f, 0.0f, 0.0f }, 0.0f, 1.0f );
                    else
                    {
                        if ( most >= 0.15f ) lite.box( at, half, c, mat );
                        into->stood( close, lite );
                    }
                }
                else
                    into->box( at, half, col( 7 ), mat );
                // A long strip of glass along a rounded body is a row of windows: pillars in the body's colour.
                if ( rounded && shell > 0.0f && w.size() > 8 && w[8] == "glass" && std::abs( at.x ) < 0.01f && half.x > shell - 0.01f &&
                     half.z > 0.9f && half.y > 0.15f && half.y < 0.8f )
                {
                    const int panes = std::max( 2, static_cast<int>( std::lround( 2.0f * half.z / 1.45f ) ) );
                    for ( int i = 1; i < panes; ++i )
                    {
                        const float z = at.z - half.z + 2.0f * half.z * static_cast<float>( i ) / static_cast<float>( panes );
                        for ( float side : { -1.0f, 1.0f } )
                            into->box( { side * ( half.x + 0.004f ), at.y, z }, { 0.006f, half.y + 0.012f, 0.055f }, shellCol );
                    }
                }
            }
            else if ( op == "tbox" && need( 12 ) )
            {
                const Vector3 lo = p( 1 ), hi = p( 6 );
                const Vector3 half{ f( 4 ), 0.5f * std::abs( hi.y - lo.y ), f( 5 ) };
                const float   least = std::min( { half.x, half.y, half.z } );
                // One that does not taper is a box: on a vehicle its edges are round.
                if ( rounded && least >= 0.035f && f( 4 ) == f( 9 ) && f( 5 ) == f( 10 ) && std::abs( lo.x - hi.x ) < 0.001f &&
                     std::abs( lo.z - hi.z ) < 0.001f )
                    into->roundBox( { lo.x, 0.5f * ( lo.y + hi.y ), lo.z }, half, std::min( 0.1f, 0.6f * least ), col( 11 ), mat );
                else
                    into->taperedBox( lo, Vector2{ f( 4 ), f( 5 ) }, hi, Vector2{ f( 9 ), f( 10 ) }, col( 11 ), mat );
            }
            else if ( op == "cyl" && need( 9 ) )
            {   // On a vehicle a tank, a drum or a pipe is round.
                if ( rounded && std::max( f( 4 ), f( 5 ) ) > 0.25f && f( 7 ) >= 8.0f )
                {
                    const size_t first = into->vertexCount();
                    into->cylinder( p( 1 ), f( 4 ), f( 5 ), f( 6 ), std::max( scenery ? 14 : 20, static_cast<int>( f( 7 ) ) ),
                                    col( 8 ), mat );
                    into->smoothNormals( first, 45.0f );
                }
                else
                    drum( p( 1 ), f( 4 ), f( 5 ), f( 6 ), std::max( 3, static_cast<int>( f( 7 ) ) ), col( 8 ) );
            }
            else if ( op == "spire" && need( 8 ) )
                drum( p( 1 ), f( 4 ), 0.0f, f( 5 ), std::max( 3, static_cast<int>( f( 6 ) ) ), col( 7 ) );
            else if ( op == "tube" && need( 10 ) && rounded && f( 7 ) > 0.2f )
            {
                const Vector3 a = p( 1 ), b = p( 4 );
                const Color   c = col( 9 );
                // A dark rod lying across the vehicle is a wheel: tyre, rim and hub.
                if ( c.r < 48 && std::abs( a.y - b.y ) < 0.01f && std::abs( a.z - b.z ) < 0.01f )
                {
                    Vector3     mid = Vector3Lerp( a, b, 0.5f );
                    const float wide = std::max( 0.12f, std::abs( b.x - a.x ) ), side = mid.x < 0.0f ? -1.0f : 1.0f;
                    if ( flank > 0.0f )
                    {   // Under a lorry's cab the wheel stands a little proud of the flank, in its arch.
                        const float at = cab.x > 0.0f && mid.z > cab.y && mid.z < cab.z ? cab.x : flank;
                        mid.x = side * ( at + 0.04f - wide * 0.5f );
                        wheelArch( *into, { side * at, mid.y, mid.z }, side, f( 7 ) );
                    }
                    placeWheel( *into, mid, f( 7 ), Color{ 170, 172, 178, 255 }, 1, wide, 5, scenery ? 14 : 20 );
                }
                else
                    into->limb( a, b, f( 7 ) - 0.006f, f( 7 ) - 0.006f, scenery ? 16 : f( 7 ) > 0.45f ? 24 : 18, c, mat, 0 );
            }
            else if ( op == "tube" && need( 10 ) )
            {
                const Vector3 a = p( 1 ), b = p( 4 );
                const float   r = f( 7 );
                // A dark rod across is a wheel: never fewer than twelve sides, from however far.
                const bool    wheel = r > 0.2f && col( 9 ).r < 48 && f( 2 ) == f( 5 ) && f( 3 ) == f( 6 );
                const int     written = std::max( wheel ? 12 : 3, static_cast<int>( f( 8 ) ) );
                const Color   c = col( 9 );
                const bool    smooth = fine && !facet && written > FacetsMost;
                finely( 2.0f * r, Vector3Distance( a, b ), written,
                        [&]( MeshBuilder &m, int sides )
                        {
                            if ( smooth )
                                roundRod( m, a, b, r, sides, c, mat );
                            else
                                m.tube( a, b, r, sides, c, mat, true );
                        } );
            }
            else if ( op == "blob" && need( 8 ) )
            {
                const size_t  first = into->vertexCount();
                const Color   green = col( 7 );
                const Vector3 r = { f( 4 ), f( 5 ), f( 6 ) };
                const float   lumpy = w.size() > 8 ? f( 8 ) : 0.0f;
                // A green ball of a tree's or a bush's size is foliage: round to the light and broken into leaves.
                const float widest = std::max( { r.x, r.y, r.z } ), least = std::min( { r.x, r.y, r.z } );
                const bool  leafGreen = leafy || ( !plain && !vehicle && mat.m_emissive == 0.0f && mat.m_gloss == 0.0f &&
                                                   green.g > green.r + 8 && green.g > green.b + 8 && least >= 0.3f * widest );
                // On a trunk it is the crown of a great tree, unless there are so many that they are a wood on a hill.
                const bool great = leafGreen && widest > 3.0f && widest <= 7.5f && p( 1 ).y - r.y > 0.8f;
                if ( great && !rounded && greatCrowns <= 3 )
                {
                    leafyCrown( *into, p( 1 ), r, green, static_cast<unsigned>( seed ) );
                    continue;
                }
                const bool foliage = great || ( leafGreen && widest >= 0.35f && widest <= 3.0f &&
                                                ( p( 1 ).y > 1.2f || lumpy > 0.2f ) );
                if ( rounded )
                {
                    // A load on a vehicle, seen close by: round, finer the larger it is.
                    into->ball( p( 1 ), r, green, std::max( 0, ( widest >= 2.4f ? 2 : widest >= 0.35f ? 1 : 0 ) - ( scenery ? 1 : 0 ) ), mat );
                }
                else if ( fine && !house && !foliage && !great && lumpy <= 0.12f && least > 0.25f * widest && widest < 3.0f )
                {   // A barrel's lid, a melon, a ball, a pot: nothing lumpy was meant.
                    const Vector3 at = p( 1 );
                    MeshBuilder   close, lite;
                    close.ball( at, r, green, widest < 0.09f ? 0 : widest < 2.0f ? 1 : 2, mat );
                    if ( !split )
                        into->append( close, { 0.0f, 0.0f, 0.0f }, 0.0f, 1.0f );
                    else
                    {
                        if ( widest >= 0.3f ) lite.blob( at, r, green, static_cast<unsigned>( seed ), lumpy, mat );
                        into->stood( close, lite );
                    }
                }
                else
                    into->blob( p( 1 ), r, green, static_cast<unsigned>( seed ), lumpy, mat );
                if ( foliage )
                {
                    into->smoothNormals( first, 85.0f );
                    into->leaves( first );
                }
            }
            else if ( op == "dome" && need( 6 ) )
            {
                const Vector3 at = p( 1 );
                const float   r = f( 4 ), h = w.size() > 6 ? f( 5 ) : f( 4 );
                const Color   c = col( w.size() > 6 ? 6 : 5 );
                finely( 2.0f * r, h, 16, [&]( MeshBuilder &m, int sides ) { dome( m, at, r, h, c, mat, sides ); } );
            }
            else if ( op == "quad" && need( 14 ) )
            {
                const Vector3 c[4] = { p( 1 ), p( 4 ), p( 7 ), p( 10 ) };
                const float   out = std::abs( c[0].x );
                if ( !car.m_pos.empty() && out >= 0.84f && out <= 0.93f && std::abs( c[2].x - c[0].x ) < 0.02f )
                    car.drape( *into, c, 0, c[0].x < 0.0f ? -1.0f : 1.0f, 0.02f, col( 13 ), mat );
                else if ( !windowQuad( *into, c, col( 13 ), mat ) )
                    into->quad( c[0], c[1], c[2], c[3], col( 13 ), mat );
            }
            else if ( op == "cabfront" && need( 8 ) )
            {   // cabfront x y z hw hh hd COLOUR [windows]: a lorry's or a bus's cab in the place of a box
                const Vector3 half = { f( 4 ), f( 5 ), f( 6 ) };
                flank = std::max( flank, std::abs( p( 1 ).x ) + half.x );
                cab = { half.x, p( 1 ).z - half.z, p( 1 ).z + half.z };
                cabFront( *into, p( 1 ), half, col( 7 ), w.size() > 8 ? static_cast<int>( f( 8 ) ) : 1,
                          scenery ? CarDetailE::PARKED : rounded ? CarDetailE::NEAR : CarDetailE::FAR );
            }
            else if ( ( op == "car" && need( 7 ) ) || ( ( op == "scooter" || op == "motorbike" || op == "bicycle" ) &&
                                                        need( 6 ) ) )
            {   // car x y z yaw KIND COLOUR [COLOUR2]; scooter x y z yaw COLOUR [RIDER]; motorbike|bicycle alike
                // What stands raised off the ground is a load, several at once: its far form is enough in the scenery.
                const CarDetailE detail = scenery && f( 2 ) > 0.5f ? CarDetailE::FAR
                                          : scenery                 ? CarDetailE::PARKED
                                          : rounded                 ? CarDetailE::NEAR
                                                                    : CarDetailE::FAR;
                float            yaw = f( 4 ) * Tau / 360.0f;
                if ( mirror & 1 ) yaw = PI - yaw;
                if ( mirror & 2 ) yaw = -yaw;
                MeshBuilder model;
                if ( op == "car" )
                {
                    if ( !buildRoadsideModel( model, w[5], col( 6 ), w.size() > 7 ? col( 7 ) : Color{ 0, 0, 0, 0 },
                                              detail ) )
                        ++errors;
                }
                else if ( op == "scooter" )
                    buildScooter( model, col( 5 ), detail, w.size() > 6 ? static_cast<int>( f( 6 ) ) : -1 );
                else
                    buildRoadsideModel( model, op, col( 5 ), Color{ 0, 0, 0, 0 }, detail );
                into->append( model, p( 1 ), yaw, 1.0f );
            }
            else if ( op == "hood" && need( 8 ) )
                hoodShell( *into, p( 1 ), f( 4 ), f( 5 ), f( 6 ), col( 7 ), mat );
            else if ( op == "tyre" && need( 6 ) )
            {   // tyre x y z r width [SIDES]; with SIDES a plain wheel of so many, for what has a dozen of them
                const int     sides = w.size() > 6 ? static_cast<int>( f( 6 ) ) : 0;
                const Vector3 at = p( 1 );
                const float   r = f( 4 ), wide = f( 5 ), side = at.x < 0.0f ? -1.0f : 1.0f;
                const bool    big = r >= 0.4f && cab.x > 0.0f;   // a lorry's or a bus's
                const int     level = !sides && fine ? 1 : 0;
                // Close by sixteen sides at least. The plain form is only seen from hundreds of metres (LodDistance).
                const int near = fine ? std::max( sides ? sides : 18, 16 ) : 8;
                if ( split )
                {
                    MeshBuilder close, lite;
                    placeWheel( close, at, r, rgb( 176, 178, 184 ), level, wide, 5, near );
                    placeWheel( lite, at, r, rgb( 176, 178, 184 ), 0, wide, 5, 8 );
                    into->stood( close, lite );
                }
                else if ( r < 0.25f || ( r < 0.45f && cab.x <= 0.0f ) )   // a bin's or a handcart's little wheel
                    placeWheel( *into, at, r, rgb( 176, 178, 184 ), level, wide, 5, near );
                else if ( !rounded && !scenery )
                    bigWheel( *into, at, r, rgb( 176, 178, 184 ), wide, CarDetailE::FAR );
                else
                    placeWheel( *into, at, r, rgb( 176, 178, 184 ), rounded || !sides ? 1 : 0, wide, 5,
                                big && !scenery ? 20 : std::max( 16, sides ) );
                // Up close it stands in an arch under the cab, under a mudguard behind it.
                if ( rounded && !scenery && big && std::abs( at.x ) > 0.6f )
                {
                    if ( at.z > cab.y && at.z < cab.z + 0.2f )
                    {   // Never in one plane with the tyre's face: there the well stands further in.
                        const float outer = std::abs( at.x ) + wide * 0.5f;
                        const float wall = std::abs( outer - cab.x - 0.018f ) < 0.015f ? outer - 0.038f : cab.x;
                        wheelWell( *into, { side * wall, at.y, at.z }, r, rgb( 40, 40, 44 ), CarDetailE::NEAR );
                    }
                    else
                    {
                        const float  x0 = std::abs( at.x ) - wide * 0.5f, x1 = std::abs( at.x ) + wide * 0.5f + 0.03f;
                        const size_t first = into->vertexCount();
                        auto         q = [&]( int i, float x, float rad )
                        {
                            const float a = PI * ( 0.14f + 0.72f * static_cast<float>( i ) / 8.0f );
                            return Vector3{ side * x, at.y + std::sin( a ) * rad, at.z - std::cos( a ) * rad };
                        };
                        for ( int i = 0; i < 8; ++i )
                        {
                            into->quad( q( i, x0, r + 0.08f ), q( i + 1, x0, r + 0.08f ), q( i + 1, x1, r + 0.075f ),
                                        q( i, x1, r + 0.075f ), rgb( 34, 34, 38 ) );
                            into->quad( q( i, x1, r + 0.075f ), q( i + 1, x1, r + 0.075f ), q( i + 1, x1, r + 0.03f ),
                                        q( i, x1, r + 0.03f ), rgb( 34, 34, 38 ) );
                        }
                        into->smoothNormals( first, 45.0f );
                    }
                }
            }
            else if ( op == "wheel" && need( 6 ) )
                buildSpokedWheel( *into, p( 1 ), f( 4 ), col( 5 ),
                                  scenery ? CarDetailE::PARKED : rounded ? CarDetailE::NEAR : CarDetailE::FAR );
            else if ( op == "windscreen" && need( 7 ) )
            {   // windscreen x y z hw hh RAKE: a pane facing forward, its sill RAKE further out than its top
                const Vector3 at = p( 1 );
                const float   hw = f( 4 ), hh = f( 5 ), rake = f( 6 );
                into->quad( { at.x - hw, at.y - hh, at.z + rake }, { at.x + hw, at.y - hh, at.z + rake },
                            { at.x + hw * 0.94f, at.y + hh, at.z }, { at.x - hw * 0.94f, at.y + hh, at.z },
                            Color{ 42, 58, 74, 255 }, Mat{ 0.0f, 0.95f } );
            }
            else if ( ( op == "headlamps" || op == "taillamps" ) && need( 5 ) )
            {   // headlamps x y z spread: two lamps facing forward, taillamps the same facing back
                const Vector3 at = p( 1 );
                const bool    head = op == "headlamps";
                const Color   lamp = head ? Color{ 255, 246, 224, 255 } : Color{ 255, 24, 24, 255 };
                for ( float side : { -1.0f, 1.0f } )
                {
                    if ( rounded && cab.x > 0.0f && head )
                    {   // A lamp with a body, reaching back into a face that bows.
                        into->roundBox( { at.x + side * f( 4 ), at.y, at.z - 0.018f }, { 0.11f, 0.07f, 0.05f }, 0.045f, lamp,
                                        Mat{ 0.7f, 0.3f } );
                        continue;
                    }
                    if ( rounded && cab.x > 0.0f )
                    {   // A tail lamp's sides reach in to a back that draws in at the corners; open behind.
                        const float cx = at.x + side * f( 4 ), z1 = at.z + 0.065f;
                        const Vector3 o[4] = { { cx - 0.1f, at.y - 0.06f, at.z }, { cx + 0.1f, at.y - 0.06f, at.z },
                                               { cx + 0.1f, at.y + 0.06f, at.z }, { cx - 0.1f, at.y + 0.06f, at.z } };
                        for ( int k = 0; k < 4; ++k )
                        {
                            const Vector3 a = o[k], b = o[( k + 1 ) % 4];
                            into->quad( a, b, { b.x * 0.96f + cx * 0.04f, b.y, z1 }, { a.x * 0.96f + cx * 0.04f, a.y, z1 }, lamp,
                                        Mat{ 0.5f, 0.3f } );
                        }
                    }
                    const float x0 = at.x + side * f( 4 ) - 0.1f, x1 = x0 + 0.2f, y0 = at.y - 0.06f, y1 = at.y + 0.06f;
                    into->quad( { head ? x0 : x1, y0, at.z }, { head ? x1 : x0, y0, at.z }, { head ? x1 : x0, y1, at.z },
                                { head ? x0 : x1, y1, at.z }, lamp, Mat{ 0.7f, 0.3f } );
                }
            }
            else if ( ( op == "busbody" || op == "roundbox" || op == "bonnet" ) && need( 8 ) )
            {   // busbody x y z hw hh hd COLOUR [ROOF]: a rounded body; bonnet x y z hw hh hd COLOUR: a rounded nose
                const CarDetailE detail = scenery ? CarDetailE::PARKED : rounded ? CarDetailE::NEAR : CarDetailE::FAR;
                const Vector3    half = { f( 4 ), f( 5 ), f( 6 ) }, at = p( 1 );
                const Color      paint = col( 7 );
                if ( op == "bonnet" )
                    buildBonnet( *into, at, half, paint, detail );
                else
                {
                    buildShellBody( *into, at, half, paint, w.size() > 8 ? col( 8 ) : paint, detail );
                    // (a "roundbox" is the same form on a building: no vehicle's flank)
                    if ( op == "busbody" )
                    {
                        shell = half.x, shellCol = paint;
                        flank = std::max( flank, std::abs( at.x ) + half.x );
                    }
                }
            }
            else if ( op == "hull" && need( 12 ) )
            {
                buildHull( *into, p( 1 ), Vector2{ f( 4 ), f( 5 ) }, p( 6 ), Vector2{ f( 9 ), f( 10 ) }, col( 11 ),
                           !rounded );
                keel = p( 6 ), deck = { f( 9 ), f( 10 ) };
            }
            else if ( op == "trainnose" && need( 10 ) )
                buildTrainNose( *into, p( 1 ), f( 4 ), f( 5 ), f( 6 ), col( 7 ), col( 8 ), col( 9 ), !rounded );
            else if ( op == "tri" && need( 11 ) )
                into->tri( p( 1 ), p( 4 ), p( 7 ), col( 10 ), mat );
            else if ( op == "gable" && need( 10 ) )
                gable( *into, p( 1 ), f( 4 ), f( 5 ), f( 6 ), f( 7 ), col( 8 ), col( 9 ) );
            else if ( op == "hip" && need( 9 ) )
                hip( *into, p( 1 ), f( 4 ), f( 5 ), f( 6 ), f( 7 ), col( 8 ) );
            else if ( op == "fronds" && need( 8 ) )
                fronds( *into, p( 1 ), static_cast<int>( f( 4 ) ), f( 5 ), f( 6 ), col( 7 ),
                        0.3f * static_cast<float>( seed % 7 ) );
            else if ( op == "merlons" && need( 9 ) )
                merlons( *into, p( 1 ), p( 4 ), f( 7 ), col( 8 ) );
            else if ( op == "windows" && need( 8 ) )
            {   // windows x y z ax az width height [lit] [storey]: a facade's windows, facing away from the axis's left
                Vector3 across = Vector3Normalize( Vector3{ f( 4 ), 0, f( 5 ) } );
                Vector3 out = { across.z, 0, -across.x };
                if ( mirror & 1 ) across.z = -across.z, out.z = -out.z;
                if ( mirror & 2 ) across.x = -across.x, out.x = -out.x;
                panes( *into, p( 1 ), across, out, f( 6 ), f( 7 ), seed, w.size() > 8 ? f( 8 ) : 0.4f,
                       w.size() > 9 ? f( 9 ) : 3.0f, 1.0f );
            }
            else if ( ( op == "casements" && need( 12 ) ) || ( op == "railing" && need( 9 ) ) )
            {
                // Both lie on a face as "windows" do: from its corner x y z along (ax, 0, az), facing the axis's left.
                Vector3 across = Vector3Normalize( Vector3{ f( 4 ), 0, f( 5 ) } );
                Vector3 out = { across.z, 0, -across.x };
                if ( mirror & 1 ) across.z = -across.z, out.z = -out.z;
                if ( mirror & 2 ) across.x = -across.x, out.x = -out.x;
                const bool turned = across.z * out.x - across.x * out.z < 0.0f;   // (a mirrored face runs the other way)
                const Vector3 from = p( 1 );
                // A pane in the face: its middle, half its size, how far it lies in front of it.
                // (room >= 0: glass, with that room behind it.)
                auto pane = [&]( float a, float y, float ha, float hy, float front, Color c, Mat m, int room = -1 )
                {
                    auto at = [&]( float u, float v )
                    { return Vector3Add( Vector3Add( from, Vector3Scale( across, u ) ),
                                         Vector3Add( Vector3{ 0, v, 0 }, Vector3Scale( out, front ) ) ); };
                    const float   left = turned ? a + ha : a - ha, right = turned ? a - ha : a + ha;
                    const Vector3 p0 = at( left, y - hy ), p1 = at( right, y - hy ), p2 = at( right, y + hy ),
                                  p3 = at( left, y + hy );
                    if ( room >= 0 )
                        into->pane( p0, p1, p2, p3, c, m.m_emissive > 0.5f, room );
                    else
                        into->quad( p0, p1, p2, p3, c, m );
                };
                if ( op == "railing" )
                {   // railing x y z ax az length height COLOUR [bars]: bars standing out by nothing, a rail over them
                    const float length = f( 6 ), height = f( 7 );
                    const Color iron = col( 8 );
                    const int   bars = w.size() > 9 ? static_cast<int>( f( 9 ) ) : std::max( 2, static_cast<int>( length / 0.35f ) );
                    pane( length * 0.5f, height - 0.03f, length * 0.5f, 0.03f, 0.0f, iron, mat );
                    pane( length * 0.5f, 0.06f, length * 0.5f, 0.02f, 0.0f, iron, mat );
                    for ( int b = 0; b < bars; ++b )
                        pane( length * ( static_cast<float>( b ) + 0.5f ) / static_cast<float>( bars ), height * 0.5f, 0.018f,
                              height * 0.5f, 0.0f, iron, mat );
                    continue;
                }
                // casements x y z ax az width height COLS ROWS w h FRAME [lit L] [shutters C] [sill C] [head C] [bar]
                const float width = f( 6 ), height = f( 7 ), hw = f( 10 ) * 0.5f, hh = f( 11 ) * 0.5f;
                const int   cols = std::max( 1, static_cast<int>( f( 8 ) ) ), rows = std::max( 1, static_cast<int>( f( 9 ) ) );
                float       lit = 0.35f;
                int         shutters = 0, sill = 0, head = 0;
                bool        bar = false;
                for ( size_t i = 13; i < w.size(); ++i )
                {
                    if ( w[i] == "bar" ) bar = true;
                    if ( i + 1 >= w.size() ) continue;
                    if ( w[i] == "lit" ) lit = f( static_cast<int>( i ) + 1 );
                    if ( w[i] == "shutters" ) shutters = static_cast<int>( i ) + 1;
                    if ( w[i] == "sill" ) sill = static_cast<int>( i ) + 1;
                    if ( w[i] == "head" ) head = static_cast<int>( i ) + 1;
                }
                for ( int r = 0; r < rows; ++r )
                    for ( int k = 0; k < cols; ++k )
                    {
                        const float a = width * ( static_cast<float>( k ) + 0.5f ) / static_cast<float>( cols );
                        const float y = height * ( static_cast<float>( r ) + 0.5f ) / static_cast<float>( rows );
                        const bool  on = hashFloat( seed + 77, static_cast<uint64_t>( r * 131 + k ) ) < lit;
                        pane( a, y, hw + 0.09f, hh + 0.09f, 0.03f, col( 12 ), mat );
                        pane( a, y, hw, hh, 0.05f, keyC( on ? 1.0f : 0.25f ), on ? Lit : Glass,
                              static_cast<int>( hash64( seed * 131 + static_cast<uint64_t>( r * 131 + k ) ) & 63 ) );
                        if ( bar ) pane( a, y, 0.03f, hh, 0.065f, col( 12 ), mat );
                        if ( bar ) pane( a, y + hh * 0.3f, hw, 0.03f, 0.065f, col( 12 ), mat );
                        if ( shutters )
                            for ( float side : { -1.0f, 1.0f } )
                                pane( a + side * ( hw * 1.5f + 0.1f ), y, hw * 0.5f, hh + 0.03f, 0.06f, col( shutters ), mat );
                        if ( sill ) pane( a, y - hh - 0.14f, hw + 0.2f, 0.07f, 0.08f, col( sill ), mat );
                        if ( head ) pane( a, y + hh + 0.2f, hw + 0.2f, 0.11f, 0.08f, col( head ), mat );
                    }
            }
            else if ( op == "boxwindows" && need( 7 ) )
                boxPanes( *into, p( 1 ), f( 4 ), f( 5 ), f( 6 ), seed, w.size() > 7 ? f( 7 ) : 0.4f,
                          w.size() > 8 ? f( 8 ) : 3.0f );
            else if ( op == "arch" && need( 9 ) )
            {   // arch x y z span rise radius segments COLOUR: legs along z, its face to the road
                const Vector3 c = p( 1 );
                const float   span = f( 4 ), rise = f( 5 ), r = f( 6 );
                const int     segs = std::max( 2, static_cast<int>( f( 7 ) ) );
                const Color   k = col( 8 );
                for ( int i = 0; i < segs; ++i )
                {
                    auto at = [&]( int j )
                    {
                        const float t = static_cast<float>( j ) / static_cast<float>( segs ), u = 2.0f * t - 1.0f;
                        return Vector3{ c.x, c.y + rise * ( 1.0f - u * u ), c.z + span * 0.5f * u };
                    };
                    into->tube( at( i ), at( i + 1 ),
                            r * ( 1.0f - 0.35f * ( 1.0f - std::abs( 2.0f * ( i + 0.5f ) / segs - 1.0f ) ) ), 6, k, mat,
                            true );
                }
            }
            else if ( op == "text" && need( 7 ) )
            {   // text x y z cap COLOUR WORDS: painted letters on a face towards the road (+x), centred on x y z
                std::string words;
                for ( size_t i = 6; i < w.size(); ++i ) words += ( i > 6 ? " " : "" ) + w[i];
                std::vector<std::pair<Vector2, Vector2>> strokes;
                const float   cap = f( 4 ), width = textStrokes( words, strokes ) * cap, thick = cap * 0.16f;
                const Vector3 c = p( 1 );
                const Color   k = col( 5 );
                for ( const auto &[a, b] : strokes )
                {
                    // Read from the road, the letters run along -z.
                    const Vector3 s0 = { c.x, c.y + ( a.y - 0.5f ) * cap, c.z + width * 0.5f - a.x * cap };
                    const Vector3 s1 = { c.x, c.y + ( b.y - 0.5f ) * cap, c.z + width * 0.5f - b.x * cap };
                    Vector3       d = Vector3Subtract( s1, s0 );
                    const float   len = Vector3Length( d );
                    d = len > 1e-4f ? Vector3Scale( d, 1.0f / len ) : Vector3{ 0, 0, -1 };
                    const Vector3 side = { 0.0f, -d.z * thick * 0.5f, d.y * thick * 0.5f },
                                  e0 = Vector3Scale( d, thick * 0.4f );
                    const Vector3 q0 = Vector3Subtract( Vector3Subtract( s0, side ), e0 ),
                                  q1 = Vector3Add( Vector3Subtract( s1, side ), e0 );
                    const Vector3 q2 = Vector3Add( Vector3Add( s1, side ), e0 ),
                                  q3 = Vector3Subtract( Vector3Add( s0, side ), e0 );
                    into->quad( q0, q1, q2, q3, k, mat.m_emissive > 0.0f ? mat : Mat{ 0.25f, 0.0f } );
                    into->quad( q3, q2, q1, q0, k, mat.m_emissive > 0.0f ? mat : Mat{ 0.25f, 0.0f } );
                }
            }
            else if ( ( op == "hoop" || op == "halo" ) && need( 8 ) )
            {   // hoop x y z r thickness segments COLOUR: a circle facing the road (a wheel); halo: lying flat
                const Vector3 c = p( 1 );
                const float   r = f( 4 ), th = f( 5 );
                const int     segs = std::max( 6, static_cast<int>( f( 6 ) ) );
                const Color   k = col( 7 );
                auto          at = [&]( int j )
                {
                    const float t = Tau * static_cast<float>( j ) / static_cast<float>( segs );
                    return op == "hoop" ? Vector3{ c.x, c.y + r * std::sin( t ), c.z + r * std::cos( t ) }
                                        : Vector3{ c.x + r * std::cos( t ), c.y, c.z + r * std::sin( t ) };
                };
                if ( !fine || facet || static_cast<int>( f( 6 ) ) <= FacetsMost )
                    for ( int i = 0; i < segs; ++i ) into->tube( at( i ), at( i + 1 ), th, 5, k, mat, false );
                else
                    finely( 2.0f * r, 2.0f * r, segs,
                            [&]( MeshBuilder &m, int n )
                            {
                                const Vector3 u = op == "hoop" ? Vector3{ 0, 0, 1 } : Vector3{ 1, 0, 0 };
                                const Vector3 v = op == "hoop" ? Vector3{ 0, 1, 0 } : Vector3{ 0, 0, 1 };
                                ringOf( m, c, u, v, r, th, n, th < 0.04f ? 4 : 6, k, mat );
                            } );
            }
            else if ( op != "box" && op != "tbox" && op != "cyl" && op != "spire" && op != "tube" && op != "blob" &&
                      op != "dome" && op != "quad" && op != "hood" && op != "tri" && op != "gable" && op != "hip" && op != "fronds" &&
                      op != "merlons" && op != "windows" && op != "boxwindows" && op != "arch" && op != "hoop" &&
                      op != "halo" && op != "text" && op != "cabfront" && op != "person" && op != "car" &&
                      op != "scooter" && op != "motorbike" && op != "bicycle" && op != "wheel" && op != "busbody" && op != "roundbox" &&
                      op != "bonnet" && op != "hull" && op != "trainnose" && op != "tyre" && op != "windscreen" &&
                      op != "headlamps" && op != "taillamps" && op != "animal" && op != "coach" && op != "load" &&
                      op != "rock" && op != "cliff" && op != "dune" )
                ++errors;
        }
    }
    return errors;
}

namespace
{

}   // namespace

void Models::buildDataLandmarks()
{
    const size_t k = static_cast<size_t>( PropKindE::LANDMARK );
    m_radius[k] = 0.0f;
    m_facing[k] = FacingE::ROAD;
    // Only a shape with moving parts is built now (their meshes go to the card together); every other one when it is
    // first asked for (ShapeCache).
    m_lazy.assign( dataShapes().size(), false );
    m_shapeCache.reset( dataShapes().size() );
    for ( size_t i = 0; i < dataShapes().size(); ++i )
    {
        const DataShape &shape = dataShapes()[i];
        m_props[k].emplace_back();
        m_parts[k].resize( m_props[k].size() );
        if ( std::none_of( shape.m_lines.begin(), shape.m_lines.end(),
                           []( std::string_view l ) { return l.rfind( "part ", 0 ) == 0; } ) )
        {
            m_lazy[i] = true;
            continue;
        }
        const int errors = buildDataShape( m_props[k].back(), shape, &m_parts[k].back() );
        if ( errors ) TraceLog( LOG_WARNING, "SUNSTREAK: landmark %s: %d broken lines", shape.m_name.c_str(), errors );
    }
}

void Models::reloadDataShapes()
{
    unloadParts();
    m_props[static_cast<size_t>( PropKindE::LANDMARK )].resize( static_cast<size_t>( compiledLandmarks() ) );
    m_parts[static_cast<size_t>( PropKindE::LANDMARK )].resize( static_cast<size_t>( compiledLandmarks() ) );
    buildDataLandmarks();
    buildFarProps();
    uploadParts();
    for ( size_t i = m_creatureFirst; i < m_traffic.size(); ++i )
    {
        UnloadMesh( m_traffic[i].m_mesh );
        if ( m_traffic[i].m_far.vaoId ) UnloadMesh( m_traffic[i].m_far );
        if ( m_traffic[i].m_bare.vaoId ) UnloadMesh( m_traffic[i].m_bare );
        if ( m_traffic[i].m_bareFar.vaoId ) UnloadMesh( m_traffic[i].m_bareFar );
    }
    m_traffic.resize( m_creatureFirst );
    buildCreatures();
    buildFlags();
}

void Models::buildWorldProps()
{
    auto add = [&]( PropKindE kind, float radius, FacingE facing = FacingE::FREE ) -> MeshBuilder &
    {
        const size_t k = static_cast<size_t>( kind );
        m_radius[k] = radius;
        m_facing[k] = facing;
        m_props[k].emplace_back();
        return m_props[k].back();
    };
    auto keyed = [&]( PropKindE kind, float radius, FacingE facing, Color a, Color b = rgb( 128, 128, 128 ),
                      Color c = rgb( 34, 40, 54 ) ) -> MeshBuilder &
    {
        m_keys[static_cast<size_t>( kind )] = { a, b, c };
        return add( kind, radius, facing );
    };
    const Color bark = rgb( 96, 72, 52 );
    const Color darkWood = rgb( 70, 50, 36 );
    const Color white = rgb( 236, 234, 226 );
    const Color steel = rgb( 140, 144, 150 );
    const Color slate = rgb( 70, 72, 80 );

    // ---- Trees and plants -------------------------------------------------------------------------------------------
    for ( int v = 0; v < 3; ++v )
    {   // Olive: a twisted low trunk, silver-green crowns.
        MeshBuilder &m = add( PropKindE::OLIVE, 0.6f );
        const float  lean = 0.3f * static_cast<float>( v ) - 0.3f;
        m.tube( Vector3{ 0, 0, 0 }, Vector3{ lean, 1.2f, 0.2f }, 0.32f, 6, rgb( 110, 98, 84 ) );
        m.tube( Vector3{ lean, 1.2f, 0.2f }, Vector3{ lean - 0.6f, 2.2f, 0 }, 0.2f, 5, rgb( 110, 98, 84 ) );
        m.tube( Vector3{ lean, 1.2f, 0.2f }, Vector3{ lean + 0.7f, 2.1f, 0.3f }, 0.2f, 5, rgb( 110, 98, 84 ) );
        const Color leaf = rgb( 118 + v * 6, 138, 100 );
        m.blob( Vector3{ lean - 0.6f, 2.8f, 0 }, Vector3{ 1.6f, 1.0f, 1.5f }, leaf, 601 + v, 0.55f );
        m.blob( Vector3{ lean + 0.8f, 2.7f, 0.3f }, Vector3{ 1.5f, 0.9f, 1.4f }, scaleColor( leaf, 1.1f ), 611 + v,
                0.55f );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Lombardy poplar.
        MeshBuilder &m = add( PropKindE::POPLAR, 0.4f );
        const float  h = 15.0f + 3.0f * static_cast<float>( v );
        m.cylinder( Vector3{ 0, 0, 0 }, 0.25f, 0.15f, 3.0f, 5, bark );
        m.blob( Vector3{ 0, h * 0.55f, 0 }, Vector3{ 1.4f, h * 0.45f, 1.3f }, rgb( 70, 112 + 8 * v, 52 ), 621 + v,
                0.35f );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Stone pine: a bare trunk and a flat umbrella.
        MeshBuilder &m = add( PropKindE::UMBRELLA_PINE, 0.6f );
        const float  h = 9.0f + 2.0f * static_cast<float>( v );
        m.tube( Vector3{ 0, 0, 0 }, Vector3{ 0.8f - 1.6f * v, h, 0.3f }, 0.32f, 6, rgb( 120, 88, 64 ) );
        m.blob( Vector3{ 0.8f - 1.6f * v, h + 0.6f, 0.3f }, Vector3{ 5.5f, 1.5f, 5.0f }, rgb( 48, 88, 50 ), 631 + v,
                0.35f );
    }
    for ( int v = 0; v < 3; ++v )
    {   // Spruce: slim, dark, many tiers.
        MeshBuilder &m = add( PropKindE::SPRUCE, 0.5f );
        const float  k = 1.0f + 0.15f * static_cast<float>( v );
        m.cylinder( Vector3{ 0, 0, 0 }, 0.2f, 0.15f, 1.2f, 5, darkWood );
        for ( int i = 0; i < 4; ++i )
        {
            const float f = static_cast<float>( i );
            m.cylinder( Vector3{ 0, ( 0.8f + 2.4f * f ) * k, 0 }, ( 1.7f - 0.33f * f ) * k, 0.0f, 3.6f * k, 7,
                        rgb( 26 + 3 * i, 62 + 4 * i, 44 ), {}, 0.4f * f );
        }
    }
    for ( int v = 0; v < 2; ++v )
    {   // Baobab: the thick bottle trunk, short branches, few leaves.
        MeshBuilder &m = add( PropKindE::BAOBAB, 1.8f );
        const float  h = 9.0f + 2.0f * static_cast<float>( v );
        const Color  trunk = rgb( 150, 128, 108 );
        // The swollen trunk: sixteen sides in soft folds, a smooth taper, lit as round.
        const float heights[] = { 0.0f, 0.12f, 0.4f, 0.7f, 0.9f, 1.0f }, radii[] = { 2.05f, 1.86f, 1.8f, 1.6f, 1.38f, 1.15f };
        for ( int ring = 0; ring < 5; ++ring )
            for ( int k = 0; k < 16; ++k )
            {
                auto point = [&]( int i, int r, Vector3 &n )
                {
                    const float a = Tau * static_cast<float>( i % 16 ) / 16.0f;
                    const float out = radii[r] * ( 1.0f + 0.055f * std::sin( a * 5.0f + static_cast<float>( v ) ) );
                    n = Vector3{ std::cos( a ), 0.12f, std::sin( a ) };
                    return Vector3{ std::cos( a ) * out, h * heights[r], std::sin( a ) * out };
                };
                Vector3       na, nb, nc, nd;
                const Vector3 a = point( k, ring, na ), b = point( k + 1, ring, nb ), cc = point( k + 1, ring + 1, nc ),
                              dd = point( k, ring + 1, nd );
                const Color fold = scaleColor( trunk, 1.0f + 0.05f * std::sin( Tau * static_cast<float>( k ) * 5.0f / 16.0f ) );
                m.triSmooth( a, dd, cc, na, nd, nc, fold, fold, fold );
                m.triSmooth( a, cc, b, na, nc, nb, fold, fold, fold );
            }
        for ( int i = 0; i < 6; ++i )
        {
            const float   a = Tau * static_cast<float>( i ) / 6.0f + 0.5f * v;
            const Vector3 tip = { std::cos( a ) * 3.2f, h + 2.0f + 0.6f * std::sin( a * 3.0f ), std::sin( a ) * 3.2f };
            m.tube( Vector3{ 0, h - 0.3f, 0 }, tip, 0.3f, 5, trunk );
            if ( v == 0 ) m.blob( tip, Vector3{ 1.2f, 0.6f, 1.2f }, rgb( 92, 122, 60 ), 641 + i, 0.5f );
        }
    }
    for ( int v = 0; v < 3; ++v )
    {   // Eucalyptus: a pale leaning trunk, a thin blue-green crown.
        MeshBuilder &m = add( PropKindE::EUCALYPTUS, 0.5f );
        const float  h = 13.0f + 2.0f * static_cast<float>( v );
        const Color  trunk = rgb( 222, 214, 200 );
        m.tube( Vector3{ 0, 0, 0 }, Vector3{ 0.6f * v - 0.6f, h * 0.6f, 0 }, 0.3f, 6, trunk );
        m.tube( Vector3{ 0.6f * v - 0.6f, h * 0.6f, 0 }, Vector3{ 0.6f * v - 1.6f, h, 0.6f }, 0.2f, 5, trunk );
        m.tube( Vector3{ 0.6f * v - 0.6f, h * 0.6f, 0 }, Vector3{ 0.6f * v + 0.8f, h * 0.95f, -0.4f }, 0.18f, 5,
                trunk );
        const Color leaf = rgb( 104, 138, 116 );
        m.blob( Vector3{ 0.6f * v - 1.6f, h + 0.5f, 0.6f }, Vector3{ 2.2f, 1.4f, 2.0f }, leaf, 651 + v, 0.6f );
        m.blob( Vector3{ 0.6f * v + 0.8f, h + 0.2f, -0.4f }, Vector3{ 1.8f, 1.2f, 1.8f }, scaleColor( leaf, 1.08f ),
                661 + v, 0.6f );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Joshua tree: forked arms with spiky tufts.
        MeshBuilder &m = add( PropKindE::JOSHUA_TREE, 0.4f );
        const Color  trunk = rgb( 120, 104, 84 ), tuft = rgb( 96, 116, 64 );
        m.tube( Vector3{ 0, 0, 0 }, Vector3{ 0, 2.6f, 0 }, 0.25f, 6, trunk );
        for ( int i = 0; i < 3 + v; ++i )
        {
            const float   a = Tau * static_cast<float>( i ) / static_cast<float>( 3 + v ) + 0.7f * v;
            const Vector3 mid = { std::cos( a ) * 1.0f, 3.6f, std::sin( a ) * 1.0f };
            const Vector3 tip = { std::cos( a ) * 1.5f, 4.6f + 0.4f * i, std::sin( a ) * 1.5f };
            m.tube( Vector3{ 0, 2.6f, 0 }, mid, 0.18f, 5, trunk );
            m.tube( mid, tip, 0.15f, 5, trunk );
            m.blob( tip, Vector3{ 0.5f, 0.55f, 0.5f }, tuft, 671 + i, 0.9f );
        }
    }
    for ( int v = 0; v < 2; ++v )
    {   // Agave: a rosette of stiff blue leaves.
        MeshBuilder &m = add( PropKindE::AGAVE, 0.0f );
        const Color  leaf = rgb( 96, 150, 150 - v * 10 );
        for ( int i = 0; i < 12; ++i )
        {
            const float   a = Tau * static_cast<float>( i ) / 12.0f + 0.3f * ( i % 2 );
            const float   r = i % 2 ? 0.9f : 1.2f;
            const Vector3 tip = { std::cos( a ) * r, i % 2 ? 1.2f : 0.7f, std::sin( a ) * r };
            const Vector3 s = { -std::sin( a ) * 0.18f, 0, std::cos( a ) * 0.18f };
            m.tri( Vector3Add( Vector3{ 0, 0.15f, 0 }, s ), tip, Vector3Subtract( Vector3{ 0, 0.15f, 0 }, s ),
                   i % 2 ? leaf : scaleColor( leaf, 0.85f ) );
        }
    }
    for ( int v = 0; v < 2; ++v )
    {   // Prickly pear: pads on pads, a few flowers.
        MeshBuilder  &m = add( PropKindE::PRICKLY_PEAR, 0.5f );
        const Color   pad = rgb( 92, 132, 70 );
        const Vector3 pads[] = {
            { 0, 0.6f, 0 }, { 0.5f, 1.4f, 0.1f }, { -0.5f, 1.3f, -0.1f }, { 0.2f, 2.1f, 0 }, { -0.8f, 2.0f, 0.2f }
        };
        for ( int i = 0; i < 4 + v; ++i )
            m.blob( pads[i], Vector3{ 0.45f, 0.55f, 0.12f }, scaleColor( pad, 0.9f + 0.05f * i ), 681 + i, 0.2f );
        m.blob( Vector3{ 0.2f, 2.65f, 0 }, Vector3{ 0.1f, 0.1f, 0.1f }, rgb( 240, 200, 60 ), 691, 0.2f );
        m.blob( Vector3{ 0.7f, 1.95f, 0.1f }, Vector3{ 0.1f, 0.1f, 0.1f }, rgb( 220, 70, 90 ), 692, 0.2f );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Banana: a soft trunk and huge drooping leaves.
        MeshBuilder &m = add( PropKindE::BANANA, 0.3f );
        const float  h = 3.0f + 0.6f * static_cast<float>( v );
        m.cylinder( Vector3{ 0, 0, 0 }, 0.22f, 0.16f, h, 6, rgb( 110, 130, 70 ) );
        fronds( m, Vector3{ 0, h, 0 }, 7, 2.6f, 1.0f, rgb( 90, 160, 56 ), 0.5f * v );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Lebanon cedar: flat tiers.
        MeshBuilder &m = add( PropKindE::CEDAR, 0.8f );
        m.tube( Vector3{ 0, 0, 0 }, Vector3{ 0, 12.0f, 0 }, 0.5f, 6, bark );
        for ( int i = 0; i < 4; ++i )
        {
            const float f = static_cast<float>( i ), w = 5.5f - 1.1f * f;
            m.blob( Vector3{ 0.4f * ( v ? f : -f ) * 0.3f, 3.5f + 2.6f * f, 0 }, Vector3{ w, 0.7f, w * 0.85f },
                    rgb( 40 + 4 * i, 78 + 4 * i, 52 ), 701 + i + 10 * v, 0.4f );
        }
    }
    for ( int v = 0; v < 2; ++v )
    {   // Redwood: a huge red trunk, the crown high above.
        MeshBuilder &m = add( PropKindE::REDWOOD, 2.6f );
        const float  h = 34.0f + 6.0f * static_cast<float>( v );
        m.cylinder( Vector3{ 0, 0, 0 }, 2.4f, 1.2f, h, 9, rgb( 138, 70, 50 ) );
        for ( int i = 0; i < 4; ++i )
        {
            const float f = static_cast<float>( i );
            m.cylinder( Vector3{ 0, h * 0.5f + 5.0f * f, 0 }, 4.0f - 0.7f * f, 0.0f, 9.0f, 7,
                        rgb( 34 + 4 * i, 72 + 3 * i, 46 ), {}, 0.5f * f );
        }
    }
    for ( int v = 0; v < 2; ++v )
    {   // Quindio wax palm: a very tall pale stem.
        MeshBuilder &m = add( PropKindE::WAX_PALM, 0.4f );
        const float  h = 30.0f + 8.0f * static_cast<float>( v );
        m.cylinder( Vector3{ 0, 0, 0 }, 0.35f, 0.25f, h, 6, rgb( 196, 196, 186 ) );
        fronds( m, Vector3{ 0, h, 0 }, 9, 3.6f, 1.6f, rgb( 70, 120, 64 ), 0.4f * v );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Dragon's blood tree: a fan of branches holding a dense umbrella.
        MeshBuilder &m = add( PropKindE::DRAGON_TREE, 0.6f );
        const Color  trunk = rgb( 160, 150, 132 );
        m.cylinder( Vector3{ 0, 0, 0 }, 0.6f, 0.45f, 2.6f, 7, trunk );
        for ( int i = 0; i < 8; ++i )
        {
            const float a = Tau * static_cast<float>( i ) / 8.0f + 0.3f * v;
            m.tube( Vector3{ 0, 2.5f, 0 }, Vector3{ std::cos( a ) * 2.6f, 4.6f, std::sin( a ) * 2.6f }, 0.16f, 4,
                    trunk );
        }
        m.blob( Vector3{ 0, 5.2f, 0 }, Vector3{ 4.2f, 1.1f, 4.0f }, rgb( 54, 92, 52 ), 711 + v, 0.25f );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Tree fern.
        MeshBuilder &m = add( PropKindE::TREE_FERN, 0.3f );
        const float  h = 4.0f + 1.5f * static_cast<float>( v );
        m.cylinder( Vector3{ 0, 0, 0 }, 0.3f, 0.22f, h, 6, rgb( 70, 54, 40 ) );
        fronds( m, Vector3{ 0, h, 0 }, 10, 2.8f, 0.8f, rgb( 74, 132, 56 ), 0.3f * v );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Lupins: a clump of flower spikes.
        MeshBuilder &m = keyed( PropKindE::LUPIN, 0.0f, FacingE::FREE, rgb( 150, 90, 200 ) );
        for ( int i = 0; i < 6; ++i )
        {
            const float a = Tau * static_cast<float>( i ) / 6.0f + v, r = 0.25f + 0.15f * ( i % 2 );
            const float h = 0.9f + 0.25f * ( ( i + v ) % 3 );
            m.cylinder( Vector3{ std::cos( a ) * r, 0, std::sin( a ) * r }, 0.03f, 0.03f, h * 0.5f, 4,
                        rgb( 70, 120, 60 ) );
            m.cylinder( Vector3{ std::cos( a ) * r, h * 0.5f, std::sin( a ) * r }, 0.12f, 0.02f, h * 0.6f, 5,
                        keyA( 0.8f + 0.2f * ( i % 2 ) ) );
        }
        m.blob( Vector3{ 0, 0.25f, 0 }, Vector3{ 0.5f, 0.25f, 0.5f }, rgb( 76, 124, 64 ), 721 + v, 0.5f );
    }
    for ( int v = 0; v < 2; ++v )
    {   // A flowering bush (hydrangea, bougainvillea, rhododendron).
        MeshBuilder &m = keyed( PropKindE::FLOWER_BUSH, 0.0f, FacingE::FREE, rgb( 230, 100, 170 ) );
        m.blob( Vector3{ 0, 0.8f, 0 }, Vector3{ 1.2f, 0.85f, 1.1f }, rgb( 60, 104, 50 ), 731 + v, 0.5f );
        for ( int i = 0; i < 7; ++i )
        {
            const float a = Tau * static_cast<float>( i ) / 7.0f + v;
            m.blob( Vector3{ std::cos( a ) * 0.9f, 0.9f + 0.5f * ( i % 3 ) * 0.5f, std::sin( a ) * 0.8f },
                    Vector3{ 0.35f, 0.3f, 0.35f }, keyA( 0.85f + 0.15f * ( i % 2 ) ), 741 + i, 0.3f );
        }
    }
    for ( int v = 0; v < 3; ++v )
    {   // A low bush in the biome's colour (heather, sagebrush, fynbos, spinifex).
        MeshBuilder &m = keyed( PropKindE::SHRUB, 0.0f, FacingE::FREE, rgb( 84, 112, 60 ) );
        m.blob( Vector3{ 0, 0.4f, 0 }, Vector3{ 0.9f + 0.2f * v, 0.5f, 0.8f + 0.1f * v }, keyA( 0.9f + 0.05f * v ),
                751 + v, 0.6f );
        m.blob( Vector3{ 0.5f, 0.3f, 0.3f }, Vector3{ 0.5f, 0.35f, 0.5f }, keyA( 0.8f ), 761 + v, 0.6f );
    }
    for ( int v = 0; v < 3; ++v )
    {   // A round tree in the biome's colour (maples, jacarandas, flame trees).
        MeshBuilder &m = keyed( PropKindE::BROADLEAF, 0.6f, FacingE::FREE, rgb( 70, 128, 50 ) );
        const float  h = 3.0f + 0.6f * static_cast<float>( v );
        m.tube( Vector3{ 0, 0, 0 }, Vector3{ 0.2f * v, h, 0 }, 0.28f, 6, bark );
        m.blob( Vector3{ 0.2f * v, h + 1.6f, 0 }, Vector3{ 2.6f, 2.0f, 2.4f }, keyA( 0.95f ), 771 + v, 0.45f );
        m.blob( Vector3{ 1.0f, h + 2.4f, 0.6f }, Vector3{ 1.6f, 1.3f, 1.5f }, keyA( 1.0f ), 781 + v, 0.45f );
        m.blob( Vector3{ -0.9f, h + 1.2f, -0.5f }, Vector3{ 1.4f, 1.1f, 1.3f }, keyA( 0.85f ), 791 + v, 0.45f );
    }
    // A rounded row along the road: two flanks leaning in and a crown, as the fields' rows look (FieldDraw.cpp), in
    // lengths that rise and fall a little.
    auto roundRow = []( MeshBuilder &m, float x, float half, float foot, float high, Color top, Color side, int seed )
    {
        const size_t first = m.vertexCount();
        for ( int i = 0; i < 4; ++i )
        {
            const float z0 = -2.9f + 1.45f * static_cast<float>( i ), z1 = z0 + 1.45f;
            const float h0 = high * ( 1.0f + 0.07f * static_cast<float>( ( i + seed ) % 3 - 1 ) ),
                        h1 = high * ( 1.0f + 0.07f * static_cast<float>( ( i + 1 + seed ) % 3 - 1 ) );
            for ( float s : { -1.0f, 1.0f } )
            {
                m.quad( Vector3{ x + s * half, foot, z0 }, Vector3{ x + s * half, foot, z1 }, Vector3{ x + s * half * 0.8f, h1 * 0.78f, z1 },
                        Vector3{ x + s * half * 0.8f, h0 * 0.78f, z0 }, side );
                m.quad( Vector3{ x + s * half * 0.8f, h0 * 0.78f, z0 }, Vector3{ x + s * half * 0.8f, h1 * 0.78f, z1 }, Vector3{ x, h1, z1 },
                        Vector3{ x, h0, z0 }, scaleColor( top, i % 2 ? 1.08f : 1.0f ) );
            }
            for ( const auto &[z, h] : { std::pair{ z0, h0 }, std::pair{ z1, h1 } } )
            {
                if ( std::abs( z ) < 2.8f ) continue;
                m.tri( Vector3{ x - half, foot, z }, Vector3{ x - half * 0.8f, h * 0.78f, z }, Vector3{ x, h, z }, side );
                m.tri( Vector3{ x - half, foot, z }, Vector3{ x, h, z }, Vector3{ x + half, foot, z }, side );
                m.tri( Vector3{ x + half, foot, z }, Vector3{ x, h, z }, Vector3{ x + half * 0.8f, h * 0.78f, z }, side );
            }
        }
        // Rounded off and broken into leaves.
        m.smoothNormals( first, 75.0f );
        m.leaves( first );
    };
    for ( int v = 0; v < 2; ++v )
    {   // Vineyard: four rows on posts and wires, parallel to the road.
        MeshBuilder &m = add( PropKindE::VINE_ROW, 0.0f, FacingE::ALONG );
        const Color  vine = v ? rgb( 86, 120, 50 ) : rgb( 72, 110, 46 );
        for ( int r = 0; r < 4; ++r )
        {
            const float x = -3.3f + 2.2f * static_cast<float>( r );
            roundRow( m, x, 0.34f, 0.45f, 1.45f, scaleColor( vine, 1.14f ), vine, r + v );
            for ( float z : { -2.9f, 0.0f, 2.9f } )
                m.box( Vector3{ x, 0.8f, z }, Vector3{ 0.05f, 0.8f, 0.05f }, rgb( 120, 100, 80 ) );
            m.box( Vector3{ x, 0.45f, 0 }, Vector3{ 0.012f, 0.012f, 2.9f }, rgb( 150, 150, 150 ) );
        }
    }
    for ( int v = 0; v < 2; ++v )
    {   // Tea: a carpet of low flat cushions, narrow pickers' paths between the rows.
        MeshBuilder &m = add( PropKindE::TEA_ROW, 0.0f, FacingE::ALONG );
        const Color  tea = rgb( 64 + 8 * v, 128, 52 );
        for ( int r = 0; r < 4; ++r )
        {
            const float x = -2.1f + 1.4f * static_cast<float>( r );
            teaRow( m, Vector3{ x, 0.0f, -2.9f }, Vector3{ x, 0.0f, 2.9f }, Vector3{ 0.57f, 0.0f, 0.0f }, 0.68f, 3,
                    scaleColor( tea, 1.14f ), scaleColor( tea, 0.86f ), static_cast<uint64_t>( r + v * 7 ) );
        }
    }
    for ( int v = 0; v < 3; ++v )
    {   // Date palm: a dense crown with fruit.
        MeshBuilder  &m = add( PropKindE::DATE_PALM, 0.4f );
        const float   h = 8.0f + 2.0f * static_cast<float>( v );
        const Vector3 top = { 0.4f * v - 0.4f, h, 0 };
        m.tube( Vector3{ 0, 0, 0 }, top, 0.32f, 6, rgb( 130, 106, 80 ) );
        fronds( m, top, 14, 3.4f, 1.4f, rgb( 82, 120, 70 ), 0.2f * v );
        fronds( m, Vector3Add( top, Vector3{ 0, 0.4f, 0 } ), 7, 2.4f, -0.8f, rgb( 96, 136, 76 ), 0.5f );
        for ( int i = 0; i < 3; ++i )
        {
            const float a = Tau * i / 3.0f;
            m.blob( Vector3{ top.x + std::cos( a ) * 0.5f, h - 0.5f, std::sin( a ) * 0.5f },
                    Vector3{ 0.25f, 0.4f, 0.25f }, rgb( 200, 120, 40 ), 811 + i, 0.4f );
        }
    }
    for ( int v = 0; v < 2; ++v )
    {   // Mangrove: stilt roots under a dark crown.
        MeshBuilder &m = add( PropKindE::MANGROVE, 0.6f );
        const Color  root = rgb( 110, 92, 76 );
        for ( int i = 0; i < 6; ++i )
        {
            const float a = Tau * static_cast<float>( i ) / 6.0f + 0.4f * v;
            m.tube( Vector3{ 0, 1.6f, 0 }, Vector3{ std::cos( a ) * 1.6f, 0.9f, std::sin( a ) * 1.6f }, 0.08f, 4,
                    root );
            m.tube( Vector3{ std::cos( a ) * 1.6f, 0.9f, std::sin( a ) * 1.6f },
                    Vector3{ std::cos( a ) * 2.0f, -0.6f, std::sin( a ) * 2.0f }, 0.07f, 4, root );
        }
        m.tube( Vector3{ 0, 1.6f, 0 }, Vector3{ 0, 4.0f, 0 }, 0.2f, 5, root );
        m.blob( Vector3{ 0, 4.8f, 0 }, Vector3{ 2.6f, 1.6f, 2.4f }, rgb( 46, 92, 50 ), 821 + v, 0.5f );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Supertree: a steel funnel grown with plants, a lit crown.
        MeshBuilder &m = add( PropKindE::SUPERTREE, 2.0f );
        const float  h = 25.0f + 8.0f * static_cast<float>( v );
        m.cylinder( Vector3{ 0, 0, 0 }, 1.2f, 2.0f, h * 0.6f, 10, rgb( 120, 70, 110 ) );
        m.cylinder( Vector3{ 0, h * 0.6f, 0 }, 2.0f, 7.5f, h * 0.4f, 12, rgb( 96, 120, 70 ) );
        m.cylinder( Vector3{ 0, h, 0 }, 7.5f, 7.0f, 0.8f, 16, rgb( 220, 120, 220 ), Mat{ 0.45f, 0.0f } );
        for ( int i = 0; i < 8; ++i )
        {
            const float a = Tau * i / 8.0f;
            m.tube( Vector3{ std::cos( a ) * 1.6f, h * 0.35f, std::sin( a ) * 1.6f },
                    Vector3{ std::cos( a ) * 7.2f, h, std::sin( a ) * 7.2f }, 0.18f, 4, rgb( 150, 80, 130 ) );
        }
    }

    // ---- Landforms --------------------------------------------------------------------------------------------------
    for ( int v = 0; v < 4; ++v )
    {   // Karst tower: steep limestone (A) that breaks out of the woods (B) climbing its flanks.
        MeshBuilder &m = keyed( PropKindE::KARST, 0.0f, FacingE::FREE, rgb( 150, 152, 142 ), rgb( 60, 110, 52 ) );
        const struct
        {
            float x, z;      ///< where it stands
            float w, h, d;   ///< its size: across, high, along
            float table;     ///< its form, as in RockSpec
            bool  wood;      ///< grown over
        } towers[4][3] = {
            { { 2, 1, 20, 42, 19, 0.45f, false }, { -4, -3, 21, 37, 22, 0.2f, true }, { 3, -10, 12, 15, 12, 0.1f, true } },
            { { 3, 4, 17, 52, 17, 0.5f, false }, { -3, 1, 19, 47, 20, 0.3f, true }, { 1, -10, 15, 29, 14, 0.35f, true } },
            { { -2, 0, 24, 33, 27, 0.25f, true }, { 5, 5, 16, 28, 17, 0.55f, false }, { 6, -8, 13, 21, 14, 0.5f, false } },
            { { 0, 0, 16, 47, 15, 0.4f, true }, { 4, 2, 13, 38, 13, 0.6f, false }, { -3, 9, 15, 20, 13, 0.15f, true } } };
        for ( size_t i = 0; i < 3; ++i )
        {
            const auto &t = towers[v][i];
            RockSpec    r;
            r.m_at = { t.x, 0, t.z };
            r.m_size = { t.w, t.h, t.d };
            r.m_col = t.wood ? keyB( 0.9f ) : keyA( 0.95f );
            r.m_top = keyB( 1.0f );
            r.m_table = t.table;
            r.m_rough = t.wood ? 1.1f : 1.5f;
            r.m_seed = 901 + static_cast<uint64_t>( v ) * 10 + i;
            buildRock( m, r );
            if ( t.h < 25.0f ) continue;   // the high ones carry a tuft of trees
            m.blob( Vector3{ t.x, t.h - 2.4f, t.z }, Vector3{ t.w * 0.2f, 3.9f, t.d * 0.2f }, keyB( 0.8f ),
                    921 + v * 4 + static_cast<int>( i ), 0.5f );
        }
    }
    for ( int v = 0; v < 3; ++v )
    {   // Sea stack.
        MeshBuilder &m = keyed( PropKindE::SEA_STACK, 0.0f, FacingE::FREE, rgb( 206, 170, 120 ) );
        const float  h = 26.0f + 8.0f * static_cast<float>( v );
        m.cylinder( Vector3{ 0, -6.0f, 0 }, 9.0f, 5.0f, h + 6.0f, 7, keyA( 0.9f ), {}, 0.4f * v );
        m.blob( Vector3{ 0.5f, h, 0 }, Vector3{ 5.2f, 2.0f, 5.0f }, keyA( 1.0f ), 941 + v, 0.4f );
        m.cylinder( Vector3{ 0, -6.0f, 0 }, 10.5f, 9.0f, 7.0f, 8, keyA( 0.75f ) );
    }
    for ( int v = 0; v < 3; ++v )
    {   // Fairy chimneys: cones of tuff with dark caps.
        MeshBuilder &m = add( PropKindE::FAIRY_CHIMNEY, 2.0f );
        const Color  tuff = rgb( 222, 200, 170 ), cap = rgb( 120, 96, 78 );
        for ( int i = 0; i < 2 + v; ++i )
        {
            const float x = -4.0f + 4.0f * i, h = 9.0f + 3.0f * ( ( i + v ) % 3 ), r = 2.6f + 0.4f * ( i % 2 );
            m.cylinder( Vector3{ x, 0, 0.8f * i }, r, 0.7f, h, 8, tuff );
            m.blob( Vector3{ x, h + 0.4f, 0.8f * i }, Vector3{ 1.2f, 0.8f, 1.2f }, cap, 951 + i + v * 5, 0.3f );
        }
    }
    for ( int v = 0; v < 4; ++v )
    {   // Rock pillar: uneven courses of stone with dark joints between, a lower needle at its side, rubble at its foot.
        // The second colour is what lies on its shoulders: bushes in the wet, bare rock in the desert.
        MeshBuilder &m = keyed( PropKindE::PILLAR, 0.0f, FacingE::FREE, rgb( 168, 156, 136 ), rgb( 60, 100, 56 ) );
        static const float Stout[4] = { 1.75f, 1.0f, 2.3f, 1.35f };   // no two alike: a needle, two towers, a block of a rock
        const float  h = 46.0f + 11.0f * static_cast<float>( v ), wide = Stout[v];
        const auto   wave = [ v ]( int i, float f ) { return std::sin( f * static_cast<float>( i + 1 ) + 1.7f * v ); };
        constexpr int Courses = 9;
        float         y = -4.0f;
        for ( int i = 0; i < Courses; ++i )
        {
            const float t = static_cast<float>( i ) / static_cast<float>( Courses - 1 );
            const float tall = ( h + 4.0f ) / Courses * ( 1.0f + 0.32f * wave( i, 2.3f ) * ( i + 1 < Courses ? 1.0f : 0.0f ) );
            const float r = wide * lerpf( 7.2f, 4.3f, t ) * ( 1.0f + 0.13f * wave( i, 4.1f ) / wide );
            const float x = 0.7f * wide * wave( i, 1.9f ), z = 0.6f * wide * wave( i, 3.1f );
            m.cylinder( Vector3{ x, y, z }, r * 1.03f, r * 0.94f, tall, 7, keyA( 0.93f + 0.08f * wave( i, 5.3f ) ), {},
                        0.6f * v + 0.45f * i );
            if ( i % 2 == 1 )
                m.cylinder( Vector3{ x, y + tall - 0.35f, z }, r * 1.0f, r * 1.0f, 0.7f, 7, keyA( 0.68f ), {},
                            0.6f * v + 0.45f * i + 0.2f );
            y += tall;
        }
        const float a = 1.3f * v, sx = std::cos( a ) * 6.0f * wide, sz = std::sin( a ) * 5.0f * wide, low = h * ( 0.42f + 0.07f * v );
        m.cylinder( Vector3{ sx, -4.0f, sz }, 3.8f * wide, 2.9f * wide, low * 0.55f + 4.0f, 6, keyA( 0.84f ), {}, 0.3f * v );
        m.cylinder( Vector3{ sx * 0.94f, low * 0.55f, sz * 0.94f }, 2.7f * wide, 1.2f * wide, low * 0.45f, 6, keyA( 0.92f ), {}, 0.9f );
        m.blob( Vector3{ sx * 0.94f, low, sz * 0.94f }, Vector3{ 1.5f * wide, 1.0f, 1.4f * wide }, keyB( 0.9f ), 965 + v, 0.5f );
        m.blob( Vector3{ 0, 0, 0 }, Vector3{ 10.5f * wide, 2.6f, 9.8f * wide }, keyA( 0.78f ), 981 + v, 0.5f );
        m.blob( Vector3{ 0.4f, y, 0 }, Vector3{ 4.2f * wide, 1.3f, 4.0f * wide }, keyB( 0.95f ), 961 + v, 0.55f );
        for ( int i = 0; i < 3; ++i )
            m.blob( Vector3{ ( -2.1f + 2.0f * i ) * wide, y + 1.2f, 0.9f * wide * wave( i, 2.0f ) },
                    Vector3{ 1.0f, 1.9f - 0.4f * ( i % 2 ), 1.0f }, keyB( 0.8f + 0.08f * i ), 991 + i + 3 * v, 0.5f );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Natural arch: a bow of weathered rock, thick at its feet and thin at the crown, on a heap of its own rubble.
        MeshBuilder &m = keyed( PropKindE::ARCH, 0.0f, FacingE::FREE, rgb( 200, 112, 70 ) );
        const float  span = 22.0f + 8.0f * v, h = 21.0f + 4.0f * v;
        constexpr int Stones = 13;
        for ( int i = 0; i < Stones; ++i )
        {
            const float t = static_cast<float>( i ) / static_cast<float>( Stones - 1 );
            const float a = t * 3.14159f, foot = std::fabs( std::cos( a ) );
            const float x = -span * 0.5f * std::cos( a ) * ( i * 2 < Stones ? 1.08f : 0.94f );
            const float thick = 2.3f + 2.6f * foot * foot + 0.35f * std::sin( 2.7f * i + v );
            m.blob( Vector3{ x, h * std::pow( std::sin( a ), 0.7f ), 0.5f * std::sin( 1.9f * i ) },
                    Vector3{ thick * 1.15f, thick * 1.1f, thick }, keyA( 0.9f + 0.09f * std::sin( 3.3f * i + v ) ),
                    1071 + i + 20 * v, 0.28f );
        }
        for ( int side = -1; side <= 1; side += 2 )
        {   // The feet stand in stacked layers.
            const float x = side * span * 0.52f;
            m.cylinder( Vector3{ x, -2.0f, 0 }, 6.4f, 5.4f, 5.0f, 8, keyA( 0.8f ), {}, 0.4f * v );
            m.cylinder( Vector3{ x, 3.0f, 0.3f }, 5.6f, 4.4f, 5.0f, 8, keyA( 0.94f ), {}, 0.7f );
            m.cylinder( Vector3{ x, 2.7f, 0.2f }, 5.5f, 5.5f, 0.6f, 8, keyA( 0.66f ), {}, 0.5f );
            m.blob( Vector3{ x * 1.25f, -0.4f, side * 3.5f }, Vector3{ 5.2f, 2.0f, 4.2f }, keyA( 0.78f ), 1111 + side + 5 * v,
                    0.45f );
        }
    }
    for ( int v = 0; v < 3; ++v )
    {   // Sand dune: a long ridge.
        MeshBuilder &m = keyed( PropKindE::DUNE, 0.0f, FacingE::FREE, rgb( 222, 156, 92 ) );
        const float  l = 40.0f + 12.0f * v, h = 10.0f + 4.0f * v;
        m.blob( Vector3{ 0, -h * 0.25f, 0 }, Vector3{ l * 0.45f, h, l * 0.3f }, keyA( 1.0f ), 981 + v, 0.12f );
        m.blob( Vector3{ l * 0.25f, -h * 0.4f, l * 0.15f }, Vector3{ l * 0.3f, h * 0.7f, l * 0.25f }, keyA( 0.9f ),
                991 + v, 0.12f );
    }
    for ( int v = 0; v < 3; ++v )
    {   // Kopje: rounded granite boulders piled up.
        MeshBuilder &m = add( PropKindE::KOPJE, 3.0f );
        const Color  granite = rgb( 168, 146, 124 );
        for ( int i = 0; i < 6; ++i )
        {
            const float a = Tau * i / 6.0f + v;
            const float r = 2.0f + 0.8f * ( ( i + v ) % 3 );
            m.blob( Vector3{ std::cos( a ) * 3.0f, r * 0.7f + ( i == 5 ? 2.5f : 0.0f ), std::sin( a ) * 2.5f },
                    Vector3{ r, r * 0.8f, r * 0.9f }, scaleColor( granite, 0.9f + 0.04f * i ), 1001 + i + v * 7,
                    0.15f );
        }
    }
    for ( int v = 0; v < 3; ++v )
    {   // White desert chalk mushroom.
        MeshBuilder &m = add( PropKindE::CHALK_ROCK, 1.5f );
        const float  h = 3.0f + 1.5f * v;
        m.cylinder( Vector3{ 0, 0, 0 }, 1.6f, 0.8f, h, 7, rgb( 230, 224, 210 ) );
        m.blob( Vector3{ 0.3f, h + 0.6f, 0 }, Vector3{ 2.6f + 0.5f * v, 1.2f, 2.2f }, rgb( 244, 240, 230 ), 1011 + v,
                0.35f );
    }
    for ( int v = 0; v < 3; ++v )
    {   // Standing stone.
        MeshBuilder &m = add( PropKindE::MENHIR, 0.6f );
        const float  h = 2.6f + 1.2f * v;
        m.taperedBox( Vector3{ 0, -0.2f, 0 }, Vector2{ 0.7f, 0.45f }, Vector3{ 0.1f * v, h, 0 },
                      Vector2{ 0.35f, 0.25f }, rgb( 150 + 6 * v, 148, 140 ) );
        m.blob( Vector3{ 0.1f * v, h, 0 }, Vector3{ 0.38f, 0.25f, 0.28f }, rgb( 156, 152, 144 ), 1021 + v, 0.3f );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Moai.
        MeshBuilder &m = add( PropKindE::MOAI, 1.0f, FacingE::ROAD );
        const Color  tuff = rgb( 98, 88, 80 );
        m.taperedBox( Vector3{ 0, 0, 0 }, Vector2{ 1.0f, 1.3f }, Vector3{ 0, 3.0f, 0 }, Vector2{ 0.9f, 1.1f }, tuff );
        m.taperedBox( Vector3{ 0, 3.0f, 0 }, Vector2{ 0.85f, 0.95f }, Vector3{ 0.1f, 6.2f, 0 }, Vector2{ 0.75f, 0.85f },
                      tuff );
        m.box( Vector3{ 0.85f, 5.0f, 0 }, Vector3{ 0.3f, 0.25f, 0.9f }, scaleColor( tuff, 0.9f ) );
        m.taperedBox( Vector3{ 0.8f, 3.9f, 0 }, Vector2{ 0.35f, 0.3f }, Vector3{ 1.05f, 5.0f, 0 },
                      Vector2{ 0.1f, 0.2f }, scaleColor( tuff, 1.08f ) );
        m.box( Vector3{ 0.82f, 3.5f, 0 }, Vector3{ 0.2f, 0.15f, 0.5f }, scaleColor( tuff, 0.8f ) );
        if ( v == 1 ) m.cylinder( Vector3{ 0.1f, 6.2f, 0 }, 0.85f, 0.8f, 1.1f, 8, rgb( 150, 72, 52 ) );
    }
    for ( int v = 0; v < 2; ++v )
    {   // A great lone rock (Uluru).
        MeshBuilder &m = keyed( PropKindE::MONOLITH, 0.0f, FacingE::FREE, rgb( 192, 84, 42 ) );
        m.blob( Vector3{ 0, 4.0f, 0 }, Vector3{ 60.0f + 15.0f * v, 26.0f, 30.0f }, keyA( 1.0f ), 1031 + v, 0.15f );
        m.blob( Vector3{ 20.0f, 0.0f, 10.0f }, Vector3{ 30.0f, 18.0f, 18.0f }, keyA( 0.85f ), 1041 + v, 0.2f );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Table mountain: a wall of uneven buttresses with dark courses, scree at its foot, bushes on the flat top; one of
        // the two has a waterfall.
        MeshBuilder &m = keyed( PropKindE::TEPUI, 0.0f, FacingE::FREE, rgb( 120, 96, 86 ), rgb( 76, 108, 60 ) );
        const float  w = 70.0f + 20.0f * v, h = 70.0f;
        const auto   wave = [ v ]( int i, float f ) { return std::sin( f * static_cast<float>( i + 1 ) + 2.1f * v ); };
        m.taperedBox( Vector3{ 0, -5.0f, 0 }, Vector2{ w * 0.86f, w * 0.5f }, Vector3{ 0, h * 0.97f, 0 },
                      Vector2{ w * 0.8f, w * 0.45f }, keyA( 0.8f ) );
        constexpr int Walls = 17;
        for ( int i = 0; i < Walls; ++i )
        {
            const float a = Tau * i / Walls + 0.1f * wave( i, 1.7f );
            const float r = w * ( 0.17f + 0.045f * wave( i, 2.9f ) );
            const float x = std::cos( a ) * w * 0.8f, z = std::sin( a ) * w * 0.45f;
            const float top = h * ( 0.97f + 0.05f * wave( i, 4.3f ) );
            const Color rock = keyA( 0.93f + 0.1f * wave( i, 3.7f ) );
            m.cylinder( Vector3{ x, -5.0f, z }, r * 1.16f, r, top * 0.6f + 5.0f, 6, rock, {}, 0.9f * i );
            m.cylinder( Vector3{ x, top * 0.6f, z }, r * 1.03f, r * 1.03f, h * 0.025f, 6, keyA( 0.62f ), {}, 0.9f * i );
            m.cylinder( Vector3{ x, top * 0.625f, z }, r * 0.96f, r * 0.86f, top * 0.375f, 6, rock, {}, 0.9f * i + 0.3f );
            m.blob( Vector3{ x * 0.97f, top, z * 0.97f }, Vector3{ r * 0.95f, 2.2f, r * 0.95f }, keyB( 0.86f ), 1151 + i + 20 * v,
                    0.45f );
            if ( i % 2 == 0 )   // Scree, overgrown.
                m.blob( Vector3{ x * 1.16f, 0.0f, z * 1.25f }, Vector3{ r * 1.9f, h * ( 0.24f + 0.05f * wave( i, 5.1f ) ), r * 1.7f },
                        keyB( 0.72f + 0.06f * wave( i, 1.3f ) ), 1191 + i + 20 * v, 0.35f );
        }
        m.blob( Vector3{ 0, h * 0.98f, 0 }, Vector3{ w * 0.86f, 4.5f, w * 0.5f }, keyB( 1.0f ), 1051 + v, 0.3f );
        if ( v == 0 )
            m.quad( Vector3{ w * 1.0f, h * 0.96f, -2.4f }, Vector3{ w * 1.0f, h * 0.96f, 2.4f },
                    Vector3{ w * 1.09f, h * 0.2f, 3.4f }, Vector3{ w * 1.09f, h * 0.2f, -3.4f }, rgb( 236, 240, 244 ),
                    Mat{ 0.25f, 0.3f } );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Volcano: flanks that steepen towards the crater, furrowed by gullies, snow reaching down between the ridges.
        MeshBuilder &m =
            keyed( PropKindE::VOLCANO_CONE, 0.0f, FacingE::FREE, rgb( 104, 96, 92 ), rgb( 240, 244, 250 ) );
        constexpr int          Around = 30, Rings = 8;
        static constexpr float Out[Rings] = { 1.0f, 0.74f, 0.55f, 0.4f, 0.285f, 0.195f, 0.125f, 0.09f };
        static constexpr float Up[Rings] = { 0.0f, 0.13f, 0.27f, 0.43f, 0.61f, 0.79f, 0.95f, 1.0f };
        const float            r = 140.0f + 30.0f * v, h = 98.0f + 15.0f * v;
        const auto             ridge = [v]( int k )
        {
            const float a = Tau * static_cast<float>( ( k + Around ) % Around ) / static_cast<float>( Around );
            return 0.55f * ( k % 2 ? 1.0f : -1.0f ) + 0.3f * std::sin( 3.0f * a + v ) + 0.25f * std::sin( 7.0f * a + 2.0f * v );
        };
        const auto at = [&]( int ring, int k )
        {
            const float a = Tau * static_cast<float>( k ) / static_cast<float>( Around ) + 0.05f * static_cast<float>( ring );
            const float out = r * Out[ring] * ( 1.0f + ( ring > 0 && ring < Rings - 1 ? 0.085f : 0.04f ) * ridge( k ) );
            const float up = h * Up[ring] + ( ring >= Rings - 2 ? 0.03f * h * std::sin( 2.0f * a + 1.3f * v ) : 0.0f );
            return Vector3{ std::cos( a ) * out, up - 8.0f, std::sin( a ) * out };
        };
        for ( int ring = 0; ring + 1 < Rings; ++ring )
            for ( int k = 0; k < Around; ++k )
            {
                // The snow's edge is ragged: it hangs deeper in every second gully.
                const bool  snow = ring >= 4 || ( ring == 3 && ( k * 7 + 3 * v ) % 5 < 2 );
                const float tone = 0.92f + 0.1f * std::sin( 2.3f * static_cast<float>( k ) + 1.1f * static_cast<float>( ring ) );
                m.quad( at( ring, k ), at( ring, k + 1 ), at( ring + 1, k + 1 ), at( ring + 1, k ), snow ? keyB( tone + 0.04f ) : keyA( tone ) );
            }
        // Down into the crater.
        for ( int k = 0; k < Around; ++k )
            m.tri( at( Rings - 1, k ), at( Rings - 1, k + 1 ), Vector3{ 0, h * 0.9f - 8.0f, 0 }, keyA( 0.55f ) );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Granite dome (Half Dome) and sugarloaf.
        MeshBuilder &m = keyed( PropKindE::GRANITE_DOME, 0.0f, FacingE::FREE, rgb( 186, 184, 178 ) );
        if ( v == 0 )
        {
            for ( int i = 0; i < 6; ++i )
            {
                const float f = static_cast<float>( i ) / 6.0f, f1 = static_cast<float>( i + 1 ) / 6.0f;
                m.cylinder( Vector3{ 0, 70.0f * ( 1.0f - std::cos( f * 1.5708f ) ), 0 },
                            45.0f * std::cos( f * 1.4f ) + 5.0f, 45.0f * std::cos( f1 * 1.4f ) + 5.0f,
                            70.0f * ( std::cos( f * 1.5708f ) - std::cos( f1 * 1.5708f ) ), 12,
                            keyA( 0.9f + 0.02f * i ) );
            }
            m.box( Vector3{ 30.0f, 30.0f, 0 }, Vector3{ 12.0f, 32.0f, 40.0f }, keyA( 0.8f ) );
        }
        else
        {
            m.blob( Vector3{ 0, 30.0f, 0 }, Vector3{ 28.0f, 48.0f, 24.0f }, keyA( 0.95f ), 1061, 0.1f );
            m.blob( Vector3{ -10.0f, 4.0f, 0 }, Vector3{ 30.0f, 12.0f, 26.0f }, rgb( 66, 104, 58 ), 1062, 0.4f );
        }
    }
    for ( int v = 0; v < 2; ++v )
    {   // Round hill (the Chocolate Hills, a hillock in the field).
        MeshBuilder &m = keyed( PropKindE::HILLOCK, 0.0f, FacingE::FREE, rgb( 150, 116, 64 ) );
        const float  r = 17.0f + 4.0f * v, h = 21.0f + 6.0f * v;
        constexpr int Around = 16, Rings = 6;
        // A smooth dome that runs out into the field.
        const auto at = [&]( int ring, int k, float *slope )
        {
            const float t = static_cast<float>( ring ) / static_cast<float>( Rings ), a = Tau * static_cast<float>( k ) / static_cast<float>( Around );
            const float out = r * 1.25f * ( 1.0f - t ) * ( 1.0f + 0.05f * std::sin( 2.0f * a + 1.7f * v ) );
            const float lift = std::cos( 0.5f * PI * ( 1.0f - t ) );   // 0 at the rim, 1 on top
            *slope = 0.5f * PI * std::sin( 0.5f * PI * ( 1.0f - t ) ) * h / ( r * 1.25f );
            return Vector3{ std::cos( a ) * out, h * ( 0.62f * lift + 0.38f * lift * lift ) - 1.5f, std::sin( a ) * out };
        };
        const auto normal = [&]( int k, float slope )
        {
            const float a = Tau * static_cast<float>( k ) / static_cast<float>( Around );
            return Vector3Normalize( Vector3{ std::cos( a ) * slope, 1.0f, std::sin( a ) * slope } );
        };
        for ( int ring = 0; ring < Rings; ++ring )
            for ( int k = 0; k < Around; ++k )
            {
                float         s0 = 0.0f, s1 = 0.0f;
                const Vector3 a = at( ring, k, &s0 ), b = at( ring, k + 1, &s0 ), c = at( ring + 1, k + 1, &s1 ), d = at( ring + 1, k, &s1 );
                const Color   col = keyA( 0.86f + 0.028f * static_cast<float>( ring ) + 0.03f * static_cast<float>( ( k * 5 + ring * 3 ) % 3 ) );
                m.triN( a, b, c, normal( k, s0 ), normal( k + 1, s0 ), normal( k + 1, s1 ), col );
                if ( ring + 1 < Rings ) m.triN( a, c, d, normal( k, s0 ), normal( k + 1, s1 ), normal( k, s1 ), col );
            }
    }
    for ( int v = 0; v < 3; ++v )
    {   // Badlands: eroded ridges in bands.
        MeshBuilder &m = keyed( PropKindE::BADLAND, 0.0f, FacingE::FREE, rgb( 206, 178, 146 ), rgb( 168, 112, 90 ) );
        for ( int p = 0; p < 3; ++p )
        {
            const float x = -18.0f + 18.0f * p + 3.0f * v, h = 14.0f + 6.0f * ( ( p + v ) % 3 ), w = 11.0f;
            for ( int b = 0; b < 5; ++b )
            {
                const float y0 = h * b / 5.0f, y1 = h * ( b + 1 ) / 5.0f;
                const float w0 = w * ( 1.0f - 0.85f * b / 5.0f ), w1 = w * ( 1.0f - 0.85f * ( b + 1 ) / 5.0f );
                m.taperedBox( Vector3{ x, y0 - 1.0f, 0 }, Vector2{ w0, w0 * 0.7f }, Vector3{ x, y1 - 1.0f, 0 },
                              Vector2{ w1, w1 * 0.7f }, b % 2 ? keyB( 1.0f ) : keyA( 1.0f ) );
            }
        }
    }
    for ( int v = 0; v < 2; ++v )
    {   // Geyser: a sinter mound and a column of steam.
        MeshBuilder &m = add( PropKindE::GEYSER, 0.0f );
        m.blob( Vector3{ 0, 0, 0 }, Vector3{ 5.0f, 1.2f, 4.5f }, rgb( 222, 212, 186 ), 1081 + v, 0.3f );
        const float  h = 18.0f + 10.0f * v;
        const size_t steam = m.vertexCount();
        // The jet, then puffs that swell and lean with the wind as they rise.
        m.cylinder( Vector3{ 0, 0.6f, 0 }, 0.9f, 0.5f, h * 0.45f, 8, rgb( 236, 242, 246 ), Mat{ 0.18f, 0.0f } );
        constexpr int Puffs = 11;
        for ( int i = 0; i < Puffs; ++i )
        {
            const float f = static_cast<float>( i ) / ( Puffs - 1 );
            const float turn = 2.4f * static_cast<float>( i ), aside = 0.3f + 1.6f * f;
            const float size = 1.1f + 3.6f * f * ( 1.15f - 0.35f * f );
            m.blob( Vector3{ 5.0f * f * f + aside * std::cos( turn ), h * ( 0.1f + 0.92f * f ) + 1.0f, aside * std::sin( turn ) },
                    Vector3{ size, size * 0.95f, size }, rgb( 240 + 8 * ( i % 2 ), 244 + 4 * ( i % 2 ), 248 ), 1091 + i, 0.12f,
                    Mat{ 0.18f, 0.0f } );
        }
        m.smoothNormals( steam, 80.0f );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Terraced hillside: steps of crop held by walls.
        MeshBuilder &m = keyed( PropKindE::TERRACES, 0.0f, FacingE::ALONG, rgb( 112, 162, 64 ), rgb( 126, 98, 70 ) );
        // A low hillock cut into rounded contour steps: a riser of earth with a lip of grass, a broad level tread.
        constexpr int   Sides = 14, Steps = 5;
        constexpr float High = 1.1f;
        auto ring = [v]( int s, int i, float y )
        {
            const float a = 6.2831853f * static_cast<float>( i % Sides ) / Sides;
            const float wave = 1.0f + 0.1f * std::sin( 3.0f * a + static_cast<float>( v ) + 0.6f * static_cast<float>( s ) );
            return Vector3{ 1.2f * static_cast<float>( s ) + std::cos( a ) * ( 25.0f - 4.2f * static_cast<float>( s ) ) * wave, y,
                            std::sin( a ) * ( 17.0f - 3.0f * static_cast<float>( s ) ) * wave };
        };
        for ( int s = 0; s < Steps; ++s )
        {
            const float foot = s == 0 ? -5.0f : High * static_cast<float>( s ), top = High * static_cast<float>( s + 1 );
            const bool  wet = s % 2 && v;
            for ( int i = 0; i < Sides; ++i )
            {
                m.quad( ring( s, i, foot ), ring( s, i + 1, foot ), ring( s, i + 1, top - 0.25f ), ring( s, i, top - 0.25f ),
                        keyB( 0.95f + 0.04f * static_cast<float>( ( i + s ) % 3 ) ) );
                m.quad( ring( s, i, top - 0.25f ), ring( s, i + 1, top - 0.25f ), ring( s, i + 1, top + 0.1f ), ring( s, i, top + 0.1f ),
                        keyA( 0.82f ) );
                m.tri( ring( s, i, top ), Vector3{ 1.2f * static_cast<float>( s ), top, 0 }, ring( s, i + 1, top ),
                       keyA( 0.95f + 0.05f * static_cast<float>( ( i + s ) % 3 ) ), wet ? Water : Mat{} );
                // Plants along the step's front.
                const Vector3 p = Vector3Lerp( ring( s, i, top ), ring( s, i + 1, top ), 0.5f );
                const Vector3 q = { p.x * 0.93f + 0.08f * static_cast<float>( s ), top, p.z * 0.9f };
                m.tri( Vector3{ q.x - 0.7f, top, q.z }, Vector3{ q.x + 0.7f, top, q.z }, Vector3{ q.x, top + 0.55f, q.z + 0.1f },
                       keyA( 1.15f ) );
            }
        }
    }
    for ( int v = 0; v < 2; ++v )
    {   // A rock massif with snow (Fitz Roy, the Matterhorn): ridges run down from the summit and from a lower one beside
        // it, gullies between them; snow lies where it is high and not too steep.
        MeshBuilder  &m = keyed( PropKindE::PEAK, 0.0f, FacingE::FREE, rgb( 120, 118, 120 ), rgb( 244, 246, 250 ) );
        constexpr int Sides = 24, Rings = 9;
        const float   h = 98.0f + 24.0f * v, r = 80.0f;   // as steep as a mountain, not as a needle
        auto          chance = [v]( int i, int k )
        {
            const float x = std::sin( static_cast<float>( i ) * 127.1f + static_cast<float>( k ) * 311.7f + static_cast<float>( v ) * 74.7f ) * 4375.85f;
            return x - std::floor( x );
        };
        auto summit = [h]( float x, float z, float high, float wide, int ridges, float turn )
        {
            const float d = std::min( 1.0f, std::sqrt( x * x + z * z ) / wide );
            const float ridge = 0.5f + 0.5f * std::cos( static_cast<float>( ridges ) * ( std::atan2( z, x ) + turn + 0.5f * d ) );
            return h * high * std::pow( 1.0f - d, 2.5f - 1.1f * ridge );
        };
        auto at = [&]( int k, int i )
        {
            i %= Sides;
            if ( k == Rings ) return Vector3{ 0.0f, h - 10.0f, 0.0f };
            const float a = 6.2831853f * ( static_cast<float>( i ) + 0.5f * ( chance( i, k ) - 0.5f ) ) / Sides;
            const float d = r * ( 1.0f - static_cast<float>( k ) / Rings ) * ( k == 0 ? 0.88f + 0.24f * chance( i, 40 ) : 1.0f );
            const float x = std::cos( a ) * d, z = std::sin( a ) * d;
            if ( k == 0 ) return Vector3{ x, -10.0f, z };
            const float main = summit( x, z, 1.0f, r, 4, 0.4f + static_cast<float>( v ) );
            const float side = summit( x - 0.40f * r, z - 0.14f * r, v ? 0.6f : 0.72f, 0.6f * r, 3, 1.1f );
            const float back = summit( x + 0.28f * r, z - 0.36f * r, 0.5f, 0.55f * r, 3, 0.2f );
            return Vector3{ x, std::max( { main, side, back } ) + h * 0.1f * ( chance( i, k + 7 ) - 0.4f ) - 10.0f, z };
        };
        auto face = [&]( Vector3 a, Vector3 b, Vector3 c, float shade )
        {
            const Vector3 n = Vector3Normalize( Vector3CrossProduct( Vector3Subtract( b, a ), Vector3Subtract( c, a ) ) );
            const float   up = std::abs( n.y ), high = ( a.y + b.y + c.y ) / 3.0f / h;
            // The higher, the steeper the snow holds.
            const bool snow = up > 0.86f - 0.72f * high && high > 0.22f;
            m.tri( a, b, c, snow ? keyB( 0.95f + 0.06f * shade ) : keyA( 0.78f + 0.3f * shade ) );
        };
        for ( int k = 0; k < Rings; ++k )
            for ( int i = 0; i < Sides; ++i )
            {
                face( at( k, i ), at( k, i + 1 ), at( k + 1, i + 1 ), chance( i, k + 20 ) );
                if ( k + 1 < Rings ) face( at( k, i ), at( k + 1, i + 1 ), at( k + 1, i ), chance( i, k + 30 ) );
            }
    }

    // ---- Houses -----------------------------------------------------------------------------------------------------
    for ( int v = 0; v < 3; ++v )
    {   // Cottage: whitewash or stone, a pitched roof, a chimney.
        MeshBuilder &m = keyed( PropKindE::COTTAGE, 4.0f, FacingE::ROAD, rgb( 236, 232, 220 ), rgb( 150, 70, 52 ) );
        const float  hz = 4.5f + 1.0f * v, hx = 3.2f, h = 3.0f + 0.4f * v;
        m.box( Vector3{ 0, h * 0.5f, 0 }, Vector3{ hx, h * 0.5f, hz }, keyA( 1.0f ) );
        gable( m, Vector3{ 0, h, 0 }, hx, hz, 2.6f + 0.6f * ( v == 1 ), 0.4f, keyB( 1.0f ), keyA( 0.95f ) );
        m.box( Vector3{ 0, h + 2.0f, hz - 0.8f }, Vector3{ 0.35f, 1.4f, 0.4f }, keyA( 0.8f ) );
        m.box( Vector3{ hx + 0.02f, 1.0f, 0 }, Vector3{ 0.05f, 1.0f, 0.5f }, rgb( 90 + 40 * v, 50, 40 + 30 * v ) );
        panes( m, Vector3{ hx, 0, -hz }, Vector3{ 0, 0, 1 }, Vector3{ 1, 0, 0 }, hz * 2.0f, h, 1101 + v, 0.6f );
        panes( m, Vector3{ -hx, 0, hz }, Vector3{ 0, 0, -1 }, Vector3{ -1, 0, 0 }, hz * 2.0f, h, 1111 + v, 0.6f );
    }
    for ( int v = 0; v < 3; ++v )
    {   // Cube house with a flat roof: one or two storeys, one with a dome.
        MeshBuilder &m = keyed( PropKindE::FLAT_HOUSE, 4.0f, FacingE::ROAD, rgb( 240, 238, 230 ), rgb( 40, 90, 170 ) );
        const float  h = v == 1 ? 6.4f : 3.4f, hx = 3.4f + 0.4f * v, hz = 3.8f + 0.6f * v;
        m.box( Vector3{ 0, h * 0.5f, 0 }, Vector3{ hx, h * 0.5f, hz }, keyA( 1.0f ) );
        m.box( Vector3{ 0, h + 0.25f, 0 }, Vector3{ hx + 0.1f, 0.25f, hz + 0.1f }, keyA( 0.93f ) );
        m.box( Vector3{ 0, h + 0.05f, 0 }, Vector3{ hx - 0.3f, 0.3f, hz - 0.3f }, keyA( 0.85f ) );
        m.box( Vector3{ hx + 0.03f, 1.05f, -0.8f }, Vector3{ 0.05f, 1.05f, 0.55f }, keyB( 1.0f ) );
        m.box( Vector3{ hx + 0.03f, 2.1f, -0.8f }, Vector3{ 0.06f, 0.06f, 0.75f }, keyB( 0.8f ) );
        panes( m, Vector3{ hx, 0, 0.0f }, Vector3{ 0, 0, 1 }, Vector3{ 1, 0, 0 }, hz, h, 1121 + v, 0.5f, 3.0f, 1.1f );
        panes( m, Vector3{ -hx, 0, hz }, Vector3{ 0, 0, -1 }, Vector3{ -1, 0, 0 }, hz * 2.0f, h, 1131 + v, 0.5f, 3.0f,
               1.1f );
        if ( v == 2 )
        {
            m.cylinder( Vector3{ -1.0f, h, 0 }, 1.8f, 1.8f, 0.6f, 10, keyA( 1.0f ) );
            m.blob( Vector3{ -1.0f, h + 0.6f, 0 }, Vector3{ 1.8f, 1.5f, 1.8f }, keyB( 1.0f ), 1141, 0.0f );
        }
    }
    for ( int v = 0; v < 2; ++v )
    {   // Alpine chalet: stone ground floor, timber above, a wide low roof, a balcony.
        MeshBuilder &m = keyed( PropKindE::CHALET, 5.0f, FacingE::ROAD, rgb( 150, 98, 58 ), rgb( 92, 70, 54 ) );
        const float  hx = 5.0f + v, hz = 5.5f + v;
        m.box( Vector3{ 0, 1.4f, 0 }, Vector3{ hx, 1.4f, hz }, rgb( 214, 210, 200 ) );
        m.box( Vector3{ 0, 4.3f, 0 }, Vector3{ hx, 1.5f, hz }, keyA( 1.0f ) );
        // The gable faces the road: the ridge runs along x.
        const float   rise = 2.8f;
        const Vector3 c = { 0, 5.8f, 0 };
        m.quad( Vector3{ hx + 1.6f, c.y - 0.6f, -hz - 1.6f }, Vector3{ -hx - 1.6f, c.y - 0.6f, -hz - 1.6f },
                Vector3{ -hx - 1.6f, c.y + rise, 0 }, Vector3{ hx + 1.6f, c.y + rise, 0 }, keyB( 1.0f ) );
        m.quad( Vector3{ hx + 1.6f, c.y - 0.6f, hz + 1.6f }, Vector3{ hx + 1.6f, c.y + rise, 0 },
                Vector3{ -hx - 1.6f, c.y + rise, 0 }, Vector3{ -hx - 1.6f, c.y - 0.6f, hz + 1.6f }, keyB( 1.0f ) );
        for ( float s : { -1.0f, 1.0f } )
            m.tri( Vector3{ s * hx, c.y, -hz }, Vector3{ s * hx, c.y, hz }, Vector3{ s * hx, c.y + rise, 0 },
                   keyA( 0.9f ) );
        m.box( Vector3{ hx + 0.8f, 3.4f, 0 }, Vector3{ 0.8f, 0.08f, hz }, keyA( 0.75f ) );
        m.box( Vector3{ hx + 1.55f, 3.9f, 0 }, Vector3{ 0.05f, 0.5f, hz }, keyA( 0.65f ) );
        for ( int i = 0; i < 5; ++i )
            m.blob( Vector3{ hx + 1.6f, 4.5f, -hz + 1.0f + i * ( hz * 2.0f - 2.0f ) / 4.0f },
                    Vector3{ 0.35f, 0.2f, 0.3f }, rgb( 220, 50, 50 ), 1151 + i, 0.4f );
        panes( m, Vector3{ hx, 0, -hz }, Vector3{ 0, 0, 1 }, Vector3{ 1, 0, 0 }, hz * 2.0f, 5.8f, 1161 + v, 0.6f, 2.8f,
               1.0f );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Half-timbered house.
        MeshBuilder &m = keyed( PropKindE::HALF_TIMBER, 4.5f, FacingE::ROAD, rgb( 238, 232, 214 ), rgb( 160, 66, 48 ) );
        const float  hx = 3.6f, hz = 5.0f + 0.8f * v, h = 6.0f;
        const Color  beam = rgb( 76, 54, 40 );
        m.box( Vector3{ 0, h * 0.5f, 0 }, Vector3{ hx, h * 0.5f, hz }, keyA( 1.0f ) );
        gable( m, Vector3{ 0, h, 0 }, hx, hz, 4.2f, 0.4f, keyB( 1.0f ), keyA( 0.96f ) );
        for ( float s : { -1.0f, 1.0f } )
        {
            const float x = s * ( hx + 0.03f );
            for ( float y : { 0.2f, 3.0f, 5.9f } ) m.box( Vector3{ x, y, 0 }, Vector3{ 0.04f, 0.12f, hz }, beam );
            for ( int i = 0; i <= 4; ++i )
                m.box( Vector3{ x, h * 0.5f, -hz + i * hz * 0.5f }, Vector3{ 0.04f, h * 0.5f, 0.12f }, beam );
            for ( int i = 0; i < 4; i += 2 )
            {
                const float z0 = -hz + i * hz * 0.5f, z1 = z0 + hz * 0.5f;
                m.quad( Vector3{ x, 3.0f, z0 }, Vector3{ x, 3.0f, z0 + 0.25f }, Vector3{ x, 5.9f, z1 },
                        Vector3{ x, 5.9f, z1 - 0.25f }, beam );
            }
        }
        panes( m, Vector3{ hx, 0, -hz }, Vector3{ 0, 0, 1 }, Vector3{ 1, 0, 0 }, hz * 2.0f, h, 1171 + v, 0.6f, 2.9f,
               0.9f );
    }
    for ( int v = 0; v < 3; ++v )
    {   // A short terrace: two or three tall narrow houses.
        MeshBuilder &m = keyed( PropKindE::ROW_HOUSES, 6.0f, FacingE::ROAD, rgb( 214, 196, 168 ), rgb( 80, 80, 90 ) );
        const int    n = 2 + ( v == 2 );
        for ( int i = 0; i < n; ++i )
        {
            const float z = ( static_cast<float>( i ) - 0.5f * ( n - 1 ) ) * 4.6f, h = 8.0f + 1.6f * ( ( i + v ) % 3 );
            const Color wall = keyA( i % 2 ? 0.86f : 1.0f );
            m.box( Vector3{ 0, h * 0.5f, z }, Vector3{ 4.0f, h * 0.5f, 2.25f }, wall );
            if ( v == 1 )
            {   // Stepped gable (Flanders, Amsterdam).
                for ( int s = 0; s < 3; ++s )
                    m.box( Vector3{ 2.8f, h + 0.6f + 1.2f * s, z }, Vector3{ 0.25f, 0.6f, 2.0f - 0.6f * s }, wall );
                hip( m, Vector3{ -0.6f, h, z }, 3.2f, 2.2f, 2.6f, 0.1f, keyB( 1.0f ) );
            }
            else
            {
                hip( m, Vector3{ 0, h, z }, 4.0f, 2.25f, 2.0f, 0.15f, keyB( 1.0f ) );
            }
            m.box( Vector3{ 4.03f, h - 0.3f, z }, Vector3{ 0.05f, 0.2f, 2.25f }, rgb( 236, 236, 230 ) );
            m.box( Vector3{ 4.03f, 1.1f, z + 1.0f }, Vector3{ 0.05f, 1.1f, 0.5f }, rgb( 40 + 60 * ( i % 2 ), 50, 60 ) );
            panes( m, Vector3{ 4.0f, 0, z - 2.25f }, Vector3{ 0, 0, 1 }, Vector3{ 1, 0, 0 }, 4.5f, h, 1181 + i + v * 5,
                   0.55f, 2.9f, 1.2f );
        }
    }
    for ( int v = 0; v < 2; ++v )
    {   // Church: a nave and a tower with a spire or a pyramid roof.
        MeshBuilder &m = keyed( PropKindE::CHURCH, 6.0f, FacingE::ROAD, rgb( 238, 234, 224 ), rgb( 74, 78, 88 ) );
        m.box( Vector3{ 0, 4.0f, 2.0f }, Vector3{ 4.5f, 4.0f, 8.0f }, keyA( 1.0f ) );
        gable( m, Vector3{ 0, 8.0f, 2.0f }, 4.5f, 8.0f, 4.0f, 0.3f, keyB( 1.0f ), keyA( 0.97f ) );
        m.box( Vector3{ 0, 8.0f, -8.0f }, Vector3{ 2.4f, 8.0f, 2.4f }, keyA( 0.97f ) );
        if ( v == 0 )
            m.cylinder( Vector3{ 0, 16.0f, -8.0f }, 2.6f, 0.05f, 10.0f, 8, keyB( 1.0f ), {}, 0.39f );
        else
            m.taperedBox( Vector3{ 0, 16.0f, -8.0f }, Vector2{ 2.7f, 2.7f }, Vector3{ 0, 19.5f, -8.0f },
                          Vector2{ 0.05f, 0.05f }, keyB( 1.0f ) );
        m.box( Vector3{ 0, v ? 20.2f : 26.6f, -8.0f }, Vector3{ 0.06f, 0.7f, 0.06f }, rgb( 60, 60, 60 ) );
        m.box( Vector3{ 0, v ? 20.4f : 26.8f, -8.0f }, Vector3{ 0.06f, 0.06f, 0.4f }, rgb( 60, 60, 60 ) );
        m.box( Vector3{ 2.45f, 12.5f, -8.0f }, Vector3{ 0.05f, 1.2f, 0.7f }, rgb( 40, 40, 46 ) );
        for ( int i = 0; i < 4; ++i )
            m.box( Vector3{ 4.53f, 4.5f, -2.0f + 3.0f * i }, Vector3{ 0.05f, 1.6f, 0.5f }, keyC( 0.4f ), Glass );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Orthodox church: white walls, onion domes.
        MeshBuilder &m =
            keyed( PropKindE::ONION_CHURCH, 6.0f, FacingE::ROAD, rgb( 240, 238, 230 ), rgb( 214, 170, 60 ) );
        m.box( Vector3{ 0, 4.5f, 0 }, Vector3{ 5.0f, 4.5f, 6.0f }, keyA( 1.0f ) );
        hip( m, Vector3{ 0, 9.0f, 0 }, 5.0f, 6.0f, 1.2f, 0.3f, rgb( 90, 110, 100 ) );
        auto onion = [&]( Vector3 base, float r, float drum )
        {
            m.cylinder( base, r * 0.7f, r * 0.7f, drum, 10, keyA( 0.95f ) );
            m.blob( Vector3{ base.x, base.y + drum + r * 0.8f, base.z }, Vector3{ r, r, r }, keyB( 1.0f ), 1191, 0.0f,
                    Shiny );
            m.cylinder( Vector3{ base.x, base.y + drum + r * 1.5f, base.z }, r * 0.45f, 0.02f, r * 1.4f, 8,
                        keyB( 0.95f ), Shiny );
            m.box( Vector3{ base.x, base.y + drum + r * 3.2f, base.z }, Vector3{ 0.05f, 0.6f, 0.05f },
                   rgb( 214, 180, 80 ) );
            m.box( Vector3{ base.x, base.y + drum + r * 3.3f, base.z }, Vector3{ 0.05f, 0.05f, 0.35f },
                   rgb( 214, 180, 80 ) );
        };
        onion( Vector3{ 0, 9.6f, 0 }, 2.2f, 3.0f );
        if ( v == 0 )
            for ( float x : { -3.0f, 3.0f } )
                for ( float z : { -3.6f, 3.6f } ) onion( Vector3{ x, 9.4f, z }, 1.1f, 1.6f );
        else
        {
            m.box( Vector3{ 0, 6.0f, -9.0f }, Vector3{ 2.0f, 6.0f, 2.0f }, keyA( 0.97f ) );
            onion( Vector3{ 0, 12.0f, -9.0f }, 1.2f, 1.5f );
        }
        for ( int i = 0; i < 3; ++i )
            m.box( Vector3{ 5.03f, 5.0f, -3.0f + 3.0f * i }, Vector3{ 0.05f, 1.5f, 0.5f }, keyC( 0.4f ), Glass );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Mosque: a hall, a dome, one or two minarets.
        MeshBuilder &m = keyed( PropKindE::MOSQUE, 7.0f, FacingE::ROAD, rgb( 230, 214, 184 ), rgb( 60, 150, 170 ) );
        m.box( Vector3{ 0, 4.0f, 0 }, Vector3{ 8.0f, 4.0f, 8.0f }, keyA( 1.0f ) );
        m.cylinder( Vector3{ 0, 8.0f, 0 }, 5.0f, 5.0f, 1.6f, 14, keyA( 0.95f ) );
        m.blob( Vector3{ 0, 9.6f, 0 }, Vector3{ 5.0f, 4.6f, 5.0f }, keyB( 1.0f ), 1201, 0.0f, Shiny );
        m.cylinder( Vector3{ 0, 14.0f, 0 }, 0.12f, 0.05f, 1.6f, 5, rgb( 214, 180, 80 ) );
        for ( int i = 0; i < 1 + v; ++i )
        {
            const Vector3 b = { -6.0f, 0, i ? 9.5f : -9.5f };
            m.cylinder( b, 1.1f, 0.9f, 22.0f, 10, keyA( 0.97f ) );
            m.cylinder( Vector3{ b.x, 17.0f, b.z }, 1.6f, 1.6f, 0.6f, 10, keyA( 0.9f ) );
            m.cylinder( Vector3{ b.x, 22.0f, b.z }, 1.0f, 0.02f, 3.5f, 10, keyB( 1.0f ), Shiny );
        }
        for ( int i = 0; i < 4; ++i )
        {
            m.box( Vector3{ 8.03f, 3.5f, -5.0f + 3.3f * i }, Vector3{ 0.05f, 1.8f, 0.7f }, keyC( 0.4f ), Glass );
            m.blob( Vector3{ 8.03f, 5.3f, -5.0f + 3.3f * i }, Vector3{ 0.06f, 0.7f, 0.7f }, keyC( 0.4f ), 1211 + i,
                    0.0f );
        }
    }
    for ( int v = 0; v < 2; ++v )
    {   // Stupa: terraces, a white dome, a golden spire.
        MeshBuilder &m = keyed( PropKindE::STUPA, 4.0f, FacingE::FREE, rgb( 240, 238, 232 ), rgb( 214, 168, 60 ) );
        const float  k = v ? 0.7f : 1.0f;
        for ( int i = 0; i < 3; ++i )
            m.box( Vector3{ 0, 0.6f + 1.2f * i, 0 }, Vector3{ 6.0f - 1.2f * i, 0.6f, 6.0f - 1.2f * i }, keyA( 0.9f ) );
        if ( v == 0 )
            m.blob( Vector3{ 0, 3.6f, 0 }, Vector3{ 3.6f, 3.4f, 3.6f }, keyA( 1.0f ), 1221, 0.0f );
        else
            m.cylinder( Vector3{ 0, 3.6f, 0 }, 3.4f, 1.4f, 4.0f, 14, keyA( 1.0f ) );
        m.box( Vector3{ 0, 7.4f, 0 }, Vector3{ 1.0f * k + 0.2f, 0.6f, 1.0f * k + 0.2f }, keyB( 0.9f ) );
        m.cylinder( Vector3{ 0, 8.0f, 0 }, 1.0f * k, 0.08f, 6.5f + 3.0f * v, 10, keyB( 1.0f ), Shiny );
        for ( int i = 0; i < 5; ++i )
            m.cylinder( Vector3{ 0, 8.4f + 1.0f * i, 0 }, 0.95f * k - 0.15f * i + 0.06f, 0.95f * k - 0.15f * i + 0.06f,
                        0.15f, 10, keyB( 0.8f ), Shiny );
    }
    {   // Thai wat: layered red and green roofs with golden edges.
        MeshBuilder &m = add( PropKindE::WAT, 7.0f, FacingE::ROAD );
        const Color  red = rgb( 170, 40, 36 ), green = rgb( 40, 110, 70 ), gold = rgb( 226, 180, 70 );
        m.box( Vector3{ 0, 0.6f, 0 }, Vector3{ 7.0f, 0.6f, 11.0f }, rgb( 230, 226, 214 ) );
        m.box( Vector3{ 0, 3.6f, 0 }, Vector3{ 5.0f, 2.4f, 9.0f }, rgb( 240, 236, 226 ) );
        for ( int i = 0; i < 3; ++i )
        {
            const float y = 6.0f + 1.4f * i, w = 6.0f - 0.9f * i, l = 10.0f - 1.0f * i;
            gable( m, Vector3{ 0, y, 0 }, w, l, 4.5f - 0.8f * i, 0.0f, i % 2 ? green : red, gold );
            for ( float z : { -l, l } )
                m.tri( Vector3{ 0, y + 4.5f - 0.8f * i, z }, Vector3{ 0, y + 6.2f - 0.8f * i, z * 1.06f },
                       Vector3{ 0, y + 4.2f - 0.8f * i, z * 1.02f }, gold );
        }
        for ( int i = 0; i < 4; ++i )
            m.box( Vector3{ 5.03f, 3.6f, -6.0f + 4.0f * i }, Vector3{ 0.05f, 1.6f, 0.7f }, rgb( 150, 30, 30 ) );
        m.cylinder( Vector3{ 0, 0, -16.0f }, 3.0f, 0.1f, 18.0f, 12, gold, Shiny );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Khmer and Hindu temple towers: a stepped base, beehive towers.
        MeshBuilder &m = keyed( PropKindE::TEMPLE_TOWER, 8.0f, FacingE::ROAD, rgb( 150, 140, 118 ) );
        for ( int i = 0; i < 3; ++i )
            m.box( Vector3{ 0, 1.0f + 2.0f * i, 0 }, Vector3{ 16.0f - 3.5f * i, 1.0f, 16.0f - 3.5f * i },
                   keyA( 0.85f + 0.05f * i ) );
        auto tower = [&]( Vector3 base, float s )
        {
            for ( int t = 0; t < 7; ++t )
            {
                const float f = static_cast<float>( t ) / 7.0f;
                m.cylinder( Vector3{ base.x, base.y + 2.2f * s * t, base.z }, 3.2f * s * ( 1.0f - 0.8f * f ),
                            2.8f * s * ( 1.0f - 0.8f * f ) - 0.2f * s, 2.2f * s, 8, keyA( 0.9f + 0.015f * t ), {},
                            0.39f );
            }
        };
        tower( Vector3{ 0, 6.0f, 0 }, 1.4f );
        if ( v == 0 )
            for ( float x : { -7.0f, 7.0f } )
                for ( float z : { -7.0f, 7.0f } ) tower( Vector3{ x, 6.0f, z }, 0.8f );
    }
    {   // Maya step pyramid with a temple on top.
        MeshBuilder &m = keyed( PropKindE::STEP_PYRAMID, 0.0f, FacingE::ROAD, rgb( 172, 166, 150 ) );
        for ( int i = 0; i < 7; ++i )
            m.box( Vector3{ 0, 2.0f + 4.0f * i, 0 }, Vector3{ 20.0f - 2.4f * i, 2.0f, 20.0f - 2.4f * i },
                   keyA( 0.85f + 0.02f * i ) );
        m.taperedBox( Vector3{ 20.0f, 0, 0 }, Vector2{ 3.0f, 3.5f }, Vector3{ 4.0f, 28.0f, 0 }, Vector2{ 1.0f, 3.0f },
                      keyA( 0.8f ) );
        m.box( Vector3{ 0, 30.5f, 0 }, Vector3{ 4.0f, 2.5f, 3.5f }, keyA( 1.0f ) );
        m.box( Vector3{ 0, 34.0f, 0 }, Vector3{ 3.2f, 1.0f, 2.8f }, keyA( 0.95f ) );
        m.box( Vector3{ 4.03f, 30.0f, 0 }, Vector3{ 0.05f, 1.5f, 0.8f }, rgb( 30, 26, 24 ) );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Egyptian pyramid.
        MeshBuilder &m = add( PropKindE::STONE_PYRAMID, 0.0f );
        const float  s = v ? 0.7f : 1.0f;
        m.taperedBox( Vector3{ 0, -1.0f, 0 }, Vector2{ 60.0f * s, 60.0f * s }, Vector3{ 0, 72.0f * s, 0 },
                      Vector2{ 0.4f, 0.4f }, rgb( 214, 184, 124 ) );
        if ( v == 0 )
            m.taperedBox( Vector3{ 0, 62.0f, 0 }, Vector2{ 8.6f, 8.6f }, Vector3{ 0, 72.0f, 0 }, Vector2{ 0.4f, 0.4f },
                          rgb( 232, 214, 170 ) );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Kasbah: earthen walls, corner towers that taper, crenellations.
        MeshBuilder &m = keyed( PropKindE::KASBAH, 9.0f, FacingE::ROAD, rgb( 186, 112, 72 ) );
        const float  hs = 9.0f + 2.0f * v;
        m.box( Vector3{ 0, 3.5f, 0 }, Vector3{ hs, 3.5f, hs }, keyA( 0.95f ) );
        for ( float x : { -1.0f, 1.0f } )
            for ( float z : { -1.0f, 1.0f } )
            {
                const Vector3 c = { x * hs, 0, z * hs };
                m.taperedBox( c, Vector2{ 2.6f, 2.6f }, Vector3{ c.x, 12.0f + 2.0f * v, c.z }, Vector2{ 2.0f, 2.0f },
                              keyA( 1.0f ) );
                merlons( m, Vector3{ c.x - 1.8f, 12.0f + 2.0f * v, c.z }, Vector3{ c.x + 1.8f, 12.0f + 2.0f * v, c.z },
                         2.0f, keyA( 0.9f ) );
                for ( int i = 0; i < 3; ++i )
                    m.box( Vector3{ c.x + x * 2.1f, 4.0f + 2.6f * i, c.z }, Vector3{ 0.05f, 0.35f, 0.25f },
                           rgb( 50, 30, 24 ) );
            }
        merlons( m, Vector3{ hs, 7.0f, -hs }, Vector3{ hs, 7.0f, hs }, 0.5f, keyA( 0.9f ) );
        m.box( Vector3{ 0, 7.5f, 0 }, Vector3{ hs * 0.5f, 3.0f, hs * 0.5f }, keyA( 0.9f ) );
        m.box( Vector3{ hs + 0.03f, 1.8f, 0 }, Vector3{ 0.05f, 1.8f, 1.2f }, rgb( 80, 50, 30 ) );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Adobe: rounded mud-brick blocks with roof beams, or a straw roof.
        MeshBuilder &m = keyed( PropKindE::ADOBE, 4.0f, FacingE::ROAD, rgb( 196, 146, 100 ), rgb( 170, 140, 90 ) );
        m.box( Vector3{ 0, 1.6f, 0 }, Vector3{ 3.6f, 1.6f, 4.6f }, keyA( 1.0f ) );
        if ( v == 0 )
        {
            m.box( Vector3{ -1.0f, 4.2f, -1.2f }, Vector3{ 2.4f, 1.0f, 2.6f }, keyA( 0.95f ) );
            for ( int i = 0; i < 4; ++i )
                m.tube( Vector3{ 3.4f, 3.0f, -3.6f + 2.4f * i }, Vector3{ 4.1f, 3.0f, -3.6f + 2.4f * i }, 0.09f, 4,
                        darkWood );
            m.tube( Vector3{ 3.8f, 0, 2.0f }, Vector3{ 3.8f, 3.8f, 2.4f }, 0.05f, 4, darkWood );
        }
        else
        {
            gable( m, Vector3{ 0, 3.2f, 0 }, 3.6f, 4.6f, 2.0f, 0.5f, keyB( 1.0f ), keyA( 0.95f ) );
        }
        m.box( Vector3{ 3.63f, 1.0f, -0.5f }, Vector3{ 0.05f, 1.0f, 0.5f }, rgb( 70, 90, 120 ) );
        panes( m, Vector3{ 3.6f, 0, 0.5f }, Vector3{ 0, 0, 1 }, Vector3{ 1, 0, 0 }, 4.0f, 3.2f, 1231 + v, 0.5f );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Yurt.
        MeshBuilder &m = keyed( PropKindE::YURT, 3.0f, FacingE::FREE, rgb( 236, 232, 222 ), rgb( 180, 50, 50 ) );
        const float  r = 3.0f + 0.5f * v;
        m.cylinder( Vector3{ 0, 0, 0 }, r, r, 1.8f, 14, keyA( 1.0f ) );
        m.cylinder( Vector3{ 0, 1.8f, 0 }, r + 0.15f, 0.6f, 1.3f, 14, keyA( 0.94f ) );
        m.cylinder( Vector3{ 0, 1.2f, 0 }, r + 0.03f, r + 0.03f, 0.25f, 14, keyB( 1.0f ) );
        m.cylinder( Vector3{ 0, 3.1f, 0 }, 0.6f, 0.4f, 0.25f, 10, rgb( 120, 90, 60 ) );
        m.box( Vector3{ r - 0.05f, 0.8f, 0 }, Vector3{ 0.1f, 0.8f, 0.5f }, rgb( 200, 110, 40 ) );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Rondavel: a round hut under a thatched cone.
        MeshBuilder &m = keyed( PropKindE::RONDAVEL, 3.0f, FacingE::ROAD, rgb( 230, 220, 196 ), rgb( 170, 140, 82 ) );
        const float  r = 2.8f + 0.4f * v;
        m.cylinder( Vector3{ 0, 0, 0 }, r, r, 2.4f, 12, keyA( 1.0f ) );
        m.cylinder( Vector3{ 0, 2.2f, 0 }, r + 0.7f, 0.1f, 3.0f + 0.5f * v, 12, keyB( 1.0f ) );
        m.box( Vector3{ r - 0.02f, 0.9f, 0 }, Vector3{ 0.1f, 0.9f, 0.45f }, darkWood );
        m.cylinder( Vector3{ 0, 0, 0 }, r + 0.05f, r + 0.05f, 0.4f, 12, keyA( 0.6f ) );
    }
    {   // Hanok: white walls, dark timber, a curved tiled roof.
        MeshBuilder &m = add( PropKindE::HANOK, 5.0f, FacingE::ROAD );
        const Color  tile = rgb( 70, 74, 80 ), wood = rgb( 110, 76, 50 );
        m.box( Vector3{ 0, 0.4f, 0 }, Vector3{ 4.6f, 0.4f, 8.6f }, rgb( 170, 164, 150 ) );
        m.box( Vector3{ 0, 2.0f, 0 }, Vector3{ 3.6f, 1.6f, 7.6f }, rgb( 236, 230, 214 ) );
        for ( int i = 0; i <= 5; ++i )
            m.box( Vector3{ 3.63f, 2.0f, -7.6f + 3.04f * i }, Vector3{ 0.08f, 1.6f, 0.12f }, wood );
        hip( m, Vector3{ 0, 3.6f, 0 }, 3.6f, 7.6f, 2.6f, 1.6f, tile );
        for ( float x : { -1.0f, 1.0f } )
            for ( float z : { -1.0f, 1.0f } )
                m.tri( Vector3{ x * 5.2f, 3.4f, z * 9.2f }, Vector3{ x * 5.9f, 4.4f, z * 9.9f },
                       Vector3{ x * 4.6f, 3.6f, z * 9.4f }, tile );
        m.box( Vector3{ 0, 6.25f, 0 }, Vector3{ 0.3f, 0.2f, 6.5f }, scaleColor( tile, 0.8f ) );
    }
    {   // Gassho-zukuri: a steep thatched roof like praying hands.
        MeshBuilder &m = add( PropKindE::GASSHO, 5.0f, FacingE::ROAD );
        const Color  thatch = rgb( 150, 122, 84 ), wood = rgb( 84, 62, 46 );
        m.box( Vector3{ 0, 1.5f, 0 }, Vector3{ 5.0f, 1.5f, 8.0f }, wood );
        gable( m, Vector3{ 0, 3.0f, 0 }, 5.0f, 8.0f, 9.5f, 0.8f, thatch, rgb( 200, 190, 170 ) );
        for ( float z : { -8.03f, 8.03f } )
            for ( int r = 0; r < 3; ++r )
                m.box( Vector3{ 0, 4.5f + 2.6f * r, z }, Vector3{ 2.6f - 0.8f * r, 0.5f, 0.04f },
                       keyC( r == 1 ? 1.0f : 0.3f ), r == 1 ? Lit : Glass );
        m_keys[static_cast<size_t>( PropKindE::GASSHO )] = { rgb( 128, 128, 128 ), rgb( 128, 128, 128 ),
                                                             rgb( 34, 40, 54 ) };
    }
    {   // Huizhou house: white walls, black tiles, stepped horse-head gables.
        MeshBuilder &m = add( PropKindE::HUIZHOU_HOUSE, 5.0f, FacingE::ROAD );
        const Color  wall = rgb( 238, 236, 230 ), tile = rgb( 48, 50, 56 );
        m.box( Vector3{ 0, 3.6f, 0 }, Vector3{ 4.6f, 3.6f, 6.0f }, wall );
        gable( m, Vector3{ 0, 7.2f, 0 }, 4.6f, 5.6f, 1.6f, 0.2f, tile, wall );
        for ( float z : { -6.0f, 6.0f } )
            for ( int s = 0; s < 3; ++s )
            {
                const float x = 4.6f - 1.6f * s;
                m.box( Vector3{ 0, 7.6f + 0.9f * s, z }, Vector3{ x, 0.45f, 0.25f }, wall );
                m.box( Vector3{ 0, 8.1f + 0.9f * s, z }, Vector3{ x + 0.2f, 0.08f, 0.35f }, tile );
            }
        m.box( Vector3{ 4.63f, 1.2f, 0 }, Vector3{ 0.05f, 1.2f, 0.8f }, rgb( 60, 50, 44 ) );
        for ( int i = 0; i < 3; ++i )
            m.box( Vector3{ 4.63f, 5.0f, -3.5f + 3.5f * i }, Vector3{ 0.05f, 0.5f, 0.5f }, rgb( 40, 40, 44 ) );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Castle: a curtain wall, round towers with cone roofs, a keep.
        MeshBuilder &m = keyed( PropKindE::CASTLE, 0.0f, FacingE::ROAD, rgb( 170, 164, 150 ), rgb( 70, 74, 90 ) );
        const float  s = 14.0f + 2.0f * v;
        for ( int i = 0; i < 4; ++i )
        {
            const Vector3 a = { i < 2 ? -s : s, 0, i % 3 == 0 ? -s : s };
            const Vector3 b = { i == 0 || i == 3 ? -s : s, 0, i < 2 ? s : -s };
            m.box( Vector3Add( Vector3Scale( Vector3Add( a, b ), 0.5f ), Vector3{ 0, 4.5f, 0 } ),
                   Vector3{ std::abs( b.x - a.x ) * 0.5f + 0.9f, 4.5f, std::abs( b.z - a.z ) * 0.5f + 0.9f },
                   keyA( 0.95f ) );
            merlons( m, Vector3{ a.x, 9.0f, a.z }, Vector3{ b.x, 9.0f, b.z }, 0.9f, keyA( 0.9f ) );
            m.cylinder( Vector3{ a.x, 0, a.z }, 3.0f, 2.8f, 13.0f, 10, keyA( 1.0f ) );
            m.cylinder( Vector3{ a.x, 13.0f, a.z }, 3.4f, 0.05f, 6.0f, 10, keyB( 1.0f ) );
        }
        m.box( Vector3{ 0, 11.0f, 0 }, Vector3{ 5.5f, 11.0f, 5.5f }, keyA( 0.9f ) );
        if ( v == 0 )
            m.taperedBox( Vector3{ 0, 22.0f, 0 }, Vector2{ 6.0f, 6.0f }, Vector3{ 0, 28.0f, 0 },
                          Vector2{ 0.05f, 0.05f }, keyB( 1.0f ) );
        else
            merlons( m, Vector3{ 5.5f, 22.0f, -5.5f }, Vector3{ 5.5f, 22.0f, 5.5f }, 0.6f, keyA( 0.9f ) );
        m.box( Vector3{ s + 0.95f, 2.4f, 0 }, Vector3{ 0.05f, 2.4f, 1.8f }, rgb( 60, 44, 32 ) );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Ruined temple: a platform and columns, some with their beams.
        MeshBuilder &m = add( PropKindE::COLUMNS, 3.0f, FacingE::ROAD );
        const Color  marble = rgb( 226, 218, 200 );
        m.box( Vector3{ 0, 0.6f, 0 }, Vector3{ 6.0f, 0.6f, 12.0f }, scaleColor( marble, 0.9f ) );
        for ( int i = 0; i < 6; ++i )
            for ( float x : { -4.5f, 4.5f } )
            {
                if ( ( i + ( x > 0 ) + v ) % 4 == 3 ) continue;
                const float h = ( i + v ) % 3 == 2 ? 4.0f : 8.0f;
                m.cylinder( Vector3{ x, 1.2f, -10.0f + 4.0f * i }, 0.75f, 0.65f, h, 10, marble );
            }
        m.box( Vector3{ -4.5f, 9.6f, -6.0f + 2.0f * v }, Vector3{ 0.9f, 0.4f, 4.4f }, marble );
    }
    {   // Aqueduct: two tiers of arches along the road.
        MeshBuilder &m = keyed( PropKindE::AQUEDUCT, 0.0f, FacingE::ALONG, rgb( 192, 172, 140 ) );
        for ( int tier = 0; tier < 2; ++tier )
        {
            const float y0 = tier * 12.0f, h = tier ? 9.0f : 12.0f, span = tier ? 5.0f : 10.0f;
            const int   n = static_cast<int>( 40.0f / span );
            for ( int i = 0; i <= n; ++i )
            {
                const float z = -20.0f + span * i;
                m.box( Vector3{ 0, y0 + h * 0.5f, z }, Vector3{ 1.6f, h * 0.5f, tier ? 0.7f : 1.4f }, keyA( 0.95f ) );
            }
            for ( int i = 0; i < n; ++i )
            {
                const float z0 = -20.0f + span * i, z1 = z0 + span, r = ( span - ( tier ? 1.4f : 2.8f ) ) * 0.5f,
                            zc = ( z0 + z1 ) * 0.5f;
                for ( int k = 0; k < 4; ++k )
                {   // The spandrel down to the arch, in four steps.
                    const float a0 = 3.14159f * k / 4.0f, a1 = 3.14159f * ( k + 1 ) / 4.0f;
                    const float za = zc - std::cos( a0 ) * r, zb = zc - std::cos( a1 ) * r;
                    const float ya = y0 + h - r + std::sin( a0 ) * r, yb = y0 + h - r + std::sin( a1 ) * r;
                    for ( float x : { -1.6f, 1.6f } )
                        m.quad( Vector3{ x, ya, za }, Vector3{ x, yb, zb }, Vector3{ x, y0 + h + 1.0f, zb },
                                Vector3{ x, y0 + h + 1.0f, za }, keyA( 0.9f ) );
                    m.quad( Vector3{ -1.6f, ya, za }, Vector3{ 1.6f, ya, za }, Vector3{ 1.6f, yb, zb },
                            Vector3{ -1.6f, yb, zb }, keyA( 0.75f ) );
                }
            }
            m.box( Vector3{ 0, y0 + h + 0.5f, 0 }, Vector3{ 1.7f, 0.5f, 20.5f }, keyA( 1.0f ) );
        }
    }
    for ( int v = 0; v < 2; ++v )
    {   // White round windmill: four lattice sails (La Mancha) or eight cloth ones (the Cyclades).
        MeshBuilder &m = add( PropKindE::ROUND_MILL, 3.0f );
        m.cylinder( Vector3{ 0, 0, 0 }, 2.8f, 2.4f, 7.0f, 12, rgb( 244, 242, 236 ) );
        m.cylinder( Vector3{ 0, 7.0f, 0 }, 2.6f, 0.4f, 2.4f, 12, v ? rgb( 120, 90, 60 ) : rgb( 40, 40, 44 ) );
        m.box( Vector3{ 2.5f, 1.0f, 0 }, Vector3{ 0.05f, 1.0f, 0.5f }, rgb( 40, 80, 140 ) );
        const Vector3 hub = { 0, 7.6f, -2.8f };
        const int     n = v ? 8 : 4;
        MeshBuilder  &sails = addPart( PropKindE::ROUND_MILL, MoveE::TURN, hub, Vector3{ 0, 0, 1 }, 5.0f, 0.0f, true );
        for ( int i = 0; i < n; ++i )
        {
            const float   a = Tau * i / n + 0.3f;
            const Vector3 d = { std::cos( a ), std::sin( a ), 0 }, s = { -d.y, d.x, 0 };
            const Vector3 tip = Vector3Add( hub, Vector3Scale( d, 7.0f ) );
            sails.tube( hub, tip, 0.08f, 4, rgb( 90, 70, 50 ) );
            if ( v )
                sails.tri( Vector3Add( hub, Vector3Scale( d, 1.0f ) ), tip,
                       Vector3Add( Vector3Add( hub, Vector3Scale( d, 5.5f ) ), Vector3Scale( s, 1.6f ) ),
                       rgb( 244, 244, 240 ) );
            else
                sails.quad( Vector3Add( hub, Vector3Scale( d, 1.5f ) ), Vector3Add( hub, Vector3Scale( d, 7.0f ) ),
                        Vector3Add( Vector3Add( hub, Vector3Scale( d, 7.0f ) ), Vector3Scale( s, 1.2f ) ),
                        Vector3Add( Vector3Add( hub, Vector3Scale( d, 1.5f ) ), Vector3Scale( s, 1.2f ) ),
                        rgb( 150, 130, 100 ) );
        }
    }
    for ( int v = 0; v < 2; ++v )
    {   // Watchtower: a tower on a wall (the Great Wall), or a tall slim stone tower (Svaneti).
        MeshBuilder &m = keyed( PropKindE::WATCHTOWER, 3.0f, FacingE::ALONG, rgb( 150, 144, 132 ) );
        if ( v == 0 )
        {
            m.box( Vector3{ 0, 3.0f, 0 }, Vector3{ 2.2f, 3.0f, 22.0f }, keyA( 0.9f ) );
            merlons( m, Vector3{ 2.0f, 6.0f, -22.0f }, Vector3{ 2.0f, 6.0f, 22.0f }, 0.3f, keyA( 0.85f ) );
            merlons( m, Vector3{ -2.0f, 6.0f, -22.0f }, Vector3{ -2.0f, 6.0f, 22.0f }, 0.3f, keyA( 0.85f ) );
            m.box( Vector3{ 0, 5.5f, 0 }, Vector3{ 4.5f, 5.5f, 4.5f }, keyA( 1.0f ) );
            merlons( m, Vector3{ 4.3f, 11.0f, -4.3f }, Vector3{ 4.3f, 11.0f, 4.3f }, 0.4f, keyA( 0.95f ) );
            merlons( m, Vector3{ -4.3f, 11.0f, -4.3f }, Vector3{ -4.3f, 11.0f, 4.3f }, 0.4f, keyA( 0.95f ) );
            for ( int i = 0; i < 3; ++i )
                m.box( Vector3{ 4.53f, 7.5f, -2.5f + 2.5f * i }, Vector3{ 0.05f, 0.9f, 0.5f }, rgb( 40, 36, 32 ) );
        }
        else
        {
            m.box( Vector3{ 0, 12.0f, 0 }, Vector3{ 2.0f, 12.0f, 2.0f }, keyA( 1.0f ) );
            m.box( Vector3{ 0, 22.5f, 0 }, Vector3{ 2.3f, 1.5f, 2.3f }, keyA( 0.95f ) );
            m.taperedBox( Vector3{ 0, 24.0f, 0 }, Vector2{ 2.5f, 2.5f }, Vector3{ 0, 25.6f, 0 },
                          Vector2{ 0.05f, 0.05f }, slate );
            for ( int i = 0; i < 4; ++i )
                m.box( Vector3{ 2.03f, 6.0f + 4.5f * i, 0 }, Vector3{ 0.05f, 0.5f, 0.3f }, rgb( 40, 36, 32 ) );
        }
    }
    for ( int v = 0; v < 2; ++v )
    {   // Fortress: battered walls, round bastions; or a dzong with its red band and golden roof.
        MeshBuilder &m = keyed( PropKindE::FORT, 0.0f, FacingE::ROAD, rgb( 206, 168, 112 ), rgb( 180, 130, 80 ) );
        if ( v == 0 )
        {
            m.taperedBox( Vector3{ 0, 0, 0 }, Vector2{ 22.0f, 16.0f }, Vector3{ 0, 14.0f, 0 }, Vector2{ 20.0f, 14.5f },
                          keyA( 0.95f ) );
            for ( float x : { -1.0f, 1.0f } )
                for ( float z : { -1.0f, 1.0f } )
                    m.cylinder( Vector3{ x * 21.0f, 0, z * 15.0f }, 4.5f, 3.8f, 17.0f, 12, keyA( 1.0f ) );
            m.box( Vector3{ 0, 15.0f, 0 }, Vector3{ 20.0f, 1.0f, 14.5f }, keyB( 1.0f ) );
            m.box( Vector3{ -4.0f, 20.0f, 0 }, Vector3{ 9.0f, 5.0f, 8.0f }, keyA( 0.95f ) );
            for ( int i = 0; i < 3; ++i )
                m.cylinder( Vector3{ -10.0f + 6.0f * i, 25.0f, 6.0f }, 1.8f, 1.8f, 1.2f, 8, keyA( 0.9f ) );
            for ( int i = 0; i < 3; ++i )
                m.blob( Vector3{ -10.0f + 6.0f * i, 26.6f, 6.0f }, Vector3{ 1.9f, 1.4f, 1.9f }, keyA( 0.9f ), 1241 + i,
                        0.0f );
        }
        else
        {
            m.taperedBox( Vector3{ 0, 0, 0 }, Vector2{ 24.0f, 18.0f }, Vector3{ 0, 16.0f, 0 }, Vector2{ 22.5f, 16.5f },
                          keyA( 1.0f ) );
            m.box( Vector3{ 0, 15.0f, 0 }, Vector3{ 22.6f, 1.2f, 16.6f }, keyB( 1.0f ) );
            m.box( Vector3{ 0, 22.0f, 0 }, Vector3{ 8.0f, 6.0f, 7.0f }, keyA( 1.0f ) );
            m.box( Vector3{ 0, 27.0f, 0 }, Vector3{ 8.1f, 1.0f, 7.1f }, keyB( 1.0f ) );
            hip( m, Vector3{ 0, 28.0f, 0 }, 8.0f, 7.0f, 3.5f, 1.2f, rgb( 214, 170, 70 ) );
            hip( m, Vector3{ 0, 16.0f, 0 }, 22.5f, 16.5f, 2.0f, 1.0f, rgb( 120, 100, 80 ) );
            for ( int i = 0; i < 6; ++i )
                m.box( Vector3{ 23.3f, 9.0f, -12.0f + 4.8f * i }, Vector3{ 0.05f, 0.9f, 0.6f }, rgb( 50, 40, 36 ) );
        }
    }
    {   // Cape Dutch: white walls, thatch, the ornate central gable.
        MeshBuilder &m = add( PropKindE::CAPE_DUTCH, 5.0f, FacingE::ROAD );
        const Color  wall = rgb( 246, 244, 238 ), thatch = rgb( 92, 76, 58 );
        m.box( Vector3{ 0, 2.4f, 0 }, Vector3{ 4.0f, 2.4f, 11.0f }, wall );
        gable( m, Vector3{ 0, 4.8f, 0 }, 4.0f, 11.0f, 3.8f, 0.4f, thatch, wall );
        m.box( Vector3{ 4.2f, 5.8f, 0 }, Vector3{ 0.3f, 1.2f, 2.2f }, wall );
        m.blob( Vector3{ 4.2f, 7.4f, 0 }, Vector3{ 0.3f, 1.0f, 1.6f }, wall, 1251, 0.0f );
        m.box( Vector3{ 4.23f, 1.2f, 0 }, Vector3{ 0.05f, 1.2f, 0.7f }, rgb( 40, 70, 50 ) );
        for ( float z : { -8.0f, -4.0f, 4.0f, 8.0f } )
            m.box( Vector3{ 4.03f, 2.6f, z }, Vector3{ 0.05f, 1.0f, 0.6f }, rgb( 40, 70, 50 ) );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Grain elevator.
        MeshBuilder &m =
            keyed( PropKindE::GRAIN_ELEVATOR, 5.0f, FacingE::ROAD, rgb( 170, 50, 40 ), rgb( 230, 230, 226 ) );
        const float h = 24.0f + 4.0f * v;
        m.box( Vector3{ 0, h * 0.5f, 0 }, Vector3{ 4.0f, h * 0.5f, 5.0f }, keyA( 1.0f ) );
        gable( m, Vector3{ 0, h, 0 }, 4.0f, 5.0f, 1.6f, 0.2f, keyB( 0.8f ), keyA( 0.95f ) );
        m.box( Vector3{ 0, h + 3.0f, 0 }, Vector3{ 2.0f, 1.5f, 2.0f }, keyA( 0.95f ) );
        gable( m, Vector3{ 0, h + 4.5f, 0 }, 2.0f, 2.0f, 1.0f, 0.2f, keyB( 0.8f ), keyA( 0.95f ) );
        m.box( Vector3{ 0, 2.5f, 8.0f }, Vector3{ 3.0f, 2.5f, 3.0f }, keyA( 0.9f ) );
        m.box( Vector3{ 4.05f, h * 0.7f, 0 }, Vector3{ 0.05f, h * 0.12f, 4.0f }, keyB( 1.0f ) );
    }
    {   // Water tower on four legs.
        MeshBuilder &m = keyed( PropKindE::WATER_TOWER, 2.5f, FacingE::FREE, rgb( 220, 222, 226 ) );
        for ( float x : { -1.0f, 1.0f } )
            for ( float z : { -1.0f, 1.0f } )
                m.tube( Vector3{ x * 2.6f, 0, z * 2.6f }, Vector3{ x * 1.8f, 16.0f, z * 1.8f }, 0.18f, 5, steel );
        m.tube( Vector3{ -2.3f, 8.0f, -2.3f }, Vector3{ 2.3f, 8.0f, 2.3f }, 0.08f, 4, steel );
        m.tube( Vector3{ 2.3f, 8.0f, -2.3f }, Vector3{ -2.3f, 8.0f, 2.3f }, 0.08f, 4, steel );
        m.cylinder( Vector3{ 0, 16.0f, 0 }, 3.6f, 3.6f, 4.0f, 14, keyA( 1.0f ), Shiny );
        m.cylinder( Vector3{ 0, 20.0f, 0 }, 3.7f, 0.2f, 1.6f, 14, keyA( 0.85f ), Shiny );
    }
    {   // Pumpjack.
        MeshBuilder &m = add( PropKindE::PUMPJACK, 2.0f, FacingE::FREE );
        const Color  body = rgb( 70, 74, 80 ), head = rgb( 60, 60, 66 );
        m.box( Vector3{ 0, 0.3f, 0 }, Vector3{ 1.4f, 0.3f, 4.5f }, rgb( 150, 146, 136 ) );
        m.tube( Vector3{ -1.0f, 0.6f, -0.6f }, Vector3{ 0, 4.6f, 0.4f }, 0.12f, 5, body );
        m.tube( Vector3{ 1.0f, 0.6f, -0.6f }, Vector3{ 0, 4.6f, 0.4f }, 0.12f, 5, body );
        m.tube( Vector3{ 0, 0.6f, 1.8f }, Vector3{ 0, 4.6f, 0.4f }, 0.12f, 5, body );
        // The beam, its horse head and the counterweight rock about the top of the frame.
        MeshBuilder &beam = addPart( PropKindE::PUMPJACK, MoveE::NOD, Vector3{ 0, 4.6f, 0.4f }, Vector3{ 1, 0, 0 },
                                     11.0f, 4.0f, false );
        beam.box( Vector3{ 0, 5.0f, 0.6f }, Vector3{ 0.25f, 0.3f, 3.6f }, body );
        beam.box( Vector3{ 0, 4.4f, 4.4f }, Vector3{ 0.3f, 1.2f, 0.5f }, head );
        beam.box( Vector3{ 0, 2.4f, -3.0f }, Vector3{ 0.9f, 1.0f, 0.4f }, rgb( 180, 60, 40 ) );
        m.tube( Vector3{ 0, 4.4f, 4.7f }, Vector3{ 0, 0.6f, 4.7f }, 0.04f, 4, steel );
    }
    {   // Farm wind pump.
        MeshBuilder &m = add( PropKindE::WIND_PUMP, 1.0f, FacingE::FREE );
        for ( float x : { -1.0f, 1.0f } )
            for ( float z : { -1.0f, 1.0f } )
                m.tube( Vector3{ x * 1.5f, 0, z * 1.5f }, Vector3{ x * 0.3f, 10.0f, z * 0.3f }, 0.07f, 4, steel );
        for ( int i = 1; i < 4; ++i )
        {
            const float y = 2.5f * i, w = 1.5f - 1.2f * y / 10.0f;
            m.tube( Vector3{ -w, y, -w }, Vector3{ w, y, w }, 0.04f, 3, steel );
            m.tube( Vector3{ w, y, -w }, Vector3{ -w, y, w }, 0.04f, 3, steel );
        }
        const Vector3 hub = { 0, 10.6f, -0.6f };
        MeshBuilder  &wheel = addPart( PropKindE::WIND_PUMP, MoveE::TURN, hub, Vector3{ 0, 0, 1 }, 14.0f, 0.0f, true );
        for ( int i = 0; i < 16; ++i )
        {
            const float   a = Tau * i / 16.0f;
            const Vector3 d = { std::cos( a ), std::sin( a ), 0 }, s = { -d.y * 0.25f, d.x * 0.25f, 0 };
            wheel.quad( Vector3Add( hub, Vector3Scale( d, 0.6f ) ), Vector3Add( hub, Vector3Scale( d, 2.4f ) ),
                    Vector3Add( Vector3Add( hub, Vector3Scale( d, 2.4f ) ), s ),
                    Vector3Add( Vector3Add( hub, Vector3Scale( d, 0.6f ) ), s ), rgb( 196, 198, 200 ) );
        }
        m.tube( Vector3{ 0, 10.6f, -0.6f }, Vector3{ 0, 10.6f, 3.0f }, 0.06f, 4, steel );
        m.quad( Vector3{ 0, 10.0f, 2.0f }, Vector3{ 0, 10.0f, 3.6f }, Vector3{ 0, 11.6f, 3.6f },
                Vector3{ 0, 11.2f, 2.0f }, rgb( 196, 198, 200 ) );
    }
    {   // Diner: chrome, big windows, a red and turquoise sign.
        MeshBuilder &m =
            keyed( PropKindE::DINER, 5.0f, FacingE::ROAD, rgb( 210, 214, 220 ), rgb( 214, 40, 50 ), rgb( 60, 64, 76 ) );
        m.box( Vector3{ 0, 1.8f, 0 }, Vector3{ 4.0f, 1.8f, 9.0f }, keyA( 1.0f ), Shiny );
        m.box( Vector3{ 0, 3.75f, 0 }, Vector3{ 4.2f, 0.25f, 9.2f }, keyB( 1.0f ) );
        m.box( Vector3{ 0, 0.5f, 0 }, Vector3{ 4.03f, 0.18f, 9.03f }, keyB( 1.0f ) );
        panes( m, Vector3{ 4.0f, 0, -8.5f }, Vector3{ 0, 0, 1 }, Vector3{ 1, 0, 0 }, 17.0f, 3.6f, 1261, 0.9f, 3.0f,
               1.2f );
        m.tube( Vector3{ 6.0f, 0, -9.0f }, Vector3{ 6.0f, 8.0f, -9.0f }, 0.2f, 6, steel );
        m.box( Vector3{ 6.0f, 9.0f, -9.0f }, Vector3{ 0.3f, 1.4f, 3.4f }, rgb( 230, 40, 50 ), Mat{ 0.5f, 0.0f } );
        m.box( Vector3{ 6.0f, 9.0f, -9.0f }, Vector3{ 0.35f, 0.5f, 2.8f }, rgb( 60, 220, 220 ), Mat{ 0.6f, 0.0f } );
    }
    {   // Motel sign: an arrow and a star on a tall pole.
        MeshBuilder &m = add( PropKindE::MOTEL_SIGN, 0.4f, FacingE::ALONG );
        m.tube( Vector3{ 0, 0, 0 }, Vector3{ 0, 9.0f, 0 }, 0.2f, 6, steel );
        m.box( Vector3{ 0, 10.0f, 0 }, Vector3{ 3.0f, 1.6f, 0.25f }, rgb( 30, 120, 150 ), Mat{ 0.3f, 0.0f } );
        m.box( Vector3{ 0, 10.0f, -0.26f }, Vector3{ 2.6f, 0.5f, 0.02f }, rgb( 255, 230, 120 ), Mat{ 0.8f, 0.0f } );
        m.tri( Vector3{ -3.0f, 8.0f, -0.27f }, Vector3{ -1.0f, 8.0f, -0.27f }, Vector3{ -2.0f, 7.0f, -0.27f },
               rgb( 255, 80, 60 ), Mat{ 0.8f, 0.0f } );
        m.box( Vector3{ -2.0f, 8.4f, 0 }, Vector3{ 0.3f, 0.4f, 0.2f }, rgb( 255, 80, 60 ), Mat{ 0.8f, 0.0f } );
        for ( int i = 0; i < 5; ++i )
        {
            const float a = Tau * i / 5.0f + 1.57f;
            m.tri( Vector3{ 0, 13.0f, -0.2f }, Vector3{ std::cos( a ) * 1.2f, 13.0f + std::sin( a ) * 1.2f, -0.2f },
                   Vector3{ std::cos( a + 0.6f ) * 0.4f, 13.0f + std::sin( a + 0.6f ) * 0.4f, -0.2f },
                   rgb( 255, 220, 80 ), Mat{ 0.8f, 0.0f } );
        }
    }
    {   // Filling station: a canopy, pumps, a shop.
        MeshBuilder &m = keyed( PropKindE::GAS_STATION, 4.0f, FacingE::ROAD, rgb( 220, 40, 40 ), rgb( 240, 240, 240 ),
                                rgb( 60, 66, 80 ) );
        for ( float z : { -5.0f, 5.0f } )
            m.box( Vector3{ 0, 2.4f, z }, Vector3{ 0.25f, 2.4f, 0.25f }, rgb( 230, 230, 230 ) );
        m.box( Vector3{ 0, 5.1f, 0 }, Vector3{ 4.5f, 0.4f, 8.0f }, keyA( 1.0f ) );
        m.box( Vector3{ 0, 4.65f, 0 }, Vector3{ 4.3f, 0.05f, 7.8f }, rgb( 250, 250, 240 ), Mat{ 0.5f, 0.0f } );
        for ( float z : { -2.5f, 2.5f } ) m.box( Vector3{ 0, 0.9f, z }, Vector3{ 0.4f, 0.9f, 0.6f }, keyB( 1.0f ) );
        m.box( Vector3{ -10.0f, 2.0f, 0 }, Vector3{ 3.0f, 2.0f, 6.0f }, keyB( 0.95f ) );
        panes( m, Vector3{ -7.0f, 0, -5.5f }, Vector3{ 0, 0, 1 }, Vector3{ 1, 0, 0 }, 11.0f, 3.6f, 1271, 0.9f, 3.0f,
               0.8f );
        m.tube( Vector3{ 5.0f, 0, 9.0f }, Vector3{ 5.0f, 6.0f, 9.0f }, 0.15f, 5, steel );
        m.box( Vector3{ 5.0f, 7.0f, 9.0f }, Vector3{ 0.2f, 1.2f, 1.2f }, keyA( 1.0f ), Mat{ 0.3f, 0.0f } );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Casino hotel: a tower with glowing bands, a marquee.
        MeshBuilder &m = add( PropKindE::CASINO, 12.0f, FacingE::ROAD );
        const Color  facade = v ? rgb( 210, 170, 90 ) : rgb( 200, 210, 230 );
        const Color  glow = v ? rgb( 255, 200, 90 ) : rgb( 120, 200, 255 );
        const float  h = 70.0f + 20.0f * v;
        m.box( Vector3{ 0, h * 0.5f, 0 }, Vector3{ 8.0f, h * 0.5f, 18.0f }, facade, Glass );
        for ( int i = 1; i < 8; ++i )
            m.box( Vector3{ 8.05f, h * i / 8.0f, 0 }, Vector3{ 0.05f, 0.3f, 18.0f }, glow, Mat{ 0.8f, 0.0f } );
        m.box( Vector3{ 6.0f, 4.0f, 0 }, Vector3{ 6.0f, 4.0f, 22.0f }, rgb( 60, 30, 60 ) );
        m.box( Vector3{ 12.05f, 6.0f, 0 }, Vector3{ 0.05f, 1.6f, 20.0f }, v ? rgb( 255, 60, 120 ) : rgb( 255, 220, 80 ),
               Mat{ 1.0f, 0.0f } );
        m.box( Vector3{ 12.05f, 3.0f, 0 }, Vector3{ 0.05f, 0.5f, 20.0f }, rgb( 80, 255, 200 ), Mat{ 1.0f, 0.0f } );
        m.box( Vector3{ 0, h + 3.0f, 0 }, Vector3{ 6.0f, 3.0f, 10.0f }, glow, Mat{ 0.7f, 0.0f } );
    }
    for ( int v = 0; v < 3; ++v )
    {   // Glass high-rise.
        MeshBuilder &m = keyed( PropKindE::GLASS_TOWER, 10.0f, FacingE::ROAD, rgb( 90, 126, 156 ), rgb( 200, 204, 210 ),
                                rgb( 40, 50, 66 ) );
        const float  h = 50.0f + 25.0f * v, w = 10.0f + 2.0f * ( v % 2 );
        m.box( Vector3{ 0, h * 0.5f, 0 }, Vector3{ w, h * 0.5f, w }, keyA( 1.0f ), Glass );
        if ( v == 2 ) m.box( Vector3{ 0, h + 10.0f, 0 }, Vector3{ w * 0.6f, 10.0f, w * 0.6f }, keyA( 0.95f ), Glass );
        for ( int i = 1; i < static_cast<int>( h / 4.0f ); ++i )
            m.box( Vector3{ 0, 4.0f * i, 0 }, Vector3{ w + 0.05f, 0.18f, w + 0.05f }, keyB( 1.0f ) );
        boxPanes( m, Vector3{ 0, 0, 0 }, w + 0.02f, w + 0.02f, h, 1281 + v, 0.35f, 4.0f, 1.5f );
        m.tube( Vector3{ 0, h + ( v == 2 ? 20.0f : 0.0f ), 0 }, Vector3{ 0, h + ( v == 2 ? 32.0f : 8.0f ), 0 }, 0.3f, 5,
                steel );
    }
    {   // Supertall: stepped setbacks to a needle.
        MeshBuilder &m = add( PropKindE::SUPERTALL, 0.0f );
        const Color  glass = rgb( 170, 190, 210 );
        float        y = 0.0f;
        for ( int i = 0; i < 7; ++i )
        {
            const float w = 18.0f - 2.3f * i, h = 42.0f - 2.0f * i;
            m.cylinder( Vector3{ 0, y, 0 }, w, w * 0.94f, h, 6, glass, Glass, 0.26f * i );
            y += h;
        }
        m.cylinder( Vector3{ 0, y, 0 }, 2.2f, 0.2f, 80.0f, 6, rgb( 210, 216, 224 ), Shiny );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Television tower: a shaft with spheres (Shanghai) or a pod (Berlin, Toronto).
        MeshBuilder &m = add( PropKindE::TV_TOWER, 0.0f );
        const Color  concrete = rgb( 214, 212, 206 );
        m.cylinder( Vector3{ 0, 0, 0 }, 3.0f, 2.2f, 160.0f, 10, concrete );
        if ( v == 0 )
        {
            for ( float x : { -1.0f, 1.0f } )
                m.tube( Vector3{ x * 9.0f, 0, 0 }, Vector3{ x * 1.5f, 60.0f, 0 }, 1.4f, 8, concrete );
            m.blob( Vector3{ 0, 60.0f, 0 }, Vector3{ 13.0f, 13.0f, 13.0f }, rgb( 200, 70, 120 ), 1291, 0.0f, Shiny );
            m.blob( Vector3{ 0, 120.0f, 0 }, Vector3{ 9.0f, 9.0f, 9.0f }, rgb( 200, 70, 120 ), 1292, 0.0f, Shiny );
        }
        else
        {
            m.blob( Vector3{ 0, 130.0f, 0 }, Vector3{ 12.0f, 7.0f, 12.0f }, rgb( 190, 196, 204 ), 1293, 0.0f, Shiny );
            m.cylinder( Vector3{ 0, 124.0f, 0 }, 13.0f, 13.0f, 2.0f, 16, rgb( 60, 70, 90 ), Glass );
        }
        m.cylinder( Vector3{ 0, 160.0f, 0 }, 1.2f, 0.2f, 40.0f, 6, rgb( 220, 70, 60 ) );
    }
    {   // Iron lattice tower.
        MeshBuilder &m = keyed( PropKindE::LATTICE_TOWER, 0.0f, FacingE::FREE, rgb( 112, 92, 70 ), rgb( 112, 92, 70 ) );
        const float  hs[] = { 0.0f, 20.0f, 45.0f, 80.0f, 115.0f };
        const float  ws[] = { 24.0f, 14.0f, 8.0f, 4.0f, 1.2f };
        for ( int i = 0; i < 4; ++i )
        {
            const Color c = i % 2 ? keyB( 1.0f ) : keyA( 1.0f );
            for ( float x : { -1.0f, 1.0f } )
                for ( float z : { -1.0f, 1.0f } )
                    m.tube( Vector3{ x * ws[i], hs[i], z * ws[i] }, Vector3{ x * ws[i + 1], hs[i + 1], z * ws[i + 1] },
                            1.4f - 0.3f * i, 5, c );
            for ( int s = 0; s < 4; ++s )
            {   // Bracing on the four faces.
                const float   b0 = s % 2 ? -1.0f : 1.0f;
                const Vector3 p0 = s < 2 ? Vector3{ -ws[i], hs[i], b0 * ws[i] } : Vector3{ b0 * ws[i], hs[i], -ws[i] };
                const Vector3 p1 = s < 2 ? Vector3{ ws[i + 1], hs[i + 1], b0 * ws[i + 1] }
                                         : Vector3{ b0 * ws[i + 1], hs[i + 1], ws[i + 1] };
                m.tube( p0, p1, 0.35f, 4, c );
            }
            if ( i < 3 ) m.box( Vector3{ 0, hs[i + 1], 0 }, Vector3{ ws[i + 1] + 1.0f, 1.0f, ws[i + 1] + 1.0f }, c );
        }
        m.cylinder( Vector3{ 0, 115.0f, 0 }, 1.2f, 0.15f, 14.0f, 6, keyA( 1.0f ) );
        // The arch between the legs.
        for ( int k = 0; k < 6; ++k )
        {
            const float a0 = 3.14159f * k / 6.0f, a1 = 3.14159f * ( k + 1 ) / 6.0f;
            for ( float z : { -20.0f, 20.0f } )
                m.tube( Vector3{ -std::cos( a0 ) * 16.0f, 4.0f + std::sin( a0 ) * 10.0f, z },
                        Vector3{ -std::cos( a1 ) * 16.0f, 4.0f + std::sin( a1 ) * 10.0f, z }, 0.5f, 4, keyA( 0.9f ) );
        }
    }
    for ( int v = 0; v < 2; ++v )
    {   // Panel block of flats.
        MeshBuilder &m = keyed( PropKindE::PANEL_BLOCK, 12.0f, FacingE::ROAD, rgb( 206, 200, 186 ),
                                rgb( 150, 150, 150 ), rgb( 40, 46, 58 ) );
        const float  h = v ? 30.0f : 15.0f, l = v ? 16.0f : 30.0f;
        m.box( Vector3{ 0, h * 0.5f, 0 }, Vector3{ 6.0f, h * 0.5f, l }, keyA( 1.0f ) );
        for ( int i = 1; i < static_cast<int>( h / 3.0f ); ++i )
            m.box( Vector3{ 6.02f, 3.0f * i, 0 }, Vector3{ 0.04f, 0.08f, l }, keyA( 0.85f ) );
        boxPanes( m, Vector3{ 0, 0, 0 }, 6.0f, l, h, 1301 + v, 0.35f, 3.0f, 1.2f );
        for ( int i = 0; i < static_cast<int>( l / 4.0f ); i += 2 )
            for ( int f = 1; f < static_cast<int>( h / 3.0f ); ++f )
                m.box( Vector3{ 6.5f, 3.0f * f - 0.4f, -l + 4.0f * i + 2.0f }, Vector3{ 0.5f, 0.5f, 1.4f },
                       keyA( 0.9f ) );
    }
    for ( int v = 0; v < 3; ++v )
    {   // Favela: painted brick boxes stacked up the slope.
        MeshBuilder &m = add( PropKindE::FAVELA, 8.0f, FacingE::ROAD );
        const Color  paints[] = { rgb( 230, 120, 80 ),  rgb( 90, 170, 200 ),  rgb( 240, 210, 90 ), rgb( 180, 110, 170 ),
                                  rgb( 120, 190, 120 ), rgb( 236, 236, 228 ), rgb( 196, 120, 70 ), rgb( 220, 90, 90 ) };
        Rng          r( 1311 + v );
        for ( int i = 0; i < 14; ++i )
        {
            const float x = r.range( -8.0f, 8.0f ), z = r.range( -10.0f, 10.0f ),
                        base = std::max( 0.0f, -x * 0.6f + 2.0f );
            const float hx = r.range( 1.8f, 2.8f ), hz = r.range( 1.8f, 3.0f ), h = r.range( 2.8f, 6.0f );
            const Color c = paints[r.rangeInt( 0, 7 )];
            m.box( Vector3{ x, base + h * 0.5f - 1.0f, z }, Vector3{ hx, h * 0.5f + 1.0f, hz }, c );
            m.box( Vector3{ x, base + h, z }, Vector3{ hx + 0.1f, 0.08f, hz + 0.1f }, rgb( 160, 150, 140 ) );
            panes( m, Vector3{ x + hx, base - 1.0f, z - hz }, Vector3{ 0, 0, 1 }, Vector3{ 1, 0, 0 }, hz * 2.0f,
                   h + 1.0f, 1321 + i + v * 20, 0.3f, 2.8f, 1.8f );
        }
        m_keys[static_cast<size_t>( PropKindE::FAVELA )] = { rgb( 128, 128, 128 ), rgb( 128, 128, 128 ),
                                                             rgb( 40, 46, 58 ) };
    }
    for ( int v = 0; v < 2; ++v )
    {   // Water villa on stilts with a thatched roof and a jetty.
        MeshBuilder &m = add( PropKindE::WATER_VILLA, 0.0f, FacingE::ROAD );
        const Color  wood = rgb( 150, 110, 76 ), thatch = rgb( 170, 140, 92 );
        for ( float x : { -3.0f, 3.0f } )
            for ( float z : { -3.5f, 3.5f } ) m.tube( Vector3{ x, -3.0f, z }, Vector3{ x, 1.6f, z }, 0.15f, 4, wood );
        m.box( Vector3{ 0, 1.7f, 0 }, Vector3{ 3.8f, 0.15f, 4.4f }, wood );
        m.box( Vector3{ 0, 3.0f, 0 }, Vector3{ 3.0f, 1.2f, 3.6f }, rgb( 236, 226, 206 ) );
        hip( m, Vector3{ 0, 4.2f, 0 }, 3.0f, 3.6f, 2.6f, 1.0f, thatch );
        m.box( Vector3{ 9.0f, 1.6f, 0 }, Vector3{ 5.5f, 0.1f, 0.8f }, wood );
        for ( int i = 0; i < 4; ++i )
            m.tube( Vector3{ 5.0f + 2.8f * i, -3.0f, 0.7f }, Vector3{ 5.0f + 2.8f * i, 1.5f, 0.7f }, 0.1f, 4, wood );
        panes( m, Vector3{ 3.0f, 1.8f, -3.6f }, Vector3{ 0, 0, 1 }, Vector3{ 1, 0, 0 }, 7.2f, 2.4f, 1361 + v, 0.6f,
               3.0f, 0.4f );
        m_keys[static_cast<size_t>( PropKindE::WATER_VILLA )] = { rgb( 128, 128, 128 ), rgb( 128, 128, 128 ),
                                                                  rgb( 40, 46, 58 ) };
    }
    {   // Balinese split gate.
        MeshBuilder &m = add( PropKindE::TEMPLE_GATE, 2.0f, FacingE::ALONG );
        const Color  brick = rgb( 150, 80, 60 ), stone = rgb( 110, 108, 100 );
        for ( float x : { -1.0f, 1.0f } )
        {
            for ( int s = 0; s < 8; ++s )
            {
                const float y = 1.0f * s, w = 2.4f - 0.24f * s;
                m.box( Vector3{ x * ( 1.6f + w * 0.5f ), y + 0.5f, 0 }, Vector3{ w * 0.5f, 0.5f, w * 0.6f },
                       s % 2 ? stone : brick );
            }
            m.cylinder( Vector3{ x * 2.0f, 8.0f, 0 }, 0.4f, 0.05f, 1.5f, 6, stone );
        }
    }
    {   // Prayer flags strung between poles.
        MeshBuilder &m = add( PropKindE::PRAYER_FLAGS, 0.0f, FacingE::FREE );
        const Color  flags[] = { rgb( 40, 90, 200 ), rgb( 240, 240, 240 ), rgb( 210, 40, 40 ), rgb( 40, 160, 70 ),
                                 rgb( 240, 200, 40 ) };
        m.tube( Vector3{ 0, 0, -8.0f }, Vector3{ 0, 7.0f, -8.0f }, 0.08f, 4, rgb( 120, 100, 80 ) );
        m.tube( Vector3{ 0, 0, 8.0f }, Vector3{ 0, 5.0f, 8.0f }, 0.08f, 4, rgb( 120, 100, 80 ) );
        for ( int line = 0; line < 2; ++line )
            for ( int i = 0; i < 20; ++i )
            {
                const float t = ( i + 0.5f ) / 20.0f, z = -8.0f + 16.0f * t;
                const float y = lerpf( 7.0f, 5.0f, t ) - 1.2f * std::sin( t * 3.14159f ) - line * 1.4f;
                m.quad( Vector3{ 0, y, z - 0.3f }, Vector3{ 0, y, z + 0.3f }, Vector3{ 0.05f, y - 0.7f, z + 0.3f },
                        Vector3{ 0.05f, y - 0.7f, z - 0.3f }, flags[i % 5] );
            }
    }
    for ( int v = 0; v < 2; ++v )
    {   // Wayside cross under a little roof, or a small white shrine.
        MeshBuilder &m = add( PropKindE::WAYSIDE_CROSS, 0.3f, FacingE::ROAD );
        if ( v == 0 )
        {
            m.box( Vector3{ 0, 1.6f, 0 }, Vector3{ 0.1f, 1.6f, 0.1f }, darkWood );
            m.box( Vector3{ 0, 2.4f, 0 }, Vector3{ 0.08f, 0.08f, 0.7f }, darkWood );
            gable( m, Vector3{ 0, 3.2f, 0 }, 0.25f, 0.6f, 0.4f, 0.1f, darkWood, darkWood );
        }
        else
        {
            m.box( Vector3{ 0, 1.2f, 0 }, Vector3{ 0.7f, 1.2f, 0.9f }, white );
            gable( m, Vector3{ 0, 2.4f, 0 }, 0.7f, 0.9f, 0.7f, 0.15f, rgb( 150, 70, 52 ), white );
            m.box( Vector3{ 0.72f, 1.4f, 0 }, Vector3{ 0.03f, 0.5f, 0.35f }, rgb( 60, 70, 110 ) );
        }
    }
    for ( int v = 0; v < 2; ++v )
    {   // Beach umbrella with two loungers.
        MeshBuilder &m = keyed( PropKindE::PARASOL, 0.0f, FacingE::FREE, rgb( 240, 120, 60 ) );
        m.tube( Vector3{ 0, 0, 0 }, Vector3{ 0, 2.6f, 0 }, 0.04f, 4, white );
        m.cylinder( Vector3{ 0, 2.1f, 0 }, 1.6f, 0.05f, 0.6f, 8, keyA( 1.0f ), {}, 0.2f * v );
        for ( float z : { -1.0f, 1.0f } ) m.box( Vector3{ 0.8f, 0.3f, z }, Vector3{ 0.9f, 0.08f, 0.35f }, white );
    }
    for ( int v = 0; v < 5; ++v )
    {   // Hedgerow: one long leafy body with a rounded top that joins its neighbours. Forms 0 to 2 are clipped (the third
        // with a small tree), 3 and 4 grow wild and blossom.
        MeshBuilder &m = add( PropKindE::HEDGE, 0.0f, FacingE::ALONG );
        constexpr int Parts = 5;
        const bool    wild = v >= 3;
        // (Its ends slope down and draw in, so that no flat end wall shows where one meets the next.)
        auto          top = [v, wild]( int i )
        { return !wild ? ( i == 0 || i == Parts ? 0.95f : 1.3f ) : i == 0 || i == Parts ? 1.0f : 1.15f + 0.28f * static_cast<float>( ( i * 3 + v ) % 4 ); };
        auto wide = [v, wild]( int i ) { return i == 0 || i == Parts ? 0.34f : !wild ? 0.58f : 0.55f + 0.14f * static_cast<float>( ( i + v ) % 3 ); };
        static const float across[5] = { 1.0f, 0.95f, 0.0f, -0.95f, -1.0f }, up[5] = { 0.0f, 0.78f, 1.0f, 0.78f, 0.0f };
        const size_t       first = m.vertexCount();
        // The flanks first: dappled but whole, so that looking along a hedge one does not see through it.
        for ( int crown = 0; crown < 2; ++crown )
        {
            const size_t from = m.vertexCount();
            for ( int i = 0; i < Parts; ++i )
            {
                const float z0 = -2.9f + 5.8f * static_cast<float>( i ) / Parts, z1 = -2.9f + 5.8f * static_cast<float>( i + 1 ) / Parts;
                const Color c = rgb( 60 + 4 * ( ( i + v ) % 3 ), 104 + 5 * ( ( i * 2 + v ) % 3 ), 46 );
                for ( int k = crown ? 1 : 0; k < 4; k += crown ? 1 : 3 )
                {
                    if ( crown && k == 3 ) break;
                    m.quad( Vector3{ across[k] * wide( i ), up[k] * top( i ), z0 }, Vector3{ across[k] * wide( i + 1 ), up[k] * top( i + 1 ), z1 },
                            Vector3{ across[k + 1] * wide( i + 1 ), up[k + 1] * top( i + 1 ), z1 },
                            Vector3{ across[k + 1] * wide( i ), up[k + 1] * top( i ), z0 }, scaleColor( c, crown ? 1.16f : 1.0f ),
                            crown ? Mat{} : Mat{ -0.09f, 0.0f } );
                }
            }
            if ( crown ) m.leaves( from );
        }
        for ( float z : { -2.9f, 2.9f } )
            for ( int k = 1; k < 4; ++k )
                m.tri( Vector3{ across[0] * 0.34f, 0, z }, Vector3{ across[k] * 0.34f, up[k] * top( 0 ), z },
                       Vector3{ across[k + 1] * 0.34f, up[k + 1] * top( 0 ), z }, rgb( 66, 112, 50 ), Mat{ -0.09f, 0.0f } );
        if ( v == 2 )
        {
            m.tube( Vector3{ 0, 0, 0.4f }, Vector3{ 0, 2.6f, 0.4f }, 0.14f, 4, rgb( 92, 72, 54 ) );
            m.blob( Vector3{ 0, 3.3f, 0.4f }, Vector3{ 1.5f, 1.3f, 1.6f }, rgb( 70, 112, 48 ), 1371, 0.35f );
            m.leaves( m.vertexCount() - 60 );
        }
        m.smoothNormals( first, 80.0f );
        if ( wild )
            for ( int i = 0; i < 14; ++i )
            {
                const float   z = -2.6f + 0.39f * static_cast<float>( i ), x = 0.45f * static_cast<float>( ( i * 5 + v ) % 3 - 1 );
                const float   y = 1.2f + 0.14f * static_cast<float>( ( i * 7 ) % 3 ) - std::abs( x ) * 0.45f;
                const Color   bloom = ( i + v ) % 3 == 0 ? rgb( 236, 140, 170 ) : rgb( 244, 244, 232 );
                const Vector3 p = { x * 1.1f, y, z };
                m.tri( Vector3{ p.x, p.y, p.z - 0.11f }, Vector3{ p.x, p.y + 0.13f, p.z }, Vector3{ p.x, p.y, p.z + 0.11f }, bloom );
            }
    }
    {   // White ranch fence.
        MeshBuilder &m = add( PropKindE::RANCH_FENCE, 0.0f, FacingE::ALONG );
        for ( int i = 0; i < 3; ++i )
            m.box( Vector3{ 0, 0.7f, -2.6f + 2.6f * i }, Vector3{ 0.08f, 0.7f, 0.08f }, white );
        for ( float y : { 0.5f, 0.9f, 1.3f } ) m.box( Vector3{ 0.1f, y, 0 }, Vector3{ 0.03f, 0.08f, 2.7f }, white );
    }
    {   // Lattice power pylon.
        MeshBuilder &m = add( PropKindE::POWER_PYLON, 1.5f, FacingE::ALONG );
        for ( float x : { -1.0f, 1.0f } )
            for ( float z : { -1.0f, 1.0f } )
                m.tube( Vector3{ x * 3.0f, 0, z * 3.0f }, Vector3{ x * 0.8f, 30.0f, z * 0.8f }, 0.15f, 4, steel );
        for ( int i = 1; i < 6; ++i )
        {
            const float y = 5.0f * i, w = 3.0f - 2.2f * y / 30.0f;
            m.tube( Vector3{ -w, y, -w }, Vector3{ w, y, -w }, 0.06f, 3, steel );
            m.tube( Vector3{ -w, y, w }, Vector3{ w, y, w }, 0.06f, 3, steel );
            m.tube( Vector3{ -w, y - 5.0f, -w }, Vector3{ w, y, -w }, 0.05f, 3, steel );
        }
        for ( float y : { 22.0f, 28.0f } )
        {
            m.box( Vector3{ 0, y, 0 }, Vector3{ 9.0f - ( y > 25.0f ? 3.0f : 0.0f ), 0.25f, 0.4f }, steel );
            for ( float x : { -1.0f, 1.0f } )
                m.tube( Vector3{ x * ( 8.5f - ( y > 25.0f ? 3.0f : 0.0f ) ), y, 0 },
                        Vector3{ x * ( 8.5f - ( y > 25.0f ? 3.0f : 0.0f ) ), y - 2.0f, 0 }, 0.12f, 4,
                        rgb( 200, 210, 220 ) );
        }
    }
    for ( int v = 0; v < 3; ++v )
    {   // Hot air balloon, high above.
        MeshBuilder &m = keyed( PropKindE::BALLOON, 0.0f, FacingE::FREE, rgb( 230, 80, 60 ) );
        const float  y = 40.0f + 25.0f * v;
        m.blob( Vector3{ 0, y + 9.0f, 0 }, Vector3{ 7.0f, 8.5f, 7.0f }, keyA( 1.0f ), 1381 + v, 0.0f );
        m.cylinder( Vector3{ 0, y + 1.6f, 0 }, 2.0f, 5.5f, 3.0f, 12, keyA( 0.8f ) );
        for ( int i = 0; i < 6; ++i )
        {
            const float a = Tau * i / 6.0f;
            m.quad( Vector3{ std::cos( a ) * 7.05f, y + 9.0f, std::sin( a ) * 7.05f },
                    Vector3{ std::cos( a + 0.15f ) * 7.05f, y + 9.0f, std::sin( a + 0.15f ) * 7.05f },
                    Vector3{ std::cos( a + 0.15f ) * 5.6f, y + 3.5f, std::sin( a + 0.15f ) * 5.6f },
                    Vector3{ std::cos( a ) * 5.6f, y + 3.5f, std::sin( a ) * 5.6f }, rgb( 250, 240, 200 ) );
        }
        m.box( Vector3{ 0, y - 0.6f, 0 }, Vector3{ 0.7f, 0.6f, 0.7f }, rgb( 150, 110, 70 ) );
        m.box( Vector3{ 0, y + 0.6f, 0 }, Vector3{ 0.25f, 0.4f, 0.25f }, rgb( 255, 170, 80 ), Mat{ 0.8f, 0.0f } );
    }

    // ---- Boats (on the water) ---------------------------------------------------------------------------------------
    for ( int v = 0; v < 3; ++v )
    {   // Sailing boat: a sloop, a lateen-rigged felucca, or a junk (by the sail's colour).
        MeshBuilder &m = keyed( PropKindE::SAILBOAT, 0.0f, FacingE::FREE, rgb( 244, 242, 236 ), rgb( 236, 236, 236 ) );
        const float  l = 4.0f + 1.5f * v;
        m.taperedBox( Vector3{ 0, -0.3f, 0 }, Vector2{ 0.5f, l * 0.8f }, Vector3{ 0, 0.8f, 0 }, Vector2{ 1.2f, l },
                      keyB( 1.0f ) );
        m.box( Vector3{ 0, 0.85f, 0 }, Vector3{ 1.1f, 0.05f, l * 0.95f }, rgb( 170, 130, 90 ) );
        const float h = 7.0f + 2.0f * v;
        m.tube( Vector3{ 0, 0.8f, l * 0.15f }, Vector3{ 0, h, l * 0.15f }, 0.08f, 4, rgb( 120, 100, 80 ) );
        if ( v == 1 )
            m.tri( Vector3{ 0, 1.6f, -l * 0.9f }, Vector3{ 0, h + 3.0f, l * 0.9f }, Vector3{ 0, 1.2f, l * 0.6f },
                   keyA( 1.0f ) );
        else
        {
            m.tri( Vector3{ 0, 1.4f, l * 0.15f }, Vector3{ 0, h, l * 0.15f }, Vector3{ 0, 1.4f, -l * 0.7f },
                   keyA( 1.0f ) );
            m.tri( Vector3{ 0, 1.2f, l * 0.25f }, Vector3{ 0, h * 0.85f, l * 0.18f }, Vector3{ 0, 1.0f, l * 0.95f },
                   keyA( 0.92f ) );
            if ( v == 2 )
                for ( int i = 1; i < 4; ++i )
                    m.box( Vector3{ 0, 1.4f + ( h - 1.4f ) * i / 4.0f,
                                    l * 0.15f - l * 0.85f * ( 1.0f - i / 4.0f ) * 0.5f },
                           Vector3{ 0.03f, 0.04f, l * 0.85f * ( 1.0f - i / 4.0f ) * 0.5f }, rgb( 80, 60, 40 ) );
        }
    }
    for ( int v = 0; v < 2; ++v )
    {   // Small boat: a pirogue, a longtail, a lobster boat.
        MeshBuilder &m = keyed( PropKindE::BOAT, 0.0f, FacingE::FREE, rgb( 40, 110, 170 ), rgb( 240, 240, 236 ) );
        const float  l = 4.5f + 2.0f * v;
        m.taperedBox( Vector3{ 0, -0.2f, 0 }, Vector2{ 0.5f, l * 0.75f }, Vector3{ 0, 0.7f, 0 }, Vector2{ 1.1f, l },
                      keyA( 1.0f ) );
        m.box( Vector3{ 0, 0.72f, 0 }, Vector3{ 1.12f, 0.05f, l }, keyB( 1.0f ) );
        m.tri( Vector3{ 0, 0.7f, l }, Vector3{ 0, 1.6f, l + 0.6f }, Vector3{ 0, 0.7f, l - 0.8f }, keyA( 0.9f ) );
        if ( v == 1 )
        {
            m.box( Vector3{ 0, 1.6f, -l * 0.2f }, Vector3{ 0.9f, 0.9f, 1.2f }, keyB( 1.0f ) );
            m.box( Vector3{ 0, 1.9f, -l * 0.2f + 1.21f }, Vector3{ 0.7f, 0.35f, 0.02f }, keyC( 0.4f ), Glass );
        }
    }
    {   // Kerala houseboat.
        MeshBuilder &m = add( PropKindE::HOUSEBOAT, 0.0f, FacingE::FREE );
        const Color  wood = rgb( 90, 60, 40 ), straw = rgb( 190, 160, 100 );
        m.taperedBox( Vector3{ 0, -0.3f, 0 }, Vector2{ 1.2f, 9.0f }, Vector3{ 0, 0.8f, 0 }, Vector2{ 2.0f, 11.0f },
                      wood );
        for ( int i = 0; i < 8; ++i )
        {
            const float a0 = 3.14159f * i / 8.0f, a1 = 3.14159f * ( i + 1 ) / 8.0f;
            m.quad( Vector3{ -std::cos( a0 ) * 2.0f, 0.8f + std::sin( a0 ) * 2.4f, -7.0f },
                    Vector3{ -std::cos( a1 ) * 2.0f, 0.8f + std::sin( a1 ) * 2.4f, -7.0f },
                    Vector3{ -std::cos( a1 ) * 2.0f, 0.8f + std::sin( a1 ) * 2.4f, 7.0f },
                    Vector3{ -std::cos( a0 ) * 2.0f, 0.8f + std::sin( a0 ) * 2.4f, 7.0f }, straw );
        }
        m.tri( Vector3{ 0, 0.8f, 11.0f }, Vector3{ 0, 2.4f, 11.6f }, Vector3{ 0, 0.8f, 9.0f }, wood );
    }

    // ---- Animals ----------------------------------------------------------------------------------------------------
    // The species of data/animals.txt. A kind's first variant is the one that crosses the road as traffic: standing
    // or walking, and as long and broad as the box it is hit with (Models.cpp).
    struct Wild
    {
        PropKindE   m_kind;    ///< which prop
        const char *m_name;    ///< the species
        AnimalPoseE m_pose;    ///< what it does
        float       m_back;    ///< the height of its back
        Color       m_coat;    ///< its coat (no alpha: the species' own)
        float       m_radius;  ///< the prop's own
    };
    const Color own{ 0, 0, 0, 0 };
    const Wild  wild[] = {
        { PropKindE::COW, "cow", AnimalPoseE::WALK, 1.65f, own, 0.0f },
        { PropKindE::COW, "browncow", AnimalPoseE::STAND, 1.65f, own, 0.0f },
        { PropKindE::COW, "highland", AnimalPoseE::STAND, 1.55f, own, 0.0f },
        { PropKindE::COW, "cow", AnimalPoseE::GRAZE, 1.65f, own, 0.0f },
        { PropKindE::COW, "browncow", AnimalPoseE::LIE, 1.65f, own, 0.0f },
        { PropKindE::SHEEP, "sheep", AnimalPoseE::WALK, 1.05f, own, 0.0f },
        { PropKindE::SHEEP, "sheep", AnimalPoseE::STAND, 1.05f, rgb( 226, 222, 210 ), 0.0f },
        { PropKindE::SHEEP, "sheep", AnimalPoseE::GRAZE, 1.02f, own, 0.0f },
        { PropKindE::SHEEP, "lamb", AnimalPoseE::STAND, 0.6f, own, 0.0f },
        { PropKindE::HORSE, "horse", AnimalPoseE::WALK, 1.7f, own, 0.0f },
        { PropKindE::HORSE, "horse", AnimalPoseE::STAND, 1.7f, rgb( 236, 234, 228 ), 0.0f },
        { PropKindE::HORSE, "horse", AnimalPoseE::STAND, 1.7f, rgb( 48, 40, 36 ), 0.0f },
        { PropKindE::HORSE, "horse", AnimalPoseE::GRAZE, 1.7f, own, 0.0f },
        { PropKindE::CAMEL, "camel", AnimalPoseE::WALK, 2.25f, own, 0.0f },
        { PropKindE::CAMEL, "bactrian", AnimalPoseE::STAND, 2.2f, own, 0.0f },
        { PropKindE::ELEPHANT, "elephant", AnimalPoseE::WALK, 3.1f, own, 1.5f },
        { PropKindE::GIRAFFE, "giraffe", AnimalPoseE::WALK, 2.9f, own, 0.0f },
        { PropKindE::ZEBRA, "zebra", AnimalPoseE::WALK, 1.6f, own, 0.0f },
        { PropKindE::KANGAROO, "kangaroo", AnimalPoseE::STAND, 0.0f, own, 0.0f },
        { PropKindE::LLAMA, "llama", AnimalPoseE::WALK, 1.3f, own, 0.0f },
        { PropKindE::LLAMA, "whitellama", AnimalPoseE::STAND, 1.3f, own, 0.0f },
        { PropKindE::BISON, "bison", AnimalPoseE::WALK, 1.95f, own, 0.0f },
        { PropKindE::MOOSE, "moose", AnimalPoseE::WALK, 2.2f, own, 0.0f },
        { PropKindE::REINDEER, "reindeer", AnimalPoseE::WALK, 1.35f, own, 0.0f },
        { PropKindE::YAK, "yak", AnimalPoseE::WALK, 1.65f, own, 0.0f },
        { PropKindE::PANDA, "panda", AnimalPoseE::SIT, 0.0f, own, 0.0f },
        { PropKindE::FLAMINGO, "flamingo", AnimalPoseE::STAND, 0.0f, own, 0.0f },
    };
    uint64_t which = 1401;
    for ( const Wild &w : wild )
    {
        AnimalSpec one;
        one.m_kind = w.m_name;
        one.m_pose = w.m_pose;
        one.m_backHeight = w.m_back;
        one.m_coat = w.m_coat;
        one.m_key = which++;
        one.m_budget = 420;   // they stand in the fields by the herd
        buildAnimal( add( w.m_kind, w.m_radius ), one );
    }

    // ---- Landmarks: one variant per monument (rules pick theirs with .v(n)) -------------------------------------------
    const Color sandstone = rgb( 200, 178, 130 ), marble = rgb( 230, 224, 210 ), copper = rgb( 96, 156, 130 ),
                gold = rgb( 222, 178, 70 );
    {   // 0 Big Ben and a wing of the parliament.
        MeshBuilder &m = add( PropKindE::LANDMARK, 0.0f, FacingE::ROAD );
        m.box( Vector3{ 0, 27.0f, 0 }, Vector3{ 4.0f, 27.0f, 4.0f }, sandstone );
        m.box( Vector3{ 0, 47.0f, 0 }, Vector3{ 4.6f, 4.0f, 4.6f }, rgb( 186, 160, 110 ) );
        for ( int i = 0; i < 4; ++i )
        {
            const float   a = Tau * i / 4.0f;
            const Vector3 c = { std::cos( a ) * 4.65f, 47.0f, std::sin( a ) * 4.65f };
            m.box( c,
                   Vector3{ std::abs( std::cos( a ) ) > 0.5f ? 0.05f : 2.6f, 2.6f,
                            std::abs( std::cos( a ) ) > 0.5f ? 2.6f : 0.05f },
                   rgb( 240, 236, 220 ), Mat{ 0.3f, 0.0f } );
        }
        m.box( Vector3{ 4.72f, 47.5f, 0 }, Vector3{ 0.04f, 1.8f, 0.12f }, rgb( 30, 30, 30 ) );
        m.box( Vector3{ 4.72f, 47.0f, 0.6f }, Vector3{ 0.04f, 0.12f, 1.0f }, rgb( 30, 30, 30 ) );
        m.taperedBox( Vector3{ 0, 51.0f, 0 }, Vector2{ 4.2f, 4.2f }, Vector3{ 0, 58.0f, 0 }, Vector2{ 2.5f, 2.5f },
                      rgb( 70, 84, 80 ) );
        m.taperedBox( Vector3{ 0, 58.0f, 0 }, Vector2{ 2.5f, 2.5f }, Vector3{ 0, 70.0f, 0 }, Vector2{ 0.1f, 0.1f },
                      rgb( 70, 84, 80 ) );
        m.box( Vector3{ 0, 11.0f, 34.0f }, Vector3{ 9.0f, 11.0f, 30.0f }, sandstone );
        for ( int i = 0; i < 12; ++i )
            m.cylinder( Vector3{ 9.0f, 22.0f, 6.0f + 5.0f * i }, 0.6f, 0.05f, 4.0f, 6, rgb( 186, 160, 110 ) );
        panes( m, Vector3{ 9.0f, 0, 4.0f }, Vector3{ 0, 0, 1 }, Vector3{ 1, 0, 0 }, 60.0f, 22.0f, 2001, 0.4f, 4.0f,
               2.0f );
    }
    {   // 1 Tower Bridge.
        MeshBuilder &m = add( PropKindE::LANDMARK, 0.0f, FacingE::ROAD );
        const Color  stone = rgb( 206, 196, 176 ), blue = rgb( 70, 120, 170 );
        for ( float z : { -30.0f, 30.0f } )
        {
            m.box( Vector3{ 0, 22.0f, z }, Vector3{ 7.0f, 22.0f, 7.0f }, stone );
            for ( float x : { -6.0f, 6.0f } )
                for ( float dz : { -6.0f, 6.0f } )
                {
                    m.cylinder( Vector3{ x, 44.0f, z + dz }, 1.4f, 1.4f, 4.0f, 8, stone );
                    m.cylinder( Vector3{ x, 48.0f, z + dz }, 1.6f, 0.05f, 5.0f, 8, rgb( 80, 90, 100 ) );
                }
            m.taperedBox( Vector3{ 0, 44.0f, z }, Vector2{ 5.0f, 5.0f }, Vector3{ 0, 52.0f, z }, Vector2{ 0.1f, 0.1f },
                          rgb( 80, 90, 100 ) );
            for ( float x : { -1.0f, 1.0f } )
                m.tube( Vector3{ x * 6.0f, 30.0f, z + ( z > 0 ? 6.0f : -6.0f ) },
                        Vector3{ x * 6.0f, 9.0f, z + ( z > 0 ? 50.0f : -50.0f ) }, 0.6f, 6, blue );
        }
        m.box( Vector3{ 0, 8.5f, 0 }, Vector3{ 6.0f, 0.8f, 80.0f }, blue );
        for ( float x : { -5.0f, 5.0f } ) m.box( Vector3{ x, 37.0f, 0 }, Vector3{ 1.2f, 1.6f, 23.0f }, blue );
    }
    {   // 2 Colosseum: an elliptical ring in three arcaded tiers, one side fallen.
        MeshBuilder &m = add( PropKindE::LANDMARK, 0.0f, FacingE::ROAD );
        const Color  trav = rgb( 214, 198, 168 ), shadow = rgb( 70, 60, 50 );
        const int    n = 40;
        for ( int i = 0; i < n; ++i )
        {
            const float a0 = Tau * i / n, a1 = Tau * ( i + 1 ) / n;
            const float h = ( i > 26 && i < 36 ) ? 30.0f : 46.0f;
            for ( float r : { 1.0f, 0.82f } )
            {
                const Vector3 p0 = { std::cos( a0 ) * 47.0f * r, 0, std::sin( a0 ) * 39.0f * r };
                const Vector3 p1 = { std::cos( a1 ) * 47.0f * r, 0, std::sin( a1 ) * 39.0f * r };
                m.quad( p0, p1, Vector3{ p1.x, h, p1.z }, Vector3{ p0.x, h, p0.z },
                        r < 1.0f ? scaleColor( trav, 0.8f ) : trav );
            }
            const Vector3 o0 = { std::cos( a0 ) * 47.2f, 0, std::sin( a0 ) * 39.2f },
                          o1 = { std::cos( a1 ) * 47.2f, 0, std::sin( a1 ) * 39.2f };
            for ( int t = 0; t < 3; ++t )
            {
                const float y0 = 3.0f + 11.0f * t, y1 = y0 + 7.0f;
                if ( y1 > h ) break;
                const Vector3 q0 = Vector3Lerp( o0, o1, 0.25f ), q1 = Vector3Lerp( o0, o1, 0.75f );
                m.quad( Vector3{ q0.x, y0, q0.z }, Vector3{ q1.x, y0, q1.z }, Vector3{ q1.x, y1, q1.z },
                        Vector3{ q0.x, y1, q0.z }, shadow );
            }
        }
    }
    {   // 3 The Leaning Tower of Pisa and its cathedral.
        MeshBuilder &m = add( PropKindE::LANDMARK, 0.0f, FacingE::ROAD );
        const float  lean = std::tan( 0.07f );
        for ( int i = 0; i < 8; ++i )
        {
            const float y = 7.0f * i;
            m.cylinder( Vector3{ y * lean, y, 0 }, 7.8f - ( i == 7 ? 2.0f : 0.0f ), 7.8f - ( i == 7 ? 2.0f : 0.0f ),
                        7.0f, 16, marble );
            m.cylinder( Vector3{ ( y + 6.6f ) * lean, y + 6.6f, 0 }, 8.3f, 8.3f, 0.4f, 16, rgb( 214, 206, 190 ) );
        }
        m.box( Vector3{ 10.0f, 8.0f, 45.0f }, Vector3{ 9.0f, 8.0f, 28.0f }, marble );
        gable( m, Vector3{ 10.0f, 16.0f, 45.0f }, 9.0f, 28.0f, 5.0f, 0.3f, rgb( 160, 90, 70 ), marble );
        m.cylinder( Vector3{ 10.0f, 16.0f, 40.0f }, 6.0f, 6.0f, 4.0f, 12, marble );
        m.blob( Vector3{ 10.0f, 20.0f, 40.0f }, Vector3{ 6.0f, 5.0f, 6.0f }, rgb( 200, 190, 170 ), 2011, 0.0f );
    }
    {   // 4 A basilica's dome over a columned front (St Peter's, Yamoussoukro).
        MeshBuilder &m = keyed( PropKindE::LANDMARK, 0.0f, FacingE::ROAD, rgb( 226, 214, 186 ), rgb( 120, 136, 150 ) );
        m.box( Vector3{ 0, 14.0f, 0 }, Vector3{ 30.0f, 14.0f, 40.0f }, keyA( 1.0f ) );
        m.cylinder( Vector3{ -8.0f, 28.0f, 0 }, 18.0f, 18.0f, 14.0f, 20, keyA( 0.95f ) );
        m.blob( Vector3{ -8.0f, 42.0f, 0 }, Vector3{ 18.0f, 20.0f, 18.0f }, keyB( 1.0f ), 2021, 0.0f );
        m.cylinder( Vector3{ -8.0f, 60.0f, 0 }, 3.0f, 2.5f, 8.0f, 10, keyA( 1.0f ) );
        m.cylinder( Vector3{ -8.0f, 68.0f, 0 }, 2.5f, 0.1f, 5.0f, 10, keyB( 0.9f ) );
        for ( int i = 0; i < 10; ++i )
            m.cylinder( Vector3{ 31.5f, 0, -27.0f + 6.0f * i }, 1.3f, 1.2f, 26.0f, 10, keyA( 1.0f ) );
        m.box( Vector3{ 32.0f, 27.0f, 0 }, Vector3{ 2.5f, 2.0f, 31.0f }, keyA( 0.95f ) );
    }
    {   // 5 Sagrada Familia: a crowd of perforated spires.
        MeshBuilder &m = add( PropKindE::LANDMARK, 0.0f, FacingE::ROAD );
        const Color  s = rgb( 190, 170, 140 );
        m.box( Vector3{ 0, 18.0f, 0 }, Vector3{ 22.0f, 18.0f, 40.0f }, s );
        const float spires[][3] = { { 18, -30, 98 },  { 18, -18, 105 },  { 18, 18, 105 },  { 18, 30, 98 },
                                    { -18, -30, 95 }, { -18, -18, 100 }, { -18, 18, 100 }, { -18, 30, 95 },
                                    { 0, 0, 160 },    { 0, -12, 130 },   { 0, 12, 130 } };
        for ( const auto &sp : spires )
        {
            m.cylinder( Vector3{ sp[0], 20.0f, sp[1] }, 3.5f, 0.6f, sp[2] - 20.0f, 8, s );
            m.blob( Vector3{ sp[0], sp[2], sp[1] }, Vector3{ 1.4f, 2.0f, 1.4f }, rgb( 220, 120, 60 ), 2031, 0.3f );
            for ( int i = 0; i < 6; ++i )
                m.cylinder( Vector3{ sp[0], 26.0f + 10.0f * i, sp[1] }, 3.4f - 0.3f * i, 3.4f - 0.3f * i, 0.6f, 8,
                            scaleColor( s, 0.75f ) );
        }
    }
    {   // 6 Neuschwanstein on its crag.
        MeshBuilder &m = add( PropKindE::LANDMARK, 0.0f, FacingE::ROAD );
        const Color  wall = rgb( 238, 234, 226 ), roof = rgb( 80, 96, 120 );
        m.blob( Vector3{ 0, 4.0f, 0 }, Vector3{ 40.0f, 20.0f, 34.0f }, rgb( 120, 116, 104 ), 2041, 0.4f );
        m.box( Vector3{ 0, 34.0f, 0 }, Vector3{ 9.0f, 14.0f, 26.0f }, wall );
        gable( m, Vector3{ 0, 48.0f, 0 }, 9.0f, 26.0f, 8.0f, 0.3f, roof, wall );
        const float towers[][4] = { { 10, -24, 62, 3.5f },
                                    { 10, 22, 52, 3.0f },
                                    { -10, -20, 56, 3.2f },
                                    { -8, 26, 46, 2.6f },
                                    { 12, 0, 46, 2.4f } };
        for ( const auto &t : towers )
        {
            m.cylinder( Vector3{ t[0], 20.0f, t[1] }, t[3], t[3], t[2] - 20.0f, 12, wall );
            m.cylinder( Vector3{ t[0], t[2], t[1] }, t[3] + 0.4f, 0.1f, t[3] * 2.6f, 12, roof );
            panes( m, Vector3{ t[0] + t[3], 20.0f, t[1] - 1.0f }, Vector3{ 0, 0, 1 }, Vector3{ 1, 0, 0 }, 2.0f,
                   t[2] - 22.0f, 2042, 0.2f, 4.0f, 3.0f );
        }
        panes( m, Vector3{ 9.0f, 20.0f, -26.0f }, Vector3{ 0, 0, 1 }, Vector3{ 1, 0, 0 }, 52.0f, 28.0f, 2043, 0.3f,
               4.0f, 2.0f );
    }
    {   // 7 Mont-Saint-Michel: the rock, the town, the abbey and its spire.
        MeshBuilder &m = add( PropKindE::LANDMARK, 0.0f, FacingE::ROAD );
        m.blob( Vector3{ 0, 8.0f, 0 }, Vector3{ 60.0f, 40.0f, 55.0f }, rgb( 150, 140, 124 ), 2051, 0.3f );
        Rng r( 2052 );
        for ( int i = 0; i < 24; ++i )
        {
            const float a = r.range( 0.0f, Tau ), rr = r.range( 25.0f, 50.0f ), y = 48.0f - rr * 0.8f;
            m.box( Vector3{ std::cos( a ) * rr, y, std::sin( a ) * rr }, Vector3{ 3.0f, 4.0f, 3.5f },
                   rgb( 170, 160, 144 ) );
            hip( m, Vector3{ std::cos( a ) * rr, y + 4.0f, std::sin( a ) * rr }, 3.0f, 3.5f, 2.5f, 0.3f, slate );
        }
        m.box( Vector3{ 0, 54.0f, 0 }, Vector3{ 10.0f, 10.0f, 22.0f }, rgb( 168, 158, 140 ) );
        gable( m, Vector3{ 0, 64.0f, 0 }, 10.0f, 22.0f, 7.0f, 0.3f, slate, rgb( 168, 158, 140 ) );
        m.box( Vector3{ 0, 74.0f, 0 }, Vector3{ 3.5f, 6.0f, 3.5f }, rgb( 168, 158, 140 ) );
        m.cylinder( Vector3{ 0, 80.0f, 0 }, 3.0f, 0.1f, 20.0f, 8, slate );
        m.blob( Vector3{ 0, 101.0f, 0 }, Vector3{ 0.5f, 1.2f, 0.5f }, gold, 2053, 0.0f, Glow );
    }
    {   // 8 Brandenburg Gate.
        MeshBuilder &m = add( PropKindE::LANDMARK, 0.0f, FacingE::ROAD );
        for ( int i = 0; i < 6; ++i )
            m.cylinder( Vector3{ 0, 1.5f, -16.0f + 6.4f * i }, 0.9f, 0.8f, 14.0f, 10, sandstone );
        m.box( Vector3{ 0, 0.75f, 0 }, Vector3{ 4.5f, 0.75f, 19.0f }, sandstone );
        m.box( Vector3{ 0, 17.5f, 0 }, Vector3{ 4.5f, 2.0f, 19.0f }, sandstone );
        m.box( Vector3{ 0, 21.0f, 0 }, Vector3{ 3.0f, 1.5f, 8.0f }, sandstone );
        m.box( Vector3{ 0, 23.5f, 0 }, Vector3{ 1.2f, 1.0f, 2.6f }, copper );
        for ( int i = 0; i < 4; ++i )
            m.blob( Vector3{ 0.5f, 23.4f, -1.8f + 1.2f * i }, Vector3{ 0.5f, 1.0f, 0.4f }, copper, 2061 + i, 0.3f );
        m.blob( Vector3{ 0, 26.0f, 0 }, Vector3{ 0.5f, 1.5f, 0.6f }, copper, 2065, 0.2f );
    }
    {   // 9 The Acropolis: the rock and the Parthenon.
        MeshBuilder &m = add( PropKindE::LANDMARK, 0.0f, FacingE::ROAD );
        m.blob( Vector3{ 0, 0, 0 }, Vector3{ 90.0f, 32.0f, 60.0f }, rgb( 168, 156, 134 ), 2071, 0.25f );
        m.taperedBox( Vector3{ 0, 26.0f, 0 }, Vector2{ 60.0f, 40.0f }, Vector3{ 0, 30.0f, 0 }, Vector2{ 56.0f, 38.0f },
                      rgb( 176, 164, 140 ) );
        m.box( Vector3{ 0, 31.0f, 0 }, Vector3{ 16.0f, 1.0f, 34.0f }, marble );
        for ( int i = 0; i < 8; ++i )
            for ( float x : { -14.5f, 14.5f } )
                if ( !( x > 0 && i == 5 ) )
                    m.cylinder( Vector3{ x, 32.0f, -31.0f + 8.9f * i }, 1.0f, 0.85f, 10.5f, 10, marble );
        for ( int i = 0; i < 8; ++i )
            m.cylinder( Vector3{ -14.5f + 4.15f * i, 32.0f, -31.0f }, 1.0f, 0.85f, 10.5f, 10, marble );
        m.box( Vector3{ 0, 43.5f, -18.0f }, Vector3{ 16.0f, 1.0f, 16.0f }, marble );
        m.tri( Vector3{ -16.0f, 44.5f, -32.0f }, Vector3{ 16.0f, 44.5f, -32.0f }, Vector3{ 0, 49.0f, -32.0f }, marble );
    }
    {   // 10 St Basil's: onion domes in every colour.
        MeshBuilder &m = add( PropKindE::LANDMARK, 0.0f, FacingE::ROAD );
        const Color  brick = rgb( 168, 64, 48 );
        m.box( Vector3{ 0, 8.0f, 0 }, Vector3{ 16.0f, 8.0f, 16.0f }, brick );
        m.cylinder( Vector3{ 0, 16.0f, 0 }, 5.0f, 4.0f, 22.0f, 8, brick );
        m.cylinder( Vector3{ 0, 38.0f, 0 }, 4.2f, 0.1f, 12.0f, 8, rgb( 60, 140, 90 ) );
        m.blob( Vector3{ 0, 51.0f, 0 }, Vector3{ 1.4f, 1.6f, 1.4f }, gold, 2081, 0.0f, Shiny );
        const Color domes[8] = { rgb( 230, 60, 60 ),  rgb( 60, 150, 90 ),  rgb( 60, 110, 200 ), rgb( 240, 200, 60 ),
                                 rgb( 230, 120, 40 ), rgb( 80, 180, 170 ), rgb( 200, 60, 140 ), rgb( 120, 180, 60 ) };
        for ( int i = 0; i < 8; ++i )
        {
            const float   a = Tau * i / 8.0f, r = i % 2 ? 11.0f : 12.5f, h = i % 2 ? 22.0f : 28.0f;
            const Vector3 b = { std::cos( a ) * r, 16.0f, std::sin( a ) * r };
            m.cylinder( b, 3.0f, 3.0f, h - 16.0f, 8, i % 2 ? rgb( 236, 220, 190 ) : brick );
            m.blob( Vector3{ b.x, h + 2.5f, b.z }, Vector3{ 3.6f, 3.4f, 3.6f }, domes[i], 2082 + i, 0.15f, Shiny );
            m.cylinder( Vector3{ b.x, h + 5.2f, b.z }, 1.4f, 0.05f, 3.0f, 8, domes[i] );
        }
    }
    {   // 11 A statue with open arms on its pedestal (Christ the Redeemer, Cristo Rei).
        MeshBuilder &m = keyed( PropKindE::LANDMARK, 0.0f, FacingE::ROAD, rgb( 236, 232, 222 ) );
        m.box( Vector3{ 0, 4.0f, 0 }, Vector3{ 3.5f, 4.0f, 3.5f }, keyA( 0.85f ) );
        m.taperedBox( Vector3{ 0, 8.0f, 0 }, Vector2{ 2.6f, 2.8f }, Vector3{ 0, 26.0f, 0 }, Vector2{ 1.6f, 2.2f },
                      keyA( 1.0f ) );
        m.box( Vector3{ 0, 24.5f, 0 }, Vector3{ 1.4f, 1.3f, 14.0f }, keyA( 0.97f ) );
        m.blob( Vector3{ 0.2f, 28.0f, 0 }, Vector3{ 1.3f, 1.6f, 1.3f }, keyA( 1.0f ), 2091, 0.0f );
    }
    {   // 12 The Statue of Liberty.
        MeshBuilder &m = add( PropKindE::LANDMARK, 0.0f, FacingE::ROAD );
        m.taperedBox( Vector3{ 0, 0, 0 }, Vector2{ 12.0f, 12.0f }, Vector3{ 0, 27.0f, 0 }, Vector2{ 8.0f, 8.0f },
                      rgb( 170, 160, 140 ) );
        m.taperedBox( Vector3{ 0, 27.0f, 0 }, Vector2{ 4.5f, 5.0f }, Vector3{ 0, 52.0f, 0 }, Vector2{ 2.4f, 3.0f },
                      copper );
        m.blob( Vector3{ 0.4f, 55.0f, 0 }, Vector3{ 2.0f, 2.6f, 2.0f }, copper, 2101, 0.1f );
        for ( int i = 0; i < 7; ++i )
        {
            const float a = -1.2f + 0.4f * i;
            m.tube( Vector3{ 0.4f, 57.0f, 0 },
                    Vector3{ 0.4f + std::cos( a ) * 0.5f, 57.0f + std::cos( a * 0.5f ) * 3.0f, std::sin( a ) * 3.0f },
                    0.15f, 3, copper );
        }
        m.tube( Vector3{ 0, 49.0f, -2.5f }, Vector3{ 0.5f, 64.0f, -4.0f }, 0.9f, 6, copper );
        m.cylinder( Vector3{ 0.5f, 64.0f, -4.0f }, 1.0f, 1.4f, 2.0f, 8, copper );
        m.blob( Vector3{ 0.5f, 67.0f, -4.0f }, Vector3{ 0.9f, 1.6f, 0.9f }, rgb( 255, 190, 80 ), 2102, 0.3f, Glow );
        m.box( Vector3{ 2.3f, 44.0f, 2.0f }, Vector3{ 0.4f, 2.5f, 1.6f }, copper );
    }
    {   // 13 Sydney Opera House: shells on a podium.
        MeshBuilder &m = add( PropKindE::LANDMARK, 0.0f, FacingE::ROAD );
        const Color  shell = rgb( 244, 242, 234 );
        m.box( Vector3{ 0, 4.0f, 0 }, Vector3{ 30.0f, 4.0f, 60.0f }, rgb( 196, 170, 140 ) );
        auto sail = [&]( float z, float h, float x, float dir )
        {
            const Vector3 base0 = { x - 10.0f, 8.0f, z }, base1 = { x + 10.0f, 8.0f, z },
                          tip = { x, 8.0f + h, z + dir * h * 0.5f };
            const Vector3 back = { x, 8.0f, z + dir * h * 0.9f };
            m.tri( base0, base1, tip, shell, Shiny );
            m.tri( base0, tip, back, scaleColor( shell, 0.93f ), Shiny );
            m.tri( base1, back, tip, scaleColor( shell, 0.9f ), Shiny );
        };
        for ( float x : { -12.0f, 12.0f } )
        {
            sail( -40.0f, 40.0f, x, 1.0f );
            sail( -20.0f, 34.0f, x, 1.0f );
            sail( 0.0f, 26.0f, x, 1.0f );
            sail( 30.0f, 18.0f, x, -1.0f );
        }
    }
    {   // 14 Petronas Towers.
        MeshBuilder &m = add( PropKindE::LANDMARK, 0.0f, FacingE::ROAD );
        const Color  steel2 = rgb( 196, 202, 210 );
        for ( float z : { -22.0f, 22.0f } )
        {
            float y = 0.0f;
            for ( int i = 0; i < 9; ++i )
            {
                const float r = 14.0f - 1.1f * i, h = 40.0f - 2.5f * i;
                m.cylinder( Vector3{ 0, y, z }, r, r * 0.97f, h, 16, steel2, Shiny );
                y += h;
            }
            m.cylinder( Vector3{ 0, y, z }, 3.0f, 0.2f, 70.0f, 8, steel2, Shiny );
        }
        m.box( Vector3{ 0, 170.0f, 0 }, Vector3{ 2.5f, 3.0f, 12.0f }, steel2, Shiny );
        m.tube( Vector3{ 0, 140.0f, -12.0f }, Vector3{ 0, 168.0f, 0 }, 0.6f, 5, steel2 );
        m.tube( Vector3{ 0, 140.0f, 12.0f }, Vector3{ 0, 168.0f, 0 }, 0.6f, 5, steel2 );
    }
    {   // 15 Space Needle.
        MeshBuilder &m = add( PropKindE::LANDMARK, 0.0f, FacingE::ROAD );
        const Color  w = rgb( 236, 236, 236 );
        for ( int i = 0; i < 3; ++i )
        {
            const float   a = Tau * i / 3.0f;
            const Vector3 foot = { std::cos( a ) * 14.0f, 0, std::sin( a ) * 14.0f },
                          waist = { std::cos( a ) * 3.0f, 110.0f, std::sin( a ) * 3.0f };
            const Vector3 top = { std::cos( a ) * 6.0f, 150.0f, std::sin( a ) * 6.0f };
            m.tube( foot, waist, 1.2f, 6, w );
            m.tube( waist, top, 1.0f, 6, w );
        }
        m.cylinder( Vector3{ 0, 150.0f, 0 }, 7.0f, 22.0f, 6.0f, 20, w );
        m.cylinder( Vector3{ 0, 156.0f, 0 }, 22.0f, 14.0f, 4.0f, 20, rgb( 230, 140, 60 ) );
        m.cylinder( Vector3{ 0, 160.0f, 0 }, 14.0f, 4.0f, 4.0f, 20, w );
        m.cylinder( Vector3{ 0, 164.0f, 0 }, 1.0f, 0.1f, 20.0f, 6, w );
    }
    {   // 16 The Capitol.
        MeshBuilder &m = add( PropKindE::LANDMARK, 0.0f, FacingE::ROAD );
        const Color  w = rgb( 240, 238, 232 );
        m.box( Vector3{ 0, 12.0f, 0 }, Vector3{ 20.0f, 12.0f, 110.0f }, w );
        m.cylinder( Vector3{ 0, 24.0f, 0 }, 22.0f, 22.0f, 6.0f, 24, w );
        for ( int i = 0; i < 24; ++i )
        {
            const float a = Tau * i / 24.0f;
            m.cylinder( Vector3{ std::cos( a ) * 20.0f, 30.0f, std::sin( a ) * 20.0f }, 0.8f, 0.8f, 12.0f, 6, w );
        }
        m.cylinder( Vector3{ 0, 30.0f, 0 }, 18.0f, 18.0f, 12.0f, 24, scaleColor( w, 0.9f ) );
        m.blob( Vector3{ 0, 42.0f, 0 }, Vector3{ 19.0f, 18.0f, 19.0f }, w, 2111, 0.0f );
        m.cylinder( Vector3{ 0, 60.0f, 0 }, 3.0f, 3.0f, 8.0f, 12, w );
        m.blob( Vector3{ 0, 70.0f, 0 }, Vector3{ 0.8f, 2.0f, 0.8f }, rgb( 70, 70, 70 ), 2112, 0.0f );
        for ( int i = 0; i < 8; ++i ) m.cylinder( Vector3{ 21.0f, 0, -14.0f + 4.0f * i }, 0.9f, 0.8f, 22.0f, 8, w );
    }
    {   // 17 Obelisk (Washington, Luxor).
        MeshBuilder &m = keyed( PropKindE::LANDMARK, 0.0f, FacingE::ROAD, rgb( 236, 232, 222 ) );
        m.taperedBox( Vector3{ 0, 0, 0 }, Vector2{ 8.4f, 8.4f }, Vector3{ 0, 152.0f, 0 }, Vector2{ 5.2f, 5.2f },
                      keyA( 1.0f ), {}, false );
        m.taperedBox( Vector3{ 0, 152.0f, 0 }, Vector2{ 5.2f, 5.2f }, Vector3{ 0, 169.0f, 0 }, Vector2{ 0.1f, 0.1f },
                      keyA( 0.95f ) );
    }
    {   // 18 HOLLYWOOD on its hill.
        MeshBuilder &m = add( PropKindE::LANDMARK, 0.0f, FacingE::ROAD );
        m.blob( Vector3{ -30.0f, 0, 0 }, Vector3{ 70.0f, 40.0f, 80.0f }, rgb( 150, 140, 96 ), 2121, 0.3f );
        static const char *glyphs[6][5] = {
            { "101", "101", "111", "101", "101" }, { "111", "101", "101", "101", "111" },
            { "100", "100", "100", "100", "111" }, { "101", "101", "010", "010", "010" },
            { "101", "101", "101", "111", "101" }, { "110", "101", "101", "101", "110" }
        };
        const int word[9] = { 0, 1, 2, 2, 3, 4, 1, 1, 5 };
        for ( int l = 0; l < 9; ++l )
            for ( int row = 0; row < 5; ++row )
                for ( int col = 0; col < 3; ++col )
                    if ( glyphs[word[l]][row][col] == '1' )
                        m.box( Vector3{ 6.0f, 22.0f + ( 4 - row ) * 3.0f, -40.0f + l * 10.0f + col * 3.0f },
                               Vector3{ 0.3f, 1.5f, 1.5f }, rgb( 246, 246, 244 ) );
    }
    {   // 19 Kuwait Towers.
        MeshBuilder &m = add( PropKindE::LANDMARK, 0.0f, FacingE::ROAD );
        const Color  w = rgb( 230, 232, 236 ), blue = rgb( 40, 100, 150 );
        m.cylinder( Vector3{ 0, 0, 0 }, 2.0f, 1.0f, 187.0f, 10, w );
        m.blob( Vector3{ 0, 82.0f, 0 }, Vector3{ 16.0f, 16.0f, 16.0f }, blue, 2131, 0.0f, Shiny );
        m.blob( Vector3{ 0, 122.0f, 0 }, Vector3{ 10.0f, 10.0f, 10.0f }, blue, 2132, 0.0f, Shiny );
        m.cylinder( Vector3{ 0, 0, 30.0f }, 1.6f, 0.8f, 147.0f, 10, w );
        m.blob( Vector3{ 0, 70.0f, 30.0f }, Vector3{ 14.0f, 14.0f, 14.0f }, blue, 2133, 0.0f, Shiny );
        m.cylinder( Vector3{ 0, 0, -22.0f }, 1.2f, 0.4f, 113.0f, 10, w );
    }
    {   // 20 A victory column with a golden figure (the Angel of Independence, the Siegessaeule).
        MeshBuilder &m = add( PropKindE::LANDMARK, 0.0f, FacingE::ROAD );
        m.box( Vector3{ 0, 4.0f, 0 }, Vector3{ 8.0f, 4.0f, 8.0f }, marble );
        m.cylinder( Vector3{ 0, 8.0f, 0 }, 2.6f, 2.2f, 36.0f, 12, marble );
        m.cylinder( Vector3{ 0, 44.0f, 0 }, 3.2f, 3.2f, 1.2f, 12, marble );
        m.taperedBox( Vector3{ 0, 45.0f, 0 }, Vector2{ 0.7f, 0.9f }, Vector3{ 0, 50.0f, 0 }, Vector2{ 0.4f, 0.5f },
                      gold, Shiny );
        for ( float s : { -1.0f, 1.0f } )
            m.tri( Vector3{ 0, 48.0f, 0 }, Vector3{ -0.5f, 52.0f, s * 3.0f }, Vector3{ -0.3f, 46.0f, s * 1.5f }, gold,
                   Shiny );
        m.blob( Vector3{ 0, 50.8f, 0 }, Vector3{ 0.4f, 0.5f, 0.4f }, gold, 2141, 0.0f, Shiny );
    }
    {   // 21 The Colossi of Memnon: two seated kings.
        MeshBuilder &m = add( PropKindE::LANDMARK, 0.0f, FacingE::ROAD );
        for ( float z : { -10.0f, 10.0f } )
        {
            m.box( Vector3{ 0, 2.0f, z }, Vector3{ 4.0f, 2.0f, 3.5f }, sandstone );
            m.box( Vector3{ -0.5f, 7.5f, z }, Vector3{ 3.0f, 3.5f, 3.0f }, scaleColor( sandstone, 0.9f ) );
            m.box( Vector3{ 2.0f, 6.0f, z }, Vector3{ 2.0f, 1.0f, 2.4f }, scaleColor( sandstone, 0.85f ) );
            m.taperedBox( Vector3{ -1.0f, 11.0f, z }, Vector2{ 2.0f, 2.6f }, Vector3{ -1.0f, 17.0f, z },
                          Vector2{ 1.5f, 1.8f }, sandstone );
            m.blob( Vector3{ -0.8f, 18.5f, z }, Vector3{ 1.4f, 1.8f, 1.6f }, scaleColor( sandstone, 0.9f ), 2151,
                    0.3f );
        }
    }
    {   // 22 The Sphinx.
        MeshBuilder &m = add( PropKindE::LANDMARK, 0.0f, FacingE::ROAD );
        const Color  lime = rgb( 210, 180, 130 );
        m.blob( Vector3{ -10.0f, 6.0f, 0 }, Vector3{ 28.0f, 7.0f, 8.0f }, lime, 2161, 0.25f );
        for ( float z : { -4.0f, 4.0f } ) m.box( Vector3{ 18.0f, 1.5f, z }, Vector3{ 9.0f, 1.5f, 2.0f }, lime );
        m.box( Vector3{ 12.0f, 14.0f, 0 }, Vector3{ 4.0f, 7.0f, 5.0f }, lime );
        m.taperedBox( Vector3{ 11.0f, 14.0f, 0 }, Vector2{ 3.0f, 7.0f }, Vector3{ 11.0f, 22.0f, 0 },
                      Vector2{ 3.0f, 4.0f }, scaleColor( lime, 0.9f ) );
        m.box( Vector3{ 14.5f, 18.0f, 0 }, Vector3{ 1.5f, 3.5f, 3.0f }, scaleColor( lime, 1.05f ) );
    }
    {   // 23 Borobudur: square terraces, round terraces of bell stupas, the great stupa.
        MeshBuilder &m = add( PropKindE::LANDMARK, 0.0f, FacingE::ROAD );
        const Color  stone = rgb( 120, 116, 104 );
        for ( int i = 0; i < 6; ++i )
            m.box( Vector3{ 0, 2.0f + 4.0f * i, 0 }, Vector3{ 60.0f - 7.0f * i, 2.0f, 60.0f - 7.0f * i },
                   scaleColor( stone, 0.9f + 0.02f * i ) );
        for ( int ring = 0; ring < 3; ++ring )
        {
            const float r = 14.0f - 4.0f * ring, y = 24.0f + 2.5f * ring;
            m.cylinder( Vector3{ 0, y, 0 }, r + 2.5f, r + 2.5f, 2.5f, 24, stone );
            const int n = 16 - 4 * ring;
            for ( int i = 0; i < n; ++i )
            {
                const float a = Tau * i / n;
                m.blob( Vector3{ std::cos( a ) * r, y + 3.5f, std::sin( a ) * r }, Vector3{ 1.5f, 1.8f, 1.5f }, stone,
                        2171 + i, 0.0f );
                m.cylinder( Vector3{ std::cos( a ) * r, y + 5.0f, std::sin( a ) * r }, 0.4f, 0.05f, 1.2f, 6, stone );
            }
        }
        m.blob( Vector3{ 0, 36.0f, 0 }, Vector3{ 5.0f, 6.0f, 5.0f }, stone, 2191, 0.0f );
        m.cylinder( Vector3{ 0, 41.0f, 0 }, 1.2f, 0.1f, 6.0f, 8, stone );
    }
    {   // 24 La Mano: fingers rising from the sand.
        MeshBuilder &m = add( PropKindE::LANDMARK, 0.0f, FacingE::ROAD );
        const Color  c = rgb( 190, 186, 180 );
        const float  fingers[5][3] = {
            { 0, -4.5f, 6.0f }, { 0.3f, -2.0f, 7.2f }, { 0.2f, 0.4f, 7.6f }, { 0, 2.8f, 7.0f }, { -1.0f, 5.2f, 3.6f }
        };
        for ( const auto &f : fingers )
        {
            m.tube( Vector3{ f[0], -0.5f, f[1] }, Vector3{ f[0] + 0.3f, f[2], f[1] * 1.05f }, 0.9f, 8, c );
            m.blob( Vector3{ f[0] + 0.3f, f[2], f[1] * 1.05f }, Vector3{ 0.9f, 0.6f, 0.9f }, c, 2201, 0.0f );
        }
    }
    {   // 25 Harbin's ice castle, lit from inside.
        MeshBuilder &m = add( PropKindE::LANDMARK, 0.0f, FacingE::ROAD );
        const Color  lights[4] = { rgb( 120, 200, 255 ), rgb( 255, 120, 220 ), rgb( 140, 255, 180 ),
                                   rgb( 255, 220, 120 ) };
        for ( int i = 0; i < 9; ++i )
        {
            const float z = -40.0f + 10.0f * i, h = 14.0f + 10.0f * std::sin( i * 0.9f ) + ( i == 4 ? 26.0f : 0.0f );
            m.box( Vector3{ 0, h * 0.5f, z }, Vector3{ 4.0f, h * 0.5f, 4.0f }, lights[i % 4], Mat{ 0.55f, 0.6f } );
            m.taperedBox( Vector3{ 0, h, z }, Vector2{ 4.4f, 4.4f }, Vector3{ 0, h + 7.0f, z }, Vector2{ 0.1f, 0.1f },
                          lights[( i + 1 ) % 4], Mat{ 0.6f, 0.6f } );
        }
        m.box( Vector3{ 0, 4.0f, 0 }, Vector3{ 3.0f, 4.0f, 44.0f }, rgb( 200, 230, 255 ), Mat{ 0.4f, 0.7f } );
    }
    {   // 26 Darvaza: the burning crater.
        MeshBuilder &m = add( PropKindE::LANDMARK, 0.0f, FacingE::ROAD );
        const int    n = 20;
        for ( int i = 0; i < n; ++i )
        {
            const float a = Tau * i / n;
            m.blob( Vector3{ std::cos( a ) * 34.0f, 0.5f, std::sin( a ) * 34.0f }, Vector3{ 8.0f, 3.0f, 8.0f },
                    rgb( 150, 120, 90 ), 2211 + i, 0.4f );
            m.tri( Vector3{ std::cos( a ) * 26.0f, -6.0f, std::sin( a ) * 26.0f },
                   Vector3{ std::cos( a + 0.15f ) * 26.0f, -6.0f, std::sin( a + 0.15f ) * 26.0f },
                   Vector3{ std::cos( a + 0.07f ) * 25.0f, -1.0f + 2.0f * ( i % 3 ), std::sin( a + 0.07f ) * 25.0f },
                   rgb( 255, 150, 40 ), Glow );
        }
        m.cylinder( Vector3{ 0, -8.0f, 0 }, 30.0f, 30.0f, 0.5f, 20, rgb( 255, 110, 30 ), Glow );
        m.cylinder( Vector3{ 0, -7.4f, 0 }, 31.0f, 34.0f, 7.0f, 20, rgb( 90, 60, 40 ), Mat{ 0.3f, 0.0f } );
    }
    {   // 27 A triumphal arch (the Arc de Triomphe, Palmyra).
        MeshBuilder &m = keyed( PropKindE::LANDMARK, 0.0f, FacingE::ROAD, rgb( 222, 210, 184 ) );
        for ( float z : { -15.0f, 15.0f } )
            m.box( Vector3{ 0, 15.0f, z }, Vector3{ 11.0f, 15.0f, 7.5f }, keyA( 1.0f ) );
        m.box( Vector3{ 0, 38.0f, 0 }, Vector3{ 11.0f, 8.0f, 22.5f }, keyA( 0.97f ) );
        for ( int k = 0; k < 6; ++k )
        {
            const float a0 = 3.14159f * k / 6.0f, a1 = 3.14159f * ( k + 1 ) / 6.0f;
            for ( float x : { -11.0f, 11.0f } )
                m.quad( Vector3{ x, 22.0f + std::sin( a0 ) * 8.0f, -std::cos( a0 ) * 7.5f },
                        Vector3{ x, 22.0f + std::sin( a1 ) * 8.0f, -std::cos( a1 ) * 7.5f },
                        Vector3{ x, 30.0f, -std::cos( a1 ) * 7.5f }, Vector3{ x, 30.0f, -std::cos( a0 ) * 7.5f },
                        keyA( 0.92f ) );
        }
        m.box( Vector3{ 0, 46.5f, 0 }, Vector3{ 11.5f, 0.6f, 23.0f }, keyA( 0.9f ) );
    }
    {   // 28 Great Zimbabwe: the curved wall and the conical tower.
        MeshBuilder &m = add( PropKindE::LANDMARK, 0.0f, FacingE::ROAD );
        const Color  granite = rgb( 150, 136, 116 );
        for ( int i = 0; i < 30; ++i )
        {
            if ( i == 7 || i == 8 ) continue;
            const float a = Tau * i / 30.0f;
            m.box( Vector3{ std::cos( a ) * 40.0f, 5.0f, std::sin( a ) * 30.0f },
                   Vector3{ 4.5f, 5.0f + ( i % 5 == 0 ? 1.0f : 0.0f ), 4.5f },
                   scaleColor( granite, 0.9f + 0.02f * ( i % 5 ) ) );
        }
        m.cylinder( Vector3{ 15.0f, 0, 5.0f }, 3.0f, 1.6f, 10.0f, 12, granite );
    }
    {   // 29 An island church in a lake (Bled).
        MeshBuilder &m = add( PropKindE::LANDMARK, 0.0f, FacingE::ROAD );
        m.blob( Vector3{ 0, 0, 0 }, Vector3{ 36.0f, 8.0f, 28.0f }, rgb( 120, 116, 104 ), 2231, 0.3f );
        for ( int i = 0; i < 8; ++i )
            m.blob( Vector3{ -20.0f + 6.0f * i, 10.0f, -14.0f + 3.0f * ( i % 3 ) }, Vector3{ 4.0f, 5.0f, 4.0f },
                    rgb( 60, 110, 56 ), 2232 + i, 0.4f );
        m.box( Vector3{ 4.0f, 12.0f, 4.0f }, Vector3{ 5.0f, 5.0f, 9.0f }, white );
        gable( m, Vector3{ 4.0f, 17.0f, 4.0f }, 5.0f, 9.0f, 4.0f, 0.3f, rgb( 170, 70, 52 ), white );
        m.box( Vector3{ 4.0f, 18.0f, -7.0f }, Vector3{ 2.5f, 11.0f, 2.5f }, white );
        m.cylinder( Vector3{ 4.0f, 29.0f, -7.0f }, 2.6f, 0.1f, 9.0f, 8, rgb( 170, 70, 52 ) );
    }
    {   // 30 A torii standing in the sea (Itsukushima).
        MeshBuilder &m = add( PropKindE::LANDMARK, 0.0f, FacingE::ROAD );
        const Color  red = rgb( 214, 60, 40 );
        for ( float z : { -8.0f, 8.0f } )
        {
            m.cylinder( Vector3{ 0, -4.0f, z }, 0.9f, 0.8f, 20.0f, 10, red );
            for ( float x : { -3.0f, 3.0f } ) m.tube( Vector3{ x, -4.0f, z }, Vector3{ 0, 8.0f, z }, 0.4f, 6, red );
        }
        m.box( Vector3{ 0, 13.5f, 0 }, Vector3{ 1.0f, 0.6f, 10.5f }, red );
        m.box( Vector3{ 0, 16.3f, 0 }, Vector3{ 1.4f, 0.6f, 12.5f }, rgb( 40, 36, 34 ) );
        m.box( Vector3{ 0, 15.5f, 0 }, Vector3{ 1.0f, 0.4f, 11.5f }, red );
    }

    // ---- Waterfalls, basalt, stones, ships, marsh houses, pipelines, signs, tortoises, trulli ---------------------------
    for ( int v = 0; v < 2; ++v )
    {   // Waterfall: wide and low (Niagara, Iguazu) or a tall thread (Kaieteur, Trollstigen).
        MeshBuilder &m = keyed( PropKindE::WATERFALL, 0.0f, FacingE::ROAD, rgb( 96, 92, 88 ), rgb( 236, 244, 248 ) );
        if ( v == 0 )
        {
            // The wide one: a horseshoe of cliff open to the road, the river lying on it up to the brink, the water coming
            // down in strips of changing white, spray along its foot; a rock island parts it.
            constexpr int   Strips = 34;
            constexpr float High = 30.0f, Half = 92.0f, Bay = 34.0f;
            const Color     river = rgb( 70, 140, 140 ), brink = rgb( 150, 205, 200 ), turf = rgb( 78, 112, 58 );
            auto            edge = [&]( float t, float out )
            {
                const float bay = 1.0f - t * t;
                return Vector3{ out - Bay * bay * std::sqrt( std::max( 0.0f, bay ) ), 0.0f, Half * t };
            };
            for ( int i = 0; i < Strips; ++i )
            {
                const float   t0 = -1.0f + 2.0f * i / Strips, t1 = t0 + 2.0f / Strips, t = 0.5f * ( t0 + t1 );
                const bool    water = std::abs( t ) < 0.86f && !( t > 0.34f && t < 0.47f );
                const float   tone = hashFloat( 2241, static_cast<uint64_t>( i ) ), lip = water ? High - 0.8f : High + 1.5f * tone,
                              foot = water ? 3.0f + 2.0f * tone : 1.0f;
                const Vector3 a = edge( t0, 0.0f ), c = edge( t1, 0.0f ), a1 = edge( t0, foot ), c1 = edge( t1, foot );
                if ( water )
                {
                    // Green where it bends over the edge, white below.
                    const Vector3 at[4] = { { a.x, lip, a.z }, { c.x, lip, c.z }, { c.x + 1.6f, lip - 5.0f, c.z }, { a.x + 1.6f, lip - 5.0f, a.z } };
                    const Color   top[4] = { brink, brink, keyB( 0.9f ), keyB( 0.9f ) };
                    const Mat     wet[4] = { { 0.25f, 0.4f }, { 0.25f, 0.4f }, { 0.25f, 0.4f }, { 0.25f, 0.4f } };
                    m.quadV( at, top, wet );
                    m.quad( at[3], at[2], Vector3{ c1.x, 0.0f, c1.z }, Vector3{ a1.x, 0.0f, a1.z }, keyB( 0.84f + 0.16f * tone ),
                            Mat{ 0.25f, 0.4f } );
                }
                else
                    m.quad( Vector3{ a.x, lip, a.z }, Vector3{ c.x, lip, c.z }, Vector3{ c1.x, 0.0f, c1.z }, Vector3{ a1.x, 0.0f, a1.z },
                            keyA( 0.8f + 0.25f * tone ) );
                // The river or the turf behind the brink.
                m.quad( Vector3{ -Bay - 26.0f, lip, a.z }, Vector3{ -Bay - 26.0f, lip, c.z }, Vector3{ c.x, lip, c.z },
                        Vector3{ a.x, lip, a.z }, water ? river : turf, water ? Mat{ 0.5f, 0.6f } : Mat{} );
            }
            for ( float side : { -1.0f, 1.0f } )
            {
                // The ends of the cliff and the wooded land beside it.
                m.taperedBox( Vector3{ -Bay * 0.5f - 13.0f, 0.0f, side * ( Half + 9.0f ) }, Vector2{ Bay * 0.5f + 13.5f, 10.0f },
                              Vector3{ -Bay * 0.5f - 13.0f, High, side * ( Half + 7.0f ) }, Vector2{ Bay * 0.5f + 12.0f, 7.5f },
                              keyA( 0.92f ) );
                for ( int i = 0; i < 5; ++i )
                    m.ball( Vector3{ -6.0f - 9.0f * i, High + 1.5f, side * ( Half + 5.0f + 2.0f * ( i % 2 ) ) },
                            Vector3{ 6.5f, 5.0f + ( i % 2 ), 6.5f }, rgb( 62 + 6 * ( i % 3 ), 100, 52 ), 1 );
            }
            for ( int i = 0; i < 4; ++i )
                m.ball( Vector3{ edge( 0.405f, 0.0f ).x - 5.0f * i, High + 2.0f, Half * 0.405f }, Vector3{ 5.0f, 4.5f, 5.0f },
                        rgb( 66, 104, 54 ), 1 );
            for ( int i = 0; i < 9; ++i )
            {
                // Spray, highest in the bend.
                const float t = -0.8f + 0.2f * i, tall = 3.5f + 6.0f * ( 1.0f - std::abs( t ) );
                m.ball( Vector3{ edge( t, 7.0f ).x, 0.5f, Half * t }, Vector3{ 6.5f, tall, 11.0f }, keyB( 0.97f ), 1, Mat{ 0.15f, 0.0f } );
            }
            continue;
        }
        // The tall one: a scarp in the hillside, its wall of uneven buttresses lower to both sides, the water falling over
        // two ledges into a pool among fallen rocks.
        constexpr float High = 72.0f;
        constexpr int   Side = 7;
        const Color     turf = rgb( 74, 112, 58 );
        const auto      wave = []( int i, float f ) { return std::sin( f * static_cast<float>( i + 9 ) ); };
        m.blob( Vector3{ -46.0f, -8.0f, 0 }, Vector3{ 44.0f, High * 1.06f, 90.0f }, scaleColor( turf, 0.9f ), 2241, 0.14f );
        for ( float end : { -1.0f, 1.0f } )   // Its shoulders run out into the slope beside it.
            m.blob( Vector3{ -30.0f, -6.0f, end * 76.0f }, Vector3{ 36.0f, High * 0.44f, 34.0f }, scaleColor( turf, 0.96f ), 2243, 0.16f );
        for ( int i = -Side; i <= Side; ++i )
        {
            const float t = static_cast<float>( i ) / static_cast<float>( Side ), bay = std::abs( t );
            const float z = 11.0f * static_cast<float>( i ) + 1.6f * wave( i, 2.3f );
            const float x = -16.0f + 9.0f * bay + 2.4f * wave( i, 3.7f );
            const float top = High * ( 1.0f - 0.5f * std::pow( bay, 2.4f ) + ( i ? 0.05f * wave( i, 4.9f ) : -0.02f ) );
            const float r = 9.6f + 1.4f * wave( i, 1.7f ), turn = 0.7f * static_cast<float>( i );
            const Color rock = keyA( 0.92f + 0.12f * wave( i, 5.3f ) );
            m.cylinder( Vector3{ x, -3.0f, z }, r * 1.3f, r * 1.12f, top * 0.42f + 3.0f, 7, rock, {}, turn );
            m.cylinder( Vector3{ x - 0.6f, top * 0.42f, z }, r * 1.14f, r * 1.14f, 1.3f, 7, keyA( 0.62f ), {}, turn );
            m.cylinder( Vector3{ x - 0.8f, top * 0.42f + 1.3f, z }, r * 1.05f, r * 0.9f, top * 0.33f, 7, scaleColor( rock, 1.05f ), {},
                        turn + 0.3f );
            m.cylinder( Vector3{ x - 1.2f, top * 0.75f + 1.3f, z }, r * 0.95f, r * 0.72f, top * 0.25f - 1.3f, 7, rock, {}, turn + 0.6f );
            m.blob( Vector3{ x - 2.5f, top, z }, Vector3{ r * 1.05f, 2.6f, r * 1.0f }, scaleColor( turf, 0.9f + 0.12f * wave( i, 2.9f ) ),
                    2251 + i, 0.4f );
            if ( i % 2 )   // Bushes and fallen rock at the foot.
                m.blob( Vector3{ x + 9.5f, 0.0f, z }, Vector3{ 5.0f, 4.6f + 1.5f * wave( i, 3.1f ), 5.6f }, i % 4 ? keyA( 0.8f ) : turf, 2271 + i,
                        0.45f );
        }
        // Three threads of unequal width over each ledge, green at the brink, white below.
        const Color brink = rgb( 176, 214, 212 );
        const Mat   wet{ 0.25f, 0.4f };
        const auto  fall = [&]( float x0, float y0, float x1, float y1, float widen )
        {
            static const float From[3] = { -4.6f, -1.2f, 2.4f }, To[3] = { -1.6f, 2.1f, 4.4f };
            for ( int k = 0; k < 3; ++k )
            {
                const float   low = y1 + ( k == 1 ? 0.0f : 1.5f + k ), bend = y0 - 3.0f;
                const Vector3 a{ x0, y0, From[k] * 0.8f }, c{ x0, y0, To[k] * 0.8f }, a1{ x0 + 1.6f, bend, From[k] * 0.9f }, c1{ x0 + 1.6f, bend, To[k] * 0.9f };
                m.quad( a, c, c1, a1, brink, wet );
                m.quad( a1, c1, Vector3{ x1, low, To[k] * widen }, Vector3{ x1, low, From[k] * widen }, keyB( k == 1 ? 1.0f : 0.9f ), wet );
            }
        };
        fall( -5.4f, High * 0.97f, -2.6f, High * 0.55f, 1.05f );
        m.cylinder( Vector3{ -6.0f, High * 0.5f, 0 }, 8.4f, 7.2f, High * 0.05f, 7, keyA( 0.78f ), {}, 0.4f );
        fall( 1.4f, High * 0.555f, 4.6f, 1.0f, 1.35f );
        m.cylinder( Vector3{ 9.0f, -0.6f, 0 }, 13.0f, 13.0f, 0.9f, 12, rgb( 96, 150, 150 ), Mat{ 0.5f, 0.6f } );
        m.blob( Vector3{ -1.5f, High * 0.56f, 0 }, Vector3{ 3.2f, 3.4f, 5.5f }, keyB( 0.97f ), 2244, 0.35f, Mat{ 0.15f, 0.0f } );
        m.blob( Vector3{ 5.5f, 1.0f, 0 }, Vector3{ 5.2f, 6.5f, 8.0f }, keyB( 0.95f ), 2245, 0.4f, Mat{ 0.15f, 0.0f } );
        for ( int i = 0; i < 5; ++i )
            m.blob( Vector3{ 9.0f + 11.5f * std::cos( 1.1f * i - 2.2f ), 0.2f, 12.5f * std::sin( 1.1f * i - 2.2f ) },
                    Vector3{ 2.6f, 1.6f + 0.5f * wave( i, 2.0f ), 2.3f }, keyA( 0.86f ), 2281 + i, 0.45f );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Basalt columns: a causeway of steps, or a cliff of organ pipes.
        MeshBuilder &m = add( PropKindE::BASALT_COLUMNS, 3.0f );
        Rng          r( 2251 + v );
        for ( int i = 0; i < 40; ++i )
        {
            const float x = r.range( -6.0f, 6.0f ), z = r.range( -6.0f, 6.0f );
            const float h = v ? r.range( 6.0f, 14.0f ) : r.range( 0.3f, 2.6f ) + std::max( 0.0f, -x * 0.25f );
            m.cylinder( Vector3{ x, -0.5f, z }, 0.55f, 0.55f, h + 0.5f, 6, rgb( 52 + i % 3 * 6, 52, 56 ), {},
                        0.5f * i );
        }
    }
    {   // A stone circle of trilithons.
        MeshBuilder &m = add( PropKindE::STONE_CIRCLE, 0.0f );
        const Color  stone = rgb( 150, 148, 138 );
        for ( int i = 0; i < 15; ++i )
        {
            if ( i == 4 || i == 11 ) continue;
            const float   a0 = Tau * i / 15.0f, a1 = a0 + Tau * 0.6f / 15.0f;
            const Vector3 p0 = { std::cos( a0 ) * 15.0f, 0, std::sin( a0 ) * 15.0f },
                          p1 = { std::cos( a1 ) * 15.0f, 0, std::sin( a1 ) * 15.0f };
            m.box( Vector3{ p0.x, 2.2f, p0.z }, Vector3{ 1.0f, 2.2f, 1.0f }, stone );
            m.box( Vector3{ p1.x, 2.2f, p1.z }, Vector3{ 1.0f, 2.2f, 1.0f }, stone );
            if ( i % 3 != 2 )
                m.box( Vector3{ ( p0.x + p1.x ) * 0.5f, 4.8f, ( p0.z + p1.z ) * 0.5f }, Vector3{ 1.6f, 0.4f, 1.6f },
                       scaleColor( stone, 0.95f ) );
        }
        for ( int i = 0; i < 5; ++i )
        {
            const float a = Tau * i / 5.0f;
            m.box( Vector3{ std::cos( a ) * 6.0f, 3.2f, std::sin( a ) * 6.0f }, Vector3{ 1.2f, 3.2f, 1.0f }, stone );
        }
    }
    for ( int v = 0; v < 2; ++v )
    {   // Cargo ship with containers.
        MeshBuilder &m = keyed( PropKindE::SHIP, 0.0f, FacingE::FREE, rgb( 40, 60, 110 ) );
        const float  l = 60.0f + 30.0f * v;
        m.taperedBox( Vector3{ 0, -4.0f, 0 }, Vector2{ 6.0f, l * 0.95f }, Vector3{ 0, 5.0f, 0 }, Vector2{ 8.0f, l },
                      keyA( 1.0f ) );
        m.box( Vector3{ 0, 4.0f, 0 }, Vector3{ 8.05f, 1.0f, l }, rgb( 170, 50, 40 ) );
        const Color boxes[] = { rgb( 200, 60, 50 ), rgb( 40, 120, 180 ),  rgb( 230, 170, 40 ),
                                rgb( 60, 150, 90 ), rgb( 210, 210, 210 ), rgb( 120, 70, 140 ) };
        Rng         r( 2261 + v );
        for ( int i = 0; i < static_cast<int>( l / 7.0f ); ++i )
            for ( int s = 0; s < 3 + v; ++s )
                m.box( Vector3{ 0, 6.5f + 2.6f * s, -l + 14.0f + 6.5f * i }, Vector3{ 7.0f, 1.3f, 3.0f },
                       boxes[r.rangeInt( 0, 5 )] );
        m.box( Vector3{ 0, 12.0f, -l + 7.0f }, Vector3{ 7.5f, 7.0f, 4.0f }, rgb( 240, 240, 236 ) );
        panes( m, Vector3{ 7.5f, 6.0f, -l + 3.0f }, Vector3{ 0, 0, 1 }, Vector3{ 1, 0, 0 }, 8.0f, 13.0f, 2265 + v, 0.5f,
               3.0f, 1.0f );
    }
    {   // Mudhif: an arched reed hall.
        MeshBuilder &m = add( PropKindE::REED_HOUSE, 4.0f, FacingE::ROAD );
        const Color  reed = rgb( 196, 170, 110 );
        for ( int i = 0; i < 9; ++i )
        {
            const float z = -10.0f + 2.5f * i;
            for ( int k = 0; k < 6; ++k )
            {
                const float a0 = 3.14159f * k / 6.0f, a1 = 3.14159f * ( k + 1 ) / 6.0f;
                m.tube( Vector3{ -std::cos( a0 ) * 4.0f, std::sin( a0 ) * 6.0f, z },
                        Vector3{ -std::cos( a1 ) * 4.0f, std::sin( a1 ) * 6.0f, z }, 0.35f, 5,
                        scaleColor( reed, 0.9f ) );
            }
            if ( i < 8 )
                for ( int k = 0; k < 6; ++k )
                {
                    const float a0 = 3.14159f * k / 6.0f, a1 = 3.14159f * ( k + 1 ) / 6.0f;
                    m.quad( Vector3{ -std::cos( a0 ) * 3.9f, std::sin( a0 ) * 5.9f, z },
                            Vector3{ -std::cos( a0 ) * 3.9f, std::sin( a0 ) * 5.9f, z + 2.5f },
                            Vector3{ -std::cos( a1 ) * 3.9f, std::sin( a1 ) * 5.9f, z + 2.5f },
                            Vector3{ -std::cos( a1 ) * 3.9f, std::sin( a1 ) * 5.9f, z }, reed );
                }
        }
    }
    {   // Raised pipeline on its supports.
        MeshBuilder &m = add( PropKindE::PIPELINE, 0.0f, FacingE::ALONG );
        m.tube( Vector3{ 0, 2.6f, -2.6f }, Vector3{ 0, 2.6f, 2.6f }, 0.6f, 10, rgb( 200, 204, 208 ), Shiny, true );
        for ( float x : { -1.0f, 1.0f } )
            m.box( Vector3{ x, 1.0f, 0 }, Vector3{ 0.12f, 1.0f, 0.12f }, rgb( 110, 110, 110 ) );
        m.box( Vector3{ 0, 1.9f, 0 }, Vector3{ 1.2f, 0.1f, 0.15f }, rgb( 110, 110, 110 ) );
    }
    for ( int sv = 0; sv < 20; ++sv )
    {   // Animal warning sign: kangaroo, camel, moose, cow, deer; on a yellow diamond, a white or a yellow triangle bordered
        // red, a yellow triangle bordered black.
        const int    v = sv % 5, shape = sv / 5;
        MeshBuilder &m = add( PropKindE::WARNING_SIGN, 0.3f, FacingE::ALONG );
        m.box( Vector3{ 0, 1.2f, 0 }, Vector3{ 0.05f, 1.2f, 0.05f }, rgb( 150, 150, 156 ) );
        const Vector3 c = { 0, 3.1f, -0.06f };
        const Color   y = rgb( 250, 200, 30 ), k = rgb( 20, 20, 20 );
        if ( shape == 0 )
        {
            m.quad( Vector3{ -0.9f, c.y, c.z }, Vector3{ 0, c.y - 0.9f, c.z }, Vector3{ 0.9f, c.y, c.z },
                    Vector3{ 0, c.y + 0.9f, c.z }, k, Mat{ 0.2f, 0.0f } );
            m.quad( Vector3{ -0.8f, c.y, c.z - 0.01f }, Vector3{ 0, c.y - 0.8f, c.z - 0.01f },
                    Vector3{ 0.8f, c.y, c.z - 0.01f }, Vector3{ 0, c.y + 0.8f, c.z - 0.01f }, y, Mat{ 0.25f, 0.0f } );
        }
        else
        {
            m.tri( Vector3{ 1.0f, c.y - 0.7f, c.z }, Vector3{ -1.0f, c.y - 0.7f, c.z }, Vector3{ 0, c.y + 1.0f, c.z },
                   shape == 3 ? k : rgb( 210, 30, 30 ), Mat{ 0.2f, 0.0f } );
            m.tri( Vector3{ 0.74f, c.y - 0.55f, c.z - 0.01f }, Vector3{ -0.74f, c.y - 0.55f, c.z - 0.01f },
                   Vector3{ 0, c.y + 0.72f, c.z - 0.01f }, shape >= 2 ? y : rgb( 248, 248, 246 ), Mat{ 0.25f, 0.0f } );
        }
        const float zz = c.z - 0.02f, sc = shape == 0 ? 1.0f : 0.62f, dy = shape == 0 ? 0.0f : -0.12f;
        auto        px = [&]( float x0, float y0, float x1, float y1 )
        {
            m.quad( Vector3{ x0 * sc, c.y + y0 * sc + dy, zz }, Vector3{ x1 * sc, c.y + y0 * sc + dy, zz },
                    Vector3{ x1 * sc, c.y + y1 * sc + dy, zz }, Vector3{ x0 * sc, c.y + y1 * sc + dy, zz }, k );
        };
        switch ( v )
        {
        case 0:
            px( -0.25f, -0.2f, 0.15f, 0.2f ), px( 0.05f, 0.2f, 0.25f, 0.4f ), px( -0.45f, -0.35f, -0.15f, -0.25f ),
                px( 0.1f, -0.45f, 0.3f, -0.2f );
            break;
        case 1:
            px( -0.35f, -0.05f, 0.25f, 0.15f ), px( -0.15f, 0.15f, 0.05f, 0.3f ), px( 0.25f, 0.05f, 0.35f, 0.4f ),
                px( -0.3f, -0.4f, -0.22f, -0.05f ), px( 0.12f, -0.4f, 0.2f, -0.05f );
            break;
        case 2:
            px( -0.3f, -0.1f, 0.2f, 0.15f ), px( 0.2f, 0.05f, 0.4f, 0.2f ), px( 0.15f, 0.2f, 0.45f, 0.3f ),
                px( -0.25f, -0.45f, -0.17f, -0.1f ), px( 0.1f, -0.45f, 0.18f, -0.1f );
            break;
        case 3:
            px( -0.35f, -0.1f, 0.25f, 0.15f ), px( 0.25f, 0.0f, 0.4f, 0.15f ), px( -0.3f, -0.35f, -0.22f, -0.1f ),
                px( 0.15f, -0.35f, 0.23f, -0.1f );
            break;
        default:
            px( -0.3f, -0.05f, 0.15f, 0.15f ), px( 0.15f, 0.1f, 0.3f, 0.3f ), px( 0.2f, 0.3f, 0.4f, 0.4f ),
                px( -0.25f, -0.4f, -0.17f, -0.05f ), px( 0.05f, -0.4f, 0.13f, -0.05f );
            break;
        }
    }
    {   // Giant tortoise.
        MeshBuilder &m = add( PropKindE::TORTOISE, 0.0f );
        const Color  shell = rgb( 70, 64, 56 ), skin = rgb( 110, 104, 92 );
        m.blob( Vector3{ 0, 0.55f, 0 }, Vector3{ 0.75f, 0.5f, 0.9f }, shell, 2271, 0.15f );
        for ( float x : { -1.0f, 1.0f } )
            for ( float z : { -1.0f, 1.0f } )
                m.tube( Vector3{ x * 0.55f, 0.35f, z * 0.55f }, Vector3{ x * 0.65f, 0.0f, z * 0.6f }, 0.14f, 5, skin );
        m.tube( Vector3{ 0, 0.45f, 0.8f }, Vector3{ 0, 0.7f, 1.3f }, 0.12f, 5, skin );
        m.blob( Vector3{ 0, 0.72f, 1.4f }, Vector3{ 0.13f, 0.12f, 0.18f }, skin, 2272, 0.1f );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Trullo: whitewashed walls under stone cones with white tips.
        MeshBuilder &m = add( PropKindE::TRULLO, 3.0f, FacingE::ROAD );
        const Color  w = rgb( 242, 240, 234 ), stone = rgb( 120, 116, 110 );
        for ( int i = 0; i < 2 + v; ++i )
        {
            const float z = -3.5f + 3.5f * i, r = 2.0f + 0.3f * ( ( i + v ) % 2 );
            m.cylinder( Vector3{ 0, 0, z }, r, r, 2.4f, 10, w );
            m.cylinder( Vector3{ 0, 2.4f, z }, r + 0.1f, 0.3f, 3.0f + 0.4f * i, 10, stone );
            m.blob( Vector3{ 0, 5.6f + 0.4f * i, z }, Vector3{ 0.25f, 0.35f, 0.25f }, w, 2281 + i, 0.0f );
        }
        m.box( Vector3{ 2.25f, 0.9f, -3.5f }, Vector3{ 0.05f, 0.9f, 0.45f }, rgb( 60, 90, 120 ) );
    }
    m_keys[static_cast<size_t>( PropKindE::LANDMARK )] = { rgb( 226, 214, 186 ), rgb( 120, 136, 150 ),
                                                           rgb( 34, 40, 54 ) };

    // ---- The landmarks of data/landmarks, numbered after the compiled ones ------------------------------------------
    if ( static_cast<int>( m_props[static_cast<size_t>( PropKindE::LANDMARK )].size() ) != compiledLandmarks() )
        TraceLog( LOG_WARNING, "SUNSTREAK: %d compiled landmarks, the loader expects %d",
                  static_cast<int>( m_props[static_cast<size_t>( PropKindE::LANDMARK )].size() ), compiledLandmarks() );
    buildDataLandmarks();

    // The wind in the new plants.
    const std::pair<PropKindE, float> sway[] = {
        { PropKindE::OLIVE, 0.3f },     { PropKindE::POPLAR, 0.7f },       { PropKindE::UMBRELLA_PINE, 0.35f },
        { PropKindE::SPRUCE, 0.45f },   { PropKindE::EUCALYPTUS, 0.6f },   { PropKindE::BANANA, 0.8f },
        { PropKindE::CEDAR, 0.3f },     { PropKindE::REDWOOD, 0.2f },      { PropKindE::WAX_PALM, 1.0f },
        { PropKindE::TREE_FERN, 0.5f }, { PropKindE::LUPIN, 0.5f },        { PropKindE::FLOWER_BUSH, 0.3f },
        { PropKindE::SHRUB, 0.3f },     { PropKindE::BROADLEAF, 0.55f },   { PropKindE::DATE_PALM, 0.9f },
        { PropKindE::MANGROVE, 0.25f }, { PropKindE::PRAYER_FLAGS, 0.6f }, { PropKindE::BALLOON, 0.3f }
    };
    for ( const auto &[kind, amount] : sway )
        for ( MeshBuilder &variant : m_props[static_cast<size_t>( kind )] ) variant.applySway( amount );
    // What floats rides the swell.
    for ( PropKindE kind : { PropKindE::SAILBOAT, PropKindE::BOAT, PropKindE::HOUSEBOAT } )
        for ( MeshBuilder &variant : m_props[static_cast<size_t>( kind )] ) variant.applyBob( 1.0f );
}

}   // namespace sunstreak
