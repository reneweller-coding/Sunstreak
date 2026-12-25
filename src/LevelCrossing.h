/**
 * @file LevelCrossing.h
 * @brief Level crossings (data/crossings.txt): in some stages of countries with a railway a track crosses the road,
 *        with the country's barriers, lamps and signs. In endless runs and TRAVEL a train may come: the lamps flash,
 *        the barriers fall, the traffic stands in line, the train passes and the road opens again. Everywhere else the
 *        crossing stands open. Where it lies follows from the seed and the stage alone and changes nothing of the road.
 * @author Rene Weller
 */
#pragma once

#include "MathUtil.h"
#include "Where.h"

#include <cstdint>
#include <vector>

namespace sunstreak
{

class Track;
struct BiomeDef;
struct TrafficCar;

/** @brief What stands at a crossing. */
enum class GateKindE : uint8_t
{
    HALF,        ///< half barriers with red lamps
    FULL,        ///< barriers over the whole road
    JAPAN,       ///< yellow and black barriers, lamps and a gong
    BRITAIN,     ///< barriers with skirts over the whole road, hooded lamps
    KEEPER,      ///< a gate with a keeper's hut
    BOX,         ///< a painted keeper's box and striped barriers
    BARRIER,     ///< crossbuck with two red lamps and half barriers
    LIGHTS,      ///< crossbuck with two red lamps, no barrier
    CROSSBUCK,   ///< a crossbuck alone
    STOP,        ///< a crossbuck and a stop board
    COUNT        ///< number of kinds
};

/** @brief The signs that announce a crossing. */
enum class GateSignE : uint8_t
{
    POSTS,      ///< posts with three, two and one red stripes
    ROUND,      ///< a round yellow board with a black cross
    DIAMOND,    ///< a yellow diamond with a locomotive
    TRIANGLE    ///< a red-edged triangle with a locomotive
};

/** @brief What the road is made of between the rails. */
enum class GateDeckE : uint8_t
{
    PLANKS,     ///< timber
    RUBBER,     ///< rubber slabs
    CONCRETE    ///< concrete slabs
};

/** @brief A line of data/crossings.txt. */
struct GateStyle
{
    GateKindE m_kind = GateKindE::HALF;       ///< what stands there
    GateSignE m_sign = GateSignE::POSTS;      ///< the advance signs
    GateDeckE m_deck = GateDeckE::RUBBER;     ///< the deck
    bool      m_yellow = false;               ///< barriers striped yellow and black instead of red and white
    Where     m_where;                        ///< where
};

/** @brief A crossing on the road. */
struct LevelCrossing
{
    double   m_s = 0.0;        ///< where the track's middle crosses the road's middle
    float    m_slope = 0.0f;   ///< metres along the road per metre across (0: at right angles)
    float    m_reach = 220.0f; ///< the track runs this far to both sides
    float    m_halfWidth = 7.0f;  ///< the road's half width there
    int      m_line = 0;       ///< the train (trainLines())
    int      m_stage = 0;      ///< the stage
    int      m_style = 0;      ///< gateStyles()
    int      m_from = 1;       ///< the train comes from the left (1) or from the right (-1)
    bool     m_double = false; ///< two tracks
    bool     m_left = false;   ///< they drive on the left there
    uint64_t m_hash = 0;       ///< what varies from crossing to crossing
};

/** @brief The barrier arm at one side of the track. */
struct GateArm
{
    int    m_end = -1;        ///< -1 before the track (seen driving on), 1 beyond it
    double m_s = 0.0;         ///< where along the road
    float  m_pivot = 0.0f;    ///< the lateral offset it turns about
    float  m_tip = 0.0f;      ///< and where its end lies when down
};

/**
 * @brief The styles, read again after a reload.
 * @return them
 */
const std::vector<GateStyle> &gateStyles();

/**
 * @brief How many lines of data/crossings.txt were wrong.
 * @return the count
 */
int gateErrors();

/**
 * @brief The style of a place: the most particular line, of equals the later.
 * @param[in] place  the place
 * @return an index into gateStyles(), -1 if none fits
 */
int gateStyleOf( const BiomeDef &place );

/**
 * @brief Whether a stage asks for a crossing. A place that suits is found on about a third of those that do: that makes
 *        one stage in three where a train of data/trains.txt runs, one in six elsewhere in a country with a railway.
 * @param[in] track  the road
 * @param[in] stage  the stage
 * @return true if it wants one
 */
bool gateStageWants( const Track &track, int stage );

/**
 * @brief Called by the road as it grows: looks whether the spot just behind the newest segment is the stage's crossing.
 * @param[in]     track      the road
 * @param[in,out] crossings  those found so far
 */
void noteLevelCrossing( const Track &track, std::vector<LevelCrossing> &crossings );

/**
 * @brief Where the crossing traffic holds before the track.
 * @param[in] c  the crossing
 * @return metres before (and beyond) its middle
 */
float gateGap( const LevelCrossing &c );

/**
 * @brief The barrier arms of a crossing (none for a kind without barriers).
 * @param[in] c  the crossing
 * @return them
 */
std::vector<GateArm> gateArms( const LevelCrossing &c );

/**
 * @brief How much the land at a point is levelled to the track.
 * @param[in] c     the crossing
 * @param[in] s     the distance along the road
 * @param[in] near  the lateral offset of the land's next row inwards
 * @param[in] far   and of the next outwards (the land between them is one face)
 * @return 0..1
 */
float gateLevel( const LevelCrossing &c, double s, float near, float far );

/**
 * @brief Whether something beside the road would stand on the track or take the sight of it.
 * @param[in] c        the crossing
 * @param[in] s        the distance along the road
 * @param[in] lateral  its middle across the road
 * @param[in] reach    how far it reaches from there
 * @return true if it may not stand there
 */
bool gateTakes( const LevelCrossing &c, double s, float lateral, float reach );

/**
 * @brief A point on the track's plane.
 * @param[in] track    the road
 * @param[in] c        the crossing
 * @param[in] lateral  across the road
 * @param[in] along    metres along the road from the track's middle there
 * @param[in] h        over the road's plane
 * @return the point
 */
Vec3d gatePoint( const Track &track, const LevelCrossing &c, float lateral, double along, float h );

/** @brief What the traffic is told. */
struct GateHold
{
    bool   m_on = false;      ///< a crossing is closed
    bool   m_train = false;   ///< and the train is on the road
    double m_s = 0.0;         ///< where it is
    float  m_gap = 8.0f;      ///< gateGap()
    int    m_cleared = 0;     ///< vehicles taken off the rails under a train (a test wants none)
};

/**
 * @brief How far every vehicle may still go before it stands in line at a closed crossing.
 * @param[in]  hold  the crossing
 * @param[in]  cars  the traffic
 * @param[out] room  per vehicle metres; 1e9 where the crossing does not stop it
 */
void gateQueue( const GateHold &hold, const std::vector<TrafficCar> &cars, std::vector<float> &room );

/** @brief How a crossing behaves as the car comes. */
enum class GateHowE : uint8_t
{
    OPEN,     ///< nothing comes
    PASSED,   ///< the train has just gone, the barriers rise
    CLOSE     ///< it closes and a train passes
};

constexpr float  GateTrigger = 400.0f;    ///< lamps and bell from so far
constexpr float  GateLatest = 250.0f;     ///< and nothing begins for a car already nearer
constexpr float  GateFallFrom = 3.0f;     ///< seconds after that the barriers begin to fall
constexpr float  GateFallTime = 2.5f;     ///< and take so long
constexpr float  GateTrainAt = 7.5f;      ///< when the train's nose reaches the road
constexpr float  GateRiseTime = 2.0f;     ///< how long they take to rise
constexpr int    GateMostCoaches = 4;     ///< a crossing train is short
constexpr int    GateJustPoints = 1500;   ///< for slipping through before the barrier is down

/** @brief What happened at a crossing this step. */
struct GateEvents
{
    bool  m_warn = false;     ///< it began to close
    bool  m_bell = false;     ///< the bell strikes
    bool  m_horn = false;     ///< the train sounds its horn
    bool  m_rush = false;     ///< the train reaches the road
    bool  m_broke = false;    ///< the car broke a barrier off
    bool  m_hit = false;      ///< the train hit the car
    bool  m_just = false;     ///< the car slipped through
    float m_credit = 0.0f;    ///< seconds to give back to the clock
    float m_near = 0.0f;      ///< 0..1 how near the car is to what sounds
    float m_pan = 0.0f;       ///< -1 left .. 1 right
};

/** @brief A car of the train on a crossing. */
struct GateCar
{
    float m_lateral = 0.0f;   ///< its middle, across the road
    int   m_part = 0;         ///< 0 TRAIN_NAME, 1 TRAIN_NAME_COACH
    bool  m_turned = false;   ///< the last car stands the other way round
};

/** @brief The crossing the car is coming to, and what goes on there. */
class GateRun
{
public:
    /** @brief No crossing. */
    void reset();

