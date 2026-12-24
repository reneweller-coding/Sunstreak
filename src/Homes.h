/**
 * @file Homes.h
 * @brief The ground floor of a dwelling in a town's first row, wherever a bay of the front has no shop: a house door,
 *        windows with their sills, bars, shutters or blinds, a plinth and the small things before a house, by country
 *        (the "home" lines of data/shops.txt).
 * @author Rene Weller
 */
#pragma once

#include "Shops.h"

#include <cstddef>
#include <cstdint>
#include <string>

namespace sunstreak
{

constexpr size_t HomeNearBudget = 220;   ///< the most triangles of one bay with what stands before it
constexpr size_t HomeFarBudget = 12;     ///< and of its copy seen from afar

/** @brief What a bay is within its house. */
enum class HomeBayE
{
    BESIDE,   ///< a house with shops: a door of its own and a window or two
    MAIN,     ///< a house without any: the middle bay with the one house door
    SIDE      ///< and the others, windows only
};

/** @brief One bay without a shop. */
struct HomeFront
{
    ShopFront m_bay;                        ///< where, how wide, whose place and the bay's own seed
    uint64_t  m_house = 0;                  ///< the house's seed: all its bays share door, windows and colours
    HomeBayE  m_role = HomeBayE::BESIDE;    ///< what the bay is
};

/** @brief What a house's ground floor is made of. */
struct HomeChoice
{
    std::string m_door;            ///< its kind of door (empty: there is no line at all)
    std::string m_window;          ///< and of window
    bool        m_arch = false;    ///< openings with a round head
    bool        m_plinth = false;  ///< a plinth of stone
};

/**
 * @brief Builds a bay: door, windows, plinth and what hangs on the wall (nothing further out than 0.35 m, steps 0.6 m).
 * @param[in]     home  which and where
 * @param[in,out] near  the triangles seen close by
 * @param[in,out] far   those seen from afar
 */
void buildHome( const HomeFront &home, MeshBuilder &near, MeshBuilder &far );

/**
 * @brief Builds what stands on the pavement before a bay (bench, pots, bicycle), at most 0.6 m from the wall.
 * @param[in]     home  which and where, as for buildHome()
 * @param[in,out] near  the triangles seen close by
 */
void buildHomeThings( const HomeFront &home, MeshBuilder &near );

/**
 * @brief What buildHome() makes of a house.
 * @param[in] home  which
 * @return its door and windows
 */
HomeChoice homeChoice( const HomeFront &home );

/**
 * @brief The "home" lines of data/shops.txt that could not be read.
 * @return their number
 */
int homeErrors();

}   // namespace sunstreak
