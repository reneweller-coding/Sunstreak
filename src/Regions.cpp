/**
 * @file Regions.cpp
 * @brief The report of what is a place's and a country's own.
 * @author Rene Weller
 */
#include "Regions.h"

#include "FieldWork.h"
#include "Fields.h"
#include "Tractors.h"

#include "Air.h"
#include "Architecture.h"
#include "Climate.h"
#include "Drives.h"
#include "EndWall.h"
#include "Everyday.h"
#include "Life.h"
#include "Local.h"
#include "Pavement.h"
#include "People.h"
#include "Phrases.h"
#include "PlaceSounds.h"
#include "Plates.h"
#include "Shops.h"
#include "Streetscape.h"
#include "Traffic.h"
#include "Verge.h"
#include "Waterfront.h"
#include "Where.h"

#include <algorithm>
#include <map>
#include <set>

namespace sunstreak
{

namespace
{

/** @brief The things of a place that may be its own, as shape numbers. */
struct Things
{
    std::set<int> m_houses;      ///< house shapes
    std::set<int> m_landmarks;   ///< landmarks
    std::set<int> m_street;      ///< lamps and street furniture
};

/**
 * @brief The house shapes, landmarks and street things a place ends up with.
 * @param[in] d  the place
 * @return them
 */
Things thingsOf( const BiomeDef &d )
{
    Things             out;
    const PlaceStyles &styles = placeStyles( d );
    for ( const auto *list : { &styles.m_ofRule, &styles.m_front } )
        for ( const BuildingStyle *s : *list )
            if ( s )
                for ( const auto &[shape, upTo] : s->m_shapes ) out.m_houses.insert( shape );
    for ( const PropRule &p : d.m_props )
        if ( p.m_kind == PropKindE::LANDMARK && p.m_variant >= 0 && !p.m_soft ) out.m_landmarks.insert( p.m_variant );
    const StreetStyle &street = streetStyle( d );
    if ( street.m_lamp >= 0 ) out.m_street.insert( street.m_lamp );
    for ( const FurnitureGroup &g : street.m_furniture ) out.m_street.insert( g.m_shapes.begin(), g.m_shapes.end() );
    return out;
}

/**
 * @brief The most particular of the lines that hold at a place.
 * @param[in] lines  lines with a LifeScene m_where (or that are one)
 * @param[in] ctx    the place
 * @param[in] where  gives a line's LifeScene
 * @return whereRank(), 0 without a line
 */
template <typename Lines, typename Get>
int rankOf( const Lines &lines, const LifeContext &ctx, Get where )
{
    int top = 0;
    for ( const auto &line : lines ) top = std::max( top, lifeParticular( where( line ), ctx ) );
    return top;
}

/**
 * @brief How particular the vehicles are that are at home at a place.
 * @param[in] is  the place
 * @return the most particular of their "home" words
 */
int vehicleRank( const PlaceIs &is )
{
    int top = 0;
    for ( const SignatureShape &s : signatureShapes() ) top = std::max( top, whereRank( s.m_homes, is ) );
    return top;
}

/**
 * @brief The ranks of a place.
 * @param[in] b  the place
 * @return per topic
 */
std::array<int, TopicCount> ranksOf( BiomeE b )
{
    const BiomeDef &d = biomeDef( b );
    LifeContext     ctx;
    lifeHere( ctx, d );
    ctx.m_climate = d.m_climate;
    ctx.m_altitude = d.m_altitude;
    ctx.m_fresh = d.m_fresh;
    std::array<int, TopicCount> out{};
    auto set = [&]( TopicE t, int rank ) { out[static_cast<size_t>( t )] = rank; };
    set( TopicE::QUALITY, customsRank( "quality", d.m_is ) );
    set( TopicE::TRAFFIC, customsRank( "traffic", d.m_is ) );
    set( TopicE::POLLUTION, customsRank( "pollution", d.m_is ) );
    set( TopicE::WATERS, customsRank( "waters", d.m_is ) );
    set( TopicE::PLASTIC, customsRank( "plastic", d.m_is ) );
    set( TopicE::AIR, rankOf( airLines(), ctx, []( const AirLine &l ) -> const LifeScene & { return l.m_where; } ) );
    set( TopicE::CLIMATE, placeClimate( b ) ? 5 : 0 );
    set( TopicE::SMOG, placeSmog( b ) ? 5 : 0 );
    const CountryInfo &country = countryInfo( d.m_country );
    const EverydayMix *mix = everydayMix( everydayData(), d.m_country, country.m_fleet );
    const EverydayMix *fleets = everydayMix( everydayData(), nullptr, country.m_fleet );
    set( TopicE::CARS, !mix ? 0 : mix == fleets ? 2 : 3 );
    set( TopicE::VEHICLES, vehicleRank( d.m_is ) );
    set( TopicE::PLATES, plateRank( plateContext( b ) ) );
    set( TopicE::LANGUAGE, shopLanguageRank( d ) );
    set( TopicE::PHRASES, phraseRank( d.m_country ) );
    set( TopicE::PEOPLE, peopleRank( d.m_country, d.m_region ) );
    set( TopicE::HOUSES, houseRank( d ) );
    const StreetRanks street = streetRanks( d );
    set( TopicE::LAMPS, street.m_lamp );
    set( TopicE::STREET, street.m_furniture );
    set( TopicE::PAVEMENT, pavementRank( d ) );
    set( TopicE::WATERFRONT, frontParticular( d ) );
    set( TopicE::WALLS, wallRank( d ) );
    set( TopicE::PLANTS, rankOf( vergeLines(), ctx, []( const PlantLine &l ) -> const LifeScene & { return l.m_where; } ) );
    set( TopicE::LIFE, rankOf( lifeScenes(), ctx, []( const LifeScene &s ) -> const LifeScene & { return s; } ) );
    set( TopicE::SOUNDS, rankOf( soundLines(), ctx, []( const SoundLine &l ) -> const LifeScene & { return l.m_where; } ) );
    return out;
}

/**
 * @brief How many of a set no other place has.
 * @param[in] mine    shape numbers
 * @param[in] owners  how many places have each
 * @return the number
 */
int alone( const std::set<int> &mine, const std::map<int, int> &owners )
{
    return static_cast<int>(
        std::count_if( mine.begin(), mine.end(), [&]( int s ) { return owners.at( s ) == 1; } ) );
}

}   // namespace

const char *topicName( TopicE topic )
{
    static const char *const names[] = { "quality",  "traffic", "pollution", "waters",   "plastic",    "air",
                                         "climate",  "smog",    "cars",      "vehicles", "plates",     "language",
                                         "phrases",  "people",  "houses",    "lamps",    "street",     "pavement",
                                         "waterfront", "walls", "plants",    "life",     "sounds" };
    static_assert( std::size( names ) == TopicCount, "a name for every topic" );
    return names[static_cast<size_t>( topic )];
}

RegionReport regionReport()
{
    RegionReport        out;
    std::vector<BiomeE> tour;
    for ( int i = 0; i < biomeCount(); ++i )
    {
        const BiomeDef &d = biomeDef( static_cast<BiomeE>( i ) );
        if ( d.m_country && !d.m_underwater ) tour.push_back( static_cast<BiomeE>( i ) );
    }
    std::vector<Things> things;
    std::map<int, int>  houses, landmarks, street;
    for ( BiomeE b : tour )
    {
        things.push_back( thingsOf( biomeDef( b ) ) );
        for ( int s : things.back().m_houses ) ++houses[s];
        for ( int s : things.back().m_landmarks ) ++landmarks[s];
        for ( int s : things.back().m_street ) ++street[s];
    }
    std::map<std::string, size_t>   at;
    std::map<size_t, std::set<int>> vehicles, named;
    for ( size_t i = 0; i < tour.size(); ++i )
    {
        const BiomeDef &d = biomeDef( tour[i] );
        RegionEntry     place;
        place.m_name = biomeKey( tour[i] );
        place.m_country = d.m_country;
        place.m_town = d.m_town;
        place.m_rank = ranksOf( tour[i] );
        place.m_shapes = alone( things[i].m_houses, houses );
        place.m_landmarks = alone( things[i].m_landmarks, landmarks );
        place.m_things = alone( things[i].m_street, street );
        const auto [it, fresh] = at.emplace( place.m_country, out.m_countries.size() );
        if ( fresh )
        {
            RegionEntry country;
            country.m_name = country.m_country = place.m_country;
            country.m_rank.fill( 3 );
            out.m_countries.push_back( std::move( country ) );
        }
        RegionEntry &country = out.m_countries[it->second];
        for ( size_t t = 0; t < TopicCount; ++t ) country.m_rank[t] = std::min( country.m_rank[t], place.m_rank[t] );
        country.m_shapes += place.m_shapes;
        country.m_landmarks += place.m_landmarks;
        country.m_things += place.m_things;
        // What works the land there.
        if ( !d.m_town && fieldRule( d.m_is ) ) country.m_farms = true;
        if ( const TractorLine *t = tractorsAt( d.m_is ) )
            for ( const auto *forms : { &t->m_main, &t->m_old } )
                for ( const TractorShare &share : *forms ) country.m_machines.insert( tractorName( share.m_form ) );
        for ( const WorkLine &w : workLines() )
            if ( whereRank( w.m_where, d.m_is ) > 0 )
            {
                country.m_workMonths = static_cast<uint16_t>( country.m_workMonths | w.m_months );
                if ( w.m_form >= 0 )
                    country.m_machines.insert( tractorName( static_cast<TractorE>( w.m_form ) ) );
                else if ( w.m_machine != MachineE::TRACTOR && w.m_machine != MachineE::OLD_TRACTOR )
                    country.m_machines.insert( "machine " + std::to_string( static_cast<int>( w.m_machine ) ) );
            }
        // What drives there, and of that what names the country, one of its regions or one of its places as home.
        const DrivePlace at_ = drivePlace( d, tour[i], broadRoad( d ) );
        for ( const auto &mix : { signatureMix( at_ ), lorryMix( at_ ) } )
            for ( const SignaturePick &p : mix ) vehicles[it->second].insert( p.m_signature );
        const auto &shapes = signatureShapes();
        for ( size_t s = 0; s < shapes.size(); ++s )
            if ( whereRank( shapes[s].m_homes, d.m_is ) >= 3 ) named[it->second].insert( static_cast<int>( s ) );
        out.m_places.push_back( std::move( place ) );
    }
    for ( const auto &[country, set] : vehicles ) out.m_countries[country].m_vehicles = static_cast<int>( set.size() );
    for ( const auto &[country, set] : named ) out.m_countries[country].m_named = static_cast<int>( set.size() );
    return out;
}

}   // namespace sunstreak
