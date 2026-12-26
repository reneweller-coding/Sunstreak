/**
 * @file PisteFleet.cpp
 * @brief What drives over the ice.
 * @author Rene Weller
 */
#include "PisteFleet.h"

#include "CarBody.h"

#include <cmath>

namespace sunstreak
{

namespace
{

constexpr Mat Paint{ 0.0f, 0.45f };   ///< lacquer
constexpr Mat Glass{ 0.0f, 0.95f };   ///< windows
constexpr Mat Metal{ 0.0f, 0.6f };    ///< bare metal

const Color Orange{ 232, 106, 30, 255 };   ///< the warning paints, seen far on the snow
const Color Red{ 196, 40, 34, 255 };   ///< red
const Color Yellow{ 236, 184, 34, 255 };   ///< yellow
const Color Blue{ 36, 96, 172, 255 };   ///< blue
const Color White{ 232, 236, 242, 255 };   ///< white of the cabins
const Color Dark{ 38, 40, 46, 255 };   ///< frames and tracks
const Color Rubber{ 30, 30, 34, 255 };   ///< tyres
const Color Window{ 44, 66, 92, 255 };   ///< window glass
const Color Steel{ 150, 156, 164, 255 };   ///< bare steel

/**
 * @brief A box with round edges; from afar, a plain one.
 * @param[out] mb    where the triangles go
 * @param[in]  d     how finely
 * @param[in]  c     its centre
 * @param[in]  h     half its size
 * @param[in]  r     the radius of its edges
 * @param[in]  col   its colour
 * @param[in]  mat   its material
 */
void soft( MeshBuilder &mb, CarDetailE d, Vector3 c, Vector3 h, float r, Color col, Mat mat = Paint )
{
    if ( d == CarDetailE::FAR )
        mb.box( c, h, col, mat );
    else
        mb.roundBox( c, h, r, col, mat, 2 );
}

/**
 * @brief A crawler track: a long rounded belt round its road wheels.
 * @param[out] mb     where the triangles go
 * @param[in]  d      how finely
 * @param[in]  x      its middle across
 * @param[in]  z0     its rear end
 * @param[in]  z1     its front end
 * @param[in]  h      its height
 * @param[in]  w      its width
 */
void crawler( MeshBuilder &mb, CarDetailE d, float x, float z0, float z1, float h, float w )
{
    soft( mb, d, Vector3{ x, h * 0.5f, ( z0 + z1 ) * 0.5f }, Vector3{ w * 0.5f, h * 0.5f, ( z1 - z0 ) * 0.5f }, h * 0.45f,
          Rubber, Mat{} );
    if ( d == CarDetailE::FAR ) return;
    const float out = x < 0.0f ? -1.0f : 1.0f, face = x + out * w * 0.5f;
    const int   wheels = std::max( 2, static_cast<int>( ( z1 - z0 ) / ( h * 0.85f ) ) );
    for ( int i = 0; i < wheels; ++i )
    {
        const float z = z0 + h * 0.45f + ( z1 - z0 - h * 0.9f ) * static_cast<float>( i ) / static_cast<float>( wheels - 1 );
        mb.ball( Vector3{ face, h * 0.46f, z }, Vector3{ 0.035f, h * 0.3f, h * 0.3f }, Steel, 1, Metal );
    }
    // The cleats along its top.
    for ( float z = z0 + 0.3f; z < z1 - 0.25f; z += 0.28f )
        mb.box( Vector3{ x, h + 0.012f, z }, Vector3{ w * 0.48f, 0.018f, 0.05f }, Color{ 56, 58, 64, 255 } );
}

/**
 * @brief Somebody in a parka with its hood up, sitting or standing.
 * @param[out] mb     where the triangles go
 * @param[in]  d      how finely
 * @param[in]  hips   where their hips are
 * @param[in]  coat   the parka's colour
 */
void parka( MeshBuilder &mb, CarDetailE d, Vector3 hips, Color coat )
{
    const int   sides = d == CarDetailE::FAR ? 5 : 9;
    const Color trousers{ 40, 44, 58, 255 }, fur{ 190, 170, 140, 255 }, skin{ 206, 160, 130, 255 };
    const Vector3 neck{ hips.x, hips.y + 0.55f, hips.z + 0.14f };
    mb.limb( hips, neck, 0.19f, 0.21f, sides, coat );
    const Vector3 head{ neck.x, neck.y + 0.2f, neck.z + 0.04f };
    mb.ball( head, Vector3{ 0.17f, 0.18f, 0.17f }, coat, d == CarDetailE::FAR ? 0 : 2 );
    mb.ball( Vector3{ head.x, head.y - 0.01f, head.z + 0.1f }, Vector3{ 0.12f, 0.13f, 0.08f }, fur, 1 );
    mb.ball( Vector3{ head.x, head.y - 0.01f, head.z + 0.14f }, Vector3{ 0.085f, 0.095f, 0.05f }, skin, 1 );
    mb.box( Vector3{ head.x, head.y + 0.005f, head.z + 0.19f }, Vector3{ 0.08f, 0.028f, 0.012f }, Window, Glass );
    for ( float side : { -1.0f, 1.0f } )
    {
        const Vector3 knee{ hips.x + side * 0.2f, hips.y - 0.02f, hips.z + 0.42f };
        mb.limb( Vector3{ hips.x + side * 0.11f, hips.y, hips.z }, knee, 0.11f, 0.09f, sides, trousers );
        mb.limb( knee, Vector3{ knee.x + side * 0.04f, hips.y - 0.42f, knee.z + 0.12f }, 0.085f, 0.08f, sides, trousers );
        const Vector3 shoulder{ neck.x + side * 0.23f, neck.y - 0.05f, neck.z };
        const Vector3 elbow{ shoulder.x + side * 0.08f, shoulder.y - 0.24f, shoulder.z + 0.18f };
        mb.limb( shoulder, elbow, 0.085f, 0.07f, sides, coat );
        mb.limb( elbow, Vector3{ hips.x + side * 0.27f, hips.y + 0.3f, hips.z + 0.62f }, 0.07f, 0.06f, sides, coat );
    }
}

/**
 * @brief A sledge on two runners with what it carries: boxes, or a tank.
 * @param[out] mb     where the triangles go
 * @param[in]  d      how finely
 * @param[in]  z      its middle
 * @param[in]  half   half its width
 * @param[in]  length its length
 * @param[in]  tank   a tank of fuel rather than boxes
 * @param[in]  col    the load's colour
 */
void sledge( MeshBuilder &mb, CarDetailE d, float z, float half, float length, bool tank, Color col )
{
    const int   sides = d == CarDetailE::FAR ? 6 : 14;
    const float h = half > 0.8f ? 1.0f : 0.55f;   // (a big one of the train, a small one behind a snowmobile)
    for ( float side : { -1.0f, 1.0f } )
    {
        mb.tube( Vector3{ side * half * 0.8f, 0.07f, z - length * 0.5f }, Vector3{ side * half * 0.8f, 0.07f, z + length * 0.42f },
                 0.06f * h + 0.01f, 6, Steel, Metal, true );
        mb.tube( Vector3{ side * half * 0.8f, 0.07f, z + length * 0.42f },
                 Vector3{ side * half * 0.8f, 0.07f + 0.3f * h, z + length * 0.52f }, 0.05f * h + 0.01f, 6, Steel, Metal, true );
        for ( float k : { -0.36f, 0.32f } )
            mb.tube( Vector3{ side * half * 0.8f, 0.08f, z + length * k },
                     Vector3{ side * half * 0.8f, 0.42f * h, z + length * k }, 0.035f, 5, Steel, Metal );
    }
    soft( mb, d, Vector3{ 0.0f, 0.45f * h, z }, Vector3{ half * 0.95f, 0.05f, length * 0.46f }, 0.03f, Dark, Metal );
    if ( tank )
    {
        const float r = half * 0.78f, y = 0.5f * h + r;
        mb.limb( Vector3{ 0.0f, y, z - length * 0.34f }, Vector3{ 0.0f, y, z + length * 0.34f }, r, r, sides, col, Paint, 3 );
        for ( float k : { -0.2f, 0.2f } )
            mb.tube( Vector3{ 0.0f, y, z + length * k - 0.05f }, Vector3{ 0.0f, y, z + length * k + 0.05f }, r + 0.025f, sides,
                     Dark, Metal );
    }
    else
    {
        soft( mb, d, Vector3{ 0.0f, 0.5f * h + 0.42f * h, z - length * 0.2f },
              Vector3{ half * 0.82f, 0.42f * h, length * 0.22f }, 0.12f * h, col );
        soft( mb, d, Vector3{ 0.0f, 0.5f * h + 0.3f * h, z + length * 0.24f },
              Vector3{ half * 0.72f, 0.3f * h, length * 0.17f }, 0.12f * h, White );
    }
}

/**
 * @brief A snowmobile with its rider, maybe towing a small sledge.
 * @param[out] mb     where the triangles go
 * @param[in]  d      how finely
 * @param[in]  paint  its hood
 * @param[in]  coat   the rider's parka
 * @param[in]  tows   with a sledge behind
 */
void snowmobile( MeshBuilder &mb, CarDetailE d, Color paint, Color coat, bool tows )
{
    const int   sides = d == CarDetailE::FAR ? 5 : 8;
    const float z = tows ? 0.9f : 0.0f;   // built about the middle of the pair
    for ( float side : { -1.0f, 1.0f } )
    {   // Two skis in front on their struts.
        mb.limb( Vector3{ side * 0.46f, 0.07f, z + 0.45f }, Vector3{ side * 0.46f, 0.07f, z + 1.35f }, 0.075f, 0.075f, sides, Dark,
                 Metal );
        mb.limb( Vector3{ side * 0.46f, 0.07f, z + 1.35f }, Vector3{ side * 0.46f, 0.24f, z + 1.55f }, 0.072f, 0.045f, sides, Dark,
                 Metal );
        mb.tube( Vector3{ side * 0.46f, 0.1f, z + 0.85f }, Vector3{ side * 0.2f, 0.5f, z + 0.72f }, 0.045f, 6, Steel, Metal );
        // The running boards.
        soft( mb, d, Vector3{ side * 0.34f, 0.34f, z - 0.15f }, Vector3{ 0.12f, 0.035f, 0.55f }, 0.03f, Dark, Metal );
    }
    crawler( mb, d, 0.001f, z - 1.25f, z + 0.15f, 0.34f, 0.5f );
    // The body: a rounded nose, a tunnel over the track, the seat.
    soft( mb, d, Vector3{ 0.0f, 0.62f, z + 0.72f }, Vector3{ 0.34f, 0.2f, 0.52f }, 0.19f, paint );
    soft( mb, d, Vector3{ 0.0f, 0.52f, z - 0.45f }, Vector3{ 0.3f, 0.13f, 0.82f }, 0.11f, paint );
    soft( mb, d, Vector3{ 0.0f, 0.72f, z - 0.4f }, Vector3{ 0.19f, 0.09f, 0.55f }, 0.08f, Dark, Mat{} );
    // The windscreen, leaning back, and the handlebar.
    mb.limb( Vector3{ 0.0f, 0.76f, z + 0.66f }, Vector3{ 0.0f, 1.07f, z + 0.5f }, 0.2f, 0.13f, sides, Window, Glass );
    mb.tube( Vector3{ -0.34f, 1.0f, z + 0.32f }, Vector3{ 0.34f, 1.0f, z + 0.32f }, 0.03f, 6, Dark, Metal, true );
    mb.tube( Vector3{ 0.0f, 0.7f, z + 0.42f }, Vector3{ 0.0f, 1.0f, z + 0.32f }, 0.05f, 6, Dark, Metal );
    mb.ball( Vector3{ 0.0f, 0.68f, z + 1.22f }, Vector3{ 0.13f, 0.08f, 0.05f }, Color{ 250, 244, 214, 255 }, 1,
             Mat{ 0.8f, 0.9f } );
    parka( mb, d, Vector3{ 0.0f, 0.86f, z - 0.34f }, coat );
    if ( tows )
    {
        mb.tube( Vector3{ 0.0f, 0.34f, z - 1.2f }, Vector3{ 0.0f, 0.34f, z - 1.75f }, 0.035f, 5, Steel, Metal );
        sledge( mb, d, -1.6f, 0.48f, 1.5f, false, Blue );
    }
}

/**
 * @brief A round cabin with windows all round, on whatever carries it.
 * @param[out] mb     where the triangles go
 * @param[in]  d      how finely
 * @param[in]  c      the middle of its floor
 * @param[in]  half   half its width
 * @param[in]  length half its length
 * @param[in]  height its height
 * @param[in]  paint  its colour
 */
void cabin( MeshBuilder &mb, CarDetailE d, Vector3 c, float half, float length, float height, Color paint )
{
    soft( mb, d, Vector3{ c.x, c.y + height * 0.2f, c.z }, Vector3{ half, height * 0.2f, length }, height * 0.14f, paint );
    soft( mb, d, Vector3{ c.x, c.y + height * 0.58f, c.z }, Vector3{ half - 0.06f, height * 0.2f, length - 0.06f }, height * 0.16f,
          Window, Glass );
    soft( mb, d, Vector3{ c.x, c.y + height * 0.87f, c.z }, Vector3{ half, height * 0.14f, length }, height * 0.13f, paint );
    // Posts between the panes.
    for ( float side : { -1.0f, 1.0f } )
        for ( float k : { -0.72f, 0.0f, 0.72f } )
            mb.box( Vector3{ c.x + side * ( half - 0.045f ), c.y + height * 0.58f, c.z + length * k },
                    Vector3{ 0.035f, height * 0.2f, 0.05f }, paint, Paint );
    // Roof lamps and the orange beacon.
    for ( float side : { -1.0f, 1.0f } )
        mb.ball( Vector3{ c.x + side * half * 0.55f, c.y + height * 1.04f, c.z + length * 0.78f }, Vector3{ 0.11f, 0.09f, 0.08f },
                 Color{ 250, 244, 214, 255 }, 1, Mat{ 0.8f, 0.9f } );
    mb.ball( Vector3{ c.x, c.y + height * 1.08f, c.z - length * 0.3f }, Vector3{ 0.1f, 0.12f, 0.1f }, Color{ 255, 168, 30, 255 }, 1,
             Mat{ 0.9f, 0.9f } );
}

/**
 * @brief A tracked carrier with its round cabin.
 * @param[out] mb     where the triangles go
 * @param[in]  d      how finely
 * @param[in]  paint  its colour
 */
void carrier( MeshBuilder &mb, CarDetailE d, Color paint )
{
    for ( float side : { -1.0f, 1.0f } ) crawler( mb, d, side * 0.86f, -2.3f, 2.3f, 0.72f, 0.56f );
    soft( mb, d, Vector3{ 0.0f, 0.82f, 0.0f }, Vector3{ 1.12f, 0.2f, 2.2f }, 0.14f, Dark, Metal );
    soft( mb, d, Vector3{ 0.0f, 1.18f, 1.6f }, Vector3{ 0.95f, 0.3f, 0.62f }, 0.28f, paint );
    cabin( mb, d, Vector3{ 0.0f, 0.98f, -0.55f }, 1.08f, 1.55f, 1.5f, paint );
    mb.tube( Vector3{ 0.7f, 2.45f, -1.7f }, Vector3{ 0.72f, 3.5f, -1.75f }, 0.015f, 4, Steel, Metal );
}

/**
 * @brief A groomer: broad tracks, a small cabin, the blade in front and the tiller behind.
 * @param[out] mb     where the triangles go
 * @param[in]  d      how finely
 * @param[in]  paint  its colour
 */
void groomer( MeshBuilder &mb, CarDetailE d, Color paint )
{
    for ( float side : { -1.0f, 1.0f } ) crawler( mb, d, side * 0.9f, -1.9f, 1.6f, 0.82f, 0.72f );
    soft( mb, d, Vector3{ 0.0f, 0.92f, -0.2f }, Vector3{ 1.05f, 0.24f, 1.7f }, 0.16f, paint );
    cabin( mb, d, Vector3{ 0.0f, 1.14f, 0.35f }, 0.95f, 1.0f, 1.45f, paint );
    soft( mb, d, Vector3{ 0.0f, 1.42f, -1.3f }, Vector3{ 0.8f, 0.32f, 0.55f }, 0.25f, paint );
    // The blade, curved: its ends bent forward.
    const int n = d == CarDetailE::FAR ? 2 : 6;
    for ( int i = 0; i < n; ++i )
    {
        auto at = [&]( int k )
        {
            const float u = 2.0f * static_cast<float>( k ) / static_cast<float>( n ) - 1.0f;
            return Vector2{ u * 1.35f, 2.35f + 0.42f * u * u };
        };
        const Vector2 a = at( i ), b = at( i + 1 );
        const Vector3 p0{ a.x, 0.1f, a.y + 0.1f }, p1{ b.x, 0.1f, b.y + 0.1f }, p2{ b.x, 0.55f, b.y - 0.08f },
            p3{ a.x, 0.55f, a.y - 0.08f }, q2{ b.x, 0.95f, b.y + 0.06f }, q3{ a.x, 0.95f, a.y + 0.06f };
        mb.quad( p0, p1, p2, p3, Steel, Metal );
        mb.quad( p3, p2, p1, p0, Steel, Metal );
        mb.quad( p3, p2, q2, q3, paint, Paint );
        mb.quad( q3, q2, p2, p3, paint, Paint );
        mb.tube( q3, q2, 0.04f, 5, Dark, Metal );
    }
    for ( float side : { -1.0f, 1.0f } )
        mb.tube( Vector3{ side * 0.5f, 0.6f, 1.4f }, Vector3{ side * 0.7f, 0.5f, 2.45f }, 0.07f, 6, Dark, Metal );
    // The tiller and its comb.
    mb.limb( Vector3{ -1.2f, 0.36f, -2.45f }, Vector3{ 1.2f, 0.36f, -2.45f }, 0.26f, 0.26f, d == CarDetailE::FAR ? 6 : 12, Dark,
             Metal, 1 );
    soft( mb, d, Vector3{ 0.0f, 0.2f, -2.78f }, Vector3{ 1.28f, 0.07f, 0.16f }, 0.05f, Rubber, Mat{} );
    mb.tube( Vector3{ 0.0f, 0.95f, -1.8f }, Vector3{ 0.0f, 0.55f, -2.4f }, 0.1f, 6, Steel, Metal );
}

/**
 * @brief A tractor train: a tractor on broad tracks pulling sledges with tanks and boxes.
 * @param[out] mb      where the triangles go
 * @param[in]  d       how finely
 * @param[in]  paint   the tractor's colour
 * @param[in]  sleds   how many sledges (3 to 5)
 * @param[in]  length  the whole train's
 */
void train( MeshBuilder &mb, CarDetailE d, Color paint, int sleds, float length )
{
    const float front = length * 0.5f, z = front - 2.2f;
    for ( float side : { -1.0f, 1.0f } ) crawler( mb, d, side * 0.92f, z - 2.1f, z + 2.1f, 1.0f, 0.7f );
    soft( mb, d, Vector3{ 0.0f, 1.12f, z }, Vector3{ 1.05f, 0.2f, 2.0f }, 0.14f, Dark, Metal );
    soft( mb, d, Vector3{ 0.0f, 1.56f, z + 1.2f }, Vector3{ 0.82f, 0.36f, 0.85f }, 0.32f, paint );
    cabin( mb, d, Vector3{ 0.0f, 1.3f, z - 0.9f }, 1.02f, 1.05f, 1.6f, paint );
    mb.tube( Vector3{ 0.6f, 1.8f, z + 0.3f }, Vector3{ 0.6f, 2.9f, z + 0.3f }, 0.09f, 8, Dark, Metal, true );
    float at = z - 2.1f;
    const float each = ( length - 4.3f ) / static_cast<float>( sleds );
    const Color loads[3] = { Red, Blue, Orange };
    for ( int k = 0; k < sleds; ++k )
    {
        mb.tube( Vector3{ 0.0f, 0.55f, at }, Vector3{ 0.0f, 0.45f, at - 0.55f }, 0.06f, 6, Steel, Metal );
        sledge( mb, d, at - each * 0.5f - 0.15f, 1.05f, each - 0.55f, k % 2 == 0, loads[( k + sleds ) % 3] );
        at -= each;
    }
}

/**
 * @brief A van on six balloon tyres, high over the snow.
 * @param[out] mb     where the triangles go
 * @param[in]  d      how finely
 * @param[in]  paint  its colour
 */
void balloonVan( MeshBuilder &mb, CarDetailE d, Color paint )
{
    for ( float side : { -1.0f, 1.0f } )
        for ( float z : { -2.05f, -0.45f, 2.0f } )
            placeWheel( mb, Vector3{ side * 1.0f, 0.68f, z }, 0.68f, Steel, d == CarDetailE::FAR ? 0 : 1, 0.6f, 6 );
    soft( mb, d, Vector3{ 0.0f, 0.95f, -0.1f }, Vector3{ 0.7f, 0.22f, 2.8f }, 0.18f, Dark, Metal );
    soft( mb, d, Vector3{ 0.0f, 1.72f, -0.45f }, Vector3{ 1.1f, 0.34f, 2.45f }, 0.28f, paint );
    cabin( mb, d, Vector3{ 0.0f, 1.55f, -0.45f }, 1.12f, 2.4f, 1.45f, paint );
    soft( mb, d, Vector3{ 0.0f, 3.02f, -0.45f }, Vector3{ 1.0f, 0.1f, 2.1f }, 0.09f, White );
    soft( mb, d, Vector3{ 0.0f, 1.55f, 2.4f }, Vector3{ 0.98f, 0.42f, 0.55f }, 0.36f, paint );
}

}   // namespace

std::vector<IceSpec> pisteVehicles()
{
    std::vector<IceSpec> out;
    auto add = [&]( IceE ice, const char *name, std::function<void( MeshBuilder &, CarDetailE )> build, float length, float width,
                    float pace, bool truck, float lamps )
    {
        auto fitted = [build, length, width, lamps]( MeshBuilder &mb, CarDetailE d )
        {
            build( mb, d );
            fitSignals( mb, length, width, lamps );
        };
        out.push_back( { ice, { name, fitted, length, width, 0u, 0, pace, truck } } );
    };
    struct Sled
    {
        Color m_paint, m_coat;   ///< the hood and the rider's parka
        bool  m_tows;            ///< with a sledge behind
    };
    for ( const Sled &s : { Sled{ Orange, Red, false }, Sled{ Yellow, Blue, true }, Sled{ Red, Orange, false },
                            Sled{ Blue, Yellow, true } } )
        add( IceE::SLED, "snowmobile",
             [s]( MeshBuilder &mb, CarDetailE d ) { snowmobile( mb, d, s.m_paint, s.m_coat, s.m_tows ); }, s.m_tows ? 4.9f : 3.0f,
             1.2f, 0.78f, false, 0.6f );
    for ( Color c : { Red, Orange, Yellow } )
        add( IceE::CARRIER, "carrier", [c]( MeshBuilder &mb, CarDetailE d ) { carrier( mb, d, c ); }, 4.7f, 2.3f, 0.62f, true,
             1.05f );
    for ( Color c : { Red, Yellow } )
        add( IceE::GROOMER, "groomer", [c]( MeshBuilder &mb, CarDetailE d ) { groomer( mb, d, c ); }, 5.8f, 2.7f, 0.45f, true,
             1.05f );
    add( IceE::TRAIN, "tractor train", []( MeshBuilder &mb, CarDetailE d ) { train( mb, d, Red, 3, 16.0f ); }, 16.0f, 2.55f,
         0.42f, true, 1.05f );
    add( IceE::TRAIN, "tractor train", []( MeshBuilder &mb, CarDetailE d ) { train( mb, d, Orange, 4, 19.5f ); }, 19.5f, 2.55f,
         0.4f, true, 1.05f );
    for ( Color c : { Red, Orange } )
        add( IceE::BALLOON, "balloon van", [c]( MeshBuilder &mb, CarDetailE d ) { balloonVan( mb, d, c ); }, 6.2f, 2.6f, 0.7f,
             true, 1.05f );
    return out;
}

}   // namespace sunstreak
