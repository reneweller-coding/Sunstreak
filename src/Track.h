/**
 * @file Track.h
 * @brief The endless road: a stream of short segments generated ahead of the car from a seed.
 *
 * The track is a centre line made of 5 m segments, each with a curvature, a grade and a bank. The generator plans
 * features (straights, bends, S-bends, crests, roadworks) the way Lotus III's RECS did from its parameters: how curvy,
 * how sharp, how hilly, how many obstacles. Every 15 km a new stage begins with its own biome; checkpoints come every
 * 2.5 km. The heading is kept within +-80 degrees of north, so the road never folds back onto itself.
 *
 * Distances along the road (s) are doubles; the lateral offset x is positive to the right.
 *
 * @author Rene Weller
 */
#pragma once

#include "Biome.h"
#include "LevelCrossing.h"
#include "MathUtil.h"
#include "Rng.h"

#include <algorithm>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <vector>

namespace sunstreak
{

constexpr float  SegmentLength = 5.0f;         ///< metres per segment
constexpr float  LaneWidth = 3.7f;             ///< metres per lane
constexpr float  RumbleWidth = 0.9f;           ///< the kerb outside the road edge
constexpr float  ShoulderWidth = 2.2f;         ///< gravel beside the kerb
constexpr double StageLength = 15000.0;        ///< one biome
constexpr double SeaStageLength = 5000.0;      ///< a stage on the sea floor or a ferry's: a third of one on land
constexpr float  MaxClimb = 0.08f;             ///< the steepest the road climbs or falls towards a place's height
constexpr float  PassClimb = 0.10f;            ///< the steepest a pass's approach climbs to its foot
constexpr double PassApproach = 0.09;          ///< the grade its length is reckoned at
constexpr double PassApproachMax = 30000.0;    ///< and the longest approach
constexpr double CheckpointSpacing = 2500.0;   ///< metres between checkpoints
constexpr double BlendLength = 500.0;          ///< the crossfade between two biomes
constexpr double StartLine = 40.0;             ///< where the start gantry stands

/** @brief Flags of a segment. */
enum SegmentFlagE : uint16_t
{
    SEG_CHECKPOINT = 1 << 0,   ///< a checkpoint gate stands here
    SEG_ROADWORKS = 1 << 1,    ///< lanes in m_blockedLanes are closed
    SEG_CHEVRON_L = 1 << 2,    ///< warning signs on the left (a right-hand bend)
    SEG_CHEVRON_R = 1 << 3,    ///< warning signs on the right (a left-hand bend)
    SEG_START = 1 << 4,        ///< the start gantry
    SEG_JUMP = 1 << 5,         ///< a crest that throws the car (warning sign before it)
    SEG_RAIL_L = 1 << 6,       ///< guard rail on the left
    SEG_RAIL_R = 1 << 7,       ///< guard rail on the right
    SEG_PUDDLE = 1 << 8,       ///< a puddle on the road
    SEG_NO_DASH = 1 << 9,      ///< no lane dashes (the lane count changes here)
    SEG_FINISH = 1 << 10,      ///< the finish line of a race
    SEG_TUNNEL = 1 << 11,      ///< inside a tunnel
    SEG_BRIDGE = 1 << 12,      ///< on a bridge over a valley
    SEG_FORK = 1 << 13,        ///< near a fork of the world tour: flat land, no tunnels, bridges, crests or roadworks
    SEG_MEDIAN = 1 << 14,      ///< a barrier down the middle: two carriageways to two places
    SEG_SUMMIT = 1 << 15,      ///< the top of a pass (its board stands here)
};

constexpr double ForkAt =
    StageLength - 2600.0;   ///< where in its stage a fork's carriageways part (the choice; the border is 2.6 km on)
constexpr double ForkWiden = 300.0;     ///< the road widens to two carriageways before it
constexpr double ForkMedian = 1300.0;   ///< then they run side by side, beyond the sight of the choice
constexpr double ForkPeel = 300.0;      ///< then the other one turns away and the road narrows again

constexpr double CrossingQuay =
    350.0;   ///< the quay of a ferry or a car train stands this far before its sea (and after)
constexpr double CrossingReach = 700.0;   ///< how far before and after its sea a crossing shapes the road
constexpr float  CrossingTime = 9.0f;     ///< seconds the crossing takes (the clock stands still)
constexpr float  SeaDipDepth = 12.0f;     ///< how far the road sinks below the land to an undersea tunnel
constexpr double SeaRamp = 320.0;         ///< the ramp down to an undersea tunnel's portal, and up from the other

/** @brief A sea crossed aboard a ferry or a car train: the car drives aboard at the quay and off at the far one. */
struct Crossing
{
    CrossingE m_type = CrossingE::NONE;   ///< none, ferry or car train
    BiomeE    m_sea{};                    ///< the sea crossed
    double    m_board = 0.0;              ///< where the car drives aboard (before the sea's stage)
    double    m_land = 0.0;               ///< where it drives off (after it)
    double    m_length = 0.0;             ///< the vessel's length
};

/** @brief A fork of the world tour: the road splits, each carriageway towards another country or state. */
struct Fork
{
    bool   m_exists = false;           ///< this stage has one
    double m_at = 0.0;                 ///< where the barrier between the carriageways begins (absolute)
    BiomeE m_left = BiomeE::MEADOW;    ///< where the left carriageway leads
    BiomeE m_right = BiomeE::MEADOW;   ///< where the right one leads
    int    m_chosen = 0;               ///< -1 left, +1 right, 0 not yet
    int    m_leftPos = 0;              ///< the left one's position on the route (a motorway: that of the place it passes by)
    int    m_rightPos = 0;             ///< the right one's
};

constexpr double DividedRamp = 300.0;   ///< a road widens to two carriageways over this length, and narrows again
constexpr float  BarrierHalf = 0.8f;    ///< half the strip between a motorway's two carriageways (m)
constexpr float  IslandHalf = 1.5f;     ///< half the island between an avenue's (m)

/** @brief Where a stage's road runs in two carriageways: a motorway or a city's avenue. */
struct Divided
{
    double  m_from = 0.0;                ///< the road begins to widen here
    double  m_to = 0.0;                  ///< and is narrow again here (not after m_from: the stage has no such stretch)
    int     m_carriage = 0;              ///< lanes of each carriageway
    int     m_side = 1;                  ///< the side of the road the car's own carriageway is on: 1 right, -1 left
    MedianE m_median = MedianE::NONE;    ///< what stands between them
    RoadE   m_road = RoadE::PLAIN;       ///< a motorway or an avenue
    float   m_half = 0.0f;               ///< half the strip it stands on (m)
};

/** @brief What the Track Lab (and a race) asks of the generator; -1 leaves a value to the biomes. */
constexpr int SceneryMixed = -1;   ///< TrackParams::m_biome: every stage another biome, all of them shuffled
constexpr int SceneryWorld = -2;   ///< TrackParams::m_biome: the world tour, stage after stage along the route
constexpr int SceneryRandomOption =
    -4;   ///< not a TrackParams::m_biome: SceneryWorld with m_randomTour (menus, options)

/** @brief The settings of a track the Track Lab can change (-1: as the biomes and the stages say). */
struct TrackParams
{
    int                   m_curvy = -1;              ///< 0..9 how often the road bends
    int                   m_sharp = -1;              ///< 0..9 how tight
    int                   m_hilly = -1;              ///< 0..9 how much it climbs
    int                   m_traffic = -1;            ///< 0..9 traffic density
    int                   m_obstacles = -1;          ///< 0..9 roadworks and puddles
    int                   m_biome = -1;              ///< one biome all the way, or SceneryMixed / SceneryWorld
    bool                  m_randomTour = false;      ///< the world tour to a random place far away after each stage
    double                m_length = 0.0;            ///< the finish (m), 0 endless
    double                m_startLine = StartLine;   ///< where the start gantry stands
    std::vector<uint16_t> m_stages;   ///< a rally's places, stage by stage (empty: as m_biome says; not in track codes)
    bool m_chainSeas = false;   ///< m_stages holds the seas' own places: short stages with glass tunnel, ferry or car train
    std::vector<std::string> m_randomDone;   ///< the random tour: countries been to on earlier runs (not in codes)
    int                      m_goal = -1;    ///< a journey's last place: no motorway passes it by (-1: none; not in codes)
    int  m_habits = 0;      ///< roads with habits (RoadHabits.h): 0 none, 1 some stages, 2 wherever a place has them (testing)
    bool m_bumps = true;    ///< with speed bumps (the setting; not in codes)
};

/** @brief One 5 m piece of road. */
struct Segment
{
    Vec3d    m_pos;                ///< centre line at the segment's start
    float    m_heading = 0;        ///< yaw at the start (0 north, positive turned right)
    float    m_curve = 0;          ///< curvature over the segment (1/m, positive bends right)
    float    m_grade = 0;          ///< rise per metre over the segment
    float    m_bank = 0;           ///< roll at the start (positive: the right side lower)
    float    m_halfWidth = 0;      ///< half the paved width at the start (lanes only)
    uint8_t  m_lanes = 3;          ///< lanes
    uint16_t m_biome = 0;          ///< the biome blended from
    uint16_t m_biomeTo = 0;        ///< the biome blended to
    uint8_t  m_blockedLanes = 0;   ///< bit per closed lane (roadworks)
    float    m_blend = 0;          ///< 0..1 between m_biome and m_biomeTo
    uint16_t m_flags = 0;          ///< SegmentFlagE
    int      m_stage = 0;          ///< the stage this segment belongs to
    float    m_flat = 0.0f;        ///< 0..1 how flat the land beside it lies (a fork's surroundings)
    float    m_trench = 0.0f;      ///< metres the land stands over the road in the cutting to an undersea tunnel
    float   m_reachL = 0.0f;   ///< in a serpentine: how far left of the centre line the land is this segment's (0: all)
    float   m_reachR = 0.0f;   ///< and right (the rest belongs to the legs above and below)
    uint8_t m_hairpin = 0;     ///< the number on the board of the hairpin that begins here (0: none)
    int8_t m_gallery = 0;   ///< under an avalanche gallery: the side its back wall stands on (-1 left, 1 right; 0 none)
    float  m_runway = 0.0f;   ///< beside a landing plane's runway: how flat its land lies, signed by its side (-1..1)
    float   m_wide = 0.0f;    ///< 0..1 how far the road has widened to two carriageways (0: one road)
    int8_t  m_ownSide = 1;    ///< the side of the car's own carriageway there: 1 right, -1 left
    float   m_medianHalf = 0.0f;        ///< half the strip between them (m; 0 on one road)
    MedianE m_median = MedianE::NONE;   ///< what stands on it (none before the carriageways have parted)
    RoadE   m_road = RoadE::PLAIN;      ///< the kind of a stretch of two carriageways, its ramps included

