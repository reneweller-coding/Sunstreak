/**
 * @file Riders.cpp
 * @brief The everyday two-wheelers, their riders and how many of them there are.
 * @author Rene Weller
 */
#include "Riders.h"

#include "MathUtil.h"
#include "Rng.h"
#include "Rockers.h"
#include "Vehicles.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>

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

const Color Tyre{ 20, 20, 22, 255 };     ///< tagWheels() finds the wheels by it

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
 * @brief A mudguard: a painted arc over the wheel.
 * @param[out] mb    where the triangles go
 * @param[in]  z     the axle
 * @param[in]  r     the wheel's radius
 * @param[in]  half  its half width
 * @param[in]  paint its paint
 * @param[in]  n     the pieces
 * @param[in]  from  where it begins, in degrees from ahead over the top
 * @param[in]  to    and where it ends
 */
void mudguard( MeshBuilder &mb, float z, float r, float half, Color paint, int n, float from = 35.0f, float to = 150.0f )
{
    const size_t first = mb.vertexCount();
    for ( int i = 0; i < n; ++i )
    {
        auto p = [&]( int j, float x, float rad )
        {
            const float a = ( from + ( to - from ) * static_cast<float>( j ) / static_cast<float>( n ) ) * DEG2RAD;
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
 * @param[in]  sides  how many, if not as usual
 */
void shell( MeshBuilder &mb, const std::vector<Station> &parts, Color col, Mat mat, bool far, int sides = 0 )
{
    const int                         n = sides > 0 ? sides : far ? 6 : 10;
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
 * @brief A part of a motorcycle's body: shell(), from afar four-sided with only its two ends and the middle.
 * @param[out] mb     where the triangles go
 * @param[in]  parts  z, half width, bottom, top
 * @param[in]  col    its colour
 * @param[in]  mat    its material
 * @param[in]  far    from afar
 */
void panel( MeshBuilder &mb, const std::vector<Station> &parts, Color col, Mat mat, bool far )
{
    if ( !far )
        shell( mb, parts, col, mat, far );
    else if ( parts.size() > 3 )
        shell( mb, { parts.front(), parts[parts.size() / 2], parts.back() }, col, mat, far, 4 );
    else
        shell( mb, parts, col, mat, far, 4 );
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


/** @brief How finely a motorcycle is built: from afar, near, or as the player's own. */
enum LevelE
{
    AFAR,     ///< from afar
    CLOSE,    ///< near
    OWN       ///< the player's: spokes, brake discs, chain, instruments
};

/** @brief A motorcycle's wheel. */
struct Wheel
{
    float m_z;       ///< where its axle is along the machine
    float m_r;       ///< its radius
    float m_half;    ///< half the tyre's width
};

/**
 * @brief Where everything of a motorcycle is that more than one piece must agree on: its wheels, its steering, and the
 *        places of the rider's hips, hands and feet. The machine is built to these, and the rider is seated by them.
 */
struct Layout
{
    Wheel   m_wheel[2];    ///< the front and the rear one
    float   m_head;        ///< the height of the steering head
    float   m_rake;        ///< the fork's lean against the vertical (degrees)
    float   m_seat;        ///< the top of the rider's seat
    float   m_hipZ;        ///< where the rider sits
    float   m_lean;        ///< how far the rider leans forward (degrees)
    Vector3 m_grip;        ///< the right hand (the left one mirrors it)
    Vector3 m_peg;         ///< the right foot's peg
    float   m_knee;        ///< how far out the knees go, round the tank
    float   m_elbow;       ///< how far out the elbows go
    bool    m_spoked;      ///< wire spokes (else cast ones)
    bool    m_knobby;      ///< knobbly tyres
};

/**
 * @brief The layout of a kind of motorcycle.
 * @param[in] kind  which (a scooter has none: it gets the small motorcycle's)
 * @return it
 */
const Layout &layoutOf( TwoE kind )
{
    static const Layout moto{ { { 0.68f, 0.30f, 0.05f }, { -0.64f, 0.30f, 0.05f } }, 0.88f, 24.0f, 0.82f, -0.22f, 20.0f,
                              { 0.295f, 1.04f, 0.43f }, { 0.20f, 0.34f, 0.02f }, 0.45f, 0.35f, false, false };
    static const Layout tourer{ { { 0.74f, 0.31f, 0.065f }, { -0.70f, 0.31f, 0.095f } }, 0.90f, 24.0f, 0.83f, -0.24f,
                                28.0f, { 0.315f, 0.99f, 0.45f }, { 0.22f, 0.36f, -0.04f }, 0.55f, 0.4f, false, false };
    static const Layout chopper{ { { 0.85f, 0.36f, 0.045f }, { -0.83f, 0.32f, 0.11f } }, 0.90f, 33.0f, 0.68f, -0.30f, -4.0f,
                                 { 0.385f, 1.08f, 0.18f }, { 0.23f, 0.32f, 0.40f }, 0.35f, 0.45f, true, false };
    static const Layout enduro{ { { 0.72f, 0.35f, 0.042f }, { -0.70f, 0.33f, 0.062f } }, 1.00f, 27.0f, 0.95f, -0.20f,
                                14.0f, { 0.385f, 1.14f, 0.34f }, { 0.20f, 0.42f, -0.06f }, 0.45f, 1.1f, true, true };
    static const Layout supermoto{ { { 0.72f, 0.30f, 0.065f }, { -0.70f, 0.30f, 0.085f } }, 0.96f, 25.0f, 0.90f, -0.20f,
                                   14.0f, { 0.375f, 1.10f, 0.34f }, { 0.20f, 0.40f, -0.06f }, 0.45f, 1.1f, true, false };
    static const Layout naked{ { { 0.72f, 0.31f, 0.060f }, { -0.70f, 0.31f, 0.090f } }, 0.90f, 25.0f, 0.81f, -0.22f, 19.0f,
                               { 0.355f, 1.02f, 0.36f }, { 0.22f, 0.38f, -0.14f }, 0.55f, 0.5f, false, false };
    static const Layout sport{ { { 0.71f, 0.31f, 0.060f }, { -0.69f, 0.31f, 0.105f } }, 0.86f, 24.0f, 0.84f, -0.28f, 50.0f,
                               { 0.305f, 0.93f, 0.48f }, { 0.21f, 0.47f, -0.30f }, 0.55f, 0.45f, false, false };
    static const Layout adventure{ { { 0.77f, 0.35f, 0.055f }, { -0.75f, 0.33f, 0.080f } }, 1.00f, 27.0f, 0.90f, -0.22f,
                                   12.0f, { 0.425f, 1.15f, 0.32f }, { 0.23f, 0.40f, -0.02f }, 0.6f, 0.6f, true, false };
    static const Layout light{ { { 0.67f, 0.29f, 0.036f }, { -0.62f, 0.29f, 0.046f } }, 0.86f, 25.0f, 0.78f, -0.18f, 18.0f,
                               { 0.315f, 0.98f, 0.40f }, { 0.19f, 0.34f, -0.04f }, 0.45f, 0.4f, false, false };
    switch ( kind )
    {
    case TwoE::TOURER: return tourer;
    case TwoE::CHOPPER:
    case TwoE::LONGFORK:
    case TwoE::BOBBER:
    case TwoE::BAGGER: return chopper;
    case TwoE::ENDURO: return enduro;
    case TwoE::SUPERMOTO: return supermoto;
    case TwoE::NAKED: return naked;
    case TwoE::SPORT: return sport;
    case TwoE::ADVENTURE: return adventure;
    case TwoE::LIGHT: return light;
    default: return moto;
    }
}

/**
 * @brief Where the steering axis is at a height.
 * @param[in] l  the layout
 * @param[in] y  the height
 * @return the point
 */
Vector3 onSteering( const Layout &l, float y )
{
    return { 0.0f, y, l.m_wheel[0].m_z - ( y - l.m_wheel[0].m_r ) * std::tan( l.m_rake * DEG2RAD ) };
}

/**
 * @brief A wire or cast wheel about its own middle, its axle along x: a rounded tyre, a rim you can see through, the
 *        hub, and up close a brake disc.
 * @param[out] mb      where the triangles go
 * @param[in]  w       its size
 * @param[in]  spoked  wire spokes (else five cast ones)
 * @param[in]  knobby  with knobs
 * @param[in]  lvl     how finely
 */
void bikeWheel( MeshBuilder &mb, const Wheel &w, bool spoked, bool knobby, LevelE lvl )
{
    const int   n = lvl == AFAR ? 8 : lvl == CLOSE ? 12 : 24;
    const float r = w.m_r, h = w.m_half, tube = std::min( 0.085f, 0.5f * h + 0.035f ), in = r - tube;
    auto        at = []( float x, float rad, float a ) { return Vector3{ x, std::sin( a ) * rad, std::cos( a ) * rad }; };
    auto        angle = [n]( int i ) { return Tau * static_cast<float>( i ) / static_cast<float>( n ); };
    // A band of the wheel between two circles.
    auto band = [&]( float x0, float r0, float x1, float r1, Color col, Mat mat )
    {
        for ( int i = 0; i < n; ++i )
            mb.quad( at( x0, r0, angle( i ) ), at( x0, r0, angle( i + 1 ) ), at( x1, r1, angle( i + 1 ) ),
                     at( x1, r1, angle( i ) ), col, mat );
    };
    const float outer = knobby ? r - 0.012f : r;
    const size_t first = mb.vertexCount();
    const Color  rim = spoked ? Silver : Engine;
    if ( lvl == AFAR )
    {   // From afar three bands of tyre, and the spokes are a dim plate.
        band( -h, in, -h * 0.6f, r, Tyre, Matt );
        band( -h * 0.6f, r, h * 0.6f, r, Tyre, Matt );
        band( h * 0.6f, r, h, in, Tyre, Matt );
        for ( int i = 0; i < n; ++i )
            mb.tri( { 0.0f, 0.0f, 0.0f }, at( 0.0f, in, angle( i ) ), at( 0.0f, in, angle( i + 1 ) ),
                    scaleColor( rim, spoked ? 0.45f : 0.55f ), Matt );
        return;
    }
    band( -h * 0.7f, in, -h, r - tube * 0.45f, Tyre, Matt );
    band( -h, r - tube * 0.45f, -h * 0.55f, outer, Tyre, Matt );
    band( -h * 0.55f, outer, h * 0.55f, outer, Tyre, Matt );
    band( h * 0.55f, outer, h, r - tube * 0.45f, Tyre, Matt );
    band( h, r - tube * 0.45f, h * 0.7f, in, Tyre, Matt );
    mb.smoothNormals( first, 60.0f );
    if ( knobby && lvl != AFAR )
        for ( int i = 0; i < n; ++i )
        {
            const float a = angle( i ) + 0.1f, b = a + Tau * 0.45f / static_cast<float>( n );
            const float x = ( i % 2 ? 0.3f : -0.3f ) * h;
            mb.quad( at( x - h * 0.55f, r, a ), at( x + h * 0.55f, r, a ), at( x + h * 0.55f, r, b ),
                     at( x - h * 0.55f, r, b ), Tyre, Matt );
        }
    band( -h * 0.7f, in, h * 0.7f, in, rim, Chrome );
    for ( float side : { -1.0f, 1.0f } )
        band( side * h * 0.7f, in, side * h * 0.4f, in - 0.028f, rim, Chrome );
    mb.limb( { -h - 0.015f, 0.0f, 0.0f }, { h + 0.015f, 0.0f, 0.0f }, 0.04f, 0.04f, lvl == OWN ? 10 : 6, Engine, Chrome, 0 );
    const int   spokes = spoked ? ( lvl == OWN ? 18 : 8 ) : 5;
    const float wide = spoked ? ( lvl == OWN ? 0.004f : 0.006f ) : 0.026f;
    for ( int k = 0; k < spokes; ++k )
    {
        const float a = Tau * static_cast<float>( k ) / static_cast<float>( spokes );
        // Wire spokes run crosswise from the hub's two flanges; cast ones stand straight.
        const float from = spoked ? ( k % 2 ? h * 0.8f : -h * 0.8f ) : 0.0f, turn = spoked ? ( k % 4 < 2 ? 0.5f : -0.5f ) : 0.12f;
        const Vector3 p = at( from, 0.035f, a ), q = at( 0.0f, in - 0.015f, a + turn );
        const Vector3 d = at( 0.0f, wide, a + PI * 0.5f );
        mb.quad( Vector3Subtract( p, d ), Vector3Add( p, d ), Vector3Add( q, d ), Vector3Subtract( q, d ),
                 spoked ? Silver : Engine, Chrome );
    }
    const float disc = std::min( 0.15f, in * 0.7f );
    band( -h - 0.008f, disc, -h - 0.008f, disc * 0.68f, scaleColor( Silver, 0.85f ), Chrome );
}

/**
 * @brief A chain of round rods through points: a pipe, a tube of the frame.
 * @param[out] mb    where the triangles go
 * @param[in]  path  the points
 * @param[in]  r     the radius
 * @param[in]  col   its colour
 * @param[in]  mat   its material
 * @param[in]  lvl   how finely
 */
void rod( MeshBuilder &mb, std::initializer_list<Vector3> path, float r, Color col, Mat mat, LevelE lvl )
{
    if ( lvl == AFAR && r < 0.0215f ) return;   // too thin to be seen from there
    const Vector3 *p = path.begin();
    for ( size_t i = 0; i + 1 < path.size(); ++i )
        mb.limb( p[i], p[i + 1], r, r, lvl == AFAR ? 3 : lvl == CLOSE ? 5 : 8, col, mat, 0 );
}

/**
 * @brief A rod on each side of the machine, the second mirroring the first.
 * @param[out] mb   where the triangles go
 * @param[in]  a    one end, on the right
 * @param[in]  b    the other
 * @param[in]  r    the radius
 * @param[in]  col  its colour
 * @param[in]  mat  its material
 * @param[in]  lvl  how finely
 */
void pair( MeshBuilder &mb, Vector3 a, Vector3 b, float r, Color col, Mat mat, LevelE lvl )
{
    for ( float side : { -1.0f, 1.0f } )
        rod( mb, { { side * a.x, a.y, a.z }, { side * b.x, b.y, b.z } }, r, col, mat, lvl );
}

/**
 * @brief An air-cooled cylinder with its fins, leaning along a direction.
 * @param[out] mb    where the triangles go
 * @param[in]  foot  where it stands on the crankcase
 * @param[in]  lean  how far it leans forward (degrees)
 * @param[in]  r     its radius
 * @param[in]  len   its length
 * @param[in]  lvl   how finely
 */
void cylinder( MeshBuilder &mb, Vector3 foot, float lean, float r, float len, LevelE lvl )
{
    const Vector3 d{ 0.0f, std::cos( lean * DEG2RAD ), std::sin( lean * DEG2RAD ) };
    auto          along = [&]( float t ) { return Vector3Add( foot, Vector3Scale( d, t ) ); };
    mb.limb( foot, along( len ), r * 0.75f, r * 0.75f, lvl == AFAR ? 3 : 8, Engine, Matt, 0 );
    if ( lvl == AFAR ) return;
    for ( int i = 0; i < 3; ++i )
    {
        const float t = len * ( 0.15f + 0.26f * static_cast<float>( i ) );
        mb.limb( along( t ), along( t + len * 0.1f ), r, r, lvl == OWN ? 12 : 6, Silver, Chrome, 0 );
    }
    mb.ball( along( len ), { r * 0.85f, r * 0.55f, r * 0.85f }, Silver, lvl == OWN ? 1 : 0, Chrome );
}

/**
 * @brief The crankcase between the wheels, rounded.
 * @param[out] mb    where the triangles go
 * @param[in]  z     its middle
 * @param[in]  y     and height
 * @param[in]  size  half its width, height and length
 * @param[in]  lvl   how finely
 */
void crankcase( MeshBuilder &mb, float z, float y, Vector3 size, LevelE lvl )
{
    panel( mb, { { z - size.z, size.x * 0.6f, y - size.y * 0.6f, y + size.y * 0.6f },
                 { z - size.z * 0.5f, size.x, y - size.y, y + size.y },
                 { z + size.z * 0.5f, size.x, y - size.y, y + size.y },
                 { z + size.z, size.x * 0.6f, y - size.y * 0.5f, y + size.y * 0.5f } },
           Engine, Chrome, lvl == AFAR );
    if ( lvl == AFAR ) return;
    for ( float side : { -1.0f, 1.0f } )
        mb.ball( { side * size.x, y, z - 0.02f }, { 0.025f, size.y * 0.75f, size.y * 0.75f }, Silver, lvl == OWN ? 1 : 0, Chrome );
}

/**
 * @brief The fork: two legs from the axle to the yoke above the steering head, chrome below.
 * @param[out] mb      where the triangles go
 * @param[in]  l       the layout
 * @param[in]  upper   the colour of its upper tubes
 * @param[in]  r       their radius
 * @param[in]  lvl     how finely
 */
void fork( MeshBuilder &mb, const Layout &l, Color upper, float r, LevelE lvl )
{
    const Wheel  &w = l.m_wheel[0];
    const float   x = w.m_half + 0.04f;
    const Vector3 top = onSteering( l, l.m_head + 0.08f ), axle{ 0.0f, w.m_r, w.m_z };
    const Vector3 mid = Vector3Lerp( axle, top, std::min( 0.9f, ( w.m_r + 0.07f ) / Vector3Distance( axle, top ) ) );
    pair( mb, { x, axle.y, axle.z }, { x, mid.y, mid.z }, std::max( r * 0.8f, 0.022f ), Silver, Chrome, lvl );
    pair( mb, { x, mid.y, mid.z }, { x, top.y, top.z }, r, upper, Gloss, lvl );
    rod( mb, { { -x, top.y - 0.02f, top.z + 0.004f }, { x, top.y - 0.02f, top.z + 0.004f } }, r * 1.1f, Dark, Gloss, lvl );
}

/**
 * @brief The handlebar on its risers with grips and switches, mirrors up close and, for the player, the dials.
 * @param[out] mb       where the triangles go
 * @param[in]  l        the layout
 * @param[in]  mirrors  with mirrors
 * @param[in]  lvl      how finely
 */
void bar( MeshBuilder &mb, const Layout &l, bool mirrors, LevelE lvl )
{
    const Vector3 g = l.m_grip, crown = onSteering( l, l.m_head + 0.08f );
    const float   half = g.x + 0.045f, inner = std::min( 0.19f, g.x - 0.1f );
    const bool    high = g.y > crown.y + 0.1f && std::abs( g.z - crown.z ) > 0.1f;
    const float   mx = high ? inner : 0.07f;
    pair( mb, { 0.05f, crown.y - 0.01f, crown.z }, { mx, g.y, g.z }, high ? 0.017f : 0.022f, high ? Silver : Dark,
          high ? Chrome : Matt, lvl );
    if ( lvl == AFAR )
    {
        mb.limb( { -half, g.y, g.z }, { half, g.y, g.z }, 0.02f, 0.02f, 3, Dark, Matt, 0 );
        return;
    }
    rod( mb, { { -half, g.y, g.z }, { half, g.y, g.z } }, 0.016f, high ? Silver : Dark, high ? Chrome : Matt, lvl );
    for ( float side : { -1.0f, 1.0f } )
    {
        rod( mb, { { side * ( g.x - 0.055f ), g.y, g.z }, { side * half, g.y, g.z } }, 0.027f, Seat, Matt, lvl );
        mb.box( { side * ( g.x - 0.075f ), g.y, g.z + 0.006f }, { 0.018f, 0.025f, 0.024f }, Dark, Gloss );
        if ( !mirrors ) continue;
        rod( mb, { { side * ( g.x - 0.08f ), g.y, g.z + 0.02f }, { side * ( half - 0.03f ), g.y + 0.15f, g.z + 0.04f } },
             0.008f, Dark, Matt, lvl );
        mb.ball( { side * ( half - 0.03f ), g.y + 0.17f, g.z + 0.04f }, { 0.055f, 0.033f, 0.016f }, Dark, lvl == OWN ? 1 : 0, Gloss );
    }
    if ( lvl != OWN ) return;
    for ( float side : { -1.0f, 1.0f } )
    {   // Two small dials, leaning back towards the rider's eyes.
        const Vector3 foot{ side * 0.052f, crown.y + 0.025f, crown.z + 0.05f };
        const Vector3 face{ foot.x, foot.y + 0.038f, foot.z - 0.022f };
        mb.limb( foot, face, 0.038f, 0.045f, 12, Silver, Chrome, 0 );
        mb.limb( face, Vector3Add( face, { 0.0f, 0.004f, -0.002f } ), 0.037f, 0.037f, 12, Color{ 232, 230, 218, 255 },
                 Mat{ 0.25f, 0.2f }, 0 );
        rod( mb, { Vector3Add( face, { 0.0f, 0.008f, -0.004f } ), Vector3Add( face, { side * 0.022f, 0.02f, 0.012f } ) },
             0.003f, Color{ 220, 50, 30, 255 }, Matt, lvl );
    }
}

/**
 * @brief The headlight: its lens in a housing.
 * @param[out] mb    where the triangles go
 * @param[in]  at    the front of the lens
 * @param[in]  r     its radius
 * @param[in]  body  the housing's colour
 * @param[in]  lvl   how finely
 */
void headlamp( MeshBuilder &mb, Vector3 at, float r, Color body, LevelE lvl )
{
    const int sub = 1;   // the lens is round up close
    if ( lvl == AFAR )
    {
        mb.box( { at.x, at.y, at.z - 0.035f }, { r * 0.75f, r * 0.65f, 0.03f }, Head, Mat{ 0.7f, 0.3f } );
        return;
    }
    mb.ball( { at.x, at.y, at.z - 0.075f }, { r * 1.15f, r * 1.1f, 0.07f }, body, lvl == OWN ? sub : 0, Gloss );
    mb.ball( { at.x, at.y, at.z - 0.022f }, { r, r * 0.95f, 0.022f }, Head, sub, Mat{ 0.7f, 0.3f } );
}

/**
 * @brief A pair of indicators on their stalks.
 * @param[out] mb   where the triangles go
 * @param[in]  at   the right one (the left one mirrors it)
 * @param[in]  lvl  how finely
 */
void indicators( MeshBuilder &mb, Vector3 at, LevelE lvl )
{
    for ( float side : { -1.0f, 1.0f } )
    {
        if ( lvl == AFAR )
        {   // A flat tile facing away is enough.
            const float x0 = side * at.x - 0.028f, x1 = side * at.x + 0.028f;
            mb.quad( { x0, at.y - 0.02f, at.z }, { x1, at.y - 0.02f, at.z }, { x1, at.y + 0.02f, at.z },
                     { x0, at.y + 0.02f, at.z }, Amber, Mat{ 0.2f, 0.5f } );
            continue;
        }
            mb.limb( { side * 0.03f, at.y, at.z + ( at.z < 0.0f ? 0.05f : -0.05f ) }, { side * at.x, at.y, at.z }, 0.01f,
                     0.01f, 3, Dark, Matt, 0 );
        mb.box( { side * at.x, at.y, at.z }, { 0.028f, 0.02f, 0.02f }, Amber, Mat{ 0.2f, 0.5f } );
    }
}

/**
 * @brief The tail lamp, the rear indicators and, up close, the number plate's board on its bracket at the very end.
 * @param[out] mb   where the triangles go
 * @param[in]  s    the kind
 * @param[in]  lvl  how finely
 */
void tailEnd( MeshBuilder &mb, const TwoShape &s, LevelE lvl )
{
    mb.box( { s.m_tail.x, s.m_tail.y, s.m_tail.z + 0.012f }, { 0.055f, 0.033f, 0.012f }, Tail, Mat{ 0.5f, 0.3f } );
    indicators( mb, s.m_turnRear, lvl );
    const float z = -s.m_length * 0.5f, y = s.m_tail.y - 0.22f;
    if ( lvl != AFAR ) mb.box( { 0.0f, y, z + 0.006f }, { 0.085f, 0.055f, 0.006f }, Dark, Matt );
    if ( lvl != AFAR ) rod( mb, { { 0.0f, y, z + 0.012f }, { 0.0f, s.m_tail.y - 0.02f, s.m_tail.z + 0.04f } }, 0.012f,
                            Dark, Matt, lvl );
}

/**
 * @brief The swinging arm, the springs, the pegs and, for the player, the chain.
 * @param[out] mb   where the triangles go
 * @param[in]  l    the layout
 * @param[in]  top  where the springs hold the tail
 * @param[in]  lvl  how finely
 */
void rearEnd( MeshBuilder &mb, const Layout &l, Vector3 top, LevelE lvl )
{
    const Wheel &w = l.m_wheel[1];
    const float  x = w.m_half + 0.025f;
    pair( mb, { x, w.m_r, w.m_z }, { x * 0.8f, 0.42f, -0.14f }, 0.028f, Engine, Chrome, lvl );
    if ( lvl == AFAR ) return;
    pair( mb, { x, w.m_r + 0.02f, w.m_z + 0.04f }, top, 0.022f, Silver, Chrome, lvl );
    pair( mb, { 0.08f, l.m_peg.y - 0.03f, l.m_peg.z }, { l.m_peg.x + 0.04f, l.m_peg.y - 0.03f, l.m_peg.z }, 0.017f, Dark,
          Matt, lvl );
    if ( lvl != OWN ) return;
    rod( mb, { { -x - 0.012f, w.m_r + 0.075f, w.m_z }, { -x - 0.012f, 0.46f, -0.08f } }, 0.008f, Dark, Gloss, lvl );
    rod( mb, { { -x - 0.012f, w.m_r - 0.075f, w.m_z }, { -x - 0.012f, 0.36f, -0.08f } }, 0.008f, Dark, Gloss, lvl );
    mb.limb( { -x - 0.02f, 0.41f, -0.08f }, { -x - 0.004f, 0.41f, -0.08f }, 0.055f, 0.055f, 10, Silver, Chrome, 0 );
}

/**
 * @brief A tinted screen, bowed round the rider: from its foot on the fairing up and back to its top edge.
 * @param[out] mb     where the triangles go
 * @param[in]  foot   the middle of its foot
 * @param[in]  halfA  half its width there
 * @param[in]  top    the middle of its top edge
 * @param[in]  halfB  half its width there
 */
void screen( MeshBuilder &mb, Vector3 foot, float halfA, Vector3 top, float halfB )
{
    const size_t first = mb.vertexCount();
    auto         p = []( Vector3 mid, float half, int i )
    {
        const float u = static_cast<float>( i ) / 2.0f - 1.0f;
        return Vector3{ u * half, mid.y - 0.025f * u * u, mid.z - 0.07f * u * u };
    };
    for ( int i = 0; i < 4; ++i )
        mb.quad( p( foot, halfA, i ), p( foot, halfA, i + 1 ), p( top, halfB, i + 1 ), p( top, halfB, i ),
                 Color{ 62, 84, 104, 255 }, Mat{ 0.0f, 0.95f } );
    mb.smoothNormals( first, 60.0f );
}

/**
 * @brief The long, low cruiser: raked fork, slim tall front wheel, fat rear one, teardrop tank, stepped seat with a
 *        backrest, a big V-twin and two long chrome pipes on the right.
 * @param[out] fr    what stands still against the machine
 * @param[out] ft    what steers
 * @param[in]  ride  which, and whose
 * @param[in]  l     the layout
 * @param[in]  lvl   how finely
 */
void chopper( MeshBuilder &fr, MeshBuilder &ft, const Ride &ride, const Layout &l, LevelE lvl )
{
    const Color     c = ride.m_paint;
    const bool      far = lvl == AFAR;
    const TwoShape &s = twoShape( TwoE::CHOPPER );
    const Vector3   head = onSteering( l, l.m_head );
    // The frame: a backbone, a down tube, the cradle under the engine and the struts to the rear axle.
    rod( fr, { head, { 0.0f, 0.70f, -0.06f }, { 0.0f, 0.56f, -0.40f } }, 0.035f, Dark, Gloss, lvl );
    rod( fr, { head, { 0.0f, 0.30f, 0.30f }, { 0.0f, 0.24f, -0.22f }, { 0.0f, 0.56f, -0.40f } }, 0.028f, Dark, Gloss, lvl );
    pair( fr, { 0.09f, 0.60f, -0.40f }, { 0.14f, 0.32f, -0.83f }, 0.022f, Dark, Gloss, lvl );
    // The V-twin with its round air filter.
    crankcase( fr, 0.04f, 0.34f, { 0.14f, 0.12f, 0.22f }, lvl );
    cylinder( fr, { 0.0f, 0.42f, 0.09f }, 30.0f, 0.12f, 0.28f, lvl );
    cylinder( fr, { 0.0f, 0.42f, -0.03f }, -30.0f, 0.12f, 0.28f, lvl );
    fr.limb( { 0.08f, 0.54f, 0.03f }, { 0.20f, 0.54f, 0.03f }, 0.09f, 0.085f, far ? 3 : 10, Silver, Chrome, 0 );
    // Two long pipes, one above the other, ending behind the rear axle.
    for ( float lift : { 0.0f, 0.115f } )
    {
        const float z = lift > 0.0f ? -0.02f : 0.14f;
        rod( fr, { { 0.11f, 0.48f, z + 0.12f }, { 0.28f, 0.29f + lift, z + 0.06f }, { 0.29f, 0.28f + lift, -0.40f } },
             0.032f, Silver, Chrome, lvl );
        fr.limb( { 0.29f, 0.28f + lift, -0.40f }, { 0.30f, 0.30f + lift, -1.16f }, 0.045f, 0.052f, far ? 3 : 8, Silver,
                 Chrome, 0 );
    }
    // The teardrop tank, the stepped seat, the backrest behind it.
    panel( fr, { { -0.14f, 0.05f, 0.66f, 0.72f }, { 0.02f, 0.13f, 0.68f, 0.86f }, { 0.20f, 0.16f, 0.72f, 0.96f },
                 { 0.36f, 0.12f, 0.78f, 0.97f }, { 0.44f, 0.04f, 0.84f, 0.92f } },
           c, Gloss, far );
    panel( fr, { { -0.50f, 0.11f, 0.60f, 0.74f }, { -0.34f, 0.15f, 0.56f, 0.68f }, { -0.12f, 0.09f, 0.60f, 0.70f } }, Seat,
           Matt, far );
    panel( fr, { { -0.78f, 0.07f, 0.70f, 0.77f }, { -0.62f, 0.11f, 0.68f, 0.78f }, { -0.47f, 0.09f, 0.66f, 0.74f } }, Seat,
           Matt, far );
    pair( fr, { 0.09f, 0.66f, -0.78f }, { 0.07f, 1.02f, -0.86f }, 0.016f, Silver, Chrome, lvl );
    rod( fr, { { -0.07f, 1.02f, -0.86f }, { 0.07f, 1.02f, -0.86f } }, 0.016f, Silver, Chrome, lvl );
    if ( !far )
        panel( fr, { { -0.86f, 0.09f, 0.84f, 0.98f }, { -0.82f, 0.09f, 0.84f, 0.98f } }, Seat, Matt, far );
    // The deep rear fender.
    mudguard( fr, l.m_wheel[1].m_z, l.m_wheel[1].m_r, 0.14f, c, far ? 3 : 8, 30.0f, 158.0f );
    rearEnd( fr, l, { 0.12f, 0.64f, -0.66f }, lvl );
    tailEnd( fr, s, lvl );
    // The pegs far forward, and the lever to them.
    if ( !far ) pair( fr, { 0.09f, 0.30f, 0.30f }, { 0.20f, l.m_peg.y - 0.03f, l.m_peg.z }, 0.015f, Silver, Chrome, lvl );
    fork( ft, l, Silver, 0.030f, lvl );
    bar( ft, l, true, lvl );
    mudguard( ft, l.m_wheel[0].m_z, l.m_wheel[0].m_r, 0.05f, c, far ? 2 : 4, 62.0f, 122.0f );
    headlamp( ft, s.m_head, 0.085f, Silver, lvl );
    indicators( ft, s.m_turnFront, lvl );
}

/**
 * @brief The enduro and, on road wheels with a short beak, the supermoto: tall and slim, a beak of a mudguard, a long
 *        flat seat rising to the tank, a number-plate lamp, hand guards and a high pipe.
 * @param[out] fr    what stands still against the machine
 * @param[out] ft    what steers
 * @param[in]  ride  which, and whose
 * @param[in]  l     the layout
 * @param[in]  lvl   how finely
 */
void trail( MeshBuilder &fr, MeshBuilder &ft, const Ride &ride, const Layout &l, LevelE lvl )
{
    const Color     c = ride.m_paint;
    const bool      far = lvl == AFAR, road = ride.m_kind == TwoE::SUPERMOTO;
    const TwoShape &s = twoShape( ride.m_kind );
    const float     seat = l.m_seat, d = seat - 0.95f;   // all the body sits so much lower on road wheels
    const Vector3   head = onSteering( l, l.m_head );
    const Color     white{ 236, 236, 232, 255 }, plate = c.r > 225 && c.g > 225 ? Color{ 34, 36, 42, 255 } : white;
    rod( fr, { head, { 0.0f, 0.74f + d, -0.04f }, { 0.0f, 0.42f, -0.14f } }, 0.033f, Dark, Gloss, lvl );
    rod( fr, { head, { 0.0f, 0.34f, 0.22f }, { 0.0f, 0.30f, -0.10f } }, 0.028f, Dark, Gloss, lvl );
    pair( fr, { 0.07f, 0.56f, -0.14f }, { 0.09f, 0.84f + d, -0.62f }, 0.018f, Dark, Gloss, lvl );
    crankcase( fr, 0.04f, 0.40f, { 0.11f, 0.11f, 0.17f }, lvl );
    cylinder( fr, { 0.0f, 0.46f, 0.08f }, 14.0f, 0.095f, 0.24f, lvl );
    // The skid plate, the high pipe up the right side.
    if ( !far )
        panel( fr, { { -0.10f, 0.08f, 0.26f, 0.31f }, { 0.18f, 0.09f, 0.26f, 0.32f }, { 0.28f, 0.05f, 0.34f, 0.40f } }, Silver,
               Chrome, far );
    rod( fr, { { 0.07f, 0.64f, 0.14f }, { 0.13f, 0.50f, 0.24f }, { 0.16f, 0.62f, -0.06f }, { 0.17f, 0.74f + d, -0.42f } },
         0.028f, Silver, Chrome, lvl );
    fr.limb( { 0.17f, 0.74f + d, -0.42f }, { 0.18f, 0.82f + d, -0.95f }, 0.052f, 0.06f, far ? 3 : 8, Silver, Chrome, 0 );
    // The slim tank with its shrouds reaching forward, and the long flat seat.
    panel( fr, { { 0.02f, 0.10f, 0.76f + d, seat }, { 0.18f, 0.13f, 0.70f + d, seat + 0.10f },
                 { 0.34f, 0.11f, 0.74f + d, seat + 0.09f }, { 0.44f, 0.05f, 0.82f + d, seat + 0.02f } },
           c, Gloss, far );
    for ( float side : { -1.0f, 1.0f } )
    {
        const Vector3 a{ side * 0.12f, seat + 0.05f, 0.10f }, b{ side * 0.17f, seat + 0.02f, 0.42f },
            e{ side * 0.14f, seat - 0.22f, 0.36f }, f{ side * 0.11f, seat - 0.17f, 0.06f };
        fr.quad( a, b, e, f, c, Gloss );
    }
    panel( fr, { { -0.72f, 0.05f, seat - 0.05f, seat - 0.005f }, { -0.45f, 0.085f, seat - 0.09f, seat },
                 { 0.04f, 0.085f, seat - 0.10f, seat + 0.005f }, { 0.14f, 0.05f, seat - 0.05f, seat + 0.05f } },
           Seat, Matt, far );
    // Side panels and the slim rear mudguard.
    for ( float side : { -1.0f, 1.0f } )
        fr.quad( { side * 0.09f, seat - 0.06f, -0.10f }, { side * 0.11f, seat - 0.05f, -0.66f },
                 { side * 0.10f, seat - 0.19f, -0.58f }, { side * 0.11f, seat - 0.30f, -0.14f }, plate, Gloss );
    panel( fr, { { -0.99f, 0.035f, seat - 0.015f, seat + 0.015f }, { -0.82f, 0.085f, seat - 0.07f, seat - 0.02f },
                 { -0.55f, 0.095f, seat - 0.13f, seat - 0.05f } },
           c, Gloss, far );
    rearEnd( fr, l, { 0.06f, 0.70f + d, -0.40f }, lvl );
    tailEnd( fr, s, lvl );
    fork( ft, l, road ? Dark : Color{ 196, 160, 70, 255 }, 0.033f, lvl );
    bar( ft, l, road, lvl );
    // The lamp in its number plate, the beak high above the wheel (short on the supermoto), the hand guards.
    const Vector3 lamp = s.m_head;
    panel( ft, { { lamp.z - 0.09f, 0.11f, lamp.y - 0.11f, lamp.y + 0.10f },
                 { lamp.z - 0.03f, 0.09f, lamp.y - 0.10f, lamp.y + 0.09f } },
           plate, Gloss, far );
    ft.box( { lamp.x, lamp.y - 0.015f, lamp.z - 0.022f }, { 0.055f, 0.045f, 0.012f }, Head, Mat{ 0.7f, 0.3f } );
    const float tip = l.m_wheel[0].m_z + ( road ? 0.14f : 0.33f ), beak = lamp.y - 0.17f;
    panel( ft, { { lamp.z - 0.22f, 0.085f, beak - 0.06f, beak - 0.01f }, { lamp.z - 0.02f, 0.095f, beak - 0.035f, beak + 0.015f },
                 { tip, 0.03f, beak - 0.07f, beak - 0.045f } },
           c, Gloss, far );
    for ( float side : { -1.0f, 1.0f } )
        ft.box( { side * ( l.m_grip.x - 0.01f ), l.m_grip.y, l.m_grip.z + 0.06f }, { 0.055f, 0.045f, 0.012f }, c, Gloss );
    indicators( ft, s.m_turnFront, lvl );
}

/**
 * @brief The naked bike and, smaller and slimmer with a little fairing round its lamp, the 125: a sculpted tank with
 *        shrouds, the frame and the engine to be seen, a short raised tail and a short low pipe.
 * @param[out] fr    what stands still against the machine
 * @param[out] ft    what steers
 * @param[in]  ride  which, and whose
 * @param[in]  l     the layout
 * @param[in]  lvl   how finely
 */
void street( MeshBuilder &fr, MeshBuilder &ft, const Ride &ride, const Layout &l, LevelE lvl )
{
    const Color     c = ride.m_paint;
    const bool      far = lvl == AFAR, small = ride.m_kind == TwoE::LIGHT;
    const TwoShape &s = twoShape( ride.m_kind );
    const float     seat = l.m_seat, w = small ? 0.76f : 1.0f;
    const Vector3   head = onSteering( l, l.m_head );
    const Color     tubes = small ? Dark : Color{ 150, 40, 36, 255 };
    // The frame's tubes, plain to see, and the engine.
    pair( fr, { 0.05f, l.m_head, head.z }, { 0.13f * w, 0.55f, -0.14f }, 0.030f * w, tubes, Gloss, lvl );
    rod( fr, { head, { 0.0f, 0.36f, 0.24f }, { 0.0f, 0.30f, -0.10f }, { 0.0f, 0.55f, -0.14f } }, 0.024f, Dark, Gloss, lvl );
    pair( fr, { 0.09f * w, 0.56f, -0.16f }, { 0.08f * w, seat - 0.06f, -0.66f }, 0.018f, tubes, Gloss, lvl );
    crankcase( fr, 0.05f, 0.37f, { 0.15f * w, 0.13f * w, 0.19f * w }, lvl );
    if ( small )
        cylinder( fr, { 0.0f, 0.45f, 0.08f }, 25.0f, 0.085f, 0.18f, lvl );
    else
    {
        cylinder( fr, { -0.075f, 0.45f, 0.10f }, 28.0f, 0.075f, 0.20f, lvl );
        cylinder( fr, { 0.075f, 0.45f, 0.10f }, 28.0f, 0.075f, 0.20f, lvl );
        // The radiator before it and the headers coming down into the pipe.
        fr.box( { 0.0f, 0.54f, 0.34f }, { 0.11f, 0.10f, 0.02f }, Dark, Matt );
        for ( float x : { -0.07f, 0.07f } )
            rod( fr, { { x, 0.60f, 0.24f }, { x, 0.34f, 0.30f }, { x * 0.6f, 0.24f, 0.08f } }, 0.022f, Silver, Chrome, lvl );
    }
    // A short low pipe.
    rod( fr, { { 0.05f, 0.26f, 0.08f }, { 0.20f * w, 0.30f, -0.22f } }, 0.028f, Silver, Chrome, lvl );
    fr.limb( { 0.20f * w, 0.30f, -0.22f }, { 0.22f * w + 0.01f, 0.42f, -0.60f }, 0.05f * w, 0.062f * w, far ? 3 : 8,
             small ? Dark : Silver, Chrome, 0 );
    // The sculpted tank and the shrouds reaching forward and down from it.
    panel( fr, { { -0.08f, 0.09f * w, seat - 0.12f, seat + 0.02f }, { 0.08f, 0.17f * w, seat - 0.14f, seat + 0.13f },
                 { 0.24f, 0.18f * w, seat - 0.12f, seat + 0.16f }, { 0.40f, 0.09f * w, seat - 0.04f, seat + 0.09f } },
           c, Gloss, far );
    for ( float side : { -1.0f, 1.0f } )
    {
        const Vector3 a{ side * 0.17f * w, seat + 0.06f, 0.14f }, b{ side * 0.20f * w, seat + 0.01f, 0.46f },
            e{ side * 0.16f * w, seat - 0.17f, 0.38f }, f{ side * 0.15f * w, seat - 0.11f, 0.10f };
        fr.quad( a, b, e, f, c, Gloss );
    }
    // Seat and the short raised tail.
    panel( fr, { { -0.52f, 0.09f * w, seat - 0.02f, seat + 0.07f }, { -0.36f, 0.12f * w, seat - 0.09f, seat - 0.005f },
                 { -0.08f, 0.10f * w, seat - 0.11f, seat } },
           Seat, Matt, far );
    const float end = s.m_tail.z + 0.02f;
    panel( fr, { { end, 0.04f, s.m_tail.y - 0.03f, s.m_tail.y + 0.05f }, { -0.66f, 0.12f * w, seat - 0.07f, seat + 0.08f },
                 { -0.40f, 0.13f * w, seat - 0.17f, seat - 0.02f }, { -0.16f, 0.10f * w, seat - 0.24f, seat - 0.08f } },
           c, Gloss, far );
    rearEnd( fr, l, { 0.07f, seat - 0.10f, -0.46f }, lvl );
    tailEnd( fr, s, lvl );
    fork( ft, l, small ? Silver : Color{ 196, 160, 70, 255 }, small ? 0.026f : 0.036f, lvl );
    bar( ft, l, true, lvl );
    mudguard( ft, l.m_wheel[0].m_z, l.m_wheel[0].m_r, l.m_wheel[0].m_half + 0.015f, c, far ? 2 : 6, 45.0f, 140.0f );
    if ( small )
    {   // A little fairing round the lamp with its flyscreen.
        const Vector3 at = s.m_head;
        panel( ft, { { at.z - 0.20f, 0.06f, at.y - 0.09f, at.y + 0.08f }, { at.z - 0.10f, 0.15f, at.y - 0.12f, at.y + 0.13f },
                     { at.z - 0.025f, 0.10f, at.y - 0.09f, at.y + 0.09f } },
               c, Gloss, far );
        ft.ball( { at.x, at.y, at.z - 0.022f }, { 0.065f, 0.055f, 0.022f }, Head, far ? 0 : 1, Mat{ 0.7f, 0.3f } );
        screen( ft, { 0.0f, at.y + 0.11f, at.z - 0.09f }, 0.10f, { 0.0f, at.y + 0.22f, at.z - 0.18f }, 0.07f );
    }
    else
    {
        headlamp( ft, s.m_head, 0.095f, c, lvl );
        if ( !far ) ft.box( { 0.0f, s.m_head.y + 0.11f, s.m_head.z - 0.12f }, { 0.08f, 0.025f, 0.035f }, Dark, Gloss );
    }
    indicators( ft, s.m_turnFront, lvl );
}

/**
 * @brief The supersport: a full fairing with two headlights and a low bubble screen, clip-on bars, a high pointed tail,
 *        a wide rear tyre and a short pipe.
 * @param[out] fr    what stands still against the machine
 * @param[out] ft    what steers
 * @param[in]  ride  which, and whose
 * @param[in]  l     the layout
 * @param[in]  lvl   how finely
 */
void supersport( MeshBuilder &fr, MeshBuilder &ft, const Ride &ride, const Layout &l, LevelE lvl )
{
    const Color     c = ride.m_paint;
    const bool      far = lvl == AFAR;
    const TwoShape &s = twoShape( TwoE::SPORT );
    const Color     stripe = c.r > 225 && c.g > 225 ? Color{ 196, 34, 34, 255 } : Color{ 236, 236, 232, 255 };
    crankcase( fr, 0.0f, 0.36f, { 0.13f, 0.12f, 0.20f }, lvl );
    // The fairing: from the pointed nose down past the engine into the belly pan.
    panel( fr, { { 0.36f, 0.20f, 0.34f, 0.98f }, { 0.52f, 0.215f, 0.66f, 1.00f }, { 0.70f, 0.17f, 0.68f, 0.99f },
                 { 0.84f, 0.10f, 0.76f, 0.92f }, { 0.90f, 0.03f, 0.80f, 0.86f } },
           c, Gloss, far );
    panel( fr, { { -0.16f, 0.09f, 0.25f, 0.38f }, { 0.02f, 0.16f, 0.22f, 0.66f }, { 0.22f, 0.19f, 0.24f, 0.90f },
                 { 0.36f, 0.20f, 0.34f, 0.98f } },
           c, Gloss, far );
    for ( float side : { -1.0f, 1.0f } )
    {   // A dark vent and a flash of the second colour on the flank.
        fr.quad( { side * 0.205f, 0.62f, 0.30f }, { side * 0.215f, 0.68f, 0.46f }, { side * 0.19f, 0.46f, 0.30f },
                 { side * 0.185f, 0.42f, 0.14f }, Dark, Matt );
        fr.quad( { side * 0.218f, 0.80f, 0.60f }, { side * 0.222f, 0.74f, 0.58f }, { side * 0.19f, 0.34f, 0.06f },
                 { side * 0.185f, 0.42f, 0.04f }, stripe, Gloss );
    }
    screen( fr, { 0.0f, 0.99f, 0.74f }, 0.13f, { 0.0f, 1.15f, 0.56f }, 0.085f );
    // Twin headlights, narrow and slanted.
    for ( float side : { -1.0f, 1.0f } )
        fr.quad( { side * 0.02f, 0.84f, s.m_head.z }, { side * 0.13f, 0.89f, s.m_head.z - 0.085f },
                 { side * 0.125f, 0.93f, s.m_head.z - 0.09f }, { side * 0.02f, 0.885f, s.m_head.z - 0.012f }, Head,
                 Mat{ 0.7f, 0.3f } );
    // The tank with its hump, the seat and the high pointed tail.
    panel( fr, { { -0.12f, 0.09f, 0.66f, 0.80f }, { 0.04f, 0.16f, 0.66f, 0.96f }, { 0.22f, 0.18f, 0.68f, 1.00f },
                 { 0.40f, 0.12f, 0.74f, 0.96f } },
           c, Gloss, far );
    panel( fr, { { -0.50f, 0.08f, 0.77f, 0.86f }, { -0.30f, 0.10f, 0.72f, 0.835f }, { -0.10f, 0.08f, 0.70f, 0.82f } }, Seat,
           Matt, far );
    panel( fr, { { -0.98f, 0.035f, 0.945f, 0.985f }, { -0.80f, 0.11f, 0.85f, 1.00f }, { -0.55f, 0.13f, 0.74f, 0.89f },
                 { -0.28f, 0.11f, 0.64f, 0.78f } },
           c, Gloss, far );
    pair( fr, { 0.08f, 0.55f, -0.14f }, { 0.07f, 0.76f, -0.62f }, 0.022f, Dark, Gloss, lvl );
    // The short fat pipe under the right peg.
    fr.limb( { 0.12f, 0.28f, -0.06f }, { 0.23f, 0.34f, -0.30f }, 0.035f, 0.05f, far ? 3 : 8, Dark, Gloss, 0 );
    fr.limb( { 0.23f, 0.34f, -0.30f }, { 0.25f, 0.44f, -0.52f }, 0.062f, 0.070f, far ? 3 : 8, Silver, Chrome, 0 );
    rearEnd( fr, l, { 0.05f, 0.70f, -0.40f }, lvl );
    tailEnd( fr, s, lvl );
    fork( ft, l, Color{ 196, 160, 70, 255 }, 0.036f, lvl );
    bar( ft, l, false, lvl );
    if ( !far )
        for ( float side : { -1.0f, 1.0f } )
        {   // The mirrors stand on the fairing.
            rod( fr, { { side * 0.16f, 0.98f, 0.66f }, { side * 0.28f, 1.04f, 0.62f } }, 0.012f, Dark, Matt, lvl );
            fr.ball( { side * 0.31f, 1.05f, 0.62f }, { 0.06f, 0.032f, 0.022f }, c, 1, Gloss );
        }
    mudguard( ft, l.m_wheel[0].m_z, l.m_wheel[0].m_r, l.m_wheel[0].m_half + 0.015f, c, far ? 2 : 7, 40.0f, 150.0f );
    indicators( fr, s.m_turnFront, lvl );
}

/**
 * @brief The big touring enduro: a beak, a tall screen, wide bars with hand guards, a broad tank, crash bars, and on most
 *        machines aluminium cases at the sides and behind.
 * @param[out] fr    what stands still against the machine
 * @param[out] ft    what steers
 * @param[in]  ride  which, and whose
 * @param[in]  l     the layout
 * @param[in]  lvl   how finely
 */
void adventure( MeshBuilder &fr, MeshBuilder &ft, const Ride &ride, const Layout &l, LevelE lvl )
{
    const Color     c = ride.m_paint, alu{ 184, 186, 190, 255 };
    const bool      far = lvl == AFAR;
    const TwoShape &s = twoShape( TwoE::ADVENTURE );
    const uint64_t  draw = ( ride.m_look[0].m_key >> 7 ) % 4;   // 0: bare, 1: side cases, else the top case too
    const Vector3   head = onSteering( l, l.m_head );
    pair( fr, { 0.06f, l.m_head, head.z }, { 0.11f, 0.56f, -0.14f }, 0.033f, Dark, Gloss, lvl );
    pair( fr, { 0.09f, 0.60f, -0.16f }, { 0.10f, 0.84f, -0.72f }, 0.020f, Dark, Gloss, lvl );
    crankcase( fr, 0.05f, 0.40f, { 0.15f, 0.13f, 0.21f }, lvl );
    // A boxer's two cylinders out to the sides.
    for ( float side : { -1.0f, 1.0f } )
    {
        fr.limb( { side * 0.10f, 0.42f, 0.12f }, { side * 0.27f, 0.42f, 0.12f }, 0.075f, 0.085f, far ? 3 : 8, Engine,
                 Chrome, 0 );
        fr.ball( { side * 0.27f, 0.42f, 0.12f }, { 0.04f, 0.085f, 0.095f }, Silver, far ? 0 : 1, Chrome );
        // The crash bars round them and up to the tank.
        if ( !far )
            rod( fr, { { side * 0.08f, 0.30f, 0.26f }, { side * 0.33f, 0.40f, 0.24f }, { side * 0.31f, 0.66f, 0.26f },
                       { side * 0.14f, 0.80f, 0.34f } },
                 0.017f, Dark, Gloss, lvl );
    }
    if ( !far )
        panel( fr, { { -0.12f, 0.10f, 0.26f, 0.32f }, { 0.16f, 0.12f, 0.25f, 0.32f }, { 0.32f, 0.07f, 0.34f, 0.42f } }, alu,
               Chrome, far );
    // The broad tank, the fairing before it with its beak and tall screen.
    panel( fr, { { -0.08f, 0.11f, 0.78f, 0.90f }, { 0.10f, 0.22f, 0.70f, 1.05f }, { 0.28f, 0.23f, 0.68f, 1.10f },
                 { 0.44f, 0.15f, 0.76f, 1.05f } },
           c, Gloss, far );
    panel( fr, { { 0.42f, 0.17f, 0.76f, 1.10f }, { 0.58f, 0.17f, 0.90f, 1.16f }, { 0.72f, 0.10f, 0.98f, 1.15f } }, c, Gloss,
           far );
    panel( fr, { { 0.56f, 0.09f, 0.88f, 0.97f }, { 0.82f, 0.10f, 0.86f, 0.93f }, { 1.08f, 0.025f, 0.80f, 0.83f } }, c, Gloss,
           far );
    headlamp( fr, s.m_head, 0.075f, Dark, lvl );
    screen( fr, { 0.0f, 1.15f, 0.70f }, 0.15f, { 0.0f, 1.42f, 0.54f }, 0.12f );
    panel( fr, { { -0.58f, 0.10f, 0.82f, 0.94f }, { -0.36f, 0.14f, 0.80f, 0.90f }, { -0.08f, 0.10f, 0.78f, 0.90f } }, Seat,
           Matt, far );
    panel( fr, { { -1.00f, 0.05f, 0.90f, 0.95f }, { -0.78f, 0.14f, 0.80f, 0.93f }, { -0.45f, 0.12f, 0.66f, 0.84f },
                 { -0.18f, 0.10f, 0.58f, 0.78f } },
           c, Gloss, far );
    rod( fr, { { -0.13f, 0.95f, -0.62f }, { -0.13f, 0.95f, -0.98f }, { 0.13f, 0.95f, -0.98f }, { 0.13f, 0.95f, -0.62f } },
         0.014f, Dark, Matt, lvl );
    auto box = [&]( Vector3 at, Vector3 half )
    {
        if ( far )
            fr.box( at, half, alu, Chrome );
        else
        {
            if ( lvl == OWN )
                fr.roundBox( at, half, 0.035f, alu, Mat{ 0.0f, 0.45f }, 1 );
            else
                fr.box( at, half, alu, Mat{ 0.0f, 0.45f } );
            fr.box( { at.x, at.y + half.y * 0.55f, at.z }, { half.x + 0.004f, 0.008f, half.z + 0.004f }, Dark, Matt );
        }
    };
    if ( draw >= 1 )
        for ( float side : { -1.0f, 1.0f } ) box( { side * 0.315f, 0.68f, -0.78f }, { 0.095f, 0.17f, 0.23f } );
    if ( draw >= 2 ) box( { 0.0f, 1.12f, -0.90f }, { 0.20f, 0.13f, 0.17f } );
    // The pipe up to its big silencer on the right.
    rod( fr, { { 0.08f, 0.30f, 0.16f }, { 0.17f, 0.32f, -0.20f } }, 0.032f, Silver, Chrome, lvl );
    fr.limb( { 0.17f, 0.32f, -0.20f }, { 0.21f, 0.62f, -0.80f }, 0.05f, 0.072f, far ? 3 : 8, Silver, Chrome, 0 );
    rearEnd( fr, l, { 0.05f, 0.76f, -0.42f }, lvl );
    tailEnd( fr, s, lvl );
    fork( ft, l, Color{ 196, 160, 70, 255 }, 0.037f, lvl );
    bar( ft, l, true, lvl );
    for ( float side : { -1.0f, 1.0f } )
    {
        const Vector3 g = l.m_grip;
        ft.box( { side * ( g.x - 0.01f ), g.y, g.z + 0.065f }, { 0.06f, 0.05f, 0.014f }, Dark, Gloss );
        rod( ft, { { side * ( g.x + 0.045f ), g.y, g.z }, { side * ( g.x + 0.035f ), g.y, g.z + 0.065f } }, 0.012f, Dark,
             Matt, lvl );
    }
    mudguard( ft, l.m_wheel[0].m_z, l.m_wheel[0].m_r, l.m_wheel[0].m_half + 0.02f, Dark, far ? 2 : 5, 55.0f, 135.0f );
    indicators( fr, s.m_turnFront, lvl );
}

/**
 * @brief Builds the machine in its pieces: what stands still, what steers, and the wheels about their own middles.
 * @param[out] out   the pieces (the machine's only) and where its wheels go
 * @param[in]  ride  which
 * @param[in]  lvl   how finely
 */
void machine( RideParts &out, const Ride &ride, LevelE lvl )
{
    const Layout    &l = layoutOf( ride.m_kind );
    const bool       far = lvl == AFAR;
    const CarDetailE detail = far ? CarDetailE::FAR : CarDetailE::NEAR;
    MeshBuilder     &fr = out.m_frame, &ft = out.m_front;
    for ( int i = 0; i < 2; ++i ) out.m_axle[i] = { 0.0f, l.m_wheel[i].m_r, l.m_wheel[i].m_z };
    out.m_steerAt = onSteering( l, l.m_head );
    out.m_rake = l.m_rake * DEG2RAD;
    switch ( ride.m_kind )
    {
    case TwoE::CHOPPER:
    case TwoE::LONGFORK:
    case TwoE::BOBBER:
    case TwoE::BAGGER: chopper( fr, ft, ride, l, lvl ); break;
    case TwoE::ENDURO:
    case TwoE::SUPERMOTO: trail( fr, ft, ride, l, lvl ); break;
    case TwoE::NAKED:
    case TwoE::LIGHT: street( fr, ft, ride, l, lvl ); break;
    case TwoE::SPORT: supersport( fr, ft, ride, l, lvl ); break;
    case TwoE::ADVENTURE: adventure( fr, ft, ride, l, lvl ); break;
    case TwoE::MOTO:
        moto( fr, ride.m_paint, far );
        lamps( fr, twoShape( ride.m_kind ), far );
        for ( int i = 0; i < 2; ++i )
            placeWheel( out.m_wheel[i], { 0.0f, 0.0f, 0.0f }, 0.30f, Silver, far ? 0 : 1, 0.10f, 5, far ? 8 : 14 );
        return;
    case TwoE::TOURER:
        tourer( fr, ride.m_paint, far );   // its lamps are on it
        for ( int i = 0; i < 2; ++i )
            placeWheel( out.m_wheel[i], { 0.0f, 0.0f, 0.0f }, 0.31f, Engine, far ? 0 : 1, i ? 0.19f : 0.13f, 5,
                        far ? 8 : 14 );
        return;
    case TwoE::ELECTRIC:
        electric( fr, ride.m_paint, far );
        lamps( fr, twoShape( ride.m_kind ), far );
        return;
    default: buildScooter( fr, ride.m_paint, detail ); return;
    }
    for ( int i = 0; i < 2; ++i ) bikeWheel( out.m_wheel[i], l.m_wheel[i], l.m_spoked, l.m_knobby, lvl );
}

// ---- the people ------------------------------------------------------------------------------------------------------

/** @brief Where a rider's hips, hands and feet are. */
struct Pose
{
    Vector3 m_hip;      ///< the middle of the hips
    float   m_lean;     ///< how far the trunk leans forward (radians)
    Vector3 m_hand;     ///< the right hand (the left one mirrors it)
    Vector3 m_foot;     ///< the right foot's ankle
    float   m_knee;     ///< how far out the knees point
    float   m_elbow;    ///< how far out the elbows point
};

// The heights of the figure's joints (People.cpp).
constexpr float HipY = 0.90f;        ///< the hips
constexpr float KneeY = 0.43f;       ///< the knees
constexpr float AnkleY = 0.085f;     ///< the ankles
constexpr float ShoulderY = 1.41f;   ///< the shoulders
constexpr float ElbowY = 1.12f;      ///< the elbows
constexpr float NeckY = 1.52f;       ///< the neck, about which the head nods

/**
 * @brief The pose of the rider or of the passenger on a motorcycle.
 * @param[in] l        the layout
 * @param[in] pillion  the passenger: behind, the hands at the rider's waist
 * @return it
 */
Pose poseOf( const Layout &l, bool pillion )
{
    const Vector3 hip{ 0.0f, l.m_seat + 0.07f, l.m_hipZ };
    const Vector3 foot{ l.m_peg.x, l.m_peg.y + 0.05f, l.m_peg.z };
    if ( !pillion ) return { hip, l.m_lean * DEG2RAD, l.m_grip, foot, l.m_knee, l.m_elbow };
    const float lean = std::max( 4.0f, l.m_lean * 0.55f ) * DEG2RAD;
    const float waist = l.m_lean * DEG2RAD;
    return { { 0.0f, hip.y + 0.07f, hip.z - 0.30f },
             lean,
             { 0.155f, hip.y + 0.20f * std::cos( waist ), hip.z + 0.20f * std::sin( waist ) },
             { 0.21f, 0.46f, hip.z - 0.26f },
             0.3f,
             0.6f };
}

/**
 * @brief A point of the trunk or head of a standing figure, leant over and put on the seat.
 * @param[in] p     the point
 * @param[in] pose  the pose
 * @return where it goes
 */
Vector3 seated( Vector3 p, const Pose &pose )
{
    auto turn = []( Vector3 q, Vector3 about, float a )
    {   // Forward and down about an axis across.
        const float y = q.y - about.y, z = q.z - about.z, c = std::cos( a ), sn = std::sin( a );
        return Vector3{ q.x, about.y + y * c - z * sn, about.z + y * sn + z * c };
    };
    const Vector3 hips{ 0.0f, HipY, 0.0f };
    Vector3       q = p.y > HipY ? turn( p, hips, pose.m_lean ) : p;
    if ( p.y > NeckY - 0.05f )
    {   // The head comes up again to look down the road.
        const float t = clampf( ( p.y - ( NeckY - 0.05f ) ) / 0.08f, 0.0f, 1.0f );
        q = turn( q, turn( { 0.0f, NeckY, 0.0f }, hips, pose.m_lean ), -0.75f * pose.m_lean * t );
    }
    return Vector3Add( q, Vector3Subtract( pose.m_hip, hips ) );
}

/** @brief An arm or a leg bent to reach: its two bones from where they are in the figure to where they go. */
struct Bend
{
    Vector3    m_from[2];    ///< the upper joint: shoulder or hip, in the figure and posed
    Vector3    m_mid[2];     ///< elbow or knee
    Vector3    m_to[2];      ///< hand or ankle
    Quaternion m_turn[2];    ///< the turn of the upper and of the lower bone
    float      m_stretch;    ///< beyond 1 where the reach is too short

    /**
     * @brief Bends a limb so that its end lies on a target.
     * @param[in] from    the upper joint in the figure
     * @param[in] mid     the middle joint
     * @param[in] to      the end
     * @param[in] root    where the upper joint is
     * @param[in] target  where the end goes
     * @param[in] pole    where the middle joint points
     */
    Bend( Vector3 from, Vector3 mid, Vector3 to, Vector3 root, Vector3 target, Vector3 pole )
    {
        float         a = Vector3Distance( from, mid ), b = Vector3Distance( mid, to );
        const Vector3 reach = Vector3Subtract( target, root );
        const float   d = std::max( 0.05f, Vector3Length( reach ) );
        m_stretch = std::max( 1.0f, d / ( ( a + b ) * 0.999f ) );
        a *= m_stretch, b *= m_stretch;
        const Vector3 dir = Vector3Scale( reach, 1.0f / d );
        const float   along = clampf( ( a * a - b * b + d * d ) / ( 2.0f * d ), -a, a );
        const Vector3 out = Vector3Normalize( Vector3Subtract( pole, Vector3Scale( dir, Vector3DotProduct( pole, dir ) ) ) );
        const Vector3 joint = Vector3Add( root, Vector3Add( Vector3Scale( dir, along ),
                                                            Vector3Scale( out, std::sqrt( std::max( 0.0f, a * a - along * along ) ) ) ) );
        m_from[0] = from, m_mid[0] = mid, m_to[0] = to;
        m_from[1] = root, m_mid[1] = joint, m_to[1] = target;
        m_turn[0] = QuaternionFromVector3ToVector3( Vector3Normalize( Vector3Subtract( mid, from ) ),
                                                    Vector3Normalize( Vector3Subtract( joint, root ) ) );
        m_turn[1] = QuaternionFromVector3ToVector3( Vector3Normalize( Vector3Subtract( to, mid ) ),
                                                    Vector3Normalize( Vector3Subtract( target, joint ) ) );
    }

    /**
     * @brief Where a point of the limb goes.
     * @param[in] p      the point
     * @param[in] upper  it belongs to the upper bone
     * @return its place
     */
    Vector3 move( Vector3 p, bool upper ) const
    {
        const int     i = upper ? 0 : 1;
        const Vector3 bind = upper ? m_from[0] : m_mid[0], at = upper ? m_from[1] : m_mid[1];
        return Vector3Add( at, Vector3Scale( Vector3RotateByQuaternion( Vector3Subtract( p, bind ), m_turn[i] ), m_stretch ) );
    }
};

/** @brief What a rider wears on the head. */
enum class CrownE
{
    NOTHING,    ///< bare
    FULL,       ///< a full-face helmet
    OPEN        ///< an open one
};

/**
 * @brief Whether the riders of a motorcycle wear motorcycle clothes: boots, gloves and jackets.
 * @param[in] ride  which
 * @return true if they do
 */
bool geared( const Ride &ride )
{
    if ( chopperKind( ride.m_kind ) ) return true;
    const bool rich = ride.m_fleet == FleetE::EUROPE || ride.m_fleet == FleetE::BRITISH ||
                      ride.m_fleet == FleetE::NORTH_AMERICA || ride.m_fleet == FleetE::OCEANIA ||
                      ride.m_fleet == FleetE::EAST_ASIA;
    return rich && ( ride.m_kind == TwoE::TOURER || ride.m_kind == TwoE::ENDURO || ride.m_kind == TwoE::NAKED ||
                     ride.m_kind == TwoE::SPORT || ride.m_kind == TwoE::ADVENTURE || ride.m_kind == TwoE::SUPERMOTO );
}

/**
 * @brief Whether most of a part of the world drives on the left.
 * @param[in] fleet  the part of the world
 * @return true if it does
 */
bool fleetKeepsLeft( FleetE fleet )
{
    return fleet == FleetE::BRITISH || fleet == FleetE::OCEANIA || fleet == FleetE::SOUTH_ASIA;
}

/**
 * @brief A rider or passenger in the figure's own standing place: the figure (with the club's waistcoat, if any), on it
 *        boots, gloves, the jacket's stripe and what is on the head; then bent into the pose, the free hand out if the
 *        rider greets.
 * @param[in,out] mb    where the triangles go
 * @param[in]     ride  which
 * @param[in]     seat  0 the rider, 1 the passenger
 * @param[in]     lvl   how finely
 */
void mount( MeshBuilder &mb, const Ride &ride, int seat, LevelE lvl )
{
    const Look &look = ride.m_look[seat];
    const Color helmet = ride.m_helmet[seat];
    const bool  far = lvl == AFAR, rocker = look.m_rocker.m_on;   // a rocker's figure brings boots and gloves
    const bool  kit = !rocker && geared( ride ) && !( lvl == OWN && seat == 1 );
    const float armX = look.m_female ? 0.142f : 0.163f, clear = look.m_female ? 0.016f : 0.0f, handX = armX + 0.04f + clear;
    MeshBuilder         figure;
    const FigureDetailE fine = far ? FigureDetailE::FAR : FigureDetailE::NEAR;
    if ( ride.m_club >= 0 )
        buildClubMember( look, ride.m_club, figure, fine );
    else
        buildFigure( look, figure, fine );
    if ( kit )
    {
        const Color boot{ 30, 28, 28, 255 };
        buildBoots( figure, boot, far );
        for ( int side = 0; side < 2; ++side )
        {
            const float  sx = side == 0 ? -1.0f : 1.0f;
            const size_t first = figure.vertexCount();
            figure.ball( { sx * handX, 0.80f, 0.064f }, { 0.043f, 0.072f, 0.054f }, boot, far ? 0 : 1, Matt );
            figure.tagLimb( first, 2 + side, ShoulderY );
        }
        if ( !far && ( ride.m_kind == TwoE::SPORT || lvl == OWN ) )
        {   // A lighter band across the shoulders.
            const Color light = ColorBrightness( look.m_topColor, 0.55f );
            const float back = look.m_female ? -0.118f : -0.128f;
            figure.quad( { -0.15f, 1.31f, back }, { 0.15f, 1.31f, back }, { 0.15f, 1.355f, back }, { -0.15f, 1.355f, back }, light,
                         Gloss );
        }
    }
    CrownE crown = CrownE::NOTHING;
    if ( helmet.a != 0 )
    {
        if ( rocker )
            buildRockerHelmet( look, helmet, figure, fine );
        else
            crown = !chopperKind( ride.m_kind ) && geared( ride ) && !( lvl == OWN && seat == 1 ) ? CrownE::FULL : CrownE::OPEN;
    }
    const int sub = far ? 0 : 1;
    if ( crown == CrownE::FULL )
    {
        figure.ball( { 0.0f, 1.675f, 0.0f }, { 0.132f, 0.135f, 0.152f }, helmet, sub, Gloss );
        // The visor, bowed round the face.
        const size_t first = figure.vertexCount();
        for ( int i = 0; i < ( far ? 2 : 5 ); ++i )
        {
            const int n = far ? 2 : 5;
            auto      p = [n]( int k, float y )
            {
                const float a = ( -62.0f + 124.0f * static_cast<float>( k ) / static_cast<float>( n ) ) * DEG2RAD;
                return Vector3{ 0.134f * std::sin( a ), y, 0.157f * std::cos( a ) };
            };
            figure.quad( p( i, 1.648f ), p( i + 1, 1.648f ), p( i + 1, 1.712f ), p( i, 1.712f ), Color{ 24, 30, 42, 255 },
                         Mat{ 0.0f, 0.95f } );
        }
        figure.smoothNormals( first, 60.0f );
    }
    else if ( crown == CrownE::OPEN )
    {
        figure.ball( { 0.0f, 1.722f, -0.014f }, { 0.128f, 0.092f, 0.138f }, helmet, sub, Gloss );
        figure.ball( { 0.0f, 1.66f, -0.055f }, { 0.122f, 0.10f, 0.095f }, helmet, sub, Gloss );
    }
    const Pose pose = poseOf( layoutOf( ride.m_kind ), seat == 1 );
    // The bends of the two arms and legs: left first, as the figure's limbs are numbered.
    auto arm = [&]( float sx )
    {
        return Bend( { sx * armX, ShoulderY, 0.0f }, { sx * ( armX + 0.018f + clear * 0.5f ), ElbowY, 0.0f },
                     { sx * handX, 0.80f, 0.064f }, seated( { sx * armX, ShoulderY, 0.0f }, pose ),
                     { sx * pose.m_hand.x, pose.m_hand.y, pose.m_hand.z }, { sx * pose.m_elbow, -0.7f, -0.45f } );
    };
    auto leg = [&]( float sx )
    {
        const Vector3 root{ sx * 0.098f, pose.m_hip.y, pose.m_hip.z };
        return Bend( { sx * 0.083f, HipY, 0.0f }, { sx * 0.083f, KneeY, 0.0f }, { sx * 0.083f, AnkleY, 0.0f }, root,
                     { sx * pose.m_foot.x, pose.m_foot.y, pose.m_foot.z }, { sx * pose.m_knee, 0.4f, 1.0f } );
    };
    Bend       arms[2] = { arm( -1.0f ), arm( 1.0f ) };
    const Bend legs[2] = { leg( -1.0f ), leg( 1.0f ) };
    // Motorcyclists greet each other with the hand away from the oncoming side's throttle: held out low, two fingers
    // down. +x is the rider's left.
    const bool    greets = ride.m_greets && seat == 0;
    const float   free = fleetKeepsLeft( ride.m_fleet ) ? -1.0f : 1.0f;
    const Vector3 wave{ free * 0.56f, pose.m_hip.y + 0.22f, pose.m_hip.z + 0.14f };
    if ( greets )
        arms[free < 0.0f ? 0 : 1] = Bend( { free * armX, ShoulderY, 0.0f }, { free * ( armX + 0.018f + clear * 0.5f ), ElbowY, 0.0f },
                                          { free * handX, 0.80f, 0.064f }, seated( { free * armX, ShoulderY, 0.0f }, pose ), wave,
                                          { free * 0.5f, -1.0f, -0.2f } );
    mb.appendPosed( figure,
                    [&]( Vector3 p, int limb, float )
                    {
                        if ( limb == 2 || limb == 3 ) return arms[limb - 2].move( p, p.y >= ElbowY - 0.002f );
                        if ( limb < 0 ) return seated( p, pose );
                        const Bend &b = legs[limb % 2];
                        if ( p.y < AnkleY + 0.02f )   // the foot stays level on its peg
                            return Vector3Add( b.m_to[1], Vector3Subtract( p, b.m_to[0] ) );
                        return b.move( p, p.y >= KneeY - 0.002f );
                    },
                    { 0.0f, 0.0f, 0.0f }, 0.0f, 1.0f );
    if ( !greets ) return;
    // The two fingers, spread and pointing down and out.
    for ( float z : { -0.022f, 0.028f } )
        mb.limb( { wave.x, wave.y - 0.01f, wave.z + z * 0.5f }, { wave.x + free * 0.045f, wave.y - 0.115f, wave.z + z * 1.6f },
                 0.017f, 0.011f, far ? 3 : 6, look.m_skin, Matt, 0 );
}

/**
 * @brief Changes what a motorcycle's rider wears into motorcycle clothes where they are worn: leathers or a textile suit
 *        (the choppers' riders are rockers, rockerPerson()).
 * @param[in,out] look     the everyday look
 * @param[in]     kind     the machine
 * @param[in]     fleet    the part of the world
 * @param[in]     variant  0..RideVariants-1
 * @param[in]     seat     0 the rider, 1 the passenger
 */
void dress( Look &look, TwoE kind, FleetE fleet, int variant, int seat )
{
    Ride who;
    who.m_kind = kind;
    who.m_fleet = fleet;
    if ( !geared( who ) ) return;
    static const Color suits[RideVariants] = {
        { 34, 34, 38, 255 }, { 150, 38, 36, 255 }, { 84, 88, 96, 255 }, { 40, 68, 124, 255 } };
    const int n = ( variant + seat ) % RideVariants;
    look.m_full = FullE::NONE;
    look.m_top = TopE::JACKET;
    look.m_bottom = BottomE::TROUSERS;
    look.m_extras = 0;
    look.m_shoe = { 30, 28, 28, 255 };
    look.m_topColor = suits[n];
    look.m_bottomColor = n == 2 ? Color{ 62, 64, 70, 255 } : Color{ 36, 36, 40, 255 };
}

/**
 * @brief What a rocker rides in: a matt half shell or an open helmet where the country has one on nearly every head, on
 *        American roads half of them bare, elsewhere most with one.
 * @param[in,out] look     the rocker
 * @param[out]    helmet   the helmet (alpha 0: bare)
 * @param[in]     fleet    the part of the world
 * @param[in]     variant  which of the riders
 */
void rockerHeadgear( Look &look, Color &helmet, FleetE fleet, int variant )
{
    static const Color shells[4] = { { 24, 24, 26, 255 }, { 24, 24, 26, 255 }, { 62, 24, 24, 255 }, { 48, 52, 40, 255 } };
    const bool everyone = fleet == FleetE::EUROPE || fleet == FleetE::BRITISH || fleet == FleetE::OCEANIA ||
                          fleet == FleetE::EAST_ASIA;
    const bool worn = everyone || ( fleet == FleetE::NORTH_AMERICA ? variant % 2 != 0 : variant % 4 != 2 );
    helmet = worn ? shells[static_cast<size_t>( look.m_key % 4 )] : Color{ 0, 0, 0, 0 };
    if ( worn ) look.m_rocker.m_bandana = false;
    rockerRekey( look );
}

}   // namespace

Vector3 rideGrip( TwoE kind )
{
    return layoutOf( kind ).m_grip;
}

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
        { 2.42f, 0.88f, 390.0f, 0.95f, { 0.0f, 0.62f, -1.19f }, { 0.17f, 0.62f, -1.08f }, { 0.20f, 0.86f, 0.62f },
          { 0.0f, 0.92f, 0.70f } },
        { 2.14f, 0.88f, 210.0f, 0.95f, { 0.0f, 0.91f, -1.02f }, { 0.13f, 0.87f, -0.94f }, { 0.17f, 0.98f, 0.55f },
          { 0.0f, 1.00f, 0.66f } },
        { 2.06f, 0.82f, 270.0f, 1.05f, { 0.0f, 0.87f, -0.99f }, { 0.13f, 0.81f, -0.90f }, { 0.19f, 0.90f, 0.58f },
          { 0.0f, 0.92f, 0.72f } },
        { 2.04f, 0.72f, 275.0f, 1.15f, { 0.0f, 0.955f, -0.995f }, { 0.12f, 0.88f, -0.92f }, { 0.21f, 0.84f, 0.72f },
          { 0.0f, 0.87f, 0.90f } },
        { 2.24f, 0.96f, 340.0f, 1.0f, { 0.0f, 0.92f, -1.09f }, { 0.17f, 0.86f, -0.98f }, { 0.22f, 1.02f, 0.70f },
          { 0.0f, 1.04f, 0.82f } },
        { 2.04f, 0.86f, 205.0f, 1.05f, { 0.0f, 0.86f, -0.98f }, { 0.13f, 0.82f, -0.90f }, { 0.17f, 0.94f, 0.55f },
          { 0.0f, 0.96f, 0.66f } },
        { 1.92f, 0.74f, 205.0f, 0.85f, { 0.0f, 0.82f, -0.90f }, { 0.12f, 0.76f, -0.83f }, { 0.16f, 0.86f, 0.55f },
          { 0.0f, 0.90f, 0.70f } },
        { 2.42f, 0.88f, 390.0f, 0.95f, { 0.0f, 0.62f, -1.19f }, { 0.17f, 0.62f, -1.08f }, { 0.20f, 0.86f, 0.62f },
          { 0.0f, 0.92f, 0.70f } },
        { 2.42f, 0.88f, 340.0f, 0.95f, { 0.0f, 0.62f, -1.19f }, { 0.17f, 0.62f, -1.08f }, { 0.20f, 0.86f, 0.62f },
          { 0.0f, 0.92f, 0.70f } },
        { 2.42f, 0.88f, 460.0f, 0.95f, { 0.0f, 0.62f, -1.19f }, { 0.17f, 0.62f, -1.08f }, { 0.20f, 0.86f, 0.62f },
          { 0.0f, 0.92f, 0.70f } } };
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
        { { 46, 110, 190, 255 }, { 206, 46, 44, 255 }, { 236, 236, 232, 255 }, { 40, 42, 48, 255 } },
        { { 24, 24, 28, 255 }, { 176, 36, 30, 255 }, { 226, 120, 24, 255 }, { 60, 32, 96, 255 } },
        { { 40, 42, 44, 255 }, { 88, 96, 74, 255 }, { 214, 208, 190, 255 }, { 120, 30, 28, 255 } },
        { { 26, 32, 52, 255 }, { 24, 24, 28, 255 }, { 116, 24, 30, 255 }, { 196, 190, 176, 255 } } };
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
        const bool woman = seat ? true : variant == 1;
        if ( chopperKind( kind ) )
        {
            const uint64_t who = static_cast<uint64_t>( static_cast<int>( kind ) * 4000 + static_cast<int>( fleet ) * 100 +
                                                        variant * 10 + seat );
            ride.m_look[seat] = rockerPerson( fleet, hash64( who ), woman );
            rockerHeadgear( ride.m_look[seat], ride.m_helmet[seat], fleet, variant + seat * 2 );
            continue;
        }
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
        dress( look, kind, fleet, variant, seat );
        look.m_key = hash64( look.m_key * 31 + hash64( seed + 1000000u ) );
        ride.m_look[seat] = look;
    }
    return ride;
}

