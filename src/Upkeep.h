/**
 * @file Upkeep.h
 * @brief How clean or worn a place is (data/upkeep.txt): soot, damp, peeling plaster and dust on the walls of its
 *        houses, the share of them freshly painted, and the dirt its cars carry. What no line says is derived from the
 *        air's pollution, the climate and the roads, so that every place has a value.
 *
 * This is weather, age and traffic, never poverty: at most 60 % of a place's houses show anything of it.
 *
 * @author Rene Weller
 */
#pragma once

#include "Biome.h"

#include <cstddef>
#include <cstdint>

namespace sunstreak
{

/** @brief What wears a wall. */
enum class WearE : size_t
{
    SOOT,    ///< grey all over, more under the eaves
    DAMP,    ///< dark green-grey streaks from the top, a dark foot
    PEEL,    ///< patches where the plaster has come off
    DUST,    ///< the land's dust from the foot up
    COUNT
};

constexpr size_t WearKinds = static_cast<size_t>( WearE::COUNT );   ///< number of kinds

/** @brief The colour of a land's dust. */
enum class DustToneE : uint8_t
{
    LATERITE,   ///< red earth
    SAND,       ///< pale desert
    EARTH       ///< grey-brown
};

/** @brief A place's upkeep. */
struct Upkeep
{
    float     m_wall[WearKinds] = {};     ///< 0..1 how strong each kind of wear is on a house that has it
    float     m_fresh = 1.0f;             ///< 0.4..1 the share of houses freshly painted, which carry none
    float     m_carShare = 0.0f;          ///< 0..1 how many cars carry dirt
    float     m_carAmount = 0.0f;         ///< 0..0.55 and how much
    DustToneE m_tone = DustToneE::EARTH;   ///< the colour of its dust
    bool      m_salt = false;             ///< snow lies in its winter: the roads are salted
    uint8_t   m_wallRank[WearKinds] = {};   ///< per kind how particular the line was (whereRank()), 0: derived
    uint8_t   m_freshRank = 0;            ///< the same for the fresh houses
    uint8_t   m_carRank = 0;              ///< and for the cars
};

/** @brief What one house carries: per kind 0 none, 1 a little, 2 much. */
struct HouseWear
{
    uint8_t   m_level[WearKinds] = {};    ///< how much of each
    DustToneE m_tone = DustToneE::EARTH;   ///< the colour of the dust

    /**
     * @brief Whether it carries nothing.
     * @return true if so
     */
    bool fresh() const { return !m_level[0] && !m_level[1] && !m_level[2] && !m_level[3]; }
};

/** @brief The dirt of the cars at a place and time. */
struct CarDirt
{
    float m_share = 0.0f;                     ///< 0..1 how many cars carry it
    float m_amount = 0.0f;                    ///< 0..0.55 and how much
    Color m_color{ 132, 118, 100, 255 };      ///< its colour
};

constexpr float CarDirtMost = 0.55f;   ///< no car is dirtier: its paint stays recognisable

/**
 * @brief A place's upkeep.
 * @param[in] place  the place (a reference into the table of biomeDef())
 * @return it
 */
const Upkeep &upkeepOf( const BiomeDef &place );

/**
 * @brief How many lines of data/upkeep.txt were wrong.
 * @return the number
 */
int upkeepErrors();

/**
 * @brief What one house of a place carries.
 * @param[in] place  the place's upkeep
 * @param[in] hash   the house's number
 * @param[in] peels  it has plaster that can come off
 * @return its wear
 */
HouseWear upkeepHouse( const Upkeep &place, uint64_t hash, bool peels );

/**
 * @brief Whether a house shape is plastered (old stone, brick, timber and thatch do not peel).
 * @param[in] kind     the prop
 * @param[in] variant  its model (a LANDMARK's data shape is known by its name)
 * @return true if its walls can peel
 */
bool upkeepPeels( PropKindE kind, uint64_t variant );

/**
 * @brief The dirt of the cars of a place.
 * @param[in] place   the place's upkeep
 * @param[in] winter  0..1 how much winter there is (the salt of the roads)
 * @return it
 */
CarDirt upkeepCars( const Upkeep &place, float winter );

/**
 * @brief How dirty one car is: the shader's "grime" for it.
 * @param[in] dirt    the place's cars
 * @param[in] hash    the car's number
 * @param[in] factor  its kind (a lorry more, a patrol car less)
 * @param[in] rain    0..1 rain, which washes half of it off
 * @return 0 clean .. CarDirtMost
 */
float upkeepCarGrime( const CarDirt &dirt, uint64_t hash, float factor, float rain );

}   // namespace sunstreak
