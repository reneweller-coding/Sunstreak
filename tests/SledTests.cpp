/**
 * @file SledTests.cpp
 * @brief The tests of the snowmobile and of the way to Antarctica.
 * @author Rene Weller
 */
#include "SledTests.h"

#include "Biome.h"
#include "Car.h"
#include "Career.h"
#include "League.h"
#include "Models.h"
#include "Race.h"
#include "RoutePlan.h"
#include "Sled.h"
#include "Track.h"
#include "World.h"
#include "Rng.h"

#include <algorithm>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace sunstreak;

namespace
{

/**
 * @brief A place by its ID.
 * @param[in] id  the ID
 * @return the place
 */
BiomeE place( const char *id )
{
    return static_cast<BiomeE>( biomeId( id ) );
}

/**
 * @brief Whether a place is crossed on the snowmobile.
 * @param[in] b  the place
 * @return true if it is
 */
bool ice( BiomeE b )
{
    return biomeDef( b ).m_piste;
}

}   // namespace

void sledTests( void ( *check )( bool, const char * ) )
{
    static const char *const Ice[] = { "KING_GEORGE_ISLAND", "DECEPTION_ISLAND", "ANTARCTIC_PENINSULA",
                                       "EKSTROM_ICE_SHELF", "QUEEN_MAUD_LAND", "POLAR_PLATEAU", "DRY_VALLEYS",
                                       "ROSS_ISLAND", "SOUTH_POLE" };
    int pistes = 0;
    bool all = true;
    for ( const char *id : Ice ) all = all && biomeId( id ) >= 0 && ice( place( id ) );
    for ( int i = 0; i < biomeCount(); ++i ) pistes += ice( static_cast<BiomeE>( i ) ) ? 1 : 0;
    check( all && pistes == 9, "nine places of snow, and no other" );

    const CarSpec &sled = carSpec( SledIndex );
    check( SledIndex == DriveCount && DriveCount == 14 && sled.m_sled && sled.m_bike && !carSpec( 0 ).m_sled &&
               !carSpec( DriveCount - 1 ).m_sled && std::strcmp( carSpec( DriveCount - 1 ).m_name, "NEEDLETAIL" ) == 0,
           "the snowmobile's number is behind all the others" );
    check( stageTimeFactor( sled ) > 1.0f && stageTimeFactor( sled ) <= 1.25f && sled.m_topSpeed == 62.0f,
           "its stages get their share more of the clock" );
    {   // On the snow: fast, hardly slowed beside the track, thrown by a hard blow only.
        TrackParams p;
        p.m_biome = biomeId( "SOUTH_POLE" );
        Track track( 5, p, p.m_biome );
        track.generateTo( 6000.0 );
        auto drive = [&]( const CarSpec &spec, float x, float &most )
        {
            PlayerCar c;
            c.reset( spec, 100.0, x, track );
            CarInput in;
            in.m_throttle = 1.0f;
            for ( int i = 0; i < 60 * 30 && c.m_s < 5000.0; ++i )
            {
                c.update( in, track, 1.0f / 60.0f, false );
                c.m_x = x;
                most = std::max( most, c.m_speed );
            }
        };
        float fast = 0.0f, deep = 0.0f, carDeep = 0.0f;
        drive( sled, 0.0f, fast );
        drive( sled, 14.0f, deep );
        drive( carSpec( 0 ), 14.0f, carDeep );
        std::printf( "      snowmobile %.1f m/s on the track, %.1f beside it (a car %.1f)\n", fast, deep, carDeep );
        check( fast > 0.9f * sled.m_topSpeed && deep > 0.75f * sled.m_topSpeed && deep > carDeep,
               "fast, and better off the track than any car" );
        PlayerCar c;
        c.reset( sled, 100.0, 0.0f, track );
        c.m_speed = 40.0f;
        c.impact( -0.5f, 1.0f, 0.0f );
        const bool scraped = !c.fallen();
        c.impact( -20.0f, 4.0f, 2.0f );
        check( scraped && c.fallen(), "a scrape does not throw the rider, a hard crash does" );
    }

    // Who chooses places for the player never takes one of the ice.
    bool free = true;
    for ( const Venue &v : leagueVenues() ) free = free && !ice( place( v.m_place.c_str() ) );
    check( free, "no race of the league on the ice" );
    free = true;
    for ( const Rally &r : rallies() )
        for ( BiomeE b : r.m_stages ) free = free && !ice( b );
    check( free, "no rally on the ice" );
    free = true;
    for ( uint64_t seed = 1; seed <= 200; ++seed )
    {
        Race race;
        race.newChampionship( seed );
        for ( int round = 0; round < RoundCount; ++round ) free = free && !ice( static_cast<BiomeE>( race.roundParams( round ).m_biome ) );
    }
    check( free, "no round of the championship on the ice" );
    free = true;
    for ( const int b : duelPlaces( []( int ) { return true; } ) ) free = free && !ice( static_cast<BiomeE>( b ) );
    check( free && duelPlaces( []( int ) { return false; } ).size() == 8, "no duel on the ice" );
    free = true;
    for ( const char *home : { "LAPATAIA", "TORRES_DEL_PAINE", "CAPE_TOWN", "TASMANIA", "MEADOW" } )
        for ( uint64_t seed = 1; seed <= 12; ++seed )
        {
            Career c;
            c.m_active = true;
            c.m_at = home;
            c.m_reputation = 1000;
            c.m_seed = seed;
            for ( const CareerJob &job : careerBoard( c ) )
                for ( const std::string &id : job.m_path )
                    if ( ice( place( id.c_str() ) ) )
                    {
                        std::printf( "      a job from %s goes to %s\n", home, id.c_str() );
                        free = false;
                    }
        }
    check( free, "the courier's offers keep off the ice" );

    // There by ship and by plane, back by plane, and nowhere else by plane.
    auto how = []( int sea ) { return sea < 0 ? CrossingE::NONE : biomeDef( static_cast<BiomeE>( sea ) ).m_crossing; };
    const int drake = seaCrossing( place( "LAPATAIA" ), place( "KING_GEORGE_ISLAND" ) );
    const int home = seaCrossing( place( "SOUTH_POLE" ), place( "TORRES_DEL_PAINE" ) );
    const int cape = seaCrossing( place( "CAPE_PENINSULA" ), place( "QUEEN_MAUD_LAND" ) );
    check( drake == biomeId( "DRAKE_PASSAGE" ) && how( drake ) == CrossingE::FERRY, "a ferry over the Drake Passage" );
    check( home == biomeId( "BELLINGSHAUSEN_SEA" ) && how( home ) == CrossingE::PLANE, "a plane from the Pole to Chile" );
    check( cape == biomeId( "SOUTHERN_OCEAN" ) && how( cape ) == CrossingE::PLANE, "a plane from the Cape" );
    free = true;
    const auto &route = worldRoute();
    for ( size_t i = 0; i < route.size(); ++i )
    {
        const BiomeE a = route[i], b = route[( i + 1 ) % route.size()];
        if ( how( seaCrossing( a, b ) ) == CrossingE::PLANE ) free = free && ( ice( a ) || ice( b ) );
    }
    check( free, "no plane but to and from Antarctica" );

    const RoutePlan flight = planRoute( place( "CAPE_PENINSULA" ), place( "QUEEN_MAUD_LAND" ), PlanStyleE::DIRECT, 0 );
    check( flight.m_places.size() == 2 && flight.m_seas == 1, "a journey from the Cape flies" );
    free = true;
    for ( auto style : { PlanStyleE::DIRECT, PlanStyleE::SCENIC, PlanStyleE::LEGENDARY } )
        for ( const auto &[from, to] : { std::pair{ "LAPATAIA", "TASMANIA" }, std::pair{ "CAPE_TOWN", "TORRES_DEL_PAINE" },
                                         std::pair{ "TIERRA_DEL_FUEGO", "CAPE_PENINSULA" } } )
            for ( BiomeE b : planRoute( place( from ), place( to ), style, 0 ).m_places ) free = free && !ice( b );
    check( free, "no way between other continents goes over the ice" );
    {
        TrackParams tour;
        tour.m_biome = SceneryWorld;
        Track south( 99, tour, biomeId( "LAPATAIA" ) );
        const bool there = biomeDef( south.stageBiome( 1 ) ).m_crossing == CrossingE::FERRY && south.stageBiome( 2 ) == place( "KING_GEORGE_ISLAND" );
        Track back( 99, tour, biomeId( "SOUTH_POLE" ) );
        const bool again = biomeDef( back.stageBiome( 1 ) ).m_crossing == CrossingE::PLANE && back.stageBiome( 2 ) == place( "TORRES_DEL_PAINE" );
        check( there && again, "the tour sails there and flies back" );
        check( !south.fork( 0 ).m_exists && !back.fork( 0 ).m_exists, "no fork leads past the ferry or the plane" );
    }
    {   // The way is never empty: on a stage of each place a landmark or a scattered thing within 60 m every few hundred
        // metres (where the rules put them: the spots and the chances as World.cpp draws them, without the ground's say).
        bool many = true, close = true;
        std::printf( "Antarctica, things within 60 m of the track: place, per kilometre, longest gap (m)\n" );
        for ( const char *id : Ice )
        {
            TrackParams params;
            params.m_biome = biomeId( id );
            Track track( 3, params );
            const BiomeDef &d = biomeDef( place( id ) );
            const long      segments = track.stageSegments( 0 );
            std::vector<long> at;
            std::string       spots;   // where the colonies, the lines and the finale stand, for pictures
            for ( size_t r = 0; r < d.m_props.size(); ++r )
            {
                const PropRule &pr = d.m_props[r];
                if ( pr.m_kind != PropKindE::LANDMARK ) continue;
                if ( pr.m_perStage > 0 )
                {
                    for ( int k = 0; k < pr.m_perStage; ++k )
                    {
                        bool       right = false;
                        const long j = propSpot( track, pr, r, k, 0, 3, right );
                        if ( pr.m_nearest <= 60.0f ) at.push_back( j );
                        const std::string what = landmarkName( pr.m_variant );
                        if ( k == 0 && ( pr.m_goal > 0.0f || what.find( "_COL_" ) != std::string::npos || what.find( "_FILE_" ) != std::string::npos ||
                                         what.find( "NEUMAYER" ) != std::string::npos ) )
                            spots += " " + what + " " + std::to_string( j * static_cast<long>( SegmentLength ) ) + ( right ? "R" : "L" );
                    }
                    continue;
                }
                for ( long j = 0; j < segments; ++j )
                    for ( uint64_t sideKey : { 0x1111ull, 0x2222ull } )
                    {
                        const uint64_t key = 3 ^ ( sideKey * 31 + r * 7919 );
                        if ( hashFloat( key, static_cast<uint64_t>( j ) ) >= pr.m_chance ) continue;
                        const float out = pr.m_nearest + ( pr.m_farthest - pr.m_nearest ) * hashFloat( key + 1, static_cast<uint64_t>( j ) );
                        if ( out <= 60.0f ) at.push_back( j );
                    }
            }
            // (A spot counts once, however many shapes of a rule's list share it.)
            std::sort( at.begin(), at.end() );
            long gap = 0, last = 0;
            for ( long j : at ) gap = std::max( gap, j - last ), last = j;
            gap = std::max( gap, segments - last );
            const double km = static_cast<double>( segments ) * SegmentLength / 1000.0, per = static_cast<double>( at.size() ) / km;
            const double widest = static_cast<double>( gap ) * SegmentLength;
            std::printf( "  %-20s %5.1f %6.0f   (%.1f km)%s\n", id, per, widest, km, spots.c_str() );
            many = many && per >= 3.0;
            close = close && widest <= ( std::string( id ) == "POLAR_PLATEAU" ? 900.0 : 600.0 );
        }
        check( many, "at least three things a kilometre beside every track of Antarctica" );
        check( close, "no stretch of a track without one for long" );
    }
}
