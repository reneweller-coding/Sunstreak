/**
 * @file Game.cpp
 * @brief Game flow, rules, camera and effects. The menus, screens and the HUD are in GameUi.cpp.
 * @author Rene Weller
 */
#include "Game.h"
#include "RadioPlaces.h"
#include "Sled.h"
#include "MemLog.h"
#include "Seat.h"
#include "StartLog.h"

#include "Clubs.h"

#include "Air.h"
#include "Achievements.h"
#include "Climate.h"
#include "Life.h"
#include "Peaks.h"
#include "Phrases.h"
#include "Riders.h"
#include "Season.h"
#include "UiCommon.h"
#include "VectorFont.h"
#include "Verge.h"

#include <rlgl.h>

#include <algorithm>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <future>
#include <map>
#include <sstream>

namespace sunstreak
{

using namespace ui;

namespace
{

constexpr float PhysicsStep = 1.0f / 120.0f;   ///< the longest physics step
constexpr float StartTime = 55.0f;             ///< seconds on the clock at the start

/**
 * @brief The time a checkpoint adds.
 * @param[in] k  the checkpoint's number (1 first)
 * @return seconds
 */
float checkpointBonus( int k )
{
    return static_cast<float>( CheckpointSpacing ) / std::min( 64.0f, 48.0f + 2.0f * static_cast<float>( k ) ) *
           tuning().m_time;
}

/**
 * @brief The seconds a stretch's tight bends add to its checkpoint time (the hairpins of a pass): a speed profile
 *        braking into them and accelerating out, against the pace the checkpoint time expects.
 * @param[in,out] track  the road (generated as far as the stretch)
 * @param[in]     from   where the stretch begins
 * @param[in]     to     and ends
 * @param[in]     k      the checkpoints passed (the pace)
 * @return the extra seconds
 */
float bendTime( Track &track, double from, double to, int k )
{
    track.generateTo( to + 20.0 );
    const float        pace = std::min( 64.0f, 48.0f + 2.0f * static_cast<float>( k ) );
    const long         first = static_cast<long>( from / SegmentLength ),
                       n = std::max( 1L, static_cast<long>( ( to - from ) / SegmentLength ) );
    std::vector<float> v( static_cast<size_t>( n ) );
    for ( long i = 0; i < n; ++i )
    {
        const float curve = std::abs( track.segment( first + i ).m_curve );
        v[static_cast<size_t>( i )] = curve > 1e-4f ? std::min( pace, std::sqrt( 16.0f / curve ) ) : pace;
    }
    for ( long i = n - 2; i >= 0; --i )   // braking at 9 m/s2
        v[static_cast<size_t>( i )] = std::min(
            v[static_cast<size_t>( i )], std::sqrt( v[static_cast<size_t>( i + 1 )] * v[static_cast<size_t>( i + 1 )] +
                                                    2.0f * 9.0f * SegmentLength ) );
    for ( long i = 1; i < n; ++i )   // accelerating at 5 m/s2
        v[static_cast<size_t>( i )] = std::min(
            v[static_cast<size_t>( i )], std::sqrt( v[static_cast<size_t>( i - 1 )] * v[static_cast<size_t>( i - 1 )] +
                                                    2.0f * 5.0f * SegmentLength ) );
    float extra = 0.0f;
    for ( float s : v ) extra += SegmentLength * ( 1.0f / std::max( s, 5.0f ) - 1.0f / pace );
    return extra * tuning().m_time;
}

/**
 * @brief A point in a pose's frame.
 * @param[in] p  the pose
 * @param[in] x  metres to the left
 * @param[in] y  metres up
 * @param[in] z  metres forward
 * @return the world point
 */
Vec3d poseLocal( const Pose &p, float x, float y, float z )
{
    Vec3d r = p.m_pos;
    r.m_x += static_cast<double>( p.m_left.x * x + p.m_up.x * y + p.m_forward.x * z );
    r.m_y += static_cast<double>( p.m_left.y * x + p.m_up.y * y + p.m_forward.y * z );
    r.m_z += static_cast<double>( p.m_left.z * x + p.m_up.z * y + p.m_forward.z * z );
    return r;
}

/**
 * @brief A random count for a rate, rounded stochastically.
 * @param[in]     rate  events per second
 * @param[in]     dt    seconds
 * @param[in,out] r     generator
 * @return how many events this frame
 */
int emitCount( float rate, float dt, Rng &r )
{
    return static_cast<int>( rate * dt + r.uniform() );
}

/**
 * @brief Where ghosts are kept.
 * @return the folder
 */
std::string ghostDir()
{
    return configDirectory() + "/ghosts";
}

}   // namespace

Game::Game( Settings &settings, const LaunchOptions &options )
    : m_settings( settings ), m_options( options ), m_showStats( options.m_stats )
{
}

void Game::prewarm()
{
    biomeCount();
    worldRoute();
    countryTableSize();
    m_models.buildPropModels();
    startMark( "(prewarm done)" );
}

void Game::init()
{
    if ( m_options.m_camera >= 0 ) m_settings.m_camera = m_options.m_camera;
    if ( m_options.m_timeOfDay >= 0 ) m_settings.m_timeOfDay = m_options.m_timeOfDay;
    setColourBlind( m_settings.m_colourBlind );
    setTextScale( 1.0f + 0.15f * static_cast<float>( m_settings.m_textSize ) );
    lang::setLanguage( m_options.m_language.empty() ? m_settings.m_language : m_options.m_language );
    m_tuningBase = loadTuning( configDirectory() + "/tuning.ini" );
    tuning() = applyDifficulty( m_tuningBase, m_settings.m_difficulty );
    m_records.load( configDirectory() + "/records.txt" );
    earnAchievements( m_records );   // what was earned before there were achievements, without a fuss
    {
        std::ifstream run( configDirectory() + "/run.txt" );
        std::string   line;
        while ( run && std::getline( run, line ) )
            if ( line.rfind( "place=", 0 ) == 0 ) m_savedPlace = line.substr( 6 );
    }
    startMark( "records" );
    m_models.build();
    startMark( "models" );
    if ( m_options.m_car >= 0 ) m_settings.m_car = m_options.m_car;
    m_carIndex = std::clamp( m_settings.m_car, 0, DriveCount - 1 );
    m_paintIndex = std::clamp( m_settings.m_paint, 0, PaintCount - 1 );
    m_car.m_spec = carSpec( m_carIndex );
    applyLivery();
    m_renderer.init();
    startMark( "renderer" );
    m_world.init( &m_models );
    startMark( "world" );
    const std::vector<std::string> dirs = { std::string( GetApplicationDirectory() ) + "music",
                                            configDirectory() + "/music" };
    m_audioOk = !m_options.m_mute && m_audio.init( dirs );
    m_audio.setVolumes( m_settings.m_musicVolume, m_settings.m_sfxVolume );
    startMark( "audio" );
    m_haptics.init();
    startMark( "haptics" );
    m_lab.m_seed = randomSeed();
    m_lab.m_params.m_biome = SceneryWorld;
    TrackSetup fromCode;
    if ( !m_options.m_code.empty() && decodeTrack( m_options.m_code, fromCode ) )
    {
        startTrack( fromCode, ModeE::CUSTOM );
    }
    else if ( m_options.m_championship )
    {
        startChampionship();
    }
    else if ( !m_options.m_career.empty() )
    {
        startDemo();
        careerHook();
    }
    else if ( m_options.m_league > 0 || m_options.m_screen == "league" || m_options.m_screen == "calendar" ||
              m_options.m_screen == "rivals" || m_options.m_screen == "standings" || m_options.m_screen == "trophies" )
    {
        if ( m_options.m_league == 0 ) startDemo();
        openLeagueTest();
    }
    else if ( m_options.m_rally >= 0 )
    {
        startRally( m_options.m_rally );
    }
    else if ( m_options.m_journey >= 0 )
    {
        startJourney( m_options.m_journey );
    }
    else if ( m_options.m_screen.rfind( "plan", 0 ) == 0 )
    {
        // Testing: the planner's pages, with or without --play; --plan gives the places (--screen planner, plan-map,
        // plan-list, plan-routes, plan-mine).
        startDemo();
        openPlanner();
        RouteRequest wanted;
        const bool   given = requestFromOptions( wanted );
        if ( given ) m_planner.m_request = wanted;
        if ( m_options.m_screen == "plan-map" || m_options.m_screen == "plan-list" ) plannerPick( given );
        if ( m_options.m_screen == "plan-list" ) m_planner.m_page = PlannerPageE::LIST;
        if ( m_options.m_screen == "plan-routes" ) plannerProposals();
        if ( m_options.m_screen == "plan-mine" ) m_planner.m_page = PlannerPageE::MINE;
        if ( m_options.m_screen == "plan-resume" ) resumePlanned();
    }
    else if ( RouteRequest asked; m_options.m_screen.empty() && requestFromOptions( asked ) )
    {
        startPlanned( asked );
    }
    else if ( m_options.m_resume && resumeRun() )
    {
    }
    else if ( m_options.m_travel )
    {
        startTravel();
    }
    else if ( m_options.m_daily )
    {
        startDaily();
    }
    else if ( m_options.m_skipMenu )
    {
        if ( !m_options.m_placeTour.empty() )
        {
            m_tourName = tourStop( m_options, 0 );
            m_tourSeconds = m_options.m_quitAfter;
        }
        TrackSetup endless;
        endless.m_seed = m_options.m_seed ? ( ( m_options.m_seed & 0x1FFFFFFFull ) | 1ull ) : randomSeed();
        endless.m_params = endlessParams();
        startTrack( endless, ModeE::ENDLESS );
        if ( m_options.m_shelfSheet > 0 )
        {   // Testing: the souvenir shelf straight away.
            m_state = StateE::PASSPORT;
            m_passportPage = static_cast<int>( PassportE::SOUVENIRS );
            m_passportSheet = m_options.m_shelfSheet - 1;
        }
    }
    else
    {
        startDemo();
        if ( m_options.m_screen == "lab" ) m_state = StateE::LAB;
        if ( m_options.m_screen == "records" ) m_state = StateE::RECORDS;
        if ( m_options.m_screen == "garage" ) m_state = StateE::GARAGE;
        if ( m_options.m_screen == "rallies" ) m_state = StateE::RALLIES;
        if ( m_options.m_screen == "passport" ) m_state = StateE::PASSPORT;
        if ( m_options.m_screen == "settings" ) m_state = StateE::SETTINGS;
        if ( m_options.m_screen == "country" )
        {
            // Testing: the regions page with a country opened (--shape names it).
            m_state = StateE::PASSPORT;
            m_passportPage = static_cast<int>( PassportE::REGIONS );
            const auto rows = regionRows( true );
            for ( size_t i = 0; i < rows.size(); ++i )
                if ( m_options.m_shape == rows[i].m_country ) m_passportPick = static_cast<int>( i );
            m_passportCountry = m_passportPick;
        }
        if ( m_options.m_screen == "viewer" )
        {
            openViewer();
            m_viewerIndex = std::max( 0, landmarkByName( m_options.m_shape ) );
            if ( m_options.m_shapeTour > 0 ) m_viewerYaw = 0.9f;
        }
        if ( m_options.m_screen == "map" || m_options.m_screen == "stamps" || m_options.m_screen == "regions" || m_options.m_screen == "postcards" ||
             m_options.m_screen == "album" || m_options.m_screen == "awards" || m_options.m_screen == "shelf" )
        {
            m_state = StateE::PASSPORT;
            m_passportPage = static_cast<int>( m_options.m_screen == "stamps"    ? PassportE::STAMPS
                                               : m_options.m_screen == "map"     ? PassportE::MAP
                                               : m_options.m_screen == "regions" ? PassportE::REGIONS
                                               : m_options.m_screen == "album"   ? PassportE::ALBUM
                                               : m_options.m_screen == "awards"  ? PassportE::AWARDS
                                               : m_options.m_screen == "shelf"   ? PassportE::SOUVENIRS
                                                                                 : PassportE::POSTCARDS );
            if ( m_options.m_shelfSheet > 0 ) m_passportSheet = m_options.m_shelfSheet - 1;
        }
        if ( m_options.m_screen == "code" )
        {
            m_codeText = encodeTrack( m_lab );
            std::erase( m_codeText, '-' );
            openCodeEntry( m_codeText, false );
        }
        if ( m_options.m_menuRow >= 0 ) m_menuIndex = m_options.m_menuRow;
    }
    if ( m_options.m_screen == "two" )
    {   // (testing: also after --play)
        startDemo();
        openTwoSetup();
    }
    if ( !m_options.m_two.empty() )
    {
        // Testing: two players at once, "duel" or "tour" with ",side", ",rivals" and "results".
        const auto has = [&]( const char *word ) { return m_options.m_two.find( word ) != std::string::npos; };
        m_twoSetup.m_tour = has( "tour" );
        m_twoSetup.m_side = has( "side" );
        m_twoSetup.m_rivals = has( "rivals" );
        m_twoSetup.m_car[0] = m_carIndex;
        m_twoSetup.m_car[1] = has( "bike" ) ? CarCount : ( m_carIndex + 1 ) % CarCount;
        m_twoSetup.m_paint[0] = m_paintIndex;
        m_twoSetup.m_paint[1] = ( m_paintIndex + 1 ) % PaintCount;
        startTwo( has( "close" ) ? 7.0 : 15.0 );
        if ( has( "results" ) )
        {
            SeatTurn turn( *this );
            m_finished = true;
            m_ownTime = 214.6f;
            m_topSpeed = 71.0f;
            m_place = 2;
        }
        if ( has( "results" ) )
        {
            m_finished = true;
            m_ownTime = 209.3f;
            m_topSpeed = 74.0f;
            m_place = 1;
            m_twoWinner = 0;
            m_twoWins[0] = 1;
            m_state = StateE::TWO_RESULTS;
        }
    }
}

void Game::writeBench() const
{
    std::vector<float> f = m_bench.m_frames;
    if ( f.empty() ) return;
    std::sort( f.begin(), f.end() );
    double sum = 0.0;
    for ( float v : f ) sum += v;
    const double    n = static_cast<double>( f.size() );
    const auto      pct = [&]( double p ) { return f[std::min( f.size() - 1, static_cast<size_t>( p * n ) )]; };
    const GpuTimer &g = const_cast<Renderer &>( m_renderer ).gpu();
    const BiomeE    here = m_track->stageBiome( m_track->stageAt( m_car.m_s ) );
    std::ofstream   out( m_options.m_bench );
    out << "place " << placeName( here ) << "\n";
    out << "screen " << GetScreenWidth() << "x" << GetScreenHeight() << " scale " << m_settings.m_renderScale
        << " shadows " << ( m_settings.m_shadows ? 1 : 0 ) << " camera " << m_settings.m_camera << "\n";
    out << format( "frames %d  avg %.3f ms  median %.3f  p95 %.3f  p99 %.3f  max %.3f  fps %.0f\n",
                   static_cast<int>( n ), sum / n, pct( 0.5 ), pct( 0.95 ), pct( 0.99 ), f.back(), 1000.0 * n / sum );
    out << format( "slow frames %d over %.1f ms, %d over %.1f ms; worst %.1f ms at %.1f s into the drive, "
                   "%.0f m driven\n",
                   m_bench.m_slow.m_slow, static_cast<double>( SlowFrameMs ), m_bench.m_slow.m_verySlow,
                   static_cast<double>( VerySlowFrameMs ), static_cast<double>( m_bench.m_slow.m_worstMs ),
                   m_bench.m_slow.m_worstAt, m_bench.m_slow.m_worstMetres );
    out << format( "cpu update %.3f  draw %.3f (3d %.3f, 2d %.3f)  swap %.3f ms\n", m_bench.m_update / n,
                   m_bench.m_draw / n, m_bench.m_render / n, m_bench.m_overlay / n, m_bench.m_swap / n );
    out << format( "gpu shadows %.3f  scene %.3f  mirror %.3f  bloom %.3f  post %.3f  hud %.3f  sum %.3f ms\n",
                   g.average( GpuTimer::SHADOWS ), g.average( GpuTimer::SCENE ), g.average( GpuTimer::MIRROR ),
                   g.average( GpuTimer::BLOOM ), g.average( GpuTimer::POST ), g.average( GpuTimer::HUD ),
                   g.average( GpuTimer::SHADOWS ) + g.average( GpuTimer::SCENE ) + g.average( GpuTimer::MIRROR ) +
                       g.average( GpuTimer::BLOOM ) + g.average( GpuTimer::POST ) + g.average( GpuTimer::HUD ) );
    out << format(
        "world %d chunks  %.0fK triangles  %.1f vehicles  chunk bake avg %.2f ms  slowest %.2f ms  on the main thread %d\n",
        static_cast<int>( m_world.chunks().size() ), m_bench.m_triangles / n / 1000.0,
        static_cast<double>( m_bench.m_traffic ) / n,
        m_world.m_buildCount ? m_world.m_buildTotalMs / m_world.m_buildCount : 0.0f, m_world.m_buildMaxMs,
        m_world.m_syncBuilds );
    out << format( "driving %.2f km  crashes %d  scrapes %d  off the road %.1f s  drifting %.1f s  slipstream %.1f s  "
                   "drift %d\n",
                   ( m_car.m_s - std::max( 0.0, m_bench.m_from ) ) / 1000.0, m_bench.m_crashes, m_bench.m_scrapes,
                   m_bench.m_offroad, m_bench.m_drifting, m_bench.m_drafting, m_settings.m_drift );
    out << format( "oncoming %d  met %d  close calls %d  head-on %d\n", m_traffic.m_oncoming, m_bench.m_met,
                   m_bench.m_closeCalls, m_bench.m_headOn );
    for ( const std::string &line : m_bench.m_log ) out << line << "\n";
}

void Game::benchNote( const char *what )
{
    const Segment &seg = m_track->segment( static_cast<long>( m_car.m_s / SegmentLength ) );
    std::string    line = format( "crash (%s) at %.0f m: x %.1f of %.1f, %.0f m/s after, %d lanes;", what, m_car.m_s,
                                  m_car.m_x, seg.m_halfWidth, m_car.m_speed, static_cast<int>( seg.m_lanes ) );
    for ( const TrafficCar &c : m_traffic.m_cars )
        if ( std::abs( c.m_s - m_car.m_s ) < 60.0 && !c.m_swim )
            line += format( " [%+.0f m, x %.1f, %.0f m/s%s]", c.m_s - m_car.m_s, c.m_x, c.along(),
                            c.m_animal ? ", animal" : "" );
    m_bench.m_log.push_back( line );
}

void Game::shutdown()
{
    endTwo();   // (the settings keep what one player chose)
    if ( !m_options.m_bench.empty() ) writeBench();
    saveRecords();
    if ( m_postcardJob.valid() ) m_postcardJob.wait();
    unloadPostcards();
    if ( m_world.m_buildCount > 0 )
        TraceLog(
            LOG_INFO,
            "SUNSTREAK: %d chunks built, %.2f ms on average, %.2f ms the slowest, %d on the main thread, frame part peak %.2f ms",
            m_world.m_buildCount, m_world.m_buildTotalMs / m_world.m_buildCount, m_world.m_buildMaxMs,
            m_world.m_syncBuilds, m_world.m_buildPeakMs );
    m_audio.stopMusic();
    m_audio.shutdown();
    m_world.clear();
    m_renderer.unload();
    m_gear.release();
    m_models.unload();
}

void Game::saveRecords() const
{
    m_records.save( configDirectory() + "/records.txt" );
}

float Game::frontAt( double s, WeatherE &type ) const
{
    type = WeatherE::NONE;
    if ( m_options.m_weather >= 0 )
    {
        type = static_cast<WeatherE>( m_options.m_weather );
        return type == WeatherE::NONE ? 0.0f : 1.0f;
    }
    if ( m_mode == ModeE::LEAGUE && !m_demo )
    {
        // A league race has the calendar's weather from the grid to the line.
        const SkiesE skies = m_lg.m_calendar[static_cast<size_t>( m_lg.m_round )].m_venue.m_skies;
        type = skies == SkiesE::RAIN   ? WeatherE::RAIN
               : skies == SkiesE::SNOW ? WeatherE::SNOW
               : skies == SkiesE::FOG  ? WeatherE::FOG
                                       : WeatherE::NONE;
        return skies == SkiesE::CLEAR ? 0.0f : 0.85f;
    }
    if ( m_settings.m_weather != 0 || !m_track ) return 0.0f;
    // A front may come every 5 km, its weather that of the place it is over.
    constexpr double frontSpacing = 5000.0;
    const long       slot = static_cast<long>( s / frontSpacing );
    float            best = 0.0f;
    for ( long st = std::max( 0L, slot - 1 ); st <= slot + 1; ++st )
    {
        const uint64_t h = hash64( m_seed * 977 + static_cast<uint64_t>( st ) * 131 + 17 );
        const double   centre =
            ( static_cast<double>( st ) + 0.25 + 0.5 * static_cast<double>( ( h >> 8 ) % 1000 ) / 1000.0 ) *
            frontSpacing;
        const BiomeE   stage = m_track->stageBiome( m_track->stageAt( centre ) );
        const ClimateE climate = biomeDef( stage ).m_climate;
        if ( climate == ClimateE::NONE ) continue;
        const bool ice = biomeDef( stage ).m_piste;   // over the ice: whiteout and katabatic wind, no rain
        // Where the data knows the place's real climate, its rain of the month decides how often a front comes (a third
        // of the stretches in an average month, hardly any in the dry season) and its temperature whether it snows;
        // the deserts keep their sandstorms.
        const PlaceClimate *real =
            seasonClock().phaseAt( centre ) >= 0.0f && climate != ClimateE::ARID ? placeClimate( stage ) : nullptr;
        const float date = seasonClock().dateAt( centre );
        const float warmth = real ? climateTemperature( *real, date ) : 10.0f;
        const float chance =
            ice    ? 40.0f
            : real ? clampf( 34.0f * std::pow( climatePrecipitation( *real, date ) / 60.0f, 0.8f ), 3.0f, 70.0f )
                   : 34.0f;
        if ( static_cast<float>( h % 100 ) >= chance ) continue;
        const bool   white = ice && ( h >> 32 ) % 2 == 0;
        const double half = ( white ? 450.0 : 700.0 ) + static_cast<double>( ( h >> 20 ) % ( white ? 300 : 900 ) );
        const float  k = 1.0f - smoothstepf( static_cast<float>( half * 0.5 ), static_cast<float>( half ),
                                             static_cast<float>( std::abs( s - centre ) ) );
        if ( k <= best ) continue;
        best = k;
        static const WeatherE temperate[4] = { WeatherE::RAIN, WeatherE::RAIN, WeatherE::FOG, WeatherE::STORM };
        if ( ice )
        {
            type = white ? WeatherE::WHITEOUT : WeatherE::KATABATIC;
            continue;
        }
        switch ( climate )
        {
        case ClimateE::ARID: type = WeatherE::SANDSTORM; break;
        case ClimateE::COLD: type = real && warmth > 1.5f ? temperate[( h >> 32 ) % 4] : WeatherE::SNOW; break;
        case ClimateE::TROPICAL:
        {
            // In South and Southeast Asia every other tropical front is the monsoon.
            const BiomeDef &place = biomeDef( m_track->stageBiome( m_track->stageAt( centre ) ) );
            const FleetE    fleet = place.m_country ? countryInfo( place.m_country ).m_fleet : FleetE::COUNT;
            const bool      monsoon =
                ( fleet == FleetE::SOUTH_ASIA || fleet == FleetE::SOUTHEAST_ASIA ) && ( h >> 40 ) % 2 == 0;
            type = monsoon ? WeatherE::MONSOON : ( h >> 32 ) % 3 == 0 ? WeatherE::RAIN : WeatherE::STORM;
            break;
        }
        default: type = real && warmth <= 0.5f ? WeatherE::SNOW : temperate[( h >> 32 ) % 4]; break;
        }
    }
    return best;
}

float Game::wantedHour() const
{
    static const float fixed[4] = { 6.6f, 12.5f, 19.6f, 23.0f };
    if ( m_mode == ModeE::LEAGUE && !m_demo )
        return static_cast<float>( m_lg.m_calendar[static_cast<size_t>( m_lg.m_round )].m_venue.m_hour );
    if ( m_settings.m_timeOfDay >= 2 ) return fixed[std::clamp( m_settings.m_timeOfDay - 2, 0, 3 )];
    if ( m_settings.m_timeOfDay != 1 || !m_track ) return -1.0f;
    // Local solar time: the universal hour (an hour per ten kilometres) plus the place's longitude.
    GeoPoint where;
    if ( !placeLocation( m_track->biomeMix( m_car.m_s ).m_from, where ) ) return -1.0f;
    const double utc = m_clockStart + ( m_car.m_s - m_startS ) / 10000.0;
    return static_cast<float>( std::fmod( utc + where.m_lon / 15.0 + 48.0, 24.0 ) );
}

Environment Game::sceneEnvironment( double s ) const
{
    Environment    e = environmentAt( *m_track, s );
    const BiomeMix mix = m_track->biomeMix( s );
    const float    under = ( biomeDef( mix.m_from ).m_underwater ? 1.0f - mix.m_t : 0.0f ) +
                           ( biomeDef( mix.m_to ).m_underwater ? mix.m_t : 0.0f );
    const bool ice = biomeDef( mix.m_t < 0.5f ? mix.m_from : mix.m_to ).m_piste;
    // On the sea floor the hour does not reach: the sea keeps its own light.
    if ( ice && m_hour < 0.0f )
    {
        // Over the ice the sun keeps to the date even under the place's own sky: it never sets in December and never
        // rises in June.
        GeoPoint where;
        if ( placeLocation( mix.m_from, where ) )
        {
            const float height = sunHeightAt( where.m_lat, seasonClock().dateAt( s ), 12.0f );
            if ( height < -4.0f )
                e = environmentAtHour( e, 23.0f );
            else if ( height < 1.0f )
                e = environmentAtSun( e, 10.0f, where.m_lat, seasonClock().dateAt( s ) );
            else
                e.m_sunElevation = std::min( e.m_sunElevation, height + 6.0f );
        }
    }
    if ( m_hour >= 0.0f )
    {
        // On the tour's clock the sun stands where it really stands at the place and the date (its height sets the sky
        // and the length of the shadows); the fixed times of day keep their own sun.
        GeoPoint   where;
        const bool real = ( m_settings.m_timeOfDay == 1 || ( m_mode == ModeE::LEAGUE && !m_demo ) ) &&
                          placeLocation( mix.m_from, where );
        e = blendEnvironment( real ? environmentAtSun( e, m_hour, where.m_lat, seasonClock().dateAt( s ) )
                                   : environmentAtHour( e, m_hour ),
                              e, under );
    }
    e.m_underwater = smoothstepf( 0.35f, 0.65f, under );
    // Dirty air where the place's pollution index is high: thicker in the heating season and at night, thinner in the
    // monsoon and in the afternoon, where the data knows the place's air (the month counts with the seasons on, the hour
    // with the sky on the clock).
    const float phase = seasonClock().phaseAt( s );
    const float smog = lerpf( smogAt( mix.m_from, phase, m_hour ), smogAt( mix.m_to, phase, m_hour ), mix.m_t );
    e = withSmog( e, smog );
    // The region's own light and air (data/air.txt); on the sea floor the sea keeps its own.
    e = withAir( e, mixAir( mixAir( airOf( mix.m_from, phase ), airOf( mix.m_to, phase ), mix.m_t ), AirLook{},
                            e.m_underwater ) );
    // The season: snow falling in winter, leaves in autumn, petals in spring.
    const SeasonLook la = seasonAt( mix.m_from, phase ), lb = seasonAt( mix.m_to, phase );
    const bool       cold = biomeDef( mix.m_t < 0.5f ? mix.m_from : mix.m_to ).m_climate == ClimateE::COLD;
    e.m_snow = std::max( e.m_snow, lerpf( la.m_winter, lb.m_winter, mix.m_t ) * ( cold ? 0.55f : 0.3f ) );
    e.m_leaves = lerpf( la.m_autumn, lb.m_autumn, mix.m_t ) * 0.5f;
    e.m_petals = lerpf( la.m_spring, lb.m_spring, mix.m_t ) * 0.4f;
    // An ice road has its winter days clear: nothing falls on it but what the weather brings.
    e.m_snow *= 1.0f - lerpf( biomeDef( mix.m_from ).m_ice ? 1.0f : 0.0f, biomeDef( mix.m_to ).m_ice ? 1.0f : 0.0f, mix.m_t );
    // A festival: colour in the air, the northern lights once it is dark.
    const int fest = festivalAt( mix.m_t < 0.5f ? mix.m_from : mix.m_to, seasonClock().dateAt( s ) );
    if ( fest >= 0 )
    {
        const Festival &f = festivals()[static_cast<size_t>( fest )];
        if ( !f.m_confetti.empty() )
        {
            e.m_confetti = 0.6f;
            e.m_festival = fest;
        }
        if ( f.m_aurora ) e.m_aurora = std::max( e.m_aurora, smoothstepf( 0.2f, 0.6f, e.m_stars ) );
    }
    // Fog lying low in the valleys of the temperate and cold places when the sun is low; the air shimmering over the road
    // where it is hot and the sun is high.
    const ClimateE climate = biomeDef( mix.m_t < 0.5f ? mix.m_from : mix.m_to ).m_climate;
    const float    elevation = e.m_sunElevation;
    if ( climate == ClimateE::TEMPERATE || climate == ClimateE::COLD )
        e.m_groundFog = 0.7f * smoothstepf( -6.0f, 0.0f, elevation ) * ( 1.0f - smoothstepf( 8.0f, 16.0f, elevation ) );
    // Beside a canyon it would lie over the whole view, all of which is below the road.
    const float gorge = lerpf( hasGorge( biomeDef( mix.m_from ) ) ? 1.0f : 0.0f, hasGorge( biomeDef( mix.m_to ) ) ? 1.0f : 0.0f, mix.m_t );
    e.m_groundFog *= 1.0f - 0.88f * gorge;
    if ( climate == ClimateE::ARID || climate == ClimateE::TROPICAL )
        e.m_heat = smoothstepf( 25.0f, 50.0f, elevation ) * ( climate == ClimateE::ARID ? 1.0f : 0.6f ) *
                   ( 1.0f - e.m_rain ) * ( 1.0f - e.m_dust );
    WeatherE    type = WeatherE::NONE;
    const float k = frontAt( s, type );
    if ( ice )
    {
        e.m_snow = 0.0f;
        e.m_groundFog = 0.0f;
        // The southern lights once it is dark; now and then ice crystals ring a low sun.
        e.m_aurora = std::max( e.m_aurora, smoothstepf( 0.15f, 0.55f, e.m_stars ) );
        if ( e.m_stars < 0.2f && hash64( m_seed * 31 + static_cast<uint64_t>( m_track->stageAt( s ) ) ) % 3 != 0 )
            e.m_halo = smoothstepf( 1.0f, 4.0f, e.m_sunElevation ) * ( 1.0f - smoothstepf( 20.0f, 30.0f, e.m_sunElevation ) );
        // (Dark, but never so that the flags cannot be found.)
        if ( e.m_stars > 0.3f )
        {
            e.m_headlights = 1.0f;
            e.m_ambientTop = lerpColor( e.m_ambientTop, Color{ 96, 122, 176, 255 }, 0.35f );
        }
    }
    if ( k <= 0.0f )
    {
        placePeak( e, *m_track, s, smog );
        return e;
    }
    auto toward = [k]( Color a, Color b, float amount ) { return lerpColor( a, b, k * amount ); };
    e.m_heat *= 1.0f - k;
    switch ( type )
    {
    case WeatherE::RAIN:
    case WeatherE::STORM:
    {
        const bool storm = type == WeatherE::STORM;
        e.m_rain = std::max( e.m_rain, k * ( storm ? 0.95f : 0.7f ) );
        e.m_lightning = std::max( e.m_lightning, storm ? k * 0.6f : 0.0f );
        e.m_cloudAmount = std::max( e.m_cloudAmount, 0.6f + 0.4f * k );
        e.m_cloudColor = toward( e.m_cloudColor, Color{ 110, 116, 126, 255 }, storm ? 0.9f : 0.6f );
        e.m_sunIntensity *= 1.0f - 0.45f * k;
        e.m_skyZenith = toward( e.m_skyZenith, Color{ 96, 104, 116, 255 }, storm ? 0.8f : 0.55f );
        e.m_skyHorizon = toward( e.m_skyHorizon, Color{ 150, 156, 164, 255 }, 0.6f );
        e.m_fogColor = toward( e.m_fogColor, Color{ 150, 156, 164, 255 }, 0.6f );
        e.m_fogDensity *= 1.0f + 0.9f * k;
        e.m_headlights = std::max( e.m_headlights, 0.35f * k );
        e.m_saturation = lerpf( e.m_saturation, 0.9f, k );
        break;
    }
    case WeatherE::MONSOON:
        e.m_rain = std::max( e.m_rain, k );
        e.m_lightning = std::max( e.m_lightning, k * 0.25f );
        e.m_cloudAmount = std::max( e.m_cloudAmount, 0.8f + 0.2f * k );
        e.m_cloudColor = toward( e.m_cloudColor, Color{ 92, 98, 104, 255 }, 0.9f );
        e.m_sunIntensity *= 1.0f - 0.6f * k;
        e.m_skyZenith = toward( e.m_skyZenith, Color{ 84, 92, 100, 255 }, 0.85f );
        e.m_skyHorizon = toward( e.m_skyHorizon, Color{ 138, 146, 150, 255 }, 0.7f );
        e.m_fogColor = toward( e.m_fogColor, Color{ 138, 146, 150, 255 }, 0.7f );
        e.m_fogDensity *= 1.0f + 1.6f * k;
        e.m_headlights = std::max( e.m_headlights, 0.5f * k );
        e.m_saturation = lerpf( e.m_saturation, 0.85f, k );
        break;
    case WeatherE::FOG:
        e.m_groundFog = std::max( e.m_groundFog, 0.85f * k );
        e.m_fogColor = toward( e.m_fogColor, Color{ 206, 212, 218, 255 }, 0.8f );
        e.m_skyHorizon = toward( e.m_skyHorizon, Color{ 206, 212, 218, 255 }, 0.8f );
        e.m_fogDensity = lerpf( e.m_fogDensity, 0.009f, k );
        e.m_sunIntensity *= 1.0f - 0.35f * k;
        e.m_headlights = std::max( e.m_headlights, 0.5f * k );
        break;
    case WeatherE::SNOW:
        e.m_snow = std::max( e.m_snow, 0.85f * k );
        e.m_cloudAmount = std::max( e.m_cloudAmount, 0.7f + 0.3f * k );
        e.m_cloudColor = toward( e.m_cloudColor, Color{ 214, 218, 226, 255 }, 0.8f );
        e.m_skyZenith = toward( e.m_skyZenith, Color{ 170, 178, 192, 255 }, 0.7f );
        e.m_skyHorizon = toward( e.m_skyHorizon, Color{ 214, 220, 230, 255 }, 0.7f );
        e.m_fogColor = toward( e.m_fogColor, Color{ 214, 220, 230, 255 }, 0.7f );
        e.m_fogDensity *= 1.0f + 1.6f * k;
        e.m_sunIntensity *= 1.0f - 0.4f * k;
        break;
    case WeatherE::SANDSTORM:
    {
        const Color sand = { 206, 160, 104, 255 };
        e.m_dust = std::max( e.m_dust, k );
        e.m_fogColor = toward( e.m_fogColor, sand, 0.9f );
        e.m_skyHorizon = toward( e.m_skyHorizon, sand, 0.9f );
        e.m_skyZenith = toward( e.m_skyZenith, Color{ 170, 140, 104, 255 }, 0.7f );
        e.m_ambientTop = toward( e.m_ambientTop, sand, 0.5f );
        e.m_sunColor = toward( e.m_sunColor, Color{ 255, 190, 120, 255 }, 0.6f );
        e.m_fogDensity = lerpf( e.m_fogDensity, 0.0075f, k );
        e.m_sunIntensity *= 1.0f - 0.5f * k;
        e.m_cloudAmount *= 1.0f - 0.7f * k;
        e.m_headlights = std::max( e.m_headlights, 0.45f * k );
        break;
    }
    case WeatherE::WHITEOUT:
    {
        // One pale grey for sky, land and air; darker when the sun is down. Three pairs of flags stay in sight.
        const float light = 0.25f + 0.75f * smoothstepf( -10.0f, 4.0f, e.m_sunElevation );
        const Color pale = scaleColor( Color{ 210, 216, 226, 255 }, light );
        e.m_skyZenith = toward( e.m_skyZenith, pale, 0.98f );
        e.m_skyHorizon = toward( e.m_skyHorizon, pale, 1.0f );
        e.m_fogColor = toward( e.m_fogColor, pale, 1.0f );
        e.m_mountainNear = toward( e.m_mountainNear, pale, 1.0f );
        e.m_mountainFar = toward( e.m_mountainFar, pale, 1.0f );
        e.m_cloudColor = toward( e.m_cloudColor, pale, 1.0f );
        e.m_cloudAmount *= 1.0f - k;
        e.m_fogDensity = lerpf( e.m_fogDensity, 0.0085f, k );
        e.m_sunIntensity *= 1.0f - 0.75f * k;
        e.m_sunSize *= 1.0f - k;
        e.m_stars *= 1.0f - k;
        e.m_aurora *= 1.0f - k;
        e.m_halo *= 1.0f - k;
        e.m_drift = 0.35f * k;
        break;
    }
    case WeatherE::KATABATIC:
        e.m_drift = std::max( e.m_drift, k );
        e.m_fogColor = toward( e.m_fogColor, Color{ 214, 224, 240, 255 }, 0.4f );
        e.m_fogDensity *= 1.0f + 0.5f * k;
        break;
    default: break;
    }
    // Last, so that the weather's fog and snow hide it.
    placePeak( e, *m_track, s, smog );
    return e;
}

int Game::today()
{
    const std::time_t now = std::time( nullptr );
    const std::tm    *t = std::localtime( &now );
    return t ? ( t->tm_year + 1900 ) * 10000 + ( t->tm_mon + 1 ) * 100 + t->tm_mday : 20260101;
}

void Game::startDaily()
{
    const int  date = today();
    TrackSetup s;
    s.m_seed = ( hash64( 0xDA11ull + static_cast<uint64_t>( date ) ) & 0x1FFFFFFFull ) | 1ull;
    s.m_params.m_biome = SceneryWorld;
    m_dailyTwist = static_cast<int>( hash64( static_cast<uint64_t>( date ) * 7 ) % 4 );
    if ( m_dailyTwist == 1 ) s.m_params.m_traffic = 8;
    if ( m_dailyTwist == 2 ) s.m_params.m_obstacles = 7;
    if ( m_dailyTwist == 3 )
    {
        s.m_params.m_curvy = 8;
        s.m_params.m_sharp = 7;
    }
    if ( m_records.m_dailyDate != date )
    {
        m_records.m_dailyDate = date;
        m_records.m_dailyBest = 0;
        ++m_records.m_dailyDays;
    }
    startTrack( s, ModeE::DAILY );
    static const char *twists[4] = { "THE WORLD TOUR", "RUSH HOUR", "ROADWORKS EVERYWHERE", "ALL BENDS" };
    popup( "DAILY CHALLENGE", twists[m_dailyTwist], Gold, 1.0f, 3.5f );
}

void Game::startRally( int index )
{
    const auto &list = rallies();
    if ( index < 0 || index >= static_cast<int>( list.size() ) ) return;
    m_rally = index;
    m_journey = -1;
    TrackSetup s;
    s.m_seed = ( hash64( 0xBA11ull + static_cast<uint64_t>( index ) * 977 ) & 0x1FFFFFFFull ) | 1ull;
    s.m_params.m_biome = SceneryWorld;
    for ( BiomeE b : list[static_cast<size_t>( index )].m_stages )
        s.m_params.m_stages.push_back( static_cast<uint16_t>( b ) );
    s.m_params.m_length = static_cast<double>( s.m_params.m_stages.size() ) * StageLength;
    startTrack( s, ModeE::RALLY );
    m_code = "RALLY-" + std::to_string( index + 1 );
    m_ghost.load( ghostDir(), m_code );
    popup( list[static_cast<size_t>( index )].m_name, list[static_cast<size_t>( index )].m_sub, Gold, 1.0f, 3.5f );
}

std::vector<std::string> Game::gameOverItems() const
{
    switch ( m_mode )
    {
    case ModeE::ENDLESS: return { "RETRY SAME TRACK", "NEW TRACK", "WATCH REPLAY", "TITLE" };
    case ModeE::DAILY: return { "RETRY", "WATCH REPLAY", "TITLE" };
    case ModeE::RALLY: return { "RETRY", m_planner.m_driving ? "PLANNER" : "RALLIES", "WATCH REPLAY", "TITLE" };
    default: return { "RETRY", "TRACK LAB", "WATCH REPLAY", "TITLE" };
    }
}

void Game::startReplay( StateE back )
{
    if ( m_replay.size() < 20 )
    {
        popup( "NO REPLAY", "", Red, 0.8f, 1.5f );
        return;
    }
    m_replayReturn = back;
    m_replayIndex = m_menuIndex;
    const ReplayFrame &first = m_replay.front();
    const int          rivals = static_cast<int>( first.m_rivals.size() );
    const auto         choices = m_track ? m_track->tourChoices() : std::vector<int8_t>();
    setupTrack( m_seed, first.m_s, m_setup.m_params, &choices );
    m_race.m_rivals.resize( static_cast<size_t>( rivals ) );
    for ( int i = 0; i < rivals; ++i )
        m_race.m_rivals[static_cast<size_t>( i )].m_driver = first.m_rivals[static_cast<size_t>( i )].m_model;
    m_replayT = first.m_t;
    m_replayCursor = 0;
    m_state = StateE::REPLAY;
    m_stateTime = 0.0f;
}

void Game::endReplay()
{
    m_state = m_replayReturn;
    m_menuIndex = m_replayIndex;
    m_stateTime = 2.0f;
}

void Game::replayStep( float dt )
{
    m_replayT += dt;
    while ( m_replayCursor + 1 < m_replay.size() && m_replay[m_replayCursor + 1].m_t <= m_replayT )
        for ( const CrashEvent &e : m_replay[++m_replayCursor].m_crashes ) crashEffects( e );
    if ( m_replayCursor + 1 >= m_replay.size() )
    {
        endReplay();
        return;
    }
    const ReplayFrame &a = m_replay[m_replayCursor], &b = m_replay[m_replayCursor + 1];
    const float        k = clampf( ( m_replayT - a.m_t ) / std::max( 1e-3f, b.m_t - a.m_t ), 0.0f, 1.0f );
    m_car.m_s = a.m_s + ( b.m_s - a.m_s ) * k;
    m_car.m_x = lerpf( a.m_x, b.m_x, k );
    m_car.m_y = a.m_y + ( b.m_y - a.m_y ) * k;
    m_car.m_yawVisual = lerpf( a.m_yaw, b.m_yaw, k );
    m_car.m_spin = lerpf( a.m_spin, b.m_spin, k );
    m_car.m_vy = lerpf( a.m_vy, b.m_vy, k );
    m_car.m_speed = lerpf( a.m_speed, b.m_speed, k );
    m_car.m_rpm = lerpf( a.m_rpm, b.m_rpm, k );
    m_car.m_throttle = lerpf( a.m_throttle, b.m_throttle, k );
    m_car.m_airborne = a.m_airborne;
    m_car.m_boosting = a.m_boost;
    m_car.m_lean = lerpf( a.m_lean, b.m_lean, k );
    m_car.m_wheelie = lerpf( a.m_wheelie, b.m_wheelie, k );
    m_car.m_fallTimer = a.m_fall;
    m_car.m_grace = a.m_grace;
    m_car.m_wobble = 0.0f;
    m_car.m_pitch = 0.0f;
    m_car.m_braking = false;
    m_car.m_steer = 0.0f;
    m_traffic.m_cars.clear();
    for ( const ReplayFrame::Other &o : a.m_traffic )
    {
        TrafficCar c;
        c.m_s = o.m_s;
        c.m_x = o.m_x;
        c.m_yaw = o.m_yaw;
        c.m_model = o.m_model;
        c.m_length = m_models.m_traffic[static_cast<size_t>( o.m_model )].m_length;
        c.m_width = m_models.m_traffic[static_cast<size_t>( o.m_model )].m_width;
        c.m_lift = o.m_lift;
        c.m_swim = o.m_lift > 0.0f && !o.m_down;
        c.m_oncoming = o.m_oncoming;   // its wheels roll that way
        c.m_roll = o.m_roll;
        c.m_state = o.m_state;
        c.m_down = o.m_down;
        c.m_damage = o.m_damage;
        c.m_xOff = o.m_xOff;
        c.m_plate = o.m_plate;
        c.m_plateAt = o.m_plateAt;
        m_traffic.m_cars.push_back( c );
    }
    for ( const ReplayFrame::Slide &s : a.m_slides )
    {
        TrafficCar &c = m_traffic.m_cars[s.m_other];
        c.m_speed = s.m_speed;
        c.m_vx = s.m_vx;
        c.m_trail = s.m_trail;
    }
    m_traffic.m_riders = a.m_riders;
    m_traffic.m_debris = a.m_debris;
    for ( size_t i = 0; i < a.m_rivals.size() && i < m_race.m_rivals.size() && i < b.m_rivals.size(); ++i )
    {
        Rival &r = m_race.m_rivals[i];
        r.m_s = a.m_rivals[i].m_s + ( b.m_rivals[i].m_s - a.m_rivals[i].m_s ) * k;
        r.m_x = lerpf( a.m_rivals[i].m_x, b.m_rivals[i].m_x, k );
        r.m_yaw = a.m_rivals[i].m_yaw;
    }
    Track &track = *m_track;
    track.generateTo( m_car.m_s + ViewDistance + 600.0 );
    track.discardBefore( m_car.m_s - 400.0 );
    m_world.update( track, m_car.m_s, 1 );
    emitParticles( dt );
    m_particles.update( dt );
    updateCamera( dt );
    updateAudio();
}

bool Game::replayCamera()
{
    const Track &track = *m_track;
    // A post every 150 m beside the road; one in five is a helicopter, one in five the chase camera.
    const long     post = static_cast<long>( ( m_car.m_s + 40.0 ) / 150.0 );
    const uint64_t h = hash64( m_seed * 31 + static_cast<uint64_t>( post ) );
    const int      kind = static_cast<int>( h % 5 );
    if ( kind == 4 ) return false;
    // (A fallen motorcycle spins: the cameras do not go round with it.)
    const Pose  p = m_car.fallen() ? roadPose( track, m_car.m_s, m_car.m_x, 0.0f ) : m_car.pose( track );
    const Vec3d target = poseLocal( p, 0.0f, 0.6f, 0.0f );
    if ( kind == 3 )
    {
        m_cam.m_pos = poseLocal( p, 0.0f, 16.0f, -24.0f );
        m_cam.m_fovY = 46.0f;
    }
    else
    {
        const double   camS = static_cast<double>( post ) * 150.0 + 110.0;
        const Segment &seg = track.segment( static_cast<long>( camS / SegmentLength ) );
        const float    side = ( h >> 8 ) & 1 ? 1.0f : -1.0f;
        // On a pole at the edge of the shoulder, clear of the houses that crowd a city street.
        Vec3d pos = track.pointAt( camS, side * ( seg.m_halfWidth + RumbleWidth + 1.3f ), 0.0f );
        pos.m_y =
            std::max( pos.m_y, track.pointAt( camS, 0.0f, 0.0f ).m_y ) + 2.2 + static_cast<double>( ( h >> 12 ) % 3 );
        m_cam.m_pos = pos;
        const Vector3 d = relativeTo( target, pos );
        const float   dist = std::max( 5.0f, Vector3Length( d ) );
        m_cam.m_fovY = clampf( 2.0f * std::atan( 7.0f / dist ) * 57.2958f, 14.0f, 64.0f );
    }
    m_cam.m_forward = Vector3Normalize( relativeTo( target, m_cam.m_pos ) );
    m_cam.m_up = Vector3{ 0, 1, 0 };
    m_blur = 0.0f;
    m_camInit = true;
    return true;
}

void Game::photoStep( float dt )
{
    const bool  pad = IsGamepadAvailable( 0 );
    const float turn = ( IsKeyDown( KEY_RIGHT ) ? 1.0f : 0.0f ) - ( IsKeyDown( KEY_LEFT ) ? 1.0f : 0.0f ) +
                       ( pad ? GetGamepadAxisMovement( 0, GAMEPAD_AXIS_LEFT_X ) : 0.0f );
    const float tilt = ( IsKeyDown( KEY_UP ) ? 1.0f : 0.0f ) - ( IsKeyDown( KEY_DOWN ) ? 1.0f : 0.0f ) -
                       ( pad ? GetGamepadAxisMovement( 0, GAMEPAD_AXIS_LEFT_Y ) : 0.0f );
    float       zoom =
        ( IsKeyDown( KEY_MINUS ) || IsKeyDown( KEY_KP_SUBTRACT ) || IsKeyDown( KEY_PAGE_DOWN ) ? 1.0f : 0.0f ) -
        ( IsKeyDown( KEY_EQUAL ) || IsKeyDown( KEY_KP_ADD ) || IsKeyDown( KEY_PAGE_UP ) ? 1.0f : 0.0f );
    if ( pad )
        zoom += ( GetGamepadAxisMovement( 0, GAMEPAD_AXIS_LEFT_TRIGGER ) -
                  GetGamepadAxisMovement( 0, GAMEPAD_AXIS_RIGHT_TRIGGER ) ) *
                0.5f;
    m_photoYaw += turn * 1.4f * dt;
    m_photoPitch = clampf( m_photoPitch + tilt * 0.8f * dt, -0.08f, 1.35f );
    m_photoDist = clampf( m_photoDist * ( 1.0f + zoom * 1.2f * dt ), 3.2f, 45.0f );
    const Pose  p = m_car.pose( *m_track );
    const float c = std::cos( m_photoPitch );
    m_cam.m_pos = poseLocal( p, std::sin( m_photoYaw ) * c * m_photoDist, 0.6f + std::sin( m_photoPitch ) * m_photoDist,
                             -std::cos( m_photoYaw ) * c * m_photoDist );
    m_cam.m_forward = Vector3Normalize( relativeTo( poseLocal( p, 0.0f, 0.65f, 0.0f ), m_cam.m_pos ) );
    m_cam.m_up = Vector3{ 0, 1, 0 };
    m_cam.m_fovY = 50.0f;
    m_blur = 0.0f;
}

void Game::takePhoto()
{
    m_photoWanted = false;
    rlDrawRenderBatchActive();
    const int   w = GetRenderWidth(), h = GetRenderHeight();
    Image       full = { rlReadScreenPixels( w, h ), w, h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
    const auto  biome = static_cast<int>( m_track->biomeMix( m_car.m_s ).m_from );
    std::string place = biomeDef( static_cast<BiomeE>( biome ) ).m_name;
    std::replace( place.begin(), place.end(), ' ', '_' );
    const std::string dir = configDirectory();
    const std::string photo =
        dir + "/photos/" + place + "-" + std::to_string( static_cast<long long>( std::time( nullptr ) ) ) + ".png";
    const std::string card = dir + "/postcards/" + std::to_string( biome ) + ".png";
    m_records.m_postcards.set( static_cast<size_t>( biome ) );
    const auto old = m_postcardTex.find( biome );
    if ( old != m_postcardTex.end() )
    {
        UnloadTexture( old->second );
        m_postcardTex.erase( old );
    }
    if ( m_postcardJob.valid() ) m_postcardJob.wait();
    m_postcardJob = std::async( std::launch::async,
                                [full, dir, photo, card]() mutable
                                {
                                    std::error_code ec;
                                    std::filesystem::create_directories( dir + "/photos", ec );
                                    std::filesystem::create_directories( dir + "/postcards", ec );
                                    ExportImage( full, photo.c_str() );
                                    const int ch = std::min( full.height, full.width * 9 / 16 ), cw = ch * 16 / 9;
                                    ImageCrop( &full, Rectangle{ static_cast<float>( full.width - cw ) * 0.5f,
                                                                 static_cast<float>( full.height - ch ) * 0.5f,
                                                                 static_cast<float>( cw ), static_cast<float>( ch ) } );
                                    ImageResize( &full, 480, 270 );
                                    ExportImage( full, card.c_str() );
                                    UnloadImage( full );
                                } );
    popup( "PHOTO SAVED", "AND SENT AS A POSTCARD", Cyan, 0.8f, 2.0f, true );
    saveRecords();
}

void Game::applyLivery()
{
    m_settings.m_car = m_carIndex;
    m_settings.m_paint = m_paintIndex;
    m_settings.m_rims = std::clamp( m_settings.m_rims, 0, RimCount - 1 );
    m_settings.m_decal = std::clamp( m_settings.m_decal, 0, DecalCount - 1 );
    m_settings.m_decalColor = std::clamp( m_settings.m_decalColor, 0, PaintCount - 1 );
    m_models.buildLivery( Livery{ m_carIndex, m_paintIndex, m_settings.m_rims, m_settings.m_decal, m_settings.m_decalColor,
                                  wornPatch() } );
    m_models.buildPlayerPlate( m_settings.m_homeCountry, m_settings.m_plateText );
}

void Game::earn( int64_t points )
{
    if ( points <= 0 || m_demo ) return;
    m_earned += points;
    m_records.m_points += points;
}

void Game::takePostcard( BiomeE biome )
{
    m_postcardWanted = -1;
    m_records.m_postcards.set( static_cast<size_t>( biome ) );
    // Read what the renderer drew (the HUD comes after); scale and save it on a worker.
    rlDrawRenderBatchActive();
    const int         w = GetRenderWidth(), h = GetRenderHeight();
    Image             img = { rlReadScreenPixels( w, h ), w, h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
    const std::string dir = configDirectory() + "/postcards";
    const std::string file = dir + "/" + std::to_string( static_cast<int>( biome ) ) + ".png";
    if ( m_postcardJob.valid() ) m_postcardJob.wait();
    m_postcardJob = std::async( std::launch::async,
                                [img, dir, file]() mutable
                                {
                                    const int ch = std::min( img.height, img.width * 9 / 16 ), cw = ch * 16 / 9;
                                    ImageCrop( &img, Rectangle{ static_cast<float>( img.width - cw ) * 0.5f,
                                                                static_cast<float>( img.height - ch ) * 0.5f,
                                                                static_cast<float>( cw ), static_cast<float>( ch ) } );
                                    ImageResize( &img, 480, 270 );
                                    std::error_code ec;
                                    std::filesystem::create_directories( dir, ec );
                                    ExportImage( img, file.c_str() );
                                    UnloadImage( img );
                                } );
    const auto old = m_postcardTex.find( static_cast<int>( biome ) );
    if ( old != m_postcardTex.end() )
    {
        UnloadTexture( old->second );
        m_postcardTex.erase( old );
    }
    popup( "POSTCARD", placeName( biome ), Cyan, 0.7f, 2.6f, true );
}

void Game::unloadPostcards()
{
    for ( auto &[biome, tex] : m_postcardTex ) UnloadTexture( tex );
    m_postcardTex.clear();
    for ( auto &[name, tex] : m_albumTex ) UnloadTexture( tex );
    m_albumTex.clear();
    if ( m_mapTex.id ) UnloadTexture( m_mapTex );
    m_mapTex = Texture2D{};
    if ( m_polarTex.id ) UnloadTexture( m_polarTex );
    m_polarTex = Texture2D{};
    m_mapSeen = -1;
}

void Game::takeAlbumPhoto()
{
    const std::string name = landmarkName( m_albumWanted );
    m_albumWanted = -1;
    if ( name.empty() ) return;
    m_records.m_album.push_back( name );
    // Read what the renderer drew (the HUD comes after); scale and save it on a worker, by the landmark's name.
    rlDrawRenderBatchActive();
    const int         w = GetRenderWidth(), h = GetRenderHeight();
    Image             img = { rlReadScreenPixels( w, h ), w, h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
    const std::string dir = configDirectory() + "/album";
    const std::string file = dir + "/" + name + ".png";
    if ( m_postcardJob.valid() ) m_postcardJob.wait();
    m_postcardJob = std::async( std::launch::async,
                                [img, dir, file]() mutable
                                {
                                    const int ch = std::min( img.height, img.width * 9 / 16 ), cw = ch * 16 / 9;
                                    ImageCrop( &img, Rectangle{ static_cast<float>( img.width - cw ) * 0.5f,
                                                                static_cast<float>( img.height - ch ) * 0.5f,
                                                                static_cast<float>( cw ), static_cast<float>( ch ) } );
                                    ImageResize( &img, 480, 270 );
                                    std::error_code ec;
                                    std::filesystem::create_directories( dir, ec );
                                    ExportImage( img, file.c_str() );
                                    UnloadImage( img );
                                } );
    popup( "PHOTO", landmarkTitle( name ), Cyan, 0.7f, 2.6f, true );
}

void Game::startJourney( int index )
{
    const auto &list = journeys();
    if ( index < 0 || index >= static_cast<int>( list.size() ) ) return;
    m_rally = -1;
    TrackSetup s;
    s.m_seed = ( hash64( 0x70A9ull + static_cast<uint64_t>( index ) * 1013 ) & 0x1FFFFFFFull ) | 1ull;
    s.m_params.m_biome = SceneryWorld;
    s.m_startBiome = static_cast<int>( list[static_cast<size_t>( index )].m_from );
    s.m_params.m_goal = static_cast<int>( list[static_cast<size_t>( index )].m_to );
    startTrack( s, ModeE::RALLY );
    m_journey = index;
    m_code = "JOURNEY-" + std::to_string( index + 1 );
    m_ghost.load( ghostDir(), m_code );
    popup( list[static_cast<size_t>( index )].m_name, list[static_cast<size_t>( index )].m_sub, Gold, 1.0f, 3.5f );
}

SeasonClock Game::seasonClock() const
{
    SeasonClock c;
    c.m_mode = m_settings.m_seasons;
    c.m_today = m_options.m_season >= 0.0f ? m_options.m_season : todayPhase();
    if ( m_mode == ModeE::LEAGUE && !m_demo )
    {
        // The calendar's date, in the middle of its month.
        c.m_mode = 0;
        c.m_today = ( static_cast<float>( m_lg.m_calendar[static_cast<size_t>( m_lg.m_round )].m_venue.m_month ) - 0.5f ) / 12.0f;
    }
    return c;
}

void Game::fireworks( float dt )
{
    const double   s = m_car.m_s + 250.0;
    const BiomeMix mix = m_track->biomeMix( s );
    const int      fest = festivalAt( mix.m_t < 0.5f ? mix.m_from : mix.m_to, seasonClock().dateAt( s ) );
    if ( fest < 0 || festivals()[static_cast<size_t>( fest )].m_fireworks.empty() ||
         sceneEnvironment( s ).m_stars < 0.3f )
        return;
    m_fireworkIn -= dt;
    if ( m_fireworkIn > 0.0f ) return;
    Rng &r = m_particles.m_rng;
    m_fireworkIn = r.range( 0.4f, 1.8f );
    // A burst high over the land ahead, to one side or the other.
    const auto &palette = festivals()[static_cast<size_t>( fest )].m_fireworks;
    const Color col = palette[static_cast<size_t>( r.rangeInt( 0, static_cast<int>( palette.size() ) - 1 ) )];
    const float side = r.chance( 0.5f ) ? 1.0f : -1.0f;
    Pose        at = roadPose( *m_track, m_car.m_s + r.range( 180.0f, 330.0f ), side * r.range( 40.0f, 160.0f ), 0.0f );
    at.m_pos.m_y += r.range( 55.0f, 110.0f );
    for ( int i = 0; i < 80; ++i )
    {
        const float a = r.range( 0.0f, Tau ), z = r.range( -1.0f, 1.0f ), q = std::sqrt( 1.0f - z * z ),
                    v = r.range( 15.0f, 21.0f );
        Particle    p;
        p.m_pos = at.m_pos;
        p.m_vel = Vector3{ std::cos( a ) * q * v, z * v, std::sin( a ) * q * v };
        p.m_maxLife = r.range( 1.3f, 2.1f );
        p.m_size = 1.4f;
        p.m_color = col;
        p.m_glow = 5.0f;
        p.m_gravity = 5.0f;
        p.m_drag = 0.9f;
        m_particles.emit( p );
    }
}

void Game::startCrossing( const Crossing &xc )
{
    m_crossing = xc;
    m_records.m_seen.set( static_cast<size_t>( xc.m_sea ) );
    if ( m_demo )
    {
        finishCrossing();
        return;
    }
    m_state = StateE::CROSSING;
    m_stateTime = 0.0f;
    m_crossEnvA = sceneEnvironment( xc.m_board );
    m_crossEnvB = sceneEnvironment( xc.m_land + 100.0 );
    buildCrossingScene();
    m_audio.play( SfxE::STAGE );
}

void Game::finishCrossing()
{
    // Off at the far quay: the car aboard, facing the land; no checkpoints were passed at sea.
    const Crossing xc = m_crossing;
    const double   s = xc.m_land - 30.0;
    m_track->generateTo( s + ViewDistance + 600.0 );
    const Segment &seg = m_track->segment( static_cast<long>( s / SegmentLength ) );
    const float    x = clampf( m_car.m_x, -seg.m_halfWidth + 1.2f, seg.m_halfWidth - 1.2f );
    m_car.reset( carSpec( m_carIndex ), s, x, *m_track );
    sledCheck();
    m_skidOn[0] = m_skidOn[1] = false;
    const float density = m_traffic.m_density;
    if ( !m_demo )
    {
        needTrafficAt( s );
        needTrafficAt( s + 900.0 );
    }
    m_traffic.reset( m_seed ^ static_cast<uint64_t>( s ), s );
    m_traffic.m_density = density;
    m_pedestrians.reset( m_seed ^ static_cast<uint64_t>( s ), s );
    m_critters.reset( m_seed ^ static_cast<uint64_t>( s ), s );
    m_roamers.reset( m_seed ^ static_cast<uint64_t>( s ), s );
    m_fieldHands.reset();
    m_players.reset( m_seed ^ static_cast<uint64_t>( s ) );
    m_police.reset();
    m_passenger.reset();
    m_hero.reset();
    m_thief.reset();
    m_train.reset();
    m_rail.reset();
    m_gateRun.reset();
    m_tide = TideRun{};
    m_sky.reset();
    m_delivered = 0;
    m_particles.clear();
    for ( Rival &r : m_race.m_rivals )
        if ( r.m_s < xc.m_land ) r.m_s += xc.m_land - xc.m_board;
    m_lastS = s;
    if ( m_two ) twoLanding();
    while ( m_nextCheckpoint <= s )
    {
        ++m_checkpoints;
        m_nextCheckpoint += CheckpointSpacing;
    }
    m_camInit = false;
    unloadCrossingScene();
    if ( !m_demo )
    {
        m_state = StateE::RACE;
        m_stateTime = 0.0f;
    }
}

void Game::crossingStep( const MenuInput &mi )
{
    // The far side is built while the vessel crosses.
    m_world.update( *m_track, m_crossing.m_land - 30.0, 2 );
    if ( m_stateTime >= CrossingTime || ( ( mi.m_accept || mi.m_back ) && m_stateTime > 1.0f ) ) finishCrossing();
}

namespace
{

/**
 * @brief Where a saved run is kept.
 * @return the file
 */
std::string runPath()
{
    return configDirectory() + "/run.txt";
}

}   // namespace

void Game::saveRun()
{
    if ( m_mode == ModeE::CAREER ) return careerSaveRun();
    // Everything to build the same road again and stand where the car stands, with the clock and the score.
    std::ofstream out( runPath() );
    out << "seed=" << m_setup.m_seed << "\n";
    out << "scenery=" << m_setup.m_params.m_biome << "\n";
    out << "random=" << ( m_setup.m_params.m_randomTour ? 1 : 0 ) << "\n";
    out << "randomdone=";
    for ( size_t i = 0; i < m_setup.m_params.m_randomDone.size(); ++i )
        out << ( i ? "," : "" ) << m_setup.m_params.m_randomDone[i];
    out << "\n";
    out << "start="
        << ( m_setup.m_startBiome >= 0 ? biomeKey( static_cast<BiomeE>( m_setup.m_startBiome ) ) : std::string() )
        << "\n";
    out << "choices=";
    const std::vector<int8_t> choices = m_track->tourChoices();
    for ( size_t i = 0; i < choices.size(); ++i ) out << ( i ? "," : "" ) << static_cast<int>( choices[i] );
    out << "\n";
    out << "s=" << m_car.m_s << "\n";
    out << "time=" << m_timeLeft << "\n";
    out << "score=" << m_score << "\n";
    out << "starts=" << m_startS << "\n";
    out << "racetime=" << m_raceTime << "\n";
    out << "clock=" << m_clockStart << "\n";
    out << "overtakes=" << m_overtakes << "\n";
    out << "nearmisses=" << m_nearMisses << "\n";
    out << "topspeed=" << m_topSpeed << "\n";
    out << "dirt=" << soilText( m_soil ) << "\n";
    m_savedPlace = biomeKey( m_track->stageBiome( m_track->stageAt( m_car.m_s ) ) );
    out << "place=" << m_savedPlace << "\n";
    out.close();
    saveRecords();
    saveSettings( m_settings );
    startDemo();
    m_endlessStart = 0;
    popup( "RUN SAVED", "ENDLESS RUN  RESUME", Gold, 0.8f, 3.0f );
}

bool Game::resumeRun()
{
    std::ifstream in( runPath() );
    if ( !in ) return false;
    std::map<std::string, std::string> v;
    std::string                        line;
    while ( std::getline( in, line ) )
    {
        const auto eq = line.find( '=' );
        if ( eq != std::string::npos ) v[line.substr( 0, eq )] = line.substr( eq + 1 );
    }
    in.close();
    std::error_code ec;
    std::filesystem::remove( runPath(), ec );
    m_savedPlace.clear();
    if ( v["seed"].empty() || v["s"].empty() ) return false;
    TrackSetup s;
    s.m_seed = std::strtoull( v["seed"].c_str(), nullptr, 10 );
    s.m_params = endlessParams();
    s.m_params.m_biome = std::atoi( v["scenery"].c_str() );
    s.m_params.m_randomTour = v["random"] == "1";
    s.m_params.m_randomDone.clear();
    {
        std::stringstream done( v["randomdone"] );
        std::string       country;
        while ( std::getline( done, country, ',' ) )
            if ( !country.empty() ) s.m_params.m_randomDone.push_back( country );
    }
    s.m_startBiome = v["start"].empty() ? -1 : biomeId( v["start"] );
    std::vector<int8_t> choices;
    std::stringstream   ss( v["choices"] );
    std::string         c;
    while ( std::getline( ss, c, ',' ) )
        if ( !c.empty() ) choices.push_back( static_cast<int8_t>( std::atoi( c.c_str() ) ) );
    const double at = std::atof( v["s"].c_str() );
    m_demo = false;
    m_mode = ModeE::ENDLESS;
    m_setup = s;
    m_code = encodeTrack( s );
    setupTrack( s.m_seed, at, s.m_params, &choices );
    beginCountdown();
    m_timeLeft = static_cast<float>( std::atof( v["time"].c_str() ) );
    m_score = std::atof( v["score"].c_str() );
    m_startS = std::atof( v["starts"].c_str() );
    m_raceTime = static_cast<float>( std::atof( v["racetime"].c_str() ) );
    if ( !v["clock"].empty() ) m_clockStart = std::atof( v["clock"].c_str() );
    m_overtakes = std::atoi( v["overtakes"].c_str() );
    m_nearMisses = std::atoi( v["nearmisses"].c_str() );
    m_topSpeed = static_cast<float>( std::atof( v["topspeed"].c_str() ) );
    readSoil( v["dirt"], m_soil );
    popup( "WELCOME BACK", placeName( m_track->stageBiome( m_stage ) ), Accent, 1.0f, 3.0f );
    return true;
}

void Game::checkAchievements()
{
    if ( m_demo ) return;
    const std::vector<size_t> now = earnAchievements( m_records );
    for ( size_t i : now ) popup( "ACHIEVEMENT", achievements()[i].m_title, Gold, 1.0f, 3.6f, true );
    if ( !now.empty() )
    {
        m_audio.playOnBeat( SfxE::CHECKPOINT );
        saveRecords();
    }
}

void Game::startTravel()
{
    TrackSetup s;
    s.m_seed = m_options.m_seed ? ( ( m_options.m_seed & 0x1FFFFFFFull ) | 1ull ) : randomSeed();
    s.m_params = endlessParams();
    s.m_params.m_biome = SceneryWorld;
    if ( !m_records.m_tourAt.empty() && biomeId( m_records.m_tourAt ) >= 0 )
        s.m_startBiome = biomeId( m_records.m_tourAt );
    if ( m_options.m_startBiome >= 0 ) s.m_startBiome = m_options.m_startBiome;
    startTrack( s, ModeE::TRAVEL );
    popup( "TRAVEL", "NO CLOCK, JUST THE ROAD", Accent, 1.0f, 3.0f );
}

std::vector<std::string> Game::pauseItems() const
{
    if ( m_mode == ModeE::CAREER && !m_demo )
        return { "RESUME", "PHOTO MODE", "NEXT SONG", "SETTINGS", "SAVE AND QUIT", "GIVE UP THE JOB" };
    std::vector<std::string> items = { "RESUME", "RESTART", "PHOTO MODE", "NEXT SONG", "SETTINGS" };
    if ( m_two ) return { "RESUME", "RESTART", "NEXT SONG", "SETTINGS", "QUIT TO TITLE" };
    // Another vehicle where no time and no place is at stake, and not while this one flies or lies on the road.
    if ( ( m_mode == ModeE::ENDLESS || m_mode == ModeE::TRAVEL ) && m_setup.m_params.m_length <= 0.0 && !m_demo &&
         !m_timeUp && !m_finishedTrack && !m_car.fallen() && !m_car.m_airborne && m_car.m_crashTimer <= 0.0f &&
         !m_car.m_spec.m_sled )
        items.push_back( "GARAGE" );
    if ( ( m_mode == ModeE::ENDLESS || ( m_mode == ModeE::RALLY && m_planner.m_driving ) ) && !m_demo && !m_timeUp &&
         !m_finishedTrack )
        items.push_back( "SAVE AND QUIT" );
    items.push_back( "QUIT TO TITLE" );
    return items;
}

void Game::openGarage()
{
    m_garageReturn = StateE::PAUSED;
    m_garageCar = m_carIndex;
    m_state = StateE::GARAGE;
    m_menuIndex = 0;
}

void Game::closeGarage()
{
    if ( m_carIndex != m_garageCar )
    {
        m_car.change( carSpec( m_carIndex ), *m_track );
        m_replay.clear();   // its frames show one vehicle all the way
        m_skidOn[0] = m_skidOn[1] = false;
    }
    m_garageReturn = StateE::TITLE;
    m_state = StateE::PAUSED;
    m_menuIndex = 0;
    m_camInit = false;
}

void Game::resetSettings()
{
    // The car and its dress, and the best runs, are not settings to reset.
    const Settings old = m_settings;
    m_settings = Settings();
    m_settings.m_language = old.m_language;   // whoever reads German still does
    m_settings.m_car = old.m_car;
    m_settings.m_paint = old.m_paint;
    m_settings.m_rims = old.m_rims;
    m_settings.m_decal = old.m_decal;
    m_settings.m_decalColor = old.m_decalColor;
    m_settings.m_bestScore = old.m_bestScore;
    m_settings.m_bestDistance = old.m_bestDistance;
    setColourBlind( m_settings.m_colourBlind );
    setTextScale( 1.0f + 0.15f * static_cast<float>( m_settings.m_textSize ) );
    tuning() = applyDifficulty( m_tuningBase, m_settings.m_difficulty );
    m_audio.setVolumes( m_settings.m_musicVolume, m_settings.m_sfxVolume );
    if ( m_settings.m_vsync )
        SetWindowState( FLAG_VSYNC_HINT );
    else
        ClearWindowState( FLAG_VSYNC_HINT );
    SetTargetFPS( m_settings.m_fpsLimit ? m_settings.m_fpsLimit : ( m_settings.m_vsync ? 0 : 240 ) );
    if ( IsWindowState( FLAG_BORDERLESS_WINDOWED_MODE ) != ( m_settings.m_display == DisplayModeE::FULLSCREEN ) )
        toggleFullscreen();
    m_world.clear();
    m_world.m_seasons = seasonClock();
    if ( m_track ) m_world.m_calendar = m_calendar = calendar( m_calendar.m_startS );
    settingsChanged();
}

void Game::eraseProgress()
{
    m_records = Records();
    saveRecords();
    std::error_code ec;
    for ( const char *dir : { "/postcards", "/album", "/photos", "/ghosts" } )
        std::filesystem::remove_all( configDirectory() + dir, ec );
    std::filesystem::remove( runPath(), ec );
    std::filesystem::remove( configDirectory() + "/journey.txt", ec );
    std::filesystem::remove( configDirectory() + "/career.txt", ec );
    m_cp = CareerPlay{};
    m_savedPlace.clear();
    unloadPostcards();
    // The unlocks are gone: back to the first car in its first dress.
    m_settings.m_car = 0;
    m_settings.m_paint = 0;
    m_settings.m_rims = 0;
    m_settings.m_decal = 0;
    m_settings.m_bestScore = 0;
    m_settings.m_bestDistance = 0.0;
    m_carIndex = 0;
    m_paintIndex = 0;
    m_car.m_spec = carSpec( 0 );
    applyLivery();
    settingsChanged();
}

Calendar Game::calendar( double startS ) const
{
    Calendar c;
    c.m_seasons = seasonClock();
    const std::time_t now = std::time( nullptr );
    if ( const std::tm *t = std::localtime( &now ) ) c.m_today = ( t->tm_wday + 6 ) % 7;
    c.m_seed = m_seed;
    c.m_startS = startS;
    c.m_timeOfDay = m_settings.m_timeOfDay;
    // (The tour clock's start, as beginCountdown() takes it.)
    GeoPoint where;
    if ( m_track && placeLocation( m_track->biomeMix( startS ).m_from, where ) )
        c.m_clockStart = 7.5 + static_cast<double>( hash64( m_seed + 3 ) % 40 ) * 0.1 - static_cast<double>( where.m_lon ) / 15.0;
    // Only where no time and no ghost is compared: the tour without a clock, an endless run on a new track, the demo.
    Ghost ghost;
    c.m_on = m_demo || ( !m_setup.m_race && ( m_mode == ModeE::TRAVEL || m_mode == ModeE::CAREER ||
                                              ( m_mode == ModeE::ENDLESS && !ghost.load( ghostDir(), m_code ) ) ) );
    forceCalendar( c, std::getenv( "SUNSTREAK_WHEN" ) );
    return c;
}

void Game::needTrafficAt( double s )
{
    const BiomeE place = m_track->stageBiome( m_track->stageAt( s ) );
    const float  waited = m_models.needTraffic( place );
    if ( waited > 1.0f && !m_options.m_bench.empty() )
        TraceLog( LOG_WARNING, "TRAFFIC: waited %.0f ms for %s", static_cast<double>( waited ),
                  biomeKey( place ).c_str() );
}

void Game::prepareVehicles()
{
    if ( m_track )
    {
        const Track &track = *m_track;
        const int    here = track.stageAt( m_car.m_s ), ahead = track.stageAt( m_car.m_s + 900.0 );
        // The stage of the car, the one the traffic spawns in, and the one after each; at a fork both ways.
        for ( const int stage : { here, here + 1, ahead, ahead + 1 } )
        {
            m_models.wantTraffic( track.stageBiome( stage ) );
            if ( const Fork fork = track.fork( stage ); fork.m_exists && fork.m_chosen == 0 )
            {
                m_models.wantTraffic( fork.m_left );
                m_models.wantTraffic( fork.m_right );
            }
        }
        for ( const int stage : { here, here + 1 } )
        {
            TrainStretch viaduct;
            if ( stageTrain( track, stage, viaduct ) ) m_models.wantTrain( viaduct.m_line );
            RailStretch rail;
            if ( !stageRail( track, stage, rail ) ) continue;
            m_models.wantTrain( rail.m_line );
            for ( int nth = 0; nth < 3; ++nth ) m_models.wantTrain( railTrain( track, rail, m_rail.m_count + nth ) );
        }
    }
    m_models.pumpLate( 6 );
    m_models.dropOld( 6, m_models.shapesRetired() && m_world.passed( m_dropRound ) );
}

void Game::reloadGameData()
{
    m_gear.release();
    // Places are numbered anew: the records go by name through their file, the chosen places by their IDs.
    m_records.save( configDirectory() + "/records.txt" );
    auto key = []( int id )
    { return id >= 0 && id < biomeCount() ? biomeKey( static_cast<BiomeE>( id ) ) : std::string(); };
    auto                      id = []( const std::string &k, int old ) { return k.empty() ? old : biomeId( k ); };
    const std::string         startKey = key( m_setup.m_startBiome ), optionKey = key( m_options.m_startBiome ),
                              sceneryKey = key( m_setup.m_params.m_biome );
    const std::vector<int8_t> choices = m_track ? m_track->tourChoices() : std::vector<int8_t>();
    m_world.clear();
    m_models.finishLate();   // its builders read the data
    const std::string from = reloadData( GetApplicationDirectory() );
    lang::setLanguage( m_options.m_language.empty() ? m_settings.m_language : m_options.m_language );
    resetDataErrors();
    const int errors = dataErrors();
    m_models.reloadDataShapes();
    m_replay.clear();   // its frames name the models by number
    m_records = Records();
    m_records.load( configDirectory() + "/records.txt" );
    earnAchievements( m_records );   // what was earned before there were achievements, without a fuss
    m_setup.m_startBiome = id( startKey, m_setup.m_startBiome );
    m_options.m_startBiome = id( optionKey, m_options.m_startBiome );
    m_setup.m_params.m_biome = id( sceneryKey, m_setup.m_params.m_biome );
    const StateE state = m_state;
    if ( m_demo )
        startDemo();
    else
        setupTrack( m_seed, m_car.m_s, m_setup.m_params, &choices );
    m_state = state;
    m_viewerBuilt = -1;
    popup( "DATA RELOADED",
           format( "%d PLACES   %d SHAPES   %d ERRORS   %s", biomeCount(), static_cast<int>( dataShapes().size() ),
                   errors, lang::text( from.empty() ? "BUILT IN" : "FROM FILES" ).c_str() ),
           errors ? Red : Green, 0.7f, 3.5f, true );
}

void Game::setupTrack( uint64_t seed, double startS, const TrackParams &params, const std::vector<int8_t> *choices )
{
    m_seed = seed;
    m_world.clear();
    m_models.nextStage();
    m_dropRound = m_world.rounds();
    m_world.m_seasons = seasonClock();
    // Speed bumps, fords and opening bridges only where no time is compared: the endless run and the free tour.
    TrackParams road = params;
    road.m_habits = !m_setup.m_race && ( m_mode == ModeE::ENDLESS || m_mode == ModeE::TRAVEL || m_mode == ModeE::CAREER ) ? ( m_habitTest ? 2 : 1 ) : 0;
    road.m_bumps = m_settings.m_bumps;
    m_habits.reset();
    m_track = std::make_unique<Track>( seed, road,
                                       m_setup.m_startBiome >= 0 ? m_setup.m_startBiome : m_options.m_startBiome );
    if ( choices ) m_track->setTourChoices( *choices );
    startMark( "  setup: clear" );
    m_track->generateTo( startS + ViewDistance + 600.0 );
    startMark( "  setup: road" );
    m_calendar = calendar( startS );
    m_world.m_calendar = m_calendar;
    const Segment &seg = m_track->segment( static_cast<long>( startS / SegmentLength ) );
    int            ownFirst = 0, ownLast = 0;
    seg.ownCarriage( ownFirst, ownLast );
    // Start in the slow lane's neighbour: right of the middle, or left of it where they drive on the left.
    const bool keepLeft = countryInfo( biomeDef( m_track->stageBiome( m_track->stageAt( startS ) ) ).m_country ).m_left;
    m_car.reset( carSpec( m_carIndex ), startS,
                 seg.laneX( ownFirst + ( ownLast - ownFirst + ( keepLeft ? 0 : 1 ) ) / 2 ),
                 *m_track );
    if ( !m_demo )
    {
        needTrafficAt( startS );
        needTrafficAt( startS + 900.0 );
    }
    startMark( "  setup: traffic models" );
    m_traffic.reset( seed, startS );
    m_crashTest = false;
    m_hazardPhase = 0.0f;
    m_replayCrashes.clear();
    m_traffic.m_density = params.m_traffic < 0 ? 1.0f : static_cast<float>( params.m_traffic ) / 4.5f;
    m_pedestrians.reset( seed, startS );
    m_critters.reset( seed, startS );
    m_roamers.reset( seed, startS );
    m_fieldHands.reset();
    m_players.reset( seed );
    m_police.reset();
    m_passenger.reset();
    m_hero.reset();
    m_thief.reset();
    m_train.reset();
    m_rail.reset();
    m_gateRun.reset();
    m_tide = TideRun{};
    m_sky.reset();
    m_delivered = 0;
    m_race.m_rivals.clear();
    m_particles.clear();
    startMark( "  setup: before world" );
    m_world.update( *m_track, startS, 1000 );
    startMark( "  setup: world baked" );
    m_camInit = false;
    m_popups.clear();
    m_guideCard.arrive( m_track->stageBiome( m_track->stageAt( startS ) ) );
    m_lastS = startS;
    m_startS = startS;
    sledCheck();
}

TrackParams Game::endlessParams() const
{
    TrackParams p;
    // The settings: 0 the world tour, 1 all mixed, 2 the random world tour; the start option before them.
    p.m_biome = m_settings.m_scenery == 1 ? SceneryMixed : SceneryWorld;
    p.m_randomTour = m_settings.m_scenery == 2;
    // The random tour's round: the countries been to on earlier runs (a new round once every one is).
    if ( m_records.m_randomCountries.size() < static_cast<size_t>( countryCount() ) )
        p.m_randomDone = m_records.m_randomCountries;
    if ( m_options.m_scenery >= SceneryWorld && m_options.m_scenery < biomeCount() )
    {
        p.m_biome = m_options.m_scenery;
        p.m_randomTour = false;
    }
    if ( m_options.m_scenery == SceneryRandomOption )
    {
        p.m_biome = SceneryWorld;
        p.m_randomTour = true;
    }
    return p;
}

void Game::startDemo()
{
    endTwo();
    leaveLeagueVehicle();
    careerVehicle( -1 );
    m_demo = true;
    m_mode = ModeE::ENDLESS;
    m_setup = TrackSetup();
    m_state = StateE::TITLE;
    m_stateTime = 0.0f;
    m_menuIndex = 0;
    const uint64_t seed = randomSeed();
    m_setup.m_seed = seed;
    m_setup.m_params = endlessParams();
    setupTrack( seed, 600.0, m_setup.m_params );
    m_car.m_speed = 42.0f;
    m_car.m_gear = 3;
    m_musicStage = m_track->stageAt( m_car.m_s );
    playMusic( hash64( seed ), wantedStation( hash64( seed ) ) );
}

void Game::startTrack( const TrackSetup &setup, ModeE mode )
{
    endTwo();
    m_demo = false;
    m_mode = mode;
    m_setup = setup;
    m_code = encodeTrack( setup );
    m_planner.m_driving = false;
    closePlannerMap();
    TrackParams params = setup.m_params;
    if ( setup.m_race )
    {
        params.m_startLine = 100.0;
        if ( params.m_traffic < 0 ) params.m_traffic = 0;
        if ( params.m_length <= 0.0 ) params.m_length = 10000.0;
        m_setup.m_params = params;
    }
    if ( m_options.m_find == 23 )
    {
        // Testing: the place all the way, so that the road work found is one of its country, and many of them.
        params.m_biome = m_options.m_startBiome;
        params.m_obstacles = 9;
        m_setup.m_params = params;
    }
    double startS = params.m_startLine - 9.0;
    if ( m_options.m_startDistance > 0.0f )
    {
        startS = m_options.m_startDistance;
        m_options.m_startDistance = 0.0f;
    }
    if ( m_options.m_find == 5 )
    {
        // Testing: start before the first fork of the world tour.
        Track probe( setup.m_seed, params, m_options.m_startBiome );
        for ( int st = 0; st < 40; ++st )
            if ( probe.fork( st ).m_exists )
            {
                startS = probe.fork( st ).m_at - 700.0;
                break;
            }
        m_options.m_find = 0;
    }
    if ( m_options.m_find == 18 )
    {
        // Testing: start before the first runway of a landing plane.
        Track  probe( setup.m_seed, params, m_options.m_startBiome );
        double cross = 0.0;
        float  side = 0.0f;
        for ( int st = 0; st < 60; ++st )
            if ( stageRunway( probe, st, cross, side ) )
            {
                startS = std::max( startS, cross - RunwayAhead - 20.0 );
                break;
            }
        m_options.m_find = 0;
    }
    if ( m_options.m_find == 14 )
    {
        // Testing: start a little before the first spectacle.
        Track  probe( setup.m_seed, params, m_options.m_startBiome );
        SkyE   kind = SkyE::COUNT;
        double at = 0.0;
        for ( int st = 0; st < 40; ++st )
            if ( stageSpectacle( probe, st, kind, at ) )
            {
                startS = std::max( startS, at - 300.0 );
                break;
            }
        m_options.m_find = 0;
    }
    if ( m_options.m_find == 21 || m_options.m_find == 22 )
    {
        // Testing: start a little before the first ground line comes out of its tunnel, or before it goes into one.
        Track       probe( setup.m_seed, params, m_options.m_startBiome );
        RailStretch line;
        for ( int st = 0; st < 40; ++st )
            if ( stageRail( probe, st, line ) )
            {
                startS = m_options.m_find == 21 ? line.m_from + 200.0 : line.m_to - 380.0;
                startS += static_cast<double>( m_options.m_findBefore );
                break;
            }
        m_options.m_find = 0;
    }
    if ( m_options.m_find == 29 )
    {
        // Testing: start a little before the first level crossing.
        Track probe( setup.m_seed, params, m_options.m_startBiome );
        for ( double s = 2000.0; s < 600000.0 && !probe.levelNear( 0.0, 1e12 ); s += 1000.0 )
        {
            probe.generateTo( s );
            probe.discardBefore( s - 2000.0 );
        }
        if ( const LevelCrossing *c = probe.levelNear( 0.0, 1e12 ) )
            startS = std::max( params.m_startLine - 9.0, c->m_s - static_cast<double>( m_options.m_findBefore ) );
        else
            std::fprintf( stderr, "--find: no level crossing within 600 km of this seed\n" );
        m_options.m_find = 0;
    }
    if ( m_options.m_find == 13 )
    {
        // Testing: start a little before the first train race.
        Track        probe( setup.m_seed, params, m_options.m_startBiome );
        TrainStretch t;
        for ( int st = 0; st < 40; ++st )
            if ( stageTrain( probe, st, t ) )
            {
                startS = t.m_from - 400.0;
                break;
            }
        m_options.m_find = 0;
    }
    if ( m_options.m_find == 12 )
    {
        // Testing: start a little before the first local hero's checkpoint.
        Track  probe( setup.m_seed, params, m_options.m_startBiome );
        double cp = 0.0;
        for ( int st = 0; st < 40; ++st )
        {
            probe.generateTo( probe.stageStart( st + 1 ) + 3000.0 );
            if ( stageHero( probe, st, cp ) )
            {
                startS = cp - 650.0;
                break;
            }
        }
        m_options.m_find = 0;
    }
    if ( m_options.m_find == 11 )
    {
        // Testing: start a little before the first hitchhiker.
        Track  probe( setup.m_seed, params, m_options.m_startBiome );
        double spot = 0.0;
        float  side = 0.0f;
        for ( int st = 0; st < 40; ++st )
        {
            probe.generateTo( probe.stageStart( st + 1 ) + 200.0 );
            if ( stageHitchhiker( probe, st, spot, side ) )
            {
                startS = spot - 170.0;
                break;
            }
        }
        m_options.m_find = 0;
    }
    if ( m_options.m_find >= 6 && m_options.m_find <= 9 )
    {
        // Testing: start before the first undersea tunnel's portal, inside it, or before its far portal; or before the
        // first ferry or plane.
        Track probe( setup.m_seed, params, m_options.m_startBiome );
        for ( int st = 1; st < 400; ++st )
            if ( m_options.m_find == 9 ? biomeDef( probe.stageBiome( st ) ).m_crossing == CrossingE::FERRY ||
                                             biomeDef( probe.stageBiome( st ) ).m_crossing == CrossingE::PLANE
                                       : biomeDef( probe.stageBiome( st ) ).m_underwater )
            {
                const double portal = probe.stageStart( st );
                // (A crossing's quay lies before it; nearer, so that no fork lies between.)
                startS = m_options.m_find == 9 ? portal - 500.0
                         : m_options.m_find == 6 ? portal - 800.0
                         : m_options.m_find == 7                        ? portal + 300.0
                                                                        : probe.stageStart( st + 1 ) - 260.0;
                break;
            }
        m_options.m_find = 0;
    }
    if ( m_options.m_find == 3 || m_options.m_find == 4 )
    {
        // Testing: start shortly before the first stage's first (or second) landmark.
        Track           probe( setup.m_seed, params, m_options.m_startBiome );
        const BiomeDef &def = biomeDef( probe.stageBiome( 0 ) );
        int             skip = m_options.m_find - 3;
        for ( size_t r = 0; r < def.m_props.size(); ++r )
            if ( def.m_props[r].m_perStage > 0 && skip-- == 0 )
            {
                bool       right = false;
                const long local = propSpot( probe, def.m_props[r], r, 0, 0, setup.m_seed, right );
                startS = std::max( params.m_startLine - 9.0,
                                   static_cast<double>( local ) * SegmentLength - 260.0 - def.m_props[r].m_farthest );
                break;
            }
        m_options.m_find = 0;
    }
    if ( m_options.m_find == 20 )
    {
        // Testing: start a few metres before the first stage's landmark of the given name.
        Track           probe( setup.m_seed, params, m_options.m_startBiome );
        const BiomeDef &def = biomeDef( probe.stageBiome( 0 ) );
        bool            foundMark = false;
        for ( size_t r = 0; r < def.m_props.size() && !foundMark; ++r )
        {
            const PropRule &pr = def.m_props[r];
            if ( pr.m_kind != PropKindE::LANDMARK || pr.m_perStage <= 0 || pr.m_variant < 0 ||
                 landmarkName( pr.m_variant ) != m_options.m_findName )
                continue;
            bool       right = false;
            const long local = propSpot( probe, pr, r, 0, 0, setup.m_seed, right );
            startS = std::max( params.m_startLine - 9.0, static_cast<double>( local ) * SegmentLength -
                                                             static_cast<double>( m_options.m_findBefore ) );
            foundMark = true;
        }
        if ( !foundMark ) std::fprintf( stderr, "--find: no landmark %s at this place\n", m_options.m_findName.c_str() );
        m_options.m_find = 0;
    }
    if ( m_options.m_find == 33 )
    {
        // Testing: start before the first town market (SUNSTREAK_WHEN names a day and an hour of it).
        Track probe( setup.m_seed, params, m_options.m_startBiome );
        for ( int st = 0; st < 40; ++st )
        {
            probe.generateTo( probe.stageStart( st + 1 ) + 300.0 );
            const BiomeDef &d = biomeDef( probe.stageBiome( st ) );
            const double    at = static_cast<double>( townMarket( probe, st ).m_from ) * SegmentLength;
            if ( !d.m_town || !marketAt( placeIs( probe.stageBiome( st ) ) ) || at < params.m_startLine + 100.0 ) continue;
            startS = at - static_cast<double>( m_options.m_findBefore );
            break;
        }
        m_options.m_find = 0;
    }
    if ( m_options.m_find >= 30 )
    {
        // Testing: start before the first speed bump, ford or opening bridge (every stage gets those of its place).
        TrackParams road = params;
        road.m_habits = 2;
        m_habitTest = true;
        Track probe( setup.m_seed, road, m_options.m_startBiome );
        bool  got = false;
        for ( int st = 0; st < 30 && !got; ++st )
        {
            probe.generateTo( probe.stageStart( st + 1 ) + 300.0 );
            double     at = 0.0;
            Ford       ford;
            Drawbridge bridge;
            Bump       bump;
            if ( m_options.m_find == 31 && stageFord( probe, st, ford ) )
                at = ford.m_from, got = true;
            else if ( m_options.m_find == 32 && stageDrawbridge( probe, st, bridge ) )
                at = bridge.m_s, got = true;
            else if ( m_options.m_find == 30 )
                for ( long j = probe.stageSegment( st ); j < probe.stageSegment( st + 1 ) && !got; ++j )
                    if ( bumpAt( probe, j, bump ) ) at = bump.m_s, got = true;
            if ( got ) startS = std::max( params.m_startLine - 9.0, at - static_cast<double>( m_options.m_findBefore ) );
        }
        if ( !got ) std::fprintf( stderr, "--find: no such thing on this seed's road\n" );
        m_options.m_find = 0;
    }
    if ( m_options.m_find != 0 )
    {
        // Testing: start shortly before the first tunnel, bridge, crest or pass summit.
        Track          probe( setup.m_seed, params, m_options.m_startBiome );
        const uint16_t want = m_options.m_find == 1    ? SEG_TUNNEL
                              : m_options.m_find == 10 ? SEG_JUMP
                              : m_options.m_find == 15 ? SEG_SUMMIT
                              : m_options.m_find == 23 ? SEG_ROADWORKS
                                                       : SEG_BRIDGE;
        const float    steep = m_options.m_find == 16 ? 0.1f : -1.0f;   // a humped bridge
        bool           foundSpot = false;   // a place without such a spot within reach keeps the start line
        const double   reach = m_options.m_find == 23 ? 400000.0 : 60000.0;   // road works are rare
        for ( double s = 0.0; s < reach; s += 1000.0 )
        {
            probe.generateTo( s + 1000.0 );
            for ( long i = static_cast<long>( s / SegmentLength );
                  i < static_cast<long>( ( s + 1000.0 ) / SegmentLength ); ++i )
                if ( m_options.m_find == 19
                         ? inVillage( probe.seed(), i ) && inVillage( probe.seed(), i - 12 ) && inVillage( probe.seed(), i + 25 ) &&
                               !( probe.segment( i ).m_flags & ( SEG_TUNNEL | SEG_BRIDGE ) )
                     : m_options.m_find == 17
                         ? probe.segment( i ).m_gallery != 0
                         : ( probe.segment( i ).m_flags & want ) && probe.segment( i ).m_grade > steep )
                {
                    startS = std::max( params.m_startLine - 9.0,
                                       static_cast<double>( i ) * SegmentLength -
                                           ( m_options.m_find == 23   ? static_cast<double>( m_options.m_findBefore )
                                             : m_options.m_find == 19 ? 0.0
                                             : want == SEG_JUMP       ? 30.0
                                                                      : 160.0 ) );
                    foundSpot = true;
                    s = 1e9;
                    break;
                }
            probe.discardBefore( s - 2000.0 );
        }
        if ( !foundSpot ) std::fprintf( stderr, "--find: nothing within 60 km of this seed, try another seed\n" );
        m_options.m_find = 0;
    }
    setupTrack( setup.m_seed, startS, params );
    if ( setup.m_race )
    {
        m_race.newChampionship( setup.m_seed );
        m_race.grid( *m_track, m_car, tuning().m_rivals );
    }
    beginCountdown();
    if ( setup.m_race )
        popup( "RACE", placeName( m_track->stageBiome( 0 ) ), Accent, 1.0f, 3.0f );
    else
        popup( format( "STAGE %d", m_stage + 1 ), placeName( m_track->stageBiome( m_stage ) ), Accent, 1.0f, 3.0f );
}

void Game::startChampionship()
{
    m_race.newChampionship( randomSeed() );
    startRound( 0 );
}

void Game::startRound( int round )
{
    m_demo = false;
    m_mode = ModeE::CHAMPIONSHIP;
    m_race.m_round = round;
    TrackSetup setup;
    setup.m_seed = m_race.roundSeed( round );
    setup.m_params = m_race.roundParams( round );
    setup.m_race = true;
    m_setup = setup;
    m_code = encodeTrack( setup );
    setupTrack( setup.m_seed, setup.m_params.m_startLine - 9.0, setup.m_params );
    m_race.grid( *m_track, m_car, tuning().m_rivals );
    beginCountdown();
    popup( format( "RACE %d OF %d", round + 1, RoundCount ), placeName( m_track->stageBiome( 0 ) ), Accent, 1.0f,
           3.0f );
}

void Game::restart()
{
    if ( m_two )
        startTwo( 0.0 );
    else if ( m_mode == ModeE::LEAGUE )
        startLeagueRace();
    else if ( m_mode == ModeE::RALLY && m_planner.m_driving )
    {
        const std::vector<BiomeE> places = m_planner.m_way.m_places;
        startPlanned( m_planner.m_driven, &places );
    }
    else if ( m_mode == ModeE::CHAMPIONSHIP )
        startRound( m_race.m_round );
    else
        startTrack( m_setup, m_mode );
}

void Game::beginCountdown()
{
    m_car.m_frozen = true;
    m_timeLeft = StartTime * tuning().m_time;
    m_timeUp = false;
    m_timeUpFor = 0.0f;
    m_score = 0.0;
    m_checkpoints = static_cast<int>( m_car.m_s / CheckpointSpacing );
    m_nextCheckpoint = ( m_checkpoints + 1 ) * CheckpointSpacing;
    m_timeLeft += bendTime( *m_track, m_car.m_s, m_nextCheckpoint, m_checkpoints );
    m_timeLeft *= stageTimeFactor( m_car.m_spec );
    m_stage = m_track->stageAt( m_car.m_s );
    m_overtakes = 0;
    m_nearMisses = 0;
    m_combo = 1;
    m_comboTimer = 0.0f;
    m_topSpeed = 0.0f;
    m_driftRun = 0.0f;
    m_driftCalm = 0.0f;
    m_skids.clear();
    m_trails.clear();
    m_skidOn[0] = m_skidOn[1] = false;
    startTraces();
    m_headFlash = 0.0f;
    m_brakeHeat = 0.0f;
    m_pending.clear();
    m_newBest = false;
    m_newGhost = false;
    m_rank = -1;
    m_finishedTrack = false;
    m_lastWarning = 99;
    m_lastCount = 4;
    m_raceTime = 0.0f;
    m_finished = false;
    m_finishedFor = 0.0f;
    m_place = 0;
    m_results.clear();
    m_resultPage = 0;
    m_ghost.load( ghostDir(), m_code );
    m_ghost.startRecording();
    m_earned = 0;
    m_postcardWanted = -1;
    m_frontShown = -1;
    m_legendStage = -1;
    m_replay.clear();
    m_replayNext = 0.0f;
    m_newRecord = false;
    // The tour clock: the morning, give or take, wherever the run starts.
    GeoPoint where;
    m_clockStart =
        placeLocation( m_track->biomeMix( m_car.m_s ).m_from, where )
            ? 7.5 + static_cast<double>( hash64( m_seed + 3 ) % 40 ) * 0.1 - static_cast<double>( where.m_lon ) / 15.0
            : 9.0;
    m_hour = -1.0f;
    m_state = StateE::COUNTDOWN;
    m_stateTime = 0.0f;
    m_musicStage = m_stage;
    playMusic( hash64( m_seed + 7 ), wantedStation( hash64( m_seed + 7 ) ) );
}

void Game::popup( const std::string &text, const std::string &sub, Color color, float size, float life, bool minor )
{
    // The middle shows at most two messages, the ticker four: the oldest of the same kind makes room.
    const size_t most = minor ? 4 : 2;
    size_t       same = 0;
    for ( const Popup &q : m_popups ) same += q.m_minor == minor ? 1 : 0;
    if ( same >= most )
        m_popups.erase(
            std::find_if( m_popups.begin(), m_popups.end(), [&]( const Popup &q ) { return q.m_minor == minor; } ) );
    Popup p;
    p.m_minor = minor;
    p.m_text = text;
    p.m_sub = sub;
    p.m_color = color;
    p.m_size = size;
    p.m_life = life;
    m_popups.push_back( p );
}

void Game::toggleFullscreen()
{
    ToggleBorderlessWindowed();
    m_settings.m_display =
        IsWindowState( FLAG_BORDERLESS_WINDOWED_MODE ) ? DisplayModeE::FULLSCREEN : DisplayModeE::WINDOWED;
    settingsChanged();
}

int Game::wantedStation( uint64_t seed ) const
{
    if ( m_settings.m_station >= stationCount() ) return m_audio.hasFileMusic() ? stationCount() : 0;
    if ( m_settings.m_station >= 0 ) return m_settings.m_station;
    if ( !m_track ) return 0;
    return placeStation( biomeDef( m_track->stageBiome( m_track->stageAt( m_car.m_s ) ) ), seed );
}

void Game::playMusic( uint64_t seed, int station )
{
    m_audio.startMusic( seed, station );
    m_playingStation = station;
    m_trackSeed = seed;
    m_nowTimer = 0.0f;
    m_nowPlaying = station >= stationCount() ? std::string( "MY MUSIC" )
                                           : std::string( stationName( station ) ) + "  -  " + trackTitle( seed );
}

std::string Game::radioName() const
{
    if ( m_settings.m_station < 0 ) return "AUTO";
    if ( m_settings.m_station >= stationCount() ) return "MY MUSIC";
    return stationName( m_settings.m_station );
}

void Game::nextStation()
{
    const int last = m_audio.hasFileMusic() ? stationCount() : stationCount() - 1;
    m_settings.m_station = m_settings.m_station >= last ? -1 : m_settings.m_station + 1;
    settingsChanged();
    playMusic( hash64( m_trackSeed + 101 ), wantedStation( hash64( m_trackSeed + 101 ) ) );
}

void Game::settingsChanged()
{
    m_audio.setVolumes( m_settings.m_musicVolume, m_settings.m_sfxVolume );
    saveSettings( m_settings );
}

void Game::progress( double ds )
{
    if ( ds <= 0.0 || ds > 500.0 ) return;
    bool cars[DriveCount], paints[PaintCount];
    for ( int i = 0; i < DriveCount; ++i ) cars[i] = m_records.carUnlocked( i );
    for ( int i = 0; i < PaintCount; ++i ) paints[i] = m_records.paintUnlocked( i );
    m_records.m_totalKm += ds / 1000.0;
    const BiomeMix mix = m_track->biomeMix( m_car.m_s );
    const BiomeE   here = mix.m_t < 0.5f ? mix.m_from : mix.m_to;
    const size_t   bit = static_cast<size_t>( here );
    // The South Pole: reached when one passes it, not where the traverse begins.
    if ( !m_demo && !m_records.m_pole && here == static_cast<BiomeE>( biomeId( "SOUTH_POLE" ) ) )
    {
        const int       stage = m_track->stageAt( m_car.m_s );
        const BiomeDef &def = biomeDef( m_track->stageBiome( stage ) );
        for ( size_t r = 0; r < def.m_props.size(); ++r )
        {
            bool right = false;
            if ( def.m_props[r].m_goal <= 0.0f ) continue;
            const long local = propSpot( *m_track, def.m_props[r], r, 0, stage, m_track->seed(), right );
            if ( m_car.m_s < static_cast<double>( m_track->stageSegment( stage ) + local ) * SegmentLength ) continue;
            m_records.m_pole = true;
            popup( "90 SOUTH", "YOU HAVE REACHED THE SOUTH POLE", Cyan, 1.2f, 4.0f );
            checkAchievements();
        }
    }
    // The album: a photo of each landmark, the first time it comes into view ahead.
    if ( !m_demo && m_albumWanted < 0 )
    {
        const int       stage = m_track->stageAt( m_car.m_s );
        const BiomeDef &def = biomeDef( m_track->stageBiome( stage ) );
        for ( size_t r = 0; r < def.m_props.size() && m_albumWanted < 0; ++r )
        {
            const PropRule &pr = def.m_props[r];
            if ( pr.m_kind != PropKindE::LANDMARK || pr.m_perStage <= 0 || pr.m_variant < 0 ) continue;
            const std::string name = landmarkName( pr.m_variant );
            // (The small things of Antarctica's wayside are no sights of their own.)
            if ( name.empty() || name.rfind( "AN_N_", 0 ) == 0 ||
                 std::find( m_records.m_album.begin(), m_records.m_album.end(), name ) != m_records.m_album.end() )
                continue;
            for ( int k = 0; k < pr.m_perStage; ++k )
            {
                bool       right = false;
                const long local = propSpot( *m_track, pr, r, k, stage, m_track->seed(), right );
                const double ahead =
                    static_cast<double>( m_track->stageSegment( stage ) + local ) * SegmentLength - m_car.m_s;
                // In view a little to the side: about as far ahead as twice its distance from the road.
                const double aside = 0.5 * ( pr.m_nearest + pr.m_farthest );
                if ( ahead > 1.6 * aside + 30.0 && ahead < 2.6 * aside + 90.0 ) m_albumWanted = pr.m_variant;
            }
        }
    }
    // The travel journal: the world tour's places as they are reached, and where the endless tour stands.
    GeoPoint where;
    if ( !m_demo && m_setup.m_params.m_biome == SceneryWorld &&
         ( m_mode == ModeE::ENDLESS || m_mode == ModeE::DAILY || m_mode == ModeE::TRAVEL ) &&
         placeLocation( here, where ) )
    {
        const std::string &key = biomeKey( here );
        if ( !key.empty() && ( m_records.m_journey.empty() || m_records.m_journey.back() != key ) )
        {
            m_records.m_journey.push_back( key );
            if ( m_records.m_journey.size() > 4000 ) m_records.m_journey.erase( m_records.m_journey.begin() );
        }
        if ( ( m_mode == ModeE::ENDLESS || m_mode == ModeE::TRAVEL ) && !key.empty() ) m_records.m_tourAt = key;
        const char *country = biomeDef( here ).m_country;
        auto       &round = m_records.m_randomCountries;
        if ( m_setup.m_params.m_randomTour && country &&
             std::find( round.begin(), round.end(), country ) == round.end() )
        {
            // The random tour: a country of the round; once every one is, the round is done and the next begins.
            if ( round.size() >= static_cast<size_t>( countryCount() ) ) round.clear();
            round.emplace_back( country );
            if ( round.size() == static_cast<size_t>( countryCount() ) )
            {
                ++m_records.m_randomRounds;
                popup( "RANDOM TOUR COMPLETE", format( "EVERY ONE OF THE %d COUNTRIES", countryCount() ), Gold, 1.3f,
                       5.0f );
                checkAchievements();
            }
        }
    }
    if ( !m_records.m_seen.test( bit ) )
    {
        // A new place: points, and a stamp for a new country.
        const int  countries = m_records.countriesSeen();
        const bool round = m_records.circumnavigated();
        const bool globe = m_records.decalUnlocked( DecalCount - 1 );
        m_records.m_seen.set( bit );
        earn( 2000 );
        if ( m_records.countriesSeen() > countries )
        {
            earn( 5000 );
            const char *country = shownCountry( biomeDef( here ) );
            popup( "NEW STAMP", country ? country : "", Gold, 0.8f, 3.0f, true );
        }
        if ( !round && m_records.circumnavigated() )
            popup( "ROUND THE WORLD", "NEW PAINT  GLOBETROTTER", Gold, 1.2f, 4.5f, true );
        if ( !globe && m_records.decalUnlocked( DecalCount - 1 ) )
            popup( "NEW DECAL", "GLOBE", Gold, 0.9f, 3.0f, true );
        checkAchievements();
    }
    if ( !m_records.m_postcards.test( bit ) && m_postcardWanted != static_cast<int>( here ) && mix.m_from == mix.m_to )
    {
        // A postcard of a new place: in sight of its landmark, or a stretch into its stage.
        const int       stage = m_track->stageAt( m_car.m_s );
        const BiomeDef &def = biomeDef( here );
        double          at = m_track->stageStart( stage ) + 1400.0;
        for ( size_t r = 0; r < def.m_props.size(); ++r )
            if ( def.m_props[r].m_perStage > 0 )
            {
                bool            right = false;
                const PropRule &pr = def.m_props[r];
                const double    spot =
                    static_cast<double>( m_track->stageSegment( stage ) +
                                         propSpot( *m_track, pr, r, 0, stage, m_seed, right ) ) *
                    SegmentLength;
                at = spot - ( ( pr.m_nearest + pr.m_farthest ) * 0.75 + 40.0 );
                break;
            }
        m_postcardWanted = static_cast<int>( here );
        m_postcardAt = std::max( at, m_car.m_s + 60.0 );
    }
    for ( int i = 0; i < DriveCount; ++i )
        if ( !cars[i] && m_records.carUnlocked( i ) ) popup( "NEW VEHICLE", carSpec( i ).m_name, Gold, 0.9f, 3.0f, true );
    for ( int i = 0; i < PaintCount; ++i )
        if ( !paints[i] && m_records.paintUnlocked( i ) ) popup( "NEW PAINT", paintName( i ), Gold, 0.8f, 3.0f, true );
}

void Game::seatFrame( float dt )
{
    m_headFlash = std::max( 0.0f, m_headFlash - dt );
    m_flashCool = std::max( 0.0f, m_flashCool - dt );
    m_hornCool = std::max( 0.0f, m_hornCool - dt );
    if ( m_input.m_horn && m_state == StateE::RACE && !m_demo && m_hornCool <= 0.0f && m_track )
    {
        // The horn as the country's horns sound: one note in Europe, a deep long one in North America, a short high one
        // in East Asia, a little tune in South and Southeast Asia, two taps elsewhere. Animals in the road get out of
        // the way; where the lines are a suggestion, somebody answers.
        m_hornCool = 0.8f;
        const BiomeDef &place = biomeDef( m_track->stageBiome( m_track->stageAt( m_car.m_s ) ) );
        const FleetE    region = place.m_country ? countryInfo( place.m_country ).m_fleet : FleetE::EUROPE;
        auto            note = [&]( float after, float pitch, float pan = 0.0f, float volume = 0.9f )
        { m_pending.push_back( { m_time + after, SfxE::HORN, volume, pan, pitch } ); };
        switch ( region )
        {
        case FleetE::SOUTH_ASIA:
        case FleetE::SOUTHEAST_ASIA:
            note( 0.0f, 1.0f );
            note( 0.16f, 1.26f );
            note( 0.32f, 1.5f );
            note( 0.48f, 1.26f );
            break;
        case FleetE::NORTH_AMERICA:
        case FleetE::OCEANIA:
            note( 0.0f, 0.72f );
            note( 0.25f, 0.72f );
            break;
        case FleetE::EAST_ASIA: note( 0.0f, 1.35f ); break;
        case FleetE::EUROPE:
        case FleetE::BRITISH:
        case FleetE::EASTERN: note( 0.0f, 1.0f ); break;
        default:
            note( 0.0f, 1.05f );
            note( 0.2f, 1.05f );
            break;
        }
        bool  answered = false;
        float pan = 0.0f;
        m_traffic.honk( m_car, answered, pan );
        if ( answered ) note( 0.45f + 0.3f * m_particles.m_rng.uniform(), 0.85f + 0.4f * m_particles.m_rng.uniform(), pan, 0.7f );
    }
    for ( size_t i = 0; i < m_pending.size(); )
    {
        if ( m_pending[i].m_at > m_time )
        {
            ++i;
            continue;
        }
        m_audio.play( m_pending[i].m_sfx, m_pending[i].m_volume, m_pending[i].m_pan, m_pending[i].m_pitch );
        m_pending.erase( m_pending.begin() + static_cast<long>( i ) );
    }
    if ( m_state == StateE::RACE && !m_demo && m_track )
    {
        // The brakes heat up with long hard braking at speed and cool again.
        const float braking = ( m_two ? m_input.car( m_seatNow ) : m_input.car() ).m_brake * smoothstepf( 15.0f, 45.0f, m_car.m_speed );
        m_brakeHeat = clampf( m_brakeHeat + ( 0.22f * braking - 0.07f ) * dt, 0.0f, 1.0f );
    }
    if ( m_input.m_flash && m_state == StateE::RACE && !m_demo && m_flashCool <= 0.0f )
    {
        // A flash of the headlights, twice: slower traffic ahead in the lane makes way.
        m_headFlash = 0.4f;
        m_flashCool = 1.2f;
        m_traffic.flash( m_car );
        m_audio.play( SfxE::SHIFT, 0.3f );
    }
    if ( m_input.m_camera && ( m_state == StateE::RACE || m_state == StateE::COUNTDOWN ) )
    {
        // (Split, the cockpit is left out, and neither choice is kept.)
        m_settings.m_camera = ( m_settings.m_camera + 1 ) % ( m_two ? 3 : 4 );
        if ( !m_two ) settingsChanged();
    }
    m_greetBack = std::max( 0.0f, m_greetBack - dt );
    m_greetRest = std::max( 0.0f, m_greetRest - dt );
    for ( Popup &p : m_popups ) p.m_age += dt;
    if ( m_state == StateE::RACE && m_seatNow == 0 ) m_guideCard.update( dt, guideHeld() );
    std::erase_if( m_popups, []( const Popup &p ) { return p.m_age > p.m_life; } );
}

void Game::frame( float dt )
{
    memLog( m_models, m_renderer, m_world, m_time );
    prepareVehicles();
    m_frameStart = GetTime();
    m_dt = dt;
    m_time += dt;
    m_stateTime += dt;
    if ( m_tourOn )
    {   // Testing (--place-tour): the next place, in the same run of the program.
        m_tourOn = false;
        m_tourName = tourStop( m_options, m_tourStop );
        m_options.m_quitAfter = m_time + m_tourSeconds;
        startTrack( TrackSetup( m_setup ), ModeE::ENDLESS );
    }
    m_input.update();
    if ( m_two )
    {
        // Each player's buttons: the first one's stand in the game's, the second one's wait for its turn.
        const SeatButtons &one = m_input.m_buttons[0];
        m_input.m_lookBack = one.m_lookBack;
        m_two->m_lookBack = m_input.m_buttons[1].m_lookBack;
        m_input.m_horn = one.m_horn;
        m_input.m_flash = one.m_flash;
        m_input.m_camera = one.m_camera;
        if ( m_input.m_pads < m_twoPads && ( m_state == StateE::RACE || m_state == StateE::COUNTDOWN ) )
        {
            m_twoNote = "CONTROLLER UNPLUGGED";
            m_input.m_pause = true;
        }
        m_twoPads = m_input.m_pads;
    }
    if ( m_options.m_lookBack ) m_input.m_lookBack = true;
    if ( m_input.m_fullscreen ) toggleFullscreen();
    if ( m_input.m_stats ) m_showStats = !m_showStats;
    const bool busy = m_state == StateE::REPLAY || m_state == StateE::PHOTO || m_state == StateE::INITIALS ||
                      m_state == StateE::CODE_ENTRY || m_state == StateE::PLATE_ENTRY;
    if ( m_input.m_reload && !busy ) reloadGameData();
    if ( m_input.m_viewer && !busy && !m_two ) m_state == StateE::VIEWER ? closeViewer() : openViewer();
    m_frameMsPeak = std::max( dt * 1000.0f, m_frameMsPeak * 0.995f );
    const MenuInput mi = m_input.menu();

    switch ( m_state )
    {
    case StateE::TITLE:
    case StateE::LAB:
    case StateE::CODE_ENTRY:
    case StateE::PLATE_ENTRY:
    case StateE::RECORDS:
    case StateE::GARAGE:
    case StateE::PASSPORT:
    case StateE::RALLIES:
    case StateE::TWO_SETUP:
    case StateE::LEAGUE:
    case StateE::CALENDAR:
    case StateE::RIVALS:
    case StateE::TROPHIES:
    case StateE::PLANNER:
    {
        const StateE before = m_state;
        menus( mi );
        if ( m_state == before || m_state == StateE::SETTINGS || m_state == StateE::LAB || m_state == StateE::TITLE ||
             m_state == StateE::RECORDS || m_state == StateE::CODE_ENTRY || m_state == StateE::GARAGE ||
             m_state == StateE::PLATE_ENTRY || m_state == StateE::PASSPORT || m_state == StateE::RALLIES ||
             m_state == StateE::TWO_SETUP || m_state == StateE::LEAGUE || m_state == StateE::CALENDAR ||
             m_state == StateE::RIVALS || m_state == StateE::TROPHIES || m_state == StateE::PLANNER )
            if ( m_demo ) simulate( dt, true );
        break;
    }
    case StateE::REPLAY:
        if ( ( mi.m_accept || mi.m_back ) && m_stateTime > 0.5f )
            endReplay();
        else
            replayStep( dt );
        break;
    case StateE::PHOTO:
        if ( mi.m_accept ) m_photoWanted = true;
        if ( mi.m_back || m_input.m_pause )
        {
            m_state = StateE::PAUSED;
            m_menuIndex = 2;
            break;
        }
        photoStep( dt );
        break;
    case StateE::SETTINGS:
        menus( mi );
        if ( m_demo ) simulate( dt, true );
        break;
    case StateE::VIEWER: viewerStep( mi, dt ); break;
    case StateE::CROSSING: crossingStep( mi ); break;
    case StateE::COUNTDOWN:
    {
        if ( m_input.m_pause )
        {
            m_pauseReturn = StateE::COUNTDOWN;
            m_state = StateE::PAUSED;
            m_menuIndex = 0;
            break;
        }
        const int n = 3 - static_cast<int>( m_stateTime );
        if ( n != m_lastCount && n >= 1 && n <= 3 )
        {
            m_lastCount = n;
            m_audio.play( SfxE::BEEP );
        }
        if ( m_stateTime >= 3.0f )
        {
            m_state = StateE::RACE;
            m_stateTime = 0.0f;
            m_car.m_frozen = false;
            if ( m_two ) m_two->m_car.m_frozen = false;
            m_audio.play( SfxE::GO );
            popup( "GO!", "", Green, 1.6f, 1.2f );
            if ( !m_options.m_pack.empty() )
            {
                // Testing: --pack CLUB[:METRES|:oncoming|:ride], or --find pack.
                std::string  name = m_options.m_pack, how;
                const size_t colon = name.find( ':' );
                if ( colon != std::string::npos ) how = name.substr( colon + 1 ), name.resize( colon );
                std::replace( name.begin(), name.end(), '_', ' ' );
                const bool   oncoming = how == "oncoming";
                const double ahead = std::atof( how.c_str() );
                m_traffic.packNow( clubIndex( name ), ahead > 0.0 ? ahead : oncoming ? 220.0 : 70.0, oncoming,
                                   how == "ride" );
                m_options.m_pack.clear();
            }
            if ( !m_options.m_plough.empty() )
            {
                // Testing: --find plough[:METRES|:oncoming].
                const bool   oncoming = m_options.m_plough == "oncoming";
                const double ahead = std::atof( m_options.m_plough.c_str() );
                m_traffic.ploughNow( ahead > 0.0 ? ahead : oncoming ? 220.0 : 60.0, oncoming );
                m_options.m_plough.clear();
            }
        }
        simulate( dt, m_options.m_autopilot );
        break;
    }
    case StateE::RACE:
        if ( m_input.m_pause )
        {
            m_pauseReturn = StateE::RACE;
            m_state = StateE::PAUSED;
            m_menuIndex = 0;
            m_audio.play( SfxE::TICK );
            break;
        }
        simulate( dt, m_options.m_autopilot || m_finished || m_finishedTrack );
        if ( !m_options.m_action.empty() && m_raceTime >= m_options.m_actionAt )
        {
            // Testing: the replay or the photo mode, without a key.
            if ( m_options.m_action == "replay" ) startReplay( StateE::GAMEOVER );
            if ( m_options.m_action == "photo" ) m_state = StateE::PHOTO;
            if ( m_options.m_action == "reload" ) reloadGameData();
            if ( m_options.m_action == "save" ) m_mode == ModeE::RALLY ? savePlanned() : saveRun();
            if ( m_options.m_action == "siren" ) m_traffic.sirenNow();
            if ( m_options.m_action == "oncoming" ) m_traffic.oncomingNow();
            if ( m_options.m_action == "overtaker" ) m_traffic.oncomingNow( 900.0 );
            if ( m_options.m_action == "garage" ) m_state = StateE::GARAGE;
            if ( m_options.m_action == "rallies" ) m_state = StateE::RALLIES, m_menuIndex = 0;
            if ( m_options.m_action == "code" ) openCodeEntry( "GD9Q-CMC1B-X32B1", false );
            if ( m_options.m_action == "records" ) m_state = StateE::RECORDS;
            if ( m_options.m_action == "screen" )
            {   // Any of the menu screens out of a drive (testing): --screen names it, --menu-row its row.
                const std::string &s = m_options.m_screen;
                if ( s == "title" ) startDemo();
                if ( s == "settings" ) m_state = StateE::SETTINGS;
                if ( s == "rallies" ) m_state = StateE::RALLIES;
                const char *const pages[] = { "stamps", "regions", "postcards", "album", "awards", "shelf" };
                const PassportE   ids[] = { PassportE::STAMPS, PassportE::REGIONS,  PassportE::POSTCARDS,
                                            PassportE::ALBUM,  PassportE::AWARDS,   PassportE::SOUVENIRS };
                for ( int i = 0; i < 6; ++i )
                    if ( s == pages[i] )
                    {
                        m_state = StateE::PASSPORT;
                        m_passportPage = static_cast<int>( ids[i] );
                    }
                m_menuIndex = std::max( 0, m_options.m_menuRow );
                m_options.m_action.clear();
            }
            if ( m_options.m_action == "results" )
            {   // The page at the end of a drive (testing).
                m_finishedTrack = true;
                m_finalDistance = m_car.m_s - m_startS;
                m_state = StateE::GAMEOVER;
                m_menuIndex = 0;
            }
            if ( m_options.m_action == "pause" )
            {
                m_pauseReturn = StateE::RACE;
                m_state = StateE::PAUSED;
                m_menuIndex = 0;
            }
            if ( m_options.m_action == "passport" )
            {   // The regions page with the present country opened and the present place picked.
                const BiomeE    b = m_track->stageBiome( m_track->stageAt( m_car.m_s ) );
                const BiomeDef &d = biomeDef( b );
                const auto      rows = regionRows( true );
                m_state = StateE::PASSPORT;
                m_passportPage = static_cast<int>( PassportE::REGIONS );
                const char *region = d.m_region ? d.m_region : d.m_country;
                for ( size_t i = 0; d.m_country && i < rows.size(); ++i )
                {
                    if ( std::strcmp( rows[i].m_country, d.m_country ) != 0 ) continue;
                    m_passportPick = m_passportCountry = static_cast<int>( i );
                    for ( size_t r = 0; r < rows[i].m_regions.size(); ++r )
                        if ( std::strcmp( rows[i].m_regions[r], region ) == 0 )
                            m_passportRegion = static_cast<int>( r );
                    const std::vector<BiomeE> here = guidePlaces( d.m_country, region );
                    m_passportPlace = static_cast<int>( std::find( here.begin(), here.end(), b ) - here.begin() );
                }
            }
            if ( m_options.m_action == "swap" )
            {   // Into the garage, out on the cruiser and on.
                openGarage();
                while ( m_carIndex != CarCount + 4 ) changeGarage( GarageE::CAR, 1 );
                closeGarage();
                m_state = StateE::RACE;
            }
            if ( m_options.m_action == "fall" ) m_car.impact( -25.0f, 3.0f, 1.0f, true );
            if ( m_options.m_action == "pillion" )
            {
                m_passenger.m_state = PassengerStateE::ABOARD;
                m_passenger.m_job = JobE::HITCHHIKER;
                m_passenger.m_destS = m_car.m_s + 5000.0;
                m_passenger.m_to = m_track->stageBiome( m_track->stageAt( m_passenger.m_destS ) );
                m_passenger.m_timeLeft = 300.0f;
            }
            {
                static const char *crashes[] = { "crash_scooters", "crash_car", "crash_truck", "crash_oncoming",
                                                 "crash_rest",     "crash_own", "crash_own_big" };
                std::string what = m_options.m_action;
                // With _replay behind it, the replay starts five seconds later.
                if ( what.ends_with( "_replay" ) )
                {
                    what.erase( what.size() - 7 );
                    m_replayTestAt = m_raceTime + 5.0f;
                }
                for ( int k = 0; k < static_cast<int>( std::size( crashes ) ); ++k )
                    if ( what == crashes[k] )
                    {
                        if ( !m_demo ) needTrafficAt( m_car.m_s + 60.0 );
                        m_traffic.crashNow( k, m_car, *m_track, m_models );
                        m_crashTest = true;
                        m_hazardPhase = -m_time * 1.5f;
                    }
            }
            m_options.m_action.clear();
            break;
        }
        if ( m_replayTestAt > 0.0f && m_raceTime >= m_replayTestAt )
        {
            m_replayTestAt = 0.0f;
            startReplay( StateE::GAMEOVER );
            break;
        }
        if ( m_two )
            break;   // (two players end their runs in twoRules())
        else if ( m_setup.m_race )
        {
            if ( m_finished && m_finishedFor > 2.5f )
            {
                m_state = StateE::RESULTS;
                m_stateTime = 0.0f;
                m_menuIndex = 0;
                m_resultPage = 0;
            }
        }
        else if ( ( m_timeUp && !m_car.fallen() && ( m_car.m_speed < 0.5f || m_timeUpFor > 5.0f ) ) ||
                  ( m_finishedTrack && m_finishedFor > 2.5f ) )
        {
            endTimeAttack();
        }
        break;
    case StateE::PAUSED: menus( mi ); break;
    case StateE::CAREER:
    case StateE::WORKSHOP:
    case StateE::DELIVERY:
        careerMenus( mi );
        if ( m_state != StateE::COUNTDOWN ) simulate( dt, true );   // the road behind the screens
        break;
    case StateE::GAMEOVER:
    case StateE::RESULTS:
    case StateE::INITIALS:
    case StateE::TWO_RESULTS:
    {
        const StateE before = m_state;
        menus( mi );
        if ( m_state == before ) simulate( dt, true );
        break;
    }
    }
    const bool typing = ( m_state == StateE::PLANNER && m_planner.m_page == PlannerPageE::LIST ) ||
                        m_state == StateE::CODE_ENTRY || m_state == StateE::PLATE_ENTRY || m_state == StateE::INITIALS;
    if ( m_input.m_nextStation && !typing ) nextStation();   // (M and N are letters while something is typed)
    if ( m_input.m_nextTrack && !typing )
        {   // In AUTO the next song may come from another of the place's stations.
        const uint64_t next = hash64( m_trackSeed + 31 );
        playMusic( next, m_settings.m_station < 0 ? wantedStation( next ) : m_playingStation );
    }
    m_nowTimer += dt;
    seatFrame( dt );
    if ( m_two )
    {
        SeatTurn turn( *this );
        m_input.m_horn = m_input.m_buttons[1].m_horn;
        m_input.m_flash = m_input.m_buttons[1].m_flash;
        m_input.m_camera = m_input.m_buttons[1].m_camera;
        seatFrame( dt );
    }
    updateAudio();
    m_audio.update();
    m_haptics.update( dt, m_settings.m_vibration && !m_demo && m_state == StateE::RACE );
    if ( m_two )
    {
        SeatTurn turn( *this );
        m_haptics.update( dt, m_settings.m_vibration && m_state == StateE::RACE );
    }
    const double drawStart = GetTime();
    m_cpuUpdateMs += ( static_cast<float>( ( drawStart - m_frameStart ) * 1000.0 ) - m_cpuUpdateMs ) * 0.05f;
    draw();
    if ( !m_options.m_bench.empty() && m_state == StateE::RACE && m_stateTime > 6.0f )
    {
        // Measuring: from six seconds into the drive (the first chunks are baked by then).
        if ( !m_bench.m_on ) m_renderer.gpu().resetTotals();
        m_bench.m_on = true;
        m_bench.m_frames.push_back( dt * 1000.0f );
        m_bench.m_slow.add( dt * 1000.0f, static_cast<double>( m_stateTime ), m_car.m_s - m_startS );
        m_bench.m_update += ( drawStart - m_frameStart ) * 1000.0;
        m_bench.m_draw += m_cpuDrawMs;
        m_bench.m_render += m_cpuRenderMs;
        m_bench.m_overlay += m_cpuOverlayMs;
        m_bench.m_swap += m_cpuSwapMs;
        size_t triangles = 0;
        for ( const Chunk &c : m_world.chunks() )
            triangles +=
                static_cast<size_t>( c.m_ground.triangleCount + c.m_props.triangleCount +
                                     ( upClose( c, m_car.m_s ) ? c.m_scenery : c.m_sceneryFar ).triangleCount );
        m_bench.m_triangles += static_cast<double>( triangles );
        m_bench.m_traffic += static_cast<int>( m_traffic.m_cars.size() );
        if ( m_bench.m_from < 0.0 ) m_bench.m_from = m_car.m_s;
        if ( m_car.m_offroad > 0.5f ) m_bench.m_offroad += dt;
        if ( m_car.m_driftAmount > 0.5f ) m_bench.m_drifting += dt;
        if ( m_car.m_draft > 0.5f ) m_bench.m_drafting += dt;
    }
}

void Game::endTimeAttack()
{
    if ( m_mode == ModeE::CAREER ) return careerDeliver();
    const auto   score = static_cast<int64_t>( m_score );
    const double dist = m_car.m_s - m_startS;
    m_newBest = score > m_settings.m_bestScore;
    m_settings.m_bestScore = std::max( m_settings.m_bestScore, score );
    m_settings.m_bestDistance = std::max( m_settings.m_bestDistance, dist );
    m_newGhost = m_ghost.saveIfBest( ghostDir(), m_code, static_cast<double>( score ), m_carIndex, m_paintIndex );
    m_rank = m_mode == ModeE::ENDLESS ? m_records.rankOf( score ) : -1;
    m_finalDistance = dist;
    earn( score );
    if ( m_mode == ModeE::DAILY && score > m_records.m_dailyBest )
    {
        m_records.m_dailyBest = score;
        m_newRecord = true;
    }
    if ( m_mode == ModeE::RALLY && m_finishedTrack && m_journey >= 0 )
    {
        if ( m_records.m_journeyBest.size() <= static_cast<size_t>( m_journey ) )
            m_records.m_journeyBest.resize( static_cast<size_t>( m_journey ) + 1, 0.0 );
        double &best = m_records.m_journeyBest[static_cast<size_t>( m_journey )];
        if ( best <= 0.0 ) earn( 15000 );
        if ( best <= 0.0 || m_raceTime < best )
        {
            best = m_raceTime;
            m_newRecord = true;
        }
    }
    if ( m_mode == ModeE::RALLY && m_finishedTrack && m_rally >= 0 )
    {
        if ( m_records.m_rallyBest.size() <= static_cast<size_t>( m_rally ) )
            m_records.m_rallyBest.resize( static_cast<size_t>( m_rally ) + 1, 0.0 );
        double &best = m_records.m_rallyBest[static_cast<size_t>( m_rally )];
        if ( best <= 0.0 ) earn( 25000 );
        if ( best <= 0.0 || m_raceTime < best )
        {
            best = m_raceTime;
            m_newRecord = true;
        }
    }
    if ( m_mode == ModeE::RALLY && m_finishedTrack && m_planner.m_driving ) plannedFinished();
    saveSettings( m_settings );
    saveRecords();
    m_state = m_rank >= 0 ? StateE::INITIALS : StateE::GAMEOVER;
    m_initialCursor = 0;
    m_stateTime = 0.0f;
    m_menuIndex = 0;
}

void Game::crossFinish()
{
    m_finished = true;
    m_finishedFor = 0.0f;
    m_results = m_race.finish( m_raceTime );
    for ( size_t i = 0; i < m_results.size(); ++i )
        if ( m_results[i].m_driver < 0 ) m_place = static_cast<int>( i ) + 1;
    m_newGhost = m_ghost.saveIfBest( ghostDir(), m_code, -static_cast<double>( m_raceTime ), m_carIndex, m_paintIndex );
    static const int64_t byPlace[8] = { 12000, 9000, 7000, 5500, 4500, 3500, 2500, 1500 };
    earn( m_place >= 1 && m_place <= 8 ? byPlace[m_place - 1] : 800 );
    leagueFinish();
    popup( m_place == 1 ? "YOU WIN!" : format( "P%d", m_place ), "FINISH  " + clockText( m_raceTime ),
           m_place <= 3 ? Gold : Ink, 1.4f, 3.5f );
    m_audio.playOnBeat( m_place <= 3 ? SfxE::VICTORY : SfxE::STAGE );
    saveRecords();
}

void Game::simulate( float dt, bool autopilotOn )
{
    Track &track = *m_track;
    track.generateTo( leadS() + ViewDistance + 600.0 );
    track.discardBefore( trailS() - 400.0 );
    m_world.update( track, trailS(), 1, leadS() );   // one 80 m chunk a frame outruns any car; spikes stay one chunk long

    m_ev = TrafficEvents{};
    m_raceEv = RaceEvents{};
    const double before = leadS();
    m_crash = 0.0f;
    m_scraping = false;
    m_landed = false;
    m_landImpact = 0.0f;
    m_bumpEvent = 0;
    m_shifted = false;
    m_backfire = false;
    CarInput in = autopilotOn ? autopilot() : m_two ? m_input.car( 0 ) : m_input.car();
    if ( m_two )
    {
        twoBeginFrame( autopilotOn );
        // Over the line a car rolls to a stop, so that the other one stays within reach.
        const auto stop = []( CarInput &c, float steer ) { c = CarInput{}; c.m_steer = steer; c.m_brake = 0.5f; };
        if ( m_finished ) stop( in, in.m_steer );
        if ( m_two->m_finished ) stop( m_seatIn, m_seatIn.m_steer );
    }
    if ( autopilotOn ) levelPilot( in );
    if ( !autopilotOn && !m_demo && m_state == StateE::RACE &&
         ( m_settings.m_steerAssist > 0 || m_settings.m_brakeAssist ) )
    {
        // The assists borrow the demo driver: steering where the hands are idle, braking for what comes too fast.
        const CarInput ai = autopilot( true );
        if ( m_settings.m_steerAssist > 0 )
        {
            const float k = m_settings.m_steerAssist == 1 ? 0.35f : 0.7f;
            const float idle = 1.0f - std::min( 1.0f, std::abs( in.m_steer ) * 2.0f );
            in.m_steer = clampf( in.m_steer + ai.m_steer * k * idle, -1.0f, 1.0f );
        }
        if ( m_settings.m_brakeAssist && ai.m_brake > 0.3f && in.m_throttle > 0.0f )
        {
            in.m_brake = std::max( in.m_brake, ai.m_brake * 0.85f );
            in.m_throttle = std::min( in.m_throttle, 1.0f - ai.m_brake );
        }
    }
    // A frame is cut into equal steps. What was left over after whole ones could be a millionth of a second: the little
    // way a collision had just moved the car then looked like a steep climb at a great speed, and threw it into the air.
    const int steps = dt > 1e-6f ? std::max( 1, static_cast<int>( std::ceil( dt / PhysicsStep - 0.01f ) ) ) : 0;
    for ( int i = 0; i < steps; ++i )
    {
        step( dt / static_cast<float>( steps ), in );
        in.m_shiftUp = false;
        in.m_shiftDown = false;
        m_seatIn.m_shiftUp = false;
        m_seatIn.m_shiftDown = false;
    }
    handleEvents();
    if ( m_two )
    {
        SeatTurn turn( *this );
        handleEvents();
    }
    if ( !m_demo )
    {   // The places count by the car in front.
        SeatTurn turn( *this, m_two && m_two->m_car.m_s > m_car.m_s );
        progress( m_car.m_s - before );
    }
    const int musicStage = m_track->stageAt( m_car.m_s );
    if ( musicStage != m_musicStage )
    {
        m_musicStage = musicStage;
        const uint64_t next = hash64( m_seed * 31 + musicStage );
        if ( m_settings.m_station < 0 && wantedStation( next ) != m_playingStation )
            playMusic( next, wantedStation( next ) );
    }
    emitParticles( dt );
    if ( m_two )
    {
        SeatTurn turn( *this );
        emitParticles( dt );
    }
    fireworks( dt );
    m_particles.update( dt );
    updateCamera( dt );
    if ( m_two )
    {
        SeatTurn turn( *this );
        updateCamera( dt );
    }

    // The replay keeps the last minute, twenty frames a second.
    m_replayCrashes.insert( m_replayCrashes.end(), m_ev.m_crashes.begin(), m_ev.m_crashes.end() );
    m_replayCrashes.insert( m_replayCrashes.end(), m_raceEv.m_crashes.begin(), m_raceEv.m_crashes.end() );
    if ( !m_demo && !m_two && m_state == StateE::RACE && m_raceTime >= m_replayNext )
    {
        m_replayNext = m_raceTime + 0.05f;
        ReplayFrame f;
        f.m_t = m_raceTime;
        f.m_s = m_car.m_s;
        f.m_x = m_car.m_x;
        f.m_y = m_car.m_y;
        f.m_yaw = m_car.m_yawVisual;
        f.m_spin = m_car.m_spin;
        f.m_vy = m_car.m_vy;
        f.m_speed = m_car.m_speed;
        f.m_rpm = m_car.m_rpm;
        f.m_throttle = m_car.m_throttle;
        f.m_airborne = m_car.m_airborne;
        f.m_boost = m_car.m_boosting;
        f.m_lean = m_car.m_lean;
        f.m_wheelie = m_car.m_wheelie;
        f.m_fall = m_car.m_fallTimer;
        f.m_grace = m_car.m_grace;
        for ( TrafficCar &c : m_traffic.m_cars )
            if ( std::abs( c.m_s - m_car.m_s ) < 400.0 )
            {
                if ( c.m_state != WreckE::DRIVES )
                {
                    if ( c.m_trail == 0 ) c.m_trail = ++m_trailCount;
                    f.m_slides.push_back( { f.m_traffic.size(), c.m_speed, c.m_vx, c.m_trail } );
                }
                f.m_traffic.push_back( { c.m_s, c.m_x, c.m_yaw, c.m_model, c.m_lift, c.m_roll, c.m_state, c.m_down,
                                         c.m_oncoming, c.m_damage, c.m_xOff, c.m_plate, c.m_plateAt } );
            }
        f.m_riders = m_traffic.m_riders;
        f.m_debris = m_traffic.m_debris;
        f.m_crashes.swap( m_replayCrashes );
        for ( const Rival &r : m_race.m_rivals ) f.m_rivals.push_back( { r.m_s, r.m_x, r.m_yaw, r.m_driver } );
        m_replay.push_back( std::move( f ) );
        while ( m_replay.size() > 1200 ) m_replay.pop_front();
    }

    // The hour the sky shows follows the time zones smoothly; fronts are announced as they come.
    const float hour = wantedHour();
    if ( hour < 0.0f )
        m_hour = -1.0f;
    else if ( m_hour < 0.0f )
        m_hour = hour;
    else
    {
        const float d = std::remainder( hour - m_hour, 24.0f );
        m_hour = std::fmod( m_hour + d * std::min( 1.0f, dt * 0.25f ) + 24.0f, 24.0f );
    }
    WeatherE    front = WeatherE::NONE;
    const float frontAhead = frontAt( m_car.m_s + 450.0, front );
    const long  frontStage = m_track->stageAt( m_car.m_s + 450.0 );
    if ( !m_demo && frontAhead > 0.3f && frontStage != m_frontShown && m_state == StateE::RACE )
    {
        m_frontShown = frontStage;
        static const char *names[] = { "",          "RAIN AHEAD", "THUNDERSTORM", "FOG BANK", "SNOW SHOWERS",
                                       "SANDSTORM", "MONSOON", "WHITEOUT AHEAD", "KATABATIC WIND" };
        popup( names[static_cast<int>( front )], "", Cyan, 0.7f, 2.6f, true );
    }
    WeatherE    here = WeatherE::NONE;
    const float wet = frontAt( m_car.m_s, here );
    const float lose = here == WeatherE::SNOW                            ? 0.22f
                       : here == WeatherE::SANDSTORM                     ? 0.08f
                       : here == WeatherE::MONSOON                       ? 0.16f
                       : here == WeatherE::FOG || here == WeatherE::NONE || here == WeatherE::WHITEOUT || here == WeatherE::KATABATIC ? 0.0f
                                                                         : 0.12f;
    m_monsoon = here == WeatherE::MONSOON ? wet : 0.0f;
    m_car.m_monsoon = m_monsoon > 0.4f;
    m_car.m_weatherGrip = 1.0f - lose * wet;
    // The katabatic wind pushes sideways, in gusts: felt, and steered against.
    if ( here == WeatherE::KATABATIC && m_car.m_speed > 3.0f )
        m_car.m_x += dt * wet * ( 0.8f + 0.55f * std::sin( static_cast<float>( m_car.m_s ) * 0.03f ) ) *
                     std::min( 1.0f, m_car.m_speed / 25.0f );

    if ( m_two ) twoWeather( dt );
    const Environment env = sceneEnvironment( m_car.m_s + 30.0 );
    m_car.m_rain = env.m_rain;
    // Slush where it snows: less grip.
    m_car.m_weatherGrip *= 1.0f - 0.12f * smoothstepf( 0.05f, 0.4f, env.m_snow );
    // Behind a plough the lane is only wet.
    const float cleared =
        env.m_snow > 0.05f ? clearedAt( m_traffic.m_cleared, *m_track, m_car.m_s, m_car.m_x ) : 0.0f;
    m_car.m_weatherGrip = lerpf( m_car.m_weatherGrip, std::max( m_car.m_weatherGrip, ClearedGrip ), cleared );
    Rng &r = m_particles.m_rng;
    if ( env.m_lightning > 0.05f && r.uniform() < dt * 0.12f * env.m_lightning )
    {
        m_flash = 1.0f;
        m_thunderIn = r.range( 0.4f, 1.8f );
    }
    m_flash = approach( m_flash, 0.0f, 7.0f, dt );
    if ( m_thunderIn > 0.0f )
    {
        m_thunderIn -= dt;
        if ( m_thunderIn <= 0.0f )
        {
            m_audio.play( SfxE::CRASH, 0.4f, r.range( -0.6f, 0.6f ) );
            m_thunderIn = -1.0f;
        }
    }
}

void Game::riderEvents()
{
    if ( m_car.m_eventFall )
    {
        // Rider and passenger come off to the side the machine goes down to.
        m_car.m_eventFall = false;
        const Ride  ride = m_car.m_spec.m_sled
                               ? sledRide( m_paintIndex )
                               : playerRide( m_car.m_spec.m_two, paintColor( m_paintIndex ), paintColor( m_settings.m_decalColor ) );
        const float side = m_car.m_fallSide, speed = m_car.m_speed;
        m_traffic.throwRider( ride.m_look[0], ride.m_helmet[0], m_car.m_s, m_car.m_x + side * 0.7f, speed * 0.8f,
                              side * 1.8f );
        if ( m_passenger.m_state == PassengerStateE::ABOARD )
        {
            const Ride two = makeRide( m_car.m_spec.m_two, FleetE::EUROPE, static_cast<uint64_t>( m_passenger.m_look ) + 11 );
            m_traffic.throwRider( two.m_look[1], Color{ 208, 212, 218, 255 }, m_car.m_s - 0.8, m_car.m_x + side * 1.1f,
                                  speed * 0.65f, side * 2.6f );
        }
    }
    if ( !m_car.m_eventRemount ) return;
    if ( !m_two || !m_two->m_car.fallen() ) m_traffic.removePlayerRiders();
    // Back on the road in the free lane of its own side that is nearest to where the machine lies.
    Track         &track = *m_track;
    const Segment &seg = track.segment( static_cast<long>( m_car.m_s / SegmentLength ) );
    int            first = 0, last = 0, from = 0, to = -1;
    seg.ownCarriage( first, last );
    const bool both = m_traffic.oncomingLanes( track, seg, from, to ) > 0;
    float      best = m_car.m_x, bestCost = 1.0e9f;
    for ( int lane = first; lane <= last; ++lane )
    {
        if ( both && lane >= from && lane <= to ) continue;
        const float x = seg.laneX( lane );
        float       cost = std::abs( x - m_car.m_x );
        for ( const TrafficCar &c : m_traffic.m_cars )
            if ( c.m_s - m_car.m_s > -12.0 && c.m_s - m_car.m_s < 35.0 && std::abs( c.m_x - x ) < 2.0f ) cost += 50.0f;
        if ( cost < bestCost )
        {
            best = x;
            bestCost = cost;
        }
    }
    m_car.m_x = best;
    m_car.m_y = track.surfaceHeight( m_car.m_s, m_car.m_x );
}

void Game::step( float h, const CarInput &in )
{
    carStep( h, in );
    if ( m_two )
    {
        {
            SeatTurn turn( *this );
            carStep( h, m_seatIn );
        }
        twoContact( h );
    }
    worldStep( h );
    carSolids( h );
    if ( m_two )
    {
        SeatTurn turn( *this );
        carSolids( h );
    }
    finishStep( h );
}

void Game::carStep( float h, const CarInput &in )
{
    Track     &track = *m_track;
    const bool manual = m_settings.m_manualGears && !m_demo && !m_options.m_autopilot && !m_two;
    {
        // The drift as the settings want it (the title's demo only shows it). Its box does not turn with the body, so
        // beside a rail on the bend's outside, or close to traffic, the body turns less.
        m_car.m_driftMode = m_demo ? std::min( 1, m_settings.m_drift ) : m_settings.m_drift;
        const long  seg = static_cast<long>( m_car.m_s / SegmentLength );
        const float outside = m_car.m_drift >= 0.0f ? -1.0f : 1.0f;
        bool        rail = false;
        for ( long k = -1; k <= 4 && !rail; ++k )
            rail = ( track.segment( seg + k ).m_flags & ( outside < 0.0f ? SEG_RAIL_L : SEG_RAIL_R ) ) != 0;
        float room = rail ? 0.55f : 1.0f;
        for ( const TrafficCar &c : m_traffic.m_cars )
            if ( std::abs( c.m_s - m_car.m_s ) < 12.0 && std::abs( c.m_x - m_car.m_x ) < 4.0f ) room = std::min( room, 0.4f );
        if ( m_two && std::abs( m_two->m_car.m_s - m_car.m_s ) < 12.0 && std::abs( m_two->m_car.m_x - m_car.m_x ) < 4.0f )
            room = std::min( room, 0.4f );
        m_car.m_driftRoom = approach( m_car.m_driftRoom, room, 3.0f, h );

        // A slipstream: close behind a vehicle in the same lane at speed, the air pushes less.
        float best = 0.0f;
        auto  behind = [&]( double s, float x, float w, float speed )
        {
            // Only behind something that goes fast itself: there is no tow behind a lorry crawling up a pass.
            const double gap = s - m_car.m_s;
            if ( gap < 3.0 || gap > 30.0 || std::abs( x - m_car.m_x ) > 0.5f * w + 0.5f ) return;
            if ( speed < std::max( 18.0f, 0.7f * m_car.m_speed ) ) return;
            best = std::max( best, static_cast<float>( 1.0 - ( gap - 3.0 ) / 27.0 ) );
        };
        for ( const TrafficCar &c : m_traffic.m_cars )
            if ( !c.m_swim && !c.m_animal && !c.m_oncoming && c.m_lift < 0.5f && c.m_state == WreckE::DRIVES )
                behind( c.m_s, c.m_x, c.m_width, c.m_speed );
        for ( const Rival &r : m_race.m_rivals ) behind( r.m_s, r.m_x, 1.8f, r.m_speed );
        // (During a turn m_two holds the other player's car, so each draws from the other.)
        if ( m_two ) behind( m_two->m_car.m_s, m_two->m_car.m_x, m_two->m_car.m_spec.m_width, m_two->m_car.m_speed );
        const float want =
            m_car.m_reverse || m_car.m_airborne ? 0.0f : best * smoothstepf( 20.0f, 28.0f, m_car.m_speed );
        m_car.m_draft = approach( m_car.m_draft, want, want > m_car.m_draft ? 1.5f : 3.0f, h );
        if ( m_car.m_draft > 0.5f ) m_lastDraft = m_time;
    }
    if ( m_mode == ModeE::CAREER && !m_demo ) careerStep( h );
    m_car.update( in, track, h, manual );
    m_bumpEvent = std::max( m_bumpEvent, m_car.m_habit.m_event );
    if ( m_seatNow == 0 && m_habits.jumped( m_car ) && !m_demo && m_state == StateE::RACE && !m_timeUp )
    {
        m_score += 300.0;
        popup( "CLEAN JUMPS", "+300", Gold, 0.8f, 2.0f );
    }
    if ( m_car.m_habit.m_inFord && !m_wasInFord && !m_demo ) m_audio.play( SfxE::WHOOSH, 0.9f, 0.0f, 0.6f );
    m_wasInFord = m_car.m_habit.m_inFord;
    riderEvents();
    sledCheck();
    if ( m_car.m_driftAmount > 0.5f && m_car.m_crashTimer <= 0.0f )
    {
        // Drifting counts its metres and, with its feel on, fills the boost tank a little (LOOK ONLY leaves the drive
        // exactly as it is without drifting: the tank drives the car).
        m_driftRun += m_car.m_speed * h;
        if ( m_car.m_driftMode == 2 )
            m_car.m_boostTank = std::min( 1.0f, m_car.m_boostTank + 0.06f * m_car.m_driftAmount * h );
    }
    m_shifted = m_shifted || m_car.m_eventShift;
    m_backfire = m_backfire || m_car.m_eventBackfire;
    if ( m_car.m_eventLanded )
    {
        m_landed = true;
        m_landImpact = std::max( m_landImpact, m_car.m_landImpact );
    }
}

void Game::peopleStep( float h )
{
    Track &track = *m_track;
    {
        // The people on foot: the street of this moment, the car among them.
        const Environment &env = m_lastEnv;
        PedestrianWorld    pw;
        pw.m_dark = 1.0f - smoothstepf( -6.0f, 4.0f, env.m_sunElevation );
        pw.m_rain = env.m_rain;
        pw.m_snow = env.m_snow;
        pw.m_moment = m_calendar.at( track, m_car.m_s );
        pw.m_storm = env.m_lightning > 0.2f || env.m_rain > 0.9f;
        pw.m_sand = env.m_dust > 0.35f;
        pw.m_winter = seasonAt( track.stageBiome( track.stageAt( m_car.m_s ) ), m_world.m_seasons.phaseAt( m_car.m_s ) ).m_winter;
        m_pedestrians.m_ways.sync( m_world.chunks() );
        m_pedestrians.update( h, track, m_car,
                              static_cast<PedestriansE>( m_options.m_pedestrians >= 0 ? m_options.m_pedestrians : m_settings.m_pedestrians ),
                              pw, m_pedEv );
        {
            // Birds that fly up and dogs that run along: none at night, fewer in the rain.
            CritterWorld cw;
            cw.m_dark = pw.m_dark;
            cw.m_rain = pw.m_rain;
            cw.m_storm = pw.m_storm;
            cw.m_sand = pw.m_sand;
            cw.m_dogs = ( m_options.m_pedestrians >= 0 ? m_options.m_pedestrians : m_settings.m_pedestrians ) != 0;
            m_critters.sync( m_world.chunks() );
            m_critters.update( h, track, m_car, cw );
            m_roamers.update( h, track, m_car.m_s );
            m_fieldHands.update( track, m_world.m_seasons, m_car.m_s );
            // The games beside the villages are played while the street is busy (as the people of the scenes are out).
            LifeWeather lw;
            lw.m_dark = pw.m_dark;
            lw.m_rain = pw.m_rain;
            lw.m_snow = pw.m_snow;
            lw.m_storm = pw.m_storm;
            lw.m_sand = pw.m_sand;
            lw.m_off = !cw.m_dogs;
            m_players.sync( m_world.chunks() );
            m_players.update( h, m_car.m_s, lifePresence( lw ) );
        }
        if ( m_pedEv.m_hits > 0 )
        {
            // Run over: a dull thud, the combo and points gone, and the police after the car. No award, no counter.
            m_car.m_speed *= 0.97f;
            m_car.m_shake = std::max( m_car.m_shake, 0.25f );
            m_audio.play( SfxE::BUMP, 0.5f + 0.4f * m_pedEv.m_thud );
            if ( m_state == StateE::RACE && !m_demo )
            {
                m_combo = 1;
                m_comboTimer = 0.0f;
                m_score = std::max( 0.0, m_score - 2000.0 );
                popup( "PEDESTRIAN HIT", "-2000  COMBO LOST", Red, 1.0f, 2.6f );
                if ( m_settings.m_police && !m_two && !m_setup.m_race && !m_timeUp &&
                     m_police.dispatch( track, m_car.m_s, m_car.m_x, m_car.m_speed, m_models ) )
                {
                    popup( "POLICE", "PULL OVER!", Red, 1.0f, 2.4f );
                    m_audio.play( SfxE::WARNING );
                }
            }
        }
    }
}

void Game::worldStep( float h )
{
    Track &track = *m_track;
    if ( !m_two ) levelStep( h );   // (the gates watch one car)
    tideStep( h );
    // (A race has the whole road to itself: the rivals know of nothing that comes the other way.)
    m_traffic.m_oncoming = m_setup.m_race && !m_demo ? 0
                           : m_options.m_oncoming >= 0 ? m_options.m_oncoming
                                                       : m_settings.m_oncoming;
    m_traffic.m_ownOnly = m_options.m_ownTraffic;
    // Wet, snow or ice under the wheels: what has crashed slides farther.
    m_traffic.m_slideGrip = biomeDef( track.stageBiome( track.stageAt( m_car.m_s ) ) ).m_ice ? 0.4f
                            : m_lastEnv.m_snow > 0.3f                                  ? 0.5f
                            : m_lastEnv.m_rain > 0.4f || m_car.m_weatherGrip < 0.93f ? 0.75f
                                                                                     : 1.0f;
    {
        const BiomeE        here = track.stageBiome( track.stageAt( m_car.m_s ) );
        const PlaceClimate *real = m_world.m_seasons.phaseAt( m_car.m_s ) >= 0.0f ? placeClimate( here ) : nullptr;
        m_traffic.m_wintry = m_lastEnv.m_snow > 0.3f ||
                             ( real && climateTemperature( *real, m_world.m_seasons.dateAt( m_car.m_s ) ) < 3.0f );
        // July to October in the north, February to May in the south.
        const int month = monthOf( m_world.m_seasons.dateAt( m_car.m_s ) );
        GeoPoint  at;
        m_traffic.m_harvest = !placeLocation( here, at ) || at.m_lat >= 0.0f ? month >= 6 && month <= 9
                                                                           : month >= 1 && month <= 4;
    }
    m_traffic.m_calendar = m_calendar;
    m_traffic.m_snowNow = m_lastEnv.m_snow > 0.25f;
    // Its vehicles are there before the first is spawned, so that a seed brings the same traffic on every computer.
    if ( !m_demo ) needTrafficAt( leadS() + 900.0 );
    m_traffic.m_onlyReady = m_demo;
    // Packs ride by day and dusk, a third as often at night, not at all in snow and heavy rain.
    m_traffic.m_packChance = m_lastEnv.m_snow > 0.3f || m_lastEnv.m_rain > 0.6f ? 0.0f
                             : m_lastEnv.m_sunElevation < -4.0f                 ? 0.33f
                                                                                : 1.0f;
    m_traffic.update( h, track, m_car, m_models, m_ev, m_two ? &m_two->m_car : nullptr, m_two ? &m_two->m_ev : nullptr );
    if ( const HabitWatch::Events bell = m_habits.update( track, m_car, m_traffic, h ); bell.m_bell && !m_demo )
        m_audio.play( SfxE::BELL, bell.m_near );
    for ( int model : m_traffic.m_wanted ) m_models.wantModel( model );
    m_traffic.m_wanted.clear();
    for ( TrafficCar &c : m_traffic.m_cars )
        if ( !m_models.ready( c.m_model ) )
        {   // A vehicle its place did not ask for: trafficSlots() missed it.
            if ( c.m_pack == 0 ) TraceLog( LOG_WARNING, "TRAFFIC: model %d was not asked for", c.m_model );
            m_models.needModel( c.m_model );
            c.m_length = m_models.m_traffic[static_cast<size_t>( c.m_model )].m_length;
            c.m_width = m_models.m_traffic[static_cast<size_t>( c.m_model )].m_width;
        }
    peopleStep( h );
    if ( m_two )
    {
        SeatTurn turn( *this );
        peopleStep( h );
    }
    {
        // The police: a patrol car of the country now and then; too fast past it, a chase until caught or away.
        PoliceEvents pe;
        const bool enabled = m_settings.m_police && !m_two && !m_demo && !m_setup.m_race && !m_car.m_spec.m_sled &&
                             m_mode != ModeE::CAREER && m_state == StateE::RACE && !m_timeUp;
        if ( m_car.fallen() ) m_police.m_beside = 0.0f;   // nobody is stopped while they get up
        m_police.update( h, track, m_car.m_s, m_car.m_x, m_car.m_speed, m_car.m_spec.m_topSpeed, m_traffic, m_models,
                         enabled, pe );
        PlayerHit bumped;
        if ( m_police.bump( m_car, m_models, h, bumped ) && bumped.m_change > 0.4f )
        {
            m_ev.m_hit = std::max( m_ev.m_hit, clampf( 0.22f + bumped.m_change / 18.0f, 0.0f, 1.0f ) );
            m_ev.m_crashes.push_back( { bumped.m_s, bumped.m_x, bumped.m_change, CrashKindE::CAR } );
        }
        if ( pe.m_chase )
        {
            popup( "POLICE", "PULL OVER!", Red, 1.0f, 2.4f );
            m_audio.play( SfxE::WARNING );
        }
        if ( pe.m_caught )
        {
            ++m_records.m_caught;
            // The fine: seconds off the clock, or points where there is none.
            const bool travel = m_mode == ModeE::TRAVEL;
            if ( travel )
                m_score = std::max( 0.0, m_score - static_cast<double>( PoliceFine ) * 100.0 );
            else
                m_timeLeft = std::max( 0.0f, m_timeLeft - PoliceFine );
            m_car.m_speed *= 0.5f;
            popup( "CAUGHT",
                   travel ? format( "-%d  FINE", static_cast<int>( PoliceFine * 100.0f ) )
                          : format( "-%d SEC  FINE", static_cast<int>( PoliceFine ) ),
                   Red, 1.0f, 2.8f );
            m_audio.play( SfxE::BUMP, 0.6f );
        }
        if ( pe.m_escaped )
        {
            ++m_records.m_escapes;
            for ( size_t i = 0; i < m_models.m_policeModel.size() && i < dataShapes().size(); ++i )
                if ( m_models.m_policeModel[i] == m_police.m_model &&
                     std::find( m_records.m_escapedFrom.begin(), m_records.m_escapedFrom.end(),
                                dataShapes()[i].m_name ) == m_records.m_escapedFrom.end() )
                    m_records.m_escapedFrom.push_back( dataShapes()[i].m_name );
            m_score += 2500.0;
            popup( "ESCAPED", "+2500", Green, 1.0f, 2.4f );
            m_audio.play( SfxE::NEAR_MISS );
        }
        if ( pe.m_caught || pe.m_escaped ) checkAchievements();
    }
    {
        // Something to see: an airliner coming in, jets, balloons, a ship, an airship.
        SkyEvents ev;
        m_sky.update( h, track, m_car, !m_demo && m_state == StateE::RACE, ev );
        if ( ev.m_roar ) m_audio.play( SfxE::JET, 1.0f, ev.m_pan );
    }
    // The trains of a ground line: a soft rush of air as one comes by.
    if ( m_rail.update( h, track, m_car.m_s, m_car.m_speed ) && !m_demo )
        m_audio.play( SfxE::WHOOSH, 0.35f, m_rail.m_line.m_side );
    if ( m_rail.m_on ) m_models.needTrain( m_rail.m_train );   // wanted ahead; a wait only if that was too late
    {
        // A fast train on its viaduct beside the road: pass its nose before the stretch ends.
        TrainEvents ev;
        const bool  enabled = !m_two && !m_demo && !m_setup.m_race && m_mode != ModeE::CAREER && m_state == StateE::RACE && !m_timeUp &&
                              !m_finishedTrack && !m_car.m_spec.m_sled;
        m_train.update( h, track, m_car, enabled, ev );
        if ( m_train.active() ) m_models.needTrain( m_train.m_stretch.m_line );
        const std::string name = m_train.m_stretch.m_line >= 0
                                     ? trainLines()[static_cast<size_t>( m_train.m_stretch.m_line )].m_name
                                     : std::string();
        std::string       shown = name;
        std::replace( shown.begin(), shown.end(), '_', ' ' );
        if ( ev.m_start )
        {
            popup( shown + "!", "PASS ITS NOSE BEFORE THE VIADUCT ENDS", Cyan, 1.0f, 3.2f );
            m_audio.play( SfxE::HORN, 0.5f, m_train.m_stretch.m_side );
        }
        if ( ev.m_won )
        {
            const bool travel = m_mode == ModeE::TRAVEL;
            m_score += TrainBonus;
            if ( !travel ) m_timeLeft += 5.0f;
            ++m_records.m_trainWins;
            popup( format( "YOU BEAT THE %s", shown.c_str() ), travel ? format( "+%d", TrainBonus ) : format( "+%d  +5 SEC", TrainBonus ),
                   Green, 1.1f, 3.0f );
            m_audio.playOnBeat( SfxE::CHECKPOINT );
            checkAchievements();
        }
        if ( ev.m_lost ) popup( format( "THE %s WINS", shown.c_str() ), "", Red, 1.0f, 2.6f );
    }
    {
        // The local hero: a duel to the next checkpoint, with words in their language.
        HeroEvents ev;
        const bool enabled = !m_two && !m_demo && !m_setup.m_race && m_mode != ModeE::CAREER && m_state == StateE::RACE && !m_timeUp &&
                             !m_finishedTrack && !m_car.m_spec.m_sled &&
                             m_police.m_state != PoliceStateE::CHASE && m_thief.m_state == HeroStateE::NONE;
        m_hero.update( h, track, m_car, m_traffic, enabled, ev );
        const Phrases &words = phrasesOf( m_hero.m_country.empty() ? nullptr : m_hero.m_country.c_str() );
        const float    pan = clampf( ( m_hero.m_x - m_car.m_x ) / 6.0f, -1.0f, 1.0f );
        if ( ev.m_start )
        {
            popup( words.m_challenge, format( "%s, LOCAL HERO:  FIRST TO THE NEXT CHECKPOINT", m_hero.m_name.c_str() ), Accent, 1.0f,
                   3.4f );
            m_audio.play( SfxE::HORN, 0.9f, pan );
        }
        if ( ev.m_won )
        {
            const bool travel = m_mode == ModeE::TRAVEL;
            m_score += HeroBonus;
            if ( !travel ) m_timeLeft += 5.0f;
            ++m_records.m_heroWins;
            popup( words.m_grumble,
                   travel ? format( "YOU BEAT %s  +%d", m_hero.m_name.c_str(), HeroBonus )
                          : format( "YOU BEAT %s  +%d  +5 SEC", m_hero.m_name.c_str(), HeroBonus ),
                   Green, 1.1f, 3.2f );
            m_audio.playOnBeat( SfxE::CHECKPOINT );
            checkAchievements();
        }
        if ( ev.m_lost )
        {
            ++m_records.m_heroLosses;
            popup( words.m_taunt, format( "%s GOT THERE FIRST", m_hero.m_name.c_str() ), Red, 1.1f, 3.2f );
            m_audio.play( SfxE::HORN, 1.0f, pan );
        }
    }
    {
        // Hitchhikers: stop beside them, take them to the next place in time, and they thank you in their language.
        PassengerEvents pe;
        const bool enabled = !m_two && !m_demo && !m_setup.m_race && m_mode != ModeE::CAREER && m_state == StateE::RACE && !m_timeUp &&
                             !m_finishedTrack && !m_car.m_spec.m_sled;
        // (A fallen rider picks nobody up, however slowly the machine slides.)
        // (While the car is washed the clocks stand.)
        m_passenger.update( m_wash.m_busy ? 0.0f : h, track, m_car.m_s, m_car.m_x, m_car.fallen() ? 100.0f : m_car.m_speed,
                            enabled, pe );
        const char *from = m_passenger.m_from.empty() ? nullptr : m_passenger.m_from.c_str();
        const JobE  job = m_passenger.m_job;
        const char *to = biomeDef( m_passenger.m_to ).m_name;
        if ( pe.m_spotted )
        {
            static const char *const who[] = { "HITCHHIKER AHEAD", "COURIER AHEAD", "PARAMEDIC AHEAD", "POLICE OFFICER AHEAD" };
            popup( who[static_cast<int>( job ) % 4],
                   m_passenger.m_side < 0.0f ? "STOP BESIDE THEM ON THE LEFT" : "STOP BESIDE THEM ON THE RIGHT", Pink, 0.85f,
                   3.0f );
            m_audio.play( SfxE::SELECT );
        }
        if ( pe.m_pickedUp )
        {
            if ( job == JobE::FRAGILE )
                popup( "FRAGILE!", format( "A PARCEL FOR %s: HIT NOTHING ON THE WAY", lang::text( to ? to : "" ).c_str() ),
                       Accent, 1.0f, 3.2f );
            else if ( job == JobE::ORGAN )
                popup( "URGENT!", format( "AN ORGAN FOR THE HOSPITAL IN %s", lang::text( to ? to : "" ).c_str() ), Red, 1.0f, 3.2f );
            else
                popup( std::string( helloIn( from ) ) + "!", format( "TO %s", lang::text( placeName( m_passenger.m_to ) ).c_str() ), Accent, 1.0f,
                       3.2f );
            m_audio.play( SfxE::SELECT );
        }
        if ( pe.m_thief )
        {
            m_thief.startThief( track, m_car, m_passenger.m_destS );
            popup( "STOP THAT CAR!", "CATCH THE THIEF BEFORE THE NEXT CHECKPOINT", Red, 1.0f, 3.2f );
            m_audio.play( SfxE::WARNING );
        }
        if ( pe.m_delivered )
        {
            const bool travel = m_mode == ModeE::TRAVEL;
            const int  base = job == JobE::ORGAN ? 5000 : job == JobE::FRAGILE ? 4000 : 3000;
            const int  points = base + static_cast<int>( m_passenger.m_timeLeft ) * 20;
            m_score += points;
            if ( !travel ) m_timeLeft += 5.0f;
            ++m_delivered;
            const std::string title = job == JobE::ORGAN     ? std::string( "IN TIME!" )
                                      : job == JobE::FRAGILE ? std::string( "DELIVERED IN ONE PIECE" )
                                                             : std::string( thanksIn( from ) ) + "!";
            popup( title, travel ? format( "+%d", points ) : format( "+%d  +5 SEC", points ), Green, 1.1f, 3.2f );
            m_audio.playOnBeat( SfxE::CHECKPOINT );
        }
        if ( pe.m_late )
        {
            popup( "TOO LATE",
                   job == JobE::HITCHHIKER ? "YOUR PASSENGER GAVE UP"
                   : job == JobE::ORGAN    ? "THE HOSPITAL HAD TO WAIT"
                                           : "THE PARCEL WAS NOT THERE IN TIME",
                   Red, 0.9f, 2.6f );
            m_audio.play( SfxE::WARNING );
        }
        if ( pe.m_delivered )
        {
            if ( job == JobE::HITCHHIKER )
            {
                ++m_records.m_delivered;
                giveSouvenir( from, track.seed() * 3571 + static_cast<uint64_t>( m_passenger.m_lastStage ), false );
                if ( from && std::find( m_records.m_hitchFrom.begin(), m_records.m_hitchFrom.end(), from ) ==
                                 m_records.m_hitchFrom.end() )
                    m_records.m_hitchFrom.push_back( from );
            }
            else
            {
                ++m_records.m_jobs;
            }
            checkAchievements();
        }
    }
    if ( !m_two ) updateTraces( h );
    {
        // The thief of a police officer's job: stay close beside or behind it for a moment to catch it.
        HeroEvents ev;
        m_thief.update( h, track, m_car, m_traffic, false, ev );
        if ( ev.m_won )
        {
            const bool travel = m_mode == ModeE::TRAVEL;
            m_score += 5000;
            if ( !travel ) m_timeLeft += 5.0f;
            ++m_records.m_jobs;
            popup( "CAUGHT THE THIEF", travel ? std::string( "+5000" ) : std::string( "+5000  +5 SEC" ), Green, 1.1f,
                   3.0f );
            m_audio.playOnBeat( SfxE::CHECKPOINT );
            checkAchievements();
        }
        if ( ev.m_lost ) popup( "THE THIEF GOT AWAY", "", Red, 1.0f, 2.6f );
    }
    const bool racing = m_setup.m_race && !m_demo;
    // (The league's rivals slip where the player does.)
    if ( racing && m_mode == ModeE::LEAGUE ) m_race.m_cond.m_grip = m_car.m_weatherGrip;
    if ( racing )
        m_race.update( h, m_raceTime, track, m_car, m_raceEv, m_state == StateE::RACE, m_two ? &m_two->m_car : nullptr,
                       m_two ? &m_two->m_raceEv : nullptr );
}

void Game::carSolids( float h )
{
    Track &track = *m_track;

    // Solid things beside the road.
    const double height = m_car.m_y - track.surfaceHeight( m_car.m_s, m_car.m_x );
    if ( m_car.m_crashTimer <= 0.0f && m_car.m_grace <= 0.0f && height < 1.5 )
    {
        m_colliders.clear();
        m_world.collidersNear( m_car.m_s, 10.0, m_colliders );
        for ( const Collider *c : m_colliders )
        {
            const double ds = m_car.m_s - c->m_s;
            const float  dx = m_car.m_x - c->m_x;
            const float  rl = m_car.m_spec.m_length * 0.5f + c->m_radius * 0.8f;
            const float  rw = m_car.m_spec.m_width * 0.5f + c->m_radius * 0.8f;
            if ( std::abs( ds ) < rl && std::abs( dx ) < rw && c->m_glance && rw - std::abs( dx ) < 0.4f )
            {
                // A parked car, a hedge, a garden wall, a bank of snow met from the side (the car is only just in it):
                // the car slides along it as along a rail, on the side it came from. Driven straight into (deep in it
                // at once), it is a crash like any other.
                const float away = dx < 0.0f ? -1.0f : 1.0f;
                const float into = -( m_car.m_vx - m_car.m_drift ) * away;
                m_car.m_x = c->m_x + away * rw;
                if ( into > 0.0f ) m_car.m_vx = m_car.m_drift + away * into * 0.35f;
                if ( !m_wasScraping && into > 3.0f )
                {
                    m_crash = std::max( m_crash, std::min( 1.0f, into / 15.0f ) * 0.6f );
                    m_car.m_speed *= 0.95f;
                }
                m_car.m_speed *= std::exp( -0.35f * h );
                m_scraping = true;
                m_scrapeSide = -away;
                continue;
            }
            if ( std::abs( ds ) < rl && std::abs( dx ) < rw && c->m_soft )
            {
                // Straight through a hedge or a garden fence: it gives way, and takes speed.
                m_car.m_speed *= std::exp( -2.5f * h );
                m_car.m_shake = std::max( m_car.m_shake, 0.5f );
                continue;
            }
            if ( std::abs( ds ) < rl && std::abs( dx ) < rw )
            {
                const float toRoad = c->m_x > 0.0f ? -1.0f : 1.0f;
                m_car.crash( tuning().m_crashKeep, c->m_x + toRoad * ( rw + 0.3f ) - m_car.m_x );
                m_crash = std::max( m_crash, clampf( m_car.m_speed / 12.0f, 0.3f, 1.0f ) );
                if ( m_bench.m_on )
                {
                    ++m_bench.m_crashes;
                    benchNote( "roadside" );
                }
                break;
            }
        }
    }

    // Guard rails.
    const Segment   &seg = track.segment( static_cast<long>( m_car.m_s / SegmentLength ) );
    const TrackFrame f = track.frameAt( m_car.m_s );
    if ( seg.m_wide > 0.0f && seg.m_median == MedianE::NONE )
    {
        // The road widens to two carriageways: gently over to its own before the barrier begins.
        const float side = static_cast<float>( seg.m_ownSide );
        const float from = lerpf( -seg.m_halfWidth, seg.m_medianHalf + m_car.m_spec.m_width * 0.5f, seg.m_wide );
        if ( m_car.m_x * side < from ) m_car.m_x = side * std::min( from, m_car.m_x * side + 3.5f * h );
    }
    if ( ( seg.m_flags & SEG_MEDIAN ) || seg.m_median != MedianE::NONE )
    {
        // The barrier between two carriageways keeps the car on its own; a fork's, on the one it took.
        const Fork  fork = track.fork( seg.m_stage );
        const float side = seg.m_median != MedianE::NONE ? static_cast<float>( seg.m_ownSide )
                           : fork.m_chosen != 0          ? static_cast<float>( fork.m_chosen )
                                                         : ( m_car.m_x < 0.0f ? -1.0f : 1.0f );
        const float wall = seg.medianClear( m_car.m_spec.m_width * 0.5f );
        if ( m_car.m_x * side < wall )
        {
            const float into = -( m_car.m_vx - m_car.m_drift ) * side;
            m_car.m_x = side * wall;
            if ( into > 0.0f ) m_car.m_vx = m_car.m_drift + side * into * 0.35f;
            if ( !m_wasScraping && into > 3.0f )
            {
                m_crash = std::max( m_crash, std::min( 1.0f, into / 15.0f ) * 0.6f );
                m_car.m_speed *= 0.95f;
            }
            m_car.m_speed *= std::exp( -0.35f * h );
            m_scraping = true;
            m_scrapeSide = -side;
        }
    }
    const float railX = f.m_halfWidth + RumbleWidth + 0.45f - m_car.m_spec.m_width * 0.5f;
    for ( float side : { -1.0f, 1.0f } )
    {
        if ( !( seg.m_flags & ( side < 0 ? SEG_RAIL_L : SEG_RAIL_R ) ) || m_car.m_x * side <= railX ) continue;
        const float into = ( m_car.m_vx - m_car.m_drift ) * side;
        m_car.m_x = side * railX;
        if ( into > 0.0f ) m_car.m_vx = m_car.m_drift - side * into * 0.35f;
        if ( !m_wasScraping && into > 3.0f )
        {
            m_crash = std::max( m_crash, std::min( 1.0f, into / 15.0f ) * 0.6f );
            m_car.m_speed *= 0.95f;
        }
        m_car.m_speed *= std::exp( -0.35f * h );
        m_scraping = true;
        m_scrapeSide = side;
    }

}

void Game::finishStep( float h )
{
    const bool racing = m_setup.m_race && !m_demo;
    if ( m_state != StateE::RACE || m_demo ) return;
    if ( m_two )
    {
        twoRules( h );
        return;
    }
    m_raceTime += h;
    if ( !m_finished && !m_finishedTrack ) m_ghost.record( m_raceTime, m_car );
    m_topSpeed = std::max( m_topSpeed, m_car.m_speed );
    if ( racing )
    {
        if ( !m_finished && m_race.m_finishS > 0.0 && m_car.m_s >= m_race.m_finishS ) crossFinish();
        if ( m_finished ) m_finishedFor += h;
        return;
    }
    timeAttackRules( h );
}

void Game::timeAttackRules( float h )
{
    const Track &track = *m_track;
    if ( m_finishedTrack )
    {
        m_finishedFor += h;
        return;
    }
    const double length = m_setup.m_params.m_length;
    // A journey ends where its goal's stage begins, whichever way the forks led there.
    bool arrived = false;
    if ( m_mode == ModeE::RALLY && m_journey >= 0 && m_journey < static_cast<int>( journeys().size() ) )
    {
        const int st = m_track->stageAt( m_car.m_s );
        arrived = track.stageBiome( st ) == journeys()[static_cast<size_t>( m_journey )].m_to &&
                  m_car.m_s - m_track->stageStart( st ) > 200.0;
    }
    if ( ( length > 0.0 && m_car.m_s >= length ) || arrived )
    {
        m_finishedTrack = true;
        m_finishedFor = 0.0f;
        m_score += static_cast<double>( m_timeLeft ) * 100.0;
        m_car.m_coasting = true;
        if ( m_mode == ModeE::CAREER )
            careerArrive();
        else if ( m_mode == ModeE::RALLY )
            popup( "FINISH", clockText( m_raceTime ), Gold, 1.4f, 3.5f );
        else
            popup( "FINISH", format( "%.1f SEC LEFT  +%d", m_timeLeft, static_cast<int>( m_timeLeft * 100.0f ) ), Gold,
                   1.4f, 3.5f );
        m_audio.playOnBeat( SfxE::CHECKPOINT );
        return;
    }
    if ( !m_timeUp && m_mode != ModeE::RALLY && m_mode != ModeE::TRAVEL && m_mode != ModeE::CAREER )
    {
        if ( !m_traffic.m_standing && !m_wash.m_busy ) m_timeLeft -= h;   // riding with a club the clock stands
        if ( m_timeLeft <= 0.0f )
        {
            m_timeLeft = 0.0f;
            m_timeUp = true;
            m_car.m_coasting = true;
            popup( "TIME UP", "", Red, 1.5f, 4.0f );
            m_audio.play( SfxE::GAMEOVER );
        }
    }
    else
    {
        m_timeUpFor += h;
    }
    std::string bonusText;
    while ( m_car.m_s >= m_nextCheckpoint )
    {
        ++m_checkpoints;
        if ( !m_timeUp && m_mode != ModeE::TRAVEL && m_mode != ModeE::CAREER )
        {
            const float bonus =
                stageTimeFactor( m_car.m_spec ) *
                ( checkpointBonus( m_checkpoints ) +
                  bendTime( *m_track, m_nextCheckpoint, m_nextCheckpoint + CheckpointSpacing, m_checkpoints ) );
            m_timeLeft += bonus;
            m_score += 1000.0;
            bonusText = format( "+%.1f SEC", bonus );
            m_audio.playOnBeat( SfxE::CHECKPOINT );
        }
        m_nextCheckpoint += CheckpointSpacing;
    }
    const int stage = m_track->stageAt( m_car.m_s );
    if ( stage > m_stage )   // only forwards: backing over a border in reverse is no new stage
    {
        m_stage = stage;
        m_models.nextStage();   // what the places behind used goes
        m_dropRound = m_world.rounds();
        // A legendary road driven from end to end: its time against the best.
        if ( m_legendStage == stage - 1 && !m_demo )
        {
            const BiomeE       was = track.stageBiome( stage - 1 );
            const std::string &id = biomeKey( was );
            const float        t = m_raceTime - m_legendStart;
            auto               it = std::find_if( m_records.m_legendBest.begin(), m_records.m_legendBest.end(),
                                                  [&]( const auto &p ) { return p.first == id; } );
            const bool         best = it == m_records.m_legendBest.end() || t < it->second;
            const double       before = it == m_records.m_legendBest.end() ? 0.0 : it->second;
            if ( best && it == m_records.m_legendBest.end() )
                m_records.m_legendBest.emplace_back( id, t );
            else if ( best )
                it->second = t;
            auto clock = []( double s )
            { return format( "%d:%04.1f", static_cast<int>( s / 60.0 ), std::fmod( s, 60.0 ) ); };
            popup(
                placeName( was ) + "   " + clock( t ),
                best ? ( before > 0.0 ? format( "NEW BEST, WAS %s", clock( before ).c_str() ) : std::string( "YOUR FIRST TIME OVER IT" ) )
                     : format( "BEST %s", clock( before ).c_str() ),
                Gold, 0.9f, 4.0f, true );
            checkAchievements();
        }
        m_legendStage = -1;
        if ( stage > 0 && track.stageBiome( stage ) != track.stageBiome( stage - 1 ) )
            m_guideCard.arrive( track.stageBiome( stage ) );
        const BiomeDef &place = biomeDef( track.stageBiome( stage ) );
        if ( place.m_legend )
        {
            m_legendStage = stage;
            m_legendStart = m_raceTime;
        }
        // On the random tour, how far the round has come (the new country counted).
        std::string round;
        if ( m_setup.m_params.m_randomTour && place.m_country )
        {
            const auto  &done = m_records.m_randomCountries;
            const size_t have = done.size() % static_cast<size_t>( countryCount() ) +
                                ( std::find( done.begin(), done.end(), place.m_country ) == done.end() ? 1 : 0 );
            round = format( "   %d / %d COUNTRIES", static_cast<int>( have ), countryCount() );
        }
        popup( format( place.m_legend ? "STAGE %d   LEGENDARY ROAD" : "STAGE %d", stage + 1 ) + round +
                   ( bonusText.empty() ? std::string() : "   " + bonusText ),
               placeName( track.stageBiome( stage ) ) +
                   ( place.m_legend ? std::string( "  -  " ) + place.m_legend : std::string() ),
               place.m_legend ? Gold : Accent, 1.0f, place.m_legend ? 4.5f : 3.0f );
        bonusText.clear();
        plannedStage( stage );
        // A new region or country: the radio's jingle, and where it plays from.
        const BiomeDef &now = biomeDef( track.stageBiome( stage ) );
        const BiomeDef &was = biomeDef( track.stageBiome( std::max( 0, stage - 1 ) ) );
        auto            differ = []( const char *a, const char *b )
        { return ( a == nullptr ) != ( b == nullptr ) || ( a && b && std::strcmp( a, b ) != 0 ); };
        if ( stage > 0 && shownCountry( now ) && !m_demo &&
             ( differ( now.m_country, was.m_country ) || differ( now.m_region, was.m_region ) ) )
        {
            const int station = m_playingStation;
            m_audio.play( SfxE::JINGLE, 0.8f + 0.1f * static_cast<float>( std::max( 0, station ) % 4 ) );
            m_nowTimer = 0.0f;
            m_nowPlaying = lang::text( "LIVE FROM" ) + " " +
                           ( now.m_region ? now.m_region
                             : now.m_name ? now.m_name
                                          : "" ) +
                           ",  " + now.m_country;
        }
        const int fest = festivalAt( track.stageBiome( stage ), seasonClock().dateAt( m_car.m_s ) );
        if ( fest >= 0 )
            popup( festivals()[static_cast<size_t>( fest )].m_name, festivals()[static_cast<size_t>( fest )].m_what,
                   Gold, 0.9f, 3.4f, true );
        if ( !m_demo )
        {
            // The awards that count by the stage: the festivals been at, the random tour, the totals.
            if ( fest >= 0 )
            {
                const std::string &name = festivals()[static_cast<size_t>( fest )].m_name;
                if ( std::find( m_records.m_festivals.begin(), m_records.m_festivals.end(), name ) ==
                     m_records.m_festivals.end() )
                    m_records.m_festivals.push_back( name );
            }
            if ( m_setup.m_params.m_biome == SceneryWorld && m_setup.m_params.m_randomTour ) ++m_records.m_randomStages;
            checkAchievements();
        }
        m_audio.playOnBeat( SfxE::STAGE );
    }
    if ( !bonusText.empty() ) popup( "CHECKPOINT", bonusText, Green, 1.0f, 2.2f );
    {
        // A speed camera: too fast past it, it flashes and costs time. A toll plaza: just passed.
        const double before = m_lastS;
        double       cs = 0.0, ts = 0.0;
        int          limit = 0;
        bool         mph = false;
        if ( !m_demo && stageCamera( track, stage, cs, limit, mph ) && before < cs && m_car.m_s >= cs )
        {
            const float allowed = static_cast<float>( limit ) * ( mph ? 0.44704f : 1.0f / 3.6f ) * 1.1f;
            if ( m_car.m_speed > allowed && !m_timeUp )
            {
                m_flash = 1.0f;
                const bool travel = m_mode == ModeE::TRAVEL, job = m_mode == ModeE::CAREER;
                if ( job )
                    m_cp.m_c.m_repairs += 30;   // a fine, off the pay
                else if ( travel )
                    m_score = std::max( 0.0, m_score - 200.0 );
                else
                    m_timeLeft = std::max( 0.0f, m_timeLeft - 2.0f );
                popup( "SPEED CAMERA",
                       format( job ? "-30 CR   %d %s" : travel ? "-200   %d %s" : "-2 SEC   %d %s",
                               static_cast<int>( m_car.m_speed * ( mph ? 2.23694f : 3.6f ) ), mph ? "MPH" : "KM/H" ),
                       Red, 1.0f, 2.6f );
                m_audio.play( SfxE::WARNING );
            }
        }
        if ( !m_demo && stageToll( track, stage, ts ) && before < ts && m_car.m_s >= ts )
        {
            popup( "TOLL", "", Accent, 0.8f, 1.6f, true );
            m_audio.play( SfxE::TICK );
        }
    }
    {
        // A ferry or a car train: aboard, the crossing begins.
        const Crossing xc = track.crossingAt( m_car.m_s );
        if ( xc.m_type != CrossingE::NONE && ( m_state == StateE::RACE || m_demo ) && m_car.m_s >= xc.m_board + 14.0 &&
             m_car.m_s < xc.m_land - xc.m_length )
        {
            startCrossing( xc );
            return;
        }
    }
    {
        // A fork of the world tour: the carriageway the car is on where the barrier begins decides the way on.
        const Fork fork = track.fork( stage );
        if ( fork.m_exists && fork.m_chosen == 0 && m_car.m_s >= fork.m_at )
        {
            const int side = m_car.m_x < 0.0f ? -1 : 1;
            m_track->choose( stage, side );
            std::string nameL, nameR;
            forkNames( fork.m_left, fork.m_right, track.stageBiome( stage ), nameL, nameR );
            popup( "NEXT", placeName( side < 0 ? fork.m_left : fork.m_right ), Accent, 0.9f, 2.6f );
            if ( m_mode == ModeE::RALLY && m_journey >= 0 && m_journey < static_cast<int>( journeys().size() ) )
            {
                const Journey &j = journeys()[static_cast<size_t>( m_journey )];
                const int      left = routeStagesFrom( side < 0 ? fork.m_leftPos : fork.m_rightPos, j.m_to );
                if ( left > 0 )
                    popup( format( "%d %s TO %s", left, lang::text( left == 1 ? "STAGE" : "STAGES" ).c_str(),
                                   lang::text( biomeDef( j.m_to ).m_name ).c_str() ), "",
                           Gold, 0.7f, 3.0f, true );
            }
        }
    }
    const double ds = m_car.m_s - m_lastS;
    m_lastS = m_car.m_s;
    const float sn = m_car.m_speed / m_car.m_spec.m_topSpeed;
    if ( !m_timeUp ) m_score += ds * ( 0.5 + 1.5 * static_cast<double>( sn * sn ) ) * m_combo;
    m_comboTimer -= h;
    if ( m_comboTimer <= 0.0f ) m_combo = 1;
}

CarInput Game::autopilot( bool assist ) const
{
    const Track   &track = *m_track;
    const Segment &seg = track.segment( static_cast<long>( m_car.m_s / SegmentLength ) );
    const int      lanes = seg.m_lanes;
    const int      current = seg.laneAt( m_car.m_x );
    // On a road of two directions the other half belongs to what comes the other way: out there only to overtake, and
    // only with room for it. One lane each way, there is no going around what is slower, so the traffic counts from
    // further off.
    // A carriageway of its own is a road of one direction.
    int         oncFirst = 0, oncLast = -1;
    const int   onc = seg.divided() ? 0 : m_traffic.oncomingLanes( track, seg, oncFirst, oncLast );
    int         ownFirst = 0, ownLast = 0;
    seg.ownCarriage( ownFirst, ownLast );
    auto        theirs = [&]( int lane ) { return lane >= oncFirst && lane <= oncLast; };
    const float reach = onc > 0 ? 90.0f + 2.0f * m_car.m_speed : 90.0f;
    // How long a pass takes: past whatever is slower ahead in the car's half, one close behind the other, and back in.
    float passTime = 0.0f, passSpeed = m_car.m_speed;
    if ( onc > 0 )
    {
        std::vector<std::pair<double, float>> ahead;   // how far, how fast
        for ( const TrafficCar &c : m_traffic.m_cars )
        {
            if ( c.m_blind ) continue;
            const double gap = c.m_s - m_car.m_s;
            if ( c.m_oncoming || c.m_swim || gap < -6.0 || gap > reach + 200.0 ) continue;
            if ( !theirs( seg.laneAt( c.m_x ) ) ) ahead.emplace_back( gap, c.m_speed );
        }
        std::sort( ahead.begin(), ahead.end() );
        double end = 0.0;
        float  slow = m_car.m_speed;
        for ( const auto &a : ahead )
        {
            if ( a.first > ( end > 0.0 ? end + 40.0 : static_cast<double>( reach ) ) ) break;
            end = std::max( end, a.first );
            slow = std::min( slow, a.second );
        }
        passSpeed = std::max( m_car.m_speed, slow + 22.0f );
        passTime = clampf( static_cast<float>( end + 16.0 ) / std::max( 8.0f, 0.7f * ( passSpeed - slow ) ) + 2.0f,
                           2.5f, 10.0f );
    }
    // A solid line down the middle over the way a pass would take: it stays in its half.
    bool solid = false;
    if ( onc > 0 )
    {
        const double way = std::clamp( static_cast<double>( passTime * passSpeed ), 60.0, 300.0 );
        for ( double d = 0.0; d <= way && !solid; d += 10.0 )
            solid = track.noPassing( static_cast<long>( ( m_car.m_s + d ) / SegmentLength ) );
    }

    // Pick the lane with the most room ahead; at a fork, one carriageway (the seed's pick, or the one taken).
    int   best = current;
    float bestCost = 1e9f;
    int   forkSide = 0;
    if ( seg.m_flags & SEG_FORK )
    {
        const Fork fork = track.fork( seg.m_stage );
        forkSide = fork.m_chosen != 0                                                     ? fork.m_chosen
                   : ( hash64( m_seed * 31 + static_cast<uint64_t>( seg.m_stage ) ) & 1 ) ? 1
                                                                                          : -1;
        if ( fork.m_chosen == 0 && m_car.m_s > fork.m_at - 150.0 ) forkSide = m_car.m_x < 0.0f ? -1 : 1;
    }
    // Where it likes to drive: the middle of its carriageway, or, with two lanes of its own beside one for what comes
    // the other way, the outer of them (the inner one is for overtaking).
    const bool  spare = onc > 0 && lanes >= 3;
    const float home = spare ? static_cast<float>( oncFirst == 0 ? lanes - 1 : 0 )
                             : static_cast<float>( ownFirst + ownLast ) * 0.5f;
    const float homePull = spare ? 8.0f : 1.0f;
    for ( int lane = ownFirst; lane <= ownLast; ++lane )
    {
        float cost = std::abs( static_cast<float>( lane - current ) ) * 6.0f +
                     std::abs( static_cast<float>( lane ) - home ) * homePull;
        if ( forkSide != 0 && lanes >= 2 && ( lane * 2 < lanes ) != ( forkSide < 0 ) ) cost += 400.0f;
        for ( long i = 0; i < 30; ++i )
            if ( track.segment( static_cast<long>( m_car.m_s / SegmentLength ) + i ).m_blockedLanes & ( 1u << lane ) )
                cost += 200.0f;
        // Not over a solid line (only round roadworks that close the car's own lanes).
        if ( onc > 0 && theirs( lane ) ) cost += solid && !theirs( current ) ? 4000.0f : 30.0f;
        for ( const TrafficCar &c : m_traffic.m_cars )
        {
            if ( c.m_blind ) continue;
            const double gap = c.m_s - m_car.m_s;
            if ( c.m_swim ) continue;
            if ( c.m_oncoming )
            {
                // Coming at the car: its whole half is in the way (it may change lanes there) if it is here before the
                // pass is done, or, with the car out there already, before it is back in its own half.
                const bool  out = theirs( current );
                const float closing = ( out ? std::max( m_car.m_speed, 30.0f ) : passSpeed ) + c.m_speed;
                if ( theirs( lane ) && gap > -8.0 && gap < static_cast<double>( closing * ( out ? 2.8f : passTime ) ) )
                    cost += 1000.0f;
                // An overtaker out in the car's half: its lane is taken too until it is back.
                if ( !theirs( lane ) && seg.laneAt( c.m_x ) == lane && gap > -8.0 &&
                     gap < static_cast<double>( ( std::max( m_car.m_speed, 30.0f ) + c.m_speed ) * 3.5f ) )
                    cost += 1000.0f;
                continue;
            }
            const int in = seg.laneAt( c.m_x );
            if ( lane != current && ( in - current ) * ( in - lane ) <= 0 && in != current )
            {
                // On the way over: a car beside the car, or close ahead and slower, or close behind and faster,
                // takes the slot it would move into.
                const double body = 0.5 * static_cast<double>( c.m_length + m_car.m_spec.m_length ) + 2.0;
                const double slower = std::max( 0.0f, m_car.m_speed - c.m_speed ),
                             faster = std::max( 0.0f, c.m_speed - m_car.m_speed );
                if ( gap > -body - 1.2 * faster && gap < body + 4.0 + 1.0 * slower ) cost += 500.0f;
            }
            if ( in != lane || gap < -6.0 || gap > reach ) continue;
            cost += 120.0f * static_cast<float>( 1.0 - gap / ( reach + 10.0 ) );
        }
        for ( const Rival &r : m_race.m_rivals )
        {
            const double gap = r.m_s - m_car.m_s;
            if ( gap < -6.0 || gap > 60.0 || r.m_speed > m_car.m_speed + 2.0f ) continue;
            if ( seg.laneAt( r.m_x ) == lane )
                cost += 90.0f * static_cast<float>( 1.0 - gap / 70.0 );
        }
        if ( cost < bestCost )
        {
            bestCost = cost;
            best = lane;
        }
    }
    float targetX = seg.laneX( best );
    if ( onc > 0 && !theirs( best ) )
    {
        // Back from the other half with something still alongside, or ahead and too close to brake behind it:
        // beside it, towards the middle of the road, until it is past (the traffic makes room at its edges).
        const float ownSide = oncFirst == 0 ? 1.0f : -1.0f;
        for ( const TrafficCar &c : m_traffic.m_cars )
        {
            if ( c.m_blind ) continue;
            if ( c.m_oncoming || c.m_swim || ( m_car.m_x - c.m_x ) * ownSide >= 0.0f ) continue;
            const double gap = c.m_s - m_car.m_s, body = ( c.m_length + m_car.m_spec.m_length ) * 0.5 + 3.0;
            const double rel = std::max( 0.0f, m_car.m_speed - c.m_speed );
            if ( gap < -body || gap > body + rel * rel / 24.0 + 0.3 * rel ) continue;
            const float beside = c.m_x - ownSide * ( ( c.m_width + m_car.m_spec.m_width ) * 0.5f + 0.45f );
            targetX = ownSide > 0.0f ? std::min( targetX, beside ) : std::max( targetX, beside );
        }
    }

    // An overtaker coming at the car in its own half: to the edge, out of its way, and slower (below).
    bool overtaker = false;
    if ( onc > 0 )
    {
        const float ownSide = oncFirst == 0 ? 1.0f : -1.0f;
        for ( const TrafficCar &c : m_traffic.m_cars )
        {
            if ( c.m_blind ) continue;
            const double ahead = c.m_s - m_car.m_s;
            if ( !c.m_oncoming || theirs( seg.laneAt( c.m_x ) ) || ahead < 0.0 ) continue;
            if ( ahead > 4.0 * static_cast<double>( std::max( 0.0f, m_car.m_speed ) + c.m_speed ) ) continue;
            const float line = assist ? m_car.m_x : targetX;   // with the assists the hands steer
            if ( std::abs( c.m_x - line ) > 0.5f * ( c.m_width + m_car.m_spec.m_width ) + 0.6f ) continue;
            overtaker = true;
            targetX = ownSide * ( seg.m_halfWidth - 0.5f * m_car.m_spec.m_width - 0.3f );
        }
    }

    // Brake for the bends ahead.
    const float grip = m_car.m_spec.m_grip * m_car.m_wetGrip;
    float       maxK = 0.0f;
    const float look = 40.0f + m_car.m_speed * 2.6f;
    for ( float d = 0.0f; d < look; d += SegmentLength )
        maxK = std::max( maxK,
                         std::abs( track.segment( static_cast<long>( ( m_car.m_s + d ) / SegmentLength ) ).m_curve ) );
    const float limit = steerLimit( std::max( m_car.m_speed, 25.0f ), m_car.m_spec.m_topSpeed ) * grip * 0.8f;
    const float vMax = std::max( 15.0f, std::sqrt( limit / ( tuning().m_centrifugal * maxK + 1e-6f ) ) );

    // Follow a car that blocks the lane until there is room to pass.
    float follow = 1e9f;
    for ( const TrafficCar &c : m_traffic.m_cars )
    {
        if ( c.m_blind ) continue;
        const double gap = c.m_s - m_car.m_s - ( c.m_length + m_car.m_spec.m_length ) * 0.5;
        if ( c.m_oncoming ) continue;   // steering keeps out of its way
        const float dx = std::abs( c.m_x - m_car.m_x );
        const float tx = std::abs( c.m_x - targetX );
        // With one lane each way: in time behind what stays in the lane the car keeps to.
        if ( onc > 0 && gap >= 0.0 && !c.m_swim && tx < 1.5f )
            follow = std::min( follow, std::sqrt( c.m_speed * c.m_speed +
                                                  20.0f * std::max( 0.0f, static_cast<float>( gap ) - 6.0f ) ) );
        // And before animals in the road or on their way into it: there is no going round a herd that takes both
        // lanes, so the car slows to pass behind them (not for one that walks away from its line, clear of it).
        // The assists brake for them on any road: the hands on the wheel may not go round them.
        if ( ( onc > 0 || assist ) && c.m_animal && !c.m_swim && gap >= 0.0 &&
             std::abs( c.m_x ) < seg.m_halfWidth + 5.0f )
        {
            const float toCar = m_car.m_x - c.m_x;
            const bool  away = c.m_vx * toCar < 0.0f &&
                              std::abs( toCar ) > ( c.m_width + m_car.m_spec.m_width ) * 0.5f + 0.6f;
            if ( !away )
                follow = std::min( follow, std::sqrt( 20.0f * std::max( 0.0f, static_cast<float>( gap ) - 8.0f ) ) );
        }
        if ( gap < 0.0 || gap > 25.0 + m_car.m_speed * 1.2 || c.m_swim ) continue;
        if ( dx < ( c.m_width + m_car.m_spec.m_width ) * 0.6f || tx < 1.5f )
            follow = std::min( follow, c.m_speed + static_cast<float>( gap ) * 0.35f - 3.0f );
    }
    {
        // People crossing the road ahead: the hands on the wheel may not go round them either.
        const double gap = m_pedestrians.onRoadAhead( m_car.m_s, m_car.m_x, 30.0 + 1.8 * m_car.m_speed ) -
                           static_cast<double>( m_car.m_spec.m_length ) * 0.5;
        if ( gap < 1.0e8 )
            follow = std::min( follow, std::sqrt( 20.0f * std::max( 0.0f, static_cast<float>( gap ) - 8.0f ) ) );
    }
    for ( const Rival &r : m_race.m_rivals )
    {
        const double gap = r.m_s - m_car.m_s - m_car.m_spec.m_length;
        if ( gap < 0.0 || gap > 15.0 + m_car.m_speed * 0.8 ) continue;
        if ( std::abs( r.m_x - m_car.m_x ) < 2.0f || std::abs( r.m_x - targetX ) < 1.5f )
            follow = std::min( follow, r.m_speed + static_cast<float>( gap ) * 0.4f - 1.0f );
    }
    if ( overtaker ) follow = std::min( follow, 18.0f );
    // Testing a ride in a pack: its lane and its pace, neither braking for the machine ahead nor going past it.
    const float pace = assist ? 0.0f : m_traffic.ridePace();
    if ( pace > 0.0f ) targetX = seg.laneX( current );
    const float want = std::min( vMax, pace > 0.0f ? pace : std::max( 0.0f, follow ) );

    CarInput in;
    in.m_throttle = m_car.m_speed < want ? 1.0f : 0.0f;
    in.m_brake = m_car.m_speed > want + 3.0f ? std::min( 1.0f, ( m_car.m_speed - want ) / 10.0f ) : 0.0f;
    const float steerMax = std::max( 1.0f, steerLimit( m_car.m_speed, m_car.m_spec.m_topSpeed ) * grip );
    const float feed = m_car.m_drift / steerMax;
    in.m_steer = clampf( feed + ( targetX - m_car.m_x ) * 0.22f - ( m_car.m_vx - m_car.m_drift ) * 0.04f, -1.0f, 1.0f );
    in.m_boost = pace <= 0.0f && maxK < 0.0015f && m_car.m_boostTank > 0.35f && m_car.m_speed > 45.0f;
    // Testing a collision: once it has happened the car stops, so that one sees what follows.
    if ( !assist && m_crashTest &&
         ( !m_traffic.m_riders.empty() ||
           std::any_of( m_traffic.m_cars.begin(), m_traffic.m_cars.end(),
                        []( const TrafficCar &c ) { return c.m_state != WreckE::DRIVES; } ) ) )
    {
        in.m_throttle = 0.0f;
        in.m_boost = false;
        in.m_brake = m_car.m_speed > 2.0f ? 1.0f : 0.0f;
    }
    return in;
}

void Game::sparks( const Vec3d &at, int count, float speed )
{
    Rng             &r = m_particles.m_rng;
    const TrackFrame f = m_track->frameAt( m_car.m_s );
    for ( int i = 0; i < count; ++i )
    {
        Particle p;
        p.m_pos = at;
        p.m_vel = Vector3Add( Vector3Scale( f.m_forward, m_car.m_speed * r.range( 0.3f, 0.9f ) ),
                              Vector3{ r.range( -speed, speed ), r.range( 1.0f, speed ), r.range( -speed, speed ) } );
        p.m_maxLife = r.range( 0.25f, 0.6f );
        p.m_size = r.range( 0.03f, 0.06f );
        p.m_color = Color{ 255, static_cast<unsigned char>( r.rangeInt( 140, 220 ) ), 60, 255 };
        p.m_glow = 3.0f;
        p.m_gravity = 9.8f;
        p.m_drag = 0.8f;
        p.m_streak = true;
        m_particles.emit( p );
    }
}

void Game::crashEffects( const CrashEvent &e )
{
    const Vec3d at = m_track->pointAt( e.m_s, e.m_x, 0.5f );
    if ( e.m_kind != CrashKindE::ANIMAL )
        sparks( at, std::min( 24, 4 + static_cast<int>( e.m_strength * 2.0f ) ), 2.0f + std::min( 6.0f, e.m_strength * 0.5f ) );
    // A short low puff: small and thin, so that it hides nobody's lane.
    Rng &r = m_particles.m_rng;
    for ( int i = 0; i < std::min( 6, 1 + static_cast<int>( e.m_strength / 3.0f ) ); ++i )
    {
        Particle p;
        p.m_pos = m_track->pointAt( e.m_s, e.m_x + r.range( -0.2f, 0.2f ), 0.25f );
        p.m_vel = Vector3{ r.range( -0.4f, 0.4f ), r.range( 0.2f, 0.6f ), r.range( -0.4f, 0.4f ) };
        p.m_maxLife = r.range( 0.4f, 0.7f );
        p.m_size = 0.2f;
        p.m_grow = 0.8f;
        p.m_color = Color{ 150, 144, 136, 80 };
        p.m_drag = 2.0f;
        m_particles.emit( p );
    }
}

void Game::handleEvents()
{
    const bool scoring = m_state == StateE::RACE && !m_demo && !m_timeUp && !m_setup.m_race && !m_finishedTrack;
    const Pose pose = m_car.pose( *m_track );
    if ( m_ev.m_overtakes > 0 )
    {
        if ( scoring )
        {
            m_overtakes += m_ev.m_overtakes;
            m_records.m_overtakesAll += m_ev.m_overtakes;
            // On a road of two directions with traffic the other way, past it through the other half: worth more.
            int        first = 0, last = -1;
            const Segment &road = m_track->segment( static_cast<long>( m_car.m_s / SegmentLength ) );
            const bool     twoWay = !road.divided() && m_traffic.oncomingLanes( *m_track, road, first, last ) > 0;
            const double risk = !twoWay ? 1.0 : m_traffic.m_oncoming >= 3 ? 2.0 : m_traffic.m_oncoming == 2 ? 1.5 : 1.25;
            m_score += 100.0 * risk * m_combo * m_ev.m_overtakes;
        }
        m_car.m_boostTank = std::min( 1.0f, m_car.m_boostTank + 0.03f * static_cast<float>( m_ev.m_overtakes ) );
        if ( scoring && m_time - m_lastDraft < 1.5f )
        {
            // Out of the slipstream and past.
            m_records.m_draftPasses += m_ev.m_overtakes;
            m_score += 300.0 * m_combo * m_ev.m_overtakes;
            popup( "SLIPSTREAM PASS", format( "+%d", 300 * m_combo * m_ev.m_overtakes ), Cyan, 0.7f, 1.3f, true );
            checkAchievements();
        }
    }
    if ( m_car.m_draft > 0.5f && m_time - m_draftShown > 10.0f && scoring )
    {
        m_draftShown = m_time;
        popup( "SLIPSTREAM", "", Cyan, 0.6f, 1.1f, true );
    }
    {
        // A drift ends a moment after it fades; long enough, it earns points, the combo and its metres in the records.
        // A crash spoils it.
        if ( m_car.m_crashTimer > 0.0f || m_crash > 0.3f || m_ev.m_hit > 0.3f ) m_driftRun = 0.0f;
        if ( m_car.m_driftAmount > 0.5f )
            m_driftCalm = 0.0f;
        else if ( m_driftRun > 0.0f )
            m_driftCalm += m_dt;
        if ( m_driftRun > 0.0f && m_driftCalm > 0.4f )
        {
            const int metres = static_cast<int>( m_driftRun );
            if ( metres >= 30 && scoring )
            {
                m_combo = std::min( m_combo + 1, 8 );
                m_comboTimer = 4.0f;
                m_score += 10.0 * metres * m_combo;
                popup( "DRIFT", format( "%d M  +%d  X%d", metres, 10 * metres * m_combo, m_combo ), Gold, 0.7f, 1.3f,
                       true );
            }
            if ( !m_demo && m_state == StateE::RACE )
            {
                m_records.m_driftMetres += metres;
                m_records.m_longestDrift = std::max( m_records.m_longestDrift, metres );
                // On a legendary road: against the longest drift driven there.
                const BiomeE here = m_track->stageBiome( m_track->stageAt( m_car.m_s ) );
                if ( biomeDef( here ).m_legend && metres >= 30 )
                {
                    const std::string &id = biomeKey( here );
                    auto it = std::find_if( m_records.m_legendDrift.begin(), m_records.m_legendDrift.end(),
                                            [&]( const auto &p ) { return p.first == id; } );
                    const int before = it == m_records.m_legendDrift.end() ? 0 : it->second;
                    if ( metres > before )
                    {
                        if ( it == m_records.m_legendDrift.end() )
                            m_records.m_legendDrift.emplace_back( id, metres );
                        else
                            it->second = metres;
                        popup( placeName( here ) + format( "   LONGEST DRIFT %d M", metres ),
                               before > 0 ? format( "WAS %d M", before ) : std::string( "YOUR FIRST HERE" ), Gold, 0.8f,
                               3.0f, true );
                    }
                }
                checkAchievements();
            }
            m_driftRun = 0.0f;
            m_driftCalm = 0.0f;
        }
    }
    if ( ( m_ev.m_hit > 0.25f || m_car.m_crashTimer > 0.0f || m_crash > 0.3f ) && m_passenger.breakCargo() )
    {
        popup( "CRASH!", "THE PARCEL IS BROKEN", Red, 1.0f, 2.6f );
        m_audio.play( SfxE::CRASH, 0.5f );
    }
    packEvents( scoring );
    if ( m_mode == ModeE::CAREER ) careerEvents();
    if ( m_ev.m_gaveWay > 0 && scoring )
    {
        m_records.m_gaveWay += m_ev.m_gaveWay;
        checkAchievements();
        m_score += 1000.0;
        popup( "GAVE WAY", "+1000", Green, 0.8f, 1.8f );
    }
    if ( m_ev.m_goodWishes > 0 && !m_demo && m_state == StateE::RACE )
    {
        if ( scoring ) m_score += 500.0 * m_ev.m_goodWishes;
        popup( "GOOD WISHES", scoring ? "+500" : "", Pink, 0.8f, 2.0f );
    }
    for ( int i = 0; i < m_ev.m_nearMisses; ++i )
    {
        m_car.m_boostTank = std::min( 1.0f, m_car.m_boostTank + 0.12f );
        if ( !scoring ) continue;
        ++m_nearMisses;
        m_combo = std::min( m_combo + 1, 8 );
        m_comboTimer = 4.0f;
        m_score += 500.0 * m_combo;
        popup( "NEAR MISS", format( "+%d  X%d", 500 * m_combo, m_combo ), Cyan, 0.7f, 1.3f, true );
        m_audio.play( SfxE::NEAR_MISS, 0.8f );
    }
    for ( int i = 0; i < m_ev.m_closeCalls; ++i )
    {
        // Missed by a whisker what came the other way: worth two near misses.
        m_car.m_boostTank = std::min( 1.0f, m_car.m_boostTank + 0.2f );
        if ( !scoring ) continue;
        ++m_nearMisses;
        ++m_records.m_closeCalls;
        checkAchievements();
        m_combo = std::min( m_combo + 1, 8 );
        m_comboTimer = 4.0f;
        m_score += 1000.0 * m_combo;
        popup( "CLOSE CALL", format( "+%d  X%d", 1000 * m_combo, m_combo ), Gold, 0.7f, 1.3f, true );
        m_audio.play( SfxE::NEAR_MISS, 0.9f );
    }
    if ( m_ev.m_headOn > 0 && !m_demo && m_state == StateE::RACE ) popup( "HEAD-ON!", "", Red, 1.0f, 1.6f );
    if ( m_ev.m_gust > 0.0f ) m_haptics.pulse( 0.3f * m_ev.m_gust, 0.5f * m_ev.m_gust, 0.25f );
    if ( m_ev.m_whoosh > 0.0f ) m_audio.play( SfxE::WHOOSH, m_ev.m_whoosh, m_ev.m_whooshPan, m_ev.m_whooshPitch );
    if ( m_car.m_eventAquaplane && !m_demo && m_state == StateE::RACE )
    {
        ++m_records.m_aquaplanes;
        if ( m_records.m_aquaplanes == 1 ) checkAchievements();
        if ( m_time - m_aquaShown > 20.0f ) popup( "AQUAPLANING", "", Cyan, 0.7f, 1.4f, true );
        m_aquaShown = m_time;
        m_audio.play( SfxE::WHOOSH, 0.8f );
        m_haptics.pulse( 0.3f, 0.6f, 0.4f );
    }
    if ( m_ev.m_horn > 0.0f && !m_demo ) m_audio.play( SfxE::HORN, m_ev.m_horn, m_ev.m_hornPan, m_ev.m_hornPitch );
    if ( m_raceEv.m_whoosh > 0.0f ) m_audio.play( SfxE::WHOOSH, m_raceEv.m_whoosh, m_raceEv.m_whooshPan );
    if ( m_raceEv.m_hit > 0.0f )
    {
        m_audio.play( m_raceEv.m_hit > 0.6f ? SfxE::CRASH : SfxE::BUMP, m_raceEv.m_hit );
        m_haptics.pulse( 0.5f * m_raceEv.m_hit, 0.35f * m_raceEv.m_hit, 0.25f );
        for ( const CrashEvent &e : m_raceEv.m_crashes ) crashEffects( e );
    }
    if ( m_ev.m_animal >= 0 && !m_demo && m_state == StateE::RACE )
    {
        static const std::pair<PropKindE, const char *> names[] = {
            { PropKindE::COW, "CATTLE ON THE ROAD" }, { PropKindE::SHEEP, "SHEEP ON THE ROAD" },
            { PropKindE::HORSE, "HORSES CROSSING" },  { PropKindE::CAMEL, "CAMELS CROSSING" },
            { PropKindE::ELEPHANT, "ELEPHANTS!" },    { PropKindE::GIRAFFE, "GIRAFFES CROSSING" },
            { PropKindE::ZEBRA, "ZEBRAS CROSSING" },  { PropKindE::KANGAROO, "KANGAROOS!" },
            { PropKindE::LLAMA, "LLAMAS CROSSING" },  { PropKindE::BISON, "BISON ON THE ROAD" },
            { PropKindE::MOOSE, "MOOSE CROSSING" },   { PropKindE::REINDEER, "REINDEER CROSSING" },
            { PropKindE::YAK, "YAKS ON THE ROAD" },   { PropKindE::LANDMARK, "ANIMALS CROSSING" }
        };
        for ( const auto &[kind, text] : names )
            if ( static_cast<int>( kind ) == m_ev.m_animal ) popup( text, "", Gold, 0.75f, 2.2f );
    }
    if ( m_ev.m_hit > 0.0f )
    {
        m_audio.play( m_ev.m_hit > 0.6f ? SfxE::CRASH : SfxE::BUMP, m_ev.m_hit );
        m_haptics.pulse( 0.7f * m_ev.m_hit, 0.4f * m_ev.m_hit, 0.3f );
        m_combo = 1;
    }
    for ( const CrashEvent &e : m_ev.m_crashes ) crashEffects( e );
    for ( int i = 0; i < std::min( m_ev.m_cones, 3 ); ++i )
        m_audio.play( SfxE::CONE, 0.9f, m_particles.m_rng.range( -0.4f, 0.4f ) );
    if ( m_ev.m_cones > 0 ) m_haptics.pulse( 0.15f, 0.4f, 0.12f );
    if ( m_crash > 0.0f )
    {
        m_audio.play( SfxE::CRASH, m_crash );
        m_haptics.pulse( std::min( 1.0f, 0.6f + m_crash ), 0.6f, 0.6f );
        sparks( poseLocal( pose, 0.0f, 0.6f, 1.5f ), 36, 9.0f );
        m_combo = 1;
    }
    if ( m_car.fallen() && m_car.m_speed > 2.0f && !m_car.m_airborne )
        sparks( poseLocal( m_car.pose( *m_track, false ), -0.35f * m_car.m_fallSide, 0.15f, m_particles.m_rng.range( -0.7f, 0.7f ) ),
                2, 4.0f );
    if ( m_scraping )
    {
        sparks( poseLocal( pose, -m_scrapeSide * m_car.m_spec.m_width * 0.5f, 0.4f, 0.5f ), 2, 4.0f );
        if ( !m_wasScraping ) m_audio.play( SfxE::BUMP, 0.5f, m_scrapeSide );
        m_haptics.steady( 0.12f, 0.45f );
    }
    if ( m_bench.m_on )
    {
        if ( m_ev.m_hit > 0.6f || m_raceEv.m_hit > 0.6f )
        {
            ++m_bench.m_crashes;
            benchNote( m_ev.m_headOn > 0 ? "head-on" : m_ev.m_hit > 0.6f ? "traffic" : "rival" );
        }
        m_bench.m_met += m_ev.m_met;
        m_bench.m_closeCalls += m_ev.m_closeCalls;
        m_bench.m_headOn += m_ev.m_headOn;
        if ( m_scraping && !m_wasScraping ) ++m_bench.m_scrapes;
    }
    m_wasScraping = m_scraping;
    if ( m_landed && m_landImpact > 3.0f )
    {
        m_audio.play( SfxE::LAND, std::min( 1.0f, m_landImpact / 12.0f ) );
        m_haptics.pulse( std::min( 1.0f, m_landImpact / 12.0f ) * 0.8f, 0.2f, 0.25f );
    }
    if ( m_bumpEvent != 0 && !m_demo )
    {
        m_audio.play( SfxE::BUMP, m_bumpEvent == 2 ? 0.55f : 0.3f );
        m_haptics.pulse( m_bumpEvent == 2 ? 0.5f : 0.25f, 0.1f, 0.18f );
    }
    if ( m_shifted && !m_demo )
    {
        m_audio.play( SfxE::SHIFT, 0.5f );
        m_haptics.pulse( 0.18f, 0.0f, 0.08f );
    }
    if ( m_backfire && !m_demo )
    {
        m_audio.play( SfxE::BACKFIRE, 0.8f );
        Rng &r = m_particles.m_rng;
        for ( int i = 0; i < 6; ++i )
        {
            Particle p;
            p.m_pos = poseLocal( pose, m_car.m_spec.m_bike ? -0.16f : r.range( -0.4f, 0.4f ), 0.35f, -m_car.m_spec.m_length * 0.5f - 0.1f );
            p.m_vel = Vector3Add( Vector3Scale( pose.m_forward, m_car.m_speed - r.range( 3.0f, 8.0f ) ),
                                  Vector3{ 0, r.range( 0, 1 ), 0 } );
            p.m_maxLife = r.range( 0.06f, 0.14f );
            p.m_size = r.range( 0.15f, 0.3f );
            p.m_color = Color{ 255, 140, 40, 255 };
            p.m_glow = 3.0f;
            m_particles.emit( p );
        }
    }
    if ( m_car.m_boosting && !m_wasBoosting && !m_demo )
    {
        m_audio.play( SfxE::BOOST, 0.8f );
        m_haptics.pulse( 0.3f, 0.15f, 0.45f );
    }
    m_wasBoosting = m_car.m_boosting;
    if ( m_state == StateE::RACE && !m_timeUp && !m_setup.m_race && !m_finishedTrack && m_timeLeft < 10.0f )
    {
        const int sec = static_cast<int>( std::ceil( m_timeLeft ) );
        if ( sec != m_lastWarning )
        {
            m_lastWarning = sec;
            m_audio.play( SfxE::WARNING, 0.8f );
        }
    }
    else if ( m_timeLeft >= 10.0f )
    {
        m_lastWarning = 99;
    }
}

void Game::emitParticles( float dt )
{
    const Track      &track = *m_track;
    const Pose        pose = m_car.pose( track );
    Rng              &r = m_particles.m_rng;
    const Environment env = sceneEnvironment( m_car.m_s );
    const Surface     surf = surfaceAt( track, m_car.m_s );
    const Vector3     carVel = Vector3Scale( pose.m_forward, m_car.m_speed );
    // A motorcycle has its wheels in one line: smoke, dust, spray and marks come from there.
    const bool        bike = m_car.m_spec.m_bike;
    const float       rearZ = -m_car.m_spec.m_length * ( bike ? 0.34f : 0.3f );
    const float       wheelX = bike ? 0.0f : 0.8f;

    // In a drift the outer rear tyre smokes most (+x is the car's left; the bend pushes outwards).
    const float outerX = m_car.m_drift >= 0.0f ? wheelX : -wheelX;
    const bool sled = m_car.m_spec.m_sled;
    if ( sled && m_car.m_speed > 4.0f && !m_car.m_airborne && !m_car.fallen() )
    {
        // The snow the track throws up: low and no wider than the machine, so that it never hides a lane.
        const float pace = clampf( m_car.m_speed / 40.0f, 0.0f, 1.0f );
        const float hard = std::max( { m_car.m_throttle, m_car.m_driftAmount, m_car.m_offroad } );
        for ( int i = emitCount( ( 10.0f + 45.0f * hard ) * pace, dt, r ); i > 0; --i )
        {
            Particle p;
            p.m_pos = poseLocal( pose, r.range( -0.25f, 0.25f ), 0.15f, -m_car.m_spec.m_length * 0.5f - 0.2f );
            p.m_vel = Vector3Add( Vector3Scale( carVel, 0.55f ),
                                  Vector3{ r.range( -0.5f, 0.5f ), r.range( 0.4f, 1.3f ), r.range( -0.5f, 0.5f ) } );
            p.m_maxLife = r.range( 0.3f, 0.65f );
            p.m_size = 0.10f + 0.06f * m_car.m_offroad;
            p.m_grow = 0.5f;
            p.m_color = Color{ 232, 240, 252, 95 };
            p.m_drag = 1.4f;
            p.m_gravity = 3.5f;
            m_particles.emit( p );
        }
    }
    if ( m_car.m_slip > 0.25f && !sled )
    {
        // It must not hide who is where on the road: thin outside a drift, and hardly any when the car is slow.
        const bool  drifting = m_car.m_driftAmount > 0.3f;
        const float pace = clampf( m_car.m_speed / 15.0f, 0.0f, 1.0f );
        for ( int i = emitCount( m_car.m_slip * 70.0f * pace, dt, r ); i > 0; --i )
        {
            Particle p;
            const bool outer = m_car.m_driftAmount > 0.3f && r.uniform() < 0.75f;
            p.m_pos = poseLocal( pose, outer ? outerX : ( i % 2 ? wheelX : -wheelX ), 0.25f, rearZ );
            p.m_vel = Vector3Add( Vector3Scale( carVel, 0.3f ),
                                  Vector3{ r.range( -1.5f, 1.5f ), r.range( 0.4f, 1.4f ), r.range( -1.5f, 1.5f ) } );
            p.m_maxLife = r.range( 0.6f, 1.0f );
            p.m_size = 0.4f * ( 0.4f + 0.6f * pace );
            p.m_grow = drifting ? 1.7f : 1.2f;
            p.m_color = Color{ 214, 214, 220, static_cast<unsigned char>( ( drifting ? 95.0f : 75.0f ) * pace ) };
            p.m_drag = 1.5f;
            m_particles.emit( p );
        }
    }
    {
        // Marks on the asphalt where the rear tyres slide (a drift, hard braking, wheelspin), in pieces of 60 cm, kept
        // for 40 seconds.
        const bool  driving = !m_car.m_airborne && m_car.m_aquaplane <= 0.0f && m_state == StateE::RACE && !m_demo;
        const BiomeDef &under = biomeDef( track.stageBiome( track.stageAt( m_car.m_s ) ) );
        const bool  tarmac = driving && m_car.m_offroad < 0.2f && !m_car.m_unpaved && env.m_snow < 0.3f && !under.m_ice && !under.m_piste;
        const float slide = std::max( m_car.m_driftAmount, m_car.m_slip > 0.45f ? m_car.m_slip : 0.0f );
        // Black where the tyres slide on asphalt; on snow, sand, gravel and the verge every wheel leaves its rut.
        Color tone = { 14, 14, 16, static_cast<unsigned char>( 170.0f * std::min( 1.0f, slide ) ) };
        bool  mark = tarmac && slide >= 0.35f;
        if ( sled )
        {
            // Two shallow ruts from the skis, blue in the snow.
            tone = Color{ 128, 146, 186, 110 };
            mark = driving && m_car.m_speed > 3.0f;
        }
        else if ( driving && !mark && m_car.m_speed > 3.0f )
        {
            mark = true;
            if ( under.m_piste )
                tone = under.m_pisteKind == PisteE::GRAVEL ? Color{ 70, 58, 48, 100 } : Color{ 138, 156, 190, 120 };
            else if ( m_car.m_offroad > 0.5f )
                tone = env.m_snow > 0.3f ? Color{ 150, 158, 176, 150 } : Color{ 52, 42, 30, 120 };
            else if ( env.m_snow > 0.3f )
                tone = Color{ 62, 68, 82, 130 };   // down to the wet asphalt
            else if ( under.m_ice )
                tone = Color{ 236, 244, 252, 90 };   // scratched white into the ice
            else if ( m_car.m_unpaved == 2 )
                tone = Color{ 244, 226, 188, 110 };   // sand, pressed pale
            else if ( m_car.m_unpaved == 1 )
                tone = Color{ 70, 60, 48, 90 };
            else
                mark = false;
        }
        const float piece = std::max( 0.6f, m_car.m_speed * 0.045f );   // longer pieces at speed
        const Pose  wheels = m_car.pose( track, false );
        for ( int w = 0; w < 2; ++w )
        {
            const float x = sled ? ( w == 0 ? -0.54f : 0.54f )
                                 : bike ? 0.0f : ( w == 0 ? -1.0f : 1.0f ) * ( m_car.m_spec.m_width * 0.5f - 0.25f );
            const Vec3d at = poseLocal( wheels, x, 0.025f, rearZ );
            if ( !mark || ( bike && !sled && w == 1 ) || m_car.fallen() )
            {
                m_skidOn[w] = false;
                continue;
            }
            if ( !m_skidOn[w] )
            {
                m_skidOn[w] = true;
                m_skidLast[w] = at;
                continue;
            }
            const Vector3 d = relativeTo( at, m_skidLast[w] );
            if ( d.x * d.x + d.z * d.z > 9.0f * piece * piece + 25.0f )
            {
                m_skidLast[w] = at;   // the car was moved: the mark begins anew
                continue;
            }
            if ( d.x * d.x + d.z * d.z < piece * piece ) continue;
            const Vector3 across = Vector3Scale( Vector3Normalize( Vector3CrossProduct( d, wheels.m_up ) ), 0.11f );
            m_skids.push_back( { m_skidLast[w], at, across, m_time, tone } );
            m_skidLast[w] = at;
        }
        while ( m_skids.size() > 1500 || ( !m_skids.empty() && m_time - m_skids.front().m_born > 40.0f ) )
            m_skids.pop_front();
    }
    if ( !sled ) soilCar( dt, env, surf );
    if ( !m_demo && m_state == StateE::RACE && m_seatNow == 0 )
    {
        // Smoke from the chimneys of the villages near by, where it is cold.
        const float phase = seasonClock().phaseAt( m_car.m_s );
        const float cold = std::max( phase >= 0.0f ? seasonAt( track.stageBiome( track.stageAt( m_car.m_s ) ), phase ).m_winter
                                                   : 0.0f,
                                     env.m_snow );
        if ( cold > 0.3f )
            for ( const Chunk &c : m_world.chunks() )
            {
                const double cs = static_cast<double>( c.m_index ) * ChunkLength;
                if ( cs < m_car.m_s - 120.0 || cs > m_car.m_s + 320.0 ) continue;
                for ( const Vector3 &ch : c.m_chimneys )
                    for ( int i = emitCount( 2.5f, dt, r ); i > 0; --i )
                    {
                        Particle p;
                        p.m_pos = c.m_origin;
                        p.m_pos.m_x += static_cast<double>( ch.x );
                        p.m_pos.m_y += static_cast<double>( ch.y );
                        p.m_pos.m_z += static_cast<double>( ch.z );
                        p.m_vel = Vector3{ 1.1f + r.range( -0.3f, 0.3f ), r.range( 1.2f, 1.9f ), 0.4f + r.range( -0.3f, 0.3f ) };
                        p.m_maxLife = r.range( 3.0f, 4.5f );
                        p.m_size = 0.35f;
                        p.m_grow = 0.55f;
                        p.m_color = Color{ 206, 206, 212, 84 };
                        p.m_drag = 0.15f;
                        m_particles.emit( p );
                    }
            }
    }
    if ( m_car.m_draft > 0.25f && m_car.m_speed > 20.0f )
    {
        // In a slipstream: streaks of air streaming past the car.
        for ( int i = emitCount( m_car.m_draft * 40.0f, dt, r ); i > 0; --i )
        {
            Particle p;
            p.m_pos = poseLocal( pose, r.range( -1.3f, 1.3f ), r.range( 0.3f, 1.5f ), r.range( 0.5f, 3.0f ) );
            p.m_vel = Vector3Scale( carVel, 0.55f );
            p.m_maxLife = r.range( 0.25f, 0.45f );
            p.m_size = 0.02f;
            p.m_color = Color{ 210, 226, 255, static_cast<unsigned char>( 8.0f + 16.0f * m_car.m_draft ) };
            p.m_glow = 1.2f;
            p.m_streak = true;
            m_particles.emit( p );
        }
    }
    const float dirt = std::max( m_car.m_offroad, m_car.m_unpaved && !m_car.m_airborne ? 0.75f : 0.0f );
    if ( dirt > 0.3f && m_car.m_speed > 5.0f && !sled )
    {
        // Off the road, or on gravel and sand: a cloud of the ground's colour (the road's own on a dirt track). It
        // stays low and spreads slowly: at a low speed it hangs between the car and the camera, and a cloud that rises
        // to the camera's height hides the road ahead and who comes along it.
        const bool  snowy = env.m_snow > 0.5f;
        const Color ground = m_car.m_offroad > 0.3f ? surf.m_groundA : surf.m_road;
        const Color dust = snowy ? Color{ 240, 244, 250, 150 } : lerpColor( ground, Color{ 200, 180, 150, 255 }, 0.4f );
        // A dry climate raises more of it: a thicker, wider cloud in a desert, a thinner one in a wet place (not in snow).
        const PlaceClimate *climate = placeClimate( m_track->stageBiome( m_track->stageAt( m_car.m_s ) ) );
        const float         dusty = snowy || !climate ? 1.0f : climateDustiness( *climate );
        for ( int i = emitCount( dirt * m_car.m_speed * 1.2f * dusty, dt, r ); i > 0; --i )
        {
            Particle p;
            const float half = bike ? 0.25f : 0.9f;
            p.m_pos = poseLocal( pose, r.range( -half, half ), 0.2f, rearZ - 0.3f );
            p.m_vel = Vector3Add( Vector3Scale( carVel, 0.4f ),
                                  Vector3{ r.range( -1.2f, 1.2f ), r.range( 0.5f, 1.8f ), r.range( -1.2f, 1.2f ) } );
            p.m_maxLife = r.range( 0.9f, 1.6f );
            p.m_size = 0.45f * std::sqrt( dusty );
            p.m_grow = 1.8f;
            p.m_color = Color{ dust.r, dust.g, dust.b,
                               static_cast<unsigned char>(
                                   snowy ? 150 : std::clamp( 110.0f * std::sqrt( dusty ), 80.0f, 140.0f ) ) };
            p.m_drag = 1.2f;
            p.m_gravity = 0.5f;
            m_particles.emit( p );
        }
    }
    // Dust devils over the desert on clear days, in every other stage: whirls of sand drifting beside the road.
    const BiomeDef &land = biomeDef( m_track->stageBiome( m_track->stageAt( m_car.m_s ) ) );
    if ( land.m_climate == ClimateE::ARID && env.m_dust < 0.2f && env.m_rain < 0.1f && env.m_sunElevation > 10.0f &&
         !m_demo && m_seatNow == 0 && hash64( m_track->seed() * 53 + static_cast<uint64_t>( m_track->stageAt( m_car.m_s ) ) ) % 2 == 0 )
    {
        const long block = static_cast<long>( m_car.m_s / 700.0 );
        for ( long b = block; b <= block + 1; ++b )
        {
            const uint64_t h = hash64( m_track->seed() * 91 + static_cast<uint64_t>( b ) );
            const double   ds = static_cast<double>( b ) * 700.0 + static_cast<double>( h % 700 ) +
                                std::sin( m_time * 0.15f + static_cast<float>( h % 7 ) ) * 20.0;
            const float    lateral = ( h & 1 ? 1.0f : -1.0f ) * ( 30.0f + static_cast<float>( ( h >> 8 ) % 90 ) ) +
                                     std::sin( m_time * 0.2f + static_cast<float>( h % 5 ) ) * 15.0f;
            if ( ds - m_car.m_s < 40.0 || ds - m_car.m_s > 600.0 ) continue;
            const Vec3d      foot = m_track->pointAt( ds, 0.0f, 0.0f );
            const TrackFrame f = m_track->frameAt( ds );
            for ( int i = emitCount( 70.0f, dt, r ); i > 0; --i )
            {
                // Round the axis, rising and turning.
                const float a = r.range( 0.0f, Tau ), radius = r.range( 0.4f, 2.6f );
                Particle    p;
                p.m_pos = foot;
                p.m_pos.m_x += static_cast<double>( f.m_right.x * lateral + std::cos( a ) * radius );
                p.m_pos.m_z += static_cast<double>( f.m_right.z * lateral + std::sin( a ) * radius );
                p.m_pos.m_y += static_cast<double>( r.range( 0.0f, 2.0f ) );
                p.m_vel = Vector3{ -std::sin( a ) * 7.0f, r.range( 4.0f, 9.0f ), std::cos( a ) * 7.0f };
                p.m_maxLife = r.range( 2.0f, 3.2f );
                p.m_size = 0.7f;
                p.m_grow = 1.6f;
                p.m_color = Color{ 196, 160, 112, 80 };
                p.m_drag = 0.6f;
                p.m_gravity = -0.5f;
                m_particles.emit( p );
            }
        }
    }
    if ( ( m_car.m_habit.m_inFord || m_car.m_inTide ) && m_car.m_speed > 4.0f )
    {
        // Through a ford, or the tide over a causeway: a fountain thrown out to both sides.
        // (The tide's lasts, so it is thinner and lower: the lanes stay to be seen.)
        const bool sea = !m_car.m_habit.m_inFord;
        for ( int i = emitCount( std::min( 60.0f, m_car.m_speed ) * ( sea ? 1.1f : 2.6f ), dt, r ); i > 0; --i )
        {
            const float side = i % 2 ? 1.0f : -1.0f;
            Particle    p;
            p.m_pos = poseLocal( pose, side * ( wheelX + 0.15f ), 0.2f, r.range( rearZ - 0.3f, rearZ + 2.0f ) );
            p.m_vel = Vector3Add( Vector3Scale( carVel, 0.6f ),
                                  Vector3Add( Vector3Scale( m_track->frameAt( m_car.m_s ).m_right, side * r.range( 3.0f, 8.0f ) ),
                                              Vector3{ 0.0f, r.range( 1.5f, 4.5f ), 0.0f } ) );
            p.m_maxLife = sea ? r.range( 0.25f, 0.45f ) : r.range( 0.4f, 0.75f );
            p.m_size = 0.3f;
            p.m_grow = sea ? 1.2f : 2.4f;
            p.m_color = Color{ 208, 220, 226, static_cast<unsigned char>( sea ? 75 : 110 ) };
            p.m_drag = 1.5f;
            m_particles.emit( p );
        }
    }
    const float slushy = smoothstepf( 0.05f, 0.4f, env.m_snow );
    // (The player's own wheels throw water, not slush, on a cleared lane.)
    const float inClear =
        slushy > 0.0f ? clearedAt( m_traffic.m_cleared, *m_track, m_car.m_s, m_car.m_x ) : 0.0f;
    if ( ( env.m_rain > 0.4f || slushy > 0.3f || m_car.m_aquaplane > 0.0f ) && m_car.m_speed > 15.0f &&
         !m_car.m_airborne && !sled )
    {
        // Spray: water in the rain, a sheet of it when the tyres float, grey slush in the snow.
        const float amount =
            std::max( { env.m_rain, slushy, m_car.m_aquaplane * 3.0f, m_car.m_inFlood ? 4.0f : 0.0f } );
        for ( int i = emitCount( m_car.m_speed * 0.7f * amount, dt, r ); i > 0; --i )
        {
            Particle p;
            p.m_pos = poseLocal( pose, i % 2 ? wheelX : -wheelX, 0.2f, rearZ - 0.2f );
            p.m_vel = Vector3Add( Vector3Scale( carVel, 0.55f ),
                                  Vector3{ r.range( -1.0f, 1.0f ), r.range( 0.5f, 1.5f ) + m_car.m_aquaplane * 2.0f,
                                           r.range( -1.0f, 1.0f ) } );
            p.m_maxLife = r.range( 0.5f, 0.8f );
            p.m_size = 0.45f;
            p.m_grow = 4.0f;
            p.m_color = slushy > env.m_rain && inClear < 0.5f ? Color{ 168, 162, 150, 110 } : Color{ 196, 202, 212, 70 };
            p.m_drag = 2.0f;
            m_particles.emit( p );
        }
    }
    {
        // The traffic near by throws up what the car does: spray in the rain, slush in the snow, dust on gravel and
        // sand. Each a narrow, low trail from its rear wheels (trafficTrail()), so that the vehicle shows in its lane.
        const bool  wetRoad = env.m_rain > 0.4f || slushy > 0.3f;
        const Color dustTone = lerpColor( surf.m_road, Color{ 200, 180, 150, 255 }, 0.4f );
        for ( TrafficCar &c : m_traffic.m_cars )
        {
            if ( m_seatNow != 0 ) break;   // (the traffic throws it up once, not once a player)
            // A two-wheeler scraping on its side: sparks and scratches; a car skidding: tyre marks and a little smoke; a
            // thin wisp from the bonnet of what will not drive on.
            const float sliding = std::sqrt( c.m_speed * c.m_speed + c.m_vx * c.m_vx );
            const bool  scrapes = c.m_down && c.m_lift < 0.03f && std::abs( std::cos( c.m_roll ) ) < 0.6f && sliding > 1.5f;
            const bool  skids = !c.m_down && c.m_state == WreckE::LOOSE && sliding > 2.0f;
            if ( !scrapes && !skids && c.m_trail != 0 ) m_trails.erase( c.m_trail );   // the mark ends
            if ( ( scrapes || skids ) && dt > 0.0f && std::abs( c.m_s - m_car.m_s ) < 250.0 )
            {
                if ( c.m_trail == 0 ) c.m_trail = ++m_trailCount;
                TrailMark &last = m_trails[c.m_trail];
                TrailMark  from;
                const Pose now = roadPose( track, c.m_s, c.m_x, c.m_yaw );
                while ( trailNext( last, c.m_s, c.m_x, c.m_yaw, TrailPiece, from ) )
                {
                    const Pose then = roadPose( track, from.m_s, from.m_x, from.m_yaw );
                    const Pose to = roadPose( track, last.m_s, last.m_x, last.m_yaw );
                    auto       mark = [&]( float x, float z, float half, Color tone )
                    {
                        const Vec3d   a = poseLocal( then, x, 0.024f, z ), b = poseLocal( to, x, 0.024f, z );
                        const Vector3 d = relativeTo( b, a );
                        if ( d.x * d.x + d.z * d.z < 1e-6f ) return;
                        const Vector3 across = Vector3Normalize( Vector3CrossProduct( d, to.m_up ) );
                        m_skids.push_back( { a, b, Vector3Scale( across, half ), m_time, tone } );
                    };
                    if ( scrapes )
                    {
                        mark( 0.3f, 0.3f, 0.022f, Color{ 200, 196, 186, 150 } );
                        mark( -0.15f, -0.4f, 0.016f, Color{ 36, 36, 38, 130 } );
                    }
                    else
                        for ( float x : { -0.4f, 0.4f } )
                            for ( float z : { -0.32f, 0.32f } )
                                mark( x * c.m_width, z * c.m_length, 0.09f, Color{ 14, 14, 16, 130 } );
                }
                if ( skids && sliding > 6.0f )
                    for ( int i = emitCount( 10.0f, dt, r ); i > 0; --i )
                    {
                        Particle p;
                        p.m_pos = poseLocal( now, r.sign() * c.m_width * 0.4f, 0.15f, -c.m_length * 0.3f );
                        p.m_vel = Vector3{ r.range( -0.3f, 0.3f ), r.range( 0.2f, 0.6f ), r.range( -0.3f, 0.3f ) };
                        p.m_maxLife = r.range( 0.5f, 0.8f );
                        p.m_size = 0.2f;
                        p.m_grow = 0.8f;
                        p.m_color = Color{ 208, 208, 212, 60 };
                        m_particles.emit( p );
                    }
            }
            if ( scrapes )
                for ( int i = emitCount( std::min( 50.0f, 5.0f * sliding ), dt, r ); i > 0; --i )
                {
                    Particle p;
                    p.m_pos = track.pointAt( c.m_s, c.m_x + r.range( -0.3f, 0.3f ), 0.06f );
                    p.m_vel = Vector3Add( Vector3Scale( track.frameAt( c.m_s ).m_forward, c.along() * 0.6f ),
                                          Vector3{ r.range( -1.5f, 1.5f ), r.range( 0.5f, 2.0f ), r.range( -1.5f, 1.5f ) } );
                    p.m_maxLife = r.range( 0.15f, 0.35f );
                    p.m_size = 0.035f;
                    p.m_color = Color{ 255, 180, 60, 255 };
                    p.m_glow = 3.0f;
                    p.m_gravity = 9.8f;
                    p.m_streak = true;
                    m_particles.emit( p );
                }
            if ( c.m_state == WreckE::RESTS && !c.m_down && c.m_damage >= 0.7f && std::abs( c.m_s - m_car.m_s ) < 250.0 )
                for ( int i = emitCount( 5.0f, dt, r ); i > 0; --i )
                {
                    Particle p;
                    p.m_pos = poseLocal( roadPose( track, c.m_s, c.m_x, c.m_yaw ), r.range( -0.15f, 0.15f ), 0.95f,
                                         c.m_length * 0.4f );
                    p.m_vel = Vector3{ 0.0f, r.range( 0.5f, 0.9f ), 0.0f };
                    p.m_maxLife = r.range( 0.9f, 1.4f );
                    p.m_size = 0.12f;
                    p.m_grow = 0.3f;
                    p.m_color = Color{ 130, 130, 136, 70 };
                    m_particles.emit( p );
                }
            // The snow a plough's blade turns over, low and outwards, away from the other lanes.
            if ( c.m_plough == 2 && c.m_speed > 4.0f && c.m_state == WreckE::DRIVES && env.m_snow > 0.05f &&
                 std::abs( c.m_s - m_car.m_s ) < 250.0 )
            {
                const Pose    cp = roadPose( track, c.m_s, c.m_x, c.m_yaw );
                const float   out = ( c.m_x < 0.0f ? -1.0f : 1.0f ) * ( c.m_oncoming ? -1.0f : 1.0f );   // in its own x
                const Vector3 side = Vector3Normalize( Vector3CrossProduct( cp.m_forward, cp.m_up ) );
                for ( int i = emitCount( 3.0f * c.m_speed, dt, r ); i > 0; --i )
                {
                    Particle p;
                    p.m_pos = poseLocal( cp, out * c.m_width * r.range( 0.45f, 0.6f ), r.range( 0.15f, 0.5f ),
                                         c.m_length * 0.5f );
                    p.m_vel = Vector3Add( Vector3Scale( cp.m_forward, c.m_speed * 0.6f ),
                                          Vector3Scale( side, out * r.range( 1.5f, 3.5f ) ) );
                    p.m_vel.y += r.range( 0.4f, 1.4f );
                    p.m_maxLife = r.range( 0.45f, 0.75f );
                    p.m_size = 0.16f;
                    p.m_grow = 0.9f;
                    p.m_color = Color{ 236, 240, 250, 150 };
                    p.m_gravity = 4.0f;
                    p.m_drag = 1.0f;
                    m_particles.emit( p );
                }
            }
            if ( c.m_animal || c.m_swim || c.m_lift > 0.5f || c.m_speed < 10.0f || c.m_state != WreckE::DRIVES ) continue;
            const double away = c.m_s - m_car.m_s;
            if ( away < -40.0 || away > 160.0 ) continue;
            const BiomeDef &here = biomeDef( track.stageBiome( track.stageAt( c.m_s ) ) );
            const bool      dusty = !wetRoad && env.m_snow < 0.3f && !here.m_piste &&
                               ( here.m_unpaved || ( here.m_gravel > 0.0f && gravelAt( track, c.m_s ) > 0.5f ) );
            if ( !wetRoad && !dusty ) continue;
            const Pose    cp = roadPose( track, c.m_s, c.m_x, c.m_yaw );
            const Vector3 vel = Vector3Scale( cp.m_forward, c.m_speed );
            const float   rate = c.m_speed * ( wetRoad ? 0.6f * std::max( env.m_rain, slushy ) : 0.7f );
            const TrailE  kind = dusty ? TrailE::DUST : slushy > env.m_rain ? TrailE::SLUSH : TrailE::SPRAY;
            for ( int i = emitCount( rate, dt, r ); i > 0; --i )
            {
                Particle p = trafficTrail( kind, dustTone, vel, r );
                p.m_pos = poseLocal( cp, ( i % 2 ? 0.35f : -0.35f ) * c.m_width, 0.2f, -c.m_length * 0.45f );
                m_particles.emit( p );
            }
        }
        // A lorry or a bus going by the other way in the rain: a sheet of its spray over the car.
        if ( wetRoad && m_ev.m_gust > 0.2f && m_state == StateE::RACE )
        {
            const float side = m_ev.m_whooshPan < 0.0f ? -1.0f : 1.0f;   // where it went by
            for ( int i = 0; i < static_cast<int>( 50.0f * m_ev.m_gust ); ++i )
            {
                Particle p;
                p.m_pos = poseLocal( pose, -side * r.range( 0.2f, 1.2f ), r.range( 0.6f, 1.6f ), r.range( -1.0f, 1.5f ) );
                p.m_vel = Vector3Add( Vector3Scale( carVel, 0.6f ),
                                      Vector3{ r.range( -2.0f, 2.0f ), r.range( 0.0f, 1.5f ), r.range( -2.0f, 2.0f ) } );
                p.m_maxLife = r.range( 0.4f, 0.8f );
                p.m_size = 0.5f;
                p.m_grow = 3.0f;
                p.m_color = Color{ 205, 210, 220, 90 };
                p.m_drag = 2.5f;
                m_particles.emit( p );
            }
        }
    }
    if ( m_car.m_boosting )
    {
        // A motorcycle has one exhaust, on its right, and a small flame.
        for ( int i = emitCount( bike ? 45.0f : 90.0f, dt, r ); i > 0; --i )
        {
            Particle p;
            p.m_pos = poseLocal( pose, bike ? -0.16f : i % 2 ? 0.35f : -0.35f, 0.32f, -m_car.m_spec.m_length * 0.5f - 0.05f );
            p.m_vel = Vector3Add( Vector3Scale( pose.m_forward, m_car.m_speed - 7.0f ),
                                  Vector3{ r.range( -0.4f, 0.4f ), r.range( -0.2f, 0.4f ), 0.0f } );
            p.m_maxLife = r.range( 0.07f, 0.13f );
            p.m_size = r.range( 0.12f, 0.22f ) * ( bike ? 0.4f : 1.0f );
            p.m_color = Color{ 110, 170, 255, 255 };
            p.m_glow = 2.5f;
            m_particles.emit( p );
        }
    }
    if ( m_landed && m_landImpact > 4.0f )
    {
        for ( int i = 0; i < 16; ++i )
        {
            Particle p;
            p.m_pos = poseLocal( pose, r.range( -1.0f, 1.0f ), 0.1f, r.range( -2.0f, 2.0f ) );
            p.m_vel = Vector3Add( Vector3Scale( carVel, 0.5f ),
                                  Vector3{ r.range( -3.0f, 3.0f ), r.range( 0.5f, 2.0f ), r.range( -3.0f, 3.0f ) } );
            p.m_maxLife = 1.0f;
            p.m_size = 0.5f;
            p.m_grow = 2.5f;
            p.m_color = Color{ 200, 196, 186, 110 };
            p.m_drag = 2.0f;
            m_particles.emit( p );
        }
    }
}

void Game::updateCamera( float dt )
{
    const Track &track = *m_track;
    const int    mode = m_demo ? 1 : m_settings.m_camera;
    const float  sn = m_car.m_speed / m_car.m_spec.m_topSpeed;
    const float  fovTarget = ( mode == 2   ? 66.0f
                               : mode == 3 ? 62.0f
                                           : 58.0f ) +
                             20.0f * std::pow( sn, 1.4f ) + ( m_car.m_boosting ? 9.0f : 0.0f );
    m_fov = m_camInit ? approach( m_fov, fovTarget, 3.0f, dt ) : fovTarget;
    const TrackFrame f = track.frameAt( m_car.m_s );
    const double     surfaceAtCar = track.surfaceHeight( m_car.m_s, m_car.m_x );
    const float      lift = static_cast<float>( m_car.m_y - surfaceAtCar );

    // The driver sits on the side the country's cars have the wheel (on the right where they keep left).
    const BiomeDef &here = biomeDef( track.stageBiome( m_track->stageAt( m_car.m_s ) ) );
    const float     seatTarget = here.m_country && countryInfo( here.m_country ).m_left ? -1.0f : 1.0f;
    m_seat = m_camInit ? approach( m_seat, seatTarget, 2.0f, dt ) : seatTarget;
    // The ornament at the mirror swings out of the bends and jumps on the bumps.
    const float swingTo = -m_car.m_steer * std::min( 1.0f, sn * 1.6f ) * 0.5f;
    m_swingVel += ( ( swingTo - m_swing ) * 38.0f - m_swingVel * 2.2f ) * dt +
                  ( m_car.m_shake > 0.2f ? std::sin( m_time * 53.0f ) * m_car.m_shake * 6.0f * dt : 0.0f );
    m_swing = clampf( m_swing + m_swingVel * dt, -1.1f, 1.1f );
    // A motorcycle's rider sees the road past the bars, without a dashboard drawn over it.
    const bool bike = m_car.m_spec.m_bike;
    const bool fallen = m_car.fallen();
    m_camLean = approach( m_camLean, bike && !fallen ? m_car.m_lean : 0.0f, 9.0f, dt );
    m_cockpit = mode == 3 && !bike;
    if ( mode == 4 )
    {
        // From above (--camera 4, for screenshots of the road's shape): high behind the car, looking down at it.
        const Pose p = m_car.pose( track );
        m_cam.m_pos = poseLocal( p, 0.0f, 120.0f, -150.0f );
        m_cam.m_forward = Vector3Normalize( relativeTo( poseLocal( p, 0.0f, 0.0f, 60.0f ), m_cam.m_pos ) );
        m_cam.m_up = Vector3{ 0.0f, 1.0f, 0.0f };
    }
    else if ( bike && ( mode == 2 || mode == 3 ) )
    {
        // From the saddle (the rider's eyes, the horizon leaning half as far) or at the height of the headlight; over
        // a fallen machine the view stays level behind it.
        const Pose    p = m_car.pose( track );
        const Vector3 eyes = m_models.m_bike.m_eyes;
        const Vector3 head = ( m_car.m_spec.m_sled ? sledShape() : twoShape( m_car.m_spec.m_two ) ).m_head;
        if ( fallen )
        {
            m_cam.m_pos = track.pointAt( m_car.m_s - 2.5, m_car.m_x, 1.3f );
            m_cam.m_forward = Vector3Normalize( relativeTo( track.pointAt( m_car.m_s + 10.0, m_car.m_x, 0.5f ), m_cam.m_pos ) );
            m_cam.m_up = f.m_up;
        }
        else
        {
            m_cam.m_pos = mode == 3 ? poseLocal( p, eyes.x, eyes.y, eyes.z ) : poseLocal( p, 0.0f, head.y + 0.08f, head.z + 0.1f );
            Vector3 fwd = Vector3Add( Vector3Scale( f.m_forward, 0.55f ), Vector3Scale( p.m_forward, 0.45f ) );
            if ( mode == 3 ) fwd.y -= 0.17f;   // down enough to see the bars and the instruments
            m_cam.m_forward = Vector3Normalize( fwd );
            m_cam.m_up = Vector3Normalize( Vector3Lerp( f.m_up, p.m_up, 0.5f ) );
        }
    }
    else if ( mode == 3 )
    {
        const Pose p = m_car.pose( track );
        m_cam.m_pos = poseLocal( p, 0.36f * m_seat, 1.08f, -0.35f );
        const Vector3 fwd =
            Vector3Normalize( Vector3Add( Vector3Scale( f.m_forward, 0.5f ), Vector3Scale( p.m_forward, 0.5f ) ) );
        m_cam.m_forward = fwd;
        m_cam.m_up = p.m_up;
    }
    else if ( mode == 2 )
    {
        const Pose p = m_car.pose( track );
        m_cam.m_pos = poseLocal( p, 0.0f, 1.02f, 0.3f );
        const Vector3 fwd =
            Vector3Normalize( Vector3Add( Vector3Scale( f.m_forward, 0.6f ), Vector3Scale( p.m_forward, 0.4f ) ) );
        m_cam.m_forward = fwd;
        m_cam.m_up = p.m_up;
    }
    else
    {
        // A little closer and lower behind a motorcycle.
        float back = ( mode == 0 ? ( bike ? 5.1f : 6.4f ) : ( bike ? 7.6f : 9.2f ) ) + sn * 0.9f;
        float height = mode == 0 ? ( bike ? 1.85f : 2.1f ) : ( bike ? 2.7f : 3.1f );
        if ( m_demo ) back += 2.0f * std::sin( m_time * 0.15f );
        m_camX = m_camInit ? approach( m_camX, m_car.m_x * 0.82f, 5.0f, dt ) : m_car.m_x * 0.82f;
        const double camS = m_car.m_s - back;
        Vec3d        pos = track.pointAt( camS, m_camX, 0.0f );
        const double want = std::max( pos.m_y + height, m_car.m_y + height * 0.75 );
        m_camY = m_camInit ? m_camY + ( want - m_camY ) * ( 1.0 - std::exp( -8.0 * dt ) ) : want;
        pos.m_y = m_camY;
        // (Back in the saddle the machine takes a lane: the view follows it over, without a jump.)
        Vec3d look = track.pointAt( m_car.m_s + 16.0 + sn * 8.0f, bike ? m_camX * 0.67f : m_car.m_x * 0.55f, 1.0f );
        look.m_y += lift * 0.6f;
        m_cam.m_pos = pos;
        m_cam.m_forward = Vector3Normalize( relativeTo( look, pos ) );
        const Vector3 up = Vector3Normalize( Vector3Lerp( Vector3{ 0, 1, 0 }, f.m_up, 0.5f ) );
        // Behind a motorcycle the horizon leans a quarter as far as the machine.
        const float roll = bike ? 0.25f * m_camLean
                                : -m_car.m_steer * 0.025f - clampf( m_car.m_drift * 0.002f, -0.03f, 0.03f );
        const Vector3 right = Vector3Normalize( Vector3CrossProduct( m_cam.m_forward, up ) );
        m_cam.m_up = Vector3Normalize(
            Vector3Add( Vector3Scale( up, std::cos( roll ) ), Vector3Scale( right, std::sin( roll ) ) ) );
    }
    // Looking back while the key is held: over the car's roof (from the driver's seat in the bumper view) down the road behind.
    m_lookingBack = m_input.m_lookBack && !m_demo && ( m_state == StateE::RACE || m_state == StateE::COUNTDOWN );
    if ( m_lookingBack )
    {
        const Pose p = m_car.pose( track );
        Vec3d      look;
        m_cockpit = false;
        if ( mode >= 2 )
        {
            m_cam.m_pos = poseLocal( p, 0.0f, 1.05f, -0.4f );
            look = track.pointAt( m_car.m_s - 30.0, m_car.m_x, 1.0f );
        }
        else
        {
            Vec3d pos = track.pointAt( m_car.m_s + 4.6, m_car.m_x * 0.9f, 0.0f );
            pos.m_y = std::max( pos.m_y, m_car.m_y ) + 2.4;
            m_cam.m_pos = pos;
            look = track.pointAt( m_car.m_s - 30.0, m_car.m_x * 0.6f, 1.0f );
        }
        m_cam.m_forward = Vector3Normalize( relativeTo( look, m_cam.m_pos ) );
        m_cam.m_up = Vector3Normalize( Vector3Lerp( Vector3{ 0, 1, 0 }, f.m_up, 0.5f ) );
        m_cam.m_fovY = 62.0f;
        m_blur = 0.0f;
        return;
    }
    if ( m_state == StateE::REPLAY && replayCamera() )
    {
        m_cockpit = false;
        return;
    }
    if ( m_state == StateE::GARAGE )
    {   // The showroom: round and round the car.
        m_cockpit = false;
        const Pose  p = m_car.pose( track );
        const float a = m_time * 0.3f;
        const float radius = bike ? 3.7f : 7.0f, high = bike ? 1.35f : 1.7f;
        m_cam.m_pos = poseLocal( p, std::sin( a ) * radius, high + ( bike ? 0.25f : 0.4f ) * std::sin( m_time * 0.21f ),
                                 std::cos( a ) * radius );
        // It stands in the left half, beside the menu (drawGarage()).
        const Vector3 to = Vector3Normalize( relativeTo( poseLocal( p, 0.0f, bike ? 0.75f : 0.9f, 0.0f ), m_cam.m_pos ) );
        const Vector3 right = Vector3Normalize( Vector3CrossProduct( to, p.m_up ) );
        const float   wide = static_cast<float>( GetScreenWidth() ) / std::max( 1.0f, static_cast<float>( GetScreenHeight() ) );
        m_cam.m_fovY = 50.0f;
        m_cam.m_forward = Vector3Normalize(
            Vector3Add( to, Vector3Scale( right, 0.5f * wide * std::tan( 0.5f * m_cam.m_fovY * DEG2RAD ) ) ) );
        m_cam.m_up = p.m_up;
        m_blur = 0.0f;
        return;
    }
    // Shake: kerbs, verge, landings, hits, and a faint tremor at top speed.
    const float shake = m_car.m_shake + std::pow( sn, 3.0f ) * 0.15f;
    if ( shake > 0.001f )
    {
        const float t = m_time;
        const float sx = ( std::sin( t * 37.1f ) * 0.6f + std::sin( t * 61.7f ) * 0.4f ) * shake * 0.07f;
        const float sy = ( std::sin( t * 43.3f ) * 0.6f + std::sin( t * 71.9f ) * 0.4f ) * shake * 0.06f;
        m_cam.m_pos.m_y += static_cast<double>( sy );
        const Vector3 right = Vector3Normalize( Vector3CrossProduct( m_cam.m_forward, m_cam.m_up ) );
        m_cam.m_pos.m_x += static_cast<double>( right.x * sx );
        m_cam.m_pos.m_z += static_cast<double>( right.z * sx );
    }
    m_cam.m_fovY = m_fov;
    m_camInit = true;
    const float blurTarget =
        m_settings.m_speedBlur ? smoothstepf( 0.55f, 1.0f, sn ) * 0.9f + ( m_car.m_boosting ? 0.45f : 0.0f ) : 0.0f;
    m_blur = approach( m_blur, blurTarget, 4.0f, dt );
    m_aberration = 0.0f;   // colour fringes turned bright lamps and stars green; left off
}

EngineState Game::engineState() const
{
    EngineState s;
    s.m_active = !m_demo && m_state != StateE::PAUSED && m_state != StateE::SETTINGS && m_state != StateE::CROSSING &&
                 !garageInDrive();
    s.m_rpm = m_car.m_rpm;
    s.m_throttle = m_car.m_throttle;
    s.m_speed = s.m_active ? m_car.m_speed : 0.0f;
    s.m_slip = s.m_active ? m_car.m_slip : 0.0f;
    s.m_dull = s.m_active && ( m_car.m_habit.m_inFord || m_car.m_inTide ) ? 1.0f : 0.0f;
    s.m_draft = s.m_active ? m_car.m_draft : 0.0f;
    s.m_offroad = s.m_active ? std::max( m_car.m_offroad, m_car.m_unpaved ? 0.5f : 0.0f ) : 0.0f;
    s.m_rumble = s.m_active ? m_car.m_rumble : 0.0f;
    s.m_boost = s.m_active && m_car.m_boosting;
    s.m_limiter = s.m_active && m_car.m_rpm > 0.985f && m_car.m_throttle > 0.5f && !m_car.m_boosting;
    s.m_shifting = m_car.m_shiftTimer > 0.0f;
    s.m_cylinders = m_car.m_spec.m_cylinders;
    s.m_bike = m_car.m_spec.m_bike;
    s.m_wind = m_car.m_spec.m_bike && !m_demo && m_settings.m_camera == 3 ? 1.4f : 1.0f;
    s.m_idle = m_car.m_spec.m_idle;
    s.m_redline = m_car.m_spec.m_redline;
    s.m_bright = m_car.m_spec.m_bright;
    s.m_vtwin = m_car.m_spec.m_bike && chopperKind( m_car.m_spec.m_two );
    s.m_depth = m_car.m_spec.m_two == TwoE::BAGGER ? 0.78f : 1.0f;
    s.m_loud = m_car.m_spec.m_two == TwoE::LONGFORK ? 1.3f : 1.0f;
    s.m_sled = m_car.m_spec.m_sled;
    // (The gravel's grains, quietly, are the crunch of packed snow under the sled's track.)
    if ( s.m_sled ) s.m_offroad = s.m_active && !m_car.m_airborne ? 0.3f : 0.0f;
    return s;
}

void Game::updateAudio()
{
    const EngineState s = engineState();
    const auto buzz = [&]( const EngineState &e )
    {
        m_haptics.steady( e.m_rumble * 0.25f + e.m_offroad * std::min( 1.0f, e.m_speed / 30.0f ) * 0.2f,
                          e.m_rumble * 0.35f );
    };
    buzz( s );
    if ( m_two )
    {
        SeatTurn          turn( *this );
        const EngineState other = engineState();
        buzz( other );
        m_audio.setSecondEngine( &other );
    }
    m_audio.setEngine( s );

    // The place's own sounds: the sea, the wind, the jungle, the city, rain, bridges and tunnels.
    Ambience a;
    if ( !m_demo && ( m_state == StateE::RACE || m_state == StateE::COUNTDOWN ) )
    {
        const BiomeMix  mix = m_track->biomeMix( m_car.m_s );
        const BiomeDef &def = biomeDef( mix.m_t < 0.5f ? mix.m_from : mix.m_to );
        const Terrain  &land = def.m_terrain;
        const uint16_t  flags = m_track->segment( static_cast<long>( m_car.m_s / SegmentLength ) ).m_flags;
        const bool      city = broadRoad( def );
        WeatherE        front = WeatherE::NONE;
        const float     k = frontAt( m_car.m_s, front );
        a.m_surf =
            std::max( land.m_waterLeft, land.m_waterRight ) > 0.5f ? ( land.m_seaLevel > -12.0f ? 1.0f : 0.55f ) : 0.0f;
        a.m_surfPan = clampf( land.m_waterRight - land.m_waterLeft, -1.0f, 1.0f );
        m_traffic.packHeard( m_car, a.m_pack, a.m_packPan, a.m_packPitch );
        a.m_city = city ? 0.85f : hasStreetLamps( def ) ? 0.3f : 0.0f;
        a.m_jungle = city                                   ? 0.0f
                     : def.m_climate == ClimateE::TROPICAL  ? 0.8f
                     : def.m_climate == ClimateE::TEMPERATE ? 0.2f
                                                            : 0.0f;
        a.m_wind =
            ( def.m_climate == ClimateE::ARID   ? 0.7f
              : def.m_climate == ClimateE::COLD ? 0.55f
                                                : 0.22f ) +
            ( front == WeatherE::SANDSTORM || front == WeatherE::SNOW || front == WeatherE::STORM ? 0.6f * k : 0.0f );
        a.m_rain = sceneEnvironment( m_car.m_s ).m_rain;
        {
            // Cicadas in the heat of a dry or southern day, crickets in a warm night, cowbells on Europe's high
            // pastures; none of them in town, in the rain or in the cold.
            const Environment env = sceneEnvironment( m_car.m_s );
            GeoPoint          where;
            const bool        placed = placeLocation( mix.m_t < 0.5f ? mix.m_from : mix.m_to, where );
            const float       phase = seasonClock().phaseAt( m_car.m_s );
            const float winter = phase >= 0.0f ? seasonAt( mix.m_t < 0.5f ? mix.m_from : mix.m_to, phase ).m_winter : 0.0f;
            const bool  mild = winter < 0.2f && env.m_snow < 0.05f && env.m_rain < 0.2f && !city && !def.m_piste &&
                              !( flags & SEG_TUNNEL ) && !def.m_underwater;
            const bool  warm = def.m_climate == ClimateE::ARID || def.m_climate == ClimateE::TROPICAL ||
                              ( placed && std::abs( where.m_lat ) < 46.0f );
            const float night = env.m_headlights;
            a.m_cicadas = mild && warm && def.m_climate != ClimateE::TROPICAL ? 0.8f * ( 1.0f - smoothstepf( 0.2f, 0.6f, night ) ) : 0.0f;
            a.m_crickets = mild && warm ? 0.8f * smoothstepf( 0.4f, 0.8f, night ) : 0.0f;
            const FleetE region = countryInfo( def.m_country ).m_fleet;
            a.m_cowbells = mild && def.m_country && region == FleetE::EUROPE && m_car.m_y > 900.0 && m_car.m_y < 2400.0 &&
                                   night < 0.4f
                               ? 0.7f
                               : 0.0f;
        }
        a.m_bridge = flags & SEG_BRIDGE ? 1.0f : 0.0f;
        if ( flags & SEG_TUNNEL ) a = Ambience{ 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f };
        if ( m_state == StateE::CROSSING )
        {
            // Waves and wind on the ferry; in the train the tunnel rushing past.
            const bool ferry = m_crossing.m_type == CrossingE::FERRY, plane = m_crossing.m_type == CrossingE::PLANE;
            a = Ambience{};
            a.m_surf = ferry ? 1.0f : 0.0f;
            a.m_wind = ferry ? 0.4f : plane ? 0.9f : 0.3f;
            a.m_tunnel = ferry || plane ? 0.0f : 0.8f;
        }
        // Under the sea: the world muffled behind glass and water, the tube's echo, whales.
        const float under = ( biomeDef( mix.m_from ).m_underwater ? 1.0f - mix.m_t : 0.0f ) +
                            ( biomeDef( mix.m_to ).m_underwater ? mix.m_t : 0.0f );
        if ( under > 0.5f )
        {
            a = Ambience{};
            a.m_tunnel = 0.35f;
            a.m_underwater = 1.0f;
        }
    }
    if ( !m_demo && ( m_state == StateE::RACE || m_state == StateE::COUNTDOWN ) )
        for ( const TrafficCar &c : m_traffic.m_cars )
        {
            // An ambulance or a fire engine on its run, louder as it nears.
            if ( !c.m_siren ) continue;
            const float loud =
                clampf( 1.0f - static_cast<float>( std::abs( c.m_s - m_car.m_s ) / SirenRange ), 0.0f, 1.0f );
            if ( loud <= a.m_siren ) continue;
            a.m_siren = loud;
            a.m_sirenPan = clampf( ( c.m_x - m_car.m_x ) / 6.0f, -1.0f, 1.0f );
            a.m_sirenKind = c.m_siren - 1;
            a.m_sirenPitch = doppler( c.m_s < m_car.m_s ? c.m_speed - m_car.m_speed : m_car.m_speed - c.m_speed );
        }
    if ( !m_demo && m_police.m_state == PoliceStateE::CHASE )
    {
        // The siren of the patrol car behind, louder as it nears.
        a.m_siren = clampf( 1.0f - static_cast<float>( std::abs( m_police.gap( m_car.m_s ) ) ) / 600.0f, 0.0f, 1.0f );
        a.m_sirenPan = clampf( ( m_police.m_x - m_car.m_x ) / 6.0f, -1.0f, 1.0f );
        a.m_sirenKind = m_police.m_siren;
        a.m_sirenPitch =
            doppler( m_police.m_s < m_car.m_s ? m_police.m_speed - m_car.m_speed : m_car.m_speed - m_police.m_speed );
    }
    // Metal on the road: as long as a two-wheeler near by scrapes along.
    if ( m_state == StateE::RACE || m_state == StateE::REPLAY )
        for ( const TrafficCar &c : m_traffic.m_cars )
        {
            const float sliding = std::sqrt( c.m_speed * c.m_speed + c.m_vx * c.m_vx );
            if ( !c.m_down || c.m_lift >= 0.03f || sliding < 0.5f ) continue;
            const float near = clampf( 1.0f - static_cast<float>( std::abs( c.m_s - m_car.m_s ) ) / 60.0f, 0.0f, 1.0f );
            a.m_scrape = std::max( a.m_scrape, near * clampf( sliding / 8.0f, 0.0f, 1.0f ) );
        }
    if ( m_car.fallen() && s.m_active ) a.m_scrape = std::max( a.m_scrape, clampf( m_car.m_speed / 8.0f, 0.0f, 1.0f ) );
    m_audio.setAmbience( a );
    updatePlaceSounds();

    // The soundtrack's mood: tension when time runs short or the finish nears, drive with the speed.
    float tension = 0.0f;
    if ( !m_demo && m_state == StateE::RACE )
    {
        if ( m_setup.m_race )
            tension =
                m_finished ? 0.0f : smoothstepf( 1200.0f, 300.0f, static_cast<float>( m_race.m_finishS - m_car.m_s ) );
        else if ( !m_timeUp && !m_finishedTrack )
            tension = smoothstepf( 12.0f, 4.0f, m_timeLeft );
    }
    m_audio.setMood( tension, m_demo ? 0.6f : m_car.m_speed / m_car.m_spec.m_topSpeed );
}

void Game::updatePlaceSounds()
{
    if ( m_demo || ( m_state != StateE::RACE && m_state != StateE::COUNTDOWN ) || !m_track )
    {
        m_soundStage.clear();
        m_audio.setPlaceSounds( SoundFeeds{} );
        return;
    }
    // The sources of the road around the car, worked out anew every couple of hundred metres.
    const long cell = static_cast<long>( m_car.m_s / SoundCell );
    if ( m_soundData != dataGeneration() )
    {
        m_soundPlaces.clear();
        m_soundData = dataGeneration();
        m_soundCell = -1;
    }
    if ( cell != m_soundCell || m_soundSeed != m_track->seed() )
    {
        m_soundCell = cell;
        m_soundSeed = m_track->seed();
        m_soundSources.clear();
        soundSources( m_soundSeed, m_car.m_s - SoundReachMost, m_car.m_s + SoundReachMost + SoundCell,
                      [this]( double s ) -> const SoundPlace &
                      {
                          const BiomeMix  mix = m_track->biomeMix( s );
                          const BiomeDef &def = biomeDef( mix.m_t < 0.5f ? mix.m_from : mix.m_to );
                          const auto      it = m_soundPlaces.find( &def );
                          return it != m_soundPlaces.end() ? it->second
                                                           : m_soundPlaces.emplace( &def, soundPlaceOf( def ) ).first->second;
                      },
                      m_soundSources );
    }
    const Environment env = sceneEnvironment( m_car.m_s );
    const BiomeMix    mix = m_track->biomeMix( m_car.m_s );
    const Segment    &seg = m_track->segment( static_cast<long>( m_car.m_s / SegmentLength ) );
    SoundEar          ear;
    ear.m_s = m_car.m_s;
    ear.m_x = m_car.m_x;
    ear.m_speed = m_car.m_speed;
    ear.m_halfWidth = seg.m_halfWidth;
    ear.m_time = soundTime( m_hour, env.m_stars, env.m_sunElevation );
    ear.m_tunnel = seg.m_flags & SEG_TUNNEL ? 1.0f : 0.0f;
    ear.m_under = biomeDef( mix.m_t < 0.5f ? mix.m_from : mix.m_to ).m_underwater ? 1.0f : 0.0f;
    ear.m_rain = env.m_rain;
    m_audio.setPlaceSounds( m_soundStage.update( m_soundSources, ear ) );
}

}   // namespace sunstreak