    /**
     * @brief Whether the road runs in two carriageways here, the other one for what comes the other way.
     * @return true if so
     */
    bool divided() const { return m_wide > 0.5f; }

    /**
     * @brief Whether this is a motorway, ramps included: nobody on foot, nothing slow.
     * @return true if so
     */
    bool motorway() const { return m_road == RoadE::MOTORWAY; }

    /**
     * @brief The nearest a vehicle's middle comes to the road's centre line where something stands there.
     * @param[in] halfCar  half the vehicle's width
     * @return metres
     */
    float medianClear( float halfCar ) const
    {
        // (An avenue's island reaches to its kerb.)
        return ( m_medianHalf > BarrierHalf ? m_medianHalf : 0.3f ) + halfCar;
    }

    /**
     * @brief The lanes of the car's own carriageway, or all of an undivided road.
     * @param[out] first  the first
     * @param[out] last   the last
     */
    void ownCarriage( int &first, int &last ) const
    {
        first = divided() && m_ownSide > 0 ? m_lanes / 2 : 0;
        last = divided() && m_ownSide < 0 ? m_lanes / 2 - 1 : m_lanes - 1;
    }

    /**
     * @brief How wide its lanes are.
     * @return metres
     */
    float laneWidth() const { return 2.0f * ( m_halfWidth - gap() ) / static_cast<float>( m_lanes ); }

