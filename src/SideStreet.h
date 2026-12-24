/**
 * @file SideStreet.h
 * @brief The street that leaves a town's road at a cross street: its roadway and pavements some 90 m deep, the houses
 *        along it, what closes it, and the little life of it (waiting vehicles, parked cars, walkers, a lamp, trees,
 *        wires). Nothing of it moves and nothing of it reaches onto the player's road.
 * @author Rene Weller
 */
#pragma once

#include "Architecture.h"
#include "Biome.h"
#include "MeshBuilder.h"
#include "Models.h"
#include "World.h"

#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

namespace sunstreak
{

constexpr size_t SideNearBudget = 9000;   ///< most triangles of a side street seen close by
constexpr size_t SideFarBudget = 2500;    ///< and from afar
constexpr float  SideRoadHalf = 3.0f;     ///< half the width of its roadway (m)
constexpr float  SideDepth = 90.0f;       ///< how far it goes on from the road's edge (m)
constexpr float  SideHalfTaken = 8.5f;    ///< nothing scattered stands this close to its middle line (m)

/**
 * @brief Where a side street goes: its own coordinates are d (metres from the road's edge, away from the road) and
 *        w (metres along the road from the side street's middle line).
 */
struct SideSite
{
    uint64_t           m_seed = 0;          ///< what varies from street to street
    double             m_s = 0.0;           ///< distance along the road of its middle line
    float              m_side = 1.0f;       ///< -1 left, 1 right
    float              m_edge = 0.0f;       ///< the road's centre to its outer edge (m)
    float              m_pave = 3.0f;       ///< the width of the road's pavement (m)
    const BiomeDef    *m_rule = nullptr;    ///< the place
    const PlaceStyles *m_styles = nullptr;  ///< its houses
    SeasonLook         m_season{};          ///< what the season does here
    int                m_month = 5;         ///< 0..11, for what blossoms
    Color              m_roadColour{ 70, 70, 74, 255 };   ///< the asphalt
    Vector3            m_out{ 1.0f, 0.0f, 0.0f };     ///< unit vector of growing d
    Vector3            m_along{ 0.0f, 0.0f, 1.0f };   ///< unit vector of growing w
    std::vector<std::pair<size_t, float>> m_houses;   ///< the place's rules of houses, the chances summed up to each

    /** @brief A point on the ground at (d, w), lifted. */
    std::function<Vector3( float d, float w, float lift )> m_ground;
};

/** @brief What a side street adds to a chunk. */
struct SideMeshes
{
    MeshBuilder &m_road;                     ///< roadway, pavements, markings (seen near and far)
    MeshBuilder &m_near;                     ///< what stands there, close by
    MeshBuilder &m_far;                      ///< the same from afar
    std::vector<Collider> &m_colliders;      ///< the waiting vehicles
};

/**
 * @brief Builds one side street, within its budgets.
 * @param[in]     site    where
 * @param[in]     models  the props
 * @param[in,out] out     the meshes it goes into
 */
void buildSideStreet( const SideSite &site, const Models &models, SideMeshes out );

}   // namespace sunstreak
