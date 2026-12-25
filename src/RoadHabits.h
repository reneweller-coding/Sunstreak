/**
 * @file RoadHabits.h
 * @brief Roads with habits (data/surface.txt): speed bumps at the ends of villages, fords, bridges that open.
 *
 * Everything stands on the road as it is: the track's segments are not changed. Where something is follows from the
 * track's seed, the stage and the segment alone, so the world's worker, the car and the traffic agree on it. A track
 * asked for without habits (TrackParams::m_habits 0: races, the daily challenge, rallies, the Track Lab) has none.
 *
 * @author Rene Weller
 */
#pragma once

#include "Biome.h"
#include "MeshBuilder.h"
#include "Track.h"

#include <cstdint>
#include <functional>
#include <vector>

namespace sunstreak
{

/** @brief The kinds of speed bumps. */
enum class BumpE : uint8_t
{
    NONE,
    TOPE,      ///< a round hump with yellow studs before it
    LOMBADA,   ///< yellow and black
    HUMP,      ///< painted stripes
    ROW,       ///< a row of small ones
    CUSHION,   ///< a square in each lane
    TABLE      ///< a flat brick table
};

/** @brief The kinds of opening bridges. */
enum class DrawE : uint8_t
{
    NONE,
    BALANCE,   ///< a leaf with white beams overhead
    LIFT,      ///< the deck rises between two towers
    SWING,     ///< it turns aside
    BASCULE,   ///< two plain leaves
    STEEL,     ///< two heavy steel leaves
    PALACE     ///< two leaves between lantern posts
};

/** @brief What a place's roads do (data/surface.txt). */
struct PlaceHabits
{
    BumpE m_bump = BumpE::NONE;     ///< speed bumps at its villages
    bool  m_ford = false;           ///< fords
    int   m_fordWater = 0;          ///< -1 brown, +1 clear, 0 as the place's water is
    bool  m_posts = false;          ///< depth posts at a ford
    bool  m_gauge = false;          ///< a depth board at a ford
    DrawE m_draw = DrawE::NONE;     ///< opening bridges
};

/** @brief One speed bump. */
struct Bump
{
    long   m_segment = 0;          ///< the segment it lies in the middle of
    double m_s = 0.0;              ///< where along the road
    BumpE  m_kind = BumpE::NONE;   ///< its kind
    bool   m_exit = false;         ///< at the village's far end
};

/** @brief A ford. */
struct Ford
{
    double m_from = 0.0;      ///< the water begins
    double m_to = 0.0;        ///< and ends
    int    m_water = 0;       ///< PlaceHabits::m_fordWater
    bool   m_posts = false;   ///< depth posts
    bool   m_gauge = false;   ///< a depth board
};

/** @brief An opening bridge. */
struct Drawbridge
{
    double m_s = 0.0;                ///< its middle
    DrawE  m_style = DrawE::NONE;    ///< its kind
    bool   m_opensBehind = false;    ///< it opens behind the car (else it comes down before it)
};

constexpr double BridgeSpan = 9.0;        ///< metres of road an opening bridge's deck covers
constexpr double BridgeShutAt = 130.0;    ///< it is down when the car is this near (the latest: 120 m)
constexpr double BridgeUpAt = 270.0;      ///< and fully up from this far
constexpr float  BumpSlow = 16.7f;        ///< under this speed (60 km/h) the car only rocks
constexpr float  BumpHard = 44.4f;        ///< over this (160 km/h) it lands hard

/**
 * @brief What a place's roads do.
 * @param[in] place  the place
 * @return it
 */
const PlaceHabits &placeHabits( BiomeE place );

/**
 * @brief Lines of data/surface.txt that were wrong.
 * @return how many
 */
int habitErrors();

/**
 * @brief The speed bump in the middle of a segment, if there is one.
 * @param[in]  track  the road
 * @param[in]  j      the segment
 * @param[out] bump   it
 * @return true if there is one
 */
bool bumpAt( const Track &track, long j, Bump &bump );

/**
 * @brief The speed bump the car goes over between two distances.
 * @param[in]  track  the road
 * @param[in]  from   where it was
 * @param[in]  to     where it is
 * @param[out] bump   the bump
 * @return true if one lies between them
 */
bool bumpBetween( const Track &track, double from, double to, Bump &bump );

/**
 * @brief A stage's ford (not in the first kilometre, at most one).
 * @param[in]  track  the road
 * @param[in]  stage  the stage
 * @param[out] ford   it
 * @return true if it has one, and the road there is generated and held
 */
bool stageFord( const Track &track, int stage, Ford &ford );

/**
 * @brief A stage's opening bridge.
 * @param[in]  track   the road
 * @param[in]  stage   the stage
 * @param[out] bridge  it
 * @return true if it has one, and the road there is generated and held
 */
bool stageDrawbridge( const Track &track, int stage, Drawbridge &bridge );

/**
 * @brief The ford a distance lies in.
 * @param[in]  track  the road
 * @param[in]  s      the distance
 * @param[out] ford   it (nullptr: not wanted)
 * @return true in a ford's water
 */
bool fordAt( const Track &track, double s, Ford *ford = nullptr );

/**
 * @brief Whether nothing of the scenery may stand beside a segment (a ford's stream, a bridge's canal).
 * @param[in] track  the road
 * @param[in] j      the segment
 * @return true if it keeps clear
 */
bool habitKeepsClear( const Track &track, long j );

/**
 * @brief How far a bridge's deck stands open with the car at a distance before it (the closing kind).
 * @param[in] before  metres from the car to the bridge
 * @return 0 down .. 1 fully up
 */
float bridgeOpenAhead( double before );

/**
 * @brief The speed a vehicle of the traffic keeps because of a bump, a ford or an open bridge ahead.
 * @param[in] track   the road
 * @param[in] s       where it is
 * @param[in] dir     +1 it drives up the road, -1 down it
 * @param[in] cruise  the speed it wants
 * @param[in] open    where an open bridge is (below 0: none)
 * @return the speed
 */
float habitTrafficSpeed( const Track &track, double s, double dir, float cruise, double open );

/** @brief What the car feels of a bump or a ford; kept in PlayerCar. */
struct HabitFeel
{
    float m_rock = 0.0f;      ///< seconds left of the rocking over a bump taken slowly
    float m_squeak = 0.0f;    ///< seconds the tyres squeal after a hop
    float m_gripLost = 0.0f;  ///< seconds of little grip after a hard landing
    float m_hop = 0.0f;       ///< upward speed the next step gives the car
    bool  m_hard = false;     ///< the landing to come is a hard one
    bool  m_inFord = false;   ///< driving through a ford
    int   m_event = 0;        ///< this step: 0 nothing, 1 rocked over a bump, 2 hopped from one
    bool  m_exit = false;     ///< that bump was a village's last
    long  m_segment = -1;     ///< that bump's segment
};

/**
 * @brief What the road does to the car between two places (called once a step, before it follows the road's height).
 * @param[in]     track     the road
 * @param[in]     from      where the car was
 * @param[in]     to        where it is
 * @param[in]     speed     its speed
 * @param[in]     airborne  it is off the ground
 * @param[in]     dt        the step
 * @param[in,out] feel      what it feels
 */
void habitDrive( const Track &track, double from, double to, float speed, bool airborne, float dt, HabitFeel &feel );

/**
 * @brief How much higher than the road the car is drawn: rocking over a bump, sunk in a ford's water.
 * @param[in] feel  what it feels
 * @return metres
 */
float habitPoseLift( const HabitFeel &feel );

/** @brief What the world's chunks need to build a segment's share of a habit. */
struct HabitSite
{
    const Track *m_track = nullptr;    ///< the road
    long         m_j = 0;              ///< the segment
    float        m_hw = 6.0f;          ///< half the paved width
    float        m_heading = 0.0f;     ///< the road's heading
    float        m_side = 1.0f;        ///< the side signs stand on: the driver's
    Color        m_water{};            ///< the place's inland water
    int          m_warn = 0;           ///< CountryInfo::m_warn
    /** @brief A point of the road: t of the way to the next segment, lateral, height above the road. */
    std::function<Vector3( float t, float lateral, float y )> m_road;
    /** @brief A point on the land beside it, lifted. */
    std::function<Vector3( float t, float lateral, float lift )> m_land;
};

/**
 * @brief Builds what of a bump, a ford, a bridge's canal or their signs lies in one segment.
 * @param[in]     site   where
 * @param[in,out] props  the chunk's standing things
 */
void bakeHabits( const HabitSite &site, MeshBuilder &props );

}   // namespace sunstreak
