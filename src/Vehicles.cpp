/**
 * @file Vehicles.cpp
 * @brief The lorries, buses, pickups, rickshaws, tractors and the other regional vehicles.
 * @author Rene Weller
 */
#include "Vehicles.h"

#include "Coachwork.h"
#include "Life.h"
#include "MathUtil.h"
#include "People.h"
#include "Rng.h"
#include "Round.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <utility>

namespace sunstreak
{

namespace
{

constexpr Color Dark{ 30, 30, 34, 255 };         ///< chassis, rubber trim
constexpr Color Window{ 22, 30, 44, 255 };       ///< windows
constexpr Color Hub{ 170, 172, 178, 255 };       ///< rims
constexpr Color HeadCol{ 255, 246, 224, 255 };   ///< headlights
constexpr Color TailCol{ 255, 24, 24, 255 };     ///< tail lights
constexpr Mat   Paint{ 0.0f, 0.5f };             ///< paint
constexpr Mat   Glass{ 0.0f, 0.95f };            ///< windows
constexpr Mat   Chrome{ 0.0f, 0.75f };           ///< bright metal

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

/**
 * @brief The fleet bit of a region.
 * @param[in] f  the fleet
 * @return its bit
 */
constexpr uint32_t bit( FleetE f )
{
    return 1u << static_cast<unsigned>( f );
}

/**
 * @brief A box with round edges; from afar, a plain one.
 * @param[out] mb        where the triangles go
 * @param[in]  detail    how finely
 * @param[in]  center    its centre
 * @param[in]  half      half its size
 * @param[in]  bevel     the radius of its edges
 * @param[in]  col       its colour
 * @param[in]  mat       its material
 * @param[in]  segments  steps round an edge
 */
void block( MeshBuilder &mb, CarDetailE detail, Vector3 center, Vector3 half, float bevel, Color col, Mat mat = {},
            int segments = 1 )
{
    if ( detail == CarDetailE::FAR )
        mb.box( center, half, col, mat );
    else
        mb.roundBox( center, half, bevel, col, mat, segments );
}

/** @brief A level slice of a body: a rounded rectangle at a height. */
struct Slab
{
    float m_y;        ///< its height
    float m_z0;       ///< its rear end
    float m_z1;       ///< its front end
    float m_half;     ///< half its width
    float m_corner;   ///< the radius of its corners
};

/**
 * @brief A body built of level slices, smooth round its corners, closed below and on top.
 * @param[out] mb      where the triangles go
 * @param[in]  s       the slices, from the bottom up
 * @param[in]  col     its colour
 * @param[in]  detail  how finely
 * @param[in]  mat     its material
 */
void slabs( MeshBuilder &mb, const std::vector<Slab> &s, Color col, CarDetailE detail, Mat mat = Paint )
{
    const int seg = detail == CarDetailE::FAR ? 1 : detail == CarDetailE::NEAR ? 4 : 3;
    std::vector<std::vector<Vector3>> rings;
    for ( const Slab &q : s )
    {
        const float          c = std::max( 0.001f, std::min( { q.m_corner, q.m_half, ( q.m_z1 - q.m_z0 ) * 0.5f } ) );
        std::vector<Vector3> ring;
        const Vector2        centre[4] = { { q.m_half - c, q.m_z1 - c },
                                           { -q.m_half + c, q.m_z1 - c },
                                           { -q.m_half + c, q.m_z0 + c },
                                           { q.m_half - c, q.m_z0 + c } };
        for ( int k = 0; k < 4; ++k )
            for ( int i = 0; i <= seg; ++i )
            {
                const float a =
                    ( static_cast<float>( k ) + static_cast<float>( i ) / static_cast<float>( seg ) ) * PI * 0.5f;
                ring.push_back( Vector3{ centre[k].x + std::cos( a ) * c, q.m_y, centre[k].y + std::sin( a ) * c } );
            }
        rings.push_back( std::move( ring ) );
    }
    mb.loft( rings, col, mat, 46.0f );
}

/**
 * @brief A window in a front or a back face that may lean.
 * @param[out] mb    where the triangles go
 * @param[in]  half  half its width at the sill and at the top
 * @param[in]  y0    its sill
 * @param[in]  z0    the face there
 * @param[in]  y1    its top
 * @param[in]  z1    the face there
 * @param[in]  out   +1 it faces forward, -1 back
 */
void pane( MeshBuilder &mb, float half, float y0, float z0, float y1, float z1, float out = 1.0f )
{
    const float a = z0 + 0.016f * out, b = z1 + 0.016f * out;
    mb.quad( Vector3{ half, y0, a }, Vector3{ -half, y0, a }, Vector3{ -half, y1, b }, Vector3{ half, y1, b }, Window,
             Glass );
}

/**
 * @brief A row of windows along both flanks.
 * @param[out] m     where the triangles go
 * @param[in]  half  half the width
 * @param[in]  y0    sill
 * @param[in]  y1    top
 * @param[in]  z0    rear end
 * @param[in]  z1    front end
 * @param[in]  n     how many per side
 */
void sideWindows( MeshBuilder &m, float half, float y0, float y1, float z0, float z1, int n )
{
    const float step = ( z1 - z0 ) / static_cast<float>( n ), c = std::min( 0.09f, ( y1 - y0 ) * 0.2f );
    for ( int i = 0; i < n; ++i )
    {
        const float a = z0 + step * ( static_cast<float>( i ) + 0.08f ),
                    b = z0 + step * ( static_cast<float>( i ) + 0.92f );
        for ( float side : { -1.0f, 1.0f } )
        {
            const float x = side * ( half + 0.012f );
            // A window with its corners taken off.
            const Vector3 p[8] = { { x, y0, a + c }, { x, y0, b - c }, { x, y0 + c, b }, { x, y1 - c, b },
                                   { x, y1, b - c }, { x, y1, a + c }, { x, y1 - c, a }, { x, y0 + c, a } };
            for ( int k = 1; k < 7; ++k ) m.tri( p[0], p[k], p[k + 1], Window, Glass );
        }
    }
}

/**
 * @brief Head and tail lights on a lorry or a bus.
 * @param[out] m      where the triangles go
 * @param[in]  half   half its width
 * @param[in]  y      their height
 * @param[in]  front  the front face's z
 * @param[in]  back   the back face's z
 * @param[in]  d      how finely
 */
void lights( MeshBuilder &m, float half, float y, float front, float back, CarDetailE d )
{
    // Deep enough to reach into a face that bows.
    for ( float side : { -1.0f, 1.0f } )
    {
        block( m, d, Vector3{ side * ( half - 0.26f ), y + 0.1f, front - 0.035f }, Vector3{ 0.15f, 0.09f, 0.06f }, 0.055f,
               HeadCol, Mat{ 0.7f, 0.3f } );
        block( m, d, Vector3{ side * ( half - 0.24f ), y + 0.1f, back + 0.035f }, Vector3{ 0.13f, 0.09f, 0.06f }, 0.055f,
               TailCol, Mat{ 0.5f, 0.3f } );
    }
}

/**
 * @brief Wheels on their axles.
 * @param[out] m       where the triangles go
 * @param[in]  half    half the track width
 * @param[in]  r       tyre radius
 * @param[in]  axles   the axles' z
 * @param[in]  detail  how finely
 * @param[in]  hub     rim colour
 * @param[in]  width   the tyres' width
 */
void tyres( MeshBuilder &m, float half, float r, std::initializer_list<float> axles, CarDetailE detail, Color hub = Hub,
            float width = 0.28f )
{
    for ( float z : axles )
        for ( float side : { -1.0f, 1.0f } )
            bigWheel( m, Vector3{ side * ( half - width * 0.5f ), r, z }, r, hub, width, detail );
}

/**
 * @brief Mudguards arched over an axle's wheels.
 * @param[out] m       where the triangles go
 * @param[in]  half    half the track width
 * @param[in]  r       tyre radius
 * @param[in]  z       the axle
 * @param[in]  col     their colour
 * @param[in]  detail  how finely
 */
void fenders( MeshBuilder &m, float half, float r, float z, Color col, CarDetailE detail )
{
    if ( detail == CarDetailE::FAR ) return;
    const int n = 10;
    for ( float side : { -1.0f, 1.0f } )
    {
        const size_t first = m.vertexCount();
        auto         p = [&]( int i, float rad, float x )
        {
            const float a = PI * ( 0.06f + 0.88f * static_cast<float>( i ) / n );
            return Vector3{ side * x, r + std::sin( a ) * rad, z - std::cos( a ) * rad };
        };
        const float in = half - 0.34f, out = half + 0.06f;
        for ( int i = 0; i < n; ++i )
        {
            m.quad( p( i, r + 0.13f, in ), p( i + 1, r + 0.13f, in ), p( i + 1, r + 0.11f, out ),
                    p( i, r + 0.11f, out ), col, Paint );
            m.quad( p( i, r + 0.11f, out ), p( i + 1, r + 0.11f, out ), p( i + 1, r + 0.055f, out ),
                    p( i, r + 0.055f, out ), col, Paint );
        }
        m.smoothNormals( first, 45.0f );
    }
}

/**
 * @brief A thin wheel with spokes, of a cart or a bicycle; its axle along x.
 * @param[out] mb   where the triangles go
 * @param[in]  at   its centre
 * @param[in]  r    its radius
 * @param[in]  col  the tyre's colour
 * @param[in]  d    how finely
 */
void spokedWheel( MeshBuilder &mb, Vector3 at, float r, Color col, CarDetailE d )
{
    // Standing in the scenery there are many of them: lighter, but still a ring.
    const bool  far = d == CarDetailE::FAR, parked = d == CarDetailE::PARKED;
    const float t = std::max( 0.022f, r * 0.07f );
    ringOf( mb, at, { 0.0f, 0.0f, 1.0f }, { 0.0f, 1.0f, 0.0f }, r - t, t, far ? 12 : parked ? 18 : 24, far || parked ? 3 : 5, col );
    if ( far ) return;
    for ( int i = 0; i < 8; ++i )
    {
        const float a = PI * 0.25f * static_cast<float>( i ) + 0.2f;
        roundRod( mb, at, { at.x, at.y + std::sin( a ) * ( r - t ), at.z + std::cos( a ) * ( r - t ) }, parked ? 0.009f : 0.007f, 3,
                  Hub, Chrome, false );
    }
    mb.ball( at, { 0.05f, 0.05f, 0.05f }, Hub, 0, Chrome );
}

/**
 * @brief A school bus or a painted chicken bus.
 * @param[out] mb       where the triangles go
 * @param[in]  chicken  the painted one
 * @param[in]  d        how finely
 */
void schoolBus( MeshBuilder &mb, bool chicken, CarDetailE d )
{
    const Color body = chicken ? rgb( 40, 120, 200 ) : rgb( 246, 178, 0 );
    const bool  far = d == CarDetailE::FAR;
    Shell       bus;
    bus.m_front = 0.34f, bus.m_rear = 0.34f, bus.m_bowFront = 0.1f, bus.m_bowRear = 0.05f;
    bus.m_levels = { { 0.55f, -5.34f, 3.76f, 1.13f, body, Paint },
                     { 0.72f, -5.4f, 3.82f, 1.2f, body, Paint },
                     { 1.86f, -5.4f, 3.82f, 1.2f, Dark, Paint },
                     { 1.872f, -5.38f, 3.8f, 1.18f, Window, Glass, true },
                     { 2.66f, -5.37f, 3.7f, 1.175f, body, Paint },
                     { 2.672f, -5.39f, 3.72f, 1.195f, body, Paint } };
    archRoof( bus, 3.02f, 0.36f, body, Paint );
    bus.m_crown = 0.03f;
    // The nine side windows and the pillars between them.
    const float step = 8.5f / 9.0f;
    bus.m_post = body;
    bus.m_posts.push_back( { -6.0f, -5.1f + step * 0.08f } );
    for ( int i = 1; i < 9; ++i )
        bus.m_posts.push_back( { -5.1f + step * ( static_cast<float>( i ) - 0.08f ), -5.1f + step * ( static_cast<float>( i ) + 0.08f ) } );
    bus.m_posts.push_back( { 3.4f - step * 0.08f, 5.0f } );
    buildShell( mb, bus, d );
    // The long nose, crowned, its front round.
    Shell nose;
    nose.m_front = 0.4f, nose.m_rear = 0.05f, nose.m_bowFront = 0.14f, nose.m_taper = 0.14f, nose.m_crown = 0.035f;
    nose.m_levels = { { 0.62f, 3.7f, 5.02f, 0.9f, body, Paint }, { 0.74f, 3.7f, 5.09f, 0.98f, body, Paint },
                      { 1.2f, 3.7f, 5.07f, 0.98f, body, Paint } };
    archRoof( nose, 1.56f, 0.36f, body, Paint );
    buildShell( mb, nose, d );
    mb.roundBox( { 0.0f, 1.02f, 5.05f }, { 0.42f, 0.24f, 0.05f }, 0.045f, Dark, Chrome );
    for ( float side : { -1.0f, 1.0f } )
    {
        mb.ball( { side * 0.66f, 0.97f, bowed( 5.06f, 0.14f, 0.66f, 0.9f ) }, { 0.12f, 0.11f, 0.09f }, HeadCol, far ? 0 : 1,
                 Mat{ 0.7f, 0.3f } );
        block( mb, d, { side * 0.86f, 0.95f, bowed( -5.37f, -0.05f, 0.86f, 1.2f ) }, { 0.13f, 0.09f, 0.05f }, 0.045f, TailCol,
               Mat{ 0.5f, 0.3f } );
        wingMirror( mb, { side * 0.92f, 1.4f, 4.5f }, { side * 1.3f, 1.75f, 4.3f }, d );
    }
    // The windscreen's middle post, the bumpers bent round nose and tail.
    if ( !far ) mb.limb( { 0.0f, 1.87f, 3.81f }, { 0.0f, 2.67f, 3.71f }, 0.03f, 0.03f, 5, Dark, {}, 0 );
    for ( float end : { 1.0f, -1.0f } )
    {
        Shell bumper;
        bumper.m_front = bumper.m_rear = 0.1f;
        ( end > 0.0f ? bumper.m_bowFront : bumper.m_bowRear ) = 0.1f;
        const float z0 = end > 0.0f ? 4.9f : -5.49f, z1 = end > 0.0f ? 5.2f : -5.2f,
                    h = end > 0.0f ? 1.12f : 1.18f;
        bumper.m_levels = { { 0.56f, z0 + 0.04f, z1 - 0.04f, h - 0.04f, Dark, {} }, { 0.62f, z0, z1, h, Dark, {} },
                            { 0.74f, z0, z1, h, Dark, {} }, { 0.8f, z0 + 0.04f, z1 - 0.04f, h - 0.04f, Dark, {} } };
        buildShell( mb, bumper, d );
    }
    for ( float side : { -1.0f, 1.0f } )
    {
        auto band = [&]( float y, float h, Color c )
        { block( mb, d, Vector3{ side * 1.205f, y, -0.82f }, Vector3{ 0.012f, h, 4.18f }, 0.01f, c ); };
        if ( chicken )
            for ( int k = 0; k < 4; ++k )
                band( 1.0f + 0.18f * static_cast<float>( k ), 0.065f,
                      k % 2    ? rgb( 250, 210, 30 )
                      : k == 0 ? rgb( 220, 40, 40 )
                               : rgb( 60, 180, 80 ) );
        else
            band( 1.45f, 0.05f, rgb( 20, 20, 20 ) );
    }
    if ( chicken ) block( mb, d, Vector3{ 0, 3.12f, -1.2f }, Vector3{ 0.85f, 0.13f, 2.6f }, 0.12f, rgb( 170, 120, 70 ), {}, 2 );
    fenders( mb, 1.18f, 0.5f, 3.6f, Dark, d );
    fenders( mb, 1.18f, 0.5f, -3.4f, Dark, d );
    tyres( mb, 1.18f, 0.5f, { 3.6f, -3.4f }, d, Hub, 0.32f );
}

/**
 * @brief A region's pickup.
 * @param[out] mb  where the triangles go
 * @param[in]  c   its paint
 * @param[in]  d   how finely
 */
void pickup( MeshBuilder &mb, Color c, CarDetailE d ) { buildPickup( mb, c, c, 5.08f, d ); }

constexpr float RigNose = 6.78f;     ///< how far a rig's bumper is before the origin it is built round
constexpr float RigLength = 16.9f;   ///< a long-nosed rig with its trailer
constexpr float TrainLength = 34.0f; ///< a road train

/**
 * @brief A long-nosed rig with one trailer, or a road train with three.
 * @param[out] out    where the triangles go, its middle over the origin
 * @param[in]  train  the road train
 * @param[in]  d      how finely
 */
void bigRig( MeshBuilder &out, bool train, CarDetailE d )
{
    MeshBuilder mb;
    const Color cab = train ? rgb( 200, 60, 30 ) : rgb( 30, 70, 150 );
    const bool  far = d == CarDetailE::FAR;
    Shell nose;
    nose.m_front = 0.42f, nose.m_rear = 0.05f, nose.m_bowFront = 0.14f, nose.m_taper = 0.1f, nose.m_crown = 0.04f;
    nose.m_levels = { { 0.65f, 4.4f, 6.62f, 0.98f, cab, Paint }, { 0.78f, 4.4f, 6.69f, 1.05f, cab, Paint },
                      { 1.6f, 4.4f, 6.68f, 1.06f, cab, Paint } };
    archRoof( nose, 1.96f, 0.38f, cab, Paint );
    buildShell( mb, nose, d );
    buildCabShell( mb, { 0.0f, 2.02f, 3.915f }, { 1.25f, 1.32f, 0.765f }, 2.34f, 3.0f, 0.2f, 1, 3.7f, cab, d );
    block( mb, d, Vector3{ 0, 1.2f, 6.7f }, Vector3{ 0.7f, 0.42f, 0.05f }, 0.04f, rgb( 200, 200, 204 ), Chrome );
    block( mb, d, Vector3{ 0, 0.66f, 6.66f }, Vector3{ 1.14f, 0.14f, 0.12f }, 0.11f, rgb( 200, 200, 204 ), Chrome, 2 );
    for ( float side : { -1.0f, 1.0f } )
    {
        mb.limb( Vector3{ side * 1.12f, 1.4f, 3.05f }, Vector3{ side * 1.12f, 4.2f, 3.05f }, 0.1f, 0.1f, far ? 6 : 14,
                 rgb( 200, 200, 204 ), Chrome, 0 );
        // Mirrors, the fuel tanks and the air tanks along the chassis.
        wingMirror( mb, { side * 1.2f, 2.4f, 4.45f }, { side * 1.45f, 2.55f, 4.55f }, d );
        if ( far ) continue;
        mb.limb( { side * 0.95f, 0.72f, 3.2f }, { side * 0.95f, 0.72f, 4.4f }, 0.3f, 0.3f, 18, rgb( 190, 192, 198 ), Chrome, 0 );
        mb.limb( { side * 0.6f, 0.62f, 2.45f }, { side * 0.6f, 0.62f, 3.0f }, 0.14f, 0.14f, 12, Dark, Chrome, 1 );
    }
    const int loads = train ? 3 : 1;
    float     z = 2.9f;
    for ( int k = 0; k < loads; ++k )
    {
        const float len = train ? 9.5f : 13.0f;
        const Color box = train ? ( k % 2 ? rgb( 210, 206, 196 ) : rgb( 190, 180, 160 ) ) : rgb( 214, 218, 224 );
        block( mb, d, Vector3{ 0, 2.4f, z - len * 0.5f }, Vector3{ 1.25f, 1.5f, len * 0.5f }, 0.16f, box,
               Mat{ 0.0f, 0.4f }, far ? 1 : 2 );
        block( mb, d, Vector3{ 0, 0.8f, z - len * 0.5f }, Vector3{ 0.85f, 0.14f, len * 0.48f }, 0.05f, Dark );
        tyres( mb, 1.2f, 0.5f, { z - len + 1.2f, z - len + 2.4f }, d );
        z -= len + 0.8f;
    }
    fenders( mb, 1.2f, 0.5f, 5.5f, cab, d );
    tyres( mb, 1.2f, 0.5f, { 5.5f, 2.2f }, d );
    lights( mb, 1.1f, 0.9f, 6.68f, z + 0.8f, d );
    // Its lamps, its plates and what it hits are measured from the middle of its length.
    out.append( mb, Vector3{ 0.0f, 0.0f, 0.5f * ( train ? TrainLength : RigLength ) - RigNose }, 0.0f, 1.0f );
}

/**
 * @brief A red double-decker.
 * @param[out] mb  where the triangles go
 * @param[in]  d   how finely
 */
void doubleDecker( MeshBuilder &mb, CarDetailE d )
{
    const Color red = rgb( 200, 20, 28 );
    const bool  far = d == CarDetailE::FAR;
    Shell       bus;
    bus.m_front = 0.46f, bus.m_rear = 0.4f, bus.m_bowFront = 0.12f, bus.m_bowRear = 0.05f, bus.m_crown = 0.04f;
    bus.m_levels = { { 0.42f, -5.3f, 5.28f, 1.15f, red, Paint },      { 0.64f, -5.4f, 5.4f, 1.25f, red, Paint },
                     { 1.46f, -5.4f, 5.4f, 1.25f, Dark, Paint },      { 1.472f, -5.38f, 5.38f, 1.23f, Window, Glass, true },
                     { 2.34f, -5.38f, 5.38f, 1.23f, red, Paint },     { 2.352f, -5.4f, 5.4f, 1.25f, red, Paint },
                     { 2.98f, -5.4f, 5.4f, 1.25f, Dark, Paint },      { 2.992f, -5.38f, 5.38f, 1.23f, Window, Glass, true },
                     { 3.84f, -5.37f, 5.36f, 1.22f, red, Paint },     { 3.852f, -5.39f, 5.38f, 1.24f, red, Paint } };
    archRoof( bus, 4.36f, 0.48f, red, Paint );
    bus.m_post = red;
    const float step = 9.7f / 7.0f;
    bus.m_posts.push_back( { -6.0f, -4.9f + step * 0.08f } );
    for ( int i = 1; i < 7; ++i )
        bus.m_posts.push_back( { -4.9f + step * ( static_cast<float>( i ) - 0.08f ), -4.9f + step * ( static_cast<float>( i ) + 0.08f ) } );
    bus.m_posts.push_back( { 4.8f - step * 0.08f, 6.0f } );
    buildShell( mb, bus, d );
    block( mb, d, Vector3{ 0, 2.66f, 5.37f }, Vector3{ 0.75f, 0.17f, 0.04f }, 0.035f, rgb( 20, 20, 20 ) );
    for ( float side : { -1.0f, 1.0f } )
    {
        block( mb, d, Vector3{ side * 1.255f, 2.66f, 0.0f }, Vector3{ 0.012f, 0.07f, 4.88f }, 0.01f,
               rgb( 232, 210, 120 ) );
        block( mb, d, { side * 0.84f, 0.75f, 5.31f }, { 0.13f, 0.09f, 0.05f }, 0.045f, HeadCol, Mat{ 0.7f, 0.3f } );
        block( mb, d, { side * 0.86f, 0.75f, -5.34f }, { 0.13f, 0.09f, 0.05f }, 0.045f, TailCol, Mat{ 0.5f, 0.3f } );
        wingMirror( mb, { side * 1.1f, 2.5f, 5.1f }, { side * 1.42f, 2.2f, 5.3f }, d );
    }
    if ( !far )
        for ( float y : { 1.47f, 2.99f } ) mb.limb( { 0.0f, y, 5.39f }, { 0.0f, y + 0.87f, 5.39f }, 0.028f, 0.028f, 5, Dark, {}, 0 );
    fenders( mb, 1.2f, 0.52f, 3.8f, Dark, d );
    fenders( mb, 1.2f, 0.52f, -3.2f, Dark, d );
    tyres( mb, 1.28f, 0.52f, { 3.8f, -3.2f }, d, Hub, 0.32f );
}

/**
 * @brief An auto rickshaw, a tuk-tuk.
 * @param[out] mb  where the triangles go
 * @param[in]  c   its paint
 * @param[in]  hood  the hood's colour
 * @param[in]  d   how finely
 */
void tukTuk( MeshBuilder &mb, Color c, Color hood, CarDetailE d )
{
    const bool far = d == CarDetailE::FAR;
    slabs( mb,
           { { 0.3f, -1.2f, 0.7f, 0.6f, 0.2f },
             { 0.45f, -1.25f, 0.8f, 0.66f, 0.22f },
             { 0.78f, -1.25f, 0.8f, 0.66f, 0.22f } },
           Dark, d );
    // The back with the seat's bench, the nose that narrows to the front wheel.
    slabs( mb,
           { { 0.72f, -1.24f, -0.3f, 0.68f, 0.24f },
             { 1.3f, -1.26f, -0.42f, 0.69f, 0.26f },
             { 1.5f, -1.2f, -0.7f, 0.66f, 0.24f } },
           c, d );
    slabs( mb,
           { { 0.55f, 0.55f, 1.14f, 0.4f, 0.28f },
             { 0.95f, 0.55f, 1.18f, 0.55f, 0.32f },
             { 1.3f, 0.6f, 1.02f, 0.6f, 0.2f },
             { 1.38f, 0.65f, 0.9f, 0.55f, 0.12f } },
           c, d );
    mb.quad( Vector3{ 0.54f, 1.38f, 0.92f }, Vector3{ -0.54f, 1.38f, 0.92f }, Vector3{ -0.52f, 1.82f, 0.8f },
             Vector3{ 0.52f, 1.82f, 0.8f }, Window, Glass );
    slabs( mb,
           { { 1.8f, -1.22f, 0.86f, 0.7f, 0.32f },
             { 1.9f, -1.24f, 0.9f, 0.74f, 0.36f },
             { 2.01f, -1.05f, 0.72f, 0.56f, 0.4f } },
           hood, d, Mat{ 0.0f, 0.05f } );
    for ( float side : { -1.0f, 1.0f } )
        for ( float z : { 0.82f, -1.12f } )
            mb.limb( Vector3{ side * 0.6f, 1.3f, z }, Vector3{ side * 0.6f, 1.84f, z - 0.05f }, 0.028f, 0.028f,
                     far ? 4 : 6, Dark, {}, 0 );
    placeWheel( mb, Vector3{ 0.001f, 0.28f, 1.05f }, 0.28f, Hub, far ? 0 : 1, 0.18f );
    tyres( mb, 0.7f, 0.28f, { -0.75f }, d, Hub, 0.18f );
    mb.ball( Vector3{ 0, 1.02f, 1.18f }, Vector3{ 0.1f, 0.1f, 0.06f }, HeadCol, 1, Mat{ 0.7f, 0.3f } );
    for ( float side : { -1.0f, 1.0f } )
        block( mb, d, Vector3{ side * 0.45f, 0.9f, -1.27f }, Vector3{ 0.09f, 0.1f, 0.02f }, 0.015f, TailCol,
               Mat{ 0.5f, 0.3f } );
}

/**
 * @brief A painted lorry of South Asia, its crown over the cab.
 * @param[out] mb  where the triangles go
 * @param[in]  d   how finely
 */
void decoratedTruck( MeshBuilder &mb, CarDetailE d )
{
    const Color colours[5] = { rgb( 230, 40, 40 ), rgb( 250, 200, 20 ), rgb( 40, 160, 80 ), rgb( 40, 100, 220 ),
                               rgb( 240, 120, 30 ) };
    buildCabShell( mb, { 0.0f, 1.61f, 3.01f }, { 1.17f, 1.01f, 0.91f }, 1.7f, 2.4f, 0.03f, 1, 2.55f, colours[0], d );
    slabs( mb,
           { { 2.6f, 2.7f, 3.9f, 1.15f, 0.3f },
             { 3.1f, 3.1f, 4.0f, 1.14f, 0.3f },
             { 3.55f, 3.35f, 3.95f, 0.95f, 0.25f },
             { 3.72f, 3.45f, 3.8f, 0.55f, 0.15f } },
           colours[1], d );
    for ( float side : { -1.0f, 1.0f } ) wingMirror( mb, { side * 1.1f, 1.9f, 3.7f }, { side * 1.36f, 1.95f, 3.85f }, d );
    block( mb, d, Vector3{ 0, 0.75f, 3.9f }, Vector3{ 1.18f, 0.14f, 0.09f }, 0.06f, colours[2] );
    block( mb, d, Vector3{ 0, 1.9f, -1.0f }, Vector3{ 1.25f, 1.2f, 3.0f }, 0.2f, colours[3], Paint,
           d == CarDetailE::FAR ? 1 : 2 );
    block( mb, d, Vector3{ 0, 0.7f, 0.2f }, Vector3{ 0.8f, 0.14f, 3.3f }, 0.04f, Dark );
    for ( int k = 0; k < 10; k += d == CarDetailE::FAR ? 3 : 1 )
        for ( float side : { -1.0f, 1.0f } )
        {
            const float x = side * 1.262f, y = 1.1f + 0.16f * static_cast<float>( k );
            mb.quad( Vector3{ x, y - 0.06f, -3.8f }, Vector3{ x, y - 0.06f, 1.8f }, Vector3{ x, y + 0.06f, 1.8f },
                     Vector3{ x, y + 0.06f, -3.8f }, colours[( k + 1 ) % 5], Mat{ 0.2f, 0.4f } );
        }
    // The tail above its lamps, what a driver behind it sees: a yellow frame, two painted doors with a flower each, a band
    // of discs.
    const Color cream = rgb( 250, 240, 214 );
    mb.box( Vector3{ 0, 2.01f, -4.0f }, Vector3{ 1.04f, 0.88f, 0.015f }, colours[1], Paint );
    mb.box( Vector3{ 0, 2.58f, -4.01f }, Vector3{ 0.97f, 0.23f, 0.025f }, colours[4], Paint );
    for ( float side : { -1.0f, 1.0f } )
    {
        mb.box( Vector3{ side * 0.5f, 1.72f, -4.01f }, Vector3{ 0.45f, 0.53f, 0.025f }, side < 0.0f ? colours[0] : colours[2], Paint );
        if ( d == CarDetailE::FAR ) continue;
        const Vector3 at{ side * 0.5f, 1.72f, -4.04f };
        for ( int k = 0; k < 6; ++k )
        {
            const float a = Tau * ( static_cast<float>( k ) + 0.5f ) / 6.0f;
            mb.ball( Vector3{ at.x + 0.2f * std::cos( a ), at.y + 0.2f * std::sin( a ), at.z }, Vector3{ 0.13f, 0.13f, 0.03f },
                     k % 2 ? cream : rgb( 250, 150, 190 ), 1, Paint );
        }
        mb.ball( Vector3{ at.x, at.y, at.z - 0.01f }, Vector3{ 0.11f, 0.11f, 0.04f }, colours[1], 1, Paint );
        for ( float end : { -1.0f, 1.0f } )
            mb.ball( Vector3{ at.x, at.y + 0.42f * end, at.z }, Vector3{ 0.3f, 0.06f, 0.025f }, cream, 1, Paint );
    }
    for ( int k = -3; k <= 3 && d != CarDetailE::FAR; ++k )
        mb.ball( Vector3{ 0.27f * static_cast<float>( k ), 2.58f, -4.04f }, Vector3{ 0.11f, 0.15f, 0.025f },
                 colours[( k + 3 ) % 2 ? 3 : 1], 1, Paint );
    fenders( mb, 1.2f, 0.5f, 2.9f, colours[2], d );
    fenders( mb, 1.2f, 0.5f, -2.6f, colours[2], d );
    tyres( mb, 1.2f, 0.5f, { 2.9f, -2.6f }, d );
    lights( mb, 1.1f, 0.85f, 3.92f, -4.0f, d );
}

/**
 * @brief A jeepney: a chromed nose, a long painted body under a yellow roof.
 * @param[out] mb  where the triangles go
 * @param[in]  d   how finely
 */
void jeepney( MeshBuilder &mb, CarDetailE d )
{
    const Color chrome = rgb( 210, 212, 218 );
    slabs( mb,
           { { 0.55f, 1.6f, 3.02f, 0.78f, 0.2f },
             { 1.2f, 1.6f, 3.08f, 0.83f, 0.28f },
             { 1.38f, 1.6f, 2.95f, 0.72f, 0.3f },
             { 1.46f, 1.6f, 2.7f, 0.5f, 0.2f } },
           chrome, d, Chrome );
    slabs( mb,
           { { 0.55f, -3.5f, 1.7f, 0.96f, 0.18f },
             { 0.85f, -3.52f, 1.75f, 1.0f, 0.22f },
             { 2.3f, -3.52f, 1.68f, 1.0f, 0.22f },
             { 2.42f, -3.45f, 1.55f, 0.95f, 0.2f } },
           rgb( 236, 60, 50 ), d );
    slabs( mb,
           { { 2.38f, -3.6f, 2.05f, 1.02f, 0.25f },
             { 2.48f, -3.6f, 2.08f, 1.04f, 0.3f },
             { 2.6f, -3.4f, 1.85f, 0.85f, 0.4f } },
           rgb( 250, 210, 30 ), d );
    sideWindows( mb, 1.0f, 1.6f, 2.15f, -3.3f, 1.4f, 6 );
    pane( mb, 0.82f, 1.55f, 1.74f, 2.15f, 1.7f );
    for ( float side : { -1.0f, 1.0f } )
        block( mb, d, Vector3{ side * 1.005f, 1.1f, -0.9f }, Vector3{ 0.012f, 0.1f, 2.4f }, 0.01f,
               rgb( 40, 100, 220 ) );
    block( mb, d, Vector3{ 0, 0.62f, 3.1f }, Vector3{ 0.95f, 0.11f, 0.09f }, 0.06f, chrome, Chrome );
    mb.ball( Vector3{ 0, 1.55f, 2.85f }, Vector3{ 0.16f, 0.16f, 0.09f }, chrome, 1, Mat{ 0.0f, 0.8f } );
    fenders( mb, 0.98f, 0.38f, 2.3f, chrome, d );
    fenders( mb, 0.98f, 0.38f, -2.4f, chrome, d );
    tyres( mb, 0.98f, 0.38f, { 2.3f, -2.4f }, d, chrome );
    lights( mb, 0.85f, 0.9f, 3.06f, -3.52f, d );
}

/**
 * @brief A kei truck: a tiny cab over the engine, a flat bed.
 * @param[out] mb  where the triangles go
 * @param[in]  d   how finely
 */
void keiTruck( MeshBuilder &mb, CarDetailE d )
{
    const Color white = rgb( 240, 240, 236 ), bed = rgb( 200, 200, 196 );
    buildCabShell( mb, { 0.0f, 1.055f, 1.205f }, { 0.73f, 0.675f, 0.555f }, 1.08f, 1.57f, 0.18f, 1, 0.82f, white, d );
    for ( float side : { -1.0f, 1.0f } ) wingMirror( mb, { side * 0.68f, 1.1f, 1.6f }, { side * 0.86f, 1.2f, 1.66f }, d );
    block( mb, d, Vector3{ 0, 0.58f, -0.6f }, Vector3{ 0.73f, 0.09f, 1.18f }, 0.04f, bed );
    for ( float side : { -1.0f, 1.0f } )
        block( mb, d, Vector3{ side * 0.71f, 0.8f, -0.6f }, Vector3{ 0.028f, 0.15f, 1.18f }, 0.024f, bed );
    block( mb, d, Vector3{ 0, 0.8f, -1.76f }, Vector3{ 0.73f, 0.15f, 0.028f }, 0.024f, bed );
    fenders( mb, 0.72f, 0.28f, 1.2f, Dark, d );
    fenders( mb, 0.72f, 0.28f, -1.2f, Dark, d );
    tyres( mb, 0.74f, 0.28f, { 1.2f, -1.2f }, d, Hub, 0.2f );
    lights( mb, 0.7f, 0.6f, 1.745f, -1.785f, d );
}

/**
 * @brief A rounded body in a box: upright flanks, rounded corners in plan, a curved edge to its roof.
 * @param[out] mb    where the triangles go
 * @param[in]  mid   the box's middle
 * @param[in]  half  half its size
 * @param[in]  col   its colour
 * @param[in]  roof  the roof's colour
 * @param[in]  d     how finely
 */
void shellBody( MeshBuilder &mb, Vector3 mid, Vector3 half, Color col, Color roof, CarDetailE d )
{
    const float yb = mid.y - half.y, yt = mid.y + half.y, z0 = mid.z - half.z, z1 = mid.z + half.z;
    const bool  lengthy = half.z > 6.0f;   // a train's coach: what is joined on at its ends has to meet it
    // A train's coach has a broad arch to its roof and its sides drawn in underneath, as its nose has.
    const float low = lengthy ? std::min( 0.3f, half.y * 0.24f ) : std::min( 0.11f, half.y * 0.4f );
    const float in = lengthy ? std::min( 0.18f, half.x * 0.14f ) : std::min( 0.07f, half.x * 0.1f );
    const float e = lengthy ? std::min( 0.55f, half.y * 0.42f ) : std::min( 0.28f, half.y * 0.45f );
    Shell       s;
    s.m_front = s.m_rear = std::min( { lengthy ? 0.22f : 0.36f, half.x * 0.4f, half.z * 0.35f } );
    if ( !lengthy ) s.m_bowFront = std::min( 0.06f, half.x * 0.06f ), s.m_bowRear = s.m_bowFront * 0.5f;
    s.m_levels = { { yb, z0 + in, z1 - in, half.x - in, col, Paint }, { yb + low, z0, z1, half.x, col, Paint },
                   { yt - e, z0, z1, half.x, col, Paint } };
    archRoof( s, yt - 0.02f, e, roof, Paint );
    // (a long coach's roof stays flat: what is laid on it would flicker against a crown)
    s.m_crown = lengthy ? 0.0f : 0.02f;
    buildShell( mb, s, d );
}

/**
 * @brief A saloon of the fifties: the greenhouse raised and rounded.
 * @return its shape
 */
CarShape classicShape()
{
    CarShape s = saloonShape();
    for ( CabinStation &c : s.m_cabin )
    {
        c.m_yT += 0.09f;
        c.m_hwT *= 0.93f;
    }
    for ( Station &q : s.m_body ) q.m_yt += 0.04f;
    s.m_body.front().m_yt -= 0.1f;
    s.m_body.back().m_yt -= 0.06f;
    s.m_head = LampE::ROUND;
    s.m_tail = LampE::TALL;
    s.m_grille = 0.9f;
    return s;
}

/**
 * @brief An upright four-wheel drive, closed or open.
 * @param[out] mb    where the triangles go
 * @param[in]  c     its paint
 * @param[in]  open  without a roof, the windscreen standing alone
 * @param[in]  d     how finely
 */
void jeep( MeshBuilder &mb, Color c, bool open, CarDetailE d )
{
    const bool far = d == CarDetailE::FAR;
    slabs( mb,
           { { 0.45f, -1.7f, 1.78f, 0.72f, 0.14f },
             { 0.62f, -1.75f, 1.85f, 0.8f, 0.18f },
             { 1.05f, -1.75f, 1.82f, 0.8f, 0.18f },
             { 1.14f, -1.7f, 1.68f, 0.72f, 0.2f } },
           c, d );
    if ( open )
    {
        mb.box( { 0.0f, 1.42f, 0.55f }, { 0.68f, 0.24f, 0.02f }, Window, Glass );
        for ( float side : { -1.0f, 1.0f } )
        {
            mb.limb( { side * 0.7f, 1.1f, 0.55f }, { side * 0.7f, 1.68f, 0.52f }, 0.03f, 0.03f, 6, c, Paint, 0 );
            block( mb, d, { side * 0.36f, 1.22f, -0.45f }, { 0.22f, 0.22f, 0.1f }, 0.07f, Dark, {} );
        }
        mb.limb( { -0.7f, 1.68f, 0.52f }, { 0.7f, 1.68f, 0.52f }, 0.03f, 0.03f, 6, c, Paint, 0 );
    }
    else
    {
        slabs( mb,
               { { 1.1f, -1.66f, 0.62f, 0.77f, 0.14f },
                 { 1.66f, -1.64f, 0.45f, 0.72f, 0.16f },
                 { 1.78f, -1.52f, 0.3f, 0.6f, 0.24f } },
               c, d );
        pane( mb, 0.63f, 1.2f, 0.62f, 1.62f, 0.48f );
        pane( mb, 0.6f, 1.22f, -1.66f, 1.6f, -1.645f, -1.0f );
        sideWindows( mb, 0.74f, 1.2f, 1.6f, -1.5f, 0.42f, 2 );
    }
    block( mb, d, { 0.0f, 0.55f, 1.9f }, { 0.78f, 0.09f, 0.07f }, 0.04f, Dark );
    block( mb, d, { 0.0f, 0.55f, -1.8f }, { 0.78f, 0.09f, 0.06f }, 0.04f, Dark );
    block( mb, d, { 0.0f, 0.86f, 1.83f }, { 0.34f, 0.13f, 0.02f }, 0.015f, Dark, Chrome );
    mb.limb( { 0.0f, 1.0f, -1.76f }, { 0.0f, 1.0f, -1.92f }, 0.33f, 0.31f, far ? 8 : 12, rgb( 34, 34, 36 ), {}, 0 );
    fenders( mb, 0.84f, 0.36f, 1.2f, paintShade( c, 0.8f ), d );
    fenders( mb, 0.84f, 0.36f, -1.15f, paintShade( c, 0.8f ), d );
    tyres( mb, 0.84f, 0.36f, { 1.2f, -1.15f }, d );
    lights( mb, 0.82f, 0.82f, 1.84f, -1.75f, d );
}

/**
 * @brief A tiny round car of the fifties, or the little French one with its roll-top roof.
 * @param[out] mb     where the triangles go
 * @param[in]  c      its paint
 * @param[in]  snail  the French one: longer, with round wings and lamps on stalks
 * @param[in]  d      how finely
 */
void bubbleCar( MeshBuilder &mb, Color c, bool snail, CarDetailE d )
{
    const Color canvas = rgb( 74, 72, 70 );
    if ( snail )
    {
        slabs( mb,
               { { 0.38f, -1.55f, 0.8f, 0.56f, 0.25f },
                 { 0.62f, -1.75f, 0.85f, 0.7f, 0.35f },
                 { 0.98f, -1.7f, 0.82f, 0.68f, 0.35f } },
               c, d );
        slabs( mb,
               { { 0.55f, 0.7f, 1.72f, 0.44f, 0.3f },
                 { 0.9f, 0.7f, 1.62f, 0.42f, 0.3f },
                 { 1.04f, 0.7f, 1.35f, 0.3f, 0.2f } },
               c, d );
        slabs( mb,
               { { 0.96f, -1.55f, 0.62f, 0.66f, 0.2f },
                 { 1.38f, -1.25f, 0.38f, 0.61f, 0.25f },
                 { 1.52f, -0.95f, 0.15f, 0.5f, 0.3f } },
               c, d );
        mb.box( { 0.0f, 1.54f, -0.42f }, { 0.42f, 0.015f, 0.5f }, canvas, Mat{ 0.0f, 0.05f } );
        pane( mb, 0.56f, 1.05f, 0.6f, 1.38f, 0.4f );
        sideWindows( mb, 0.63f, 1.05f, 1.34f, -1.15f, 0.35f, 2 );
        for ( float z : { 1.25f, -1.15f } )
            fenders( mb, 0.8f, 0.32f, z, c, d );
        tyres( mb, 0.76f, 0.32f, { 1.25f, -1.15f }, d, Hub, 0.14f );
        for ( float side : { -1.0f, 1.0f } )
            mb.ball( { side * 0.5f, 0.98f, 1.55f }, { 0.11f, 0.11f, 0.09f }, HeadCol, 1, Mat{ 0.7f, 0.3f } );
    }
    else
    {
        slabs( mb,
               { { 0.28f, -1.0f, 1.05f, 0.5f, 0.35f },
                 { 0.46f, -1.25f, 1.34f, 0.66f, 0.55f },
                 { 0.86f, -1.22f, 1.28f, 0.66f, 0.55f },
                 { 1.02f, -1.12f, 1.05f, 0.62f, 0.5f } },
               c, d );
        slabs( mb,
               { { 1.0f, -1.0f, 0.82f, 0.6f, 0.45f },
                 { 1.34f, -0.82f, 0.5f, 0.5f, 0.4f },
                 { 1.46f, -0.6f, 0.25f, 0.32f, 0.3f } },
               c, d );
        mb.box( { 0.0f, 1.47f, -0.18f }, { 0.26f, 0.012f, 0.34f }, canvas, Mat{ 0.0f, 0.05f } );
        pane( mb, 0.44f, 1.04f, 0.83f, 1.32f, 0.53f );
        sideWindows( mb, 0.56f, 1.06f, 1.28f, -0.66f, 0.42f, 1 );
        tyres( mb, 0.68f, 0.25f, { 0.82f, -0.78f }, d, Hub, 0.14f );
        for ( float side : { -1.0f, 1.0f } )
            mb.ball( { side * 0.36f, 0.66f, 1.33f }, { 0.09f, 0.09f, 0.05f }, HeadCol, 1, Mat{ 0.7f, 0.3f } );
    }
    for ( float side : { -1.0f, 1.0f } )
        block( mb, d, { side * 0.45f, 0.6f, snail ? -1.76f : -1.25f }, { 0.07f, 0.09f, 0.02f }, 0.015f, TailCol,
               Mat{ 0.5f, 0.3f } );
}

/**
 * @brief A motorcycle with nobody on it.
 * @param[out] mb  where the triangles go
 * @param[in]  c   its paint
 * @param[in]  d   how finely
 */
void motorbike( MeshBuilder &mb, Color c, CarDetailE d )
{
    const bool  far = d == CarDetailE::FAR, parked = d == CarDetailE::PARKED;
    const int   n = far ? 5 : parked ? 8 : 10;
    const Color silver = rgb( 170, 172, 178 ), seat = rgb( 34, 30, 30 );
    for ( float z : { 0.68f, -0.62f } )
        placeWheel( mb, { 0.0f, 0.31f, z }, 0.31f, silver, far ? 0 : 1, 0.11f, 5, far ? 12 : 18 );
    mb.ball( { 0.0f, 0.74f, 0.14f }, { 0.16f, 0.14f, 0.3f }, c, far ? 0 : 1, Paint );
    mb.limb( { 0.0f, 0.74f, -0.08f }, { 0.0f, 0.77f, -0.55f }, 0.09f, 0.08f, n, seat, {}, 1 );
    mb.limb( { 0.0f, 0.72f, -0.55f }, { 0.0f, 0.78f, -0.82f }, 0.09f, 0.03f, n, c, Paint, 1 );
    block( mb, d, { 0.0f, 0.42f, 0.1f }, { 0.13f, 0.14f, 0.2f }, 0.06f, rgb( 90, 92, 98 ), Chrome );
    for ( float side : { -1.0f, 1.0f } )
        mb.limb( { side * 0.09f, 0.31f, 0.68f }, { side * 0.07f, 0.95f, 0.46f }, 0.024f, 0.024f, far ? 4 : 6, silver,
                 Chrome, 0 );
    mb.limb( { -0.34f, 1.03f, 0.42f }, { 0.34f, 1.03f, 0.42f }, 0.02f, 0.02f, far ? 4 : 6, Dark, {}, 0 );
    mb.ball( { 0.0f, 0.94f, 0.54f }, { 0.1f, 0.09f, 0.09f }, HeadCol, far ? 0 : 1, Mat{ 0.6f, 0.3f } );
    mb.limb( { 0.14f, 0.34f, 0.05f }, { 0.16f, 0.4f, -0.78f }, 0.04f, 0.055f, n, silver, Chrome, 0 );
    for ( float z : { 0.68f, -0.62f } )
        mb.limb( { 0.0f, 0.66f, z - 0.16f }, { 0.0f, 0.66f, z + 0.14f }, 0.05f, 0.05f, far ? 4 : 6, c, Paint, 0 );
    mb.box( { 0.0f, 0.68f, -0.83f }, { 0.05f, 0.035f, 0.015f }, TailCol, Mat{ 0.5f, 0.3f } );
}

/**
 * @brief A bicycle: two thin wheels with spokes and a frame of tubes.
 * @param[out] mb  where the triangles go
 * @param[in]  c   the frame's colour
 * @param[in]  d   how finely
 */
void bicycle( MeshBuilder &mb, Color c, CarDetailE d )
{
    const int n = d == CarDetailE::FAR ? 4 : d == CarDetailE::PARKED ? 6 : 8;
    for ( float z : { 0.56f, -0.52f } ) spokedWheel( mb, { 0.0f, 0.34f, z }, 0.34f, rgb( 60, 60, 64 ), d );
    const Vector3 rear{ 0, 0.34f, -0.52f }, crank{ 0, 0.3f, -0.05f }, saddle{ 0, 0.86f, -0.2f }, head{ 0, 0.84f, 0.38f },
        front{ 0, 0.34f, 0.56f };
    const Vector3 tubes[6][2] = { { rear, crank }, { crank, saddle }, { rear, saddle }, { saddle, head },
                                  { crank, head },  { head, front } };
    for ( const auto &t : tubes ) roundRod( mb, t[0], t[1], 0.02f, n, c, Paint, false );
    roundRod( mb, head, { 0, 1.02f, 0.34f }, 0.018f, n, c, Paint, false );
    mb.limb( { -0.24f, 1.02f, 0.33f }, { 0.24f, 1.02f, 0.33f }, 0.018f, 0.018f, n, Dark, {}, 1 );
    mb.roundBox( { 0.0f, 0.9f, -0.22f }, { 0.05f, 0.025f, 0.12f }, 0.02f, Dark );
}

}   // namespace

bool buildRoadsideModel( MeshBuilder &mb, const std::string &kind, Color a, Color b, CarDetailE d )
{
    const CarDetailE cd = d;
    // The long ones stand far back in the scenery, several together: their far form there is enough.
    const CarDetailE big = d == CarDetailE::PARKED ? CarDetailE::FAR : d;
    Dress            dress;
    if ( b.a ) dress.m_cabin = b;
    auto car = [&]( const CarShape &shape ) { buildCar( mb, shape, a, cd, dress ); };
    if ( kind == "hatch" )
        car( hatchShape() );
    else if ( kind == "saloon" )
        car( saloonShape() );
    else if ( kind == "estate" )
        car( estateShape() );
    else if ( kind == "van" || kind == "minibus" )
        car( vanShape() );
    else if ( kind == "beetle" )
        car( beetleShape() );
    else if ( kind == "classic" )
        car( classicShape() );
    else if ( kind == "sports" )
        car( playerShape( 1 ) );
    else if ( kind == "pickup" )   // much is built onto these: canopies, benches, loads
        pickup( mb, a, d == CarDetailE::NEAR ? CarDetailE::PARKED : d );
    else if ( kind == "jeep" || kind == "jeepopen" )
        jeep( mb, a, kind == "jeepopen", d );
    else if ( kind == "bubble" || kind == "tinsnail" )
        bubbleCar( mb, a, kind == "tinsnail", d );
    else if ( kind == "tuktuk" )
        tukTuk( mb, a, b.a ? b : rgb( 40, 140, 70 ), d );
    else if ( kind == "jeepney" )
        jeepney( mb, d );
    else if ( kind == "keitruck" )
        keiTruck( mb, d );
    else if ( kind == "tractor" )
        buildTractor( mb, TractorE::LARGE, a, d, false );
    else if ( kind == "chickenbus" )
        schoolBus( mb, true, big );
    else if ( kind == "decotruck" )
        decoratedTruck( mb, big );
    else if ( kind == "semi" )
        buildSemi( mb, a, b.a ? b : rgb( 216, 216, 220 ), big );
    else if ( kind == "motorbike" )
        motorbike( mb, a, d );
    else if ( kind == "bicycle" )
        bicycle( mb, a, d );
    else
        return false;
    return true;
}

void buildPickup( MeshBuilder &mb, Color paint, Color roof, float length, CarDetailE detail )
{
    const float k = length / 5.7f;
    CarShape    shape;
    shape.m_body = { { -2.85f * k, 0.94f, 0.54f, 1.05f },
                     { -2.65f * k, 0.98f, 0.46f, 1.09f },
                     { 1.3f * k, 0.98f, 0.46f, 1.12f },
                     { 2.55f * k, 0.95f, 0.48f, 1.07f },
                     { 2.85f * k, 0.94f, 0.56f, 0.99f } };
    shape.m_cabin = { { -0.32f * k, 0.93f, 1.1f, 0.93f, 1.1f },
                      { -0.2f * k, 0.93f, 1.1f, 0.82f, 1.9f },
                      { 0.72f * k, 0.93f, 1.1f, 0.80f, 1.9f },
                      { 1.42f * k, 0.92f, 1.1f, 0.90f, 1.1f } };
    shape.m_wheelFront = 1.9f * k;
    shape.m_wheelRear = -1.7f * k;
    shape.m_wheelR = 0.42f;
    shape.m_tail = LampE::TALL;
    shape.m_grille = 1.0f;
    Dress dress;
    dress.m_cabin = roof;
    buildCar( mb, shape, paint, detail, dress );
    // The bed: a dark floor on the body behind the cab, rounded sides and a tailgate round it.
    const float z0 = -2.76f * k, z1 = -0.36f * k, mid = ( z0 + z1 ) * 0.5f, deep = ( z1 - z0 ) * 0.5f;
    mb.box( { 0.0f, 1.09f, mid }, { 0.84f, 0.045f, deep - 0.02f }, Dark );
    for ( float side : { -1.0f, 1.0f } )
        block( mb, detail, { side * 0.875f, 1.12f, mid }, { 0.05f, 0.14f, deep }, 0.028f, paint, Paint );
    block( mb, detail, { 0.0f, 1.12f, z0 + 0.03f }, { 0.86f, 0.14f, 0.04f }, 0.028f, paint, Paint );
    block( mb, detail, { 0.0f, 1.12f, z1 }, { 0.86f, 0.14f, 0.03f }, 0.028f, paint, Paint );
}

void buildShellBody( MeshBuilder &mb, Vector3 mid, Vector3 half, Color col, Color roof, CarDetailE detail )
{
    MeshBuilder body;
    shellBody( body, { 0.0f, mid.y, mid.z }, half, col, roof, detail );
    mb.append( body, { mid.x, 0.0f, 0.0f }, 0.0f, 1.0f );
}

void buildBonnet( MeshBuilder &out, Vector3 where, Vector3 half, Color col, CarDetailE detail )
{
    MeshBuilder   mb;
    const Vector3 mid{ 0.0f, where.y, where.z };
    const float yb = mid.y - half.y, yt = mid.y + half.y, z0 = mid.z - half.z, z1 = mid.z + half.z;
    const float e = std::min( 0.34f, half.y * 0.8f ), bow = std::min( 0.13f, half.z * 0.25f );
    Shell       s;
    s.m_front = std::min( { 0.42f, half.x * 0.55f, half.z * 0.9f } ), s.m_rear = 0.05f;
    s.m_bowFront = bow, s.m_taper = 0.08f, s.m_crown = 0.035f;
    s.m_levels = { { yb, z0, z1 - 0.09f, half.x - 0.06f, col, Paint }, { yb + 0.09f, z0, z1, half.x, col, Paint },
                   { yt - e, z0, z1 - 0.02f, half.x * 0.99f, col, Paint } };
    archRoof( s, yt - 0.02f, e, col, Paint );
    for ( Level &q : s.m_levels ) q.m_z0 = z0;   // it stays against its cab
    buildShell( mb, s, detail );
    if ( detail != CarDetailE::FAR )
        for ( float side : { -1.0f, 1.0f } )
            mb.ball( { side * half.x * 0.66f, yb + half.y * 0.9f, bowed( z1 - 0.06f, bow, half.x * 0.66f, half.x ) },
                     { 0.12f, 0.11f, 0.085f }, HeadCol, 1, Mat{ 0.7f, 0.3f } );
    out.append( mb, { where.x, 0.0f, 0.0f }, 0.0f, 1.0f );
}

void buildCoach( MeshBuilder &mb, float half, float length, float height, float nose, float wheel, Color paint,
                 Color roof, Color band, bool leftHand, CoachE style, CarDetailE d )
{
    const bool  far = d == CarDetailE::FAR;
    const float z0 = -length * 0.5f, z1 = length * 0.5f, front = z1 - nose;
    const float floor = wheel * 0.85f + 0.08f, belt = floor + ( height - floor ) * 0.42f, eave = height - 0.22f;
    const float mid = ( z0 + front ) * 0.5f, deep = ( front - z0 ) * 0.5f;
    // The sloped modern front: windscreen and roof lean back from the foot of the glass.
    const float rake = style == CoachE::SLOPE ? std::clamp( length * 0.14f, 0.55f, 0.9f ) : 0.0f;

    // One body from the floor to the arched roof, its glass set in a little between the pillars.
    const float bowF = style == CoachE::FLAT ? 0.08f : 0.12f, bowR = 0.04f;
    const float zg = front - rake, set = 0.025f;
    const bool  old = style == CoachE::OLD;
    Shell       body;
    body.m_front = std::min( old ? 0.48f : 0.36f, half * 0.4f ), body.m_rear = old ? 0.4f : 0.28f;
    body.m_bowFront = bowF, body.m_bowRear = bowR, body.m_crown = 0.025f;
    body.m_levels = { { floor, z0 + 0.06f, front - 0.06f, half - 0.07f, paint, Paint },
                      { floor + 0.11f, z0, front, half, paint, Paint },
                      { belt, z0, front, half, Dark, Paint },
                      { belt + 0.012f, z0 + set, front - set, half - set, Window, Glass, true },
                      { eave - 0.012f, z0 + set, zg - set, half - set, roof, Paint },
                      { eave, z0, zg, half, roof, Paint } };
    archRoof( body, height + ( old ? 0.035f : 0.0f ), old ? 0.26f : 0.22f, roof, Paint );
    body.m_post = roof;
    const int panes = std::max( 2, static_cast<int>( ( front - z0 ) / 1.1f ) );
    for ( int i = 1; i < panes && !far; ++i )
    {
        const float z = lerpf( z0 + 0.12f, zg - 0.12f, static_cast<float>( i ) / static_cast<float>( panes ) );
        body.m_posts.push_back( { z - 0.045f, z + 0.045f } );
    }
    buildShell( mb, body, d );
    for ( float side : { -1.0f, 1.0f } )
        mb.box( { side * ( half + 0.006f ), belt - 0.14f, mid }, { 0.008f, 0.06f, deep - body.m_front }, band, Paint );
    if ( nose > 0.0f )
    {
        buildBonnet( mb, { 0.0f, floor + ( belt - floor ) * 0.45f, front + nose * 0.5f - 0.08f },
                     { half * 0.9f, ( belt - floor ) * 0.45f, nose * 0.5f + 0.08f }, paint, d );
        mb.box( { 0.0f, floor + 0.3f, z1 + 0.004f }, { half * 0.34f, 0.12f, 0.006f }, Dark, Chrome );
    }
    if ( style == CoachE::HIGH )
    {   // The raised roof of a little high minibus, and a short stubby nose.
        const Vector3 hump{ 0.0f, height + 0.11f, mid - deep * 0.14f }, size{ half * 0.86f, 0.13f, deep * 0.72f };
        const Vector3 snout{ 0.0f, floor + ( belt - floor ) * 0.36f, front + 0.08f };
        if ( far )
            mb.box( hump, size, roof, Paint );
        else
            shellBody( mb, hump, size, roof, roof, d );
        if ( far )
            mb.box( snout, { half * 0.82f, ( belt - floor ) * 0.34f, 0.18f }, paint, Paint );
        else
            buildBonnet( mb, snout, { half * 0.84f, ( belt - floor ) * 0.34f, 0.18f }, paint, d );
    }
    if ( style == CoachE::FLAT && !far )   // a visor lip over the upright windscreen
        mb.roundBox( { 0.0f, eave + 0.01f, front - 0.02f }, { half * 0.72f, 0.035f, 0.08f }, 0.03f, band, Paint );
    // Closed from below, dark; bumpers bent round both ends.
    mb.box( { 0.0f, floor - 0.08f, 0.0f }, { half - 0.16f, 0.1f, length * 0.5f - 0.4f }, Dark );
    {
        Shell skirt;
        skirt.m_front = body.m_front, skirt.m_rear = body.m_rear, skirt.m_bowFront = bowF, skirt.m_bowRear = bowR;
        const float a = z0 - 0.035f, b = ( nose > 0.0f ? front : z1 ) + 0.04f, h = half - 0.02f;
        skirt.m_levels = { { floor - 0.1f, a + 0.05f, b - 0.05f, h - 0.05f, Dark, {} }, { floor - 0.04f, a, b, h, Dark, {} },
                           { floor + 0.08f, a, b, h, Dark, {} }, { floor + 0.12f, a + 0.04f, b - 0.04f, h - 0.04f, Dark, {} } };
        buildShell( mb, skirt, d );
        if ( nose > 0.0f && !far ) mb.roundBox( { 0.0f, floor + 0.02f, z1 - 0.03f }, { half * 0.72f, 0.09f, 0.08f }, 0.075f, Dark );
    }
    // Where the renderer puts its glows: higher on a bus than on a minibus (GameUi.cpp).
    const float lamp = height > 2.65f ? 1.02f : 0.7f;
    const float tip = style == CoachE::HIGH ? std::max( z1, front + 0.26f ) : z1;
    const Color amber{ 214, 128, 30, 255 };
    for ( float side : { -1.0f, 1.0f } )
    {
        // Each in a housing that reaches back into the bowed face.
        auto at = [&]( float x, float y, float out, bool ahead )
        {
            const float z = ahead ? ( nose > 0.0f ? tip - out : bowed( tip, bowF, x, half ) - 0.02f )
                                  : bowed( z0, -bowR, x, half ) + 0.02f;
            return Vector3{ side * x, y, z };
        };
        block( mb, d, at( half * 0.66f, lamp - 0.06f, 0.07f, true ), { 0.12f, 0.08f, 0.04f }, 0.035f, HeadCol, Mat{ 0.7f, 0.3f } );
        block( mb, d, at( half * 0.84f, lamp, 0.14f, true ), { 0.05f, 0.06f, 0.04f }, 0.035f, amber, Mat{ 0.5f, 0.3f } );
        block( mb, d, at( half * 0.62f, lamp, 0.0f, false ), { 0.09f, 0.14f, 0.04f }, 0.035f, TailCol, Mat{ 0.5f, 0.3f } );
        block( mb, d, at( half * 0.84f, lamp, 0.0f, false ), { 0.045f, 0.1f, 0.04f }, 0.035f, amber, Mat{ 0.5f, 0.3f } );
    }
    // Wheels, under the body's sides and a little proud of them.
    const float zf = nose > 0.6f ? front + nose * 0.3f : front - wheel - 0.35f;
    const float zr = z0 + wheel + ( length > 6.0f ? 1.3f : 0.4f );
    for ( float z : { zf, zr } )
        for ( float side : { -1.0f, 1.0f } )
        {
            const float wide = z < 0.0f && length > 6.0f ? 0.36f : 0.27f;   // the rear pair is doubled
            bigWheel( mb, { side * ( half + 0.03f - wide * 0.5f ), wheel, z }, wheel, Hub, wide, d );
            wheelWell( mb, { side * half, wheel, z }, wheel, paintShade( paint, 0.8f ), d );
        }
    if ( far ) return;
    // Mirrors at the front corners, the door on the kerb side, the grille and the rear window's frame.
    for ( float side : { -1.0f, 1.0f } )
    {
        wingMirror( mb, { side * ( half - 0.1f ), belt + 0.34f, front - 0.3f }, { side * ( half + 0.18f ), belt + 0.22f, front - 0.08f }, d );
    }
    const float kerb = leftHand ? 1.0f : -1.0f, x = kerb * ( half + 0.012f );
    const float door = front - ( nose > 0.0f ? 0.6f : 0.55f );
    const float gy = ( belt + eave ) * 0.5f, gh = ( eave - belt ) * 0.5f;
    mb.box( { x, ( floor + belt ) * 0.5f, door }, { 0.006f, ( belt - floor ) * 0.5f - 0.04f, 0.4f }, paintShade( paint, 0.78f ),
            Paint );
    mb.box( { x - kerb * 0.02f, gy - 0.04f, door }, { 0.007f, gh - 0.04f, 0.34f }, Window, Glass );
    for ( float dz : { -0.4f, 0.0f, 0.4f } )
        mb.box( { x + kerb * 0.01f, ( floor + eave ) * 0.5f, door + dz }, { 0.008f, ( eave - floor ) * 0.5f - 0.04f, 0.025f },
                Dark );
    if ( nose <= 0.0f )
        mb.roundBox( { 0.0f, floor + 0.3f, z1 - 0.02f }, { half * 0.34f, 0.09f, 0.03f }, 0.028f, Dark, Chrome );
}

LoadE loadKind( const std::string &word )
{
    return word == "box"       ? LoadE::BOX
           : word == "basket"  ? LoadE::BASKET
           : word == "crate"   ? LoadE::CRATE
           : word == "flowers" ? LoadE::FLOWERS
                               : LoadE::NONE;
}

void buildLoad( MeshBuilder &mb, LoadE load, Vector3 at )
{
    auto box = [&]( float x, float y, float z, float hx, float hy, float hz, Color col )
    { mb.box( { at.x + x, at.y + y, at.z + z }, { hx, hy, hz }, col ); };
    switch ( load )
    {
    case LoadE::BOX:
        box( 0, 0.2f, 0, 0.23f, 0.2f, 0.21f, rgb( 242, 194, 30 ) );
        box( 0, 0.415f, 0, 0.24f, 0.022f, 0.22f, rgb( 40, 40, 44 ) );
        break;
    case LoadE::BASKET:
        box( 0, 0.12f, 0, 0.27f, 0.12f, 0.22f, rgb( 168, 124, 70 ) );
        box( 0, 0.25f, 0, 0.29f, 0.022f, 0.24f, rgb( 132, 94, 52 ) );
        mb.ball( { at.x, at.y + 0.28f, at.z }, { 0.24f, 0.13f, 0.19f }, rgb( 98, 148, 66 ), 0 );
        break;
    case LoadE::CRATE:
        for ( int k = 0; k < 3; ++k )
        {
            const float y = 0.09f + 0.19f * static_cast<float>( k );
            box( 0, y, 0, 0.26f, 0.082f, 0.2f, k == 1 ? rgb( 60, 110, 170 ) : rgb( 190, 60, 44 ) );
            box( 0, y, 0, 0.264f, 0.022f, 0.204f, rgb( 40, 40, 44 ) );
        }
        break;
    case LoadE::FLOWERS:
    {
        box( 0, 0.07f, 0, 0.26f, 0.07f, 0.2f, rgb( 90, 100, 80 ) );
        const Color bloom[5] = { rgb( 214, 80, 130 ), rgb( 236, 200, 50 ), rgb( 240, 240, 232 ), rgb( 200, 50, 44 ),
                                 rgb( 232, 130, 40 ) };
        for ( int k = 0; k < 5; ++k )
        {
            const float x = -0.2f + 0.1f * static_cast<float>( k ), z = k % 2 ? 0.08f : -0.08f;
            box( x, 0.2f, z, 0.012f, 0.1f, 0.012f, rgb( 70, 130, 56 ) );
            mb.ball( { at.x + x, at.y + 0.34f, at.z + z }, { 0.1f, 0.09f, 0.1f }, bloom[k], 0 );
        }
        break;
    }
    case LoadE::NONE: break;
    }
}

void buildSpokedWheel( MeshBuilder &mb, Vector3 at, float r, Color col, CarDetailE detail )
{
    spokedWheel( mb, at, r, col, detail );
}

void buildSemi( MeshBuilder &mb, Color cab, Color trailer, CarDetailE d )
{
    buildCabShell( mb, { 0.0f, 1.87f, 3.87f }, { 1.22f, 1.15f, 1.05f }, 1.96f, 2.78f, 0.2f, 1, 3.6f, cab, d );
    for ( float side : { -1.0f, 1.0f } )
    {
        wingMirror( mb, { side * 1.15f, 2.1f, 4.6f }, { side * 1.4f, 2.2f, 4.75f }, d );
        if ( d == CarDetailE::FAR ) continue;
        mb.limb( { side * 0.9f, 0.7f, 1.6f }, { side * 0.9f, 0.7f, 2.75f }, 0.28f, 0.28f, 18, Color{ 190, 192, 198, 255 }, Chrome, 0 );
        mb.limb( { side * 0.55f, 0.62f, 0.7f }, { side * 0.55f, 0.62f, 1.3f }, 0.13f, 0.13f, 12, Dark, Chrome, 1 );
    }
    block( mb, d, Vector3{ 0, 0.66f, 3.9f }, Vector3{ 1.22f, 0.14f, 1.1f }, 0.09f, Dark );
    block( mb, d, Vector3{ 0, 1.45f, 4.92f }, Vector3{ 0.7f, 0.28f, 0.03f }, 0.025f, Dark, Chrome );
    block( mb, d, Vector3{ 0, 2.25f, -1.25f }, Vector3{ 1.25f, 1.65f, 3.75f }, 0.14f, trailer, {},
           d == CarDetailE::FAR ? 1 : 2 );
    block( mb, d, Vector3{ 0, 0.55f, -1.25f }, Vector3{ 1.0f, 0.12f, 3.6f }, 0.05f, Dark );
    for ( float z : { 3.6f, -2.8f, -4.0f } )
        for ( float side : { -1.0f, 1.0f } )
            bigWheel( mb, Vector3{ side * 1.015f, 0.48f, z }, 0.48f, Hub, 0.36f, d );
    fenders( mb, 1.18f, 0.48f, 3.6f, cab, d );
    for ( float z : { -2.8f, -4.0f } ) fenders( mb, 1.18f, 0.48f, z, Dark, d );
    for ( float side : { -1.0f, 1.0f } )
    {
        block( mb, d, Vector3{ side * 0.92f, 0.92f, -5.0f }, Vector3{ 0.22f, 0.12f, 0.02f }, 0.015f, TailCol,
               Mat{ 1.0f, 0.0f } );
        block( mb, d, Vector3{ side * 0.82f, 1.02f, 4.9f }, Vector3{ 0.22f, 0.12f, 0.025f }, 0.02f, HeadCol,
               Mat{ 1.0f, 0.0f } );
    }
    if ( d == CarDetailE::NEAR ) fitSignals( mb, 10.0f, 2.5f, 1.05f );
}

std::vector<VehicleSpec> regionalVehicles( bool second )
{
    std::vector<VehicleSpec> out;
    auto add = [&]( const char *name, std::function<void( MeshBuilder &, CarDetailE )> build, float length, float width,
                    uint32_t fleets, uint8_t where, float pace, bool truck )
    {
        const float height = truck ? 1.05f : 0.7f;
        auto        lit = [inner = std::move( build ), length, width, height]( MeshBuilder &mb, CarDetailE d )
        {
            inner( mb, d );
            if ( d == CarDetailE::NEAR ) fitSignals( mb, length, width, height );
        };
        out.push_back( { name, lit, length, width, fleets, where, pace, truck } );
    };
    if ( !second )
    {
        add(
            "yellow cab",
            []( MeshBuilder &mb, CarDetailE d )
            {
                buildCar( mb, saloonShape(), rgb( 250, 196, 18 ), d );
                block( mb, d, Vector3{ 0, 1.53f, -0.3f }, Vector3{ 0.32f, 0.1f, 0.12f }, 0.06f, rgb( 250, 250, 240 ),
                       Mat{ 0.6f, 0.0f } );
                for ( float side : { -1.0f, 1.0f } )
                    block( mb, d, Vector3{ side * 0.9f, 0.62f, 0.0f }, Vector3{ 0.012f, 0.06f, 1.05f }, 0.01f,
                           rgb( 20, 20, 20 ) );
            },
            4.6f, 1.78f, bit( FleetE::NORTH_AMERICA ), 1, 1.0f, false );
        for ( int v = 0; v < 2; ++v )
            add(
                v ? "chicken bus" : "school bus", [v]( MeshBuilder &mb, CarDetailE d ) { schoolBus( mb, v != 0, d ); },
                10.85f, 2.4f, v ? bit( FleetE::LATIN ) : bit( FleetE::NORTH_AMERICA ), v ? 2 : 0, 0.8f, true );
        const Color pickups[4] = { rgb( 180, 30, 30 ), rgb( 236, 236, 232 ), rgb( 150, 154, 160 ), rgb( 36, 40, 48 ) };
        for ( Color c : pickups )
            add(
                "pickup", [c]( MeshBuilder &mb, CarDetailE d ) { pickup( mb, c, d ); }, 5.08f, 1.95f,
                bit( FleetE::NORTH_AMERICA ) | bit( FleetE::LATIN ) | bit( FleetE::AFRICA ) | bit( FleetE::ARABIA ) |
                    bit( FleetE::OCEANIA ) | bit( FleetE::ISLANDS ),
                2, 1.0f, false );
        for ( int v = 0; v < 2; ++v )
            add(
                v ? "road train" : "long-nose rig", [v]( MeshBuilder &mb, CarDetailE d ) { bigRig( mb, v != 0, d ); },
                v ? TrainLength : RigLength, 2.5f, v ? bit( FleetE::OCEANIA ) : bit( FleetE::NORTH_AMERICA ), 2, v ? 0.85f : 0.9f,
                true );
        add(
            "black cab",
            []( MeshBuilder &mb, CarDetailE d )
            {
                CarShape cab = saloonShape();
                for ( CabinStation &c : cab.m_cabin ) c.m_yT += 0.15f;
                buildCar( mb, cab, rgb( 18, 18, 22 ), d );
                block( mb, d, Vector3{ 0, 1.69f, -0.2f }, Vector3{ 0.25f, 0.08f, 0.1f }, 0.05f, rgb( 255, 190, 40 ),
                       Mat{ 0.8f, 0.0f } );
            },
            4.6f, 1.78f, bit( FleetE::BRITISH ), 1, 1.0f, false );
        add(
            "double-decker", []( MeshBuilder &mb, CarDetailE d ) { doubleDecker( mb, d ); }, 10.9f, 2.5f,
            bit( FleetE::BRITISH ), 0, 0.8f, true );
        const Color beetles[3] = { rgb( 60, 160, 70 ), rgb( 236, 236, 228 ), rgb( 70, 130, 200 ) };
        for ( int v = 0; v < 3; ++v )
        {
            const Color c = beetles[v];
            add(
                "beetle", [c]( MeshBuilder &mb, CarDetailE d ) { buildCar( mb, beetleShape(), c, d ); }, 4.0f, 1.6f,
                bit( FleetE::LATIN ) | ( v == 2 ? bit( FleetE::EUROPE ) : 0u ), 0, 0.85f, false );
        }
        const Color minibuses[3] = { rgb( 250, 210, 30 ), rgb( 40, 160, 120 ), rgb( 230, 70, 140 ) };
        for ( int v = 0; v < 3; ++v )
        {
            const Color c = minibuses[v], stripe = scaleColor( minibuses[( v + 1 ) % 3], 0.9f );
            add(
                "minibus",
                [c, stripe]( MeshBuilder &mb, CarDetailE d )
                {
                    buildCar( mb, vanShape(), c, d );
                    for ( float side : { -1.0f, 1.0f } )
                        for ( int k = 0; k < 3; ++k )
                            mb.box( Vector3{ side * 0.955f, 0.84f + 0.1f * static_cast<float>( k ), 0.0f },
                                    Vector3{ 0.01f, 0.033f, 1.9f }, k == 1 ? rgb( 250, 250, 250 ) : stripe );
                    block( mb, d, Vector3{ 0, 2.15f, -0.4f }, Vector3{ 0.8f, 0.07f, 1.2f }, 0.06f, rgb( 60, 60, 64 ) );
                },
                4.9f, 1.9f,
                v == 0   ? bit( FleetE::EASTERN ) | bit( FleetE::AFRICA )
                : v == 1 ? bit( FleetE::AFRICA ) | bit( FleetE::SOUTHEAST_ASIA )
                         : bit( FleetE::ISLANDS ) | bit( FleetE::LATIN ),
                0, 0.95f, false );
        }
        const Color rickshaws[3] = { rgb( 250, 200, 20 ), rgb( 40, 140, 70 ), rgb( 30, 100, 200 ) };
        for ( int v = 0; v < 3; ++v )
        {
            const Color c = rickshaws[v], hood = v == 0 ? rgb( 40, 140, 70 ) : rgb( 30, 30, 34 );
            add(
                "tuk-tuk", [c, hood]( MeshBuilder &mb, CarDetailE d ) { tukTuk( mb, c, hood, d ); }, 2.6f, 1.4f,
                bit( FleetE::SOUTH_ASIA ) | bit( FleetE::SOUTHEAST_ASIA ), 0, 0.55f, false );
        }
        add(
            "decorated truck", []( MeshBuilder &mb, CarDetailE d ) { decoratedTruck( mb, d ); }, 8.0f, 2.5f,
            bit( FleetE::SOUTH_ASIA ), 0, 0.75f, true );
        return out;
    }
    add(
        "jeepney", []( MeshBuilder &mb, CarDetailE d ) { jeepney( mb, d ); }, 7.06f, 2.0f, bit( FleetE::SOUTHEAST_ASIA ),
        0, 0.85f, false );
    add(
        "kei truck", []( MeshBuilder &mb, CarDetailE d ) { keiTruck( mb, d ); }, 3.62f, 1.48f, bit( FleetE::EAST_ASIA ),
        0, 0.85f, false );
    add(
        "land cruiser",
        []( MeshBuilder &mb, CarDetailE d )
        {
            buildCar( mb, vanShape(), rgb( 242, 242, 238 ), d );
            block( mb, d, Vector3{ 0, 2.13f, -0.2f }, Vector3{ 0.85f, 0.05f, 1.3f }, 0.04f, rgb( 60, 60, 64 ) );
            // The spare wheel on the back door.
            mb.limb( Vector3{ 0, 1.1f, -2.44f }, Vector3{ 0, 1.1f, -2.6f }, 0.34f, 0.32f, d == CarDetailE::FAR ? 8 : 16,
                     rgb( 34, 34, 36 ), {}, 0 );
            mb.ball( Vector3{ 0, 1.1f, -2.6f }, Vector3{ 0.17f, 0.17f, 0.04f }, rgb( 200, 200, 204 ), 1, Chrome );
        },
        4.9f, 1.9f, bit( FleetE::ARABIA ) | bit( FleetE::AFRICA ), 0, 1.05f, false );
    const Color ladas[3] = { rgb( 200, 190, 160 ), rgb( 150, 40, 40 ), rgb( 70, 110, 90 ) };
    for ( Color c : ladas )
        add(
            "eastern saloon",
            [c]( MeshBuilder &mb, CarDetailE d )
            {
                CarShape box = saloonShape();
                for ( Station &s : box.m_body ) s.m_hw *= 0.94f;
                box.m_body.front().m_yt = box.m_body.back().m_yt = 0.86f;
                box.m_head = box.m_tail = LampE::ROUND;
                buildCar( mb, box, c, d );
            },
            4.6f, 1.62f, bit( FleetE::EASTERN ), 0, 0.85f, false );
    // The tractors: one for every form and paint of data/machines.txt, so that the one on the road is the one the fields
    // round it would have (Tractors.h, tractorFor()); and each with a loaded trailer for harvest time.
    using Build = std::function<void( MeshBuilder &, CarDetailE )>;
    // How long a tractor is with what it draws depends on its form: measured on the form from afar (which carries no
    // lamps), and built about the middle of that.
    auto measured = [&]( const char *name, Build build, float width, float pace )
    {
        MeshBuilder far;
        build( far, CarDetailE::FAR );
        Vector3 lo{}, hi{};
        far.bounds( lo, hi );
        const float shift = -0.5f * ( lo.z + hi.z );
        add(
            name,
            [build, shift]( MeshBuilder &mb, CarDetailE d )
            {
                MeshBuilder whole;
                build( whole, d );
                mb.append( whole, Vector3{ 0.0f, 0.0f, shift }, 0.0f, 1.0f );
            },
            hi.z - lo.z + 0.1f, width, 0u, 2, pace, false );
    };
    for ( const TractorPick &t : everyTractor() )
    {
        if ( t.m_form == TractorE::CRAWLER ) continue;   // tracks stay off the road
        const bool  walking = t.m_form == TractorE::WALKING;
        const float width = walking ? 2.0f : t.m_form == TractorE::PRAIRIE ? 2.9f : 2.3f;
        measured(
            "tractor",
            [t, walking]( MeshBuilder &mb, CarDetailE d )
            {
                buildTractor( mb, t.m_form, t.m_paint, d, true, 11u + static_cast<uint64_t>( t.m_form ) );
                if ( walking ) buildTrailer( mb, -1.5f, rgb( 70, 110, 90 ), rgb( 198, 170, 92 ), 0.35f, d );
            },
            width, walking ? 0.2f : 0.36f );
        out.back().m_tractor = static_cast<int8_t>( t.m_form );
        out.back().m_paint = t.m_paint;
        if ( walking ) continue;
        measured(
            "harvest tractor",
            [t]( MeshBuilder &mb, CarDetailE d )
            {
                buildTractor( mb, t.m_form, t.m_paint, d, true, 41u );
                buildTrailer( mb, tractorHitch( t.m_form ) + 0.2f, rgb( 90, 94, 100 ), rgb( 204, 168, 80 ), 0.6f, d );
            },
            width, 0.32f );
        out.back().m_tractor = static_cast<int8_t>( t.m_form );
        out.back().m_paint = t.m_paint;
    }
    for ( int v = 0; v < 2; ++v )
        add(
            "camper van",
            [v]( MeshBuilder &mb, CarDetailE d )
            {
                Dress dress;
                dress.m_cabin = rgb( 244, 242, 234 );
                CarShape camper = vanShape();
                camper.m_head = LampE::ROUND;
                camper.m_grille = 0.2f;
                buildCar( mb, camper, v ? rgb( 230, 120, 40 ) : rgb( 70, 150, 190 ), d, dress );
                block( mb, d, Vector3{ 0, 2.17f, -0.6f }, Vector3{ 0.8f, 0.11f, 1.4f }, 0.1f, rgb( 244, 242, 234 ) );
            },
            4.9f, 1.9f, bit( FleetE::EUROPE ) | bit( FleetE::OCEANIA ), 2, 0.9f, false );
    return out;
}

namespace
{

}   // namespace

Vector3 astride( Vector3 p, int limb, float lean )
{
    // The heights of the figure's joints (People.cpp), and the seated pose.
    constexpr float HipY = 0.90f, KneeY = 0.43f, ShoulderY = 1.41f, ElbowY = 1.12f;
    constexpr float Drop = 0.05f, Back = 0.22f, Thigh = 80.0f * DEG2RAD,
                    Knee = 72.0f * DEG2RAD, Arm = 66.0f * DEG2RAD, Elbow = 14.0f * DEG2RAD;
    auto turn = []( Vector3 q, float y0, float a )
    {
        const float y = q.y - y0, c = std::cos( a ), sn = std::sin( a );
        return Vector3{ q.x, y0 + y * c - q.z * sn, y * sn + q.z * c };
    };
    if ( limb == 0 || limb == 1 || limb == 4 || limb == 5 )
    {
        // A share of the bend close to the joint: a soft curve, no corner.
        const float knee = clampf( ( KneeY + 0.045f - p.y ) / 0.09f, 0.0f, 1.0f );
        if ( knee > 0.0f ) p = turn( p, KneeY, Knee * knee );
        p = turn( p, HipY, -Thigh );
    }
    else if ( limb == 2 || limb == 3 )
    {
        const float elbow = clampf( ( ElbowY + 0.045f - p.y ) / 0.09f, 0.0f, 1.0f );
        if ( elbow > 0.0f ) p = turn( p, ElbowY, -Elbow * elbow );
        p = turn( turn( p, ShoulderY, -Arm ), HipY, lean );
    }
    else if ( p.y > HipY )
        p = turn( p, HipY, lean );
    p.y -= Drop;
    p.z -= Back;
    return p;
}

void seatRider( MeshBuilder &mb, const Look &look, Color helmet, Vector3 shift, float lean, float spread,
                CarDetailE detail )
{
    const bool  far = detail == CarDetailE::FAR;
    MeshBuilder figure;
    buildFigure( look, figure, far ? FigureDetailE::FAR : FigureDetailE::BAKED );
    mb.appendPosed( figure,
                    [&]( Vector3 p, int limb, float )
                    {   // The legs go round a motorcycle's tank and engine.
                        if ( limb == 0 || limb == 1 || limb == 4 || limb == 5 ) p.x *= spread;
                        return astride( p, limb, lean );
                    },
                    shift, 0.0f, 1.0f );
    if ( helmet.a == 0 ) return;
    // The helmet where the head went, and its visor.
    const Vector3 head = Vector3Add( astride( Vector3{ 0.0f, 1.675f, 0.0f }, -1, lean ), shift );
    mb.ball( { head.x, head.y + 0.015f, head.z - 0.005f }, { 0.14f, 0.14f, 0.155f }, helmet, far ? 0 : 1,
             Mat{ 0.0f, 0.55f } );
    if ( !far )
        mb.ball( { head.x, head.y, head.z + 0.1f }, { 0.11f, 0.055f, 0.07f }, rgb( 24, 30, 42 ), 1, Mat{ 0.0f, 0.95f } );
}

void fitSignals( MeshBuilder &mb, float length, float width, float height )
{
    const float l = length * 0.5f;
    struct Point
    {
        Vector3 m_at;     ///< where the renderer puts its glow
        Color   m_col;    ///< what the lamp there looks like unlit
        float   m_half;   ///< half its width
    };
    std::vector<Point> points;
    for ( float side : { -1.0f, 1.0f } )
    {
        const Color red{ 190, 30, 26, 255 }, amber{ 214, 128, 30, 255 }, white{ 232, 230, 220, 255 };
        points.push_back( { { side * width * 0.32f, height, -l - 0.02f }, red, 0.07f } );
        points.push_back( { { side * width * 0.44f, height, -l - 0.02f }, amber, 0.045f } );
        points.push_back( { { side * width * 0.44f, height, l + 0.02f }, amber, 0.045f } );
        points.push_back( { { side * width * 0.34f, height - 0.05f, l + 0.03f }, white, 0.075f } );
    }
    const Color board{ 40, 40, 46, 255 };
    points.push_back( { { 0.0f, 0.5f, -l - 0.02f }, board, 0.19f } );
    points.push_back( { { 0.0f, 0.42f, l + 0.02f }, board, 0.19f } );
    // How far in from a point, towards the middle, the vehicle's surface lies (below 0: nowhere).
    const size_t body = mb.positions().size();
    auto         depth = [&]( Vector3 from )
    {
        const std::vector<float> &v = mb.positions();
        const Ray                 ray{ from, { 0.0f, 0.0f, from.z < 0.0f ? 1.0f : -1.0f } };
        float                     best = -1.0f;
        for ( size_t t = 0; t + 8 < body; t += 9 )
        {
            const RayCollision c = GetRayCollisionTriangle( ray, { v[t], v[t + 1], v[t + 2] },
                                                            { v[t + 3], v[t + 4], v[t + 5] },
                                                            { v[t + 6], v[t + 7], v[t + 8] } );
            if ( c.hit && ( best < 0.0f || c.distance < best ) ) best = c.distance;
        }
        return best;
    };
    for ( const Point &p : points )
    {
        const float out = p.m_at.z < 0.0f ? -1.0f : 1.0f;
        float       d = depth( p.m_at ), x = p.m_at.x;
        if ( d >= 0.0f && d <= 0.05f ) continue;
        // Nothing just behind: a lamp on a housing that reaches back to the surface, on an arm where even that is not
        // there (a tractor's, a long nose's).
        if ( d < 0.0f )
            for ( float in : { 0.75f, 0.5f, 0.25f, 0.0f } )
            {
                x = p.m_at.x * in;
                d = depth( { x, p.m_at.y, p.m_at.z } );
                if ( d >= 0.0f ) break;
            }
        float up = 0.0f;
        if ( d < 0.0f )   // hung on a strut from whatever is above
            for ( float above : { 0.2f, 0.4f, 0.7f, 1.0f, 1.5f } )
            {
                d = depth( { x, p.m_at.y + above, p.m_at.z } );
                up = above;
                if ( d >= 0.0f ) break;
            }
        if ( d < 0.0f ) continue;
        if ( up > 0.0f )
        {
            const float z = p.m_at.z - out * ( d + 0.02f );
            mb.box( { x, p.m_at.y + up * 0.5f, z }, { 0.025f, up * 0.5f, 0.025f }, board );
        }
        const float face = p.m_at.z - out * 0.015f, back = p.m_at.z - out * ( d + 0.02f );
        if ( x != p.m_at.x )
            mb.box( { ( x + p.m_at.x ) * 0.5f, p.m_at.y, back + out * 0.04f },
                    { std::abs( p.m_at.x - x ) * 0.5f, 0.022f, 0.025f }, board );
        const float deep = x != p.m_at.x ? 0.09f : std::abs( face - back );
        mb.roundBox( { p.m_at.x, p.m_at.y, face - out * deep * 0.5f }, { p.m_half, 0.05f, deep * 0.5f },
                     std::min( 0.03f, deep * 0.45f ), board, Mat{ 0.0f, 0.4f } );
        mb.box( { p.m_at.x, p.m_at.y, p.m_at.z - out * 0.012f }, { p.m_half * 0.85f, 0.038f, 0.004f }, p.m_col,
                Mat{ 0.0f, 0.75f } );
    }
}

ScooterRider scooterRider( int which )
{
    switch ( which )
    {
    case 0: return { rgb( 240, 240, 236 ), rgb( 30, 30, 34 ), true };
    case 1: return { rgb( 60, 90, 140 ), rgb( 230, 230, 230 ), false };
    default: return { rgb( 200, 80, 40 ), rgb( 40, 90, 60 ), true };
    }
}

void buildScooter( MeshBuilder &mb, Color paint, CarDetailE detail, int rider )
{
    const bool  far = detail == CarDetailE::FAR;
    const bool  parked = detail == CarDetailE::PARKED;
    const Color dark = rgb( 40, 40, 44 ), seatCol = rgb( 34, 30, 30 ), silver = rgb( 170, 172, 178 );
    const Mat   gloss{ 0.0f, 0.55f }, matt{ 0.0f, 0.05f }, chrome{ 0.0f, 0.75f };
    for ( float z : { 0.68f, -0.66f } )
        placeWheel( mb, Vector3{ 0.0f, 0.25f, z }, 0.25f, silver, far ? 0 : 1, 0.11f, 5,
                    far ? 12 : 18 );
    auto soft = [&]( Vector3 at, Vector3 half, float bevel, Color col, Mat mat )
    {
        if ( far )
            mb.box( at, half, col, mat );
        else
            mb.roundBox( at, half, bevel, col, mat );
    };
    // A shell of cross-sections along z: z, half width, bottom, top.
    auto shell = [&]( std::initializer_list<Station> parts, Color col, Mat mat )
    {
        const int                         n = far ? 8 : 10;
        std::vector<std::vector<Vector3>> rings;
        for ( const Station &q : parts )
        {
            std::vector<Vector3> ring;
            for ( int i = 0; i < n; ++i )
            {
                const float a = Tau * ( static_cast<float>( i ) + 0.5f ) / static_cast<float>( n );
                const float cs = std::cos( a ), sn = std::sin( a );
                ring.push_back( Vector3{ q.m_hw * std::copysign( std::pow( std::abs( cs ), 0.65f ), cs ),
                                         ( q.m_yb + q.m_yt ) * 0.5f +
                                             ( q.m_yt - q.m_yb ) * 0.5f * std::copysign( std::pow( std::abs( sn ), 0.65f ), sn ),
                                         q.m_z } );
            }
            rings.push_back( std::move( ring ) );
        }
        mb.loft( rings, col, mat, 55.0f );
    };
    // The leg shield, curved: its edges swept back, painted in front and dark behind.
    {
        const Vector3 up[4] = { { 0.17f, 0.27f, 0.46f }, { 0.22f, 0.50f, 0.56f }, { 0.20f, 0.78f, 0.55f },
                                { 0.11f, 1.03f, 0.50f } };   // half width, height, z
        const int     rows = far ? 3 : 4, cols = far ? 2 : 5;
        for ( int face = 0; face < 2; ++face )
        {
            const size_t first = mb.vertexCount();
            auto         p = [&]( int r, int k )
            {
                const Vector3 &q = up[far && r == 2 ? 3 : r];
                const float    u = 2.0f * static_cast<float>( k ) / static_cast<float>( cols ) - 1.0f;
                return Vector3{ u * q.x, q.y, q.z - 0.13f * u * u - ( face ? 0.035f : 0.0f ) };
            };
            for ( int r = 0; r + 1 < rows; ++r )
                for ( int k = 0; k < cols; ++k )
                    mb.quad( p( r, k ), p( r, k + 1 ), p( r + 1, k + 1 ), p( r + 1, k ), face ? dark : paint,
                             face ? matt : gloss );
            mb.smoothNormals( first, 60.0f );
        }
    }
    // The footboard between the shield and the seat.
    soft( { 0.0f, 0.29f, 0.14f }, { 0.17f, 0.035f, 0.34f }, 0.025f, paint, gloss );
    if ( !far ) mb.box( { 0.0f, 0.33f, 0.12f }, { 0.13f, 0.006f, 0.28f }, dark, matt );
    // The rounded body under the seat and over the rear wheel, and the seat on it.
    if ( far )
        shell( { { -0.93f, 0.09f, 0.58f, 0.74f }, { -0.45f, 0.21f, 0.36f, 0.76f }, { -0.06f, 0.15f, 0.28f, 0.66f } },
               paint, gloss );
    else
        shell( { { -0.94f, 0.07f, 0.62f, 0.73f },
                 { -0.82f, 0.15f, 0.52f, 0.77f },
                 { -0.55f, 0.21f, 0.40f, 0.77f },
                 { -0.30f, 0.21f, 0.30f, 0.75f },
                 { -0.12f, 0.19f, 0.28f, 0.72f },
                 { -0.03f, 0.13f, 0.30f, 0.60f } },
               paint, gloss );
    if ( far )
        mb.box( { 0.0f, 0.79f, -0.36f }, { 0.11f, 0.045f, 0.32f }, seatCol, matt );
    else
        shell( { { -0.68f, 0.08f, 0.75f, 0.82f }, { -0.45f, 0.13f, 0.74f, 0.85f }, { -0.22f, 0.11f, 0.73f, 0.82f },
                 { -0.04f, 0.06f, 0.71f, 0.79f } },
               seatCol, matt );
    // The front mudguard over its wheel.
    {
        const size_t first = mb.vertexCount();
        const int    n = far ? 2 : parked ? 3 : 6;
        for ( int i = 0; i < n; ++i )
        {
            auto p = [&]( int j, float x, float rad )
            {
                const float a = ( 28.0f + 124.0f * static_cast<float>( j ) / static_cast<float>( n ) ) * DEG2RAD;
                return Vector3{ x, 0.25f + std::sin( a ) * rad, 0.68f + std::cos( a ) * rad };
            };
            mb.quad( p( i, -0.085f, 0.275f ), p( i, 0.0f, 0.31f ), p( i + 1, 0.0f, 0.31f ), p( i + 1, -0.085f, 0.275f ),
                     paint, gloss );
            mb.quad( p( i, 0.0f, 0.31f ), p( i, 0.085f, 0.275f ), p( i + 1, 0.085f, 0.275f ), p( i + 1, 0.0f, 0.31f ),
                     paint, gloss );
        }
        mb.smoothNormals( first, 60.0f );
    }
    // Fork, steering column, the headset with its round headlight, the handlebar.
    if ( !far && !parked )
    {
        for ( float side : { -1.0f, 1.0f } )
            mb.limb( { side * 0.08f, 0.25f, 0.68f }, { side * 0.06f, 0.62f, 0.56f }, 0.022f, 0.028f, 6, silver, chrome, 0 );
        mb.limb( { 0.0f, 0.55f, 0.55f }, { 0.0f, 1.08f, 0.46f }, 0.05f, 0.045f, 8, paint, gloss, 0 );
        mb.ball( { 0.0f, 1.09f, 0.47f }, { 0.12f, 0.085f, 0.11f }, paint, 1, gloss );
        mb.limb( { -0.30f, 1.09f, 0.43f }, { 0.30f, 1.09f, 0.43f }, 0.018f, 0.018f, 6, dark, matt, 0 );
        for ( float side : { -1.0f, 1.0f } )
        {
            mb.limb( { side * 0.23f, 1.09f, 0.43f }, { side * 0.33f, 1.09f, 0.43f }, 0.028f, 0.028f, 6, seatCol, matt, 0 );
            mb.limb( { side * 0.2f, 1.1f, 0.44f }, { side * 0.33f, 1.27f, 0.45f }, 0.009f, 0.009f, 4, dark, matt, 0 );
            mb.ball( { side * 0.345f, 1.29f, 0.45f }, { 0.055f, 0.038f, 0.018f }, paint, 0, gloss );
            mb.box( { side * 0.345f, 1.29f, 0.43f }, { 0.04f, 0.026f, 0.003f }, silver, chrome );
        }
        // The exhaust and the rear spring.
        mb.limb( { 0.15f, 0.27f, -0.3f }, { 0.17f, 0.3f, -0.86f }, 0.035f, 0.05f, 8, silver, chrome, 0 );
    }
    else
    {   // A column and a bar are enough where it stands far off or among many.
        mb.box( { 0.0f, 0.8f, 0.5f }, { 0.04f, 0.28f, 0.04f }, paint, gloss );
        mb.box( { 0.0f, 1.09f, 0.45f }, { 0.31f, 0.025f, 0.03f }, dark, matt );
    }
    // Headlight, the tail's lamp bar with the brake lamps at its ends and the indicators outside them.
    if ( far || parked )
        mb.box( { 0.0f, 1.08f, 0.56f }, { 0.07f, 0.055f, 0.02f }, rgb( 255, 246, 224 ), Mat{ 0.7f, 0.3f } );
    else
        mb.ball( { 0.0f, 1.085f, 0.565f }, { 0.075f, 0.062f, 0.03f }, rgb( 255, 246, 224 ), 1, Mat{ 0.7f, 0.3f } );
    // One tail lamp and the indicators, close to the body.
    {
        const Vector3 t = ScooterTailLamp;
        mb.box( { t.x, t.y, t.z + 0.012f }, { 0.055f, 0.035f, 0.012f }, rgb( 255, 24, 24 ), Mat{ 0.5f, 0.3f } );
        for ( float side : { -1.0f, 1.0f } )
            for ( const Vector3 &at : { ScooterTurnRear, ScooterTurnFront } )
            {
                const Color amber = rgb( 255, 160, 30 );
                if ( far || parked )
                {   // Seen from afar a little flat tile is enough, facing outwards.
                    const float z = at.z < 0.0f ? at.z : at.z + 0.01f, out = at.z < 0.0f ? -1.0f : 1.0f;
                    mb.quad( { side * at.x - 0.025f * out, at.y - 0.022f, z }, { side * at.x + 0.025f * out, at.y - 0.022f, z },
                             { side * at.x + 0.025f * out, at.y + 0.022f, z }, { side * at.x - 0.025f * out, at.y + 0.022f, z },
                             amber, Mat{ 0.2f, 0.5f } );
                }
                else
                {
                    mb.limb( { side * 0.07f, at.y, at.z + ( at.z < 0.0f ? 0.05f : -0.05f ) }, { side * at.x, at.y, at.z },
                             0.01f, 0.01f, 3, dark, matt, 0 );
                    mb.box( { side * at.x, at.y, at.z }, { 0.028f, 0.02f, 0.022f }, amber, Mat{ 0.2f, 0.5f } );
                }
            }
    }
    // The board its number plate is screwed to, on a bracket under the tail.
    if ( !far && !parked ) mb.box( { 0.0f, 0.5f, -0.955f }, { 0.09f, 0.055f, 0.006f }, dark, matt );
    if ( !far && !parked ) mb.limb( { 0.0f, 0.5f, -0.95f }, { 0.0f, 0.62f, -0.88f }, 0.012f, 0.012f, 4, dark, matt, 0 );
    if ( rider < 0 ) return;
    const ScooterRider who = scooterRider( rider );
    LookContext        ctx;
    ctx.m_fleet = FleetE::SOUTHEAST_ASIA;
    Look look = pickLook( ctx, hash64( static_cast<uint64_t>( rider ) * 131 + 7 ) );
    look.m_female = who.m_female;
    look.m_longHair = who.m_female;
    look.m_top = rider == 1 ? TopE::JACKET : TopE::SHIRT;
    look.m_bottom = BottomE::TROUSERS;
    look.m_full = FullE::NONE;
    look.m_extras = 0;
    look.m_head = HeadE::NONE;
    look.m_style = HairE::HELMET;
    look.m_carry = CarryE::NONE;
    look.m_umbrella = false;
    look.m_topColor = who.m_shirt;
    seatRider( mb, look, who.m_helmet, Vector3{ 0, 0, 0 }, SeatLean, 1.0f, detail );
}

}   // namespace sunstreak
