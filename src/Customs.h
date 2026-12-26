/**
 * @file Customs.h
 * @brief What drives and stands only at its time: the words "on", "from", "winter" and "term", the calendar of a run and
 *        the customs of data/customs.txt (wedding convoys, market days, school).
 * @author Rene Weller
 */
#pragma once

#include "Season.h"
#include "When.h"
#include "Where.h"

#include <raylib.h>

#include <cstdint>
#include <string>
#include <vector>

namespace sunstreak
{

class Track;

constexpr uint8_t WeekendDays = 0x60;   ///< Saturday and Sunday

/** @brief The moment at a place, as the conditions ask it. */
struct Moment
{
    bool  m_on = false;        ///< what comes at its time may come at all (not where times are compared)
    int   m_day = 0;           ///< the weekday, 0 Monday
    float m_hour = 13.0f;      ///< 0..24
    float m_date = 0.3f;       ///< the time of year (0: 1 January)
    float m_lat = 45.0f;       ///< degrees north
    bool  m_winter = false;    ///< snow lies or falls
};

/** @brief What a run knows about time; the world, the traffic and the people ask it. */
struct Calendar
{
    bool        m_on = false;          ///< Moment::m_on
    SeasonClock m_seasons;             ///< how the seasons run
    int         m_today = 0;           ///< the computer's weekday, 0 Monday
    uint64_t    m_seed = 1;            ///< the track's seed (the weekdays of the stages)
    double      m_startS = 0.0;        ///< where the run began
    int         m_timeOfDay = 0;       ///< the setting: 0 as the place, 1 the tour clock, 2..5 fixed
    double      m_clockStart = 9.0;    ///< the tour clock's universal hour at the start
    int         m_forcedDay = -1;      ///< testing (SUNSTREAK_WHEN): a weekday, -1 none
    float       m_forcedHour = -1.0f;  ///< testing: an hour, -1 none
    bool        m_forcedWinter = false;   ///< testing: snow
    bool        m_weddingNow = false;     ///< testing: a wedding convoy close ahead
    bool        m_crowd = false;         ///< for pictures: every new vehicle drives at its time

    /**
     * @brief The weekday of a stage: the computer's when the seasons run as today, else one of seven by the stage.
     * @param[in] stage  the stage
     * @return 0 Monday .. 6 Sunday
     */
    int weekday( long stage ) const;

