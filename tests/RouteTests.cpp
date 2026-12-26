/**
 * @file RouteTests.cpp
 * @brief The tests of the journey planner (RoutePlan.h).
 * @author Rene Weller
 */
#include "RouteTests.h"

#include "Rng.h"
#include "Records.h"
#include "RouteCode.h"
#include "RoutePlan.h"
#include "Track.h"

#include <chrono>
#include <cstdio>
#include <set>

using namespace sunstreak;

namespace
{

/**
 * @brief Whether a plan is sound: ends right, no place twice, a sea stage exactly between two landmasses.
 * @param[in] p     the plan
 * @param[in] from  where it was to start
 * @param[in] to    and end
 * @return true if it is
 */
bool sound( const RoutePlan &p, BiomeE from, BiomeE to )
{
    if ( p.m_places.size() < 2 || p.m_places.front() != from || p.m_places.back() != to ) return false;
    if ( std::set<BiomeE>( p.m_places.begin(), p.m_places.end() ).size() != p.m_places.size() ) return false;
    const std::vector<BiomeE> stages = planStages( p );
    if ( stages.size() != p.m_places.size() + static_cast<size_t>( p.m_seas ) ) return false;
    for ( BiomeE s : stages )
    {
        GeoPoint g;
        if ( !placeLocation( s, g ) && !biomeDef( s ).m_underwater && biomeDef( s ).m_crossing == CrossingE::NONE )
            return false;
    }
    return p.m_km > 0.0;
}

}   // namespace

