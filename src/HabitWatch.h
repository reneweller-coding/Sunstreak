/**
 * @file HabitWatch.h
 * @brief What moves of the roads' habits (RoadHabits.h) while driving: the opening bridge with its lamps, bell and boat,
 *        and the points for flying over a village's bumps.
 * @author Rene Weller
 */
#pragma once

#include "Car.h"
#include "Models.h"
#include "Renderer.h"
#include "RoadHabits.h"
#include "Traffic.h"

#include <map>
#include <vector>

namespace sunstreak
{

/** @brief The habits' moving part, one per game. */
class HabitWatch
{
public:
    /** @brief What happened in a frame. */
    struct Events
    {
        bool m_bell = false;    ///< the bridge's bell strikes
        float m_near = 0.0f;    ///< 0..1 how near the bridge is (the bell's loudness)
    };

    /** @brief Forgets the drive so far (a new track). */
    void reset();

    /**
     * @brief Follows the bumps the car hops over (once a step).
     * @param[in] car  the car
     * @return true when it has flown cleanly over all of a village's
     */
    bool jumped( const PlayerCar &car );

    /**
     * @brief Moves the bridge and tells the traffic about it.
     * @param[in]     track    the road
     * @param[in]     car      the player's car
     * @param[in,out] traffic  the traffic (it waits at an open bridge)
     * @param[in]     dt       seconds
     * @return what to sound
     */
    Events update( const Track &track, const PlayerCar &car, Traffic &traffic, float dt );

    /**
     * @brief Adds the bridge, its lamps and the boat to a frame.
     * @param[in]     track   the road
     * @param[in]     models  the boats come from here
     * @param[in]     time    seconds, for the lamps' flashing
     * @param[in,out] out     the frame's lone models
     */
    void draw( const Track &track, const Models &models, float time, std::vector<ScenePiece> &out );

    /**
     * @brief How far the bridge stands open.
     * @return 0 down .. 1 fully up
     */
    float open() const { return m_open; }

private:
    /**
     * @brief A mesh of a bridge's part, built when first wanted.
     * @param[in] style  the bridge
     * @param[in] part   which part
     * @param[in] half   half the deck's width
     * @return it
     */
    const Mesh &part( DrawE style, int part, float half );

    Drawbridge           m_bridge;                ///< the bridge near the car
    bool                 m_has = false;           ///< there is one
    float                m_open = 0.0f;           ///< 0 down .. 1 up
    float                m_openFor = 0.0f;        ///< seconds since it began to open behind the car
    float                m_bellIn = 0.0f;         ///< seconds to the next stroke of the bell
    bool                 m_warning = false;       ///< its lamps flash
    long                 m_entry = -1;            ///< the segment of the entrance bump last flown over
    bool                 m_pending = false;       ///< the village's last bump flown: points on a clean landing
    std::map<int, Mesh>  m_meshes;                ///< the parts built
    Mesh                 m_boat{};                ///< the boat on the canal
};

}   // namespace sunstreak
