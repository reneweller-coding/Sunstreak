/**
 * @file Records.cpp
 * @brief Track codes, the records file, unlocks and ghosts.
 * @author Rene Weller
 */
#include "Records.h"

#include "Lang.h"
#include "Clubs.h"

#include "Data.h"
#include "Rng.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string_view>
#include <unordered_set>

namespace sunstreak
{

namespace
{

const char *Alphabet = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";   ///< Crockford's base 32

/**
 * @brief A Track Lab value in four bits.
 * @param[in] v  -1 automatic, else 0..9
 * @return 15 or v
 */
uint64_t nibble( int v )
{
    return v < 0 ? 15u : static_cast<uint64_t>( std::min( v, 9 ) );
}

/**
 * @brief Four bits back to a Track Lab value.
 * @param[in]  bits  the bits
 * @param[out] v     -1 automatic, else 0..9
 * @return false if the bits are no valid value
 */
bool fromNibble( uint64_t bits, int &v )
{
    if ( bits == 15 )
    {
        v = -1;
        return true;
    }
    v = static_cast<int>( bits );
    return bits <= 9;
}

/** @brief A code's bits: up to 128, written at the bottom and read back from the bottom. */
struct Bits
{
    uint64_t m_hi = 0;   ///< the upper word
    uint64_t m_lo = 0;   ///< the lower word

    /**
     * @brief Shifts n bits in at the bottom.
     * @param[in] v  the value
     * @param[in] n  1..63 bits
     */
    void push( uint64_t v, int n )
    {
        m_hi = ( m_hi << n ) | ( m_lo >> ( 64 - n ) );
        m_lo = ( m_lo << n ) | ( v & ( ( 1ull << n ) - 1 ) );
    }

    /**
     * @brief Takes n bits off the bottom.
     * @param[in] n  1..63 bits
     * @return them
     */
    uint64_t pop( int n )
    {
        const uint64_t v = m_lo & ( ( 1ull << n ) - 1 );
        m_lo = ( m_lo >> n ) | ( m_hi << ( 64 - n ) );
        m_hi >>= n;
        return v;
    }

    /**
     * @brief The five bits of one symbol.
     * @param[in] i  the symbol, 0 the lowest
     * @return 0..31
     */
    uint64_t symbol( int i ) const
    {
        const int s = 5 * i;
        if ( s >= 64 ) return ( m_hi >> ( s - 64 ) ) & 31;
        return ( ( m_lo >> s ) | ( s ? m_hi << ( 64 - s ) : 0 ) ) & 31;
    }

