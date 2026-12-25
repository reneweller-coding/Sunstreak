/**
 * @file Pedestrians.h
 * @brief People on foot: walkers on a town's pavements (some stand at the shop fronts, some wait at the kerb of a zebra
 *        crossing and cross when the car is far), on the verge of country roads where people walk along them, in the
 *        dress of their country (People.h).
 *
 * Only the walkers near the player exist: about 260 m ahead to 60 m behind, at most 60. The baker records where people
 * may walk (Walkway, Zebra) in every chunk; the walkers are drawn by the renderer from Pedestrians::m_walkers.
 *
 * With the setting PEDESTRIANS ON nobody is ever hit: a car that leaves the road onto a pavement or a verge makes them
 * jump aside. With CAN BE HIT a car that reaches a person knocks them over; they tumble like cones and lie still.
 *
 * @author Rene Weller
 */
#pragma once

#include "Car.h"
#include "Customs.h"
#include "People.h"
#include "Rng.h"
#include "Track.h"
#include "World.h"

#include <deque>
#include <set>
#include <unordered_map>
#include <vector>

namespace sunstreak
{

/** @brief The setting PEDESTRIANS. */
enum class PedestriansE : uint8_t
{
    OFF,          ///< nobody walks
    ON,           ///< they walk and are never hit
    CAN_BE_HIT,   ///< they walk and a car that reaches one knocks them over
};

constexpr double PedestrianAhead = 260.0;    ///< metres ahead of the car that walkers exist
constexpr double PedestrianBehind = 60.0;    ///< and behind it
constexpr size_t PedestrianMax = 60;         ///< walkers at once
constexpr size_t PedestrianRiders = 10;      ///< of them at most this many cycling or pulling a cart
constexpr double PedestrianFar = 120.0;      ///< beyond this the figure is the simple mesh and does not swing

/**
 * @brief How much people walk along the country roads of a region of the world.
 * @param[in] fleet  the region
 * @return 0..1 (much of Africa and South Asia, rarely in Europe)
 */
float roadWalkers( FleetE fleet );

/** @brief The walkways and zebra crossings of the chunks held by the world. */
class WalkwayMap
{
public:
    /** @brief Forgets everything. */
    void clear();

    /**
     * @brief Takes the chunks the world holds: adds those not seen yet, forgets those that are gone.
     * @param[in] chunks  the world's chunks
     */
    void sync( const std::deque<Chunk> &chunks );

    /**
     * @brief Adds one chunk's walkways (a test builds streets by hand).
     * @param[in] index     the chunk's number
     * @param[in] walkways  its walkways
     * @param[in] zebras    its zebra crossings
     */
    void add( long index, const std::vector<Walkway> &walkways, const std::vector<Zebra> &zebras );

    /**
     * @brief The walkway beside a segment.
     * @param[in] seg   the segment
     * @param[in] side  -1 left, 1 right
     * @return it, or nullptr if people do not walk there
     */
    const Walkway *find( long seg, int side ) const;

    /**
     * @brief The zebra crossing nearest to a distance.
     * @param[in]  s      the distance
     * @param[in]  range  metres either way
     * @return it, or nullptr if there is none
     */
    const Zebra *zebraNear( double s, double range ) const;

