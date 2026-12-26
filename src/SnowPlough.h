/**
 * @file SnowPlough.h
 * @brief A working snow plough and the lane it leaves behind: dark wet asphalt with a low ridge of snow at its edge.
 * @author Rene Weller
 */
#pragma once

#include "MathUtil.h"

#include <raylib.h>

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace sunstreak
{

class Track;

constexpr double ClearedLength = 450.0;   ///< how far behind its blade a plough's lane is clear (m)
constexpr double ClearedFade = 90.0;      ///< the far end of it, where the snow has closed in again (m)
constexpr float  ClearedGrip = 0.88f;     ///< the grip there: a wet road's, not slush's

/** @brief A lane a plough has cleared. */
struct ClearedStrip
{
    uint32_t m_id = 0;             ///< the plough's (TrafficCar::m_strip)
    double   m_blade = 0.0;        ///< where the blade is: the strip begins there
    double   m_far = 0.0;          ///< where the snow lies again (behind the blade, so above it for one coming the other way)
    int      m_lane = 0;           ///< the lane
    float    m_throw = 1.0f;       ///< to which side the blade throws: +1 the positive x
    bool     m_live = true;        ///< the plough still works on it
};

/**
 * @brief How much of a strip is clear at a distance: 1 near the blade, fading out at the far end, 0 outside it.
 * @param[in] strip  the strip
 * @param[in] s      the distance
 * @return 0..1
 */
float clearedShare( const ClearedStrip &strip, double s );

/**
 * @brief How much of the road is clear where something drives. (Nowhere in a tunnel, where no snow lies.)
 * @param[in] strips  the strips
 * @param[in] track   the road
 * @param[in] s       the distance
 * @param[in] x       the lateral offset
 * @return 0..1
 */
float clearedAt( const std::vector<ClearedStrip> &strips, const Track &track, double s, float x );

/** @brief Takes one quad of the road: its corners in the world, its colour. */
using RoadQuad = std::function<void( const Vec3d &, const Vec3d &, const Vec3d &, const Vec3d &, Color )>;

/**
 * @brief Draws the cleared lanes just over the road: wet asphalt, a few white streaks, the ridge of snow at the edge.
 * @param[in] strips  the strips
 * @param[in] track   the road
 * @param[in] eyeS    how far along the road it is
 * @param[in] snow    0..1 how much snow lies on the road
 * @param[in] light   0..1 how bright the day is (these are not lit by the scene)
 * @param[in] quad    takes the quads
 */
void drawCleared( const std::vector<ClearedStrip> &strips, const Track &track, double eyeS, float snow,
                  float light, const RoadQuad &quad );

/**
 * @brief Whether a shape of the data is a snow plough.
 * @param[in] name  its name
 * @return true for the CU_PLOUGH_ shapes
 */
bool ploughShape( const std::string &name );

}   // namespace sunstreak
