/**
 * @file PlannerScreen.h
 * @brief What the planner's screens and a planned journey under way keep (Game's members are in GamePlanner.cpp).
 * @author Rene Weller
 */
#pragma once

#include "RouteCode.h"

#include <raylib.h>

#include <array>
#include <string>
#include <vector>

namespace sunstreak
{

/** @brief The pages of the planner. */
enum class PlannerPageE
{
    HOME,     ///< continue, new, surprise, the kept ones, a code
    MINE,     ///< the last journeys
    MAP,      ///< picking the start or the destination on the map
    LIST,     ///< picking it by country and place
    ROUTES,   ///< the three proposals
};

/** @brief The planner's screens and the journey driven. */
struct PlannerScreen
{
    PlannerPageE m_page = PlannerPageE::HOME;   ///< the page shown
    int          m_index = 0;                   ///< the line picked (HOME, MINE)
    bool         m_goalNext = false;            ///< the map picks the destination now, not the start
    RouteRequest m_request;                     ///< what is being planned
    std::array<RoutePlan, static_cast<size_t>( PlanStyleE::COUNT )> m_plans;   ///< the proposals
    // The map's view.
    float   m_lon = 10.0f;     ///< its middle
    float   m_lat = 40.0f;     ///< (north)
    float   m_zoom = 1.0f;     ///< 1: the whole world
    Vector2 m_cursor{};        ///< the cursor (longitude, latitude)
    BiomeE  m_snap{};          ///< the place nearest to it
    // The lists.
    std::string m_country;          ///< the country opened (empty: the countries)
    int         m_listIndex = 0;    ///< the line picked
    Texture2D   m_map{};            ///< the painted world (freed on leaving)
    bool        m_codeFresh = false;      ///< the code screen: nothing typed yet
    bool        m_codeFromPlanner = false;   ///< it goes back here, not to the Track Lab
    // The journey under way.
    bool         m_driving = false;   ///< a planned journey is driven (with ModeE::RALLY)
    RouteRequest m_driven;            ///< which
    RoutePlan    m_way;               ///< its places
    std::string  m_code;              ///< its code
    int          m_passed = 0;        ///< places reached so far
    double       m_best = 0.0;        ///< its best time before this drive
    float        m_surprise = 0.0f;   ///< counts the SURPRISE ME draws
};

}   // namespace sunstreak
