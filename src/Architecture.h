/**
 * @file Architecture.h
 * @brief How a town is built: which shapes of data/landmarks take the place of the general town houses and high-rises
 *        in a country, a region or a place (data/architecture.txt).
 * @author Rene Weller
 */
#pragma once

#include "Biome.h"

#include <cstdint>
#include <utility>
#include <vector>

namespace sunstreak
{

/** @brief What stands somewhere in the place of a general building: one line of data/architecture.txt. */
struct BuildingStyle
{
    std::vector<std::pair<int, float>> m_shapes;    ///< LANDMARK variants, the weights summed up to each
    int                                m_lot = 0;   ///< frontage in segments of a closed row of houses (0: one on a plot)
    std::vector<Color>                 m_walls;     ///< colours of key A, one per building (empty: the place's own)
    std::vector<Color>                 m_roofs;     ///< colours of key B
    float                              m_front = 0.0f;   ///< more than 0: only in a town's first row, for this share of the plots

    /**
     * @brief The shape a building gets.
     * @param[in] hash  the building's number
     * @return a LANDMARK variant
     */
    int pick( uint64_t hash ) const;
};

/** @brief The styles of a place's scatter rules. */
struct PlaceStyles
{
    std::vector<const BuildingStyle *> m_ofRule;      ///< per rule of the place (nullptr: the general building)
    std::vector<const BuildingStyle *> m_front;       ///< per rule: what else a town's first row has (nullptr: nothing)
    int                                m_block = 1;   ///< a plot's length is a multiple of so many segments
    bool                               m_any = false;   ///< one of the rules has a style
};

/**
 * @brief The styles of a place, worked out once for all of them.
 * @param[in] place  the place (a reference into the table of biomeDef())
 * @return its styles
 */
const PlaceStyles &placeStyles( const BiomeDef &place );

/**
 * @brief The styles of data/architecture.txt.
 * @return them, in the file's order
 */
std::vector<const BuildingStyle *> buildingStyles();

/**
 * @brief How particular the most particular line of data/architecture.txt is that shapes a house of a place.
 * @param[in] place  the place (a reference into the table of biomeDef())
 * @return how particular the line is (whereRank()), 0 without one
 */
int houseRank( const BiomeDef &place );

/**
 * @brief How many lines of data/architecture.txt were wrong.
 * @return the number
 */
int architectureErrors();

}   // namespace sunstreak