    /**
     * @brief The centre of a lane.
     * @param[in] lane  the lane (0 leftmost)
     * @return its lateral offset
     */
    float laneX( int lane ) const
    {
        const float x = -m_halfWidth + ( static_cast<float>( lane ) + 0.5f ) * laneWidth();
        return divided() && lane * 2 >= m_lanes ? x + 2.0f * gap() : x;
    }

    /**
     * @brief The lane a lateral offset lies in.
     * @param[in] x  the offset
     * @return the lane, clamped to the road (on the strip between two carriageways the lane beside it)
     */
    int laneAt( float x ) const
    {
        if ( !divided() )
            return std::clamp( static_cast<int>( std::floor( ( x + m_halfWidth ) / laneWidth() ) ), 0, m_lanes - 1 );
        const int   half = m_lanes / 2;
        const float beyond = std::max( 0.0f, std::abs( x ) - gap() ) / laneWidth();   // lanes out from the strip
        const int   k = std::min( half - 1, static_cast<int>( beyond ) );
        return x < 0.0f ? half - 1 - k : half + k;
    }

private:
    /**
     * @brief Half the strip between two carriageways where the lanes keep clear of it.
     * @return metres (0: one road)
     */
    float gap() const { return divided() ? m_medianHalf : 0.0f; }
};

/**
 * @brief A pass climbed in hairpins: the land beside all its legs is one mountainside, rising along the climb to a
 *        ridge at the summit and falling beyond, so that it lies as high whichever leg it is seen from.
 */
struct Serpentine
{
    long  m_first = 0;       ///< its first segment
    long  m_last = 0;        ///< and its last
    Vec3d m_origin;          ///< where it begins
    float m_axisX = 0.0f;    ///< the way it climbs (horizontal unit vector)
    float m_axisZ = 1.0f;    ///< (north part)
    float m_up = 0.0f;       ///< the mountainside's rise per metre along the axis up to the summit
    float m_down = 0.0f;     ///< its fall per metre beyond
    float m_summit = 0.0f;   ///< the summit's distance along the axis
    float m_top = 0.0f;      ///< and its height over the origin
    float m_end = 0.0f;      ///< the last segment's distance along the axis
    float m_sheet = NoSheet; ///< the height (world) of the water lying below the foot, NoSheet: none

