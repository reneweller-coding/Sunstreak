/**
 * @file Riders.cpp
 * @brief The everyday two-wheelers, their riders and how many of them there are.
 * @author Rene Weller
 */
#include "Riders.h"

#include "MathUtil.h"
#include "Rng.h"
#include "Vehicles.h"

#include <algorithm>
#include <cmath>

namespace sunstreak
{

namespace
{

const Color Dark{ 40, 40, 44, 255 };       ///< frames, grips, tyres' neighbours
const Color Seat{ 34, 30, 30, 255 };       ///< seats
const Color Silver{ 170, 172, 178, 255 };  ///< rims, forks, pipes
const Color Engine{ 92, 94, 100, 255 };    ///< an engine block
const Color Head{ 255, 246, 224, 255 };    ///< headlights
const Color Tail{ 255, 24, 24, 255 };      ///< tail lights
const Color Amber{ 255, 160, 30, 255 };    ///< indicators

const Mat Gloss{ 0.0f, 0.55f };    ///< paint
const Mat Matt{ 0.0f, 0.05f };     ///< rubber and cloth
const Mat Chrome{ 0.0f, 0.75f };   ///< bright metal

/**
 * @brief Lamps, indicators on their stalks and the plate's board, where the kind's shape says.
 * @param[out] mb   where the triangles go
 * @param[in]  s    the kind
 * @param[in]  far  from afar
 */
void lamps( MeshBuilder &mb, const TwoShape &s, bool far )
{
    if ( far )
        mb.box( { s.m_head.x, s.m_head.y, s.m_head.z - 0.02f }, { 0.07f, 0.055f, 0.02f }, Head, Mat{ 0.7f, 0.3f } );
    else
        mb.ball( { s.m_head.x, s.m_head.y, s.m_head.z - 0.015f }, { 0.075f, 0.065f, 0.035f }, Head, 1,
                 Mat{ 0.7f, 0.3f } );
    mb.box( { s.m_tail.x, s.m_tail.y, s.m_tail.z + 0.012f }, { 0.055f, 0.035f, 0.012f }, Tail, Mat{ 0.5f, 0.3f } );
    for ( float side : { -1.0f, 1.0f } )
        for ( const Vector3 &at : { s.m_turnRear, s.m_turnFront } )
        {
            if ( !far )
                mb.limb( { side * 0.05f, at.y, at.z + ( at.z < 0.0f ? 0.05f : -0.05f ) }, { side * at.x, at.y, at.z },
                         0.01f, 0.01f, 3, Dark, Matt, 0 );
            mb.box( { side * at.x, at.y, at.z }, { 0.028f, 0.02f, 0.02f }, Amber, Mat{ 0.2f, 0.5f } );
        }
    if ( far ) return;
    const float z = -s.m_length * 0.5f;
    mb.box( { 0.0f, 0.5f, z + 0.006f }, { 0.09f, 0.055f, 0.006f }, Dark, Matt );
    mb.limb( { 0.0f, 0.5f, z + 0.012f }, { 0.0f, s.m_tail.y - 0.05f, s.m_tail.z + 0.07f }, 0.012f, 0.012f, 4, Dark,
             Matt, 0 );
}

/**
 * @brief The front mudguard: a painted arc over the wheel.
 * @param[out] mb    where the triangles go
 * @param[in]  z     the axle
 * @param[in]  r     the wheel's radius
 * @param[in]  half  its half width
 * @param[in]  paint its paint
 * @param[in]  n     the pieces
 */
void mudguard( MeshBuilder &mb, float z, float r, float half, Color paint, int n )
{
    const size_t first = mb.vertexCount();
    for ( int i = 0; i < n; ++i )
    {
        auto p = [&]( int j, float x, float rad )
        {
            const float a = ( 35.0f + 115.0f * static_cast<float>( j ) / static_cast<float>( n ) ) * DEG2RAD;
            return Vector3{ x, r + std::sin( a ) * rad, z + std::cos( a ) * rad };
        };
        const float in = r + 0.025f, out = r + 0.055f;
        mb.quad( p( i, -half, in ), p( i, 0.0f, out ), p( i + 1, 0.0f, out ), p( i + 1, -half, in ), paint, Gloss );
        mb.quad( p( i, 0.0f, out ), p( i, half, in ), p( i + 1, half, in ), p( i + 1, 0.0f, out ), paint, Gloss );
    }
    mb.smoothNormals( first, 60.0f );
}

/**
 * @brief A rounded shell of cross-sections along z, as the scooter's body is made.
 * @param[out] mb     where the triangles go
 * @param[in]  parts  z, half width, bottom, top
 * @param[in]  col    its colour
 * @param[in]  mat    its material
 * @param[in]  far    from afar: fewer sides
 */
void shell( MeshBuilder &mb, const std::vector<Station> &parts, Color col, Mat mat, bool far )
{
    const int                         n = far ? 6 : 10;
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
}

/**
 * @brief A handlebar with its grips and, up close, mirrors.
 * @param[out] mb    where the triangles go
 * @param[in]  y     its height
 * @param[in]  z     and place
 * @param[in]  half  half its width
 * @param[in]  far   from afar
 */
void handlebar( MeshBuilder &mb, float y, float z, float half, bool far )
{
    mb.limb( { -half, y, z }, { half, y, z }, 0.018f, 0.018f, far ? 4 : 6, Dark, Matt, 0 );
    if ( far ) return;
    for ( float side : { -1.0f, 1.0f } )
    {
        mb.limb( { side * ( half - 0.09f ), y, z }, { side * half, y, z }, 0.028f, 0.028f, 6, Seat, Matt, 0 );
        mb.limb( { side * ( half - 0.1f ), y + 0.01f, z + 0.01f }, { side * ( half + 0.02f ), y + 0.17f, z + 0.02f },
                 0.009f, 0.009f, 4, Dark, Matt, 0 );
        mb.ball( { side * ( half + 0.03f ), y + 0.19f, z + 0.02f }, { 0.055f, 0.035f, 0.018f }, Dark, 0, Gloss );
    }
}

/**
 * @brief The small upright motorcycle of Africa, South Asia and Latin America: a teardrop tank, a long flat seat, a
 *        rack behind it, an open engine and one pipe.
 * @param[out] mb   where the triangles go
 * @param[in]  c    its paint
 * @param[in]  far  from afar
 */
void moto( MeshBuilder &mb, Color c, bool far )
{
    const int n = far ? 4 : 8;
    for ( float z : { 0.68f, -0.64f } )
        placeWheel( mb, { 0.0f, 0.30f, z }, 0.30f, Silver, far ? 0 : 1, 0.10f, 5, far ? 8 : 14 );
    shell( mb, { { -0.04f, 0.09f, 0.62f, 0.82f }, { 0.12f, 0.15f, 0.62f, 0.90f }, { 0.34f, 0.11f, 0.66f, 0.88f },
                 { 0.44f, 0.05f, 0.70f, 0.80f } },
           c, Gloss, far );
    shell( mb, { { -0.72f, 0.09f, 0.72f, 0.81f }, { -0.45f, 0.12f, 0.70f, 0.83f }, { -0.04f, 0.10f, 0.68f, 0.82f } }, Seat,
           Matt, far );
    shell( mb, { { -0.95f, 0.04f, 0.66f, 0.74f }, { -0.62f, 0.11f, 0.58f, 0.73f }, { -0.2f, 0.11f, 0.48f, 0.70f } }, c,
           Gloss, far );
    mb.box( { 0.0f, 0.42f, 0.1f }, { 0.12f, 0.14f, 0.18f }, Engine, Chrome );
    mb.limb( { 0.0f, 0.68f, 0.42f }, { 0.0f, 0.40f, 0.26f }, 0.03f, 0.03f, n, Dark, Gloss, 0 );
    for ( float side : { -1.0f, 1.0f } )
        mb.limb( { side * 0.09f, 0.30f, 0.68f }, { side * 0.07f, 0.96f, 0.47f }, 0.024f, 0.024f, far ? 4 : 6, Silver,
                 Chrome, 0 );
    mb.ball( { 0.0f, 0.93f, 0.54f }, { 0.11f, 0.1f, 0.09f }, c, far ? 0 : 1, Gloss );
    handlebar( mb, 1.04f, 0.43f, 0.34f, far );
    mudguard( mb, 0.68f, 0.30f, 0.07f, c, far ? 2 : 6 );
    mudguard( mb, -0.64f, 0.30f, 0.07f, Dark, far ? 2 : 5 );
    mb.limb( { 0.14f, 0.34f, 0.08f }, { 0.17f, 0.38f, -0.8f }, 0.032f, 0.048f, n, Silver, Chrome, 0 );
    if ( far ) return;
    // The rack over the tail and the pegs.
    for ( float side : { -1.0f, 1.0f } )
    {
        mb.limb( { side * 0.09f, 0.80f, -0.70f }, { side * 0.09f, 0.82f, -0.95f }, 0.012f, 0.012f, 4, Dark, Matt, 0 );
        mb.limb( { side * 0.1f, 0.34f, 0.02f }, { side * 0.22f, 0.34f, 0.02f }, 0.018f, 0.018f, 5, Dark, Matt, 0 );
        mb.limb( { side * 0.08f, 0.30f, -0.64f }, { side * 0.08f, 0.66f, -0.55f }, 0.022f, 0.022f, 5, Silver, Chrome, 0 );
    }
    mb.limb( { -0.09f, 0.82f, -0.95f }, { 0.09f, 0.82f, -0.95f }, 0.012f, 0.012f, 4, Dark, Matt, 0 );
}

/**
 * @brief The bigger touring or sports motorcycle of Europe, North America, Oceania and Japan: a fairing with its screen,
 *        a broad tank, a raised tail, wide tyres and two pipes.
 * @param[out] mb   where the triangles go
 * @param[in]  c    its paint
 * @param[in]  far  from afar
 */
void tourer( MeshBuilder &mb, Color c, bool far )
{
    const int n = far ? 4 : 8;
    placeWheel( mb, { 0.0f, 0.31f, 0.74f }, 0.31f, Engine, far ? 0 : 1, 0.13f, 5, far ? 8 : 14 );
    placeWheel( mb, { 0.0f, 0.31f, -0.70f }, 0.31f, Engine, far ? 0 : 1, 0.19f, 5, far ? 8 : 14 );
    // The fairing round the headlight and down past the engine.
    shell( mb, { { 0.30f, 0.19f, 0.44f, 0.92f }, { 0.55f, 0.22f, 0.50f, 1.00f }, { 0.72f, 0.15f, 0.70f, 1.00f },
                 { 0.82f, 0.07f, 0.82f, 0.96f } },
           c, Gloss, far );
    mb.quad( { -0.16f, 0.99f, 0.68f }, { 0.16f, 0.99f, 0.68f }, { 0.10f, 1.22f, 0.50f }, { -0.10f, 1.22f, 0.50f },
             Color{ 42, 58, 74, 255 }, Mat{ 0.0f, 0.95f } );
    mb.quad( { -0.10f, 1.22f, 0.50f }, { 0.10f, 1.22f, 0.50f }, { 0.16f, 0.99f, 0.68f }, { -0.16f, 0.99f, 0.68f },
             Color{ 42, 58, 74, 255 }, Mat{ 0.0f, 0.95f } );
    shell( mb, { { -0.08f, 0.11f, 0.56f, 0.84f }, { 0.12f, 0.19f, 0.54f, 0.95f }, { 0.36f, 0.16f, 0.60f, 0.92f } }, c,
           Gloss, far );
    shell( mb, { { -0.62f, 0.10f, 0.74f, 0.85f }, { -0.36f, 0.14f, 0.66f, 0.82f }, { -0.08f, 0.11f, 0.64f, 0.83f } }, Seat,
           Matt, far );
    shell( mb, { { -1.08f, 0.05f, 0.82f, 0.90f }, { -0.82f, 0.14f, 0.68f, 0.90f }, { -0.45f, 0.13f, 0.50f, 0.74f },
                 { -0.2f, 0.12f, 0.45f, 0.68f } },
           c, Gloss, far );
    mb.box( { 0.0f, 0.42f, 0.1f }, { 0.17f, 0.17f, 0.24f }, Engine, Chrome );
    for ( float side : { -1.0f, 1.0f } )
    {
        mb.limb( { side * 0.1f, 0.31f, 0.74f }, { side * 0.09f, 0.90f, 0.56f }, 0.032f, 0.032f, far ? 4 : 6, Silver,
                 Chrome, 0 );
        mb.limb( { side * 0.17f, 0.32f, 0.0f }, { side * 0.2f, 0.46f, -0.9f }, 0.035f, 0.06f, n, Silver, Chrome, 0 );
    }
    handlebar( mb, 0.99f, 0.45f, 0.36f, far );
    mudguard( mb, 0.74f, 0.31f, 0.09f, c, far ? 2 : 6 );
    lamps( mb, twoShape( TwoE::TOURER ), far );
}

/**
 * @brief The electric scooter: small wheels, a flat deck over its battery, slim rounded covers, no pipe.
 * @param[out] mb   where the triangles go
 * @param[in]  c    its paint
 * @param[in]  far  from afar
 */
void electric( MeshBuilder &mb, Color c, bool far )
{
    for ( float z : { 0.58f, -0.56f } )
        placeWheel( mb, { 0.0f, 0.22f, z }, 0.22f, Silver, far ? 0 : 1, 0.11f, 5, far ? 8 : 14 );
    shell( mb, { { -0.30f, 0.15f, 0.20f, 0.34f }, { 0.34f, 0.16f, 0.20f, 0.32f }, { 0.44f, 0.12f, 0.22f, 0.36f } }, Dark,
           Matt, far );
    shell( mb, { { -0.82f, 0.07f, 0.56f, 0.70f }, { -0.66f, 0.16f, 0.44f, 0.74f }, { -0.30f, 0.17f, 0.30f, 0.75f },
                 { -0.10f, 0.12f, 0.24f, 0.62f } },
           c, Gloss, far );
    shell( mb, { { -0.60f, 0.08f, 0.73f, 0.82f }, { -0.32f, 0.12f, 0.72f, 0.85f }, { -0.06f, 0.07f, 0.70f, 0.80f } }, Seat,
           Matt, far );
    shell( mb, { { 0.40f, 0.14f, 0.26f, 0.86f }, { 0.50f, 0.17f, 0.34f, 0.94f }, { 0.58f, 0.08f, 0.50f, 0.86f } }, c,
           Gloss, far );
    mb.limb( { 0.0f, 0.86f, 0.49f }, { 0.0f, 1.07f, 0.45f }, 0.045f, 0.04f, far ? 4 : 8, c, Gloss, 0 );
    mb.ball( { 0.0f, 1.06f, 0.48f }, { 0.11f, 0.075f, 0.09f }, c, far ? 0 : 1, Gloss );
    for ( float side : { -1.0f, 1.0f } )
        mb.limb( { side * 0.08f, 0.22f, 0.58f }, { side * 0.06f, 0.55f, 0.50f }, 0.022f, 0.026f, far ? 4 : 6, Dark,
                 Gloss, 0 );
    handlebar( mb, 1.08f, 0.43f, 0.29f, far );
    mudguard( mb, 0.58f, 0.22f, 0.075f, c, far ? 2 : 6 );
}

}   // namespace

const TwoShape &twoShape( TwoE kind )
{
    static const TwoShape shapes[static_cast<size_t>( TwoE::COUNT )] = {
        { 1.9f, 0.8f, 180.0f, 0.7f, ScooterTailLamp, ScooterTurnRear, ScooterTurnFront, ScooterHeadLamp },
        { 2.0f, 0.8f, 200.0f, 0.8f, { 0.0f, 0.70f, -0.99f }, { 0.15f, 0.68f, -0.9f }, { 0.19f, 0.93f, 0.55f },
          { 0.0f, 0.93f, 0.64f } },
        { 2.18f, 0.86f, 310.0f, 1.0f, { 0.0f, 0.86f, -1.09f }, { 0.15f, 0.78f, -1.0f }, { 0.24f, 0.93f, 0.66f },
          { 0.0f, 0.89f, 0.84f } },
        { 1.7f, 0.7f, 130.0f, 0.6f, { 0.0f, 0.66f, -0.84f }, { 0.13f, 0.62f, -0.79f }, { 0.15f, 0.93f, 0.55f },
          { 0.0f, 1.06f, 0.58f } },
        { 2.45f, 0.92f, 390.0f, 0.95f, { 0.0f, 0.72f, -1.2f }, { 0.17f, 0.66f, -1.1f }, { 0.22f, 0.92f, 0.72f },
          { 0.0f, 0.94f, 0.9f } },
        { 2.16f, 0.82f, 210.0f, 0.95f, { 0.0f, 0.92f, -1.05f }, { 0.13f, 0.86f, -0.98f }, { 0.2f, 1.02f, 0.62f },
          { 0.0f, 1.04f, 0.72f } },
        { 2.1f, 0.8f, 270.0f, 1.05f, { 0.0f, 0.88f, -1.02f }, { 0.14f, 0.8f, -0.95f }, { 0.2f, 0.94f, 0.6f },
          { 0.0f, 0.96f, 0.72f } },
        { 2.06f, 0.74f, 275.0f, 1.15f, { 0.0f, 0.96f, -1.0f }, { 0.13f, 0.86f, -0.94f }, { 0.2f, 0.92f, 0.62f },
          { 0.0f, 0.86f, 0.84f } },
        { 2.24f, 0.96f, 340.0f, 1.0f, { 0.0f, 0.92f, -1.1f }, { 0.16f, 0.82f, -1.02f }, { 0.24f, 1.06f, 0.66f },
          { 0.0f, 1.08f, 0.8f } },
        { 2.1f, 0.82f, 205.0f, 1.05f, { 0.0f, 0.92f, -1.02f }, { 0.13f, 0.86f, -0.95f }, { 0.2f, 1.0f, 0.6f },
          { 0.0f, 1.02f, 0.7f } },
        { 1.98f, 0.76f, 205.0f, 0.85f, { 0.0f, 0.84f, -0.98f }, { 0.13f, 0.76f, -0.9f }, { 0.18f, 0.9f, 0.56f },
          { 0.0f, 0.9f, 0.7f } } };
    return shapes[static_cast<size_t>( kind )];
}

float twoShare( const EverydayMix &mix, bool town, bool wintry )
{
    const float share = mix.m_two * 0.01f * ( town ? TwoTown : TwoCountry ) * ( wintry ? TwoWintry : 1.0f );
    return std::min( share, TwoMost );
}

int twoSpawn( const EverydayMix &mix, bool town, bool wintry, bool flocks, Rng &rng )
{
    // A swarm counts as many vehicles as it has riders: so many fewer of the spawns are two-wheelers.
    const float share = twoShare( mix, town, wintry );
    const float mean = flocks ? 0.5f * static_cast<float>( FlockLeast + FlockMost ) : 1.0f;
    if ( share <= 0.0f || !rng.chance( share / ( mean - share * ( mean - 1.0f ) ) ) ) return 0;
    return flocks ? rng.rangeInt( FlockLeast, FlockMost ) : 1;
}

TwoE pickTwo( const EverydayMix &mix, Rng &rng )
{
    float all = 0.0f;
    for ( float w : mix.m_kinds ) all += w;
    float at = rng.range( 0.0f, all );
    int   kind = 0;
    for ( int k = 0; k < static_cast<int>( TwoE::COUNT ); ++k )
    {
        const float w = mix.m_kinds[static_cast<size_t>( k )];
        if ( w <= 0.0f ) continue;
        kind = k;
        if ( at < w ) break;
        at -= w;
    }
    return static_cast<TwoE>( kind );
}

std::vector<std::pair<TwoE, FleetE>> rideCombos( const EverydayData &data )
{
    std::vector<std::pair<TwoE, FleetE>> out;
    for ( const auto &[fleet, mix] : data.m_mixes )
    {
        if ( mix.m_two <= 0.0f ) continue;
        for ( int k = 0; k < static_cast<int>( TwoE::COUNT ); ++k )
        {
            const std::pair<TwoE, FleetE> one{ static_cast<TwoE>( k ), fleet };
            if ( mix.m_kinds[static_cast<size_t>( k )] > 0.0f && std::find( out.begin(), out.end(), one ) == out.end() )
                out.push_back( one );
        }
    }
    return out;
}

Ride makeRide( TwoE kind, FleetE fleet, int variant )
{
    static const Color paints[static_cast<size_t>( TwoE::COUNT )][RideVariants] = {
        { { 200, 40, 40, 255 }, { 236, 236, 232, 255 }, { 46, 110, 184, 255 }, { 48, 50, 56, 255 } },
        { { 176, 34, 34, 255 }, { 32, 34, 40, 255 }, { 36, 74, 150, 255 }, { 40, 40, 44, 255 } },
        { { 34, 36, 42, 255 }, { 170, 34, 36, 255 }, { 40, 78, 142, 255 }, { 150, 154, 162, 255 } },
        { { 232, 232, 228, 255 }, { 64, 160, 156, 255 }, { 128, 132, 140, 255 }, { 186, 56, 60, 255 } },
        { { 24, 24, 28, 255 }, { 120, 24, 30, 255 }, { 40, 62, 104, 255 }, { 196, 150, 60, 255 } },
        { { 236, 236, 232, 255 }, { 226, 92, 28, 255 }, { 46, 96, 176, 255 }, { 60, 140, 66, 255 } },
        { { 44, 46, 52, 255 }, { 186, 40, 42, 255 }, { 214, 214, 210, 255 }, { 52, 86, 150, 255 } },
        { { 190, 30, 34, 255 }, { 36, 74, 160, 255 }, { 232, 232, 228, 255 }, { 58, 160, 66, 255 } },
        { { 214, 212, 204, 255 }, { 150, 154, 160, 255 }, { 196, 60, 40, 255 }, { 96, 104, 84, 255 } },
        { { 232, 104, 28, 255 }, { 236, 236, 232, 255 }, { 34, 36, 42, 255 }, { 232, 196, 40, 255 } },
        { { 46, 110, 190, 255 }, { 206, 46, 44, 255 }, { 236, 236, 232, 255 }, { 40, 42, 48, 255 } } };
    static const Color helmets[RideVariants] = {
        { 232, 232, 228, 255 }, { 190, 44, 44, 255 }, { 32, 34, 40, 255 }, { 46, 90, 160, 255 } };
    Ride ride;
    ride.m_kind = kind;
    ride.m_fleet = fleet;
    ride.m_paint = paints[static_cast<size_t>( kind )][variant % RideVariants];
    ride.m_pillion = variant == 3;
    // Helmets as they are worn: by law and custom everyone's in Europe, North America, Oceania and on Japan's and
    // Taiwan's motorcycles; elsewhere some ride bare, passengers more often, and most on China's electric scooters.
    const bool strict = fleet == FleetE::EUROPE || fleet == FleetE::BRITISH || fleet == FleetE::NORTH_AMERICA ||
                        fleet == FleetE::OCEANIA || ( fleet == FleetE::EAST_ASIA && kind != TwoE::ELECTRIC );
    const bool helmet[2] = { strict || ( kind == TwoE::ELECTRIC ? variant == 0 : variant != 2 ), strict };
    for ( int seat = 0; seat < 2; ++seat )
    {
        const bool  woman = seat ? true : variant == 1;
        LookContext ctx;
        ctx.m_fleet = fleet;
        ctx.m_sunny = false;
        const uint64_t seed = static_cast<uint64_t>( static_cast<int>( kind ) * 4000 + static_cast<int>( fleet ) * 100 +
                                                     variant * 10 + seat );
        Look look = pickLook( ctx, hash64( seed ) );
        for ( uint64_t n = 1; n < 64 && ( look.m_female != woman || look.m_child || look.m_old ); ++n )
            look = pickLook( ctx, hash64( seed + n * 7919 ) );
        look.m_child = false;
        look.m_old = false;
        // Sitting astride: trousers or shorts, no long garment over the machine, nothing in the hands.
        if ( look.m_full != FullE::NONE )
        {
            look.m_full = FullE::NONE;
            look.m_top = TopE::SHIRT;
            look.m_bottomColor = ColorBrightness( look.m_topColor, -0.45f );
        }
        if ( look.m_top == TopE::NONE || look.m_top == TopE::PONCHO || look.m_top == TopE::COAT ) look.m_top = TopE::JACKET;
        if ( look.m_bottom != BottomE::SHORTS ) look.m_bottom = BottomE::TROUSERS;
        look.m_extras = 0;
        look.m_carry = CarryE::NONE;
        look.m_umbrella = false;
        if ( helmet[seat] )
        {
            look.m_head = HeadE::NONE;
            look.m_style = HairE::HELMET;
            ride.m_helmet[seat] = helmets[( variant + seat * 2 + static_cast<int>( fleet ) ) % RideVariants];
        }
        else if ( look.m_head == HeadE::HAT || look.m_head == HeadE::COWBOY || look.m_head == HeadE::CONICAL ||
                  look.m_head == HeadE::STRAW || look.m_head == HeadE::BOWLER )
            look.m_head = HeadE::NONE;   // the wind would take it
        look.m_key = hash64( look.m_key * 31 + hash64( seed + 1000000u ) );
        ride.m_look[seat] = look;
    }
    return ride;
}

void buildRide( MeshBuilder &mb, const Ride &ride, CarDetailE detail, bool ridden )
{
    const bool far = detail == CarDetailE::FAR;
    switch ( ride.m_kind )
    {
    case TwoE::MOTO:
        moto( mb, ride.m_paint, far );
        lamps( mb, twoShape( ride.m_kind ), far );
        break;
    case TwoE::TOURER: tourer( mb, ride.m_paint, far ); break;   // its lamps are on it
    case TwoE::CHOPPER:
    case TwoE::ENDURO:
    case TwoE::NAKED:
    case TwoE::SPORT:
    case TwoE::ADVENTURE:
    case TwoE::SUPERMOTO:
    case TwoE::LIGHT:
        moto( mb, ride.m_paint, far );   // until each has a shape of its own
        lamps( mb, twoShape( ride.m_kind ), far );
        break;
    case TwoE::ELECTRIC:
        electric( mb, ride.m_paint, far );
        lamps( mb, twoShape( ride.m_kind ), far );
        break;
    default: buildScooter( mb, ride.m_paint, detail ); break;
    }
    if ( !ridden ) return;
    // Sports bikes lean their riders forward; on a motorcycle the knees go round the tank.
    const float lean = ride.m_kind == TwoE::TOURER ? 24.0f * DEG2RAD : SeatLean;
    const float spread = ride.m_kind == TwoE::MOTO ? 1.45f : ride.m_kind == TwoE::TOURER ? 1.8f : 1.0f;
    seatRider( mb, ride.m_look[0], ride.m_helmet[0], { 0.0f, 0.0f, 0.0f }, lean, spread, detail );
    if ( ride.m_pillion )
        seatRider( mb, ride.m_look[1], ride.m_helmet[1], { 0.0f, 0.04f, -0.32f }, SeatLean, spread * 1.15f, detail );
}

void buildRideParts( RideParts &out, const Ride &ride, CarDetailE detail )
{
    // For the time being all of a piece: the machine in the frame, the people apart.
    out = RideParts();
    buildRide( out.m_frame, ride, detail == CarDetailE::PLAYER ? CarDetailE::NEAR : detail, false );
    seatRider( out.m_rider, ride.m_look[0], ride.m_helmet[0], { 0.0f, 0.0f, 0.0f }, 0.4f, 1.8f, CarDetailE::NEAR );
    seatRider( out.m_pillion, ride.m_look[1], ride.m_helmet[1], { 0.0f, 0.04f, -0.32f }, SeatLean, 2.0f, CarDetailE::NEAR );
    out.m_axle[0] = { 0.0f, 0.31f, 0.74f };
    out.m_axle[1] = { 0.0f, 0.31f, -0.70f };
    out.m_steerAt = { 0.0f, 0.9f, 0.5f };
    out.m_rake = 0.4f;
    out.m_eyes = { 0.0f, 1.45f, 0.12f };
}

Ride playerRide( TwoE kind, Color paint, Color leathers )
{
    Ride ride = makeRide( kind, FleetE::EUROPE, 3 );
    ride.m_paint = paint;
    ride.m_look[0].m_topColor = leathers;
    ride.m_look[0].m_bottomColor = leathers;
    ride.m_helmet[0] = ColorBrightness( paint, 0.1f );
    return ride;
}

}   // namespace sunstreak
