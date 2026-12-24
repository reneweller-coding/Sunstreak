/**
 * @file Waterfront.h
 * @brief The water side of a town (data/waterfronts.txt): a pavement, the edge of it with its wall down to the water,
 *        its railing, its things and the boats moored at it.
 * @author Rene Weller
 */
#pragma once

#include "Architecture.h"
#include "Biome.h"
#include "Life.h"
#include "MeshBuilder.h"
#include "Models.h"
#include "World.h"

#include <cstdint>
#include <functional>
#include <vector>

namespace sunstreak
{

/** @brief The kinds of waterfront. */
enum class FrontE : uint8_t
{
    PROMENADE,   ///< a wide walk with a balustrade, palms and benches
    CANAL,       ///< brick walls down to a canal, a second quay with a row of houses beyond it
    LAGOON,      ///< a white stone edge with steps, striped mooring poles and gondolas
    MALECON,     ///< a low broad sea wall one sits on, waves against it
    RIVERSIDE,   ///< a low parapet, trees, stairs down, river boats
    HARBOUR,     ///< a quay with bollards, tyres, nets, crates and boats
    COUNT        ///< the number of kinds
};

/** @brief What guards the edge. */
enum class RailE : uint8_t
{
    NONE,         ///< nothing: the bare edge
    BALUSTRADE,   ///< stone balusters under a coping
    PAINTED,      ///< a painted iron railing
    IRON,         ///< iron posts
    SEAWALL,      ///< a low broad wall
    PARAPET       ///< a low stone wall
};

/** @brief The waterfront of a place. */
struct FrontLook
{
    FrontE           m_kind = FrontE::PROMENADE;   ///< the kind
    RailE            m_rail = RailE::BALUSTRADE;   ///< what guards the edge
    float            m_width = 7.0f;               ///< the pavement's width beyond the road's edge (m)
    float            m_canal = 0.0f;               ///< more than 0: the width of a canal, a quay beyond it (m)
    Color            m_wall{ 164, 154, 140, 255 };   ///< the wall down to the water
    Color            m_coping{ 206, 200, 188, 255 }; ///< its top course
    Color            m_paint{ 240, 238, 232, 255 };  ///< the railing's colour
    int              m_tree = -1;                  ///< TreeE of the trees along it (-1: none)
    std::vector<int> m_boats;                      ///< LANDMARK variants moored at it
    bool             m_beach = false;              ///< a beach lies below
    bool             m_tetrapods = false;          ///< tetrapods against the wall
};

/**
 * @brief The waterfront of a place, worked out once for all of them.
 * @param[in] place  the place (a reference into the table of biomeDef())
 * @return its look
 */
const FrontLook &frontLook( const BiomeDef &place );

/**
 * @brief Whether a line of data/waterfronts.txt names a place more closely than by its part of the world.
 * @param[in] place  the place
 * @return how particular the line that counts is (lifeParticular; 0: none)
 */
int frontParticular( const BiomeDef &place );

/**
 * @brief How many lines of data/waterfronts.txt were wrong.
 * @return the number
 */
int frontErrors();

/**
 * @brief Whether a place is a town or a city, built all along (World.cpp's plots): the "town" step of its data.
 * @param[in] place  the place
 * @return true if it is
 */
bool townPlace( const BiomeDef &place );

/**
 * @brief Whether a place has houses or high-rises to lay out in plots: what a town needs.
 * @param[in] place  the place
 * @return true if it has
 */
bool hasBuildings( const BiomeDef &place );

/**
 * @brief Cuts the land's rows off at a waterfront's wall: level up to it, then down under the water (beyond a canal up
 *        again at the far quay). No row rises above the road.
 * @param[in]     look     the waterfront
 * @param[in]     edge     the road's centre to its outer edge (m)
 * @param[in]     level    the water's height above the road's (m, below 0)
 * @param[in]     side     -1 left, 1 right
 * @param[in,out] lateral  the rows' lateral offsets, from the road outwards (the first stays)
 * @param[in,out] height   their heights above the road
 * @param[in]     rows     how many (at least 5)
 */
void frontLand( const FrontLook &look, float edge, float level, float side, float *lateral, float *height, int rows );

/** @brief One segment of a town's waterfront, as the baker sees it. */
struct FrontSite
{
    long               m_j = 0;            ///< the segment
    float              m_side = 1.0f;      ///< -1 left, 1 right
    uint64_t           m_seed = 0;         ///< the track's seed
    const FrontLook   *m_look = nullptr;   ///< what it looks like
    SeasonLook         m_season{};         ///< what the season does here
    int                m_month = 5;        ///< 0..11, for blossom and bare boughs
    const BiomeDef    *m_rule = nullptr;   ///< the place
    float              m_water = -4.0f;    ///< the water's height above the road's (m, below 0)
    float              m_heading = 0.0f;   ///< the road's heading
    float              m_edge = 6.0f;      ///< the road's centre to its outer edge (m)
    Vector3            m_forward{ 0.0f, 0.0f, 1.0f };   ///< along the road
    Vector3            m_out{ 1.0f, 0.0f, 0.0f };       ///< away from the road
    bool               m_reserved = false;   ///< a scene of street life has the pavement
    bool               m_lamp = false;       ///< a street lamp stands here
    Color              m_paving{ 180, 176, 168, 255 };   ///< the pavement's colour (for the far quay)
    const BuildingStyle *m_houses = nullptr;   ///< the town's houses, for the far quay of a canal (nullptr: plain ones)
    LifeContext        m_ctx;                ///< where and when, for the people

    /** @brief A point: a share t of the way to the next segment, metres beyond the road's edge, above the road. */
    std::function<Vector3( float t, float away, float y )> m_at;
};

/** @brief What a waterfront adds to a chunk. */
struct FrontOut
{
    MeshBuilder           &m_ground;      ///< walls and water's edge (seen near and far)
    MeshBuilder           &m_near;        ///< what stands there, close by
    MeshBuilder           &m_far;         ///< the same from afar
    std::vector<Collider> &m_colliders;   ///< the railing
    const Models          &m_models;      ///< boats, trees, houses
    LifeOut               &m_life;        ///< the people (counted against its cap)
};

/**
 * @brief Builds one segment of a waterfront: the wall under the pavement's outer edge, the railing and what stands there
 *        and floats below. The pavement itself and the water are the ground's.
 * @param[in]     site  where
 * @param[in,out] out   the meshes it goes into
 */
void buildWaterfront( const FrontSite &site, FrontOut out );

}   // namespace sunstreak
