/**
 * @file RoadHabitsBake.cpp
 * @brief What of the roads' habits stands still: the humps, the fords' water with its stones and posts, the canals under
 *        the opening bridges, and the signs that announce them.
 * @author Rene Weller
 */
#include "RoadHabits.h"

#include "MathUtil.h"
#include "Models.h"
#include "Rng.h"

#include <raymath.h>

#include <algorithm>
#include <cmath>
#include <string_view>

namespace sunstreak
{

namespace
{

constexpr Color Black{ 24, 24, 26, 255 };       ///< a sign's ink and a hump's dark
constexpr Color White{ 238, 238, 232, 255 };    ///< paint
constexpr Color Yellow{ 244, 196, 24, 255 };    ///< paint
constexpr Color Red{ 206, 36, 32, 255 };        ///< a sign's border
constexpr Color Steel{ 128, 130, 136, 255 };    ///< posts
constexpr Color Stone{ 138, 130, 118, 255 };    ///< a ford's stones and a canal's wall

/** @brief The pictures on the warning signs. */
enum class PictureE
{
    HUMPS,    ///< two humps
    WATER,    ///< waves
    BRIDGE    ///< two raised leaves
};

/**
 * @brief A warning sign in the country's shape, its face towards -z, with a word on a plate under it.
 * @param[out] out      where it goes
 * @param[in]  warn     CountryInfo::m_warn
 * @param[in]  picture  what it shows
 * @param[in]  word     the word (empty: none)
 */
void warningSign( MeshBuilder &out, int warn, PictureE picture, std::string_view word )
{
    const Color border = warn == 2 || warn == 3 ? Black : Red, face = warn == 0 ? White : Yellow;
    const Mat   lit{ 0.3f, 0.0f };
    out.tube( Vector3{ 0, 0, 0.03f }, Vector3{ 0, 2.0f, 0.03f }, 0.06f, 4, Steel );
    float mid = 2.1f;   // the picture's middle
    if ( warn == 2 )
    {
        const float y = 2.3f;
        out.quad( { -0.85f, y, -0.01f }, { 0, y - 0.85f, -0.01f }, { 0.85f, y, -0.01f }, { 0, y + 0.85f, -0.01f }, border, lit );
        out.quad( { -0.72f, y, -0.02f }, { 0, y - 0.72f, -0.02f }, { 0.72f, y, -0.02f }, { 0, y + 0.72f, -0.02f }, face, lit );
        mid = y;
    }
    else
    {
        out.tri( { -0.95f, 1.65f, -0.01f }, { 0.95f, 1.65f, -0.01f }, { 0, 3.3f, -0.01f }, border, lit );
        out.tri( { -0.72f, 1.78f, -0.02f }, { 0.72f, 1.78f, -0.02f }, { 0, 3.03f, -0.02f }, face, lit );
    }
    const float y = mid - 0.08f, z = -0.035f;
    auto        bar = [&]( float x0, float y0, float x1, float y1, float w )
    {
        out.quad( { x0, y0, z }, { x1, y1, z }, { x1, y1 + w, z }, { x0, y0 + w, z }, Black );
    };
    if ( picture == PictureE::HUMPS )
    {
        for ( float x : { -0.23f, 0.23f } )
            for ( int k = 0; k < 6; ++k )
            {
                const float a0 = PI * static_cast<float>( k ) / 6.0f, a1 = PI * static_cast<float>( k + 1 ) / 6.0f;
                out.tri( { x, y, z }, { x + 0.21f * std::cos( a0 ), y + 0.21f * std::sin( a0 ), z },
                         { x + 0.21f * std::cos( a1 ), y + 0.21f * std::sin( a1 ), z }, Black );
            }
        bar( -0.48f, y - 0.07f, 0.48f, y - 0.07f, 0.07f );
    }
    else if ( picture == PictureE::WATER )
    {
        for ( float dy : { -0.05f, 0.17f } )
            for ( int k = 0; k < 4; ++k )
            {
                const float x = -0.4f + 0.2f * static_cast<float>( k ), up = k % 2 == 0 ? 0.1f : -0.1f;
                bar( x, y + dy + ( up < 0 ? 0.1f : 0.0f ), x + 0.2f, y + dy + ( up > 0 ? 0.1f : 0.0f ), 0.07f );
            }
    }
    else
    {
        bar( -0.45f, y - 0.05f, -0.06f, y + 0.27f, 0.09f );
        bar( 0.06f, y + 0.27f, 0.45f, y - 0.05f, 0.09f );
        bar( -0.45f, y - 0.14f, 0.45f, y - 0.14f, 0.06f );
    }
    if ( !word.empty() )
    {
        MeshBuilder plate;
        buildPlaceSign( plate, word, 0, 0.2f, 0.95f, false );
        out.append( plate, Vector3{ 0, 0, -0.05f }, 0.0f, 1.0f );
    }
}

/**
 * @brief Stands a warning sign beside the segment.
 * @param[in]     site     where
 * @param[in,out] props    where it goes
 * @param[in]     picture  what it shows
 * @param[in]     word     the word under it
 */
void standSign( const HabitSite &site, MeshBuilder &props, PictureE picture, std::string_view word )
{
    MeshBuilder sign;
    warningSign( sign, site.m_warn, picture, word );
    props.append( sign, site.m_land( 0.0f, site.m_side * ( site.m_hw + 2.6f ), 0.0f ), site.m_heading, 1.0f );
}

/**
 * @brief The humps of one bump across the road.
 * @param[in]     site   where
 * @param[in]     kind   the bump's kind
 * @param[in,out] props  where they go
 */
void hump( const HabitSite &site, BumpE kind, MeshBuilder &props )
{
    const float edge = site.m_hw + 0.2f;
    auto at = [&]( float along, float x, float y ) { return site.m_road( 0.5f + along / SegmentLength, x, y ); };
    // A rounded ridge of a length and a height between two offsets, its colours in blocks across.
    auto ridge = [&]( float along, float length, float height, float x0, float x1, float block, Color a, Color b )
    {
        const int n = std::max( 1, static_cast<int>( ( x1 - x0 ) / block + 0.5f ) );
        for ( int i = 0; i < n; ++i )
        {
            const float l = x0 + ( x1 - x0 ) * static_cast<float>( i ) / static_cast<float>( n ),
                        r = x0 + ( x1 - x0 ) * static_cast<float>( i + 1 ) / static_cast<float>( n );
            const Color col = i % 2 == 0 ? a : b;
            constexpr int Parts = 4;
            for ( int k = 0; k < Parts; ++k )
            {
                const float u0 = static_cast<float>( k ) / Parts, u1 = static_cast<float>( k + 1 ) / Parts;
                const float y0 = 0.02f + height * std::sin( PI * u0 ), y1 = 0.02f + height * std::sin( PI * u1 );
                const float z0 = along + length * ( u0 - 0.5f ), z1 = along + length * ( u1 - 0.5f );
                props.quad( at( z0, l, y0 ), at( z0, r, y0 ), at( z1, r, y1 ), at( z1, l, y1 ), col,
                            Mat{ 0.0f, 0.15f } );
            }
        }
    };
    const Color tar{ 62, 62, 66, 255 };
    switch ( kind )
    {
    case BumpE::TOPE:
        ridge( 0.0f, 1.8f, 0.12f, -edge, edge, 1.4f, Yellow, tar );
        for ( float x = -edge + 0.4f; x < edge; x += 0.75f )
        {
            const Vector3 p = at( -1.6f, x, 0.04f );
            props.box( p, Vector3{ 0.11f, 0.05f, 0.11f }, Yellow, Mat{ 0.35f, 0.4f } );
        }
        break;
    case BumpE::LOMBADA:
        ridge( 0.0f, 2.2f, 0.11f, -edge, edge, 0.6f, Yellow, Black );
        break;
    case BumpE::HUMP:
        ridge( 0.0f, 2.0f, 0.11f, -edge, edge, 0.7f, White, tar );
        break;
    case BumpE::ROW:
        for ( int k = -2; k <= 2; ++k )
            ridge( 0.75f * static_cast<float>( k ), 0.35f, 0.06f, -edge, edge, 2.0f * edge,
                   k % 2 == 0 ? Yellow : White, White );
        break;
    case BumpE::CUSHION:
    {
        const int   lanes = std::max( 2, static_cast<int>( 2.0f * site.m_hw / 3.4f ) );
        const float wide = 2.0f * site.m_hw / static_cast<float>( lanes );
        for ( int i = 0; i < lanes; ++i )
        {
            const float mid = -site.m_hw + wide * ( static_cast<float>( i ) + 0.5f );
            ridge( 0.0f, 2.6f, 0.09f, mid - wide * 0.3f, mid + wide * 0.3f, wide, Color{ 148, 58, 44, 255 }, tar );
            for ( float s : { -0.45f, 0.45f } )
                props.tri( at( -1.3f, mid + s - 0.25f, 0.035f ), at( -1.3f, mid + s + 0.25f, 0.035f ),
                           at( -0.7f, mid + s, 0.1f ), White );
        }
        break;
    }
    case BumpE::TABLE:
    {
        const Color brick{ 164, 78, 56, 255 };
        const float ends[4] = { -2.4f, -1.6f, 1.6f, 2.4f }, high[4] = { 0.02f, 0.12f, 0.12f, 0.02f };
        for ( int k = 0; k < 3; ++k )
            props.quad( at( ends[k], -edge, high[k] ), at( ends[k], edge, high[k] ), at( ends[k + 1], edge, high[k + 1] ),
                        at( ends[k + 1], -edge, high[k + 1] ), k == 1 ? brick : scaleColor( brick, 0.8f ) );
        for ( float x = -edge + 0.3f; x < edge - 0.4f; x += 0.9f )
        {
            props.tri( at( -2.35f, x, 0.04f ), at( -2.35f, x + 0.55f, 0.04f ), at( -1.75f, x + 0.27f, 0.125f ), White );
            props.tri( at( 2.35f, x + 0.55f, 0.04f ), at( 2.35f, x, 0.04f ), at( 1.75f, x + 0.27f, 0.125f ), White );
        }
        break;
    }
    case BumpE::NONE: break;
    }
}

/**
 * @brief A ford's share of a segment: the water over the road and in its bed beside it, stones, reeds, posts.
 * @param[in]     site   where
 * @param[in]     ford   the ford
 * @param[in,out] props  where it goes
 */
void water( const HabitSite &site, const Ford &ford, MeshBuilder &props )
{
    const double a = static_cast<double>( site.m_j ) * SegmentLength;
    const float  t0 = clampf( static_cast<float>( ( ford.m_from - a ) / SegmentLength ), 0.0f, 1.0f ),
                t1 = clampf( static_cast<float>( ( ford.m_to - a ) / SegmentLength ), 0.0f, 1.0f );
    if ( t1 <= t0 ) return;
    Color col = site.m_water;
    if ( ford.m_water < 0 ) col = lerpColor( col, Color{ 138, 104, 66, 255 }, 0.75f );
    if ( ford.m_water > 0 ) col = lerpColor( col, Color{ 100, 156, 168, 255 }, 0.55f );
    col.a = 255;
    const Color foam = lerpColor( col, White, 0.55f );
    const Mat   wet{ 0.06f, 0.9f };
    const float edge = site.m_hw + 1.2f;
    auto        strip = [&]( float u0, float u1, float x0, float x1, float y, Color c )
    { props.quad( site.m_road( u0, x0, y ), site.m_road( u0, x1, y ), site.m_road( u1, x1, y ), site.m_road( u1, x0, y ), c, wet ); };
    strip( t0, t1, -edge, edge, 0.045f, col );
    // Ripples across it, and foam where it begins and ends.
    for ( int k = 0; k < 2; ++k )
    {
        const float u = 0.25f + 0.5f * static_cast<float>( k );
        if ( u > t0 && u < t1 )
            for ( int i = 0; i < 3; ++i )
            {
                const float x = -edge + 2.0f * edge * hashFloat( 91, static_cast<uint64_t>( site.m_j * 7 + i + k * 3 ) );
                strip( u, u + 0.05f, x, std::min( edge, x + 1.6f ), 0.052f, foam );
            }
    }
    const bool first = ford.m_from >= a, last = ford.m_to < a + SegmentLength;
    if ( first ) strip( t0, t0 + 0.06f, -edge, edge, 0.055f, foam );
    if ( last ) strip( t1 - 0.06f, t1, -edge, edge, 0.055f, foam );
    // The bed beside the road, wandering as it goes.
    const uint64_t key = 0xF0AD + static_cast<uint64_t>( site.m_j );
    for ( float side : { -1.0f, 1.0f } )
    {
        float       x = edge;
        const float level = site.m_road( t0, 0.0f, 0.0f ).y;
        for ( int i = 0; i < 6; ++i )
        {
            const float next = x + 6.0f;
            // No water runs up a slope (nor over an edge): the bed ends where the land leaves the road's level.
            const float rise = site.m_land( t0, side * next, 0.0f ).y - level;
            if ( rise > 0.9f || rise < -2.5f ) break;
            const float in0 = 0.035f * static_cast<float>( i ), in1 = 0.035f * static_cast<float>( i + 1 );
            const float u0 = std::min( t1, t0 + in0 ), u1 = std::min( t1, t0 + in1 ),
                        v0 = std::max( u0, t1 - in0 * 0.6f ), v1 = std::max( u1, t1 - in1 * 0.6f );
            props.quad( site.m_land( u0, side * x, 0.06f ), site.m_land( u1, side * next, 0.06f ),
                        site.m_land( v1, side * next, 0.06f ), site.m_land( v0, side * x, 0.06f ), col, wet );
            x = next;
        }
        // Stones along both banks, reeds behind them.
        for ( int i = 0; i < 7; ++i )
        {
            const uint64_t h = hash64( key * 131 + static_cast<uint64_t>( i ) + ( side > 0 ? 64 : 0 ) );
            const float    out = edge + 0.3f + static_cast<float>( h % 180 ) * 0.1f * clampf( ( x - edge ) / 24.0f, 0.2f, 1.0f );
            const float    u = ( h >> 9 ) % 2 ? t0 - 0.12f * static_cast<float>( first ) : t1 + 0.12f * static_cast<float>( last );
            const float    r = 0.15f + static_cast<float>( ( h >> 12 ) % 30 ) * 0.012f;
            props.blob( site.m_land( u, side * out, r * 0.5f ), Vector3{ r, r * 0.7f, r }, scaleColor( Stone, 0.8f + static_cast<float>( h % 40 ) * 0.01f ),
                        static_cast<unsigned>( h ), 0.35f );
            if ( ( h >> 20 ) % 2 == 0 ) continue;
            const Vector3 foot = site.m_land( u, side * ( out + 0.6f ), 0.0f );
            for ( int b = 0; b < 5; ++b )
            {
                const float dx = ( static_cast<float>( ( h >> ( b * 3 ) ) % 7 ) - 3.0f ) * 0.12f,
                            high = 0.7f + static_cast<float>( ( h >> ( b * 5 ) ) % 6 ) * 0.12f;
                const Vector3 l{ foot.x + dx - 0.06f, foot.y, foot.z + 0.12f * static_cast<float>( b - 2 ) },
                    q{ l.x + 0.12f, l.y, l.z }, tip{ l.x + dx, l.y + high, l.z };
                const Color green = b % 2 ? Color{ 112, 138, 58, 255 } : Color{ 146, 150, 72, 255 };
                props.tri( l, q, tip, green );
                props.tri( q, l, tip, green );
            }
        }
    }
    // Posts that show how deep it is: white with red rings.
    if ( ford.m_posts )
        for ( float u : { t0, t1 } )
        {
            if ( ( u == t0 && !first ) || ( u == t1 && !last ) ) continue;
            for ( float side : { -1.0f, 1.0f } )
            {
                const Vector3 p = site.m_road( u, side * ( edge + 0.2f ), 0.0f );
                props.box( Vector3{ p.x, p.y + 0.8f, p.z }, Vector3{ 0.08f, 0.8f, 0.08f }, White, Mat{ 0.25f, 0.0f } );
                for ( float y : { 0.55f, 0.95f, 1.35f } )
                    props.box( Vector3{ p.x, p.y + y, p.z }, Vector3{ 0.09f, 0.06f, 0.09f }, Red, Mat{ 0.3f, 0.0f } );
            }
        }
    if ( ford.m_gauge && first )
    {
        MeshBuilder board;
        board.box( { 0, 1.1f, 0 }, { 0.22f, 1.1f, 0.04f }, White, Mat{ 0.25f, 0.0f } );
        for ( int k = 1; k <= 8; ++k )
        {
            const float y = 0.25f * static_cast<float>( k );
            board.box( { k % 2 ? 0.07f : 0.0f, y, -0.05f }, { k % 2 ? 0.1f : 0.17f, 0.025f, 0.005f }, Black );
        }
        board.box( { 0, 0.3f, -0.05f }, { 0.22f, 0.04f, 0.006f }, Red, Mat{ 0.3f, 0.0f } );
        props.append( board, site.m_land( t0, site.m_side * ( edge + 0.9f ), 0.0f ), site.m_heading, 1.0f );
    }
}

/**
 * @brief The canal under an opening bridge: its water across the land, the walls along it and the piers at the road.
 * @param[in]     site    where
 * @param[in]     bridge  the bridge
 * @param[in,out] props   where it goes
 */
void canal( const HabitSite &site, const Drawbridge &bridge, MeshBuilder &props )
{
    const double a = static_cast<double>( site.m_j ) * SegmentLength;
    const double from = bridge.m_s - 0.5 * BridgeSpan, to = bridge.m_s + 0.5 * BridgeSpan;
    const float  t0 = clampf( static_cast<float>( ( from - a ) / SegmentLength ), 0.0f, 1.0f ),
                t1 = clampf( static_cast<float>( ( to - a ) / SegmentLength ), 0.0f, 1.0f );
    if ( t1 <= t0 ) return;
    Color col = scaleColor( site.m_water, 0.85f );
    col.a = 255;
    const Mat   wet{ 0.04f, 0.9f };
    const float edge = site.m_hw + 1.4f;
    props.quad( site.m_road( t0, -edge, 0.015f ), site.m_road( t0, edge, 0.015f ), site.m_road( t1, edge, 0.015f ),
                site.m_road( t1, -edge, 0.015f ), col, wet );
    for ( float side : { -1.0f, 1.0f } )
        for ( float x = edge; x < 50.0f; x += 8.0f )
        {
            const float l = side * x, r = side * ( x + 8.0f );
            props.quad( site.m_land( t0, l, 0.09f ), site.m_land( t0, r, 0.09f ), site.m_land( t1, r, 0.09f ),
                        site.m_land( t1, l, 0.09f ), col, wet );
            // The quay walls along the water's two sides.
            for ( double at : { from, to } )
            {
                if ( at < a || at >= a + SegmentLength ) continue;
                const float u = static_cast<float>( ( at - a ) / SegmentLength ),
                            v = u + ( at == from ? -0.12f : 0.12f );
                const Vector3 p = site.m_land( u, l, 0.0f ), q = site.m_land( u, r, 0.0f ), p2 = site.m_land( v, l, 0.0f ),
                              q2 = site.m_land( v, r, 0.0f );
                const Vector3 up{ 0.0f, 0.55f, 0.0f };
                props.quad( p, q, Vector3Add( q, up ), Vector3Add( p, up ), Stone );
                props.quad( Vector3Add( p, up ), Vector3Add( q, up ), Vector3Add( q2, up ), Vector3Add( p2, up ),
                            scaleColor( Stone, 1.18f ) );
                props.quad( p2, q2, Vector3Add( q2, up ), Vector3Add( p2, up ), scaleColor( Stone, 0.85f ) );
            }
        }
    // Where the deck rests: a kerb of stone across the road at both ends, a pier on either side.
    for ( double at : { from, to } )
    {
        if ( at < a || at >= a + SegmentLength ) continue;
        const float u = static_cast<float>( ( at - a ) / SegmentLength );
        for ( float side : { -1.0f, 1.0f } )
            props.box( site.m_road( u, side * ( edge + 0.3f ), 0.3f ), Vector3{ 0.45f, 0.45f, 0.45f }, scaleColor( Stone, 1.1f ) );
    }
}

}   // namespace

void bakeHabits( const HabitSite &site, MeshBuilder &props )
{
    const Track &track = *site.m_track;
    const double a = static_cast<double>( site.m_j ) * SegmentLength, b = a + SegmentLength;
    Bump         bump;
    if ( bumpAt( track, site.m_j, bump ) ) hump( site, bump.m_kind, props );
    // 100 m ahead of it, its sign.
    if ( bumpAt( track, site.m_j + 20, bump ) )
        standSign( site, props, PictureE::HUMPS,
                   bump.m_kind == BumpE::TOPE ? "TOPE" : bump.m_kind == BumpE::LOMBADA ? "LOMBADA" : "" );
    const int stage = track.stageAt( a );
    Ford      ford;
    if ( stageFord( track, stage, ford ) )
    {
        water( site, ford, props );
        if ( ford.m_from - 100.0 >= a && ford.m_from - 100.0 < b )
            standSign( site, props, PictureE::WATER, ford.m_gauge ? "FORD" : "" );
    }
    Drawbridge bridge;
    if ( stageDrawbridge( track, stage, bridge ) )
    {
        canal( site, bridge, props );
        if ( bridge.m_s - 150.0 >= a && bridge.m_s - 150.0 < b ) standSign( site, props, PictureE::BRIDGE, "" );
    }
}

}   // namespace sunstreak