    /**
     * @brief All the zebra crossings.
     * @return them
     */
    const std::vector<Zebra> &zebras() const { return m_zebras; }

private:
    std::unordered_map<long, Walkway> m_ways;       ///< by 2 * segment + (side > 0)
    std::vector<Zebra>                m_zebras;     ///< the crossings
    std::set<long>                    m_chunks;     ///< the chunks taken
    bool                              m_synced = false;   ///< a sync has seen chunks
    long                              m_firstIndex = 0;   ///< the first chunk of the last sync
    long                              m_lastIndex = 0;    ///< the last chunk of the last sync
    size_t                            m_count = 0;        ///< how many chunks the last sync saw
};

/** @brief What the weather and the day do to the people in the street. */
struct PedestrianWorld
{
    float m_dark = 0.0f;     ///< 0 day .. 1 night (about a tenth are about at night)
    float m_rain = 0.0f;     ///< 0..1 rain (umbrellas, fewer people)
    float m_snow = 0.0f;     ///< 0..1 snowfall
    float m_winter = 0.0f;   ///< 0..1 winter's cold (coats, hats)
    bool  m_storm = false;   ///< a thunderstorm, a monsoon: nobody is out
    bool  m_sand = false;    ///< a sandstorm: nobody is out
    Moment m_moment;         ///< the day and the hour: at school time pupils are about
};

/** @brief What happened between the car and the people this step. */
struct PedestrianEvents
{
    int    m_hits = 0;       ///< people the car knocked over
    int    m_jumps = 0;      ///< people who jumped out of its way
    float  m_thud = 0.0f;    ///< 0..1 how hard the car hit
    double m_hitS = 0.0;     ///< where along the road
};

/** @brief What a walker is doing. */
enum class WalkerStateE : uint8_t
{
    WALK,     ///< walking along the pavement or the verge
    STAND,    ///< standing about (at a shop front)
    WAIT,     ///< at the kerb of a zebra crossing, waiting for the car to pass
    CROSS,    ///< crossing the road
    TUMBLE,   ///< knocked over, flying
    LIE,      ///< lying still
};

/** @brief One person on foot. */
struct Walker
{
    Look         m_look;                           ///< their look
    float        m_scaleX = 1.0f;                  ///< build
    float        m_scaleY = 1.0f;                  ///< height
    WalkerStateE m_state = WalkerStateE::WALK;     ///< what they do
    double       m_s = 0.0;                        ///< distance along the road
    float        m_x = 0.0f;                       ///< lateral offset
    float        m_lift = 0.0f;                    ///< height over the road's plane there
    float        m_yaw = 0.0f;                     ///< facing against the road (rad, positive right)
    float        m_yawTo = 0.0f;                   ///< facing they turn to
    int8_t       m_side = 1;                       ///< the pavement or verge they are on (-1 left, 1 right)
    int8_t       m_dir = 1;                        ///< walking along the road (1) or back (-1)
    WalkwayE     m_kind = WalkwayE::PAVEMENT;      ///< what they walk on
    float        m_frac = 0.5f;                    ///< 0..1 across the walkway from its inner edge
    float        m_width = 3.0f;                   ///< the walkway's width there
    float        m_speed = 1.3f;                   ///< m/s
    float        m_phase = 0.0f;                   ///< the stride (rad)
    float        m_stride = 0.0f;                  ///< how far the limbs swing now (rad; 0: they do not)
    float        m_timer = 0.0f;                   ///< seconds left standing or waiting
    float        m_jump = 0.0f;                    ///< seconds left in a jump aside
    float        m_jumpDir = 0.0f;                 ///< which way across the walkway (+1 outwards, -1 inwards)
    bool         m_hurry = false;                  ///< hurrying across the road
    float        m_xTo = 0.0f;                     ///< where a crossing ends (lateral offset)
    float        m_edge = 0.0f;                    ///< the kerb of the road they cross
    float        m_liftKerb = 0.0f;                ///< the height of the pavement they left
    long         m_zebra = -1;                     ///< the last zebra crossing they thought of (its distance, rounded)
    uint8_t      m_ride = 0;                       ///< what they ride or pull (RideNone, RideBicycle, RideRickshaw, RideCart)
    uint32_t     m_id = 0;                         ///< their number
    Pose         m_pose;                           ///< knocked over: where they are, how the road lies there
    Vector3      m_vel{};                          ///< knocked over: how fast they fly
    float        m_angle = 0.0f;                   ///< knocked over: how far they have turned over
    float        m_angleTo = 0.0f;                 ///< and where they come to rest
    float        m_airTime = 0.0f;                 ///< seconds in the air
    double       m_groundY = 0.0f;                 ///< knocked over: the height of the ground they land on
};

/** @brief The people on foot near the player. */
class Pedestrians
{
public:
    /**
     * @brief Clears the street (a new run, a crossing).
     * @param[in] seed    the run's seed
     * @param[in] startS  where the player starts
     */
    void reset( uint64_t seed, double startS );