    /**
     * @brief Starts, runs and ends what happens at the next crossing.
     * @param[in]  dt       the step in seconds
     * @param[in]  track    the road
     * @param[in]  s,x      where the car is
     * @param[in]  speed    and how fast
     * @param[in]  halfLen  half its length
     * @param[in]  halfWid  and half its width
     * @param[in]  live     a train may come (endless runs and TRAVEL)
     * @param[out] ev       what happened
     */
    void update( float dt, const Track &track, double s, float x, float speed, float halfLen, float halfWid, bool live,
                 GateEvents &ev );

    /**
     * @brief The crossing near the car.
     * @return it, or nullptr
     */
    const LevelCrossing *crossing() const { return m_near ? &m_at : nullptr; }

    /**
     * @brief How far down a barrier is.
     * @return 0 up .. 1 down
     */
    float down() const;

    /**
     * @brief Whether the red lamps flash.
     * @return true while they do
     */
    bool lamps() const;

    /**
     * @brief Whether the traffic has to wait.
     * @return true while the crossing is closed
     */
    bool closed() const;

    /**
     * @brief The front of the train on its track, in the way it goes.
     * @return metres along the track from the road's middle
     */
    float nose() const;

    /**
     * @brief The train's cars that are to be seen.
     * @param[out] out  them
     */
    void cars( std::vector<GateCar> &out ) const;