    static constexpr float NoSheet = -1e9f;   ///< a pass with no water below it

    /**
     * @brief Whether the pass looks down on water (the sea, a fjord, a crater lake).
     * @return true if so
     */
    bool overWater() const { return m_sheet > NoSheet; }

    /**
     * @brief The mountainside's height at a point.
     * @param[in] x  east
     * @param[in] z  north
     * @return its height (world)
     */
    double height( double x, double z ) const
    {
        const float d =
            std::clamp( static_cast<float>( ( x - m_origin.m_x ) * m_axisX + ( z - m_origin.m_z ) * m_axisZ ),
                        overWater() ? -2500.0f : -120.0f, m_end + 120.0f );
        if ( overWater() && d < -60.0f )
        {
            // Above water the mountainside runs on below the foot, steeper where the drop is deep, until it dips under.
            const float drop = static_cast<float>( m_origin.m_y ) - m_sheet + 25.0f;
            const float slope = std::max( m_up, drop / 420.0f );
            return m_origin.m_y + static_cast<double>( std::max( -drop, -60.0f * m_up + slope * ( d + 60.0f ) ) );
        }
        return m_origin.m_y + static_cast<double>( std::min( m_up * d, m_top - m_down * ( d - m_summit ) ) );
    }
};

/** @brief The road at a point: position and orientation, interpolated. */
struct TrackFrame
{
    Vec3d   m_pos;             ///< centre line
    float   m_heading = 0;     ///< yaw
    float   m_grade = 0;       ///< rise per metre
    float   m_bank = 0;        ///< roll
    float   m_curve = 0;       ///< curvature
    float   m_halfWidth = 0;   ///< half the paved width
    Vector3 m_forward{};       ///< along the road, with the grade
    Vector3 m_right{};         ///< horizontal right
    Vector3 m_up{};            ///< road normal, with the bank
};

/** @brief The biomes on both sides of a crossfade. */
struct BiomeMix
{
    BiomeE m_from = BiomeE::MEADOW;   ///< blended from
    BiomeE m_to = BiomeE::MEADOW;     ///< blended to
    float  m_t = 0.0f;                ///< 0..1
};

/** @brief The generated road. */
class Track
{
public:
    /**
     * @brief Starts a track.
     * @param[in] seed        the seed (equal seeds, equal tracks)
     * @param[in] params      overrides (Track Lab, races)
     * @param[in] startBiome  the first stage's biome, -1 to let the seed choose
     */
    explicit Track( uint64_t seed, const TrackParams &params = TrackParams(), int startBiome = -1 );

