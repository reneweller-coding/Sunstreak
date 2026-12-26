/**
 * @file Relief.cpp
 * @brief A canyon to drive along and rock walls beside a valley road (see Relief.h).
 *
 * The shape of a side at one segment is a cross-section: a row of points, each so many metres beyond the shoulder and so
 * high above the road. Every segment of a kind has the same number of them, so neighbouring cross-sections are joined
 * point by point into rock. Their heights come from the words of the place, their distances wander with noise along the
 * road: that makes the promontories, the side canyons and the ribs of a wall.
 *
 * @author Rene Weller
 */
#include "Relief.h"

#include "Biome.h"
#include "MathUtil.h"
#include "MeshBuilder.h"
#include "Noise.h"
#include "Rng.h"
#include "Track.h"
#include "Train.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <unordered_map>

namespace sunstreak
{

namespace
{

constexpr int   ProfileMax = 40;     ///< points of a cross-section at most
constexpr float RimDrop = 5.0f;      ///< the ground falls this far from the shoulder to a gorge's rim, to open the view
constexpr int   NearColumns = 5;     ///< a gorge's points up to here are laid segment by segment, the rest every second
constexpr long  SmoothReach = 70;    ///< segments either side that the smoothed centre line is taken over
constexpr long  BendReach = 40;      ///< and that the road's bending is taken over

/** @brief What the strip between a cross-section's point and the one before it is. */
enum class FaceE : uint8_t
{
    ROCK,    ///< rock in its own colour
    LEDGE,   ///< a ledge: trees may stand at its end
    LAND,    ///< the land's colour
    WATER,   ///< the river
};

/** @brief The cross-section of one side at one segment. */
struct Profile
{
    int   m_n = 0;                  ///< points
    float m_d[ProfileMax] = {};     ///< metres beyond the shoulder
    float m_y[ProfileMax] = {};     ///< metres above the road
    Color m_col[ProfileMax] = {};   ///< of the strip that ends at the point
    FaceE m_face[ProfileMax] = {};  ///< and what it is

    /**
     * @brief Adds a point, never nearer than a little beyond the last one.
     * @param[in] d     metres beyond the shoulder
     * @param[in] y     height
     * @param[in] col   the strip's colour
     * @param[in] face  what it is
     */
    void add( float d, float y, Color col, FaceE face = FaceE::ROCK )
    {
        if ( m_n >= ProfileMax ) return;
        if ( m_n > 0 ) d = std::max( d, m_d[m_n - 1] + 1.5f );
        m_d[m_n] = d;
        m_y[m_n] = y;
        m_col[m_n] = col;
        m_face[m_n] = face;
        ++m_n;
    }

