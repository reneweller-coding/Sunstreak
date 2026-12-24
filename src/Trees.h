/**
 * @file Trees.h
 * @brief The round trees, palms and bushes seen close by: smooth lumps of leaves with a ragged edge, tiers of hanging
 *        boughs, bent feathered fronds and ringed trunks. Farther away the older, lighter models stand in their place.
 * @author Rene Weller
 */
#pragma once

#include "Biome.h"
#include "MeshBuilder.h"
#include "Streetscape.h"

#include <cstddef>

namespace sunstreak
{

constexpr size_t StreetTreeBudget = 420;   ///< most triangles of a street tree seen close by
constexpr size_t TreeBudget = 300;         ///< of a tree of the countryside
constexpr size_t BushBudget = 90;          ///< of a bush or a length of hedge
constexpr float  RoundReach = 26.0f;       ///< further from the road the older, lighter model stands (a forest needs it, m)

/**
 * @brief The close-by mesh of a street tree, standing on the origin; leaves in key colour A, fruit in key colour B.
 * @param[in] species  which (not PALM, which is the scattered props' one)
 * @param[in] variant  0 to 2
 * @return the mesh
 */
MeshBuilder roundStreetTree( TreeE species, int variant );

/**
 * @brief The close-by mesh of a tree or bush of the scattered props, already swaying in the wind.
 * @param[in]  kind     which prop
 * @param[in]  variant  the variant's index, as in Models
 * @param[out] m        the empty mesh it goes into
 * @return false for props that have no round model (the mesh stays empty)
 */
bool roundTree( PropKindE kind, int variant, MeshBuilder &m );

}   // namespace sunstreak
