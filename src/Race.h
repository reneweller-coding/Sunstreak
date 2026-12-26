/**
 * @file Race.h
 * @brief The championship: rival drivers, a race from the grid to the finish, points and standings.
 *
 * Like Lotus III's races the player starts at the back of a grid of twelve. The rivals drive in road coordinates,
 * brake for bends by the same physics as the player, slipstream, change lanes to pass and are held together by a
 * gentle rubber band. Five rounds, points 10-8-6-5-4-3-2-1; a finish outside the top eight does not qualify.
 *
 * @author Rene Weller
 */
#pragma once

#include "Car.h"
#include "Crash.h"
#include "Rng.h"
#include "Track.h"

#include <array>
#include <string>
#include <vector>

namespace sunstreak
{

constexpr int RivalCount = 11;    ///< rivals on the grid (twelve cars with the player)
constexpr int RoundCount = 5;     ///< races in a championship
constexpr int QualifyPlace = 8;   ///< the worst place that qualifies for the next round

/** @brief A way of driving that one notices (the league's rivals; the short championship's drivers have none). */
enum class TraitE : uint8_t
{
    NONE,           ///< nothing special
    RAIN,           ///< loses far less where the road is wet or snowed on
    SLIPSTREAM,     ///< sits in the tow and pulls out late
    LATE_BRAKER,    ///< fast into the bends, slow out of them
    ROCKET,         ///< away at once from the grid
    STEADY,         ///< never makes a mistake
    DEFENDER,       ///< takes the player's line once
    NIGHT_OWL,      ///< faster at night
    GOAT,           ///< faster where the road climbs, and on passes
    HOTHEAD,        ///< faster, and errs far more often
    COUNT           ///< number of traits
};

/** @brief What a race is driven in, as far as the rivals notice it. All defaults: the short championship's rules. */
struct RaceConditions
{
    float m_grip = 1.0f;         ///< what the weather leaves of the tyres (the player's own factor)
    bool  m_night = false;       ///< after dark
    bool  m_mountain = false;    ///< a pass
};

/** @brief A rival driver and the car on the track. */
struct Rival
{
    int    m_driver = 0;         ///< index into the championship's drivers
    double m_s = 0;              ///< distance along the road
    float  m_x = 0;              ///< lateral offset
    float  m_speed = 0;          ///< m/s
    float  m_vx = 0;             ///< lateral speed
    float  m_shove = 0;          ///< sideways speed from a collision, which its tyres soon stop
    float  m_yaw = 0;            ///< drawn yaw
    int    m_lane = 0;           ///< target lane
    float  m_launch = 0;         ///< reaction at the start (s)
    bool   m_finished = false;   ///< crossed the line
    float  m_finishTime = 0;     ///< race time at the line
    float  m_hitTimer = 0;       ///< wobble after contact
    bool   m_braking = false;    ///< slowing hard (its brake lights)
    float  m_err = 0;            ///< seconds left of a mistake
    int    m_errors = 0;         ///< mistakes made in this race
    float  m_slowExit = 0;       ///< seconds left of a late braker's poor exit
    bool   m_defended = false;   ///< has taken the player's line already
    float  m_hold = 0;           ///< seconds it holds that line, whatever is ahead
    float  m_sectorAt = -1;      ///< race time at the start of the final sector
};

/** @brief A driver of the championship. */
struct Driver
{
    std::string m_name;           ///< e.g. "K. VOSS"
    int         m_car = 0;        ///< car model
    int         m_paint = 0;      ///< paint
    float       m_skill = 1.0f;   ///< pace factor
    int         m_points = 0;     ///< championship points
    TraitE      m_trait = TraitE::NONE;   ///< how it drives
    float       m_mistake = 0.0f;         ///< mistakes per second (0: none)
};

/** @brief One line of a race result. */
struct ResultLine
{
    int   m_driver = -1;   ///< -1 the player, else a driver
    float m_time = 0;      ///< finish time (s), or a projection for those still running
    int   m_points = 0;    ///< points scored
};

constexpr double FinalSector = 2000.0;   ///< the last metres timed for the league's extra point

/** @brief What happened between the player and the rivals this step. */
struct RaceEvents
{
    float m_hit = 0.0f;         ///< contact strength
    std::vector<CrashEvent> m_crashes;   ///< the collisions of this step, for what one sees
    float m_whoosh = 0.0f;      ///< a rival rushing past
    float m_whooshPan = 0.0f;   ///< its side
    int   m_passed = 0;         ///< rivals the player passed (net)
};

/** @brief A championship and its current race. */
class Race
{
public:
    /**
     * @brief Starts a championship: drivers, their cars and skills.
     * @param[in] seed  the championship's seed
     */
    void newChampionship( uint64_t seed );

