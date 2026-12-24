/**
 * @file Trees.cpp
 * @brief The close-by meshes of the trees, palms and bushes.
 * @author Rene Weller
 */
#include "Trees.h"

#include "MathUtil.h"
#include "Rng.h"

#include <raymath.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace sunstreak
{
namespace
{

/** @brief What leaves or wood are painted with: a colour, or a level of key colour A. */
struct Paint
{
    Color m_base = { 70, 120, 50, 255 };   ///< the colour (unused when keyed)
    bool  m_key = false;                   ///< key colour A instead

    /**
     * @brief A shade of the paint. A dark green (a conifer's) stays dark enough that the season never takes it for a leaf.
     * @param[in] k  1 as it is
     * @return the colour
     */
    Color at( float k ) const
    {
        if ( m_key ) return keyA( clampf( k, 0.05f, 1.0f ) );
        if ( m_base.g < 112 && m_base.r < 72 )
            k = std::min( { k, 111.0f / std::max( 1.0f, static_cast<float>( m_base.g ) ),
                            71.0f / std::max( 1.0f, static_cast<float>( m_base.r ) ) } );
        auto c = [&]( unsigned char v ) { return static_cast<unsigned char>( clampf( static_cast<float>( v ) * k, 2.0f, 255.0f ) ); };
        return Color{ c( m_base.r ), c( m_base.g ), c( m_base.b ), 255 };
    }
};

/** @brief One ball of leaves of a crown. */
struct Lump
{
    Vector3 m_at;              ///< its middle
    Vector3 m_radius;          ///< its radii
    float   m_shade = 1.0f;    ///< brightness
};

/** @brief The whole crown, for the light that runs round it and the dark inside. */
struct Crown
{
    Vector3 m_centre{};               ///< its middle
    Vector3 m_radius{ 1, 1, 1 };      ///< its radii
};

/**
 * @brief The box round the lumps as a crown.
 * @param[in] lumps  the crown's parts
 * @return the crown
 */
Crown crownOf( const std::vector<Lump> &lumps )
{
    Vector3 lo = { 1e9f, 1e9f, 1e9f }, hi = { -1e9f, -1e9f, -1e9f };
    for ( const Lump &l : lumps )
    {
        lo = Vector3Min( lo, Vector3Subtract( l.m_at, l.m_radius ) );
        hi = Vector3Max( hi, Vector3Add( l.m_at, l.m_radius ) );
    }
    return Crown{ Vector3Scale( Vector3Add( lo, hi ), 0.5f ), Vector3Scale( Vector3Subtract( hi, lo ), 0.5f ) };
}

/**
 * @brief The normal the light sees at a point of a lump: that of the smooth ball, bent a little to the whole crown's.
 * @param[in] dir    direction from the lump's middle (unit)
 * @param[in] p      the point
 * @param[in] lump   the lump
 * @param[in] crown  the crown
 * @return the normal
 */
Vector3 leafNormal( Vector3 dir, Vector3 p, const Lump &lump, const Crown &crown )
{
    const Vector3 own = Vector3Normalize( { dir.x / lump.m_radius.x, dir.y / lump.m_radius.y, dir.z / lump.m_radius.z } );
    const Vector3 d = Vector3Subtract( p, crown.m_centre );
    const Vector3 all = Vector3Normalize( { d.x / crown.m_radius.x, d.y / crown.m_radius.y, d.z / crown.m_radius.z } );
    return Vector3Normalize( Vector3Lerp( own, all, 0.35f ) );
}

/**
 * @brief The brightness of a point of a crown: darker below and inside, lighter on top.
 * @param[in] p      the point
 * @param[in] crown  the crown
 * @return a factor around 1
 */
float leafLight( Vector3 p, const Crown &crown )
{
    const Vector3 d = Vector3Subtract( p, crown.m_centre );
    const Vector3 r = { d.x / crown.m_radius.x, d.y / crown.m_radius.y, d.z / crown.m_radius.z };
    const float   up = clampf( r.y, -1.0f, 1.0f ), out = clampf( Vector3Length( r ), 0.0f, 1.0f );
    return ( 0.86f + 0.2f * up ) * ( 0.76f + 0.26f * out );
}

/**
 * @brief A ball of leaves: a smooth form pushed in and out by noise, lit as the smooth form. 2 * sides * (rings - 1)
 *        triangles.
 * @param[in,out] m      the mesh
 * @param[in]     lump   where and how big
 * @param[in]     crown  the whole crown
 * @param[in]     paint  the leaves
 * @param[in]     seed   its noise
 * @param[in]     sides  corners round about
 * @param[in]     rings  bands from top to bottom
 */
void ball( MeshBuilder &m, const Lump &lump, const Crown &crown, const Paint &paint, unsigned seed, int sides, int rings )
{
    struct Corner
    {
        Vector3 m_p, m_n;
        Color   m_c;
    };
    auto corner = [&]( int ring, int i )
    {
        const bool    pole = ring == 0 || ring == rings;
        const int     j = pole ? 0 : ( i % sides + sides ) % sides;
        const float   theta = PI * static_cast<float>( ring ) / static_cast<float>( rings );
        const float   phi = Tau * ( static_cast<float>( j ) + 0.5f * static_cast<float>( ring & 1 ) ) / static_cast<float>( sides );
        const Vector3 dir = { std::sin( theta ) * std::cos( phi ), std::cos( theta ), std::sin( theta ) * std::sin( phi ) };
        const float   h = hashFloat( seed, static_cast<uint64_t>( ring * 61 + j ) );
        const float   k = 0.83f + 0.34f * h;
        Vector3       p = { lump.m_at.x + dir.x * lump.m_radius.x * k, lump.m_at.y + dir.y * lump.m_radius.y * k,
                            lump.m_at.z + dir.z * lump.m_radius.z * k };
        p.y = std::max( p.y, 0.0f );
        const float light = lump.m_shade * leafLight( p, crown ) * ( 0.88f + 0.24f * h );
        return Corner{ p, leafNormal( dir, p, lump, crown ), paint.at( light ) };
    };
    auto face = [&]( const Corner &a, const Corner &b, const Corner &c )
    { m.triSmooth( a.m_p, b.m_p, c.m_p, a.m_n, b.m_n, c.m_n, a.m_c, b.m_c, c.m_c ); };
    for ( int ring = 0; ring < rings; ++ring )
        for ( int i = 0; i < sides; ++i )
        {
            if ( ring == 0 )
                face( corner( 0, 0 ), corner( 1, i ), corner( 1, i + 1 ) );
            else if ( ring == rings - 1 )
                face( corner( ring, i ), corner( ring, i + 1 ), corner( rings, 0 ) );
            else if ( ring & 1 )
            {   // This band's upper corners are half a step further round than the lower ones.
                face( corner( ring, i ), corner( ring, i + 1 ), corner( ring + 1, i + 1 ) );
                face( corner( ring, i ), corner( ring + 1, i + 1 ), corner( ring + 1, i ) );
            }
            else
            {
                face( corner( ring, i ), corner( ring, i + 1 ), corner( ring + 1, i ) );
                face( corner( ring, i + 1 ), corner( ring + 1, i + 1 ), corner( ring + 1, i ) );
            }
        }
}

/**
 * @brief Small sprigs of leaves standing out of the lumps, so that a crown's outline is not that of a ball. One
 *        triangle each.
 * @param[in,out] m      the mesh
 * @param[in]     lumps  the crown's parts
 * @param[in]     crown  the whole crown
 * @param[in]     paint  the leaves (or blossom)
 * @param[in]     count  how many
 * @param[in]     size   their length (m)
 * @param[in]     seed   where
 */
void tufts( MeshBuilder &m, const std::vector<Lump> &lumps, const Crown &crown, const Paint &paint, int count, float size,
            unsigned seed )
{
    if ( lumps.empty() || count <= 0 ) return;
    const int per = ( count + static_cast<int>( lumps.size() ) - 1 ) / static_cast<int>( lumps.size() );
    for ( int t = 0; t < count; ++t )
    {
        const Lump &lump = lumps[static_cast<size_t>( t ) % lumps.size()];
        const int   k = t / static_cast<int>( lumps.size() );
        const float h = hashFloat( seed, static_cast<uint64_t>( t ) ), h2 = hashFloat( seed + 1, static_cast<uint64_t>( t ) );
        // Spread evenly over the lump, then turned away from the middle of the crown where they would be hidden in it.
        const float y = 1.0f - 2.0f * ( static_cast<float>( k ) + 0.2f + 0.6f * h ) / static_cast<float>( per );
        const float r = std::sqrt( std::max( 0.0f, 1.0f - y * y ) ), phi = 2.39996f * static_cast<float>( k ) + Tau * h2;
        Vector3     dir = { r * std::cos( phi ), y, r * std::sin( phi ) };
        const Vector3 out = Vector3Subtract( lump.m_at, crown.m_centre );
        if ( Vector3Length( out ) > 0.3f && Vector3DotProduct( dir, out ) < 0.0f ) dir.x = -dir.x, dir.z = -dir.z;
        const Vector3 base = { lump.m_at.x + dir.x * lump.m_radius.x * 0.88f, lump.m_at.y + dir.y * lump.m_radius.y * 0.88f,
                               lump.m_at.z + dir.z * lump.m_radius.z * 0.88f };
        const Vector3 ref = std::abs( dir.y ) < 0.9f ? Vector3{ 0, 1, 0 } : Vector3{ 1, 0, 0 };
        Vector3       u = Vector3Normalize( Vector3CrossProduct( dir, ref ) );
        const Vector3 v = Vector3CrossProduct( dir, u );
        const float   turn = Tau * hashFloat( seed + 2, static_cast<uint64_t>( t ) );
        u = Vector3Add( Vector3Scale( u, std::cos( turn ) ), Vector3Scale( v, std::sin( turn ) ) );
        // Half standing out, half lying along the ball: its face looks out of the crown.
        const Vector3 along = Vector3CrossProduct( dir, u );
        const float   len = size * ( 0.75f + 0.5f * h );
        Vector3       tip = Vector3Add( base, Vector3Scale( Vector3Add( Vector3Scale( dir, 0.75f ), Vector3Scale( along, 0.65f ) ), len ) );
        tip.y = std::max( 0.02f, tip.y - size * 0.2f );
        const Vector3 side = Vector3Scale( u, size * 0.55f );
        const Vector3 n = leafNormal( dir, base, lump, crown );
        const float   light = lump.m_shade * leafLight( tip, crown );
        const Color   in = paint.at( light * 0.96f );
        Vector3 left = Vector3Subtract( base, side ), right = Vector3Add( base, side );
        left.y = std::max( 0.0f, left.y ), right.y = std::max( 0.0f, right.y );
        if ( Vector3DotProduct( Vector3CrossProduct( Vector3Subtract( right, left ), Vector3Subtract( tip, left ) ), dir ) < 0.0f )
            std::swap( left, right );
        m.triSmooth( left, right, tip, n, n, n, in, in, paint.at( light * ( 1.0f + 0.14f * h2 ) ) );
    }
}

/**
 * @brief A trunk or bough through some points, thinning, with round shading. 2 * sides triangles a piece.
 * @param[in,out] m       the mesh
 * @param[in]     pts     from the foot up
 * @param[in]     radius  at each point
 * @param[in]     sides   corners round about
 * @param[in]     bark    its colour
 * @param[in]     patch   a second colour of single faces (a mottled or ringed bark; the same: plain)
 * @param[in]     seed    where the patches are
 */
void stem( MeshBuilder &m, const std::vector<Vector3> &pts, const std::vector<float> &radius, int sides, Color bark, Color patch,
           unsigned seed )
{
    auto ringPoint = [&]( size_t k, int i, Vector3 &n )
    {
        const Vector3 along = Vector3Normalize( Vector3Subtract( pts[std::min( k + 1, pts.size() - 1 )], pts[k > 0 ? k - 1 : 0] ) );
        const Vector3 ref = std::abs( along.y ) < 0.9f ? Vector3{ 0, 1, 0 } : Vector3{ 1, 0, 0 };
        const Vector3 u = Vector3Normalize( Vector3CrossProduct( along, ref ) ), v = Vector3CrossProduct( along, u );
        const float   a = Tau * static_cast<float>( i % sides ) / static_cast<float>( sides );
        n = Vector3Add( Vector3Scale( u, std::cos( a ) ), Vector3Scale( v, std::sin( a ) ) );
        Vector3 p = Vector3Add( pts[k], Vector3Scale( n, radius[k] ) );
        p.y = std::max( p.y, 0.0f );   // a leaning foot stays on the ground
        return p;
    };
    for ( size_t k = 0; k + 1 < pts.size(); ++k )
        for ( int i = 0; i < sides; ++i )
        {
            Vector3       na, nb, nc, nd;
            const Vector3 a = ringPoint( k, i, na ), b = ringPoint( k, i + 1, nb ), c = ringPoint( k + 1, i + 1, nc ),
                          d = ringPoint( k + 1, i, nd );
            const Color   col = hashFloat( seed, k * 31u + static_cast<uint64_t>( i ) ) < 0.3f ? patch : bark;
            m.triN( a, b, c, na, nb, nc, col );
            m.triN( a, c, d, na, nc, nd, col );
        }
}

/** @brief How a tree with a crown of lumps is built. */
struct Broadleaf
{
    Color             m_bark = { 96, 70, 48, 255 };    ///< trunk
    Color             m_patch = { 96, 70, 48, 255 };   ///< patches of the bark
    float             m_trunk = 3.0f;                  ///< height of the trunk
    float             m_girth = 0.2f;                  ///< radius at the foot
    float             m_lean = 0.25f;                  ///< how far the top is off the foot
    int               m_boughs = 3;                    ///< limbs into the crown
    Paint             m_leaf;                          ///< the leaves
    std::vector<Lump> m_lumps;                         ///< the crown; the first is the biggest
    float             m_tuft = 0.45f;                  ///< length of the sprigs
    float             m_thin = 1.0f;                   ///< share of the triangles spent on sprigs
    unsigned          m_seed = 1;                      ///< its own shape
};

/**
 * @brief A trunk that bends a little, boughs into the crown and the crown.
 * @param[in,out] m       the mesh
 * @param[in]     tree    what it is like
 * @param[in]     budget  most triangles
 */
void broadleaf( MeshBuilder &m, const Broadleaf &tree, size_t budget )
{
    const size_t first = m.vertexCount();
    const float  t = tree.m_trunk, g = tree.m_girth;
    const float  turn = Tau * hashFloat( tree.m_seed, 99 );
    const Vector3 lean = { std::cos( turn ) * tree.m_lean, 0, std::sin( turn ) * tree.m_lean };
    const Vector3 top = { lean.x, t, lean.z };
    const Vector3 knee = { lean.x * 0.2f, t * 0.5f, lean.z * 0.2f };
    stem( m, { { 0, 0, 0 }, knee, top, Vector3Add( top, Vector3{ lean.x * 0.5f, t * 0.3f, lean.z * 0.5f } ) },
          { g * 1.15f, g * 0.85f, g * 0.7f, g * 0.3f }, budget > TreeBudget ? 7 : 6, tree.m_bark, tree.m_patch, tree.m_seed );
    for ( int i = 0; i < tree.m_boughs && !tree.m_lumps.empty(); ++i )
    {
        // Into the lumps beside the middle one; with only one, sideways out of it.
        const Lump &l = tree.m_lumps[tree.m_lumps.size() > 1 ? 1 + static_cast<size_t>( i ) % ( tree.m_lumps.size() - 1 ) : 0];
        const Vector3 end = { l.m_at.x * 0.8f, l.m_at.y, l.m_at.z * 0.8f };
        stem( m, { Vector3{ lean.x * 0.8f, t * 0.82f, lean.z * 0.8f }, end }, { g * 0.45f, g * 0.15f }, 4, tree.m_bark,
              tree.m_patch, tree.m_seed );
    }
    const Crown crown = crownOf( tree.m_lumps );
    for ( size_t i = 0; i < tree.m_lumps.size(); ++i )
    {
        const bool big = i == 0;
        ball( m, tree.m_lumps[i], crown, tree.m_leaf, tree.m_seed * 17 + static_cast<unsigned>( i ), big ? 8 : 7,
              big ? ( budget > TreeBudget ? 6 : 5 ) : 4 );
    }
    const size_t used = ( m.vertexCount() - first ) / 3;
    if ( used < budget )
        tufts( m, tree.m_lumps, crown, tree.m_leaf, static_cast<int>( static_cast<float>( budget - used ) * tree.m_thin ),
               tree.m_tuft, tree.m_seed + 5 );
}

/**
 * @brief The tiers of a conifer: each a cap with a ragged edge whose longer points hang. 3 * sides triangles a tier.
 * @param[in,out] m       the mesh
 * @param[in]     foot    the lowest edge's height
 * @param[in]     top     the tip
 * @param[in]     radius  of the lowest tier
 * @param[in]     tiers   how many
 * @param[in]     sides   points round the edge (even)
 * @param[in]     paint   the needles
 * @param[in]     snow    0..1 how much of each tier is white
 * @param[in]     seed    its raggedness
 */
void conifer( MeshBuilder &m, float foot, float top, float radius, int tiers, int sides, const Paint &paint, float snow,
              unsigned seed )
{
    const float step = ( top - foot ) / ( static_cast<float>( tiers ) + 0.9f );
    const Color white = { 236, 242, 250, 255 };
    for ( int t = 0; t < tiers; ++t )
    {
        const float f = static_cast<float>( t ) / static_cast<float>( tiers );
        const float r = radius * ( 1.0f - 0.72f * f );
        const float y = foot + step * static_cast<float>( t );
        const float apex = t == tiers - 1 ? top : y + step * 1.85f;
        const float light = 0.88f + 0.3f * f;
        auto point = [&]( int i, int ring, Vector3 &n )
        {
            const int   j = i % sides;
            const float h = hashFloat( seed, static_cast<uint64_t>( t * 64 + j ) );
            const float a = Tau * ( static_cast<float>( j ) + 0.4f * ( h - 0.5f ) ) / static_cast<float>( sides ) +
                            0.55f * static_cast<float>( t );
            const bool  out = j % 2 == 0;
            const float rr = ring ? r * ( out ? 0.95f + 0.2f * h : 0.6f + 0.12f * h ) : r * 0.52f;
            const float yy = ring ? y + step * ( out ? -0.28f - 0.25f * h : 0.22f ) : y + ( apex - y ) * 0.42f;
            n = Vector3Normalize( { std::cos( a ), ring ? 0.3f : 0.75f, std::sin( a ) } );
            return Vector3{ std::cos( a ) * rr, std::max( 0.0f, yy ), std::sin( a ) * rr };
        };
        auto needles = [&]( float k ) { return snow >= 1.0f ? white : lerpColor( paint.at( light * k ), white, snow ); };
        const Vector3 tip = { 0, apex, 0 };
        const Color   high = needles( 1.08f ), mid = needles( 0.98f );
        for ( int i = 0; i < sides; ++i )
        {
            Vector3       na, nb, nc, nd;
            const Vector3 a = point( i, 0, na ), b = point( i + 1, 0, nb ), c = point( i + 1, 1, nc ), d = point( i, 1, nd );
            const Vector3 up = Vector3Normalize( { na.x + nb.x, 1.6f, na.z + nb.z } );
            m.triSmooth( a, b, tip, na, nb, up, mid, mid, high );
            // The edge: green, its hanging points a shade lighter.
            const Color edge = snow > 0.0f ? paint.at( light * 0.9f ) : paint.at( light * ( i % 2 ? 0.72f : 1.12f ) );
            const Color next = snow > 0.0f ? paint.at( light * 0.9f ) : paint.at( light * ( i % 2 ? 1.12f : 0.72f ) );
            m.triSmooth( a, d, c, na, nd, nc, mid, edge, next );
            m.triSmooth( a, c, b, na, nc, nb, mid, next, mid );
        }
    }
}

/**
 * @brief A slim column, softly wavy (a cypress). 2 * sides * rings triangles.
 * @param[in,out] m       the mesh
 * @param[in]     foot    height of its lower end
 * @param[in]     top     of its tip
 * @param[in]     radius  where it is widest
 * @param[in]     sides   corners round about
 * @param[in]     rings   bands
 * @param[in]     paint   the needles
 * @param[in]     seed    its waves
 */
void column( MeshBuilder &m, float foot, float top, float radius, int sides, int rings, const Paint &paint, unsigned seed )
{
    auto corner = [&]( int ring, int i, Vector3 &n, Color &col )
    {
        const float u = static_cast<float>( ring ) / static_cast<float>( rings );
        const int   j = i % sides;
        const float a = Tau * ( static_cast<float>( j ) + 0.5f * static_cast<float>( ring & 1 ) ) / static_cast<float>( sides );
        const float h = hashFloat( seed, static_cast<uint64_t>( ring * 61 + j ) );
        // Full a third of the way up, running out to a point.
        float r = radius * std::sin( PI * ( 0.16f + 0.84f * std::pow( u, 0.75f ) ) );
        r *= 1.0f + 0.14f * std::sin( u * 19.0f + a * 2.0f + static_cast<float>( seed % 7 ) ) + 0.26f * ( h - 0.5f );
        if ( ring == rings ) r = 0.0f;
        n = Vector3Normalize( { std::cos( a ), 0.2f + 0.8f * u * u, std::sin( a ) } );
        col = paint.at( ( 0.82f + 0.32f * u ) * ( 0.84f + 0.32f * h ) );
        return Vector3{ std::cos( a ) * r, foot + ( top - foot ) * u + ( ring == rings ? 0.0f : 0.25f * ( h - 0.5f ) ), std::sin( a ) * r };
    };
    for ( int ring = 0; ring < rings; ++ring )
        for ( int i = 0; i < sides; ++i )
        {
            const int up = ring & 1;
            Vector3   na, nb, nc, nd;
            Color     ca, cb, cc, cd;
            const Vector3 a = corner( ring, i, na, ca ), b = corner( ring, i + 1, nb, cb ),
                          c = corner( ring + 1, i + up, nc, cc ), d = corner( ring + 1, i + 1 - up, nd, cd );
            m.triSmooth( a, b, c, na, nb, nc, ca, cb, cc );
            if ( up )
                m.triSmooth( a, c, d, na, nc, nd, ca, cc, cd );
            else
                m.triSmooth( b, d, c, nb, nd, nc, cb, cd, cc );
        }
}

/**
 * @brief One frond of a palm: a midrib bent in pieces, the two halves raised to a V, the edge cut into leaflets.
 *        4 * pieces triangles.
 * @param[in,out] m       the mesh
 * @param[in]     from    where it grows
 * @param[in]     around  its direction
 * @param[in]     length  how far it reaches
 * @param[in]     rise    how high its arch goes
 * @param[in]     drop    how far its end hangs below the arch
 * @param[in]     wide    half its width
 * @param[in]     pieces  bends
 * @param[in]     col     its colour
 */
void frond( MeshBuilder &m, Vector3 from, float around, float length, float rise, float drop, float wide, int pieces, Color col )
{
    const Vector3 d = { std::cos( around ), 0, std::sin( around ) }, s = { -d.z, 0, d.x };
    auto spine = [&]( float u )
    {
        return Vector3{ from.x + d.x * length * u, from.y + rise * std::sin( PI * 0.75f * u ) - drop * u * u, from.z + d.z * length * u };
    };
    auto edge = [&]( float u, float side )
    {
        const float w = wide * std::sin( PI * ( 0.12f + 0.8f * u ) );
        Vector3     p = spine( std::min( 1.0f, u + 0.45f / static_cast<float>( pieces ) ) );
        p = Vector3Add( p, Vector3Scale( s, side * w ) );
        p.y += w * 0.45f;
        return p;
    };
    auto shade = [&]( float k )
    {
        auto c = [&]( unsigned char v ) { return static_cast<unsigned char>( clampf( static_cast<float>( v ) * k, 0.0f, 255.0f ) ); };
        return Color{ c( col.r ), c( col.g ), c( col.b ), 255 };
    };
    for ( int i = 0; i < pieces * 2; ++i )
    {
        const float u0 = static_cast<float>( i ) / static_cast<float>( pieces * 2 );
        const float u1 = static_cast<float>( i + 1 ) / static_cast<float>( pieces * 2 );
        const float light = 0.9f + 0.22f * u1;
        // Each leaflet's root runs on under the next one: a whole blade with a saw-toothed edge.
        const float u2 = std::min( 1.0f, u1 + 0.4f / static_cast<float>( pieces ) );
        for ( float side : { -1.0f, 1.0f } )
            m.tri( spine( u0 ), edge( u1 - 0.3f / static_cast<float>( pieces ), side ), spine( u2 ),
                   shade( side < 0.0f ? light : light * 0.82f ) );
    }
}

/**
 * @brief A palm's trunk: slightly curved, a ring at every piece.
 * @param[in,out] m       the mesh
 * @param[in]     top     where the crown sits
 * @param[in]     bend    how far the foot's line is from the top's
 * @param[in]     girth   radius at the foot
 * @param[in]     pieces  rings
 * @param[in]     bark    its colour
 */
void palmTrunk( MeshBuilder &m, Vector3 top, float bend, float girth, int pieces, Color bark )
{
    auto at = [&]( float u ) { return Vector3{ top.x * u + bend * ( u * u - u ) * 2.0f, top.y * u, top.z * u }; };
    const Color dark = { static_cast<unsigned char>( bark.r * 7 / 8 ), static_cast<unsigned char>( bark.g * 7 / 8 ),
                         static_cast<unsigned char>( bark.b * 7 / 8 ), 255 };
    for ( int i = 0; i < pieces; ++i )
    {
        const float u0 = static_cast<float>( i ) / static_cast<float>( pieces );
        const float u1 = static_cast<float>( i + 1 ) / static_cast<float>( pieces );
        const float r = girth * ( 1.0f - 0.32f * u0 );
        const Color c = i % 2 ? bark : dark;
        stem( m, { at( u0 ), at( u1 ) }, { r * 1.16f, r * 0.86f }, 7, c, c, 3 );
    }
}

/**
 * @brief A nut or fruit: eight triangles.
 * @param[in,out] m       the mesh
 * @param[in]     at      its middle
 * @param[in]     radius  its size
 * @param[in]     col     its colour
 */
void nut( MeshBuilder &m, Vector3 at, float radius, Color col )
{
    for ( int i = 0; i < 4; ++i )
    {
        const float   a = Tau * static_cast<float>( i ) / 4.0f, b = Tau * static_cast<float>( i + 1 ) / 4.0f;
        const Vector3 da = { std::cos( a ), 0, std::sin( a ) }, db = { std::cos( b ), 0, std::sin( b ) };
        for ( float up : { -1.0f, 1.0f } )
            m.triN( Vector3Add( at, Vector3Scale( da, radius ) ), Vector3Add( at, Vector3Scale( db, radius ) ),
                    Vector3{ at.x, at.y + up * radius * 1.2f, at.z }, da, db, Vector3{ 0, up, 0 }, col );
    }
}

/**
 * @brief The crown of a palm with green fronds all round and two dry ones hanging.
 * @param[in,out] m       the mesh
 * @param[in]     top     where it sits
 * @param[in]     green   how many green fronds
 * @param[in]     length  their reach
 * @param[in]     pieces  bends of each
 * @param[in]     col     their colour
 * @param[in]     dry     colour of the two hanging ones (alpha 0: none)
 * @param[in]     turn    where the first points
 */
void palmCrown( MeshBuilder &m, Vector3 top, int green, float length, int pieces, Color col, Color dry, float turn )
{
    for ( int i = 0; i < green; ++i )
    {
        const float a = turn + 2.39996f * static_cast<float>( i );
        const int   level = i % 3;   // upright, level, drooping
        const Color c = { static_cast<unsigned char>( col.r + 8 * level ), static_cast<unsigned char>( col.g + 9 * level ), col.b, 255 };
        const float len = length * ( level == 0 ? 0.82f : 1.0f );
        frond( m, top, a, len, len * ( level == 0 ? 0.48f : level == 1 ? 0.3f : 0.18f ), len * ( level == 0 ? 0.28f : 0.62f ),
               length * 0.2f, pieces, c );
    }
    if ( dry.a == 0 ) return;
    for ( float a : { turn + 1.1f, turn + 4.3f } ) frond( m, top, a, length * 0.55f, length * 0.04f, length * 0.62f, length * 0.12f, 2, dry );
}

/**
 * @brief A bush: two small lumps and sprigs.
 * @param[in,out] m       the mesh
 * @param[in]     radius  of the bigger lump
 * @param[in]     paint   the leaves
 * @param[in]     seed    its shape
 */
void bush( MeshBuilder &m, Vector3 radius, const Paint &paint, unsigned seed )
{
    const std::vector<Lump> lumps = {
        { { 0, radius.y * 0.72f, 0 }, radius, 1.0f },
        { { radius.x * 0.55f, radius.y * 0.5f, radius.z * 0.4f }, Vector3Scale( radius, 0.55f ), 0.94f }
    };
    const size_t first = m.vertexCount();
    const Crown  crown = crownOf( lumps );
    ball( m, lumps[0], crown, paint, seed, 7, 4 );
    ball( m, lumps[1], crown, paint, seed + 1, 5, 3 );
    const size_t used = ( m.vertexCount() - first ) / 3;
    if ( used < BushBudget ) tufts( m, lumps, crown, paint, static_cast<int>( BushBudget - used ), radius.y * 0.35f, seed + 2 );
}

/**
 * @brief An RGB colour.
 * @param[in] r  red
 * @param[in] g  green
 * @param[in] b  blue
 * @return the colour
 */
Color rgb( int r, int g, int b )
{
    return Color{ static_cast<unsigned char>( r ), static_cast<unsigned char>( g ), static_cast<unsigned char>( b ), 255 };
}

/**
 * @brief How far the wind moves a kind's top.
 * @param[in] kind  the prop
 * @return as the older models have it
 */
float treeSway( PropKindE kind )
{
    switch ( kind )
    {
    case PropKindE::PALM:
    case PropKindE::WAX_PALM: return 1.0f;
    case PropKindE::DATE_PALM: return 0.9f;
    case PropKindE::BIRCH:
    case PropKindE::BANANA: return 0.8f;
    case PropKindE::POPLAR: return 0.7f;
    case PropKindE::OAK:
    case PropKindE::AUTUMN_TREE:
    case PropKindE::EUCALYPTUS: return 0.6f;
    case PropKindE::BROADLEAF: return 0.55f;
    case PropKindE::PINE:
    case PropKindE::CHERRY:
    case PropKindE::TREE_FERN: return 0.5f;
    case PropKindE::CYPRESS:
    case PropKindE::SPRUCE: return 0.45f;
    case PropKindE::SNOW_PINE:
    case PropKindE::JUNGLE_TREE: return 0.4f;
    case PropKindE::ACACIA:
    case PropKindE::MOSS_TREE:
    case PropKindE::UMBRELLA_PINE: return 0.35f;
    case PropKindE::BUSH:
    case PropKindE::OLIVE:
    case PropKindE::CEDAR:
    case PropKindE::SHRUB:
    case PropKindE::FLOWER_BUSH: return 0.3f;
    case PropKindE::LIGHT_TREE:
    case PropKindE::MANGROVE: return 0.25f;
    case PropKindE::REDWOOD: return 0.2f;
    default: return 0.0f;
    }
}

/**
 * @brief The shapes of one prop kind, before the wind.
 * @param[in]     kind  the prop
 * @param[in]     v     the variant
 * @param[in,out] m     the mesh
 * @return false if the kind has no round model
 */
bool buildProp( PropKindE kind, int v, MeshBuilder &m )
{
    const float    fv = static_cast<float>( v );
    const unsigned seed = static_cast<unsigned>( 5000 + static_cast<int>( kind ) * 40 + v * 7 );
    Broadleaf      t;
    t.m_seed = seed;
    auto finish = [&]() { broadleaf( m, t, TreeBudget ); };
    auto leaves = [&]( Color c ) { t.m_leaf = Paint{ c, false }; };
    switch ( kind )
    {
    case PropKindE::OAK:
        t.m_trunk = 2.4f, t.m_girth = 0.3f;
        leaves( v == 2 ? rgb( 120, 150, 50 ) : rgb( 64 + v * 10, 128, 48 ) );
        t.m_lumps = { { { 0.1f * fv, 3.9f, 0 }, { 2.2f, 1.75f, 2.1f }, 1.0f },
                      { { 1.3f, 4.5f, 0.7f }, { 1.35f, 1.15f, 1.35f }, 1.1f },
                      { { -1.5f, 3.6f, -0.4f }, { 1.4f, 1.15f, 1.3f }, 0.94f },
                      { { -0.3f, 5.0f, -0.9f - 0.2f * fv }, { 1.35f, 1.05f, 1.3f }, 1.08f } };
        m.foliage();
        finish();
        return true;
    case PropKindE::AUTUMN_TREE:
    {
        const Color leaf[3] = { rgb( 224, 120, 30 ), rgb( 200, 52, 30 ), rgb( 236, 190, 50 ) };
        t.m_bark = t.m_patch = rgb( 86, 62, 44 );
        t.m_trunk = 2.4f, t.m_girth = 0.28f;
        leaves( leaf[v % 3] );
        t.m_lumps = { { { 0.1f * fv, 4.0f, 0 }, { 2.1f, 1.75f, 2.0f }, 1.0f },
                      { { -1.1f, 4.6f, 0.5f }, { 1.4f, 1.15f, 1.3f }, 1.12f },
                      { { 1.4f, 3.7f, -0.4f }, { 1.3f, 1.05f, 1.3f }, 0.92f },
                      { { 0.3f, 5.3f, -0.6f }, { 1.2f, 0.95f, 1.2f }, 1.08f } };
        finish();
        return true;
    }
    case PropKindE::BIRCH:
        t.m_bark = rgb( 228, 226, 216 ), t.m_patch = rgb( 70, 66, 60 );
        t.m_trunk = 4.4f, t.m_girth = 0.17f, t.m_lean = 0.3f, t.m_boughs = 2;
        t.m_tuft = 0.4f;
        leaves( v ? rgb( 210, 190, 60 ) : rgb( 150, 182, 64 ) );
        t.m_lumps = { { { 0.15f * fv, 5.3f, 0 }, { 1.15f, 1.5f, 1.1f }, 1.0f },
                      { { -0.6f, 4.3f, 0.4f }, { 0.85f, 1.0f, 0.85f }, 0.94f },
                      { { 0.5f, 6.5f, -0.2f }, { 0.85f, 1.15f, 0.85f }, 1.1f },
                      { { 0.6f, 4.5f, -0.5f }, { 0.75f, 0.9f, 0.75f }, 0.96f } };
        m.foliage();
        finish();
        return true;
    case PropKindE::CHERRY:
    {
        const Color pink[3] = { rgb( 250, 182, 210 ), rgb( 240, 160, 200 ), rgb( 255, 204, 226 ) };
        t.m_bark = t.m_patch = rgb( 80, 52, 42 );
        t.m_trunk = 2.2f, t.m_girth = 0.28f, t.m_lean = 0.4f;
        leaves( pink[v % 3] );
        t.m_lumps = { { { 0.2f, 4.1f, 0 }, { 1.7f, 1.2f, 1.7f }, 1.05f },
                      { { -1.5f, 3.5f, 0.4f }, { 1.55f, 1.05f, 1.5f }, 0.96f },
                      { { 1.6f, 3.4f, -0.4f }, { 1.5f, 1.0f, 1.45f }, 0.98f },
                      { { -0.2f, 3.6f, -1.3f }, { 1.2f, 0.9f, 1.2f }, 0.92f } };
        finish();
        return true;
    }
    case PropKindE::JUNGLE_TREE:
    {
        const float h = 12.0f + 3.0f * fv;
        t.m_bark = t.m_patch = rgb( 132, 112, 82 );
        t.m_trunk = h - 1.0f, t.m_girth = 0.45f, t.m_lean = 0.2f, t.m_tuft = 1.0f, t.m_thin = 0.9f;
        leaves( rgb( 40 + v * 8, 100, 36 ) );
        t.m_lumps = { { { 0.2f * fv, h, 0 }, { 3.9f, 1.8f, 3.7f }, 1.0f },
                      { { 2.9f, h + 0.8f, 1.2f }, { 2.6f, 1.4f, 2.5f }, 1.14f },
                      { { -2.9f, h - 0.3f, 0.8f }, { 2.7f, 1.3f, 2.6f }, 0.96f },
                      { { 0.0f, h + 0.3f, -2.8f }, { 2.6f, 1.35f, 2.4f }, 1.05f } };
        broadleaf( m, t, TreeBudget - 4 );
        for ( int i = 0; i < 4; ++i )   // buttress roots
        {
            const float a = Tau * static_cast<float>( i ) / 4.0f + 0.4f * fv;
            m.tri( Vector3{ 0, 2.4f, 0 }, Vector3{ std::cos( a ) * 1.6f, 0, std::sin( a ) * 1.6f }, Vector3{ 0, 0, 0 },
                   rgb( 120, 100, 72 ) );
        }
        return true;
    }
    case PropKindE::ACACIA:
        t.m_bark = t.m_patch = rgb( 70, 56, 44 );
        t.m_trunk = 3.2f, t.m_girth = 0.25f, t.m_lean = 0.35f, t.m_tuft = 0.7f;
        leaves( rgb( 100 + 10 * v, 118, 48 ) );
        t.m_lumps = { { { 0.2f, 4.7f, 0 }, { 3.1f, 0.7f, 2.8f }, 1.0f },
                      { { -2.4f, 4.9f, 0.7f }, { 2.0f, 0.55f, 1.9f }, 1.1f },
                      { { 2.5f, 4.6f, -0.5f }, { 2.0f, 0.55f, 1.8f }, 0.96f },
                      { { 0.4f, 5.2f, -1.4f }, { 1.8f, 0.5f, 1.6f }, 1.06f } };
        finish();
        return true;
    case PropKindE::OLIVE:
    {
        const float lean = 0.3f * fv - 0.3f;
        t.m_bark = rgb( 110, 98, 84 ), t.m_patch = rgb( 86, 76, 66 );
        t.m_trunk = 1.8f, t.m_girth = 0.32f, t.m_lean = 0.4f;
        t.m_tuft = 0.4f;
        leaves( rgb( 118 + v * 6, 138, 100 ) );
        t.m_lumps = { { { lean, 2.8f, 0 }, { 1.4f, 0.95f, 1.35f }, 1.0f },
                      { { lean - 1.1f, 2.6f, 0.2f }, { 1.0f, 0.75f, 0.95f }, 0.92f },
                      { { lean + 1.15f, 2.65f, 0.3f }, { 1.05f, 0.75f, 1.0f }, 1.1f },
                      { { lean + 0.1f, 3.4f, -0.6f }, { 0.95f, 0.65f, 0.9f }, 1.06f } };
        finish();
        return true;
    }
    case PropKindE::POPLAR:
    {
        const float h = 15.0f + 3.0f * fv;
        t.m_trunk = 3.0f, t.m_girth = 0.25f, t.m_lean = 0.0f, t.m_boughs = 0, t.m_tuft = 0.65f;
        leaves( rgb( 70, 112 + 8 * v, 52 ) );
        t.m_lumps = { { { 0, h * 0.43f, 0 }, { 1.4f, h * 0.24f, 1.35f }, 1.0f },
                      { { 0.35f, h * 0.27f, 0.2f }, { 1.2f, h * 0.14f, 1.15f }, 0.94f },
                      { { -0.25f, h * 0.66f, -0.1f }, { 1.15f, h * 0.2f, 1.1f }, 1.08f },
                      { { 0.1f, h * 0.84f, 0.1f }, { 0.75f, h * 0.15f, 0.75f }, 1.16f } };
        m.foliage();
        finish();
        return true;
    }
    case PropKindE::UMBRELLA_PINE:
    {
        const float h = 9.0f + 2.0f * fv, x = 0.8f - 1.6f * fv;
        t.m_bark = rgb( 120, 88, 64 ), t.m_patch = rgb( 96, 68, 52 );
        t.m_trunk = h - 0.6f, t.m_girth = 0.32f, t.m_lean = 0.7f, t.m_tuft = 0.9f;
        leaves( rgb( 48, 88, 50 ) );
        t.m_lumps = { { { x, h + 0.7f, 0.3f }, { 3.8f, 1.35f, 3.5f }, 1.0f },
                      { { x + 2.9f, h + 0.3f, 0.6f }, { 2.4f, 0.95f, 2.3f }, 1.1f },
                      { { x - 2.9f, h + 0.4f, -0.2f }, { 2.5f, 1.0f, 2.3f }, 0.95f },
                      { { x + 0.2f, h + 0.3f, -2.7f }, { 2.3f, 0.9f, 2.1f }, 1.05f } };
        finish();
        return true;
    }
    case PropKindE::EUCALYPTUS:
    {
        const float h = 13.0f + 2.0f * fv;
        t.m_bark = rgb( 222, 214, 200 ), t.m_patch = rgb( 184, 170, 150 );
        t.m_trunk = h * 0.72f, t.m_girth = 0.3f, t.m_lean = 0.6f, t.m_tuft = 0.8f;
        leaves( rgb( 104, 138, 116 ) );
        t.m_lumps = { { { -0.4f, h + 0.4f, 0.3f }, { 1.7f, 1.2f, 1.6f }, 1.05f },
                      { { -1.9f, h * 0.85f, 0.7f }, { 1.35f, 1.05f, 1.3f }, 0.94f },
                      { { 1.7f, h * 0.9f, -0.5f }, { 1.4f, 1.1f, 1.35f }, 1.0f },
                      { { 0.5f, h * 0.72f, -1.3f }, { 1.05f, 0.85f, 1.0f }, 0.9f } };
        finish();
        return true;
    }
    case PropKindE::BROADLEAF:
    {
        const float h = 3.0f + 0.6f * fv;
        t.m_trunk = h, t.m_girth = 0.28f;
        t.m_leaf = Paint{ {}, true };
        t.m_lumps = { { { 0.2f * fv, h + 1.6f, 0 }, { 2.2f, 1.75f, 2.1f }, 0.84f },
                      { { 1.4f, h + 2.4f, 0.8f }, { 1.35f, 1.1f, 1.3f }, 0.93f },
                      { { -1.4f, h + 1.1f, -0.6f }, { 1.3f, 1.05f, 1.25f }, 0.78f },
                      { { -0.4f, h + 2.8f, -0.5f }, { 1.3f, 1.05f, 1.25f }, 0.9f } };
        m.foliage();
        finish();
        return true;
    }
    case PropKindE::MANGROVE:
    {
        const Color root = rgb( 110, 92, 76 );
        for ( int i = 0; i < 6; ++i )
        {
            const float   a = Tau * static_cast<float>( i ) / 6.0f + 0.4f * fv;
            const Vector3 knee = { std::cos( a ) * 1.5f, 1.0f, std::sin( a ) * 1.5f };
            stem( m, { { 0, 1.7f, 0 }, knee }, { 0.1f, 0.08f }, 3, root, root, 1 );
            stem( m, { knee, { std::cos( a ) * 2.0f, 0, std::sin( a ) * 2.0f } }, { 0.08f, 0.05f }, 3, root, root, 1 );
        }
        stem( m, { { 0, 1.6f, 0 }, { 0, 4.2f, 0 } }, { 0.22f, 0.14f }, 6, root, root, 1 );
        const std::vector<Lump> lumps = { { { 0, 4.8f, 0 }, { 2.1f, 1.4f, 2.0f }, 1.0f },
                                          { { 1.3f, 4.5f, 0.6f }, { 1.3f, 1.0f, 1.2f }, 1.12f },
                                          { { -1.3f, 4.6f, -0.5f }, { 1.35f, 1.0f, 1.25f }, 0.94f } };
        const Crown crown = crownOf( lumps );
        const Paint leaf{ rgb( 46, 92, 50 ), false };
        for ( size_t i = 0; i < lumps.size(); ++i ) ball( m, lumps[i], crown, leaf, seed + static_cast<unsigned>( i ), i ? 7 : 8, i ? 4 : 5 );
        tufts( m, lumps, crown, leaf, static_cast<int>( TreeBudget - m.triangleCount() ), 0.5f, seed + 4 );
        return true;
    }
    case PropKindE::DRAGON_TREE:
    {
        const Color wood = rgb( 160, 150, 132 );
        stem( m, { { 0, 0, 0 }, { 0, 2.6f, 0 } }, { 0.62f, 0.45f }, 7, wood, wood, 1 );
        for ( int i = 0; i < 8; ++i )
        {
            const float a = Tau * static_cast<float>( i ) / 8.0f + 0.3f * fv;
            stem( m, { { 0, 2.4f, 0 }, { std::cos( a ) * 2.7f, 4.8f, std::sin( a ) * 2.7f } }, { 0.22f, 0.09f }, 3, wood, wood, 1 );
        }
        const std::vector<Lump> lumps = { { { 0, 5.2f, 0 }, { 3.2f, 1.05f, 3.0f }, 1.0f },
                                          { { 2.3f, 4.9f, 0.8f }, { 1.9f, 0.8f, 1.8f }, 1.1f },
                                          { { -2.2f, 5.0f, -0.9f }, { 2.0f, 0.8f, 1.9f }, 0.94f } };
        const Crown crown = crownOf( lumps );
        const Paint leaf{ rgb( 54, 92, 52 ), false };
        for ( size_t i = 0; i < lumps.size(); ++i ) ball( m, lumps[i], crown, leaf, seed + static_cast<unsigned>( i ), i ? 7 : 8, i ? 4 : 5 );
        tufts( m, lumps, crown, leaf, static_cast<int>( TreeBudget - m.triangleCount() ), 0.55f, seed + 4 );
        return true;
    }
    case PropKindE::MOSS_TREE:
    {
        const Color bark = rgb( 76, 70, 62 );
        stem( m, { { 0, 0, 0 }, { 0, 0.9f, 0 }, { 0, 2.4f, 0 }, { 0.15f * fv, 5.6f, 0 }, { 0.3f * fv, 9.0f, 0 } },
              { 1.0f, 0.56f, 0.36f, 0.3f, 0.16f }, 6, bark, bark, 1 );
        Rng               r( 1900 + static_cast<uint32_t>( v ) );
        std::vector<Lump> lumps;
        for ( int i = 0; i < 4; ++i )
        {
            const float   a = r.range( 0.0f, Tau ), y = r.range( 5.0f, 8.5f );
            const Vector3 end = { std::cos( a ) * r.range( 2.0f, 3.5f ), y + r.range( 0.3f, 1.2f ),
                                  std::sin( a ) * r.range( 2.0f, 3.5f ) };
            stem( m, { { 0, y, 0 }, end }, { 0.14f, 0.07f }, 3, bark, bark, 1 );
            lumps.push_back( { end, { 1.6f, 0.75f, 1.6f }, 0.95f + 0.05f * static_cast<float>( i ) } );
            for ( int k = 0; k < 3; ++k )
            {
                const Vector3 top = Vector3Lerp( Vector3{ 0, y, 0 }, end, 0.4f + 0.25f * static_cast<float>( k ) );
                m.quad( Vector3Add( top, Vector3{ -0.2f, 0, 0 } ), Vector3Add( top, Vector3{ 0.2f, 0, 0 } ),
                        Vector3Add( top, Vector3{ 0.05f, -r.range( 1.8f, 3.0f ), 0 } ),
                        Vector3Add( top, Vector3{ -0.05f, -r.range( 1.8f, 3.0f ), 0 } ), rgb( 132, 140, 112 ) );
            }
        }
        const Paint leaf{ rgb( 62, 82, 50 ), false };
        const Crown crown = crownOf( lumps );
        for ( size_t i = 0; i < lumps.size(); ++i ) ball( m, lumps[i], crown, leaf, seed + static_cast<unsigned>( i ), 6, 4 );
        tufts( m, lumps, crown, leaf, static_cast<int>( TreeBudget - m.triangleCount() ), 0.45f, seed + 4 );
        return true;
    }
    case PropKindE::CEDAR:
    {
        stem( m, { { 0, 0, 0 }, { 0, 6.0f, 0 }, { 0, 12.0f, 0 } }, { 0.55f, 0.36f, 0.12f }, 7, rgb( 96, 72, 52 ), rgb( 78, 58, 44 ), seed );
        std::vector<Lump> lumps;
        for ( int i = 0; i < 4; ++i )
        {
            const float f = static_cast<float>( i ), w = 4.6f - 0.95f * f;
            lumps.push_back( { { 0.12f * ( v ? f : -f ), 3.7f + 2.6f * f, 0 }, { w, 0.75f, w * 0.85f }, 0.92f + 0.07f * f } );
        }
        const Paint leaf{ rgb( 44, 82, 54 ), false };
        for ( size_t i = 0; i < lumps.size(); ++i )   // each tier lit for itself
            ball( m, lumps[i], Crown{ lumps[i].m_at, lumps[i].m_radius }, leaf, seed + static_cast<unsigned>( i ), 8, 4 );
        for ( size_t i = 0; i < lumps.size(); ++i )
            tufts( m, { lumps[i] }, Crown{ lumps[i].m_at, lumps[i].m_radius }, leaf, 17, 0.8f, seed + 9 + static_cast<unsigned>( i ) );
        return true;
    }
    case PropKindE::PINE:
    {
        const float k = 1.0f + 0.12f * fv;
        stem( m, { { 0, 0, 0 }, { 0, 1.8f, 0 } }, { 0.28f, 0.2f }, 6, rgb( 92, 62, 40 ), rgb( 92, 62, 40 ), 1 );
        conifer( m, 1.3f, 6.6f * k, 2.35f, 4, 12, Paint{ rgb( 36 + v * 6, 96 + v * 4, 46 ), false }, 0.0f, seed );
        return true;
    }
    case PropKindE::SNOW_PINE:
    {
        const float k = 1.0f + 0.15f * fv;
        stem( m, { { 0, 0, 0 }, { 0, 1.8f, 0 } }, { 0.28f, 0.2f }, 6, rgb( 80, 60, 46 ), rgb( 80, 60, 46 ), 1 );
        conifer( m, 1.3f, 6.6f * k, 2.35f, 4, 12, Paint{ rgb( 34, 76, 56 ), false }, 0.92f, seed );
        return true;
    }
    case PropKindE::LIGHT_TREE:
    {
        stem( m, { { 0, 0, 0 }, { 0, 1.6f, 0 } }, { 0.26f, 0.2f }, 6, rgb( 80, 60, 46 ), rgb( 80, 60, 46 ), 1 );
        conifer( m, 1.2f, 6.2f, 2.15f, 4, 12, Paint{ rgb( 34, 80, 56 ), false }, 0.45f, seed );
        Rng         r( 2100 + static_cast<uint32_t>( v ) );
        const Color bulbs[4] = { rgb( 255, 60, 60 ), rgb( 255, 210, 60 ), rgb( 80, 160, 255 ), rgb( 90, 255, 120 ) };
        for ( int i = 0; i < 30; ++i )
        {
            const float h = r.range( 0.05f, 0.9f ), a = r.range( 0.0f, Tau );
            const float y = 1.2f + h * 4.8f, rr = 2.0f * ( 1.0f - h ) + 0.15f;
            const Vector3 p = { std::cos( a ) * rr, y, std::sin( a ) * rr };
            const float   s = 0.1f;
            m.tri( Vector3{ p.x - s, p.y, p.z }, Vector3{ p.x, p.y + s, p.z }, Vector3{ p.x + s, p.y, p.z }, bulbs[i % 4], Mat{ 1.0f, 0.0f } );
            m.tri( Vector3{ p.x, p.y, p.z - s }, Vector3{ p.x, p.y - s, p.z }, Vector3{ p.x, p.y, p.z + s }, bulbs[i % 4], Mat{ 1.0f, 0.0f } );
        }
        nut( m, Vector3{ 0, 6.35f, 0 }, 0.22f, rgb( 255, 230, 100 ) );
        return true;
    }
    case PropKindE::SPRUCE:
    {
        const float k = 1.0f + 0.15f * fv;
        stem( m, { { 0, 0, 0 }, { 0, 1.4f, 0 } }, { 0.22f, 0.16f }, 6, rgb( 70, 50, 36 ), rgb( 70, 50, 36 ), 1 );
        conifer( m, 1.1f, 11.4f * k, 1.85f * k, 5, 12, Paint{ rgb( 28, 66, 46 ), false }, 0.0f, seed );
        return true;
    }
    case PropKindE::REDWOOD:
    {
        const float h = 34.0f + 6.0f * fv;
        stem( m, { { 0, 0, 0 }, { 0, 2.5f, 0 }, { 0, h * 0.5f, 0 }, { 0, h, 0 } }, { 2.7f, 2.0f, 1.55f, 0.8f }, 10,
              rgb( 138, 70, 50 ), rgb( 116, 56, 42 ), seed );
        conifer( m, h * 0.5f, h + 3.0f, 4.4f, 6, 12, Paint{ rgb( 38, 76, 46 ), false }, 0.0f, seed );
        return true;
    }
    case PropKindE::CYPRESS:
    {
        stem( m, { { 0, 0, 0 }, { 0, 1.4f, 0 } }, { 0.22f, 0.18f }, 6, rgb( 90, 70, 50 ), rgb( 90, 70, 50 ), 1 );
        column( m, 0.7f, 9.4f + 2.0f * fv, 1.05f, 9, 14, Paint{ rgb( 42, 82 + 6 * v, 44 ), false }, seed );
        return true;
    }
    case PropKindE::PALM:
    {
        const float   lean = 0.5f + 0.3f * fv;
        const Vector3 top = { lean * 1.6f, 7.0f, 0 };
        palmTrunk( m, top, lean * 0.9f, 0.26f, 7, rgb( 128, 96, 62 ) );
        palmCrown( m, top, 8, 3.6f, 4, rgb( 56, 124, 52 ), rgb( 140, 108, 62 ), 0.3f * fv );
        for ( int i = 0; i < 3; ++i )
        {
            const float a = Tau * static_cast<float>( i ) / 3.0f;
            nut( m, Vector3Add( top, Vector3{ std::cos( a ) * 0.28f, -0.25f, std::sin( a ) * 0.28f } ), 0.2f, rgb( 124, 98, 44 ) );
        }
        return true;
    }
    case PropKindE::DATE_PALM:
    {
        const float   h = 8.0f + 2.0f * fv;
        const Vector3 top = { 0.4f * fv - 0.4f, h, 0 };
        palmTrunk( m, top, 0.25f, 0.34f, 6, rgb( 130, 106, 80 ) );
        palmCrown( m, top, 10, 3.4f, 4, rgb( 80, 116, 68 ), rgb( 134, 112, 72 ), 0.2f * fv );
        for ( int i = 0; i < 3; ++i )
        {
            const float a = Tau * static_cast<float>( i ) / 3.0f;
            nut( m, Vector3{ top.x + std::cos( a ) * 0.5f, h - 0.55f, std::sin( a ) * 0.5f }, 0.28f, rgb( 200, 120, 40 ) );
        }
        return true;
    }
    case PropKindE::WAX_PALM:
    {
        const float h = 30.0f + 8.0f * fv;
        palmTrunk( m, Vector3{ 0, h, 0 }, 0.7f - 1.4f * fv, 0.36f, 9, rgb( 196, 196, 186 ) );
        palmCrown( m, Vector3{ 0, h, 0 }, 10, 3.6f, 3, rgb( 70, 120, 64 ), rgb( 134, 112, 72 ), 0.4f * fv );
        return true;
    }
    case PropKindE::TREE_FERN:
    {
        const float h = 4.0f + 1.5f * fv;
        palmTrunk( m, Vector3{ 0, h, 0 }, 0.2f, 0.3f, 5, rgb( 70, 54, 40 ) );
        palmCrown( m, Vector3{ 0, h, 0 }, 10, 2.8f, 4, rgb( 66, 122, 50 ), Color{ 0, 0, 0, 0 }, 0.3f * fv );
        return true;
    }
    case PropKindE::BANANA:
    {
        const float h = 3.0f + 0.6f * fv;
        palmTrunk( m, Vector3{ 0, h, 0 }, 0.1f, 0.22f, 3, rgb( 110, 130, 70 ) );
        for ( int i = 0; i < 8; ++i )
        {
            const float a = 0.5f * fv + 2.39996f * static_cast<float>( i ), up = i % 3 == 0 ? 1.1f : 0.7f;
            frond( m, Vector3{ 0, h, 0 }, a, 2.5f, up, 1.5f, 0.5f, 3, i % 2 ? rgb( 90, 160, 56 ) : rgb( 108, 174, 62 ) );
        }
        return true;
    }
    case PropKindE::BUSH:
        m.foliage();
        bush( m, Vector3{ 0.95f, 0.66f, 0.88f }, Paint{ v ? rgb( 74, 112, 46 ) : rgb( 58, 100, 44 ), false }, seed );
        return true;
    case PropKindE::SHRUB:
        m.foliage();
        bush( m, Vector3{ 0.78f + 0.16f * fv, 0.48f, 0.72f + 0.08f * fv }, Paint{ {}, true }, seed );
        return true;
    case PropKindE::FLOWER_BUSH:
    {
        const std::vector<Lump> lumps = { { { 0, 0.75f, 0 }, { 1.05f, 0.75f, 0.98f }, 1.0f } };
        const Crown             crown = crownOf( lumps );
        ball( m, lumps[0], crown, Paint{ rgb( 60, 104, 50 ), false }, seed, 7, 4 );
        tufts( m, lumps, crown, Paint{ {}, true }, static_cast<int>( BushBudget - m.triangleCount() ), 0.34f, seed + 3 );
        return true;
    }
    case PropKindE::HEDGE:
        m.foliage();
        for ( int i = 0; i < 3; ++i )
        {
            const Lump lump{ { 0, 0.92f + 0.06f * static_cast<float>( i % 2 ), -1.87f + 1.87f * static_cast<float>( i ) },
                             { 0.75f, 0.95f, 1.3f }, 1.0f };
            ball( m, lump, Crown{ lump.m_at, lump.m_radius }, Paint{ rgb( 66 + 4 * i, 108, 52 ), false }, seed + static_cast<unsigned>( i ), 7, 3 );
        }
        return true;
    default: return false;
    }
}

}   // namespace

MeshBuilder roundStreetTree( TreeE species, int variant )
{
    MeshBuilder m;
    const float s = 0.9f + 0.1f * static_cast<float>( variant );
    Broadleaf   t;
    t.m_seed = static_cast<unsigned>( 7000 + static_cast<int>( species ) * 30 + variant * 7 );
    t.m_leaf = Paint{ {}, true };
    t.m_bark = t.m_patch = { 98, 76, 58, 255 };
    t.m_trunk = 3.4f, t.m_girth = 0.17f;
    switch ( species )
    {
    case TreeE::PLANE:   // broad and high, its bark in pale patches
        t.m_bark = { 188, 180, 150, 255 }, t.m_patch = { 112, 108, 80, 255 };
        t.m_trunk = 4.4f, t.m_girth = 0.26f;
        t.m_lumps = { { { 0, 6.3f, 0 }, { 2.4f, 1.5f, 2.4f }, 0.9f },
                      { { 1.0f, 7.4f, 1.4f }, { 1.6f, 1.1f, 1.6f }, 1.02f },
                      { { -1.6f, 5.9f, -1.6f }, { 1.6f, 1.05f, 1.6f }, 0.84f },
                      { { -1.7f, 6.9f, 1.5f }, { 1.5f, 1.0f, 1.5f }, 0.96f },
                      { { 1.8f, 5.6f, -1.4f }, { 1.55f, 1.0f, 1.55f }, 0.86f } };
        break;
    case TreeE::LINDEN:   // a tall oval
        t.m_trunk = 2.9f, t.m_tuft = 0.36f, t.m_lean = 0.08f;
        t.m_lumps = { { { 0, 5.4f, 0 }, { 1.6f, 2.5f, 1.6f }, 0.9f },
                      { { 0.1f, 7.4f, 0.1f }, { 1.1f, 1.6f, 1.1f }, 1.0f },
                      { { 0.55f, 4.4f, 0.4f }, { 1.05f, 1.3f, 1.05f }, 0.86f },
                      { { -0.6f, 4.8f, -0.25f }, { 1.05f, 1.4f, 1.05f }, 0.84f },
                      { { -0.2f, 6.3f, 0.55f }, { 1.0f, 1.3f, 1.0f }, 0.94f } };
        break;
    case TreeE::CHERRY:   // low, spreading to both sides
        t.m_bark = t.m_patch = { 92, 60, 52, 255 };
        t.m_trunk = 2.4f, t.m_lean = 0.3f;
        t.m_lumps = { { { 0, 4.5f, 0 }, { 1.6f, 1.15f, 1.6f }, 1.0f },
                      { { -0.3f, 3.9f, -1.7f }, { 1.45f, 0.95f, 1.45f }, 0.92f },
                      { { 0.3f, 4.1f, 1.8f }, { 1.4f, 0.95f, 1.4f }, 0.96f },
                      { { 1.3f, 3.9f, -0.2f }, { 1.3f, 0.85f, 1.3f }, 0.9f },
                      { { -1.2f, 4.4f, 0.6f }, { 1.2f, 0.85f, 1.2f }, 0.94f } };
        break;
    case TreeE::GINKGO:   // slim, tapering upwards
        t.m_bark = t.m_patch = { 128, 114, 94, 255 };
        t.m_trunk = 3.0f, t.m_tuft = 0.5f, t.m_lean = 0.08f;
        t.m_lumps = { { { 0, 4.4f, 0 }, { 1.55f, 1.5f, 1.55f }, 0.86f },
                      { { 0.25f, 5.9f, 0.1f }, { 1.2f, 1.4f, 1.2f }, 0.94f },
                      { { -0.15f, 7.3f, 0 }, { 0.8f, 1.3f, 0.8f }, 1.0f },
                      { { -0.6f, 4.9f, 0.4f }, { 0.9f, 1.0f, 0.9f }, 0.9f },
                      { { 0.5f, 3.8f, -0.5f }, { 0.9f, 0.8f, 0.9f }, 0.82f } };
        break;
    case TreeE::BANYAN:   // very wide and flat, aerial roots
        t.m_bark = t.m_patch = { 132, 112, 90, 255 };
        t.m_trunk = 3.2f, t.m_girth = 0.38f, t.m_tuft = 0.4f;
        t.m_lumps = { { { 0, 5.6f, 0 }, { 2.5f, 1.45f, 2.5f }, 0.9f },
                      { { 0.6f, 6.4f, 1.2f }, { 1.7f, 1.05f, 1.7f }, 0.98f },
                      { { -0.3f, 5.0f, -1.7f }, { 1.7f, 1.0f, 1.55f }, 0.84f },
                      { { 0.3f, 5.0f, 1.8f }, { 1.6f, 0.95f, 1.5f }, 0.82f },
                      { { -1.1f, 6.2f, -0.4f }, { 1.6f, 1.0f, 1.6f }, 0.94f },
                      { { 1.3f, 5.3f, -0.9f }, { 1.5f, 0.95f, 1.5f }, 0.88f } };
        break;
    case TreeE::NEEM:   // open: separate clumps on their boughs
        t.m_trunk = 3.2f, t.m_tuft = 0.55f;
        t.m_lumps = { { { 0.1f, 5.9f, 0 }, { 1.35f, 1.0f, 1.35f }, 0.94f },
                      { { -0.9f, 4.7f, -1.4f }, { 1.25f, 0.85f, 1.25f }, 0.86f },
                      { { 0.9f, 5.1f, 1.5f }, { 1.25f, 0.9f, 1.25f }, 0.98f },
                      { { 1.2f, 4.5f, -0.9f }, { 1.0f, 0.75f, 1.0f }, 0.9f },
                      { { -1.2f, 5.9f, 0.9f }, { 1.05f, 0.75f, 1.05f }, 0.96f } };
        break;
    case TreeE::JACARANDA:   // loose plumes on spreading boughs
        t.m_bark = t.m_patch = { 110, 92, 76, 255 };
        t.m_trunk = 3.4f, t.m_lean = 0.35f, t.m_boughs = 4, t.m_tuft = 0.7f;
        t.m_lumps = { { { 0, 7.0f, -0.3f }, { 1.1f, 1.5f, 1.1f }, 0.98f },
                      { { 1.8f, 6.0f, 0.7f }, { 1.0f, 1.45f, 1.0f }, 1.02f },
                      { { -1.9f, 5.6f, -0.6f }, { 1.05f, 1.35f, 1.05f }, 0.86f },
                      { { -0.5f, 5.8f, 1.9f }, { 0.95f, 1.2f, 0.95f }, 0.96f },
                      { { 0.6f, 5.2f, -1.9f }, { 0.95f, 1.15f, 0.95f }, 0.9f } };
        break;
    case TreeE::FLAMETREE:   // a flat umbrella
        t.m_bark = t.m_patch = { 116, 100, 84, 255 };
        t.m_trunk = 3.0f, t.m_girth = 0.26f, t.m_lean = 0.2f, t.m_boughs = 4, t.m_tuft = 0.5f;
        t.m_lumps = { { { 0, 5.2f, 0 }, { 2.3f, 0.72f, 2.3f }, 0.96f },
                      { { 2.0f, 4.9f, 0.6f }, { 1.5f, 0.6f, 1.5f }, 1.02f },
                      { { -2.0f, 4.8f, -0.5f }, { 1.5f, 0.6f, 1.5f }, 0.86f },
                      { { -0.5f, 4.9f, 2.0f }, { 1.45f, 0.58f, 1.45f }, 0.9f },
                      { { 0.5f, 5.0f, -2.0f }, { 1.45f, 0.58f, 1.45f }, 0.94f } };
        break;
    case TreeE::WILLOW:   // a dome, its twigs hanging all round
        t.m_bark = t.m_patch = { 112, 98, 72, 255 };
        t.m_trunk = 3.0f, t.m_girth = 0.24f, t.m_tuft = 0.34f;
        t.m_lumps = { { { 0, 5.6f, 0 }, { 2.1f, 1.45f, 2.1f }, 0.96f },
                      { { 0.9f, 5.2f, 0.9f }, { 1.35f, 1.1f, 1.35f }, 1.04f },
                      { { -1.1f, 5.0f, -0.5f }, { 1.35f, 1.1f, 1.35f }, 0.88f },
                      { { -0.3f, 6.4f, -0.3f }, { 1.3f, 0.95f, 1.3f }, 1.08f } };
        break;
    case TreeE::POPLAR:
        stem( m, { { 0, 0, 0 }, { 0, 2.6f * s, 0 } }, { 0.18f, 0.12f }, 7, t.m_bark, t.m_bark, 1 );
        column( m, 1.9f * s, 10.6f * s, 1.05f * s, 9, 14, Paint{ {}, true }, t.m_seed );
        tufts( m, { { { 0, 5.4f * s, 0 }, { 0.9f * s, 3.0f * s, 0.9f * s }, 0.95f } },
               Crown{ { 0, 6.2f * s, 0 }, { 1.05f * s, 4.4f * s, 1.05f * s } }, Paint{ {}, true }, 60, 0.34f, t.m_seed );
        m.swayFrom( 0, 2.5f, 10.0f, 0.12f );
        m.foliage();
        return m;
    case TreeE::CITRUS:   // a small clipped ball
        t.m_trunk = 1.7f, t.m_girth = 0.11f, t.m_tuft = 0.24f, t.m_lean = 0.06f;
        t.m_lumps = { { { 0, 2.9f, 0 }, { 1.15f, 1.05f, 1.15f }, 0.9f },
                      { { 0.3f, 3.4f, 0.35f }, { 0.75f, 0.7f, 0.75f }, 0.98f },
                      { { -0.45f, 2.75f, -0.35f }, { 0.75f, 0.7f, 0.75f }, 0.86f },
                      { { -0.2f, 3.2f, 0.45f }, { 0.7f, 0.65f, 0.7f }, 0.92f } };
        break;
    case TreeE::CYPRESS:
        stem( m, { { 0, 0, 0 }, { 0, 1.2f * s, 0 } }, { 0.16f, 0.12f }, 7, t.m_bark, t.m_bark, 1 );
        column( m, 0.7f * s, 7.6f * s, 0.78f * s, 10, 16, Paint{ {}, true }, t.m_seed );
        tufts( m, { { { 0, 3.4f * s, 0 }, { 0.66f * s, 2.2f * s, 0.66f * s }, 0.95f } },
               Crown{ { 0, 4.1f * s, 0 }, { 0.8f * s, 3.5f * s, 0.8f * s } }, Paint{ {}, true }, 40, 0.28f, t.m_seed );
        m.swayFrom( 0, 2.5f, 8.0f, 0.1f );
        m.foliage();
        return m;
    default:   // MAPLE: a round ball
        t.m_trunk = 2.6f, t.m_tuft = 0.42f;
        t.m_lumps = { { { 0, 4.9f, 0 }, { 2.35f, 2.2f, 2.35f }, 0.92f },
                      { { 0.5f, 6.1f, 0.5f }, { 1.35f, 1.15f, 1.35f }, 1.04f },
                      { { -0.6f, 4.4f, -1.2f }, { 1.3f, 1.2f, 1.3f }, 0.86f },
                      { { 1.2f, 4.5f, -0.4f }, { 1.25f, 1.15f, 1.25f }, 0.9f },
                      { { -1.1f, 5.2f, 0.9f }, { 1.25f, 1.15f, 1.25f }, 0.96f } };
        break;
    }
    t.m_trunk *= s, t.m_girth *= s, t.m_tuft *= s;
    for ( Lump &l : t.m_lumps ) l.m_at = Vector3Scale( l.m_at, s ), l.m_radius = Vector3Scale( l.m_radius, s );
    // Aerial roots and oranges come on top of the crown: their triangles are kept free.
    broadleaf( m, t, StreetTreeBudget - ( species == TreeE::BANYAN || species == TreeE::CITRUS ? 24
                                          : species == TreeE::WILLOW                              ? 96
                                                                                                  : 0 ) );
    if ( species == TreeE::WILLOW )
        for ( int i = 0; i < 48; ++i )
        {   // A hanging twig: two narrow leaves' worth, the lower one thinner and lighter.
            const float   a = 2.39996f * static_cast<float>( i ), h = hashFloat( t.m_seed + 3, static_cast<uint64_t>( i ) );
            const float   r = ( 1.7f + 1.1f * h ) * s, from = ( 5.3f - 0.7f * h ) * s, to = ( 2.6f + 1.2f * hashFloat( t.m_seed + 4, static_cast<uint64_t>( i ) ) ) * s;
            const Vector3 out = { std::cos( a ), 0.0f, std::sin( a ) }, along = { -out.z, 0.0f, out.x };
            const Vector3 n = Vector3Normalize( { out.x, 0.35f, out.z } );
            auto          at = [&]( float u, float y, float deep )
            { return Vector3{ out.x * deep + along.x * u, y, out.z * deep + along.z * u }; };
            const float mid = from + ( to - from ) * 0.6f;
            m.triSmooth( at( -0.2f * s, from, r * 0.9f ), at( 0.2f * s, from, r * 0.9f ), at( 0.0f, mid, r * 1.06f ), n, n, n,
                         keyA( 0.82f ), keyA( 0.82f ), keyA( 0.94f ) );
            m.triSmooth( at( -0.1f * s, mid + 0.3f, r * 1.04f ), at( 0.1f * s, mid + 0.3f, r * 1.04f ), at( 0.0f, to, r * 1.02f ), n, n, n,
                         keyA( 0.9f ), keyA( 0.9f ), keyA( 1.0f ) );
        }
    if ( species == TreeE::BANYAN )
        for ( float a : { 0.4f, 2.0f, 3.6f, 5.1f } )
            stem( m, { { std::cos( a ) * 0.85f, 0, std::sin( a ) * 0.85f }, { std::cos( a ) * 0.55f, 4.4f * s, std::sin( a ) * 0.55f } },
                  { 0.07f, 0.05f }, 3, { 150, 128, 102, 255 }, { 150, 128, 102, 255 }, 1 );
    // Over the road nothing hangs low: a wide crown is drawn in to the shoulder.
    Vector3 lo{}, hi{};
    if ( m.bounds( lo, hi ) )
    {
        const float reach = std::max( { -lo.x, hi.x, -lo.z, hi.z } );
        if ( reach > 3.7f ) m.narrow( 3.7f / reach );
    }
    m.swayFrom( 0, 2.5f, 8.0f, 0.1f );
    if ( species == TreeE::CITRUS )
        for ( int k = 0; k < 12; ++k )
        {
            const float   a = 2.4f * static_cast<float>( k ), y = 2.3f + 0.12f * static_cast<float>( k );
            const float   r = 1.2f - 0.04f * static_cast<float>( k );
            const Vector3 c = { std::cos( a ) * r * s, y * s, std::sin( a ) * r * s };
            // A small diamond of an orange.
            m.tri( Vector3{ c.x - 0.1f, c.y, c.z }, Vector3{ c.x, c.y + 0.1f, c.z }, Vector3{ c.x + 0.1f, c.y, c.z }, keyB() );
            m.tri( Vector3{ c.x, c.y, c.z - 0.1f }, Vector3{ c.x, c.y - 0.1f, c.z }, Vector3{ c.x, c.y, c.z + 0.1f }, keyB() );
        }
    m.foliage();
    return m;
}

bool roundTree( PropKindE kind, int variant, MeshBuilder &m )
{
    if ( !buildProp( kind, variant, m ) ) return false;
    const float sway = treeSway( kind );
    if ( sway > 0.0f ) m.applySway( sway );
    return true;
}

}   // namespace sunstreak
