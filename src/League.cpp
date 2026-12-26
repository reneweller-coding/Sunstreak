/**
 * @file League.cpp
 * @brief The league's data, calendar, table and races without a player.
 * @author Rene Weller
 */
#include "League.h"

#include "Data.h"
#include "Models.h"

#include <algorithm>
#include <cstdlib>
#include <sstream>

namespace sunstreak
{

namespace
{

/** @brief What data/league.txt holds. */
struct LeagueData
{
    std::vector<Venue>                                    m_venues;   ///< where to race
    std::array<std::vector<LeagueRival>, LeagueDivisions> m_rivals;   ///< who, per division
};

const char *TraitWords[] = { "",       "RAIN",     "SLIPSTREAM", "LATE_BRAKER", "ROCKET",
                             "STEADY", "DEFENDER", "NIGHT_OWL",  "GOAT",        "HOTHEAD" };   ///< as the data writes them

/**
 * @brief Reads data/league.txt.
 * @return its contents
 */
LeagueData readLeague()
{
    static const char *kinds[] = { "CITY", "PASS", "WET", "DRY", "COAST", "OPEN" };
    static const char *skies[] = { "CLEAR", "RAIN", "SNOW", "FOG" };
    LeagueData         d;
    for ( const std::string &line : dataLines( dataText( "league.txt" ) ) )
    {
        const std::vector<std::string> p = splitLine( line, '|' );
        if ( p.size() >= 7 && p[0] == "venue" )
        {
            Venue v;
            v.m_place = p[1];
            for ( int i = 0; i < static_cast<int>( VenueE::COUNT ); ++i )
                if ( p[2] == kinds[i] ) v.m_kind = static_cast<VenueE>( i );
            v.m_continent = p[3];
            v.m_month = std::clamp( std::atoi( p[4].c_str() ), 1, 12 );
            v.m_hour = std::clamp( std::atoi( p[5].c_str() ), 0, 23 );
            for ( int i = 0; i < 4; ++i )
                if ( p[6] == skies[i] ) v.m_skies = static_cast<SkiesE>( i );
            d.m_venues.push_back( v );
        }
        else if ( p.size() >= 12 && p[0] == "rival" )
        {
            const int div = std::atoi( p[1].c_str() );
            if ( div < 0 || div >= LeagueDivisions ) continue;
            LeagueRival r;
            r.m_name = p[2];
            r.m_country = p[3];
            r.m_car = std::clamp( std::atoi( p[4].c_str() ), 0, CarCount - 1 );
            r.m_bike = std::clamp( std::atoi( p[5].c_str() ), 0, BikeCount - 1 );
            r.m_paint = std::clamp( std::atoi( p[6].c_str() ), 0, PaintCount - 1 );
            for ( int i = 1; i < static_cast<int>( TraitE::COUNT ); ++i )
                if ( p[7] == TraitWords[i] ) r.m_trait = static_cast<TraitE>( i );
            r.m_about = p[8];
            r.m_before = p[9];
            r.m_won = p[10];
            r.m_lost = p.size() > 11 ? p[11] : "";
            d.m_rivals[static_cast<size_t>( div )].push_back( r );
        }
    }
    for ( auto &list : d.m_rivals ) list.resize( RivalCount );
    return d;
}

/** @return data/league.txt, read once */
const LeagueData &league()
{
    static DataCache<LeagueData> cache;
    return cache.get( readLeague );
}

}   // namespace

const std::vector<Venue> &leagueVenues()
{
    return league().m_venues;
}

const std::vector<LeagueRival> &leagueRivals( int division )
{
    return league().m_rivals[static_cast<size_t>( std::clamp( division, 0, LeagueDivisions - 1 ) )];
}

std::array<LeagueRound, LeagueRounds> leagueCalendar( uint64_t seed )
{
    const std::vector<Venue> &all = leagueVenues();
    std::array<LeagueRound, LeagueRounds> out{};
    if ( all.size() < LeagueRounds ) return out;
    Rng                rng( seed * 31 + 5 );
    std::vector<Venue> picked;
    for ( int tries = 0; tries < 200; ++tries )
    {
        std::vector<Venue> pool = all;
        for ( size_t i = pool.size() - 1; i > 0; --i )
            std::swap( pool[i], pool[static_cast<size_t>( rng.rangeInt( 0, static_cast<int>( i ) ) )] );
        picked.clear();
        auto take = [&]( auto &&wanted )
        {
            for ( size_t i = 0; i < pool.size(); ++i )
            {
                if ( !wanted( pool[i] ) ) continue;
                picked.push_back( pool[i] );
                pool.erase( pool.begin() + static_cast<long>( i ) );
                return;
            }
        };
        for ( VenueE k : { VenueE::CITY, VenueE::PASS, VenueE::WET, VenueE::DRY, VenueE::COAST } )
            take( [k]( const Venue &v ) { return v.m_kind == k; } );
        while ( picked.size() < LeagueRounds && !pool.empty() ) take( []( const Venue & ) { return true; } );
        std::vector<std::string> continents;
        for ( const Venue &v : picked )
            if ( std::find( continents.begin(), continents.end(), v.m_continent ) == continents.end() )
                continents.push_back( v.m_continent );
        if ( picked.size() == LeagueRounds && continents.size() >= 5 ) break;
    }
    if ( picked.size() < LeagueRounds ) return out;
    for ( int i = LeagueRounds - 1; i > 0; --i )
        std::swap( picked[static_cast<size_t>( i )], picked[static_cast<size_t>( rng.rangeInt( 0, i ) )] );
    for ( int i = 0; i < LeagueRounds; ++i )
    {
        LeagueRound &r = out[static_cast<size_t>( i )];
        r.m_venue = picked[static_cast<size_t>( i )];
        r.m_length = 8000.0 + 500.0 * rng.rangeInt( 0, 14 );
        r.m_seed = ( hash64( seed * 131 + static_cast<uint64_t>( i ) + 977 ) & 0x1FFFFFFFull ) | 1ull;
    }
    return out;
}

TrackParams leagueTrack( const LeagueRound &round )
{
    TrackParams p;
    p.m_biome = std::max( 0, biomeId( round.m_venue.m_place ) );
    p.m_length = round.m_length;
    p.m_startLine = 100.0;
    p.m_traffic = 0;
    p.m_obstacles = 0;
    return p;
}

RaceConditions leagueConditions( const LeagueRound &round )
{
    RaceConditions c;
    c.m_night = round.m_venue.m_hour >= 20 || round.m_venue.m_hour < 6;
    c.m_mountain = round.m_venue.m_kind == VenueE::PASS;
    return c;
}

float leaguePace( int division, float rivals )
{
    static const float pace[LeagueDivisions] = { 0.93f, 0.975f, 1.015f };
    return pace[std::clamp( division, 0, LeagueDivisions - 1 )] * rivals;
}

void leagueField( Race &race, const LeagueSeason &season, bool bikes )
{
    static const float errs[LeagueDivisions] = { 1.0f / 35.0f, 1.0f / 80.0f, 1.0f / 220.0f };
    const int          div = std::clamp( season.m_division, 0, LeagueDivisions - 1 );
    const std::vector<LeagueRival> &list = leagueRivals( div );
    race.newChampionship( season.m_seed + static_cast<uint64_t>( season.m_round ) * 71 );
    race.m_equalMachines = bikes;
    Rng skill( season.m_seed ^ 0x5C1Cull );   // the same drivers are quick all season
    for ( int i = 0; i < RivalCount; ++i )
    {
        const LeagueRival &r = list[static_cast<size_t>( i )];
        Driver            &d = race.m_drivers[static_cast<size_t>( i )];
        d.m_name = r.m_name;
        d.m_car = bikes ? CarCount + r.m_bike : r.m_car;
        d.m_paint = r.m_paint;
        d.m_trait = r.m_trait;
        d.m_skill = skill.range( 0.91f, 1.0f );
        d.m_mistake = errs[div] * ( r.m_trait == TraitE::HOTHEAD ? 3.0f : r.m_trait == TraitE::STEADY ? 0.0f : 1.0f );
        d.m_points = season.m_points[static_cast<size_t>( i + 1 )];
    }
    race.m_playerPoints = season.m_points[0];
    race.m_round = std::max( 0, season.m_round );
    race.m_playerSlot = season.gridSlot();
}

std::vector<ResultLine> simulateRace( Race &race, Track &track, float pace )
{
    race.m_solo = true;
    race.m_playerSlot = RivalCount;
    PlayerCar car;
    car.reset( carSpec( 0 ), 0.0, 0.0f, track );
    race.grid( track, car, pace );
    car.m_s = 0.0;
    car.m_x = 1000.0f;
    constexpr float Step = 1.0f / 40.0f;
    RaceEvents      ev;
    float           time = 0.0f;
    bool            all = false;
    while ( !all && time < 600.0f )
    {
        double far = 0.0;
        for ( const Rival &r : race.m_rivals ) far = std::max( far, r.m_s );
        track.generateTo( far + 2000.0 );
        race.update( Step, time, track, car, ev, true );
        time += Step;
        all = true;
        for ( const Rival &r : race.m_rivals ) all = all && r.m_finished;
    }
    car.m_s = race.m_finishS;
    std::vector<ResultLine> lines = race.finish( time );
    std::erase_if( lines, []( const ResultLine &l ) { return l.m_driver < 0; } );
    for ( size_t i = 0; i < lines.size(); ++i ) lines[i].m_points = pointsFor( static_cast<int>( i ) + 1 );
    race.m_solo = false;
    return lines;
}

void LeagueSeason::start( uint64_t seed )
{
    m_seed = seed;
    m_round = 0;
    m_points.fill( 0 );
    m_winner.fill( -2 );
    m_place.fill( 0 );
}

std::string LeagueSeason::text() const
{
    std::ostringstream o;
    o << m_division << ' ' << m_seed << ' ' << m_round;
    for ( int p : m_points ) o << ' ' << p;
    for ( int w : m_winner ) o << ' ' << w;
    for ( int p : m_place ) o << ' ' << p;
    return o.str();
}

void LeagueSeason::read( const std::string &line )
{
    std::istringstream in( line );
    LeagueSeason       s;
    in >> s.m_division >> s.m_seed >> s.m_round;
    for ( int &p : s.m_points ) in >> p;
    for ( int &w : s.m_winner ) in >> w;
    for ( int &p : s.m_place ) in >> p;
    if ( !in ) return;
    s.m_division = std::clamp( s.m_division, 0, LeagueDivisions - 1 );
    s.m_round = std::clamp( s.m_round, -1, LeagueRounds );
    for ( int &w : s.m_winner ) w = std::clamp( w, -2, RivalCount - 1 );
    *this = s;
}

void LeagueSeason::score( const std::vector<ResultLine> &lines, int sector )
{
    if ( !running() ) return;
    for ( size_t i = 0; i < lines.size(); ++i )
    {
        m_points[static_cast<size_t>( lines[i].m_driver + 1 )] += pointsFor( static_cast<int>( i ) + 1 );
        if ( lines[i].m_driver < 0 ) m_place[static_cast<size_t>( m_round )] = static_cast<int>( i ) + 1;
    }
    if ( sector >= -1 ) ++m_points[static_cast<size_t>( sector + 1 )];
    if ( !lines.empty() ) m_winner[static_cast<size_t>( m_round )] = lines.front().m_driver;
    ++m_round;
}

std::vector<std::pair<int, int>> LeagueSeason::table() const
{
    std::vector<std::pair<int, int>> t;
    for ( int i = 0; i < LeagueEntrants; ++i ) t.emplace_back( i - 1, m_points[static_cast<size_t>( i )] );
    std::stable_sort( t.begin(), t.end(), []( const auto &a, const auto &b ) { return a.second > b.second; } );
    return t;
}

int LeagueSeason::playerPlace() const
{
    const auto t = table();
    for ( size_t i = 0; i < t.size(); ++i )
        if ( t[i].first < 0 ) return static_cast<int>( i ) + 1;
    return LeagueEntrants;
}

int LeagueSeason::opponent() const
{
    // Before the first race there is no table: somebody of the season's own.
    if ( m_round <= 0 ) return static_cast<int>( hash64( m_seed + 11 ) % RivalCount );
    const auto t = table();
    const int  at = playerPlace() - 1;
    const int  above = at > 0 ? at - 1 : -1, below = at + 1 < static_cast<int>( t.size() ) ? at + 1 : -1;
    const int  mine = t[static_cast<size_t>( at )].second;
    if ( above < 0 ) return t[static_cast<size_t>( below )].first;
    if ( below < 0 ) return t[static_cast<size_t>( above )].first;
    return t[static_cast<size_t>( above )].second - mine <= mine - t[static_cast<size_t>( below )].second
               ? t[static_cast<size_t>( above )].first
               : t[static_cast<size_t>( below )].first;
}

int LeagueSeason::gridSlot() const
{
    // The first race from the back; later the last six places in the reverse order of the table.
    if ( m_round <= 0 ) return RivalCount;
    return RivalCount - std::min( playerPlace() - 1, 5 );
}

int LeagueSeason::close()
{
    const int was = m_division, place = playerPlace();
    if ( place <= 3 ) m_division = std::min( m_division + 1, LeagueDivisions - 1 );
    if ( place > LeagueEntrants - 3 ) m_division = std::max( m_division - 1, 0 );
    m_round = -1;
    return was;
}

const char *divisionName( int division )
{
    static const char *names[] = { "ROOKIE LEAGUE", "CONTINENTAL SERIES", "WORLD CHAMPIONSHIP" };
    return names[std::clamp( division, 0, LeagueDivisions - 1 )];
}

const char *traitName( TraitE trait )
{
    static const char *names[] = { "",       "RAIN SPECIALIST", "SLIPSTREAMER", "LATE BRAKER",   "ROCKET START",
                                   "STEADY", "DEFENDER",        "NIGHT OWL",    "MOUNTAIN GOAT", "HOTHEAD" };
    return names[std::min( static_cast<int>( trait ), static_cast<int>( TraitE::COUNT ) - 1 )];
}

const char *venueName( VenueE kind )
{
    static const char *names[] = { "CITY BY NIGHT", "MOUNTAIN ROAD", "WET RACE", "DRY LANDS", "COAST", "OPEN ROAD" };
    return names[std::min( static_cast<int>( kind ), static_cast<int>( VenueE::COUNT ) - 1 )];
}

const char *skiesName( SkiesE skies )
{
    static const char *names[] = { "DRY", "RAIN", "SNOW", "FOG" };
    return names[static_cast<int>( skies ) % 4];
}

}   // namespace sunstreak
