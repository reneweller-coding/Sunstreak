/**
 * @file Regions.h
 * @brief What of every place and country of the tour is its own: for each thing the data files decide, how particular
 *        the line is that counts (src/Where.h), and which house shapes, landmarks and street things only a place has.
 *        For the tests and for SunstreakTests --regions-report; the game does not ask it.
 * @author Rene Weller
 */
#pragma once

#include <array>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

namespace sunstreak
{

/** @brief The things the report asks about. */
enum class TopicE : size_t
{
    QUALITY,     ///< road quality
    TRAFFIC,     ///< how much traffic
    POLLUTION,   ///< dirt in the air
    WATERS,      ///< polluted rivers
    PLASTIC,     ///< flotsam
    AIR,         ///< haze and light
    CLIMATE,     ///< measured temperature and rain
    SMOG,        ///< measured smog over the year
    CARS,        ///< the mix of everyday vehicles
    VEHICLES,    ///< vehicles that are at home there
    PLATES,      ///< number plates
    LANGUAGE,    ///< the language of the shop signs
    PHRASES,     ///< what drivers say
    PEOPLE,      ///< clothes, skin, hair
    HOUSES,      ///< house shapes
    LAMPS,       ///< street lamps
    STREET,      ///< what stands on the pavements
    PAVEMENT,    ///< the paving
    WATERFRONT,  ///< what the water's edge is
    WALLS,       ///< end walls
    PLANTS,      ///< the verge's plants
    LIFE,        ///< scenes of street life
    SOUNDS,      ///< sounds
    COUNT        ///< number of topics
};

constexpr size_t TopicCount = static_cast<size_t>( TopicE::COUNT );   ///< number of topics

/**
 * @brief A topic in words.
 * @param[in] topic  the topic
 * @return its name
 */
const char *topicName( TopicE topic );

/** @brief One place or one country of the tour. */
struct RegionEntry
{
    std::string                 m_name;              ///< the place's ID or the country
    std::string                 m_country;           ///< its country
    bool                        m_town = false;      ///< a town (BiomeDef::m_town)
    std::array<int, TopicCount> m_rank{};            ///< per topic whereRank(); a country: the least of its places, at most 3
    int                         m_shapes = 0;        ///< house shapes no other place has (a country: of all its places)
    int                         m_landmarks = 0;     ///< landmarks no other place has
    int                         m_things = 0;        ///< street things no other place has
    int                         m_vehicles = 0;      ///< a country: signature vehicles that drive there
    int                         m_named = 0;         ///< a country: those at home by its own name (or a region's, a place's)
    bool                        m_farms = false;     ///< a country with farmland
    std::set<std::string>       m_machines;          ///< a country: the tractor forms and machines that can appear there
    uint16_t                    m_workMonths = 0;    ///< a country: the months something is at work on its fields
};

/** @brief The report. */
struct RegionReport
{
    std::vector<RegionEntry> m_places;      ///< every place with a country, but the ones under the sea
    std::vector<RegionEntry> m_countries;   ///< every country that has such a place
};

/**
 * @brief Works out the report from the tables as they are after every data file was applied.
 * @return it
 */
RegionReport regionReport();

}   // namespace sunstreak