    /**
     * @brief What the track was asked for.
     * @return its parameters
     */
    const TrackParams &params() const { return m_params; }

    /**
     * @brief Takes the speed bumps away or brings them back (the setting; nothing of the road's shape changes).
     * @param[in] bumps  with them
     */
    void setBumps( bool bumps ) { m_params.m_bumps = bumps; }

    /**
     * @brief Generates segments until s is covered (plus the next segment for interpolation).
     * @param[in] s  the distance to reach
     */
    void generateTo( double s );

    /**
     * @brief Forgets segments behind a distance.
     * @param[in] s  segments ending before it are dropped
     */
    void discardBefore( double s );

    /**
     * @brief The first segment still held.
     * @return its absolute index
     */
    long firstIndex() const { return m_first; }

    /**
     * @brief One past the last generated segment.
     * @return its absolute index
     */
    long endIndex() const { return m_first + static_cast<long>( m_segments.size() ); }

    /**
     * @brief A segment by absolute index (clamped into what is held).
     * @param[in] index  the index
     * @return the segment
     */
    const Segment &segment( long index ) const;

    /**
     * @brief The level crossing near a distance (LevelCrossing.h), among those the road has been generated past.
     * @param[in] s      the distance
     * @param[in] reach  how far to either side
     * @return the first such, or nullptr
     */
    const LevelCrossing *levelNear( double s, double reach ) const;

    /**
     * @brief The serpentine a segment belongs to.
     * @param[in] index  the segment
     * @return it, or nullptr
     */
    const Serpentine *serpentineAt( long index ) const;

    /**
     * @brief The pass over water (Serpentine::overWater) a segment lies in or near.
     * @param[in] index  the segment
     * @param[in] reach  how many segments before and after it still count
     * @return it, or nullptr
     */
    const Serpentine *waterPassNear( long index, long reach ) const;

    /**
     * @brief The road at a distance.
     * @param[in] s  the distance along the road
     * @return position and orientation
     */
    TrackFrame frameAt( double s ) const;

    /**
     * @brief A point on or above the road surface.
     * @param[in] s        the distance along the road
     * @param[in] lateral  metres to the right of the centre line
     * @param[in] height   metres above the surface
     * @return the world point
     */
    Vec3d pointAt( double s, float lateral, float height ) const;

    /**
     * @brief The road surface's height (bank included) at a point.
     * @param[in] s        the distance
     * @param[in] lateral  metres to the right
     * @return the world height
     */
    double surfaceHeight( double s, float lateral ) const;

    /**
     * @brief Which biomes are blended at a distance.
     * @param[in] s  the distance
     * @return the blend
     */
    BiomeMix biomeMix( double s ) const;

    /**
     * @brief The biome of a stage.
     * @param[in] stage  the stage number (0 first)
     * @return its biome
     */
    BiomeE stageBiome( int stage ) const;

    /**
     * @brief The stage a distance lies in (a stage on the sea is a third as long as one on land).
     * @param[in] s  the distance along the road
     * @return the stage number (0 first, and before the start)
     */
    int stageAt( double s ) const;

    /**
     * @brief Where a stage begins.
     * @param[in] stage  the stage number (where the next begins, it ends)
     * @return the distance along the road
     */
    double stageStart( int stage ) const;

