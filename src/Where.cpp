/**
 * @file Where.cpp
 * @brief Reading the one notation of "where" and ranking it (see Where.h).
 * @author Rene Weller
 */
#include "Where.h"

#include "Data.h"

#include <algorithm>
#include <mutex>

namespace sunstreak
{

namespace
{

/** @brief The names of the fleets, in the order of FleetE. */
const char *const FleetWords[] = { "EUROPE",     "NORTH_AMERICA",  "BRITISH",   "LATIN",
                                   "SOUTH_ASIA", "SOUTHEAST_ASIA", "EAST_ASIA", "OCEANIA",
                                   "AFRICA",     "ARABIA",         "EASTERN",   "ISLANDS" };
static_assert( std::size( FleetWords ) == static_cast<size_t>( FleetE::COUNT ), "a name for every fleet" );

constexpr uint32_t EveryFleet = ( 1u << static_cast<unsigned>( FleetE::COUNT ) ) - 1u;   ///< all their bits

/** @brief The regions the places have: country and name. */
struct Regions
{
    std::mutex                               m_lock;   ///< the table of places may be built on the worker thread
    std::vector<std::pair<int, std::string>> m_list;   ///< by number; it only grows
};

/**
 * @brief The regions.
 * @return them
 */
Regions &regions()
{
    static Regions all;
    return all;
}

/**
 * @brief Whether a list holds a number.
 * @param[in] list  the list
 * @param[in] n     the number
 * @return true if it does
 */
bool holds( const std::vector<int> &list, int n )
{
    return std::find( list.begin(), list.end(), n ) != list.end();
}

}   // namespace

std::vector<WhereWord> whereWords( const std::string &text )
{
    std::vector<WhereWord> out;
    WhereWord              last;
    for ( const std::string &word : splitLine( text, ',' ) )
    {
        if ( word.empty() ) continue;
        WhereWord    w = last;
        const size_t colon = word.find( ':' );
        if ( word == "all" )
        {
            w.m_kind = WhereKindE::ALL;
            w.m_not = false;
            w.m_name = word;
            out.push_back( w );
            continue;   // the word after it goes on with the kind before
        }
        if ( colon == std::string::npos )
        {
            w.m_name = word;
            // After a region a bare word is one of the same country, unless it names its own.
            if ( w.m_kind == WhereKindE::REGION && word.find( '/' ) == std::string::npos )
                w.m_name = last.m_name.substr( 0, last.m_name.find( '/' ) + 1 ) + word;
        }
        else
        {
            w.m_not = word[0] == '-';
            const std::string kind = word.substr( w.m_not ? 1 : 0, colon - ( w.m_not ? 1 : 0 ) );
            w.m_kind = kind == "fleet"     ? WhereKindE::FLEET
                       : kind == "country" ? WhereKindE::COUNTRY
                       : kind == "region"  ? WhereKindE::REGION
                       : kind == "place"   ? WhereKindE::PLACE
                                           : WhereKindE::ALL;
            w.m_name = word.substr( colon + 1 );
            // An unknown prefix stays a word that names nothing.
            if ( w.m_kind == WhereKindE::ALL ) w.m_name = word;
        }
        last = w;
        out.push_back( w );
    }
    return out;
}

bool parseWhere( const std::string &text, Where &where, const char *file, const std::string &line )
{
    bool ok = true;
    for ( const WhereWord &w : whereWords( text ) )
    {
        WhereList &list = w.m_not ? where.m_out : where.m_in;
        bool       known = false;
        switch ( w.m_kind )
        {
        case WhereKindE::ALL:
            known = w.m_name == "all";
            if ( known )
            {
                where.m_all = true;
                where.m_in.m_fleets = EveryFleet;
            }
            break;
        case WhereKindE::FLEET:
            if ( const int f = fleetByName( w.m_name ); f >= 0 )
            {
                list.m_fleets |= 1u << static_cast<unsigned>( f );
                known = true;
            }
            break;
        case WhereKindE::COUNTRY:
            if ( const int c = countryIndex( w.m_name.c_str() ); c >= 0 )
            {
                list.m_countries.push_back( c );
                known = true;
            }
            break;
        case WhereKindE::REGION:
        {
            const size_t slash = w.m_name.find( '/' );
            if ( slash == std::string::npos ) break;
            whereReady();
            const int c = countryIndex( w.m_name.substr( 0, slash ).c_str() );
            if ( const int r = regionIndex( c, w.m_name.c_str() + slash + 1 ); r >= 0 )
            {
                list.m_regions.push_back( r );
                known = true;
            }
            break;
        }
        case WhereKindE::PLACE:
            whereReady();
            if ( const int p = placeNumber( w.m_name ); p >= 0 )
            {
                list.m_places.push_back( p );
                known = true;
            }
            break;
        }
        if ( !known )
        {
            ok = false;
            if ( file )
                TraceLog( LOG_WARNING, "SUNSTREAK: data/%s: unknown \"%s\" in \"%s\"", file, w.m_name.c_str(),
                          line.c_str() );
        }
    }
    return ok;
}

int whereRank( const Where &where, const PlaceIs &place )
{
    const uint32_t fleet = place.m_fleet >= 0 ? 1u << static_cast<unsigned>( place.m_fleet ) : 0u;
    const WhereList &out = where.m_out;
    if ( ( out.m_fleets & fleet ) || holds( out.m_countries, place.m_country ) || holds( out.m_regions, place.m_region ) ||
         holds( out.m_places, place.m_key ) )
        return 0;
    const WhereList &in = where.m_in;
    if ( holds( in.m_places, place.m_key ) ) return 5;
    if ( holds( in.m_regions, place.m_region ) ) return 4;
    if ( holds( in.m_countries, place.m_country ) ) return 3;
    if ( in.m_fleets == EveryFleet ) return 1;
    return ( in.m_fleets & fleet ) ? 2 : 0;
}

const char *fleetName( FleetE fleet )
{
    return FleetWords[std::min( static_cast<size_t>( fleet ), std::size( FleetWords ) - 1 )];
}

int fleetByName( std::string_view name )
{
    for ( size_t i = 0; i < std::size( FleetWords ); ++i )
        if ( name == FleetWords[i] ) return static_cast<int>( i );
    return -1;
}

int addRegion( int country, const char *region )
{
    if ( country < 0 || !region || !*region ) return -1;
    Regions                    &r = regions();
    const std::lock_guard<std::mutex> lock( r.m_lock );
    for ( size_t i = 0; i < r.m_list.size(); ++i )
        if ( r.m_list[i].first == country && r.m_list[i].second == region ) return static_cast<int>( i );
    r.m_list.emplace_back( country, region );
    return static_cast<int>( r.m_list.size() ) - 1;
}

int regionIndex( int country, const char *region )
{
    if ( country < 0 || !region || !*region ) return -1;
    Regions                    &r = regions();
    const std::lock_guard<std::mutex> lock( r.m_lock );
    for ( size_t i = 0; i < r.m_list.size(); ++i )
        if ( r.m_list[i].first == country && r.m_list[i].second == region ) return static_cast<int>( i );
    return -1;
}

std::string regionName( int region )
{
    Regions                          &r = regions();
    const std::lock_guard<std::mutex> lock( r.m_lock );
    return region >= 0 && region < static_cast<int>( r.m_list.size() ) ? r.m_list[static_cast<size_t>( region )].second
                                                                       : std::string();
}

int regionCountry( int region )
{
    Regions                          &r = regions();
    const std::lock_guard<std::mutex> lock( r.m_lock );
    return region >= 0 && region < static_cast<int>( r.m_list.size() ) ? r.m_list[static_cast<size_t>( region )].first : -1;
}

PlaceIs countryPlace( const char *country, const char *region )
{
    PlaceIs p;
    p.m_fleet = static_cast<int>( countryInfo( country ).m_fleet );
    p.m_country = countryIndex( country );
    if ( region && *region )
    {
        whereReady();
        p.m_region = regionIndex( p.m_country, region );
    }
    return p;
}

void whereReady()
{
    if ( !buildingPlaces() ) biomeCount();
}

const std::vector<std::vector<Where>> &shapeHomes()
{
    static DataCache<std::vector<std::vector<Where>>> cache;
    whereReady();
    return cache.get(
        []
        {
            std::vector<std::vector<Where>> out;
            for ( const DataShape &shape : dataShapes() )
            {
                out.emplace_back();
                for ( const std::string &line : shape.m_homes )
                {   // Its words are checked, and counted, where the shapes are strewn (WorldData.cpp).
                    out.back().emplace_back();
                    parseWhere( line.substr( 0, line.find( '|' ) ), out.back().back() );
                }
            }
            return out;
        } );
}

}   // namespace sunstreak
