/**
 * @file RoutePlan.h
 * @brief A journey of one's own: the way from one place of the world tour to another, as a chain of places. No graphics.
 * @author Rene Weller
 */
#pragma once

#include "Biome.h"

#include <cstdint>
#include <string>
#include <vector>

namespace sunstreak
{

/** @brief What kind of way the planner looks for. */
enum class PlanStyleE : uint8_t
{
    DIRECT,      ///< the shortest
    SCENIC,      ///< a detour of up to about 60 % by the remarkable places
    LEGENDARY,   ///< by way of the legendary roads near the corridor
    COUNT        ///< number of styles
};

/** @brief A planned journey. */
struct RoutePlan
{
    std::vector<BiomeE> m_places;          ///< the places, start first, destination last (no sea stages)
    double              m_km = 0.0;        ///< the way from place to place on the globe
    int                 m_seas = 0;        ///< crossings between landmasses
    int                 m_countries = 0;   ///< different countries on the way
    int                 m_legends = 0;     ///< legendary roads among the places
    int                 m_parks = 0;       ///< national parks among them
};

/**
 * @brief Plans a journey between any two places of the map.
 * @param[in] from    the start
 * @param[in] to      the destination
 * @param[in] style   what kind of way
 * @param[in] stages  thin the chain to so many places (0: as many as it takes)
 * @return the journey: no place twice, the same for the same arguments (empty if either place is not on the map)
 */
RoutePlan planRoute( BiomeE from, BiomeE to, PlanStyleE style, int stages );

/**
 * @brief The stages a journey is driven in: its places, with the sea's own stage between two landmasses (a glass tunnel,
 *        a ferry or a car train, as seaCrossing() says).
 * @param[in] plan  the journey
 * @return a place per stage
 */
std::vector<BiomeE> planStages( const RoutePlan &plan );

/**
 * @brief The distance between two places of the map on the globe.
 * @param[in] a  one
 * @param[in] b  the other
 * @return kilometres (0 if either is off the map)
 */
double placeDistance( BiomeE a, BiomeE b );

/**
 * @brief How much a place is worth seeing: parks, legendary roads, great mountains, coasts, famous towns, spectacles.
 * @param[in] place  the place
 * @return the score (0: nothing special)
 */
float placeRemarkable( BiomeE place );

/**
 * @brief The places one may choose as start or destination: the world tour's, in its order.
 * @return them
 */
const std::vector<BiomeE> &plannablePlaces();

}   // namespace sunstreak