Look rockerLook( FleetE fleet, uint64_t seed )
{
    return rockerPerson( fleet, seed, hashFloat( seed, 0x3031u ) < 0.25f );   // about a quarter are women
}

Ride makeClubRide( int club, FleetE fleet, int variant )
{
    static constexpr TwoE kinds[ClubVariants] = { TwoE::LONGFORK, TwoE::CHOPPER, TwoE::BAGGER,   TwoE::BOBBER,
                                                  TwoE::CHOPPER,  TwoE::BAGGER,  TwoE::LONGFORK, TwoE::BOBBER };
    static const Color paints[ClubVariants] = { { 18, 18, 20, 255 }, { 38, 40, 46, 255 },    { 84, 18, 24, 255 },
                                                { 22, 34, 60, 255 }, { 24, 46, 36, 255 },    { 116, 120, 128, 255 },
                                                { 30, 26, 30, 255 }, { 140, 64, 20, 255 } };
    const int v = variant % ClubVariants;
    Ride      ride;
    ride.m_kind = v == 0 && club % 2 ? TwoE::BAGGER : kinds[v];   // the road captain's: long fork or full dress
    ride.m_fleet = fleet;
    ride.m_club = club;
    ride.m_paint = paints[static_cast<size_t>( ( v + std::max( club, 0 ) * 3 ) % ClubVariants )];
    ride.m_pillion = v == 3 || v == 6;
    for ( int seat = 0; seat < 2; ++seat )
    {
        const bool     woman = seat == 1 || v == 2 || v == 5;
        const uint64_t who = hash64( static_cast<uint64_t>( ( club + 1 ) * 1000 + static_cast<int>( fleet ) * 100 + v * 10 +
                                                            seat ) );
        ride.m_look[seat] = rockerPerson( fleet, who, woman );
        rockerHeadgear( ride.m_look[seat], ride.m_helmet[seat], fleet, v + seat );
    }
    return ride;
}

