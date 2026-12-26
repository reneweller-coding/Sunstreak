/**
 * @file Piste.cpp
 * @brief The groomed track of Antarctica: its colours and all that is built along it.
 * @author Rene Weller
 */
#include "Piste.h"

#include "MathUtil.h"
#include "Noise.h"
#include "PisteThings.h"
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
 * @brief Now and then something large beside the way (PisteThings.h), laid onto the ground, up close and for far off.
 * @param[in] s  the segment
 */
void thing( const PisteSite &s )
{
    const long     slot = s.m_j / PisteItemEvery;
    const uint64_t key = s.m_seed * 389 + static_cast<uint64_t>( s.m_place ) * 7919;
    const uint64_t h = hash64( key + static_cast<uint64_t>( slot ) * 131 + 5 );
    if ( s.m_j != slot * PisteItemEvery + 7 + static_cast<long>( h % 3 ) ) return;
    const PisteThingE kind = pisteThingAt( key, slot, s.m_kind == PisteE::GRAVEL );
    if ( kind == PisteThingE::COUNT ) return;
    // Left and right by turns, now and then the same side twice.
    float side = ( ( slot & 1 ) ^ static_cast<long>( ( h >> 9 ) % 5 == 0 ) ) ? 1.0f : -1.0f;
    if ( !s.m_land[side < 0.0f ? 0 : 1] ) side = -side;
    if ( !s.m_land[side < 0.0f ? 0 : 1] ) return;
    const float    l = side * ( s.m_hwA + RumbleWidth + 5.0f + 5.5f * hashFloat( h, 1 ) );
    const Vector3  foot = s.m_ground( 0.0f, l, -0.03f );
    const Vector3  ahead = headingForward( s.m_heading ), right = headingRight( s.m_heading );
    const uint64_t varies = hash64( h + 3 );
    PisteThingSize size;
    for ( MeshBuilder *to : { s.m_near, s.m_far } )
    {
        MeshBuilder built;
        size = buildPisteThing( built, kind, varies, to == s.m_far );
        const size_t first = to->vertexCount();
        // Its +x away from the track; turned, not mirrored.
        to->appendBasis( built, Vector3Scale( right, side ), Vector3{ 0.0f, 1.0f, 0.0f }, Vector3Scale( ahead, -side ), foot );
        to->drapeSince( first,
                        [&]( float x, float z )
                        {
                            const float dx = x - foot.x, dz = z - foot.z;
                            return s.m_ground( dx * ahead.x + dz * ahead.z, l + dx * right.x + dz * right.z, -0.03f ).y - foot.y;
                        } );
    }
    s.m_solid( 0.0f, l, size.m_solid );
    if ( s.m_seen ) s.m_seen( 0.0f, l, size.m_high );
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
    if ( kind == PisteE::GRAVEL ) return scaleColor( c, 0.9f + 0.2f * n );
    if ( c.r + c.g + c.b < 450 ) return c;
    return lerpColor( c, Color{ 158, 180, 220, 255 }, 0.55f * smoothstepf( 0.45f, 0.8f, n ) );
}

Color pisteMixedTone( Color stone, uint64_t seed, double x, double z, float snowy )
{
    const float n = 0.68f * valueNoise( x / 9.0, z / 9.0, seed + 977 ) + 0.32f * valueNoise( x / 4.3, z / 4.3, seed + 978 );
    const float shade = 1.0f + 0.09f * valueNoise( x / 6.0, z / 6.0, seed + 979 );
    return lerpColor( scaleColor( stone, shade ), Color{ 200, 212, 232, 255 }, smoothstepf( -0.09f, 0.09f, n + snowy ) );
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