    /**
     * @brief The track parameters of a round.
     * @param[in] round  0..RoundCount-1
     * @return length, biome and start line of that race
     */
    TrackParams roundParams( int round ) const;

    /**
     * @brief The seed of a round's track.
     * @param[in] round  0..RoundCount-1
     * @return the seed
     */
    uint64_t roundSeed( int round ) const;

    /**
     * @brief Puts the field on the grid, the player at the back.
     * @param[in]     track   the race's track
     * @param[in,out] player  the player's car (placed)
     * @param[in]     pace    rivals' pace factor (difficulty)
     */
    void grid( const Track &track, PlayerCar &player, float pace );

    /**
     * @brief Advances the rivals and handles contact with the player.
     * @param[in]     dt       seconds
     * @param[in]     raceTime seconds since the start
     * @param[in]     track    the road
     * @param[in,out] player   the player's car
     * @param[out]    ev       events (accumulated)
     * @param[in]     started  the lights went green
     * @param[in,out] second   the second player's car (two players), or nullptr
     * @param[out]    secondEv what happened to it
     */
    void update( float dt, float raceTime, const Track &track, PlayerCar &player, RaceEvents &ev, bool started,
                 PlayerCar *second = nullptr, RaceEvents *secondEv = nullptr );

    /**
     * @brief The player's place now.
     * @param[in] player  the player's car
     * @return 1..RivalCount+1
     */
    int position( const PlayerCar &player ) const;

    /**
     * @brief Closes the race: the order, the points (added to the drivers and the player).
     * @param[in] playerTime  the player's finish time
     * @return the result, winner first
     */
    std::vector<ResultLine> finish( float playerTime );

    /**
     * @brief The championship table.
     * @return driver indices (-1 the player) with points, leader first
     */
    std::vector<std::pair<int, int>> standings() const;

    /**
     * @brief Who drove the final sector fastest.
     * @param[in] lines  the result of finish()
     * @return a driver index, -1 the player, -2 nobody
     */
    int fastestSector( const std::vector<ResultLine> &lines ) const;

    std::vector<Rival>             m_rivals;             ///< the field
    std::array<Driver, RivalCount> m_drivers{};          ///< the championship's drivers
    int                            m_playerPoints = 0;   ///< the player's points
    int                            m_round = 0;          ///< current round
    uint64_t                       m_seed = 1;           ///< championship seed
    double                         m_finishS = 0.0;      ///< the finish line of the current race
    RaceConditions                 m_cond;               ///< weather and dark (league races)
    int                            m_playerSlot = RivalCount;   ///< the player's place on the grid (0 the front)
    bool  m_equalMachines = false;   ///< the rivals' machines go as the player's does (motorcycle league)
    bool  m_solo = false;            ///< no player on the road (simulated races)
    float m_playerSectorAt = -1.0f;  ///< race time when the player began the final sector

private:
    /**
     * @brief The speed a rival may carry into the bends ahead.
     * @param[in] track  the road
     * @param[in] r      the rival
     * @param[in] spec   what it can do
     * @return m/s
     */
    float cornerSpeed( const Track &track, const Rival &r, const CarSpec &spec ) const;

    float m_pace = 1.0f;   ///< difficulty factor
    float m_field = 1.0f;  ///< the field holds back for a slower motorcycle
    Rng   m_rng;           ///< lane choices and launches
    Rng   m_errRng;        ///< mistakes (apart, so that races without them run as they always did)
};

/**
 * @brief Points for a place.
 * @param[in] place  1..12
 * @return 10, 8, 6, 5, 4, 3, 2, 1 or 0
 */
int pointsFor( int place );

}   // namespace sunstreak