    /**
     * @brief The moment at a distance.
     * @param[in] track  the road
     * @param[in] s      the distance
     * @return it (m_winter only where forced: the caller knows the weather)
     */
    Moment at( const Track &track, double s ) const;
};

/**
 * @brief Takes the testing override "SAT 14 winter wedding" (the environment variable SUNSTREAK_WHEN) into a calendar;
 *        with it the customs come in any mode.
 * @param[in,out] calendar  the calendar
 * @param[in]     text      the words (nullptr: none)
 */
void forceCalendar( Calendar &calendar, const char *text );

/**
 * @brief Reads a condition that begins at a word: "on SAT,SUN", "from 7 to 9", "winter" or "term".
 * @param[in]     words  the line's words
 * @param[in,out] i      the word looked at; on a condition it is left on its last word
 * @param[in,out] when   the condition is added here
 * @return 1 a condition was read, 0 the word begins none, -1 it begins one that is wrong
 */
int readWhen( const std::vector<std::string> &words, size_t &i, When &when );

/**
 * @brief The weekdays of a list such as "SAT,SUN".
 * @param[in] text  the list
 * @return a bit per day, 0 if a word is none
 */
uint8_t weekdayBits( const std::string &text );

/**
 * @brief Whether the schools have their long holidays: July and August in the north, mid-December to the end of January
 *        in the south.
 * @param[in] date  the time of year
 * @param[in] lat   degrees north
 * @return true in the holidays
 */
bool longHoliday( float date, float lat );

/**
 * @brief Whether a line holds at a moment.
 * @param[in] when    its condition
 * @param[in] moment  the moment
 * @return true if it does (a line without a condition always)
 */
bool holds( const When &when, const Moment &moment );

/**
 * @brief Whether pupils are on their way: a school day, from seven to nine or from twelve to three.
 * @param[in] moment  the moment
 * @return true if they are
 */
bool schoolTime( const Moment &moment );

/** @brief A "wedding" line: who drives in a convoy there. */
struct WeddingLine
{
    Where                    m_where;    ///< there
    std::string              m_lead;     ///< the couple's vehicle (a shape)
    std::vector<std::string> m_follow;   ///< who comes behind ("car": an everyday one)
};

/** @brief A "market" line: a village's market day. */
struct MarketLine
{
    Where                    m_where;        ///< there
    uint8_t                  m_days = 0;     ///< its weekdays
    Color                    m_a{};          ///< the awnings
    Color                    m_b{};          ///< and their stripes
    std::vector<std::string> m_stalls;       ///< what is sold (shapes)
    std::string              m_buyers;       ///< seller and buyers (a shape)
};

/** @brief A "school" line: what pupils wear, who sees them over the street. */
struct SchoolLine
{
    Where              m_where;      ///< there
    std::vector<Color> m_tops;       ///< the school's shirts or jumpers
    Color              m_bottom{};   ///< trousers and skirts
    Color              m_cap{};      ///< caps (alpha 0: none)
    std::string        m_guard;      ///< the crossing guard (a shape, empty: none)
};

/** @brief data/customs.txt. */
struct Customs
{
    std::vector<WeddingLine> m_weddings;   ///< the weddings
    std::vector<MarketLine>  m_markets;    ///< the markets
    std::vector<SchoolLine>  m_schools;    ///< the schools
};

/**
 * @brief The customs, read from the data (again after a reload).
 * @return them
 */
const Customs &customs();

/**
 * @brief How many lines of the customs file were wrong.
 * @return the count
 */
int customsErrors();

/**
 * @brief The wedding of a place: its most particular line.
 * @param[in] place  the place
 * @return it, or nullptr
 */
const WeddingLine *weddingAt( const PlaceIs &place );

/**
 * @brief The market of a place.
 * @param[in] place  the place
 * @return its most particular line, or nullptr
 */
const MarketLine *marketAt( const PlaceIs &place );

/**
 * @brief The schools of a place.
 * @param[in] place  the place
 * @return their most particular line, or nullptr
 */
const SchoolLine *schoolAt( const PlaceIs &place );

/** @brief A village's market at a segment. */
struct MarketSpot
{
    const MarketLine *m_line = nullptr;   ///< the market (nullptr: none on this segment)
    bool              m_stall = false;    ///< a stall stands here, on either side
    int               m_index = 0;        ///< which stall of the row
};

/**
 * @brief Whether a village's market is held at a segment: on its days, between six and seven o'clock in the evening, in
 *        the middle of the village, three to seven stalls in each row.
 * @param[in] track     the road
 * @param[in] calendar  the run's calendar
 * @param[in] place     the place there
 * @param[in] j         the segment
 * @return what stands there
 */
MarketSpot marketSpot( const Track &track, const Calendar &calendar, const PlaceIs &place, long j );

/** @brief Where a town's market stands: a row of stalls in the parking lane, one a stage. */
struct TownMarket
{
    long  m_from = 0;      ///< its first segment
    long  m_count = 0;     ///< its segments (60 to 150 m)
    float m_side = 1.0f;   ///< -1 left, 1 right
};

/**
 * @brief The place of a stage's town market. It stands there only where the town has the room, and only on its days.
 * @param[in] track  the road
 * @param[in] stage  the stage
 * @return it
 */
TownMarket townMarket( const Track &track, int stage );

/**
 * @brief Whether a town's market is held at a segment: on its days, between six and seven o'clock in the evening.
 * @param[in] track     the road
 * @param[in] calendar  the run's calendar
 * @param[in] place     the place there
 * @param[in] j         the segment
 * @param[in] side      -1 left, 1 right
 * @return what stands there (m_line also between the stalls)
 */
MarketSpot townMarketSpot( const Track &track, const Calendar &calendar, const PlaceIs &place, long j, float side );

}   // namespace sunstreak
