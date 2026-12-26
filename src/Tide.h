/**
 * @file Tide.h
 * @brief The tide over a causeway (the place word "tide") and the ice road's grip (the place word "ice"): how high the
 *        sea beside the road stands, by the clock in a free drive and by the distance where drives are compared.
 * @author Rene Weller
 */
#pragma once

namespace sunstreak
{

constexpr float  TideLow = -1.5f;        ///< the water at the stage's start, below the road (m): the flats lie dry
constexpr float  TideOver = 0.02f;       ///< from here on it runs over the road
constexpr float  TideHigh = 0.22f;       ///< and this high it gets (m)
constexpr float  TideStays = -0.3f;      ///< the highest where drives are compared: it never reaches the road
constexpr double TideRise = 45.0;        ///< seconds from the road's edge to the full depth
constexpr double TideDriver = 0.6;       ///< share of the top speed a normal drive keeps
constexpr double TideSlack = 1.06;       ///< and what the tide grants it on top
constexpr int    TidePoints = 3000;      ///< score for beating it
constexpr float  TideDrag = 0.12f;       ///< share of the speed the water takes a second (never below TideCrawl)
constexpr float  TideCrawl = 15.0f;      ///< below this speed (m/s) it holds the car back no more
constexpr float  IceGrip = 0.55f;        ///< share of the grip left on an ice road (a snowfall leaves about 0.7)

/**
 * @brief How long the tide leaves until it reaches the road.
 * @param[in] length    the stage's length (m)
 * @param[in] topSpeed  the vehicle's top speed (m/s)
 * @return seconds: what a normal drive needs, and a little
 */
double tideDue( double length, float topSpeed );

/**
 * @brief The water's height by the clock (a free drive).
 * @param[in] time  seconds since the stage began
 * @param[in] due   tideDue()
 * @return metres above the road (negative: below it)
 */
float tideByClock( double time, double due );

/**
 * @brief The water's height by the distance (races, codes, the daily challenge, replays): the same road for all, and it
 *        stays below it.
 * @param[in] share  how far through the stage, 0..1
 * @return metres above the road, never above TideStays
 */
float tideByDistance( double share );

/**
 * @brief How much of the oncoming traffic still sets out.
 * @param[in] level  the water's height
 * @return 1 all of it, 0 none
 */
float tideOncoming( float level );

/** @brief The tide of the stage being driven. */
struct TideRun
{
    int    m_stage = -1;        ///< which (-1: none)
    double m_time = 0.0;        ///< seconds of driving since it began
    double m_left = 0.0;        ///< seconds until the water is over the road
    float  m_level = TideLow;   ///< how high it stands over the road (m)
    bool   m_live = false;      ///< it goes by the clock
    bool   m_over = false;      ///< it has reached the road
};

}   // namespace sunstreak
