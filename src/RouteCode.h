/**
 * @file RouteCode.h
 * @brief The short code of a planned journey, to pass it on: the two places by a hash of their IDs, the style and the
 *        length, with a check.
 * @author Rene Weller
 */
#pragma once

#include "RoutePlan.h"

#include <cstdint>
#include <string>

namespace sunstreak
{

constexpr int RouteLengths[] = { 0, 5, 8, 12, 20 };   ///< the lengths one may choose (0: all stages)
constexpr int RouteLengthCount = 5;                   ///< how many
constexpr int RouteCodeSymbols = 14;                  ///< a journey's code is so long, unlike any track's

/** @brief What a journey is asked for. */
struct RouteRequest
{
    BiomeE     m_from = BiomeE::MEADOW;         ///< the start
    BiomeE     m_to = BiomeE::MEADOW;           ///< the destination
    PlanStyleE m_style = PlanStyleE::DIRECT;    ///< what kind of way
    int        m_stages = 0;                    ///< one of RouteLengths
};

/** @brief What reading a code came to. */
enum class RouteCodeE
{
    NOT_A_CODE,      ///< not a journey's code (perhaps a track's)
    OK,              ///< read
    UNKNOWN_PLACE,   ///< a journey's code, but a place this game does not have
};

/**
 * @brief The number a place has in codes: of its ID, so that it stays as the list of places grows.
 * @param[in] place  the place
 * @return 28 bits
 */
uint32_t placeHash( BiomeE place );

/**
 * @brief A journey as a code.
 * @param[in] request  the journey
 * @return "XXXX-XXXXX-XXXXX"
 */
std::string encodeRoute( const RouteRequest &request );

/**
 * @brief Reads a journey's code (dashes, spaces and case ignored; O, I and L read as 0, 1, 1).
 * @param[in]  code     the text
 * @param[out] request  the journey, if OK
 * @return what came of it
 */
RouteCodeE decodeRoute( const std::string &code, RouteRequest &request );

}   // namespace sunstreak
