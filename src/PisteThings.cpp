/**
 * @file PisteThings.cpp
 * @brief The things beside the tracks of Antarctica, round and smooth, and light copies for far off.
 * @author Rene Weller
 */
#include "PisteThings.h"

#include "MathUtil.h"
#include "Rng.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace sunstreak
{

namespace
{

using Ring = std::vector<Vector3>;   ///< the points round one cross-section

const Color Orange = { 232, 108, 32, 255 };   ///< orange cloth and paint
const Color Red = { 192, 40, 34, 255 };   ///< red
const Color Yellow = { 236, 188, 40, 255 };   ///< yellow
const Color Green = { 42, 134, 80, 255 };   ///< green
const Color Blue = { 40, 88, 158, 255 };   ///< blue
const Color Black = { 34, 34, 40, 255 };   ///< black
const Color Steel = { 120, 128, 140, 255 };   ///< bare metal
const Color Bamboo = { 170, 136, 74, 255 };   ///< bamboo canes
const Color Wood = { 146, 104, 62, 255 };   ///< wood
const Color Canvas = { 150, 126, 86, 255 };   ///< canvas
const Color Snow = { 232, 240, 251, 255 };   ///< snow
const Color Ice = { 138, 190, 226, 255 };   ///< blue ice

/**
 * @brief A flat ellipse of soft blue on the ground: the shadow of what stands on white.
 * @param[out] m  where it goes
 * @param[in]  x  its middle
 * @param[in]  z  its middle
 * @param[in]  rx half its width
 * @param[in]  rz half its length
 */
void shadow( MeshBuilder &m, float x, float z, float rx, float rz )
{
    for ( int i = 0; i < 12; ++i )
    {
        const float a = Tau * static_cast<float>( i ) / 12.0f, b = Tau * static_cast<float>( i + 1 ) / 12.0f;
        m.tri( Vector3{ x, 0.045f, z }, Vector3{ x + std::cos( b ) * rx, 0.045f, z + std::sin( b ) * rz },
               Vector3{ x + std::cos( a ) * rx, 0.045f, z + std::sin( a ) * rz }, Color{ 186, 204, 234, 255 } );
    }
}

/**
 * @brief A level ring, going round so that a loft upwards looks outwards.
 * @param[in] c      its middle
 * @param[in] rx     half its width
 * @param[in] rz     half its length
 * @param[in] sides  its points
 * @param[in] square 2 for an ellipse, more for a rounded square
 * @return the ring
 */
Ring level( Vector3 c, float rx, float rz, int sides, float square = 2.0f )
{
    Ring r;
    for ( int i = 0; i < sides; ++i )
    {
        const float a = Tau * static_cast<float>( i ) / static_cast<float>( sides );
        const float co = std::cos( a ), si = -std::sin( a );
        const float k = square == 2.0f ? 1.0f : std::pow( std::pow( std::abs( co ), square ) + std::pow( std::abs( si ), square ), -1.0f / square );
        r.push_back( { c.x + co * rx * k, c.y, c.z + si * rz * k } );
    }
    return r;
}

/**
 * @brief A thin rod through some points, without round ends.
 * @param[out] m      where it goes
 * @param[in]  p      the points
 * @param[in]  r      its radius
 * @param[in]  sides  its sides
 * @param[in]  col    its colour
 */
void rod( MeshBuilder &m, const std::vector<Vector3> &p, float r, int sides, Color col )
{
    for ( size_t i = 0; i + 1 < p.size(); ++i ) m.limb( p[i], p[i + 1], r, r, sides, col, Mat{}, 0 );
}

/**
 * @brief A pennant flying from a post, in three waves.
 * @param[out] m      where it goes
 * @param[in]  top    where it hangs from
 * @param[in]  len    its length
 * @param[in]  deep   its height at the post
 * @param[in]  col    its colour
 * @param[in]  parts  pieces along it
 */
void pennant( MeshBuilder &m, Vector3 top, float len, float deep, Color col, int parts )
{
    const size_t first = m.vertexCount();
    auto         point = [&]( int i, bool low )
    {
        const float f = static_cast<float>( i ) / static_cast<float>( parts );
        return Vector3{ top.x + len * f * 0.92f, top.y - deep * ( low ? 1.0f - 0.45f * f : 0.45f * f ) - 0.1f * f,
                        top.z + 0.09f * f * std::sin( 3.0f * PI * f ) + len * 0.25f * f };
    };
    for ( int i = 0; i < parts; ++i )
    {
        const Vector3 a = point( i, false ), b = point( i + 1, false ), c = point( i + 1, true ), d = point( i, true );
        m.quad( a, b, c, d, col, Mat{ 0.14f, 0.0f } );
        m.quad( d, c, b, a, scaleColor( col, 0.82f ), Mat{ 0.14f, 0.0f } );
    }
    m.swayFrom( first, top.y - deep, top.y, 0.14f );
}

/**
 * @brief A boulder: rings from the ground to the crown, lumpy, cut flat on a few sides, hollowed on one.
 * @param[out] m      where it goes
 * @param[in]  c      its foot's middle
 * @param[in]  size   half its width, its height and half its length
 * @param[in]  col    its colour
 * @param[in]  h      what varies
 * @param[in]  hollow how deep the wind has scooped one side (0 none)
 * @param[in]  farAway the light form
 */
void boulder( MeshBuilder &m, Vector3 c, Vector3 size, Color col, uint64_t h, float hollow, bool farAway )
{
    const int sides = farAway ? 6 : 12, levels = farAway ? 3 : 6;
    Vector3   cut[3];
    float     at[3];
    for ( int k = 0; k < 3; ++k )
    {
        const float a = Tau * hashFloat( h, 5 + k ), up = 0.1f + 0.8f * hashFloat( h, 9 + k );
        cut[k] = Vector3Normalize( { std::cos( a ), up, std::sin( a ) } );
        at[k] = 0.72f + 0.16f * hashFloat( h, 13 + k );
    }
    const float side = Tau * hashFloat( h, 17 );
    const Vector3 scoop = Vector3Normalize( { std::cos( side ), 0.35f, std::sin( side ) } );
    std::vector<Ring> rings;
    for ( int l = 0; l <= levels; ++l )
    {
        const float phi = -0.35f + ( PI * 0.5f + 0.35f ) * static_cast<float>( l ) / static_cast<float>( levels );
        Ring        r;
        for ( int i = 0; i < sides; ++i )
        {
            const float a = Tau * static_cast<float>( i ) / static_cast<float>( sides );
            Vector3     d = { std::cos( phi ) * std::cos( a ), std::sin( phi ), -std::cos( phi ) * std::sin( a ) };
            if ( l == levels ) d = { d.x * 0.02f, 1.0f, d.z * 0.02f };
            float k = 1.0f + 0.16f * ( hashFloat( h, 100 + static_cast<uint64_t>( ( l % levels ) * sides + i ) ) - 0.5f );
            for ( int q = 0; q < 3; ++q )
                if ( const float along = Vector3DotProduct( d, cut[q] ) * k; along > at[q] ) k *= at[q] / along;
            if ( hollow > 0.0f ) k *= 1.0f - hollow * smoothstepf( 0.45f, 0.95f, Vector3DotProduct( d, scoop ) );
            r.push_back( { c.x + d.x * size.x * k, c.y + size.y * ( 0.25f + 0.75f * d.y * k ), c.z + d.z * size.z * k } );
        }
        rings.push_back( r );
    }
    m.loft( rings, col, Mat{ 0.0f, 0.15f }, 55.0f, false );
}

/**
 * @brief A soft cap of snow.
 * @param[out] m  where it goes
 * @param[in]  c  the middle of its underside
 * @param[in]  r  half its width, its height and half its length
 * @param[in]  farAway the light form
 */
void cap( MeshBuilder &m, Vector3 c, Vector3 r, bool farAway )
{
    const int sides = farAway ? 6 : 10;
    m.loft( { level( { c.x, c.y - r.y * 0.35f, c.z }, r.x * 0.92f, r.z * 0.92f, sides ), level( c, r.x, r.z, sides ),
              level( { c.x, c.y + r.y * 0.65f, c.z }, r.x * 0.68f, r.z * 0.68f, sides ),
              level( { c.x, c.y + r.y, c.z }, 0.01f, 0.01f, sides ) },
            Snow, Mat{}, 60.0f, false );
}

/**
 * @brief A drum with its two rings, standing.
 * @param[out] m       where it goes
 * @param[in]  foot    its foot
 * @param[in]  col     its paint
 * @param[in]  farAway the light form
 */
void drum( MeshBuilder &m, Vector3 foot, Color col, bool farAway )
{
    const int   sides = farAway ? 8 : 16;
    const float r = 0.3f;
    std::vector<Ring> rings;
    auto        put = [&]( float y, float rr ) { rings.push_back( level( { foot.x, foot.y + y, foot.z }, rr, rr, sides ) ); };
    put( 0.0f, r - 0.02f );
    put( 0.02f, r );
    if ( !farAway )
        for ( float y : { 0.3f, 0.6f } ) put( y - 0.025f, r ), put( y, r + 0.018f ), put( y + 0.025f, r );
    put( 0.88f, r );
    put( 0.9f, r - 0.02f );
    m.loft( rings, col, Mat{ 0.0f, 0.3f }, 45.0f, true );
}

/**
 * @brief A round tent with seams, door, guys and a skirt of snow, behind a low wall of blocks.
 * @param[out] m       where it goes
 * @param[in]  h       what varies
 * @param[in]  farAway the light form
 * @return its size
 */
PisteThingSize domeTent( MeshBuilder &m, uint64_t h, bool farAway )
{
    const Color cloth = h % 3 == 0 ? Yellow : h % 3 == 1 ? Orange : Red;
    const float rx = 1.35f, rz = 1.75f, high = 1.5f;
    const int   sides = farAway ? 8 : 14, levels = farAway ? 3 : 5;
    shadow( m, 0.35f, 0.0f, 2.1f, 2.4f );
    std::vector<Ring> rings;
    for ( int l = 0; l <= levels; ++l )
    {
        const float phi = PI * 0.5f * static_cast<float>( l ) / static_cast<float>( levels );
        const float k = l == levels ? 0.02f : std::cos( phi );
        rings.push_back( level( { 0.0f, high * std::sin( phi ), 0.0f }, rx * k, rz * k, sides ) );
    }
    m.loft( rings, cloth, Mat{}, 60.0f, false );
    m.loft( { level( { 0, -0.05f, 0 }, rx + 0.32f, rz + 0.32f, sides ), level( { 0, 0.16f, 0 }, rx + 0.06f, rz + 0.06f, sides ),
              level( { 0, 0.14f, 0 }, rx - 0.1f, rz - 0.1f, sides ) },
            Snow, Mat{}, 60.0f, false );
    if ( farAway ) return { high, 1.8f };
    for ( int k = 0; k < 4; ++k )
    {   // The seams over the poles, and a guy from each.
        const float a = PI * 0.25f + PI * 0.5f * static_cast<float>( k );
        std::vector<Vector3> seam;
        for ( int l = 0; l <= 5; ++l )
        {
            const float phi = PI * 0.5f * static_cast<float>( l ) / 5.0f;
            seam.push_back( { std::cos( a ) * rx * std::cos( phi ) * 1.005f, high * std::sin( phi ) * 1.005f,
                              std::sin( a ) * rz * std::cos( phi ) * 1.005f } );
        }
        rod( m, seam, 0.022f, 5, scaleColor( cloth, 0.62f ) );
        m.limb( seam[2], { std::cos( a ) * rx * 1.9f, 0.0f, std::sin( a ) * rz * 1.9f }, 0.007f, 0.007f, 3, Black, Mat{}, 0 );
    }
    // The round door looks to the track, its rim round it.
    m.ball( { -rx * 0.9f, 0.55f, 0.0f }, { 0.2f, 0.46f, 0.46f }, scaleColor( cloth, 0.55f ), 1 );
    m.ball( { -rx * 0.96f, 0.53f, 0.0f }, { 0.18f, 0.36f, 0.36f }, Black, 1 );
    // Blocks of snow cut and set on one another to break the wind.
    for ( int i = 0; i < 7; ++i )
    {
        const float z = -2.4f + 0.8f * static_cast<float>( i );
        const float x = 2.4f - 0.08f * z * z;
        m.roundBox( { x, 0.2f, z }, { 0.22f, 0.22f, 0.37f }, 0.08f, Snow );
        if ( i > 0 && i < 6 && i % 2 ) m.roundBox( { x, 0.6f, z + 0.4f }, { 0.2f, 0.19f, 0.34f }, 0.08f, Color{ 208, 222, 244, 255 } );
    }
    return { high, 2.0f };
}

/**
 * @brief The four-sided tent of the field parties, its ventilation tube at the top.
 * @param[out] m       where it goes
 * @param[in]  h       what varies
 * @param[in]  farAway the light form
 * @return its size
 */
PisteThingSize pyramidTent( MeshBuilder &m, uint64_t h, bool farAway )
{
    const Color cloth = h % 2 ? Orange : Yellow;
    const float half = 1.35f, high = 2.4f;
    const int   sides = farAway ? 8 : 16;
    shadow( m, 0.0f, 0.0f, 2.2f, 2.2f );
    std::vector<Ring> rings;
    for ( float f : { 0.0f, 0.28f, 0.6f, 0.9f, 1.0f } )
    {   // The faces sag a little between the poles.
        const float r = std::max( 0.05f, half * ( 1.0f - f ) * ( 1.0f - 0.22f * f * ( 1.0f - f ) ) + 0.1f * f );
        rings.push_back( level( { 0.0f, high * f, 0.0f }, r, r, sides, 6.0f ) );
    }
    m.loft( rings, cloth, Mat{}, 28.0f, true );
    m.loft( { level( { 0, -0.05f, 0 }, half + 0.35f, half + 0.35f, sides, 4.0f ),
              level( { 0, 0.18f, 0 }, half + 0.02f, half + 0.02f, sides, 4.0f ),
              level( { 0, 0.14f, 0 }, half - 0.2f, half - 0.2f, sides, 4.0f ) },
            Snow, Mat{}, 60.0f, false );
    m.limb( { 0, high - 0.1f, 0 }, { 0.0f, high + 0.28f, 0.0f }, 0.11f, 0.1f, farAway ? 5 : 10, Black, Mat{}, 0 );
    if ( farAway ) return { high, 1.5f };
    m.ball( { -half * 0.74f, 0.55f, 0.0f }, { 0.2f, 0.44f, 0.4f }, scaleColor( cloth, 0.55f ), 1 );
    for ( int k = 0; k < 4; ++k )
    {
        const float x = k < 2 ? 1.0f : -1.0f, z = k % 2 ? 1.0f : -1.0f;
        rod( m, { { 0.0f, high, 0.0f }, { x * half * 0.52f, high * 0.5f, z * half * 0.52f }, { x * half * 1.02f, 0.05f, z * half * 1.02f } },
             0.022f, 5, scaleColor( cloth, 0.6f ) );
        m.limb( { x * half * 0.52f, high * 0.5f, z * half * 0.52f }, { x * half * 1.8f, 0.0f, z * half * 1.8f }, 0.007f, 0.007f, 3, Black,
                Mat{}, 0 );
    }
    return { high + 0.3f, 1.6f };
}

/**
 * @brief A sledge on slim runners, loaded with cases and bags under straps.
 * @param[out] m       where it goes
 * @param[in]  h       what varies
 * @param[in]  farAway the light form
 * @return its size
 */
PisteThingSize sledge( MeshBuilder &m, uint64_t h, bool farAway )
{
    shadow( m, 0.2f, 0.2f, 1.2f, 2.6f );
    const int sides = farAway ? 4 : 6;
    for ( float x : { -0.55f, 0.55f } )
    {
        std::vector<Vector3> run = { { x, 0.06f, -1.9f }, { x, 0.06f, 1.5f }, { x, 0.14f, 2.0f }, { x, 0.34f, 2.3f }, { x, 0.62f, 2.4f } };
        if ( farAway )
            m.limb( run.front(), run.back(), 0.06f, 0.06f, sides, Wood, Mat{}, 0 );
        else
            for ( size_t i = 0; i + 1 < run.size(); ++i ) m.limb( run[i], run[i + 1], 0.05f, 0.05f, sides, Wood, Mat{}, i + 2 == run.size() ? 1 : 0 );
        if ( !farAway )
            for ( float z = -1.5f; z < 1.6f; z += 1.0f ) m.limb( { x, 0.06f, z }, { x, 0.34f, z }, 0.03f, 0.03f, 6, Wood, Mat{}, 0 );
    }
    for ( int i = 0; i < ( farAway ? 1 : 5 ); ++i )
    {
        if ( farAway )
            m.box( { 0.0f, 0.36f, -0.2f }, { 0.6f, 0.04f, 1.7f }, Wood );
        else
            m.roundBox( { -0.44f + 0.22f * static_cast<float>( i ), 0.37f, -0.2f }, { 0.08f, 0.03f, 1.7f }, 0.02f, Wood );
    }
    const Color first = h % 2 ? Orange : Red;
    m.roundBox( { 0.0f, 0.72f, -1.25f }, { 0.52f, 0.32f, 0.48f }, 0.12f, first, Mat{}, farAway ? 1 : 2 );
    m.roundBox( { 0.0f, 0.66f, -0.2f }, { 0.55f, 0.26f, 0.5f }, 0.12f, Blue, Mat{}, farAway ? 1 : 2 );
    if ( !farAway ) m.roundBox( { -0.04f, 1.1f, -0.2f }, { 0.4f, 0.18f, 0.38f }, 0.1f, Canvas, Mat{}, 1 );
    // Bags, round and long.
    m.limb( { -0.3f, 0.66f, 0.65f }, { 0.3f, 0.66f, 0.65f }, 0.27f, 0.27f, farAway ? 6 : 10, Green, Mat{}, farAway ? 0 : 1 );
    if ( !farAway ) m.limb( { -0.2f, 0.6f, 1.15f }, { 0.25f, 0.6f, 1.2f }, 0.2f, 0.2f, 10, Canvas, Mat{}, 1 );
    if ( !farAway )
        for ( float z : { -1.25f, -0.2f, 0.65f } )
        {   // Straps over the load, down to the slats.
            const float top = z < -1.0f ? 1.05f : z < 0.0f ? 1.3f : 0.95f, wide = z < 0.0f && z > -1.0f ? 0.42f : 0.54f;
            rod( m, { { -0.58f, 0.38f, z }, { -wide, top - 0.08f, z }, { -wide + 0.14f, top, z }, { wide - 0.14f, top, z },
                      { wide, top - 0.08f, z }, { 0.58f, 0.38f, z } },
                 0.022f, 4, Black );
        }
    return { 1.3f, 1.5f };
}

/**
 * @brief A depot of fuel drums with a marker.
 * @param[out] m       where it goes
 * @param[in]  h       what varies
 * @param[in]  farAway the light form
 * @return its size
 */
PisteThingSize drums( MeshBuilder &m, uint64_t h, bool farAway )
{
    shadow( m, 0.2f, 0.2f, 1.2f, 2.0f );
    const Color paint[3] = { Red, Blue, Orange };
    for ( int i = 0; i < ( farAway ? 3 : 4 ); ++i )
        drum( m, { i < 3 ? 0.0f : 0.66f, 0.0f, i < 3 ? -0.66f + 0.64f * static_cast<float>( i ) : -0.35f },
              paint[( h + i ) % 3], farAway );
    m.limb( { 0.1f, 0.0f, 1.35f }, { 0.1f, 2.4f, 1.35f }, 0.018f, 0.018f, farAway ? 4 : 8, Bamboo, Mat{}, 0 );
    pennant( m, { 0.1f, 2.4f, 1.35f }, 0.9f, 0.35f, Green, farAway ? 2 : 9 );
    return { 2.4f, 1.3f };
}

/**
 * @brief A weather mast: cups, a vane, the instruments' white box and guys.
 * @param[out] m       where it goes
 * @param[in]  farAway the light form
 * @return its size
 */
PisteThingSize mast( MeshBuilder &m, bool farAway )
{
    shadow( m, 0.0f, 0.0f, 0.6f, 0.6f );
    const float high = 4.2f;
    const int   sides = farAway ? 4 : 8;
    m.limb( { 0, 0, 0 }, { 0, high, 0 }, 0.02f, 0.018f, sides, Steel, Mat{}, 0 );
    for ( int i = 0; i < 3; ++i )
    {
        const float   a = Tau * static_cast<float>( i ) / 3.0f;
        const Vector3 cup = { std::cos( a ) * 0.34f, high, std::sin( a ) * 0.34f };
        m.limb( { 0, high, 0 }, cup, 0.01f, 0.01f, 4, Steel, Mat{}, 0 );
        m.ball( cup, { 0.085f, 0.075f, 0.085f }, Red, farAway ? 0 : 1 );
        if ( !farAway ) m.limb( { 0, high * 0.68f, 0 }, { std::cos( a ) * 1.6f, 0.0f, std::sin( a ) * 1.6f }, 0.006f, 0.006f, 3, Steel, Mat{}, 0 );
    }
    m.limb( { -0.4f, high - 0.45f, 0 }, { 0.3f, high - 0.45f, 0 }, 0.012f, 0.012f, 4, Steel, Mat{}, 0 );
    m.roundBox( { 0.42f, high - 0.45f, 0 }, { 0.16f, 0.13f, 0.012f }, 0.01f, Red );
    m.roundBox( { 0.0f, 1.75f, 0.0f }, { 0.17f, 0.24f, 0.17f }, 0.06f, Color{ 240, 242, 246, 255 }, Mat{}, farAway ? 1 : 2 );
    m.roundBox( { 0.0f, 1.0f, 0.0f }, { 0.14f, 0.16f, 0.12f }, 0.04f, Orange );
    return { high, 0.4f };
}

/**
 * @brief A tall marker and two short ones.
 * @param[out] m       where it goes
 * @param[in]  h       what varies (one in six is black)
 * @param[in]  farAway the light form
 * @return its size
 */
PisteThingSize marker( MeshBuilder &m, uint64_t h, bool farAway )
{
    shadow( m, 0.0f, 0.0f, 0.45f, 1.6f );
    const Color cloth = h % 6 == 0 ? Black : ( h / 6 ) % 3 == 0 ? Red : ( h / 6 ) % 3 == 1 ? Orange : Green;
    for ( int i = 0; i < 3; ++i )
    {
        const float   tall = i == 0 ? 3.2f : 1.8f, z = i == 0 ? 0.0f : i == 1 ? -1.3f : 1.3f;
        const Vector3 top = { 0.04f * static_cast<float>( i ), tall, z };
        m.limb( { 0, 0, z }, top, 0.018f, 0.015f, farAway ? 4 : 8, Bamboo, Mat{}, farAway ? 0 : 1 );
        pennant( m, top, i == 0 ? 0.9f : 0.6f, i == 0 ? 0.35f : 0.26f, cloth, farAway ? 2 : 9 );
    }
    drum( m, { 0.42f, -0.55f, 0.35f }, Blue, farAway );
    return { 3.2f, 0.5f };
}

/**
 * @brief Boulders of blue ice with caps of snow.
 * @param[out] m       where it goes
 * @param[in]  h       what varies
 * @param[in]  farAway the light form
 * @return its size
 */
PisteThingSize iceBlocks( MeshBuilder &m, uint64_t h, bool farAway )
{
    shadow( m, 0.4f, 0.0f, 2.4f, 3.2f );
    const float big = 1.25f + 0.35f * hashFloat( h, 1 );
    boulder( m, { 0.0f, -0.1f, 0.0f }, { big, big * 1.5f, big * 1.15f }, Ice, h, 0.18f, farAway );
    cap( m, { 0.0f, big * 1.5f * 0.86f, 0.0f }, { big * 0.66f, big * 0.3f, big * 0.74f }, farAway );
    for ( int i = 0; i < ( farAway ? 2 : 4 ); ++i )
    {
        const uint64_t k = hash64( h + i + 1 );
        const float    r = 0.42f + 0.45f * hashFloat( k, 1 );
        const Vector3  at = { ( hashFloat( k, 2 ) - 0.4f ) * 2.2f, -0.1f, ( i % 2 ? 1.0f : -1.0f ) * ( big + 0.2f + 0.5f * static_cast<float>( i / 2 ) ) };
        boulder( m, at, { r, r * 1.15f, r }, scaleColor( Ice, 0.94f + 0.14f * hashFloat( k, 3 ) ), k, 0.0f, farAway );
        if ( r > 0.6f ) cap( m, { at.x, at.y + r * 1.0f, at.z }, { r * 0.62f, r * 0.28f, r * 0.62f }, farAway );
    }
    return { big * 1.8f, big + 0.3f };
}

/**
 * @brief Slabs of a pressure ridge, thick, round-edged, snow on top, leaning on one another two ways.
 * @param[out] m       where it goes
 * @param[in]  h       what varies
 * @param[in]  farAway the light form
 * @return its size
 */
PisteThingSize pressureRidge( MeshBuilder &m, uint64_t h, bool farAway )
{
    shadow( m, 0.3f, 0.0f, 2.0f, 3.8f );
    float high = 0.0f;
    for ( int i = 0; i < 5; ++i )
    {
        const uint64_t k = hash64( h + 31 * i );
        const float    wide = 0.75f + 0.6f * hashFloat( k, 1 ), tall = 0.6f + 0.65f * hashFloat( k, 2 ),
                    thick = 0.14f + 0.08f * hashFloat( k, 3 );
        const float lean = ( i % 2 ? 1.0f : -1.0f ) * ( 0.35f + 0.5f * hashFloat( k, 4 ) ), turn = ( hashFloat( k, 5 ) - 0.5f ) * 1.5f;
        MeshBuilder slab;
        const Color tone = scaleColor( Ice, 1.02f + 0.16f * hashFloat( k, 6 ) );
        if ( farAway )
        {
            slab.box( { 0.0f, tall * 0.75f, 0.0f }, { thick, tall, wide }, tone );
            slab.box( { 0.0f, tall * 1.75f, 0.0f }, { thick * 1.15f, 0.09f, wide * 0.92f }, Snow );
        }
        else
        {
            slab.roundBox( { 0.0f, tall * 0.75f, 0.0f }, { thick, tall, wide }, thick * 0.8f, tone, Mat{ 0.0f, 0.15f }, 2 );
            slab.roundBox( { 0.0f, tall * 1.75f, 0.0f }, { thick * 1.15f, 0.09f, wide * 0.92f }, 0.085f, Snow, Mat{}, 1 );
        }
        // Turned about the upright, then leaning along the ridge or across it.
        const Vector3 fwd = { std::sin( turn ), 0.0f, std::cos( turn ) }, flat = { std::cos( turn ), 0.0f, -std::sin( turn ) };
        const Vector3 up = { flat.x * std::sin( lean ), std::cos( lean ), flat.z * std::sin( lean ) };
        const Vector3 left = Vector3CrossProduct( up, fwd );
        m.appendBasis( slab, left, up, fwd,
                       { ( hashFloat( k, 7 ) - 0.5f ) * 0.9f, -0.15f, -2.6f + 1.3f * static_cast<float>( i ) } );
        high = std::max( high, tall * 1.7f * std::cos( lean ) );
    }
    return { high, 1.8f };
}

/**
 * @brief A group of the long tongues the wind cuts into the snow: a smooth back to windward, a scooped lee with a lip.
 * @param[out] m       where it goes
 * @param[in]  h       what varies
 * @param[in]  farAway the light form
 * @return its size
 */
PisteThingSize sastrugi( MeshBuilder &m, uint64_t h, bool farAway )
{
    // Across the tongue and its height, from the back's foot over the crest and down the lee, then underneath.
    static const float Shape[8][2] = { { 1.7f, 0.0f }, { 1.15f, 0.28f }, { 0.5f, 0.72f }, { -0.1f, 1.0f },
                                       { -0.52f, 0.86f }, { -0.3f, 0.34f }, { -0.95f, 0.02f }, { 0.3f, -0.12f } };
    // The back is bright, the scoop under the lip in soft blue shade.
    static const Color Tone[8] = { { 232, 240, 251, 255 }, { 238, 245, 253, 255 }, { 242, 247, 253, 255 }, { 240, 246, 253, 255 },
                                   { 228, 237, 251, 255 }, { 210, 225, 248, 255 }, { 218, 231, 249, 255 }, { 224, 234, 249, 255 } };
    const int   tongues = 3 + static_cast<int>( h % 3 ), steps = farAway ? 4 : 9;
    float       high = 0.0f;
    for ( int t = 0; t < ( farAway ? 3 : tongues ); ++t )
    {
        const uint64_t k = hash64( h + 57 * t );
        const float    len = 3.6f + 3.4f * hashFloat( k, 1 ), up = 0.5f + 0.9f * hashFloat( k, 2 ) * ( t == 0 ? 1.0f : 0.75f ),
                    wide = 0.45f + 0.5f * up;
        const float ox = -0.6f + 1.25f * static_cast<float>( t ), oz = ( hashFloat( k, 3 ) - 0.5f ) * 5.0f;
        const float slant = -0.12f + 0.3f * hashFloat( h, 4 );
        shadow( m, ox - wide * 0.75f, oz, wide * 0.6f, len * 0.4f );
        std::vector<Ring> rings;
        for ( int s = 0; s <= steps; ++s )
        {
            const float f = static_cast<float>( s ) / static_cast<float>( steps );
            // Blunt and high towards the wind, drawn out into a thin tail.
            const float size = std::max( 0.015f, std::pow( std::sin( PI * std::pow( f, 0.7f ) ), 0.8f ) );
            Ring        r;
            for ( int p = 0; p < 8; ++p )
            {
                const float z = oz + ( f - 0.5f ) * len;
                r.push_back( { ox + Shape[p][0] * wide * ( 0.35f + 0.65f * size ) + slant * ( f - 0.5f ) * len,
                               Shape[p][1] * up * size - 0.02f, z } );
            }
            rings.push_back( r );
        }
        const size_t first = m.vertexCount();
        for ( size_t a = 0; a + 1 < rings.size(); ++a )
            for ( int p = 0; p < 8; ++p )
            {
                const int     q = ( p + 1 ) % 8;
                const Vector3 v[4] = { rings[a][p], rings[a][q], rings[a + 1][q], rings[a + 1][p] };
                const Color   c[4] = { Tone[p], Tone[q], Tone[q], Tone[p] };
                const Mat     mats[4];
                m.quadV( v, c, mats );
            }
        m.smoothNormals( first, 55.0f );
        high = std::max( high, up );
    }
    return { high, 1.2f };
}

/**
 * @brief A parked snow carrier: round cab and body on two broad tracks.
 * @param[out] m       where it goes
 * @param[in]  h       what varies
 * @param[in]  farAway the light form
 * @return its size
 */
PisteThingSize carrier( MeshBuilder &m, uint64_t h, bool farAway )
{
    shadow( m, 0.2f, 0.0f, 1.9f, 2.9f );
    const int seg = farAway ? 1 : 2;
    for ( float x : { -0.98f, 0.98f } )
    {
        m.roundBox( { x, 0.4f, 0.0f }, { 0.28f, 0.4f, 2.1f }, 0.28f, Black, Mat{}, seg );
        if ( !farAway )
            for ( float z : { -1.65f, -0.55f, 0.55f, 1.65f } )
                m.limb( { x - 0.3f, 0.4f, z }, { x + 0.3f, 0.4f, z }, 0.24f, 0.24f, 10, Steel, Mat{}, 1 );
    }
    const Color paint = h % 2 ? Orange : Red;
    m.roundBox( { 0.0f, 1.18f, 0.0f }, { 1.1f, 0.42f, 2.15f }, 0.34f, paint, Mat{ 0.0f, 0.35f }, seg );
    m.roundBox( { 0.0f, 2.05f, 0.75f }, { 0.98f, 0.62f, 1.05f }, 0.45f, paint, Mat{ 0.0f, 0.35f }, seg );
    m.roundBox( { 0.0f, 2.22f, 0.75f }, { 1.0f, 0.27f, 0.82f }, 0.2f, Color{ 44, 62, 90, 255 }, Mat{ 0.0f, 0.8f }, 1 );
    if ( !farAway ) m.roundBox( { 0.0f, 2.22f, 0.75f }, { 0.72f, 0.27f, 1.07f }, 0.2f, Color{ 44, 62, 90, 255 }, Mat{ 0.0f, 0.8f }, 1 );
    m.ball( { 0.0f, 2.78f, 0.75f }, { 0.14f, 0.12f, 0.14f }, Color{ 255, 190, 40, 255 }, farAway ? 0 : 1, Mat{ 0.7f, 0.0f } );
    m.roundBox( { 0.0f, 1.85f, -1.15f }, { 0.8f, 0.28f, 0.6f }, 0.16f, Canvas, Mat{}, 1 );
    return { 2.9f, 2.0f };
}

/**
 * @brief A small wind generator that keeps a few batteries full.
 * @param[out] m       where it goes
 * @param[in]  h       what varies
 * @param[in]  farAway the light form
 * @return its size
 */
PisteThingSize generator( MeshBuilder &m, uint64_t h, bool farAway )
{
    shadow( m, 0.3f, 0.0f, 1.1f, 0.9f );
    const Vector3 hub = { 0.0f, 3.4f, 0.0f };
    m.limb( { 0, 0, 0 }, hub, 0.035f, 0.03f, farAway ? 4 : 8, Steel, Mat{}, 0 );
    const float turn = Tau * hashFloat( h, 5 );
    for ( int i = 0; i < 3; ++i )
    {   // Blades: broad in the middle, round at the tip, seen from along the road.
        const float a = turn + Tau * static_cast<float>( i ) / 3.0f;
        auto        p = [&]( float out, float side ) {
            return Vector3{ hub.x + std::cos( a ) * out - std::sin( a ) * side, hub.y + std::sin( a ) * out + std::cos( a ) * side,
                            hub.z - 0.12f };
        };
        const Vector3 edge[6] = { p( 0.08f, -0.03f ), p( 0.45f, -0.09f ), p( 1.05f, -0.05f ), p( 1.2f, 0.02f ), p( 0.5f, 0.1f ), p( 0.08f, 0.05f ) };
        for ( int k = 1; k + 1 < 6; ++k )
        {
            m.tri( edge[0], edge[k], edge[k + 1], Color{ 236, 238, 242, 255 } );
            m.tri( edge[0], edge[k + 1], edge[k], Color{ 236, 238, 242, 255 } );
        }
    }
    m.ball( { hub.x, hub.y, hub.z - 0.06f }, { 0.12f, 0.12f, 0.2f }, Red, farAway ? 0 : 1 );
    m.limb( hub, { 0.0f, 3.4f, 0.55f }, 0.04f, 0.015f, 5, Steel, Mat{}, 0 );
    m.roundBox( { 0.0f, 3.45f, 0.65f }, { 0.012f, 0.16f, 0.16f }, 0.01f, Red );
    m.roundBox( { 0.45f, 0.3f, 0.0f }, { 0.34f, 0.3f, 0.5f }, 0.1f, Blue, Mat{}, farAway ? 1 : 2 );
    return { 4.4f, 0.6f };
}

/**
 * @brief Boulders the wind has hollowed (the dry valleys).
 * @param[out] m       where it goes
 * @param[in]  h       what varies
 * @param[in]  farAway the light form
 * @return its size
 */
PisteThingSize rocks( MeshBuilder &m, uint64_t h, bool farAway )
{
    const Color tone = h % 2 ? Color{ 100, 76, 60, 255 } : Color{ 78, 66, 60, 255 };
    const float big = 0.9f + 0.6f * hashFloat( h, 1 );
    boulder( m, { 0.0f, -0.15f, 0.0f }, { big, big * 1.35f, big * 1.2f }, tone, h, 0.45f, farAway );
    for ( int i = 0; i < ( farAway ? 1 : 3 ); ++i )
    {
        const uint64_t k = hash64( h + i + 9 );
        const float    r = 0.3f + 0.35f * hashFloat( k, 1 );
        boulder( m, { ( hashFloat( k, 2 ) - 0.5f ) * 2.0f, -0.08f, ( i % 2 ? 1.0f : -1.0f ) * ( big + 0.6f + 0.4f * static_cast<float>( i ) ) },
                 { r, r, r * 1.2f }, scaleColor( tone, 0.9f + 0.25f * hashFloat( k, 3 ) ), k, 0.25f, farAway );
    }
    return { big * 1.5f, big };
}

/**
 * @brief A stream gauge: the pipe in its cairn, a logger's box on a post, a panel for the sun.
 * @param[out] m       where it goes
 * @param[in]  h       what varies
 * @param[in]  farAway the light form
 * @return its size
 */
PisteThingSize gauge( MeshBuilder &m, uint64_t h, bool farAway )
{
    const int sides = farAway ? 5 : 10;
    m.limb( { 0, 0, 0 }, { 0, 1.4f, 0 }, 0.11f, 0.11f, sides, Steel, Mat{ 0.0f, 0.3f }, 1 );
    for ( int i = 0; i < ( farAway ? 2 : 6 ); ++i )
    {
        const float a = Tau * static_cast<float>( i ) / ( farAway ? 2.0f : 6.0f );
        boulder( m, { std::cos( a ) * 0.34f, -0.05f, std::sin( a ) * 0.34f }, { 0.22f, 0.26f, 0.22f }, Color{ 104, 88, 76, 255 },
                 hash64( h + i ), 0.0f, true );
    }
    m.limb( { 0, 0, 1.1f }, { 0, 1.8f, 1.1f }, 0.02f, 0.02f, farAway ? 4 : 8, Steel, Mat{}, 0 );
    m.roundBox( { 0.0f, 1.45f, 1.1f }, { 0.16f, 0.2f, 0.22f }, 0.06f, Color{ 238, 240, 244, 255 } );
    m.roundBox( { -0.08f, 1.92f, 1.1f }, { 0.26f, 0.025f, 0.3f }, 0.02f, Color{ 40, 56, 100, 255 }, Mat{ 0.0f, 0.8f } );
    rod( m, { { 0.0f, 1.3f, 1.1f }, { 0.0f, 0.1f, 0.6f }, { 0.0f, 0.1f, 0.1f } }, 0.015f, 4, Black );
    return { 2.0f, 0.5f };
}

}   // namespace

PisteThingSize buildPisteThing( MeshBuilder &m, PisteThingE kind, uint64_t h, bool farAway )
{
    switch ( kind )
    {
    case PisteThingE::DOME_TENT: return domeTent( m, h, farAway );
    case PisteThingE::PYRAMID_TENT: return pyramidTent( m, h, farAway );
    case PisteThingE::SLEDGE: return sledge( m, h, farAway );
    case PisteThingE::DRUMS: return drums( m, h, farAway );
    case PisteThingE::MAST: return mast( m, farAway );
    case PisteThingE::MARKER: return marker( m, h, farAway );
    case PisteThingE::ICE: return iceBlocks( m, h, farAway );
    case PisteThingE::PRESSURE: return pressureRidge( m, h, farAway );
    case PisteThingE::SASTRUGI: return sastrugi( m, h, farAway );
    case PisteThingE::CARRIER: return carrier( m, h, farAway );
    case PisteThingE::GENERATOR: return generator( m, h, farAway );
    case PisteThingE::BOULDER: return rocks( m, h, farAway );
    case PisteThingE::GAUGE: return gauge( m, h, farAway );
    default: return {};
    }
}

PisteThingE pisteThingAt( uint64_t key, long slot, bool bare )
{
    using E = PisteThingE;
    const uint64_t h = hash64( key + static_cast<uint64_t>( slot ) * 2053 );
    // Now and then a slot stays empty: the width of the land.
    if ( h % 8 == 0 ) return E::COUNT;
    if ( bare )
    {   // Rocks and what a field party leaves, by turns; a marker once in a kilometre.
        if ( slot % 2 == 0 ) return E::BOULDER;
        if ( slot % 12 == 5 ) return E::MARKER;
        return ( h >> 8 ) % 2 ? E::PYRAMID_TENT : E::GAUGE;
    }
    // What the land makes and what people left take turns, so no kind follows itself.
    static const E land[5] = { E::SASTRUGI, E::ICE, E::SASTRUGI, E::PRESSURE, E::ICE };
    static const E left[8] = { E::DOME_TENT, E::SLEDGE, E::MARKER, E::CARRIER, E::PYRAMID_TENT, E::DRUMS, E::MAST, E::GENERATOR };
    return slot % 2 ? land[( h >> 8 ) % 5] : left[( h >> 16 ) % 8];
}

}   // namespace sunstreak
