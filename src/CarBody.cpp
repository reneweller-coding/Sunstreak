/**
 * @file CarBody.cpp
 * @brief The cars' outlines and the surfaces built from them.
 * @author Rene Weller
 */
#include "CarBody.h"

#include "MathUtil.h"

#include <raymath.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace sunstreak
{

namespace
{

constexpr Color Under{ 24, 24, 28, 255 };        ///< the underside and the wheel wells
constexpr Color Trim{ 40, 40, 46, 255 };         ///< sills, bumper lips, seals
constexpr Color GlassCol{ 18, 24, 36, 255 };     ///< windows
constexpr Color HeadCol{ 255, 246, 224, 255 };   ///< headlights
constexpr Color TailCol{ 255, 24, 24, 255 };     ///< tail lights
constexpr Mat   Paint{ 0.0f, 0.55f };            ///< car paint
constexpr Mat   Glass{ 0.0f, 0.95f };            ///< windows
constexpr Mat   Chrome{ 0.0f, 0.75f };           ///< rims, rails
constexpr Mat   Dull{ 0.0f, 0.05f };             ///< rubber and plastic (below the gloss the shader takes for road)
constexpr float CapDepth = 0.045f;               ///< how far the rounded nose and tail reach beyond the last section

/** @brief A curve through points that never overshoots them (monotone cubic, Fritsch and Carlson). */
class Curve
{
public:
    /**
     * @brief Sets the points.
     * @param[in] x  where, ascending
     * @param[in] y  the values there
     */
    Curve( std::vector<float> x, std::vector<float> y ) : m_x( std::move( x ) ), m_y( std::move( y ) )
    {
        const size_t       n = m_x.size();
        std::vector<float> d( n > 1 ? n - 1 : 0, 0.0f );
        for ( size_t i = 0; i + 1 < n; ++i ) d[i] = ( m_y[i + 1] - m_y[i] ) / std::max( 1e-4f, m_x[i + 1] - m_x[i] );
        m_slope.assign( n, 0.0f );
        if ( n < 2 ) return;
        m_slope[0] = d[0];
        m_slope[n - 1] = d[n - 2];
        for ( size_t i = 1; i + 1 < n; ++i )
            m_slope[i] = d[i - 1] * d[i] <= 0.0f ? 0.0f : 2.0f / ( 1.0f / d[i - 1] + 1.0f / d[i] );
    }

    /**
     * @brief The value somewhere (held at the ends).
     * @param[in] x  where
     * @return the value
     */
    float at( float x ) const
    {
        if ( x <= m_x.front() ) return m_y.front();
        if ( x >= m_x.back() ) return m_y.back();
        size_t i = 0;
        while ( i + 2 < m_x.size() && x > m_x[i + 1] ) ++i;
        const float h = m_x[i + 1] - m_x[i], t = ( x - m_x[i] ) / h, t2 = t * t, t3 = t2 * t;
        return ( 2 * t3 - 3 * t2 + 1 ) * m_y[i] + ( t3 - 2 * t2 + t ) * h * m_slope[i] +
               ( -2 * t3 + 3 * t2 ) * m_y[i + 1] + ( t3 - t2 ) * h * m_slope[i + 1];
    }

private:
    std::vector<float> m_x;       ///< where
    std::vector<float> m_y;       ///< the values
    std::vector<float> m_slope;   ///< the curve's slope at each point
};

/** @brief Half of a surface as a grid: rows along the car, columns from the bottom (or base) to the top centre. */
struct Grid
{
    std::vector<float>                m_z;   ///< each row's place along the car (before the windscreen's bow)
    std::vector<std::vector<Vector3>> m_p;   ///< each row's points, x >= 0

    /**
     * @brief A point of the surface.
     * @param[in] z  along the car
     * @param[in] k  the column, fractions lie between two
     * @return the point on the +x half
     */
    Vector3 at( float z, float k ) const
    {
        size_t i = 0;
        while ( i + 2 < m_z.size() && z > m_z[i + 1] ) ++i;
        const float t = clampf( ( z - m_z[i] ) / std::max( 1e-4f, m_z[i + 1] - m_z[i] ), 0.0f, 1.0f );
        const int   cols = static_cast<int>( m_p[i].size() );
        const int   j = std::clamp( static_cast<int>( k ), 0, cols - 2 );
        const float u = clampf( k - static_cast<float>( j ), 0.0f, 1.0f );
        return Vector3Lerp( Vector3Lerp( m_p[i][j], m_p[i][j + 1], u ),
                            Vector3Lerp( m_p[i + 1][j], m_p[i + 1][j + 1], u ), t );
    }

    /**
     * @brief Which way the surface faces at a point.
     * @param[in] z  along the car
     * @param[in] k  the column
     * @return the unit normal of the +x half, pointing outward
     */
    Vector3 out( float z, float k ) const
    {
        const Vector3 along = Vector3Subtract( at( z + 0.05f, k ), at( z - 0.05f, k ) );
        const Vector3 up = Vector3Subtract( at( z, k + 0.3f ), at( z, k - 0.3f ) );
        Vector3       n = Vector3CrossProduct( up, along );
        if ( Vector3Length( n ) < 1e-6f ) return Vector3{ 1.0f, 0.0f, 0.0f };
        n = Vector3Normalize( n );
        const Vector3 p = at( z, k );
        return Vector3DotProduct( n, Vector3{ p.x, p.y - 0.55f, 0.0f } ) < 0.0f ? Vector3Negate( n ) : n;
    }

    /**
     * @brief A strip cut from the surface and lifted a little off it (stripes, seams, lamps on a flank).
     * @param[out] mb    where the triangles go
     * @param[in]  side  -1 or +1
     * @param[in]  z0    from here along the car
     * @param[in]  z1    to here
     * @param[in]  k0    from this column
     * @param[in]  k1    to this one
     * @param[in]  lift  how far off the surface
     * @param[in]  col   its colour
     * @param[in]  mat   its material
     */
    void patch( MeshBuilder &mb, float side, float z0, float z1, float k0, float k1, float lift, Color col,
                Mat mat ) const
    {
        std::vector<float> zs{ z0 }, ks{ k0 };
        for ( float z : m_z )
            if ( z > z0 + 0.01f && z < z1 - 0.01f ) zs.push_back( z );
        zs.push_back( z1 );
        for ( float k = std::floor( k0 ) + 1.0f; k < k1 - 0.001f; k += 1.0f ) ks.push_back( k );
        ks.push_back( k1 );
        auto p = [&]( float z, float k )
        {
            Vector3 q = Vector3Add( at( z, k ), Vector3Scale( out( z, k ), lift ) );
            q.x *= side;
            return q;
        };
        const size_t first = mb.vertexCount();
        for ( size_t i = 0; i + 1 < zs.size(); ++i )
            for ( size_t j = 0; j + 1 < ks.size(); ++j )
                mb.quad( p( zs[i], ks[j] ), p( zs[i], ks[j + 1] ), p( zs[i + 1], ks[j + 1] ), p( zs[i + 1], ks[j] ),
                         col, mat );
        mb.smoothNormals( first, 45.0f );
    }
};

constexpr int HalfNear = 11;   ///< points of half a body section up close
constexpr int HalfFar = 5;     ///< and from afar
const float   NearX[HalfNear] = {
    0.0f, 0.78f, 0.92f, 0.975f, 0.995f, 1.0f, 0.985f, 0.94f, 0.89f, 0.72f, 0.0f
};   ///< x / half width
const float NearY[HalfNear] = {
    0.0f, 0.0f, 0.05f, 0.17f, 0.34f, 0.54f, 0.70f, 0.80f, 0.93f, 1.0f, 1.03f
};                                                                  ///< height
const float FarX[HalfFar] = { 0.0f, 0.9f, 1.0f, 0.91f, 0.0f };      ///< x from afar
const float FarY[HalfFar] = { 0.0f, 0.02f, 0.52f, 0.93f, 1.03f };   ///< height from afar

/** @brief What the detail decides. */
struct Cut
{
    float m_gap;     ///< the widest step between two sections (m)
    int   m_wheel;   ///< buildWheel()'s level
    bool  m_trim;    ///< mirrors, seams, handles
    bool  m_far;     ///< the coarse section
    bool  m_thin;    ///< every other column of the section only (a parked car)
};

/**
 * @brief The numbers of a detail.
 * @param[in] d  the detail
 * @return them
 */
Cut cutOf( CarDetailE d )
{
    switch ( d )
    {
    case CarDetailE::PLAYER: return { 0.24f, 3, true, false, false };
    case CarDetailE::NEAR: return { 0.7f, 2, true, false, false };
    case CarDetailE::PARKED: return { 0.9f, 2, true, false, true };
    default: return { 2.5f, 0, false, true, false };
    }
}

/** @brief The body's surface and what describes it. */
struct Body
{
    Grid  m_grid;               ///< the flank and top, +x half
    float m_z0 = 0;             ///< the tail
    float m_z1 = 0;             ///< the nose
    float m_cy[2] = { 0, 0 };   ///< middle height of the tail's and the nose's end section
    float m_hh[2] = { 0, 0 };   ///< half height of each
    float m_hw[2] = { 0, 0 };   ///< half width of each

    /**
     * @brief Where the rounded nose or tail is at a point seen from the front or the back.
     * @param[in] end  0 the tail, 1 the nose
     * @param[in] x    across
     * @param[in] y    up
     * @return the z of the surface there
     */
    float capZ( int end, float x, float y ) const
    {
        const float rho = std::max( std::abs( x ) / m_hw[end], std::abs( y - m_cy[end] ) / m_hh[end] );
        float       depth = rho <= 0.45f  ? 0.0f
                            : rho <= 0.8f ? 0.015f * ( rho - 0.45f ) / 0.35f
                                          : 0.015f + ( CapDepth - 0.015f ) * ( rho - 0.8f ) / 0.2f;
        depth = std::min( depth, CapDepth );
        return end ? m_z1 - depth : m_z0 + depth;
    }
};

/**
 * @brief A rounded patch on the nose or the tail: a lamp, a grille.
 * @param[out] mb    where the triangles go
 * @param[in]  body  the body
 * @param[in]  end   0 the tail, 1 the nose
 * @param[in]  c     its centre (x, y)
 * @param[in]  half  half its size
 * @param[in]  round 1 an ellipse, less squarer
 * @param[in]  lift  how far off the surface
 * @param[in]  col   its colour
 * @param[in]  mat   its material
 * @param[in]  n     points round it
 */
void endPatch( MeshBuilder &mb, const Body &body, int end, Vector2 c, Vector2 half, float round, float lift, Color col,
               Mat mat, int n )
{
    const float dir = end ? 1.0f : -1.0f;
    auto        p = [&]( float x, float y ) { return Vector3{ x, y, body.capZ( end, x, y ) + dir * lift }; };
    auto        rim = [&]( int i )
    {
        const float a = Tau * ( static_cast<float>( i ) + 0.5f ) / static_cast<float>( n );
        const float cs = std::cos( a ), sn = std::sin( a );
        return p( c.x + half.x * std::copysign( std::pow( std::abs( cs ), round ), cs ),
                  c.y + half.y * std::copysign( std::pow( std::abs( sn ), round ), sn ) );
    };
    const Vector3 mid = p( c.x, c.y );
    for ( int i = 0; i < n; ++i ) mb.tri( mid, rim( i ), rim( ( i + 1 ) % n ), col, mat );
}

/**
 * @brief Whether the greenhouse reaches to the tail (a hatchback, a van), so that both run into each other there.
 * @param[in] shape  the outline
 * @return it does
 */
bool flushTail( const CarShape &shape )
{
    return !shape.m_dome && shape.m_cabin.size() >= 4 && shape.m_cabin[0].m_z - shape.m_body.front().m_z < 0.25f;
}

/**
 * @brief The body: resampled, swept, its arches cut in, its nose and tail rounded.
 * @param[out] mb     where the triangles go
 * @param[in]  shape  the outline
 * @param[in]  paint  body colour
 * @param[in]  dress  the decal (two tone)
 * @param[in]  cut    the detail
 * @return the surface, for what goes on it
 */
Body buildBody( MeshBuilder &mb, const CarShape &shape, Color paint, const Dress &dress, const Cut &cut )
{
    Body               body;
    std::vector<float> z, hw, yb, yt;
    for ( const Station &s : shape.m_body )
        z.push_back( s.m_z ), hw.push_back( s.m_hw ), yb.push_back( s.m_yb ), yt.push_back( s.m_yt );
    const Curve cw( z, hw ), cb( z, yb ), ct( z, yt );
    body.m_z0 = z.front();
    body.m_z1 = z.back();
    const float lo = body.m_z0 + CapDepth, hi = body.m_z1 - CapDepth, ra = shape.m_wheelR + shape.m_archGap;
    const bool  flush = flushTail( shape );
    // Where the sections lie: close together at the ends and round the wheels, filled up between.
    std::vector<float> want{ lo, hi };
    if ( cut.m_far )
    {
        want.insert( want.end(), { lo + 0.2f, hi - 0.2f } );
        for ( float w : { shape.m_wheelFront, shape.m_wheelRear } ) want.insert( want.end(), { w - ra, w, w + ra } );
    }
    else
    {
        const bool parked = cut.m_wheel <= 1;
        for ( float d : { 0.05f, 0.13f, 0.27f } )
            if ( !parked ) want.insert( want.end(), { lo + d, hi - d } );
        for ( float w : { shape.m_wheelFront, shape.m_wheelRear } )
        {
            const int steps = cut.m_wheel >= 3 ? 8 : cut.m_wheel == 2 ? 5 : 3;
            for ( int i = 0; i <= steps; ++i )
                want.push_back( w - ra * std::cos( PI * static_cast<float>( i ) / static_cast<float>( steps ) ) );
            if ( !parked ) want.insert( want.end(), { w - ra - 0.025f, w + ra + 0.025f } );
        }
    }
    // The arches' own places come last in the list but must win: take them first.
    std::reverse( want.begin() + 2, want.end() );
    std::vector<float> rows{ lo, hi };
    for ( float v : want )
    {
        if ( v < lo || v > hi ) continue;
        bool near = false;
        for ( float r : rows ) near = near || std::abs( r - v ) < 0.022f;
        if ( !near ) rows.push_back( v );
    }
    std::sort( rows.begin(), rows.end() );
    Grid &grid = body.m_grid;
    for ( size_t i = 0; i + 1 < rows.size(); ++i )
    {
        const int n = std::max( 1, static_cast<int>( std::ceil( ( rows[i + 1] - rows[i] ) / cut.m_gap ) ) );
        for ( int k = 0; k < n; ++k ) grid.m_z.push_back( lerpf( rows[i], rows[i + 1], static_cast<float>( k ) / n ) );
    }
    grid.m_z.push_back( hi );

    const int    half = cut.m_far ? HalfFar : HalfNear;
    const float *tx = cut.m_far ? FarX : NearX, *ty = cut.m_far ? FarY : NearY;
    for ( float at : grid.m_z )
    {
        float       w = cw.at( at ), b = cb.at( at ), t = ct.at( at );
        const float d = std::min( at - lo, hi - at );
        const float u = clampf( d / 0.3f, 0.0f, 1.0f );
        const float e = std::sqrt( std::max( 0.0f, 1.0f - ( 1.0f - u ) * ( 1.0f - u ) ) );
        const float cy = ( b + t ) * 0.5f;
        // Where the tailgate stands on the body, the tail keeps its width and height: one surface with it.
        const bool stays = flush && at < 0.0f;
        // The nose is drawn in less than the tail: the indicators stand at its corners.
        const float full = at < 0.0f ? 0.0f : 0.5f;
        w *= stays ? 0.97f + 0.03f * e : lerpf( 0.9f, 1.0f, full * 0.6f + ( 1.0f - full * 0.6f ) * e );
        if ( !stays ) t = cy + ( t - cy ) * lerpf( 0.8f, 1.0f, full + ( 1.0f - full ) * e );
        b = cy + ( b - cy ) * ( 0.8f + 0.2f * e );
        // Below such a greenhouse the shoulders are squared out to meet it.
        const float square =
            flush ? 1.0f - clampf( ( at - shape.m_cabin[3].m_z + 0.1f ) / 0.3f, 0.0f, 1.0f ) : 0.0f;
        // The arch over a wheel here, and the fender over it.
        float arch = -1.0f, fender = -1.0f;
        for ( float wheel : { shape.m_wheelFront, shape.m_wheelRear } )
        {
            const float dz = std::abs( at - wheel );
            if ( dz <= ra + 0.001f ) arch = shape.m_wheelR + std::sqrt( std::max( 0.0f, ra * ra - dz * dz ) );
            const float past = std::max( 0.0f, dz - 0.14f );
            if ( !shape.m_dome ) fender = std::max( fender, shape.m_wheelR + ra + 0.045f - 1.4f * past * past );
        }
        std::vector<Vector3> row;
        for ( int k = 0; k < half; ++k )
        {
            float x = tx[k];
            if ( square > 0.0f && k + 1 < half && k >= ( cut.m_far ? 3 : 6 ) )
            {
                static const float out[4] = { 0.998f, 0.993f, 0.985f, 0.965f };
                x = lerpf( x, cut.m_far ? 0.98f : out[std::min( k - 6, 3 )], square );
            }
            Vector3 p = { x * w, b + ty[k] * ( t - b ), at };
            if ( k > 0 && k + 1 < half )
            {
                if ( arch > 0.0f && p.y < arch )
                {
                    p.y = arch;
                    if ( k == 1 ) p.x = std::max( 0.2f, w - 0.37f );
                }
                const int up = cut.m_far ? ( k == 3 ? 0 : -1 ) : ( k >= 6 ? k - 6 : -1 );
                if ( up >= 0 )
                {
                    static const float below[5] = { 0.07f, 0.03f, 0.0f, 0.03f, 0.05f };
                    p.y = std::max( p.y, fender - ( cut.m_far ? 0.0f : below[std::min( up, 4 )] ) );
                }
            }
            row.push_back( p );
        }
        grid.m_p.push_back( std::move( row ) );
    }

    // The columns the surface is built of: a parked car leaves out every other one.
    std::vector<int> cols;
    for ( int k = 0; k < half; ++k )
        if ( cut.m_far || !cut.m_thin || k <= 1 || k == 3 || k == 5 || k == 7 || k == 8 || k + 1 == half )
            cols.push_back( k );
    const size_t first = mb.vertexCount();
    for ( float side : { -1.0f, 1.0f } )
        for ( size_t i = 0; i + 1 < grid.m_p.size(); ++i )
            for ( size_t j = 0; j + 1 < cols.size(); ++j )
            {
                const int k = cols[j], next = cols[j + 1];
                auto p = [&]( size_t r, int c )
                { return Vector3{ grid.m_p[r][c].x * side, grid.m_p[r][c].y, grid.m_p[r][c].z }; };
                const bool  under = k == 0;
                const bool  dark = cut.m_far ? false : k == 1 || k == 2 || ( shape.m_rally && k == 3 );
                const bool  two = dress.m_decal == 4 && k < ( cut.m_far ? 2 : 5 );
                const Color c = under ? Under : dark ? Trim : two ? dress.m_decalColor : paint;
                mb.quad( p( i, k ), p( i, next ), p( i + 1, next ), p( i + 1, k ), c, under || dark ? Dull : Paint );
            }
    // Nose and tail: the last section drawn in, ring by ring.
    for ( int end = 0; end < 2; ++end )
    {
        const size_t                row = end ? grid.m_p.size() - 1 : 0;
        const std::vector<Vector3> &r = grid.m_p[row];
        const float                 bottom = r.front().y, top = r.back().y, cy = ( bottom + top ) * 0.5f;
        body.m_cy[end] = cy;
        body.m_hh[end] = std::max( 0.05f, ( top - bottom ) * 0.5f );
        float widest = 0.1f;
        for ( const Vector3 &p : r ) widest = std::max( widest, p.x );
        body.m_hw[end] = widest;
        const float scale[3] = { 1.0f, 0.8f, 0.45f };
        const float depth[3] = { CapDepth, 0.015f, 0.0f };
        const float dir = end ? 1.0f : -1.0f, zEnd = end ? body.m_z1 : body.m_z0;
        for ( float side : { -1.0f, 1.0f } )
            for ( size_t j = 0; j + 1 < cols.size(); ++j )
            {
                const int k = cols[j], next = cols[j + 1];
                auto p = [&]( int ring, int c )
                {
                    return Vector3{ r[c].x * scale[ring] * side, cy + ( r[c].y - cy ) * scale[ring],
                                    zEnd - dir * depth[ring] };
                };
                const bool  low = ( r[k].y + r[next].y ) * 0.5f < cy - body.m_hh[end] * 0.55f;
                const Color c = low ? Trim : paint;
                const Mat   m = low ? Dull : Paint;
                if ( cut.m_far )
                {
                    mb.tri( p( 0, k ), p( 0, next ), Vector3{ 0, cy, zEnd }, c, m );
                    continue;
                }
                if ( cut.m_wheel <= 1 )
                {
                    mb.quad( p( 0, k ), p( 0, next ), p( 1, next ), p( 1, k ), c, m );
                    mb.tri( p( 1, k ), p( 1, next ), Vector3{ 0, cy, zEnd - dir * 0.008f }, c, m );
                    continue;
                }
                for ( int ring = 0; ring < 2; ++ring )
                    mb.quad( p( ring, k ), p( ring, next ), p( ring + 1, next ), p( ring + 1, k ), c, m );
                mb.tri( p( 2, k ), p( 2, next ), Vector3{ 0, cy, zEnd }, c, m );
            }
    }
    mb.smoothNormals( first, 42.0f );
    return body;
}

/**
 * @brief Two cabin sections mixed.
 * @param[in] a  one
 * @param[in] b  the other
 * @param[in] t  0 a, 1 b
 * @return the mixture
 */
CabinStation mixCabin( const CabinStation &a, const CabinStation &b, float t )
{
    return { lerpf( a.m_z, b.m_z, t ), lerpf( a.m_hwB, b.m_hwB, t ), lerpf( a.m_yB, b.m_yB, t ),
             lerpf( a.m_hwT, b.m_hwT, t ), lerpf( a.m_yT, b.m_yT, t ) };
}

/** @brief A cross-section of the greenhouse as it is sampled. */
struct Slice
{
    CabinStation m_c;           ///< its sizes
    bool         m_glassSide;   ///< the step after it is glazed at the side
    bool         m_glassTop;    ///< and over the top
    float        m_bow;         ///< how far its middle reaches forward (a curved windscreen)
};

/**
 * @brief The sections of a domed greenhouse: the roof one round arc from the tail to the windscreen.
 * @param[in] base  its base height
 * @param[in] far   the coarse ones
 * @return the sections, rear to front
 */
std::vector<Slice> domeSlices( float base, bool far )
{
    // z, height 0..1, glass at the side and over the top in the step that follows, the windscreen's bow
    struct Row
    {
        float m_z, m_h;
        bool  m_side, m_top;
        float m_bow;
    };
    static const Row fine[] = { { -1.66f, 0.0f, false, false, 0.0f },  { -1.48f, 0.40f, false, true, 0.0f },
                                { -1.18f, 0.72f, false, false, 0.0f }, { -0.95f, 0.87f, true, false, 0.0f },
                                { -0.48f, 0.98f, false, false, 0.0f }, { -0.38f, 0.99f, true, false, 0.0f },
                                { -0.12f, 1.0f, true, false, 0.0f },   { 0.22f, 0.92f, true, true, 0.04f },
                                { 0.46f, 0.76f, false, true, 0.05f },  { 0.66f, 0.45f, false, true, 0.06f },
                                { 0.82f, 0.0f, false, false, 0.06f } };
    static const Row coarse[] = { { -1.66f, 0.0f, false, true, 0.0f }, { -1.18f, 0.72f, false, false, 0.0f },
                                  { -0.7f, 0.94f, true, false, 0.0f }, { -0.12f, 1.0f, true, true, 0.04f },
                                  { 0.46f, 0.76f, false, true, 0.05f }, { 0.82f, 0.0f, false, false, 0.06f } };
    std::vector<Slice> out;
    auto               add = [&]( const Row &r )
    {
        const float round = std::sqrt( clampf( r.m_h, 0.0f, 1.0f ) );
        out.push_back( { { r.m_z, 0.62f, base, 0.62f - 0.19f * round, base + 0.6f * r.m_h }, r.m_side, r.m_top,
                         r.m_bow } );
    };
    if ( far )
        for ( const Row &r : coarse ) add( r );
    else
        for ( const Row &r : fine ) add( r );
    return out;
}

/**
 * @brief The greenhouse: windows and body-coloured pillars in one surface, a domed roof, a curved windscreen.
 * @param[out] mb     where the triangles go
 * @param[in]  shape  the outline
 * @param[in]  paint  the greenhouse's colour
 * @param[in]  cut    the detail
 * @return the surface, for what goes on it
 */
Grid buildCabin( MeshBuilder &mb, const CarShape &shape, Color paint, const Cut &cut )
{
    Grid grid;
    if ( shape.m_cabin.size() < 4 ) return grid;
    CabinStation a = shape.m_cabin[0], b = shape.m_cabin[1];
    const CabinStation &c = shape.m_cabin[2], &d = shape.m_cabin[3];
    if ( flushTail( shape ) )
    {   // The rear wall stands on the rim of the body's rounded end.
        std::vector<float> z, top;
        for ( const Station &s : shape.m_body ) z.push_back( s.m_z ), top.push_back( s.m_yt );
        const float rim = shape.m_body.front().m_z + CapDepth;
        a.m_z = rim;
        a.m_yB = a.m_yT = Curve( z, top ).at( rim );
        a.m_hwB = a.m_hwT = std::min( a.m_hwB, shape.m_body.front().m_hw * 0.96f );
        b.m_z = std::max( b.m_z, rim + 0.04f );
        b.m_yB = std::min( b.m_yB, a.m_yB );
    }
    const bool          all = shape.m_sideGlass;
    std::vector<Slice>  slices;
    if ( shape.m_dome )
        slices = domeSlices( a.m_yB, cut.m_far || cut.m_wheel < 2 );
    else if ( cut.m_far || cut.m_wheel <= 1 )
        slices = {
            { a, false, true, 0.0f }, { b, all, false, 0.0f }, { c, true, true, 0.04f }, { d, false, false, 0.06f }
        };
    else
    {
        // A corner of the roof, rounded: the curve from before it over to after it.
        auto corner = [&]( const CabinStation &p, const CabinStation &q, const CabinStation &r )
        { return mixCabin( mixCabin( p, q, 0.5f ), mixCabin( q, r, 0.5f ), 0.5f ); };
        const CabinStation ab = mixCabin( a, b, 0.84f ), ba = mixCabin( b, c, 0.12f );
        const CabinStation bc = mixCabin( b, c, 0.86f ), cd = mixCabin( c, d, 0.14f );
        slices = { { a, false, false, 0.0f },
                   { mixCabin( a, b, 0.35f ), false, true, 0.0f },
                   { ab, false, true, 0.0f },
                   { corner( ab, b, ba ), all, false, 0.0f },
                   { ba, all, false, 0.0f },
                   // The pillar: in the middle, or far back with two doors (a small window, then the long one).
                   { mixCabin( b, c, shape.m_twoDoor ? 0.2f : 0.46f ), false, false, 0.0f },
                   { mixCabin( b, c, shape.m_twoDoor ? 0.28f : 0.53f ), all, false, 0.0f },
                   { bc, true, false, 0.0f },
                   { corner( bc, c, cd ), true, true, 0.035f },
                   { cd, true, true, 0.055f },
                   { mixCabin( c, d, 0.6f ), true, true, 0.07f },
                   { d, false, false, 0.07f } };
    }
    for ( const Slice &s : slices )
    {
        const CabinStation  &q = s.m_c;
        const float          h = std::max( 0.0f, q.m_yT - q.m_yB ), mid = ( q.m_hwB + q.m_hwT ) * 0.5f;
        std::vector<Vector3> row;
        if ( cut.m_far )
            row = { { q.m_hwB, q.m_yB, 0 },
                    { q.m_hwT + 0.01f, q.m_yB + 0.87f * h, 0 },
                    { q.m_hwT - 0.04f, q.m_yB + 0.97f * h, 0 },
                    { 0, q.m_yB + 1.03f * h, 0 } };
        else
            row = { { q.m_hwB, q.m_yB, 0 },
                    { q.m_hwB - 0.012f, q.m_yB + 0.09f * h, 0 },
                    { mid + 0.022f, q.m_yB + 0.5f * h, 0 },
                    { q.m_hwT + 0.012f, q.m_yB + 0.86f * h, 0 },
                    { q.m_hwT - 0.035f, q.m_yB + 0.965f * h, 0 },
                    { q.m_hwT * 0.6f, q.m_yB + 1.015f * h, 0 },
                    { 0, q.m_yB + 1.04f * h, 0 } };
        for ( Vector3 &p : row )
        {
            const float u = q.m_hwB > 0.01f ? p.x / q.m_hwB : 0.0f;
            p.z = q.m_z + s.m_bow * std::max( 0.0f, 1.0f - u * u );
        }
        grid.m_z.push_back( q.m_z );
        grid.m_p.push_back( std::move( row ) );
    }
    const size_t first = mb.vertexCount();
    const int    cols = static_cast<int>( grid.m_p[0].size() );
    for ( float side : { -1.0f, 1.0f } )
        for ( size_t i = 0; i + 1 < slices.size(); ++i )
            for ( int k = 0; k + 1 < cols; ++k )
            {
                const bool  belt = !cut.m_far && k == 0;
                const bool  flank = cut.m_far ? k == 0 : k == 1 || k == 2;
                const bool  top = cut.m_far ? k >= 2 : k >= 4;
                const bool  glass = ( flank && slices[i].m_glassSide ) || ( top && slices[i].m_glassTop );
                const Color col = glass ? GlassCol : belt && all ? Trim : paint;
                auto p = [&]( size_t r, int n )
                { return Vector3{ grid.m_p[r][n].x * side, grid.m_p[r][n].y, grid.m_p[r][n].z }; };
                mb.quad( p( i, k ), p( i, k + 1 ), p( i + 1, k + 1 ), p( i + 1, k ), col, glass ? Glass : Paint );
            }
    mb.smoothNormals( first, 45.0f );
    return grid;
}

/**
 * @brief The column of a body section that lies a share of the half width from the middle, on top.
 * @param[in] xf  the share, 0..0.89
 * @return the column, between HalfNear - 3 and HalfNear - 1
 */
float topColumn( float xf )
{
    xf = std::abs( xf );
    for ( int k = HalfNear - 2; k >= 7; --k )
        if ( xf <= NearX[k] )
            return static_cast<float>( k + 1 ) - ( xf - NearX[k + 1] ) / std::max( 0.01f, NearX[k] - NearX[k + 1] );
    return 8.0f;
}

/**
 * @brief A disc lying on a car's flank (roundels, the globe).
 * @param[out] mb    where the triangles go
 * @param[in]  body  the body
 * @param[in]  c     its centre: z along the car, y up
 * @param[in]  side  -1 left, +1 right
 * @param[in]  r     radius
 * @param[in]  lift  how far off the flank
 * @param[in]  col   colour
 */
void flankDisc( MeshBuilder &mb, const Body &body, Vector2 c, float side, float r, float lift, Color col )
{
    // The flank's x at a height: along the section there, between the two columns that enclose it.
    auto p = [&]( float z, float y )
    {
        float k = 3.0f;
        while ( k < 8.0f && body.m_grid.at( z, k + 0.25f ).y < y ) k += 0.25f;
        const Vector3 q = body.m_grid.at( z, k );
        return Vector3{ side * ( q.x + lift ), y, z };
    };
    const int n = 16;
    for ( int i = 0; i < n; ++i )
    {
        const float a0 = Tau * static_cast<float>( i ) / n, a1 = Tau * static_cast<float>( i + 1 ) / n;
        auto at = [&]( float s, float a ) { return p( c.x + std::cos( a ) * r * s, c.y + std::sin( a ) * r * s ); };
        mb.tri( p( c.x, c.y ), at( 0.55f, a0 ), at( 0.55f, a1 ), col, Mat{ 0.0f, 0.4f } );
        mb.quad( at( 0.55f, a0 ), at( 1.0f, a0 ), at( 1.0f, a1 ), at( 0.55f, a1 ), col, Mat{ 0.0f, 0.4f } );
    }
}

/**
 * @brief A lamp or a grille on the nose or the tail: rings from its middle outward, each lying on the surface, so
 *        that nothing of a large one sinks into it.
 * @param[out] mb     where the triangles go
 * @param[in]  body   the body
 * @param[in]  end    0 the tail, 1 the nose
 * @param[in]  c      its centre (x, y)
 * @param[in]  half   half its size
 * @param[in]  round  1 an ellipse, less squarer
 * @param[in]  inner  where its first ring starts, 0 a disc .. near 1 a thin surround
 * @param[in]  lift   how far off the surface
 * @param[in]  col    its colour
 * @param[in]  mat    its material
 * @param[in]  n      points round it
 */
void capPatch( MeshBuilder &mb, const Body &body, int end, Vector2 c, Vector2 half, float round, float inner,
               float lift, Color col, Mat mat, int n )
{
    const float dir = end ? 1.0f : -1.0f;
    auto        p = [&]( int i, float s )
    {
        const float a = Tau * ( static_cast<float>( i % n ) + 0.5f ) / static_cast<float>( n );
        const float cs = std::cos( a ), sn = std::sin( a );
        const float x = c.x + s * half.x * std::copysign( std::pow( std::abs( cs ), round ), cs ),
                    y = c.y + s * half.y * std::copysign( std::pow( std::abs( sn ), round ), sn );
        return Vector3{ x, y, body.capZ( end, x, y ) + dir * lift };
    };
    const float mid = inner > 0.0f ? inner : 0.6f;
    for ( int i = 0; i < n; ++i )
    {
        if ( inner <= 0.0f )
        {
            const Vector3 o = { c.x, c.y, body.capZ( end, c.x, c.y ) + dir * lift };
            mb.tri( o, p( i, mid ), p( i + 1, mid ), col, mat );
        }
        mb.quad( p( i, mid ), p( i, 1.0f ), p( i + 1, 1.0f ), p( i + 1, mid ), col, mat );
    }
}

/**
 * @brief A strip across the nose or the tail: the bumper's line.
 * @param[out] mb    where the triangles go
 * @param[in]  body  the body
 * @param[in]  end   0 the tail, 1 the nose
 * @param[in]  half  half its length
 * @param[in]  y     its middle
 * @param[in]  hh    half its height
 * @param[in]  lift  how far off the surface
 * @param[in]  col   its colour
 * @param[in]  mat   its material
 */
void capStrip( MeshBuilder &mb, const Body &body, int end, float half, float y, float hh, float lift, Color col,
               Mat mat )
{
    const float dir = end ? 1.0f : -1.0f;
    auto        p = [&]( float x, float at )
    { return Vector3{ x, at, body.capZ( end, x, at ) + dir * lift }; };
    constexpr int Steps = 8;
    for ( int i = 0; i < Steps; ++i )
    {
        const float a = half * ( 2.0f * static_cast<float>( i ) / Steps - 1.0f ),
                    b = half * ( 2.0f * static_cast<float>( i + 1 ) / Steps - 1.0f );
        mb.quad( p( a, y - hh ), p( b, y - hh ), p( b, y + hh ), p( a, y + hh ), col, mat );
    }
}

/**
 * @brief Head and tail lights with their surrounds, the grille, the bumpers' lines, the diffuser and the exhausts.
 * @param[out] mb     where the triangles go
 * @param[in]  body   the body
 * @param[in]  shape  the outline
 * @param[in]  cut    the detail
 */
void buildLamps( MeshBuilder &mb, const Body &body, const CarShape &shape, const Cut &cut )
{
    const int n = cut.m_far ? 4 : cut.m_wheel >= 3 ? 14 : cut.m_wheel == 2 ? 9 : 6;
    float     headX = 0.0f;
    float     headW = 0.0f;
    for ( int end = 0; end < 2; ++end )
    {
        const float hw = body.m_hw[end], hh = body.m_hh[end], cy = body.m_cy[end];
        const bool  front = end == 1;
        const Color col = front ? HeadCol : TailCol;
        const Mat   mat = front ? Mat{ 0.7f, 0.3f } : Mat{ 0.5f, 0.3f };
        const LampE style = front ? shape.m_head : shape.m_tail;
        Vector2     half{ 0.27f * hw, std::max( 0.065f, 0.4f * hh ) };
        float       x = 0.66f * hw, y = cy + ( front ? 0.22f : 0.26f ) * hh, square = 0.4f;
        switch ( style )
        {
        case LampE::WIDE: break;
        case LampE::SLIM: half = { 0.32f * hw, std::max( 0.04f, 0.22f * hh ) }, square = 0.7f; break;
        case LampE::ROUND:
            half.x = half.y = std::max( 0.085f, std::min( 0.22f * hw, 0.5f * hh ) ), square = 1.0f;
            break;
        case LampE::TALL:
            half = { 0.13f * hw, std::max( 0.09f, 0.55f * hh ) }, x = 0.8f * hw, y = cy + 0.15f * hh;
            break;
        case LampE::TWIN:
            half.x = half.y = std::max( 0.06f, std::min( 0.13f * hw, 0.36f * hh ) ), square = 1.0f;
            break;
        }
        if ( front ) headX = x, headW = half.x;
        for ( float side : { -1.0f, 1.0f } )
            for ( int k = 0; k < ( style == LampE::TWIN ? 2 : 1 ); ++k )
            {
                const float   at = style == LampE::TWIN ? x + ( k ? -1.1f : 1.1f ) * half.x : x;
                const Vector2 c{ side * at, y };
                if ( cut.m_wheel >= 2 )
                    capPatch( mb, body, end, c, { half.x + 0.02f, half.y + 0.016f }, square, 0.8f, 0.012f, Trim,
                              Chrome, n );
                if ( cut.m_wheel <= 1 )
                    endPatch( mb, body, end, c, half, square, 0.02f, col, mat, n );
                else
                    capPatch( mb, body, end, c, half, square, 0.0f, 0.02f, col, mat, n );
            }
        if ( cut.m_wheel <= 1 ) continue;
        // The bumper's line under the lamps.
        capStrip( mb, body, end, 0.94f * hw, cy - 0.27f * hh, 0.016f, 0.014f, Trim, Chrome );
        if ( front )
        {
            const float room = headX - headW - 0.035f;
            const float wide = std::min( room, 0.42f * hw );
            if ( shape.m_grille > 0.0f && wide > 0.06f )
            {
                const float tall = std::max( 0.03f, ( 0.16f + 0.26f * shape.m_grille ) * hh );
                const float gy = cy + 0.16f * hh;
                capPatch( mb, body, 1, { 0.0f, gy }, { wide, tall }, 0.35f, 0.0f, 0.016f, Under, Dull, n );
                if ( cut.m_wheel >= 2 )
                    for ( float bar : { -0.35f, 0.35f } )
                        capStrip( mb, body, 1, wide * 0.9f, gy + bar * tall, 0.006f, 0.024f,
                                  Color{ 170, 172, 178, 255 }, Chrome );
            }
            // The air inlet low down.
            capPatch( mb, body, 1, { 0.0f, cy - 0.6f * hh }, { 0.58f * hw, 0.22f * hh }, 0.3f, 0.0f, 0.014f, Under,
                      Dull, n );
        }
        else if ( cut.m_wheel >= 2 )
        {
            if ( shape.m_rearBar )
                capStrip( mb, body, 0, 0.5f * hw, y, 0.022f, 0.022f, TailCol, Mat{ 0.4f, 0.3f } );
            // A dark diffuser with its fins, and two exhaust tips. A van's tail is flat: there it lies further out.
            capPatch( mb, body, 0, { 0.0f, cy - 0.6f * hh }, { 0.66f * hw, 0.27f * hh }, 0.3f, 0.0f,
                      shape.m_sideGlass ? 0.012f : 0.018f, Under, Dull, n );
            for ( float side : { -1.0f, 1.0f } )
            {
                const float   ex = side * 0.4f, ey = clampf( cy - 0.56f * hh, 0.35f, 0.4f );
                const Vector3 in = { ex, ey, body.m_z0 + 0.12f }, out = { ex, ey, body.m_z0 - 0.055f };
                mb.limb( in, out, 0.05f, 0.055f, cut.m_wheel >= 3 ? 12 : 8, Color{ 150, 152, 158, 255 }, Chrome, 0 );
                mb.limb( out, Vector3{ ex, ey, out.z - 0.002f }, 0.038f, 0.038f, 8, Under, Dull, 0 );
                mb.box( Vector3{ side * 0.16f * hw, cy - 0.68f * hh, body.m_z0 + 0.01f },
                        Vector3{ 0.008f, 0.12f * hh, 0.03f }, Trim );
            }
        }
    }
}

/**
 * @brief The wings of a domed little car, standing out over its wheels, its running boards, and the pods of its
 *        lamps and its bumpers.
 * @param[out] mb     where the triangles go
 * @param[in]  shape  the outline
 * @param[in]  paint  their colour
 * @param[in]  cut    the detail
 */
void buildWings( MeshBuilder &mb, const CarShape &shape, Color paint, const Cut &cut )
{
    const float ri = shape.m_wheelR + 0.045f, ro = shape.m_wheelR + 0.17f;
    const bool  coarse = cut.m_far || cut.m_wheel < 2;
    const int   steps = cut.m_far ? 3 : coarse ? 5 : 8;
    // The cross-section of a wing: across the car, and out from the axle.
    const Vector2 full[6] = { { 0.54f, ri }, { 0.57f, ro - 0.04f }, { 0.66f, ro },
                              { 0.74f, ro - 0.012f }, { 0.80f, ro - 0.06f }, { 0.81f, ri } };
    const Vector2 few[4] = { { 0.54f, ri }, { 0.62f, ro }, { 0.76f, ro - 0.02f }, { 0.81f, ri } };
    const Vector2 *cross = coarse ? few : full;
    const int      m = coarse ? 4 : 6;
    for ( float wheel : { shape.m_wheelFront, shape.m_wheelRear } )
        for ( float side : { -1.0f, 1.0f } )
        {
            const size_t first = mb.vertexCount();
            auto         p = [&]( int i, int k )
            {
                const float a = PI * ( -0.04f + 1.08f * static_cast<float>( i ) / static_cast<float>( steps ) );
                return Vector3{ side * cross[k].x, shape.m_wheelR + std::sin( a ) * cross[k].y,
                                wheel + std::cos( a ) * cross[k].y };
            };
            for ( int i = 0; i < steps; ++i )
            {
                for ( int k = 0; k + 1 < m; ++k ) mb.quad( p( i, k ), p( i, k + 1 ), p( i + 1, k + 1 ), p( i + 1, k ), paint, Paint );
                mb.quad( p( i, m - 1 ), p( i, 0 ), p( i + 1, 0 ), p( i + 1, m - 1 ), Under, Dull );
            }
            for ( int i : { 0, steps } )
                for ( int k = 1; k + 1 < m; ++k ) mb.tri( p( i, 0 ), p( i, k ), p( i, k + 1 ), paint, Paint );
            mb.smoothNormals( first, 50.0f );
        }
    const float mid = ( shape.m_wheelFront + shape.m_wheelRear ) * 0.5f,
                len = ( shape.m_wheelFront - shape.m_wheelRear ) * 0.5f - ro + 0.06f;
    const float z0 = shape.m_body.front().m_z, z1 = shape.m_body.back().m_z;
    if ( cut.m_far )
    {   // From afar only the lamps.
        for ( float side : { -1.0f, 1.0f } )
        {
            mb.box( { side * 0.56f, 0.66f, z1 - 0.2f }, { 0.08f, 0.08f, 0.2f }, HeadCol, Mat{ 0.7f, 0.3f } );
            mb.box( { side * 0.55f, 0.69f, z0 + 0.2f }, { 0.06f, 0.08f, 0.2f }, TailCol, Mat{ 0.5f, 0.3f } );
        }
        return;
    }
    for ( float side : { -1.0f, 1.0f } )
    {
        const Vector3 board{ 0.13f, 0.035f, len };
        if ( coarse )
            mb.box( { side * 0.68f, 0.32f, mid }, board, paint, Paint );
        else
            mb.roundBox( { side * 0.68f, 0.32f, mid }, board, 0.025f, paint, Paint );
        // The lamps in their pods, front and back.
        for ( int end = 0; end < 2; ++end )
        {
            const float   dir = end ? 1.0f : -1.0f, tip = end ? z1 - 0.03f : z0 + 0.03f, y = end ? 0.66f : 0.69f;
            const Vector3 lens{ side * ( end ? 0.57f : 0.55f ), y, tip };
            mb.limb( { side * 0.64f, y + 0.02f, tip - dir * 0.42f }, { lens.x, y, tip - dir * 0.02f }, 0.07f,
                     end ? 0.11f : 0.08f, coarse ? 4 : 8, paint, Paint, 0 );
            mb.ball( { lens.x, y, tip - dir * 0.01f }, { end ? 0.095f : 0.07f, end ? 0.095f : 0.09f, 0.04f },
                     end ? HeadCol : TailCol, 0,
                     end ? Mat{ 0.7f, 0.3f } : Mat{ 0.5f, 0.3f } );
        }
    }
    if ( !cut.m_far )
        for ( float z : { z0 + 0.035f, z1 - 0.035f } )
            mb.limb( { -0.47f, 0.44f, z }, { 0.47f, 0.44f, z }, 0.035f, 0.035f, coarse ? 4 : 8, Color{ 170, 172, 178, 255 }, Chrome, 1 );
}

}   // namespace

Color paintShade( Color paint, float k )
{
    auto shade = [k]( unsigned char v ) { return clampf( ( static_cast<float>( v ) - 2.0f ) / 248.0f * k, 0.01f, 1.0f ); };
    if ( paint.g == 1 && paint.r == paint.b && paint.r > 1 ) return keyA( shade( paint.r ) );
    if ( paint.r == 1 && paint.g == paint.b && paint.g > 1 ) return keyB( shade( paint.g ) );
    if ( paint.b == 1 && paint.r == paint.g && paint.r > 1 ) return keyC( shade( paint.r ) );
    return scaleColor( paint, k );
}

void buildWheel( MeshBuilder &mb, float r, Color rims, int level, float width, int spokes, int round )
{
    const Color tyre{ 20, 20, 22, 255 };   // tagWheels() finds the wheels by it
    // (no wheel of fewer than twelve sides: at 60 m an octagon is still one; what stands close by has sixteen)
    const int   sides = round > 0 ? round : level <= 0 ? 12 : level == 1 ? 16 : level == 2 ? 20 : 24;
    const float w = width * 0.5f;
    auto        ring = [&]( float x, float rad, int i )
    {
        const float a = Tau * static_cast<float>( i % sides ) / static_cast<float>( sides );
        return Vector3{ x, std::sin( a ) * rad, std::cos( a ) * rad };
    };
    // A band of the wheel between two circles, with the normals of a surface of revolution.
    auto band = [&]( Vector2 p, Vector2 q, Vector2 np, Vector2 nq, Color col, Mat mat )
    {
        for ( int i = 0; i < sides; ++i )
        {
            auto n = [&]( Vector2 v, int j )
            {
                const float a = Tau * static_cast<float>( j % sides ) / static_cast<float>( sides );
                return Vector3Normalize( Vector3{ v.x, std::sin( a ) * v.y, std::cos( a ) * v.y } );
            };
            mb.triN( ring( p.x, p.y, i ), ring( p.x, p.y, i + 1 ), ring( q.x, q.y, i + 1 ), n( np, i ), n( np, i + 1 ),
                     n( nq, i + 1 ), col, mat );
            mb.triN( ring( p.x, p.y, i ), ring( q.x, q.y, i + 1 ), ring( q.x, q.y, i ), n( np, i ), n( nq, i + 1 ),
                     n( nq, i ), col, mat );
        }
    };
    auto disc = [&]( float x, float rad, float nx, Color col, Mat mat )
    {
        for ( int i = 0; i < sides; ++i )
            mb.tri( Vector3{ x, 0, 0 }, ring( x, rad, i + ( nx > 0 ? 0 : 1 ) ), ring( x, rad, i + ( nx > 0 ? 1 : 0 ) ),
                    col, mat );
    };
    const float rim = r * 0.67f;
    if ( level <= 0 )
    {
        band( { -w, r }, { w, r }, { 0, 1 }, { 0, 1 }, tyre, Dull );
        band( { w, r }, { w, rim }, { 1, 0 }, { 1, 0 }, tyre, Dull );
        disc( w, rim, 1.0f, rims, Chrome );
        disc( -w, r, -1.0f, tyre, Dull );
        return;
    }
    // The tyre, its shoulders rounded (the inner one only for the player, who sees it).
    const float s = std::min( 0.045f, r * 0.14f );
    if ( level >= 3 )
    {
        band( { -w, rim }, { -w, r - s }, { -1, 0 }, { -1, 0.3f }, tyre, Dull );
        band( { -w, r - s }, { -w + s, r }, { -1, 0.5f }, { -0.3f, 1 }, tyre, Dull );
    }
    else
        band( { -w, rim }, { -w + s, r }, { -1, 0.3f }, { -0.3f, 1 }, tyre, Dull );
    band( { -w + s, r }, { w - s, r }, { 0, 1 }, { 0, 1 }, tyre, Dull );
    band( { w - s, r }, { w, r - s }, { 0.3f, 1 }, { 1, 0.5f }, tyre, Dull );
    band( { w, r - s }, { w, rim }, { 1, 0.3f }, { 1, 0 }, tyre, Dull );
    disc( -w, rim, -1.0f, tyre, Dull );
    if ( level == 1 )
    {
        band( { w, rim }, { w + 0.012f, rim * 0.82f }, { 0.7f, 0.7f }, { 0.7f, -0.3f }, rims, Chrome );
        disc( w + 0.012f, rim * 0.82f, 1.0f, scaleColor( rims, 0.8f ), Chrome );
        disc( w + 0.02f, r * 0.18f, 1.0f, rims, Chrome );
        return;
    }
    // The rim: a bright lip, a dark dish, the spokes standing out of it, a hub cap.
    band( { w, rim }, { w + 0.018f, rim * 0.93f }, { 0.6f, 0.8f }, { 1, 0 }, rims, Chrome );
    if ( level >= 3 )
        band( { w + 0.018f, rim * 0.93f }, { w + 0.004f, rim * 0.86f }, { 1, 0 }, { 0.6f, -0.8f }, rims, Chrome );
    disc( w + 0.004f, rim * ( level >= 3 ? 0.86f : 0.93f ), 1.0f, scaleColor( rims, 0.32f ), Chrome );
    for ( int k = 0; k < spokes; ++k )
    {
        const float   a = Tau * static_cast<float>( k ) / static_cast<float>( spokes );
        const Vector3 d = { 0, std::sin( a ), std::cos( a ) }, n = { 0, -std::cos( a ), std::sin( a ) };
        auto          p = [&]( float along, float across, float x )
        { return Vector3{ x, d.y * along + n.y * across, d.z * along + n.z * across }; };
        const float x0 = w + 0.006f, x1 = w + 0.017f, in = r * 0.1f, out = rim * 0.9f, wi = r * 0.1f, wo = r * 0.065f;
        mb.quad( p( in, -wi * 0.5f, x1 ), p( out, -wo * 0.5f, x1 ), p( out, wo * 0.5f, x1 ), p( in, wi * 0.5f, x1 ),
                 rims, Chrome );
        for ( float e : { -1.0f, 1.0f } )
            mb.quad( p( in, e * wi * 0.5f, x1 ), p( out, e * wo * 0.5f, x1 ), p( out, e * wo * 0.85f, x0 ),
                     p( in, e * wi * 0.85f, x0 ), scaleColor( rims, 0.65f ), Chrome );
    }
    disc( w + 0.022f, r * 0.15f, 1.0f, rims, Chrome );
}

void placeWheel( MeshBuilder &mb, Vector3 at, float r, Color rims, int level, float width, int spokes, int round )
{
    MeshBuilder wheel;
    buildWheel( wheel, r, rims, level, width, spokes, round );
    const float side = at.x < 0.0f ? -1.0f : 1.0f;
    mb.appendBasis( wheel, Vector3{ side, 0, 0 }, Vector3{ 0, 1, 0 }, Vector3{ 0, 0, side }, at );
}

void buildCar( MeshBuilder &mb, const CarShape &shape, Color paint, CarDetailE detail, const Dress &dress, bool wheels )
{
    const Cut      cut = cutOf( detail );
    const Color    upper = dress.m_cabin.a ? dress.m_cabin : paint;
    const Body     body = buildBody( mb, shape, paint, dress, cut );
    const Grid     cabin = buildCabin( mb, shape, upper, cut );
    const Grid    &g = body.m_grid;
    const float    z0 = g.m_z.front(), z1 = g.m_z.back();
    const float    top = static_cast<float>( HalfNear - 1 );
    const bool     far = cut.m_far;
    const Station &mid = shape.m_body[shape.m_body.size() / 2];
    if ( shape.m_dome )
        buildWings( mb, shape, paint, cut );
    else
        buildLamps( mb, body, shape, cut );
    // The decals, cut from the surfaces themselves.
    if ( !far && dress.m_decal == 1 )
        for ( float side : { -1.0f, 1.0f } )
        {
            g.patch( mb, side, z0 + 0.02f, z1 - 0.02f, topColumn( 0.36f ), topColumn( 0.13f ), 0.01f,
                     dress.m_decalColor, Paint );
            if ( shape.m_cabin.size() >= 4 )
                cabin.patch( mb, side, mixCabin( shape.m_cabin[1], shape.m_cabin[2], 0.1f ).m_z,
                             mixCabin( shape.m_cabin[1], shape.m_cabin[2], 0.86f ).m_z, 5.45f, 5.82f, 0.012f,
                             dress.m_decalColor, Paint );
        }
    if ( !far && dress.m_decal == 2 )
        for ( float side : { -1.0f, 1.0f } )
            g.patch( mb, side, z0 + 0.04f, z1 - 0.04f, 4.4f, 5.45f, 0.01f, dress.m_decalColor, Paint );
    if ( !far && dress.m_decal == 5 )
    {   // Chequers across the bonnet.
        const float from = shape.m_cabin.size() >= 4 ? shape.m_cabin[3].m_z + 0.1f : z1 - 0.9f;
        const float len = std::max( 0.2f, z1 - 0.08f - from ) / 3.0f;
        const float ks[5] = { 8.0f, topColumn( 0.66f ), topColumn( 0.44f ), topColumn( 0.22f ), top };
        for ( int row = 0; row < 3; ++row )
            for ( int col = 0; col < 4; ++col )
                for ( float side : { -1.0f, 1.0f } )
                    g.patch( mb, side, from + len * row, from + len * ( row + 1 ), ks[col], ks[col + 1], 0.011f,
                             ( row + col + ( side > 0 ? 1 : 0 ) ) % 2 ? dress.m_decalColor
                                                                      : Color{ 240, 240, 240, 255 },
                             Paint );
    }
    if ( !far && ( dress.m_decal == 3 || dress.m_decal == 6 ) )
    {   // Roundels and globes on the doors.
        const float h = mid.m_yt - mid.m_yb, y = mid.m_yb + 0.52f * h, r = std::min( 0.26f, 0.22f * h / 0.6f ),
                    z = mid.m_z;
        for ( float side : { -1.0f, 1.0f } )
        {
            if ( dress.m_decal == 3 )
            {
                flankDisc( mb, body, Vector2{ z, y }, side, r, 0.014f, dress.m_decalColor );
                flankDisc( mb, body, Vector2{ z, y }, side, r * 0.72f, 0.019f, Color{ 244, 244, 240, 255 } );
            }
            else
            {   // The globe: an ocean, two continents and a meridian.
                flankDisc( mb, body, Vector2{ z, y }, side, r, 0.014f, Color{ 30, 90, 190, 255 } );
                flankDisc( mb, body, Vector2{ z - r * 0.3f, y + r * 0.25f }, side, r * 0.35f, 0.019f,
                           Color{ 70, 170, 70, 255 } );
                flankDisc( mb, body, Vector2{ z + r * 0.35f, y - r * 0.3f }, side, r * 0.3f, 0.019f,
                           Color{ 70, 170, 70, 255 } );
                g.patch( mb, side, z - 0.012f, z + 0.012f, 3.4f, 6.2f, 0.024f, Color{ 240, 240, 240, 255 }, Paint );
            }
        }
    }
    if ( cut.m_trim && shape.m_cabin.size() >= 4 )
    {
        const CabinStation &d = shape.m_cabin[3];
        const float         doorFront = d.m_z - 0.14f;
        const float doorRear = lerpf( shape.m_cabin[1].m_z, shape.m_cabin[2].m_z,
                                      shape.m_sideGlass ? ( shape.m_twoDoor ? 0.22f : 0.14f ) : 0.72f );
        for ( float side : { -1.0f, 1.0f } )
        {
            const Color seam = paintShade( paint, 0.45f );
            for ( float z : { doorRear, doorFront } )
                g.patch( mb, side, z - 0.007f, z + 0.007f, 3.0f, 6.6f, 0.005f, seam, Dull );
            g.patch( mb, side, doorRear + 0.1f, doorRear + 0.27f, 5.75f, 6.05f, 0.016f, Trim, Chrome );
            // The mirror on its stalk at the foot of the windscreen.
            const float   z = d.m_z - 0.22f;
            const Vector3 root = g.at( z, 6.4f );
            const Vector3 at = { side * ( std::max( root.x, d.m_hwB ) + 0.1f ), std::max( root.y, d.m_yB ) + 0.09f, z };
            mb.limb( Vector3{ side * ( root.x - 0.05f ), root.y, z }, at, 0.022f, 0.02f, 6, Trim, Dull, 0 );
            mb.ball( at, Vector3{ 0.085f, 0.062f, 0.055f }, paint, cut.m_wheel >= 3 ? 1 : 0, Paint );
        }
        if ( shape.m_intake )
            for ( float side : { -1.0f, 1.0f } )
                g.patch( mb, side, shape.m_wheelRear + shape.m_wheelR + 0.16f,
                         shape.m_wheelRear + shape.m_wheelR + 0.62f, 3.4f, 5.1f, 0.012f, Under, Dull );
    }
    // The arches' lips.
    if ( cut.m_wheel >= 2 && !shape.m_dome )
        for ( float wheel : { shape.m_wheelFront, shape.m_wheelRear } )
        {
            if ( wheel < z0 || wheel > z1 ) continue;   // not under this body (a lorry's rear axle)
            const float ra = shape.m_wheelR + shape.m_archGap;
            const int   steps = cut.m_wheel >= 3 ? 16 : 8;
            for ( float side : { -1.0f, 1.0f } )
            {
                const size_t first = mb.vertexCount();
                auto         p = [&]( int i, float rad, float lift )
                {
                    const float a = PI * static_cast<float>( i ) / static_cast<float>( steps );
                    const float z = wheel - std::cos( a ) * rad, y = shape.m_wheelR + std::sin( a ) * rad;
                    float       k = 2.0f;
                    while ( k < 8.0f && g.at( z, k + 0.25f ).y < y - 0.002f ) k += 0.25f;
                    const float x = std::max( g.at( z, k ).x, g.at( z, std::min( k + 0.5f, 6.0f ) ).x );
                    return Vector3{ side * ( x + lift ), y, z };
                };
                const Color lip = shape.m_rally ? Trim : paintShade( paint, 0.82f );
                const float wide = shape.m_rally ? 0.075f : 0.035f;
                for ( int i = 0; i < steps; ++i )
                {
                    mb.quad( p( i, ra, 0.022f ), p( i + 1, ra, 0.022f ), p( i + 1, ra + wide, 0.008f ),
                             p( i, ra + wide, 0.008f ), lip, shape.m_rally ? Dull : Paint );
                    mb.quad( p( i, ra, -0.06f ), p( i + 1, ra, -0.06f ), p( i + 1, ra, 0.022f ), p( i, ra, 0.022f ),
                             Under, Dull );
                }
                mb.smoothNormals( first, 45.0f );
            }
        }
    // Wheels.
    const float hw = mid.m_hw;
    if ( wheels )
        for ( float z : { shape.m_wheelFront, shape.m_wheelRear } )
            for ( float side : { -1.0f, 1.0f } )
                placeWheel( mb,
                            Vector3{ side * ( shape.m_track > 0.0f ? shape.m_track : hw - 0.155f ), shape.m_wheelR, z }, shape.m_wheelR, dress.m_rims,
                            detail == CarDetailE::PARKED ? 1 : cut.m_wheel, 0.27f, shape.m_spokes,
                            detail == CarDetailE::PARKED ? 14 : 0 );
    const Station &tail = shape.m_body.front();
    if ( shape.m_rally && !far )   // the board the rear plate is screwed to, below the high tail
        mb.box( Vector3{ 0.0f, 0.42f, tail.m_z + 0.075f }, Vector3{ 0.2f, 0.07f, 0.075f }, Trim );
    if ( shape.m_rally )
    {   // Mud flaps behind the wheels, a pod of lamps on the bonnet, a scoop on the roof.
        for ( float side : { -1.0f, 1.0f } )
            for ( float z :
                  { shape.m_wheelFront - shape.m_wheelR - 0.12f, shape.m_wheelRear - shape.m_wheelR - 0.12f } )
                mb.box( Vector3{ side * ( hw - 0.15f ), 0.22f, z }, Vector3{ 0.16f, 0.2f, 0.015f },
                        Color{ 24, 24, 26, 255 } );
        const float z = z1 - 0.3f, y = g.at( z, top ).y;
        if ( !far )
        {
            if ( cut.m_wheel >= 3 )
                mb.roundBox( Vector3{ 0, y + 0.06f, z + 0.14f }, Vector3{ 0.55f, 0.07f, 0.06f }, 0.03f,
                             Color{ 24, 24, 26, 255 } );
            else
                mb.box( Vector3{ 0, y + 0.06f, z + 0.14f }, Vector3{ 0.55f, 0.07f, 0.06f }, Color{ 24, 24, 26, 255 } );
            for ( int k = 0; k < 4; ++k )
                mb.ball( Vector3{ -0.39f + 0.26f * static_cast<float>( k ), y + 0.07f, z + 0.2f },
                         Vector3{ 0.085f, 0.07f, 0.03f }, HeadCol, cut.m_wheel >= 3 ? 1 : 0, Mat{ 0.8f, 0.3f } );
            const CabinStation &roof = shape.m_cabin[2];
            mb.roundBox( Vector3{ 0, roof.m_yT + 0.075f, roof.m_z - 0.35f }, Vector3{ 0.17f, 0.045f, 0.22f }, 0.035f,
                         Color{ 24, 24, 26, 255 } );
        }
    }
    if ( shape.m_wing > 0.0f )
    {
        const float   z = tail.m_z + 0.28f, deck = g.at( z, top ).y, y = tail.m_yt + shape.m_wing;
        const Vector3 blade = { tail.m_hw * 0.95f, 0.033f, 0.2f };
        if ( far )
            mb.box( Vector3{ 0, y, z }, blade, paint, Paint );
        else
            mb.roundBox( Vector3{ 0, y, z }, blade, 0.03f, paint, Paint );
        for ( float side : { -1.0f, 1.0f } )
        {
            const Vector3 foot = { side * tail.m_hw * 0.6f, ( y + deck ) * 0.5f - 0.02f, z };
            if ( !far )
            {
                const Vector3 post = { 0.025f, std::max( 0.03f, ( y - deck ) * 0.5f + 0.02f ), 0.08f };
                const Vector3 tip = { side * tail.m_hw * 0.95f, y, z }, plate = { 0.018f, 0.075f, 0.21f };
                if ( cut.m_wheel >= 3 )
                {
                    mb.roundBox( foot, post, 0.015f, Trim );
                    mb.roundBox( tip, plate, 0.015f, Trim );
                }
                else
                {
                    mb.box( foot, post, Trim );
                    mb.box( tip, plate, Trim );
                }
            }
        }
    }
}

CarShape playerShape( int index )
{
    CarShape s;
    switch ( index )
    {
    case 0:   // Wedge coupe: slim lamps, side intakes.
        s.m_body = { { -2.2f, 0.88f, 0.30f, 0.86f }, { -1.7f, 0.92f, 0.24f, 0.88f }, { -0.6f, 0.94f, 0.22f, 0.86f },
                     { 0.6f, 0.94f, 0.21f, 0.78f },  { 1.5f, 0.90f, 0.21f, 0.64f },  { 2.05f, 0.80f, 0.24f, 0.50f },
                     { 2.25f, 0.66f, 0.30f, 0.42f } };
        s.m_cabin = { { -1.65f, 0.80f, 0.87f, 0.80f, 0.87f },
                      { -0.75f, 0.80f, 0.86f, 0.62f, 1.10f },
                      { -0.05f, 0.82f, 0.82f, 0.62f, 1.12f },
                      { 0.75f, 0.84f, 0.77f, 0.84f, 0.77f } };
        s.m_wheelFront = 1.38f;
        s.m_wheelRear = -1.35f;
        s.m_wheelR = 0.33f;
        s.m_wing = 0.16f;
        s.m_intake = true;
        s.m_grille = 0.25f;
        s.m_head = s.m_tail = LampE::SLIM;
        break;
    case 1:   // Small rounded coupe: round lamps, a smiling inlet.
        s.m_body = { { -1.9f, 0.82f, 0.28f, 0.84f }, { -1.4f, 0.86f, 0.22f, 0.86f }, { 0.0f, 0.86f, 0.22f, 0.80f },
                     { 1.1f, 0.84f, 0.22f, 0.72f },  { 1.7f, 0.76f, 0.26f, 0.60f },  { 1.95f, 0.60f, 0.32f, 0.50f } };
        s.m_cabin = { { -1.35f, 0.74f, 0.85f, 0.74f, 0.85f },
                      { -0.8f, 0.76f, 0.84f, 0.60f, 1.18f },
                      { 0.0f, 0.76f, 0.80f, 0.60f, 1.18f },
                      { 0.55f, 0.76f, 0.78f, 0.76f, 0.78f } };
        s.m_wheelFront = 1.25f;
        s.m_wheelRear = -1.2f;
        s.m_wheelR = 0.31f;
        s.m_head = s.m_tail = LampE::ROUND;
        s.m_twoDoor = true;
        s.m_grille = 0.8f;
        break;
    case 3:   // Rally hatchback: high off the ground, a wing, flaps and lamps.
        s.m_body = { { -2.0f, 0.86f, 0.42f, 0.98f }, { -1.75f, 0.9f, 0.36f, 1.02f }, { 0.4f, 0.9f, 0.34f, 0.96f },
                     { 1.4f, 0.88f, 0.36f, 0.86f },  { 1.95f, 0.8f, 0.42f, 0.74f },  { 2.08f, 0.7f, 0.46f, 0.66f } };
        s.m_cabin = { { -1.85f, 0.8f, 1.0f, 0.8f, 1.0f },
                      { -1.5f, 0.82f, 0.98f, 0.66f, 1.5f },
                      { 0.2f, 0.82f, 0.94f, 0.66f, 1.52f },
                      { 0.85f, 0.84f, 0.88f, 0.84f, 0.88f } };
        s.m_wheelFront = 1.35f;
        s.m_wheelRear = -1.3f;
        s.m_wheelR = 0.36f;
        s.m_wing = 0.22f;
        s.m_rally = true;
        s.m_spokes = 6;
        s.m_grille = 0.9f;
        s.m_head = LampE::TWIN;
        break;
    default:   // Low concept car with a canopy and a big wing: a light bar across the tail.
        s.m_body = { { -2.35f, 0.96f, 0.26f, 0.80f }, { -1.6f, 1.0f, 0.20f, 0.84f }, { -0.4f, 1.0f, 0.18f, 0.74f },
                     { 0.8f, 0.98f, 0.18f, 0.62f },   { 1.8f, 0.90f, 0.18f, 0.46f }, { 2.4f, 0.70f, 0.22f, 0.34f } };
        s.m_cabin = { { -1.5f, 0.62f, 0.80f, 0.62f, 0.80f },
                      { -0.7f, 0.64f, 0.76f, 0.50f, 1.0f },
                      { 0.0f, 0.64f, 0.70f, 0.50f, 1.02f },
                      { 0.9f, 0.62f, 0.62f, 0.62f, 0.62f } };
        s.m_wheelFront = 1.5f;
        s.m_wheelRear = -1.45f;
        s.m_wheelR = 0.34f;
        s.m_archGap = 0.045f;
        s.m_wing = 0.3f;
        s.m_rearBar = true;
        s.m_head = s.m_tail = LampE::SLIM;
        s.m_intake = true;
        s.m_spokes = 7;
        s.m_grille = 0.0f;
        break;
    }
    s.m_body.front().m_z -= 0.05f;   // the tail where the car's length says it is
    return s;
}

CarShape hatchShape()
{
    CarShape s;
    s.m_body = { { -1.95f, 0.84f, 0.30f, 0.95f },
                 { -1.7f, 0.86f, 0.25f, 1.0f },
                 { 1.2f, 0.86f, 0.25f, 0.92f },
                 { 1.85f, 0.80f, 0.30f, 0.78f },
                 { 1.95f, 0.92f, 0.36f, 0.82f } };
    s.m_cabin = { { -1.85f, 0.78f, 1.0f, 0.78f, 1.0f },
                  { -1.55f, 0.80f, 0.98f, 0.70f, 1.45f },
                  { 0.35f, 0.80f, 0.94f, 0.70f, 1.48f },
                  { 0.95f, 0.80f, 0.92f, 0.80f, 0.92f } };
    s.m_wheelFront = 1.25f;
    s.m_wheelRear = -1.25f;
    s.m_wheelR = 0.31f;
    s.m_grille = 0.5f;
    s.m_tail = LampE::TALL;
    return s;
}

CarShape saloonShape()
{
    CarShape s;
    s.m_body = { { -2.3f, 0.86f, 0.32f, 0.92f },
                 { -1.9f, 0.89f, 0.27f, 0.96f },
                 { 1.4f, 0.89f, 0.27f, 0.92f },
                 { 2.15f, 0.84f, 0.32f, 0.80f },
                 { 2.3f, 0.86f, 0.38f, 0.75f } };
    s.m_cabin = { { -1.6f, 0.80f, 0.96f, 0.80f, 0.96f },
                  { -0.95f, 0.82f, 0.95f, 0.70f, 1.40f },
                  { 0.35f, 0.82f, 0.93f, 0.70f, 1.42f },
                  { 1.05f, 0.80f, 0.94f, 0.80f, 0.94f } };
    s.m_wheelFront = 1.45f;
    s.m_wheelRear = -1.4f;
    s.m_wheelR = 0.32f;
    s.m_grille = 1.0f;
    return s;
}

CarShape vanShape()
{
    CarShape s;
    s.m_body = { { -2.45f, 0.95f, 0.35f, 1.05f }, { 2.0f, 0.95f, 0.35f, 1.05f }, { 2.45f, 0.945f, 0.36f, 0.95f } };
    s.m_cabin = { { -2.44f, 0.94f, 1.05f, 0.94f, 1.05f },
                  { -2.4f, 0.94f, 1.05f, 0.90f, 2.05f },
                  { 1.2f, 0.94f, 1.05f, 0.90f, 2.05f },
                  { 1.95f, 0.94f, 1.05f, 0.94f, 1.05f } };
    s.m_wheelFront = 1.6f;
    s.m_wheelRear = -1.6f;
    s.m_wheelR = 0.36f;
    s.m_sideGlass = false;
    s.m_grille = 0.7f;
    s.m_tail = LampE::TALL;
    return s;
}

CarShape beetleShape()
{
    CarShape s;
    s.m_body = { { -2.0f, 0.46f, 0.46f, 0.72f },
                 { -1.6f, 0.62f, 0.32f, 0.96f },
                 { 0.9f, 0.64f, 0.30f, 0.94f },
                 { 1.6f, 0.56f, 0.34f, 0.78f },
                 { 2.0f, 0.42f, 0.46f, 0.64f } };
    // The four places the trim goes by; the roof's arc itself is domeSlices().
    s.m_cabin = { { -1.66f, 0.62f, 0.93f, 0.62f, 0.93f },
                  { -0.95f, 0.62f, 0.93f, 0.46f, 1.45f },
                  { -0.12f, 0.62f, 0.93f, 0.43f, 1.53f },
                  { 0.82f, 0.62f, 0.93f, 0.62f, 0.93f } };
    s.m_wheelFront = 1.3f;
    s.m_wheelRear = -1.2f;
    s.m_wheelR = 0.33f;
    s.m_track = 0.66f;
    s.m_dome = true;
    s.m_grille = 0.0f;
    return s;
}

CarShape estateShape()
{
    CarShape s = saloonShape();
    s.m_cabin = { { -2.2f, 0.80f, 0.96f, 0.80f, 0.96f },
                  { -2.0f, 0.82f, 0.95f, 0.72f, 1.42f },
                  { 0.35f, 0.82f, 0.93f, 0.70f, 1.42f },
                  { 1.05f, 0.80f, 0.94f, 0.80f, 0.94f } };
    s.m_tail = LampE::TALL;
    return s;
}

}   // namespace sunstreak
