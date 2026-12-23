/**
 * @file Vehicles.cpp
 * @brief The lorries, buses, pickups, rickshaws, tractors and the other regional vehicles.
 * @author Rene Weller
 */
#include "Vehicles.h"

#include "MathUtil.h"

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
    const int                         seg = detail == CarDetailE::FAR ? 1 : detail == CarDetailE::PARKED ? 2 : 3;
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
    for ( float side : { -1.0f, 1.0f } )
    {
        block( m, d, Vector3{ side * ( half - 0.26f ), y + 0.1f, front }, Vector3{ 0.15f, 0.09f, 0.025f }, 0.02f,
               HeadCol, Mat{ 0.7f, 0.3f } );
        block( m, d, Vector3{ side * ( half - 0.24f ), y + 0.1f, back }, Vector3{ 0.13f, 0.09f, 0.025f }, 0.02f,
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
    const int level = detail == CarDetailE::FAR ? 0 : 1;
    for ( float z : axles )
        for ( float side : { -1.0f, 1.0f } )
            placeWheel( m, Vector3{ side * ( half - width * 0.5f ), r, z }, r, hub, level, width );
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
    const int n = 6;
    for ( float side : { -1.0f, 1.0f } )
    {
        const size_t first = m.vertexCount();
        auto         p = [&]( int i, float rad, float x )
        {
            const float a = PI * ( 0.06f + 0.88f * static_cast<float>( i ) / n );
            return Vector3{ side * x, r + std::sin( a ) * rad, z - std::cos( a ) * rad };
        };
        const float in = half - 0.34f, out = half + 0.045f;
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
 * @brief A school bus or a painted chicken bus.
 * @param[out] mb       where the triangles go
 * @param[in]  chicken  the painted one
 * @param[in]  d        how finely
 */
void schoolBus( MeshBuilder &mb, bool chicken, CarDetailE d )
{
    const Color body = chicken ? rgb( 40, 120, 200 ) : rgb( 246, 178, 0 );
    slabs( mb,
           { { 0.55f, -5.38f, 3.8f, 1.15f, 0.2f },
             { 0.85f, -5.4f, 3.82f, 1.2f, 0.22f },
             { 1.9f, -5.4f, 3.82f, 1.2f, 0.22f },
             { 2.75f, -5.36f, 3.68f, 1.19f, 0.26f },
             { 3.0f, -5.15f, 3.42f, 1.02f, 0.4f } },
           body, d );
    // The long nose.
    slabs( mb,
           { { 0.6f, 3.7f, 5.08f, 0.95f, 0.25f },
             { 1.2f, 3.7f, 5.08f, 0.98f, 0.3f },
             { 1.45f, 3.7f, 4.98f, 0.9f, 0.34f },
             { 1.56f, 3.7f, 4.7f, 0.7f, 0.3f } },
           body, d );
    pane( mb, 0.98f, 1.92f, 3.82f, 2.68f, 3.7f );
    pane( mb, 0.9f, 1.95f, -5.4f, 2.62f, -5.38f, -1.0f );
    sideWindows( mb, 1.2f, 1.9f, 2.6f, -5.1f, 3.4f, 9 );
    block( mb, d, Vector3{ 0, 0.68f, 5.1f }, Vector3{ 1.12f, 0.12f, 0.1f }, 0.06f, Dark );
    block( mb, d, Vector3{ 0, 0.68f, -5.4f }, Vector3{ 1.18f, 0.12f, 0.09f }, 0.06f, Dark );
    for ( float side : { -1.0f, 1.0f } )
    {
        auto band = [&]( float y, float h, Color c )
        { block( mb, d, Vector3{ side * 1.205f, y, -0.8f }, Vector3{ 0.012f, h, 4.35f }, 0.01f, c ); };
        if ( chicken )
            for ( int k = 0; k < 4; ++k )
                band( 1.0f + 0.18f * static_cast<float>( k ), 0.065f,
                      k % 2    ? rgb( 250, 210, 30 )
                      : k == 0 ? rgb( 220, 40, 40 )
                               : rgb( 60, 180, 80 ) );
        else
            band( 1.45f, 0.05f, rgb( 20, 20, 20 ) );
    }
    if ( chicken ) block( mb, d, Vector3{ 0, 3.12f, -1.2f }, Vector3{ 0.85f, 0.13f, 2.6f }, 0.1f, rgb( 170, 120, 70 ) );
    fenders( mb, 1.18f, 0.5f, 3.6f, Dark, d );
    fenders( mb, 1.18f, 0.5f, -3.4f, Dark, d );
    tyres( mb, 1.18f, 0.5f, { 3.6f, -3.4f }, d );
    lights( mb, 1.1f, 0.85f, 5.08f, -5.4f, d );
}

/**
 * @brief A pickup.
 * @param[out] mb  where the triangles go
 * @param[in]  c   its paint
 * @param[in]  d   how finely
 */
void pickup( MeshBuilder &mb, Color c, CarDetailE d )
{
    // The front body with the bonnet, the cab on it, the open bed behind.
    slabs( mb,
           { { 0.45f, -0.55f, 2.42f, 0.88f, 0.2f },
             { 0.65f, -0.55f, 2.5f, 0.96f, 0.26f },
             { 1.08f, -0.55f, 2.48f, 0.96f, 0.26f },
             { 1.23f, -0.55f, 2.3f, 0.88f, 0.3f } },
           c, d );
    slabs( mb,
           { { 1.18f, -0.52f, 1.2f, 0.93f, 0.14f },
             { 1.3f, -0.52f, 1.14f, 0.92f, 0.16f },
             { 1.86f, -0.48f, 0.72f, 0.84f, 0.2f },
             { 1.97f, -0.36f, 0.56f, 0.7f, 0.22f } },
           c, d );
    pane( mb, 0.74f, 1.34f, 1.11f, 1.8f, 0.78f );
    pane( mb, 0.72f, 1.36f, -0.515f, 1.8f, -0.485f, -1.0f );
    sideWindows( mb, 0.9f, 1.34f, 1.78f, -0.35f, 0.62f, 1 );
    block( mb, d, Vector3{ 0, 0.6f, -1.4f }, Vector3{ 0.93f, 0.13f, 0.9f }, 0.05f, scaleColor( c, 0.6f ), Paint );
    for ( float side : { -1.0f, 1.0f } )
        block( mb, d, Vector3{ side * 0.91f, 0.95f, -1.42f }, Vector3{ 0.06f, 0.32f, 0.9f }, 0.045f, c, Paint );
    block( mb, d, Vector3{ 0, 0.95f, -2.28f }, Vector3{ 0.96f, 0.32f, 0.05f }, 0.04f, c, Paint );
    block( mb, d, Vector3{ 0, 0.6f, 2.5f }, Vector3{ 0.93f, 0.12f, 0.07f }, 0.05f, Dark );
    block( mb, d, Vector3{ 0, 0.55f, -2.33f }, Vector3{ 0.9f, 0.08f, 0.06f }, 0.04f, Dark );
    block( mb, d, Vector3{ 0, 0.93f, 2.48f }, Vector3{ 0.45f, 0.11f, 0.02f }, 0.015f, Dark, Chrome );
    fenders( mb, 0.98f, 0.4f, 1.6f, scaleColor( c, 0.75f ), d );
    fenders( mb, 0.98f, 0.4f, -1.4f, scaleColor( c, 0.75f ), d );
    tyres( mb, 0.98f, 0.4f, { 1.6f, -1.4f }, d );
    lights( mb, 0.95f, 0.85f, 2.49f, -2.32f, d );
}

/**
 * @brief A long-nosed rig with one trailer, or a road train with three.
 * @param[out] mb     where the triangles go
 * @param[in]  train  the road train
 * @param[in]  d      how finely
 */
void bigRig( MeshBuilder &mb, bool train, CarDetailE d )
{
    const Color cab = train ? rgb( 200, 60, 30 ) : rgb( 30, 70, 150 );
    const bool  far = d == CarDetailE::FAR;
    slabs( mb,
           { { 0.65f, 4.4f, 6.68f, 1.05f, 0.25f },
             { 1.6f, 4.4f, 6.68f, 1.08f, 0.35f },
             { 1.95f, 4.4f, 6.5f, 0.9f, 0.4f } },
           cab, d );
    slabs( mb,
           { { 0.7f, 3.15f, 4.65f, 1.2f, 0.12f },
             { 2.35f, 3.15f, 4.68f, 1.25f, 0.18f },
             { 3.05f, 3.15f, 4.48f, 1.22f, 0.25f },
             { 3.35f, 3.2f, 4.2f, 1.05f, 0.4f } },
           cab, d );
    pane( mb, 1.05f, 2.4f, 4.68f, 2.98f, 4.5f );
    sideWindows( mb, 1.25f, 2.3f, 2.95f, 3.7f, 4.4f, 1 );
    block( mb, d, Vector3{ 0, 1.2f, 6.7f }, Vector3{ 0.7f, 0.42f, 0.05f }, 0.04f, rgb( 200, 200, 204 ), Chrome );
    block( mb, d, Vector3{ 0, 0.66f, 6.72f }, Vector3{ 1.14f, 0.13f, 0.1f }, 0.07f, rgb( 200, 200, 204 ), Chrome );
    for ( float side : { -1.0f, 1.0f } )
        mb.limb( Vector3{ side * 1.12f, 1.4f, 3.05f }, Vector3{ side * 1.12f, 4.2f, 3.05f }, 0.1f, 0.1f, far ? 4 : 10,
                 rgb( 200, 200, 204 ), Chrome, 0 );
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
}

/**
 * @brief A red double-decker.
 * @param[out] mb  where the triangles go
 * @param[in]  d   how finely
 */
void doubleDecker( MeshBuilder &mb, CarDetailE d )
{
    const Color red = rgb( 200, 20, 28 );
    slabs( mb,
           { { 0.42f, -5.32f, 5.3f, 1.18f, 0.3f },
             { 0.75f, -5.4f, 5.4f, 1.25f, 0.38f },
             { 3.9f, -5.4f, 5.4f, 1.25f, 0.38f },
             { 4.2f, -5.32f, 5.3f, 1.18f, 0.45f },
             { 4.36f, -5.0f, 4.95f, 0.9f, 0.55f } },
           red, d );
    sideWindows( mb, 1.25f, 1.5f, 2.3f, -4.9f, 4.7f, 7 );
    sideWindows( mb, 1.25f, 3.0f, 3.85f, -4.9f, 4.9f, 7 );
    pane( mb, 0.95f, 1.45f, 5.4f, 2.35f, 5.4f );
    pane( mb, 0.95f, 3.0f, 5.4f, 3.82f, 5.4f );
    pane( mb, 0.8f, 3.05f, -5.4f, 3.75f, -5.4f, -1.0f );
    block( mb, d, Vector3{ 0, 2.66f, 5.41f }, Vector3{ 0.75f, 0.17f, 0.02f }, 0.015f, rgb( 20, 20, 20 ) );
    for ( float side : { -1.0f, 1.0f } )
        block( mb, d, Vector3{ side * 1.255f, 2.66f, 0.0f }, Vector3{ 0.012f, 0.07f, 4.9f }, 0.01f,
               rgb( 232, 210, 120 ) );
    fenders( mb, 1.2f, 0.52f, 3.8f, Dark, d );
    fenders( mb, 1.2f, 0.52f, -3.2f, Dark, d );
    tyres( mb, 1.28f, 0.52f, { 3.8f, -3.2f }, d );
    lights( mb, 1.1f, 0.65f, 5.38f, -5.38f, d );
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
           hood, d, Mat{ 0.0f, 0.2f } );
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
    slabs( mb,
           { { 0.6f, 2.1f, 3.85f, 1.1f, 0.2f },
             { 0.95f, 2.1f, 3.92f, 1.17f, 0.26f },
             { 2.45f, 2.1f, 3.9f, 1.16f, 0.26f },
             { 2.62f, 2.1f, 3.8f, 1.1f, 0.3f } },
           colours[0], d );
    slabs( mb,
           { { 2.6f, 2.7f, 3.9f, 1.15f, 0.3f },
             { 3.1f, 3.1f, 4.0f, 1.14f, 0.3f },
             { 3.55f, 3.35f, 3.95f, 0.95f, 0.25f },
             { 3.72f, 3.45f, 3.8f, 0.55f, 0.15f } },
           colours[1], d );
    pane( mb, 0.98f, 1.75f, 3.92f, 2.38f, 3.9f );
    sideWindows( mb, 1.16f, 1.75f, 2.35f, 2.55f, 3.45f, 1 );
    block( mb, d, Vector3{ 0, 0.75f, 3.95f }, Vector3{ 1.18f, 0.14f, 0.09f }, 0.06f, colours[2] );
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
    slabs( mb,
           { { 0.38f, 0.65f, 1.7f, 0.66f, 0.14f },
             { 0.58f, 0.65f, 1.76f, 0.73f, 0.2f },
             { 1.06f, 0.65f, 1.76f, 0.73f, 0.2f },
             { 1.62f, 0.66f, 1.56f, 0.69f, 0.22f },
             { 1.73f, 0.72f, 1.42f, 0.58f, 0.24f } },
           white, d );
    pane( mb, 0.6f, 1.12f, 1.74f, 1.58f, 1.585f );
    sideWindows( mb, 0.715f, 1.12f, 1.55f, 0.8f, 1.45f, 1 );
    block( mb, d, Vector3{ 0, 0.58f, -0.6f }, Vector3{ 0.73f, 0.09f, 1.18f }, 0.04f, bed );
    for ( float side : { -1.0f, 1.0f } )
        block( mb, d, Vector3{ side * 0.71f, 0.8f, -0.6f }, Vector3{ 0.028f, 0.15f, 1.18f }, 0.024f, bed );
    block( mb, d, Vector3{ 0, 0.8f, -1.76f }, Vector3{ 0.73f, 0.15f, 0.028f }, 0.024f, bed );
    fenders( mb, 0.72f, 0.28f, 1.2f, Dark, d );
    fenders( mb, 0.72f, 0.28f, -1.2f, Dark, d );
    tyres( mb, 0.74f, 0.28f, { 1.2f, -1.2f }, d, Hub, 0.2f );
    lights( mb, 0.7f, 0.6f, 1.745f, -1.76f, d );
}

/**
 * @brief A tractor.
 * @param[out] mb    where the triangles go
 * @param[in]  body  its paint
 * @param[in]  d     how finely
 */
void tractor( MeshBuilder &mb, Color body, CarDetailE d )
{
    const bool far = d == CarDetailE::FAR;
    slabs( mb,
           { { 0.72f, 0.0f, 1.75f, 0.34f, 0.1f },
             { 1.45f, 0.0f, 1.82f, 0.45f, 0.22f },
             { 1.6f, 0.0f, 1.72f, 0.37f, 0.24f } },
           body, d );
    slabs( mb, { { 0.75f, -1.05f, 0.1f, 0.52f, 0.12f }, { 1.25f, -1.05f, 0.1f, 0.6f, 0.14f } }, body, d );
    slabs( mb,
           { { 1.22f, -1.05f, 0.12f, 0.66f, 0.14f },
             { 2.2f, -1.07f, 0.14f, 0.71f, 0.16f },
             { 2.82f, -0.98f, 0.02f, 0.66f, 0.2f } },
           Window, d, Glass );
    slabs( mb,
           { { 2.8f, -1.12f, 0.16f, 0.76f, 0.24f },
             { 2.9f, -1.14f, 0.18f, 0.79f, 0.3f },
             { 3.02f, -0.95f, 0.0f, 0.55f, 0.35f } },
           body, d );
    for ( float side : { -1.0f, 1.0f } )
        for ( float z : { -1.02f, 0.1f } )
            mb.limb( Vector3{ side * 0.66f, 1.22f, z }, Vector3{ side * 0.67f, 2.83f, z }, 0.035f, 0.035f, far ? 4 : 6,
                     body, Paint, 0 );
    for ( float side : { -1.0f, 1.0f } )
    {
        placeWheel( mb, Vector3{ side * 0.78f, 0.8f, -0.6f }, 0.8f, rgb( 230, 190, 40 ), far ? 0 : 1, 0.44f );
        placeWheel( mb, Vector3{ side * 0.64f, 0.45f, 1.45f }, 0.45f, rgb( 230, 190, 40 ), far ? 0 : 1, 0.27f );
    }
    fenders( mb, 1.02f, 0.8f, -0.6f, body, d );
    mb.limb( Vector3{ 0.25f, 1.55f, 1.4f }, Vector3{ 0.25f, 2.6f, 1.4f }, 0.06f, 0.055f, far ? 4 : 10,
             rgb( 40, 40, 44 ), {}, 0 );
    lights( mb, 0.6f, 1.15f, 1.8f, -1.06f, d );
}

}   // namespace

void buildSemi( MeshBuilder &mb, Color cab, Color trailer, CarDetailE d )
{
    slabs( mb,
           { { 0.72f, 2.82f, 4.88f, 1.18f, 0.22f },
             { 1.9f, 2.82f, 4.92f, 1.22f, 0.28f },
             { 2.82f, 2.82f, 4.7f, 1.2f, 0.3f },
             { 3.02f, 2.88f, 4.5f, 1.05f, 0.42f } },
           cab, d );
    pane( mb, 1.02f, 2.0f, 4.9f, 2.78f, 4.72f );
    sideWindows( mb, 1.21f, 2.0f, 2.72f, 3.6f, 4.55f, 1 );
    block( mb, d, Vector3{ 0, 0.66f, 3.9f }, Vector3{ 1.22f, 0.14f, 1.1f }, 0.09f, Dark );
    block( mb, d, Vector3{ 0, 1.45f, 4.92f }, Vector3{ 0.7f, 0.28f, 0.03f }, 0.025f, Dark, Chrome );
    block( mb, d, Vector3{ 0, 2.25f, -1.25f }, Vector3{ 1.25f, 1.65f, 3.75f }, 0.14f, trailer, {},
           d == CarDetailE::FAR ? 1 : 2 );
    block( mb, d, Vector3{ 0, 0.55f, -1.25f }, Vector3{ 1.0f, 0.12f, 3.6f }, 0.05f, Dark );
    for ( float z : { 3.6f, -2.8f, -4.0f } )
        for ( float side : { -1.0f, 1.0f } )
            placeWheel( mb, Vector3{ side * 1.015f, 0.48f, z }, 0.48f, Hub, d == CarDetailE::FAR ? 0 : 1, 0.33f );
    fenders( mb, 1.18f, 0.48f, 3.6f, cab, d );
    for ( float side : { -1.0f, 1.0f } )
    {
        block( mb, d, Vector3{ side * 0.92f, 0.92f, -5.0f }, Vector3{ 0.22f, 0.12f, 0.02f }, 0.015f, TailCol,
               Mat{ 1.0f, 0.0f } );
        block( mb, d, Vector3{ side * 0.82f, 1.02f, 4.9f }, Vector3{ 0.22f, 0.12f, 0.025f }, 0.02f, HeadCol,
               Mat{ 1.0f, 0.0f } );
    }
}

std::vector<VehicleSpec> regionalVehicles( bool second )
{
    std::vector<VehicleSpec> out;
    auto add = [&]( const char *name, std::function<void( MeshBuilder &, CarDetailE )> build, float length, float width,
                    uint32_t fleets, uint8_t where, float pace, bool truck )
    { out.push_back( { name, std::move( build ), length, width, fleets, where, pace, truck } ); };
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
                10.6f, 2.4f, v ? bit( FleetE::LATIN ) : bit( FleetE::NORTH_AMERICA ), v ? 2 : 0, 0.8f, true );
        const Color pickups[4] = { rgb( 180, 30, 30 ), rgb( 236, 236, 232 ), rgb( 150, 154, 160 ), rgb( 36, 40, 48 ) };
        for ( Color c : pickups )
            add(
                "pickup", [c]( MeshBuilder &mb, CarDetailE d ) { pickup( mb, c, d ); }, 5.0f, 1.95f,
                bit( FleetE::NORTH_AMERICA ) | bit( FleetE::LATIN ) | bit( FleetE::AFRICA ) | bit( FleetE::ARABIA ) |
                    bit( FleetE::OCEANIA ) | bit( FleetE::ISLANDS ),
                2, 1.0f, false );
        for ( int v = 0; v < 2; ++v )
            add(
                v ? "road train" : "long-nose rig", [v]( MeshBuilder &mb, CarDetailE d ) { bigRig( mb, v != 0, d ); },
                v ? 36.9f : 19.8f, 2.5f, v ? bit( FleetE::OCEANIA ) : bit( FleetE::NORTH_AMERICA ), 2, v ? 0.85f : 0.9f,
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
        "jeepney", []( MeshBuilder &mb, CarDetailE d ) { jeepney( mb, d ); }, 6.6f, 2.0f, bit( FleetE::SOUTHEAST_ASIA ),
        0, 0.85f, false );
    add(
        "kei truck", []( MeshBuilder &mb, CarDetailE d ) { keiTruck( mb, d ); }, 3.4f, 1.48f, bit( FleetE::EAST_ASIA ),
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
                box.m_roundLamps = true;
                buildCar( mb, box, c, d );
            },
            4.2f, 1.62f, bit( FleetE::EASTERN ), 0, 0.85f, false );
    for ( int v = 0; v < 2; ++v )
        add(
            "tractor",
            [v]( MeshBuilder &mb, CarDetailE d ) { tractor( mb, v ? rgb( 200, 30, 30 ) : rgb( 40, 120, 50 ), d ); },
            3.6f, 2.0f, bit( FleetE::EUROPE ) | bit( FleetE::EASTERN ), 2, 0.38f, false );
    for ( int v = 0; v < 2; ++v )
        add(
            "camper van",
            [v]( MeshBuilder &mb, CarDetailE d )
            {
                Dress dress;
                dress.m_cabin = rgb( 244, 242, 234 );
                CarShape camper = vanShape();
                camper.m_roundLamps = true;
                camper.m_grille = 0.2f;
                buildCar( mb, camper, v ? rgb( 230, 120, 40 ) : rgb( 70, 150, 190 ), d, dress );
                block( mb, d, Vector3{ 0, 2.17f, -0.6f }, Vector3{ 0.8f, 0.11f, 1.4f }, 0.1f, rgb( 244, 242, 234 ) );
            },
            4.9f, 1.9f, bit( FleetE::EUROPE ) | bit( FleetE::OCEANIA ), 2, 0.9f, false );
    return out;
}

}   // namespace sunstreak
