/**
 * @file Trees.cpp
 * @brief The close-by meshes of the trees, palms and bushes.
 * @author Rene Weller
 */
#include "Trees.h"

#include "MemLog.h"
#include "PerSpecies.h"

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
    const size_t first = m.vertexCount();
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
    m.leaves( first );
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
    const size_t first = m.vertexCount();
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
    m.leaves( first );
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
               tree.m_tuft * 0.75f, tree.m_seed + 5 );
}

/**
 * @brief A soft hanging curtain of leaves: two feathery strands of uneven length, widest at the middle. 4 triangles.
 * @param[in,out] m       the mesh
 * @param[in]     around  where on the crown it hangs
 * @param[in]     out     how far from the middle at its top
 * @param[in]     wide    its width
 * @param[in]     from    the height of its top
 * @param[in]     to      and of its hem
 */
void curtain( MeshBuilder &m, float around, float out, float wide, float from, float to )
{
    const Vector3 o = { std::cos( around ), 0, std::sin( around ) }, al = { -o.z * wide, 0, o.x * wide };
    const Vector3 n = Vector3Normalize( { o.x, 0.6f, o.z } );
    const Color   dark = keyA( 0.82f ), light = keyA( 0.98f );
    for ( int k = 0; k < 2; ++k )
    {
        const float   side = k ? 0.27f : -0.27f;
        const float   hem = k ? to + ( from - to ) * 0.22f : to;
        const float   reach = k ? out * 0.93f : out;
        const Vector3 top = { o.x * reach + al.x * side * 0.4f, from, o.z * reach + al.z * side * 0.4f };
        const Vector3 end = { o.x * reach * 1.12f + al.x * side * 1.3f, hem, o.z * reach * 1.12f + al.z * side * 1.3f };
        const Vector3 mid = { ( top.x + end.x ) * 0.5f + o.x * 0.05f * wide, from + ( hem - from ) * 0.55f,
                              ( top.z + end.z ) * 0.5f + o.z * 0.05f * wide };
        const Vector3 left = Vector3Subtract( mid, Vector3Scale( al, 0.3f ) ), right = Vector3Add( mid, Vector3Scale( al, 0.3f ) );
        // (One side is enough: the world is drawn without culling.)
        m.triSmooth( top, right, end, n, n, n, dark, dark, light );
        m.fronded( { 0.0f, 0.5f, 1.0f }, { 0.5f, 1.0f, 0.5f } );
        m.triSmooth( top, end, left, n, n, n, dark, light, dark );
        m.fronded( { 0.0f, 1.0f, 0.5f }, { 0.5f, 0.5f, 0.0f } );
    }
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
 * @param[in]     droop    how far the bough ends hang, in tier steps
 * @param[in]     taper    how much narrower the highest tier is (0..1)
 * @param[in]     overlap  how many steps high a tier is
 */
void conifer( MeshBuilder &m, float foot, float top, float radius, int tiers, int sides, const Paint &paint, float snow,
              unsigned seed, float droop = 0.32f, float taper = 0.72f, float overlap = 1.85f )
{
    const float step = ( top - foot ) / ( static_cast<float>( tiers ) - 1.0f + overlap );
    const Color  white = { 236, 242, 250, 255 };
    const size_t first = m.vertexCount();
    for ( int t = 0; t < tiers; ++t )
    {
        const float f = static_cast<float>( t ) / static_cast<float>( tiers );
        const float r = radius * ( 1.0f - taper * f );
        const float y = foot + step * static_cast<float>( t );
        const float apex = t == tiers - 1 ? top : y + step * overlap;
        const float light = 0.9f + 0.26f * f;
        // Round the tier: the inner ring, and the rim where the boughs end, each at its own reach and hang.
        auto point = [&]( int i, int ring, Vector3 &n )
        {
            const int   j = i % sides;
            const float h = hashFloat( seed, static_cast<uint64_t>( t * 64 + j ) );
            const float h2 = hashFloat( seed + 5, static_cast<uint64_t>( t * 64 + j ) );
            const float a = Tau * ( static_cast<float>( j ) + 0.35f * ( h - 0.5f ) ) / static_cast<float>( sides ) +
                            0.55f * static_cast<float>( t );
            const float rr = ring ? r * ( 0.84f + 0.22f * h ) : r * 0.52f;
            const float yy = ring ? y - step * droop * ( 0.3f + 1.1f * h2 ) : y + ( apex - y ) * 0.42f;
            n = Vector3Normalize( { std::cos( a ), ring ? 0.35f : 0.75f, std::sin( a ) } );
            return Vector3{ std::cos( a ) * rr, std::max( 0.0f, yy ), std::sin( a ) * rr };
        };
        auto needles = [&]( float k ) { return snow >= 1.0f ? white : lerpColor( paint.at( light * k ), white, snow ); };
        const Vector3 tip = { 0, apex, 0 };
        const Color   high = needles( 1.08f ), mid = needles( 0.98f );
        const Color   edge = snow > 0.0f ? paint.at( light * 0.9f ) : paint.at( light * 0.82f );
        const Color   point_ = snow > 0.0f ? paint.at( light * 0.95f ) : paint.at( light * 1.05f );
        for ( int i = 0; i < sides; ++i )
        {
            Vector3       na, nb, nc, nd;
            const Vector3 a = point( i, 0, na ), b = point( i + 1, 0, nb ), c = point( i + 1, 1, nc ), d = point( i, 1, nd );
            // Between two bough ends a tooth of needles, further out and lower than both.
            Vector3 e = Vector3Scale( Vector3Add( c, d ), 0.5f );
            e.x *= 1.13f, e.z *= 1.13f;
            e.y = std::max( 0.0f, std::min( c.y, d.y ) - step * droop * 0.45f );
            const Vector3 ne = Vector3Normalize( Vector3Add( nc, nd ) );
            const Vector3 up = Vector3Normalize( { na.x + nb.x, 1.6f, na.z + nb.z } );
            m.triSmooth( a, b, tip, na, nb, up, mid, mid, high );
            m.triSmooth( a, d, e, na, nd, ne, mid, edge, point_ );
            m.triSmooth( a, e, b, na, ne, nb, mid, point_, mid );
            m.triSmooth( b, e, c, nb, ne, nc, mid, point_, edge );
        }
    }
    m.leaves( first );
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
    const size_t first = m.vertexCount();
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
    m.leaves( first );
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
 * @param[in]     paint   its colour
 */
void frond( MeshBuilder &m, Vector3 from, float around, float length, float rise, float drop, float wide, int pieces,
            const Paint &paint )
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
    for ( int i = 0; i < pieces * 2; ++i )
    {
        const float u0 = static_cast<float>( i ) / static_cast<float>( pieces * 2 );
        const float u1 = static_cast<float>( i + 1 ) / static_cast<float>( pieces * 2 );
        const float light = 0.9f + 0.22f * u1;
        // Each leaflet's root runs on under the next one: a whole blade with a saw-toothed edge.
        const float u2 = std::min( 1.0f, u1 + 0.4f / static_cast<float>( pieces ) );
        for ( float side : { -1.0f, 1.0f } )
        {
            const float ue = u1 - 0.3f / static_cast<float>( pieces );
            m.tri( spine( u0 ), edge( ue, side ), spine( u2 ), paint.at( ( side < 0.0f ? light : light * 0.82f ) * ( paint.m_key ? 0.86f : 1.0f ) ) );
            m.fronded( { u0, ue, u2 }, { 0.0f, 1.0f, 0.0f } );
        }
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
               length * 0.23f, pieces, Paint{ c, false } );
    }
    if ( dry.a == 0 ) return;
    for ( float a : { turn + 1.1f, turn + 4.3f } )
        frond( m, top, a, length * 0.55f, length * 0.04f, length * 0.62f, length * 0.12f, 2, Paint{ dry, false } );
}

/**
 * @brief A bush: one lumpy body and a few sprigs.
 * @param[in,out] m       the mesh
 * @param[in]     radius  of the bigger lump
 * @param[in]     paint   the leaves
 * @param[in]     seed    its shape
 */
void bush( MeshBuilder &m, Vector3 radius, const Paint &paint, unsigned seed )
{
    const std::vector<Lump> lumps = { { { 0, radius.y * 0.78f, 0 }, { radius.x * 1.12f, radius.y, radius.z * 1.12f }, 1.0f } };
    const size_t            first = m.vertexCount();
    const Crown             crown = crownOf( lumps );
    ball( m, lumps[0], crown, paint, seed, 9, 5 );
    const size_t used = ( m.vertexCount() - first ) / 3;
    if ( used < BushBudget ) tufts( m, lumps, crown, paint, static_cast<int>( BushBudget - used ), radius.y * 0.28f, seed + 2 );
}

/**
 * @brief A length of hedge as one body: rings along the road, pushed in and out. 2 * 7 * 6 triangles.
 * @param[in,out] m      the mesh
 * @param[in]     paint  the leaves
 * @param[in]     seed   its shape
 */
