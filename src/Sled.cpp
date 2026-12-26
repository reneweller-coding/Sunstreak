/**
 * @file Sled.cpp
 * @brief The geometry of the snowmobile and of the ski plane (Sled.h).
 * @author Rene Weller
 */
#include "Sled.h"

#include "Biome.h"
#include "MathUtil.h"
#include "MeshBuilder.h"
#include "Models.h"

#include <algorithm>
#include <cmath>

namespace sunstreak
{

namespace
{

const Mat   Gloss{ 0.0f, 0.55f };    ///< paint
const Mat   Matt{ 0.0f, 0.12f };     ///< rubber, cloth
const Mat   Shine{ 0.0f, 0.8f };     ///< metal, glass
const Mat   Lit{ 0.7f, 0.3f };       ///< a lamp
const Color Black{ 26, 27, 31, 255 };      ///< dark parts
const Color Rubber{ 34, 34, 38, 255 };     ///< the track
const Color Steel{ 150, 156, 168, 255 };   ///< bare metal
const Color Seat{ 36, 34, 36, 255 };       ///< the seat's cover

constexpr float BeltRearZ = -1.14f;    ///< where the track turns round at the back
constexpr float BeltFrontZ = -0.08f;   ///< and at the front
constexpr float BeltRearY = 0.215f;    ///< the rear wheel's height
constexpr float BeltFrontY = 0.235f;   ///< the front wheel's height
constexpr float BeltRearR = 0.19f;     ///< the rear turn's radius
constexpr float BeltFrontR = 0.17f;    ///< the front turn's radius
constexpr float BeltHalf = 0.25f;      ///< half the track's width

/** @brief A cross-section along the machine: a rounded rectangle. */
struct Cut
{
    float m_z;    ///< along
    float m_hw;   ///< half width
    float m_yb;   ///< bottom
    float m_yt;   ///< top
};

/**
 * @brief A rounded body through cross-sections, closed at both ends.
 * @param[out] mb    where the triangles go
 * @param[in]  cuts  the sections, z rising
 * @param[in]  col   its colour
 * @param[in]  mat   its material
 * @param[in]  n     corners round a section
 * @param[in]  x     its middle across
 * @param[in]  boxy  below 1 squarer
 */
void hull( MeshBuilder &mb, const std::vector<Cut> &cuts, Color col, Mat mat, int n, float x = 0.0f, float boxy = 0.7f )
{
    std::vector<std::vector<Vector3>> rings;
    auto                              ring = [&]( const Cut &q, float shrink )
    {
        std::vector<Vector3> r;
        const float          cy = ( q.m_yb + q.m_yt ) * 0.5f, hy = ( q.m_yt - q.m_yb ) * 0.5f;
        for ( int i = 0; i < n; ++i )
        {
            const float a = Tau * ( static_cast<float>( i ) + 0.5f ) / static_cast<float>( n );
            const float cs = std::cos( a ), sn = std::sin( a );
            r.push_back( { x + shrink * q.m_hw * std::copysign( std::pow( std::abs( cs ), boxy ), cs ),
                           cy + shrink * hy * std::copysign( std::pow( std::abs( sn ), boxy ), sn ), q.m_z } );
        }
        rings.push_back( std::move( r ) );
    };
    ring( cuts.front(), 0.05f );
    for ( const Cut &q : cuts ) ring( q, 1.0f );
    ring( cuts.back(), 0.05f );
    mb.loft( rings, col, mat, 55.0f );
}

/**
 * @brief A point of the track's loop.
 * @param[in] d  metres along it from the rear of the bottom run, forwards
 * @return the point (x = 0)
 */
Vector3 beltPoint( float d )
{
    const float bottom = BeltFrontZ - BeltRearZ, front = PI * BeltFrontR, top = bottom, rear = PI * BeltRearR;
    d = std::fmod( d, bottom + front + top + rear );
    const float yb0 = BeltRearY - BeltRearR, yb1 = BeltFrontY - BeltFrontR;
    if ( d < bottom ) return { 0.0f, lerpf( yb0, yb1, d / bottom ), BeltRearZ + d };
    d -= bottom;
    if ( d < front )
    {
        const float a = -PI * 0.5f + d / BeltFrontR;
        return { 0.0f, BeltFrontY + BeltFrontR * std::sin( a ), BeltFrontZ + BeltFrontR * std::cos( a ) };
    }
    d -= front;
    if ( d < top ) return { 0.0f, lerpf( BeltFrontY + BeltFrontR, BeltRearY + BeltRearR, d / top ), BeltFrontZ - d };
    d -= top;
    const float a = PI * 0.5f + d / BeltRearR;
    return { 0.0f, BeltRearY + BeltRearR * std::sin( a ), BeltRearZ + BeltRearR * std::cos( a ) };
}

/**
 * @brief The length of the track's loop.
 * @return metres
 */
float beltLength()
{
    return 2.0f * ( BeltFrontZ - BeltRearZ ) + PI * ( BeltFrontR + BeltRearR );
}

/**
 * @brief The colour of a parka that stands out against a paint.
 * @param[in] paint  the paint
 * @return it
 */
Color parkaFor( int paint )
{
    static const Color parkas[3] = { { 206, 44, 36, 255 }, { 238, 128, 20, 255 }, { 34, 78, 170, 255 } };
    const Color        body = paintColor( paint );
    for ( int k = 0; k < 3; ++k )
    {
        const Color c = parkas[( paint + k ) % 3];
        if ( std::abs( c.r - body.r ) + std::abs( c.g - body.g ) + std::abs( c.b - body.b ) > 150 ) return c;
    }
    return parkas[2];
}

/**
 * @brief The machine without rider, skis and lugs.
 * @param[out] mb     where the triangles go
 * @param[in]  paint  the paint
 * @param[in]  n      corners round a section
 */
void bodyOf( MeshBuilder &mb, int paint, int n )
{
    const Color c = paintColor( paint );
    const int   design = ( ( paint % 3 ) + 3 ) % 3;
    const bool  pale = c.r + c.g + c.b > 520;
    const Color trim = pale ? Color{ 34, 46, 82, 255 } : Color{ 232, 236, 240, 255 };
    const Color lower = design == 1 ? trim : c;

    // The track's carcass and the wheels it runs round.
    const int around = 40;
    for ( int i = 0; i < around; ++i )
    {
        const Vector3 a = beltPoint( beltLength() * static_cast<float>( i ) / around ),
                      b = beltPoint( beltLength() * static_cast<float>( i + 1 ) / around );
        const Vector3 al{ BeltHalf, a.y, a.z }, ar{ -BeltHalf, a.y, a.z }, bl{ BeltHalf, b.y, b.z }, br{ -BeltHalf, b.y, b.z };
        mb.quad( al, ar, br, bl, Rubber, Matt );
        mb.quad( bl, br, ar, al, Rubber, Matt );
    }
    for ( float side : { -1.0f, 1.0f } )
    {
        const float x = side * ( BeltHalf - 0.05f );
        mb.limb( { x, BeltRearY, BeltRearZ }, { x + side * 0.04f, BeltRearY, BeltRearZ }, 0.15f, 0.15f, n, Black, Matt );
        mb.limb( { x, BeltFrontY, BeltFrontZ }, { x + side * 0.04f, BeltFrontY, BeltFrontZ }, 0.13f, 0.13f, n, Black, Matt );
        mb.limb( { x, BeltRearY, BeltRearZ }, { x, 0.17f, -0.55f }, 0.035f, 0.035f, 6, Steel, Shine );
        mb.limb( { x, 0.17f, -0.55f }, { x, BeltFrontY, BeltFrontZ }, 0.035f, 0.035f, 6, Steel, Shine );
        mb.limb( { x, 0.17f, -0.55f }, { x, 0.45f, -0.40f }, 0.03f, 0.03f, 6, Black, Matt );
    }
    // The tunnel over the track, curving down at the tail, and the running boards with their toe holds.
    hull( mb, { { -1.45f, 0.27f, 0.40f, 0.52f }, { -1.20f, 0.31f, 0.44f, 0.58f }, { -0.40f, 0.31f, 0.43f, 0.60f },
                { 0.20f, 0.30f, 0.36f, 0.66f } },
          design == 1 ? c : Black, Gloss, n, 0.0f, 0.45f );
    for ( float side : { -1.0f, 1.0f } )
    {
        hull( mb, { { -0.62f, 0.09f, 0.325f, 0.375f }, { 0.30f, 0.10f, 0.325f, 0.375f }, { 0.52f, 0.05f, 0.36f, 0.44f } },
              Black, Matt, 6, side * 0.33f, 0.4f );
        mb.limb( { side * 0.30f, 0.40f, -0.62f }, { side * 0.30f, 0.56f, -0.75f }, 0.02f, 0.02f, 5, Steel, Shine );
    }
    // The belly pan and the cowl over the engine: round, its nose low.
    hull( mb, { { 0.18f, 0.27f, 0.22f, 0.50f }, { 0.75f, 0.31f, 0.20f, 0.52f }, { 1.20f, 0.20f, 0.25f, 0.50f },
                { 1.40f, 0.09f, 0.32f, 0.46f } },
          design == 1 ? trim : Black, Gloss, n );
    hull( mb, { { 0.20f, 0.33f, 0.40f, 0.76f }, { 0.48f, 0.40f, 0.36f, 0.93f }, { 0.80f, 0.40f, 0.34f, 0.90f },
                { 1.10f, 0.32f, 0.36f, 0.76f }, { 1.34f, 0.19f, 0.38f, 0.63f }, { 1.47f, 0.07f, 0.42f, 0.53f } },
          lower, Gloss, n );
    hull( mb, { { 0.24f, 0.26f, 0.60f, 0.80f }, { 0.50f, 0.33f, 0.66f, 0.96f }, { 0.82f, 0.31f, 0.66f, 0.93f },
                { 1.10f, 0.22f, 0.62f, 0.79f }, { 1.30f, 0.09f, 0.56f, 0.66f } },
          c, Gloss, n );
    // The design.
    if ( design == 0 )
    {
        // Two stripes over the cowl and one along each side of the tunnel.
        for ( float x : { -0.09f, 0.09f } )
            hull( mb, { { 0.50f, 0.035f, 0.92f, 0.975f }, { 0.82f, 0.035f, 0.90f, 0.945f }, { 1.10f, 0.03f, 0.77f, 0.805f },
                        { 1.28f, 0.02f, 0.65f, 0.68f } },
                  trim, Gloss, 6, x );
        for ( float side : { -1.0f, 1.0f } )
            hull( mb, { { -1.20f, 0.008f, 0.49f, 0.53f }, { 0.12f, 0.008f, 0.49f, 0.55f } }, c, Gloss, 6, side * 0.315f );
    }
    else if ( design == 2 )
    {
        // Three slanted bars on each flank.
        for ( float side : { -1.0f, 1.0f } )
            for ( int k = 0; k < 3; ++k )
            {
                const float z = 0.48f + 0.19f * static_cast<float>( k ), x = side * 0.412f;
                const Vector3 a{ x, 0.48f, z }, b{ x, 0.48f, z + 0.09f }, d{ x, 0.78f, z - 0.10f }, e{ x, 0.78f, z - 0.01f };
                mb.quad( a, b, e, d, trim, Gloss );
                mb.quad( d, e, b, a, trim, Gloss );
            }
    }
    // The lamp in the nose and the two small ones beside it.
    mb.ball( { 0.0f, 0.69f, 1.27f }, { 0.13f, 0.075f, 0.07f }, Color{ 255, 246, 214, 255 }, 1, Lit );
    mb.ball( { 0.0f, 0.69f, 1.25f }, { 0.155f, 0.095f, 0.06f }, Black, 1, Gloss );
    for ( float side : { -1.0f, 1.0f } )
        mb.ball( { side * 0.29f, 0.70f, 1.17f }, { 0.04f, 0.03f, 0.03f }, Color{ 255, 170, 30, 255 }, 0, Lit );
    // The low windscreen, bowed round, leaning back.
    constexpr int bows = 6;
    auto          glassAt = []( float u, float t )
    {
        const float half = lerpf( 0.27f, 0.17f, t * t );
        return Vector3{ u * half, lerpf( 0.90f, 1.17f, t ) - 0.04f * u * u, lerpf( 0.80f, 0.60f, t ) - 0.14f * u * u };
    };
    for ( int j = 0; j < 3; ++j )
        for ( int i = 0; i < bows; ++i )
        {
            const float u0 = -1.0f + 2.0f * static_cast<float>( i ) / bows, u1 = -1.0f + 2.0f * static_cast<float>( i + 1 ) / bows;
            const float t0 = static_cast<float>( j ) / 3.0f, t1 = static_cast<float>( j + 1 ) / 3.0f;
            const Color glass = j == 2 ? Color{ 40, 52, 70, 255 } : Color{ 70, 104, 132, 255 };
            mb.quad( glassAt( u0, t0 ), glassAt( u1, t0 ), glassAt( u1, t1 ), glassAt( u0, t1 ), glass, Shine );
            mb.quad( glassAt( u0, t1 ), glassAt( u1, t1 ), glassAt( u1, t0 ), glassAt( u0, t0 ), glass, Shine );
        }
    // The console, then the long seat.
    hull( mb, { { 0.02f, 0.11f, 0.60f, 0.90f }, { 0.22f, 0.20f, 0.60f, 0.99f }, { 0.50f, 0.17f, 0.70f, 0.97f } }, c, Gloss, n );
    hull( mb, { { -0.92f, 0.10f, 0.62f, 0.90f }, { -0.70f, 0.18f, 0.56f, 0.93f }, { -0.30f, 0.17f, 0.56f, 0.88f },
                { 0.06f, 0.09f, 0.62f, 0.90f } },
          Seat, Matt, n );
    hull( mb, { { -0.95f, 0.14f, 0.56f, 0.72f }, { -0.40f, 0.21f, 0.55f, 0.70f }, { 0.08f, 0.14f, 0.55f, 0.74f } }, c, Gloss, n );
    // The arms that hold the skis.
    for ( float side : { -1.0f, 1.0f } )
    {
        mb.limb( { side * 0.24f, 0.36f, 0.82f }, { side * 0.52f, 0.34f, 1.00f }, 0.028f, 0.024f, 6, Black, Gloss );
        mb.limb( { side * 0.24f, 0.36f, 1.12f }, { side * 0.52f, 0.34f, 1.00f }, 0.028f, 0.024f, 6, Black, Gloss );
        mb.limb( { side * 0.24f, 0.56f, 0.98f }, { side * 0.50f, 0.24f, 1.00f }, 0.022f, 0.022f, 6, Steel, Shine );
    }
    // The rack behind the seat, the duffel bag and the spare can strapped on it.
    for ( float side : { -1.0f, 1.0f } )
        mb.limb( { side * 0.27f, 0.66f, -0.90f }, { side * 0.27f, 0.66f, -1.46f }, 0.018f, 0.018f, 5, Steel, Shine );
    mb.limb( { -0.27f, 0.66f, -1.46f }, { 0.27f, 0.66f, -1.46f }, 0.018f, 0.018f, 5, Steel, Shine );
    for ( float z : { -1.00f, -1.38f } )
        mb.limb( { -0.27f, 0.64f, z }, { 0.27f, 0.64f, z }, 0.015f, 0.015f, 5, Black, Matt );
    const Color bag{ 92, 104, 60, 255 };
    mb.limb( { -0.27f, 0.84f, -1.07f }, { 0.27f, 0.84f, -1.07f }, 0.155f, 0.155f, n, bag, Matt, 2 );
    for ( float x : { -0.13f, 0.13f } )
        mb.limb( { x - 0.02f, 0.84f, -1.07f }, { x + 0.02f, 0.84f, -1.07f }, 0.162f, 0.162f, n, Black, Matt, 0 );
    mb.roundBox( { -0.08f, 0.83f, -1.34f }, { 0.16f, 0.15f, 0.08f }, 0.05f, Color{ 188, 34, 28, 255 }, Gloss, 2 );
    mb.limb( { -0.14f, 1.00f, -1.34f }, { -0.02f, 1.00f, -1.34f }, 0.018f, 0.018f, 5, Color{ 188, 34, 28, 255 }, Gloss );
    mb.limb( { -0.20f, 0.97f, -1.34f }, { -0.20f, 1.02f, -1.34f }, 0.03f, 0.022f, 6, Black, Matt );
    // Tail lamp, snow flap.
    mb.ball( { 0.0f, 0.55f, -1.45f }, { 0.11f, 0.04f, 0.035f }, Color{ 230, 30, 24, 255 }, 1, Lit );
    const Vector3 f0{ 0.27f, 0.42f, -1.42f }, f1{ -0.27f, 0.42f, -1.42f }, f2{ -0.27f, 0.17f, -1.50f }, f3{ 0.27f, 0.17f, -1.50f };
    mb.quad( f0, f1, f2, f3, Rubber, Matt );
    mb.quad( f3, f2, f1, f0, Rubber, Matt );
}

/**
 * @brief A ski about its pivot: the runner with its turned-up tip, the spindle and a grab loop.
 * @param[out] mb     where the triangles go
 * @param[in]  paint  the paint
 * @param[in]  n      corners round a section
 */
void skiOf( MeshBuilder &mb, int paint, int n )
{
    const Color c = paintColor( paint ), dark{ 40, 44, 54, 255 };
    hull( mb, { { -0.48f, 0.075f, 0.0f, 0.055f }, { -0.20f, 0.095f, 0.0f, 0.06f }, { 0.30f, 0.09f, 0.0f, 0.06f },
                { 0.52f, 0.08f, 0.03f, 0.09f }, { 0.66f, 0.05f, 0.12f, 0.17f }, { 0.71f, 0.02f, 0.21f, 0.24f } },
          dark, Gloss, n, 0.0f, 0.5f );
    hull( mb, { { -0.30f, 0.045f, 0.05f, 0.10f }, { 0.0f, 0.055f, 0.05f, 0.15f }, { 0.28f, 0.04f, 0.05f, 0.09f } }, c, Gloss, n );
    mb.limb( { 0.0f, 0.10f, 0.0f }, { 0.0f, 0.38f, -0.02f }, 0.04f, 0.032f, 6, Black, Gloss );
    mb.limb( { 0.0f, 0.08f, 0.34f }, { 0.0f, 0.22f, 0.50f }, 0.014f, 0.014f, 5, Black, Gloss );
    mb.limb( { 0.0f, 0.22f, 0.50f }, { 0.0f, 0.23f, 0.68f }, 0.014f, 0.014f, 5, Black, Gloss );
}

/**
 * @brief The track's lugs, shifted along it.
 * @param[out] mb     where the triangles go
 * @param[in]  shift  0..1 of a spacing
 */
void lugsOf( MeshBuilder &mb, float shift )
{
    const int   count = static_cast<int>( beltLength() / SledBeltSpacing );
    const float apart = beltLength() / static_cast<float>( count );
    for ( int i = 0; i < count; ++i )
    {
        const Vector3 p = beltPoint( ( static_cast<float>( i ) + shift ) * apart );
        mb.limb( { -BeltHalf - 0.015f, p.y, p.z }, { BeltHalf + 0.015f, p.y, p.z }, 0.028f, 0.028f, 4, Color{ 70, 70, 78, 255 },
                 Matt, 0 );
    }
}

/**
 * @brief The handlebar on its column, with the grips where the rider's hands are and two mirrors.
 * @param[out] mb  where the triangles go
 */
void barsOf( MeshBuilder &mb )
{
    mb.limb( { 0.0f, 0.90f, 0.46f }, { 0.0f, 1.13f, 0.34f }, 0.045f, 0.035f, 8, Black, Gloss );
    for ( float side : { -1.0f, 1.0f } )
    {
        mb.limb( { 0.0f, 1.13f, 0.34f }, { side * 0.28f, 1.17f, 0.33f }, 0.022f, 0.02f, 6, Black, Gloss );
        mb.limb( { side * 0.28f, 1.17f, 0.33f }, { side * 0.50f, 1.17f, 0.31f }, 0.028f, 0.028f, 6, Rubber, Matt );
        mb.ball( { side * 0.45f, 1.18f, 0.37f }, { 0.07f, 0.055f, 0.035f }, Black, 0, Gloss );   // hand guards
    }
    mb.roundBox( { 0.0f, 1.14f, 0.36f }, { 0.09f, 0.03f, 0.05f }, 0.02f, Color{ 60, 66, 80, 255 }, Shine );
}

/**
 * @brief The rider: the figure of an upright motorcycle, padded out, with goggles and a fur collar.
 * @param[out] mb      where the triangles go
 * @param[in]  paint   the paint
 * @param[in]  detail  how finely
 * @param[out] eyes    where the eyes are
 */
void riderOf( MeshBuilder &mb, int paint, CarDetailE detail, Vector3 &eyes )
{
    RideParts parts;
    buildRideParts( parts, sledRide( paint ), detail );
    mb = std::move( parts.m_rider );
    const float   thick = 1.07f;
    const Vector3 hips{ 0.0f, 0.95f, -0.20f };
    mb.scaleSince( 0, hips, thick, {} );
    eyes = Vector3Add( hips, Vector3Scale( Vector3Subtract( parts.m_eyes, hips ), thick ) );
    // Goggles: a broad amber band over the helmet's front, its strap round the sides.
    constexpr int n = 8;
    auto          at = [&]( float a, float y )
    { return Vector3{ 0.158f * std::sin( a ), y, eyes.z - 0.085f + 0.175f * std::cos( a ) }; };
    for ( int i = 0; i < n; ++i )
    {
        const float a0 = -2.5f + 5.0f * static_cast<float>( i ) / n, a1 = -2.5f + 5.0f * static_cast<float>( i + 1 ) / n;
        const bool  lens = std::abs( 0.5f * ( a0 + a1 ) ) < 1.0f;
        const float half = lens ? 0.042f : 0.018f;
        const Color col = lens ? Color{ 255, 170, 40, 255 } : Black;
        mb.quad( at( a0, eyes.y - half ), at( a1, eyes.y - half ), at( a1, eyes.y + half ), at( a0, eyes.y + half ), col,
                 lens ? Shine : Matt );
    }
    // The hood's fur, a ring round the shoulders' top.
    for ( int i = 0; i < 14; ++i )
    {
        const float a = Tau * static_cast<float>( i ) / 14.0f;
        mb.ball( { 0.15f * std::sin( a ), eyes.y - 0.17f - 0.02f * std::cos( a ), eyes.z - 0.11f + 0.14f * std::cos( a ) },
                 { 0.055f, 0.045f, 0.055f }, Color{ 196, 176, 146, 255 }, 0, Matt );
    }
}

}   // namespace

std::vector<int> duelPlaces( const std::function<bool( int )> &seen )
{
    std::vector<int> out;
    for ( int b = 0; b < biomeCount(); ++b )
        if ( ( b < 8 || seen( b ) ) && !biomeDef( static_cast<BiomeE>( b ) ).m_piste ) out.push_back( b );
    return out;
}

Ride sledRide( int paint )
{
    const Color parka = parkaFor( paint );
    Ride        ride = playerRide( TwoE::ADVENTURE, paintColor( paint ), parka );
    ride.m_look[0].m_bottomColor = Color{ 44, 46, 56, 255 };
    ride.m_helmet[0] = Color{ 236, 238, 242, 255 };
    ride.m_pillion = false;
    return ride;
}

const TwoShape &sledShape()
{
    static const TwoShape shape{ 3.1f, 1.3f, 340.0f, 0.9f, { 0.0f, 0.55f, -1.47f }, { 0.22f, 0.57f, -1.44f },
                                 { 0.29f, 0.70f, 1.19f }, { 0.0f, 0.69f, 1.33f } };
    return shape;
}

void buildSledParts( SledParts &out, int paint, CarDetailE detail )
{
    out = SledParts();
    const int n = detail == CarDetailE::FAR ? 6 : detail == CarDetailE::PLAYER ? 14 : 10;
    bodyOf( out.m_body, paint, n );
    barsOf( out.m_bars );
    for ( int i = 0; i < 2; ++i )
    {
        skiOf( out.m_ski[i], paint, n );
        out.m_skiAt[i] = { i == 0 ? 0.54f : -0.54f, 0.0f, 1.0f };
    }
    for ( int k = 0; k < SledBeltFrames; ++k ) lugsOf( out.m_belt[k], static_cast<float>( k ) / SledBeltFrames );
    out.m_barsAt = { 0.0f, 0.90f, 0.46f };
    out.m_rake = std::atan2( 0.12f, 0.23f );
    riderOf( out.m_rider, paint, detail, out.m_eyes );
}

void buildSled( MeshBuilder &mb, int paint, bool ridden, CarDetailE detail )
{
    SledParts p;
    buildSledParts( p, paint, detail );
    mb.append( p.m_body, { 0.0f, 0.0f, 0.0f }, 0.0f, 1.0f );
    mb.append( p.m_bars, { 0.0f, 0.0f, 0.0f }, 0.0f, 1.0f );
    mb.append( p.m_belt[0], { 0.0f, 0.0f, 0.0f }, 0.0f, 1.0f );
    for ( int i = 0; i < 2; ++i ) mb.append( p.m_ski[i], p.m_skiAt[i], 0.0f, 1.0f );
    if ( ridden ) mb.append( p.m_rider, { 0.0f, 0.0f, 0.0f }, 0.0f, 1.0f );
}

void buildSkiPlane( MeshBuilder &mb, float turned )
{
    const Color white{ 232, 236, 240, 255 }, red{ 204, 52, 32, 255 }, navy{ 34, 46, 82, 255 }, glass{ 40, 56, 80, 255 };
    // The round fuselage, its tail swept up, a band along the windows.
    hull( mb, { { -7.6f, 0.10f, 3.05f, 3.30f }, { -6.0f, 0.42f, 2.50f, 3.35f }, { -3.0f, 0.95f, 1.55f, 3.40f },
                { 0.5f, 1.10f, 1.35f, 3.50f }, { 3.6f, 1.05f, 1.35f, 3.45f }, { 5.2f, 0.82f, 1.45f, 3.05f },
                { 6.3f, 0.30f, 1.75f, 2.45f } },
          white, Gloss, 16, 0.0f, 0.95f );
    hull( mb, { { -6.2f, 0.42f, 2.55f, 2.80f }, { -3.0f, 0.97f, 1.95f, 2.30f }, { 3.6f, 1.07f, 1.95f, 2.30f },
                { 5.6f, 0.68f, 1.90f, 2.20f } },
          red, Gloss, 16, 0.0f, 0.95f );
    for ( float side : { -1.0f, 1.0f } )
        for ( float z : { -1.6f, -0.4f, 0.8f, 2.0f, 3.2f } )
            mb.ball( { side * 1.04f, 2.72f, z }, { 0.08f, 0.22f, 0.24f }, glass, 1, Shine );
    hull( mb, { { 4.5f, 0.80f, 2.70f, 3.22f }, { 5.15f, 0.74f, 2.55f, 3.08f }, { 5.6f, 0.45f, 2.45f, 2.75f } }, glass, Shine, 12 );
    // The high wing with its two engines, the tail fin and the tailplane.
    auto slab = [&]( Vector3 mid, float halfSpan, float chord, float thick, Color col )
    {
        mb.roundBox( mid, { halfSpan, thick, chord }, std::min( thick * 0.9f, 0.1f ), col, Gloss, 2 );
    };
    slab( { 0.0f, 3.55f, 1.2f }, 7.4f, 1.0f, 0.12f, white );
    for ( float side : { -1.0f, 1.0f } )
    {
        slab( { side * 7.9f, 3.55f, 1.2f }, 0.55f, 0.86f, 0.10f, red );
        const float x = side * 2.7f;
        hull( mb, { { -0.1f, 0.14f, 3.20f, 3.50f }, { 1.2f, 0.42f, 2.90f, 3.68f }, { 2.7f, 0.40f, 2.95f, 3.66f },
                    { 3.05f, 0.22f, 3.10f, 3.52f } },
              navy, Gloss, 12, x, 0.95f );
        mb.ball( { x, 3.31f, 3.15f }, { 0.14f, 0.14f, 0.2f }, Steel, 1, Shine );
        for ( int b = 0; b < 3; ++b )
        {
            const float a = turned * side + Tau * static_cast<float>( b ) / 3.0f;
            mb.limb( { x, 3.31f, 3.18f }, { x + 1.05f * std::cos( a ), 3.31f + 1.05f * std::sin( a ), 3.18f }, 0.09f, 0.045f, 5,
                     Black, Matt );
        }
        // Struts and the big skis under the engines.
        mb.limb( { x, 3.0f, 1.6f }, { x, 0.35f, 1.6f }, 0.09f, 0.07f, 8, Steel, Shine );
        mb.limb( { x, 1.2f, 1.6f }, { side * 0.9f, 1.8f, 1.2f }, 0.06f, 0.06f, 6, Steel, Shine );
        hull( mb, { { -0.1f, 0.24f, 0.0f, 0.14f }, { 1.6f, 0.30f, 0.0f, 0.16f }, { 2.9f, 0.26f, 0.02f, 0.18f },
                    { 3.4f, 0.14f, 0.22f, 0.34f } },
              red, Gloss, 8, x, 0.5f );
    }
    hull( mb, { { -0.55f, 0.16f, 0.0f, 0.12f }, { 0.4f, 0.18f, 0.0f, 0.12f } }, red, Gloss, 8, 0.0f, 0.5f );
    mb.limb( { 0.0f, 0.1f, 0.0f }, { 0.0f, 0.1f, -0.05f }, 0.02f, 0.02f, 4, Steel, Shine );
    mb.limb( { 0.0f, 0.1f, -0.05f }, { 0.0f, 2.2f, -4.6f }, 0.01f, 0.01f, 3, Steel, Shine, 0 );
    mb.limb( { 0.0f, 0.12f, 4.9f }, { 0.0f, 1.7f, 4.6f }, 0.07f, 0.07f, 8, Steel, Shine );
    hull( mb, { { 4.5f, 0.18f, 0.0f, 0.12f }, { 5.8f, 0.20f, 0.0f, 0.12f }, { 6.2f, 0.1f, 0.14f, 0.24f } }, red, Gloss, 8, 0.0f,
          0.5f );
    const Vector3 f0{ 0.0f, 3.2f, -5.2f }, f1{ 0.0f, 3.2f, -7.3f }, f2{ 0.0f, 5.6f, -7.9f }, f3{ 0.0f, 5.6f, -6.9f };
    for ( float x : { -0.07f, 0.07f } )
    {
        const Vector3 o{ x, 0.0f, 0.0f };
        mb.quad( Vector3Add( f0, o ), Vector3Add( f1, o ), Vector3Add( f2, o ), Vector3Add( f3, o ), red, Gloss );
        mb.quad( Vector3Add( f3, o ), Vector3Add( f2, o ), Vector3Add( f1, o ), Vector3Add( f0, o ), red, Gloss );
    }
    slab( { 0.0f, 3.25f, -6.7f }, 2.8f, 0.6f, 0.07f, white );
}

}   // namespace sunstreak
