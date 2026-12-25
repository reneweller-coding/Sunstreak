/**
 * @file Clubs.h
 * @brief The motorcycle clubs that ride the world's roads in packs (data/clubs.txt): their names, the patch on their
 *        waistcoats, where they ride and how often. All of them are invented.
 * @author Rene Weller
 */
#pragma once

#include "Biome.h"
#include "Life.h"

#include <raylib.h>

#include <cstdint>
#include <string>
#include <vector>

namespace sunstreak
{

/** @brief The picture in the middle of a club's patch. */
enum class EmblemE : uint8_t
{
    WINGS,      ///< a wheel with wings
    SKULL,      ///< a plain skull
    COMPASS,    ///< a compass rose
    ANCHOR,     ///< an anchor
    BOLT,       ///< a flash of lightning
    BIRD,       ///< a bird with its wings spread
    WOLF,       ///< a wolf's head
    PISTONS,    ///< two crossed pistons
    CROWN,      ///< a crown
    FLAME,      ///< a flame
    HORNS,      ///< a bull's skull with long horns
    SUN,        ///< a rising sun over a road
    COUNT       ///< number of pictures
};

/** @brief One club. */
struct Club
{
    std::string m_name;                        ///< its name, over the picture
    std::string m_from;                        ///< the word under it (a stretch of country)
    LifeScene   m_where;                       ///< where it rides
    EmblemE     m_emblem = EmblemE::WINGS;     ///< the picture
    Color       m_vest{ 26, 24, 24, 255 };     ///< the waistcoat
    Color       m_ground{ 26, 24, 24, 255 };   ///< the patch's ground
    Color       m_ink{ 236, 232, 220, 255 };   ///< its letters and the picture
    float       m_often = 1.0f;                ///< its weight against other clubs of the same place
    int         m_least = 5;                   ///< the smallest pack it rides in
    int         m_most = 9;                    ///< and the greatest
};

/**
 * @brief The clubs, as data/clubs.txt has them.
 * @return all of them
 */
const std::vector<Club> &clubs();

/**
 * @brief How many packs of any club meet a driver at a place ("packs" lines).
 * @param[in] place  the place
 * @return packs per 100 km of road, both directions together (0: none ride there)
 */
float packsAt( const BiomeDef &place );

/**
 * @brief The clubs that ride at a place: those of its most particular lines.
 * @param[in] place  the place
 * @return their numbers in clubs()
 */
const std::vector<int> &clubsAt( const BiomeDef &place );

/**
 * @brief Which club a pack at a place is of.
 * @param[in] place  the place
 * @param[in] seed   the draw
 * @return its number in clubs() (-1: none rides there)
 */
int clubAt( const BiomeDef &place, uint64_t seed );

/**
 * @brief The number of a club.
 * @param[in] name  its name
 * @return its number in clubs() (-1: none)
 */
int clubIndex( const std::string &name );

/**
 * @brief How many lines of data/clubs.txt were wrong.
 * @return the number
 */
int clubErrors();

}   // namespace sunstreak