void hedge( MeshBuilder &m, const Paint &paint, unsigned seed )
{
    constexpr int Around = 7, Along = 6;
    auto          corner = [&]( int k, int i, Vector3 &n, Color &col )
    {
        const float a = PI * static_cast<float>( i ) / static_cast<float>( Around - 1 );
        const float h = hashFloat( seed, static_cast<uint64_t>( k * 31 + i ) );
        const float end = k == 0 || k == Along ? 0.7f : 1.0f;
        const float z = -2.8f + 5.6f * static_cast<float>( k ) / static_cast<float>( Along );
        n = Vector3Normalize( { std::cos( a ), std::sin( a ), k == 0 ? -0.6f : k == Along ? 0.6f : 0.0f } );
        col = paint.at( ( 0.74f + 0.34f * std::sin( a ) ) * ( 0.86f + 0.28f * h ) );
        // (Flat-topped and straight-sided, as a clipped hedge.)
        const float x = std::copysign( std::sqrt( std::abs( std::cos( a ) ) ), std::cos( a ) );
        return Vector3{ x * 0.74f * end * ( 0.86f + 0.28f * h ),
                        i == 0 || i == Around - 1 ? 0.0f : std::sqrt( std::sin( a ) ) * 1.85f * end * ( 0.9f + 0.2f * h ), z };
    };
    const size_t first = m.vertexCount();
    for ( int k = 0; k < Along; ++k )
        for ( int i = 0; i + 1 < Around; ++i )
        {
            Vector3       na, nb, nc, nd;
            Color         ca, cb, cc, cd;
            const Vector3 a = corner( k, i, na, ca ), b = corner( k, i + 1, nb, cb ), c = corner( k + 1, i + 1, nc, cc ),
                          d = corner( k + 1, i, nd, cd );
            m.triSmooth( a, b, c, na, nb, nc, ca, cb, cc );
            m.triSmooth( a, c, d, na, nc, nd, ca, cc, cd );
        }
    m.leaves( first );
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
    case PropKindE::BAMBOO: return 0.9f;
    case PropKindE::REEDS: return 0.6f;
    case PropKindE::GRASS_TUFT: return 0.5f;
    case PropKindE::FERN: return 0.4f;
    case PropKindE::DEAD_TREE: return 0.2f;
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
 * @brief A smooth egg without leaves: a cactus's pad, a swelling. 2 * sides * (rings - 1) triangles.
 * @param[in,out] m       the mesh
 * @param[in]     at      its middle
 * @param[in]     radius  its radii
 * @param[in]     col     its colour
 * @param[in]     sides   corners round about
 * @param[in]     rings   bands
 */
void egg( MeshBuilder &m, Vector3 at, Vector3 radius, Color col, int sides, int rings )
{
    auto corner = [&]( int ring, int i, Vector3 &n )
    {
        const float   theta = PI * static_cast<float>( ring ) / static_cast<float>( rings );
        const float   phi = Tau * static_cast<float>( i % sides ) / static_cast<float>( sides );
        const Vector3 dir = { std::sin( theta ) * std::cos( phi ), std::cos( theta ), std::sin( theta ) * std::sin( phi ) };
        n = Vector3Normalize( { dir.x / radius.x, dir.y / radius.y, dir.z / radius.z } );
        return Vector3{ at.x + dir.x * radius.x, std::max( 0.0f, at.y + dir.y * radius.y ), at.z + dir.z * radius.z };
    };
    for ( int ring = 0; ring < rings; ++ring )
        for ( int i = 0; i < sides; ++i )
        {
            Vector3       na, nb, nc, nd;
            const Vector3 a = corner( ring, i, na ), b = corner( ring, i + 1, nb ), c = corner( ring + 1, i + 1, nc ),
                          d = corner( ring + 1, i, nd );
            if ( ring > 0 ) m.triN( a, b, c, na, nb, nc, col );
            if ( ring + 1 < rings ) m.triN( a, c, d, na, nc, nd, col );
        }
}

/**
 * @brief A blade that bends over towards its tip: three triangles.
 * @param[in,out] m      the mesh
 * @param[in]     foot   where it grows
 * @param[in]     around the way it leans
 * @param[in]     width  at the foot
 * @param[in]     tall   how high it gets
 * @param[in]     lean   how far out its tip is
 * @param[in]     a      colour at the foot
 * @param[in]     b      colour at the tip
 */
void bentBlade( MeshBuilder &m, Vector3 foot, float around, float width, float tall, float lean, Color a, Color b )
{
    const Vector3 d = { std::cos( around ), 0, std::sin( around ) }, s = { -d.z * width * 0.5f, 0, d.x * width * 0.5f };
    const Vector3 mid = { foot.x + d.x * lean * 0.35f, foot.y + tall * 0.75f, foot.z + d.z * lean * 0.35f };
    const Vector3 tip = { foot.x + d.x * lean, foot.y + tall * 0.9f, foot.z + d.z * lean };
    const Vector3 ml = Vector3Subtract( mid, Vector3Scale( s, 0.6f ) ), mr = Vector3Add( mid, Vector3Scale( s, 0.6f ) );
    const Color   half = lerpColor( a, b, 0.6f );
    m.tri3( Vector3Subtract( foot, s ), Vector3Add( foot, s ), mr, a, a, half );
    m.tri3( Vector3Subtract( foot, s ), mr, ml, a, half, half );
    m.tri3( ml, mr, tip, half, half, b );
}

/**
 * @brief The plants of the countryside that were angular, round close by.
 * @param[in]     kind  the prop
 * @param[in]     v     the variant
 * @param[in]     seed  its shape
 * @param[in,out] m     the mesh
 * @return false for other props
 */
bool buildOdd( PropKindE kind, int v, unsigned seed, MeshBuilder &m )
{
    const float fv = static_cast<float>( v );
    auto        h = [&]( int i ) { return hashFloat( seed, static_cast<uint64_t>( i ) ); };
    switch ( kind )
    {
    case PropKindE::CACTUS:
    {
        const Color g = rgb( 68, 116 + v * 10, 60 );
        const float top = 4.0f + fv * 0.8f;
        m.limb( { 0, 0.37f, 0 }, { 0, top, 0 }, 0.37f, 0.31f, 8, g, {}, 1 );
        m.limb( { 0.25f, 1.8f, 0 }, { 1.05f, 1.9f, 0 }, 0.22f, 0.22f, 6, g, {}, 1 );
        m.limb( { 1.05f, 1.9f, 0 }, { 1.05f, 3.2f, 0 }, 0.23f, 0.2f, 6, g, {}, 1 );
        m.limb( { -0.25f, 2.5f, 0 }, { -0.95f, 2.6f, 0 }, 0.2f, 0.2f, 6, g, {}, 1 );
        m.limb( { -0.95f, 2.6f, 0 }, { -0.95f, 3.7f, 0 }, 0.21f, 0.18f, 6, g, {}, 1 );
        return true;
    }
    case PropKindE::PRICKLY_PEAR:
    {
        const Color   pad = rgb( 92, 132, 70 );
        const Vector3 pads[] = { { 0, 0.55f, 0 }, { 0.5f, 1.4f, 0.1f }, { -0.5f, 1.3f, -0.1f }, { 0.2f, 2.1f, 0 }, { -0.8f, 2.0f, 0.2f } };
        for ( int i = 0; i < 4 + v; ++i )
            egg( m, pads[i], { 0.45f, 0.58f, 0.13f }, scaleColor( pad, 0.9f + 0.05f * static_cast<float>( i ) ), 7, 4 );
        egg( m, { 0.2f, 2.7f, 0 }, { 0.1f, 0.11f, 0.1f }, rgb( 240, 200, 60 ), 5, 3 );
        egg( m, { 0.7f, 1.98f, 0.1f }, { 0.1f, 0.11f, 0.1f }, rgb( 220, 70, 90 ), 5, 3 );
        return true;
    }
    case PropKindE::AGAVE:
    {
        const Color leaf = rgb( 96, 150, 150 - v * 10 );
        for ( int i = 0; i < 18; ++i )
        {
            const float a = 2.39996f * static_cast<float>( i ), in = static_cast<float>( i ) / 18.0f;
            bentBlade( m, { std::cos( a ) * 0.08f, 0.05f, std::sin( a ) * 0.08f }, a, 0.34f, 1.5f - 0.9f * ( 1.0f - in ),
                       1.25f - 0.8f * in, scaleColor( leaf, 0.78f + 0.3f * in ), scaleColor( leaf, 1.12f ) );
        }
        return true;
    }
    case PropKindE::JOSHUA_TREE:
    {
        const Color trunk = rgb( 120, 104, 84 ), tuft = rgb( 96, 116, 64 );
        m.limb( { 0, 0, 0 }, { 0, 2.6f, 0 }, 0.3f, 0.22f, 7, trunk, {}, 0 );
        for ( int i = 0; i < 3 + v; ++i )
        {
            const float   a = Tau * static_cast<float>( i ) / static_cast<float>( 3 + v ) + 0.7f * fv;
            const Vector3 mid = { std::cos( a ) * 1.0f, 3.6f, std::sin( a ) * 1.0f };
            const Vector3 tip = { std::cos( a ) * 1.5f, 4.6f + 0.4f * static_cast<float>( i ), std::sin( a ) * 1.5f };
            m.limb( { 0, 2.5f, 0 }, mid, 0.2f, 0.17f, 5, trunk, {}, 0 );
            m.limb( mid, tip, 0.17f, 0.14f, 5, trunk, {}, 0 );
            egg( m, tip, { 0.25f, 0.3f, 0.25f }, scaleColor( tuft, 0.7f ), 5, 3 );
            for ( int k = 0; k < 8; ++k )
            {   // Its stiff leaves, standing out all round.
                const float y = 1.0f - 1.7f * ( static_cast<float>( k ) + 0.5f ) / 8.0f, r = std::sqrt( std::max( 0.0f, 1.0f - y * y ) );
                const float p = 2.39996f * static_cast<float>( k );
                const Vector3 d = { r * std::cos( p ), y, r * std::sin( p ) };
                const Vector3 s = Vector3Scale( Vector3Normalize( Vector3CrossProduct( d, { 0.3f, 1.0f, 0.2f } ) ), 0.07f );
                m.tri( Vector3Add( tip, s ), Vector3Subtract( tip, s ), Vector3Add( tip, Vector3Scale( d, 0.72f ) ),
                       scaleColor( tuft, 0.85f + 0.3f * h( i * 20 + k ) ) );
            }
        }
        return true;
    }
    case PropKindE::BAOBAB:
    {
        const float tall = 9.0f + 2.0f * fv;
        const Color trunk = rgb( 150, 128, 108 );
        stem( m, { { 0, 0, 0 }, { 0, tall * 0.4f, 0 }, { 0, tall * 0.75f, 0 }, { 0, tall, 0 } },
              { 2.15f, 1.85f, 1.5f, 1.1f }, 12, trunk, trunk, seed );
        for ( int i = 0; i < 6; ++i )
        {
            const float   a = Tau * static_cast<float>( i ) / 6.0f + 0.5f * fv;
            const Vector3 tip = { std::cos( a ) * 3.1f, tall + 2.0f + 0.6f * std::sin( a * 3.0f ), std::sin( a ) * 3.1f };
            m.limb( { 0, tall - 0.4f, 0 }, tip, 0.42f, 0.16f, 6, trunk, {}, 0 );
            if ( v == 0 && i % 3 != 2 )
                ball( m, Lump{ tip, { 1.15f, 0.6f, 1.15f }, 1.0f }, Crown{ tip, { 1.15f, 0.6f, 1.15f } },
                      Paint{ rgb( 92, 122, 60 ), false }, seed + static_cast<unsigned>( i ), 5, 3 );
        }
        return true;
    }
    case PropKindE::BAMBOO:
    {   // A dense clump of slim culms leaning out, feathery at the top.
        for ( int i = 0; i < 11; ++i )
        {
            const float   a = 2.39996f * static_cast<float>( i ) + h( i * 4 );
            const float   r = 0.55f * std::sqrt( h( i * 4 + 1 ) );
            const Vector3 base = { std::cos( a ) * r, 0, std::sin( a ) * r };
            const float   tall = 6.2f + 3.2f * h( i * 4 + 2 );
            const float   lean = 0.5f + 1.3f * h( i * 4 + 3 );
            const Vector3 mid = { base.x + std::cos( a ) * lean * 0.3f, tall * 0.62f, base.z + std::sin( a ) * lean * 0.3f };
            const Vector3 top = { base.x + std::cos( a ) * lean, tall, base.z + std::sin( a ) * lean };
            const Color   cane = i % 2 ? rgb( 132, 176, 74 ) : rgb( 112, 158, 62 );
            stem( m, { base, mid, top }, { 0.055f, 0.045f, 0.015f }, 3, cane, cane, seed );
            for ( int k = 0; k < 7; ++k )
            {   // Sprays of narrow leaves, drooping.
                const float   f = static_cast<float>( k ) / 7.0f;
                const Vector3 at = Vector3Lerp( mid, top, 0.15f + 0.85f * f );
                const float   p = 2.39996f * static_cast<float>( k ) + a;
                const Vector3 d = { std::cos( p ), 0, std::sin( p ) }, s_ = { -d.z * 0.09f, 0, d.x * 0.09f };
                const Vector3 tip = { at.x + d.x * 0.75f, at.y - 0.25f - 0.2f * h( i * 9 + k ), at.z + d.z * 0.75f };
                const Vector3 knee = { at.x + d.x * 0.3f, at.y + 0.22f, at.z + d.z * 0.3f };
                const Color   leaf = scaleColor( rgb( 116, 170, 66 ), 0.85f + 0.3f * h( i * 7 + k ) );
                m.tri( Vector3Subtract( knee, s_ ), Vector3Add( knee, s_ ), tip, leaf );
                m.tri( Vector3Add( knee, s_ ), Vector3Subtract( knee, s_ ), at, scaleColor( leaf, 0.85f ) );
            }
        }
        return true;
    }
    case PropKindE::FERN:
        for ( int i = 0; i < 9; ++i )
            frond( m, { 0, 0.1f, 0 }, Tau * ( static_cast<float>( i ) + 0.5f * fv ) / 9.0f, 1.6f, 0.9f + 0.3f * h( i ), 0.75f, 0.34f, 2,
                   Paint{ i % 2 ? rgb( 56, 128, 46 ) : rgb( 76, 146, 56 ), false } );
        return true;
    case PropKindE::REEDS:
    case PropKindE::GRASS_TUFT:
    {
        const bool reeds = kind == PropKindE::REEDS;
        for ( int i = 0; i < ( reeds ? 26 : 18 ); ++i )
        {
            const float r = ( reeds ? 0.7f : 0.22f ) * h( i * 3 ), a = Tau * h( i * 3 + 1 ), tall = h( i * 3 + 2 );
            const Color tip = reeds ? ( i % 3 ? rgb( 138, 148, 76 ) : rgb( 162, 150, 94 ) )
                                    : ( i % 2 ? rgb( 210, 188, 108 ) : rgb( 184, 164, 92 ) );
            bentBlade( m, { std::cos( a ) * r, 0, std::sin( a ) * r }, a + h( i + 90 ) - 0.5f, reeds ? 0.09f : 0.035f,
                       reeds ? 1.2f + 0.8f * tall : 0.25f + 0.4f * tall, reeds ? 0.15f + 0.35f * h( i + 60 ) : 0.08f + 0.3f * h( i + 60 ),
                       scaleColor( tip, 0.72f ), tip );
        }
        return true;
    }
    case PropKindE::DEAD_TREE:
    {
        const Color bark = rgb( 66, 60, 56 );
        stem( m, { { 0, 0, 0 }, { 0.05f, 1.6f, 0 }, { -0.05f, 3.2f, 0.1f }, { 0.2f, 4.7f, 0.1f } }, { 0.3f, 0.2f, 0.15f, 0.05f }, 7, bark,
              scaleColor( bark, 0.85f ), seed );
        for ( int i = 0; i < 6; ++i )
        {
            const float   y = 1.8f + 2.4f * h( i * 3 ), a = 2.39996f * static_cast<float>( i ) + h( i * 3 + 1 );
            const float   out = 1.0f + 1.1f * h( i * 3 + 2 );
            const Vector3 from = { 0.02f, y, 0.05f };
            const Vector3 elbow = { std::cos( a ) * out * 0.6f, y + 0.4f, std::sin( a ) * out * 0.6f };
            const Vector3 to = { std::cos( a + 0.3f ) * out, y + 1.2f, std::sin( a + 0.3f ) * out };
            stem( m, { from, elbow, to }, { 0.11f, 0.07f, 0.02f }, 5, bark, bark, seed );
            stem( m, { elbow, { elbow.x * 1.5f, elbow.y + 0.2f, elbow.z * 1.2f } }, { 0.05f, 0.015f }, 3, bark, bark, seed );
        }
        return true;
    }
    case PropKindE::LUPIN:
        for ( int i = 0; i < 3; ++i )
        {
            const float   a = Tau * static_cast<float>( i ) / 3.0f + fv, r = 0.22f + 0.16f * static_cast<float>( i % 2 );
            const float   tall = 0.9f + 0.25f * static_cast<float>( ( i + v ) % 3 );
            const Vector3 at = { std::cos( a ) * r, 0, std::sin( a ) * r };
            const Color   flower = keyA( 0.8f + 0.2f * static_cast<float>( i % 2 ) );
            m.tube( at, { at.x, tall * 0.55f, at.z }, 0.03f, 3, rgb( 70, 120, 60 ) );
            stem( m, { { at.x, tall * 0.45f, at.z }, { at.x, tall * 0.7f, at.z }, { at.x, tall * 1.1f, at.z } }, { 0.09f, 0.12f, 0.015f }, 5,
                  flower, flower, seed );
            bentBlade( m, at, a + 1.2f, 0.22f, 0.3f, 0.4f, rgb( 66, 108, 56 ), rgb( 90, 140, 70 ) );
        }
        return true;
    default: return false;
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
        conifer( m, h * 0.5f, h + 3.0f, 4.4f, 6, 9, Paint{ rgb( 38, 76, 46 ), false }, 0.0f, seed );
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
            frond( m, Vector3{ 0, h, 0 }, a, 2.5f, up, 1.5f, 0.55f, 3, Paint{ i % 2 ? rgb( 90, 160, 56 ) : rgb( 108, 174, 62 ), false } );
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
        hedge( m, Paint{ rgb( 70, 112, 52 ), false }, seed );
        return true;
    default: return buildOdd( kind, v, seed, m );
    }
}

/** @brief A part of a crown in the crown's own measure: x and z in crown radii, y in crown heights from its foot. */
struct Part
{
    float m_x;    ///< its middle, across
    float m_y;    ///< its middle, up
    float m_z;    ///< its middle, along
    float m_rx;   ///< its radius across
    float m_ry;   ///< its radius up
    float m_rz;   ///< its radius along
};

/**
 * @brief The parts of a form's crown, the biggest first.
 * @param[in] form  the form
 * @return them (at most five)
 */
std::vector<Part> partsOf( CrownE form )
{
    switch ( form )
    {
    case CrownE::BALL:
        return { { 0, 0.5f, 0, 0.82f, 0.5f, 0.82f }, { 0.42f, 0.7f, 0.3f, 0.52f, 0.3f, 0.52f }, { -0.5f, 0.4f, -0.3f, 0.5f, 0.32f, 0.5f },
                 { 0.3f, 0.36f, -0.52f, 0.46f, 0.3f, 0.46f }, { -0.35f, 0.62f, 0.45f, 0.48f, 0.3f, 0.48f } };
    case CrownE::DOME:
    case CrownE::GNARL:
        return { { 0, 0.46f, 0, 0.74f, 0.46f, 0.74f }, { 0.5f, 0.4f, 0.28f, 0.5f, 0.34f, 0.5f }, { -0.52f, 0.36f, -0.18f, 0.48f, 0.34f, 0.46f },
                 { -0.1f, 0.74f, -0.32f, 0.5f, 0.27f, 0.48f }, { -0.18f, 0.5f, 0.56f, 0.45f, 0.32f, 0.43f } };
    case CrownE::OVAL:
        return { { 0, 0.48f, 0, 0.76f, 0.48f, 0.76f }, { 0.05f, 0.8f, 0.05f, 0.5f, 0.22f, 0.5f }, { 0.34f, 0.3f, 0.22f, 0.56f, 0.28f, 0.54f },
                 { -0.36f, 0.42f, -0.14f, 0.54f, 0.3f, 0.52f }, { -0.1f, 0.62f, 0.34f, 0.5f, 0.25f, 0.48f } };
    case CrownE::VASE:
        return { { 0, 0.74f, 0, 0.66f, 0.26f, 0.66f }, { 0.55f, 0.62f, 0.22f, 0.45f, 0.3f, 0.45f }, { -0.56f, 0.6f, -0.18f, 0.44f, 0.3f, 0.44f },
                 { -0.05f, 0.45f, 0.45f, 0.4f, 0.32f, 0.4f }, { 0.12f, 0.4f, -0.42f, 0.38f, 0.32f, 0.38f } };
    case CrownE::OPEN:
        return { { 0, 0.76f, 0, 0.52f, 0.24f, 0.52f }, { -0.6f, 0.45f, -0.28f, 0.42f, 0.22f, 0.42f }, { 0.6f, 0.52f, 0.22f, 0.42f, 0.22f, 0.42f },
                 { 0.05f, 0.3f, 0.56f, 0.36f, 0.19f, 0.36f }, { 0.18f, 0.5f, -0.58f, 0.36f, 0.2f, 0.36f } };
    case CrownE::SLIM:
        return { { 0, 0.5f, 0, 0.74f, 0.32f, 0.74f }, { -0.3f, 0.26f, 0.22f, 0.58f, 0.24f, 0.58f }, { 0.22f, 0.77f, -0.1f, 0.56f, 0.23f, 0.56f },
                 { 0.34f, 0.3f, -0.3f, 0.48f, 0.2f, 0.48f } };
    case CrownE::UMBRELLA:
        return { { 0, 0.55f, 0, 0.74f, 0.45f, 0.74f }, { 0.64f, 0.42f, 0.18f, 0.38f, 0.32f, 0.38f }, { -0.64f, 0.45f, -0.14f, 0.38f, 0.33f, 0.38f },
                 { 0.06f, 0.45f, -0.64f, 0.38f, 0.31f, 0.36f }, { -0.14f, 0.42f, 0.64f, 0.37f, 0.31f, 0.36f } };
    case CrownE::FLAT:
        return { { 0, 0.62f, 0, 0.78f, 0.36f, 0.78f }, { 0.62f, 0.5f, 0.3f, 0.4f, 0.28f, 0.4f }, { -0.62f, 0.48f, -0.2f, 0.4f, 0.28f, 0.4f },
                 { -0.1f, 0.5f, 0.64f, 0.38f, 0.27f, 0.38f }, { 0.2f, 0.52f, -0.62f, 0.38f, 0.27f, 0.38f } };
    case CrownE::CLOUD:
    case CrownE::SCOTS:
        return { { 0.05f, 0.86f, 0, 0.6f, 0.17f, 0.6f }, { -0.58f, 0.55f, -0.1f, 0.46f, 0.14f, 0.46f }, { 0.62f, 0.4f, 0.08f, 0.45f, 0.13f, 0.45f },
                 { 0.05f, 0.2f, 0.56f, 0.4f, 0.12f, 0.4f }, { 0.0f, 0.62f, -0.52f, 0.4f, 0.13f, 0.4f } };
    case CrownE::CEDAR:
        return { { 0, 0.1f, 0, 1.0f, 0.1f, 0.9f }, { 0.08f, 0.37f, 0.05f, 0.78f, 0.1f, 0.72f }, { -0.06f, 0.64f, -0.04f, 0.56f, 0.1f, 0.52f },
                 { 0, 0.9f, 0, 0.34f, 0.1f, 0.34f } };
    case CrownE::BOTTLE:
        return { { 0, 0.55f, 0, 0.66f, 0.4f, 0.66f }, { 0.58f, 0.42f, 0.18f, 0.42f, 0.3f, 0.42f }, { -0.58f, 0.48f, -0.14f, 0.42f, 0.3f, 0.42f },
                 { 0.05f, 0.55f, -0.55f, 0.4f, 0.28f, 0.4f } };
    case CrownE::WEEP:
        return { { 0, 0.66f, 0, 0.72f, 0.34f, 0.72f }, { 0.36f, 0.56f, 0.34f, 0.5f, 0.3f, 0.5f }, { -0.42f, 0.52f, -0.2f, 0.5f, 0.3f, 0.5f },
                 { -0.12f, 0.8f, -0.12f, 0.48f, 0.2f, 0.48f } };
    case CrownE::SHRUB: return { { 0, 0.55f, 0, 0.95f, 0.5f, 0.95f } };
    default:   // SPREAD, BANYAN
        return { { 0, 0.52f, 0, 0.66f, 0.45f, 0.66f }, { 0.6f, 0.44f, 0.2f, 0.45f, 0.33f, 0.45f }, { -0.6f, 0.4f, -0.16f, 0.45f, 0.33f, 0.45f },
                 { 0.06f, 0.7f, -0.42f, 0.46f, 0.3f, 0.44f }, { -0.1f, 0.36f, 0.58f, 0.42f, 0.3f, 0.42f } };
    }
}

/**
 * @brief A small ball of leaves of twenty faces, for the copies further out.
 * @param[in,out] m      the mesh
 * @param[in]     lump   where and how big
 * @param[in]     crown  the whole crown
 * @param[in]     seed   its shape
 */
void leafBlob( MeshBuilder &m, const Lump &lump, const Crown &crown, unsigned seed )
{
    const float          t = 1.6180339887f;
    const Vector3        v[12] = { { -1, t, 0 }, { 1, t, 0 },  { -1, -t, 0 }, { 1, -t, 0 }, { 0, -1, t },  { 0, 1, t },
                                   { 0, -1, -t }, { 0, 1, -t }, { t, 0, -1 },  { t, 0, 1 },  { -t, 0, -1 }, { -t, 0, 1 } };
    static const int     f[20][3] = { { 0, 11, 5 }, { 0, 5, 1 },  { 0, 1, 7 },   { 0, 7, 10 }, { 0, 10, 11 },
                                      { 1, 5, 9 },  { 5, 11, 4 }, { 11, 10, 2 }, { 10, 7, 6 }, { 7, 1, 8 },
                                      { 3, 9, 4 },  { 3, 4, 2 },  { 3, 2, 6 },   { 3, 6, 8 },  { 3, 8, 9 },
                                      { 4, 9, 5 },  { 2, 4, 11 }, { 6, 2, 10 },  { 8, 6, 7 },  { 9, 8, 1 } };
    const Paint  paint{ {}, true };
    const size_t first = m.vertexCount();
    for ( const auto &tri : f )
    {
        Vector3 p[3], n[3];
        Color   c[3];
        for ( int k = 0; k < 3; ++k )
        {
            const Vector3 d = Vector3Normalize( v[tri[k]] );
            const float   h = hashFloat( seed, static_cast<uint64_t>( tri[k] ) ), r = 0.92f + 0.26f * h;
            p[k] = { lump.m_at.x + d.x * lump.m_radius.x * r, std::max( 0.0f, lump.m_at.y + d.y * lump.m_radius.y * r ),
                     lump.m_at.z + d.z * lump.m_radius.z * r };
            n[k] = leafNormal( d, p[k], lump, crown );
            c[k] = paint.at( lump.m_shade * leafLight( p[k], crown ) * ( 0.92f + 0.16f * h ) );
        }
        m.triSmooth( p[0], p[1], p[2], n[0], n[1], n[2], c[0], c[1], c[2] );
    }
    m.leaves( first );
}

/**
 * @brief Little diamonds of key colour B over the surface of a crown's parts: candles, flowers, fruit.
 * @param[in,out] m      the mesh
 * @param[in]     lumps  the parts
 * @param[in]     count  how many (two triangles each)
 * @param[in]     size   half their width
 * @param[in]     moss   long strands hanging under the parts instead
 * @param[in]     seed   where
 */
void spots( MeshBuilder &m, const std::vector<Lump> &lumps, int count, float size, bool moss, unsigned seed )
{
    for ( int i = 0; i < count; ++i )
    {
        const Lump &l = lumps[static_cast<size_t>( i ) % lumps.size()];
        const float y = moss ? -0.55f - 0.3f * hashFloat( seed, static_cast<uint64_t>( i ) )
                             : -0.35f + 1.25f * hashFloat( seed, static_cast<uint64_t>( i ) );
        const float a = Tau * hashFloat( seed + 1, static_cast<uint64_t>( i ) ), r = std::sqrt( std::max( 0.0f, 1.0f - y * y ) );
        const Vector3 c = { l.m_at.x + std::cos( a ) * r * l.m_radius.x * 1.02f, l.m_at.y + std::min( y, 0.98f ) * l.m_radius.y * 1.04f,
                            l.m_at.z + std::sin( a ) * r * l.m_radius.z * 1.02f };
        const Vector3 s = { -std::sin( a ) * size, 0, std::cos( a ) * size };
        const float   low = moss ? 1.1f + hashFloat( seed + 2, static_cast<uint64_t>( i ) ) : size;
        const Vector3 top = { c.x, c.y + size, c.z }, foot = { c.x, std::max( 0.05f, c.y - low ), c.z };
        m.tri( Vector3Subtract( c, s ), Vector3Add( c, s ), top, keyB() );
        m.tri( Vector3Add( c, s ), Vector3Subtract( c, s ), foot, keyB( 0.82f ) );
    }
}

/**
 * @brief A fan palm's leaf: wedges round a point at the end of its stalk, slit towards the rim.
 * @param[in,out] m       the mesh
 * @param[in]     from    the top of the trunk
 * @param[in]     around  the stalk's direction
 * @param[in]     lift    how steeply it rises (rad)
 * @param[in]     size    the fan's radius
 * @param[in]     wedges  how many
 * @param[in]     paint   its colour
 */
void fanLeaf( MeshBuilder &m, Vector3 from, float around, float lift, float size, int wedges, const Paint &paint )
{
    const Vector3 d = { std::cos( around ) * std::cos( lift ), std::sin( lift ), std::sin( around ) * std::cos( lift ) };
    const Vector3 side = { -std::sin( around ), 0, std::cos( around ) };
    const Vector3 c = Vector3Add( from, Vector3Scale( d, size * 0.75f ) );
    m.tri( Vector3Add( from, Vector3Scale( side, 0.07f ) ), Vector3Subtract( from, Vector3Scale( side, 0.07f ) ), c, paint.at( 0.7f ) );
    auto rim = [&]( float u )
    {
        const float a = ( u - 0.5f ) * 3.8f;
        Vector3     p = Vector3Add( c, Vector3Add( Vector3Scale( d, std::cos( a ) * size ), Vector3Scale( side, std::sin( a ) * size ) ) );
        p.y -= size * 0.28f * ( 1.0f - std::cos( a ) * 0.3f );
        return p;
    };
    for ( int i = 0; i < wedges; ++i )
    {
        const float u0 = static_cast<float>( i ) / static_cast<float>( wedges ), u1 = static_cast<float>( i + 1 ) / static_cast<float>( wedges );
        m.tri( c, rim( u0 ), rim( u1 ), paint.at( i % 2 ? 1.0f : 0.8f ) );
        m.fronded( { 0.5f * ( u0 + u1 ), u0, u1 }, { 0.0f, 1.0f, 1.0f } );
    }
}

/**
 * @brief The conifer's copies further out: tiers of plain cones, their normals running round.
 * @param[in,out] m       the mesh
 * @param[in]     foot    the lowest edge's height
 * @param[in]     top     the tip
 * @param[in]     radius  of the lowest tier
 * @param[in]     tiers   how many
 * @param[in]     sides   round about
 * @param[in]     turn    the first corner
 */
void cones( MeshBuilder &m, float foot, float top, float radius, int tiers, int sides, float turn )
{
    const Paint  paint{ {}, true };
    const float  step = ( top - foot ) / ( static_cast<float>( tiers ) + 0.9f );
    const size_t first = m.vertexCount();
    for ( int t = 0; t < tiers; ++t )
    {
        const float f = static_cast<float>( t ) / static_cast<float>( tiers );
        const float r = radius * ( 1.0f - 0.7f * f ), y = foot + step * static_cast<float>( t );
        const float apex = t == tiers - 1 ? top : y + step * 1.9f;
        for ( int i = 0; i < sides; ++i )
        {
            const float   a = turn + Tau * static_cast<float>( i ) / static_cast<float>( sides ) + 0.55f * static_cast<float>( t );
            const float   b = a + Tau / static_cast<float>( sides );
            const Vector3 na = Vector3Normalize( { std::cos( a ), 0.5f, std::sin( a ) } ),
                          nb = Vector3Normalize( { std::cos( b ), 0.5f, std::sin( b ) } );
            const Color   edge = paint.at( 0.7f + 0.2f * f ), high = paint.at( 0.95f );
            // (Every corner reaches and hangs its own way: no star.)
            const float ra = r * ( 0.82f + 0.3f * hashFloat( 77u, static_cast<uint64_t>( t * 32 + i ) ) );
            const float rb = r * ( 0.82f + 0.3f * hashFloat( 77u, static_cast<uint64_t>( t * 32 + ( i + 1 ) % sides ) ) );
            const float ya = y - step * 0.3f * hashFloat( 78u, static_cast<uint64_t>( t * 32 + i ) );
            const float yb = y - step * 0.3f * hashFloat( 78u, static_cast<uint64_t>( t * 32 + ( i + 1 ) % sides ) );
            m.triSmooth( { std::cos( a ) * ra, std::max( 0.0f, ya ), std::sin( a ) * ra },
                         { std::cos( b ) * rb, std::max( 0.0f, yb ), std::sin( b ) * rb }, { 0, apex, 0 }, na, nb,
                         Vector3Normalize( { na.x + nb.x, 1.6f, na.z + nb.z } ), edge, edge, high );
        }
    }
    m.leaves( first );
}

/**
 * @brief One copy of a species.
 * @param[in] s     the species
 * @param[in] v     the variant
 * @param[in] lod   which copy
 * @param[in] seed  its shape
 * @return the mesh
 */
MeshBuilder buildSpecies( const FloraSpecies &s, int v, FloraLodE lod, unsigned seed )
{
    MeshBuilder m;
    const float k = v ? 1.08f : 0.94f;
    const float H = s.m_height * k, R = s.m_width * 0.5f * ( v ? 0.96f : 1.04f ), T = s.m_trunk * k;
    const float girth = clampf( H * 0.027f, 0.07f, 0.42f );
    const float turn = 0.8f + 2.1f * static_cast<float>( v );
    const bool  near = lod == FloraLodE::NEAR, mid = lod == FloraLodE::MID;
    const bool  dots = s.m_dots.a != 0;
    const Paint leaf{ {}, true };
    const Color bark = s.m_bark, patch = s.m_patch;
    auto        h = [&]( int i ) { return hashFloat( seed, static_cast<uint64_t>( i ) ); };
    switch ( s.m_form )
    {
    case CrownE::FIR:
    case CrownE::SPIRE:
    case CrownE::LARCH:
    case CrownE::NORFOLK:
    {
        const float foot = std::max( 0.4f, T * 0.85f );
        const int   sides = near ? 3 + 1 : 3;
        stem( m, { { 0, 0, 0 }, { 0, foot + ( H - foot ) * ( s.m_form == CrownE::NORFOLK ? 0.9f : 0.25f ), 0 } }, { girth, girth * 0.6f },
              near ? sides + 2 : sides, bark, patch, seed );
        if ( near )
        {
            if ( s.m_form == CrownE::FIR )   // broad, dense, blunt at the top, its boughs nearly level
                conifer( m, foot, H, R, 5, 14, leaf, 0.0f, seed, 0.2f, 0.6f, 1.7f );
            else if ( s.m_form == CrownE::SPIRE )   // a narrow spruce, many tiers of hanging boughs
                conifer( m, foot, H, R * 0.9f, 7, 11, leaf, 0.0f, seed, 0.65f, 0.82f, 1.9f );
            else if ( s.m_form == CrownE::LARCH )   // airy, gaps between its tiers
                conifer( m, foot, H, R, 6, 10, leaf, 0.0f, seed, 0.4f, 0.74f, 1.15f );
            else   // the flat regular storeys of a Norfolk pine
                conifer( m, foot, H, R, 7, 10, leaf, 0.0f, seed, 0.05f, 0.8f, 1.05f );
        }
        else
            cones( m, foot, H, R * 0.92f, mid ? 3 : 2, mid ? 11 : 8, turn );
        break;
    }
    case CrownE::COLUMN:
        stem( m, { { 0, 0, 0 }, { 0, T + 0.6f, 0 } }, { girth, girth * 0.8f }, near ? 6 : 3, bark, patch, seed );
        column( m, T * 0.9f, H, R, near ? 9 : mid ? 6 : 5, near ? 12 : mid ? 5 : 3, leaf, seed );
        break;
    case CrownE::ARAUCARIA:
    {
        stem( m, { { 0, 0, 0 }, { 0, H * 0.55f, 0 }, { 0, H * 0.92f, 0 } }, { girth, girth * 0.65f, girth * 0.25f }, near ? 7 : 3, bark, patch,
              seed );
        std::vector<Lump> tips;
        const int         whorls[3] = { 5, 4, 2 };
        for ( int w = 0; w < ( lod == FloraLodE::FAR ? 1 : 3 ); ++w )
            for ( int i = 0; i < ( near ? whorls[w] : mid ? 2 : 1 ); ++i )
            {
                const float   a = turn + Tau * static_cast<float>( i ) / static_cast<float>( whorls[w] ) + static_cast<float>( w );
                const float   y = T + ( H - T ) * 0.34f * static_cast<float>( w ), r = R * ( 1.0f - 0.24f * static_cast<float>( w ) );
                const Vector3 end = { std::cos( a ) * r, y + ( H - T ) * 0.2f, std::sin( a ) * r };
                if ( near )
                    stem( m, { { 0, y, 0 }, { end.x * 0.65f, y - 0.1f, end.z * 0.65f }, end }, { girth * 0.4f, girth * 0.3f, girth * 0.18f }, 3,
                          bark, bark, seed );
                tips.push_back( { end, { R * 0.3f, R * 0.34f, R * 0.3f }, 0.86f } );
            }
        tips.push_back( { { 0, H * 0.93f, 0 }, { R * 0.34f, H * 0.07f, R * 0.34f }, 0.94f } );
        if ( !near )
            for ( Lump &l : tips ) l.m_radius = Vector3Scale( l.m_radius, mid ? 1.5f : 2.0f );
        for ( size_t i = 0; i < tips.size() && i < ( lod == FloraLodE::FAR ? 2u : mid ? 4u : 12u ); ++i )
            leafBlob( m, tips[tips.size() - 1 - i], Crown{ tips[tips.size() - 1 - i].m_at, tips[tips.size() - 1 - i].m_radius },
                      seed + static_cast<unsigned>( i ) );
        break;
    }
    case CrownE::COCONUT:
    case CrownE::ROYAL:
    case CrownE::OILPALM:
    case CrownE::ARECA:
    {
        const int   stems = s.m_form == CrownE::ARECA ? ( near ? 3 : mid ? 2 : 1 ) : 1;
        const float reach = R * 1.08f;
        for ( int c = 0; c < stems; ++c )
        {
            const float   a = turn + 2.1f * static_cast<float>( c );
            const float   lean = s.m_form == CrownE::COCONUT ? H * 0.16f : s.m_form == CrownE::ARECA ? R * 0.35f : 0.0f;
            const Vector3 top = { std::cos( a ) * lean, T * ( 1.0f - 0.13f * static_cast<float>( c ) ), std::sin( a ) * lean };
            const float   thick = s.m_form == CrownE::OILPALM ? girth * 1.9f : s.m_form == CrownE::ARECA ? girth * 0.6f : girth * 1.1f;
            if ( near && s.m_form != CrownE::ROYAL )
                palmTrunk( m, top, lean * 0.6f, thick, s.m_form == CrownE::ARECA ? 3 : 6, bark );
            else
                stem( m, { { 0, 0, 0 }, { top.x * 0.3f, T * 0.5f, top.z * 0.3f }, top }, { thick * 1.3f, thick, thick * 0.75f }, near ? 8 : 3, bark,
                      patch, seed );
            Vector3 head = top;
            if ( s.m_form == CrownE::ROYAL )
            {   // The smooth green shaft above the pale trunk.
                head.y += H * 0.11f;
                stem( m, { top, head }, { thick * 0.8f, thick * 0.45f }, near ? 8 : 3, rgb( 92, 150, 64 ), rgb( 92, 150, 64 ), seed );
            }
            const int fronds = s.m_form == CrownE::OILPALM ? ( near ? 14 : mid ? 9 : 6 ) : s.m_form == CrownE::ARECA ? ( near ? 6 : mid ? 4 : 5 )
                                                                                                                    : ( near ? 9 : mid ? 7 : 6 );
            const int pieces = near ? ( s.m_form == CrownE::ARECA ? 2 : 3 ) : mid ? 2 : 1;
            for ( int i = 0; i < fronds; ++i )
            {
                const float ang = turn + 2.39996f * static_cast<float>( i + c * 2 );
                const int   level = i % 3;
                const float len = reach * ( level == 0 ? 0.82f : 1.0f ) * ( s.m_form == CrownE::ARECA ? 0.8f : 1.0f );
                frond( m, head, ang, len, len * ( level == 0 ? 0.55f : level == 1 ? 0.32f : 0.16f ), len * ( level == 0 ? 0.3f : 0.62f ),
                       reach * ( near ? 0.24f : 0.28f ), pieces, leaf );
            }
            if ( near && dots && s.m_form != CrownE::ARECA )
                for ( int i = 0; i < 4; ++i )
                {
                    const float b = Tau * static_cast<float>( i ) / 4.0f;
                    nut( m, Vector3Add( head, Vector3{ std::cos( b ) * ( thick + 0.14f ), -0.3f, std::sin( b ) * ( thick + 0.14f ) } ), 0.2f, keyB() );
                }
        }
        break;
    }
    case CrownE::FANPALM:
    case CrownE::DOUM:
    {
        const int crowns = s.m_form == CrownE::DOUM ? 2 : 1;
        if ( crowns == 2 ) stem( m, { { 0, 0, 0 }, { 0, T, 0 } }, { girth * 1.3f, girth }, near ? 7 : 3, bark, patch, seed );
        for ( int c = 0; c < crowns; ++c )
        {
            const float   side = c ? -1.0f : 1.0f;
            const Vector3 top = crowns == 2 ? Vector3{ side * R * 0.55f, H - R * 0.55f - static_cast<float>( c ) * 0.6f, side * 0.3f }
                                            : Vector3{ 0, T, 0 };
            if ( crowns == 2 )
                stem( m, { { 0, T, 0 }, top }, { girth, girth * 0.75f }, near ? 6 : 3, bark, patch, seed );
            else if ( near )
                palmTrunk( m, top, 0.15f, girth * 1.2f, 6, bark );
            else
                stem( m, { { 0, 0, 0 }, top }, { girth * 1.3f, girth * 0.9f }, 3, bark, patch, seed );
            const int   fans = near ? ( crowns == 2 ? 8 : 12 ) : mid ? 6 : ( crowns == 2 ? 3 : 5 );
            const float size = R * ( crowns == 2 ? 0.45f : 0.58f );
            for ( int i = 0; i < fans; ++i )
                fanLeaf( m, top, turn + 2.39996f * static_cast<float>( i ), 0.95f - 1.35f * static_cast<float>( i ) / static_cast<float>( fans ),
                         size, near ? 8 : mid ? 5 : 3, leaf );
        }
        break;
    }
    case CrownE::SAGUARO:
    {
        const Paint skin{ {}, true };
        const int   sides = near ? 9 : mid ? 5 : 4, caps = near ? 1 : 0;
        const float foot = caps ? R * 0.26f : 0.0f;   // (a rounded end reaches a radius beyond its point)
        m.limb( { 0, foot, 0 }, { 0, H, 0 }, R * 0.26f, R * 0.22f, sides, skin.at( 0.9f ), {}, caps );
        for ( int i = 0; i < ( lod == FloraLodE::FAR ? 1 : 2 + v ); ++i )
        {
            const float   a = turn + 2.6f * static_cast<float>( i ), y = H * ( 0.38f + 0.13f * static_cast<float>( i ) );
            const Vector3 elbow = { std::cos( a ) * R * 0.75f, y + 0.1f, std::sin( a ) * R * 0.75f };
            m.limb( { 0, y, 0 }, elbow, R * 0.15f, R * 0.15f, near ? 6 : 4, skin.at( 0.82f ), {}, near ? 1 : 0 );
            m.limb( elbow, { elbow.x, y + H * 0.28f, elbow.z }, R * 0.16f, R * 0.13f, near ? 6 : 4, skin.at( 0.96f ), {}, near ? 1 : 0 );
        }
        if ( near && dots ) spots( m, { { { 0, H, 0 }, { R * 0.22f, 0.25f, R * 0.22f }, 1.0f } }, 5, 0.09f, false, seed );
        break;
    }
    case CrownE::OCOTILLO:
    {
        const int canes = near ? 11 : mid ? 7 : 5;
        for ( int i = 0; i < canes; ++i )
        {
            const float   a = 2.39996f * static_cast<float>( i ), out = R * ( 0.35f + 0.65f * h( i ) ), up = H * ( 0.7f + 0.3f * h( i + 20 ) );
            const Vector3 mid_ = { std::cos( a ) * out * 0.45f, up * 0.55f, std::sin( a ) * out * 0.45f };
            const Vector3 tip = { std::cos( a + 0.15f ) * out, up, std::sin( a + 0.15f ) * out };
            stem( m, { { 0, 0, 0 }, mid_, tip }, { 0.06f, 0.05f, 0.03f }, 3, keyA( 0.8f ), keyA( 0.8f ), seed );
            if ( near && dots ) nut( m, { tip.x, tip.y + 0.12f, tip.z }, 0.1f, keyB() );
        }
        break;
    }
    case CrownE::SHRUB:
    {
        const Lump  lump{ { 0, H * 0.46f, 0 }, { R, H * 0.56f, R }, 0.95f };
        const Crown crown = crownOf( { lump } );
        if ( near )
        {
            bush( m, Vector3{ R * 0.9f, H * 0.6f, R * 0.9f }, leaf, seed );
            if ( dots ) spots( m, { lump }, 22, 0.1f, false, seed + 7 );
        }
        else
        {
            leafBlob( m, lump, crown, seed );
            if ( mid && dots ) spots( m, { lump }, 8, 0.14f, false, seed + 7 );
        }
        break;
    }
    default:
    {
        const float       C = H - T;
        std::vector<Lump> lumps;
        for ( const Part &p : partsOf( s.m_form ) )
        {
            const size_t i = lumps.size();
            const float  j = 0.9f + 0.2f * h( static_cast<int>( i ) + 30 );
            const float  c = std::cos( turn ), sn = std::sin( turn );
            lumps.push_back( { { ( p.m_x * c - p.m_z * sn ) * R, T + p.m_y * C, ( p.m_x * sn + p.m_z * c ) * R },
                               { p.m_rx * R * j, p.m_ry * C * j, p.m_rz * R * j },
                               0.78f + 0.16f * p.m_y + 0.05f * ( h( static_cast<int>( i ) + 40 ) - 0.5f ) } );
        }
        const Crown crown = crownOf( lumps );
        const bool  bottle = s.m_form == CrownE::BOTTLE;
        const float lean = s.m_form == CrownE::GNARL ? 0.5f : s.m_form == CrownE::SPREAD ? 0.28f : 0.12f;
        if ( near )
        {
            Broadleaf t;
            t.m_seed = seed;
            t.m_leaf = leaf;
            t.m_bark = bark, t.m_patch = patch;
            t.m_trunk = std::max( T + C * ( s.m_form == CrownE::SCOTS ? 0.35f : s.m_form == CrownE::CEDAR ? 0.55f : 0.14f ), 0.5f );
            t.m_girth = girth * ( s.m_form == CrownE::GNARL ? 1.5f : s.m_form == CrownE::BANYAN ? 1.6f : 1.0f );
            t.m_lean = lean;
            t.m_boughs = s.m_form == CrownE::CEDAR ? 0 : 4;
            t.m_tuft = s.m_form == CrownE::CLOUD ? 0.35f : clampf( R * 0.16f, 0.2f, 0.7f );
            t.m_lumps = lumps;
            size_t extra = dots ? 40 : 0;
            if ( s.m_form == CrownE::WEEP ) extra += 56;
            if ( s.m_form == CrownE::BANYAN ) extra += 24;
            if ( bottle )
            {   // The swollen trunk in place of the plain one.
                stem( m, { { 0, 0, 0 }, { 0, T * 0.3f, 0 }, { 0, T * 0.7f, 0 }, { 0, T, 0 } },
                      { girth * 2.0f, girth * 2.7f, girth * 1.5f, girth * 0.7f }, 9, bark, patch, seed );
                extra += 54;
                t.m_trunk = T * 0.9f, t.m_girth = girth * 0.7f, t.m_lean = 0.0f;
            }
            broadleaf( m, t, TreeBudget - extra );
            if ( dots ) spots( m, lumps, 20, s.m_moss ? 0.09f : clampf( R * 0.045f, 0.09f, 0.18f ), s.m_moss, seed + 7 );
            if ( s.m_form == CrownE::WEEP )
                for ( int i = 0; i < 14; ++i )
                    curtain( m, 2.39996f * static_cast<float>( i ), R * ( 0.66f + 0.34f * h( i + 50 ) ), R * 0.5f,
                             T + C * ( 0.68f - 0.24f * h( i + 90 ) ), std::max( 0.5f, T * ( 0.3f + 0.7f * h( i + 130 ) ) ) );
            if ( s.m_form == CrownE::BANYAN )
                for ( float a : { 0.4f, 2.0f, 3.6f, 5.1f } )
                    stem( m, { { std::cos( a ) * R * 0.34f, 0, std::sin( a ) * R * 0.34f }, { std::cos( a ) * R * 0.22f, T + C * 0.35f, std::sin( a ) * R * 0.22f } },
                          { 0.09f, 0.06f }, 3, bark, bark, seed );
        }
        else
        {
            const float g = girth * ( bottle ? 2.2f : 1.0f );
            stem( m, { { 0, 0, 0 }, { 0, T + C * ( s.m_form == CrownE::SCOTS ? 0.8f : 0.3f ), 0 } }, { g, g * 0.6f }, mid ? 4 : 3, bark, bark, seed );
            if ( mid )
            {
                for ( size_t i = 0; i < lumps.size() && i < 3; ++i ) leafBlob( m, lumps[i], crown, seed + static_cast<unsigned>( i ) );
                if ( dots ) spots( m, lumps, 6, clampf( R * 0.07f, 0.14f, 0.3f ), s.m_moss, seed + 7 );
            }
            else
            {   // Two parts: the middle one grown to the crown, and the one furthest out of it.
                Lump whole = lumps[0];
                const bool airy = s.m_form == CrownE::OPEN || s.m_form == CrownE::CLOUD || s.m_form == CrownE::SCOTS || s.m_form == CrownE::CEDAR;
                whole.m_radius = Vector3Scale( whole.m_radius, airy ? 1.25f : 1.18f );
                leafBlob( m, whole, crown, seed );
                if ( lumps.size() > 1 ) leafBlob( m, lumps[1], crown, seed + 1 );
            }
        }
        break;
    }
    }
    m.swayFrom( 0, std::max( 0.5f, T * 0.8f ), H, 0.12f );
    m.snowsOver();
    return m;
}

/**
 * @brief A species without its leaves: the trunk, the boughs and fine twigs where its crown would be.
 * @param[in] s     the species
 * @param[in] v     the variant
 * @param[in] lod   which copy
 * @param[in] seed  its shape
 * @return the mesh
 */
MeshBuilder buildBare( const FloraSpecies &s, int v, FloraLodE lod, unsigned seed )
{
    MeshBuilder m;
    const float k = v ? 1.08f : 0.94f;
    const float H = s.m_height * k, R = s.m_width * 0.5f, T = s.m_trunk * k, C = H - T;
    const float girth = clampf( H * 0.027f, 0.06f, 0.42f );
    const bool  near = lod == FloraLodE::NEAR, mid = lod == FloraLodE::MID;
    const bool  larch = s.m_form == CrownE::LARCH, shrub = s.m_form == CrownE::SHRUB;
    const Color grey = { 108, 98, 90, 255 };
    const Color bough = lerpColor( s.m_bark, grey, 0.5f ), twig = lerpColor( bough, Color{ 70, 60, 56, 255 }, 0.4f );
    auto        h = [&]( int i ) { return hashFloat( seed, static_cast<uint64_t>( i ) ); };
    const float fork = larch ? H : T + C * 0.35f;
    if ( !shrub )
        stem( m, { { 0, 0, 0 }, { 0, fork * 0.6f, 0 }, { 0, fork, 0 } }, { girth, girth * 0.75f, girth * ( larch ? 0.15f : 0.45f ) },
              near ? 7 : mid ? 4 : 3, s.m_bark, s.m_patch, seed );
    const std::vector<Part> parts = partsOf( s.m_form );
    const int               boughs = near ? ( larch ? 10 : 7 ) : mid ? 5 : 4;
    const int               twigs = near ? 6 : mid ? 2 : 1;
    const float             wide = near ? 0.035f : mid ? 0.07f : 0.13f;
    for ( int i = 0; i < boughs; ++i )
    {
        const float a = 2.39996f * static_cast<float>( i ) + h( i );
        Vector3     from = { 0, shrub ? 0.15f : T * 0.8f + C * 0.3f * h( i + 20 ), 0 }, to;
        if ( larch )
        {
            const float f = static_cast<float>( i ) / static_cast<float>( boughs );
            from.y = T * 0.8f + ( H - T ) * f;
            to = { std::cos( a ) * R * ( 1.0f - 0.7f * f ), from.y + 0.2f, std::sin( a ) * R * ( 1.0f - 0.7f * f ) };
        }
        else
        {
            const Part &p = parts[static_cast<size_t>( i ) % parts.size()];
            const float spread = parts.size() > 1 ? 0.55f : 0.8f;
            to = { p.m_x * R + std::cos( a ) * p.m_rx * R * spread, T + C * clampf( p.m_y + p.m_ry * ( h( i + 40 ) - 0.2f ), 0.15f, 0.97f ),
                   p.m_z * R + std::sin( a ) * p.m_rz * R * spread };
        }
        const Vector3 elbow = { lerpf( from.x, to.x, 0.45f ), lerpf( from.y, to.y, 0.65f ), lerpf( from.z, to.z, 0.45f ) };
        const float   thick = girth * ( larch ? 0.22f : 0.42f );
        if ( near || mid )
            stem( m, { from, elbow, to }, { thick, thick * 0.55f, 0.02f }, 3, bough, bough, seed );
        else
            stem( m, { from, to }, { thick, 0.04f }, 3, bough, bough, seed );
        for ( int t = 0; t < twigs; ++t )
        {
            const float   f = ( static_cast<float>( t ) + 0.6f ) / static_cast<float>( twigs );
            const Vector3 root = Vector3Lerp( elbow, to, f );
            const float   p = a + 2.1f * static_cast<float>( t ) + 1.3f * h( i * 11 + t );
            const float   len = R * ( 0.22f + 0.2f * h( i * 13 + t ) );
            const Vector3 end = { root.x + std::cos( p ) * len, std::max( 0.05f, root.y + len * ( larch ? -0.2f : 0.15f + 0.8f * h( i * 17 + t ) ) ),
                                  root.z + std::sin( p ) * len };
            const Vector3 side = { -std::sin( p ) * wide, 0, std::cos( p ) * wide };
            m.tri( Vector3Add( root, side ), Vector3Subtract( root, side ), end, twig );
        }
    }
    m.swayFrom( 0, std::max( 0.5f, T * 0.8f ), H, 0.06f );
    m.snowsOver();
    return m;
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
        for ( int i = 0; i < 16; ++i )
        {
            const float h = hashFloat( t.m_seed + 3, static_cast<uint64_t>( i ) );
            curtain( m, 2.39996f * static_cast<float>( i ), ( 1.7f + 1.0f * h ) * s, 1.15f * s, ( 5.6f - 0.8f * h ) * s,
                     ( 2.6f + 1.1f * hashFloat( t.m_seed + 4, static_cast<uint64_t>( i ) ) ) * s );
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
        for ( int k = 0; k < 8; ++k )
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

namespace
{

constexpr size_t PerPlant = static_cast<size_t>( FloraVariants ) * 3;   ///< models a species: variants times details

/** @return the plants' models, in leaf */
PerSpecies &inLeaf()
{
    static PerSpecies meshes( floraSpecies().size(), PerPlant );
    return meshes;
}

/** @return and leafless */
PerSpecies &leafless()
{
    static PerSpecies meshes( floraSpecies().size(), PerPlant );
    return meshes;
}

/**
 * @brief Where a model lies among a species'.
 * @param[in] variant  which
 * @param[in] lod      how fine
 * @return its place
 */
size_t plantAt( int variant, FloraLodE lod )
{
    return static_cast<size_t>( variant < 0 ? -variant : variant ) % FloraVariants * 3 + static_cast<size_t>( lod );
}

}   // namespace

void floraMemory( MemTally &t )
{
    auto add = [&]( const MeshBuilder &m ) { t.cpu( "plants (flora)", m ); };
    inLeaf().built( add );
    leafless().built( add );
}

const MeshBuilder &floraMesh( int species, int variant, FloraLodE lod )
{
    const size_t s = static_cast<size_t>( species );
    return inLeaf().get( s,
                         [&]( MeshBuilder *out )
                         {
                             const auto &all = floraSpecies();
                             for ( int v = 0; v < FloraVariants; ++v )
                             {
                                 MeshBuilder *three = out + static_cast<size_t>( v ) * 3;
                                 for ( int l = 0; l < 3; ++l )
                                     three[l] = buildSpecies( all[s], v, static_cast<FloraLodE>( l ),
                                                              static_cast<unsigned>( 9000 + s * 40 + static_cast<size_t>( v ) * 7 ) );
                                 // (The copies further out take the close one's height, width and colour.)
                                 three[1].likenTo( three[0] );
                                 three[2].likenTo( three[0] );
                             }
                         } )[plantAt( variant, lod )];
}

const MeshBuilder &floraBare( int species, int variant, FloraLodE lod )
{
    const size_t s = static_cast<size_t>( species );
    if ( floraSpecies()[s].m_evergreen ) return floraMesh( species, variant, lod );
    return leafless().get( s,
                           [&]( MeshBuilder *out )
                           {
                               const auto &all = floraSpecies();
                               for ( int v = 0; v < FloraVariants; ++v )
                                   for ( int l = 0; l < 3; ++l )
                                       out[static_cast<size_t>( v ) * 3 + static_cast<size_t>( l )] =
                                           buildBare( all[s], v, static_cast<FloraLodE>( l ),
                                                      static_cast<unsigned>( 11000 + s * 40 + static_cast<size_t>( v ) * 7 ) );
                           } )[plantAt( variant, lod )];
}

void leafyCrown( MeshBuilder &m, Vector3 at, Vector3 radius, Color green, unsigned seed )
{
    constexpr int     Around = 6;
    std::vector<Lump> lumps{ { at, { radius.x * 0.74f, radius.y * 0.88f, radius.z * 0.74f }, 0.95f } };
    for ( int i = 0; i < Around; ++i )
    {
        const float h = hashFloat( seed + 5, static_cast<uint64_t>( i ) );
        const float a = Tau * ( static_cast<float>( i ) + 0.6f * h ) / static_cast<float>( Around );
        const float k = 0.46f + 0.1f * h;
        lumps.push_back( { { at.x + std::cos( a ) * radius.x * 0.52f, at.y + radius.y * ( i % 2 ? 0.2f : -0.2f ),
                             at.z + std::sin( a ) * radius.z * 0.52f },
                           { radius.x * k, radius.y * ( k + 0.08f ), radius.z * k },
                           0.94f + 0.12f * h } );
    }
    const Crown crown = crownOf( lumps );
    Paint       paint;
    paint.m_base = green;
    for ( size_t i = 0; i < lumps.size(); ++i )
        ball( m, lumps[i], crown, paint, seed + static_cast<unsigned>( i ) * 13u, i ? 7 : 8, i ? 4 : 5 );
    tufts( m, lumps, crown, paint, 63, clampf( std::max( radius.x, radius.z ) * 0.2f, 0.5f, 1.1f ), seed + 99u );
}

bool roundTree( PropKindE kind, int variant, MeshBuilder &m )
{
    if ( !buildProp( kind, variant, m ) ) return false;
    const float sway = treeSway( kind );
    if ( sway > 0.0f ) m.applySway( sway );
    return true;
}

}   // namespace sunstreak
