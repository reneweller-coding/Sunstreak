/**
 * @file Shops.h
 * @brief The shops on the ground floor of a town's first row: a window with a hint of the inside, a door, a sign with a
 *        word of the country's own language and script, an awning and goods in front of the door, by country
 *        (data/shops.txt; the letters in data/shop-words.txt, traced by tools/make_signs.py).
 * @author Rene Weller
 */
#pragma once

#include "Biome.h"
#include "MeshBuilder.h"

#include <raylib.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace sunstreak
{

constexpr size_t ShopNearBudget = 900;   ///< the most triangles of one shop with its goods
constexpr size_t ShopFarBudget = 24;     ///< and of its copy seen from afar

/** @brief One shop: a bay of a house front. */
struct ShopFront
{
    Vector3         m_wall{};                ///< the middle of the bay at the foot of the wall's outer face
    Vector3         m_out{ 1.0f, 0.0f, 0.0f };   ///< out of the wall, towards the road (unit, level)
    float           m_width = 6.0f;          ///< the bay's width
    float           m_height = 3.05f;        ///< how high the window and the door's front reach; the sign lies above
    uint64_t        m_seed = 0;              ///< all that the shop is follows from it
    const BiomeDef *m_place = nullptr;       ///< the place (a reference into the table of biomeDef())
};

/** @brief What a shop sells and says. */
struct ShopChoice
{
    std::string m_trade;     ///< its trade (empty: the place has no shops)
    std::string m_lang;      ///< the language of its sign
    std::string m_word;      ///< the word on it
    std::string m_second;    ///< the second language (empty: none)
    std::string m_other;     ///< and the word in it
};

/**
 * @brief Builds a shop's front: frame, window, door, sign and awning; from afar only frame, pane and sign board.
 * @param[in]     shop  which and where
 * @param[in,out] near  the triangles seen close by
 * @param[in,out] far   those seen from afar
 */
void buildShop( const ShopFront &shop, MeshBuilder &near, MeshBuilder &far );

/**
 * @brief Builds the goods in front of a shop's door, at most 1.1 m from the wall (nothing where it has none).
 * @param[in]     shop  which and where, as for buildShop()
 * @param[in,out] near  the triangles seen close by
 */
void buildShopGoods( const ShopFront &shop, MeshBuilder &near );

/**
 * @brief What buildShop() makes of a shop.
 * @param[in] shop  which
 * @return its trade and words
 */
ShopChoice shopChoice( const ShopFront &shop );

/**
 * @brief How particular the line is that says which language a place's shop signs are in.
 * @param[in] place  the place (a reference into the table of biomeDef())
 * @return how particular the line is (whereRank()), 0 without one
 */
int shopLanguageRank( const BiomeDef &place );

/**
 * @brief The lines of data/shops.txt and data/shop-words.txt that could not be read, and the words without letters.
 * @return their number
 */
int shopErrors();

struct Letters;

/**
 * @brief A word of the shop signs of a place, for a wall to carry (EndWall.h).
 * @param[in] place    the place
 * @param[in] seed     which word
 * @param[in] maxTris  the most triangles its letters may have
 * @return the letters, or nullptr if the place has no look or no word is small enough
 */
const Letters *shopWord( const BiomeDef &place, uint64_t seed, size_t maxTris );

/**
 * @brief The words of data/shops.txt.
 * @return their number
 */
size_t shopWordCount();

}   // namespace sunstreak