    /**
     * @brief How long a stage is.
     * @param[in] stage  the stage number
     * @return metres: StageLength, or SeaStageLength on the sea
     */
    double stageLength( int stage ) const;

    /**
     * @brief The first segment of a stage.
     * @param[in] stage  the stage number
     * @return the segment index
     */
    long stageSegment( int stage ) const;

    /**
     * @brief How many segments a stage has.
     * @param[in] stage  the stage number
     * @return the count
     */
    long stageSegments( int stage ) const;

    /**
     * @brief The direction a stage's road takes on the whole: the mean over its first two thirds (beyond them a fork
     *        may still be chosen). Worked out once and kept; the road is generated that far for it.
     * @param[in] stage  the stage number
     * @return a yaw (0 north, positive turned right)
     */
    float stageHeading( int stage );

    /**
     * @brief How high the road of a stage lies above the sea: its place's (data/altitudes.txt), a pass's at its foot
     *        below the summit by what its hairpins climb, the sea's at 0.
     * @param[in] stage  the stage number
     * @return metres
     */
    double placeAltitude( int stage ) const;

    /**
     * @brief The height the road makes for at a distance: its place's, and before the next place where the way there is
     *        certain (no fork before it) already towards that one's, at about 6 %.
     * @param[in] s  the distance along the road
     * @return metres above the sea
     */
    double heightGoal( double s ) const;

    /**
     * @brief The world tour's fork in a stage (copies of the track share the choices).
     * @param[in] stage  the stage
     * @return the fork (m_exists false outside the world tour and where the route goes on alone)
     */
    Fork fork( int stage ) const;

    /**
     * @brief Where the road of a stage runs in two carriageways with a barrier or an island between them: on motorways
     *        and avenues, clear of the forks, the seas and the borders to other roads.
     * @param[in] stage  the stage
     * @return the stretch
     */
    Divided divided( int stage ) const;

    /**
     * @brief Takes one carriageway of a fork; the stages after it follow.
     * @param[in] stage  the stage of the fork
     * @param[in] side   -1 left, +1 right
     */
    void choose( int stage, int side );

    /**
     * @brief Whether a stretch is one where nobody may overtake: within 120 m of a tight bend or of a crest, either
     *        way along the road, and every road of four lanes or more (the solid line down the middle of a road of two
     *        directions).
     * @param[in] index  the segment
     * @return true if so
     */
    bool noPassing( long index ) const;

    /**
     * @brief Whether a distance lies in a fork's zone (with a margin).
     * @param[in] s       the distance
     * @param[in] margin  metres added before and after
     * @return true if so
     */
    bool inForkZone( double s, double margin ) const;

    /**
     * @brief How far the road has sunk below its own line for an undersea tunnel.
     * @param[in]  s       distance along the road
     * @param[out] trench  the part of it in a cutting on land (0 on the sea floor)
     * @return metres (0..SeaDipDepth)
     */
    float seaDip( double s, float *trench = nullptr ) const;

    /**
     * @brief The ferry or car train near a distance: the stage it lies in or one of its neighbours crosses a sea aboard.
     * @param[in] s  distance along the road
     * @return the crossing (m_type NONE: none near)
     */
    Crossing crossingAt( double s ) const;

    /**
     * @brief The choices made at the world tour's forks so far.
     * @return per stage after the detour: -1 left, +1 right, 0 none
     */
    std::vector<int8_t> tourChoices() const;

    /**
     * @brief Takes over the choices of another drive of the same tour (a replay).
     * @param[in] choices  as tourChoices() gave them
     */
    void setTourChoices( const std::vector<int8_t> &choices );

    /**
     * @brief The track's seed.
     * @return the seed
     */
    uint64_t seed() const { return m_seed; }

    /**
     * @brief The difficulty of the road at a distance.
     * @param[in] s  the distance
     * @return 0 (the start) rising to 1 (35 km on)
     */
    static float difficulty( double s );

private:
    /**
     * @brief Whether a distance lies on or near the ramps of an undersea tunnel (no tunnels, bridges or jumps there).
     * @param[in] s       distance along the road
     * @param[in] margin  metres to keep clear beyond the ramps
     * @return true near a portal
     */
    bool nearSeaPortal( double s, double margin ) const;

