/**
 * @file Where.h
 * @brief The one notation the data files say "where" in, and the one ranking of how particular a line is for a place
 *        (data/README.txt describes both).
 *
 * The words are read into numbers once; asking whether a line belongs somewhere compares numbers only, for it is asked
 * while chunks are baked.
 *
 * @author Rene Weller
 */
#pragma once

#include "Biome.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace sunstreak
{

/** @brief What a word of the notation names. */
enum class WhereKindE : uint8_t
{
    ALL,        ///< every place
    FLEET,      ///< a part of the world
    COUNTRY,    ///< a country
    REGION,     ///< a state or province, as "COUNTRY/REGION"
    PLACE       ///< a place, by its ID
};

/** @brief One word of a list, its kind spelt out. */
struct WhereWord
{
    WhereKindE  m_kind = WhereKindE::COUNTRY;   ///< what it names
    bool        m_not = false;                  ///< left out (a minus in front)
    std::string m_name;                         ///< the fleet, the country, "COUNTRY/REGION" or the place's ID
};

/** @brief The names a list holds, as numbers. */
struct WhereList
{
    uint32_t         m_fleets = 0;   ///< a bit per FleetE
    std::vector<int> m_countries;    ///< countryIndex()
    std::vector<int> m_regions;      ///< regionIndex()
    std::vector<int> m_places;       ///< biome numbers
};

/** @brief Where a line of a data file belongs. */
struct Where
{
    WhereList m_in;            ///< where it belongs
    WhereList m_out;           ///< and where not, whatever m_in says
    bool      m_all = false;   ///< one of the words is "all"
};

/**
 * @brief Splits a list into its words: a word without a prefix goes on with the kind of the word before it, the first
 *        with a country.
 * @param[in] text  the list, with commas
 * @return the words
 */
std::vector<WhereWord> whereWords( const std::string &text );

/**
 * @brief Reads a list; an unknown fleet, country, region or place is logged and left out.
 * @param[in]     text   the list
 * @param[in,out] where  what it says is added here
 * @param[in]     file   the data file it stands in, for the log (nullptr: nothing is logged)
 * @param[in]     line   and the line
 * @return false if a word is wrong
 */
bool parseWhere( const std::string &text, Where &where, const char *file = nullptr, const std::string &line = {} );

/**
 * @brief How particular the words are by which a line belongs to a place.
 * @param[in] where  the line's words
 * @param[in] place  the place
 * @return 5 it names the place, 4 its region, 3 its country, 2 its part of the world, 1 it is for all places, 0 it does
 *         not belong there
 */
int whereRank( const Where &where, const PlaceIs &place );

/**
 * @brief Whether a line belongs to a place.
 * @param[in] where  the line's words
 * @param[in] place  the place
 * @return true if it does
 */
inline bool whereFits( const Where &where, const PlaceIs &place )
{
    return whereRank( where, place ) > 0;
}

/**
 * @brief The name of a fleet, as the data files write it (the only list of them in the program).
 * @param[in] fleet  the fleet
 * @return its name
 */
const char *fleetName( FleetE fleet );

/**
 * @brief The fleet of a name.
 * @param[in] name  the name
 * @return its number, or -1
 */
int fleetByName( std::string_view name );

/**
 * @brief Notes that a country has a region (the table of places says which there are).
 * @param[in] country  countryIndex()
 * @param[in] region   its name
 * @return the region's number
 */
int addRegion( int country, const char *region );

/**
 * @brief The number of a region some place has.
 * @param[in] country  countryIndex()
 * @param[in] region   its name (may be nullptr)
 * @return its number, or -1
 */
int regionIndex( int country, const char *region );

/**
 * @brief The name of a region.
 * @param[in] region  its number (regionIndex())
 * @return its name (empty: no such region)
 */
std::string regionName( int region );

/**
 * @brief The country of a region.
 * @param[in] region  its number
 * @return countryIndex(), or -1
 */
int regionCountry( int region );

/**
 * @brief What a country or a part of one is, for what knows no place.
 * @param[in] country  its name (nullptr: none, Europe's vehicles as countryInfo() has it)
 * @param[in] region   its region (nullptr: none)
 * @return the place's numbers
 */
PlaceIs countryPlace( const char *country, const char *region = nullptr );

/**
 * @brief What a place of the table is.
 * @param[in] biome  the place
 * @return its numbers
 */
inline PlaceIs placeIs( BiomeE biome )
{
    return biomeDef( biome ).m_is;
}

/**
 * @brief Builds the table of places now, unless this thread is building it: whatever reads words of places asks this
 *        first, so that no cache is filled from inside another.
 */
void whereReady();

/**
 * @brief Where the shapes of the data are at home: per shape (dataShapes()) one Where for each of its "home" lines.
 * @return them
 */
const std::vector<std::vector<Where>> &shapeHomes();

}   // namespace sunstreak
