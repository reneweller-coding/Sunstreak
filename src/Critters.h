/**
 * @file Critters.h
 * @brief Birds that fly up and dogs that run along: small flocks of birds sit on the road, the shoulder and the verge ahead
 *        and take off, scattering to the sides and upward, when the car comes near; free dogs of the villages (World.h
 *        DogSpot, data/life.txt "strays") lie or stand beyond the shoulder, get up when the car passes close and slowly,
 *        run along beyond the shoulder for a few seconds and stop to look after it.
 *
 * Nothing here is solid: the birds are away before the car arrives (at any speed), the dogs never come inside the
 * shoulder's outer edge. The rules are pure functions (birdsTakeOff, birdPath, dogStep) that a test runs without a
 * window; Critters keeps the few flocks and dogs near the car (at most 4 flocks, 24 birds, 2 dogs running).
 *
 * @author Rene Weller
 */
#pragma once

#include "Car.h"
#include "MeshBuilder.h"
#include "Track.h"
#include "World.h"

#include <deque>
#include <set>
#include <vector>

namespace sunstreak
{

/** @brief What a bird of a flock on the ground is. */
enum class BirdKindE : uint8_t
{
    PIGEON,    ///< a pigeon (towns)
    SPARROW,   ///< a sparrow (open country)
    CROW,      ///< a crow (open country)
    GULL,      ///< a gull (at the sea)
};

/** @brief How a kind of bird looks. */
struct BirdLook
{
    Color m_color{};         ///< its colour
    float m_wing = 0.2f;     ///< a wing's length (m)
    float m_length = 0.3f;   ///< its body's length (m)
    int   m_least = 3;       ///< the fewest in a flock
    int   m_most = 8;        ///< the most
};

constexpr double BirdCell = 160.0;        ///< metres of road per chance of a flock
constexpr int    CritterFlocks = 4;       ///< flocks at once, on the ground or in the air
constexpr int    CritterBirds = 24;       ///< birds at once
constexpr int    CritterRunners = 2;      ///< dogs running at once
constexpr float  BirdHeight = 2.5f;       ///< metres the birds are up when the car reaches them, at least
constexpr float  DogWakeRange = 25.0f;    ///< metres within which a car wakes a dog
constexpr float  DogWakeMin = 4.0f;      ///< m/s below which a car (a standing one) does not wake a dog
constexpr float  DogWakeSpeed = 33.3f;    ///< m/s above which the car is too fast to wake a dog (120 km/h)
constexpr float  DogRunSpeed = 9.7f;      ///< m/s a dog runs at most (35 km/h)

/**
 * @brief How a kind of bird looks.
 * @param[in] kind  the kind
 * @return its look
 */
BirdLook birdLook( BirdKindE kind );

/**
 * @brief How far ahead of the car the birds take off: 35 m, sooner (up to 60 m) the faster it goes.
 * @param[in] speed  the car's speed (m/s)
 * @return metres
 */
float birdTakeOffRange( float speed );

/**
 * @brief Whether a flock on the ground takes off now.
 * @param[in] gap    metres along the road from the car to the flock (negative: the car is past it)
 * @param[in] speed  the car's speed (m/s)
 * @return true if it does
 */
bool birdsTakeOff( double gap, float speed );

/** @brief How one bird flies when it takes off. */
struct BirdFlight
{
    float m_delay = 0.0f;     ///< seconds after the flock starts until it leaves the ground
    float m_climb = 7.0f;     ///< m/s up at first
    float m_ceiling = 20.0f;  ///< the height it climbs towards (m)
    float m_forward = 3.0f;   ///< m/s along the road's direction (may be negative)
    float m_side = 7.0f;      ///< m/s across the road, signed: away from the road's middle
    float m_phase = 0.0f;     ///< where its wing beat starts (rad)
};

/**
 * @brief How a bird of a flock flies.
 * @param[in] seed  its number
 * @param[in] x     where it sat (lateral offset: it scatters away from the middle of the road)
 * @return its flight
 */
BirdFlight birdFlight( uint64_t seed, float x );

/** @brief Where a flying bird is, from where it sat. */
struct BirdPlace
{
    double m_along = 0.0;    ///< metres along the road
    float  m_across = 0.0f;  ///< metres across it (signed, added to where it sat)
    float  m_height = 0.0f;  ///< metres above the ground
};

/**
 * @brief Where a bird is a time after the flock took off.
 * @param[in] f  its flight
 * @param[in] t  seconds since the flock took off
 * @return the place
 */
BirdPlace birdPath( const BirdFlight &f, float t );

/** @brief One bird. */
struct Bird
{
    double     m_s = 0.0;           ///< where it sat along the road
    float      m_x = 0.0f;          ///< and across it
    BirdFlight m_flight;            ///< how it flies
    Vec3d      m_pos;               ///< where it is now (world)
    Vector3    m_dir{ 0.0f, 0.0f, 1.0f };   ///< the way it faces now (unit)
    float      m_flap = 0.0f;       ///< the wings' angle above level (rad)
    float      m_head = 0.0f;       ///< its head's bob (rad; on the ground)
    bool       m_up = false;        ///< in the air
};

/** @brief A flock of birds, on the ground or in the air. */
struct Flock
{
    long              m_cell = 0;                       ///< the stretch of road it belongs to
    BirdKindE         m_kind = BirdKindE::CROW;         ///< what it is
    double            m_s = 0.0;                        ///< where it sat along the road
    bool              m_flying = false;                 ///< it has taken off
    float             m_t = 0.0f;                       ///< seconds since it took off
    std::vector<Bird> m_birds;                          ///< the birds
};

/** @brief What a free dog is doing. */
enum class DogStateE : uint8_t
{
    REST,   ///< lying or standing where it was
    RUN,    ///< running along beyond the shoulder
    LOOK,   ///< standing, looking after the car
};

/** @brief One free dog. */
struct Dog
{
    DogSpot    m_spot;                     ///< where it was
    long       m_chunk = 0;                ///< the chunk it belongs to
    DogStateE  m_state = DogStateE::REST;  ///< what it does
    double     m_s = 0.0;                  ///< along the road
    float      m_x = 0.0f;                 ///< lateral offset (signed)
    float      m_yaw = 0.0f;               ///< facing against the road (rad, positive right)
    float      m_speed = 0.0f;             ///< m/s along the road
    float      m_runFor = 4.0f;            ///< seconds it runs
    float      m_timer = 0.0f;             ///< seconds in this state
    float      m_phase = 0.0f;             ///< its stride (rad)
    float      m_stride = 0.0f;            ///< how far its legs swing now (rad)
    bool       m_stands = false;           ///< on its feet
    bool       m_done = false;             ///< it has run: it does not run again
};

/**
 * @brief Whether a car wakes a dog.
 * @param[in] along  metres along the road between them
 * @param[in] across metres across it
 * @param[in] speed  the car's speed (m/s)
 * @return true if it passes within 25 m at over 4 m/s and under 120 km/h
 */
bool dogWakes( double along, float across, float speed );

/**
 * @brief Moves a dog one step: it wakes, runs along beyond the shoulder, stops and looks after the car.
 * @param[in,out] d      the dog
 * @param[in]     dt     the step in seconds
 * @param[in]     carS   the car's distance
 * @param[in]     carX   its lateral offset
 * @param[in]     speed  its speed (m/s)
 * @param[in]     may    whether another dog may start to run (fewer than two do)
 */
void dogStep( Dog &d, float dt, double carS, float carX, float speed, bool may );

/**
 * @brief A dog's body in two halves (the front and the rear each swing their legs about their own hips), or lying.
 * @param[in] coat  the coat's colour
 * @param[in] part  0 lying (the whole dog), 1 the front standing (origin at the front legs), 2 the rear (origin at the hind legs)
 * @return the model, facing +z, its feet on y = 0
 */
MeshBuilder dogPart( Color coat, int part );

/** @brief The day and the weather for the creatures. */
struct CritterWorld
{
    float m_dark = 0.0f;     ///< 0 day .. 1 night
    float m_rain = 0.0f;     ///< 0..1 rain
    bool  m_storm = false;   ///< a storm
    bool  m_sand = false;    ///< a sandstorm
    bool  m_dogs = true;     ///< the setting PEDESTRIANS is not OFF
};

/** @brief The flocks and the free dogs near the car. */
class Critters
{
public:
    /**
     * @brief Clears everything (a new run).
     * @param[in] seed    the run's seed
     * @param[in] startS  where the player starts
     */
    void reset( uint64_t seed, double startS );