    /**
     * @brief The height at a distance.
     * @param[in] a  metres beyond the shoulder
     * @return metres above the road
     */
    float height( float a ) const
    {
        if ( m_n == 0 ) return 0.0f;
        if ( a <= m_d[0] ) return m_y[0];
        for ( int k = 1; k < m_n; ++k )
            if ( a <= m_d[k] ) return lerpf( m_y[k - 1], m_y[k], ( a - m_d[k - 1] ) / ( m_d[k] - m_d[k - 1] ) );
        return m_y[m_n - 1];
    }
};

/**
 * @brief The levels of a wall of a kind of rock.
 * @param[in] style  the rock
 * @return how many faces lie one above another
 */
int cliffLevels( CliffE style )
{
    return style == CliffE::GRANITE ? 2 : style == CliffE::STRATA ? 4 : 3;
}

/**
 * @brief The cross-section of a side at a segment.
 * @param[in] r     the relief's words
 * @param[in] seed  the track's seed
 * @param[in] j     the segment
 * @param[in] s     0 left, 1 right
 * @return it
 */
Profile profileOf( const ReliefSide &r, uint64_t seed, long j, int s )
{
    Profile      p;
    const double at = static_cast<double>( j ) * SegmentLength;
    // Noise along the road, one value every `len` metres, its own for each salt and side.
    auto n = [&]( double len, int salt )
    { return valueNoise( at / len, salt * 13.7 + s * 57.3, seed + 4000u + static_cast<uint64_t>( salt ) ); };
    const int nc = std::max( 1, r.m_colours );
    // A colour, its brightness wandering a little from facet to facet.
    auto tone = [&]( Color c, int salt ) { return scaleColor( c, 0.88f + 0.24f * n( 17.0, 90 + salt % 9 ) ); };
    const Color green = { 92, 112, 58, 255 };

    if ( r.m_type == ReliefE::GORGE )
    {
        const float e = r.m_start, w = r.m_width;
        const int   steps = std::clamp( r.m_steps, 2, 5 );
        const float cliff = ( r.m_height - 4.0f ) * 0.66f / static_cast<float>( steps ),
                    talus = ( r.m_height - 4.0f ) * 0.34f / static_cast<float>( steps ), drop = cliff + talus;
        auto strata = [&]( int i ) { return r.m_colour[static_cast<size_t>( i % nc )]; };
        // The near wall: the rim's shelf, then cliff and talus by turns.
        p.add( e, -RimDrop, strata( 0 ), FaceE::LAND );
        // Bays in the rim, deep enough that one looks across at their walls.
        const float rim = e + 1.0f + 110.0f * std::max( 0.0f, n( 170.0, 1 ) - 0.55f ) + 14.0f * std::max( 0.0f, n( 45.0, 2 ) - 0.4f );
        p.add( rim, -RimDrop - 0.5f, strata( 0 ), FaceE::LAND );
        const float span = 0.34f * w;
        for ( int i = 0; i < steps; ++i )
        {
            const float amp = std::min( 6.0f + 9.0f * static_cast<float>( i ), 30.0f );
            const float off = ( n( 150.0, 10 + i ) - 0.5f ) * 2.0f * amp + ( n( 37.0, 20 + i ) - 0.5f ) * amp * 0.7f +
                              ( n( 11.0, 30 + i ) - 0.5f ) * 4.0f;
            const float base = rim + span * static_cast<float>( i ) / static_cast<float>( steps );
            const float y = -4.0f - drop * static_cast<float>( i );
            p.add( base + 2.0f + off, y - cliff * 0.5f, tone( strata( 2 * i ), i ) );
            p.add( base + 5.0f + off, y - cliff, tone( strata( 2 * i + 1 ), i + 1 ) );
            p.add( base + span / static_cast<float>( steps ) + off * 0.5f, y - drop,
                   tone( lerpColor( strata( 2 * i + 1 ), strata( 2 * i + 2 ), 0.5f ), i + 2 ), FaceE::LEDGE );
        }
        // The floor, its river winding along.
        const float floor = -r.m_height;
        const float middle = e + w * 0.49f + ( n( 260.0, 40 ) - 0.5f ) * 0.14f * w, half = 10.0f + 10.0f * n( 90.0, 41 );
        const Color earth = lerpColor( strata( 2 * steps - 1 ), green, 0.3f );
        const Color bank = lerpColor( earth, green, 0.6f );
        p.add( middle - half - 9.0f, floor, tone( earth, 3 ) );
        p.add( middle - half, floor - 0.8f, tone( bank, 4 ) );
        p.add( middle + half, floor - 0.8f, r.m_river ? r.m_water : tone( scaleColor( earth, 1.1f ), 5 ),
               r.m_river ? FaceE::WATER : FaceE::ROCK );
        p.add( middle + half + 9.0f, floor, tone( bank, 6 ) );
        // The far wall, in the same strata, with side canyons cut into it.
        const float notch = smoothstepf( 0.55f, 0.82f, n( 430.0, 50 ) ) * 0.24f * w;
        // It stands higher than this rim, so that it rises over the drop as a wall of its own.
        const float lift = r.m_height * ( 0.03f + 0.14f * n( 310.0, 55 ) );
        const float farDrop = ( r.m_height + lift ) / static_cast<float>( steps ), farCliff = farDrop * 0.68f;
        for ( int i = steps - 1; i >= 0; --i )
        {
            const float amp = 24.0f + 14.0f * static_cast<float>( steps - 1 - i );
            const float off = ( n( 240.0, 60 + i ) - 0.5f ) * 2.0f * amp + ( n( 55.0, 70 + i ) - 0.5f ) * amp * 0.8f +
                              ( n( 13.0, 80 + i ) - 0.5f ) * 6.0f;
            const float base = e + w * 0.64f + 0.36f * w * static_cast<float>( steps - 1 - i ) / static_cast<float>( steps ) +
                               notch * ( 1.0f - 0.12f * static_cast<float>( i ) );
            const float y = lift - farDrop * static_cast<float>( i );
            p.add( base + off - 6.0f, y - farCliff, tone( lerpColor( strata( 2 * i + 1 ), strata( 2 * i + 2 ), 0.5f ), i ),
                   FaceE::LEDGE );
            p.add( base + off - 3.0f, y - farCliff * 0.5f, tone( strata( 2 * i + 1 ), i + 4 ) );
            p.add( base + off, y, tone( strata( 2 * i ), i + 5 ) );
        }
        // The plateau beyond, its line against the haze uneven.
        const float edge = p.m_d[p.m_n - 1];
        // (It stands a little higher than the road, so that its line is seen over the drop.)
        p.add( edge + 16.0f, lift + n( 120.0, 81 ) * 8.0f, strata( 0 ), FaceE::LAND );
        p.add( edge + 90.0f, lift + ( n( 180.0, 82 ) - 0.4f ) * 30.0f, strata( 0 ), FaceE::LAND );
        p.add( edge + 320.0f, lift + ( n( 250.0, 83 ) - 0.6f ) * 50.0f, strata( 0 ), FaceE::LAND );
        return p;
    }

    // A wall: scree at its foot, faces and ledges above one another, a crest and the heights behind.
    const float f = r.m_start;
    const float low = 0.35f + 0.65f * smoothstepf( r.m_gap - 0.07f, r.m_gap + 0.07f, n( 310.0, 101 ) );
    const float high = r.m_height * ( 0.68f + 0.64f * n( 190.0, 100 ) ) * ( r.m_gap > 0.0f ? low : 1.0f );
    const float ribs = ( n( 46.0, 102 ) - 0.5f ) * 18.0f + ( n( 14.0, 103 ) - 0.5f ) * 7.0f;
    const Color c1 = r.m_colour[0], c2 = r.m_colour[1];
    const int   levels = cliffLevels( r.m_style );
    const bool  jungleBare = n( 28.0, 135 ) > 0.62f;
    const bool  column = ( j & 1 ) != 0;
    p.add( f, -0.3f, c1, FaceE::LAND );
    p.add( f + 9.0f + ribs * 0.4f, high * 0.09f, tone( lerpColor( c1, r.m_style == CliffE::JUNGLE ? green : c2, 0.45f ), 1 ) );
    const float face = high * 0.91f / static_cast<float>( levels );
    float       along = f + 12.0f, y = high * 0.09f;
    for ( int i = 0; i < levels; ++i )
    {
        const float ledge = r.m_style == CliffE::GRANITE  ? 2.0f + 4.0f * n( 33.0, 140 + i )
                            : r.m_style == CliffE::STRATA ? 6.0f + 9.0f * n( 45.0, 140 + i )
                                                          : 4.0f + 4.0f * n( 33.0, 140 + i );
        const float wander = r.m_style == CliffE::STRATA || r.m_style == CliffE::ICE ? 18.0f : 9.0f;
        float       off = ribs + ( n( 60.0, 110 + i ) - 0.5f ) * wander;
        if ( r.m_style == CliffE::BASALT && column ) off += 2.6f;
        if ( r.m_style == CliffE::ICE )
            off += ( hashFloat( seed + 4200u + static_cast<uint64_t>( i ), static_cast<uint64_t>( j ) ) - 0.5f ) * 10.0f;
        // The colours of the lower and the upper half of the face, and of the ledge.
        Color lo = c1, up = c1, top = lerpColor( c1, green, 0.55f );
        switch ( r.m_style )
        {
        case CliffE::GRANITE:
            if ( n( 17.0, 130 ) > 0.63f ) lo = up = c2;
            else if ( n( 29.0, 131 + i ) > 0.66f ) up = lerpColor( c1, c2, 0.5f );
            break;
        case CliffE::STRATA:
            lo = i % 2 ? c2 : c1;
            up = i % 2 ? c1 : lerpColor( c1, c2, 0.7f );
            top = scaleColor( lerpColor( c1, c2, 0.3f ), 1.15f );
            break;
        case CliffE::BASALT:
            lo = up = scaleColor( c1, column ? 0.76f : 1.08f );
            top = c2;
            break;
        case CliffE::LIMESTONE:
            up = lerpColor( c1, c2, smoothstepf( 0.45f, 0.75f, n( 24.0, 132 + i ) ) );
            top = lerpColor( c2, green, 0.6f );
            break;
        case CliffE::ICE:
            lo = lerpColor( c1, c2, n( 12.0, 133 + i ) );
            up = lerpColor( c1, c2, n( 19.0, 136 + i ) );
            top = Color{ 236, 242, 248, 255 };
            break;
        case CliffE::JUNGLE:
            if ( jungleBare ) lo = up = c2;
            else up = scaleColor( c1, 0.82f );
            top = scaleColor( c1, 1.18f );
            break;
        }
        p.add( along + off, y + face * 0.55f, tone( lo, i ) );
        p.add( along + off + 3.5f, y + face, tone( up, i + 3 ) );
        p.add( along + off + 3.5f + ledge, y + face + high * 0.015f, tone( top, i + 6 ), FaceE::LEDGE );
        along += 5.0f + ledge * 0.7f;
        y += face;
    }
    const float crest = p.m_d[p.m_n - 1];
    p.add( crest + 16.0f, high * ( 1.01f + 0.1f * ( n( 30.0, 120 ) - 0.5f ) ), tone( lerpColor( c1, green, 0.3f ), 2 ) );
    p.add( crest + 90.0f, high * ( 1.08f + 0.3f * ( n( 140.0, 121 ) - 0.5f ) ), c1, FaceE::LAND );
    p.add( crest + 320.0f, high * 0.7f, c1, FaceE::LAND );
    return p;
}

/**
 * @brief The height of the flat land before a relief begins.
 * @param[in] r  the relief
 * @param[in] a  metres beyond the shoulder
 * @return metres above the road
 */
float levelAt( const ReliefSide &r, float a )
{
    if ( r.m_type == ReliefE::CLIFFS ) return -0.3f * smoothstepf( 0.0f, 4.0f, a );
    const float q = clampf( a / std::max( 1.0f, r.m_start ), 0.0f, 1.0f );
    return -RimDrop * q * q;
}

/**
 * @brief The relief's words at a segment and side, whether or not it can stand there.
 * @param[in] seg  the segment
 * @param[in] s    0 left, 1 right
 * @return them, or nullptr
 */
const ReliefSide *wordsAt( const Segment &seg, int s )
{
    const ReliefSide &r = biomeDef( static_cast<BiomeE>( seg.m_blend < 0.5f ? seg.m_biome : seg.m_biomeTo ) )
                              .m_relief[static_cast<size_t>( s )];
    return r.m_type == ReliefE::NONE ? nullptr : &r;
}

/**
 * @brief Whether a segment leaves no room for a relief on a side.
 * @param[in] track  the road
 * @param[in] j      the segment
 * @param[in] s      0 left, 1 right
 * @return true: none there
 */
bool blocked( const Track &track, long j, int s )
{
    const Segment &seg = track.segment( j );
    // (Under a rock gallery the drop on its valley side stays: its windows look down into it.)
    const bool window = seg.m_gallery != 0 && ( seg.m_gallery > 0 ) == ( s == 0 ) &&
                        biomeDef( static_cast<BiomeE>( seg.m_biome ) ).m_rockGallery;
    if ( ( seg.m_flags & ( SEG_TUNNEL | SEG_BRIDGE | SEG_FORK ) ) || ( seg.m_gallery != 0 && !window ) || seg.m_flat > 0.01f ||
         seg.m_trench > 0.01f )
        return true;
    if ( seg.m_runway != 0.0f && ( seg.m_runway > 0.0f ) == ( s == 1 ) ) return true;
    if ( track.serpentineAt( j ) ) return true;
    const BiomeDef &a = biomeDef( static_cast<BiomeE>( seg.m_biome ) );
    const BiomeDef &b = biomeDef( static_cast<BiomeE>( seg.m_biomeTo ) );
    const float     water = lerpf( s == 0 ? a.m_terrain.m_waterLeft : a.m_terrain.m_waterRight,
                                   s == 0 ? b.m_terrain.m_waterLeft : b.m_terrain.m_waterRight, seg.m_blend );
    return water > 0.5f || ( seg.m_blend < 0.5f ? a : b ).m_town;
}

/**
 * @brief Whether the viaduct of a train race stands beside a segment.
 * @param[in] track  the road
 * @param[in] j      the segment
 * @param[in] s      0 left, 1 right
 * @return true if it does
 */
bool byRailway( const Track &track, long j, int s )
{
    const double at = static_cast<double>( std::max( 0L, j ) ) * SegmentLength;
    TrainStretch rails;
    return stageTrain( track, track.stageAt( at ), rails ) && rails.m_side == ( s == 0 ? -1.0f : 1.0f ) &&
           at >= rails.m_from - RailBefore - PortalLength && at < rails.m_to + RailAfter + PortalLength;
}

/** @brief The frame a segment's cross-section is laid in: the road's own and the smoothed one. */
struct Station
{
    Vector3 m_pos{};           ///< the centre line, relative to the chunk's origin
    Vector3 m_right{};         ///< the road's right
    Vector3 m_smooth{};        ///< the smoothed centre line
    Vector3 m_smoothRight{};   ///< and its right
    float   m_bend = 0.0f;     ///< the road's bending over a long stretch (1/m, positive right)
    float   m_edge = 0.0f;     ///< from the centre to the shoulder's outer edge
};

/**
 * @brief A segment's frame.
 * @param[in] track   the road
 * @param[in] j       the segment
 * @param[in] origin  what it is relative to
 * @return it
 */
Station stationAt( const Track &track, long j, const Vec3d &origin )
{
    const Segment &seg = track.segment( j );
    Station        st;
    st.m_pos = relativeTo( seg.m_pos, origin );
    st.m_right = headingRight( seg.m_heading );
    st.m_edge = seg.m_halfWidth + RumbleWidth + ShoulderWidth;
    // Averages with weights falling off to both sides; symmetric, so that the start of the road does not pull them on.
    const long reach = std::clamp( j, 0L, SmoothReach );
    double     x = 0.0, z = 0.0, heading = 0.0, sum = 0.0, bend = 0.0, bendSum = 0.0;
    for ( long k = -reach; k <= reach; ++k )
    {
        const Segment &o = track.segment( j + k );
        const double   w = static_cast<double>( reach + 1 - std::abs( k ) );
        x += w * ( o.m_pos.m_x - origin.m_x );
        z += w * ( o.m_pos.m_z - origin.m_z );
        heading += w * static_cast<double>( o.m_heading );
        sum += w;
    }
    for ( long k = -BendReach; k <= BendReach; ++k )
    {
        const double w = static_cast<double>( BendReach + 1 - std::abs( k ) );
        bend += w * static_cast<double>( track.segment( j + k ).m_curve );
        bendSum += w;
    }
    st.m_smooth = Vector3{ static_cast<float>( x / sum ), st.m_pos.y, static_cast<float>( z / sum ) };
    st.m_smoothRight = headingRight( static_cast<float>( heading / sum ) );
    st.m_bend = static_cast<float>( bend / bendSum );
    return st;
}

/**
 * @brief Where a point of a cross-section lies on the map (see reliefPoint).
 * @param[in] st  the segment's frame
 * @param[in] s   0 left, 1 right
 * @param[in] a   metres beyond the shoulder
 * @return the point, at the road's height
 */
Vector3 place( const Station &st, int s, float a )
{
    const float side = s == 0 ? -1.0f : 1.0f;
    // On the inside of a bend the strips would cross beyond its middle: what lies further out is drawn in.
    const float inward = side * st.m_bend;
    if ( inward > 1e-5f )
    {
        const float most = 0.8f / inward, keep = 0.6f * most;
        if ( a > keep ) a = keep + ( most - keep ) * ( 1.0f - std::exp( -( a - keep ) / ( most - keep ) ) );
    }
    const float   out = side * ( st.m_edge + a ), w = smoothstepf( 25.0f, 150.0f, a );
    const Vector3 near{ st.m_pos.x + st.m_right.x * out, st.m_pos.y, st.m_pos.z + st.m_right.z * out };
    const Vector3 far{ st.m_smooth.x + st.m_smoothRight.x * out, st.m_pos.y, st.m_smooth.z + st.m_smoothRight.z * out };
    return Vector3{ lerpf( near.x, far.x, w ), st.m_pos.y, lerpf( near.z, far.z, w ) };
}

/**
 * @brief A cone or a stump of one: trees on ledges, spray, spires.
 * @param[in,out] m      the triangles
 * @param[in]     c      the foot's middle
 * @param[in]     r      the foot's radius
 * @param[in]     h      height
 * @param[in]     sides  corners
 * @param[in]     col    colour
 */
void cone( MeshBuilder &m, Vector3 c, float r, float h, int sides, Color col )
{
    const Vector3 tip{ c.x, c.y + h, c.z };
    for ( int i = 0; i < sides; ++i )
    {
        const float a = Tau * static_cast<float>( i ) / static_cast<float>( sides ),
                    b = Tau * static_cast<float>( i + 1 ) / static_cast<float>( sides );
        m.tri( Vector3{ c.x + std::cos( b ) * r, c.y, c.z + std::sin( b ) * r },
               Vector3{ c.x + std::cos( a ) * r, c.y, c.z + std::sin( a ) * r }, tip, col );
    }
}

/**
 * @brief A round crown on a ledge: a ring of corners, a flatter one above it, closed below.
 * @param[in,out] m      the triangles
 * @param[in]     c      the foot's middle
 * @param[in]     r      radius
 * @param[in]     tall   the crown's height
 * @param[in]     lift   how far its lower side hangs over the foot
 * @param[in]     col    colour
 */
void crown( MeshBuilder &m, Vector3 c, float r, float tall, float lift, Color col )
{
    constexpr int Sides = 6;
    const float   low = c.y + lift - 0.4f, wide = low + tall * 0.4f, high = low + tall * 0.85f, top = low + tall;
    const Color   under = scaleColor( col, 0.72f ), upper = scaleColor( col, 1.12f );
    for ( int i = 0; i < Sides; ++i )
    {
        const float   a = Tau * static_cast<float>( i ) / Sides, b = Tau * static_cast<float>( i + 1 ) / Sides;
        const Vector3 wa{ c.x + std::cos( a ) * r, wide, c.z + std::sin( a ) * r },
            wb{ c.x + std::cos( b ) * r, wide, c.z + std::sin( b ) * r };
        const Vector3 ha{ c.x + std::cos( a ) * r * 0.6f, high, c.z + std::sin( a ) * r * 0.6f },
            hb{ c.x + std::cos( b ) * r * 0.6f, high, c.z + std::sin( b ) * r * 0.6f };
        m.tri( Vector3{ c.x, low, c.z }, wa, wb, under );
        m.tri( wb, wa, ha, col );
        m.tri( wb, ha, hb, col );
        m.tri( hb, ha, Vector3{ c.x, top, c.z }, upper );
    }
}

/**
 * @brief A body of rock round an upright axis, its corners uneven: buttes, domes and spires.
 * @param[in,out] m      the triangles
 * @param[in]     c      the axis
 * @param[in]     y0     the lower ring's height
 * @param[in]     r0     and radius
 * @param[in]     y1     the upper ring's height
 * @param[in]     r1     and radius
 * @param[in]     shape  what varies the corners (the same for all rings of one body)
 * @param[in]     col    colour
 */
void ringBand( MeshBuilder &m, Vector3 c, float y0, float r0, float y1, float r1, uint64_t shape, Color col )
{
    constexpr int Sides = 9;
    auto          corner = [&]( int i, float y, float r )
    {
        const float a = Tau * static_cast<float>( i % Sides ) / static_cast<float>( Sides );
        const float k = r * ( 0.72f + 0.56f * hashFloat( shape, static_cast<uint64_t>( i % Sides ) ) );
        return Vector3{ c.x + std::cos( a ) * k, y, c.z + std::sin( a ) * k };
    };
    for ( int i = 0; i < Sides; ++i )
        m.quad( corner( i, y0, r0 ), corner( i + 1, y0, r0 ), corner( i + 1, y1, r1 ), corner( i, y1, r1 ),
                scaleColor( col, i % 2 ? 0.9f : 1.06f ) );
}

/** @brief A cross-section laid on the map. */
struct Laid
{
    Profile  m_profile;               ///< the shape
    Station  m_station;               ///< where
    ReliefAt m_at;                    ///< how much of it
    Vector3  m_p[ProfileMax] = {};    ///< its points
    Color    m_col[ProfileMax] = {};  ///< the colours of the strips ending at them
};

/** @brief What reliefAt() found lately on this thread, while a ReliefMemo lives. */
struct Seen
{
    int                                    m_held = 0;   ///< how many ReliefMemo live
    std::unordered_map<uint64_t, ReliefAt> m_at;         ///< by segment and side
};

thread_local Seen t_seen;   ///< one per baking thread

}   // namespace

ReliefMemo::ReliefMemo()
{
    if ( t_seen.m_held++ == 0 ) t_seen.m_at.clear();
}

ReliefMemo::~ReliefMemo()
{
    --t_seen.m_held;
}

bool parseRelief( ReliefE type, const std::vector<std::string> &words, ReliefSide ( &out )[2] )
{
    static const char *const Styles[] = { "granite", "strata", "basalt", "limestone", "ice", "jungle" };
    bool                     ok = true;
    auto                     number = [&]( size_t i, float lo, float hi )
    {
        char       *end = nullptr;
        const float v = i < words.size() ? std::strtof( words[i].c_str(), &end ) : 0.0f;
        if ( !end || *end != 0 || v < lo || v > hi ) ok = false;
        return v;
    };
    auto isColour = []( const std::string &w )
    { return w.size() == 6 && w.find_first_not_of( "0123456789ABCDEFabcdef" ) == std::string::npos; };
    auto colour = [&]( size_t i )
    {
        if ( i >= words.size() || !isColour( words[i] ) )
        {
            ok = false;
            return Color{};
        }
        const unsigned long v = std::strtoul( words[i].c_str(), nullptr, 16 );
        return Color{ static_cast<unsigned char>( v >> 16 ), static_cast<unsigned char>( v >> 8 ),
                      static_cast<unsigned char>( v ), 255 };
    };
    if ( words.empty() || ( words[0] != "left" && words[0] != "right" && words[0] != "both" ) ) return false;
    ReliefSide r;
    r.m_type = type;
    size_t i = 0;
    if ( type == ReliefE::GORGE )
    {
        r.m_start = number( 1, 6.0f, 60.0f );
        r.m_height = number( 2, 30.0f, 600.0f );
        r.m_width = number( 3, 120.0f, 900.0f );
        r.m_steps = static_cast<int>( number( 4, 2.0f, 5.0f ) );
        for ( i = 5; i < words.size() && r.m_colours < ReliefColours && isColour( words[i] ); ++i )
            r.m_colour[r.m_colours++] = colour( i );
        if ( r.m_colours < 2 ) ok = false;
        if ( i < words.size() && words[i] == "river" )
        {
            r.m_river = true;
            r.m_water = colour( i + 1 );
            i += 2;
        }
    }
    else
    {
        r.m_start = number( 1, 6.0f, 150.0f );
        r.m_height = number( 2, 20.0f, 500.0f );
        int style = -1;
        for ( int k = 0; k < 6 && words.size() > 3; ++k )
            if ( words[3] == Styles[k] ) style = k;
        if ( style < 0 ) ok = false;
        r.m_style = static_cast<CliffE>( std::max( 0, style ) );
        r.m_colour[0] = colour( 4 );
        r.m_colour[1] = colour( 5 );
        r.m_colours = 2;
        for ( i = 6; i + 1 < words.size() && ( words[i] == "gap" || words[i] == "falls" ); i += 2 )
            ( words[i] == "gap" ? r.m_gap : r.m_falls ) = number( i + 1, 0.0f, 1.0f );
    }
    if ( i < words.size() ) ok = false;
    if ( !ok ) return false;
    if ( words[0] != "right" ) out[0] = r;
    if ( words[0] != "left" ) out[1] = r;
    return true;
}

namespace
{

/**
 * @brief reliefAt() without the memo.
 * @param[in] track  the road
 * @param[in] index  the segment
 * @param[in] s      0 left, 1 right
 * @return the relief there
 */
ReliefAt findRelief( const Track &track, long index, int s )
{
    ReliefAt          at;
    const ReliefSide *words = wordsAt( track.segment( index ), s );
    if ( !words || blocked( track, index, s ) || byRailway( track, index, s ) ) return at;
    // How far it is to the next segment without it: it rises from there.
    long gap = ReliefFade + 1;
    for ( long d = 1; d <= ReliefFade && gap > ReliefFade; ++d )
        for ( long j : { index - d, index + d } )
            if ( wordsAt( track.segment( j ), s ) != words || blocked( track, j, s ) ||
                 ( d % 15 == 0 && byRailway( track, j, s ) ) )
                gap = d;
    at.m_side = words;
    at.m_f = smoothstepf( 0.0f, 1.0f, static_cast<float>( gap - 1 ) / static_cast<float>( ReliefFade ) );
    return at;
}

}   // namespace

ReliefAt reliefAt( const Track &track, long index, int s )
{
    // Most places have none: that is answered at once.
    if ( !wordsAt( track.segment( index ), s ) ) return ReliefAt{};
    if ( t_seen.m_held == 0 ) return findRelief( track, index, s );
    const uint64_t key = static_cast<uint64_t>( index ) * 2u + static_cast<uint64_t>( s );
    const auto     it = t_seen.m_at.find( key );
    if ( it != t_seen.m_at.end() ) return it->second;
    return t_seen.m_at.emplace( key, findRelief( track, index, s ) ).first->second;
}

float reliefClip( const ReliefAt &at )
{
    if ( !at.m_side || at.m_f <= 0.0f ) return ReliefFar;
    return lerpf( ReliefFar, at.m_side->m_start, clampf( at.m_f * 8.0f, 0.0f, 1.0f ) );
}

bool reliefTakes( const Track &track, long index, float lateral, float edge, float radius )
{
    const int s = lateral < 0.0f ? 0 : 1;
    if ( !wordsAt( track.segment( index ), s ) ) return false;
    const ReliefAt at = reliefAt( track, index, s );
    return at.m_f > 0.02f && std::abs( lateral ) - edge + radius > reliefClip( at ) - 0.5f;
}

float reliefHeight( const Track &track, long index, int s, float a, float plain )
{
    if ( !wordsAt( track.segment( index ), s ) ) return plain;
    const ReliefAt at = reliefAt( track, index, s );
    if ( at.m_f <= 0.0f ) return plain;
    const float target = a <= reliefClip( at ) + 0.01f
                             ? levelAt( *at.m_side, a )
                             : profileOf( *at.m_side, track.seed(), index, s ).height( a );
    return lerpf( plain, target, at.m_f );
}

Vector3 reliefPoint( const Track &track, long index, int s, float a, const Vec3d &origin )
{
    return place( stationAt( track, index, origin ), s, a );
}

void reliefBake( const Track &track, long first, long count, const Vec3d &origin, const ReliefLand &land,
                 MeshBuilder &ground, MeshBuilder &props )
{
    const uint64_t seed = track.seed();
    const size_t   stations = static_cast<size_t>( count ) + 1;
    for ( int s = 0; s < 2; ++s )
    {
        std::vector<Laid> laid( stations );
        const ReliefSide *any = nullptr;
        for ( size_t i = 0; i < stations; ++i )
        {
            laid[i].m_at = reliefAt( track, first + static_cast<long>( i ), s );
            if ( laid[i].m_at.m_f > 0.0f ) any = laid[i].m_at.m_side;
        }
        if ( !any ) continue;
        for ( size_t i = 0; i < stations; ++i )
        {
            Laid      &l = laid[i];
            const long j = first + static_cast<long>( i );
            // Where it has sunk to nothing, its points stay beyond the last land row, on the plain.
            const ReliefSide &r = l.m_at.m_f > 0.0f ? *l.m_at.m_side : *any;
            l.m_profile = profileOf( r, seed, j, s );
            l.m_station = stationAt( track, j, origin );
            const float clip = reliefClip( l.m_at ), f = l.m_at.m_f;
            for ( int k = 0; k < l.m_profile.m_n; ++k )
            {
                float       a = l.m_profile.m_d[k], y = l.m_profile.m_y[k];
                const bool  clipped = a <= clip;
                if ( clipped ) a = clip, y = levelAt( r, clip );
                y = lerpf( land.m_plain( j, s, std::min( a, ReliefFar ) ), y, f );
                l.m_p[k] = place( l.m_station, s, a );
                l.m_p[k].y += y;
                l.m_col[k] = l.m_profile.m_face[k] == FaceE::LAND ? land.m_colour( j, s, a, l.m_p[k].y )
                                                                  : l.m_profile.m_col[k];
            }
        }
        const int  n = laid[0].m_profile.m_n;
        const bool gorge = any->m_type == ReliefE::GORGE;
        // A gorge's far points are joined every second segment; the column between the two kinds of strip is straightened.
        const int near = gorge ? NearColumns : n - 1;
        if ( gorge )
            for ( size_t i = 1; i + 1 < stations; i += 2 )
                laid[i].m_p[near] = Vector3Lerp( laid[i - 1].m_p[near], laid[i + 1].m_p[near], 0.5f );
        for ( int k = 0; k + 1 < n; ++k )
        {
            const size_t step = k < near ? 1 : 2;
            for ( size_t i = 0; i + step < stations; i += step )
            {
                const Laid &a = laid[i], &b = laid[i + step];
                if ( a.m_at.m_f <= 0.0f && b.m_at.m_f <= 0.0f ) continue;
                if ( k + 1 >= a.m_profile.m_n || k + 1 >= b.m_profile.m_n ) continue;
                const Vector3 q[4] = { a.m_p[k], a.m_p[k + 1], b.m_p[k + 1], b.m_p[k] };
                const bool    water = a.m_profile.m_face[k + 1] == FaceE::WATER;
                const Color   col[4] = { a.m_col[k + 1], a.m_col[k + 1], b.m_col[k + 1], b.m_col[k + 1] };
                const Mat     mat = water ? Mat{ 0.0f, 0.93f } : Mat{ 0.0f, 0.02f };
                const Mat     mats[4] = { mat, mat, mat, mat };
                ground.quadV( q, col, mats );
            }
        }

        const float side = s == 0 ? -1.0f : 1.0f;
        for ( size_t i = 0; i + 1 < stations; ++i )
        {
            const Laid   &l = laid[i], &nx = laid[i + 1];
            const long    j = first + static_cast<long>( i );
            const double  at = static_cast<double>( j ) * SegmentLength;
            const float   f = l.m_at.m_f;
            if ( f <= 0.0f ) continue;
            const ReliefSide &r = *l.m_at.m_side;
            const uint64_t    key = hash64( seed ^ ( static_cast<uint64_t>( j ) * 2u + static_cast<uint64_t>( s ) + 0x5E11ull ) );
            if ( gorge && r.m_start < 15.0f && f > 0.6f )
            {
                // A low wall where the rim is near the road.
                const Color   stone = scaleColor( lerpColor( r.m_colour[0], Color{ 150, 146, 138, 255 }, 0.6f ),
                                                  0.9f + 0.2f * hashFloat( key, 9 ) );
                auto          foot = [&]( const Laid &o )
                {
                    Vector3 p = place( o.m_station, s, o.m_at.m_side->m_start - 0.6f );
                    p.y += levelAt( r, r.m_start ) - 0.1f;
                    return p;
                };
                const Vector3 a = foot( l ), b = foot( nx ), up{ 0.0f, 0.85f, 0.0f };
                const Vector3 a1 = Vector3Add( a, up ), b1 = Vector3Add( b, up );
                const Vector3 back = Vector3Scale( l.m_station.m_right, 0.45f * side );
                props.quad( a, b, b1, a1, stone );
                props.quad( a1, b1, Vector3Add( b1, back ), Vector3Add( a1, back ), scaleColor( stone, 1.12f ) );
                props.quad( Vector3Add( a, back ), Vector3Add( b, back ), Vector3Add( b1, back ), Vector3Add( a1, back ), stone );
            }
            if ( f < 0.7f ) continue;
            // Trees and scrub on the ledges, and along a gorge's river.
            const bool woods = gorge || r.m_style == CliffE::GRANITE || r.m_style == CliffE::JUNGLE ||
                               r.m_style == CliffE::LIMESTONE || r.m_style == CliffE::BASALT;
            // Of the place's own kind, conifers or round crowns; where the place has no trees, none but a little scrub.
            const Vector2 own = land.m_trees ? land.m_trees( j ) : Vector2{ 1.0f, 1.0f };
            const float   often = ( gorge ? 0.09f : r.m_style == CliffE::JUNGLE ? 0.5f : 0.22f ) * ( own.x < 0.03f ? 0.4f : 1.0f );
            for ( int k = 1; woods && k < l.m_profile.m_n; ++k )
            {
                const bool ledge = l.m_profile.m_face[k] == FaceE::LEDGE;
                const bool bank = gorge && r.m_river && l.m_profile.m_face[k] == FaceE::WATER;
                const uint64_t h = hash64( key + static_cast<uint64_t>( k ) * 131u );
                if ( !( ( ledge && hashFloat( h, 1 ) < often ) || ( bank && hashFloat( h, 1 ) < 0.7f ) ) ) continue;
                Vector3 p = bank ? l.m_p[k - 1] : l.m_p[k];
                p = Vector3Lerp( p, bank ? nx.m_p[k - 1] : nx.m_p[k], hashFloat( h, 2 ) );
                const float tall = bank ? 7.0f + 5.0f * hashFloat( h, 3 ) : gorge ? 3.0f + 3.0f * hashFloat( h, 3 )
                                                                                  : 5.0f + 7.0f * hashFloat( h, 3 );
                const Color leaf = scaleColor( bank ? Color{ 76, 116, 48, 255 } : Color{ 46, 82, 46, 255 },
                                               0.85f + 0.3f * hashFloat( h, 4 ) );
                if ( own.x < 0.03f && !bank )
                    crown( props, p, 0.9f + 0.8f * hashFloat( h, 5 ), 1.2f, 0.0f, scaleColor( leaf, 1.15f ) );
                else if ( hashFloat( h, 6 ) < own.y )
                    cone( props, Vector3{ p.x, p.y - 0.8f, p.z }, tall * 0.34f, tall, 5, leaf );
                else
                    crown( props, p, tall * 0.42f, tall * 0.72f, tall * 0.22f, scaleColor( leaf, 1.1f ) );
            }

            if ( gorge )
            {
                // Buttes standing on the floor, one in every other 220 m or so, in the walls' strata.
                const long cell = j / 44;
                if ( j != cell * 44 + 22 ) continue;
                const uint64_t h = hash64( seed + 0xB077Eull + static_cast<uint64_t>( cell ) * 2u + static_cast<uint64_t>( s ) );
                if ( hashFloat( h, 1 ) > 0.75f ) continue;
                const bool  beyond = hashFloat( h, 2 ) > 0.4f;
                const float radius = 22.0f + 30.0f * hashFloat( h, 3 );
                const float a = r.m_start + r.m_width * ( beyond ? 0.62f : 0.37f ) + ( hashFloat( h, 4 ) - 0.5f ) * 0.08f * r.m_width;
                Vector3     c = place( l.m_station, s, a );
                const float road = c.y, floor = road - r.m_height;
                const float top = -r.m_height * ( 0.12f + 0.4f * hashFloat( h, 5 ) );
                const float drop = ( r.m_height - 4.0f ) / static_cast<float>( std::clamp( r.m_steps, 2, 5 ) );
                const int   m = std::clamp( static_cast<int>( ( top + r.m_height ) / drop + 0.5f ), 2, 5 );
                const float rise = ( top + r.m_height ) / static_cast<float>( m );
                float       y = floor, wide = radius * ( 1.0f + 0.32f * static_cast<float>( m ) );
                for ( int k = 0; k < m; ++k )
                {
                    const int   level = std::max( 0, static_cast<int>( ( -( y - road + rise * 0.7f ) - 4.0f ) / drop ) );
                    const Color slope = r.m_colour[static_cast<size_t>( ( 2 * level + 1 ) % r.m_colours )];
                    const Color sheer = r.m_colour[static_cast<size_t>( ( 2 * level ) % r.m_colours )];
                    ringBand( ground, c, y, wide, y + rise * 0.36f, wide * 0.76f, h, slope );
                    ringBand( ground, c, y + rise * 0.36f, wide * 0.76f, y + rise, wide * 0.7f, h, sheer );
                    y += rise;
                    wide *= 0.7f;
                }
                ringBand( ground, c, y, wide, y + 0.5f, 0.0f, h, r.m_colour[0] );
                continue;
            }

            // Domes and spires on the crest of granite and ice.
            if ( ( r.m_style == CliffE::GRANITE || r.m_style == CliffE::ICE ) && f > 0.9f )
            {
                const long cell = j / 32;
                const uint64_t h = hash64( seed + 0xD03Eull + static_cast<uint64_t>( cell ) * 2u + static_cast<uint64_t>( s ) );
                if ( j == cell * 32 + 16 && hashFloat( h, 1 ) < 0.7f )
                {
                    const int     crest = 2 + 3 * cliffLevels( r.m_style );
                    Vector3       c = l.m_p[crest];
                    const Vector3 out = Vector3Scale( l.m_station.m_smoothRight, side * 22.0f );
                    c = Vector3Add( c, out );
                    const float radius = 20.0f + 26.0f * hashFloat( h, 2 );
                    const bool  spire = r.m_style == CliffE::ICE || hashFloat( h, 3 ) < 0.35f;
                    const float tall = radius * ( spire ? 2.4f : 0.9f + 0.8f * hashFloat( h, 4 ) );
                    const float foot = c.y - 0.35f * radius;
                    // A dome's sides stand steep and round over at the top, a spire's narrow to a point.
                    const float ys[5] = { 0.0f, 0.45f, 0.75f, 0.93f, 1.0f };
                    const float domeR[5] = { 1.0f, 0.93f, 0.72f, 0.4f, 0.0f }, spireR[5] = { 0.7f, 0.42f, 0.26f, 0.14f, 0.0f };
                    for ( int k = 0; k < 4; ++k )
                        ringBand( ground, c, foot + ( tall + 0.35f * radius ) * ys[k], radius * ( spire ? spireR : domeR )[k],
                                  foot + ( tall + 0.35f * radius ) * ys[k + 1], radius * ( spire ? spireR : domeR )[k + 1], h,
                                  scaleColor( r.m_colour[0], 0.96f + 0.03f * static_cast<float>( k ) ) );
                }
            }

            // Waterfalls down the face, with their spray at the foot.
            if ( r.m_falls <= 0.0f ) continue;
            const long     stretch = static_cast<long>( at / 500.0 );
            const uint64_t h = hash64( seed + 0xFA11ull + static_cast<uint64_t>( stretch ) * 2u + static_cast<uint64_t>( s ) );
            if ( hashFloat( h, 1 ) >= r.m_falls ) continue;
            const double middle = static_cast<double>( stretch ) * 500.0 + 90.0 + 320.0 * hashFloat( h, 2 );
            const float  half = 3.5f + 4.0f * hashFloat( h, 3 );
            const float  t0 = clampf( static_cast<float>( ( middle - half - at ) / SegmentLength ), 0.0f, 1.0f ),
                        t1 = clampf( static_cast<float>( ( middle + half - at ) / SegmentLength ), 0.0f, 1.0f );
            if ( t1 <= t0 ) continue;
            const int crest = std::min( 2 + 3 * cliffLevels( r.m_style ), std::min( l.m_profile.m_n, nx.m_profile.m_n ) - 1 );
            auto      wet = [&]( int k, float t )
            {
                Vector3 p = Vector3Lerp( l.m_p[k], nx.m_p[k], t );
                p = Vector3Subtract( p, Vector3Scale( l.m_station.m_right, side * 1.6f ) );
                p.y += 0.5f;
                return p;
            };
            const Mat foam = { 0.22f, 0.4f };
            for ( int k = 1; k < crest; ++k )
                props.quad( wet( k, t0 ), wet( k + 1, t0 ), wet( k + 1, t1 ), wet( k, t1 ),
                            scaleColor( Color{ 226, 238, 248, 255 }, k % 2 ? 1.0f : 0.92f ), foam );
            if ( middle >= at && middle < at + SegmentLength )
                for ( int k = 0; k < 8; ++k )
                {
                    const float radius = 2.2f + 2.8f * hashFloat( h, static_cast<uint64_t>( 10 + k ) );
                    Vector3     p = l.m_p[1];
                    const Vector3 along = headingForward( track.segment( j ).m_heading );
                    const float   u = ( hashFloat( h, static_cast<uint64_t>( 20 + k ) ) - 0.5f ) * 3.0f * half;
                    const float   v = hashFloat( h, static_cast<uint64_t>( 30 + k ) ) * 4.0f;
                    p = Vector3Add( p, Vector3Scale( along, u ) );
                    p = Vector3Add( p, Vector3Scale( l.m_station.m_right, side * v ) );
                    p.y -= 1.0f;
                    cone( props, p, radius, radius * 1.3f, 6, Color{ 234, 242, 248, 255 } );
                }
        }
    }
}

}   // namespace sunstreak