void buildRide( MeshBuilder &mb, const Ride &ride, CarDetailE detail, bool ridden )
{
    const LevelE lvl = detail == CarDetailE::FAR ? AFAR : detail == CarDetailE::PLAYER ? OWN : CLOSE;
    RideParts    parts;
    machine( parts, ride, lvl );
    mb.append( parts.m_frame, { 0.0f, 0.0f, 0.0f }, 0.0f, 1.0f );
    mb.append( parts.m_front, { 0.0f, 0.0f, 0.0f }, 0.0f, 1.0f );
    for ( int i = 0; i < 2; ++i ) mb.append( parts.m_wheel[i], parts.m_axle[i], 0.0f, 1.0f );
    if ( !ridden ) return;
    if ( ride.m_kind == TwoE::SCOOTER || ride.m_kind == TwoE::ELECTRIC )
    {   // On a scooter they sit, the feet on its floor.
        seatRider( mb, ride.m_look[0], ride.m_helmet[0], { 0.0f, 0.0f, 0.0f }, SeatLean, 1.0f, detail );
        if ( ride.m_pillion )
            seatRider( mb, ride.m_look[1], ride.m_helmet[1], { 0.0f, 0.04f, -0.32f }, SeatLean, 1.15f, detail );
        return;
    }
    mount( mb, ride, 0, lvl );
    if ( ride.m_pillion ) mount( mb, ride, 1, lvl );
}

