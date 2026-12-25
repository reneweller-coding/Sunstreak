/**
 * @file Median.cpp
 * @brief What stands between the two carriageways, one function a kind. It runs along whole stages: few triangles, and
 *        low enough (or thin enough) that the traffic beyond stays in sight.
 * @author Rene Weller
 */
#include "Median.h"

#include "MathUtil.h"
#include "Rng.h"
#include "StreetBake.h"
#include "Streetscape.h"
#include "Track.h"

#include <algorithm>
#include <cmath>

namespace sunstreak
{

namespace
{

constexpr float IslandTop = 0.2f;     ///< how high a raised island stands
constexpr int   TreeEvery = 5;        ///< segments from tree to tree on an island
constexpr float CrownLift = 1.3f;     ///< a street tree stands this much higher on an island: nobody hides behind it

constexpr Color Steel = { 176, 180, 190, 255 };      ///< galvanised guard rails
constexpr Color Post = { 118, 122, 130, 255 };       ///< their posts
constexpr Color Concrete = { 190, 188, 180, 255 };   ///< a wall's concrete
constexpr Color White = { 236, 240, 246, 255 };      ///< snow lying

/**
 * @brief A band along the segment between two points of its cross-section.
 * @param[in]     site  the segment
 * @param[in,out] m     the mesh
 * @param[in]     t0    from this share of the segment
 * @param[in]     t1    to this one
 * @param[in]     l0    the first point's lateral offset
 * @param[in]     h0    and height
 * @param[in]     l1    the second point's lateral offset
 * @param[in]     h1    and height
 * @param[in]     col   its colour
 * @param[in]     mat   its material
 */
void band( const MedianSite &site, MeshBuilder &m, float t0, float t1, float l0, float h0, float l1, float h1, Color col,
           Mat mat = {} )
{
    m.quad( site.m_at( t0, l0, h0 ), site.m_at( t1, l0, h0 ), site.m_at( t1, l1, h1 ), site.m_at( t0, l1, h1 ), col, mat );
}

/**
 * @brief The end of a beam of a cross-section.
 * @param[in]     site  the segment
 * @param[in,out] m     the mesh
 * @param[in]     t     where along the segment
 * @param[in]     l     its middle
 * @param[in]     half  half its width
 * @param[in]     h0    its underside
 * @param[in]     h1    its top
 * @param[in]     col   its colour
 */
void cap( const MedianSite &site, MeshBuilder &m, float t, float l, float half, float h0, float h1, Color col )
{
    m.quad( site.m_at( t, l - half, h0 ), site.m_at( t, l + half, h0 ), site.m_at( t, l + half, h1 ),
            site.m_at( t, l - half, h1 ), col );
}

/**
 * @brief A thin upright post.
 * @param[in]     site  the segment
 * @param[in,out] m     the mesh
 * @param[in]     t     where along the segment
 * @param[in]     half  half its thickness
 * @param[in]     foot  its foot's height
 * @param[in]     top   and its top's
 * @param[in]     col   its colour
 */
void post( const MedianSite &site, MeshBuilder &m, float t, float half, float foot, float top, Color col )
{
    const Vector3 c = site.m_at( t, 0.0f, ( foot + top ) * 0.5f );
    m.box( c, Vector3{ half, ( top - foot ) * 0.5f, half }, col );
}

/**
 * @brief A reflector every 10 m, one face to each direction.
 * @param[in]     site  the segment
 * @param[in,out] m     the mesh
 * @param[in]     h     its height
 */
void reflector( const MedianSite &site, MeshBuilder &m, float h )
{
    if ( site.m_j % 2 != 0 ) return;
    const Mat mat = { 0.7f, 0.5f };
    for ( int face = 0; face < 2; ++face )
    {
        const float t = face == 0 ? 0.48f : 0.5f;
        m.quad( site.m_at( t, -0.07f, h ), site.m_at( t, 0.07f, h ), site.m_at( t, 0.07f, h + 0.12f ),
                site.m_at( t, -0.07f, h + 0.12f ), face == 0 ? Color{ 240, 160, 30, 255 } : Color{ 236, 236, 230, 255 },
                mat );
    }
}

/**
 * @brief Two guard rails back to back on posts every 5 m.
 * @param[in] site  the segment
 * @param[in,out] m  the mesh
 * @param[in] low  the rails' underside
 * @param[in] high  and their top
 */
void steel( const MedianSite &site, MeshBuilder &m, float low, float high )
{
    for ( float side : { -1.0f, 1.0f } )
    {
        const float l = side * 0.16f;
        band( site, m, 0.0f, 1.0f, l, low, l, high, Steel, Mat{ 0.0f, 0.6f } );
        band( site, m, 0.0f, 1.0f, l, high, side * 0.07f, high, site.m_snow ? White : scaleColor( Steel, 0.8f ) );
    }
    post( site, m, 0.5f, 0.06f, 0.0f, high - 0.02f, Post );
}

/**
 * @brief A wall of New Jersey profile, 0.9 m high, with its joints and reflectors.
 * @param[in] site  the segment
 * @param[in,out] m  the mesh
 */
void concrete( const MedianSite &site, MeshBuilder &m )
{
    // The profile from the foot to the top, on one side of the middle.
    static constexpr float across[4] = { 0.32f, 0.28f, 0.15f, 0.11f }, up[4] = { 0.0f, 0.12f, 0.34f, 0.9f };
    for ( float side : { -1.0f, 1.0f } )
        for ( int k = 0; k < 3; ++k )
        {
            const float shade = k == 1 ? 1.06f : side < 0.0f ? 0.9f : 1.0f;
            band( site, m, 0.0f, 0.985f, side * across[k], up[k], side * across[k + 1], up[k + 1],
                  scaleColor( Concrete, shade ) );
        }
    band( site, m, 0.0f, 0.985f, -across[3], up[3], across[3], up[3], site.m_snow ? White : scaleColor( Concrete, 1.1f ) );
    // The joint between two elements.
    for ( float side : { -1.0f, 1.0f } )
        band( site, m, 0.985f, 1.0f, side * across[1], up[1], side * across[3], up[3], scaleColor( Concrete, 0.55f ) );
    if ( site.m_begins ) cap( site, m, 0.0f, 0.0f, 0.2f, 0.0f, 0.9f, Concrete );
    if ( site.m_ends ) cap( site, m, 1.0f, 0.0f, 0.2f, 0.0f, 0.9f, Concrete );
    reflector( site, m, 0.93f );
}

/**
 * @brief Guard rails with a clipped hedge between them, oleander blossom in patches.
 * @param[in] site  the segment
 * @param[in,out] m  the mesh
 */
void hedge( const MedianSite &site, MeshBuilder &m )
{
    static const Color blossom[4] = { { 232, 96, 138, 255 }, { 240, 236, 228, 255 }, { 214, 52, 70, 255 }, { 244, 160, 180, 255 } };
    for ( float side : { -1.0f, 1.0f } )
    {
        const float l = side * 0.3f;   // (the car is kept 0.3 m from the middle of a motorway)
        band( site, m, 0.0f, 1.0f, l, 0.45f, l, 0.75f, Steel, Mat{ 0.0f, 0.6f } );
        const Vector3 c = site.m_at( 0.5f, l - side * 0.05f, 0.37f );
        m.box( c, Vector3{ 0.05f, 0.37f, 0.05f }, Post );
    }
    const float winter = site.m_snow ? 0.55f : 0.0f;
    for ( int half = 0; half < 2; ++half )
    {
        const uint64_t h = hash64( site.m_seed * 53 + static_cast<uint64_t>( site.m_j * 2 + half ) );
        const float    t0 = 0.5f * static_cast<float>( half ), t1 = t0 + 0.5f;
        const float    top = 1.0f + 0.01f * static_cast<float>( h % 22 ), wide = 0.22f + 0.01f * static_cast<float>( ( h >> 8 ) % 8 );
        const Color    leaf = lerpColor( Color{ 56, 104, 52, 255 }, Color{ 84, 128, 56, 255 },
                                         static_cast<float>( ( h >> 16 ) % 100 ) / 100.0f );
        const Color    crown = lerpColor( scaleColor( leaf, 1.15f ), White, winter );
        for ( float side : { -1.0f, 1.0f } )
        {
            band( site, m, t0, t1, side * wide, 0.05f, side * wide, top - 0.22f, scaleColor( leaf, side < 0.0f ? 0.85f : 1.0f ) );
            band( site, m, t0, t1, side * wide, top - 0.22f, side * wide * 0.55f, top, leaf );
        }
        band( site, m, t0, t1, -wide * 0.55f, top, wide * 0.55f, top, crown );
        cap( site, m, t0, 0.0f, wide * 0.8f, 0.05f, top - 0.06f, scaleColor( leaf, 0.8f ) );
        // Flowering bushes, in runs of some 40 m and one colour a run; none in the cold months.
        const uint64_t run = hash64( site.m_seed * 59 + static_cast<uint64_t>( site.m_j / 8 ) );
        if ( site.m_snow || site.m_month < 4 || site.m_month > 8 || run % 3 == 0 ) continue;
        for ( int k = 0; k < 4; ++k )
        {
            const uint64_t q = hash64( h + 7 * static_cast<uint64_t>( k + 1 ) );
            const float    t = t0 + 0.005f * static_cast<float>( q % 90 ), side = k % 2 ? 1.0f : -1.0f;
            const float    y = 0.55f + 0.01f * static_cast<float>( ( q >> 8 ) % 40 );
            const float    l = side * ( wide + 0.015f );
            band( site, m, t, t + 0.035f, l, y, l, y + 0.17f, blossom[( run >> 8 ) % 4] );
            band( site, m, t, t + 0.035f, side * 0.1f, top + 0.01f, side * 0.25f, top + 0.01f, blossom[( run >> 8 ) % 4] );
        }
    }
}

/**
 * @brief Four steel cables on slim posts.
 * @param[in] site  the segment
 * @param[in,out] m  the mesh
 */
void cables( const MedianSite &site, MeshBuilder &m )
{
    for ( int k = 0; k < 4; ++k )
    {
        const float h = 0.45f + 0.17f * static_cast<float>( k );
        band( site, m, 0.0f, 1.0f, 0.0f, h, 0.0f, h + 0.035f, Color{ 150, 154, 162, 255 }, Mat{ 0.0f, 0.5f } );
    }
    post( site, m, 0.25f, 0.04f, 0.0f, 1.08f, site.m_snow ? White : Color{ 196, 198, 204, 255 } );
    post( site, m, 0.75f, 0.04f, 0.0f, 1.08f, Color{ 196, 198, 204, 255 } );
    reflector( site, m, 0.9f );
}

/**
 * @brief A raised island: its kerb stones by turns, a top, a rounded striped nose at its ends.
 * @param[in]     site  the segment
 * @param[in,out] m     the mesh
 * @param[in]     top   the colour of its top
 */
void island( const MedianSite &site, MeshBuilder &m, Color top )
{
    const float w = site.m_half, inner = std::max( 0.1f, w - 0.22f );
    for ( int half = 0; half < 2; ++half )
    {
        const float t0 = 0.5f * static_cast<float>( half ), t1 = t0 + 0.5f;
        const Color stone = site.m_kerb[half];
        for ( float side : { -1.0f, 1.0f } )
        {
            band( site, m, t0, t1, side * w, 0.0f, side * w, IslandTop, scaleColor( stone, 0.9f ) );
            band( site, m, t0, t1, side * w, IslandTop, side * inner, IslandTop, site.m_snow ? White : stone );
        }
    }
    band( site, m, 0.0f, 1.0f, -inner, IslandTop, inner, IslandTop, top );
    for ( int end = 0; end < 2; ++end )
    {
        if ( !( end == 0 ? site.m_begins : site.m_ends ) ) continue;
        const float t = static_cast<float>( end );
        cap( site, m, t, 0.0f, w, 0.0f, IslandTop, Color{ 236, 236, 230, 255 } );
        for ( float x = -w; x < w - 0.1f; x += 0.6f )
            cap( site, m, t, x + 0.15f, 0.15f, 0.0f, IslandTop + 0.005f, Color{ 30, 30, 32, 255 } );
        // A marker on the nose.
        post( site, m, end == 0 ? 0.15f : 0.85f, 0.14f, IslandTop, 1.0f, Color{ 250, 200, 30, 255 } );
    }
}

/**
 * @brief The grass of an island.
 * @param[in] site  the segment
 * @return its colour
 */
Color lawnColour( const MedianSite &site )
{
    if ( site.m_snow ) return White;
    return site.m_j % 2 == 0 ? Color{ 96, 140, 62, 255 } : Color{ 90, 134, 58, 255 };
}

/**
 * @brief Flower beds along an island's grass, a stretch of them now and then.
 * @param[in] site  the segment
 * @param[in,out] m  the mesh
 */
void beds( const MedianSite &site, MeshBuilder &m )
{
    static const Color flowers[5] = { { 220, 50, 56, 255 }, { 250, 196, 40, 255 }, { 232, 112, 176, 255 },
                                      { 244, 244, 236, 255 }, { 150, 90, 200, 255 } };
    const uint64_t run = hash64( site.m_seed * 61 + static_cast<uint64_t>( site.m_j / 6 ) );
    if ( site.m_snow || run % 3 != 0 ) return;
    band( site, m, 0.0f, 1.0f, -0.7f, IslandTop + 0.01f, 0.7f, IslandTop + 0.01f, Color{ 92, 68, 48, 255 } );
    for ( int k = 0; k < 22; ++k )
    {
        // Low heads, patches of one colour along the bed.
        const uint64_t h = hash64( run + static_cast<uint64_t>( site.m_j * 32 + k ) );
        const float    t = 0.01f * static_cast<float>( h % 95 ), l = -0.68f + 0.01f * static_cast<float>( ( h >> 8 ) % 118 );
        const float    y = IslandTop + 0.05f + 0.001f * static_cast<float>( ( h >> 16 ) % 60 );
        band( site, m, t, t + 0.035f, l, y, l + 0.17f, y + 0.02f, flowers[( ( run >> 8 ) + k / 11 ) % 5] );
    }
}

/**
 * @brief A tree of the place's own streets on the island, its crown above the traffic.
 * @param[in] site  the segment
 * @param[in] models  the props (palms)
 * @param[in,out] near  the trees close by
 * @param[in,out] far  and from afar
 * @param[in] palm  a palm, whatever the streets have
 */
void tree( const MedianSite &site, const Models &models, MeshBuilder &near, MeshBuilder &far, bool palm )
{
    if ( !site.m_trees || site.m_begins || site.m_ends || site.m_j % TreeEvery != 2 ) return;
    const uint64_t h = hash64( site.m_seed + 977 + static_cast<uint64_t>( site.m_j ) );
    const float    yaw = static_cast<float>( h % 628 ) * 0.01f, bright = 0.9f + 0.2f * static_cast<float>( ( h >> 10 ) % 100 ) / 100.0f;
    const Vector3  foot = site.m_at( 0.5f, 0.0f, IslandTop - 0.05f );
    const StreetStyle &style = streetStyle( *site.m_place );
    const TreeE        species = palm ? TreeE::PALM : style.m_trees.empty() ? TreeE::PLANE : style.tree( h >> 32 );
    if ( species == TreeE::PALM )
    {
        SeasonLook look = site.m_season;
        look.m_autumn = look.m_bare = look.m_spring = 0.0f;
        const uint64_t v = h >> 40;
        near.append( models.propRound( PropKindE::PALM, v ), foot, yaw, 1.0f, bright, models.keys( PropKindE::PALM ), &look );
        far.append( models.propFar( PropKindE::PALM, v ), foot, yaw, 1.0f, bright, models.keys( PropKindE::PALM ), &look );
        return;
    }
    const Color bark = { 120, 102, 82, 255 };
    for ( MeshBuilder *m : { &near, &far } ) m->cylinder( foot, 0.19f, 0.17f, CrownLift + 0.1f, 6, bark );
    appendStreetTree( near, far, species, h >> 3, site.m_month, *site.m_place, site.m_season,
                      Vector3{ foot.x, foot.y + CrownLift, foot.z }, yaw, 0.95f, bright );
}

/**
 * @brief A metal railing 1.1 m high on a low kerb.
 * @param[in] site  the segment
 * @param[in,out] m  the mesh
 */
void fence( const MedianSite &site, MeshBuilder &m )
{
    const Color paint = { 70, 92, 84, 255 }, stone = site.m_kerb[site.m_j % 2 != 0];
    for ( float side : { -1.0f, 1.0f } )
        band( site, m, 0.0f, 1.0f, side * 0.25f, 0.0f, side * 0.25f, 0.14f, stone );
    band( site, m, 0.0f, 1.0f, -0.25f, 0.14f, 0.25f, 0.14f, site.m_snow ? White : stone );
    for ( float h : { 0.3f, 1.06f } )
        band( site, m, 0.0f, 1.0f, 0.0f, h, 0.0f, h + 0.06f, paint, Mat{ 0.0f, 0.4f } );
    post( site, m, 0.0f, 0.05f, 0.14f, 1.16f, paint );
    post( site, m, 0.5f, 0.05f, 0.14f, 1.16f, paint );
    for ( int k = 0; k < 16; ++k )
    {
        const float t = ( static_cast<float>( k ) + 0.5f ) / 16.0f;
        band( site, m, t, t + 0.008f, 0.0f, 0.3f, 0.0f, 1.06f, paint );
    }
    reflector( site, m, 1.14f );
}

/**
 * @brief The yellow and black cushion before the end of a wall or a rail.
 * @param[in]     site  the segment
 * @param[in,out] m     the mesh
 * @param[in]     end   false at its beginning, true at its end
 */
void cushion( const MedianSite &site, MeshBuilder &m, bool end )
{
    const float w = clampf( site.m_half - 0.1f, 0.4f, 0.65f ), t0 = end ? 0.72f : 0.0f, t1 = t0 + 0.28f;
    const Color yellow = { 250, 200, 30, 255 }, black = { 24, 24, 26, 255 };
    for ( float side : { -1.0f, 1.0f } ) band( site, m, t0, t1, side * w, 0.05f, side * w, 1.0f, yellow );
    band( site, m, t0, t1, -w, 1.0f, w, 1.0f, scaleColor( yellow, 0.9f ) );
    for ( float t : { t0, t1 } )
    {
        cap( site, m, t, 0.0f, w, 0.05f, 1.0f, yellow );
        for ( int k = 0; k < 2; ++k )
        {
            const float h = 0.25f + 0.38f * static_cast<float>( k );
            cap( site, m, t + ( t == t0 ? -0.002f : 0.002f ), 0.0f, w, h, h + 0.17f, black );
        }
    }
}

}   // namespace

MedianE medianShown( MedianE kind, bool enclosed )
{
    if ( !enclosed ) return kind;
    switch ( kind )
    {
    case MedianE::HEDGE:
    case MedianE::LAWN:
    case MedianE::PALMS:
    case MedianE::TREES: return MedianE::CONCRETE;
    default: return kind;
    }
}

Color medianGround( MedianE kind, Color paved, Color grass )
{
    switch ( kind )
    {
    case MedianE::HEDGE: return lerpColor( grass, Color{ 112, 88, 62, 255 }, 0.6f );
    case MedianE::CABLE: return lerpColor( grass, paved, 0.25f );
    default: return scaleColor( paved, 1.18f );
    }
}

void bakeMedian( const MedianSite &site, const Models &models, MeshBuilder &props, MeshBuilder &near, MeshBuilder &far )
{
    if ( site.m_open ) return;
    switch ( site.m_kind )
    {
    case MedianE::STEEL: steel( site, props, 0.45f, 0.8f ); reflector( site, props, 0.82f ); break;
    case MedianE::CONCRETE: concrete( site, props ); break;
    case MedianE::HEDGE: hedge( site, props ); break;
    case MedianE::CABLE: cables( site, props ); break;
    case MedianE::FENCE: fence( site, props ); break;
    case MedianE::KERB:
        island( site, props, site.m_snow ? White : Color{ 156, 152, 144, 255 } );
        if ( site.m_j % 3 == 0 )
        {   // A low bollard now and then.
            post( site, props, 0.5f, 0.09f, IslandTop, 0.75f, Color{ 46, 48, 54, 255 } );
            post( site, props, 0.5f, 0.1f, 0.62f, 0.68f, Color{ 240, 240, 232, 255 } );
        }
        break;
    case MedianE::LAWN: island( site, props, lawnColour( site ) ); beds( site, props ); break;
    case MedianE::PALMS:
    case MedianE::TREES:
        island( site, props, lawnColour( site ) );
        tree( site, models, near, far, site.m_kind == MedianE::PALMS );
        break;
    default: return;
    }
    const bool wall = site.m_kind == MedianE::STEEL || site.m_kind == MedianE::CONCRETE ||
                      site.m_kind == MedianE::HEDGE || site.m_kind == MedianE::CABLE;
    if ( wall && site.m_begins ) cushion( site, props, false );
    if ( wall && site.m_ends ) cushion( site, props, true );
}

}   // namespace sunstreak
