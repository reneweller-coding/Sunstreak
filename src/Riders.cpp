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
 * @brief The electric scooter: small wheels, a flat deck over its battery, slim rounded covers, no pipe.
 * @param[out] mb   where the triangles go
 * @param[in]  c    its paint
 * @param[in]  far  from afar
 */
void electric( MeshBuilder &mb, Color c, bool far )
{
    for ( float z : { 0.58f, -0.56f } )
        placeWheel( mb, { 0.0f, 0.22f, z }, 0.22f, Silver, far ? 0 : 1, 0.11f, 5, far ? 12 : 18 );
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
    static const Layout chopper{ { { 0.85f, 0.36f, 0.055f }, { -0.83f, 0.32f, 0.115f } }, 0.90f, 33.0f, 0.68f, -0.30f, -4.0f,
                                 { 0.385f, 1.08f, 0.18f }, { 0.23f, 0.32f, 0.40f }, 0.35f, 0.45f, true, false };
    static const Layout longfork{ { { 1.04f, 0.34f, 0.032f }, { -1.07f, 0.31f, 0.12f } }, 0.90f, 43.0f, 0.65f, -0.44f, -8.0f,
                                  { 0.36f, 1.36f, 0.10f }, { 0.21f, 0.36f, 0.30f }, 0.35f, 0.55f, true, false };
    static const Layout bobber{ { { 0.69f, 0.33f, 0.078f }, { -0.69f, 0.33f, 0.105f } }, 0.86f, 29.0f, 0.68f, -0.26f, 16.0f,
                                { 0.36f, 0.96f, 0.28f }, { 0.22f, 0.32f, 0.24f }, 0.45f, 0.45f, true, false };
    static const Layout bagger{ { { 0.91f, 0.33f, 0.068f }, { -0.78f, 0.31f, 0.11f } }, 0.90f, 28.0f, 0.70f, -0.28f, 2.0f,
                                { 0.40f, 1.12f, 0.22f }, { 0.27f, 0.30f, 0.30f }, 0.40f, 0.45f, false, false };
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
    case TwoE::CHOPPER: return chopper;
    case TwoE::LONGFORK: return longfork;
    case TwoE::BOBBER: return bobber;
    case TwoE::BAGGER: return bagger;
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

// ---- round shapes: everything of a motorcycle is turned, bent or lofted ----------------------------------------------

/** @brief What a surface is made of. */
struct Stuff
{
    Color m_col;               ///< its colour
    Mat   m_mat;               ///< its material
    bool  m_bright = false;    ///< polished metal: it mirrors sky and ground (mirrored())
};

const Stuff Chromed{ Silver, Chrome, true };                   ///< chrome
const Stuff Alloy{ { 176, 178, 184, 255 }, { 0.0f, 0.45f } };  ///< brushed aluminium
const Stuff Iron{ Engine, { 0.0f, 0.4f } };                    ///< cast engine parts
const Stuff Black{ { 30, 30, 34, 255 }, { 0.0f, 0.6f } };      ///< black lacquer
const Stuff Frame{ Dark, Gloss };                              ///< frame tubes
const Stuff Rubber{ { 32, 30, 32, 255 }, Matt };               ///< grips, hoses, pads
const Stuff Leather{ Seat, { 0.0f, 0.22f } };                  ///< seats
const Stuff Brown{ { 96, 58, 36, 255 }, { 0.0f, 0.22f } };     ///< a tan saddle
const Stuff Lens{ Head, { 0.7f, 0.3f } };                      ///< a headlight's glass
const Stuff Red{ Tail, { 0.5f, 0.3f } };                       ///< a tail light's
const Stuff Orange{ Amber, { 0.2f, 0.5f } };                   ///< an indicator's
const Stuff Glass{ { 62, 84, 104, 255 }, { 0.0f, 0.85f } };    ///< a tinted screen

/**
 * @brief How many steps a level spends on something round.
 * @param[in] lvl    how finely
 * @param[in] afar   from afar
 * @param[in] close  near
 * @param[in] own    as the player's own
 * @return the number
 */
int steps( LevelE lvl, int afar, int close, int own )
{
    return lvl == AFAR ? afar : lvl == CLOSE ? close : own;
}

/**
 * @brief What chrome shows where it faces: the bright sky above, a dark horizon, the warm ground below. The world shader
 *        has no mirror for it, so it is painted on.
 * @param[in] n  the surface's normal, pointing out
 * @return the colour there
 */
Color mirrored( Vector3 n )
{
    if ( n.y > 0.7f ) return { 120, 134, 162, 255 };
    if ( n.y > 0.25f ) return { 196, 200, 210, 255 };
    if ( n.y > -0.25f ) return { 56, 58, 68, 255 };
    if ( n.y > -0.65f ) return { 126, 114, 100, 255 };
    return { 168, 162, 154, 255 };
}

/** @brief A corner of a surface: where it is and where it faces. */
struct Vert
{
    Vector3 m_p;    ///< the point
    Vector3 m_n;    ///< the normal, pointing out
};

/**
 * @brief A smooth quad of four corners, in the colour of its stuff.
 * @param[out] mb  where the triangles go
 * @param[in]  a   first corner
 * @param[in]  b   second
 * @param[in]  c   third
 * @param[in]  d   fourth
 * @param[in]  s   what it is of
 */
void face( MeshBuilder &mb, const Vert &a, const Vert &b, const Vert &c, const Vert &d, const Stuff &s )
{
    const Color col = s.m_bright ? mirrored( Vector3Normalize( Vector3Add( Vector3Add( a.m_n, b.m_n ),
                                                                          Vector3Add( c.m_n, d.m_n ) ) ) )
                                 : s.m_col;
    if ( Vector3DistanceSqr( a.m_p, b.m_p ) > 1e-10f )
        mb.triN( a.m_p, b.m_p, c.m_p, a.m_n, b.m_n, c.m_n, col, s.m_mat );
    if ( Vector3DistanceSqr( c.m_p, d.m_p ) > 1e-10f )
        mb.triN( a.m_p, c.m_p, d.m_p, a.m_n, c.m_n, d.m_n, col, s.m_mat );
}

/** @brief A point of a turned shape's profile: how far along its axis, and how far from it. */
struct Turn
{
    float m_a;    ///< along the axis
    float m_r;    ///< from it
};

/**
 * @brief A surface of revolution, as on a lathe: a tyre, a rim, a lamp, a cylinder with its fins, a filter. Neighbouring
 *        parts of the profile that bend gently are smoothed, sharp steps keep their edge.
 * @param[out] mb     where the triangles go
 * @param[in]  at     the origin of the axis
 * @param[in]  axis   its direction
 * @param[in]  prof   the profile, the surface outside it when the axis points up the profile
 * @param[in]  sides  steps round
 * @param[in]  s      what it is of
 */
void turned( MeshBuilder &mb, Vector3 at, Vector3 axis, const std::vector<Turn> &prof, int sides, const Stuff &s )
{
    axis = Vector3Normalize( axis );
    const Vector3 ref = std::abs( axis.y ) < 0.9f ? Vector3{ 0, 1, 0 } : Vector3{ 0, 0, 1 };
    const Vector3 u = Vector3Normalize( Vector3CrossProduct( axis, ref ) ), v = Vector3CrossProduct( axis, u );
    // Each segment's normal in the plane of the profile (along the axis, away from it).
    std::vector<Vector2> seg;
    for ( size_t i = 0; i + 1 < prof.size(); ++i )
        seg.push_back( Vector2Normalize( { prof[i].m_r - prof[i + 1].m_r, prof[i + 1].m_a - prof[i].m_a } ) );
    auto normalAt = [&]( size_t i, size_t corner )
    {   // Segment i's normal at one of its ends, averaged with the neighbour there if they bend gently.
        const long other = corner == i ? static_cast<long>( i ) - 1 : static_cast<long>( i ) + 1;
        if ( other < 0 || other >= static_cast<long>( seg.size() ) ) return seg[i];
        const Vector2 o = seg[static_cast<size_t>( other )];
        return Vector2DotProduct( seg[i], o ) > 0.5f ? Vector2Normalize( Vector2Add( seg[i], o ) ) : seg[i];
    };
    auto vert = [&]( const Turn &t, Vector2 n, int k )
    {
        const float   a = Tau * static_cast<float>( k % sides ) / static_cast<float>( sides );
        const Vector3 d = Vector3Add( Vector3Scale( u, std::cos( a ) ), Vector3Scale( v, std::sin( a ) ) );
        return Vert{ Vector3Add( at, Vector3Add( Vector3Scale( axis, t.m_a ), Vector3Scale( d, t.m_r ) ) ),
                     Vector3Add( Vector3Scale( axis, n.x ), Vector3Scale( d, n.y ) ) };
    };
    for ( size_t i = 0; i + 1 < prof.size(); ++i )
    {
        const Vector2 n0 = normalAt( i, i ), n1 = normalAt( i, i + 1 );
        for ( int k = 0; k < sides; ++k )
            face( mb, vert( prof[i], n0, k ), vert( prof[i], n0, k + 1 ), vert( prof[i + 1], n1, k + 1 ),
                  vert( prof[i + 1], n1, k ), s );
    }
}

/**
 * @brief A point of the curve through a path's points (Catmull-Rom), so that a pipe bends without a kink.
 * @param[in] path  the points
 * @param[in] i     the piece from point i to the next
 * @param[in] t     0..1 along it
 * @return the point
 */
Vector3 curveAt( const std::vector<Vector3> &path, size_t i, float t )
{
    const Vector3 p1 = path[i], p2 = path[i + 1];
    const Vector3 p0 = i > 0 ? path[i - 1] : Vector3Subtract( Vector3Scale( p1, 2.0f ), p2 );
    const Vector3 p3 = i + 2 < path.size() ? path[i + 2] : Vector3Subtract( Vector3Scale( p2, 2.0f ), p1 );
    const float   t2 = t * t, t3 = t2 * t;
    auto          one = [&]( float a, float b, float c, float d )
    { return 0.5f * ( 2.0f * b + ( c - a ) * t + ( 2.0f * a - 5.0f * b + 4.0f * c - d ) * t2 + ( 3.0f * b - a - 3.0f * c + d ) * t3 ); };
    return { one( p0.x, p1.x, p2.x, p3.x ), one( p0.y, p1.y, p2.y, p3.y ), one( p0.z, p1.z, p2.z, p3.z ) };
}

/**
 * @brief A round rod bent smoothly through points: a tube of the frame, a handlebar, an exhaust pipe.
 * @param[out] mb     where the triangles go
 * @param[in]  path   the points (two or more)
 * @param[in]  r0     the radius at the first
 * @param[in]  r1     and at the last
 * @param[in]  s      what it is of
 * @param[in]  lvl    how finely
 * @param[in]  mouth  the last end is open: a lip and the dark inside of a pipe
 */
void pipe( MeshBuilder &mb, const std::vector<Vector3> &path, float r0, float r1, const Stuff &s, LevelE lvl,
           bool mouth = false )
{
    if ( path.size() < 2 || ( lvl == AFAR && std::max( r0, r1 ) < 0.0215f ) ) return;   // too thin to be seen from there
    const float thick = std::max( r0, r1 );
    const int   sides = lvl == AFAR ? 3 : thick < 0.014f ? steps( lvl, 3, 3, 5 ) : thick < 0.022f ? steps( lvl, 3, 3, 8 )
                                                                                           : steps( lvl, 3, 4, 10 );
    const int   per = path.size() == 2 || lvl == AFAR ? 1 : thick < 0.014f ? steps( lvl, 1, 1, 2 ) : steps( lvl, 1, 2, 3 );
    std::vector<Vector3> line;
    if ( lvl == AFAR && path.size() > 3 )
        line = { path.front(), path[path.size() / 2], path.back() };
    else
    {
        for ( size_t i = 0; i + 1 < path.size(); ++i )
            for ( int k = 0; k < per; ++k ) line.push_back( curveAt( path, i, static_cast<float>( k ) / static_cast<float>( per ) ) );
        line.push_back( path.back() );
    }
    // Its rings, the frame carried along so that nothing twists.
    std::vector<std::vector<Vert>> rings;
    Vector3                        u{ 0, 0, 0 };
    for ( size_t i = 0; i < line.size(); ++i )
    {
        const Vector3 dir = Vector3Normalize(
            Vector3Subtract( line[std::min( i + 1, line.size() - 1 )], line[i > 0 ? i - 1 : 0] ) );
        if ( i == 0 )
            u = Vector3CrossProduct( dir, std::abs( dir.y ) < 0.9f ? Vector3{ 0, 1, 0 } : Vector3{ 1, 0, 0 } );
        u = Vector3Normalize( Vector3Subtract( u, Vector3Scale( dir, Vector3DotProduct( u, dir ) ) ) );
        const Vector3     v = Vector3CrossProduct( dir, u );
        const float       r = lerpf( r0, r1, static_cast<float>( i ) / static_cast<float>( line.size() - 1 ) );
        std::vector<Vert> ring;
        for ( int k = 0; k < sides; ++k )
        {
            const float   a = Tau * static_cast<float>( k ) / static_cast<float>( sides );
            const Vector3 n = Vector3Add( Vector3Scale( u, std::cos( a ) ), Vector3Scale( v, std::sin( a ) ) );
            ring.push_back( { Vector3Add( line[i], Vector3Scale( n, r ) ), n } );
        }
        rings.push_back( std::move( ring ) );
    }
    for ( size_t i = 0; i + 1 < rings.size(); ++i )
        for ( int k = 0; k < sides; ++k )
        {
            const size_t a = static_cast<size_t>( k ), b = static_cast<size_t>( ( k + 1 ) % sides );
            face( mb, rings[i][a], rings[i][b], rings[i + 1][b], rings[i + 1][a], s );
        }
    if ( lvl == AFAR || thick < 0.014f ) return;
    // The ends.
    for ( int end = 0; end < 2; ++end )
    {
        const size_t  at = end == 0 ? 0 : line.size() - 1;
        const Vector3 out = Vector3Normalize( end == 0 ? Vector3Subtract( line[0], line[1] )
                                                       : Vector3Subtract( line[at], line[at - 1] ) );
        const bool    open = mouth && end == 1;
        const Vector3 mid = open ? Vector3Subtract( line[at], Vector3Scale( out, 0.03f ) )
                                 : Vector3Add( line[at], Vector3Scale( out, ( end == 0 ? r0 : r1 ) * 0.35f ) );
        for ( int k = 0; k < sides; ++k )
        {
            const size_t a = static_cast<size_t>( k ), b = static_cast<size_t>( ( k + 1 ) % sides );
            mb.triN( mid, rings[at][a].m_p, rings[at][b].m_p, out, out, out,
                     open ? Color{ 14, 12, 12, 255 } : s.m_bright ? Color{ 196, 200, 210, 255 } : s.m_col,
                     open ? Matt : s.m_mat );
        }
    }
}

/** @brief The ways a tank and its mudguards are painted. */
enum class SchemeE
{
    PLAIN,       ///< one colour
    TWOTONE,     ///< a second colour below, a pin stripe between
    STRIPES,     ///< two pin stripes
    FLAMES,      ///< flames from the front
    FLAKE,       ///< metal flake: a finer gloss
    MATT         ///< no gloss at all
};

/** @brief A machine's paint. */
struct Coat
{
    Color   m_col;                        ///< the main colour
    Mat     m_mat = Gloss;                ///< its gloss
    SchemeE m_scheme = SchemeE::PLAIN;    ///< what is painted on it
    Color   m_second{};                   ///< the second colour
    Color   m_trim{};                     ///< stripes and the flames' hearts
};

/**
 * @brief The paint of a machine: the V-twins of the long road each get a scheme by their colour and owner, so that a row
 *        of them does not look alike; the others are one colour.
 * @param[in] ride  which
 * @return the coat
 */
Coat coatOf( const Ride &ride )
{
    Coat c;
    c.m_col = ride.m_paint;
    if ( !chopperKind( ride.m_kind ) ) return c;
    const Color p = ride.m_paint;
    const bool  light = p.r + p.g + p.b > 450, warm = p.r > 150 && p.b < 90;
    const int   draw = static_cast<int>( ( p.r * 3u + p.g * 5u + p.b * 7u + ( ride.m_look[0].m_key >> 11 ) ) % 4u );
    static constexpr SchemeE of[4][4] = {
        { SchemeE::TWOTONE, SchemeE::FLAMES, SchemeE::FLAKE, SchemeE::STRIPES },    // cruiser
        { SchemeE::FLAMES, SchemeE::FLAKE, SchemeE::STRIPES, SchemeE::MATT },       // long fork
        { SchemeE::MATT, SchemeE::MATT, SchemeE::STRIPES, SchemeE::MATT },          // bobber
        { SchemeE::TWOTONE, SchemeE::STRIPES, SchemeE::FLAKE, SchemeE::PLAIN } };   // bagger
    const int row = ride.m_kind == TwoE::LONGFORK ? 1 : ride.m_kind == TwoE::BOBBER ? 2 : ride.m_kind == TwoE::BAGGER ? 3 : 0;
    c.m_scheme = of[row][draw];
    c.m_second = light ? Color{ 28, 28, 34, 255 } : Color{ 214, 204, 180, 255 };
    c.m_trim = light ? Color{ 150, 30, 30, 255 } : Color{ 226, 188, 96, 255 };
    if ( c.m_scheme == SchemeE::FLAMES )
    {
        c.m_second = warm ? Color{ 240, 196, 48, 255 } : Color{ 228, 96, 24, 255 };
        c.m_trim = warm ? Color{ 250, 232, 150, 255 } : Color{ 248, 196, 52, 255 };
    }
    if ( c.m_scheme == SchemeE::FLAKE ) c.m_mat = { 0.0f, 0.84f };
    if ( c.m_scheme == SchemeE::MATT ) c.m_mat = { 0.0f, 0.1f };
    return c;
}

/** @brief A line drawn across a painted body: what lies below it (a negative value) gets a colour. */
struct Cut
{
    int   m_kind;     ///< 0: a height line, 1: the flames' edge
    float m_at;       ///< the line's height (0..1 of the body) or the flames' length (0..1 from the front)
    Color m_col;      ///< the colour beyond it
};

/**
 * @brief Where a corner lies from a cut.
 * @param[in] cut  the line
 * @param[in] u    0 at the body's front, 1 at its back
 * @param[in] v    0 at its bottom, 1 at its top
 * @return below 0 on the painted side
 */
float cutSide( const Cut &cut, float u, float v )
{
    if ( cut.m_kind == 0 ) return v - cut.m_at - 0.08f * ( u - 0.5f );
    const float tongue = std::abs( std::sin( v * 9.5f + 0.7f ) );
    return u - cut.m_at * ( 0.35f + 0.65f * tongue * tongue * tongue );
}

/** @brief A corner of a painted body, with its place on it. */
struct Painted
{
    Vert  m_at;    ///< where
    float m_u;     ///< from the front
    float m_v;     ///< from the bottom
};

/**
 * @brief A triangle of a painted body, cut along the lines of its paint so that they stay crisp.
 * @param[out] mb    where the triangles go
 * @param[in]  tri   its corners
 * @param[in]  cuts  the lines, in the order they are painted
 * @param[in]  from  the first line still to apply
 * @param[in]  col   its colour so far
 * @param[in]  mat   its material
 */
void paint( MeshBuilder &mb, const Painted ( &tri )[3], const std::vector<Cut> &cuts, size_t from, Color col, Mat mat )
{
    if ( from >= cuts.size() )
    {
        mb.triN( tri[0].m_at.m_p, tri[1].m_at.m_p, tri[2].m_at.m_p, tri[0].m_at.m_n, tri[1].m_at.m_n, tri[2].m_at.m_n, col, mat );
        return;
    }
    const Cut &cut = cuts[from];
    float      f[3];
    for ( int i = 0; i < 3; ++i ) f[i] = cutSide( cut, tri[i].m_u, tri[i].m_v );
    // The polygon on each side of the line.
    for ( int side = 0; side < 2; ++side )
    {
        const float sign = side == 0 ? -1.0f : 1.0f;
        Painted     poly[4];
        int         n = 0;
        for ( int i = 0; i < 3; ++i )
        {
            const int j = ( i + 1 ) % 3;
            if ( f[i] * sign >= 0.0f ) poly[n++] = tri[i];
            if ( f[i] * f[j] < 0.0f )
            {
                const float t = f[i] / ( f[i] - f[j] );
                const Vert &a = tri[i].m_at, &b = tri[j].m_at;
                poly[n++] = { { Vector3Lerp( a.m_p, b.m_p, t ), Vector3Normalize( Vector3Lerp( a.m_n, b.m_n, t ) ) },
                              lerpf( tri[i].m_u, tri[j].m_u, t ), lerpf( tri[i].m_v, tri[j].m_v, t ) };
            }
        }
        for ( int i = 1; i + 1 < n; ++i )
            paint( mb, { poly[0], poly[i], poly[i + 1] }, cuts, from + 1, side == 0 ? cut.m_col : col, mat );
    }
}

/**
 * @brief The lines a coat paints over a body.
 * @param[in] c  the coat
 * @return them
 */
std::vector<Cut> cutsOf( const Coat &c )
{
    switch ( c.m_scheme )
    {
    case SchemeE::TWOTONE: return { { 0, 0.52f, c.m_trim }, { 0, 0.47f, c.m_second } };
    case SchemeE::STRIPES:
        return { { 0, 0.66f, c.m_trim }, { 0, 0.60f, c.m_col }, { 0, 0.52f, c.m_trim }, { 0, 0.49f, c.m_col } };
    case SchemeE::FLAMES: return { { 1, 0.95f, c.m_second }, { 1, 0.5f, c.m_trim } };
    default: return {};
    }
}

/**
 * @brief Lofts rows of points (all as long) into a smooth painted surface, its normals pointing away from the rows'
 *        middles.
 * @param[out] mb      where the triangles go
 * @param[in]  rows    the rows, along the body
 * @param[in]  mids    the middle of each
 * @param[in]  closed  a row's last point joins its first
 * @param[in]  coat    the paint
 */
void skin( MeshBuilder &mb, const std::vector<std::vector<Vector3>> &rows, const std::vector<Vector3> &mids, bool closed,
           const Coat &coat )
{
    const size_t n = rows[0].size(), m = rows.size();
    float        z0 = 1e9f, z1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
    for ( const std::vector<Vector3> &row : rows )
        for ( const Vector3 &p : row )
            z0 = std::min( z0, p.z ), z1 = std::max( z1, p.z ), y0 = std::min( y0, p.y ), y1 = std::max( y1, p.y );
    std::vector<Painted> at( n * m );
    for ( size_t r = 0; r < m; ++r )
        for ( size_t i = 0; i < n; ++i )
        {
            const size_t  i0 = closed ? ( i + n - 1 ) % n : i > 0 ? i - 1 : 0;
            const size_t  i1 = closed ? ( i + 1 ) % n : std::min( i + 1, n - 1 );
            const Vector3 round = Vector3Subtract( rows[r][i1], rows[r][i0] );
            const Vector3 along = Vector3Subtract( rows[std::min( r + 1, m - 1 )][i], rows[r > 0 ? r - 1 : 0][i] );
            const Vector3 out = Vector3Subtract( rows[r][i], mids[r] );
            Vector3       nrm = Vector3CrossProduct( round, along );
            if ( Vector3LengthSqr( nrm ) < 1e-12f ) nrm = out;
            if ( Vector3DotProduct( nrm, out ) < 0.0f ) nrm = Vector3Negate( nrm );
            const Vector3 p = rows[r][i];
            at[r * n + i] = { { p, Vector3Normalize( nrm ) }, ( z1 - p.z ) / std::max( 1e-3f, z1 - z0 ),
                              ( p.y - y0 ) / std::max( 1e-3f, y1 - y0 ) };
        }
    const std::vector<Cut> cuts = cutsOf( coat );
    for ( size_t r = 0; r + 1 < m; ++r )
        for ( size_t i = 0; i < ( closed ? n : n - 1 ); ++i )
        {
            const size_t  j = ( i + 1 ) % n;
            const Painted &a = at[r * n + i], &b = at[r * n + j], &c = at[( r + 1 ) * n + j], &d = at[( r + 1 ) * n + i];
            paint( mb, { a, b, c }, cuts, 0, coat.m_col, coat.m_mat );
            paint( mb, { a, c, d }, cuts, 0, coat.m_col, coat.m_mat );
        }
}

/**
 * @brief A rounded body lofted through cross-sections along z: a tank, a seat, a tail, a fairing, a case. The sections
 *        are joined by curves, their ends rounded off.
 * @param[out] mb     where the triangles go
 * @param[in]  parts  z, half width, bottom, top: in order along z
 * @param[in]  coat   the paint
 * @param[in]  lvl    how finely
 * @param[in]  x      where its middle lies across
 * @param[in]  boxy   the cross-section's exponent: 1 an ellipse, near 0 a box
 */
void body( MeshBuilder &mb, const std::vector<Station> &parts, const Coat &coat, LevelE lvl, float x = 0.0f,
           float boxy = 0.78f )
{
    std::vector<Station> line;
    if ( lvl == AFAR )
    {   // Two or three sections of four corners.
        line = { parts.front(), parts.back() };
        if ( parts.size() > 2 ) line.insert( line.begin() + 1, parts[parts.size() / 2] );
    }
    else
    {
        std::vector<Vector3> a, b;   // z, half width and bottom, top
        for ( const Station &q : parts ) a.push_back( { q.m_z, q.m_hw, q.m_yb } ), b.push_back( { q.m_yt, 0.0f, 0.0f } );
        const int per = steps( lvl, 1, 1, 3 );
        for ( size_t i = 0; i + 1 < parts.size(); ++i )
            for ( int k = 0; k < per; ++k )
            {
                const float   t = static_cast<float>( k ) / static_cast<float>( per );
                const Vector3 p = curveAt( a, i, t ), q = curveAt( b, i, t );
                line.push_back( { p.x, p.y, p.z, q.x } );
            }
        line.push_back( parts.back() );
        // Rounded ends, within the length the parts say.
        for ( int end = 0; end < 2; ++end )
        {
            const Station tip = end == 0 ? line.front() : line.back();
            const Station next = end == 0 ? line[1] : line[line.size() - 2];
            const float   in = std::copysign( std::min( 0.03f, std::abs( next.m_z - tip.m_z ) * 0.6f ), next.m_z - tip.m_z );
            const float   mid = ( tip.m_yb + tip.m_yt ) * 0.5f, high = ( tip.m_yt - tip.m_yb ) * 0.5f;
            const Station shoulder{ tip.m_z + in * 0.4f, tip.m_hw * 0.86f, mid - high * 0.86f, mid + high * 0.86f };
            const Station point{ tip.m_z, tip.m_hw * 0.45f, mid - high * 0.45f, mid + high * 0.45f };
            const Station full{ tip.m_z + in, tip.m_hw, tip.m_yb, tip.m_yt };
            std::vector<Station> cap{ point, shoulder, full };
            if ( lvl == CLOSE ) cap.erase( cap.begin() );   // near, one step rounds it enough
            if ( end == 0 )
            {
                line.erase( line.begin() );
                line.insert( line.begin(), cap.begin(), cap.end() );
            }
            else
            {
                line.pop_back();
                line.insert( line.end(), cap.rbegin(), cap.rend() );
            }
        }
    }
    float wide = 0.0f;
    for ( const Station &q : parts ) wide = std::max( wide, q.m_hw );
    const int                         n = wide < 0.065f ? steps( lvl, 4, 6, 8 ) : steps( lvl, 4, 8, 14 );
    std::vector<std::vector<Vector3>> rows;
    std::vector<Vector3>              mids;
    for ( const Station &q : line )
    {
        std::vector<Vector3> ring;
        const float          cy = ( q.m_yb + q.m_yt ) * 0.5f, hy = ( q.m_yt - q.m_yb ) * 0.5f;
        for ( int i = 0; i < n; ++i )
        {
            const float a = Tau * ( static_cast<float>( i ) + 0.5f ) / static_cast<float>( n );
            const float cs = std::cos( a ), sn = std::sin( a );
            ring.push_back( { x + q.m_hw * std::copysign( std::pow( std::abs( cs ), boxy ), cs ),
                              cy + hy * std::copysign( std::pow( std::abs( sn ), boxy ), sn ), q.m_z } );
        }
        rows.push_back( std::move( ring ) );
        mids.push_back( { x, cy, q.m_z } );
    }
    skin( mb, rows, mids, true, coat );
    if ( lvl == AFAR ) return;
    for ( int end = 0; end < 2; ++end )
    {   // Closed at both ends.
        const std::vector<Vector3> &ring = end == 0 ? rows.front() : rows.back();
        const Vector3               mid = end == 0 ? mids.front() : mids.back();
        const Vector3 out{ 0.0f, 0.0f, ( end == 0 ) == ( rows.front()[0].z > rows.back()[0].z ) ? 1.0f : -1.0f };
        for ( int i = 0; i < n; ++i )
            mb.triN( mid, ring[static_cast<size_t>( i )], ring[static_cast<size_t>( ( i + 1 ) % n )], out, out, out, coat.m_col,
                     coat.m_mat );
    }
}

/**
 * @brief A body in one stuff.
 * @param[out] mb     where the triangles go
 * @param[in]  parts  as body()
 * @param[in]  s      what it is of
 * @param[in]  lvl    how finely
 * @param[in]  x      where its middle lies across
 * @param[in]  boxy   the cross-section's exponent
 */
void solid( MeshBuilder &mb, const std::vector<Station> &parts, const Stuff &s, LevelE lvl, float x = 0.0f, float boxy = 0.78f )
{
    body( mb, parts, Coat{ s.m_col, s.m_mat }, lvl, x, boxy );
}

/**
 * @brief A mudguard over a wheel: curved along and across, with a turned-in edge. It stays clear of the tyre's circle, or
 *        the shader would turn it with the wheel.
 * @param[out] mb    where the triangles go
 * @param[in]  w     the wheel
 * @param[in]  half  its half width
 * @param[in]  coat  the paint
 * @param[in]  from  where it begins, in degrees from ahead over the top
 * @param[in]  to    and where it ends
 * @param[in]  lvl   how finely
 */
void fender( MeshBuilder &mb, const Wheel &w, float half, const Coat &coat, float from, float to, LevelE lvl )
{
    const int along = std::max( 2, static_cast<int>( ( to - from ) / static_cast<float>( steps( lvl, 45, 14, 6 ) ) ) );
    const int across = steps( lvl, 3, 3, 9 );
    std::vector<std::vector<Vector3>> rows;
    std::vector<Vector3>              mids;
    for ( int i = 0; i <= along; ++i )
    {
        const float a = lerpf( from, to, static_cast<float>( i ) / static_cast<float>( along ) ) * DEG2RAD;
        auto        put = [&]( float x, float rad ) { return Vector3{ x, w.m_r + std::sin( a ) * rad, w.m_z + std::cos( a ) * rad }; };
        std::vector<Vector3> row;
        if ( lvl != AFAR ) row.push_back( put( -half * 0.86f, w.m_r + 0.028f ) );
        for ( int k = 0; k < across; ++k )
        {
            const float t = static_cast<float>( k ) / static_cast<float>( across - 1 ) * 2.0f - 1.0f;
            row.push_back( put( half * t, w.m_r + 0.036f + 0.034f * ( 1.0f - t * t ) ) );
        }
        if ( lvl != AFAR ) row.push_back( put( half * 0.86f, w.m_r + 0.028f ) );
        rows.push_back( std::move( row ) );
        mids.push_back( put( 0.0f, w.m_r - 0.05f ) );
    }
    skin( mb, rows, mids, false, coat );
}

/**
 * @brief A tinted screen bowed round the rider, from its foot up and back to its rounded top, with its edge.
 * @param[out] mb     where the triangles go
 * @param[in]  foot   the middle of its foot
 * @param[in]  halfA  half its width there
 * @param[in]  top    the middle of its top edge
 * @param[in]  halfB  half its width there
 * @param[in]  lvl    how finely
 */
void screen( MeshBuilder &mb, Vector3 foot, float halfA, Vector3 top, float halfB, LevelE lvl )
{
    const int                         n = steps( lvl, 2, 4, 10 ), m = steps( lvl, 1, 2, 5 );
    std::vector<std::vector<Vector3>> rows;
    std::vector<Vector3>              mids, edge;
    for ( int j = 0; j <= m; ++j )
    {
        const float          t = static_cast<float>( j ) / static_cast<float>( m );
        const Vector3        mid = Vector3Lerp( foot, top, t );
        const float          half = lerpf( halfA, halfB, t * t );
        std::vector<Vector3> row;
        for ( int i = 0; i <= n; ++i )
        {
            const float u = static_cast<float>( i ) / static_cast<float>( n ) * 2.0f - 1.0f;
            row.push_back( { u * half, mid.y - 0.05f * u * u * t, mid.z - 0.07f * u * u } );
        }
        if ( j == m ) edge = row;
        rows.push_back( std::move( row ) );
        mids.push_back( { 0.0f, mid.y, mid.z - 0.6f } );
    }
    skin( mb, rows, mids, false, Coat{ Glass.m_col, Glass.m_mat } );
    if ( lvl == OWN ) pipe( mb, edge, 0.006f, 0.006f, Black, lvl );
}

/**
 * @brief A wheel about its own middle, its axle along x: a tyre of round section, a rim with a lip, wire or cast spokes,
 *        the hub and a brake disc.
 * @param[out] mb      where the triangles go
 * @param[in]  w       its size
 * @param[in]  spoked  wire spokes (else cast ones)
 * @param[in]  knobby  with knobs
 * @param[in]  white   with white walls
 * @param[in]  lvl     how finely
 */
void bikeWheel( MeshBuilder &mb, const Wheel &w, bool spoked, bool knobby, bool white, LevelE lvl )
{
    const int   n = steps( lvl, 12, 20, 36 );   // (the spin's marks are fewer than these)
    const float r = w.m_r, h = w.m_half, tube = std::min( 0.095f, 0.55f * h + 0.04f ), in = r - tube;
    const float outer = knobby ? r - 0.012f : r;
    // The tyre: a section as round as a tube's, from the rim over the crown to the rim.
    std::vector<Turn> tyre;
    if ( lvl == AFAR )
        tyre = { { -h, in }, { 0.0f, outer }, { h, in } };
    else
    {
        const int m = steps( lvl, 2, 4, 9 );
        for ( int i = 0; i <= m; ++i )
        {
            const float a = lerpf( -148.0f, 148.0f, static_cast<float>( i ) / static_cast<float>( m ) ) * DEG2RAD;
            const float sn = std::sin( a ), cs = std::cos( a );
            tyre.push_back( { h * std::copysign( std::pow( std::abs( sn ), 0.85f ), sn ), outer - tube * 0.5f + tube * 0.5f * cs } );
        }
    }
    const Stuff rubber{ Tyre, Matt };
    turned( mb, { 0, 0, 0 }, { 1, 0, 0 }, tyre, n, rubber );
    const Color rim = spoked ? Silver : Engine;
    if ( lvl == AFAR )
    {   // From afar the spokes are a dim plate.
        for ( int i = 0; i < n; ++i )
        {
            const float a = Tau * static_cast<float>( i ) / static_cast<float>( n ),
                        b = Tau * static_cast<float>( i + 1 ) / static_cast<float>( n );
            mb.tri( { 0, 0, 0 }, { 0.0f, std::sin( a ) * in, std::cos( a ) * in }, { 0.0f, std::sin( b ) * in, std::cos( b ) * in },
                    scaleColor( rim, spoked ? 0.45f : 0.55f ), Matt );
        }
        return;
    }
    if ( knobby )
        for ( int i = 0; i < n; ++i )
        {
            const float a = Tau * static_cast<float>( i ) / static_cast<float>( n ) + 0.1f, b = a + Tau * 0.45f / static_cast<float>( n );
            const float x = ( i % 2 ? 0.3f : -0.3f ) * h;
            auto        at = [&]( float px, float g ) { return Vector3{ px, std::sin( g ) * r, std::cos( g ) * r }; };
            mb.quad( at( x - h * 0.55f, a ), at( x + h * 0.55f, a ), at( x + h * 0.55f, b ), at( x - h * 0.55f, b ), Tyre, Matt );
        }
    if ( white )
        for ( float side : { -1.0f, 1.0f } )
            turned( mb, { 0, 0, 0 }, { side, 0, 0 },
                    { { h * 0.93f, in + tube * 0.62f }, { h + 0.004f, in + tube * 0.40f }, { h * 0.90f, in + tube * 0.14f } }, n,
                    Stuff{ { 226, 222, 208, 255 }, { 0.0f, 0.2f } } );
    // The rim: two lips and the well between them.
    const Stuff        metal = spoked ? Chromed : Stuff{ Engine, { 0.0f, 0.6f } };
    const float        e = h * 0.72f;
    std::vector<Turn>  hoop{ { -e, in - 0.030f }, { -e, in + 0.008f }, { -e * 0.5f, in - 0.024f }, { e * 0.5f, in - 0.024f },
                             { e, in + 0.008f }, { e, in - 0.030f } };
    if ( lvl == CLOSE ) hoop = { { -e, in + 0.006f }, { 0.0f, in - 0.022f }, { e, in + 0.006f } };
    turned( mb, { 0, 0, 0 }, { 1, 0, 0 }, hoop, n, metal );
    // The hub, its ends domed.
    const float hub = spoked ? 0.042f : 0.055f;
    std::vector<Turn> drum{ { -h - 0.02f, 0.0f }, { -h - 0.012f, hub * 0.6f }, { -h * 0.7f, hub }, { h * 0.7f, hub },
                            { h + 0.012f, hub * 0.6f }, { h + 0.02f, 0.0f } };
    if ( lvl == CLOSE ) drum = { { -h - 0.02f, 0.0f }, { -h * 0.7f, hub }, { h * 0.7f, hub }, { h + 0.02f, 0.0f } };
    turned( mb, { 0, 0, 0 }, { 1, 0, 0 }, drum, steps( lvl, 6, 6, 12 ), Chromed );
    const float to = in - 0.022f;
    auto        at = []( float x, float rad, float a ) { return Vector3{ x, std::sin( a ) * rad, std::cos( a ) * rad }; };
    if ( spoked )
    {
        const int spokes = steps( lvl, 0, 16, 36 );
        for ( int k = 0; k < spokes; ++k )
        {   // Wire spokes run crosswise from the hub's two flanges.
            const float a = Tau * static_cast<float>( k ) / static_cast<float>( spokes );
            const float from = k % 2 ? h * 0.6f : -h * 0.6f, turn = k % 4 < 2 ? 0.55f : -0.55f;
            const Vector3 p = at( from, hub * 0.9f, a ), q = at( 0.0f, to, a + turn ),
                          d = at( 0.0f, lvl == OWN ? 0.0028f : 0.0045f, a + PI * 0.5f );
            mb.quad( Vector3Subtract( p, d ), Vector3Add( p, d ), Vector3Add( q, d ), Vector3Subtract( q, d ), Silver, Chrome );
        }
    }
    else
        for ( int k = 0; k < 6; ++k )
        {   // Cast ones, rounded and a little swept.
            const float   a = Tau * static_cast<float>( k ) / 6.0f;
            const Vector3 bend = at( 0.0f, to * 0.55f, a + 0.10f );
            const int     sides = steps( lvl, 3, 4, 8 );
            mb.limb( at( 0.0f, hub * 0.7f, a ), bend, 0.024f, 0.018f, sides, Engine, { 0.0f, 0.6f }, 0 );
            mb.limb( bend, at( 0.0f, to + 0.012f, a + 0.26f ), 0.018f, 0.015f, sides, Engine, { 0.0f, 0.6f }, 0 );
        }
    const float disc = std::min( 0.15f, in * 0.72f );
    for ( float side : { -1.0f, 1.0f } )
    {
        std::vector<Turn> plate{ { h * 0.7f + 0.012f, disc * 0.66f }, { h * 0.7f + 0.016f, disc * 0.70f },
                                 { h * 0.7f + 0.012f, disc } };
        if ( lvl == CLOSE ) plate = { { h * 0.7f + 0.014f, disc * 0.66f }, { h * 0.7f + 0.014f, disc } };
        turned( mb, { 0, 0, 0 }, { side, 0, 0 }, plate, n, Alloy );
        if ( h > 0.07f || lvl == CLOSE ) break;   // one disc on a wide rear wheel, and near only one is seen
    }
}

/**
 * @brief A round headlight: a domed shell, a bright bezel and a glass lens.
 * @param[out] mb     where the triangles go
 * @param[in]  at     the front of the lens
 * @param[in]  r      its radius
 * @param[in]  shell  the housing's stuff
 * @param[in]  lvl    how finely
 */
void headlamp( MeshBuilder &mb, Vector3 at, float r, const Stuff &shell, LevelE lvl )
{
    if ( lvl == AFAR )
    {
        const float a = r * 0.8f;
        mb.quad( { at.x - a, at.y - a, at.z }, { at.x + a, at.y - a, at.z }, { at.x + a, at.y + a, at.z },
                 { at.x - a, at.y + a, at.z }, Head, Mat{ 0.7f, 0.3f } );
        mb.limb( { at.x, at.y, at.z - 0.13f }, { at.x, at.y, at.z - 0.005f }, r * 0.4f, r, 4, shell.m_col, shell.m_mat, 0 );
        return;
    }
    const int   sides = steps( lvl, 4, 8, 18 );
    const float d = r * 1.55f;
    if ( lvl == CLOSE )
    {
        turned( mb, at, { 0, 0, 1 }, { { -d, 0.0f }, { -d * 0.6f, r * 0.9f }, { -0.012f, r * 1.1f } }, sides, shell );
        turned( mb, at, { 0, 0, 1 }, { { -0.012f, r * 1.1f }, { -0.008f, r * 0.9f } }, sides, Chromed );
        turned( mb, at, { 0, 0, 1 }, { { -0.008f, r * 0.9f }, { 0.0f, 0.0f } }, sides, Lens );
        return;
    }
    turned( mb, at, { 0, 0, 1 },
            { { -d, 0.0f }, { -d * 0.9f, r * 0.45f }, { -d * 0.65f, r * 0.82f }, { -d * 0.35f, r * 1.04f }, { -0.022f, r * 1.1f } },
            sides, shell );
    turned( mb, at, { 0, 0, 1 }, { { -0.022f, r * 1.1f }, { -0.006f, r * 1.07f }, { -0.012f, r * 0.9f } }, sides, Chromed );
    turned( mb, at, { 0, 0, 1 }, { { -0.014f, r * 0.91f }, { -0.005f, r * 0.62f }, { 0.0f, 0.0f } }, sides, Lens );
}

/**
 * @brief A pair of indicators: little bullets on their stalks.
 * @param[out] mb   where the triangles go
 * @param[in]  at   the right one (the left one mirrors it)
 * @param[in]  lvl  how finely
 */
void indicators( MeshBuilder &mb, Vector3 at, LevelE lvl )
{
    for ( float side : { -1.0f, 1.0f } )
    {
        const float x = side * at.x, fore = at.z < 0.0f ? -1.0f : 1.0f;
        if ( lvl == AFAR )
        {   // A flat tile is enough.
            mb.quad( { x - 0.028f, at.y - 0.02f, at.z }, { x + 0.028f, at.y - 0.02f, at.z }, { x + 0.028f, at.y + 0.02f, at.z },
                     { x - 0.028f, at.y + 0.02f, at.z }, Amber, Orange.m_mat );
            continue;
        }
        pipe( mb, { { side * 0.04f, at.y, at.z - fore * 0.05f }, { x - side * 0.01f, at.y, at.z } }, 0.008f, 0.008f, Chromed, lvl );
        const Vector3 c{ x, at.y, at.z };
        const int     sides = steps( lvl, 3, 5, 12 );
        if ( lvl == CLOSE )
        {
            turned( mb, c, { 0, 0, fore }, { { -0.04f, 0.0f }, { -0.006f, 0.027f } }, sides, Chromed );
            turned( mb, c, { 0, 0, fore }, { { -0.006f, 0.027f }, { 0.021f, 0.0f } }, sides, Orange );
            continue;
        }
        turned( mb, c, { 0, 0, fore }, { { -0.04f, 0.0f }, { -0.028f, 0.018f }, { -0.006f, 0.027f }, { 0.008f, 0.025f } }, sides,
                Chromed );
        turned( mb, c, { 0, 0, fore }, { { 0.008f, 0.025f }, { 0.018f, 0.015f }, { 0.021f, 0.0f } }, sides, Orange );
    }
}

/**
 * @brief The tail lamp, the rear indicators and the number plate's board on its bracket at the very end.
 * @param[out] mb   where the triangles go
 * @param[in]  s    the kind
 * @param[in]  lvl  how finely
 */
void tailEnd( MeshBuilder &mb, const TwoShape &s, LevelE lvl )
{
    const Vector3 t = s.m_tail;
    if ( lvl == AFAR )
        mb.quad( { -0.055f, t.y - 0.033f, t.z }, { 0.055f, t.y - 0.033f, t.z }, { 0.055f, t.y + 0.033f, t.z },
                 { -0.055f, t.y + 0.033f, t.z }, Tail, Red.m_mat );
    else
        solid( mb, { { t.z, 0.05f, t.y - 0.03f, t.y + 0.03f }, { t.z + 0.035f, 0.045f, t.y - 0.026f, t.y + 0.026f } }, Red, lvl,
               0.0f, 0.6f );
    indicators( mb, s.m_turnRear, lvl );
    if ( lvl == AFAR ) return;
    const float z = -s.m_length * 0.5f, y = t.y - 0.22f;
    mb.roundBox( { 0.0f, y, z + 0.006f }, { 0.085f, 0.055f, 0.006f }, 0.006f, Dark, Matt, 1 );
    pipe( mb, { { 0.0f, y, z + 0.012f }, { 0.0f, t.y - 0.02f, t.z + 0.04f } }, 0.012f, 0.012f, Frame, lvl );
}

/**
 * @brief A coil spring round a damper.
 * @param[out] mb   where the triangles go
 * @param[in]  a    one end
 * @param[in]  b    the other
 * @param[in]  r    the coils' radius
 * @param[in]  s    what the coils are of
 * @param[in]  lvl  how finely
 */
void spring( MeshBuilder &mb, Vector3 a, Vector3 b, float r, const Stuff &s, LevelE lvl )
{
    const Vector3     d = Vector3Subtract( b, a );
    const float       len = Vector3Length( d );
    const int         coils = steps( lvl, 1, 2, 6 );
    std::vector<Turn> prof{ { 0.0f, r * 0.55f } };
    for ( int i = 0; i < coils; ++i )
    {
        const float p = len * 0.8f / static_cast<float>( coils ), at = len * 0.1f + p * static_cast<float>( i );
        prof.push_back( { at, r * 0.55f } );
        prof.push_back( { at + p * 0.5f, r } );
    }
    prof.push_back( { len * 0.9f, r * 0.55f } );
    prof.push_back( { len, r * 0.55f } );
    turned( mb, a, d, prof, steps( lvl, 3, 4, 9 ), s );
}

/**
 * @brief The swinging arm, the springs, the pegs and, for the player, the chain.
 * @param[out] mb    where the triangles go
 * @param[in]  l     the layout
 * @param[in]  top   where the springs hold the tail
 * @param[in]  pegs  with round pegs (else the builder has its own floorboards)
 * @param[in]  lvl   how finely
 */
void rearEnd( MeshBuilder &mb, const Layout &l, Vector3 top, bool pegs, LevelE lvl )
{
    const Wheel &w = l.m_wheel[1];
    const float  x = w.m_half + 0.056f;
    for ( float side : { -1.0f, 1.0f } )
    {
        pipe( mb, { { side * x, w.m_r, w.m_z }, { side * x * 0.8f, 0.42f, -0.14f } }, 0.026f, 0.032f, Iron, lvl );
        if ( lvl == AFAR ) continue;
        const Vector3 foot{ side * ( x + 0.01f ), w.m_r + 0.02f, w.m_z + 0.04f }, head{ side * ( x + 0.01f ), top.y, top.z };
        pipe( mb, { foot, head }, 0.016f, 0.016f, Chromed, lvl );
        spring( mb, Vector3Lerp( foot, head, 0.35f ), head, 0.033f, Chromed, lvl );
        if ( !pegs ) continue;
        pipe( mb, { { side * 0.08f, l.m_peg.y - 0.03f, l.m_peg.z }, { side * ( l.m_peg.x + 0.04f ), l.m_peg.y - 0.03f, l.m_peg.z } },
              0.016f, 0.02f, Rubber, lvl );
    }
    if ( lvl != OWN ) return;
    pipe( mb, { { -x - 0.012f, w.m_r + 0.075f, w.m_z }, { -x - 0.012f, 0.46f, -0.08f } }, 0.008f, 0.008f, Frame, lvl );
    pipe( mb, { { -x - 0.012f, w.m_r - 0.075f, w.m_z }, { -x - 0.012f, 0.36f, -0.08f } }, 0.008f, 0.008f, Frame, lvl );
    turned( mb, { -x - 0.012f, 0.41f, -0.08f }, { -1, 0, 0 }, { { -0.006f, 0.06f }, { 0.006f, 0.06f }, { 0.008f, 0.0f } }, 16,
            Alloy );
}

/**
 * @brief The fork: two round legs from the axle to the yoke above the steering head, their sliders thicker, and the two
 *        yokes.
 * @param[out] mb     where the triangles go
 * @param[in]  l      the layout
 * @param[in]  upper  the stuff of its upper tubes
 * @param[in]  r      their radius
 * @param[in]  lvl    how finely
 */
void fork( MeshBuilder &mb, const Layout &l, const Stuff &upper, float r, LevelE lvl )
{
    const Wheel  &w = l.m_wheel[0];
    const float   x = w.m_half + 0.052f;
    const Vector3 top = onSteering( l, l.m_head + 0.08f ), axle{ 0.0f, w.m_r, w.m_z };
    const Vector3 mid = Vector3Lerp( axle, top, std::min( 0.9f, ( w.m_r + 0.075f ) / Vector3Distance( axle, top ) ) );
    for ( float side : { -1.0f, 1.0f } )
    {
        pipe( mb, { { side * x, axle.y, axle.z }, { side * x, mid.y, mid.z } }, std::max( r * 0.9f, 0.022f ),
              std::max( r * 0.9f, 0.022f ), Alloy, lvl );
        // (From afar a little thinner, clear of the cowl before it.)
        const float thick = lvl == AFAR ? r - 0.003f : r;
        pipe( mb, { { side * x, mid.y, mid.z }, { side * x, top.y, top.z } }, thick, thick, upper, lvl );
    }
    if ( lvl == AFAR ) return;
    for ( float y : { l.m_head - 0.10f, l.m_head + 0.06f } )
    {
        const Vector3 at = onSteering( l, y );
        solid( mb, { { at.z - 0.03f, x + r, at.y - 0.016f, at.y + 0.016f }, { at.z + 0.035f, x + r * 0.6f, at.y - 0.014f, at.y + 0.014f } },
               upper.m_bright ? Alloy : Frame, lvl, 0.0f, 0.5f );
    }
}

/** @brief The shapes of a handlebar. */
enum class BarE
{
    FLAT,     ///< straight out from short risers
    BUCK,     ///< up and curved back
    APE       ///< high up
};

/**
 * @brief The handlebar with grips, switches, levers, mirrors up close and, for the player, the dials.
 * @param[out] mb       where the triangles go
 * @param[in]  l        the layout
 * @param[in]  shape    how it is bent
 * @param[in]  mirrors  with mirrors
 * @param[in]  lvl      how finely
 */
void bar( MeshBuilder &mb, const Layout &l, BarE shape, bool mirrors, LevelE lvl )
{
    const Vector3 g = l.m_grip, crown = onSteering( l, l.m_head + 0.08f );
    const float   half = g.x + 0.045f;
    const Stuff   tube = shape == BarE::FLAT ? Black : Chromed;
    for ( float side : { -1.0f, 1.0f } )
    {
        std::vector<Vector3> path;
        if ( shape == BarE::APE )
            path = { { side * 0.07f, crown.y, crown.z }, { side * 0.17f, crown.y + 0.08f, crown.z - 0.02f },
                     { side * 0.22f, lerpf( crown.y, g.y, 0.62f ), lerpf( crown.z, g.z, 0.5f ) },
                     { side * 0.25f, g.y - 0.02f, g.z + 0.02f }, { side * ( g.x - 0.055f ), g.y, g.z } };
        else if ( shape == BarE::BUCK )
            path = { { side * 0.06f, crown.y, crown.z }, { side * 0.16f, crown.y + 0.06f, crown.z - 0.01f },
                     { side * 0.24f, lerpf( crown.y, g.y, 0.8f ), lerpf( crown.z, g.z, 0.25f ) },
                     { side * ( g.x - 0.055f ), g.y, g.z } };
        else
            path = { { side * 0.05f, crown.y, crown.z }, { side * 0.10f, g.y - 0.01f, lerpf( crown.z, g.z, 0.6f ) },
                     { side * 0.19f, g.y, g.z + 0.015f }, { side * ( g.x - 0.055f ), g.y, g.z } };
        const float r = lvl == AFAR ? 0.022f : 0.016f;
        pipe( mb, path, r, r, tube, lvl );
        const Vector3 end{ side * half, g.y, g.z }, start{ side * ( g.x - 0.06f ), g.y, g.z };
        if ( lvl == AFAR )
        {
            pipe( mb, { start, end }, 0.026f, 0.026f, Rubber, lvl );
            continue;
        }
        pipe( mb, { start, end }, 0.026f, 0.026f, Rubber, lvl );
        const Vector3 box{ side * ( g.x - 0.08f ), g.y, g.z + 0.004f };
        mb.ball( box, { 0.024f, 0.028f, 0.028f }, Dark, steps( lvl, 0, 0, 1 ), Gloss );
        // The lever curving before the grip.
        pipe( mb, { { box.x, g.y, g.z + 0.03f }, { side * ( g.x - 0.04f ), g.y - 0.005f, g.z + 0.065f },
                    { side * ( half - 0.01f ), g.y - 0.01f, g.z + 0.06f } },
              0.007f, 0.006f, Chromed, lvl );
        if ( !mirrors ) continue;
        const Vector3 glass{ side * ( half - 0.01f ), g.y + 0.15f, g.z + 0.03f };
        pipe( mb, { box, { side * ( g.x - 0.05f ), g.y + 0.09f, g.z + 0.035f }, { glass.x - side * 0.025f, glass.y, glass.z } },
              0.007f, 0.007f, Chromed, lvl );
        const int sides = steps( lvl, 4, 8, 18 );
        turned( mb, glass, { 0, 0, 1 }, { { -0.012f, 0.044f }, { 0.004f, 0.047f }, { 0.018f, 0.030f }, { 0.024f, 0.0f } }, sides,
                Chromed );
        turned( mb, glass, { 0, 0, -1 }, { { 0.012f, 0.044f }, { 0.014f, 0.0f } }, sides, Glass );
    }
    if ( lvl != OWN ) return;   // nobody else sees them
    for ( float side : { -1.0f, 1.0f } )
    {   // Two small dials, low between the risers and leaning back to the rider's eyes.
        const Vector3 foot{ side * 0.048f, crown.y - 0.005f, crown.z + 0.035f }, axis{ 0.0f, 0.86f, -0.5f };
        turned( mb, foot, axis, { { 0.0f, 0.0f }, { 0.006f, 0.034f }, { 0.04f, 0.044f }, { 0.048f, 0.040f } },
                steps( lvl, 4, 8, 18 ), Chromed );
        turned( mb, foot, axis, { { 0.048f, 0.040f }, { 0.050f, 0.0f } }, steps( lvl, 4, 8, 18 ),
                Stuff{ { 232, 230, 218, 255 }, { 0.25f, 0.2f } } );
        const Vector3 face = Vector3Add( foot, Vector3Scale( axis, 0.053f ) );
        pipe( mb, { face, Vector3Add( face, { side * 0.02f, 0.015f, 0.026f } ) }, 0.0028f, 0.0028f,
              Stuff{ { 220, 50, 30, 255 }, Matt }, lvl );
    }
}

/**
 * @brief An air-cooled cylinder with its fins and its rocker cover, leaning along a direction.
 * @param[out] mb    where the triangles go
 * @param[in]  foot  where it stands on the crankcase
 * @param[in]  lean  how far it leans forward (degrees)
 * @param[in]  r     the fins' radius
 * @param[in]  len   its length
 * @param[in]  iron  the barrel's stuff
 * @param[in]  lvl   how finely
 */
void cylinder( MeshBuilder &mb, Vector3 foot, float lean, float r, float len, const Stuff &iron, LevelE lvl )
{
    const Vector3 d{ 0.0f, std::cos( lean * DEG2RAD ), std::sin( lean * DEG2RAD ) };
    if ( lvl == AFAR )
    {
        mb.limb( foot, Vector3Add( foot, Vector3Scale( d, len ) ), r, r * 0.8f, 3, iron.m_col, iron.m_mat, 0 );
        return;
    }
    const int         fins = steps( lvl, 0, 2, 5 ), sides = steps( lvl, 3, 6, 14 );
    const float       barrel = len * 0.76f, p = barrel / static_cast<float>( fins );
    std::vector<Turn> prof{ { 0.0f, r * 0.72f } };
    for ( int i = 0; i < fins; ++i )
    {
        const float at = p * static_cast<float>( i );
        prof.push_back( { at + p * 0.45f, r * 0.72f } );
        prof.push_back( { at + p * 0.55f, r } );
        prof.push_back( { at + p * 0.8f, r } );
        prof.push_back( { at + p * 0.9f, r * 0.72f } );
    }
    prof.push_back( { barrel, r * 0.72f } );
    turned( mb, foot, d, prof, sides, iron );
    turned( mb, foot, d,
            { { barrel, r * 0.72f }, { barrel + 0.01f, r * 0.88f }, { len - 0.025f, r * 0.86f }, { len, r * 0.6f }, { len + 0.012f, 0.0f } },
            sides, Chromed );
}

/**
 * @brief The big air-cooled V-twin with its round cases, its pushrod tubes and its air filter.
 * @param[out] mb    where the triangles go
 * @param[in]  z     its middle
 * @param[in]  y     and the crank's height
 * @param[in]  iron  the barrels' and cases' stuff
 * @param[in]  lvl   how finely
 */
void vtwin( MeshBuilder &mb, float z, float y, const Stuff &iron, LevelE lvl )
{
    body( mb, { { z - 0.30f, 0.07f, y - 0.06f, y + 0.07f }, { z - 0.14f, 0.11f, y - 0.11f, y + 0.11f },
                { z + 0.04f, 0.12f, y - 0.12f, y + 0.12f }, { z + 0.18f, 0.08f, y - 0.09f, y + 0.08f } },
          Coat{ iron.m_col, iron.m_mat }, lvl );
    cylinder( mb, { 0.0f, y + 0.06f, z + 0.05f }, 30.0f, 0.115f, 0.30f, iron, lvl );
    cylinder( mb, { 0.0f, y + 0.06f, z - 0.05f }, -30.0f, 0.115f, 0.30f, iron, lvl );
    if ( lvl == AFAR ) return;
    const int sides = steps( lvl, 4, 7, 18 );
    // The cam cover on the right and the long primary cover on the left.
    turned( mb, { 0.10f, y, z + 0.03f }, { 1, 0, 0 },
            { { 0.0f, 0.095f }, { 0.04f, 0.09f }, { 0.055f, 0.065f }, { 0.062f, 0.0f } }, sides, Chromed );
    turned( mb, { -0.10f, y, z + 0.02f }, { -1, 0, 0 },
            { { 0.0f, 0.10f }, { 0.045f, 0.095f }, { 0.062f, 0.06f }, { 0.068f, 0.0f } }, sides, Chromed );
    turned( mb, { -0.10f, y, z - 0.24f }, { -1, 0, 0 },
            { { 0.0f, 0.085f }, { 0.045f, 0.08f }, { 0.06f, 0.05f }, { 0.066f, 0.0f } }, sides, Chromed );
    pipe( mb, { { -0.135f, y + 0.07f, z }, { -0.135f, y + 0.06f, z - 0.24f } }, 0.02f, 0.02f, Chromed, lvl );
    pipe( mb, { { -0.135f, y - 0.07f, z }, { -0.135f, y - 0.06f, z - 0.24f } }, 0.02f, 0.02f, Chromed, lvl );
    for ( float fore : { -1.0f, 1.0f } )
        for ( float off : { -0.02f, 0.025f } )   // pushrod tubes up to the heads
            pipe( mb, { { 0.115f, y + 0.05f, z + fore * ( 0.04f + off ) }, { 0.085f, y + 0.30f, z + fore * ( 0.17f + off ) } }, 0.011f,
                  0.011f, Chromed, lvl );
    // The air filter between the barrels.
    turned( mb, { 0.09f, y + 0.20f, z }, { 1, 0, 0 },
            { { 0.0f, 0.07f }, { 0.02f, 0.095f }, { 0.085f, 0.095f }, { 0.11f, 0.08f }, { 0.122f, 0.03f }, { 0.125f, 0.0f } }, sides,
            Chromed );
}

/**
 * @brief A tank's filler cap.
 * @param[out] mb   where the triangles go
 * @param[in]  at   on the tank's top
 * @param[in]  lvl  how finely
 */
void filler( MeshBuilder &mb, Vector3 at, LevelE lvl )
{
    if ( lvl == AFAR ) return;
    turned( mb, at, { 0, 1, 0 }, { { -0.015f, 0.036f }, { 0.012f, 0.036f }, { 0.022f, 0.022f }, { 0.024f, 0.0f } },
            steps( lvl, 4, 8, 18 ), Chromed );
}

/**
 * @brief The classic cruiser: a raked fork, deep mudguards, a teardrop tank, a stepped seat with a backrest, a big V-twin
 *        and two long pipes on the right.
 * @param[out] fr    what stands still against the machine
 * @param[out] ft    what steers
 * @param[in]  ride  which, and whose
 * @param[in]  l     the layout
 * @param[in]  lvl   how finely
 */
void cruiser( MeshBuilder &fr, MeshBuilder &ft, const Ride &ride, const Layout &l, LevelE lvl )
{
    const Coat      coat = coatOf( ride );
    const bool      far = lvl == AFAR;
    const TwoShape &s = twoShape( TwoE::CHOPPER );
    const Vector3   head = onSteering( l, l.m_head );
    // The frame: a backbone, a down tube with the cradle under the engine, and the struts to the rear axle.
    pipe( fr, { head, { 0.0f, 0.72f, 0.14f }, { 0.0f, 0.68f, -0.14f }, { 0.0f, 0.54f, -0.42f } }, 0.034f, 0.03f, Frame, lvl );
    if ( !far )
    {
        for ( float side : { -1.0f, 1.0f } )
            pipe( fr, { head, { side * 0.07f, 0.40f, 0.34f }, { side * 0.11f, 0.20f, 0.14f }, { side * 0.11f, 0.20f, -0.22f },
                        { side * 0.10f, 0.52f, -0.42f } },
                  0.024f, 0.024f, Frame, lvl );
        // The oil tank under the seat.
        turned( fr, { 0.0f, 0.42f, -0.36f }, { 0, 1, 0 },
                { { -0.02f, 0.0f }, { 0.0f, 0.08f }, { 0.20f, 0.085f }, { 0.225f, 0.05f }, { 0.235f, 0.0f } }, steps( lvl, 4, 8, 18 ),
                Black );
    }
    vtwin( fr, 0.08f, 0.33f, coat.m_scheme == SchemeE::MATT ? Black : Iron, lvl );
    for ( int i = 0; i < 2; ++i )
    {   // Two long pipes, one above the other, sweeping back past the rear axle.
        const float lift = static_cast<float>( i ) * 0.115f, z = i ? -0.04f : 0.26f;
        pipe( fr, { { 0.07f, 0.50f - 0.02f * static_cast<float>( i ), z }, { 0.20f, 0.42f, z + 0.10f }, { 0.27f, 0.25f + lift, z },
                    { 0.29f, 0.25f + lift, -0.40f } },
              0.033f, 0.038f, Chromed, lvl );
        pipe( fr, { { 0.29f, 0.25f + lift, -0.40f }, { 0.30f, 0.28f + lift, -1.16f } }, 0.047f, 0.054f, Chromed, lvl, true );
    }
    // The teardrop tank with its cap and the dash on top.
    body( fr, { { -0.14f, 0.05f, 0.67f, 0.73f }, { -0.02f, 0.11f, 0.68f, 0.83f }, { 0.16f, 0.165f, 0.71f, 0.95f },
                { 0.32f, 0.15f, 0.76f, 0.99f }, { 0.45f, 0.05f, 0.83f, 0.93f } },
          coat, lvl );
    filler( fr, { 0.0f, 0.975f, 0.28f }, lvl );
    if ( !far ) pipe( fr, { { 0.0f, 0.985f, 0.18f }, { 0.0f, 0.90f, 0.02f } }, 0.018f, 0.014f, Chromed, lvl );
    // The stepped seat, the backrest behind it.
    solid( fr, { { -0.50f, 0.10f, 0.60f, 0.73f }, { -0.36f, 0.155f, 0.56f, 0.68f }, { -0.22f, 0.11f, 0.58f, 0.69f },
                 { -0.10f, 0.08f, 0.64f, 0.74f } },
           Leather, lvl );
    solid( fr, { { -0.78f, 0.06f, 0.70f, 0.77f }, { -0.62f, 0.115f, 0.68f, 0.79f }, { -0.47f, 0.09f, 0.66f, 0.74f } }, Leather, lvl );
    pipe( fr, { { 0.09f, 0.66f, -0.78f }, { 0.085f, 0.92f, -0.84f }, { 0.05f, 1.02f, -0.86f }, { -0.05f, 1.02f, -0.86f },
                { -0.085f, 0.92f, -0.84f }, { -0.09f, 0.66f, -0.78f } },
          0.016f, 0.016f, Chromed, lvl );
    if ( !far ) solid( fr, { { -0.875f, 0.07f, 0.85f, 0.97f }, { -0.82f, 0.075f, 0.85f, 0.98f } }, Leather, lvl );
    // The deep rear mudguard.
    fender( fr, l.m_wheel[1], 0.145f, coat, 30.0f, 160.0f, lvl );
    rearEnd( fr, l, { 0.13f, 0.66f, -0.64f }, true, lvl );
    tailEnd( fr, s, lvl );
    // The pegs far forward, and the levers to them.
    if ( !far )
        for ( float side : { -1.0f, 1.0f } )
            pipe( fr, { { side * 0.10f, 0.22f, 0.16f }, { side * 0.19f, l.m_peg.y - 0.03f, l.m_peg.z } }, 0.016f, 0.016f, Chromed, lvl );
    fork( ft, l, Chromed, 0.030f, lvl );
    bar( ft, l, BarE::BUCK, true, lvl );
    fender( ft, l.m_wheel[0], 0.085f, coat, 40.0f, 142.0f, lvl );
    headlamp( ft, s.m_head, 0.09f, Chromed, lvl );
    indicators( ft, s.m_turnFront, lvl );
}

/**
 * @brief The long-fork chopper: a very long, raked fork with a thin wheel and nothing over it, a rigid triangle of a
 *        frame, a small tank high on the backbone, a king-and-queen seat before a tall sissy bar, a high bar, a fat rear
 *        wheel and pipes swept up into fishtails.
 * @param[out] fr    what stands still against the machine
 * @param[out] ft    what steers
 * @param[in]  ride  which, and whose
 * @param[in]  l     the layout
 * @param[in]  lvl   how finely
 */
void longfork( MeshBuilder &fr, MeshBuilder &ft, const Ride &ride, const Layout &l, LevelE lvl )
{
    const Coat      coat = coatOf( ride );
    const bool      far = lvl == AFAR, coffin = ( ride.m_look[0].m_key >> 5 ) % 2 == 0;
    const TwoShape &s = twoShape( TwoE::LONGFORK );
    const Vector3   head = onSteering( l, l.m_head );
    const Wheel    &rear = l.m_wheel[1];
    // The rigid frame: a high backbone, two down tubes under the engine, and straight stays to the axle.
    pipe( fr, { head, { 0.0f, 0.84f, 0.10f }, { 0.0f, 0.62f, -0.34f }, { 0.0f, 0.54f, -0.56f } }, 0.032f, 0.03f, Frame, lvl );
    for ( float side : { -1.0f, 1.0f } )
    {
        pipe( fr, { head, { side * 0.08f, 0.42f, 0.30f }, { side * 0.11f, 0.19f, 0.10f }, { side * 0.14f, 0.19f, -0.36f },
                    { side * 0.19f, 0.21f, -0.70f }, { side * 0.19f, rear.m_r, rear.m_z } },
              0.024f, 0.024f, Frame, lvl );
        pipe( fr, { { side * 0.05f, 0.56f, -0.52f }, { side * 0.19f, 0.50f, -0.72f }, { side * 0.19f, rear.m_r, rear.m_z } }, 0.022f,
              0.022f, Frame, lvl );
    }
    vtwin( fr, 0.02f, 0.33f, coat.m_scheme == SchemeE::MATT ? Black : Iron, lvl );
    // The peanut or the coffin tank, high up.
    if ( coffin )
        body( fr, { { -0.04f, 0.055f, 0.83f, 0.90f }, { 0.20f, 0.11f, 0.86f, 1.00f }, { 0.44f, 0.055f, 0.93f, 1.01f } }, coat, lvl,
              0.0f, 0.42f );
    else
        body( fr, { { -0.02f, 0.045f, 0.84f, 0.90f }, { 0.10f, 0.105f, 0.83f, 0.99f }, { 0.28f, 0.11f, 0.86f, 1.03f },
                    { 0.42f, 0.05f, 0.92f, 1.01f } },
              coat, lvl );
    filler( fr, { 0.0f, coffin ? 0.99f : 1.02f, 0.24f }, lvl );
    // King and queen: the rider's deep seat and, a step up, the passenger's.
    solid( fr, { { -0.66f, 0.085f, 0.60f, 0.76f }, { -0.52f, 0.14f, 0.54f, 0.66f }, { -0.36f, 0.11f, 0.56f, 0.66f },
                 { -0.20f, 0.06f, 0.64f, 0.73f } },
           Leather, lvl );
    solid( fr, { { -0.98f, 0.05f, 0.76f, 0.84f }, { -0.82f, 0.10f, 0.72f, 0.84f }, { -0.66f, 0.08f, 0.66f, 0.80f } }, Leather, lvl );
    // The tall sissy bar with its pad.
    pipe( fr, { { 0.185f, rear.m_r, rear.m_z }, { 0.175f, 0.72f, -1.09f }, { 0.085f, 0.98f, -1.11f }, { 0.055f, 1.34f, -1.16f },
                { 0.0f, 1.43f, -1.175f }, { -0.055f, 1.34f, -1.16f }, { -0.085f, 0.98f, -1.11f }, { -0.175f, 0.72f, -1.09f },
                { -0.185f, rear.m_r, rear.m_z } },
          0.018f, 0.018f, Chromed, lvl );
    if ( !far ) solid( fr, { { -1.15f, 0.06f, 1.02f, 1.22f }, { -1.10f, 0.065f, 1.02f, 1.22f } }, Leather, lvl );
    fender( fr, rear, 0.125f, coat, 52.0f, 156.0f, lvl );
    tailEnd( fr, s, lvl );
    // The pipes: down, back and up, ending in fishtails.
    for ( float side : { -1.0f, 1.0f } )
    {
        const float x = side * 0.25f, z = side > 0.0f ? 0.22f : -0.12f;
        pipe( fr, { { side * 0.07f, 0.50f, z }, { x * 0.8f, 0.36f, z + 0.08f }, { x, 0.23f, z - 0.06f }, { x, 0.25f, -0.50f },
                    { x, 0.56f, -1.06f } },
              0.031f, 0.036f, Chromed, lvl );
        if ( far ) continue;
        solid( fr, { { -1.06f, 0.036f, 0.525f, 0.595f }, { -1.20f, 0.028f, 0.555f, 0.715f }, { -1.29f, 0.022f, 0.585f, 0.815f } },
               Chromed, lvl, x );
    }
    // The pegs forward, a round one each side.
    if ( !far )
        for ( float side : { -1.0f, 1.0f } )
        {
            pipe( fr, { { side * 0.09f, 0.22f, 0.12f }, { side * 0.17f, l.m_peg.y - 0.03f, l.m_peg.z } }, 0.015f, 0.015f, Chromed, lvl );
            pipe( fr, { { side * 0.15f, l.m_peg.y - 0.03f, l.m_peg.z }, { side * 0.25f, l.m_peg.y - 0.03f, l.m_peg.z } }, 0.022f,
                  0.022f, Rubber, lvl );
        }
    // The long fork, its springs before the head.
    fork( ft, l, Chromed, 0.024f, lvl );
    if ( !far )
        for ( float side : { -1.0f, 1.0f } )
        {
            const Vector3 a = onSteering( l, l.m_head - 0.12f ), b = onSteering( l, l.m_head + 0.08f );
            spring( ft, { side * 0.04f, a.y, a.z + 0.075f }, { side * 0.04f, b.y, b.z + 0.06f }, 0.028f, Chromed, lvl );
        }
    bar( ft, l, BarE::APE, true, lvl );
    headlamp( ft, s.m_head, 0.066f, Chromed, lvl );
    indicators( ft, s.m_turnFront, lvl );
}

/**
 * @brief The bobber: short and low, stripped to one sprung saddle, a short rear mudguard, a low flat bar, fat tyres with
 *        white walls, wrapped pipes and a small lamp.
 * @param[out] fr    what stands still against the machine
 * @param[out] ft    what steers
 * @param[in]  ride  which, and whose
 * @param[in]  l     the layout
 * @param[in]  lvl   how finely
 */
void bobber( MeshBuilder &fr, MeshBuilder &ft, const Ride &ride, const Layout &l, LevelE lvl )
{
    const Coat      coat = coatOf( ride );
    const bool      far = lvl == AFAR;
    const TwoShape &s = twoShape( TwoE::BOBBER );
    const Vector3   head = onSteering( l, l.m_head );
    const Wheel    &rear = l.m_wheel[1];
    pipe( fr, { head, { 0.0f, 0.74f, 0.08f }, { 0.0f, 0.60f, -0.22f }, { 0.0f, 0.54f, -0.34f } }, 0.034f, 0.03f, Frame, lvl );
    for ( float side : { -1.0f, 1.0f } )
    {
        pipe( fr, { head, { side * 0.07f, 0.38f, 0.26f }, { side * 0.11f, 0.19f, 0.06f }, { side * 0.11f, 0.19f, -0.20f },
                    { side * 0.165f, 0.22f, -0.40f }, { side * 0.165f, rear.m_r, rear.m_z } },
              0.026f, 0.026f, Frame, lvl );
        pipe( fr, { { side * 0.04f, 0.56f, -0.26f }, { side * 0.17f, 0.50f, -0.42f }, { side * 0.165f, rear.m_r, rear.m_z } }, 0.022f,
              0.022f, Frame, lvl );
    }
    vtwin( fr, 0.0f, 0.33f, Black, lvl );
    body( fr, { { -0.08f, 0.05f, 0.67f, 0.74f }, { 0.06f, 0.12f, 0.67f, 0.86f }, { 0.22f, 0.13f, 0.71f, 0.91f },
                { 0.36f, 0.05f, 0.78f, 0.87f } },
          coat, lvl );
    filler( fr, { 0.0f, 0.895f, 0.20f }, lvl );
    // One saddle of tan leather on two springs, and the round oil tank under it.
    solid( fr, { { -0.42f, 0.09f, 0.66f, 0.72f }, { -0.30f, 0.15f, 0.62f, 0.69f }, { -0.18f, 0.09f, 0.62f, 0.69f },
                 { -0.06f, 0.035f, 0.65f, 0.72f } },
           Brown, lvl );
    if ( !far )
    {
        for ( float side : { -1.0f, 1.0f } )
            spring( fr, { side * 0.09f, 0.54f, -0.36f }, { side * 0.09f, 0.66f, -0.34f }, 0.03f, Chromed, lvl );
        turned( fr, { -0.12f, 0.42f, -0.30f }, { 1, 0, 0 },
                { { -0.02f, 0.0f }, { 0.0f, 0.095f }, { 0.22f, 0.095f }, { 0.24f, 0.0f } }, steps( lvl, 4, 10, 20 ), Black );
    }
    fender( fr, rear, 0.12f, coat, 62.0f, 142.0f, lvl );
    tailEnd( fr, s, lvl );
    if ( !far )
        for ( float side : { -1.0f, 1.0f } )
        {   // Struts for the lamp, and the pegs.
            pipe( fr, { { side * 0.165f, rear.m_r, rear.m_z }, { side * 0.165f, 0.68f, -0.86f },
                        { side * 0.05f, s.m_tail.y - 0.02f, s.m_tail.z + 0.05f } },
                  0.012f, 0.012f, Frame, lvl );
            pipe( fr, { { side * 0.09f, l.m_peg.y - 0.03f, l.m_peg.z }, { side * ( l.m_peg.x + 0.04f ), l.m_peg.y - 0.03f, l.m_peg.z } },
                  0.018f, 0.022f, Rubber, lvl );
        }
    for ( int i = 0; i < 2; ++i )
    {   // Short pipes bound in heat wrap.
        const float lift = static_cast<float>( i ) * 0.11f, z = i ? -0.10f : 0.16f;
        const std::vector<Vector3> way{ { 0.07f, 0.48f, z }, { 0.20f, 0.40f, z + 0.10f }, { 0.25f, 0.25f + lift, z },
                                        { 0.26f, 0.25f + lift, -0.34f } };
        const Stuff wrap{ { 168, 140, 100, 255 }, Matt };
        pipe( fr, way, 0.038f, 0.038f, wrap, lvl );
        if ( lvl == OWN )
            for ( size_t k = 0; k + 1 < way.size(); ++k )
                for ( float t : { 0.1f, 0.4f, 0.7f } )   // the wrap's turns
                {
                    const Vector3 a = curveAt( way, k, t ), b = curveAt( way, k, t + 0.07f );
                    pipe( fr, { a, b }, 0.041f, 0.041f, Stuff{ { 128, 104, 74, 255 }, Matt }, lvl );
                }
        pipe( fr, { { 0.26f, 0.25f + lift, -0.34f }, { 0.27f, 0.28f + lift, -0.78f } }, 0.042f, 0.046f, Black, lvl, true );
    }
    fork( ft, l, Black, 0.034f, lvl );
    bar( ft, l, BarE::FLAT, true, lvl );
    fender( ft, l.m_wheel[0], 0.085f, coat, 68.0f, 118.0f, lvl );
    headlamp( ft, s.m_head, 0.07f, Black, lvl );
    indicators( ft, s.m_turnFront, lvl );
}

/**
 * @brief The bagger, for crossing a continent: a wide batwing fairing with a low screen on the fork, floorboards, long
 *        hard cases, a top box with the passenger's backrest, a broad tank and running lights.
 * @param[out] fr    what stands still against the machine
 * @param[out] ft    what steers
 * @param[in]  ride  which, and whose
 * @param[in]  l     the layout
 * @param[in]  lvl   how finely
 */
void bagger( MeshBuilder &fr, MeshBuilder &ft, const Ride &ride, const Layout &l, LevelE lvl )
{
    const Coat      coat = coatOf( ride );
    const bool      far = lvl == AFAR;
    const TwoShape &s = twoShape( TwoE::BAGGER );
    const Vector3   head = onSteering( l, l.m_head );
    const Wheel    &rear = l.m_wheel[1];
    pipe( fr, { head, { 0.0f, 0.74f, 0.10f }, { 0.0f, 0.62f, -0.30f }, { 0.0f, 0.56f, -0.55f } }, 0.036f, 0.032f, Frame, lvl );
    if ( !far )
        for ( float side : { -1.0f, 1.0f } )
            pipe( fr, { head, { side * 0.08f, 0.40f, 0.34f }, { side * 0.11f, 0.20f, 0.14f }, { side * 0.11f, 0.20f, -0.24f },
                        { side * 0.10f, 0.56f, -0.50f } },
                  0.026f, 0.026f, Frame, lvl );
    vtwin( fr, 0.08f, 0.33f, Black, lvl );
    body( fr, { { -0.14f, 0.07f, 0.68f, 0.76f }, { 0.02f, 0.17f, 0.67f, 0.89f }, { 0.22f, 0.22f, 0.69f, 1.00f },
                { 0.40f, 0.17f, 0.77f, 1.01f }, { 0.50f, 0.07f, 0.85f, 0.96f } },
          coat, lvl );
    filler( fr, { 0.0f, 1.0f, 0.26f }, lvl );
    // Two broad seats.
    solid( fr, { { -0.50f, 0.13f, 0.62f, 0.76f }, { -0.36f, 0.19f, 0.58f, 0.70f }, { -0.20f, 0.14f, 0.60f, 0.71f },
                 { -0.08f, 0.08f, 0.66f, 0.76f } },
           Leather, lvl );
    solid( fr, { { -0.76f, 0.11f, 0.72f, 0.81f }, { -0.62f, 0.16f, 0.70f, 0.82f }, { -0.48f, 0.12f, 0.66f, 0.77f } }, Leather, lvl );
    fender( fr, rear, 0.14f, coat, 45.0f, 162.0f, lvl );
    for ( float side : { -1.0f, 1.0f } )
    {   // The long cases, their lids' edge and the chrome guard round them.
        body( fr, { { -1.21f, 0.055f, 0.50f, 0.66f }, { -1.02f, 0.105f, 0.40f, 0.72f }, { -0.72f, 0.11f, 0.32f, 0.72f },
                    { -0.48f, 0.07f, 0.40f, 0.66f } },
              coat, lvl, side * 0.305f, 0.55f );
        if ( far ) continue;
        pipe( fr, { { side * 0.36f, 0.66f, -0.52f }, { side * 0.415f, 0.62f, -0.75f }, { side * 0.405f, 0.62f, -1.02f },
                    { side * 0.32f, 0.63f, -1.20f } },
              0.009f, 0.009f, Chromed, lvl );
        pipe( fr, { { side * 0.33f, 0.30f, -0.56f }, { side * 0.40f, 0.29f, -0.80f }, { side * 0.36f, 0.34f, -1.10f } }, 0.018f, 0.018f,
              Chromed, lvl );
    }
    // The top box with the backrest before it.
    body( fr, { { -1.22f, 0.11f, 0.86f, 1.05f }, { -1.12f, 0.215f, 0.82f, 1.12f }, { -0.94f, 0.22f, 0.82f, 1.12f },
                { -0.86f, 0.15f, 0.85f, 1.06f } },
          coat, lvl, 0.0f, 0.55f );
    if ( !far )
    {
        solid( fr, { { -0.865f, 0.13f, 0.88f, 1.08f }, { -0.80f, 0.115f, 0.90f, 1.06f } }, Leather, lvl );
        for ( float side : { -1.0f, 1.0f } )
            pipe( fr, { { side * 0.11f, 0.70f, -0.82f }, { side * 0.10f, 0.83f, -1.02f } }, 0.018f, 0.018f, Chromed, lvl );
    }
    rearEnd( fr, l, { 0.13f, 0.66f, -0.60f }, false, lvl );
    tailEnd( fr, s, lvl );
    for ( float side : { -1.0f, 1.0f } )
    {   // Floorboards, the crash bar before them and a long pipe below each case.
        if ( !far )
            solid( fr, { { l.m_peg.z - 0.15f, 0.06f, l.m_peg.y - 0.05f, l.m_peg.y - 0.015f },
                         { l.m_peg.z + 0.14f, 0.06f, l.m_peg.y - 0.05f, l.m_peg.y - 0.015f } },
                   Alloy, lvl, side * l.m_peg.x, 0.4f );
        if ( !far )
            pipe( fr, { { side * 0.10f, 0.24f, 0.36f }, { side * 0.34f, 0.34f, 0.46f }, { side * 0.34f, 0.52f, 0.46f },
                        { side * 0.08f, 0.66f, 0.42f } },
                  0.02f, 0.02f, Chromed, lvl );
        pipe( fr, { { side * 0.09f, 0.46f, 0.20f }, { side * 0.21f, 0.36f, 0.30f }, { side * 0.22f, 0.22f, 0.02f },
                    { side * 0.25f, 0.23f, -0.50f } },
              0.033f, 0.036f, Chromed, lvl );
        pipe( fr, { { side * 0.25f, 0.23f, -0.50f }, { side * 0.27f, 0.27f, -1.18f } }, 0.046f, 0.054f, Chromed, lvl, true );
    }
    // On the fork: the batwing, broad and shallow, its wings swept back.
    fork( ft, l, Chromed, 0.042f, lvl );
    const float nose = s.m_head.z, y = s.m_head.y;
    body( ft, { { nose - 0.24f, 0.45f, y - 0.06f, y + 0.09f }, { nose - 0.15f, 0.44f, y - 0.10f, y + 0.16f },
                { nose - 0.07f, 0.29f, y - 0.14f, y + 0.19f }, { nose - 0.015f, 0.13f, y - 0.12f, y + 0.14f } },
          coat, lvl, 0.0f, 0.62f );
    screen( ft, { 0.0f, y + 0.17f, nose - 0.10f }, 0.24f, { 0.0f, y + 0.33f, nose - 0.22f }, 0.17f, lvl );
    headlamp( ft, s.m_head, 0.082f, Chromed, lvl );
    if ( lvl == OWN )
        for ( float side : { -1.0f, 1.0f } )
        {   // The running lights beside the lamp.
            pipe( ft, { { side * 0.07f, y - 0.16f, nose - 0.14f }, { side * 0.20f, y - 0.17f, nose - 0.09f } }, 0.012f, 0.012f, Chromed,
                  lvl );
            headlamp( ft, { side * 0.21f, y - 0.17f, nose - 0.03f }, 0.038f, Chromed, CLOSE );   // small: near's is round enough
        }
    bar( ft, l, BarE::BUCK, true, lvl );
    fender( ft, l.m_wheel[0], 0.10f, coat, 38.0f, 146.0f, lvl );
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
    const Coat      coat{ c }, side{ plate };
    pipe( fr, { head, { 0.0f, 0.74f + d, -0.04f }, { 0.0f, 0.42f, -0.14f } }, 0.033f, 0.033f, Frame, lvl );
    pipe( fr, { head, { 0.0f, 0.34f, 0.22f }, { 0.0f, 0.30f, -0.10f } }, 0.028f, 0.028f, Frame, lvl );
    for ( float x : { -1.0f, 1.0f } )
        pipe( fr, { { x * 0.07f, 0.56f, -0.14f }, { x * 0.09f, 0.84f + d, -0.62f } }, 0.018f, 0.018f, Frame, lvl );
    body( fr, { { -0.13f, 0.07f, 0.34f, 0.46f }, { 0.0f, 0.11f, 0.29f, 0.51f }, { 0.12f, 0.11f, 0.29f, 0.51f },
                { 0.22f, 0.06f, 0.33f, 0.47f } },
          Coat{ Engine, { 0.0f, 0.4f } }, lvl );
    cylinder( fr, { 0.0f, 0.46f, 0.08f }, 14.0f, 0.095f, 0.26f, Iron, lvl );
    if ( !far )
    {
        for ( float x : { -1.0f, 1.0f } )
            turned( fr, { x * 0.10f, 0.40f, 0.0f }, { x, 0, 0 }, { { 0.0f, 0.085f }, { 0.03f, 0.075f }, { 0.04f, 0.0f } },
                    steps( lvl, 4, 10, 20 ), Alloy );
        solid( fr, { { -0.10f, 0.08f, 0.26f, 0.31f }, { 0.18f, 0.09f, 0.26f, 0.32f }, { 0.28f, 0.05f, 0.34f, 0.40f } }, Alloy, lvl );
    }
    // The high pipe up the right side.
    pipe( fr, { { 0.07f, 0.64f, 0.14f }, { 0.13f, 0.50f, 0.24f }, { 0.16f, 0.58f, 0.02f }, { 0.17f, 0.74f + d, -0.42f } }, 0.028f,
          0.032f, Chromed, lvl );
    pipe( fr, { { 0.17f, 0.74f + d, -0.42f }, { 0.18f, 0.82f + d, -0.95f } }, 0.052f, 0.058f, Alloy, lvl, true );
    // The slim tank with its shrouds reaching forward, and the long flat seat.
    body( fr, { { 0.02f, 0.10f, 0.76f + d, seat }, { 0.18f, 0.13f, 0.70f + d, seat + 0.10f }, { 0.34f, 0.11f, 0.74f + d, seat + 0.09f },
                { 0.44f, 0.05f, 0.82f + d, seat + 0.02f } },
          coat, lvl );
    for ( float x : { -1.0f, 1.0f } )
        body( fr, { { 0.04f, 0.022f, seat - 0.17f, seat + 0.02f }, { 0.22f, 0.035f, seat - 0.21f, seat + 0.05f },
                    { 0.43f, 0.018f, seat - 0.11f, seat + 0.03f } },
              coat, lvl, x * 0.125f );
    solid( fr, { { -0.72f, 0.05f, seat - 0.05f, seat - 0.005f }, { -0.45f, 0.085f, seat - 0.09f, seat },
                 { 0.04f, 0.085f, seat - 0.10f, seat + 0.005f }, { 0.14f, 0.05f, seat - 0.05f, seat + 0.05f } },
           Leather, lvl );
    // Side panels and the slim rear mudguard.
    for ( float x : { -1.0f, 1.0f } )
        body( fr, { { -0.66f, 0.012f, seat - 0.19f, seat - 0.06f }, { -0.42f, 0.022f, seat - 0.27f, seat - 0.05f },
                    { -0.12f, 0.018f, seat - 0.31f, seat - 0.07f } },
              side, lvl, x * 0.098f );
    body( fr, { { -1.07f, 0.035f, seat - 0.015f, seat + 0.015f }, { -0.82f, 0.085f, seat - 0.07f, seat - 0.02f },
                { -0.55f, 0.095f, seat - 0.13f, seat - 0.05f } },
          coat, lvl );
    rearEnd( fr, l, { 0.07f, 0.70f + d, -0.40f }, true, lvl );
    tailEnd( fr, s, lvl );
    fork( ft, l, road ? Black : Stuff{ { 196, 160, 70, 255 }, Chrome }, 0.033f, lvl );
    bar( ft, l, BarE::FLAT, road, lvl );
    // The lamp in its number plate, the beak high above the wheel (short on the supermoto), the hand guards.
    const Vector3 lamp = s.m_head;
    body( ft, { { lamp.z - 0.09f, 0.11f, lamp.y - 0.11f, lamp.y + 0.10f }, { lamp.z - 0.025f, 0.09f, lamp.y - 0.10f, lamp.y + 0.09f } },
          side, lvl, 0.0f, 0.6f );
    headlamp( ft, { lamp.x, lamp.y - 0.01f, lamp.z }, 0.045f, Black, lvl );
    const float tip = l.m_wheel[0].m_z + ( road ? 0.14f : 0.33f ), beak = lamp.y - 0.17f;
    body( ft, { { lamp.z - 0.22f, 0.085f, beak - 0.06f, beak - 0.01f }, { lamp.z - 0.02f, 0.095f, beak - 0.035f, beak + 0.015f },
                { tip, 0.03f, beak - 0.07f, beak - 0.045f } },
          coat, lvl );
    for ( float x : { -1.0f, 1.0f } )
        body( ft, { { l.m_grip.z + 0.045f, 0.055f, l.m_grip.y - 0.045f, l.m_grip.y + 0.045f },
                    { l.m_grip.z + 0.085f, 0.04f, l.m_grip.y - 0.03f, l.m_grip.y + 0.03f } },
              coat, lvl, x * ( l.m_grip.x - 0.01f ) );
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
    const Coat      coat{ ride.m_paint };
    const bool      far = lvl == AFAR, small = ride.m_kind == TwoE::LIGHT;
    const TwoShape &s = twoShape( ride.m_kind );
    const float     seat = l.m_seat, w = small ? 0.76f : 1.0f;
    const Vector3   head = onSteering( l, l.m_head );
    const Stuff     tubes = small ? Frame : Stuff{ { 150, 40, 36, 255 }, Gloss };
    // The frame's tubes, plain to see, and the engine.
    for ( float x : { -1.0f, 1.0f } )
    {
        pipe( fr, { { x * 0.05f, l.m_head, head.z }, { x * 0.13f * w, 0.55f, -0.14f } }, 0.030f * w, 0.030f * w, tubes, lvl );
        pipe( fr, { { x * 0.09f * w, 0.56f, -0.16f }, { x * 0.08f * w, seat - 0.06f, -0.66f } }, 0.018f, 0.018f, tubes, lvl );
    }
    pipe( fr, { head, { 0.0f, 0.36f, 0.24f }, { 0.0f, 0.28f, -0.02f }, { 0.0f, 0.55f, -0.14f } }, 0.024f, 0.024f, Frame, lvl );
    const float ex = 0.15f * w;
    body( fr, { { -0.17f * w, ex * 0.55f, 0.30f, 0.44f }, { -0.05f, ex, 0.25f, 0.49f }, { 0.11f, ex * 0.9f, 0.25f, 0.49f },
                { 0.23f * w, ex * 0.5f, 0.31f, 0.44f } },
          Coat{ Engine, { 0.0f, 0.4f } }, lvl );
    if ( small )
        cylinder( fr, { 0.0f, 0.45f, 0.08f }, 25.0f, 0.085f, 0.20f, Iron, lvl );
    else
    {
        cylinder( fr, { -0.075f, 0.45f, 0.09f }, 28.0f, 0.08f, 0.22f, Iron, lvl );
        cylinder( fr, { 0.075f, 0.45f, 0.09f }, 28.0f, 0.08f, 0.22f, Iron, lvl );
        // The radiator before it and the headers coming down into the pipe.
        if ( !far )
        {
            solid( fr, { { 0.32f, 0.12f, 0.44f, 0.64f }, { 0.36f, 0.12f, 0.44f, 0.64f } }, Black, lvl, 0.0f, 0.3f );
            for ( float x : { -0.07f, 0.07f } )
                pipe( fr, { { x, 0.60f, 0.23f }, { x, 0.34f, 0.29f }, { x * 0.6f, 0.23f, 0.10f } }, 0.022f, 0.022f, Chromed, lvl );
        }
    }
    if ( !far )
        for ( float x : { -1.0f, 1.0f } )
            turned( fr, { x * ex * 0.9f, 0.37f, -0.02f }, { x, 0, 0 }, { { 0.0f, 0.08f * w }, { 0.035f, 0.07f * w }, { 0.045f, 0.0f } },
                    steps( lvl, 4, 10, 20 ), Alloy );
    // A short low pipe.
    pipe( fr, { { 0.05f, 0.24f, 0.08f }, { 0.20f * w, 0.30f, -0.22f } }, 0.028f, 0.03f, Chromed, lvl );
    pipe( fr, { { 0.20f * w, 0.30f, -0.22f }, { 0.22f * w + 0.01f, 0.42f, -0.60f } }, 0.05f * w, 0.062f * w, small ? Black : Alloy, lvl,
          true );
    // The sculpted tank and the shrouds reaching forward and down from it.
    body( fr, { { -0.08f, 0.09f * w, seat - 0.12f, seat + 0.02f }, { 0.08f, 0.17f * w, seat - 0.14f, seat + 0.13f },
                { 0.24f, 0.18f * w, seat - 0.12f, seat + 0.16f }, { 0.40f, 0.09f * w, seat - 0.04f, seat + 0.09f } },
          coat, lvl );
    for ( float x : { -1.0f, 1.0f } )
        body( fr, { { 0.08f, 0.028f, seat - 0.11f, seat + 0.04f }, { 0.26f, 0.045f, seat - 0.17f, seat + 0.06f },
                    { 0.47f, 0.02f, seat - 0.07f, seat + 0.02f } },
              coat, lvl, x * 0.155f * w );
    // Seat and the short raised tail.
    solid( fr, { { -0.52f, 0.09f * w, seat - 0.02f, seat + 0.07f }, { -0.36f, 0.12f * w, seat - 0.09f, seat - 0.005f },
                 { -0.08f, 0.10f * w, seat - 0.11f, seat } },
           Leather, lvl );
    const float end = s.m_tail.z + 0.02f;
    body( fr, { { end, 0.04f, s.m_tail.y - 0.03f, s.m_tail.y + 0.05f }, { -0.66f, 0.12f * w, seat - 0.07f, seat + 0.08f },
                { -0.40f, 0.13f * w, seat - 0.17f, seat - 0.02f }, { -0.16f, 0.10f * w, seat - 0.24f, seat - 0.08f } },
          coat, lvl );
    rearEnd( fr, l, { 0.08f, seat - 0.10f, -0.46f }, true, lvl );
    tailEnd( fr, s, lvl );
    fork( ft, l, small ? Chromed : Stuff{ { 196, 160, 70, 255 }, Chrome }, small ? 0.026f : 0.036f, lvl );
    bar( ft, l, BarE::FLAT, true, lvl );
    fender( ft, l.m_wheel[0], l.m_wheel[0].m_half + 0.022f, coat, 45.0f, 140.0f, lvl );
    if ( small )
    {   // A little fairing round the lamp with its flyscreen.
        const Vector3 at = s.m_head;
        body( ft, { { at.z - 0.20f, 0.06f, at.y - 0.09f, at.y + 0.08f }, { at.z - 0.10f, 0.15f, at.y - 0.12f, at.y + 0.13f },
                    { at.z - 0.03f, 0.10f, at.y - 0.09f, at.y + 0.09f } },
              coat, lvl );
        headlamp( ft, at, 0.056f, Black, lvl );
        screen( ft, { 0.0f, at.y + 0.11f, at.z - 0.09f }, 0.10f, { 0.0f, at.y + 0.22f, at.z - 0.18f }, 0.07f, lvl );
    }
    else
    {
        headlamp( ft, s.m_head, 0.095f, Stuff{ ride.m_paint, Gloss }, lvl );
        if ( !far )
            solid( ft, { { s.m_head.z - 0.155f, 0.08f, s.m_head.y + 0.085f, s.m_head.y + 0.135f },
                         { s.m_head.z - 0.085f, 0.07f, s.m_head.y + 0.095f, s.m_head.y + 0.125f } },
                   Black, lvl );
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
    const Coat      coat{ c }, flash{ c, Gloss, SchemeE::TWOTONE, stripe, Dark };
    body( fr, { { -0.20f, 0.08f, 0.28f, 0.44f }, { -0.04f, 0.13f, 0.24f, 0.48f }, { 0.12f, 0.12f, 0.25f, 0.47f },
                { 0.20f, 0.07f, 0.30f, 0.44f } },
          Coat{ Engine, { 0.0f, 0.4f } }, lvl );
    // The fairing: from the pointed nose down past the engine into the belly pan.
    body( fr, { { 0.34f, 0.20f, 0.36f, 0.98f }, { 0.52f, 0.215f, 0.62f, 1.00f }, { 0.70f, 0.17f, 0.68f, 0.99f },
                { 0.84f, 0.10f, 0.76f, 0.92f }, { 0.90f, 0.03f, 0.80f, 0.86f } },
          coat, lvl );
    body( fr, { { -0.16f, 0.09f, 0.25f, 0.38f }, { 0.02f, 0.16f, 0.22f, 0.66f }, { 0.22f, 0.19f, 0.24f, 0.90f },
                { 0.36f, 0.20f, 0.34f, 0.98f } },
          flash, lvl );
    screen( fr, { 0.0f, 0.99f, 0.74f }, 0.13f, { 0.0f, 1.15f, 0.56f }, 0.085f, lvl );
    // Twin headlights, small and close.
    for ( float side : { -1.0f, 1.0f } ) headlamp( fr, { side * 0.065f, 0.875f, s.m_head.z - 0.01f }, 0.042f, Black, lvl );
    // The tank with its hump, the seat and the high pointed tail.
    body( fr, { { -0.12f, 0.09f, 0.66f, 0.80f }, { 0.04f, 0.16f, 0.66f, 0.96f }, { 0.22f, 0.18f, 0.68f, 1.00f },
                { 0.40f, 0.12f, 0.74f, 0.96f } },
          coat, lvl );
    filler( fr, { 0.0f, 0.99f, 0.22f }, lvl );
    solid( fr, { { -0.50f, 0.08f, 0.77f, 0.86f }, { -0.30f, 0.10f, 0.72f, 0.835f }, { -0.10f, 0.08f, 0.70f, 0.82f } }, Leather, lvl );
    body( fr, { { -0.98f, 0.035f, 0.945f, 0.985f }, { -0.80f, 0.11f, 0.85f, 1.00f }, { -0.55f, 0.13f, 0.74f, 0.89f },
                { -0.28f, 0.11f, 0.64f, 0.78f } },
          coat, lvl );
    for ( float side : { -1.0f, 1.0f } )
        pipe( fr, { { side * 0.08f, 0.55f, -0.14f }, { side * 0.07f, 0.76f, -0.62f } }, 0.022f, 0.022f, Frame, lvl );
    // The short fat pipe under the right peg.
    pipe( fr, { { 0.12f, 0.28f, -0.06f }, { 0.23f, 0.34f, -0.30f } }, 0.035f, 0.05f, Black, lvl );
    pipe( fr, { { 0.23f, 0.34f, -0.30f }, { 0.25f, 0.44f, -0.52f } }, 0.062f, 0.070f, Alloy, lvl, true );
    rearEnd( fr, l, { 0.06f, 0.70f, -0.40f }, true, lvl );
    tailEnd( fr, s, lvl );
    fork( ft, l, Stuff{ { 196, 160, 70, 255 }, Chrome }, 0.036f, lvl );
    bar( ft, l, BarE::FLAT, false, lvl );
    if ( !far )
        for ( float side : { -1.0f, 1.0f } )
        {   // The mirrors stand on the fairing.
            pipe( fr, { { side * 0.16f, 0.98f, 0.66f }, { side * 0.27f, 1.05f, 0.62f } }, 0.012f, 0.01f, Black, lvl );
            fr.ball( { side * 0.30f, 1.055f, 0.62f }, { 0.06f, 0.032f, 0.024f }, c, steps( lvl, 0, 0, 1 ), Gloss );
        }
    fender( ft, l.m_wheel[0], l.m_wheel[0].m_half + 0.022f, coat, 40.0f, 150.0f, lvl );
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
    const Color     c = ride.m_paint;
    const bool      far = lvl == AFAR;
    const TwoShape &s = twoShape( TwoE::ADVENTURE );
    const uint64_t  draw = ( ride.m_look[0].m_key >> 7 ) % 4;   // 0: bare, 1: side cases, else the top case too
    const Vector3   head = onSteering( l, l.m_head );
    const Coat      coat{ c };
    for ( float side : { -1.0f, 1.0f } )
    {
        pipe( fr, { { side * 0.06f, l.m_head, head.z }, { side * 0.11f, 0.56f, -0.14f } }, 0.033f, 0.033f, Frame, lvl );
        pipe( fr, { { side * 0.09f, 0.60f, -0.16f }, { side * 0.10f, 0.84f, -0.72f } }, 0.020f, 0.020f, Frame, lvl );
    }
    body( fr, { { -0.16f, 0.09f, 0.31f, 0.49f }, { -0.02f, 0.15f, 0.27f, 0.53f }, { 0.14f, 0.14f, 0.27f, 0.53f },
                { 0.26f, 0.08f, 0.33f, 0.47f } },
          Coat{ Engine, { 0.0f, 0.4f } }, lvl );
    // A boxer's two cylinders out to the sides, their fins and covers round.
    for ( float side : { -1.0f, 1.0f } )
    {
        if ( far )
        {
            fr.limb( { side * 0.10f, 0.42f, 0.12f }, { side * 0.27f, 0.42f, 0.12f }, 0.075f, 0.085f, 3, Engine, Chrome, 0 );
            continue;
        }
        turned( fr, { side * 0.11f, 0.42f, 0.12f }, { side, 0, 0 },
                { { 0.0f, 0.065f }, { 0.03f, 0.065f }, { 0.035f, 0.085f }, { 0.055f, 0.085f }, { 0.06f, 0.065f }, { 0.08f, 0.065f },
                  { 0.085f, 0.09f }, { 0.105f, 0.09f }, { 0.11f, 0.075f }, { 0.165f, 0.08f }, { 0.19f, 0.05f }, { 0.195f, 0.0f } },
                steps( lvl, 3, 8, 20 ), Iron );
        // The crash bars round them and up to the tank.
        pipe( fr, { { side * 0.08f, 0.30f, 0.26f }, { side * 0.33f, 0.40f, 0.24f }, { side * 0.31f, 0.66f, 0.26f },
                    { side * 0.14f, 0.80f, 0.34f } },
              0.017f, 0.017f, Black, lvl );
    }
    if ( !far )
        solid( fr, { { -0.12f, 0.10f, 0.25f, 0.31f }, { 0.16f, 0.12f, 0.24f, 0.31f }, { 0.32f, 0.07f, 0.34f, 0.42f } }, Alloy, lvl );
    // The broad tank, the fairing before it with its beak and tall screen.
    body( fr, { { -0.08f, 0.11f, 0.78f, 0.90f }, { 0.10f, 0.22f, 0.70f, 1.05f }, { 0.28f, 0.23f, 0.68f, 1.10f },
                { 0.44f, 0.15f, 0.76f, 1.05f } },
          coat, lvl );
    filler( fr, { 0.0f, 1.09f, 0.24f }, lvl );
    body( fr, { { 0.42f, 0.17f, 0.76f, 1.10f }, { 0.58f, 0.17f, 0.90f, 1.16f }, { 0.74f, 0.09f, 0.98f, 1.14f } }, coat, lvl );
    body( fr, { { 0.56f, 0.09f, 0.88f, 0.97f }, { 0.82f, 0.10f, 0.86f, 0.93f }, { 1.08f, 0.025f, 0.80f, 0.83f } }, coat, lvl );
    headlamp( fr, s.m_head, 0.07f, Black, lvl );
    screen( fr, { 0.0f, 1.14f, 0.70f }, 0.15f, { 0.0f, 1.42f, 0.54f }, 0.12f, lvl );
    solid( fr, { { -0.58f, 0.10f, 0.82f, 0.94f }, { -0.36f, 0.14f, 0.80f, 0.90f }, { -0.08f, 0.10f, 0.78f, 0.90f } }, Leather, lvl );
    body( fr, { { -1.00f, 0.05f, 0.90f, 0.95f }, { -0.78f, 0.14f, 0.80f, 0.93f }, { -0.45f, 0.12f, 0.66f, 0.84f },
                { -0.18f, 0.10f, 0.58f, 0.78f } },
          coat, lvl );
    pipe( fr, { { -0.13f, 0.95f, -0.62f }, { -0.13f, 0.95f, -0.98f }, { 0.13f, 0.95f, -0.98f }, { 0.13f, 0.95f, -0.62f } }, 0.014f,
          0.014f, Black, lvl );
    auto box = [&]( Vector3 at, Vector3 half )
    {
        solid( fr, { { at.z - half.z, half.x, at.y - half.y, at.y + half.y }, { at.z + half.z, half.x, at.y - half.y, at.y + half.y } },
               Alloy, lvl, at.x, 0.32f );
        if ( !far )
            solid( fr, { { at.z - half.z - 0.004f, half.x + 0.006f, at.y + half.y * 0.5f, at.y + half.y * 0.62f },
                         { at.z + half.z + 0.004f, half.x + 0.006f, at.y + half.y * 0.5f, at.y + half.y * 0.62f } },
                   Black, lvl, at.x, 0.32f );
    };
    if ( draw >= 1 )
        for ( float side : { -1.0f, 1.0f } ) box( { side * 0.315f, 0.68f, -0.78f }, { 0.095f, 0.17f, 0.22f } );
    if ( draw >= 2 ) box( { 0.0f, 1.12f, -0.90f }, { 0.20f, 0.13f, 0.17f } );
    // The pipe up to its big silencer on the right.
    pipe( fr, { { 0.08f, 0.30f, 0.16f }, { 0.17f, 0.32f, -0.20f } }, 0.032f, 0.034f, Chromed, lvl );
    pipe( fr, { { 0.17f, 0.32f, -0.20f }, { 0.21f, 0.62f, -0.80f } }, 0.05f, 0.072f, Alloy, lvl, true );
    rearEnd( fr, l, { 0.06f, 0.76f, -0.42f }, true, lvl );
    tailEnd( fr, s, lvl );
    fork( ft, l, Stuff{ { 196, 160, 70, 255 }, Chrome }, 0.037f, lvl );
    bar( ft, l, BarE::FLAT, true, lvl );
    for ( float side : { -1.0f, 1.0f } )
    {
        const Vector3 g = l.m_grip;
        solid( ft, { { g.z + 0.05f, 0.06f, g.y - 0.05f, g.y + 0.05f }, { g.z + 0.085f, 0.045f, g.y - 0.035f, g.y + 0.035f } }, Black,
               lvl, side * ( g.x - 0.01f ) );
        pipe( ft, { { side * ( g.x + 0.045f ), g.y, g.z }, { side * ( g.x + 0.038f ), g.y, g.z + 0.065f } }, 0.012f, 0.012f, Black,
              lvl );
    }
    fender( ft, l.m_wheel[0], l.m_wheel[0].m_half + 0.025f, Coat{ Dark }, 55.0f, 135.0f, lvl );
    indicators( fr, s.m_turnFront, lvl );
}

/**
 * @brief The small upright motorcycle of Africa, South Asia and Latin America and the bigger touring one of richer
 *        roads: the first with a teardrop tank, a long flat seat and a rack, the second with a fairing, its screen and two
 *        pipes.
 * @param[out] fr    what stands still against the machine
 * @param[out] ft    what steers
 * @param[in]  ride  which, and whose
 * @param[in]  l     the layout
 * @param[in]  lvl   how finely
 */
void common( MeshBuilder &fr, MeshBuilder &ft, const Ride &ride, const Layout &l, LevelE lvl )
{
    const Coat      coat{ ride.m_paint };
    const bool      far = lvl == AFAR, big = ride.m_kind == TwoE::TOURER;
    const TwoShape &s = twoShape( ride.m_kind );
    const float     seat = l.m_seat, w = big ? 1.0f : 0.76f;
    const Vector3   head = onSteering( l, l.m_head );
    pipe( fr, { head, { 0.0f, 0.36f, 0.24f }, { 0.0f, 0.28f, -0.02f }, { 0.0f, 0.56f, -0.20f } }, 0.028f, 0.028f, Frame, lvl );
    body( fr, { { -0.14f, 0.07f, 0.29f, 0.47f }, { 0.02f, 0.15f * w, 0.25f, 0.55f }, { 0.18f, 0.13f * w, 0.26f, 0.53f },
                { 0.28f, 0.06f, 0.33f, 0.46f } },
          Coat{ Engine, { 0.0f, 0.4f } }, lvl );
    cylinder( fr, { 0.0f, 0.48f, 0.10f }, 22.0f, 0.09f * w, 0.20f, Iron, lvl );
    body( fr, { { -0.06f, 0.09f * w, seat - 0.16f, seat + 0.01f }, { 0.12f, 0.19f * w, seat - 0.20f, seat + 0.12f },
                { 0.32f, 0.15f * w, seat - 0.15f, seat + 0.09f }, { 0.44f, 0.05f, seat - 0.08f, seat + 0.02f } },
          coat, lvl );
    filler( fr, { 0.0f, seat + 0.11f, 0.16f }, lvl );
    solid( fr, { { -0.68f, 0.09f * w, seat - 0.07f, seat + 0.01f }, { -0.42f, 0.14f * w, seat - 0.13f, seat },
                 { -0.06f, 0.11f * w, seat - 0.15f, seat } },
           Leather, lvl );
    body( fr, { { s.m_tail.z + 0.02f, 0.04f, s.m_tail.y - 0.03f, s.m_tail.y + 0.05f }, { -0.72f, 0.14f * w, seat - 0.17f, seat - 0.02f },
                { -0.42f, 0.13f * w, seat - 0.30f, seat - 0.08f }, { -0.18f, 0.10f * w, seat - 0.33f, seat - 0.12f } },
          coat, lvl );
    for ( float side : { -1.0f, 1.0f } )
    {
        pipe( fr, { { side * 0.07f, 0.56f, -0.18f }, { side * 0.08f, seat - 0.10f, -0.66f } }, 0.018f, 0.018f, Frame, lvl );
        if ( side < 0.0f && !big ) continue;
        pipe( fr, { { side * 0.09f, 0.34f, 0.16f }, { side * 0.17f, 0.31f, -0.16f } }, 0.028f, 0.03f, Chromed, lvl );
        pipe( fr, { { side * 0.17f, 0.31f, -0.16f }, { side * 0.19f, 0.40f, -0.80f } }, 0.036f, big ? 0.06f : 0.048f, Chromed, lvl, true );
    }
    if ( !big && !far )
    {   // The rack over the tail.
        pipe( fr, { { -0.09f, seat, -0.68f }, { -0.09f, seat + 0.01f, -0.94f }, { 0.09f, seat + 0.01f, -0.94f },
                    { 0.09f, seat, -0.68f } },
              0.012f, 0.012f, Black, lvl );
    }
    rearEnd( fr, l, { 0.09f, seat - 0.14f, -0.55f }, true, lvl );
    tailEnd( fr, s, lvl );
    fork( ft, l, Chromed, big ? 0.034f : 0.025f, lvl );
    bar( ft, l, BarE::FLAT, true, lvl );
    fender( ft, l.m_wheel[0], l.m_wheel[0].m_half + 0.022f, coat, 40.0f, 145.0f, lvl );
    if ( big )
    {
        body( fr, { { 0.30f, 0.19f, 0.44f, 0.92f }, { 0.55f, 0.22f, 0.54f, 1.00f }, { 0.72f, 0.15f, 0.70f, 1.00f },
                    { 0.83f, 0.07f, 0.82f, 0.95f } },
              coat, lvl );
        screen( fr, { 0.0f, 0.99f, 0.68f }, 0.16f, { 0.0f, 1.22f, 0.50f }, 0.10f, lvl );
        headlamp( fr, s.m_head, 0.07f, Stuff{ ride.m_paint, Gloss }, lvl );
        indicators( fr, s.m_turnFront, lvl );
    }
    else
    {
        headlamp( ft, s.m_head, 0.085f, Stuff{ ride.m_paint, Gloss }, lvl );
        indicators( ft, s.m_turnFront, lvl );
        fender( fr, l.m_wheel[1], 0.085f, Coat{ Dark }, 50.0f, 140.0f, lvl );
    }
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
    case TwoE::CHOPPER: cruiser( fr, ft, ride, l, lvl ); break;
    case TwoE::LONGFORK: longfork( fr, ft, ride, l, lvl ); break;
    case TwoE::BOBBER: bobber( fr, ft, ride, l, lvl ); break;
    case TwoE::BAGGER: bagger( fr, ft, ride, l, lvl ); break;
    case TwoE::ENDURO:
    case TwoE::SUPERMOTO: trail( fr, ft, ride, l, lvl ); break;
    case TwoE::NAKED:
    case TwoE::LIGHT: street( fr, ft, ride, l, lvl ); break;
    case TwoE::SPORT: supersport( fr, ft, ride, l, lvl ); break;
    case TwoE::ADVENTURE: adventure( fr, ft, ride, l, lvl ); break;
    case TwoE::MOTO:
    case TwoE::TOURER: common( fr, ft, ride, l, lvl ); break;
    case TwoE::ELECTRIC:
        electric( fr, ride.m_paint, far );
        lamps( fr, twoShape( ride.m_kind ), far );
        return;
    default: buildScooter( fr, ride.m_paint, detail ); return;
    }
    for ( int i = 0; i < 2; ++i )
        bikeWheel( out.m_wheel[i], l.m_wheel[i], l.m_spoked, l.m_knobby, ride.m_kind == TwoE::BOBBER, lvl );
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
    // The player's own rider with all of their shape; in traffic as round as the figures beside the road.
    const FigureDetailE fine = far ? FigureDetailE::FAR : lvl == OWN ? FigureDetailE::NEAR : FigureDetailE::BAKED;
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
            // Laid round the back in strips, so that it lies on it and stands off nowhere.
            const float back = look.m_female ? -0.110f : -0.120f;
            auto        at = [back]( int i, float y )
            {
                const float x = -0.15f + 0.05f * static_cast<float>( i );
                return Vector3{ x, y, back * std::pow( 1.0f - ( x / 0.19f ) * ( x / 0.19f ), 0.45f ) - 0.006f };
            };
            const size_t band = figure.vertexCount();
            for ( int i = 0; i < 6; ++i )
                figure.quad( at( i, 1.31f ), at( i + 1, 1.31f ), at( i + 1, 1.355f ), at( i, 1.355f ), light, Gloss );
            figure.smoothNormals( band, 60.0f );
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
    const int sub = far ? 0 : lvl == OWN ? 2 : 1;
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
    const bool    greets = ride.m_greets && seat == 0, fist = ride.m_fist && seat == 0;
    const float   free = fleetKeepsLeft( ride.m_fleet ) ? -1.0f : 1.0f;
    const Vector3 wave{ free * 0.56f, pose.m_hip.y + 0.22f, pose.m_hip.z + 0.14f };
    if ( greets )
        arms[free < 0.0f ? 0 : 1] = Bend( { free * armX, ShoulderY, 0.0f }, { free * ( armX + 0.018f + clear * 0.5f ), ElbowY, 0.0f },
                                          { free * handX, 0.80f, 0.064f }, seated( { free * armX, ShoulderY, 0.0f }, pose ), wave,
                                          { free * 0.5f, -1.0f, -0.2f } );
    if ( fist )
    {   // A fist, held up high beside the head.
        const Vector3 root = seated( { free * armX, ShoulderY, 0.0f }, pose );
        arms[free < 0.0f ? 0 : 1] = Bend( { free * armX, ShoulderY, 0.0f }, { free * ( armX + 0.018f + clear * 0.5f ), ElbowY, 0.0f },
                                          { free * handX, 0.80f, 0.064f }, root,
                                          { root.x + free * 0.17f, root.y + 0.44f, root.z + 0.12f }, { free, -0.5f, -0.1f } );
    }
    mb.appendPosed( figure,
                    [&]( Vector3 p, int limb, float )
                    {
                        // Close to a knee or an elbow a point goes part of the way with both bones: a soft bend.
                        auto soft = [&p]( const Bend &b, float joint )
                        {
                            const float t = clampf( ( p.y - ( joint - 0.045f ) ) / 0.09f, 0.0f, 1.0f );
                            if ( t <= 0.0f ) return b.move( p, false );
                            if ( t >= 1.0f ) return b.move( p, true );
                            return Vector3Lerp( b.move( p, false ), b.move( p, true ), t * t * ( 3.0f - 2.0f * t ) );
                        };
                        if ( limb == 2 || limb == 3 ) return soft( arms[limb - 2], ElbowY );
                        if ( limb < 0 ) return seated( p, pose );
                        const Bend &b = legs[limb % 2];
                        if ( p.y < AnkleY + 0.02f )   // the foot stays level on its peg
                            return Vector3Add( b.m_to[1], Vector3Subtract( p, b.m_to[0] ) );
                        return soft( b, KneeY );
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
        { 2.76f, 0.86f, 340.0f, 1.0f, { 0.0f, 0.75f, -1.34f }, { 0.16f, 0.62f, -1.20f }, { 0.16f, 0.86f, 0.56f },
          { 0.0f, 0.86f, 0.66f } },
        { 2.04f, 0.86f, 320.0f, 1.0f, { 0.0f, 0.76f, -0.98f }, { 0.15f, 0.62f, -0.92f }, { 0.17f, 0.82f, 0.46f },
          { 0.0f, 0.86f, 0.54f } },
        { 2.48f, 0.94f, 460.0f, 0.9f, { 0.0f, 0.76f, -1.23f }, { 0.31f, 0.60f, -1.21f }, { 0.34f, 0.92f, 0.60f },
          { 0.0f, 0.98f, 0.78f } } };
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

/**
 * @brief Leaves a motorcycle leaning on its side stand, as its rider has left it.
 * @param[out] mb       where the triangles go
 * @param[in]  upright  the machine, standing straight
 * @param[in]  lvl      how finely
 */
static void parkOnStand( MeshBuilder &mb, MeshBuilder &upright, LevelE lvl )
{
    const float lean = 9.0f * DEG2RAD, cs = std::cos( lean ), sn = std::sin( lean );
    // The stand's foot lies where the ground will be once the machine leans on it (+x is its left).
    const Vector3 foot{ 0.32f, 0.32f * sn / cs + 0.012f, 0.04f };
    pipe( upright, { { 0.11f, 0.25f, -0.06f }, foot }, 0.022f, 0.022f, Frame, lvl );
    mb.appendPosed( upright, [&]( Vector3 p, int, float ) { return Vector3{ p.x * cs + p.y * sn, p.y * cs - p.x * sn, p.z }; },
                    { 0.0f, 0.0f, 0.0f }, 0.0f, 1.0f );
}

void buildRide( MeshBuilder &mb, const Ride &ride, CarDetailE detail, bool ridden )
{
    const LevelE lvl = detail == CarDetailE::FAR ? AFAR : detail == CarDetailE::PLAYER ? OWN : CLOSE;
    RideParts    parts;
    machine( parts, ride, lvl );
    const bool  scooter = ride.m_kind == TwoE::SCOOTER || ride.m_kind == TwoE::ELECTRIC;
    MeshBuilder parked;
    MeshBuilder &whole = ridden || scooter ? mb : parked;
    whole.append( parts.m_frame, { 0.0f, 0.0f, 0.0f }, 0.0f, 1.0f );
    whole.append( parts.m_front, { 0.0f, 0.0f, 0.0f }, 0.0f, 1.0f );
    for ( int i = 0; i < 2; ++i ) whole.append( parts.m_wheel[i], parts.m_axle[i], 0.0f, 1.0f );
    if ( !ridden )
    {
        if ( !scooter ) parkOnStand( mb, parked, lvl );
        return;
    }
    if ( scooter )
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
    if ( ride.m_kind == TwoE::BAGGER ) out.m_eyes.y += 0.09f;   // well over the fairing's screen
}

Ride playerRide( TwoE kind, Color paint, Color leathers )
{
    Ride ride = makeRide( kind, FleetE::EUROPE, 3 );
    ride.m_paint = paint;
    ride.m_look[0].m_topColor = leathers;
    ride.m_look[0].m_bottomColor = leathers;
    if ( ride.m_look[0].m_rocker.m_on )
    {   // On a chopper in jeans and a black waistcoat over a shirt in the leathers' colour; the club's patch goes on the
        // waistcoat (m_club).
        ride.m_look[0].m_top = TopE::TSHIRT;
        ride.m_look[0].m_bottomColor = { 52, 70, 104, 255 };
        ride.m_look[0].m_accent = { 28, 26, 27, 255 };
        ride.m_look[0].m_rocker.m_top = RockTopE::TEE;
        ride.m_look[0].m_rocker.m_vest = true;
        ride.m_look[0].m_rocker.m_chaps = false;
        ride.m_helmet[0] = { 32, 32, 36, 255 };
        rockerRekey( ride.m_look[0] );
    }
    else ride.m_helmet[0] = ColorBrightness( paint, 0.1f );
    // Whoever rides along is dressed for every day, not in the kind's gear: the plain motorcycle's pillion.
    const Ride plain = makeRide( TwoE::MOTO, FleetE::EUROPE, 3 );
    ride.m_look[1] = plain.m_look[1];
    ride.m_helmet[1] = plain.m_helmet[1];
    return ride;
}

}   // namespace sunstreak