    /**
     * @brief What the traffic is told.
     * @return the hold
     */
    GateHold hold() const;

    /**
     * @brief How fast the car may be to stop before a closed crossing.
     * @param[in] s  where the car is
     * @return m/s, negative where nothing is to stop for
     */
    float stopSpeed( double s ) const;

    LevelCrossing m_at;                        ///< the crossing near the car
    bool          m_near = false;              ///< there is one
    GateHowE      m_how = GateHowE::OPEN;      ///< what happens there
    float         m_t = -1.0f;                 ///< seconds since it began (negative: not yet)
    bool          m_broken[2] = {};            ///< the barrier before and beyond is broken off
    bool          m_struck = false;            ///< the train has hit the car
    int           m_forced = -1;               ///< testing: GateHowE to take, -1 as the seed says

private:
    /**
     * @brief The train's length.
     * @return metres
     */
    float length() const;

    /**
     * @brief The train's speed.
     * @return m/s
     */
    float speedOfTrain() const;

    /**
     * @brief When the barriers begin to rise.
     * @return seconds after the beginning
     */
    float riseAt() const;

    /**
     * @brief Metres of track per metre across the road.
     * @return 1 and more
     */
    float stretch() const;

    /**
     * @brief The road and a margin, measured along the track.
     * @return half of it, metres
     */
    float halfRoad() const;

    double m_lastS = 0.0;      ///< where the car was
    float  m_credit = 0.0f;    ///< seconds stood so far
    float  m_bellIn = 0.0f;    ///< until the next stroke
};

}   // namespace sunstreak
