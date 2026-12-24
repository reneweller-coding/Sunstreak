/**
 * @file Streetscape.h
 * @brief What the streets of a place look like (data/streetscape.txt): its street lamps, overhead cables, street trees
 *        and pavement furniture.
 * @author Rene Weller
 */
#pragma once

#include "Biome.h"

#include <cstdint>
#include <utility>
#include <vector>

namespace sunstreak
{

/** @brief The street trees (their meshes are built in StreetBake.cpp). */
enum class TreeE : uint8_t
{
    PLANE,       ///< London plane with a mottled trunk
    LINDEN,      ///< lime tree, a dense egg of a crown
    CHERRY,      ///< Japanese cherry, pink in spring
    GINKGO,      ///< slim ginkgo, yellow in autumn
    PALM,        ///< the PALM of the scattered props
    BANYAN,      ///< broad banyan with aerial roots
    NEEM,        ///< open, airy neem
    JACARANDA,   ///< violet-blue in spring
    CITRUS,      ///< small clipped orange tree with fruit
    CYPRESS,     ///< slim cypress
    MAPLE,       ///< maple, red in autumn
    FLAMETREE,   ///< flame tree: a flat umbrella, red-orange in bloom
    POPLAR,      ///< tall columnar poplar
    WILLOW,      ///< weeping willow
    COUNT        ///< the number of species; above it stand those of data/flora.txt (COUNT + their number)
};

constexpr uint8_t WiresTangle = 1;   ///< thick bundles, tangles and coils
constexpr uint8_t WiresTidy = 2;     ///< a few neat lines and many transformers
constexpr uint8_t WiresLoose = 4;    ///< a modest bundle
constexpr uint8_t WiresTram = 8;     ///< contact wires of a tram or a trolleybus over the road

/** @brief Pieces of furniture that stand together: shapes of data/landmarks. */
struct FurnitureGroup
{
    std::vector<int> m_shapes;        ///< LANDMARK variants, side by side along the kerb
    float            m_upTo = 0.0f;   ///< the weights summed up to this group
};

/** @brief How the street of a place looks. */
struct StreetStyle
{
    int                                   m_lamp = -1;       ///< LANDMARK variant of its street lamp (-1: the plain one)
    float                                 m_reach = 2.9f;    ///< how far its light hangs over the road from the post (m)
    bool                                  m_hung = false;    ///< its lamps hang on wires over the road's middle
    uint8_t                               m_wires = 0;       ///< Wires* bits
    std::vector<std::pair<TreeE, float>>  m_trees;           ///< species, the weights summed up to each
    std::vector<FurnitureGroup>           m_furniture;       ///< what stands on the pavement

    /**
     * @brief The species a tree gets.
     * @param[in] hash  the tree's number
     * @return a species (only where m_trees is not empty)
     */
    TreeE tree( uint64_t hash ) const;

    /**
     * @brief The group that stands at a spot.
     * @param[in] hash  the spot's number
     * @return a group (only where m_furniture is not empty)
     */
    const FurnitureGroup &furniture( uint64_t hash ) const;
};

/**
 * @brief The street of a place, worked out once for all of them.
 * @param[in] place  the place (a reference into the table of biomeDef())
 * @return its look
 */
const StreetStyle &streetStyle( const BiomeDef &place );

/** @brief A lamp of data/streetscape.txt. */
struct LampLine
{
    int   m_shape = -1;     ///< LANDMARK variant (-1: hung over the road)
    float m_reach = 2.9f;   ///< where its light is, from the post towards the road (m)
};

/**
 * @brief The shapes data/streetscape.txt names: lamps, or the pieces of the furniture.
 * @param[out] lamps      the lamp lines with a shape
 * @param[out] furniture  every shape of a furniture line
 */
void streetShapes( std::vector<LampLine> &lamps, std::vector<int> &furniture );

/** @brief How particular the lines of data/streetscape.txt are that a place has (whereRank(), 0 without one). */
struct StreetRanks
{
    int m_lamp = 0;        ///< its lamp
    int m_trees = 0;       ///< its trees
    int m_wires = 0;       ///< its wires
    int m_furniture = 0;   ///< what stands on its pavements
};

/**
 * @brief How particular the street of a place is.
 * @param[in] place  the place (a reference into the table of biomeDef())
 * @return the ranks
 */
StreetRanks streetRanks( const BiomeDef &place );

/**
 * @brief How many lines of data/streetscape.txt were wrong.
 * @return the number
 */
int streetscapeErrors();

}   // namespace sunstreak