    /**
     * @brief Takes the dogs of the chunks the world holds, forgets those of chunks that are gone.
     * @param[in] chunks  the world's chunks
     */
    void sync( const std::deque<Chunk> &chunks );

    /**
     * @brief Adds the dogs of one chunk (a test places them by hand).
     * @param[in] index  the chunk's number
     * @param[in] spots  its dog spots
     */
    void add( long index, const std::vector<DogSpot> &spots );

    /**
     * @brief Moves flocks and dogs, starts new flocks ahead, takes off and wakes.
     * @param[in] dt     the step in seconds
     * @param[in] track  the road
     * @param[in] car    the player's car
     * @param[in] world  the day and the weather
     */
    void update( float dt, const Track &track, const PlayerCar &car, const CritterWorld &world );

    std::vector<Flock> m_flocks;   ///< the flocks
    std::vector<Dog>   m_dogs;     ///< the dogs
    int                m_spawned = 0;   ///< flocks that have come into being (a test counts them)

private:
    /**
     * @brief Puts a flock on the road ahead if the stretch of road has one and the caps allow.
     * @param[in] track  the road
     * @param[in] cell   the stretch's number
     * @param[in] world  the day and the weather
     */
    void spawn( const Track &track, long cell, const CritterWorld &world );

    uint64_t        m_seed = 1;       ///< the run's seed
    double          m_time = 0.0;     ///< seconds (the wings' beat)
    std::set<long>  m_seen;           ///< the stretches that have been looked at
    std::set<long>  m_chunks;         ///< the chunks whose dogs are taken
};

}   // namespace sunstreak