    /** @brief Plans the next feature into the pending queues: its shape, then tunnels and bridges. */
    void planFeature();

    /** @brief Plans the next feature's shape (straight, bend, S-bend, crest, roadworks). */
    void planShape();

    /**
     * @brief Plans a stage's pass in hairpins, if it has one and this is where it begins: the climb, the summit, the
     *        descent, and how far each segment's land reaches between the legs.
     * @param[in] s  where the next segment begins
     * @return true if planned
     */
    bool planSerpentine( double s );

    /**
     * @brief Plans a humped bridge over the sea, now and then where the place has them.
     * @param[in] s  where the next segment begins
     * @return true if planned
     */
    bool planHump( double s );

    /**
     * @brief Turns a planned feature into a tunnel or a bridge now and then.
     * @param[in] from  the first pending segment of the feature
     */
    void decorate( size_t from );

    /**
     * @brief Lays a place's short tunnels ("shorttunnels") into a planned feature: in clusters of about ten, by the seed
     *        and the distance alone (no draws of the planner's generator), in straights and gentle bends.
     * @param[in] from  the first pending segment of the feature
     */
    void planShortTunnels( size_t from );

    /** @brief Appends one segment from the pending queues. */
    void appendSegment();

    /**
     * @brief The rolling-hill grade at a distance.
     * @param[in] s          the distance
     * @param[in] hilliness  0..1
     * @return the grade
     */
    float hillGrade( double s, float hilliness ) const;

    /**
     * @brief Blended road style at a distance.
     * @param[in] s       the distance
     * @param[out] curvy  how curvy
     * @param[out] sharp  how sharp
     * @param[out] hilly  how hilly
     */
    void styleAt( double s, float &curvy, float &sharp, float &hilly ) const;

    uint64_t                      m_seed;          ///< the seed
    TrackParams                   m_params;        ///< overrides
    Rng                           m_rng;           ///< the feature planner's generator
    mutable std::vector<uint16_t> m_stageBiomes;   ///< biome per stage, extended on demand (world tour: a detour first)
    int                           m_routeStart = 0;   ///< the world tour's first place (index in worldRoute())
    std::deque<Segment>           m_segments;         ///< the segments held
    std::vector<LevelCrossing>    m_levels;           ///< the level crossings found as the road grew
    std::vector<std::pair<int, float>> m_headings;    ///< stageHeading() of the stages asked for
    long                          m_first = 0;        ///< absolute index of m_segments.front()
    std::deque<float>             m_pendingCurve;     ///< planned curvature per future segment
    std::deque<float>             m_pendingGrade;     ///< planned extra grade (crests)
    std::deque<uint16_t>          m_pendingFlags;     ///< planned flags
    std::deque<uint8_t>           m_pendingBlocked;   ///< planned closed lanes

    /** @brief What a planned segment of a serpentine carries besides its shape. */
    struct Bend
    {
        bool    m_fixed = false;   ///< its grade is the whole grade (no rolling hills, no pull back to sea level)
        uint8_t m_hairpin = 0;     ///< Segment::m_hairpin
        float   m_reachL = 0.0f;   ///< Segment::m_reachL
        float   m_reachR = 0.0f;   ///< Segment::m_reachR
        int8_t  m_gallery = 0;     ///< Segment::m_gallery
    };
    std::deque<Bend>        m_pendingBend;            ///< planned serpentine details
    std::vector<Serpentine> m_serpentines;            ///< the serpentines planned and still held
    int                     m_serpentineStage = -1;   ///< the last stage whose pass was decided
    int                     m_humpStage = -1;         ///< the stage of the humps counted in m_humpsLeft
    int                     m_humpsLeft = 0;          ///< humped bridges still to come in it
    Vec3d                   m_genPos;                 ///< where the next segment starts
    float                   m_genHeading = 0.0f;      ///< its heading
    float                   m_hillPhase[3]{};         ///< phases of the rolling hills
    long                    m_lastJump = -1000;       ///< segment of the last crest
    long                    m_lastWorks = -1000;      ///< segment of the last roadworks
    double                  m_shortNext = 0.0;        ///< where the next short tunnel may begin
    int                     m_shortStage = -1;        ///< the stage whose short tunnels are being laid
    int                     m_shortCount = 0;         ///< how many it has
    long                    m_lastSpecial = -1000;    ///< segment of the last tunnel or bridge

