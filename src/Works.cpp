/**
 * @file Works.cpp
 * @brief The shapes of the road works (Works.h).
 * @author Rene Weller
 */
#include "Works.h"

#include <raymath.h>

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <iterator>
#include <vector>

namespace sunstreak
{

namespace
{

constexpr Color Orange{ 255, 104, 16, 255 };    ///< warning orange
constexpr Color White{ 250, 250, 250, 255 };    ///< reflective white
constexpr Color Red{ 214, 28, 28, 255 };        ///< signal red
constexpr Color Yellow{ 255, 204, 0, 255 };     ///< sign and machine yellow
constexpr Color Black{ 22, 22, 24, 255 };       ///< rubber and paint
constexpr Color Grey{ 160, 162, 166, 255 };     ///< bare steel
constexpr Color Blue{ 22, 72, 180, 255 };       ///< the blue of mandatory signs
constexpr Color Bamboo{ 196, 160, 86, 255 };    ///< dry bamboo
constexpr Mat   Glow{ 1.0f, 0.0f };             ///< fully self-lit
constexpr Mat   Sheen{ 0.35f, 0.0f };           ///< reflective foil: stays visible in the dusk
constexpr Mat   Plastic{ 0.12f, 0.4f };         ///< bright plastic

/**
 * @brief A flat convex shape on a face towards the driver (-z), whichever way round its corners are given.
 * @param[out] mb    where the triangles go
 * @param[in]  c     its corners (x, y)
 * @param[in]  z     the face's depth
 * @param[in]  col   its colour
 * @param[in]  mat   its material
 */
void face( MeshBuilder &mb, std::vector<Vector2> c, float z, Color col, Mat mat = Sheen )
{
    float area = 0.0f;
    for ( size_t i = 0; i < c.size(); ++i )
    {
        const Vector2 a = c[i], b = c[( i + 1 ) % c.size()];
        area += a.x * b.y - b.x * a.y;
    }
    if ( area > 0.0f ) std::reverse( c.begin(), c.end() );
    for ( size_t i = 1; i + 1 < c.size(); ++i )
        mb.tri( Vector3{ c[0].x, c[0].y, z }, Vector3{ c[i].x, c[i].y, z }, Vector3{ c[i + 1].x, c[i + 1].y, z }, col,
                mat );
}

/**
 * @brief A thick line on such a face.
 * @param[out] mb     where the triangles go
 * @param[in]  a      start
 * @param[in]  b      end
 * @param[in]  z      the face's depth
 * @param[in]  width  its width
 * @param[in]  col    its colour
 * @param[in]  mat    its material
 */
void line( MeshBuilder &mb, Vector2 a, Vector2 b, float z, float width, Color col, Mat mat = Sheen )
{
    const Vector2 d = Vector2Normalize( Vector2Subtract( b, a ) );
    const Vector2 n = { -d.y * width * 0.5f, d.x * width * 0.5f };
    face( mb, { Vector2Add( a, n ), Vector2Add( b, n ), Vector2Subtract( b, n ), Vector2Subtract( a, n ) }, z, col, mat );
}

/**
 * @brief An arrow: a shaft and a head at b.
 * @param[out] mb     where the triangles go
 * @param[in]  a      tail
 * @param[in]  b      tip
 * @param[in]  z      the face's depth
 * @param[in]  width  the shaft's width
 * @param[in]  col    its colour
 */
void arrow( MeshBuilder &mb, Vector2 a, Vector2 b, float z, float width, Color col )
{
    const Vector2 d = Vector2Normalize( Vector2Subtract( b, a ) );
    const Vector2 n = { -d.y, d.x };
    const Vector2 neck = Vector2Subtract( b, Vector2Scale( d, width * 2.0f ) );
    line( mb, a, neck, z, width, col );
    face( mb, { b, Vector2Add( neck, Vector2Scale( n, width * 1.5f ) ), Vector2Subtract( neck, Vector2Scale( n, width * 1.5f ) ) },
          z, col );
}

/**
 * @brief A round face.
 * @param[out] mb   where the triangles go
 * @param[in]  c    its centre
 * @param[in]  r    its radius
 * @param[in]  z    the face's depth
 * @param[in]  col  its colour
 */
void disc( MeshBuilder &mb, Vector2 c, float r, float z, Color col )
{
    std::vector<Vector2> rim;
    for ( int k = 0; k < 14; ++k )
        rim.push_back( { c.x + r * std::cos( k * PI / 7.0f ), c.y + r * std::sin( k * PI / 7.0f ) } );
    face( mb, rim, z, col );
}

/**
 * @brief A horizontal plank in red and white slanting stripes, its front at z.
 * @param[out] mb     where the triangles go
 * @param[in]  half   half its width
 * @param[in]  y      its lower edge
 * @param[in]  high   its height
 * @param[in]  z      its front
 */
void plank( MeshBuilder &mb, float half, float y, float high, float z )
{
    mb.box( Vector3{ 0, y + high * 0.5f, z + 0.03f }, Vector3{ half, high * 0.5f, 0.025f }, White, Sheen );
    const float step = half / 3.0f;
    for ( float x = -half + step * 0.25f; x + step + high * 0.5f <= half + 0.01f; x += step * 2.0f )
        face( mb, { { x, y }, { x + step, y }, { x + step + high * 0.5f, y + high }, { x + high * 0.5f, y + high } },
              z - 0.005f, Red );
}

/**
 * @brief One of the four animals that hold a pipe: a fat body, its face and ears towards the driver.
 * @param[out] mb    where the triangles go
 * @param[in]  kind  0 frog, 1 rabbit, 2 monkey, 3 dolphin
 */
void animal( MeshBuilder &mb, int kind )
{
    static constexpr Color Bodies[] = { { 62, 176, 62, 255 }, { 246, 132, 168, 255 }, { 156, 92, 46, 255 },
                                        { 44, 140, 224, 255 } };
    const Color body = Bodies[kind];
    const Color pale = kind == 2 ? Color{ 238, 196, 150, 255 } : White;
    mb.box( Vector3{ 0, 0.05f, 0 }, Vector3{ 0.28f, 0.05f, 0.2f }, Black );
    mb.blob( Vector3{ 0, 0.42f, 0 }, Vector3{ 0.3f, 0.36f, 0.22f }, body, 3, 0.02f, Plastic );
    mb.blob( Vector3{ 0, 0.88f, 0 }, Vector3{ 0.27f, 0.23f, 0.2f }, body, 5, 0.02f, Plastic );
    disc( mb, { 0.0f, 0.4f }, 0.17f, -0.225f, pale );
    for ( float x : { -0.1f, 0.1f } )
    {
        const float up = kind == 0 ? 1.08f : 0.93f;
        if ( kind == 0 ) mb.blob( Vector3{ x * 1.3f, up, -0.03f }, Vector3{ 0.1f, 0.1f, 0.1f }, body, 7, 0.0f, Plastic );
        const float ex = kind == 0 ? x * 1.3f : x;
        disc( mb, { ex, up }, 0.06f, -0.215f, White );
        disc( mb, { ex, up }, 0.03f, -0.22f, Black );
    }
    if ( kind == 0 ) line( mb, { -0.14f, 0.82f }, { 0.14f, 0.82f }, -0.215f, 0.035f, Black );
    if ( kind == 1 )
        for ( float x : { -0.12f, 0.12f } )
        {
            mb.blob( Vector3{ x, 1.3f, 0 }, Vector3{ 0.08f, 0.26f, 0.06f }, body, 9, 0.0f, Plastic );
            line( mb, { x, 1.17f }, { x, 1.44f }, -0.07f, 0.06f, White );
        }
    if ( kind == 2 )
    {
        for ( float x : { -0.3f, 0.3f } )
        {
            mb.blob( Vector3{ x, 0.9f, 0 }, Vector3{ 0.11f, 0.11f, 0.06f }, body, 11, 0.0f, Plastic );
            disc( mb, { x, 0.9f }, 0.065f, -0.065f, pale );
        }
        disc( mb, { 0.0f, 0.82f }, 0.11f, -0.205f, pale );
    }
    if ( kind == 3 )
    {
        mb.taperedBox( Vector3{ 0, 1.05f, 0.04f }, Vector2{ 0.05f, 0.14f }, Vector3{ 0, 1.36f, 0.14f },
                       Vector2{ 0.01f, 0.02f }, body, Plastic );   // the fin
        mb.blob( Vector3{ 0, 0.8f, -0.2f }, Vector3{ 0.1f, 0.06f, 0.14f }, pale, 13, 0.0f, Plastic );   // the snout
    }
}

}   // namespace

int worksLineByName( const std::string &name )
{
    static const char *const names[] = { "CONE",   "DRUM",   "BAKE",   "TUBE",      "OIL_DRUM",
                                         "STONES", "BAMBOO", "ANIMAL", "WATER_WALL" };
    static_assert( std::size( names ) == static_cast<size_t>( WorksLines ) );
    for ( int k = 0; k < WorksLines; ++k )
        if ( name == names[k] ) return k;
    return -1;
}

int worksSignByName( const std::string &name )
{
    static const char *const names[] = { "LAMP", "BARRIER", "DIAMOND", "DIAMOND_ORANGE", "DUMMY", "FLAGMAN" };
    static_assert( std::size( names ) == static_cast<size_t>( WorksSigns ) );
    for ( int k = 0; k < WorksSigns; ++k )
        if ( name == names[k] ) return k;
    return -1;
}

int worksVariants( WorksLineE l )
{
    switch ( l )
    {
    case WorksLineE::ANIMAL: return 4;
    case WorksLineE::BAKE:
    case WorksLineE::OIL_DRUM:
    case WorksLineE::STONES:
    case WorksLineE::WATER_WALL: return 2;
    default: return 1;
    }
}

void buildWorksLine( MeshBuilder &mb, WorksLineE style, int variant )
{
    switch ( style )
    {
    case WorksLineE::CONE:
    case WorksLineE::COUNT:
        mb.box( Vector3{ 0, 0.02f, 0 }, Vector3{ 0.24f, 0.02f, 0.24f }, Color{ 20, 20, 20, 255 } );
        mb.cylinder( Vector3{ 0, 0.04f, 0 }, 0.2f, 0.03f, 0.72f, 8, Orange, Mat{ 0.15f, 0.0f } );
        mb.cylinder( Vector3{ 0, 0.34f, 0 }, 0.135f, 0.115f, 0.12f, 8, White, Mat{ 0.5f, 0.0f } );
        break;
    case WorksLineE::DRUM:
        mb.cylinder( Vector3{ 0, 0.0f, 0 }, 0.38f, 0.38f, 0.07f, 10, Black );
        mb.cylinder( Vector3{ 0, 0.07f, 0 }, 0.32f, 0.25f, 0.95f, 10, Orange, Plastic );
        mb.cylinder( Vector3{ 0, 0.33f, 0 }, 0.308f, 0.294f, 0.16f, 10, White, Sheen );
        mb.cylinder( Vector3{ 0, 0.68f, 0 }, 0.283f, 0.269f, 0.16f, 10, White, Sheen );
        break;
    case WorksLineE::BAKE:
    {
        const float o = variant ? -1.0f : 1.0f;   // the stripes fall towards the open side
        mb.box( Vector3{ 0, 0.07f, 0 }, Vector3{ 0.3f, 0.07f, 0.2f }, Color{ 56, 58, 62, 255 } );
        mb.box( Vector3{ 0, 0.68f, 0 }, Vector3{ 0.17f, 0.55f, 0.03f }, White, Sheen );
        for ( int k = 0; k < 3; ++k )
        {
            const float y = 0.2f + 0.36f * static_cast<float>( k );
            face( mb, { { o * 0.17f, y }, { -o * 0.17f, y + 0.2f }, { -o * 0.17f, y + 0.38f }, { o * 0.17f, y + 0.18f } },
                  -0.035f, Red );
        }
        mb.cylinder( Vector3{ 0, 1.23f, 0 }, 0.1f, 0.08f, 0.14f, 8, Color{ 255, 170, 20, 255 }, Glow );
        break;
    }
    case WorksLineE::TUBE:
        mb.cylinder( Vector3{ 0, 0.0f, 0 }, 0.26f, 0.2f, 0.08f, 8, Black );
        mb.cylinder( Vector3{ 0, 0.07f, 0 }, 0.12f, 0.1f, 0.98f, 8, Orange, Mat{ 0.2f, 0.3f } );
        for ( float y : { 0.62f, 0.83f } ) mb.cylinder( Vector3{ 0, y, 0 }, 0.116f, 0.114f, 0.13f, 8, White, Sheen );
        break;
    case WorksLineE::OIL_DRUM:
    {
        const Color paint = variant ? Yellow : Red;
        const Color band = variant ? Black : White;
        mb.cylinder( Vector3{ 0, 0.0f, 0 }, 0.3f, 0.3f, 0.9f, 10, paint );
        for ( float y : { 0.27f, 0.6f } ) mb.cylinder( Vector3{ 0, y, 0 }, 0.308f, 0.308f, 0.17f, 10, band, Sheen );
        for ( float y : { 0.0f, 0.87f } ) mb.cylinder( Vector3{ 0, y, 0 }, 0.315f, 0.315f, 0.035f, 10, Grey );
        break;
    }
    case WorksLineE::STONES:
    {
        const Color lime{ 240, 238, 228, 255 };
        mb.blob( Vector3{ -0.12f, 0.16f, 0.0f }, Vector3{ 0.24f, 0.19f, 0.24f }, lime, 17 + variant, 0.3f );
        mb.blob( Vector3{ 0.19f, 0.13f, 0.08f }, Vector3{ 0.2f, 0.16f, 0.2f }, lime, 23 + variant, 0.3f );
        mb.blob( Vector3{ 0.02f, 0.4f, 0.0f }, Vector3{ 0.18f, 0.14f, 0.18f }, lime, 29 + variant, 0.3f );
        // A branch stuck between them, so it is seen from afar.
        const Color wood{ 110, 78, 46, 255 };
        const Vector3 tip{ variant ? -0.2f : 0.2f, 1.1f, 0.0f };
        mb.tube( Vector3{ 0, 0.3f, 0 }, tip, 0.03f, 4, wood );
        for ( int k = 0; k < 4; ++k )
            mb.blob( Vector3{ tip.x + 0.13f * std::cos( k * 1.7f ), tip.y - 0.11f * static_cast<float>( k ),
                              0.1f * std::sin( k * 2.3f ) },
                     Vector3{ 0.15f, 0.1f, 0.12f }, Color{ 74, 128, 44, 255 }, 31 + k, 0.45f );
        break;
    }
    case WorksLineE::BAMBOO:
    {
        for ( float z : { -0.8f, 0.8f } )
        {
            mb.tube( Vector3{ -0.22f, 0, z }, Vector3{ 0.05f, 1.02f, z }, 0.045f, 5, Bamboo );
            mb.tube( Vector3{ 0.22f, 0, z }, Vector3{ -0.05f, 1.02f, z }, 0.045f, 5, Bamboo );
        }
        for ( float y : { 0.5f, 0.92f } ) mb.tube( Vector3{ 0, y, -0.95f }, Vector3{ 0, y, 0.95f }, 0.045f, 5, Bamboo );
        // The red cloth, tied to the near end so that it faces the driver.
        face( mb, { { -0.3f, 0.93f }, { 0.3f, 0.93f }, { 0.24f, 0.46f }, { -0.18f, 0.55f } }, -0.87f, Red );
        break;
    }
    case WorksLineE::ANIMAL:
        animal( mb, variant & 3 );
        // The pipe it holds, reaching to the next one, in yellow and black.
        for ( int k = 0; k < 8; ++k )
            mb.tube( Vector3{ 0, 0.66f, 0.2f + 0.3f * static_cast<float>( k ) },
                     Vector3{ 0, 0.66f, 0.5f + 0.3f * static_cast<float>( k ) }, 0.04f, 5, k % 2 ? Black : Yellow );
        break;
    case WorksLineE::WATER_WALL:
    {
        const Color col = variant ? White : Red;
        mb.taperedBox( Vector3{ 0, 0.0f, 0 }, Vector2{ 0.27f, 0.85f }, Vector3{ 0, 0.34f, 0 }, Vector2{ 0.14f, 0.83f },
                       col, Plastic );
        mb.taperedBox( Vector3{ 0, 0.34f, 0 }, Vector2{ 0.14f, 0.83f }, Vector3{ 0, 0.9f, 0 }, Vector2{ 0.11f, 0.8f },
                       col, Plastic );
        for ( float z : { -0.5f, 0.0f, 0.5f } )
            mb.box( Vector3{ 0, 0.94f, z }, Vector3{ 0.07f, 0.05f, 0.11f }, col, Plastic );
        break;
    }
    }
}

void buildWorksSign( MeshBuilder &mb, WorksSignE sign, int dir )
{
    const float o = dir ? -1.0f : 1.0f;   // towards the open side (+x: left)
    switch ( sign )
    {
    case WorksSignE::LAMP:
    case WorksSignE::COUNT:
        for ( float x : { -0.9f, 0.9f } )
            mb.tube( Vector3{ x, 0, 0 }, Vector3{ x, 0.6f, 0 }, 0.05f, 4, Color{ 200, 200, 200, 255 } );
        mb.box( Vector3{ 0, 1.15f, 0 }, Vector3{ 1.05f, 0.58f, 0.06f }, Color{ 24, 24, 28, 255 } );
        for ( float off : { -0.45f, 0.1f } )
        {
            line( mb, { o * off, 1.5f }, { o * ( off + 0.35f ), 1.15f }, -0.08f, 0.16f, Color{ 255, 196, 40, 255 }, Glow );
            line( mb, { o * ( off + 0.35f ), 1.15f }, { o * off, 0.8f }, -0.08f, 0.16f, Color{ 255, 196, 40, 255 }, Glow );
        }
        break;
    case WorksSignE::BARRIER:
        for ( float x : { -0.8f, 0.8f } )
        {
            mb.box( Vector3{ x, 0.04f, 0 }, Vector3{ 0.12f, 0.04f, 0.3f }, Black );
            mb.tube( Vector3{ x, 0, 0 }, Vector3{ x, 0.9f, 0 }, 0.04f, 4, Grey );
        }
        plank( mb, 1.05f, 0.45f, 0.36f, -0.06f );
        mb.tube( Vector3{ 0, 0.8f, 0 }, Vector3{ 0, 1.2f, 0 }, 0.05f, 4, Grey );
        disc( mb, { 0.0f, 1.45f }, 0.55f, -0.07f, White );
        disc( mb, { 0.0f, 1.45f }, 0.5f, -0.075f, Blue );
        arrow( mb, { -o * 0.24f, 1.69f }, { o * 0.3f, 1.15f }, -0.08f, 0.13f, White );
        break;
    case WorksSignE::DIAMOND:
    case WorksSignE::DIAMOND_ORANGE:
    {
        const Color col = sign == WorksSignE::DIAMOND ? Yellow : Orange;
        for ( float x : { -0.5f, 0.5f } )
            mb.tube( Vector3{ x, 0, 0 }, Vector3{ 0, 0.9f, 0.02f }, 0.045f, 4, Grey );
        const Vector2 c{ 0.0f, 1.35f };
        const auto    diamond = [&]( float r )
        { return std::vector<Vector2>{ { c.x, c.y + r }, { c.x + r, c.y }, { c.x, c.y - r }, { c.x - r, c.y } }; };
        face( mb, diamond( 0.86f ), -0.04f, Black, Mat{} );
        face( mb, diamond( 0.79f ), -0.045f, col, Mat{ 0.4f, 0.0f } );
        arrow( mb, { -o * 0.3f, 1.05f }, { o * 0.4f, 1.6f }, -0.055f, 0.15f, Black );
        break;
    }
    case WorksSignE::DUMMY:
    {
        const Color coat{ 36, 52, 108, 255 };
        mb.box( Vector3{ 0, 0.04f, 0 }, Vector3{ 0.3f, 0.04f, 0.25f }, Black );
        for ( float x : { -0.11f, 0.11f } ) mb.box( Vector3{ x, 0.48f, 0 }, Vector3{ 0.08f, 0.42f, 0.08f }, coat );
        mb.box( Vector3{ 0, 1.2f, 0 }, Vector3{ 0.25f, 0.32f, 0.13f }, coat );
        mb.box( Vector3{ 0, 1.18f, -0.02f }, Vector3{ 0.265f, 0.25f, 0.13f }, Color{ 255, 130, 0, 255 }, Sheen );
        for ( float y : { 1.04f, 1.26f } ) line( mb, { -0.26f, y }, { 0.26f, y }, -0.16f, 0.06f, White );
        mb.blob( Vector3{ 0, 1.68f, 0 }, Vector3{ 0.14f, 0.16f, 0.13f }, Color{ 232, 190, 154, 255 }, 3, 0.0f );
        mb.blob( Vector3{ 0, 1.8f, 0 }, Vector3{ 0.18f, 0.11f, 0.17f }, White, 5, 0.0f, Plastic );
        line( mb, { -0.17f, 1.78f }, { 0.17f, 1.78f }, -0.175f, 0.045f, Yellow );
        // A small arrow board at its side.
        mb.box( Vector3{ o * 0.55f, 0.5f, 0 }, Vector3{ 0.3f, 0.27f, 0.03f }, Blue );
        mb.tube( Vector3{ o * 0.55f, 0, 0 }, Vector3{ o * 0.55f, 0.3f, 0 }, 0.03f, 4, Grey );
        arrow( mb, { o * 0.34f, 0.5f }, { o * 0.8f, 0.5f }, -0.04f, 0.13f, White );
        break;
    }
    case WorksSignE::FLAGMAN:
        for ( float x : { -0.85f, 0.85f } ) mb.tube( Vector3{ x, 0, 0 }, Vector3{ x, 1.0f, 0 }, 0.05f, 5, Red );
        plank( mb, 1.0f, 0.3f, 0.22f, -0.06f );
        mb.box( Vector3{ 0, 0.83f, 0 }, Vector3{ 0.85f, 0.23f, 0.03f }, Red, Sheen );
        for ( float x : { -0.5f, 0.05f, 0.6f } )
        {
            line( mb, { o * ( x - 0.3f ), 1.01f }, { o * ( x - 0.08f ), 0.83f }, -0.04f, 0.11f, White );
            line( mb, { o * ( x - 0.08f ), 0.83f }, { o * ( x - 0.3f ), 0.65f }, -0.04f, 0.11f, White );
        }
        break;
    }
}

void buildWorksArm( MeshBuilder &mb )
{
    mb.tube( Vector3{ 0, 0, 0 }, Vector3{ 0, -0.55f, 0 }, 0.065f, 5, Color{ 36, 52, 108, 255 }, Mat{}, true );
    mb.tube( Vector3{ 0, -0.55f, 0 }, Vector3{ 0, -1.1f, 0 }, 0.045f, 6, Color{ 255, 40, 30, 255 }, Glow, true );
}

void buildWorksFlag( MeshBuilder &mb )
{
    mb.tube( Vector3{ 0, -0.2f, 0 }, Vector3{ 0, 1.15f, 0 }, 0.025f, 5, Bamboo );
    const Vector2 c[] = { { 0.0f, 1.15f }, { 0.75f, 1.02f }, { 0.68f, 0.62f }, { 0.0f, 0.65f } };
    face( mb, { c[0], c[1], c[2], c[3] }, -0.01f, Red );
    // The back of the cloth.
    mb.quad( Vector3{ c[3].x, c[3].y, 0 }, Vector3{ c[2].x, c[2].y, 0 }, Vector3{ c[1].x, c[1].y, 0 },
             Vector3{ c[0].x, c[0].y, 0 }, Red, Sheen );
}

void buildWorksMachine( MeshBuilder &mb, WorksMachineE kind )
{
    const Color dark{ 52, 54, 58, 255 };
    switch ( kind )
    {
    case WorksMachineE::ROLLER:
    case WorksMachineE::COUNT:
        // Two steel drums, the body between them, a canopy over the driver's seat and a beacon.
        for ( float z : { -1.25f, 1.25f } )
        {
            mb.tube( Vector3{ -0.8f, 0.55f, z }, Vector3{ 0.8f, 0.55f, z }, 0.55f, 24, Grey, Mat{ 0.0f, 0.5f }, true );
            mb.tube( Vector3{ -0.85f, 0.55f, z }, Vector3{ 0.85f, 0.55f, z }, 0.16f, 14, Yellow, Mat{}, true );
            for ( float x : { -0.88f, 0.88f } )
                mb.roundBox( Vector3{ x, 0.75f, z }, Vector3{ 0.05f, 0.3f, 0.13f }, 0.035f, Yellow );
            mb.roundBox( Vector3{ 0, 1.16f, z * 0.85f }, Vector3{ 0.92f, 0.12f, 0.6f }, 0.1f, Yellow, Mat{}, 2 );
        }
        mb.roundBox( Vector3{ 0, 1.0f, 0 }, Vector3{ 0.75f, 0.32f, 0.75f }, 0.18f, Yellow, Mat{}, 2 );
        mb.roundBox( Vector3{ 0, 1.55f, 0.2f }, Vector3{ 0.28f, 0.25f, 0.2f }, 0.09f, dark );
        for ( float x : { -0.65f, 0.65f } )
            for ( float z : { -0.55f, 0.55f } )
                mb.tube( Vector3{ x, 1.3f, z }, Vector3{ x, 2.55f, z }, 0.04f, 8, dark );
        mb.roundBox( Vector3{ 0, 2.6f, 0 }, Vector3{ 0.8f, 0.07f, 0.72f }, 0.06f, Yellow, Mat{}, 2 );
        mb.cylinder( Vector3{ 0, 2.67f, 0 }, 0.1f, 0.08f, 0.16f, 8, Color{ 255, 150, 0, 255 }, Glow );
        break;
    case WorksMachineE::EXCAVATOR:
        // Two tracks, the turning house with its cab, the arm bent down to its bucket ahead.
        for ( float x : { -0.66f, 0.66f } )
        {
            mb.roundBox( Vector3{ x, 0.3f, -0.2f }, Vector3{ 0.22f, 0.28f, 1.43f }, 0.27f, Black, Mat{}, 2 );
            for ( float z : { -1.35f, 0.95f } )
                mb.tube( Vector3{ x - 0.22f, 0.3f, z }, Vector3{ x + 0.22f, 0.3f, z }, 0.2f, 16, dark, Mat{}, true );
        }
        mb.roundBox( Vector3{ 0, 0.85f, -0.45f }, Vector3{ 0.9f, 0.3f, 0.9f }, 0.22f, Orange, Mat{}, 2 );
        mb.roundBox( Vector3{ 0.42f, 1.75f, -0.3f }, Vector3{ 0.42f, 0.6f, 0.55f }, 0.14f, dark, Mat{ 0.0f, 0.9f }, 2 );
        mb.roundBox( Vector3{ 0.42f, 2.4f, -0.3f }, Vector3{ 0.46f, 0.06f, 0.6f }, 0.05f, Orange );
        mb.roundBox( Vector3{ -0.45f, 1.35f, -0.85f }, Vector3{ 0.42f, 0.22f, 0.48f }, 0.16f, Orange, Mat{}, 2 );
        mb.tube( Vector3{ -0.3f, 1.1f, -0.1f }, Vector3{ -0.3f, 2.75f, 0.85f }, 0.14f, 12, Orange, Mat{}, true );
        mb.tube( Vector3{ -0.3f, 2.75f, 0.85f }, Vector3{ -0.3f, 0.85f, 1.55f }, 0.11f, 12, Orange, Mat{}, true );
        mb.taperedBox( Vector3{ -0.3f, 0.25f, 1.45f }, Vector2{ 0.3f, 0.18f }, Vector3{ -0.3f, 0.85f, 1.55f },
                       Vector2{ 0.36f, 0.32f }, dark );
        mb.cylinder( Vector3{ 0.42f, 2.46f, -0.3f }, 0.09f, 0.07f, 0.14f, 8, Color{ 255, 150, 0, 255 }, Glow );
        break;
    case WorksMachineE::TAR_KETTLE:
        // A black kettle on two wheels with its chimney, the drawbar to the back, a gas bottle and a red rag.
        for ( float x : { -0.82f, 0.82f } )
            mb.tube( Vector3{ x - 0.1f, 0.42f, 0.1f }, Vector3{ x + 0.1f, 0.42f, 0.1f }, 0.42f, 20, Black, Mat{}, true );
        mb.box( Vector3{ 0, 0.62f, 0.1f }, Vector3{ 0.68f, 0.1f, 0.95f }, Yellow );
        mb.cylinder( Vector3{ 0, 0.72f, 0.2f }, 0.66f, 0.66f, 0.85f, 20, dark, Mat{ 0.0f, 0.4f } );
        mb.cylinder( Vector3{ 0, 1.57f, 0.2f }, 0.68f, 0.4f, 0.2f, 20, Black );
        mb.cylinder( Vector3{ 0, 0.92f, 0.2f }, 0.675f, 0.675f, 0.16f, 20, Red, Sheen );
        mb.tube( Vector3{ 0.3f, 1.6f, 0.55f }, Vector3{ 0.3f, 2.5f, 0.55f }, 0.09f, 7, Black, Mat{}, true );
        mb.tube( Vector3{ 0, 0.6f, -0.85f }, Vector3{ 0, 0.45f, -1.85f }, 0.06f, 5, dark );
        mb.tube( Vector3{ 0, 0, -1.6f }, Vector3{ 0, 0.5f, -1.6f }, 0.05f, 4, dark );
        mb.cylinder( Vector3{ -0.4f, 0.72f, -0.65f }, 0.17f, 0.17f, 0.6f, 8, Red );
        break;
    }
}

}   // namespace sunstreak
