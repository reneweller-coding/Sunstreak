/**
 * @file League.h
 * @brief The league: a season of eight races at real places all over the world, three divisions, cars or motorcycles,
 *        rivals with a character (data/league.txt), the table, promotion and relegation, and races without a player for
 *        the tests. The screens and the race itself are in GameLeague.cpp.
 * @author Rene Weller
 */
#pragma once

#include "Race.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace sunstreak
{

constexpr int LeagueRounds = 8;      ///< races in a season
constexpr int LeagueDivisions = 3;   ///< rookie, continental, world
constexpr int LeagueEntrants = RivalCount + 1;   ///< on the grid

/** @brief What kind of race a venue makes. */
enum class VenueE : uint8_t
{
    CITY,    ///< a city by night
    PASS,    ///< a pass or a legendary road
    WET,     ///< in rain or snow
    DRY,     ///< desert or steppe
    COAST,   ///< along the sea
    OPEN,    ///< anything else
    COUNT    ///< number of kinds
};

/** @brief The weather a venue is raced in. */
enum class SkiesE : uint8_t
{
    CLEAR,   ///< dry
    RAIN,    ///< rain
    SNOW,    ///< snow
    FOG      ///< fog
};

/** @brief A place a race can be at. */
struct Venue
{
    std::string m_place;                  ///< its ID (data/places)
    VenueE      m_kind = VenueE::OPEN;    ///< what kind
    std::string m_continent;              ///< EU AF AS NA SA OC
    int         m_month = 1;              ///< 1..12
    int         m_hour = 12;              ///< local, 0..23
    SkiesE      m_skies = SkiesE::CLEAR;  ///< weather
};

/** @brief A rival of the league. */
struct LeagueRival
{
    std::string m_name;                  ///< invented
    std::string m_country;               ///< as the tour writes it
    int         m_car = 0;               ///< 0..CarCount-1
    int         m_bike = 0;              ///< 0..BikeCount-1
    int         m_paint = 0;             ///< colour
    TraitE      m_trait = TraitE::NONE;  ///< way of driving
    std::string m_about;                 ///< one line about them
    std::string m_before;                ///< what they say before a race
    std::string m_won;                   ///< after, having beaten the player
    std::string m_lost;                  ///< after, having been beaten
};

/** @brief One round of a season's calendar. */
struct LeagueRound
{
    Venue    m_venue;              ///< where
    double   m_length = 10000.0;   ///< metres
    uint64_t m_seed = 1;           ///< of its track
};

/** @brief A season of one class, or between seasons (m_round -1); kept in the records file. */
struct LeagueSeason
{
    int      m_division = 0;   ///< 0..LeagueDivisions-1
    uint64_t m_seed = 0;       ///< draws the calendar
    int      m_round = -1;     ///< races driven (LeagueRounds: over), -1 no season
    std::array<int, LeagueEntrants> m_points{};   ///< 0 the player, then the division's rivals
    std::array<int, LeagueRounds>   m_winner{};   ///< per round driven: -1 the player, else a rival
    std::array<int, LeagueRounds>   m_place{};    ///< and the player's place

    /** @return true while there are races to drive */
    bool running() const { return m_round >= 0 && m_round < LeagueRounds; }

    /**
     * @brief Starts a season in the present division.
     * @param[in] seed  its seed
     */
    void start( uint64_t seed );

    /** @return one line for the records file */
    std::string text() const;

    /**
     * @brief Reads a line of the records file; a broken one leaves the defaults.
     * @param[in] line  as text() wrote it
     */
    void read( const std::string &line );

    /**
     * @brief Takes a race's result into the table.
     * @param[in] lines   as Race::finish() gave them (drivers are the division's rivals)
     * @param[in] sector  who drove the final sector fastest (-1 the player, -2 nobody): a point more
     */
    void score( const std::vector<ResultLine> &lines, int sector );

    /** @return the table: rival (-1 the player) and points, leader first */
    std::vector<std::pair<int, int>> table() const;

    /** @return the player's place in the table, 1..LeagueEntrants */
    int playerPlace() const;

    /** @return the rival nearest to the player in the table: their opponent of the season */
    int opponent() const;

    /** @return the player's grid place for the next race: at the back, later further forward the worse they stand */
    int gridSlot() const;

    /**
     * @brief Ends a season: the first three rise, the last three fall.
     * @return the division they were in
     */
    int close();
};

/**
 * @brief The venues of data/league.txt.
 * @return them
 */
const std::vector<Venue> &leagueVenues();

/**
 * @brief A division's eleven rivals.
 * @param[in] division  0..LeagueDivisions-1
 * @return them
 */
const std::vector<LeagueRival> &leagueRivals( int division );

/**
 * @brief A season's calendar: eight venues on at least five continents, among them a city by night, a pass, a wet one,
 *        a dry one and a coast.
 * @param[in] seed  the season's
 * @return the rounds in order
 */
std::array<LeagueRound, LeagueRounds> leagueCalendar( uint64_t seed );

/**
 * @brief The track of a round.
 * @param[in] round  the round
 * @return its parameters
 */
TrackParams leagueTrack( const LeagueRound &round );

/**
 * @brief What the rivals notice of a round (the grip of the weather is set as the race runs).
 * @param[in] round  the round
 * @return dark and pass
 */
RaceConditions leagueConditions( const LeagueRound &round );

/**
 * @brief Puts a division's rivals into a race.
 * @param[in,out] race       the race
 * @param[in]     season     whose table and division
 * @param[in]     bikes      the motorcycle class
 */
void leagueField( Race &race, const LeagueSeason &season, bool bikes );

/**
 * @brief The difficulty of a division.
 * @param[in] division  0..LeagueDivisions-1
 * @param[in] rivals    the DIFFICULTY setting's factor
 * @return the rivals' pace
 */
float leaguePace( int division, float rivals );

/**
 * @brief A race of the rivals alone, without graphics (tests).
 * @param[in,out] race   drivers, seed, conditions set
 * @param[in]     track  the road (generated to the finish as needed)
 * @param[in]     pace   leaguePace()
 * @return the result, winner first (without a player); unfinished drivers have a projected time
 */
std::vector<ResultLine> simulateRace( Race &race, Track &track, float pace );

/**
 * @brief The division's name.
 * @param[in] division  which
 * @return it
 */
const char *divisionName( int division );

/**
 * @brief A trait in words.
 * @param[in] trait  which
 * @return it
 */
const char *traitName( TraitE trait );

/**
 * @brief A kind of venue in words.
 * @param[in] kind  which
 * @return it
 */
const char *venueName( VenueE kind );

/**
 * @brief The weather in words.
 * @param[in] skies  which
 * @return it
 */
const char *skiesName( SkiesE skies );

}   // namespace sunstreak
