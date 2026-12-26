/**
 * @file Customs.cpp
 * @brief The conditions of time, the calendar of a run and data/customs.txt.
 * @author Rene Weller
 */
#include "Customs.h"

#include "Data.h"
#include "Rng.h"
#include "Track.h"
#include "UiCommon.h"
#include "Verge.h"
#include "World.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace sunstreak
{

namespace
{

constexpr const char *DayNames[7] = { "MON", "TUE", "WED", "THU", "FRI", "SAT", "SUN" };   ///< as the data writes them

/**
 * @brief A whole number of hours, 0 to 24.
 * @param[in]  word   the word
 * @param[out] hour   the hour
 * @return false if it is none
 */
bool hourWord( const std::string &word, int8_t &hour )
{
    char      *end = nullptr;
    const long v = std::strtol( word.c_str(), &end, 10 );
    if ( word.empty() || !end || *end != 0 || v < 0 || v > 24 ) return false;
    hour = static_cast<int8_t>( v );
    return true;
}

/**
 * @brief A colour written RRGGBB.
 * @param[in]  word  the word
 * @param[out] col   the colour
 * @return false if it is none
 */
bool colourWord( const std::string &word, Color &col )
{
    char               *end = nullptr;
    const unsigned long v = std::strtoul( word.c_str(), &end, 16 );
    if ( word.size() != 6 || !end || *end != 0 ) return false;
    col = Color{ static_cast<unsigned char>( ( v >> 16 ) & 255 ), static_cast<unsigned char>( ( v >> 8 ) & 255 ),
                 static_cast<unsigned char>( v & 255 ), 255 };
    return true;
}

/** @brief The customs and what was wrong in their file. */
struct CustomsData
{
    Customs m_customs;      ///< the lines
    int     m_errors = 0;   ///< wrong ones
};

/** @return data/customs.txt, read once */
const CustomsData &customsData()
{
    static DataCache<CustomsData> cache;
    whereReady();
    return cache.get(
        []
        {
            CustomsData       out;
            const std::string text = dataText( "customs.txt" );
            for ( std::string line : splitLine( text, '\n' ) )
            {
                line = line.substr( 0, line.find( '#' ) );
                if ( line.find_first_not_of( " \t\r" ) == std::string::npos ) continue;
                std::vector<std::string> f = splitLine( line, '|' );
                const auto               head = splitLine( f[0], ' ' );
                const std::string        kind = head.empty() ? "" : head[0];
                const std::string        rest = f[0].substr( f[0].find( kind ) + kind.size() );
                Where                    where;
                bool                     good = !whereWords( rest ).empty() && parseWhere( rest, where, "customs.txt", line );
                auto                     words = [&]( size_t i, char sep ) { return splitLine( f[i], sep ); };
                auto                     list = [&]( size_t i )
                {
                    std::vector<std::string> names;
                    for ( const std::string &part : words( i, ',' ) )
                        for ( const std::string &w : splitLine( part, ' ' ) ) names.push_back( w );
                    return names;
                };
                if ( good && kind == "wedding" && f.size() == 3 && list( 1 ).size() == 1 && !list( 2 ).empty() )
                    out.m_customs.m_weddings.push_back( { where, list( 1 )[0], list( 2 ) } );
                else if ( good && kind == "market" && f.size() == 5 )
                {
                    MarketLine m;
                    m.m_where = where;
                    for ( const std::string &d : list( 1 ) ) m.m_days = static_cast<uint8_t>( m.m_days | weekdayBits( d ) );
                    const auto cols = list( 2 );
                    m.m_stalls = list( 3 );
                    good = m.m_days != 0 && cols.size() == 2 && colourWord( cols[0], m.m_a ) && colourWord( cols[1], m.m_b ) &&
                           !m.m_stalls.empty() && list( 4 ).size() == 1;
                    if ( good )
                    {
                        m.m_buyers = list( 4 )[0];
                        out.m_customs.m_markets.push_back( std::move( m ) );
                    }
                }
                else if ( good && kind == "school" && f.size() == 5 )
                {
                    SchoolLine s;
                    s.m_where = where;
                    for ( const std::string &w : list( 1 ) )
                    {
                        Color c{};
                        good = good && colourWord( w, c );
                        s.m_tops.push_back( c );
                    }
                    const auto bottom = list( 2 ), cap = list( 3 ), guard = list( 4 );
                    good = good && !s.m_tops.empty() && bottom.size() == 1 && colourWord( bottom[0], s.m_bottom ) &&
                           cap.size() == 1 && ( cap[0] == "-" || colourWord( cap[0], s.m_cap ) ) && guard.size() == 1;
                    if ( cap.size() == 1 && cap[0] == "-" ) s.m_cap.a = 0;
                    if ( good )
                    {
                        s.m_guard = guard[0] == "-" ? "" : guard[0];
                        out.m_customs.m_schools.push_back( std::move( s ) );
                    }
                }
                else
                    good = false;
                if ( !good )
                {
                    ++out.m_errors;
                    TraceLog( LOG_WARNING, "SUNSTREAK: customs.txt: \"%s\"", line.c_str() );
                }
            }
            return out;
        } );
}

/**
 * @brief The most particular line of a list that holds at a place.
 * @param[in] lines  the lines
 * @param[in] place  the place
 * @return it, or nullptr
 */
template <typename Line> const Line *bestLine( const std::vector<Line> &lines, const PlaceIs &place )
{
    const Line *found = nullptr;
    int         best = 0;
    for ( const Line &l : lines )
        if ( const int rank = whereRank( l.m_where, place ); rank > best )
        {
            best = rank;
            found = &l;
        }
    return found;
}

}   // namespace

uint8_t weekdayBits( const std::string &text )
{
    uint8_t bits = 0;
    for ( const std::string &w : splitLine( text, ',' ) )
    {
        int day = -1;
        for ( int d = 0; d < 7; ++d )
            if ( w == DayNames[d] ) day = d;
        if ( day < 0 ) return 0;
        bits = static_cast<uint8_t>( bits | ( 1u << day ) );
    }
    return bits;
}

int readWhen( const std::vector<std::string> &words, size_t &i, When &when )
{
    const std::string &w = words[i];
    if ( w == "winter" )
        when.m_winter = true;
    else if ( w == "term" )
        when.m_term = true;
    else if ( w == "on" )
    {
        const uint8_t bits = i + 1 < words.size() ? weekdayBits( words[i + 1] ) : 0;
        if ( bits == 0 ) return -1;
        when.m_days = bits;
        ++i;
    }
    else if ( w == "from" )
    {
        if ( i + 3 >= words.size() || words[i + 2] != "to" || !hourWord( words[i + 1], when.m_from ) ||
             !hourWord( words[i + 3], when.m_to ) || when.m_from == when.m_to )
            return -1;
        i += 3;
    }
    else
        return 0;
    return 1;
}

bool longHoliday( float date, float lat )
{
    const float d = date - std::floor( date );
    if ( lat >= 0.0f ) return d >= 181.0f / 365.0f && d < 243.0f / 365.0f;   // July and August
    return d >= 348.0f / 365.0f || d < 31.0f / 365.0f;                       // mid-December and January
}

bool holds( const When &when, const Moment &moment )
{
    if ( !when.any() ) return true;
    if ( !moment.m_on ) return false;
    if ( when.m_days && !( when.m_days & ( 1u << moment.m_day ) ) ) return false;
    if ( when.m_from >= 0 )
    {
        const float h = moment.m_hour, from = static_cast<float>( when.m_from ), to = static_cast<float>( when.m_to );
        if ( from < to ? ( h < from || h >= to ) : ( h < from && h >= to ) ) return false;
    }
    if ( when.m_winter && !moment.m_winter ) return false;
    return !when.m_term || ( moment.m_day < 5 && !longHoliday( moment.m_date, moment.m_lat ) );
}

int Calendar::weekday( long stage ) const
{
    if ( m_forcedDay >= 0 ) return m_forcedDay;
    if ( m_seasons.m_mode == 0 ) return m_today;
    return static_cast<int>( ( hash64( m_seed * 31 + 0xDA7ull ) + static_cast<uint64_t>( std::max( 0L, stage ) ) ) % 7 );
}

Moment Calendar::at( const Track &track, double s ) const
{
    Moment    m;
    const int stage = track.stageAt( s );
    m.m_on = m_on;
    m.m_day = weekday( stage );
    m.m_date = m_seasons.dateAt( s );
    m.m_winter = m_forcedWinter;
    const BiomeMix mix = track.biomeMix( s );
    GeoPoint       where;
    const bool     located = placeLocation( mix.m_from, where );
    if ( located ) m.m_lat = where.m_lat;
    if ( m_forcedHour >= 0.0f )
        m.m_hour = m_forcedHour;
    else if ( m_timeOfDay >= 2 )
    {
        static const float fixed[4] = { 8.0f, 13.0f, 18.0f, 23.0f };
        m.m_hour = fixed[std::clamp( m_timeOfDay - 2, 0, 3 )];
    }
    else if ( m_timeOfDay == 1 && located )
    {   // The tour clock, as the sky shows it.
        const double utc = m_clockStart + ( s - m_startS ) / 10000.0;
        m.m_hour = static_cast<float>( std::fmod( utc + where.m_lon / 15.0 + 48.0, 24.0 ) );
    }
    else
    {   // The place keeps its own light: a low sun is a morning or an evening, the same for a stage.
        const Environment e = ui::environmentAt( track, s );
        const bool        morning = hash64( m_seed * 17 + static_cast<uint64_t>( stage ) ) % 2 == 0;
        m.m_hour = e.m_stars > 0.5f ? 23.0f : e.m_sunElevation < 14.0f ? ( morning ? 8.0f : 18.0f ) : 13.0f;
    }
    return m;
}

bool schoolTime( const Moment &moment )
{
    When morning, noon;
    morning.m_term = noon.m_term = true;
    morning.m_from = 7;
    morning.m_to = 9;
    noon.m_from = 12;
    noon.m_to = 15;
    return holds( morning, moment ) || holds( noon, moment );
}

void forceCalendar( Calendar &calendar, const char *text )
{
    if ( !text || !*text ) return;
    for ( const std::string &w : splitLine( text, ' ' ) )
    {
        int8_t hour = 0;
        if ( const uint8_t bits = weekdayBits( w ) )
        {
            for ( int d = 0; d < 7; ++d )
                if ( bits & ( 1u << d ) ) calendar.m_forcedDay = d;
        }
        else if ( w == "winter" )
            calendar.m_forcedWinter = true;
        else if ( w == "crowd" )   // for pictures: every new vehicle is one that drives at its time
            calendar.m_crowd = true;
        else if ( w == "wedding" )
            calendar.m_weddingNow = true;
        else if ( hourWord( w, hour ) )
            calendar.m_forcedHour = static_cast<float>( hour );
        else
            continue;
        calendar.m_on = true;
    }
}

const Customs &customs()
{
    return customsData().m_customs;
}

int customsErrors()
{
    return customsData().m_errors;
}

const WeddingLine *weddingAt( const PlaceIs &place )
{
    return bestLine( customs().m_weddings, place );
}

const MarketLine *marketAt( const PlaceIs &place )
{
    return bestLine( customs().m_markets, place );
}

const SchoolLine *schoolAt( const PlaceIs &place )
{
    return bestLine( customs().m_schools, place );
}

MarketSpot marketSpot( const Track &track, const Calendar &calendar, const PlaceIs &place, long j )
{
    MarketSpot     out;
    const uint64_t seed = track.seed();
    if ( !calendar.m_on || j < 0 || !inVillage( seed, j ) ) return out;
    const MarketLine *line = marketAt( place );
    if ( !line ) return out;
    // The village's middle.
    long a = j, b = j;
    while ( a > 0 && j - a < 130 && inVillage( seed, a - 1 ) ) --a;
    while ( b - j < 130 && inVillage( seed, b + 1 ) ) ++b;
    const long mid = ( a + b ) / 2;
    const long n = 3 + static_cast<long>( hash64( seed + 0x3A27ull + static_cast<uint64_t>( a ) ) % 5 );
    const long d = j - ( mid - ( n - 1 ) );
    if ( d < -1 || d > 2 * ( n - 1 ) + 1 ) return out;
    const Moment moment = calendar.at( track, static_cast<double>( mid ) * SegmentLength );
    if ( !( line->m_days & ( 1u << moment.m_day ) ) || moment.m_hour < 6.0f || moment.m_hour >= 19.0f ) return out;
    out.m_line = line;
    out.m_stall = d >= 0 && d <= 2 * ( n - 1 ) && d % 2 == 0;
    out.m_index = static_cast<int>( d / 2 );
    return out;
}

TownMarket townMarket( const Track &track, int stage )
{
    const uint64_t h = hash64( track.seed() + 0x70A1ull + static_cast<uint64_t>( stage ) );
    TownMarket     m;
    m.m_count = 12 + static_cast<long>( h % 19 );   // 60 to 150 m
    const long room = std::max( 0L, track.stageSegments( stage ) - m.m_count );
    m.m_from = track.stageSegment( stage ) + room * ( 25 + static_cast<long>( ( h >> 8 ) % 50 ) ) / 100;
    m.m_side = ( h >> 20 ) % 2 ? 1.0f : -1.0f;
    return m;
}

MarketSpot townMarketSpot( const Track &track, const Calendar &calendar, const PlaceIs &place, long j, float side )
{
    MarketSpot out;
    if ( !calendar.m_on || j < 0 ) return out;
    const TownMarket m = townMarket( track, track.stageAt( static_cast<double>( j ) * SegmentLength ) );
    const long       d = j - m.m_from;
    if ( side != m.m_side || d < 0 || d >= m.m_count ) return out;
    const MarketLine *line = marketAt( place );
    if ( !line ) return out;
    const Moment moment = calendar.at( track, static_cast<double>( m.m_from + m.m_count / 2 ) * SegmentLength );
    if ( !( line->m_days & ( 1u << moment.m_day ) ) || moment.m_hour < 6.0f || moment.m_hour >= 19.0f ) return out;
    out.m_line = line;
    out.m_stall = d % 2 == 0;
    out.m_index = static_cast<int>( d / 2 );
    return out;
}

}   // namespace sunstreak