    /**
     * @brief A check value of everything so far.
     * @return eight bits
     */
    uint64_t check() const { return hash64( m_hi * 0x9E3779B97F4A7C15ull ^ m_lo ^ 0xC0DEull ) & 255; }
};

constexpr int      CodeVersion = 1;      ///< the layout of the fifteen-symbol codes
constexpr int      CodeVersion2 = 2;     ///< the layout of the sixteen-symbol codes (twelve bits of scenery)
constexpr uint64_t CodeWorld = 510;      ///< scenery field: the world tour
constexpr uint64_t CodeMixed = 511;      ///< scenery field: all biomes mixed
constexpr uint64_t CodeWorld2 = 4094;    ///< scenery field of the long codes: the world tour
constexpr uint64_t CodeMixed2 = 4095;    ///< scenery field of the long codes: all biomes mixed
constexpr uint64_t CodeRandom2 = 4093;   ///< scenery field of the long codes: the random world tour

/**
 * @brief Reads the old twelve-symbol codes (before the world tour): seed, five values, a biome in six bits.
 * @param[in]  v      the 60 bits
 * @param[out] setup  the track
 * @return false if the bits are no valid code
 */
bool decodeLegacy( uint64_t v, TrackSetup &setup )
{
    TrackSetup out;
    out.m_race = v & 1u;
    v >>= 1;
    const uint64_t len = v & 15u;
    v >>= 4;
    const uint64_t biome = v & 63u;
    v >>= 6;
    int values[5];
    for ( int i = 4; i >= 0; --i )
    {
        if ( !fromNibble( v & 15u, values[i] ) ) return false;
        v >>= 4;
    }
    out.m_seed = v & 0x1FFFFFFFull;
    if ( out.m_seed == 0 ) out.m_seed = 1;
    if ( biome != 63 && biome >= static_cast<uint64_t>( biomeCount() ) ) return false;
    out.m_params.m_curvy = values[0];
    out.m_params.m_sharp = values[1];
    out.m_params.m_hilly = values[2];
    out.m_params.m_traffic = values[3];
    out.m_params.m_obstacles = values[4];
    out.m_params.m_biome = biome == 63 ? SceneryMixed : static_cast<int>( biome );
    out.m_params.m_length = static_cast<double>( len ) * 2500.0;
    if ( out.m_race && len == 0 ) return false;
    setup = out;
    return true;
}

}   // namespace

std::string encodeTrack( const TrackSetup &setup )
{
    const TrackParams &p = setup.m_params;
    // The places past the nine-bit field take the long code; everything else keeps the codes of earlier versions.
    const bool random = p.m_biome == SceneryWorld && p.m_randomTour;
    const bool wide = random || p.m_biome >= static_cast<int>( CodeWorld );
    Bits       b;
    if ( wide ) b.push( 0, 2 );
    b.push( wide ? CodeVersion2 : CodeVersion, 4 );
    b.push( setup.m_seed & 0x1FFFFFFFull, 29 );
    for ( int v : { p.m_curvy, p.m_sharp, p.m_hilly, p.m_traffic, p.m_obstacles } ) b.push( nibble( v ), 4 );
    if ( wide )
        b.push( random ? CodeRandom2 : static_cast<uint64_t>( std::min( p.m_biome, MaxBiomes - 4 ) ), 12 );
    else
        b.push( p.m_biome >= 0              ? static_cast<uint64_t>( p.m_biome )
                : p.m_biome == SceneryWorld ? CodeWorld
                                            : CodeMixed,
                9 );
    b.push( p.m_length > 0.0 ? static_cast<uint64_t>( std::clamp( std::lround( p.m_length / 2500.0 ), 1L, 15L ) ) : 0u,
            4 );
    b.push( setup.m_race ? 1u : 0u, 1 );
    b.push( b.check(), 8 );
    std::string s;
    const int   symbols = wide ? 16 : 15;
    for ( int i = symbols - 1; i >= 0; --i )
    {
        s += Alphabet[b.symbol( i )];
        if ( wide ? ( i == 12 || i == 8 || i == 4 ) : ( i == 10 || i == 5 ) ) s += '-';
    }
    return s;
}

bool decodeTrack( const std::string &code, TrackSetup &setup )
{
    Bits     b;
    uint64_t legacy = 0;
    int      n = 0;
    for ( char c : code )
    {
        if ( c == '-' || c == ' ' ) continue;
        c = static_cast<char>( std::toupper( static_cast<unsigned char>( c ) ) );
        if ( c == 'O' ) c = '0';
        if ( c == 'I' || c == 'L' ) c = '1';
        const char *pos = std::strchr( Alphabet, c );
        if ( !pos || c == 0 ) return false;
        b.push( static_cast<uint64_t>( pos - Alphabet ), 5 );
        legacy = ( legacy << 5 ) | static_cast<uint64_t>( pos - Alphabet );
        if ( ++n > 16 ) return false;
    }
    if ( n == 12 ) return decodeLegacy( legacy, setup );
    if ( n != 15 && n != 16 ) return false;
    const bool     wide = n == 16;
    const uint64_t check = b.pop( 8 );
    if ( check != b.check() ) return false;
    TrackSetup out;
    out.m_race = b.pop( 1 );
    const uint64_t len = b.pop( 4 );
    const uint64_t scenery = b.pop( wide ? 12 : 9 );
    int            values[5];
    for ( int i = 4; i >= 0; --i )
        if ( !fromNibble( b.pop( 4 ), values[i] ) ) return false;
    out.m_seed = b.pop( 29 );
    if ( b.pop( 4 ) != static_cast<uint64_t>( wide ? CodeVersion2 : CodeVersion ) ) return false;
    if ( wide && b.pop( 2 ) != 0 ) return false;
    if ( out.m_seed == 0 ) out.m_seed = 1;
    const uint64_t world = wide ? CodeWorld2 : CodeWorld, mixed = wide ? CodeMixed2 : CodeMixed;
    const bool     random = wide && scenery == CodeRandom2;
    if ( scenery < world && scenery >= static_cast<uint64_t>( biomeCount() ) && !random ) return false;
    out.m_params.m_curvy = values[0];
    out.m_params.m_sharp = values[1];
    out.m_params.m_hilly = values[2];
    out.m_params.m_traffic = values[3];
    out.m_params.m_obstacles = values[4];
    out.m_params.m_biome = scenery == world || random ? SceneryWorld
                           : scenery == mixed         ? SceneryMixed
                                                      : static_cast<int>( scenery );
    out.m_params.m_randomTour = random;
    out.m_params.m_length = static_cast<double>( len ) * 2500.0;
    if ( out.m_race && len == 0 ) return false;
    setup = out;
    return true;
}

namespace
{

/**
 * @brief Reads a set of biome bits written as 128 hex digits (bit 511 first; the files of earlier versions).
 * @param[in]  val   the digits
 * @param[out] bits  the set (bits are added)
 */
void readBits( const std::string &val, std::bitset<MaxBiomes> &bits )
{
    const size_t n = std::min<size_t>( val.size(), 128 );
    for ( size_t i = 0; i < n; ++i )
    {
        const int d =
            std::isdigit( static_cast<unsigned char>( val[i] ) ) ? val[i] - '0' : std::toupper( val[i] ) - 'A' + 10;
        for ( int k = 0; k < 4; ++k )
            if ( d & ( 8 >> k ) ) bits.set( n * 4 - 1 - i * 4 - static_cast<size_t>( k ) );
    }
}

/**
 * @brief Reads a set of places written as their IDs; names the data no longer has are dropped.
 * @param[in]  val   "TUSCANY,PARIS,..."
 * @param[out] bits  the set (bits are added)
 */
void readNames( const std::string &val, std::bitset<MaxBiomes> &bits )
{
    std::stringstream ss( val );
    std::string       name;
    while ( std::getline( ss, name, ',' ) )
    {
        const int id = biomeId( name );
        if ( id >= 0 && id < MaxBiomes ) bits.set( static_cast<size_t>( id ) );
    }
}

/**
 * @brief Writes a set of places as their IDs, so new places in the data files never move them.
 * @param[in,out] out   the stream
 * @param[in]     bits  the set
 */
void writeNames( std::ostream &out, const std::bitset<MaxBiomes> &bits )
{
    bool first = true;
    for ( int i = 0; i < biomeCount() && i < MaxBiomes; ++i )
    {
        if ( !bits.test( static_cast<size_t>( i ) ) ) continue;
        out << ( first ? "" : "," ) << biomeKey( static_cast<BiomeE>( i ) );
        first = false;
    }
    out << "\n";
}

/** @brief What the paints from SUN YELLOW on cost, in career points (0: unlocked otherwise). */
constexpr int64_t PaintPoints[PaintCount] = { 0,     0,      0,      0,      0,      25000,  50000,
                                              75000, 100000, 150000, 200000, 300000, 400000, 0 };
constexpr int64_t RimPoints[RimCount] = {
    0, 10000, 30000, 60000, 120000, 180000, 250000
};   ///< rims, in career points
constexpr int64_t DecalPoints[DecalCount] = {
    0, 20000, 40000, 80000, 120000, 200000, 0
};   ///< decals, in career points
constexpr int GlobeCountries = 50;   ///< countries seen for the GLOBE decal

/**
 * @brief A number of points as text.
 * @param[in] points  the number
 * @return e.g. "25 000 POINTS"
 */
std::string groupedPoints( int64_t points )
{
    std::string digits = std::to_string( points ), out;
    for ( size_t i = 0; i < digits.size(); ++i )
    {
        if ( i > 0 && ( digits.size() - i ) % 3 == 0 ) out += ' ';
        out += digits[i];
    }
    return out + " " + lang::text( "POINTS" );
}

}   // namespace

void Records::load( const std::string &path )
{
    std::ifstream in( path );
    std::string   line;
    while ( std::getline( in, line ) )
    {
        const auto eq = line.find( '=' );
        if ( eq == std::string::npos ) continue;
        const std::string key = line.substr( 0, eq ), val = line.substr( eq + 1 );
        try
        {
            if ( key == "total_km" )
                m_totalKm = std::stod( val );
            else if ( key == "titles" )
                m_titles = std::stoi( val );
            else if ( key == "pole" )
                m_pole = val == "1";
            else if ( key == "best_place" )
                m_bestPlace = std::stoi( val );
            else if ( key == "seen" )
                m_seen |= std::bitset<MaxBiomes>( std::stoull( val ) );
            else if ( key == "seen2" )
                readBits( val, m_seen );
            else if ( key == "postcards" )
                readBits( val, m_postcards );
            else if ( key == "seen3" )
                readNames( val, m_seen );
            else if ( key == "tourat" )
                m_tourAt = val;
            else if ( key == "album" )
            {
                std::stringstream ss( val );
                std::string       name;
                m_album.clear();
                while ( std::getline( ss, name, ',' ) )
                    if ( !name.empty() ) m_album.push_back( name );
            }
            else if ( key == "journeys15" )
            {
                std::stringstream ss( val );
                std::string       t;
                m_journeyBest.clear();
                while ( std::getline( ss, t, ',' ) ) m_journeyBest.push_back( std::atof( t.c_str() ) );
            }
            else if ( key == "journey" )
            {
                std::stringstream ss( val );
                std::string       name;
                m_journey.clear();
                while ( std::getline( ss, name, ',' ) )
                    if ( !name.empty() ) m_journey.push_back( name );
            }
            else if ( key == "cards3" )
                readNames( val, m_postcards );
            else if ( key == "leaguecars" )
                m_leagueCars = val;
            else if ( key == "leaguebikes" )
                m_leagueBikes = val;
            else if ( key == "trophies" || key == "leaguewins" )
            {
                std::vector<std::string> &list = key == "trophies" ? m_trophies : m_leagueWins;
                std::stringstream         ss( val );
                std::string               entry;
                list.clear();
                while ( std::getline( ss, entry, ',' ) )
                    if ( !entry.empty() ) list.push_back( entry );
            }
            else if ( key == "stats" )
            {
                std::stringstream ss( val );
                std::string       v[9];
                for ( std::string &s : v ) std::getline( ss, s, '|' );
                m_escapes = std::atoi( v[0].c_str() );
                m_caught = std::atoi( v[1].c_str() );
                m_delivered = std::atoi( v[2].c_str() );
                m_gaveWay = std::atoi( v[3].c_str() );
                m_aquaplanes = std::atoi( v[4].c_str() );
                m_heroWins = std::atoi( v[5].c_str() );
                m_heroLosses = std::atoi( v[6].c_str() );
                m_trainWins = std::atoi( v[7].c_str() );
                m_jobs = std::atoi( v[8].c_str() );
            }
            else if ( key == "drift" )
            {
                std::stringstream ss( val );
                std::string       v[4];
                for ( std::string &s : v ) std::getline( ss, s, '|' );
                m_driftMetres = std::atoi( v[0].c_str() );
                m_longestDrift = std::atoi( v[1].c_str() );
                m_draftPasses = std::atoi( v[2].c_str() );
                m_closeCalls = std::atoi( v[3].c_str() );
            }
            else if ( key == "career" )
            {
                std::stringstream ss( val );
                std::string       v[3];
                for ( std::string &s : v ) std::getline( ss, s, '|' );
                m_careerJobs = std::atoi( v[0].c_str() );
                m_careerRank = std::atoi( v[1].c_str() );
                m_careerSpecials = std::atoi( v[2].c_str() );
            }
            else if ( key == "stats2" )
            {
                std::stringstream ss( val );
                std::string       v[3];
                for ( std::string &s : v ) std::getline( ss, s, '|' );
                m_overtakesAll = std::atoi( v[0].c_str() );
                m_randomStages = std::atoi( v[1].c_str() );
                m_randomRounds = std::atoi( v[2].c_str() );
            }
            else if ( key == "legenddrifts" )
            {
                std::stringstream ss( val );
                std::string       item;
                m_legendDrift.clear();
                while ( std::getline( ss, item, ',' ) )
                {
                    const auto bar = item.find( '|' );
                    if ( bar != std::string::npos )
                        m_legendDrift.emplace_back( item.substr( 0, bar ), std::atoi( item.c_str() + bar + 1 ) );
                }
            }
            else if ( key == "legends" )
            {
                std::stringstream ss( val );
                std::string       item;
                m_legendBest.clear();
                while ( std::getline( ss, item, ',' ) )
                {
                    const auto bar = item.find( '|' );
                    if ( bar != std::string::npos )
                        m_legendBest.emplace_back( item.substr( 0, bar ), std::atof( item.c_str() + bar + 1 ) );
                }
            }
            else if ( key == "planned" )
            {
                std::stringstream ss( val );
                std::string       item;
                m_planned.clear();
                while ( std::getline( ss, item, ',' ) )
                {
                    const auto bar = item.find( '|' );
                    if ( bar != std::string::npos )
                        m_planned.emplace_back( item.substr( 0, bar ), std::atof( item.c_str() + bar + 1 ) );
                }
            }
            else if ( key == "escaped" || key == "hitchfrom" || key == "achieved" || key == "festivals" ||
                      key == "randomtour" || key == "patches" || key == "stickers" || key == "souvenirs" )
            {
                std::vector<std::string> &list = key == "escaped"      ? m_escapedFrom
                                                 : key == "hitchfrom"  ? m_hitchFrom
                                                 : key == "festivals"  ? m_festivals
                                                 : key == "randomtour" ? m_randomCountries
                                                 : key == "patches"    ? m_patches
                                                 : key == "stickers"   ? m_stickers
                                                 : key == "souvenirs"  ? m_souvenirs
                                                                       : m_achieved;
                std::stringstream         ss( val );
                std::string               name;
                list.clear();
                while ( std::getline( ss, name, ',' ) )
                    if ( !name.empty() && ( key != "patches" || clubIndex( name ) >= 0 ) ) list.push_back( name );
            }
            else if ( key == "dirt" )
                m_dirt = val;
            else if ( key == "points" )
                m_points = std::max<int64_t>( 0, std::stoll( val ) );
            else if ( key == "daily" )
            {
                std::stringstream ss( val );
                std::string       date, best, days;
                std::getline( ss, date, '|' );
                std::getline( ss, best, '|' );
                std::getline( ss, days, '|' );
                m_dailyDate = std::stoi( date );
                m_dailyBest = std::stoll( best );
                m_dailyDays = std::stoi( days );
            }
            else if ( key == "rally15" )
            {
                const auto   bar = val.find( '|' );
                const size_t i = static_cast<size_t>( std::stoi( val.substr( 0, bar ) ) );
                if ( i < 64 )
                {
                    if ( m_rallyBest.size() <= i ) m_rallyBest.resize( i + 1, 0.0 );
                    m_rallyBest[i] = std::stod( val.substr( bar + 1 ) );
                }
            }
            else if ( key == "top" && m_top.size() < 10 )
            {
                std::stringstream ss( val );
                ScoreEntry        e;
                std::string       score, dist;
                std::getline( ss, e.m_initials, '|' );
                std::getline( ss, score, '|' );
                std::getline( ss, dist, '|' );
                std::getline( ss, e.m_code, '|' );
                e.m_score = std::stoll( score );
                e.m_distance = std::stod( dist );
                m_top.push_back( e );
            }
        }
        catch ( ... )
        {
            // A broken line is skipped.
        }
    }
}

void Records::save( const std::string &path ) const
{
    std::ofstream out( path );
    out << "# Sunstreak records\n";
    out << "total_km=" << m_totalKm << "\n";
    out << "titles=" << m_titles << "\n";
    if ( m_pole ) out << "pole=1\n";
    out << "best_place=" << m_bestPlace << "\n";
    out << "points=" << m_points << "\n";
    out << "daily=" << m_dailyDate << "|" << m_dailyBest << "|" << m_dailyDays << "\n";
    for ( size_t i = 0; i < m_rallyBest.size(); ++i )
        if ( m_rallyBest[i] > 0.0 ) out << "rally15=" << i << "|" << m_rallyBest[i] << "\n";
    out << "planned=";
    for ( size_t i = 0; i < m_planned.size(); ++i )
        out << ( i ? "," : "" ) << m_planned[i].first << "|" << m_planned[i].second;
    out << "\n";
    out << "seen3=";
    writeNames( out, m_seen );
    if ( !m_tourAt.empty() ) out << "tourat=" << m_tourAt << "\n";
    out << "album=";
    for ( size_t i = 0; i < m_album.size(); ++i ) out << ( i ? "," : "" ) << m_album[i];
    out << "\n";
    out << "journeys15=";
    for ( size_t i = 0; i < m_journeyBest.size(); ++i ) out << ( i ? "," : "" ) << m_journeyBest[i];
    out << "\n";
    out << "journey=";
    for ( size_t i = 0; i < m_journey.size(); ++i ) out << ( i ? "," : "" ) << m_journey[i];
    out << "\n";
    out << "cards3=";
    writeNames( out, m_postcards );
    out << "stats=" << m_escapes << "|" << m_caught << "|" << m_delivered << "|" << m_gaveWay << "|" << m_aquaplanes
        << "|" << m_heroWins << "|" << m_heroLosses << "|" << m_trainWins << "|" << m_jobs << "\n";
    out << "stats2=" << m_overtakesAll << "|" << m_randomStages << "|" << m_randomRounds << "\n";
    out << "drift=" << m_driftMetres << "|" << m_longestDrift << "|" << m_draftPasses << "|" << m_closeCalls << "\n";
    out << "legenddrifts=";
    for ( size_t i = 0; i < m_legendDrift.size(); ++i )
        out << ( i ? "," : "" ) << m_legendDrift[i].first << "|" << m_legendDrift[i].second;
    out << "\n";
    out << "legends=";
    for ( size_t i = 0; i < m_legendBest.size(); ++i )
        out << ( i ? "," : "" ) << m_legendBest[i].first << "|" << m_legendBest[i].second;
    out << "\n";
    for ( const auto &[name, list] : { std::pair{ "escaped", &m_escapedFrom }, std::pair{ "hitchfrom", &m_hitchFrom },
                                       std::pair{ "achieved", &m_achieved }, std::pair{ "festivals", &m_festivals },
                                       std::pair{ "randomtour", &m_randomCountries },
                                       std::pair{ "patches", &m_patches }, std::pair{ "stickers", &m_stickers },
                                       std::pair{ "souvenirs", &m_souvenirs } } )
    {
        out << name << "=";
        for ( size_t i = 0; i < list->size(); ++i ) out << ( i ? "," : "" ) << ( *list )[i];
        out << "\n";
    }
    if ( !m_dirt.empty() ) out << "dirt=" << m_dirt << "\n";
    if ( !m_leagueCars.empty() ) out << "leaguecars=" << m_leagueCars << "\n";
    if ( !m_leagueBikes.empty() ) out << "leaguebikes=" << m_leagueBikes << "\n";
    for ( const auto &[name, list] : { std::pair{ "trophies", &m_trophies }, std::pair{ "leaguewins", &m_leagueWins } } )
    {
        if ( list->empty() ) continue;
        out << name << "=";
        for ( size_t i = 0; i < list->size(); ++i ) out << ( i ? "," : "" ) << ( *list )[i];
        out << "\n";
    }
    if ( m_careerJobs > 0 ) out << "career=" << m_careerJobs << "|" << m_careerRank << "|" << m_careerSpecials << "\n";
    for ( const ScoreEntry &e : m_top )
        out << "top=" << e.m_initials << "|" << e.m_score << "|" << e.m_distance << "|" << e.m_code << "\n";
}

int Records::rankOf( int64_t score ) const
{
    if ( score <= 0 ) return -1;
    for ( size_t i = 0; i < m_top.size(); ++i )
        if ( score > m_top[i].m_score ) return static_cast<int>( i );
    return m_top.size() < 10 ? static_cast<int>( m_top.size() ) : -1;
}

void Records::insert( const ScoreEntry &entry )
{
    const int rank = rankOf( entry.m_score );
    if ( rank < 0 ) return;
    m_top.insert( m_top.begin() + rank, entry );
    if ( m_top.size() > 10 ) m_top.resize( 10 );
}

bool Records::carUnlocked( int car ) const
{
    if ( car == 1 ) return m_totalKm >= 30.0;
    if ( car == 2 ) return m_totalKm >= 100.0 || m_titles > 0;
    if ( car == 3 ) return countriesSeen() >= 40;
    // The motorcycles: the 125, the naked one and the chopper are there from the start.
    if ( car == CarCount + 2 ) return m_totalKm >= 60.0;
    if ( car == CarCount + 3 ) return m_totalKm >= 40.0;
    if ( car == CarCount + 5 ) return !m_patches.empty() || countriesSeen() >= 30;   // the bagger
    if ( car == CarCount + 6 ) return countriesSeen() >= 15;
    if ( car == CarCount + 7 ) return m_driftMetres >= 2000;
    if ( car == CarCount + 8 ) return countriesSeen() >= 60;
    if ( car == CarCount + 9 ) return m_totalKm >= 200.0 || m_titles > 0;
    return true;
}

bool Records::addPatch( const std::string &name )
{
    if ( std::find( m_patches.begin(), m_patches.end(), name ) != m_patches.end() ) return false;
    m_patches.push_back( name );
    return true;
}

bool Records::paintUnlocked( int paint ) const
{
    if ( paint == 2 ) return m_totalKm >= 15.0;
    if ( paint == 3 ) return m_totalKm >= 50.0;
    if ( paint == 4 ) return m_titles > 0;
    if ( paint == PaintCount - 1 ) return circumnavigated();
    return m_points >= PaintPoints[std::clamp( paint, 0, PaintCount - 1 )];
}

bool Records::rimsUnlocked( int rims ) const
{
    return m_points >= RimPoints[std::clamp( rims, 0, RimCount - 1 )];
}

bool Records::decalUnlocked( int decal ) const
{
    if ( decal == DecalCount - 1 ) return countriesSeen() >= GlobeCountries;
    return m_points >= DecalPoints[std::clamp( decal, 0, DecalCount - 1 )];
}

std::string Records::carRequirement( int car )
{
    static const char *const needs[DriveCount] = { "",      "30 KM",        "100 KM OR A TITLE", "40 COUNTRIES",
                                                   "",      "",             "60 KM",             "40 KM",
                                                   "",      "A PATCH OR 30 COUNTRIES", "15 COUNTRIES",
                                                   "2 KM OF DRIFTS", "60 COUNTRIES", "200 KM OR A TITLE" };
    return needs[std::clamp( car, 0, DriveCount - 1 )];
}

std::string Records::paintRequirement( int paint )
{
    if ( paint == 2 ) return "15 KM";
    if ( paint == 3 ) return "50 KM";
    if ( paint == 4 ) return "WIN A CHAMPIONSHIP";
    if ( paint == PaintCount - 1 ) return "DRIVE ROUND THE WORLD";
    const int64_t p = PaintPoints[std::clamp( paint, 0, PaintCount - 1 )];
    return p > 0 ? pointsText( p ) : "";
}

std::string Records::rimsRequirement( int rims )
{
    const int64_t p = RimPoints[std::clamp( rims, 0, RimCount - 1 )];
    return p > 0 ? pointsText( p ) : "";
}

std::string Records::decalRequirement( int decal )
{
    if ( decal == DecalCount - 1 ) return std::to_string( GlobeCountries ) + " " + lang::text( "COUNTRIES" );
    const int64_t p = DecalPoints[std::clamp( decal, 0, DecalCount - 1 )];
    return p > 0 ? pointsText( p ) : "";
}

std::string Records::pointsText( int64_t points )
{
    return groupedPoints( points );
}

const Records::Counted &Records::counted() const
{
    if ( m_counted.m_generation == dataGeneration() && m_counted.m_of == m_seen ) return m_counted;
    std::bitset<LongitudeSectors>        sectors;
    std::unordered_set<std::string_view> countries;
    for ( int i = 0; i < biomeCount(); ++i )
    {
        if ( !m_seen.test( static_cast<size_t>( i ) ) ) continue;
        GeoPoint where;
        // (Round the Pole is no way round the world.)
        if ( placeLocation( static_cast<BiomeE>( i ), where ) && where.m_lat > -60.0f )
            sectors.set( static_cast<size_t>( longitudeSector( where.m_lon ) ) );
        if ( const char *c = shownCountry( biomeDef( static_cast<BiomeE>( i ) ) ) ) countries.insert( c );
    }
    m_counted = { m_seen, dataGeneration(), static_cast<int>( sectors.count() ), static_cast<int>( countries.size() ) };
    return m_counted;
}

int Records::sectorsSeen() const
{
    return counted().m_sectors;
}

int Records::seenCount() const
{
    return static_cast<int>( m_seen.count() );
}

int Records::countriesSeen() const
{
    return counted().m_countries;
}

void Ghost::startRecording()
{
    m_recording.clear();
    m_nextSample = 0.0f;
}

void Ghost::record( float t, const PlayerCar &car )
{
    if ( t < m_nextSample ) return;
    m_nextSample = t + 0.1f;
    m_recording.push_back( { t, car.m_s, car.m_x, car.m_yawVisual + car.m_spin } );
}

bool Ghost::load( const std::string &dir, const std::string &code )
{
    m_best.clear();
    m_metric = -1e300;
    std::string name = code;
    std::erase( name, '-' );
    FILE *f = std::fopen( ( dir + "/" + name + ".ghost" ).c_str(), "rb" );
    if ( !f ) return false;
    char     magic[4] = {};
    uint32_t count = 0;
    bool     ok = std::fread( magic, 1, 4, f ) == 4 && std::equal( magic, magic + 4, "SSG1" ) &&
                  std::fread( &m_car, sizeof( m_car ), 1, f ) == 1 &&
                  std::fread( &m_paint, sizeof( m_paint ), 1, f ) == 1 &&
                  std::fread( &m_metric, sizeof( m_metric ), 1, f ) == 1 &&
                  std::fread( &count, sizeof( count ), 1, f ) == 1 && count < 200000;
    if ( ok )
    {
        m_best.resize( count );
        for ( GhostSample &g : m_best )
            ok = ok && std::fread( &g.m_t, sizeof( g.m_t ), 1, f ) == 1 &&
                 std::fread( &g.m_s, sizeof( g.m_s ), 1, f ) == 1 && std::fread( &g.m_x, sizeof( g.m_x ), 1, f ) == 1 &&
                 std::fread( &g.m_yaw, sizeof( g.m_yaw ), 1, f ) == 1;
    }
    std::fclose( f );
    if ( !ok )
    {
        m_best.clear();
        m_metric = -1e300;
    }
    m_car = std::clamp( m_car, 0, DriveCount - 1 );
    m_paint = std::clamp( m_paint, 0, PaintCount - 1 );
    return ok && !m_best.empty();
}

bool Ghost::saveIfBest( const std::string &dir, const std::string &code, double metric, int car, int paint )
{
    if ( metric <= m_metric || m_recording.size() < 20 ) return false;
    std::error_code ec;
    std::filesystem::create_directories( dir, ec );
    std::string name = code;
    std::erase( name, '-' );
    FILE *f = std::fopen( ( dir + "/" + name + ".ghost" ).c_str(), "wb" );
    if ( !f ) return false;
    const uint32_t count = static_cast<uint32_t>( m_recording.size() );
    std::fwrite( "SSG1", 1, 4, f );
    std::fwrite( &car, sizeof( car ), 1, f );
    std::fwrite( &paint, sizeof( paint ), 1, f );
    std::fwrite( &metric, sizeof( metric ), 1, f );
    std::fwrite( &count, sizeof( count ), 1, f );
    for ( const GhostSample &g : m_recording )
    {
        std::fwrite( &g.m_t, sizeof( g.m_t ), 1, f );
        std::fwrite( &g.m_s, sizeof( g.m_s ), 1, f );
        std::fwrite( &g.m_x, sizeof( g.m_x ), 1, f );
        std::fwrite( &g.m_yaw, sizeof( g.m_yaw ), 1, f );
    }
    std::fclose( f );
    m_best = m_recording;
    m_metric = metric;
    m_car = car;
    m_paint = paint;
    return true;
}

bool Ghost::at( float t, double &s, float &x, float &yaw ) const
{
    if ( m_best.size() < 2 || t < 0.0f || t > m_best.back().m_t ) return false;
    const auto it =
        std::lower_bound( m_best.begin(), m_best.end(), t, []( const GhostSample &g, float v ) { return g.m_t < v; } );
    if ( it == m_best.begin() )
    {
        s = it->m_s;
        x = it->m_x;
        yaw = it->m_yaw;
        return true;
    }
    const GhostSample &b = *it;
    const GhostSample &a = *( it - 1 );
    const float        k = ( t - a.m_t ) / std::max( 1e-4f, b.m_t - a.m_t );
    s = a.m_s + ( b.m_s - a.m_s ) * k;
    x = lerpf( a.m_x, b.m_x, k );
    yaw = lerpf( a.m_yaw, b.m_yaw, k );
    return true;
}

}   // namespace sunstreak