    /**
     * @brief Spawns, walks and meets the car.
     * @param[in]  dt     the step in seconds
     * @param[in]  track  the road
     * @param[in]  car    the player's car
     * @param[in]  mode   the setting (PedestriansE)
     * @param[in]  world  the day and the weather
     * @param[out] ev     what happened
     */
    void update( float dt, const Track &track, const PlayerCar &car, PedestriansE mode, const PedestrianWorld &world,
                 PedestrianEvents &ev );

    /**
     * @brief Spawns the people of the cells (segments) of a stretch.
     * @param[in] track  the road
     * @param[in] from   from here (distance)
     * @param[in] to     to here
     * @param[in] world  the day and the weather
     * @return the distance up to which the cells have had their people (less than to in a storm or at the cap)
     */
    double spawn( const Track &track, double from, double to, const PedestrianWorld &world );

    /**
     * @brief Puts one person somewhere (the spawner's way in; a test places people by hand).
     * @param[in] track  the road
     * @param[in] s      where along the road
     * @param[in] side   the pavement or verge
     * @param[in] frac   0..1 across it
     * @param[in] state  what they do
     * @param[in] seed   their number
     * @param[in] world  the day and the weather
     * @param[in] ride   what they ride or pull (RideNone: nothing)
     * @return the new walker, or nullptr if there is no walkway there
     */
    Walker *add( const Track &track, double s, int side, float frac, WalkerStateE state, uint64_t seed,
                 const PedestrianWorld &world, uint8_t ride = 0 );

    /**
     * @brief How far ahead the nearest person on the road is (for the autopilot and the assists).
     * @param[in] s      the car's distance
     * @param[in] x      its lateral offset
     * @param[in] reach  look this far (m)
     * @return metres to them (centre to centre), or 1e9 if nobody is in the way
     */
    double onRoadAhead( double s, float x, double reach ) const;

    WalkwayMap          m_ways;       ///< where people may walk
    std::vector<Walker> m_walkers;    ///< the people
    int                 m_spawned = 0;   ///< how many have come into being (a test counts them)

private:
    /**
     * @brief Two or three pupils on their way, in their school's clothes, satchels on their backs. They stay on the
     *        pavement: children never set foot on a street.
     * @param[in] track   the road
     * @param[in] s       where
     * @param[in] side    which pavement
     * @param[in] seed    their number
     * @param[in] school  what they wear
     * @param[in] world   the day and the weather
     */
    void addPupils( const Track &track, double s, int side, uint64_t seed, const SchoolLine &school,
                    const PedestrianWorld &world );

    /**
     * @brief Whether the car is a danger to someone standing on the road at a distance.
     * @param[in] car  the car
     * @param[in] s    where they are
     * @return true if it is
     */
    bool carThreat( const PlayerCar &car, double s ) const;

    /**
     * @brief Whether the car is so near a zebra crossing that nobody sets out across it, whatever its speed.
     * @param[in] car  the car
     * @param[in] s    where the crossing is
     * @return true from 15 m before the crossing to 6 m beyond it
     */
    bool crossBlocked( const PlayerCar &car, double s ) const;

    /**
     * @brief Puts a walker on his walkway (lateral offset and height from where he is).
     * @param[in,out] p  the walker
     * @return false if there is no walkway there
     */
    bool onWay( Walker &p ) const;

    /**
     * @brief Moves one walker.
     * @param[in,out] p      the walker
     * @param[in]     dt     the step
     * @param[in]     track  the road
     * @param[in]     car    the car
     * @param[in]     mode   the setting
     * @param[out]    ev     what happened
     */
    void step( Walker &p, float dt, const Track &track, const PlayerCar &car, PedestriansE mode, PedestrianEvents &ev );

    /**
     * @brief Knocks a walker over.
     * @param[in,out] p      the walker
     * @param[in]     track  the road
     * @param[in]     car    the car that hit
     */
    void knock( Walker &p, const Track &track, const PlayerCar &car );

    uint64_t m_seed = 1;            ///< the run's seed
    double   m_filledTo = 0.0;      ///< cells before this distance have had their people
    double   m_lastS = 0.0;         ///< the car's distance last update
    uint32_t m_nextId = 1;          ///< the next walker's number
    Rng      m_rng;                 ///< what happens on the way
};

}   // namespace sunstreak
