/**
 * @file Park.h
 * @brief What makes a place a national park ("park KIND", data/README.txt): where its gate stands, where the lay-bys of
 *        its viewpoints are, and the groups of animals that move about beside its road ("roam").
 *
 * The gate and the viewpoints are baked into the world (World.cpp); where they are follows from the track alone, so the
 * same seed gives the same park. The roaming animals live at run time near the car: at most RoamGroups groups and
 * RoamAnimals animals, always beyond the shoulder.
 *
 * @author Rene Weller
 */
#pragma once

#include "Biome.h"
#include "Track.h"

#include <cstdint>
#include <set>
#include <vector>

namespace sunstreak
{

constexpr long  ParkGateAt = 24;          ///< segments into the stage where the gate is looked for first
constexpr long  ParkViewCell = 150;       ///< segments of road per viewpoint
constexpr long  ParkViewJitter = 30;      ///< by how much it moves within its stretch: 600 to 900 m between two
constexpr long  ParkViewSegs = 6;         ///< segments the lay-by is long
constexpr float ParkViewDepth = 11.5f;    ///< metres the lay-by reaches beyond the shoulder
constexpr float ParkViewFirst = 5.0f;     ///< nothing of a viewpoint that stands is nearer to the shoulder than this

constexpr int    RoamGroups = 3;          ///< groups of animals at once
constexpr int    RoamAnimals = 40;        ///< animals at once
constexpr double RoamCell = 300.0;        ///< metres of road per chance of a group
constexpr double RoamAhead = 620.0;       ///< how far ahead of the car groups come into being
constexpr double RoamBehind = 60.0;       ///< and how far behind they are forgotten
constexpr float  RoamLeast = 6.0f;        ///< no animal comes nearer to the shoulder than this, whatever its line says

/** @brief One viewpoint of a park. */
struct ParkView
{
    long     m_from = 0;    ///< the first segment of its lay-by
    int      m_side = 1;    ///< -1 left, 1 right: where the view is
    uint64_t m_hash = 0;    ///< what varies
};

/**
 * @brief The segment a park's gate stands at: the first from ParkGateAt into the stage with a plain stretch of road
 *        round it.
 * @param[in] track  the road (generated past it)
 * @param[in] stage  the stage
 * @return the segment, or -1 (no park, or no room)
 */
long parkGate( const Track &track, int stage );

/**
 * @brief The viewpoint whose lay-by a segment belongs to.
 * @param[in]  track    the road (generated past it)
 * @param[in]  segment  the segment
 * @param[out] out      the viewpoint
 * @return true if there is one there
 */
bool parkViewAt( const Track &track, long segment, ParkView &out );

/**
 * @brief The share of the stretches of a park that have a group of animals.
 * @param[in] kind  the park
 * @return 0..1
 */
float parkRoamChance( ParkE kind );

/** @brief One roaming animal. */
struct Roamer
{
    double m_s = 0.0;          ///< along the road
    float  m_x = 0.0f;         ///< lateral offset (signed)
    float  m_lift = 0.0f;      ///< the ground there above the road's middle (m)
    float  m_yaw = 0.0f;       ///< where it heads, against the road (rad, positive right)
    float  m_speed = 0.0f;     ///< m/s
    float  m_phase = 0.0f;     ///< its stride (rad)
    float  m_stride = 0.0f;    ///< how far its legs swing now (rad)
    float  m_timer = 0.0f;     ///< seconds until it does something else
    float  m_scale = 1.0f;     ///< its size (the young are small)
    bool   m_moving = false;   ///< on the move (else it stands, a grazer with its head down)
};

/** @brief A group of roaming animals. */
struct RoamGroup
{
    long                m_cell = 0;                  ///< the stretch of road it belongs to
    const char         *m_species = "";              ///< data/animals.txt
    GaitE               m_gait = GaitE::WALK;        ///< how they move
    int                 m_side = 1;                  ///< -1 left, 1 right
    float               m_nearest = 15.0f;           ///< metres beyond the shoulder they keep to
    float               m_farthest = 60.0f;          ///< and at most
    float               m_heading = 0.0f;            ///< the way the group goes (rad against the road)
    std::vector<Roamer> m_animals;                   ///< the animals
};

/** @brief The roaming animals near the car. */
class Roamers
{
public:
    /**
     * @brief Clears everything (a new run).
     * @param[in] seed    the run's seed
     * @param[in] startS  where the player starts
     */
    void reset( uint64_t seed, double startS );

    /**
     * @brief Brings new groups into being ahead, moves them all and forgets those left behind.
     * @param[in] dt     the step in seconds
     * @param[in] track  the road (generated RoamAhead past the car)
     * @param[in] carS   where the car is
     */
    void update( float dt, const Track &track, double carS );

    /**
     * @brief How many animals there are.
     * @return the count
     */
    int count() const;

    std::vector<RoamGroup> m_groups;   ///< the groups

private:
    /**
     * @brief A group for a stretch of road, if the park there has one.
     * @param[in] track  the road
     * @param[in] cell   the stretch
     */
    void spawn( const Track &track, long cell );

    uint64_t       m_seed = 1;   ///< the run's seed
    std::set<long> m_seen;       ///< the stretches that have been looked at
};

}   // namespace sunstreak
