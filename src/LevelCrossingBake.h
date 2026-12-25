/**
 * @file LevelCrossingBake.h
 * @brief What a level crossing (LevelCrossing.h) looks like: the track with its deck and the mounds it comes out of,
 *        posts, lamps, huts and advance signs as the world's chunks build them, and the barrier arms and lamps that move.
 * @author Rene Weller
 */
#pragma once

#include "LevelCrossing.h"
#include "MeshBuilder.h"
#include "Season.h"
#include "World.h"

#include <vector>

namespace sunstreak
{

/** @brief What a crossing is built with. */
struct GateBakeSite
{
    const Track           *m_track = nullptr;       ///< the road
    const LevelCrossing   *m_crossing = nullptr;    ///< the crossing
    Vec3d                  m_origin;                ///< the chunk's origin
    MeshBuilder           *m_props = nullptr;       ///< what is seen from far
    MeshBuilder           *m_near = nullptr;        ///< what only up close (sleepers)
    std::vector<Collider> *m_colliders = nullptr;   ///< the posts and the hut
    Color                  m_green = {};            ///< the land's colour, for the mounds
};

/**
 * @brief Builds a crossing with its track and signs.
 * @param[in] site  where and what
 */
void bakeLevelCrossing( const GateBakeSite &site );

/**
 * @brief Where the red lamps of a crossing are: two at either end, the pair of one end side by side.
 * @param[in] track  the road
 * @param[in] c      the crossing
 * @return world positions, none for a kind without lamps
 */
std::vector<Vec3d> gateLamps( const Track &track, const LevelCrossing &c );

/**
 * @brief The mesh of a barrier arm: from its pivot at the origin along +z (built and kept on first use, on the thread
 *        that draws).
 * @param[in] length   metres
 * @param[in] yellow   yellow and black instead of red and white
 * @param[in] skirted  with a skirt of thin rods under it
 * @return the mesh
 */
const Mesh &gateArmMesh( float length, bool yellow, bool skirted );

constexpr float GateArmHeight = 1.05f;   ///< the arm turns about a pivot this high

}   // namespace sunstreak
