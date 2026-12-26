/**
 * @file Piste.cpp
 * @brief The groomed track of Antarctica: its colours and all that is built along it.
 * @author Rene Weller
 */
#include "Piste.h"

#include "MathUtil.h"
#include "Noise.h"
#include "Rng.h"
#include "Track.h"

#include <algorithm>
#include <cmath>

namespace sunstreak
{

namespace
{

constexpr float WindHeading = 2.3f;   ///< where the wind of the continent comes from, the same everywhere (rad)

/**
 * @brief A triangle lying on the ground, wound so that it looks up.
 * @param[out] m    where it goes
 * @param[in]  a    a corner
 * @param[in]  b    another
 * @param[in]  c    the third
 * @param[in]  col  its colour
 */
void flat( MeshBuilder &m, Vector3 a, Vector3 b, Vector3 c, Color col )
{
    const float up = ( b.z - a.z ) * ( c.x - a.x ) - ( b.x - a.x ) * ( c.z - a.z );
    if ( up >= 0.0f )
        m.tri( a, b, c, col, Mat{ 0.0f, 0.08f } );
    else
        m.tri( a, c, b, col, Mat{ 0.0f, 0.08f } );
}

/**
 * @brief Four corners in a ring, lying on the ground.
 * @param[out] m    where they go
 * @param[in]  a    a corner
 * @param[in]  b    the next
 * @param[in]  c    the next
 * @param[in]  d    the last
 * @param[in]  col  its colour
 */
void flatQuad( MeshBuilder &m, Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color col )
{
    flat( m, a, b, c, col );
    flat( m, a, c, d, col );
}

/**
 * @brief A flag on a bamboo cane: the cloth moves in the wind, the cane leans now and then, rime on a few.
 * @param[out] m      where it goes
 * @param[in]  foot   where it stands
 * @param[in]  cloth  the flag's colour
 * @param[in]  h      what varies
 */
void flag( MeshBuilder &m, Vector3 foot, Color cloth, uint64_t h )
{
    const float lean = ( h % 7 == 0 ) ? 0.45f : 0.08f;
    const float a = hashFloat( h, 1 ) * Tau;
    const float tall = 1.55f + 0.25f * hashFloat( h, 2 );
    const Vector3 top = { foot.x + std::cos( a ) * lean * tall * 0.5f, foot.y + tall, foot.z + std::sin( a ) * lean * tall * 0.5f };
    m.tube( foot, top, 0.035f, 4, Color{ 168, 138, 80, 255 } );
    // The cloth blows with the wind.
    const Vector3 wind = headingForward( WindHeading + 0.25f * ( hashFloat( h, 3 ) - 0.5f ) );
    const Vector3 down = Vector3Lerp( foot, top, 0.68f );
    const Vector3 out = { top.x + wind.x * 0.62f, ( top.y + down.y ) * 0.5f - 0.06f, top.z + wind.z * 0.62f };
    const size_t  first = m.vertexCount();
    m.tri( top, out, down, cloth, Mat{ 0.12f, 0.0f } );
    m.tri( down, out, top, scaleColor( cloth, 0.85f ), Mat{ 0.12f, 0.0f } );
    m.swayFrom( first, foot.y, top.y, 0.28f );
    if ( h % 9 == 3 ) m.blob( top, Vector3{ 0.09f, 0.07f, 0.09f }, Color{ 226, 236, 248, 255 }, static_cast<unsigned>( h ), 0.3f );
}

/**
 * @brief The bank at one side of the track, from the packed snow up to a soft crest and down to the land.
 * @param[in] s     the segment
 * @param[in] side  -1 left, 1 right
 */
void bank( const PisteSite &s, float side )
{
    const int   k = side < 0.0f ? 0 : 1;
    const float ea = s.m_hwA + RumbleWidth, eb = s.m_hwB + RumbleWidth;
    // The crest's height runs on from segment to segment.
    auto high = [&]( long j )
    {
        const float n = hashFloat( s.m_seed + 911 + static_cast<uint64_t>( k ), static_cast<uint64_t>( j / 2 ) );
        const float m = hashFloat( s.m_seed + 911 + static_cast<uint64_t>( k ), static_cast<uint64_t>( j / 2 + 1 ) );
        return ( s.m_tall[k] ? 0.75f : 0.14f ) + 0.16f * lerpf( n, m, ( j % 2 ) * 0.5f );
    };
    const float  ha = high( s.m_j ), hb = high( s.m_j + 1 );
    const bool   dirty = s.m_kind == PisteE::MIXED;
    const Color  inner = dirty ? Color{ 176, 180, 188, 255 } : Color{ 222, 232, 246, 255 };
    const Color  outer = dirty ? Color{ 132, 136, 148, 255 } : Color{ 182, 198, 226, 255 };
    const Vector3 a0 = s.m_road( 0.0f, side * ea, 0.012f ), b0 = s.m_road( 1.0f, side * eb, 0.012f );
    Vector3       a1 = s.m_road( 0.0f, side * ( ea + 0.55f ), ha ), b1 = s.m_road( 1.0f, side * ( eb + 0.55f ), hb );
    const Vector3 a2 = s.m_ground( 0.0f, side * ( ea + 1.5f ), -0.02f ),
                  b2 = s.m_ground( SegmentLength, side * ( eb + 1.5f ), -0.02f );
    flatQuad( *s.m_floor, a0, b0, b1, a1, inner );
    flatQuad( *s.m_floor, a1, b1, b2, a2, outer );
}

/**
 * @brief The groomer's fine ribs along the track and the ruts of those who drove here.
 * @param[in] s  the segment
 */
void tracks( const PisteSite &s )
{
    const bool  gravel = s.m_kind == PisteE::GRAVEL, mixed = s.m_kind == PisteE::MIXED;
    const Color rib = gravel ? Color{ 122, 104, 88, 255 } : mixed ? Color{ 152, 156, 166, 255 } : Color{ 204, 216, 236, 255 };
    const Color rut = gravel ? Color{ 96, 82, 70, 255 } : mixed ? Color{ 130, 132, 142, 255 } : Color{ 180, 196, 224, 255 };
    const float ha = s.m_hwA + RumbleWidth - 0.15f, hb = s.m_hwB + RumbleWidth - 0.15f;
    auto        strip = [&]( float la, float lb, float wide, float lift, Color col )
    {
        flatQuad( *s.m_floor, s.m_road( 0.0f, la, lift ), s.m_road( 0.0f, la + wide, lift ), s.m_road( 1.0f, lb + wide, lift ),
                  s.m_road( 1.0f, lb, lift ), col );
    };
    const int ribs = gravel ? 5 : 14;
    for ( int i = 0; i <= ribs; ++i )
    {
        const float f = -1.0f + 2.0f * static_cast<float>( i ) / static_cast<float>( ribs );
        strip( f * ha, f * hb, gravel ? 0.07f : 0.11f, 0.008f, rib );
    }
    // Two ruts to a lane, wandering a little.
    auto wander = [&]( long j, int lane )
    {
        const float x = static_cast<float>( j ) * SegmentLength;
        return 0.28f * std::sin( x * 0.043f + static_cast<float>( lane ) * 2.1f ) + 0.16f * std::sin( x * 0.117f + static_cast<float>( lane ) );
    };
    for ( int lane = 0; lane < 2; ++lane )
    {
        const float side = lane ? 0.5f : -0.5f;
        for ( float off : { -0.5f, 0.38f } )
            strip( side * s.m_hwA + off + wander( s.m_j, lane ), side * s.m_hwB + off + wander( s.m_j + 1, lane ), 0.2f, 0.016f, rut );
    }
}

/**
 * @brief Ridges the wind has cut into the snow (sastrugi): a low lit nose and a steep blue lee side each.
 * @param[in] s     the segment
 * @param[in] side  -1 left, 1 right
 */
void ridges( const PisteSite &s, float side )
{
    const Vector3 wind = headingForward( WindHeading ), across = headingRight( WindHeading );
    const Vector3 fwd = headingForward( s.m_heading ), right = headingRight( s.m_heading );
    const int     n = s.m_kind == PisteE::MIXED ? 1 : 3;
    for ( int k = 0; k < n; ++k )
    {
        const uint64_t h = hash64( s.m_seed * 131 + static_cast<uint64_t>( s.m_j ) * 7 + static_cast<uint64_t>( k ) * 3 +
                                   ( side > 0.0f ? 1u : 0u ) );
        if ( h % 3 == 0 ) continue;
        const float away = 1.8f + 44.0f * hashFloat( h, 1 ) * hashFloat( h, 1 );
        const float l = side * ( s.m_hwA + RumbleWidth + 2.6f + away ), at = SegmentLength * hashFloat( h, 2 );
        const float len = 2.8f + 4.8f * hashFloat( h, 3 ), wide = 0.45f + 0.8f * hashFloat( h, 4 ),
                    high = ( 0.07f + 0.19f * hashFloat( h, 5 ) ) * std::min( 1.0f, 0.4f + away * 0.08f );
        // A point of the ridge: so far along the wind and across it.
        auto point = [&]( float along, float aside, float lift )
        {
            const float x = wind.x * along + across.x * aside, z = wind.z * along + across.z * aside;
            return s.m_ground( at + x * fwd.x + z * fwd.z, l + x * right.x + z * right.z, lift );
        };
        const Vector3 nose = point( -len * 0.5f, 0.0f, 0.0f ), tail = point( len * 0.5f, 0.0f, 0.0f ),
                      crest = point( len * 0.12f, 0.0f, high ), one = point( 0.0f, wide * 0.5f, 0.0f ),
                      two = point( 0.0f, -wide * 0.5f, 0.0f );
        const Color lit = { 236, 243, 251, 255 }, shade = { 190, 208, 238, 255 };
        flat( *s.m_floor, nose, one, crest, lit );
        flat( *s.m_floor, nose, crest, two, Color{ 216, 228, 246, 255 } );
        flat( *s.m_floor, one, tail, crest, shade );
        flat( *s.m_floor, crest, tail, two, scaleColor( shade, 0.93f ) );
    }
}

/**
 * @brief Small stones in a row along a gravel track.
 * @param[in] s     the segment
 * @param[in] side  -1 left, 1 right
 */
void stones( const PisteSite &s, float side )
{
    for ( int k = 0; k < 4; ++k )
    {
        const uint64_t h = hash64( s.m_seed + static_cast<uint64_t>( s.m_j ) * 16 + static_cast<uint64_t>( k ) * 2 + ( side > 0.0f ) );
        const float    along = SegmentLength * ( static_cast<float>( k ) + 0.3f * hashFloat( h, 1 ) ) * 0.25f;
        const float    r = 0.1f + 0.14f * hashFloat( h, 2 );
        const Vector3  p = s.m_ground( along, side * ( s.m_hwA + RumbleWidth + 0.3f + 0.3f * hashFloat( h, 3 ) ), r * 0.4f );
        s.m_props->blob( p, Vector3{ r, r * 0.8f, r }, scaleColor( Color{ 120, 100, 84, 255 }, 0.8f + 0.5f * hashFloat( h, 4 ) ),
                         static_cast<unsigned>( h ), 0.4f );
    }
}

/**
 * @brief Something small beside the way, so that the white never goes on for long: a depot of drums, a weather mast,
 *        a marker leaning in the wind, a hump of ice, a tent, a sledge with boxes, or a ski track leaving the way.
 * @param[in] s  the segment
 */
void thing( const PisteSite &s )
{
    const long     slot = s.m_j / PisteItemEvery;
    const uint64_t h = hash64( s.m_seed * 389 + static_cast<uint64_t>( slot ) );
    if ( s.m_j != slot * PisteItemEvery + 8 + static_cast<long>( h % ( PisteItemEvery - 16 ) ) ) return;
    const float side = ( h >> 9 ) & 1u ? 1.0f : -1.0f;
    if ( !s.m_land[side < 0.0f ? 0 : 1] ) return;
    MeshBuilder &m = *s.m_props;
    const float  l = side * ( s.m_hwA + RumbleWidth + 6.0f + 5.0f * hashFloat( h, 1 ) );
    auto         at = [&]( float along, float out, float lift ) { return s.m_ground( along, l + side * out, lift ); };
    const Color  orange = { 224, 108, 32, 255 }, red = { 190, 42, 36, 255 }, blue = { 40, 88, 150, 255 },
                steel = { 130, 136, 146, 255 }, wood = { 150, 112, 70, 255 };
    int kind = static_cast<int>( ( h >> 16 ) % 7 );
    if ( s.m_kind == PisteE::GRAVEL && ( kind == 3 || kind == 6 ) ) kind -= 2;   // no ice and no skis on bare ground
    switch ( kind )
    {
    case 0:   // A depot of fuel drums with a marker.
        for ( int i = 0; i < 7; ++i )
        {
            const float a = 0.75f * static_cast<float>( i % 4 ), o = i < 4 ? 0.0f : 0.75f;
            m.cylinder( at( a, o, 0.0f ), 0.32f, 0.32f, 0.92f, 10, i % 3 == 0 ? blue : i % 3 == 1 ? red : orange );
        }
        flag( m, at( 3.4f, 0.3f, 0.0f ), Color{ 24, 24, 28, 255 }, h );
        s.m_solid( 1.2f, l + side * 0.4f, 1.3f );
        break;
    case 1:   // A weather mast with its cups and its box of instruments.
    {
        const Vector3 foot = at( 0.0f, 0.0f, 0.0f ), top = { foot.x, foot.y + 5.2f, foot.z };
        m.tube( foot, top, 0.07f, 6, steel );
        for ( int i = 0; i < 3; ++i )
        {
            const float   a = Tau * static_cast<float>( i ) / 3.0f;
            const Vector3 cup = { top.x + std::cos( a ) * 0.5f, top.y, top.z + std::sin( a ) * 0.5f };
            m.tube( top, cup, 0.02f, 4, steel );
            m.blob( cup, Vector3{ 0.11f, 0.11f, 0.11f }, red, static_cast<unsigned>( i ), 0.0f );
            m.tube( Vector3{ foot.x, foot.y + 3.0f, foot.z }, at( std::cos( a ) * 1.8f, std::sin( a ) * 1.8f, 0.0f ), 0.012f, 3, steel );
        }
        m.blob( Vector3{ foot.x, foot.y + 1.9f, foot.z }, Vector3{ 0.28f, 0.34f, 0.28f }, Color{ 226, 230, 236, 255 }, 3, 0.0f );
        s.m_solid( 0.0f, l, 0.4f );
        break;
    }
    case 2:   // Markers where something lies under the snow.
        flag( m, at( 0.0f, 0.0f, 0.0f ), Color{ 24, 24, 28, 255 }, h | 7u );
        flag( m, at( 2.2f, 0.8f, 0.0f ), Color{ 24, 24, 28, 255 }, h + 1 );
        m.blob( at( 1.1f, 0.3f, 0.05f ), Vector3{ 0.5f, 0.22f, 0.7f }, wood, static_cast<unsigned>( h ), 0.3f );
        break;
    case 3:   // A hump of blue ice pushed up.
        for ( int i = 0; i < 3; ++i )
        {
            const float r = 1.5f - 0.35f * static_cast<float>( i );
            m.blob( at( 1.4f * static_cast<float>( i ), 0.5f * static_cast<float>( i % 2 ), r * 0.15f ), Vector3{ r, r * 0.55f, r * 1.2f },
                    i == 1 ? Color{ 150, 190, 228, 255 } : Color{ 196, 216, 240, 255 }, static_cast<unsigned>( h + i ), 0.45f );
        }
        s.m_solid( 1.0f, l, 1.4f );
        break;
    case 4:   // A tent with its guys.
    {
        const Color cloth = ( h >> 24 ) % 2 ? orange : Color{ 232, 190, 36, 255 };
        m.blob( at( 0.0f, 0.0f, 0.0f ), Vector3{ 1.15f, 1.25f, 1.5f }, cloth, 7, 0.0f );
        m.blob( at( -1.45f, 0.0f, 0.2f ), Vector3{ 0.45f, 0.5f, 0.3f }, scaleColor( cloth, 0.7f ), 8, 0.0f );
        for ( float a : { -2.4f, 2.4f } )
            for ( float o : { -1.7f, 1.7f } )
                m.tube( at( a, o, 0.0f ), at( a * 0.4f, o * 0.4f, 0.85f ), 0.012f, 3, Color{ 60, 60, 66, 255 } );
        s.m_solid( 0.0f, l, 1.3f );
        break;
    }
    case 5:   // A sledge with boxes, left for the next one.
        for ( float o : { -0.6f, 0.6f } ) m.tube( at( -1.4f, o, 0.12f ), at( 2.0f, o, 0.12f ), 0.07f, 5, wood );
        for ( float a = -1.0f; a < 1.8f; a += 0.9f ) m.tube( at( a, -0.65f, 0.3f ), at( a, 0.65f, 0.3f ), 0.06f, 5, wood );
        for ( int i = 0; i < 3; ++i )
            m.blob( at( -0.8f + 1.0f * static_cast<float>( i ), 0.0f, 0.68f ), Vector3{ 0.42f, 0.36f, 0.5f },
                    i == 1 ? blue : Color{ 168, 132, 84, 255 }, static_cast<unsigned>( h + i ), 0.0f );
        s.m_solid( 0.4f, l, 1.3f );
        break;
    default:   // A ski track that leaves the way.
    {
        const float edge = s.m_hwA + RumbleWidth + 2.6f;
        for ( float o : { -0.18f, 0.18f } )
            for ( int i = 0; i < 14; ++i )
            {
                auto out = [&]( int k ) { return side * ( edge + 0.13f * static_cast<float>( k * k ) ) + o; };
                const float a0 = 3.0f * static_cast<float>( i ), a1 = a0 + 3.0f;
                flatQuad( *s.m_floor, s.m_ground( a0, out( i ), 0.03f ), s.m_ground( a0, out( i ) + 0.09f, 0.03f ),
                          s.m_ground( a1, out( i + 1 ) + 0.09f, 0.03f ), s.m_ground( a1, out( i + 1 ), 0.03f ),
                          Color{ 170, 188, 220, 255 } );
            }
        break;
    }
    }
}

}   // namespace

float pisteGrip( PisteE kind )
{
    return kind == PisteE::SNOW ? 0.76f : kind == PisteE::MIXED ? 0.78f : 0.8f;
}

void pisteDefaults( BiomeDef &d )
{
    if ( !d.m_piste ) return;
    d.m_grip = pisteGrip( d.m_pisteKind );
    d.m_wear = 0.0f;
    d.m_gravel = 0.0f;
    d.m_unpaved = 0;
    d.m_concrete = false;
    d.m_studs = false;
    d.m_cobbles = false;
    d.m_kerbs = false;
    d.m_postSpacing = 0.0f;
    d.m_lampSpacing = 0.0f;
    d.m_gantrySpacing = 0.0f;
    d.m_poleKind = 0;
    d.m_tunnels = 0.0f;
    d.m_bridges = 0.0f;
    d.m_snowWalls = 0.0f;
    d.m_galleries = 0.0f;
    d.m_pollution = 0.0f;
    d.m_waterPollution = 0.0f;
    d.m_plastic = 0.0f;
}

void pisteSurface( Surface &s, PisteE kind )
{
    if ( kind == PisteE::GRAVEL )
    {
        s.m_road = Color{ 134, 116, 100, 255 };
        s.m_shoulder = Color{ 124, 104, 86, 255 };
    }
    else if ( kind == PisteE::MIXED )
    {
        s.m_road = Color{ 164, 168, 178, 255 };
        s.m_shoulder = Color{ 150, 152, 162, 255 };
    }
    else
    {
        s.m_road = Color{ 216, 227, 244, 255 };
        s.m_shoulder = Color{ 202, 214, 234, 255 };
        // Snow in full sun burns out to nothing: a shade darker than the data's white, and cooler.
        for ( Color *c : { &s.m_groundA, &s.m_groundB, &s.m_groundFar } )
            *c = Color{ static_cast<unsigned char>( c->r * 0.9f ), static_cast<unsigned char>( c->g * 0.93f ),
                        static_cast<unsigned char>( c->b * 0.98f ), 255 };
    }
    s.m_roadAlt = scaleColor( s.m_road, 0.99f );
    s.m_line = s.m_road;   // no markings
    s.m_rumbleA = s.m_road;
    s.m_rumbleB = s.m_roadAlt;
    s.m_lineGlow = 0.0f;
    s.m_fields = 0.0f;
}

Color pisteLandTone( Color c, PisteE kind, uint64_t seed, long j, int band )
{
    // Smooth patches a few dozen metres long.
    const float u = static_cast<float>( j ) / 6.0f, v = static_cast<float>( band ) * 0.8f;
    const long  iu = static_cast<long>( std::floor( u ) ), iv = static_cast<long>( std::floor( v ) );
    const float fu = u - static_cast<float>( iu ), fv = v - static_cast<float>( iv );
    auto        h = [&]( long a, long b )
    { return hashFloat( seed + 977, static_cast<uint64_t>( a ) * 0x9E3779B1ull + static_cast<uint64_t>( b + 64 ) * 0x85EBCA77ull ); };
    const float n = lerpf( lerpf( h( iu, iv ), h( iu + 1, iv ), fu ), lerpf( h( iu, iv + 1 ), h( iu + 1, iv + 1 ), fu ), fv );
    if ( kind == PisteE::MIXED )
    {   // Torn patches, not strips along the way: a finer noise breaks every edge.
        const float fine = h( static_cast<long>( j / 2 ) * 131 + band * 17 + 7000, static_cast<long>( band ) * 3 + j % 2 );
        return lerpColor( c, Color{ 196, 208, 228, 255 }, smoothstepf( 0.5f, 0.68f, 0.55f * n + 0.45f * fine ) );
    }
    if ( kind == PisteE::GRAVEL ) return scaleColor( c, 0.9f + 0.2f * n );
    if ( c.r + c.g + c.b < 450 ) return c;
    return lerpColor( c, Color{ 158, 180, 220, 255 }, 0.55f * smoothstepf( 0.45f, 0.8f, n ) );
}

void bakePiste( const PisteSite &s )
{
    tracks( s );
    for ( float side : { -1.0f, 1.0f } )
    {
        const int k = side < 0.0f ? 0 : 1;
        if ( s.m_kind == PisteE::GRAVEL && !s.m_tall[k] )
            stones( s, side );
        else
            bank( s, side );
        if ( s.m_kind != PisteE::GRAVEL && s.m_land[k] ) ridges( s, side );
        if ( s.m_flags && s.m_j % PisteFlagEvery == 0 )
        {
            // Red on the right, green on the left.
            const uint64_t h = hash64( s.m_seed + static_cast<uint64_t>( s.m_j ) * 4 + k );
            const float    l = side * ( s.m_hwA + RumbleWidth + 1.35f );
            flag( *s.m_props, s.m_ground( 0.0f, l, -0.05f ), side > 0.0f ? Color{ 222, 36, 30, 255 } : Color{ 28, 150, 74, 255 }, h );
        }
    }
    if ( s.m_things ) thing( s );
}

}   // namespace sunstreak
