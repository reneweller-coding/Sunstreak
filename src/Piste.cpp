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
 * @brief Something beside the way every few dozen metres, big enough to be seen from far off at speed: ridges of wind-packed
 *        snow, blocks and slabs of ice, masts, tall markers, sledges, parked carriers, camps.
 * @param[in] s  the segment
 */
void thing( const PisteSite &s )
{
    const long     slot = s.m_j / PisteItemEvery;
    const uint64_t h = hash64( s.m_seed * 389 + static_cast<uint64_t>( slot ) + static_cast<uint64_t>( s.m_place ) * 7919 );
    if ( s.m_j != slot * PisteItemEvery + 2 + static_cast<long>( h % ( PisteItemEvery - 4 ) ) ) return;
    // Left and right by turns, now and then the same side twice.
    float side = ( ( slot & 1 ) ^ static_cast<long>( ( h >> 9 ) % 5 == 0 ) ) ? 1.0f : -1.0f;
    if ( !s.m_land[side < 0.0f ? 0 : 1] ) side = -side;
    if ( !s.m_land[side < 0.0f ? 0 : 1] ) return;
    const bool bare = s.m_kind == PisteE::GRAVEL;
    int        kind = static_cast<int>( ( h >> 16 ) % 10 );
    if ( bare && kind < 3 ) kind += 3;   // no snow and no ice on bare ground
    MeshBuilder &m = *s.m_props;
    float        l = side * ( s.m_hwA + RumbleWidth + 4.6f + 5.5f * hashFloat( h, 1 ) );
    auto         at = [&]( float along, float out, float lift ) { return s.m_ground( along, l + side * out, lift ); };
    const Color  orange = { 236, 104, 24, 255 }, red = { 196, 36, 32, 255 }, blue = { 36, 84, 158, 255 },
                black = { 30, 30, 36, 255 }, steel = { 96, 102, 114, 255 }, wood = { 134, 94, 56, 255 },
                snowLit = { 238, 244, 252, 255 }, snowShade = { 148, 176, 222, 255 }, ice = { 118, 176, 218, 255 };
    // A flag of snow blue on the ground under what stands on white: its shadow.
    auto shadow = [&]( float along, float out, float ra, float ro )
    {
        const Color tone = bare ? Color{ 70, 58, 50, 255 } : Color{ 160, 182, 222, 255 };
        for ( int i = 0; i < 8; ++i )
        {
            const float a = Tau * static_cast<float>( i ) / 8.0f, b = Tau * static_cast<float>( i + 1 ) / 8.0f;
            flat( *s.m_floor, at( along, out, 0.035f ), at( along + std::cos( a ) * ra, out + std::sin( a ) * ro, 0.035f ),
                  at( along + std::cos( b ) * ra, out + std::sin( b ) * ro, 0.035f ), tone );
        }
    };
    float high = 2.0f, solid = 1.4f;
    switch ( kind )
    {
    case 0:   // A tall ridge of packed snow the wind has built: a lit windward side, a steep blue lee under an overhang.
    case 1:
    {
        const float len = 7.0f + 6.0f * hashFloat( h, 2 ), up = 1.7f + 0.9f * hashFloat( h, 3 );
        const float slant = 0.32f * ( hashFloat( h, 4 ) - 0.5f );
        const int   n = 7;
        auto        crest = [&]( int i, float out, float frac )
        {
            const float f = static_cast<float>( i ) / static_cast<float>( n );
            const float rise = std::sin( PI * f ) * ( 0.75f + 0.45f * hashFloat( h, 10 + static_cast<uint64_t>( i ) ) );
            const float along = ( f - 0.5f ) * len;
            return at( along, out + along * slant, rise * up * frac - 0.04f );
        };
        for ( int i = 0; i < n; ++i )
        {
            // The lee faces the track.
            const Vector3 a = crest( i, 0.0f, 1.0f ), b = crest( i + 1, 0.0f, 1.0f );
            flatQuad( m, crest( i, -0.55f, 0.0f ), crest( i + 1, -0.55f, 0.0f ), crest( i + 1, -0.3f, 0.7f ), crest( i, -0.3f, 0.7f ),
                      snowShade );
            flatQuad( m, crest( i, -0.3f, 0.7f ), crest( i + 1, -0.3f, 0.7f ), b, a, Color{ 180, 204, 238, 255 } );
            flatQuad( m, a, b, crest( i + 1, 1.5f, 0.4f ), crest( i, 1.5f, 0.4f ), snowLit );
            flatQuad( m, crest( i, 1.5f, 0.4f ), crest( i + 1, 1.5f, 0.4f ), crest( i + 1, 2.8f, 0.0f ), crest( i, 2.8f, 0.0f ),
                      Color{ 214, 228, 248, 255 } );
            flatQuad( *s.m_floor, crest( i, -1.5f, 0.0f ), crest( i + 1, -1.5f, 0.0f ), crest( i + 1, -0.55f, 0.02f ),
                      crest( i, -0.55f, 0.02f ), Color{ 164, 188, 228, 255 } );
        }
        high = up;
        solid = 1.2f;
        break;
    }
    case 2:   // Blocks of blue ice, tumbled together, snow on the biggest.
    {
        shadow( 0.0f, 0.0f, 3.6f, 2.4f );
        for ( int i = 0; i < 5; ++i )
        {
            const uint64_t k = static_cast<uint64_t>( i );
            const float    r = i == 0 ? 1.9f + 0.6f * hashFloat( h, 20 ) : 0.7f + 0.8f * hashFloat( h, 21 + k );
            const float    a = i == 0 ? 0.0f : ( hashFloat( h, 30 + k ) - 0.5f ) * 6.0f,
                        o = i == 0 ? 0.0f : ( hashFloat( h, 40 + k ) - 0.5f ) * 3.0f;
            m.blob( at( a, o, r * 0.75f ), Vector3{ r * 0.85f, r * 1.15f, r }, scaleColor( ice, 0.86f + 0.3f * hashFloat( h, 50 + k ) ),
                    static_cast<unsigned>( h + k ), 0.5f );
            if ( r > 1.0f ) m.blob( at( a, o, r * 1.75f ), Vector3{ r * 0.7f, r * 0.28f, r * 0.8f }, snowLit, static_cast<unsigned>( h + 9 + k ), 0.3f );
        }
        high = 3.2f;
        break;
    }
    case 3:   // A tall marker: a long pennant over a drum, two shorter ones beside it.
    {
        shadow( 0.0f, 0.0f, 1.1f, 1.1f );
        const Color cloth = ( h >> 25 ) % 3 == 0 ? black : ( h >> 25 ) % 3 == 1 ? orange : red;
        for ( int i = 0; i < 3; ++i )
        {
            const float   tall = i == 0 ? 5.2f : 2.6f, a = i == 0 ? 0.0f : i == 1 ? -2.6f : 2.6f;
            const Vector3 foot = at( a, 0.0f, 0.0f ), top = { foot.x, foot.y + tall, foot.z };
            m.tube( foot, top, i == 0 ? 0.16f : 0.1f, 5, black );
            const Vector3 wind = headingForward( WindHeading );
            const Vector3 low = { foot.x, foot.y + tall - 0.42f * tall, foot.z };
            const Vector3 tip = { top.x + wind.x * 0.5f * tall, top.y - 0.24f * tall, top.z + wind.z * 0.5f * tall };
            const size_t  first = m.vertexCount();
            m.tri( top, tip, low, cloth, Mat{ 0.15f, 0.0f } );
            m.tri( low, tip, top, scaleColor( cloth, 0.8f ), Mat{ 0.15f, 0.0f } );
            m.swayFrom( first, foot.y, top.y, 0.3f );
        }
        m.cylinder( at( 0.0f, 0.0f, 0.0f ), 0.42f, 0.42f, 1.0f, 10, blue );
        high = 5.2f;
        solid = 0.7f;
        break;
    }
    case 4:   // A sledge with crates under a lashed cover.
    {
        shadow( 0.3f, 0.0f, 3.0f, 1.5f );
        for ( float o : { -0.8f, 0.8f } )
        {
            m.tube( at( -2.1f, o, 0.14f ), at( 2.3f, o, 0.14f ), 0.11f, 5, black );
            m.tube( at( 2.3f, o, 0.14f ), at( 3.0f, o, 0.75f ), 0.09f, 5, black );
        }
        for ( float a = -1.8f; a < 2.2f; a += 1.0f ) m.tube( at( a, -0.9f, 0.38f ), at( a, 0.9f, 0.38f ), 0.09f, 5, wood );
        for ( int i = 0; i < 3; ++i )
            m.blob( at( -1.3f + 1.35f * static_cast<float>( i ), 0.0f, 1.0f ), Vector3{ 0.75f, 0.62f, 0.68f },
                    i == 0 ? orange : i == 1 ? blue : wood, static_cast<unsigned>( h + i ), 0.08f );
        m.blob( at( -0.6f, 0.0f, 1.8f ), Vector3{ 0.6f, 0.4f, 0.8f }, red, static_cast<unsigned>( h ), 0.1f );
        high = 2.2f;
        solid = 1.6f;
        break;
    }
    case 5:   // A weather mast with cups, a vane, its box of instruments and guys.
    {
        shadow( 0.0f, 0.0f, 0.8f, 0.8f );
        const Vector3 foot = at( 0.0f, 0.0f, 0.0f ), top = { foot.x, foot.y + 5.6f, foot.z };
        m.tube( foot, top, 0.17f, 6, steel );
        for ( float y : { 1.0f, 2.8f, 4.4f } ) m.cylinder( Vector3{ foot.x, foot.y + y, foot.z }, 0.2f, 0.2f, 0.45f, 8, red );
        for ( int i = 0; i < 3; ++i )
        {
            const float   a = Tau * static_cast<float>( i ) / 3.0f;
            const Vector3 cup = { top.x + std::cos( a ) * 0.7f, top.y, top.z + std::sin( a ) * 0.7f };
            m.tube( top, cup, 0.035f, 4, steel );
            m.blob( cup, Vector3{ 0.19f, 0.19f, 0.19f }, red, static_cast<unsigned>( i ), 0.0f );
            m.tube( Vector3{ foot.x, foot.y + 3.6f, foot.z }, at( std::cos( a ) * 2.2f, std::sin( a ) * 2.2f, 0.0f ), 0.022f, 3, steel );
        }
        m.blob( Vector3{ foot.x, foot.y + 2.1f, foot.z }, Vector3{ 0.45f, 0.55f, 0.45f }, orange, 3, 0.0f );
        high = 5.6f;
        solid = 0.4f;
        break;
    }
    case 6:   // A parked carrier on its tracks: a round cab with its windows, a load behind.
    {
        shadow( 0.2f, 0.0f, 3.4f, 2.2f );
        for ( float o : { -1.05f, 1.05f } )
        {
            m.tube( at( -2.0f, o, 0.45f ), at( 2.0f, o, 0.45f ), 0.45f, 10, black, Mat{}, true );
            for ( float a : { -2.0f, -0.7f, 0.7f, 2.0f } ) m.blob( at( a, o * 1.3f, 0.45f ), Vector3{ 0.22f, 0.3f, 0.3f }, steel, 4, 0.0f );
        }
        const Color paint = ( h >> 27 ) % 2 ? orange : red;
        m.blob( at( 0.2f, 0.0f, 1.3f ), Vector3{ 1.25f, 0.7f, 2.3f }, paint, 5, 0.0f );
        m.blob( at( 0.9f, 0.0f, 2.1f ), Vector3{ 1.0f, 0.85f, 1.15f }, paint, 6, 0.0f );
        m.blob( at( 1.25f, 0.0f, 2.3f ), Vector3{ 1.04f, 0.42f, 0.9f }, Color{ 40, 56, 82, 255 }, 7, 0.0f );
        m.blob( at( -1.3f, 0.0f, 2.0f ), Vector3{ 0.7f, 0.5f, 0.75f }, blue, 8, 0.1f );
        m.blob( at( 0.7f, 0.0f, 3.0f ), Vector3{ 0.2f, 0.16f, 0.2f }, Color{ 255, 190, 40, 255 }, 9, 0.0f, Mat{ 0.7f, 0.0f } );
        high = 3.1f;
        solid = 2.0f;
        break;
    }
    case 7:   // A camp: two tents behind a low wall of snow blocks.
    {
        l += side * 2.0f;
        shadow( 0.0f, 0.6f, 3.8f, 2.0f );
        for ( int i = 0; i < 2; ++i )
        {
            const Color cloth = i == 0 ? orange : Color{ 236, 186, 30, 255 };
            const float a = i == 0 ? -1.6f : 1.8f;
            m.blob( at( a, 0.8f, 0.0f ), Vector3{ 1.4f, 1.9f, 1.6f }, cloth, 7, 0.0f );
            m.blob( at( a, -0.55f, 0.45f ), Vector3{ 0.3f, 0.6f, 0.45f }, scaleColor( cloth, 0.55f ), 8, 0.0f );
        }
        for ( int i = 0; i < 9; ++i )
        {
            const float a = -3.6f + 0.9f * static_cast<float>( i );
            const float o = -2.4f + 0.09f * a * a;
            m.blob( at( a, o, 0.3f ), Vector3{ 0.34f, 0.34f, 0.46f }, bare ? wood : i % 2 ? snowShade : Color{ 196, 214, 242, 255 },
                    static_cast<unsigned>( h + i ), 0.15f );
        }
        high = 1.9f;
        solid = 2.4f;
        break;
    }
    case 8:   // A wind generator that keeps a few batteries full.
    {
        shadow( 0.0f, 0.0f, 1.4f, 1.4f );
        const Vector3 foot = at( 0.0f, 0.0f, 0.0f ), hub = { foot.x, foot.y + 4.8f, foot.z };
        m.tube( foot, hub, 0.2f, 6, steel );
        const Vector3 fwd = headingForward( s.m_heading ), right = headingRight( s.m_heading );
        const float   turn = Tau * hashFloat( h, 5 );
        for ( int i = 0; i < 3; ++i )
        {
            const float   a = turn + Tau * static_cast<float>( i ) / 3.0f;
            const float   x = std::cos( a ), y = std::sin( a );
            const Vector3 tip = { hub.x + right.x * x * 2.0f - fwd.x * 0.25f, hub.y + y * 2.0f, hub.z + right.z * x * 2.0f - fwd.z * 0.25f };
            const Vector3 flank = { hub.x - right.x * y * 0.32f - fwd.x * 0.25f, hub.y + x * 0.32f, hub.z - right.z * y * 0.32f - fwd.z * 0.25f };
            const Vector3 nave = { hub.x - fwd.x * 0.25f, hub.y, hub.z - fwd.z * 0.25f };
            m.tri( nave, flank, tip, red );
            m.tri( nave, tip, flank, red );
        }
        m.blob( hub, Vector3{ 0.25f, 0.25f, 0.25f }, black, 2, 0.0f );
        m.blob( at( 0.0f, 0.9f, 0.45f ), Vector3{ 0.55f, 0.55f, 0.7f }, blue, 3, 0.05f );
        high = 6.0f;
        solid = 0.6f;
        break;
    }
    default:   // A pressure ridge: slabs shoved up against one another (on bare ground: a tower of weathered rock).
    {
        shadow( 0.0f, 0.0f, bare ? 2.2f : 5.0f, 2.0f );
        if ( bare )
        {
            for ( int i = 0; i < 3; ++i )
            {
                const float r = 1.25f - 0.28f * static_cast<float>( i );
                m.blob( at( 0.2f * static_cast<float>( i ), 0.0f, 0.7f + 1.1f * static_cast<float>( i ) ), Vector3{ r, 0.85f, r },
                        scaleColor( Color{ 86, 64, 52, 255 }, 0.85f + 0.2f * static_cast<float>( i % 2 ) ),
                        static_cast<unsigned>( h + i ), 0.45f );
            }
            high = 3.4f;
            break;
        }
        for ( int i = 0; i < 6; ++i )
        {   // Slabs tilted up on edge, one against the next: a broad broken rim each, not a point.
            const uint64_t k = static_cast<uint64_t>( i );
            const float    a = -4.0f + 1.5f * static_cast<float>( i ), up = 0.8f + 1.5f * hashFloat( h, 60 + k ),
                        lean = ( i % 2 ? 1.0f : -1.0f ) * ( 0.3f + 0.6f * hashFloat( h, 70 + k ) ),
                        aslant = ( hashFloat( h, 80 + k ) - 0.5f ) * 0.9f;
            const Vector3 p0 = at( a - 0.9f, -0.5f + aslant, -0.1f ), p1 = at( a + 1.1f, -0.5f - aslant, -0.1f ),
                          b0 = at( a - 0.7f, 0.9f + aslant, -0.1f ), b1 = at( a + 0.9f, 0.9f - aslant, -0.1f ),
                          t0 = at( a - 0.6f, lean + aslant, up ), t1 = at( a + 0.8f, lean - aslant, up * ( 0.45f + 0.4f * hashFloat( h, 90 + k ) ) );
            const Color face = scaleColor( Color{ 162, 196, 232, 255 }, 0.92f + 0.16f * hashFloat( h, 100 + k ) );
            flatQuad( m, p0, p1, t1, t0, face );
            flatQuad( m, t0, t1, b1, b0, snowLit );
            flat( m, p0, t0, b0, Color{ 196, 216, 244, 255 } );
            flat( m, p1, b1, t1, Color{ 138, 170, 218, 255 } );
        }
        high = 2.5f;
        solid = 1.6f;
        break;
    }
    }
    s.m_solid( 0.0f, l, solid );
    if ( s.m_seen ) s.m_seen( 0.0f, l, high );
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
