/**
 * @file Peaks.h
 * @brief The famous mountains of a place on its horizon: their outlines, where they stand and how clearly they are seen.
 *
 * A landmark beside the road is seen for a few seconds; the mountain that rules a whole country belongs on the horizon
 * all stage long. The sky shader draws it (Shaders.h) from the knots of its outline; the data are the "peak" steps of
 * data/places (data/README.txt).
 *
 * @author Rene Weller
 */
#pragma once

#include "Biome.h"

#include <array>
#include <string_view>

namespace sunstreak
{

class Track;

constexpr size_t PeakKnotCount = 16;   ///< points of an outline (the shader's array)

/** @brief An outline: x from -1 to 1 across the foot, y from 0 to 1 up; straight lines between the points. */
using PeakKnots = std::array<Vector2, PeakKnotCount>;

/**
 * @brief A shape by its name in the data files.
 * @param[in] name  e.g. "cone"
 * @return the shape, or NONE
 */
PeakShapeE peakShape( std::string_view name );

/**
 * @brief Whether a mountain's numbers lie within their ranges.
 * @param[in] peak  the mountain
 * @return true if they do
 */
bool peakFits( const HorizonPeak &peak );

/**
 * @brief The outline of a shape, padded with its last point.
 * @param[in] shape  the shape
 * @return its knots
 */
const PeakKnots &peakKnots( PeakShapeE shape );

/**
 * @brief Where a mountain stands in the sky.
 * @param[in] heading  the direction the stage's road takes on the whole (yaw, positive turned right)
 * @param[in] offset   degrees to the right of it
 * @return the azimuth as the sky shader counts it, atan(x, z)
 */
float peakAzimuth( float heading, float offset );

/**
 * @brief How clearly a mountain is seen: fog, falling snow, rain and dirty air hide it.
 * @param[in] env   light and air
 * @param[in] smog  0..1 dirty air
 * @return 0..1
 */
float peakShow( const Environment &env, float smog );

/**
 * @brief Sets the mountain on the horizon at a distance: it sinks with the share of the place left behind and rises
 *        with the next one's.
 * @param[in,out] env    light and air, weather included
 * @param[in]     track  the road
 * @param[in]     s      the distance
 * @param[in]     smog   0..1 dirty air
 */
void placePeak( Environment &env, Track &track, double s, float smog );

}   // namespace sunstreak