void routePlanTests( void ( *check )( bool, const char * ) )
{
    const std::vector<BiomeE> &all = plannablePlaces();
    check( all.size() >= 2000, "the planner knows every place of the world tour" );
    Rng    rng( 4242 );
    int    good = 0, thinned = 0, same = 0;
    double slowest = 0.0;
    for ( int i = 0; i < 200; ++i )
    {
        const int    n = static_cast<int>( all.size() );
        const BiomeE from = all[static_cast<size_t>( rng.rangeInt( 0, n - 1 ) )];
        BiomeE       to = from;
        while ( to == from ) to = all[static_cast<size_t>( rng.rangeInt( 0, n - 1 ) )];
        const auto style = static_cast<PlanStyleE>( i % static_cast<int>( PlanStyleE::COUNT ) );
        const auto before = std::chrono::steady_clock::now();
        const RoutePlan p = planRoute( from, to, style, 0 );
        slowest = std::max( slowest,
                            std::chrono::duration<double, std::milli>( std::chrono::steady_clock::now() - before ).count() );
        good += sound( p, from, to );
        const int       want = i % 2 ? 8 : 20;
        const RoutePlan q = planRoute( from, to, style, want );
        thinned += sound( q, from, to ) && static_cast<int>( q.m_places.size() ) <= want &&
                   ( static_cast<int>( p.m_places.size() ) < want || static_cast<int>( q.m_places.size() ) == want );
        if ( i < 20 ) same += planRoute( from, to, style, 0 ).m_places == p.m_places;
    }
    std::printf( "      slowest plan %.1f ms\n", slowest );
    check( good == 200, "200 random journeys end right, pass no place twice and cross the seas" );
    check( thinned == 200, "and thinned to 8 or 20 stages as well" );
    check( same == 20, "the same journey twice" );
    const auto place = []( const char *key ) { return static_cast<BiomeE>( biomeId( key ) ); };
    for ( const auto &[a, b] : { std::pair{ "HANNOVER", "ISTANBUL" }, std::pair{ "LISBON", "TOKYO" } } )
    {
        double direct = 0.0, scenic = 0.0;
        for ( int s = 0; s < static_cast<int>( PlanStyleE::COUNT ); ++s )
        {
            const RoutePlan p = planRoute( place( a ), place( b ), static_cast<PlanStyleE>( s ), 0 );
            ( s == 0 ? direct : scenic ) = s < 2 ? p.m_km : scenic;
            std::printf( "      %s-%s style %d: %d places %.0f km %d countries %d seas %d legends %d parks:", a, b, s,
                         static_cast<int>( p.m_places.size() ), p.m_km, p.m_countries, p.m_seas, p.m_legends, p.m_parks );
            for ( size_t k = 0; k < p.m_places.size(); k += std::max<size_t>( 1, p.m_places.size() / 14 ) )
                std::printf( " %s", biomeKey( p.m_places[k] ).c_str() );
            std::printf( "\n" );
        }
        check( scenic <= direct * 1.6 + 100.0, "the scenic way is at most 60 % longer" );
    }
    {   // Codes: every place has a number of its own, and a journey comes back from its code.
        std::set<uint32_t> hashes;
        for ( BiomeE b : all ) hashes.insert( placeHash( b ) );
        check( hashes.size() == all.size(), "no two places share their number in journey codes" );
        int back = 0, refused = 0;
        for ( int i = 0; i < 300; ++i )
        {
            const RouteRequest r{ all[static_cast<size_t>( rng.rangeInt( 0, static_cast<int>( all.size() ) - 1 ) )],
                                  all[static_cast<size_t>( rng.rangeInt( 0, static_cast<int>( all.size() ) - 1 ) )],
                                  static_cast<PlanStyleE>( i % 3 ), RouteLengths[i % RouteLengthCount] };
            std::string  code = encodeRoute( r );
            RouteRequest got;
            back += decodeRoute( code, got ) == RouteCodeE::OK && got.m_from == r.m_from && got.m_to == r.m_to &&
                    got.m_style == r.m_style && got.m_stages == r.m_stages;
            TrackSetup track;
            refused += !decodeTrack( code, track );
            code[static_cast<size_t>( i % 4 )] = code[static_cast<size_t>( i % 4 )] == '7' ? '8' : '7';
            back -= decodeRoute( code, got ) == RouteCodeE::OK && got.m_from == r.m_from && got.m_to == r.m_to &&
                    got.m_style == r.m_style && got.m_stages == r.m_stages;
        }
        check( back == 300, "journey codes round-trip" );
        check( refused == 300, "and no journey code is a track code" );
        RouteRequest got;
        check( decodeRoute( encodeTrack( TrackSetup() ), got ) == RouteCodeE::NOT_A_CODE, "a track code is no journey" );
    }
    {   // A journey over the sea: the chain's sea stages are short, the road dips or goes aboard, rallies keep theirs.
        const RoutePlan p = planRoute( place( "LONDON" ), place( "DUBLIN" ), PlanStyleE::DIRECT, 0 );
        TrackParams     params;
        params.m_biome = SceneryWorld;
        params.m_chainSeas = true;
        for ( BiomeE b : planStages( p ) ) params.m_stages.push_back( static_cast<uint16_t>( b ) );
        Track      t( 99, params );
        int        short_ = 0, crossed = 0;
        const auto n = static_cast<int>( params.m_stages.size() );
        for ( int k = 0; k < n; ++k )
        {
            const BiomeDef &d = biomeDef( t.stageBiome( k ) );
            const bool      sea = d.m_underwater || d.m_crossing != CrossingE::NONE;
            short_ += sea && t.stageLength( k ) == SeaStageLength;
            if ( !sea ) continue;
            const double mid = t.stageStart( k ) + 0.5 * t.stageLength( k );
            t.generateTo( mid + 1000.0 );
            crossed += t.crossingAt( mid ).m_type != CrossingE::NONE || t.seaDip( mid ) > 0.0f;
            check( t.stageAt( mid ) == k, "a stage of a journey is found where it lies" );
        }
        check( p.m_km < 650.0, "London to Dublin goes straight across, not round by the west of Ireland" );
        check( p.m_seas > 0 && short_ == p.m_seas && crossed == p.m_seas, "a planned journey crosses its seas" );
    }
}
