/**
 * @file StreetBake.cpp
 * @brief The street trees' meshes and the placing of lamps, trees, cables and furniture along a town's street.
 * @author Rene Weller
 */
#include "StreetBake.h"

#include "MemLog.h"
#include "PerSpecies.h"

#include "Flora.h"

#include "MathUtil.h"
#include "Track.h"
#include "Trees.h"

#include <raymath.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace sunstreak
{
namespace
{

constexpr long PoleSpan = 7;        ///< segments between two cable poles (35 m)
constexpr long TreeStep = 4;        ///< segments between two street trees (20 m)
constexpr long FurnitureStep = 3;   ///< segments between two groups of furniture (15 m)

/**
 * @brief A tree's crown part seen from afar: a lumpy ball of twenty faces with smooth normals, darker below.
 * @param[in,out] m       the tree
 * @param[in]     centre  its middle
 * @param[in]     radius  its radii
 * @param[in]     shade   level of the key colour
 * @param[in]     seed    its lumps
 */
void crownBlob( MeshBuilder &m, Vector3 centre, Vector3 radius, float shade, unsigned seed )
{
    const float   t = 1.6180339887f;
    const Vector3 v[12] = { { -1, t, 0 }, { 1, t, 0 },  { -1, -t, 0 }, { 1, -t, 0 }, { 0, -1, t },  { 0, 1, t },
                            { 0, -1, -t }, { 0, 1, -t }, { t, 0, -1 },  { t, 0, 1 },  { -t, 0, -1 }, { -t, 0, 1 } };
    static const int f[20][3] = { { 0, 11, 5 }, { 0, 5, 1 },  { 0, 1, 7 },   { 0, 7, 10 }, { 0, 10, 11 },
                                  { 1, 5, 9 },  { 5, 11, 4 }, { 11, 10, 2 }, { 10, 7, 6 }, { 7, 1, 8 },
                                  { 3, 9, 4 },  { 3, 4, 2 },  { 3, 2, 6 },   { 3, 6, 8 },  { 3, 8, 9 },
                                  { 4, 9, 5 },  { 2, 4, 11 }, { 6, 2, 10 },  { 8, 6, 7 },  { 9, 8, 1 } };
    // A corner's place and colour depend only on its direction, so the faces that share it meet.
    auto corner = [&]( Vector3 d, Color &col )
    {
        d = Vector3Normalize( d );
        const uint64_t key = static_cast<uint64_t>( std::lround( d.x * 97.0f ) + 100 ) * 40401u +
                             static_cast<uint64_t>( std::lround( d.y * 97.0f ) + 100 ) * 201u +
                             static_cast<uint64_t>( std::lround( d.z * 97.0f ) + 100 );
        const float lump = hashFloat( seed, key ), k = 0.82f + 0.36f * lump;
        col = keyA( clampf( shade * ( 0.74f + 0.36f * ( 0.5f + 0.5f * d.y ) ) * ( 0.94f + 0.12f * lump ), 0.05f, 1.0f ) );
        return Vector3{ centre.x + d.x * radius.x * k, centre.y + d.y * radius.y * k, centre.z + d.z * radius.z * k };
    };
    auto face = [&]( Vector3 a, Vector3 b, Vector3 c )
    {
        Color       ca, cb, cc;
        const Vector3 pa = corner( a, ca ), pb = corner( b, cb ), pc = corner( c, cc );
        m.tri3( pa, pb, pc, ca, cb, cc );
    };
    for ( const auto &tri : f ) face( v[tri[0]], v[tri[1]], v[tri[2]] );
}

/** @brief A crown part of a species. */
struct Puff
{
    Vector3 m_at;       ///< its middle
    Vector3 m_radius;   ///< its radii
    float   m_shade;    ///< level of the key colour
};

/**
 * @brief Builds the far copy of one street tree (the close one is roundStreetTree()'s).
 * @param[in] species  which
 * @param[in] variant  0 to 2: its own lumps, a little bigger or smaller
 * @return its mesh
 */
MeshBuilder buildTree( TreeE species, int variant )
{
    MeshBuilder       m;
    const float       s = 0.9f + 0.1f * static_cast<float>( variant );
    Color             bark = { 98, 76, 58, 255 };
    float             trunk = 3.4f, girth = 0.17f;
    std::vector<Puff> puffs;
    switch ( species )
    {
    case TreeE::PLANE:
        bark = { 168, 160, 134, 255 };
        trunk = 4.4f, girth = 0.24f;
        puffs = { { { 0, 6.2f, 0 }, { 2.7f, 2.0f, 2.7f }, 0.92f },
                  { { 0.6f, 7.4f, 0.9f }, { 1.9f, 1.5f, 1.9f }, 1.0f },
                  { { -0.7f, 5.4f, -1.3f }, { 1.7f, 1.3f, 1.7f }, 0.82f } };
        break;
    case TreeE::LINDEN:
        trunk = 2.9f;
        puffs = { { { 0, 5.4f, 0 }, { 1.7f, 2.6f, 1.7f }, 0.92f },
                  { { 0.1f, 7.4f, 0.1f }, { 1.1f, 1.6f, 1.1f }, 1.0f },
                  { { -0.3f, 3.9f, -0.5f }, { 1.6f, 1.2f, 1.6f }, 0.8f } };
        break;
    case TreeE::CHERRY:
        bark = { 92, 60, 52, 255 };
        trunk = 2.6f;
        puffs = { { { -0.2f, 4.0f, -1.0f }, { 1.9f, 1.3f, 1.8f }, 0.92f },
                  { { 0.3f, 4.3f, 1.1f }, { 1.8f, 1.3f, 1.7f }, 1.0f },
                  { { 0, 5.1f, 0 }, { 1.6f, 1.1f, 1.6f }, 1.0f } };
        break;
    case TreeE::GINKGO:
        bark = { 128, 114, 94, 255 };
        trunk = 3.0f;
        puffs = { { { 0, 4.3f, 0 }, { 1.6f, 1.6f, 1.6f }, 0.88f },
                  { { 0.2f, 5.9f, 0.1f }, { 1.3f, 1.6f, 1.3f }, 0.96f },
                  { { -0.1f, 7.4f, 0 }, { 0.85f, 1.3f, 0.85f }, 1.0f } };
        break;
    case TreeE::BANYAN:
        bark = { 132, 112, 90, 255 };
        trunk = 3.2f, girth = 0.36f;
        puffs = { { { 0, 5.4f, 0 }, { 3.0f, 1.6f, 3.0f }, 0.9f },
                  { { 0.4f, 6.4f, 1.0f }, { 2.0f, 1.3f, 2.0f }, 1.0f },
                  { { -0.5f, 5.0f, -2.0f }, { 1.9f, 1.2f, 1.9f }, 0.82f },
                  { { 0.2f, 4.9f, 2.1f }, { 1.7f, 1.1f, 1.7f }, 0.8f } };
        break;
    case TreeE::NEEM:
        trunk = 3.2f;
        puffs = { { { -0.4f, 4.9f, -0.9f }, { 1.7f, 1.2f, 1.7f }, 0.9f },
                  { { 0.5f, 5.5f, 0.9f }, { 1.6f, 1.2f, 1.6f }, 1.0f },
                  { { 0, 6.3f, -0.1f }, { 1.4f, 1.1f, 1.4f }, 0.96f } };
        break;
    case TreeE::JACARANDA:
        bark = { 110, 92, 76, 255 };
        trunk = 3.6f;
        puffs = { { { -1.0f, 6.0f, -0.5f }, { 1.5f, 1.7f, 1.5f }, 0.94f },
                  { { 1.0f, 6.6f, 0.7f }, { 1.5f, 1.8f, 1.5f }, 1.0f },
                  { { -0.6f, 5.1f, -1.4f }, { 1.6f, 1.0f, 1.6f }, 0.84f } };
        break;
    case TreeE::CITRUS:
        trunk = 1.7f, girth = 0.11f;
        puffs = { { { 0, 2.8f, 0 }, { 1.25f, 1.15f, 1.25f }, 0.92f },
                  { { 0.1f, 3.5f, 0.3f }, { 0.85f, 0.7f, 0.85f }, 1.0f },
                  { { -0.1f, 2.6f, -0.4f }, { 0.9f, 0.75f, 0.9f }, 0.84f } };
        break;
    case TreeE::CYPRESS:
        trunk = 1.0f, girth = 0.14f;
        puffs = { { { 0, 2.4f, 0 }, { 0.75f, 1.8f, 0.75f }, 0.8f },
                  { { 0, 4.3f, 0 }, { 0.65f, 1.9f, 0.65f }, 0.9f },
                  { { 0, 6.1f, 0 }, { 0.4f, 1.4f, 0.4f }, 1.0f } };
        break;
    case TreeE::FLAMETREE:
        trunk = 3.2f, girth = 0.24f;
        puffs = { { { 0, 4.9f, 0 }, { 3.0f, 0.85f, 3.0f }, 0.9f },
                  { { 0.3f, 5.6f, 0.2f }, { 2.0f, 0.7f, 2.0f }, 1.0f } };
        break;
    case TreeE::POPLAR:
        trunk = 2.4f;
        puffs = { { { 0, 4.8f, 0 }, { 1.0f, 2.8f, 1.0f }, 0.86f },
                  { { 0, 7.8f, 0 }, { 0.75f, 2.6f, 0.75f }, 1.0f } };
        break;
    case TreeE::WILLOW:
        bark = { 112, 98, 72, 255 };
        trunk = 3.0f, girth = 0.24f;
        puffs = { { { 0, 5.5f, 0 }, { 2.4f, 1.6f, 2.4f }, 1.0f },
                  { { 0, 3.9f, 0 }, { 2.3f, 1.4f, 2.3f }, 0.86f } };
        break;
    default:   // MAPLE
        trunk = 2.8f;
        puffs = { { { 0, 4.9f, 0 }, { 2.4f, 2.2f, 2.4f }, 0.92f },
                  { { 0.3f, 5.9f, 0.5f }, { 1.5f, 1.3f, 1.5f }, 1.0f },
                  { { -0.4f, 4.0f, -1.0f }, { 1.5f, 1.1f, 1.5f }, 0.82f } };
        break;
    }
    m.tube( Vector3{ 0, 0, 0 }, Vector3{ 0, trunk * s, 0 }, girth, 3, bark );
    const size_t first = m.vertexCount();
    for ( size_t i = 0; i < puffs.size() && i < 2; ++i )
    {
        const Puff &p = puffs[i];
        crownBlob( m, Vector3Scale( p.m_at, s ), Vector3Scale( p.m_radius, s * 1.15f ), p.m_shade,
                   static_cast<unsigned>( 3000 + static_cast<int>( species ) * 30 + variant * 7 + static_cast<int>( i ) ) );
    }
    m.smoothNormals( first, 180.0f );
    m.swayFrom( first, 2.5f, 8.0f, 0.1f );
    return m;
}

/**
 * @brief The species of data/flora.txt whose boughs stand for a street tree in winter.
 * @param[in] species  the street tree
 * @param[in] month    0..11
 * @param[in] place    where
 * @return its number, or -1 where the tree keeps its leaves or blossoms
 */
int bareSpecies( TreeE species, int month, const BiomeDef &place )
{
    int found = -1;
    if ( static_cast<size_t>( species ) >= static_cast<size_t>( TreeE::COUNT ) )
        found = static_cast<int>( species ) - static_cast<int>( TreeE::COUNT );
    else
    {
        const char *name = species == TreeE::PLANE    ? "plane"
                           : species == TreeE::LINDEN ? "lime"
                           : species == TreeE::GINKGO ? "ginkgo"
                           : species == TreeE::MAPLE  ? "sugar maple"
                           : species == TreeE::CHERRY ? "cherry"
                           : species == TreeE::WILLOW ? "weeping willow"
                           : species == TreeE::POPLAR ? "poplar"
                                                      : nullptr;
        if ( name ) found = floraByName( name );
    }
    if ( found < 0 ) return -1;
    const FloraSpecies &s = floraSpecies()[static_cast<size_t>( found )];
    return s.m_evergreen || floraBlooms( s, month, place ) ? -1 : found;
}

/**
 * @brief A thin flat ribbon standing on edge between two points: a cable.
 * @param[in,out] m     the mesh
 * @param[in]     a     one end
 * @param[in]     b     the other
 * @param[in]     wide  its thickness
 */
void cable( MeshBuilder &m, Vector3 a, Vector3 b, float wide )
{
    m.quad( a, b, Vector3{ b.x, b.y + wide, b.z }, Vector3{ a.x, a.y + wide, a.z }, Color{ 28, 28, 32, 255 } );
}

/**
 * @brief How much of a group of furniture a driver sees.
 * @param[in] group   the group
 * @param[in] models  the props
 * @return its height times its breadth, all pieces together (square metres)
 */
float furnitureSeen( const FurnitureGroup &group, const Models &models )
{
    float seen = 0.0f;
    for ( int shape : group.m_shapes )
    {
        Vector3 lo, hi;
        if ( models.prop( PropKindE::LANDMARK, static_cast<uint64_t>( shape ) ).bounds( lo, hi ) )
            seen += std::max( hi.y, 0.0f ) * 0.5f * ( hi.x - lo.x + hi.z - lo.z );
    }
    return seen;
}

/**
 * @brief Which group of furniture stands on a segment's side. What a place has of its own (a stall, a kiosk) would be lost
 *        among bins and posts at speed: of two drawn, the clearly larger one mostly stands there.
 * @param[in] site    the side
 * @param[in] style   the place's look
 * @param[in] models  the props
 * @param[in] j       the segment
 * @return the group that stands there, or nullptr
 */
const FurnitureGroup *groupAt( const StreetSite &site, const StreetStyle &style, const Models &models, long j )
{
    if ( style.m_furniture.empty() || j % FurnitureStep != ( site.m_side > 0.0f ? 2 : 1 ) ) return nullptr;
    const uint64_t h = hash64( site.m_seed + 911 + static_cast<uint64_t>( j ) * 2 + ( site.m_side > 0.0f ) );
    if ( h % 100 >= 85 ) return nullptr;
    const FurnitureGroup *one = &style.furniture( h >> 8 ), *other = &style.furniture( h >> 24 );
    if ( one == other || ( h >> 44 ) % 100 >= 65 ) return one;
    return furnitureSeen( *other, models ) > 1.3f * furnitureSeen( *one, models ) ? other : one;
}

/**
 * @brief The cables, their poles and the wires over the road of one segment's side.
 * @param[in]     site      the side
 * @param[in]     wires     Wires* bits
 * @param[in,out] m         the near mesh
 * @param[in,out] colliders the poles
 */
void bakeWires( const StreetSite &site, uint8_t wires, MeshBuilder &m, std::vector<Collider> &colliders )
{
    const long  j = site.m_j, step = j % PoleSpan, pole = j - step;
    const float side = site.m_side;
    if ( !site.m_street || !site.m_streetAt( pole ) || !site.m_streetAt( pole + PoleSpan ) ) return;
    const float u0 = static_cast<float>( step ) / PoleSpan, u1 = static_cast<float>( step + 1 ) / PoleSpan;
    const float sag0 = 4.0f * u0 * ( 1.0f - u0 ), sag1 = 4.0f * u1 * ( 1.0f - u1 );
    const float l = side * ( site.m_edge + 0.35f );
    const uint64_t h = hash64( site.m_seed + 4211 + static_cast<uint64_t>( pole ) * 2 + ( side > 0.0f ) );
    const bool  tangle = wires & WiresTangle, tidy = wires & WiresTidy, tram = wires & WiresTram;
    // Bundles hang on both sides where they are thick, else on one.
    const bool  lines = ( wires & ( WiresTangle | WiresTidy | WiresLoose ) ) && ( tangle || side > 0.0f );
    const bool  steel = tram && !lines;
    if ( step == 0 && ( lines || tram ) )
    {
        const Vector3 foot = site.m_ground( 0.0f, l, 0.0f );
        const float   top = steel ? 6.6f : 9.0f;
        m.cylinder( foot, steel ? 0.11f : 0.17f, steel ? 0.08f : 0.12f, top, 6,
                    steel ? Color{ 90, 96, 104, 255 } : Color{ 164, 160, 150, 255 } );
        colliders.push_back( { static_cast<double>( j ) * SegmentLength, l, 0.25f, true } );
        if ( lines )
        {
            const Vector3 across = headingRight( site.m_heading );
            auto          arm = [&]( float y, float half )
            {
                const Vector3 c = { foot.x, foot.y + y, foot.z };
                m.tube( Vector3Add( c, Vector3Scale( across, -half ) ), Vector3Add( c, Vector3Scale( across, half ) ), 0.05f, 3,
                        Color{ 80, 76, 70, 255 } );
            };
            arm( 8.7f, 0.7f );
            arm( 7.9f, 0.5f );
            if ( side > 0.0f ? tidy || h % 3 == 0 : tidy )   // a transformer
            {
                const Vector3 at = Vector3Add( Vector3{ foot.x, foot.y + 6.5f, foot.z }, Vector3Scale( across, side * 0.36f ) );
                m.cylinder( at, 0.3f, 0.3f, 0.85f, 8, Color{ 150, 156, 160, 255 } );
                m.cylinder( Vector3{ at.x, at.y + 0.85f, at.z }, 0.1f, 0.06f, 0.16f, 4, Color{ 80, 84, 90, 255 } );
            }
            if ( side > 0.0f && ( tangle || ( !tidy && h % 2 ) ) )   // coils of spare cable and a knot of loose ends
                for ( int c = 0; c < ( tangle ? 2 : 1 ); ++c )
                {
                    const float   y = 6.0f + 0.7f * static_cast<float>( c ), r = 0.34f + 0.08f * static_cast<float>( ( h >> c ) % 3 );
                    const Vector3 o = { foot.x, foot.y + y, foot.z }, f = headingForward( site.m_heading );
                    for ( int k = 0; k < 8; ++k )
                    {
                        const float a = Tau * static_cast<float>( k ) / 8.0f, b = Tau * static_cast<float>( k + 1 ) / 8.0f;
                        cable( m, Vector3Add( o, Vector3{ f.x * r * std::cos( a ), r * std::sin( a ), f.z * r * std::cos( a ) } ),
                               Vector3Add( o, Vector3{ f.x * r * std::cos( b ), r * std::sin( b ), f.z * r * std::cos( b ) } ), 0.05f );
                    }
                }
            if ( site.m_pave > 0.0f )   // drops to the houses
                for ( int k = 0; k < ( tangle ? 3 : 1 ); ++k )
                {
                    const float t = 0.3f + 1.2f * static_cast<float>( k );
                    cable( m, Vector3{ foot.x, foot.y + 7.4f - 0.3f * static_cast<float>( k ), foot.z },
                           site.m_ground( t * 0.5f, side * ( site.m_edge + site.m_pave ), 4.3f + static_cast<float>( ( h >> k ) % 4 ) * 0.3f ),
                           0.03f );
                }
        }
    }
    if ( lines )
    {
        const int n = tangle ? ( side > 0.0f ? 9 : 4 ) : tidy ? 4 : 5;
        for ( int c = 0; c < n; ++c )
        {
            // Each cable keeps its place across a span and sags its own way; neat ones run level and parallel.
            const uint64_t hc = hash64( h + 31u * static_cast<uint64_t>( c ) );
            const float    y = tidy ? 8.75f - 0.35f * static_cast<float>( c ) : 6.6f + 2.2f * static_cast<float>( hc % 100 ) / 100.0f;
            const float    x = tidy ? ( c % 2 ? 0.45f : -0.45f ) : -0.4f + 0.8f * static_cast<float>( ( hc >> 8 ) % 100 ) / 100.0f;
            const float    sag = tidy ? 0.25f : 0.2f + ( tangle ? 1.0f : 0.6f ) * static_cast<float>( ( hc >> 16 ) % 100 ) / 100.0f;
            const float    wide = tidy ? 0.03f : c < 3 && tangle ? 0.11f : 0.04f;
            cable( m, site.m_ground( 0.0f, l + side * x, y - sag * sag0 ), site.m_ground( 1.0f, l + side * x, y - sag * sag1 ), wide );
        }
        if ( tangle && side > 0.0f && ( step == 0 || step == PoleSpan - 1 ) )   // loose loops beside the pole
            for ( int c = 0; c < 4; ++c )
            {
                const uint64_t hc = hash64( h + 977u + static_cast<uint64_t>( c + step ) );
                const float    a = 6.0f + static_cast<float>( hc % 24 ) * 0.1f, b = 6.0f + static_cast<float>( ( hc >> 8 ) % 24 ) * 0.1f;
                cable( m, site.m_ground( 0.0f, l - 0.2f, a ), site.m_ground( 0.5f, l + 0.3f, b - 0.6f ), 0.035f );
                cable( m, site.m_ground( 0.5f, l + 0.3f, b - 0.6f ), site.m_ground( 1.0f, l, b ), 0.035f );
            }
    }
    if ( tram )
    {
        // A contact wire over each direction, and every span a wire across the road that holds them.
        const float x = side * site.m_hw * 0.45f;
        cable( m, site.m_ground( 0.0f, x, 5.8f ), site.m_ground( 1.0f, x, 5.8f ), 0.025f );
        if ( step == 0 ) cable( m, site.m_ground( 0.0f, l, 6.45f ), site.m_ground( 0.0f, 0.0f, 6.0f ), 0.02f );
    }
}

/**
 * @brief The tree of one segment's side, if one stands there.
 * @param[in]     site      the side
 * @param[in]     style     the place's look
 * @param[in]     models    the props
 * @param[in,out] near      the near mesh
 * @param[in,out] far       the far mesh
 * @param[in,out] colliders its trunk
 */
void bakeTree( const StreetSite &site, const StreetStyle &style, const Models &models, MeshBuilder &near, MeshBuilder &far,
               std::vector<Collider> &colliders )
{
    const long j = site.m_j;
    if ( style.m_trees.empty() || j % TreeStep != ( site.m_side > 0.0f ? 1 : 3 ) ) return;
    if ( site.m_pave < 1.8f || site.m_reserved || site.m_lampAt( j ) || site.m_lampAt( j + 1 ) ) return;
    for ( long d = -1; d <= 1; ++d )
    {
        if ( site.m_crossingAt( j + d ) ) return;
        // Not through a bus shelter, a column or a kiosk next to it.
        if ( const FurnitureGroup *g = groupAt( site, style, models, j + d ) )
            for ( int shape : g->m_shapes )
            {
                Vector3 lo, hi;
                if ( models.prop( PropKindE::LANDMARK, static_cast<uint64_t>( shape ) ).bounds( lo, hi ) && hi.y > 2.0f ) return;
            }
    }
    const uint64_t h = hash64( site.m_seed + 733 + static_cast<uint64_t>( j ) * 2 + ( site.m_side > 0.0f ) );
    const float    l = site.m_side * ( site.m_edge + 0.75f ), t = 0.4f + 0.2f * static_cast<float>( h % 100 ) / 100.0f;
    const float    yaw = static_cast<float>( ( h >> 12 ) % 628 ) * 0.01f;
    const float    bright = 0.9f + 0.2f * static_cast<float>( ( h >> 24 ) % 100 ) / 100.0f;
    const TreeE    species = style.tree( h >> 32 );
    const Vector3  foot = site.m_ground( t, l, -0.04f );
    // The pit: bare earth in the paving.
    near.quad( site.m_ground( t - 0.11f, l - 0.55f, 0.025f ), site.m_ground( t - 0.11f, l + 0.55f, 0.025f ),
               site.m_ground( t + 0.11f, l + 0.55f, 0.025f ), site.m_ground( t + 0.11f, l - 0.55f, 0.025f ),
               Color{ 84, 66, 50, 255 } );
    SeasonLook   look = site.m_season;
    const size_t first = near.vertexCount();
    if ( species == TreeE::PALM )
    {
        look.m_autumn = look.m_bare = look.m_spring = 0.0f;
        const uint64_t v = h >> 40;
        near.append( models.propRound( PropKindE::PALM, v ), foot, yaw, 0.85f, bright, models.keys( PropKindE::PALM ), &look );
        far.append( models.propFar( PropKindE::PALM, v ), foot, yaw, 0.85f, bright, models.keys( PropKindE::PALM ), &look );
    }
    else
    {
        appendStreetTree( near, far, species, h, site.m_month, *site.m_rule, look, foot, yaw, 1.0f, bright );
    }
    if ( site.m_festive && site.m_festival ) site.m_festive->tree( *site.m_festival, near, first, foot );
    colliders.push_back( { ( static_cast<double>( j ) + t ) * SegmentLength, l, 0.25f, true } );
}

/**
 * @brief The furniture of one segment's side: the pieces of a group one behind the other along the kerb.
 * @param[in]     site      the side
 * @param[in]     style     the place's look
 * @param[in]     models    the props
 * @param[in,out] near      the near mesh
 * @param[in,out] colliders what is solid
 */
void bakeFurniture( const StreetSite &site, const StreetStyle &style, const Models &models, MeshBuilder &near,
                    std::vector<Collider> &colliders )
{
    const long            j = site.m_j;
    const FurnitureGroup *g = groupAt( site, style, models, j );
    if ( !g || site.m_pave <= 0.0f || site.m_reserved || site.m_crossingAt( j ) ) return;
    const uint64_t h = hash64( site.m_seed + 1319 + static_cast<uint64_t>( j ) * 2 + ( site.m_side > 0.0f ) );
    float          length = 0.0f;
    for ( int shape : g->m_shapes )
    {
        Vector3 lo, hi;
        if ( models.prop( PropKindE::LANDMARK, static_cast<uint64_t>( shape ) ).bounds( lo, hi ) ) length += hi.z - lo.z + 0.25f;
    }
    // A tree stands in the middle of its segment and a lamp at the start of its own: the group moves on past the tree, and
    // only a short one stands next to a lamp.
    const bool tree = !style.m_trees.empty() && j % TreeStep == ( site.m_side > 0.0f ? 1 : 3 );
    if ( length > ( tree ? 3.4f : 4.4f ) && ( site.m_lampAt( j ) || site.m_lampAt( j + 1 ) || tree ) ) return;
    if ( tree && ( site.m_lampAt( j + 1 ) || site.m_crossingAt( j + 1 ) || !site.m_streetAt( j + 1 ) ) ) return;
    float       along = ( tree ? SegmentLength * 0.5f : 0.0f ) - length * 0.5f;
    const float yaw = site.m_heading + ( site.m_side < 0.0f ? Tau * 0.5f : 0.0f );
    SeasonLook  look;
    look.m_winter = site.m_season.m_winter;
    for ( int shape : g->m_shapes )
    {
        const MeshBuilder &piece = models.prop( PropKindE::LANDMARK, static_cast<uint64_t>( shape ) );
        Vector3            lo, hi;
        if ( !piece.bounds( lo, hi ) ) continue;
        const float long_ = hi.z - lo.z, deep = std::max( -lo.x, hi.x );
        const float t = 0.5f + ( along + long_ * 0.5f ) / SegmentLength;
        along += long_ + 0.25f;
        // At the kerb, and people must still get past.
        const float in = std::max( 0.6f, deep + 0.1f );
        if ( in + deep > site.m_pave - 0.7f ) continue;
        const float l = site.m_side * ( site.m_edge + in );
        Color       keys[3] = {};
        const Color *defaults = models.keys( PropKindE::LANDMARK );
        if ( defaults ) std::copy( defaults, defaults + 3, keys );
        static const Color paints[4] = { { 232, 234, 236, 255 }, { 200, 44, 40, 255 }, { 40, 92, 176, 255 }, { 232, 234, 236, 255 } };
        keys[0] = paints[( h >> 8 ) % 4];
        near.append( piece, site.m_ground( t, l, -0.02f ), yaw, 1.0f, 1.0f, keys, &look );
        // What is waist high turns the car away, the rest only slows it.
        const bool low = hi.y < 1.0f;
        colliders.push_back( { ( static_cast<double>( j ) + t ) * SegmentLength, l,
                               clampf( std::max( deep, long_ * 0.5f ), 0.2f, 1.0f ), !low, low } );
    }
}

}   // namespace

Color streetLeaf( TreeE species, SeasonLook &look, uint64_t hash, int month, const BiomeDef &place )
{
    if ( static_cast<size_t>( species ) >= static_cast<size_t>( TreeE::COUNT ) )
    {
        Color keys[3] = {};
        floraColours( floraSpecies()[static_cast<size_t>( species ) - static_cast<size_t>( TreeE::COUNT )], month, place, look,
                      static_cast<float>( hash % 100 ) / 100.0f, keys );
        return keys[0];
    }
    static const Color greens[static_cast<size_t>( TreeE::COUNT )] = {
        { 124, 148, 72, 255 }, { 62, 120, 50, 255 }, { 84, 140, 66, 255 },  { 120, 160, 58, 255 },
        { 70, 130, 60, 255 },  { 54, 116, 50, 255 }, { 98, 150, 58, 255 },  { 84, 134, 70, 255 },
        { 52, 112, 48, 255 },  { 42, 80, 48, 255 },  { 98, 156, 44, 255 },  { 86, 132, 52, 255 },
        { 86, 134, 60, 255 },  { 154, 178, 80, 255 }
    };
    // The cherry, the jacaranda and the flame tree blossom in the months of their species (data/flora.txt), six months on
    // south of the equator.
    static const int cherry = floraByName( "cherry" ), jacaranda = floraByName( "jacaranda" ), flame = floraByName( "flame tree" );
    auto             blooms = [&]( int s ) { return s >= 0 && floraBlooms( floraSpecies()[static_cast<size_t>( s )], month, place ); };
    Color            c = greens[static_cast<size_t>( species )];
    const bool       autumn = look.m_autumn > 0.3f;
    if ( species == TreeE::CHERRY && blooms( cherry ) )
        c = hash % 5 == 0 ? Color{ 248, 236, 236, 255 } : Color{ 246, 180, 206, 255 }, look.m_bare = 0.0f;
    else if ( species == TreeE::JACARANDA && blooms( jacaranda ) )
        c = { 140, 116, 224, 255 }, look.m_bare = look.m_autumn = 0.0f;
    else if ( species == TreeE::GINKGO && autumn )
        c = { 238, 196, 36, 255 }, look.m_autumn = 0.0f;
    else if ( species == TreeE::MAPLE && autumn )
        c = { 196, 66, 36, 255 }, look.m_autumn = 0.0f;
    else if ( species == TreeE::FLAMETREE && blooms( flame ) )
        c = { 214, 78, 38, 255 }, look.m_bare = look.m_autumn = 0.0f;
    look.m_spring = 0.0f;
    if ( species == TreeE::CYPRESS || species == TreeE::CITRUS || species == TreeE::NEEM || species == TreeE::BANYAN )
        look.m_autumn = look.m_bare = 0.0f;
    return c;
}

void appendStreetTree( MeshBuilder &near, MeshBuilder &far, TreeE species, uint64_t h, int month, const BiomeDef &place,
                       SeasonLook look, Vector3 foot, float yaw, float scale, float bright )
{
    const int   variant = static_cast<int>( ( h >> 40 ) % 3 );
    const float pick = static_cast<float>( ( h >> 44 ) % 100 ) / 100.0f;
    Color       keys[3] = { {}, { 244, 150, 30, 255 }, { 255, 255, 255, 255 } };
    const bool  winter = look.m_bare > 0.5f;
    if ( species >= TreeE::COUNT )
        floraColours( floraSpecies()[static_cast<size_t>( species ) - static_cast<size_t>( TreeE::COUNT )], month, place, look, pick,
                      keys );
    else
        keys[0] = streetLeaf( species, look, h >> 16, month, place );
    // A deciduous tree of winter stands bare: boughs and twigs, no crown.
    const int bare = winter ? bareSpecies( species, month, place ) : -1;
    if ( bare >= 0 )
    {
        SeasonLook snowOn{};
        snowOn.m_winter = look.m_winter;
        const float size = scale * std::min( 1.0f, 8.0f / floraSpecies()[static_cast<size_t>( bare )].m_height );
        near.append( floraBare( bare, variant, FloraLodE::NEAR ), foot, yaw, size, bright, nullptr, &snowOn, pick );
        far.append( floraBare( bare, variant, FloraLodE::FAR ), foot, yaw, size, bright, nullptr, &snowOn, pick );
    }
    else
    {
        near.append( streetTree( species, variant, false ), foot, yaw, scale, bright, keys, &look, pick );
        far.append( streetTree( species, variant, true ), foot, yaw, scale, bright, keys, &look, pick );
    }
}

namespace
{

/** @return the flora's species as street trees: two variants, near and far */
PerSpecies &drawnTrees()
{
    static PerSpecies meshes( floraSpecies().size(), 4 );
    return meshes;
}

const MeshBuilder              *g_treesKept = nullptr;   ///< and the others
size_t                          g_treesCount = 0;        ///< how many

}   // namespace

void streetTreeMemory( MemTally &t )
{
    drawnTrees().built( [&]( const MeshBuilder &m ) { t.cpu( "street trees", m ); } );
    for ( size_t i = 0; i < g_treesCount; ++i ) t.cpu( "street trees", g_treesKept[i] );
}

const MeshBuilder &streetTree( TreeE species, int variant, bool far )
{
    constexpr size_t Species = static_cast<size_t>( TreeE::COUNT );
    if ( static_cast<size_t>( species ) >= Species )
    {   // A species of data/flora.txt, drawn in where its crown would hang over the road.
        const size_t s = static_cast<size_t>( species ) - Species;
        return drawnTrees().get( s,
                                 [&]( MeshBuilder *out )
                                 {
                                     for ( int v = 0; v < 2; ++v )
                                         for ( FloraLodE lod : { FloraLodE::NEAR, FloraLodE::FAR } )
                                         {
                                             MeshBuilder &m = out[v * 2 + ( lod == FloraLodE::FAR ? 1 : 0 )];
                                             m = floraMesh( static_cast<int>( s ), v, lod );
                                             Vector3 lo{}, hi{};
                                             if ( m.bounds( lo, hi ) )
                                             {
                                                 const float reach = std::max( { -lo.x, hi.x, -lo.z, hi.z } );
                                                 if ( reach > 3.7f ) m.narrow( 3.7f / reach );
                                             }
                                         }
                                 } )[static_cast<size_t>( variant & 1 ) * 2 + far];
    }
    static const auto trees = []
    {
        std::array<MeshBuilder, Species * 6> out;
        for ( size_t s = 0; s < Species; ++s )
            for ( int v = 0; v < 3; ++v )
            {
                MeshBuilder &near = out[s * 6 + static_cast<size_t>( v * 2 )], &far = out[s * 6 + static_cast<size_t>( v * 2 + 1 )];
                near = roundStreetTree( static_cast<TreeE>( s ), v );
                far = buildTree( static_cast<TreeE>( s ), v );
                near.snowsOver();
                far.snowsOver();
                far.likenTo( near );
            }
        return out;
    }();
    g_treesKept = trees.data();
    g_treesCount = trees.size();
    return trees[static_cast<size_t>( species ) * 6 + static_cast<size_t>( std::clamp( variant, 0, 2 ) * 2 + far )];
}

void bakeStreetLamp( const StreetSite &site, const Models &models, uint8_t tone, MeshBuilder &props,
                     std::vector<Collider> &colliders )
{
    static const Color glow[3] = { { 255, 226, 170, 255 }, { 255, 150, 50, 255 }, { 214, 230, 255, 255 } };
    const size_t       light = std::min<size_t>( tone, 2 );
    const StreetStyle &style = streetStyle( *site.m_rule );
    const double       s = static_cast<double>( site.m_j ) * SegmentLength;
    const float        l = site.m_side * ( site.m_hw + RumbleWidth + 1.0f );
    if ( site.m_rule->m_road == RoadE::MOTORWAY )
    {
        // A motorway's masts stand in the barrier between the carriageways, an arm over either (put up by the right
        // side; no town's lanterns out here, and none before the barrier begins).
        if ( site.m_side < 0.0f || !site.m_median ) return;
        const Color steel = { 148, 154, 160, 255 };
        props.cylinder( site.m_ground( 0.0f, 0.0f, 0.0f ), 0.15f, 0.08f, 11.0f, 6, steel );
        for ( float x : { -1.0f, 1.0f } )
        {
            const Vector3 tip = site.m_ground( 0.0f, x * 2.6f, 11.35f );
            props.tube( site.m_ground( 0.0f, 0.0f, 10.9f ), tip, 0.05f, 4, steel );
            props.cylinder( Vector3{ tip.x, tip.y - 0.1f, tip.z }, 0.34f, 0.26f, 0.16f, 6, steel );
            props.cylinder( Vector3{ tip.x, tip.y - 0.26f, tip.z }, 0.24f, 0.32f, 0.17f, 6, glow[light], Mat{ 1.0f, 0.0f } );
        }
        return;
    }
    if ( style.m_hung )
    {
        // One lantern over the middle of the road, its wire from a post on either side (put up by the right one).
        if ( site.m_side < 0.0f ) return;
        const Color   steel = { 70, 76, 84, 255 };
        const Vector3 mid = site.m_ground( 0.0f, 0.0f, 7.0f );
        for ( float x : { -l, l } )
        {
            props.cylinder( site.m_ground( 0.0f, x, 0.0f ), 0.13f, 0.09f, 7.9f, 6, steel );
            colliders.push_back( { s, x, 0.3f } );
            const Vector3 top = site.m_ground( 0.0f, x, 7.8f );
            Vector3       a = top;
            for ( int k = 1; k <= 4; ++k )
            {
                const float u = static_cast<float>( k ) / 4.0f;
                Vector3     b = Vector3Lerp( top, mid, u );
                b.y -= 0.8f * u * ( 1.0f - u );
                cable( props, a, b, 0.03f );
                a = b;
            }
        }
        props.cylinder( Vector3{ mid.x, mid.y - 0.12f, mid.z }, 0.42f, 0.08f, 0.2f, 8, Color{ 40, 52, 48, 255 } );
        props.cylinder( Vector3{ mid.x, mid.y - 0.4f, mid.z }, 0.2f, 0.32f, 0.28f, 8, glow[light], Mat{ 1.0f, 0.0f } );
        return;
    }
    const float yaw = site.m_heading + ( site.m_side < 0.0f ? Tau * 0.5f : 0.0f );
    if ( style.m_lamp < 0 )
        // The plain lamp's arm lies along its +z.
        props.append( models.m_lamp[light], site.m_ground( 0.0f, l, 0.0f ),
                      site.m_heading + ( site.m_side > 0.0f ? -0.25f : 0.25f ) * Tau, 1.0f );
    else
    {
        Color        keys[3] = {};
        const Color *defaults = models.keys( PropKindE::LANDMARK );
        if ( defaults ) std::copy( defaults, defaults + 3, keys );
        keys[2] = glow[light];
        props.append( models.prop( PropKindE::LANDMARK, static_cast<uint64_t>( style.m_lamp ) ), site.m_ground( 0.0f, l, 0.0f ),
                      yaw, 1.0f, 1.0f, keys );
    }
    colliders.push_back( { s, l, 0.35f } );
}

void bakeStreet( const StreetSite &site, const Models &models, MeshBuilder &near, MeshBuilder &far,
                 std::vector<Collider> &colliders )
{
    const StreetStyle &style = streetStyle( *site.m_rule );
    if ( style.m_wires ) bakeWires( site, style.m_wires, near, colliders );
    if ( !site.m_street ) return;
    bakeTree( site, style, models, near, far, colliders );
    bakeFurniture( site, style, models, near, colliders );
}

}   // namespace sunstreak