    /** @brief The world tour's way: the route position of every stage and the choices at its forks (shared by copies). */
    struct Tour
    {
        std::mutex             m_mutex;    ///< the main thread chooses, the world's worker reads
        std::vector<int>       m_pos;      ///< route position per stage after the detour (as far as known)
        std::vector<int>       m_sea;      ///< per stage: the sea crossed on the way to m_pos (-1: a place on land)
        std::vector<int8_t>    m_choice;   ///< per stage: -1 left, +1 right, 0 not yet
        std::vector<RouteFork> m_fork;     ///< per stage: where the roads after it lead (as far as known)
        std::vector<double>    m_start;    ///< per stage: where it begins (as far as known)
    };
    std::shared_ptr<Tour> m_tour;   ///< the world tour's way (null in other modes)
    std::vector<double> m_chainStart;   ///< a chain with seas (TrackParams::m_chainSeas): where its stages begin, and end

    /**
     * @brief Whether the road may cross a sea: on the world tour, or on a chain of places that holds the seas.
     * @return true if it may
     */
    bool hasSeas() const { return m_tour || !m_chainStart.empty(); }

    /**
     * @brief The route position of a world tour stage (after the detour), following the choices made.
     * @param[in] stage  the stage counted after the detour
     * @return the position in worldRoute()
     */
    int tourPos( int stage ) const;

    /**
     * @brief Where the roads after a stage of the tour lead (with the tour's mutex held and the positions up to it known).
     * @param[in] k  the stage counted after the detour
     * @return the fork (no other road where there is none; on the sea floor on to where the crossing leads)
     */
    RouteFork stepFork( size_t k ) const;

    /**
     * @brief Makes a motorway of the country the other choice of a fork now and then, or a fork where there was none
     *        (with the tour's mutex held and the positions up to it known).
     * @param[in]     k     the stage counted after the detour
     * @param[in,out] fork  where the roads after it lead
     */
    void offerMotorway( size_t k, RouteFork &fork ) const;

    /**
     * @brief Works the tour out further, following the choices made (with the tour's mutex held).
     * @param[in] steps  until this stage (counted after the detour) is known
     */
    void growTour( size_t steps ) const;

    /**
     * @brief How long a stage of the tour is (with the tour's mutex held and its place known): a third on the sea; a
     *        pass's with an approach as long as the climb (or the descent) from the last place to its foot needs.
     * @param[in] k  the stage counted after the detour
     * @return metres
     */
    double stepLength( size_t k ) const;
};

/**
 * @brief Where a segment's puddle lies (if it has one).
 * @param[in] track  the track (its seed)
 * @param[in] index  the segment
 * @return the puddle's lateral centre
 */
float puddleLateral( const Track &track, long index );

/**
 * @brief The centre of a lane.
 * @param[in] lane       the lane (0 leftmost)
 * @param[in] lanes      lanes on the road
 * @param[in] halfWidth  half the paved width
 * @return its lateral offset
 */
inline float laneCenter( int lane, int lanes, float halfWidth )
{
    const float w = 2.0f * halfWidth / static_cast<float>( lanes );
    return -halfWidth + ( static_cast<float>( lane ) + 0.5f ) * w;
}

/**
 * @brief The lane a lateral offset lies in.
 * @param[in] x          the offset
 * @param[in] lanes      lanes on the road
 * @param[in] halfWidth  half the paved width
 * @return the lane, clamped to the road
 */
inline int laneOf( float x, int lanes, float halfWidth )
{
    const float w = 2.0f * halfWidth / static_cast<float>( lanes );
    return std::clamp( static_cast<int>( std::floor( ( x + halfWidth ) / w ) ), 0, lanes - 1 );
}

}   // namespace sunstreak