void buildRideParts( RideParts &out, const Ride &ride, CarDetailE detail )
{
    const LevelE lvl = detail == CarDetailE::FAR ? AFAR : detail == CarDetailE::PLAYER ? OWN : CLOSE;
    out = RideParts();
    machine( out, ride, lvl );
    mount( out.m_rider, ride, 0, lvl );
    mount( out.m_pillion, ride, 1, lvl );
    out.m_eyes = seated( { 0.0f, 1.66f, 0.09f }, poseOf( layoutOf( ride.m_kind ), false ) );
}

Ride playerRide( TwoE kind, Color paint, Color leathers )
{
    Ride ride = makeRide( kind, FleetE::EUROPE, 3 );
    ride.m_paint = paint;
    ride.m_look[0].m_topColor = leathers;
    ride.m_look[0].m_bottomColor = leathers;
    if ( ride.m_look[0].m_rocker.m_on )
    {   // On a chopper in a leather jacket; a club's waistcoat goes over it (m_club).
        ride.m_look[0].m_top = TopE::JACKET;
        ride.m_look[0].m_rocker.m_top = RockTopE::LEATHER;
        ride.m_look[0].m_rocker.m_vest = false;
        ride.m_look[0].m_rocker.m_chaps = false;
        rockerRekey( ride.m_look[0] );
    }
    ride.m_helmet[0] = ColorBrightness( paint, 0.1f );
    // Whoever rides along is dressed for every day, not in the kind's gear: the plain motorcycle's pillion.
    const Ride plain = makeRide( TwoE::MOTO, FleetE::EUROPE, 3 );
    ride.m_look[1] = plain.m_look[1];
    ride.m_helmet[1] = plain.m_helmet[1];
    return ride;
}

}   // namespace sunstreak
