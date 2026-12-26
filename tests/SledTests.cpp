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
#include "Park.h"
#include "PisteThings.h"
#include "Race.h"
#include "RoutePlan.h"
#include "Sled.h"
#include "Track.h"
#include "World.h"
#include "Rng.h"

#include <algorithm>
#include <set>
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

/**
 * @brief How full the way through one place is, as the bake of whole stages really placed it (three seeds): what stands
 *        within 25 and 60 m a kilometre and the longest stretch with nothing within 60 m. Groups of roaming animals
 *        count as one thing each, and things of one side less than 6 m apart count once.
 * @param[in] models  the prop prototypes
 * @param[in] id      the place
 * @param[out] near   things within 25 m a kilometre
 * @param[out] seen   things within 60 m a kilometre
 * @param[out] gap    the longest stretch without one (m)
 */
void wayCount( const Models &models, const char *id, double &near, double &seen, double &gap )
{
    World world;
    world.init( &models );
    int    close = 0, within = 0;
    double metres = 0.0;
    gap = 0.0;
    for ( uint64_t seed = 1; seed <= 3; ++seed )
    {
        TrackParams params;
        params.m_biome = biomeId( id );
        Track        track( seed, params );
        const double length = static_cast<double>( track.stageSegments( 0 ) ) * SegmentLength;
        std::vector<Standing> all;
        for ( long chunk = 0; static_cast<double>( chunk ) * ChunkLength < length; ++chunk )
        {
            BakedChunk c;
            c.m_index = chunk;
            world.bake( track, c );
            all.insert( all.end(), c.m_standing.begin(), c.m_standing.end() );
        }
        Roamers roamers;
        roamers.reset( seed, 0.0 );
        std::set<long> cells;
        for ( double s = 0.0; s < length; s += 40.0 )
        {
            roamers.update( 0.0f, track, s );
            for ( const RoamGroup &g : roamers.m_groups )
            {
                if ( !cells.insert( g.m_cell ).second ) continue;
                const Roamer &a = g.m_animals.front();
                const Segment &seg = track.segment( static_cast<long>( a.m_s / SegmentLength ) );
                all.push_back( { a.m_s, std::abs( a.m_x ) - seg.m_halfWidth - RumbleWidth - ShoulderWidth, 1.0f, g.m_side, -1 } );
            }
        }
        std::sort( all.begin(), all.end(), []( const Standing &a, const Standing &b ) { return a.m_s < b.m_s; } );
        double last = 0.0, lastClose[2] = { -100.0, -100.0 }, lastSeen[2] = { -100.0, -100.0 };
        for ( const Standing &t : all )
        {
            if ( t.m_s < 0.0 || t.m_s >= length || t.m_high < 0.5f || t.m_out > 60.0f ) continue;
            const int k = t.m_side < 0 ? 0 : 1;
            if ( t.m_s - lastSeen[k] >= 6.0 ) ++within, lastSeen[k] = t.m_s;
            if ( t.m_out <= 25.0f && t.m_s - lastClose[k] >= 6.0 ) ++close, lastClose[k] = t.m_s;
            gap = std::max( gap, t.m_s - last );
            last = t.m_s;
        }
        gap = std::max( gap, length - last );
        metres += length;
    }
    near = close * 1000.0 / metres;
    seen = within * 1000.0 / metres;
}

}   // namespace

void wayTests( void ( *check )( bool, const char * ) )
{
    static const char *const Ice[] = { "KING_GEORGE_ISLAND", "DECEPTION_ISLAND", "ANTARCTIC_PENINSULA",
                                       "EKSTROM_ICE_SHELF", "QUEEN_MAUD_LAND", "POLAR_PLATEAU", "DRY_VALLEYS",
                                       "ROSS_ISLAND", "SOUTH_POLE" };
    Models models;
    models.buildPropModels();
    size_t most = 0, mostFar = 0;
    for ( int k = 0; k < static_cast<int>( PisteThingE::COUNT ); ++k )
        for ( uint64_t h = 1; h <= 40; ++h )
        {
            MeshBuilder full, light;
            buildPisteThing( full, static_cast<PisteThingE>( k ), hash64( h ), false );
            buildPisteThing( light, static_cast<PisteThingE>( k ), hash64( h ), true );
            most = std::max( most, full.triangleCount() );
            mostFar = std::max( mostFar, light.triangleCount() );
            if ( h == 1 ) std::printf( "      thing %2d: %zu triangles, %zu from afar\n", k, full.triangleCount(), light.triangleCount() );
        }
    check( most <= 1500 && mostFar <= 300, "what stands beside the tracks keeps to its triangles" );
    bool twice = false;
    for ( long slot = 1; slot < 3000; ++slot )
        for ( const bool bare : { false, true } )
        {
            const PisteThingE a = pisteThingAt( 12345, slot - 1, bare ), b = pisteThingAt( 12345, slot, bare );
            twice = twice || ( a == b && a != PisteThingE::COUNT );
        }
    check( !twice, "no kind beside a track follows itself" );
    bool many = true, close = true, unbroken = true;
    std::printf( "Antarctica as baked: place, a km within 25 m, within 60 m, longest gap (m)\n" );
    for ( const char *id : Ice )
    {
        double near = 0.0, seen = 0.0, gap = 0.0;
        wayCount( models, id, near, seen, gap );
        const bool far = std::string( id ) == "POLAR_PLATEAU" || std::string( id ) == "SOUTH_POLE";
        std::printf( "  %-20s %5.1f %5.1f %5.0f\n", id, near, seen, gap );
        many = many && seen >= ( far ? 4.0 : 5.0 );
        close = close && near >= ( far ? 2.0 : 2.5 );
        unbroken = unbroken && gap <= ( far ? 550.0 : 450.0 );
    }
    check( many, "enough things a kilometre beside every track of Antarctica" );
    check( close, "and enough of them close by" );
    check( unbroken, "no stretch of a track without one for long" );
}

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
    wayTests( check );
}
