/**
 * @file TestMain.cpp
 * @brief Core tests without a window: the generator's determinism and bounds, the stage order, the car's physics,
 *        the track code.
 * @author Rene Weller
 */
#include "Flora.h"
#include "Achievements.h"
#include "Air.h"
#include "Animals.h"
#include "Round.h"
#include "Audio.h"
#include "Architecture.h"
#include "Streetscape.h"
#include "StreetBake.h"
#include "Car.h"
#include "CareerTests.h"
#include "Climate.h"
#include "Clubs.h"
#include "Config.h"
#include "Crash.h"
#include "Critters.h"
#include "Games.h"
#include "Guide.h"
#include "FieldWork.h"
#include "FarmPlace.h"
#include "Data.h"
#include "SnowPlough.h"
#include "Customs.h"
#include "Drives.h"
#include "Festival.h"
#include "Fields.h"
#include "Local.h"
#include "Everyday.h"
#include "Game.h"
#include "Hero.h"
#include "LevelCrossing.h"
#include "LevelCrossingBake.h"
#include "Life.h"
#include "Pavement.h"
#include "Motorway.h"
#include "Park.h"
#include "Passenger.h"
#include "Peaks.h"
#include "Pedestrians.h"
#include "People.h"
#include "Phrases.h"
#include "PlaceSounds.h"
#include "PisteFleet.h"
#include "PlateDraw.h"
#include "Lang.h"
#include "LangTest.h"
#include "RegionDump.h"
#include "RouteTests.h"
#include "SplitTests.h"
#include "SeaRoadTests.h"
#include "SledTests.h"
#include "Police.h"
#include "Race.h"
#include "League.h"
#include "Records.h"
#include "RadioPlaces.h"
#include "MusicRegions.h"
#include "StationData.h"
#include "Music.h"
#include "Relief.h"
#include "Regions.h"
#include "Riders.h"
#include "RoadHabits.h"
#include "Rockers.h"
#include "Rocks.h"
#include "ScriptNames.h"
#include "EndWall.h"
#include "Homes.h"
#include "Shops.h"
#include "SideStreet.h"
#include "Spectacle.h"
#include "Track.h"
#include "Traces.h"
#include "Trees.h"
#include "Vehicles.h"
#include "VectorFont.h"
#include "Train.h"
#include "Upkeep.h"
#include "Upload.h"
#include "Verge.h"
#include "World.h"
#include "Waterfront.h"

#include <array>
#include <thread>
#include <tuple>
#include <map>
#include <memory>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cctype>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>

namespace
{

int g_failures = 0;   ///< failed checks

/**
 * @brief Records a check.
 * @param[in] ok    the result
 * @param[in] what  what was checked
 */
void check( bool ok, const char *what )
{
    // What took longer than a second and a half since the last check says so: where the tests' time goes.
    static auto last = std::chrono::steady_clock::now();
    const auto  now = std::chrono::steady_clock::now();
    const float took = std::chrono::duration<float>( now - last ).count();
    last = now;
    if ( took > 1.5f ) std::printf( "      [%.1f s]\n", took );
    std::printf( "%s  %s\n", ok ? "ok  " : "FAIL", what );
    if ( !ok ) ++g_failures;
}

/**
 * @brief A minute of a car's drive under a fixed input, with a crash and a collision: where it ends, and the sum of where
 *        it was on the way.
 * @param[in] car  which car
 * @return distance, offset, speed and the sum of all three over the steps
 */
std::array<double, 4> fixedDrive( int car )
{
    using namespace sunstreak;
    TrackParams p;
    p.m_biome = static_cast<int>( BiomeE::NEON );   // (no place of the world tour, whose way changes with its places)
    Track     t( 4242, p );
    PlayerCar c;
    c.reset( carSpec( car ), StartLine, 0.0f, t );
    double sum = 0.0;
    for ( int i = 0; i < 120 * 60; ++i )
    {
        t.generateTo( c.m_s + 500.0 );
        CarInput in;
        in.m_throttle = i % 1700 < 1500 ? 1.0f : 0.0f;
        in.m_brake = i % 1700 >= 1550 ? 0.8f : 0.0f;
        in.m_boost = i % 900 < 200;
        in.m_steer = clampf( -c.m_x * 0.3f + c.m_drift / std::max( 1.0f, steerLimit( c.m_speed, c.m_spec.m_topSpeed ) ) +
                                 0.4f * std::sin( static_cast<float>( i ) * 0.01f ),
                             -1.0f, 1.0f );
        c.m_rain = i > 3000 && i < 4000 ? 0.8f : 0.0f;
        if ( i == 2500 ) c.crash( 0.3f, 0.5f );
        if ( i == 5000 ) c.impact( -14.0f, 3.0f, 0.8f );
        c.update( in, t, 1.0f / 120.0f, false );
        sum += c.m_s * 1e-3 + static_cast<double>( c.m_x ) + static_cast<double>( c.m_speed );
    }
    return { c.m_s, static_cast<double>( c.m_x ), static_cast<double>( c.m_speed ), sum };
}

/**
 * @brief Whether a car's state is made of numbers.
 * @param[in] c  the car
 * @return true if it is
 */
bool allFinite( const sunstreak::PlayerCar &c )
{
    return std::isfinite( c.m_s ) && std::isfinite( c.m_x ) && std::isfinite( c.m_y ) && std::isfinite( c.m_speed ) &&
           std::isfinite( c.m_lean ) && std::isfinite( c.m_wheelie ) && std::isfinite( c.m_spin ) &&
           std::isfinite( c.m_yawVisual );
}

/** @brief How a drive along a winding road went. */
struct DriveRun
{
    float m_fastest = 0.0f;   ///< m/s
    float m_widest = 0.0f;    ///< the farthest from the middle of the road (m)
    float m_leaned = 0.0f;    ///< the most leaned (rad)
    int   m_wrong = 0;        ///< steps leaned out of a bend that pulls hard
    int   m_bends = 0;        ///< steps in such a bend
    bool  m_finite = true;    ///< numbers all the way
};

/**
 * @brief Forty seconds flat out along a winding road.
 * @param[in] spec  what is driven
 * @return how it went
 */
DriveRun windingDrive( const sunstreak::CarSpec &spec )
{
    using namespace sunstreak;
    TrackParams p;   // (one winding place, whatever places the world has)
    p.m_biome = biomeId( "TUSCANY" );
    p.m_curvy = 7;
    p.m_sharp = 2;
    Track     t( 4242, p );
    PlayerCar c;
    c.reset( spec, StartLine, 0.0f, t );
    DriveRun run;
    float    held = 0.0f;
    for ( int i = 0; i < 120 * 40; ++i )
    {
        t.generateTo( c.m_s + 500.0 );
        CarInput in;
        in.m_throttle = 1.0f;
        in.m_steer = clampf( -c.m_x * 0.3f + c.m_drift / std::max( 1.0f, steerLimit( c.m_speed, spec.m_topSpeed ) ), -1.0f,
                             1.0f );
        c.update( in, t, 1.0f / 120.0f, false );
        const float pull = t.frameAt( c.m_s ).m_curve * c.m_speed * c.m_speed;
        held = std::abs( pull ) > 6.0f && ( held == 0.0f || ( held > 0.0f ) == ( pull > 0.0f ) )
                   ? held + std::copysign( 1.0f / 120.0f, pull )
                   : 0.0f;
        if ( std::abs( held ) > 0.6f )
        {
            ++run.m_bends;
            if ( c.m_lean * held <= 0.0f ) ++run.m_wrong;
        }
        run.m_fastest = std::max( run.m_fastest, c.m_speed );
        run.m_widest = std::max( run.m_widest, std::abs( c.m_x ) );
        run.m_leaned = std::max( run.m_leaned, std::abs( c.m_lean ) );
        run.m_finite = run.m_finite && allFinite( c );
    }
    return run;
}

/** @brief Round things get the sides their size asks for; square and hexagonal ones keep theirs. */
void roundTests()
{
    check( sunstreak::roundSides( 1.0f, 4 ) == 4 && sunstreak::roundSides( 1.0f, 6 ) == 6 && sunstreak::roundSides( 0.03f, 8 ) == 8,
           "what is written square, hexagonal or tiny keeps its sides" );
    check( sunstreak::roundSides( 0.2f, 8 ) >= 10 && sunstreak::roundSides( 5.0f, 8 ) == 20 && sunstreak::roundSides( 0.4f, 24 ) == 24,
           "round things get more sides with their size, never fewer than written" );
}

/** @brief The motorcycles: how they are ridden, fall and are drawn, and that the cars drive as they did. */
void motorcycleTests()
{
    using namespace sunstreak;
    const float dt = 1.0f / 120.0f;
    {
        // Stored from the code before the motorcycles; another compiler rounds a little otherwise.
        const double ref[2][4] = { { 3060.8645385008945, 0.73962140083312988, 56.774204254150391, 373201.85040035285 },
                                   { 3043.9057841530644, 0.71175652742385864, 55.583553314208984, 371179.40688978718 } };
        bool         same = true;
        for ( int k = 0; k < 2; ++k )
        {
            const auto r = fixedDrive( k * 3 );
            for ( size_t v = 0; v < 4; ++v )
#ifdef _MSC_VER
                same = same && r[v] == ref[k][v];
#else
                same = same && std::abs( r[v] - ref[k][v] ) < 1e-2 * std::max( 1.0, std::abs( ref[k][v] ) );
#endif
        }
        check( same, "the cars drive as they did before the motorcycles" );
    }
    {
        bool fast = true, holds = true, leans = true, finite = true;
        for ( int i = CarCount; i < DriveCount; ++i )
        {
            const CarSpec &spec = carSpec( i );
            CarSpec        asCar = spec;
            asCar.m_bike = false;
            const DriveRun bike = windingDrive( spec ), car = windingDrive( asCar );
            std::printf( "      %-12s %3.0f km/h, %.1f m from the middle (as a car %.1f), lean %.0f deg, out of %d/%d\n",
                         spec.m_name, bike.m_fastest * 3.6f, bike.m_widest, car.m_widest, bike.m_leaned * RAD2DEG,
                         bike.m_wrong, bike.m_bends );
            fast = fast && bike.m_fastest > 0.9f * spec.m_topSpeed;
            holds = holds && bike.m_widest < car.m_widest + 0.8f;
            leans = leans && bike.m_bends > 100 && bike.m_wrong < bike.m_bends / 50 &&
                    bike.m_leaned <= bikeLeanMax( spec.m_two ) + 1e-3f && car.m_leaned == 0.0f;
            finite = finite && bike.m_finite;
        }
        check( fast, "every motorcycle reaches 90 % of its top speed" );
        check( holds, "and holds a fast bend as a car of the same grip does" );
        check( leans, "it leans into the bend, no further than its kind" );
        check( finite, "and nothing is not a number" );
    }
    {
        // A straight road: the lean goes back to nothing.
        TrackParams p;
        p.m_curvy = 0;
        p.m_sharp = 0;
        Track     t( 77, p );
        PlayerCar c;
        c.reset( carSpec( DriveCount - 1 ), StartLine, 0.0f, t );
        c.m_speed = 40.0f;
        CarInput in;
        in.m_throttle = 0.3f;
        for ( int i = 0; i < 90; ++i )
        {
            t.generateTo( c.m_s + 500.0 );
            in.m_steer = 0.6f;
            c.update( in, t, dt, false );
        }
        const float over = c.m_lean;
        float       straight = 0.0f, after = 1.0f;
        for ( int i = 0; i < 120 * 10; ++i )
        {
            t.generateTo( c.m_s + 500.0 );
            in.m_steer = clampf( -c.m_x * 0.1f + c.m_drift / steerLimit( c.m_speed, c.m_spec.m_topSpeed ), -0.3f, 0.3f );
            c.update( in, t, dt, false );
            straight = std::abs( t.frameAt( c.m_s ).m_curve ) < 1e-4f && std::abs( c.m_x ) < 1.0f ? straight + dt : 0.0f;
            if ( straight > 1.5f ) after = std::min( after, std::abs( c.m_lean ) );
        }
        check( over > 0.1f && after < 0.05f, "lean follows the steering and returns to upright on the straight" );
    }
    {
        // Head-on: off, and three seconds later upright on the road again.
        Track     t( 4242 );
        PlayerCar c;
        c.reset( carSpec( CarCount + 1 ), 2000.0, 1.5f, t );
        c.m_speed = 45.0f;
        t.generateTo( 3000.0 );
        const bool hit = c.impact( -30.0f, 2.0f, 1.0f, true );
        const bool off = c.fallen() && c.m_eventFall;
        CarInput   in;
        in.m_throttle = 1.0f;
        in.m_steer = 1.0f;
        bool  finite = true, back = false;
        float lies = 0.0f, resumed = 0.0f;
        for ( int i = 0; i < 360; ++i )
        {
            c.update( in, t, dt, false );
            if ( c.fallen() ) lies = std::max( lies, std::abs( c.m_lean ) );
            if ( c.m_eventRemount )
            {
                back = !c.fallen() && c.m_lean == 0.0f && std::abs( c.m_x ) < t.segment( static_cast<long>( c.m_s / SegmentLength ) ).m_halfWidth + 3.0f;
                resumed = c.m_speed;
                c.m_x = 1.5f;
                in.m_steer = 0.0f;
                c.crash( 0.2f, 0.0f );   // (still blinking: nothing happens)
                back = back && !c.fallen();
            }
            finite = finite && allFinite( c );
        }
        std::printf( "      lay at %.0f deg, on again at %.0f km/h, then %.0f km/h\n", lies * RAD2DEG, resumed * 3.6f,
                     c.m_speed * 3.6f );
        check( hit && off && lies > 1.0f, "a head-on crash throws the rider" );
        check( back && resumed > 5.0f && c.m_speed > resumed && finite, "and soon the machine is ridden on" );
        Traffic traffic;
        traffic.throwRider( Look{}, WHITE, 100.0, 1.0f, 20.0f, 2.0f );
        const bool thrown = traffic.m_riders.size() == 1 && traffic.m_riders[0].m_player;
        traffic.removePlayerRiders();
        check( thrown && traffic.m_riders.empty(), "the player's rider is thrown and fetched back" );
        CarSpec quick = carSpec( 0 ), slow = carSpec( DriveCount - 1 );
        for ( int i = CarCount; i < DriveCount; ++i )
            if ( carSpec( i ).m_topSpeed < slow.m_topSpeed ) slow = carSpec( i );
        check( stageTimeFactor( quick ) == 1.0f && stageTimeFactor( slow ) > 1.0f && stageTimeFactor( slow ) <= 1.25f,
               "a slower motorcycle gets more time for a stage, a car the same as ever" );
    }
    {
        // A ghost ridden on a motorcycle.
        const std::string dir = ( std::filesystem::temp_directory_path() / "sunstreak_bike_ghost" ).string();
        Ghost             g;
        g.startRecording();
        PlayerCar c;
        c.m_spec = carSpec( DriveCount - 1 );
        for ( int i = 0; i < 40; ++i )
        {
            c.m_s = 100.0 + i;
            g.record( 0.2f * static_cast<float>( i ), c );
        }
        const bool saved = g.saveIfBest( dir, "TEST-BIKE", 1.0, DriveCount - 1, 2 );
        Ghost      back;
        double     s = 0.0;
        float      x = 0.0f, yaw = 0.0f;
        const bool loaded = back.load( dir, "TEST-BIKE" ) && back.at( 1.0f, s, x, yaw );
        check( saved && loaded && back.m_car == DriveCount - 1 && carSpec( back.m_car ).m_bike,
               "a motorcycle's ghost saves and loads" );
        std::error_code ec;
        std::filesystem::remove_all( dir, ec );
    }
    {
        // Loudness: the motorcycles' engines among the cars'.
        auto level = []( const CarSpec &spec, float rpm, float &peak )
        {
            EngineState s;
            s.m_active = true;
            s.m_rpm = rpm;
            s.m_throttle = 0.8f;
            s.m_cylinders = spec.m_cylinders;
            s.m_idle = spec.m_idle;
            s.m_redline = spec.m_redline;
            s.m_bright = spec.m_bright;
            s.m_bike = spec.m_bike;
            double sum = 0.0;
            const std::vector<float> out = Audio::renderEngineAlone( s, 1.5f );
            for ( float v : out )
            {
                sum += static_cast<double>( v ) * v;
                peak = std::max( peak, std::abs( v ) );
            }
            return static_cast<float>( std::sqrt( sum / static_cast<double>( out.size() ) ) );
        };
        bool fits = true;
        for ( float rpm : { 0.12f, 0.55f, 0.95f } )
        {
            float quietest = 10.0f, loudest = 0.0f, peak = 0.0f;
            for ( int i = 0; i < CarCount; ++i )
            {
                const float rms = level( carSpec( i ), rpm, peak );
                quietest = std::min( quietest, rms );
                loudest = std::max( loudest, rms );
            }
            std::printf( "      revs %.2f: cars RMS %.3f..%.3f peak %.2f; motorcycles", rpm, quietest, loudest, peak );
            for ( int i = CarCount; i < DriveCount; ++i )
            {
                float       own = 0.0f;
                const float rms = level( carSpec( i ), rpm, own );
                std::printf( " %.3f/%.2f", rms, own );
                fits = fits && rms > 0.5f * quietest && rms < 1.25f * loudest && own <= std::max( peak * 1.25f, 0.9f );
            }
            std::printf( "\n" );
        }
        check( fits, "a motorcycle's engine is about as loud as a car's" );
    }
}

}   // namespace

/**
 * @brief Prints a hash over the triangles of the first chunks of five places, seed 1234: what is baked from the same
 *        data and seed must not depend on how or when the models were built.
 * @return 0
 */
int printBakeHashes()
{
    using namespace sunstreak;
    Models models;
    models.buildPropModels();
    World world;
    world.init( &models );
    TrackParams params;
    params.m_biome = SceneryWorld;
    for ( const char *want : { "PARIS", "BLACK_FOREST", "CAIRO", "KRUGER", "TOKYO" } )
        for ( int b = 0; b < biomeCount(); ++b )
        {
            if ( std::string( biomeKey( static_cast<BiomeE>( b ) ) ) != want ) continue;
            Track track( 1234, params, b );
            track.generateTo( 4000.0 );
            uint64_t h = 1469598103934665603ull;
            size_t   triangles = 0;
            auto     mix = [&h]( const void *data, size_t size )
            {
                for ( size_t i = 0; i < size; ++i ) h = ( h ^ static_cast<const unsigned char *>( data )[i] ) * 1099511628211ull;
            };
            for ( long q = 0; q < 10; ++q )
            {
                BakedChunk c;
                c.m_index = q;
                world.bake( track, c );
                for ( const MeshBuilder *m : { &c.m_ground, &c.m_props, &c.m_scenery, &c.m_sceneryFar, &c.m_glass, &c.m_decals,
                                               &c.m_life, &c.m_lifeFair } )
                {
                    triangles += m->triangleCount();
                    mix( m->positions().data(), m->positions().size() * sizeof( float ) );
                    mix( m->normals().data(), m->normals().size() * sizeof( float ) );
                    mix( m->colors().data(), m->colors().size() );
                    mix( m->materials().data(), m->materials().size() * sizeof( float ) );
                }
                const size_t counts[2] = { c.m_movers.size(), c.m_colliders.size() };
                mix( counts, sizeof( counts ) );
            }
            std::printf( "%-14s %zu triangles  hash %016llx\n", want, triangles, static_cast<unsigned long long>( h ) );
        }
    return 0;
}

// "--station", in StationTool.cpp, where it is documented.
int stationTool( int argc, char **argv );

/**
 * @brief Renders 30 s of every regional station and of five others into WAV files, two seeds each, without any sound
 *        device, and prints what each station costs to render.
 * @param[in] folder  where the files go
 * @return 0, or 1 if one could not be written
 */
int writeRadio( const char *folder )
{
    using namespace sunstreak;
    std::filesystem::create_directories( folder );
    const int picked[] = { 0, 10, 13, 19, 25 };
    bool      ok = true;
    for ( int station = 0; station < stationCount(); ++station )
    {
        const bool wanted = station >= ClassicStations ||
                            std::find( std::begin( picked ), std::end( picked ), station ) != std::end( picked );
        for ( int seed = 0; seed < 2; ++seed )
        {
            const auto  from = std::chrono::steady_clock::now();
            auto        wave = renderStation( 4711 + static_cast<uint64_t>( station + 100 * seed ), station, 30.0f );
            const double took = std::chrono::duration<double>( std::chrono::steady_clock::now() - from ).count();
            if ( seed == 0 ) std::printf( "cost %d %s %.3f\n", station, stationName( station ), took );
            if ( !wanted ) break;
            Wave w{};
            w.frameCount = static_cast<unsigned>( wave.size() / 2 );
            w.sampleRate = 48000;
            w.sampleSize = 32;
            w.channels = 2;
            w.data = wave.data();
            std::string name = stationName( station );
            std::replace( name.begin(), name.end(), ' ', '_' );
            ok = ExportWave( w, ( std::string( folder ) + "/" + std::to_string( station ) + "-" + name + "-" +
                                  std::to_string( seed ) + ".wav" )
                                    .c_str() ) &&
                 ok;
        }
    }
    // How many of the tunes' notes left the scale.
    for ( int station = ClassicStations; station < stationCount(); ++station )
    {
        auto synth = std::make_unique<MusicSynth>();
        synth->request( 4711 + static_cast<uint64_t>( station ), station );
        float l = 0.0f, r = 0.0f;
        for ( int i = 0; i < 48000 * 60; ++i ) synth->tick( l, r );
        std::printf( "notes %d %s %d outside %d bpm %.0f\n", station, stationName( station ),
                     synth->regionBand().m_notes, synth->regionBand().m_notesOut, synth->regionBand().bpm() );
    }
    return ok ? 0 : 1;
}

/**
 * @brief Prints what the models take in memory, and how the data shapes pile up over a long drive round the world (they
 *        are built on first use and kept).
 * @return 0
 */
int printMemory()
{
    using namespace sunstreak;
    std::fputs( modelMemoryReport().c_str(), stdout );
    Models models;
    models.buildPropModels();
    World world;
    world.init( &models );
    TrackParams params;
    params.m_biome = SceneryWorld;
    Track track( 1234, params, 0 );
    long  q = 0;
    for ( const int km : { 5, 20, 50, 100, 200 } )
    {
        const long last = static_cast<long>( km * 1000.0 / ChunkLength );
        track.generateTo( km * 1000.0 + 2000.0 );
        for ( ; q < last; ++q )
        {
            BakedChunk c;
            c.m_index = q;
            world.bake( track, c );
        }
        size_t       bytes = 0;
        const size_t n = models.shapesBuilt( bytes );
        std::printf( "after %3d km: %zu data shapes built, %.1f MB\n", km, n, static_cast<double>( bytes ) / 1048576.0 );
    }
    return 0;
}

/**
 * @brief Bakes the first 24 chunks of places and prints a hash of all their vertex data, their triangles and the time,
 *        to compare the world before and after a change.
 * @param[in] n      how many places
 * @param[in] names  their IDs
 * @return 0, or 1 for an unknown place
 */
static int bakeReport( int n, char **names )
{
    using namespace sunstreak;
    Models models;
    models.buildPropModels();
    for ( int i = 0; i < n; ++i )
    {
        const int id = biomeId( names[i] );
        if ( id < 0 ) return 1;
        TrackParams params;
        params.m_biome = id;
        uint64_t hash = 0;
        size_t   ground = 0, all = 0, most = 0;
        double   ms = 1e18;
        for ( int round = 0; round < 3; ++round )
        {
            Track track( 3, params );
            World world;
            world.init( &models );
            world.m_seasons.m_today = 0.45f;
            hash = 1469598103934665603ull;
            ground = all = most = 0;
            const auto t0 = std::chrono::steady_clock::now();
            for ( long q = 0; q < 24; ++q )
            {
                BakedChunk c;
                c.m_index = q;
                world.bake( track, c );
                size_t tris = 0;
                for ( const MeshBuilder *m : { &c.m_ground, &c.m_props, &c.m_scenery, &c.m_sceneryFar, &c.m_glass, &c.m_decals,
                                               &c.m_life, &c.m_lifeFair } )
                {
                    hash = m->contentHash( hash );
                    tris += m->triangleCount();
                }
                ground += c.m_ground.triangleCount();
                all += tris;
                most = std::max( most, tris );
            }
            ms = std::min( ms, std::chrono::duration<double, std::milli>( std::chrono::steady_clock::now() - t0 ).count() );
        }
        std::printf( "%-20s hash %016llx ground %zu all %zu most %zu ms/chunk %.2f\n", names[i],
                     static_cast<unsigned long long>( hash ), ground / 24, all / 24, most, ms / 24.0 );
        // Where a canyon or a rock wall stands, every 100 m: its share 0..9 and its height 700 m out ('.' none, 'T' tunnel
        // or bridge, '~' a bend).
        if ( !hasRelief( biomeDef( static_cast<BiomeE>( id ) ) ) ) continue;
        Track track( 3, params );
        track.generateTo( 9000.0 );
        for ( int s = 0; s < 2; ++s )
        {
            std::printf( "    %s ", s == 0 ? "left " : "right" );
            for ( long j = 0; j < 640; j += 20 )
            {
                const Segment &g = track.segment( j );
                const float    f = reliefAt( track, j, s ).m_f;
                std::printf( "%c%c", g.m_flags & ( SEG_TUNNEL | SEG_BRIDGE | SEG_FORK ) ? 'T'
                                     : f <= 0.0f                                       ? '.'
                                                  : static_cast<char>( '0' + static_cast<int>( f * 9.0f ) ),
                             std::abs( g.m_curve ) > 0.002f ? '~' : ' ' );
            }
            std::printf( "\n" );
        }
    }
    return 0;
}

/** @brief What one run beside or against a club's pack came to. */
struct PackRun
{
    int   m_overlaps = 0;    ///< steps in which two vehicles stood in each other
    float m_spread = 0.0f;   ///< the longest the pack got after its first ten seconds (m)
    float m_off = 0.0f;      ///< how often a machine was off its file (share of all looks)
    int   m_wrong = 0;       ///< looks at a machine on the wrong half of the road
    float m_lean = 0.0f;     ///< the most one leaned (rad)
    float m_stood = 0.0f;    ///< seconds the clock stood
    int   m_joined = 0;      ///< times the player rode with them
    int   m_km = 0;          ///< kilometres together
    int   m_respect = 0;     ///< times passed with respect
    int   m_wronged = 0;     ///< times one was knocked down
    int   m_ahead = 0;       ///< times announced
    int   m_slots = 0;       ///< machines at the start
    int   m_left = 0;        ///< and still in the pack at the end
    bool  m_horn = false;    ///< a horn sounded after a knock
};

/** @brief What the player does in a run with a pack. */
enum class PackPlayE
{
    AWAY,    ///< far behind: the pack alone, behind a slow lorry
    RIDE,    ///< keeps behind the last of them at their pace
    PASS,    ///< passes them in the other lane
    KNOCK,   ///< drives into the last of them
};

/**
 * @brief Simulates a club's pack with a player.
 * @param[in] play     what the player does
 * @param[in] car      the player's vehicle
 * @param[in] seconds  how long
 * @return what came of it
 */
PackRun packRun( PackPlayE play, int car, float seconds )
{
    using namespace sunstreak;
    Models models;
    models.layoutTraffic();   // slots only: a two-wheeler knows its size from the start
    VehicleModel lorry;
    lorry.m_length = 12.0f;
    lorry.m_width = 2.5f;
    lorry.m_truck = true;
    lorry.m_mass = 18000.0f;
    models.m_traffic.push_back( lorry );
    TrackParams p;
    p.m_biome = biomeId( "ROUTE_66" );
    Track road( 5, p );
    road.generateTo( 40000.0 );
    PlayerCar me;
    me.reset( carSpec( car ), StartLine + 200.0, 0.0f, road );
    Traffic traffic;
    traffic.reset( 11, me.m_s );
    traffic.m_density = 0.0f;
    traffic.m_oncoming = 2;
    traffic.packNow( 0, 80.0 );
    TrafficEvents first;
    traffic.update( 1.0f / 60.0f, road, me, models, first );
    PackRun out;
    if ( traffic.m_packs.empty() ) return out;
    int lane = 0, looks = 0, stray = 0;
    for ( const TrafficCar &c : traffic.m_cars )
        if ( c.m_pack != 0 ) lane = c.m_lane;
    out.m_ahead = first.m_packAhead >= 0 ? 1 : 0;
    for ( const TrafficCar &c : traffic.m_cars ) out.m_slots += c.m_pack != 0 ? 1 : 0;
    if ( play == PackPlayE::AWAY )
    {
        TrafficCar slow;
        slow.m_model = static_cast<int>( models.m_traffic.size() ) - 1;
        slow.m_lane = lane;
        slow.m_s = traffic.m_packs[0].m_s + 90.0;
        slow.m_x = road.segment( static_cast<long>( slow.m_s / SegmentLength ) ).laneX( lane );
        slow.m_cruise = slow.m_speed = 11.0f;
        slow.m_length = lorry.m_length;
        slow.m_width = lorry.m_width;
        traffic.m_cars.push_back( slow );
    }
    float time = 0.0f;
    for ( ; time < seconds && !traffic.m_packs.empty(); time += 1.0f / 60.0f )
    {
        const Pack &pack = traffic.m_packs[0];
        double      rear = 1e12, front = -1e12;
        float       rearX = 0.0f, rearLength = 0.0f;
        for ( const TrafficCar &c : traffic.m_cars )
        {
            if ( c.m_pack == 0 ) continue;
            front = std::max( front, c.m_s );
            if ( c.m_s < rear ) rear = c.m_s, rearX = c.m_x, rearLength = c.m_length;
        }
        const Segment &seg = road.segment( static_cast<long>( me.m_s / SegmentLength ) );
        for ( const TrafficCar &c : traffic.m_cars )
            if ( c.m_pack != 0 ) lane = c.m_lane;
        if ( play == PackPlayE::AWAY )
        {
            me.m_s = rear - 150.0;
            me.m_x = -20.0f;
            me.m_speed = pack.m_speed;
        }
        else if ( play == PackPlayE::RIDE )
        {
            me.m_speed = pack.m_speed;
            me.m_s = rear - 7.0;
            me.m_x = seg.laneX( lane );
        }
        else if ( play == PackPlayE::PASS )
        {
            if ( time == 0.0f ) me.m_s = rear - 60.0;
            me.m_speed = pack.m_speed + 14.0f;
            me.m_x = seg.laneX( lane == 0 ? 1 : lane - 1 );
            me.m_s += static_cast<double>( me.m_speed ) / 60.0;
        }
        else
        {
            me.m_speed = pack.m_speed + 12.0f;
            // Into its back by 0.3 m, from both lengths and with the way it makes in this step.
            const double step = static_cast<double>( pack.m_speed ) / 60.0;
            const double touch = 0.5 * static_cast<double>( me.m_spec.m_length + rearLength );
            me.m_s = out.m_wronged ? me.m_s + step : rear + step - touch + 0.3;
            me.m_x = out.m_wronged ? seg.laneX( lane == 0 ? 1 : lane - 1 ) : rearX;
            if ( out.m_wronged ) me.m_speed = pack.m_speed;
        }
        me.m_vx = 0.0f;
        TrafficEvents ev;
        traffic.update( 1.0f / 60.0f, road, me, models, ev );
        out.m_joined += ev.m_packJoined >= 0 ? 1 : 0;
        out.m_km += ev.m_packKilometres;
        out.m_respect += ev.m_packRespect >= 0 ? 1 : 0;
        out.m_wronged += ev.m_packWronged >= 0 ? 1 : 0;
        out.m_ahead += ev.m_packAhead >= 0 ? 1 : 0;
        out.m_horn = out.m_horn || ( out.m_wronged && ev.m_horn > 0.0f );
        out.m_stood += traffic.m_standing ? 1.0f / 60.0f : 0.0f;
        rear = 1e12, front = -1e12;
        out.m_left = 0;
        for ( size_t i = 0; i < traffic.m_cars.size(); ++i )
        {
            const TrafficCar &a = traffic.m_cars[i];
            for ( size_t k = i + 1; k < traffic.m_cars.size() && play == PackPlayE::AWAY; ++k )
            {
                const TrafficCar &b = traffic.m_cars[k];
                if ( std::abs( a.m_s - b.m_s ) < 0.5 * ( a.m_length + b.m_length ) - 0.15 &&
                     std::abs( a.m_x - b.m_x ) < 0.5f * ( a.m_width + b.m_width ) - 0.1f )
                    ++out.m_overlaps;
            }
            if ( a.m_pack == 0 ) continue;
            ++out.m_left;
            front = std::max( front, a.m_s );
            rear = std::min( rear, a.m_s );
            // (From the lane it has now: before roadworks a pack moves over together.)
            const Segment &s = road.segment( static_cast<long>( a.m_s / SegmentLength ) );
            ++looks;
            stray += std::abs( a.m_x - s.laneX( a.m_lane ) ) > 1.2f ? 1 : 0;
            int from = 0, to = -1;
            if ( traffic.oncomingLanes( road, s, from, to ) > 0 && a.m_lane >= from && a.m_lane <= to )
                ++out.m_wrong;
            out.m_lean = std::max( out.m_lean, std::abs( a.m_roll ) );
        }
        if ( time > 10.0f && front > rear ) out.m_spread = std::max( out.m_spread, static_cast<float>( front - rear ) );
    }
    out.m_off = static_cast<float>( stray ) / static_cast<float>( std::max( 1, looks ) );
    return out;
}

/** @brief The motorcycle clubs' packs: formation, meeting them, patches, the clock, the sound. */
void packTests()
{
    using namespace sunstreak;
    {
        const PackRun alone = packRun( PackPlayE::AWAY, 0, 200.0f );
        std::printf( "      %d machines: %.0f m long at most, off file %.1f %%, wrong half %d, lean %.0f deg, %d overlaps\n",
                     alone.m_slots, alone.m_spread, 100.0f * alone.m_off, alone.m_wrong, alone.m_lean * RAD2DEG,
                     alone.m_overlaps );
        check( alone.m_slots >= 6 && alone.m_left == alone.m_slots && alone.m_overlaps == 0 &&
                   alone.m_spread < 4.5f * static_cast<float>( alone.m_slots ) + 14.0f && alone.m_off < 0.03f && alone.m_wrong == 0 &&
                   alone.m_lean > 0.02f,
               "a pack keeps its formation through bends and behind a slow lorry" );
    }
    {
        const PackRun ride = packRun( PackPlayE::RIDE, CarCount + 4, 180.0f );
        std::printf( "      rode: joined %d, %d km, clock stood %.1f s, announced %d\n", ride.m_joined, ride.m_km,
                     ride.m_stood, ride.m_ahead );
        check( ride.m_joined == 1 && ride.m_wronged == 0 && ride.m_km >= 2 && ride.m_respect == 0,
               "riding with a pack earns its patch and its kilometres" );
        check( ride.m_stood > 85.0f && ride.m_stood <= PackStandMost + 0.1f, "the clock stands no longer than 90 s" );
        const PackRun knock = packRun( PackPlayE::KNOCK, CarCount + 4, 60.0f );
        check( knock.m_wronged == 1 && knock.m_joined == 0 && knock.m_stood == 0.0f && knock.m_horn,
               "knocking one down earns nothing, and they sound their horns" );
        const PackRun pass = packRun( PackPlayE::PASS, 0, 30.0f );
        check( pass.m_respect == 1 && pass.m_joined == 0 && pass.m_wronged == 0 && pass.m_ahead == 1,
               "a car passing a whole pack cleanly earns respect" );
    }
    {
        const std::string path = ( std::filesystem::temp_directory_path() / "sunstreak-patches-test.txt" ).string();
        Records           r;
        const bool        before = r.carUnlocked( CarCount + 5 );
        const bool        fresh = r.addPatch( clubs()[0].m_name ) && !r.addPatch( clubs()[0].m_name );
        r.m_patches.push_back( "NO SUCH CLUB" );
        r.save( path );
        Records back;
        back.load( path );
        std::filesystem::remove( path );
        earnAchievements( back );
        check( fresh && !before && back.carUnlocked( CarCount + 5 ) && back.m_patches.size() == 1 &&
                   back.m_patches[0] == clubs()[0].m_name &&
                   std::find( back.m_achieved.begin(), back.m_achieved.end(), "patch1" ) != back.m_achieved.end(),
               "patches are saved and read, an unknown name is ignored, the first unlocks the bagger" );
    }
    {   // What the journey leaves on the car: the records, the stickers' order, the washes.
        const std::string path = ( std::filesystem::temp_directory_path() / "sunstreak-traces-test.txt" ).string();
        {
            std::ofstream old( path );
            old << "total_km=12\n";
        }
        Records before;
        before.load( path );
        check( before.m_totalKm == 12.0 && before.m_stickers.empty() && before.m_souvenirs.empty() && before.m_dirt.empty(),
               "a records file without traces still loads" );
        Records r;
        bool    fresh = addSticker( r.m_stickers, "GERMANY" ) && addSticker( r.m_stickers, "FRANCE" ) &&
                     addSticker( r.m_stickers, "ENGLAND" ) && !addSticker( r.m_stickers, "SCOTLAND" ) &&
                     !addSticker( r.m_stickers, "GERMANY" ) && !addSticker( r.m_stickers, nullptr ) &&
                     addSticker( r.m_stickers, "KENYA" );
        fresh = fresh && addSouvenir( r.m_souvenirs, "HAWAII" ) && !addSouvenir( r.m_souvenirs, "USA" ) &&
                addSouvenir( r.m_souvenirs, "JAPAN" ) && !addSouvenir( r.m_souvenirs, "ATLANTIS" );
        Soil soil;
        soil.m_film = 0.5f;
        soil.m_splash = 0.25f;
        soil.m_color = Color{ 162, 72, 42, 255 };
        r.m_dirt = soilText( soil );
        r.save( path );
        Records back;
        back.load( path );
        std::filesystem::remove( path );
        Soil again;
        check( fresh && back.m_stickers == r.m_stickers && back.m_stickers.size() == 4 && back.m_stickers[3] == "KENYA" &&
                   std::string( stickerOf( "KENYA" ) ) == "EAK" && back.m_souvenirs == r.m_souvenirs &&
                   back.m_souvenirs[0] == "USA" && readSoil( back.m_dirt, again ) && again.m_film == 0.5f &&
                   again.m_splash == 0.25f && again.m_color.r == 162,
               "stickers in the order of the countries, souvenirs and dirt are saved and read" );
        int unlettered = 0, shapeless = 0;
        for ( const std::string &c : shelfCountries() ) shapeless += souvenirShape( c ).empty() ? 1 : 0;
        for ( const std::string &line : dataLines( dataText( "countries.txt" ) ) )
            unlettered += stickerOf( splitLine( line, '|' ).front().c_str() ) ? 0 : 1;
        check( tracesErrors() == 0 && unlettered == 0 && shapeless == 0 && shelfCountries().size() > 190,
               "data/traces.txt: letters for every country, a souvenir for every place on the shelf" );
        int own = 0, built = 0, wrong = 0, sized = 0;
        for ( const DataShape &d : dataShapes() )
        {
            if ( !d.m_name.starts_with( "SOUVENIR_" ) && !d.m_name.starts_with( "WASH_" ) ) continue;
            MeshBuilder m;
            wrong += buildDataShape( m, d );
            ++built;
            if ( !d.m_name.starts_with( "SOUVENIR_" ) ) continue;
            ++own;
            sized += m.triangleCount() >= 40 && m.triangleCount() <= 1300 ? 1 : 0;
            if ( m.triangleCount() < 40 || m.triangleCount() > 1300 )
                std::printf( "      %s: %d triangles\n", d.m_name.c_str(), static_cast<int>( m.triangleCount() ) );
        }
        for ( const std::string &c : shelfCountries() )
        {
            bool found = false;
            for ( const DataShape &d : dataShapes() ) found = found || d.m_name == souvenirShape( c );
            if ( !found ) std::printf( "      no shape for %s\n", c.c_str() ), ++wrong;
        }
        check( own >= 70 && built == own + 3 && wrong == 0 && sized == own, "every souvenir and wash shape builds" );
        std::printf( "      %d souvenirs of their own, %d places on the shelf\n", own,
                     static_cast<int>( shelfCountries().size() ) );
    }
    {   // Stickers on every vehicle: enough spots, none over another.
        size_t least = 99, leastBike = 99;
        bool   apart = true;
        for ( int car = 0; car < DriveCount; ++car )
        {
            const bool  bike = carSpec( car ).m_bike;
            MeshBuilder body;
            if ( bike )
                buildRide( body, playerRide( carSpec( car ).m_two, paintColor( 1 ), Color{ 40, 42, 48, 255 } ),
                           CarDetailE::PLAYER, false );
            else
                buildCar( body, playerShape( car ), paintColor( 1 ), CarDetailE::PLAYER, Dress{}, false );
            const std::vector<StickerSpot> spots = stickerSpots( body, bike, StickerMost );
            ( bike ? leastBike : least ) = std::min( bike ? leastBike : least, spots.size() );
            std::printf( "      %s: %d sticker spots\n", carSpec( car ).m_name, static_cast<int>( spots.size() ) );
            for ( size_t i = 0; i < spots.size(); ++i )
                for ( size_t k = i + 1; k < spots.size(); ++k )
                    apart = apart && Vector3Distance( spots[i].m_at, spots[k].m_at ) > 0.07f;
        }
        check( least >= 3 && leastBike >= 1 && apart, "every vehicle has room for stickers, no two at one spot" );
    }
    {   // The wash: its spot depends on the seed alone, it washes in two seconds and only a dirty car meets it.
        Track track( 5 );
        int    washes = 0;
        double s = 0.0, again = 0.0;
        float  side = 0.0f;
        bool   same = true;
        for ( int stage = 0; stage < 8; ++stage )
        {
            track.generateTo( track.stageStart( stage + 1 ) + 500.0 );
            if ( !stageWash( track, stage, s, side ) ) continue;
            ++washes;
            same = same && stageWash( track, stage, again, side ) && again == s;
        }
        Wash wash;
        Soil soil;
        wash.m_waiting = true;
        wash.m_s = 100.0;
        wash.m_x = 8.0f;
        soil.m_film = soil.m_splash = 0.9f;
        WashEvents ev;
        int        steps = 0;
        bool       done = false;
        for ( ; steps < 200 && !done; ++steps )
        {
            wash.update( 0.05f, track, 100.0, 7.0f, 0.0f, true, soil, ev );
            done = ev.m_done;
        }
        check( washes >= 1 && same && done && steps >= 39 && steps <= 41 && soil.m_film == 0.0f && !wash.m_busy,
               "washes stand by the seed's choice and clean in two seconds" );
    }
    {
        Models models;
        models.layoutTraffic();
        int  members = 0, greeting = 0, scooters = 0, fists = 0;
        for ( int v = 0; v < ClubVariants; ++v ) members += models.clubModel( 0, FleetE::NORTH_AMERICA, v ) >= 0 ? 1 : 0;
        for ( const VehicleModel &vm : models.m_traffic ) greeting += vm.m_greetModel >= 0 ? 1 : 0, fists += vm.m_fistModel >= 0 ? 1 : 0;
        const int scooter = models.rideModel( TwoE::SCOOTER, FleetE::EUROPE, 0 );
        scooters = scooter >= 0 && models.m_traffic[static_cast<size_t>( scooter )].m_greetModel >= 0 ? 1 : 0;
        const int member = models.clubModel( 0, FleetE::NORTH_AMERICA, 1 );
        check( members == ClubVariants && greeting > 40 && scooters == 0 && fists >= ClubVariants * static_cast<int>( clubs().size() ) &&
                   models.m_traffic[static_cast<size_t>( member )].m_fistModel >= 0,
               "clubs have their machines and motorcyclists, but no scooters, a greeting twin" );
    }
    {
        // The V-twins: their level, and how much of each is low (below about 250 Hz).
        auto measure = []( const std::vector<float> &v, float &rms, float &low )
        {
            double all = 0.0, deep = 0.0;
            float  y = 0.0f;
            for ( float x : v )
            {
                y += 0.0322f * ( x - y );
                all += static_cast<double>( x ) * x;
                deep += static_cast<double>( y ) * y;
            }
            rms = static_cast<float>( std::sqrt( all / static_cast<double>( v.size() ) ) );
            low = static_cast<float>( std::sqrt( deep / std::max( 1e-12, all ) ) );
        };
        auto engine = [&]( bool vtwin, float depth, float loud, float rpm, float throttle, float &rms, float &low )
        {
            EngineState e;
            e.m_active = true;
            e.m_bike = true;
            e.m_cylinders = 2;
            e.m_idle = 800.0f;
            e.m_redline = 5400.0f;
            e.m_bright = 0.75f;
            e.m_rpm = rpm;
            e.m_throttle = throttle;
            e.m_vtwin = vtwin;
            e.m_depth = depth;
            e.m_loud = loud;
            measure( Audio::renderEngineAlone( e, 2.0f ), rms, low );
        };
        float rms[4], low[4], idle = 0.0f, idleLow = 0.0f;
        engine( false, 1.0f, 1.0f, 0.5f, 0.8f, rms[0], low[0] );
        engine( true, 1.0f, 1.0f, 0.5f, 0.8f, rms[1], low[1] );
        engine( true, 0.78f, 1.0f, 0.5f, 0.8f, rms[2], low[2] );
        engine( true, 1.0f, 1.3f, 0.5f, 0.8f, rms[3], low[3] );
        engine( true, 1.0f, 1.0f, 0.0f, 0.0f, idle, idleLow );
        Ambience near;
        near.m_pack = 1.0f;
        float pack = 0.0f, packLow = 0.0f;
        measure( Audio::renderPackAlone( near, 2.0f ), pack, packLow );
        std::printf( "      rms/low: before %.3f/%.2f, cruiser %.3f/%.2f, bagger %.3f/%.2f, long fork %.3f/%.2f, idle "
                     "%.3f/%.2f, pack %.3f/%.2f\n",
                     rms[0], low[0], rms[1], low[1], rms[2], low[2], rms[3], low[3], idle, idleLow, pack, packLow );
        check( low[2] > low[1] && rms[3] > rms[1] * 1.2f && rms[3] < 0.9f && idle > 0.02f && pack > 0.05f &&
                   pack < 0.4f && packLow > 0.6f,
               "the bagger sounds deeper, the long fork louder, a pack rumbles low" );
    }
}

/** @brief The first rival alone with a trait against ten plain ones: its time, and the mistakes it made. */
struct TraitRun
{
    float m_time = 0.0f;     ///< seconds to the finish
    float m_start = 0.0f;    ///< seconds over the first 300 m
    int   m_errors = 0;      ///< mistakes
};

/**
 * @brief One such race; the same seed and drivers, only the trait differs.
 * @param[in] track   the road
 * @param[in] trait   the first driver's
 * @param[in] cond    weather and dark
 * @param[in] seed    of the race
 * @return how the first driver did
 */
TraitRun traitRun( sunstreak::Track &track, sunstreak::TraitE trait, const sunstreak::RaceConditions &cond, uint64_t seed )
{
    using namespace sunstreak;
    Race race;
    race.newChampionship( seed );
    race.m_cond = cond;
    for ( int i = 0; i < RivalCount; ++i )
    {
        Driver &d = race.m_drivers[static_cast<size_t>( i )];
        d.m_car = 0;
        d.m_skill = 0.95f;
    }
    race.m_drivers[0].m_trait = trait;
    race.m_drivers[0].m_mistake =
        trait == TraitE::STEADY ? 0.0f : ( trait == TraitE::HOTHEAD ? 3.0f : 1.0f ) / 40.0f;
    TraitRun                out;
    for ( const ResultLine &l : simulateRace( race, track, 1.0f ) )
        if ( l.m_driver == 0 ) out.m_time = l.m_time;
    for ( const Rival &r : race.m_rivals )
        if ( r.m_driver == 0 ) out.m_errors = r.m_errors;
    return out;
}

/** @brief The league: the calendar, the field, simulated seasons, the traits and the save. */
void leagueTests()
{
    using namespace sunstreak;
    bool venues = leagueVenues().size() >= 40;
    for ( const Venue &v : leagueVenues() )
        if ( biomeId( v.m_place ) < 0 || biomeDef( static_cast<BiomeE>( biomeId( v.m_place ) ) ).m_underwater )
        {
            std::printf( "      venue without a place: %s\n", v.m_place.c_str() );
            venues = false;
        }
    check( venues, "every venue of the league is a place of the tour" );
    bool field = true;
    for ( int d = 0; d < LeagueDivisions; ++d )
    {
        const auto &list = leagueRivals( d );
        field = field && list.size() == static_cast<size_t>( RivalCount );
        for ( const LeagueRival &r : list )
        {
            field = field && !r.m_name.empty() && !r.m_lost.empty() && r.m_trait != TraitE::NONE &&
                    countryIndex( r.m_country.c_str() ) >= 0;
            if ( countryIndex( r.m_country.c_str() ) < 0 ) std::printf( "      unknown country %s\n", r.m_country.c_str() );
        }
    }
    check( field, "thirty-three rivals, each with a country, a trait and lines" );
    bool calendars = true;
    for ( uint64_t seed = 1; seed <= 300; ++seed )
    {
        const auto            cal = leagueCalendar( seed );
        std::set<std::string> continents, places;
        std::set<int>         kinds;
        for ( const LeagueRound &r : cal )
        {
            continents.insert( r.m_venue.m_continent );
            places.insert( r.m_venue.m_place );
            kinds.insert( static_cast<int>( r.m_venue.m_kind ) );
            calendars = calendars && r.m_length >= 8000.0 && r.m_length <= 15000.0;
        }
        calendars = calendars && continents.size() >= 5 && places.size() == LeagueRounds;
        for ( VenueE k : { VenueE::CITY, VenueE::PASS, VenueE::WET, VenueE::DRY, VenueE::COAST } )
            calendars = calendars && kinds.count( static_cast<int>( k ) ) == 1;
    }
    check( calendars, "300 calendars: eight places, five continents, city, pass, wet, desert and coast" );
    {
        // 200 races of the rivals alone, on a handful of roads.
        std::vector<Track *> tracks;
        const auto           cal = leagueCalendar( 9 );
        for ( int i = 0; i < 4; ++i )
            tracks.push_back( new Track( cal[static_cast<size_t>( i )].m_seed, leagueTrack( cal[static_cast<size_t>( i )] ) ) );
        LeagueSeason season;
        season.start( 9 );
        bool finished = true, sums = true;
        std::array<std::array<int, RivalCount>, LeagueDivisions> wins{};
        int                                                      seasons = 0;
        for ( int i = 0; i < 200; ++i )
        {
            season.m_division = ( i / LeagueRounds ) % LeagueDivisions;
            Race race;
            leagueField( race, season, i % 2 == 1 );
            race.m_equalMachines = false;
            race.m_cond = leagueConditions( cal[static_cast<size_t>( i % 4 )] );
            race.m_cond.m_grip = i % 5 == 0 ? 0.82f : 1.0f;
            const auto lines = simulateRace( race, *tracks[static_cast<size_t>( i % 4 )], leaguePace( season.m_division, 1.0f ) );
            for ( const Rival &r : race.m_rivals ) finished = finished && r.m_finished;
            if ( !lines.empty() ) ++wins[static_cast<size_t>( season.m_division )][static_cast<size_t>( lines.front().m_driver )];
            std::vector<ResultLine> with = lines;
            with.push_back( { -1, 9999.0f, 0 } );
            int before = 0, after = 0;
            for ( int p : season.m_points ) before += p;
            season.score( with, race.fastestSector( with ) );
            for ( int p : season.m_points ) after += p;
            sums = sums && after - before == 40;
            if ( !season.running() )
            {
                ++seasons;
                season.close();
                season.start( 9 + static_cast<uint64_t>( i ) );
            }
        }
        int winners = 0;
        for ( const auto &d : wins )
            for ( int w : d ) winners += w > 0 ? 1 : 0;
        std::printf( "      200 simulated races, %d seasons, %d different winners\n", seasons, winners );
        check( finished, "every kind of driver finishes every race" );
        check( sums && seasons == 25, "each race deals 39 points and one more, eight races a season" );
        check( winners >= 12, "many drivers win" );
        for ( Track *t : tracks ) delete t;
    }
    {
        // Each trait against the same driver without it, on the same roads.
        const auto  cal = leagueCalendar( 9 );
        TrackParams p = leagueTrack( cal[0] );
        p.m_biome = biomeId( "STELVIO" );
        p.m_length = 8000.0;
        Track          t( 4242, p );
        auto           mean = [&]( TraitE trait, const RaceConditions &c, int &errors )
        {
            float sum = 0.0f;
            errors = 0;
            for ( uint64_t seed = 1; seed <= 6; ++seed )
            {
                const TraitRun r = traitRun( t, trait, c, seed );
                sum += r.m_time;
                errors += r.m_errors;
            }
            return sum / 6.0f;
        };
        RaceConditions dry, wet, night, pass;
        wet.m_grip = 0.8f;
        night.m_night = true;
        pass.m_mountain = true;
        int         e0 = 0, e = 0;
        const float plainDry = mean( TraitE::NONE, dry, e0 );
        const float rainDry = mean( TraitE::RAIN, dry, e ), rainWet = mean( TraitE::RAIN, wet, e );
        const float plainWet = mean( TraitE::NONE, wet, e );
        std::printf( "      wet: %.1f s plain, %.1f s rain specialist (dry %.1f, %.1f)\n", plainWet, rainWet, plainDry, rainDry );
        check( plainWet - rainWet > 2.0f && std::abs( plainDry - rainDry ) < 0.5f, "the rain specialist gains in the wet only" );
        const float plainNight = mean( TraitE::NONE, night, e );
        check( plainNight - mean( TraitE::NIGHT_OWL, night, e ) > 0.8f, "the night owl gains at night" );
        check( mean( TraitE::NONE, pass, e ) - mean( TraitE::GOAT, pass, e ) > 0.8f, "the mountain goat gains on a pass" );
        mean( TraitE::STEADY, dry, e );
        check( e == 0 && e0 > 0, "the steady one never errs" );
        mean( TraitE::HOTHEAD, dry, e );
        check( e > e0 * 3 / 2, "the hothead errs more often" );
        // The rocket start: further after five seconds. The late braker: on the brakes later.
        auto along = [&]( TraitE trait )
        {
            Race race;
            race.newChampionship( 5 );
            race.m_solo = true;
            race.m_drivers[0].m_trait = trait;
            race.m_drivers[0].m_car = 0;
            race.m_drivers[0].m_skill = 0.95f;
            PlayerCar car;
            car.reset( carSpec( 0 ), 0.0, 0.0f, t );
            race.grid( t, car, 1.0f );
            // Alone on the road, so that nobody stands in its way.
            std::erase_if( race.m_rivals, []( const Rival &r ) { return r.m_driver != 0; } );
            const double from = race.m_rivals.front().m_s;
            RaceEvents   ev;
            for ( int i = 0; i < 200; ++i ) race.update( 1.0f / 40.0f, static_cast<float>( i ) / 40.0f, t, car, ev, true );
            return race.m_rivals.front().m_s - from;
        };
        const double plainFive = along( TraitE::NONE ), rocketFive = along( TraitE::ROCKET );
        std::printf( "      after 5 s: %.0f m plain, %.0f m rocket\n", plainFive, rocketFive );
        check( rocketFive > plainFive + 15.0, "the rocket start gains on the first metres" );
        check( std::abs( mean( TraitE::LATE_BRAKER, dry, e ) - plainDry ) > 0.3f, "the late braker drives another race" );
        // The defender moves into the player's lane once; the slipstreamer tows from further back.
        auto player = [&]( TraitE trait, double gap, float aside )
        {
            Race race;
            race.newChampionship( 5 );
            race.m_drivers[0].m_trait = trait;
            PlayerCar car;
            car.reset( carSpec( 0 ), 0.0, 0.0f, t );
            race.grid( t, car, 1.0f );
            race.m_rivals.resize( 1 );
            Rival &r = race.m_rivals.front();
            r.m_driver = 0;
            r.m_s = 1000.0;
            r.m_speed = aside != 0.0f ? 30.0f : 90.0f;   // (over its target the tow shows in the speed kept)
            const Segment &seg = t.segment( static_cast<long>( 1000.0 / SegmentLength ) );
            r.m_lane = 0;
            r.m_x = seg.laneX( 0 );
            car.m_s = 1000.0 + gap;
            car.m_x = aside != 0.0f ? seg.laneX( seg.m_lanes - 1 ) : r.m_x;
            car.m_speed = 45.0f;
            RaceEvents ev;
            race.update( 1.0f / 40.0f, 30.0f, t, car, ev, true );
            return std::pair<int, float>{ race.m_rivals.front().m_lane, race.m_rivals.front().m_speed };
        };
        check( player( TraitE::DEFENDER, -14.0, 1.0f ).first != 0 && player( TraitE::NONE, -14.0, 1.0f ).first == 0,
               "the defender takes the line of the one closing from behind" );
        check( player( TraitE::SLIPSTREAM, 40.0, 0.0f ).second > player( TraitE::NONE, 40.0, 0.0f ).second,
               "the slipstreamer finds a tow from further back" );
    }
    {
        // The season in the records file, and the grid.
        LeagueSeason s;
        s.m_division = 1;
        s.start( 77 );
        check( s.gridSlot() == RivalCount, "round one starts at the back" );
        s.score( { { -1, 1.0f, 0 }, { 0, 2.0f, 0 } }, -1 );
        check( s.m_points[0] == 11 && s.playerPlace() == 1 && s.gridSlot() == RivalCount &&
                   s.opponent() == 0,
               "the leader starts at the back, the nearest is the opponent" );
        Records r;
        r.m_leagueBikes = s.text();
        r.m_trophies = { "M:2:1:2026" };
        r.m_leagueWins = { "0", "1", "2" };
        r.save( "league_records_test.txt" );
        Records back;
        back.load( "league_records_test.txt" );
        std::remove( "league_records_test.txt" );
        LeagueSeason s2;
        s2.read( back.m_leagueBikes );
        check( s2.text() == s.text() && back.m_trophies == r.m_trophies && back.m_leagueWins == r.m_leagueWins &&
                   back.m_leagueCars.empty(),
               "the season and the trophies come back from the records file" );
        LeagueSeason broken;
        broken.read( "nonsense" );
        check( !broken.running() && broken.m_division == 0, "a broken line is no season" );
        const auto earned = earnAchievements( back );
        int        league = 0;
        for ( size_t i : earned )
        {
            const std::string key = achievements()[i].m_key;
            league += key == "leaguewins" || key == "worldchamp" || key == "bikechamp" ? 1 : 0;
        }
        check( league == 3, "the three league achievements" );
    }
}

/**
 * @brief The road of a new track is baked on several threads, each on a copy of the track (World::bakeAhead()): the
 *        chunks come out as when one thread bakes them one after the other, whichever is done first.
 */
static void parallelBakeTests()
{
    using namespace sunstreak;
    Models models;
    models.buildPropModels();
    constexpr long Count = 6;
    for ( const char *place : { "TOKYO", "BLACK_FOREST" } )
    {
        TrackParams params;
        params.m_biome = biomeId( place );
        World world;
        world.init( &models );
        auto hashOf = [&]( Track &track, long q )
        {
            BakedChunk c;
            c.m_index = q;
            world.bake( track, c );
            uint64_t hash = 1469598103934665603ull;
            for ( const MeshBuilder *m : { &c.m_ground, &c.m_props, &c.m_scenery, &c.m_sceneryFar, &c.m_glass, &c.m_decals,
                                           &c.m_life, &c.m_lifeFair } )
                hash = m->contentHash( hash );
            return hash;
        };
        Track                 alone( 3, params );
        std::vector<uint64_t> one( Count ), many( Count );
        for ( long q = 0; q < Count; ++q ) one[static_cast<size_t>( q )] = hashOf( alone, q );
        const Track              start( 3, params );
        std::vector<Track>       copies( Count, start );
        std::vector<std::thread> threads;
        for ( long q = Count - 1; q >= 0; --q )
            threads.emplace_back( [&, q] { many[static_cast<size_t>( q )] = hashOf( copies[static_cast<size_t>( q )], q ); } );
        for ( std::thread &t : threads ) t.join();
        check( one == many, "chunks baked at once on copies of the track are those baked one after the other" );
    }
}

/** @brief Antarctica's places are groomed tracks: nothing that belongs to a road stands or happens on them. */
static void pisteTests()
{
    using namespace sunstreak;
    int places = 0;
    for ( int b = 0; b < biomeCount(); ++b )
    {
        const BiomeDef &d = biomeDef( static_cast<BiomeE>( b ) );
        if ( !d.m_piste ) continue;
        ++places;
        check( d.m_postSpacing == 0.0f && d.m_lampSpacing == 0.0f && d.m_gantrySpacing == 0.0f && d.m_tunnels == 0.0f && d.m_bridges == 0.0f, "a piste has no road furniture" );
        check( festivalAt( static_cast<BiomeE>( b ), 0.5f ) < 0, "no festival on a piste" );
        TrackParams params;
        params.m_biome = b;
        Track track( 3, params );
        track.generateTo( StageLength );
        unsigned flags = 0;
        for ( long i = track.firstIndex(); i < track.endIndex(); ++i ) flags |= track.segment( i ).m_flags;
        check( !( flags & ( SEG_ROADWORKS | SEG_PUDDLE | SEG_CHEVRON_L | SEG_CHEVRON_R | SEG_TUNNEL | SEG_BRIDGE ) ),
               "a piste has no works, puddles, chevrons, tunnels or bridges" );
        double at = 0.0;
        int    limit = 0;
        bool   mph = false;
        check( !stageCamera( track, 0, at, limit, mph ) && !stageToll( track, 0, at ), "no camera, no toll on a piste" );
    }
    check( places == 9, "the nine places of Antarctica are pistes" );
    {   // "goal": the finale, once, so far before the stage's end.
        TrackParams params;
        params.m_biome = biomeId( "SOUTH_POLE" );
        const Track track( 3, params );
        PropRule    finale{};
        finale.m_perStage = 1;
        finale.m_goal = 250.0f;
        bool       right = false;
        const long at = propSpot( track, finale, 0, 0, 0, 3, right );
        check( at == track.stageSegments( 0 ) - 1 - 50, "a goal stands 250 m before the stage's end" );
    }
    for ( const IceSpec &ice : pisteVehicles() )
    {
        MeshBuilder near;
        ice.m_spec.m_build( near, CarDetailE::NEAR );
        check( near.triangleCount() > 200 && near.triangleCount() < 9000, "a vehicle of the ice builds, within its triangles" );
        check( ice.m_spec.m_width <= 2.75f, "and fits its lane" );
    }
}

/**
 * @brief Prints what the vehicles, machines and boats cost in triangles at each detail (for tuning them).
 * @return 0
 */
int printVehicles()
{
    using namespace sunstreak;
    const Color paint{ 96, 122, 78, 255 };
    for ( bool second : { false, true } )
    {
        std::string last;
        for ( const VehicleSpec &v : regionalVehicles( second ) )
        {
            if ( last == v.m_name ) continue;
            last = v.m_name;
            size_t n[3] = {};
            const CarDetailE d[3] = { CarDetailE::NEAR, CarDetailE::PARKED, CarDetailE::FAR };
            for ( int i = 0; i < 3; ++i )
            {
                MeshBuilder mb;
                v.m_build( mb, d[i] );
                n[i] = mb.triangleCount();
            }
            std::printf( "code %-26s near %6zu parked %6zu far %6zu\n", v.m_name, n[0], n[1], n[2] );
        }
    }
    for ( const SignatureShape &sig : signatureShapes() )
    {
        const DataShape &shape = dataShapes()[static_cast<size_t>( sig.m_shape )];
        if ( sig.m_twoWheeler ) continue;
        std::printf( "drive %-25s near %6zu far %6zu\n", shape.m_name.c_str(),
                     buildDriven( shape, sig, 0, false, false ).m_mesh.triangleCount(),
                     buildDriven( shape, sig, 0, true, false ).m_mesh.triangleCount() );
    }
    for ( const DataShape &shape : dataShapes() )
    {
        bool wanted = false;
        for ( std::string_view l : shape.m_lines )
            for ( const char *word : { "busbody ", "coach ", "cabfront ", "hull ", "trainnose ", "bonnet " } )
                wanted = wanted || l.rfind( word, 0 ) == 0;
        if ( !wanted ) continue;
        MeshBuilder far, near;
        buildDataShape( far, shape );
        buildDataShape( near, shape, nullptr, true );
        std::printf( "shape %-25s baked %6zu rounded %6zu\n", shape.m_name.c_str(), far.triangleCount(), near.triangleCount() );
    }
    for ( int m = 0; m < static_cast<int>( MachineE::COUNT ); ++m )
    {
        MeshBuilder near, far;
        buildMachine( near, static_cast<MachineE>( m ), ImplementE::NONE, paint, false, TractorE::LARGE, "ROMANIA" );
        buildMachine( far, static_cast<MachineE>( m ), ImplementE::NONE, paint, true, TractorE::LARGE, "ROMANIA" );
        std::printf( "machine %-3d near %6zu far %6zu\n", m, near.triangleCount(), far.triangleCount() );
    }
    for ( int f = 0; f < static_cast<int>( TractorE::COUNT ); ++f )
    {
        MeshBuilder near, parked, far;
        buildTractor( near, static_cast<TractorE>( f ), paint, CarDetailE::NEAR, true, 1 );
        buildTractor( parked, static_cast<TractorE>( f ), paint, CarDetailE::PARKED, false, 1 );
        buildTractor( far, static_cast<TractorE>( f ), paint, CarDetailE::FAR, false, 1 );
        std::printf( "tractor %-3d near %6zu parked %6zu far %6zu\n", f, near.triangleCount(), parked.triangleCount(),
                     far.triangleCount() );
    }
    return 0;
}

/**
 * @brief Runs the tests; with "--regions FILE" it writes the dump of what the data decide instead, with
 *        "--regions-report FILE" the report of what is a place's own, with "--memory" what the models take and with
 *        "--hashes" a hash of the triangles of five places.
 * @param[in] argc  the number of arguments
 * @param[in] argv  the arguments
 * @return the number of failures
 */
int main( int argc, char **argv )
{
    using namespace sunstreak;
    if ( argc == 2 && std::strcmp( argv[1], "--memory" ) == 0 ) return printMemory();
    if ( argc == 2 && std::strcmp( argv[1], "--vehicles" ) == 0 ) return printVehicles();
    if ( argc == 2 && std::strcmp( argv[1], "--hashes" ) == 0 ) return printBakeHashes();
    if ( argc == 2 && std::strcmp( argv[1], "--way" ) == 0 )
    {
        wayTests( check );
        return g_failures;
    }
    if ( argc == 2 && std::strcmp( argv[1], "--split" ) == 0 )
    {
        splitTests( check );
        return g_failures;
    }
    if ( argc == 3 && std::strcmp( argv[1], "--regions" ) == 0 ) return dumpRegions( argv[2] ) ? 0 : 1;
    if ( argc == 3 && std::strcmp( argv[1], "--regions-report" ) == 0 ) return writeRegionReport( argv[2] ) ? 0 : 1;
    if ( argc > 2 && std::strcmp( argv[1], "--bake-report" ) == 0 ) return bakeReport( argc - 2, argv + 2 );
    if ( argc == 3 && std::strcmp( argv[1], "--radio" ) == 0 ) return writeRadio( argv[2] );
    if ( argc > 1 && std::strcmp( argv[1], "--station" ) == 0 ) return stationTool( argc - 2, argv + 2 );
    if ( argc == 2 && std::strcmp( argv[1], "--lang-report" ) == 0 )
    {   // What the tables lack or have wrong (after new texts came in).
        int n = 0;
        for ( const sunstreak::lang::Language &l : sunstreak::lang::languages() )
        {
            if ( l.m_code == "en" ) continue;
            for ( const std::string &s : missingTranslations( l.m_code ) ) n += std::printf( "%s missing: %s\n", l.m_code.c_str(), s.c_str() ) > 0;
            for ( const std::string &s : translationErrors( l.m_code ) ) n += std::printf( "%s wrong: %s\n", l.m_code.c_str(), s.c_str() ) > 0;
        }
        std::printf( "%d\n", n );
        return n ? 1 : 0;
    }
    if ( argc == 2 && std::strcmp( argv[1], "--split" ) == 0 )
    {   // Only the tests of two players.
        std::setvbuf( stdout, nullptr, _IONBF, 0 );
        splitTests( check );
        return 0;
    }

    {   // Equal seeds give equal tracks, different seeds different ones.
        Track a( 12345 ), b( 12345 ), c( 54321 );
        a.generateTo( 20000.0 );
        b.generateTo( 20000.0 );
        c.generateTo( 20000.0 );
        const Segment &sa = a.segment( 3500 ), &sb = b.segment( 3500 ), &sc = c.segment( 3500 );
        check( sa.m_pos.m_x == sb.m_pos.m_x && sa.m_pos.m_z == sb.m_pos.m_z && sa.m_curve == sb.m_curve,
               "same seed, same track" );
        check( std::abs( sa.m_pos.m_x - sc.m_pos.m_x ) > 1.0, "different seed, different track" );
    }
    {   // 300 km: the heading stays near north, the height within the places', checkpoints where they belong.
        Track  t( 777 );
        float  maxHeading = 0.0f, maxGrade = 0.0f;
        double minY = 0.0, maxY = 0.0;
        int    checkpoints = 0, jumps = 0, works = 0;
        for ( double s = 0.0; s < 300000.0; s += 5000.0 )
        {
            t.generateTo( s + 5000.0 );
            for ( long i = t.firstIndex(); i < t.endIndex(); ++i )
            {
                const Segment &g = t.segment( i );
                maxHeading = std::max( maxHeading, std::abs( g.m_heading ) );
                maxGrade = std::max( maxGrade, std::abs( g.m_grade ) );
                minY = std::min( minY, g.m_pos.m_y );
                maxY = std::max( maxY, g.m_pos.m_y );
            }
            for ( long i = static_cast<long>( s / SegmentLength );
                  i < static_cast<long>( ( s + 5000.0 ) / SegmentLength ); ++i )
            {
                const Segment &g = t.segment( i );
                if ( g.m_flags & SEG_CHECKPOINT ) ++checkpoints;
                if ( g.m_flags & SEG_JUMP ) ++jumps;
                if ( ( g.m_flags & SEG_ROADWORKS ) && !( t.segment( i - 1 ).m_flags & SEG_ROADWORKS ) ) ++works;
            }
            t.discardBefore( s );
        }
        // Crests are for hilly country only: a single tour may meet hardly any, so three more are asked.
        for ( uint64_t seed = 778; seed < 781; ++seed )
        {
            Track more( seed );
            for ( double s = 0.0; s < 100000.0; s += 5000.0 )
            {
                more.generateTo( s + 5000.0 );
                for ( long i = static_cast<long>( s / SegmentLength );
                      i < static_cast<long>( ( s + 5000.0 ) / SegmentLength ); ++i )
                    if ( more.segment( i ).m_flags & SEG_JUMP ) ++jumps;
                more.discardBefore( s );
            }
        }
        std::printf(
            "      heading %.2f rad, grade %.3f, height %.0f..%.0f m, %d checkpoints, %d jumps, %d roadworks\n",
            maxHeading, maxGrade, minY, maxY, checkpoints, jumps, works );
        check( maxHeading < 1.45f, "heading within +-83 degrees" );
        check( maxGrade < 0.3f, "grades below 30 % (crest ramps included)" );
        // Between the lowest and the highest place driven through (a pass climbing above its road).
        double low = 1e9, high = -1e9;
        for ( int k = 0; k <= t.stageAt( 300000.0 ); ++k )
        {
            const double a = t.placeAltitude( k );
            low = std::min( low, a );
            high = std::max( { high, a, static_cast<double>( biomeDef( t.stageBiome( k ) ).m_summitHeight ) } );
        }
        check( minY > low - 150.0 && maxY < high + 250.0, "height within the heights of the places" );
        check( checkpoints == 119, "a checkpoint every 2.5 km" );
        check( jumps >= 2 && works > 5,
               "crests and roadworks appear" );   // fewer crests where passes climb in hairpins
    }
    {   // Stopped deep in the verge the car crawls out; the brake held at a standstill backs it up, the throttle then
        // takes it forward again.
        TrackParams p;
        p.m_biome = 0;
        Track t( 21, p );
        t.generateTo( 3000.0 );
        const float dt = 1.0f / 60.0f;
        CarInput    gas, brake;
        gas.m_throttle = 1.0f;
        brake.m_brake = 1.0f;
        PlayerCar stuck;
        stuck.reset( carSpec( 0 ), 1000.0, 0.0f, t );
        stuck.m_x = t.segment( 200 ).m_halfWidth + RumbleWidth + 4.0f;
        for ( int i = 0; i < 120; ++i ) stuck.update( gas, t, dt, false );
        const bool crawls = stuck.m_offroad > 0.5f || stuck.m_s > 1001.0;
        PlayerCar  back;
        back.reset( carSpec( 0 ), 1500.0, 0.0f, t );
        double lowest = back.m_s;
        for ( int i = 0; i < 240; ++i )
        {
            back.update( brake, t, dt, false );
            lowest = std::min( lowest, back.m_s );
        }
        const bool reversed = back.m_reverse && lowest < 1494.0;
        for ( int i = 0; i < 300; ++i ) back.update( gas, t, dt, false );
        const bool forward = !back.m_reverse && back.m_s > lowest + 10.0;
        std::printf( "      out of the verge: %.1f m in 2 s; reverse: %.1f m back, then %.1f m forward\n",
                     stuck.m_s - 1000.0, 1500.0 - lowest, back.m_s - lowest );
        check( stuck.m_s > 1001.0 && crawls && reversed && forward, "out of the verge, and the reverse gear" );
    }
    {   // Stages never repeat a biome back to back.
        Track t( 99 );
        bool  ok = true;
        for ( int s = 1; s < 64; ++s ) ok = ok && t.stageBiome( s ) != t.stageBiome( s - 1 );
        check( ok, "no biome twice in a row" );
        Track forced( 99, TrackParams(), static_cast<int>( BiomeE::NEON ) );
        check( forced.stageBiome( 0 ) == BiomeE::NEON, "a requested first biome" );
        TrackParams world;
        world.m_biome = SceneryWorld;
        Track       tour( 1234, world );
        const auto &route = worldRoute();
        const int   first = routeIndex( tour.stageBiome( 0 ) );
        bool        follows = first >= 0;
        // Along the route where no fork is taken, a stage on the sea floor between landmasses.
        for ( int s = 1, k = 1; k < static_cast<int>( route.size() ) + 3; ++s )
        {
            const BiomeE b = tour.stageBiome( s );
            if ( biomeDef( b ).m_underwater ) continue;
            follows = follows && b == route[static_cast<size_t>( first + k ) % route.size()];
            ++k;
        }
        check( follows, "the world tour follows the route" );
        Track paris( 1234, world, static_cast<int>( BiomeE::PARIS ) );
        check( paris.stageBiome( 0 ) == BiomeE::PARIS &&
                   paris.stageBiome( 1 ) == route[static_cast<size_t>( routeIndex( BiomeE::PARIS ) + 1 )],
               "the world tour from a chosen place" );
    }
    {   // Another vehicle in the middle of a drive (the pause menu's GARAGE), there and back.
        Track     t( 4242 );
        PlayerCar car;
        car.reset( carSpec( 0 ), StartLine + 900.0, 1.5f, t );
        car.m_speed = 80.0f;
        car.m_farthest = car.m_s + 3.0;
        car.m_boostTank = 0.25f;
        const double s = car.m_s;
        car.change( carSpec( CarCount ), t );
        const bool on = car.m_spec.m_bike && car.m_s == s && car.m_x == 1.5f && car.m_speed <= car.m_spec.m_topSpeed &&
                        car.m_speed > 20.0f && car.m_boostTank == 0.25f && car.m_farthest == s + 3.0;
        car.m_lean = 0.4f;
        car.change( carSpec( 0 ), t );
        check( on && !car.m_spec.m_bike && car.m_s == s && car.m_lean == 0.0f && !car.fallen(),
               "a change of vehicle on the way keeps place, boost and speed" );
    }
    {   // The car reaches its speed on a straight and stops again.
        Track     t( 4242 );
        PlayerCar car;
        car.reset( carSpec( 0 ), StartLine, 0.0f, t );
        CarInput in;
        in.m_throttle = 1.0f;
        float t100 = -1.0f;
        for ( int i = 0; i < 120 * 12; ++i )
        {
            t.generateTo( car.m_s + 500.0 );
            in.m_steer = clampf( -car.m_x * 0.3f +
                                     car.m_drift / std::max( 1.0f, steerLimit( car.m_speed, car.m_spec.m_topSpeed ) ),
                                 -1.0f, 1.0f );
            car.update( in, t, 1.0f / 120.0f, false );
            if ( t100 < 0.0f && car.m_speed * 3.6f >= 100.0f ) t100 = static_cast<float>( i ) / 120.0f;
        }
        std::printf( "      0-100 km/h %.1f s, after 12 s %.0f km/h in gear %d\n", t100, car.m_speed * 3.6f,
                     car.m_gear + 1 );
        check( t100 > 2.0f && t100 < 6.0f, "0-100 km/h in 2..6 s" );
        check( car.m_speed * 3.6f > 180.0f, "over 180 km/h after 12 s" );
        in.m_throttle = 0.0f;
        in.m_brake = 1.0f;
        // Until it stands (held on, the brake would then engage reverse).
        bool stopped = false;
        for ( int i = 0; i < 120 * 8 && !stopped; ++i )
        {
            car.update( in, t, 1.0f / 120.0f, false );
            stopped = car.m_speed < 0.1f;
        }
        check( stopped && !car.m_reverse, "brakes to a stop" );
    }
    {   // Track codes carry every Track Lab value and come back unchanged.
        TrackSetup a;
        a.m_seed = 0x1234567;
        a.m_params.m_curvy = 7;
        a.m_params.m_sharp = -1;
        a.m_params.m_hilly = 0;
        a.m_params.m_traffic = 9;
        a.m_params.m_obstacles = 3;
        a.m_params.m_biome = 25;
        a.m_params.m_length = 12500.0;
        a.m_race = true;
        a.m_params.m_biome = static_cast<int>( BiomeE::COUNT ) - 1;
        const std::string code = encodeTrack( a );
        TrackSetup        b;
        const bool        ok = decodeTrack( code, b );
        check( code.size() == 17 && code[5] == '-' && code[11] == '-', "track code format" );
        check( ok && b.m_seed == a.m_seed && b.m_params.m_curvy == 7 && b.m_params.m_sharp == -1 &&
                   b.m_params.m_hilly == 0 && b.m_params.m_traffic == 9 && b.m_params.m_obstacles == 3 &&
                   b.m_params.m_biome == a.m_params.m_biome && b.m_params.m_length == 12500.0 && b.m_race,
               "track code round trip" );
        TrackSetup c;
        check( !decodeTrack( "NOT-A-CODE", c ), "a broken code is refused" );
        std::string typo = code;
        typo[2] = typo[2] == '7' ? '8' : '7';
        check( !decodeTrack( typo, c ), "a mistyped code is refused" );
        TrackSetup w;
        w.m_seed = 4711;
        w.m_params.m_biome = SceneryWorld;
        check( decodeTrack( encodeTrack( w ), c ) && c.m_params.m_biome == SceneryWorld && c.m_seed == 4711,
               "the world tour in a code" );
        w.m_params.m_randomTour = true;
        check( decodeTrack( encodeTrack( w ), c ) && c.m_params.m_biome == SceneryWorld && c.m_params.m_randomTour &&
                   c.m_seed == 4711,
               "the random tour in a code" );
        if ( biomeCount() > 510 )
        {   // A place past the nine-bit field: sixteen symbols.
            TrackSetup far = a;
            far.m_params.m_biome = biomeCount() - 1;
            const std::string longCode = encodeTrack( far );
            check( longCode.size() == 19 && longCode[4] == '-' && decodeTrack( longCode, c ) &&
                       c.m_params.m_biome == biomeCount() - 1 && c.m_seed == far.m_seed &&
                       c.m_params.m_length == far.m_params.m_length && c.m_race == far.m_race,
                   "long codes for the new places" );
        }
        // A code from before the world tour: twelve symbols, the biome in six bits.
        uint64_t v = 0x1234567ull;
        for ( int i = 0; i < 5; ++i ) v = ( v << 4 ) | 15u;
        v = ( v << 6 ) | 9u;
        v = ( v << 4 ) | 2u;
        v = ( v << 1 ) | 1u;
        std::string legacy;
        for ( int i = 11; i >= 0; --i ) legacy += "0123456789ABCDEFGHJKMNPQRSTVWXYZ"[( v >> ( i * 5 ) ) & 31];
        check( decodeTrack( legacy, c ) && c.m_seed == 0x1234567ull && c.m_params.m_biome == 9 && c.m_race &&
                   c.m_params.m_length == 5000.0,
               "old codes still work" );
    }
    {   // The rivals finish a race; the points add up.
        Race race;
        race.newChampionship( 77 );
        Track     t( race.roundSeed( 0 ), race.roundParams( 0 ) );
        PlayerCar car;
        car.reset( carSpec( 0 ), 0.0, 0.0f, t );
        race.grid( t, car, 1.0f );
        RaceEvents ev;
        float      time = 0.0f;
        for ( int i = 0; i < 120 * 400 && time < 400.0f; ++i )
        {
            t.generateTo( car.m_s + 2000.0 );
            for ( const Rival &r : race.m_rivals ) t.generateTo( r.m_s + 2000.0 );
            race.update( 1.0f / 120.0f, time, t, car, ev, true );
            time += 1.0f / 120.0f;
        }
        int finished = 0;
        for ( const Rival &r : race.m_rivals ) finished += r.m_finished ? 1 : 0;
        std::printf( "      %d of %d rivals finished %.0f m in %.0f s\n", finished, RivalCount, race.m_finishS, time );
        check( finished == RivalCount, "the rivals reach the finish" );
        const auto result = race.finish( time );
        int        sum = 0;
        for ( const ResultLine &l : result ) sum += l.m_points;
        check( result.size() == static_cast<size_t>( RivalCount + 1 ) && sum == 39, "points 10+8+6+5+4+3+2+1" );
    }
    {   // Against a 125 the field holds back, against a car it does not.
        auto fastest = []( int model )
        {
            Race race;
            race.newChampionship( 77 );
            Track     t( race.roundSeed( 0 ), race.roundParams( 0 ) );
            PlayerCar car;
            car.reset( carSpec( model ), 0.0, 0.0f, t );
            race.grid( t, car, 1.0f );
            RaceEvents ev;
            float      top = 0.0f;
            for ( int i = 0; i < 120 * 40; ++i )
            {
                car.m_s = race.m_rivals.front().m_s - 40.0;   // it keeps up, a little behind
                t.generateTo( car.m_s + 3000.0 );
                race.update( 1.0f / 120.0f, static_cast<float>( i ) / 120.0f, t, car, ev, true );
                for ( const Rival &r : race.m_rivals ) top = std::max( top, r.m_speed );
            }
            return top;
        };
        const float car = fastest( 0 ), light = fastest( CarCount );
        std::printf( "      rivals reach %.0f m/s against a car, %.0f m/s against the 125\n", car, light );
        check( carSpec( CarCount ).m_bike && light < car * 0.9f && light > carSpec( CarCount ).m_topSpeed * 0.9f,
               "a race on a slower motorcycle can be won" );
    }
    leagueTests();
    {   // Every biome is complete; the first bag of stages visits all of them.
        bool ok = true;
        for ( int b = 0; b < biomeCount(); ++b )
        {
            const BiomeDef &d = biomeDef( static_cast<BiomeE>( b ) );
            ok = ok && d.m_name && d.m_lanes >= 2 && d.m_lanes <= 4 && d.m_station >= 0 && d.m_station < stationCount() &&
                 d.m_grip > 0.5f && d.m_env.m_fogDensity > 0.0f && !d.m_props.empty();
        }
        check( ok, "all biomes defined" );
        // The route visits every place with a country once, and only those.
        int  onRoute = 0;
        bool once = true;
        for ( int b = 0; b < biomeCount(); ++b )
        {
            const bool placed = biomeDef( static_cast<BiomeE>( b ) ).m_country != nullptr &&
                                !besideRoute( static_cast<BiomeE>( b ) );
            int        n = 0;
            for ( BiomeE r : worldRoute() ) n += static_cast<int>( r ) == b ? 1 : 0;
            once = once && n == ( placed ? 1 : 0 );
            onRoute += n;
        }
        std::printf( "      %d places on the world tour, %d countries\n", onRoute, countryCount() );
        check( once && onRoute >= 450 && countryCount() >= 200, "the world tour visits every place once" );
        // Every place on the route is on the map, and the route goes round the globe.
        bool                          located = true;
        std::bitset<LongitudeSectors> sectors;
        for ( BiomeE r : worldRoute() )
        {
            GeoPoint g;
            located = located && placeLocation( r, g ) && g.m_lat >= ( biomeDef( r ).m_piste ? -90.0f : -60.0f ) && g.m_lat < 80.0f && g.m_lon >= -180.0f &&
                      g.m_lon <= 180.0f;
            if ( located ) sectors.set( static_cast<size_t>( longitudeSector( g.m_lon ) ) );
        }
        check( located && sectors.all() && longitudeSector( -180.0f ) == 0 && longitudeSector( 180.0f ) == 0,
               "every place on the map, round the globe" );
        // Career points unlock the garage step by step; the globe wants countries, not points.
        Records career;
        career.m_points = 60000;
        check( career.rimsUnlocked( 3 ) && !career.rimsUnlocked( 4 ) && career.paintUnlocked( 6 ) &&
                   !career.paintUnlocked( 8 ) && !career.decalUnlocked( DecalCount - 1 ) &&
                   !career.paintUnlocked( PaintCount - 1 ) && Records::pointsText( 25000 ) == "25 000 POINTS",
               "garage unlocks" );
        // The places seen are kept by name, so new places in the data never move them.
        Records written, read;
        written.m_seen.set( static_cast<size_t>( BiomeE::PARIS ) );
        written.m_seen.set( static_cast<size_t>( biomeCount() - 1 ) );
        written.m_postcards.set( static_cast<size_t>( BiomeE::KYOTO ) );
        const std::string file = ( std::filesystem::temp_directory_path() / "sunstreak_test_records.txt" ).string();
        written.save( file );
        read.load( file );
        std::filesystem::remove( file );
        check( read.m_seen == written.m_seen && read.m_postcards == written.m_postcards,
               "records keep places by name" );
        // The tour clock: noon is bright and starless, midnight dark with stars, whatever the place wrote.
        const Environment &paris = biomeDef( BiomeE::PARIS ).m_env;
        const Environment  noon = environmentAtHour( paris, 12.5f ), midnight = environmentAtHour( paris, 0.5f );
        check( noon.m_sunIntensity > midnight.m_sunIntensity && midnight.m_stars > 0.3f && noon.m_stars < 0.05f &&
                   midnight.m_headlights > 0.8f && noon.m_rain == paris.m_rain,
               "the hour sets the light" );
        check( biomeDef( BiomeE::KIMBERLEY ).m_unpaved == 1 && biomeDef( BiomeE::WHITE_SANDS ).m_unpaved == 2 &&
                   biomeDef( BiomeE::PARIS ).m_unpaved == 0 && carSpec( 3 ).m_dirt > 1.0f && carSpec( 0 ).m_dirt < 1.0f,
               "gravel and sand, and a car for them" );
        check( countryInfo( "JAPAN" ).m_left && !countryInfo( "FRANCE" ).m_left && countryInfo( "USA" ).m_lines == 1 &&
                   countryIndex( "GERMANY" ) >= 0 && countryTableSize() >= 204,
               "the rules of the road by country" );
        Track             t( 31337 );
        std::vector<bool> seen( static_cast<size_t>( biomeCount() ) );
        for ( int s = 0; s < biomeCount(); ++s ) seen[static_cast<size_t>( t.stageBiome( s ) )] = true;
        bool all = true;
        for ( bool v : seen ) all = all && v;
        check( all, "one bag of stages visits every biome" );
        {   // The world tour forks at borders: two carriageways and a barrier, and the side taken decides the next place.
            TrackParams tour;
            tour.m_biome = SceneryWorld;
            Track world( 99, tour, static_cast<int>( BiomeE::CLIFFS ) );
            int   forks = 0, stage = -1;
            for ( int st = 0; st < 40; ++st )
                if ( world.fork( st ).m_exists )
                {
                    ++forks;
                    if ( stage < 0 ) stage = st;
                }
            bool split = false, next = false;
            if ( stage >= 0 )
            {
                const Fork f = world.fork( stage );
                world.generateTo( f.m_at + 200.0 );
                const Segment &mid = world.segment( static_cast<long>( ( f.m_at + 100.0 ) / SegmentLength ) );
                split = ( mid.m_flags & SEG_MEDIAN ) && mid.m_lanes >= 4 && f.m_left != f.m_right;
                world.choose( stage, 1 );
                const int after = biomeDef( world.stageBiome( stage + 1 ) ).m_underwater ? stage + 2 : stage + 1;
                next = world.stageBiome( after ) == f.m_right && world.fork( stage ).m_chosen == 1;
                std::string a, b;
                forkNames( f.m_left, f.m_right, world.stageBiome( stage ), a, b );
                next = next && !a.empty() && a != b;
            }
            // Every fork's two signs read differently.
            const auto &route = worldRoute();
            int         named = 0, total = 0;
            for ( int pos = 0; pos < static_cast<int>( route.size() ); ++pos )
            {
                const RouteFork rf = routeFork( pos );
                if ( rf.m_other < 0 ) continue;
                std::string a, b;
                forkNames( route[static_cast<size_t>( rf.m_main )], route[static_cast<size_t>( rf.m_other )],
                           route[static_cast<size_t>( pos )], a, b );
                ++total;
                named += !a.empty() && a != b ? 1 : 0;
            }
            std::printf( "      %d of %d forks round the world signed apart\n", named, total );
            split = split && named == total;
            std::printf( "      %d forks in the first 40 stages from the white cliffs\n", forks );
            check( forks >= 3 && split && next, "forks at the borders" );
        }
        {   // The motorways run beside the route: a fork offers one instead of the next place, and it comes out where that
            // place's road does. None comes unasked, none twice, and a journey's goal is not passed by.
            bool              whole = !motorways().empty();
            const std::string heights = "\n" + dataText( "altitudes.txt" );
            for ( size_t i = 0; i < motorways().size(); ++i )
            {
                const BiomeE    way = motorways()[i];
                const BiomeDef &d = biomeDef( way );
                GeoPoint        g;
                const int       pos = MotorwayPos + static_cast<int>( i );
                bool            near = false;
                for ( int p = 0; p < static_cast<int>( worldRoute().size() ) && !near; ++p )
                    for ( int w : motorwaysAt( p ) ) near = near || w == pos;
                const bool good = d.m_country && d.m_road == RoadE::MOTORWAY && d.m_carriage >= 2 && placeLocation( way, g ) &&
                                  routeIndex( way ) < 0 && routePlace( pos ) == way && near &&
                                  heights.find( "\n" + biomeKey( way ) + " " ) != std::string::npos;
                if ( !good ) std::printf( "      motorway %s is not whole\n", biomeKey( way ).c_str() );
                whole = whole && good;
            }
            check( whole, "every motorway has its country, its road, its height, its place on the map and a place beside it" );
            TrackParams tour;
            tour.m_biome = SceneryWorld;
            const int de = biomeId( "RHINE_VALLEY" );
            int       offered = 0, taken = 0;
            bool      unasked = false, comesOut = true, fresh = true, goal = true;
            for ( uint64_t seed = 1; seed <= 12; ++seed )
            {
                Track            world( seed, tour, de );
                std::vector<int> driven;
                for ( int st = 0; st < 40; ++st )
                {
                    const Fork f = world.fork( st );
                    const bool left = f.m_exists && besideRoute( f.m_left ), right = f.m_exists && besideRoute( f.m_right );
                    if ( !left && !right ) continue;
                    ++offered;
                    unasked = unasked || besideRoute( world.stageBiome( st + 1 ) );   // no choice yet: on along the route
                    const BiomeE main = left ? f.m_right : f.m_left, way = left ? f.m_left : f.m_right;
                    world.choose( st, left ? -1 : 1 );
                    ++taken;
                    fresh = fresh && std::find( driven.begin(), driven.end(), static_cast<int>( way ) ) == driven.end();
                    driven.push_back( static_cast<int>( way ) );
                    comesOut = comesOut && world.stageBiome( st + 1 ) == way && f.m_leftPos == f.m_rightPos;
                    // After it the place that follows the one it passed by (over the sea there is a stage between).
                    const BiomeE out = world.stageBiome( st + 2 );
                    if ( !biomeDef( out ).m_underwater && biomeDef( out ).m_crossing == CrossingE::NONE )
                        comesOut = comesOut && out == routePlace( routeIndex( main ) + 1 );
                    // A journey to the place it passes by is not offered the motorway.
                    TrackParams trip = tour;
                    trip.m_goal = static_cast<int>( main );
                    Track to( seed, trip, de );
                    to.setTourChoices( [&] { auto c = world.tourChoices(); c.resize( static_cast<size_t>( st ) ); return c; }() );
                    const Fork g = to.fork( st );
                    goal = goal && !( g.m_exists && ( besideRoute( g.m_left ) || besideRoute( g.m_right ) ) );
                }
            }
            std::printf( "      motorways offered %d times in 12 tours of 40 stages from the Rhine\n", offered );
            check( offered >= 6 && !unasked && comesOut && fresh && goal, "forks to the motorways beside the route" );
        }
        {   // Between landmasses the tour drives a stage on the sea floor: the white cliffs to Brittany under the Channel.
            const auto &route = worldRoute();
            int         crossings = 0, seas = 0;
            for ( size_t i = 0; i < route.size(); ++i )
            {
                const int sea = seaCrossing( route[i], route[( i + 1 ) % route.size()] );
                crossings += sea >= 0 ? 1 : 0;
                seas += sea >= 0 && biomeDef( static_cast<BiomeE>( sea ) ).m_underwater ? 1 : 0;
            }
            TrackParams tour;
            tour.m_biome = SceneryWorld;
            Track      world( 99, tour, static_cast<int>( BiomeE::CLIFFS ) );
            const bool channel =
                biomeDef( world.stageBiome( 1 ) ).m_underwater &&
                world.stageBiome( 2 ) == route[static_cast<size_t>( routeIndex( BiomeE::CLIFFS ) + 1 )] &&
                !world.fork( 1 ).m_exists;
            std::printf( "      %d sea crossings round the world; stage 2 from the cliffs: %s\n", crossings,
                         placeName( world.stageBiome( 1 ) ).c_str() );
            // A third as long as a stage on land; over Sinai Africa and Asia are one by land.
            const bool shorter = world.stageLength( 1 ) == SeaStageLength &&
                                 world.stageStart( 2 ) == StageLength + SeaStageLength &&
                                 world.stageAt( StageLength + SeaStageLength + 1.0 ) == 2;
            const int  bethlehem = biomeId( "BETHLEHEM" ), sinai = biomeId( "SINAI" );
            const bool overland = bethlehem >= 0 && sinai >= 0 &&
                                  seaCrossing( static_cast<BiomeE>( bethlehem ), static_cast<BiomeE>( sinai ) ) < 0;
            // Through Africa as far as it goes: from Hesse to Madagascar over the Mozambique Channel.
            const int baobabs = biomeId( "BAOBAB_AVENUE" ), channel2 = biomeId( "MOZAMBIQUE_CHANNEL" );
            const int madagascar = baobabs >= 0 ? seaCrossing( BiomeE::MEADOW, static_cast<BiomeE>( baobabs ) ) : -1;
            std::printf( "      Hesse to Madagascar across the %s\n",
                         madagascar >= 0 ? biomeDef( static_cast<BiomeE>( madagascar ) ).m_name : "-" );
            check( crossings >= 20 && seas == crossings && channel && shorter && overland && madagascar == channel2,
                   "under the sea between landmasses, a third as long" );
        }
        {   // Real heights: La Paz lies high from the start; the Stelvio's hairpins climb to the pass on the sign.
            TrackParams paz;
            paz.m_biome = biomeId( "LA_PAZ" );
            TrackParams pass;
            pass.m_biome = biomeId( "STELVIO" );
            double high = 0.0, top = -1e9;
            if ( paz.m_biome >= 0 && pass.m_biome >= 0 )
            {
                Track road( 5, paz );
                road.generateTo( 6000.0 );
                high = road.segment( 1000 ).m_pos.m_y;
                Track st( 3, pass );
                st.generateTo( StageLength );
                for ( long j = 0; j < static_cast<long>( StageLength / SegmentLength ) - 2; ++j )
                    top = std::max( top, st.segment( j ).m_pos.m_y );
            }
            std::printf( "      La Paz at %.0f m (data %.0f), the Stelvio's top at %.0f m (sign %d)\n", high,
                         paz.m_biome >= 0 ? biomeDef( static_cast<BiomeE>( paz.m_biome ) ).m_altitude : 0.0f, top,
                         pass.m_biome >= 0 ? biomeDef( static_cast<BiomeE>( pass.m_biome ) ).m_summitHeight : 0 );
            // On the world tour from Venice at the sea: a long approach up to the Stelvio's foot, then the hairpins.
            TrackParams world;
            world.m_biome = SceneryWorld;
            const int venice = biomeId( "VENICE" );
            Track     tour( 3, world, venice );
            tour.generateTo( tour.stageStart( 2 ) );
            double peak = -1e9;
            for ( long j = tour.stageSegment( 1 ); j < tour.stageSegment( 2 ) - 2; ++j )
                peak = std::max( peak, tour.segment( j ).m_pos.m_y );
            const bool stelvio = tour.stageBiome( 1 ) == static_cast<BiomeE>( pass.m_biome );
            std::printf( "      from Venice: %s, %.1f km long, its top at %.0f m\n",
                         placeName( tour.stageBiome( 1 ) ).c_str(), tour.stageLength( 1 ) / 1000.0, peak );
            check( paz.m_biome >= 0 && pass.m_biome >= 0 && venice >= 0 && stelvio &&
                       std::abs( peak - 2757.0 ) < 200.0 &&
                       std::abs( high - biomeDef( static_cast<BiomeE>( paz.m_biome ) ).m_altitude ) < 150.0 &&
                       std::abs( top - biomeDef( static_cast<BiomeE>( pass.m_biome ) ).m_summitHeight ) < 200.0,
                   "real heights: the place's, and up to the pass" );
        }
        {   // Every pass of the world tour, from the place before it: its hairpins top out at the height on its sign.
            TrackParams world;
            world.m_biome = SceneryWorld;
            const auto &route = worldRoute();
            int         passes = 0, reached = 0;
            std::string missed;
            for ( size_t i = 0; i < route.size(); ++i )
            {
                const BiomeDef &pass = biomeDef( route[i] );
                if ( pass.m_summitHeight <= 0 ) continue;
                ++passes;
                Track tour( 11, world, static_cast<int>( route[( i + route.size() - 1 ) % route.size()] ) );
                int   st = 1;
                while ( st < 4 && tour.stageBiome( st ) != route[i] ) ++st;
                tour.generateTo( tour.stageStart( st + 1 ) );
                double peak = -1e9;   // where the board with the pass's name and height stands
                for ( long j = tour.stageSegment( st ); j < tour.stageSegment( st + 1 ) - 2; ++j )
                    if ( tour.segment( j ).m_flags & SEG_SUMMIT ) peak = std::max( peak, tour.segment( j ).m_pos.m_y );
                const double miss = std::abs( peak - pass.m_summitHeight );
                reached += miss < 200.0 ? 1 : 0;
                if ( miss >= 200.0 )
                {
                    char text[160];
                    std::snprintf( text, sizeof( text ), "  %s %.0f m at %d (%.1f km)", pass.m_name, peak,
                                   pass.m_summitHeight, tour.stageLength( st ) / 1000.0 );
                    missed += text;
                }
            }
            std::printf( "      %d of %d passes within 200 m of their sign%s\n", reached, passes, missed.c_str() );
            check( passes >= 10 && reached == passes, "every pass climbs to its sign" );
        }
        {   // The random tour: every country once, each in another part of the world, a fork between two, the sea
            // floor or a ferry between landmasses; the countries of earlier runs left out.
            TrackParams tour;
            tour.m_biome = SceneryWorld;
            tour.m_randomTour = true;
            tour.m_randomDone = { "USA", "CHINA", "BRAZIL" };
            Track                    world( 77, tour, static_cast<int>( BiomeE::MEADOW ) );
            std::vector<std::string> countries;
            int                      land = 0, apart = 0, forks = 0, under = 0, twice = 0, skipped = 0, lastFleet = -1;
            bool                     chosen = true;
            std::string              path;
            for ( int stage = 0; stage < 60; ++stage )
            {
                world.generateTo( static_cast<double>( stage + 1 ) * StageLength + 1000.0 );
                const BiomeDef &d = biomeDef( world.stageBiome( stage ) );
                if ( d.m_underwater )
                {
                    ++under;
                    continue;
                }
                const std::string c = d.m_country ? d.m_country : "";
                twice += std::find( countries.begin(), countries.end(), c ) != countries.end() ? 1 : 0;
                skipped +=
                    std::find( tour.m_randomDone.begin(), tour.m_randomDone.end(), c ) != tour.m_randomDone.end();
                countries.push_back( c );
                const int fl = static_cast<int>( countryInfo( c.c_str() ).m_fleet );
                apart += land > 0 && fl != lastFleet ? 1 : 0;
                lastFleet = fl;
                ++land;
                if ( land <= 4 ) path += ( path.empty() ? "" : ", " ) + c;
                const Fork f = world.fork( stage );
                if ( !f.m_exists ) continue;
                ++forks;
                world.choose( stage, ( stage & 1 ) ? -1 : 1 );
                const int after = biomeDef( world.stageBiome( stage + 1 ) ).m_underwater ? stage + 2 : stage + 1;
                chosen = chosen && world.stageBiome( after ) == ( ( stage & 1 ) ? f.m_left : f.m_right );
            }
            std::printf( "      random tour from Hesse: %s ...; %d countries in 60 stages, %d on the sea, %d apart\n",
                         path.c_str(), land, under, apart );
            check( twice == 0 && skipped == 0 && apart >= land - 3 && forks == land && chosen && under >= 3,
                   "the random tour: every country once, round the world" );
        }
        {   // Some seas are crossed aboard: the Channel on a car train, a few straits on ferries.
            const auto &route = worldRoute();
            int         ferries = 0, trains = 0;
            for ( size_t i = 0; i < route.size(); ++i )
            {
                const int sea = seaCrossing( route[i], route[( i + 1 ) % route.size()] );
                if ( sea < 0 ) continue;
                const CrossingE how = biomeDef( static_cast<BiomeE>( sea ) ).m_crossing;
                ferries += how == CrossingE::FERRY ? 1 : 0;
                trains += how == CrossingE::TRAIN ? 1 : 0;
            }
            TrackParams tour;
            tour.m_biome = SceneryWorld;
            Track world( 99, tour, static_cast<int>( BiomeE::CLIFFS ) );
            world.generateTo( 2.0 * StageLength + 800.0 );
            const Crossing xc = world.crossingAt( StageLength - 100.0 );
            const Segment &deck = world.segment( static_cast<long>( ( xc.m_board + 20.0 ) / SegmentLength ) );
            std::printf( "      %d ferries and %d car trains round the world\n", ferries, trains );
            check( trains >= 1 && ferries >= 3 && xc.m_type == CrossingE::TRAIN && deck.m_lanes == 2 &&
                       std::abs( deck.m_curve ) < 1e-6f,
                   "ferries and car trains" );
        }
        {   // The bench's slow-frame counters count a synthetic series right and keep the worst frame.
            FrameCounter counter;
            const float  series[] = { 5.0f, 7.9f, 16.6f, 17.0f, 33.0f, 33.4f, 38.5f, 6.0f, 16.5f };
            double       at = 0.0;
            for ( float ms : series )
            {
                at += static_cast<double>( ms ) / 1000.0;
                counter.add( ms, at, at * 30.0 );
            }
            check( counter.m_frames == 9 && counter.m_slow == 4 && counter.m_verySlow == 2 && counter.m_worstMs == 38.5f &&
                       std::abs( counter.m_worstAt - 0.1514 ) < 1e-6 && std::abs( counter.m_worstMetres - 4.542 ) < 1e-6,
                   "the bench counts the frames over 16.7 and 33.3 ms and notes when and where the worst was" );
        }
        std::printf( "      %d biomes, %d data errors\n", biomeCount(), dataErrors() );
        check( dataErrors() == 0 && biomeCount() >= static_cast<int>( BiomeE::COUNT ) &&
                   biomeId( "TUSCANY" ) == static_cast<int>( BiomeE::TUSCANY ) && biomeKey( BiomeE::PARIS ) == "PARIS",
               "the data files read cleanly" );
        {   // The mountains on the horizon: their numbers within their ranges, their outlines from the ground up and down
            // again, and each stands where its place says beside the way the stage's road takes on the whole.
            int  peaks = 0, veiled = 0;
            bool fit = true, outlines = true;
            for ( int i = 0; i < biomeCount(); ++i )
            {
                const HorizonPeak &p = biomeDef( static_cast<BiomeE>( i ) ).m_peak;
                if ( p.m_shape == PeakShapeE::NONE ) continue;
                ++peaks;
                fit = fit && peakFits( p );
                // A place whose own air already hides it would have it for nothing.
                if ( peakShow( biomeDef( static_cast<BiomeE>( i ) ).m_env, 0.0f ) < 0.3f )
                {
                    ++veiled;
                    std::printf( "      veiled by its own haze: %s\n", biomeKey( static_cast<BiomeE>( i ) ).c_str() );
                }
            }
            for ( int k = 1; k < static_cast<int>( PeakShapeE::COUNT ); ++k )
            {
                const PeakKnots &knots = peakKnots( static_cast<PeakShapeE>( k ) );
                float            high = 0.0f;
                for ( size_t i = 0; i < knots.size(); ++i )
                {
                    high = std::max( high, knots[i].y );
                    outlines = outlines && knots[i].y >= 0.0f && knots[i].y <= 1.0f && ( i == 0 || knots[i].x >= knots[i - 1].x );
                }
                outlines = outlines && high == 1.0f && knots.front().x == -1.0f && knots.front().y == 0.0f &&
                           knots.back().x == 1.0f && knots.back().y == 0.0f;
            }
            std::printf( "      %d places with a mountain on the horizon, %d veiled by their own haze\n", peaks, veiled );
            check( peaks >= 80 && fit && outlines, "the mountains on the horizon fit their ranges" );
            bool stands = true;
            for ( const char *id : { "MOUNT_FUJI", "KILIMANJARO", "CAPE_TOWN", "SAKURAJIMA" } )
            {
                TrackParams params;
                params.m_biome = biomeId( id );
                Track road( 4711, params ), twin( 4711, params );
                for ( int stage = 0; stage < 3; ++stage )
                {
                    const long first = road.stageSegment( stage );
                    twin.generateTo( static_cast<double>( first + 2000 ) * SegmentLength );
                    float x = 0.0f, z = 0.0f;
                    for ( long i = first; i < first + 2000; i += 10 )
                    {
                        x += -std::sin( twin.segment( i ).m_heading );
                        z += std::cos( twin.segment( i ).m_heading );
                    }
                    Environment env = biomeDef( static_cast<BiomeE>( params.m_biome ) ).m_env;
                    env.m_fogDensity = 0.001f;
                    placePeak( env, road, road.stageStart( stage ) + 7000.0, 0.0f );
                    const float off = std::remainder( env.m_peakAzimuth - std::atan2( x, z ), 2.0f * PI );
                    stands = stands && env.m_peakShow > 0.9f &&
                             std::abs( off + env.m_peak.m_offset * DEG2RAD ) < 0.01f;
                    env.m_fogDensity = 0.006f;
                    stands = stands && peakShow( env, 0.0f ) == 0.0f;
                    placePeak( env, road, road.stageStart( stage + 1 ), 0.0f );
                    stands = stands && env.m_peak.m_height == 0.0f;
                }
            }
            check( stands, "a mountain stands beside the road's way, hides in fog and sinks at the stage's end" );
        }
        int  shapeErrors = 0;
        bool shapesBuilt = true;
        for ( const DataShape &shape : dataShapes() )
        {
            MeshBuilder m;
            const int broken = buildDataShape( m, shape );
            shapeErrors += broken;
            if ( broken ) std::printf( "      broken lines in %s\n", shape.m_name.c_str() );
            shapesBuilt = shapesBuilt && m.triangleCount() > 0;
            if ( m.triangleCount() == 0 ) std::printf( "      empty landmark %s\n", shape.m_name.c_str() );
        }
        std::printf( "      %d landmarks from the data, %d broken lines\n", static_cast<int>( dataShapes().size() ),
                     shapeErrors );
        check( shapeErrors == 0 && shapesBuilt, "the landmarks of the data build" );
        {   // Rocks, cliffs and dunes: the same twice, sunk, inside their box, within their triangles; no unknown words.
            const struct
            {
                const char *m_line;   ///< a shape's line, its box 20 by 30 by 40 at 5 1 -3
                size_t      m_least;  ///< fewest triangles
                size_t      m_most;   ///< most triangles
            } lines[] = {
                { "rock 5 1 -3 20 30 40 A08060", 250, 500 },
                { "rock 5 1 -3 20 30 40 A08060 strata 7 c2 806040 top 507030 table 1 rough 1.5 seed 4", 250, 500 },
                { "rock 5 1 -3 20 30 40 A08060 strata 2 table 0.5", 250, 500 },
                { "rock 5 1 -3 20 30 40 A08060 top 507030 table -1 rough 1.5", 150, 500 },
                { "cliff 5 1 -3 20 30 40 A08060", 300, 700 },
                { "cliff 5 1 -3 20 30 40 A08060 strata 8 top 507030 notch 4 6 9", 300, 700 },
                { "cliff 5 1 -3 20 30 40 A08060 strata 3 notch -5 3 40", 300, 700 },
                { "dune 5 1 -3 20 30 40 D8A860 c2 A87040 seed 9", 120, 250 },
            };
            bool good = true;
            for ( const auto &l : lines )
            {
                DataShape shape;
                shape.m_lines = { l.m_line };
                MeshBuilder a, b;
                const int   broken = buildDataShape( a, shape ) + buildDataShape( b, shape );
                bool        sound = broken == 0 && a.positions() == b.positions() && a.colors() == b.colors() &&
                             a.triangleCount() >= l.m_least && a.triangleCount() <= l.m_most;
                float low = 1e9f;
                for ( size_t i = 0; i + 2 < a.positions().size(); i += 3 )
                {
                    const float x = a.positions()[i] - 5.0f, y = a.positions()[i + 1] - 1.0f, z = a.positions()[i + 2] + 3.0f;
                    low = std::min( low, y );
                    sound = sound && std::abs( x ) <= 10.01f && y <= 30.01f && std::abs( z ) <= 20.01f &&
                            std::isfinite( x + y + z );
                }
                sound = sound && std::abs( low + RockSink ) < 0.001f;
                if ( !sound ) std::printf( "      %s: %zu triangles, foot %.2f\n", l.m_line, a.triangleCount(), low );
                good = good && sound;
            }
            check( good, "rocks, cliffs and dunes are sound" );
            bool refused = true;
            for ( const char *line : { "rock 0 0 0 4 4 4 A08060 lumpy 0.3", "rock 0 0 0 4 4 4 A08060 notch 0 2 2",
                                       "dune 0 0 0 4 4 4 D8A860 strata 3", "cliff 0 0 0 4 4 4 nocolour",
                                       "cliff 0 0 0 4 4 4 A08060 notch 1", "rock 0 0 0 4 4" } )
            {
                DataShape shape;
                shape.m_lines = { line };
                MeshBuilder built;
                refused = refused && buildDataShape( built, shape ) == 1;
            }
            check( refused, "an unknown word on a rock is a data error" );
        }
        {   // Festivals on their dates: Diwali in India in early November, the Christmas markets in Germany, none in summer.
            const int diwali = festivalAt( static_cast<BiomeE>( biomeId( "AGRA" ) ), dateFromText( "11-02" ) );
            const int market = festivalAt( BiomeE::BAVARIA, dateFromText( "12-10" ) );
            const int wiesn = festivalAt( BiomeE::BAVARIA, dateFromText( "09-25" ) );
            const int none = festivalAt( BiomeE::BAVARIA, dateFromText( "07-10" ) );
            std::printf( "      %d festivals, %d broken lines\n", static_cast<int>( festivals().size() ),
                         festivalErrors() );
            check( festivalErrors() == 0 && diwali >= 0 &&
                       festivals()[static_cast<size_t>( diwali )].m_name == "DIWALI" && market >= 0 &&
                       festivals()[static_cast<size_t>( market )].m_name == "CHRISTMAS MARKET" && wiesn >= 0 &&
                       festivals()[static_cast<size_t>( wiesn )].m_name == "OKTOBERFEST" && none < 0,
                   "festivals on their dates" );
        }
        {   // Towns dressed for the season: every shape named is there, fits its budget and keeps clear of the road, the
            // days of the new festivals, the shares of triangles.
            bool   known = true, light = true;
            size_t dressed = 0;
            for ( const Festival &f : festivals() )
            {
                std::vector<std::pair<const Dressing *, size_t>> pieces = { { &f.m_lampposts, size_t{ 160 } },
                                                                         { &f.m_centre, FestiveCentreTriangles } };
                for ( const Dressing &d : f.m_fronts ) pieces.push_back( { &d, size_t{ 230 } } );
                dressed += f.m_fronts.empty() && f.m_lampposts.m_shape.empty() ? 0 : 1;
                for ( const auto &[d, most] : pieces )
                {
                    if ( d->m_shape.empty() || festiveBuiltIn( d->m_shape ) ) continue;
                    const int v = landmarkByName( d->m_shape );
                    bool      found = false;
                    for ( const DataShape &shape : dataShapes() )
                    {
                        if ( shape.m_name != d->m_shape ) continue;
                        found = true;
                        MeshBuilder m;
                        buildDataShape( m, shape );
                        if ( m.triangleCount() > most )
                        {
                            light = false;
                            std::printf( "      %s: %zu triangles, at most %zu\n", d->m_shape.c_str(), m.triangleCount(), most );
                        }
                    }
                    if ( v < 0 || !found ) std::printf( "      no shape %s\n", d->m_shape.c_str() );
                    known = known && v >= 0 && found;
                }
            }
            std::printf( "      %d of the festivals dress the towns\n", static_cast<int>( dressed ) );
            check( known && dressed >= 25, "every decoration a festival names exists" );
            check( light && FestiveMaxTriangles <= 4500, "the decorations stay within their triangles" );
            auto on = []( const char *place, const char *day, const char *name )
            {
                const int f = festivalAt( static_cast<BiomeE>( biomeId( place ) ), dateFromText( day ) );
                const bool is = f >= 0 && festivals()[static_cast<size_t>( f )].m_name == name;
                if ( !is ) std::printf( "      %s on %s: not %s\n", place, day, name );
                return is;
            };
            const bool days = on( "MUNICH", "12-20", "CHRISTMAS MARKET" ) && on( "STOCKHOLM", "12-13", "CHRISTMAS" ) &&
                              on( "MANILA", "12-10", "CHRISTMAS" ) && on( "BEIJING", "02-05", "LUNAR NEW YEAR" ) &&
                              on( "MUMBAI", "11-01", "DIWALI" ) && on( "MEXICO_CITY", "11-02", "DAY OF THE DEAD" ) &&
                              on( "ISTANBUL", "02-20", "RAMADAN EVENINGS" ) && on( "TOKYO", "01-02", "NEW YEAR IN JAPAN" ) &&
                              on( "NEW_YORK", "12-20", "CHRISTMAS" ) && on( "TOKYO", "12-31", "NEW YEAR" );
            check( days, "the towns' festivals come on their days" );
            // Rays find the wall of a box and miss beside it.
            MeshBuilder wall;
            wall.quad( { 2.0f, 0.0f, -1.0f }, { 2.0f, 0.0f, 1.0f }, { 2.0f, 3.0f, 1.0f }, { 2.0f, 3.0f, -1.0f }, WHITE );
            check( std::abs( rayHit( wall, 0, { 5.0f, 1.0f, 0.0f }, { -1.0f, 0.0f, 0.0f } ) - 3.0f ) < 0.001f &&
                       rayHit( wall, 0, { 5.0f, 1.0f, 4.0f }, { -1.0f, 0.0f, 0.0f } ) < 0.0f,
                   "a ray finds the wall it hangs a decoration on" );
        }
        {   // The real climate: snow and bare trees in Bavaria in January but not in July, autumn and spring there, the seasons
            // of Patagonia turned round, none in Agra, the monsoon of Mumbai.
            auto look = []( const char *place, const char *day )
            { return seasonAt( static_cast<BiomeE>( biomeId( place ) ), dateFromText( day ) ); };
            const SeasonLook    bavJan = look( "BAVARIA", "01-15" ), bavJul = look( "BAVARIA", "07-15" ),
                                bavOct = look( "BAVARIA", "10-20" );
            const SeasonLook    bavApr = look( "BAVARIA", "04-25" ), patJan = look( "PATAGONIA", "01-15" ),
                                patJul = look( "PATAGONIA", "07-15" );
            const SeasonLook    agra = look( "AGRA", "01-15" );
            const PlaceClimate *mumbai = placeClimate( static_cast<BiomeE>( biomeId( "MUMBAI" ) ) );
            const float         monsoon = mumbai ? climatePrecipitation( *mumbai, dateFromText( "07-15" ) ) : 0.0f;
            const float         dry = mumbai ? climatePrecipitation( *mumbai, dateFromText( "01-15" ) ) : 1000.0f;
            std::printf(
                "      Bavaria January snow %.2f bare %.2f, July snow %.2f, October autumn %.2f, April spring %.2f; Patagonia January %.2f July %.2f; "
                "Mumbai %.0f mm in July, %.0f in January; %d broken lines\n",
                bavJan.m_winter, bavJan.m_bare, bavJul.m_winter, bavOct.m_autumn, bavApr.m_spring, patJan.m_winter,
                patJul.m_winter, monsoon, dry, climateErrors() );
            check( climateErrors() == 0 && bavJan.m_winter > 0.7f && bavJan.m_bare > 0.7f && bavJul.m_winter == 0.0f &&
                       bavOct.m_autumn > 0.3f && bavApr.m_spring > 0.2f && patJan.m_winter == 0.0f &&
                       patJul.m_winter > 0.2f && agra.m_winter == 0.0f && agra.m_autumn == 0.0f &&
                       agra.m_spring == 0.0f && agra.m_bare == 0.0f && monsoon > 300.0f && dry < 5.0f,
                   "the seasons and the rain follow the real climate" );
        }
        {   // The dust behind a car: more in the desert of Huacachina than in the wet hills of Connemara.
            const PlaceClimate *desert = placeClimate( static_cast<BiomeE>( biomeId( "HUACACHINA" ) ) );
            const PlaceClimate *wet = placeClimate( static_cast<BiomeE>( biomeId( "CONNEMARA" ) ) );
            const float         dusty = desert ? climateDustiness( *desert ) : 0.0f,
                                damp = wet ? climateDustiness( *wet ) : 9.0f;
            std::printf( "      dust: %.2f in the desert, %.2f in the wet hills\n", dusty, damp );
            check( dusty > 1.5f && damp < 0.7f, "a dry climate raises more dust" );
        }
        {   // The trail behind a vehicle in traffic: in its lane, below its roof, and thin enough to see the vehicle.
            Rng   r( 7 );
            float reach = 0.0f, lift = 0.0f;
            int   alpha = 0;
            for ( TrailE kind : { TrailE::DUST, TrailE::SPRAY, TrailE::SLUSH } )
                for ( int i = 0; i < 300; ++i )
                {
                    const Particle p = trafficTrail( kind, Color{ 150, 110, 80, 255 }, Vector3{ 0.0f, 0.0f, 25.0f }, r );
                    reach = std::max( reach, spriteReach( p ) );
                    lift = std::max( lift, p.m_vel.y * 0.5f * p.m_maxLife );
                    alpha = std::max( alpha, static_cast<int>( p.m_color.a ) );
                }
            std::printf( "      traffic trail: reach %.2f m, lift %.2f m, alpha %d\n", reach, lift, alpha );
            // The rear wheels of a car stand 0.63 m off its middle, half a lane is 1.85 m wide.
            check( reach <= TrailReach && 0.63f + reach <= 0.5f * LaneWidth && lift < 0.6f && alpha <= 100,
                   "the trail behind a vehicle in traffic stays in its lane, low and thin" );
        }
        {   // The air of Delhi: thick in a winter night, thin on a monsoon afternoon; no change without a date or an hour.
            const BiomeE     delhi = static_cast<BiomeE>( biomeId( "DELHI" ) );
            const PlaceSmog *air = placeSmog( delhi );
            const float      winter = smogAt( delhi, dateFromText( "12-15" ), 22.0f ),
                             monsoon = smogAt( delhi, dateFromText( "08-15" ), 15.0f );
            const float      plain = smogAt( delhi, -1.0f, -1.0f ), base = smogOf( biomeDef( delhi ) );
            std::printf(
                "      Delhi smog: %.2f on a December night, %.2f on an August afternoon, %.2f without date and hour; %d broken lines\n",
                winter, monsoon, plain, smogProfileErrors() );
            check( smogProfileErrors() == 0 && air && winter > monsoon + 0.3f && plain == base &&
                       smogAt( BiomeE::BAVARIA, 0.5f, 12.0f ) <= 1.0f,
                   "the smog follows the month and the hour" );
        }
        {   // The air of the regions (data/air.txt): read cleanly, there for every place on the map, within its bounds.
            int places = 0, bare = 0, outside = 0;
            for ( int b = 0; b < biomeCount(); ++b )
            {
                const BiomeE at = static_cast<BiomeE>( b );
                if ( !biomeDef( at ).m_country ) continue;
                ++places;
                for ( int month = -1; month < 12; ++month )
                {
                    const AirLook a = airOf( at, month < 0 ? -1.0f : ( static_cast<float>( month ) + 0.5f ) / 12.0f );
                    if ( month < 0 && a.m_dustShare == 0.0f && a.m_haze == 1.0f && a.m_skyBlue == 0.0f &&
                         a.m_contrast == 1.0f && a.m_sunWarm == 0.0f && a.m_saturation == 1.0f && a.m_glow == 0.0f )
                        ++bare;
                    if ( !( a.m_dustShare >= 0.0f && a.m_dustShare <= 0.6f && a.m_haze >= 0.6f && a.m_haze <= 1.5f &&
                            std::abs( a.m_sunWarm ) <= 1.0f && std::abs( a.m_skyBlue ) <= 1.0f && a.m_contrast >= 0.85f &&
                            a.m_contrast <= 1.2f && a.m_saturation >= 0.8f && a.m_saturation <= 1.2f && a.m_glow >= 0.0f &&
                            a.m_glow <= 1.0f ) )
                        ++outside;
                }
            }
            bool clear = true;
            for ( int d = 0; d <= 250; d += 10 )
                clear = clear && airFogFactor( 1.5f, static_cast<float>( d ) ) <= 1.0f;
            const BiomeE  sahel = static_cast<BiomeE>( biomeId( "SAHEL" ) );
            const AirLook january = airOf( sahel, dateFromText( "01-15" ) ), july = airOf( sahel, dateFromText( "07-15" ) ),
                          tibet = airOf( static_cast<BiomeE>( biomeId( "TIBET" ) ), -1.0f );
            std::printf( "      air of %d places: %d bare, %d out of bounds, %d broken lines; Sahel dust %.2f in January, "
                         "%.2f in July\n",
                         places, bare, outside, airErrors(), january.m_dustShare, july.m_dustShare );
            check( airErrors() == 0 && airLines().size() >= 30 && places > 500 && bare == 0 && outside == 0 && clear &&
                       january.m_dustShare > july.m_dustShare + 0.2f && tibet.m_haze < 0.8f && tibet.m_skyBlue > 0.9f,
                   "every place has its air, within bounds, and hides nothing near" );
        }
        {   // The tone of water: silt by season, pollution, the open sea, the clear upper Ganges, and where a river runs.
            auto biome = []( const char *id ) { return static_cast<BiomeE>( biomeId( id ) ); };
            auto brown = []( const WaterTone &t ) { return static_cast<int>( t.m_color.r ) - static_cast<int>( t.m_color.b ); };
            auto sat = []( const WaterTone &t )
            {
                return static_cast<int>( std::max( { t.m_color.r, t.m_color.g, t.m_color.b } ) ) -
                       static_cast<int>( std::min( { t.m_color.r, t.m_color.g, t.m_color.b } ) );
            };
            const BiomeE kerala = biome( "KERALA" ), goa = biome( "GOA" ), ganges = biome( "UTTARAKHAND" );
            // The wet months of Kerala (August) against its dry ones (February): browner and duller in the wet.
            const WaterTone wet = waterTone( kerala, true, 0.60f ), dry = waterTone( kerala, true, 0.12f );
            check( brown( wet ) > brown( dry ) + 4 && wet.m_gloss < dry.m_gloss, "a silty river is browner and duller in the wet season" );
            // Pollution greys inland water and dulls it; silt alone does not (a clean muddy river keeps its colour).
            BiomeDef clean = biomeDef( kerala ), dirty = biomeDef( kerala );
            clean.m_waterPollution = 20.0f;
            dirty.m_waterPollution = 90.0f;
            const PlaceClimate *kc = placeClimate( kerala );
            const WaterTone     c0 = waterToneOf( clean, kc, true, 0.12f ), c1 = waterToneOf( dirty, kc, true, 0.12f );
            check( sat( c1 ) < sat( c0 ) && c1.m_gloss < c0.m_gloss && c1.m_color.g >= c1.m_color.r,
                   "pollution greys inland water green and dulls it" );
            // Water pollution beats the country's, which beats the air's index; the thresholds are the litter's.
            BiomeDef figures = biomeDef( kerala );
            figures.m_pollution = 80.0f;
            figures.m_waterPollution = -1.0f;
            const float viaAir = waterPollutionOf( figures );
            figures.m_waterPollution = 35.0f;
            const float own = waterPollutionOf( figures );
            figures.m_waterPollution = 85.0f;
            check( std::abs( viaAir - 0.9f ) < 0.001f && own == 0.0f && waterPollutionOf( figures ) == 1.0f &&
                       biomeDef( biome( "LAVAUX" ) ).m_waterPollution >= 0.0f,
                   "inland water follows the water figure, then the air's index" );
            // The open sea is not browned or greyed by the country's index: Goa's stays turquoise in every month.
            bool turquoise = true;
            for ( float phase : { 0.1f, 0.35f, 0.6f, 0.85f } )
            {
                const WaterTone sea = waterTone( goa, false, phase );
                turquoise = turquoise && sea.m_color.b > sea.m_color.r + 40 && sea.m_color.g > sea.m_color.r + 30;
            }
            check( turquoise, "the open sea keeps its colour whatever the country's pollution" );
            // The upper Ganges is hand-set teal and clear: monsoon or not, whatever India's figures.
            bool teal = true;
            for ( float phase : { 0.1f, 0.35f, 0.6f, 0.85f } )
            {
                const WaterTone up = waterTone( ganges, true, phase );
                teal = teal && up.m_color.b > up.m_color.r + 40 && up.m_color.g > up.m_color.r + 30;
            }
            check( teal, "the upper Ganges stays clear teal all year" );
            {   // Varanasi on the lower Ganges: a place of its own with its line in every data file; the river is brown in
                // the monsoon, greener and clearer in winter.
                const BiomeE        vns = biome( "VARANASI" );
                const BiomeDef     &vd = biomeDef( vns );
                const int           pos = routeIndex( vns );
                const std::vector<BiomeE> &tour = worldRoute();
                const ScriptName   *script = scriptName( vns );
                const WaterTone     monsoon = waterTone( vns, true, dateFromText( "07-25" ) ),
                                    winter = waterTone( vns, true, dateFromText( "01-20" ) );
                const BiomeDef &alone = biomeDef( biome( "JERUSALEM" ) );
                check( alone.m_nameAlone && !shownCountry( alone ) && placeName( biome( "JERUSALEM" ) ) == "JERUSALEM",
                       "a town of disputed status is shown by its name alone" );
                check( biomeId( "VARANASI" ) >= 0 && vd.m_fresh && !vd.m_underwater && std::string( vd.m_country ) == "INDIA",
                       "Varanasi exists and its water is fresh" );
                check( placeClimate( vns ) && vd.m_altitude > 50.0f && vd.m_altitude < 100.0f &&
                           smogAt( vns, dateFromText( "01-15" ), 12.0f ) > smogAt( vns, dateFromText( "08-15" ), 12.0f ),
                       "Varanasi has a climate, an altitude of the plain and a smog of its own (thick in winter)" );
                check( pos > 0 && pos + 1 < static_cast<int>( tour.size() ) &&
                           tour[static_cast<size_t>( pos - 1 )] == biome( "MADHYA_PRADESH" ) &&
                           tour[static_cast<size_t>( pos + 1 )] == biome( "MUMBAI" ),
                       "Varanasi lies on the tour between Madhya Pradesh and Mumbai" );
                check( script && script->m_lines.size() > 20 && script->m_width > 1.0f,
                       "Varanasi has its name in Devanagari for the signs" );
                check( brown( monsoon ) > brown( winter ) + 10 && brown( monsoon ) > 25,
                       "the Ganges at Varanasi is brown in the monsoon and clearer in winter" );
            }
            // Where a river runs: not over causeways, not between two seas; a wadi runs only in the wet months.
            check( bridgeHasRiver( biome( "SWISS_ALPS" ) ) && bridgeHasRiver( biome( "LAVAUX" ) ) &&
                       !bridgeHasRiver( biome( "OKAVANGO" ) ) && !bridgeHasRiver( biome( "MALDIVES" ) ) &&
                       !bridgeHasRiver( biome( "ORESUND" ) ),
                   "rivers run under the bridges of the valleys, not over the sea" );
            const BiomeE canyon = biome( "BLACK_CANYON" );
            check( riverFlow( canyon, 0.42f ) < 0.2f && riverFlow( canyon, 0.1f ) > 0.5f &&
                       riverFlow( biome( "SWISS_ALPS" ), 0.42f ) == 1.0f,
                   "a river in dry land runs only in the wet months" );
            // A hand-set colour of data/waters.txt is read; the file may be empty.
            check( waterErrors() == 0, "data/waters.txt is well formed" );
            // The data's classes: places that name a river or a lake are inland, the sea's are not.
            check( biomeDef( biome( "LAKE_BAIKAL" ) ).m_fresh && biomeDef( biome( "AGRA" ) ).m_fresh &&
                       !biomeDef( goa ).m_fresh && !biomeDef( biome( "BIG_SUR" ) ).m_fresh,
                   "lakes and rivers are marked inland" );
            // The water figure never lies far above the country's air figure: Iceland and Greenland keep clean lakes.
            bool tame = true;
            for ( int i = 0; i < countryTableSize(); ++i )
            {
                const RoadCustoms &rc = roadCustoms( countryAt( i ).m_name );
                if ( rc.m_waterPollution >= 0.0f && rc.m_pollution > 0.0f && rc.m_waterPollution > rc.m_pollution + 20.0f )
                    tame = false;
            }
            check( tame && roadCustoms( "ICELAND" ).m_waterPollution <= 35.0f &&
                       roadCustoms( "GREENLAND" ).m_waterPollution <= 35.0f,
                   "the water figure of a country stays within 20 of its air figure" );
            std::printf( "      water: Kerala R-B %d wet, %d dry; polluted saturation %d against %d" "\n", brown( wet ),
                         brown( dry ), sat( c1 ), sat( c0 ) );
        }
        {   // Guard rails, parapets and tunnel mouths by country (data/roads.txt, RoadEdge.h).
            int missing = 0;
            for ( int i = 0; i < countryTableSize(); ++i )
                if ( roadCustoms( countryAt( i ).m_name ).m_rail == GuardE::NONE ) ++missing;
            const RoadCustoms  japan = roadCustoms( "JAPAN" ), sweden = roadCustoms( "SWEDEN" );
            const RoadCustoms  stelvio = roadCustoms( biomeDef( static_cast<BiomeE>( biomeId( "STELVIO" ) ) ) );
            size_t             most = 0;
            for ( int k = 0; k < static_cast<int>( GuardE::COUNT ); ++k )
                for ( long j = 0; j < 4; ++j )
                {
                    EdgeRun run;
                    run.m_to = { 0.0f, 0.0f, 5.0f };
                    run.m_outA = run.m_outB = { 1.0f, 0.0f, 0.0f };
                    run.m_index = j;
                    MeshBuilder mesh;
                    buildGuard( mesh, run, static_cast<GuardE>( k ), {}, {} );
                    most = std::max( most, mesh.triangleCount() );
                }
            check( roadErrors() == 0 && missing == 0 && most > 0 && most <= 40 && japan.m_portal == PortalE::COLLAR &&
                       sweden.m_rail == GuardE::CABLE && stelvio.m_rail == GuardE::STONES &&
                       stelvio.m_portal == PortalE::ARCH &&
                       roadCustoms( biomeDef( static_cast<BiomeE>( biomeId( "YOSEMITE" ) ) ) ).m_rail == GuardE::WOOD,
                   "every country has its guard rail; regions and places have their own" );
            std::printf( "      road edges: %d countries without a rail, %d triangles at most per segment\n", missing,
                         static_cast<int>( most ) );
        }
        {   // The floating litter follows the plastic score; the same thresholds as the roadside litter.
            BiomeDef d = biomeDef( static_cast<BiomeE>( biomeId( "KERALA" ) ) );
            d.m_plastic = 35.0f;
            const float none = flotsamOf( d );
            d.m_plastic = 85.0f;
            const float most = flotsamOf( d );
            d.m_plastic = -1.0f;
            d.m_waterPollution = 60.0f;
            check( none == 0.0f && most == 1.0f && std::abs( flotsamOf( d ) - 0.5f ) < 0.001f,
                   "flotsam follows the plastic score, else the water pollution" );
        }
        {   // What OpenStreetMap shows: poles of overhead lines beside some country roads, more gravel and concrete where measured.
            int poles = 0, wood = 0, concrete = 0, steel = 0, gravelly = 0, slabs = 0;
            for ( int i = 0; i < biomeCount(); ++i )
            {
                const BiomeDef &d = biomeDef( static_cast<BiomeE>( i ) );
                poles += d.m_poleKind > 0 ? 1 : 0;
                wood += d.m_poleKind == 1 ? 1 : 0;
                concrete += d.m_poleKind == 2 ? 1 : 0;
                steel += d.m_poleKind == 3 ? 1 : 0;
                gravelly += d.m_gravel >= 0.3f ? 1 : 0;
                slabs += d.m_concrete ? 1 : 0;
            }
            std::printf(
                "      roadside: %d places with poles (%d wood, %d concrete, %d steel), %d with gravel from 30 %%, %d on concrete; %d broken lines\n",
                poles, wood, concrete, steel, gravelly, slabs, roadsideErrors() );
            check( roadsideErrors() == 0 && poles >= 20 && wood > 0 && concrete > 0 && steel > 0,
                   "the roadside data reaches the places" );
        }
        {   // The wires of the overhead lines (six conductors where measured), guard rails where mapped thickly, and the sun's
            // real height: high at noon in a summer in Berlin, low in a winter, vertical at the equator at the equinox, below
            // the horizon in a polar night at noon and above it at midnight in the polar summer.
            int sixWires = 0, rails = 0;
            for ( int i = 0; i < biomeCount(); ++i )
            {
                sixWires += biomeDef( static_cast<BiomeE>( i ) ).m_poleWires >= 6 ? 1 : 0;
                rails += biomeDef( static_cast<BiomeE>( i ) ).m_railLeft ? 1 : 0;
            }
            const float june = dateFromText( "06-21" ), december = dateFromText( "12-21" ),
                        march = dateFromText( "03-21" );
            const float summerNoon = sunHeightAt( 52.5f, june, 12.0f ),
                        winterNoon = sunHeightAt( 52.5f, december, 12.0f );
            const float equator = sunHeightAt( 0.0f, march, 12.0f ), polarNoon = sunHeightAt( 70.0f, december, 12.0f );
            const float midnightSun = sunHeightAt( 70.0f, june, 0.0f );
            std::printf(
                "      sun: Berlin noon %.1f (June) %.1f (December), equator %.1f, 70 N noon in December %.1f, midnight in June %.1f; "
                "%d places with six conductors, %d with guard rails\n",
                summerNoon, winterNoon, equator, polarNoon, midnightSun, sixWires, rails );
            check( std::abs( summerNoon - 61.0f ) < 1.0f && std::abs( winterNoon - 14.0f ) < 1.0f && equator > 88.0f &&
                       polarNoon < 0.0f && midnightSun > 2.0f,
                   "the sun stands where it really stands" );
        }
        {   // Road customs: miles and boards in the USA, cameras in Germany, EU plates in France, toll plazas in Italy.
            const RoadCustoms &usa = roadCustoms( "USA" ), &germany = roadCustoms( "GERMANY" ),
                              &france = roadCustoms( "FRANCE" );
            int tolls = 0, cameras = 0;
            for ( uint64_t seed = 1; seed <= 8; ++seed )
            {
                TrackParams italy, bavaria;
                italy.m_biome = biomeId( "TUSCANY" );
                bavaria.m_biome = static_cast<int>( BiomeE::BAVARIA );
                Track a( seed, italy ), b( seed, bavaria );
                a.generateTo( 3000.0 );
                b.generateTo( 3000.0 );
                double s = 0.0;
                int    limit = 0;
                bool   mph = false;
                tolls += stageToll( a, 0, s ) ? 1 : 0;
                if ( stageCamera( b, 0, s, limit, mph ) )
                {
                    ++cameras;
                    if ( cameras == 1 )
                        std::printf( "      the first speed camera: drive %d, %.0f m, %d km/h\n",
                                     static_cast<int>( seed ), s, limit );
                }
            }
            std::printf(
                "      road customs: %d broken lines; of 8 drives %d with a toll plaza, %d with a speed camera\n",
                roadErrors(), tolls, cameras );
            check( roadErrors() == 0 && tolls >= 3 && cameras >= 3 && usa.m_mph && usa.m_board && germany.m_cameras &&
                       !germany.m_mph && roadCustoms( "ITALY" ).m_tolls &&
                       !roadCustoms( nullptr ).m_tolls && france.m_lamp == LampSodium &&
                       roadCustoms( "JAPAN" ).m_lamp == LampCool && germany.m_lamp == LampWarm &&
                       germany.m_post == postStyle( PostSchemeWhite, PostBodyBand ) &&
                       usa.m_post == postStyle( PostSchemeWhiteYellow, PostBodyFlex ) &&
                       roadCustoms( "AUSTRALIA" ).m_post == postStyle( PostSchemeRedWhite, PostBodyPlain ) &&
                       roadCustoms( "ITALY" ).m_post == postStyle( PostSchemeRedWhite, PostBodyBand ) &&
                       france.m_post == postStyle( PostSchemeSame, PostBodyPlain ) &&
                       roadCustoms( "CZECHIA" ).m_post == postStyle( PostSchemeYellowWhite, PostBodyBand ) &&
                       roadCustoms( "ALBANIA" ).m_post == postStyle( PostSchemeRedWhite, PostBodyBand ) &&
                       roadCustoms( "GHANA" ).m_post == postStyle( PostSchemeSame, PostBodyStripesRed ) &&
                       roadCustoms( "ICELAND" ).m_post == postStyle( PostSchemeSame, PostBodyYellowFlat ) &&
                       roadCustoms( "NEW ZEALAND" ).m_post == PostSchemeDefault &&
                       roadCustoms( "JAPAN" ).m_post == PostSchemeDefault,
                   "road customs by country" );
        }
        {   // Road works: every shape has triangles and is tall enough to be seen, every country has a style of its own,
            // the cones and boards stand where they always did, and what works there keeps off the open lanes.
            bool shapes = true;
            auto tall = [&]( const MeshBuilder &mb, float least )
            {
                float top = 0.0f;
                for ( size_t i = 1; i < mb.positions().size(); i += 3 ) top = std::max( top, mb.positions()[i] );
                shapes = shapes && !mb.positions().empty() && top >= least && mb.positions().size() / 9 <= 1500;
            };
            for ( int k = 0; k < WorksLines; ++k )
                for ( int v = 0; v < worksVariants( static_cast<WorksLineE>( k ) ); ++v )
                {
                    MeshBuilder mb;
                    buildWorksLine( mb, static_cast<WorksLineE>( k ), v );
                    tall( mb, 0.7f );
                }
            for ( int k = 0; k < WorksSigns; ++k )
                for ( int dir = 0; dir < 2; ++dir )
                {
                    MeshBuilder mb;
                    buildWorksSign( mb, static_cast<WorksSignE>( k ), dir );
                    tall( mb, 1.0f );
                }
            for ( int k = 0; k < WorksMachines; ++k )
            {
                MeshBuilder mb;
                buildWorksMachine( mb, static_cast<WorksMachineE>( k ) );
                tall( mb, 1.5f );
                for ( size_t i = 0; i < mb.positions().size(); i += 3 )
                    shapes = shapes && std::abs( mb.positions()[i] ) <= WorksMachineHalfW + 0.01f &&
                             std::abs( mb.positions()[i + 2] ) <= WorksMachineHalfL + 0.01f;
            }
            check( shapes, "every road work shape has its triangles, its height and its space" );
            int without = 0;
            for ( int i = 0; i < countryTableSize(); ++i )
                if ( !roadCustoms( countryAt( i ).m_name ).m_works )
                {
                    std::printf( "      no road works style: %s\n", countryAt( i ).m_name );
                    ++without;
                }
            check( without == 0 && roadCustoms( "USA" ).m_worksLine == WorksLineE::DRUM &&
                       roadCustoms( "GERMANY" ).m_worksLine == WorksLineE::BAKE &&
                       roadCustoms( "JAPAN" ).m_worksSign == WorksSignE::DUMMY &&
                       roadCustoms( "KENYA" ).m_worksSign == WorksSignE::FLAGMAN,
                   "every country has its road works" );
            TrackParams p;
            p.m_obstacles = 9;
            Track road( 5, p );
            road.generateTo( 60000.0 );
            Models models;
            models.layoutTraffic();
            int  zones = 0, sites = 0;
            bool asBefore = true, clear = true;
            for ( long z = static_cast<long>( 1000.0f / SegmentLength ); z < road.endIndex() - 400 && zones < 12; ++z )
            {
                if ( !( road.segment( z ).m_flags & SEG_ROADWORKS ) || road.segment( z - 1 ).m_flags & SEG_ROADWORKS )
                    continue;
                ++zones;
                PlayerCar me;
                me.reset( carSpec( 0 ), static_cast<double>( z ) * SegmentLength - 200.0, 0.0f, road );
                Traffic traffic;
                traffic.reset( 11, me.m_s );
                traffic.m_density = 0.0f;
                TrafficEvents ev;
                traffic.update( 1.0f / 60.0f, road, me, models, ev );
                // The places as they were before there were styles: five in a taper, a board, one every other segment.
                std::vector<std::pair<double, int>> want, got;
                const long last = std::min( static_cast<long>( ( me.m_s + 900.0 ) / SegmentLength ), road.endIndex() - 2 );
                auto       put = [&]( double s, int kind )
                {
                    if ( s >= me.m_s - 60.0 ) want.emplace_back( s, kind );
                };
                for ( long i = road.firstIndex() + 1; i <= last; ++i )
                {
                    const Segment &g = road.segment( i );
                    if ( !( g.m_flags & SEG_ROADWORKS ) || !g.m_blockedLanes ) continue;
                    const double s = static_cast<double>( i ) * SegmentLength;
                    if ( !( road.segment( i - 1 ).m_flags & SEG_ROADWORKS ) )
                    {
                        for ( int k = 0; k < 5; ++k ) put( s - 24.0 + 6.0 * k, 0 );
                        put( s - 30.0, g.m_blockedLanes & 1u ? 2 : 1 );
                    }
                    if ( i % 2 == 0 ) put( s, 0 );
                }
                for ( const Obstacle &o : traffic.m_obstacles ) got.emplace_back( o.m_s, o.m_kind );
                asBefore = asBefore && want == got;
                sites += static_cast<int>( traffic.m_sites.size() );
                for ( const Worksite &w : traffic.m_sites )
                {
                    const Segment &g = road.segment( static_cast<long>( w.m_s / SegmentLength ) );
                    clear = clear && std::abs( w.m_x ) - WorksMachineHalfW > g.m_halfWidth - g.laneWidth() + 0.2f &&
                            w.m_x * w.m_open < 0.0f;
                }
                for ( const WorkPerson &w : traffic.m_workers )
                {
                    const Segment &g = road.segment( static_cast<long>( w.m_s / SegmentLength ) );
                    clear = clear && std::abs( w.m_x ) > g.m_halfWidth - g.laneWidth() + 0.5f;
                }
            }
            std::printf( "      road works: %d looked at (as before: %d), %d machines\n", zones, asBefore ? 1 : 0, sites );
            check( zones >= 5 && asBefore, "the cones and boards of a road work stand where they always did" );
            check( clear && sites > 0, "road works have machines and people, never on an open lane" );
        }
        {   // Roads with habits (data/surface.txt): the table, a road unchanged, a car over a bump, the bridge in time.
            std::set<std::string> humped;
            int                   draws = 0, fords = 0;
            BiomeE                topes = BiomeE::MEADOW;
            bool                  found = false;
            for ( int b = 0; b < biomeCount(); ++b )
            {
                const BiomeDef    &def = biomeDef( static_cast<BiomeE>( b ) );
                const PlaceHabits &h = placeHabits( static_cast<BiomeE>( b ) );
                if ( h.m_bump != BumpE::NONE && def.m_country ) humped.insert( def.m_country );
                draws += h.m_draw != DrawE::NONE ? 1 : 0;
                fords += h.m_ford ? 1 : 0;
                if ( !found && h.m_bump == BumpE::TOPE && !def.m_town && def.m_park == ParkE::NONE && placeHasHouses( def ) )
                    topes = static_cast<BiomeE>( b ), found = true;
            }
            check( habitErrors() == 0, "data/surface.txt is well formed" );
            std::printf( "      habits: bumps in %d countries, fords in %d places, opening bridges in %d\n",
                         static_cast<int>( humped.size() ), fords, draws );
            check( humped.size() >= 45 && draws >= 20 && fords >= 10, "bumps, bridges and fords where the world has them" );
            TrackParams with, without;
            with.m_biome = without.m_biome = static_cast<int>( topes );
            with.m_habits = 2;
            Track a( 5, with ), b( 5, without );
            a.generateTo( 14000.0 );
            b.generateTo( 14000.0 );
            bool same = true;
            for ( long j = 0; j < 2700; ++j )
                same = same && a.segment( j ).m_pos.m_y == b.segment( j ).m_pos.m_y &&
                       a.segment( j ).m_curve == b.segment( j ).m_curve && a.segment( j ).m_flags == b.segment( j ).m_flags;
            check( same, "habits leave the road as it is" );
            Bump bump, none;
            bool got = false, clean = true;
            for ( long j = 0; j < 2700 && !got; ++j ) got = bumpAt( a, j, bump );
            for ( long j = 0; j < 2700; ++j ) clean = clean && !bumpAt( b, j, none );
            check( got && clean, "villages have speed bumps, a race's road has none" );
            if ( got )
            {
                PlayerCar car;
                car.reset( carSpec( 0 ), bump.m_s - 60.0, a.segment( bump.m_segment ).laneX( 0 ), a );
                car.m_speed = 55.6f;
                bool     flew = false, landed = false;
                CarInput in;
                in.m_throttle = 1.0f;
                for ( int i = 0; i < 360; ++i )
                {
                    car.update( in, a, 1.0f / 120.0f, false );
                    flew = flew || car.m_airborne;
                    landed = landed || ( flew && !car.m_airborne );
                }
                check( flew && landed && car.m_crashTimer <= 0.0f && car.m_s > bump.m_s + 30.0 &&
                           std::abs( car.m_x ) < a.frameAt( car.m_s ).m_halfWidth,
                       "a car at 200 km/h hops over a bump and stays on the road" );
                check( habitTrafficSpeed( a, bump.m_s - 80.0, 1.0, 30.0f, -1.0 ) < 29.0f &&
                           habitTrafficSpeed( a, bump.m_s - 4.0, 1.0, 30.0f, -1.0 ) < 10.0f &&
                           habitTrafficSpeed( b, bump.m_s - 4.0, 1.0, 30.0f, -1.0 ) == 30.0f,
                       "the traffic slows before a bump" );
            }
            check( bridgeOpenAhead( 120.0 ) == 0.0f && bridgeOpenAhead( 30.0 ) == 0.0f && bridgeOpenAhead( -5.0 ) == 0.0f &&
                       bridgeOpenAhead( 420.0 ) == 1.0f,
                   "an opening bridge is down 120 m before the car at any speed" );
        }
        {   // Number plates (data/plates.txt): the lines read, every sign can be drawn, the codes fit the place, no
            // forbidden letters, the same car the same plate, budgets.
            for ( const std::string &word : plateForeignWords() )
                if ( !plateCanWrite( word ) )
                {
                    std::printf( "      no sign for a word of plates.txt: %s\n", word.c_str() );
                    check( false, "every sign of the plates can be drawn (tools/make_plate_glyphs.py)" );
                    break;
                }
            const BiomeE bremen = static_cast<BiomeE>( biomeId( "BREMEN" ) );
            int          hb = 0, foreign = 0, bad = 0, unequal = 0;
            for ( uint64_t seed = 1; seed <= 2000; ++seed )
            {
                const Plate p = plateFor( bremen, PlateKindE::CAR, seed * 7919, 2026 );
                hb += p.m_text[0].rfind( std::string( "HB" ) + PlateSeal, 0 ) == 0 ? 1 : 0;
                foreign += p.m_country != "GERMANY" ? 1 : 0;
                const Plate again = plateFor( bremen, PlateKindE::CAR, seed * 7919, 2026 );
                unequal += again.m_text != p.m_text || again.m_style != p.m_style ? 1 : 0;
                // The letters after the seal are the drawn ones: none of the forbidden groups among them.
                const size_t at = p.m_text[0].find( PlateSeal );
                for ( const std::string &never : plateNever() )
                    bad += p.m_country == "GERMANY" && at != std::string::npos &&
                                   p.m_text[0].find( never, at ) != std::string::npos
                               ? 1
                               : 0;
            }
            std::printf( "      plates in Bremen: %d of 2000 HB, %d from abroad\n", hb, foreign );
            check( plateErrors() == 0 && plateGlyphErrors() == 0, "data/plates.txt and plate-glyphs.txt read" );
            check( hb >= 1400 && foreign > 0 && foreign < 200 && bad == 0 && unequal == 0,
                   "Bremen's cars are from Bremen, no forbidden letters, the same car the same plate" );
            int    empty = 0, over = 0, farOver = 0;
            size_t most = 0;
            for ( int b = 0; b < biomeCount(); ++b )
            {
                const BiomeE id = static_cast<BiomeE>( b );
                if ( !biomeDef( id ).m_country ) continue;
                for ( int k = 0; k < static_cast<int>( PlateKindE::COUNT ); ++k )
                {
                    const Plate p = plateFor( id, static_cast<PlateKindE>( k ), static_cast<uint64_t>( b * 131 + k ), 2026 );
                    empty += p.m_style < 0 || p.m_text[0].empty() ? 1 : 0;
                    MeshBuilder near, far;
                    buildPlate( near, p, true );
                    buildPlateFar( far, plateStyle( p.m_style ), p.m_shape, true );
                    most = std::max( most, near.triangleCount() );
                    over += near.triangleCount() > static_cast<size_t>( PlateTriangles ) + 60 ? 1 : 0;
                    farOver += far.triangleCount() > static_cast<size_t>( PlateFarTriangles ) ? 1 : 0;
                }
            }
            // Some states give no plate for the front; an older series keeps its share beside the present one.
            PlateContext florida = plateContextOf( "USA" ), california = florida;
            florida.m_region = "FLORIDA";
            california.m_region = "CALIFORNIA";
            florida.m_is = countryPlace( "USA", "FLORIDA" );
            california.m_is = countryPlace( "USA", "CALIFORNIA" );
            const PlateContext portugal = plateContextOf( "PORTUGAL" );
            int                older = 0;
            for ( uint64_t seed = 1; seed <= 1000; ++seed )
                older += plateStyle( plateFor( portugal, PlateKindE::CAR, seed * 7919, 2026 ).m_style ).m_share == 45.0f ? 1 : 0;
            check( plateFor( florida, PlateKindE::CAR, 5, 2026 ).m_frontless &&
                       !plateFor( california, PlateKindE::CAR, 5, 2026 ).m_frontless && older > 370 && older < 530,
                   "no front plate where a state gives none; the series keep their shares" );
            std::printf( "      plates: most %d triangles near\n", static_cast<int>( most ) );
            check( empty == 0 && over == 0 && farOver == 0, "every place has a plate, within its triangles" );
        }
        {   // The roads of the countries: gravel and potholes in Chad, none in Switzerland; narrow lanes in Japan, concrete somewhere.
            auto placeOf = []( const char *country, bool rural )
            {
                for ( int i = 0; i < biomeCount(); ++i )
                {
                    const BiomeDef &d = biomeDef( static_cast<BiomeE>( i ) );
                    if ( d.m_country && std::strcmp( d.m_country, country ) == 0 && !d.m_unpaved &&
                         ( !rural || d.m_gravel > 0.0f ) )
                        return i;
                }
                return -1;
            };
            int concrete = 0, studs = 0;
            for ( int i = 0; i < biomeCount(); ++i )
            {
                concrete += biomeDef( static_cast<BiomeE>( i ) ).m_concrete ? 1 : 0;
                studs += biomeDef( static_cast<BiomeE>( i ) ).m_studs ? 1 : 0;
            }
            auto drive = [&]( int place, float &gravel, int &holes )
            {
                gravel = 0.0f;
                holes = 0;
                if ( place < 0 ) return;
                TrackParams p;
                p.m_biome = place;
                Track t( 7, p );
                t.generateTo( StageLength );
                const long n = static_cast<long>( StageLength / SegmentLength ) - 2;
                float      x = 0.0f, r = 0.0f;
                for ( long j = 0; j < n; ++j )
                {
                    gravel += gravelAt( t, static_cast<double>( j ) * SegmentLength ) / static_cast<float>( n );
                    holes += potholeAt( t, j, x, r ) ? 1 : 0;
                }
            };
            const int chad = placeOf( "CHAD", true ), swiss = placeOf( "SWITZERLAND", false ),
                      japan = placeOf( "JAPAN", false );
            float     chadGravel = 0.0f, swissGravel = 0.0f;
            int       chadHoles = 0, swissHoles = 0;
            drive( chad, chadGravel, chadHoles );
            drive( swiss, swissGravel, swissHoles );
            std::printf(
                "      Chad: %.0f %% gravel, %d potholes; Switzerland: %.0f %%, %d; %d places of concrete, %d with road studs\n",
                chadGravel * 100.0f, chadHoles, swissGravel * 100.0f, swissHoles, concrete, studs );
            check( chad >= 0 && chadGravel > 0.2f && chadHoles > 0 && swiss >= 0 && swissGravel == 0.0f &&
                       swissHoles == 0 && japan >= 0 &&
                       std::abs( biomeDef( static_cast<BiomeE>( japan ) ).m_laneWidth - 3.0f ) < 0.01f &&
                       concrete > 10 && studs > 10 && countryInfo( "THAILAND" ).m_lines == 1 &&
                       countryInfo( "UAE" ).m_lines == 3,
                   "the roads of the countries" );
        }
        {   // Where snow lies: by a place's own climate, not only by its latitude.
            auto above = []( const char *place, float winter )
            {
                const BiomeE b = static_cast<BiomeE>( biomeId( place ) );
                return placeSnowLine( b, winter ) - biomeDef( b ).m_altitude;
            };
            check( above( "TIBET", 0.0f ) > 500.0f && above( "TIBET", 1.0f ) > 100.0f && above( "CUSCO", 1.0f ) > 300.0f &&
                       above( "TITICACA", 1.0f ) > 300.0f && above( "ULAANBAATAR", 1.0f ) < 0.0f &&
                       above( "LADAKH", 1.0f ) < 0.0f && above( "LADAKH", 0.0f ) > 300.0f &&
                       above( "SVALBARD_ARCTIC", 0.0f ) < 400.0f,
                   "snow lies where it is cold and where some falls" );
        }
        {   // Spectacles: balloons over Cappadocia in most of its stages, the rules all known.
            TrackParams p;
            p.m_biome = biomeId( "CAPPADOCIA" );
            Track cappadocia( 17, p );
            int   balloons = 0;
            for ( int st = 0; st < 20; ++st )
            {
                SkyE   kind = SkyE::COUNT;
                double at = 0.0;
                balloons += stageSpectacle( cappadocia, st, kind, at ) && kind == SkyE::BALLOONS ? 1 : 0;
            }
            std::printf( "      balloons over Cappadocia in %d of 20 stages; %d rules, %d errors\n", balloons,
                         static_cast<int>( skyRules().size() ), skyErrors() );
            check( balloons >= 12 && skyErrors() == 0 && skyRules().size() == 5, "spectacles over the road" );
        }
        {   // A town's mark says it is one; the houses must be there.
            int         towns = 0;
            std::string empty;
            for ( int b = 0; b < biomeCount(); ++b )
            {
                const BiomeDef &d = biomeDef( static_cast<BiomeE>( b ) );
                if ( !d.m_town ) continue;
                ++towns;
                if ( !hasBuildings( d ) ) empty += std::string( d.m_name ) + ", ";
            }
            std::printf( "      %d towns; without a house: %s\n", towns, empty.c_str() );
            check( towns >= 163 && empty.empty(), "every town has houses or high-rises" );
        }
        check( landmarkTitle( "OF_AGADEZ_TOWER" ) == "AGADEZ TOWER" && landmarkTitle( "EL_ARCO" ) == "EL ARCO" &&
                   landmarkTitle( "TOWER_BRIDGE" ) == "TOWER BRIDGE" &&
                   landmarkTitle( "FL_JAX_TREATY_OAK" ) == "TREATY OAK" && landmarkTitle( "OW_MET_PINNACLES" ) == "PINNACLES" &&
                   landmarkTitle( "OW_ROSE_STILL" ) == "ROSE STILL",
               "a landmark's title leaves the code of the data out" );
        {   // Regions (src/Regions.h): every town has a house shape and a landmark no other place has, every country of
            // the tour its own roads, waters, air, vehicles, plates and shop signs.
            const RegionReport report = regionReport();
            std::string news;
            for ( const RegionEntry &e : report.m_places )
                if ( e.m_town && ( e.m_shapes == 0 || e.m_landmarks == 0 ) ) news += e.m_name + " ";
            if ( !news.empty() ) std::printf( "      towns: %s\n", news.c_str() );
            check( news.empty(), "every town has a house shape and a landmark of its own" );
            // Per topic the least rank a country must reach at all its places (whereRank()).
            const std::pair<TopicE, int> wanted[] = { { TopicE::QUALITY, 3 }, { TopicE::WATERS, 3 },
                                                      { TopicE::PLASTIC, 3 }, { TopicE::AIR, 2 },
                                                      { TopicE::CARS, 3 },    { TopicE::PLATES, 3 },
                                                      { TopicE::LANGUAGE, 2 } };
            std::string lacking;
            for ( const RegionEntry &e : report.m_countries )
            {
                for ( const auto &[topic, rank] : wanted )
                    if ( e.m_rank[static_cast<size_t>( topic )] < rank )
                        lacking += e.m_name + " (" + topicName( topic ) + ") ";
                if ( e.m_vehicles < 3 ) lacking += e.m_name + " (vehicles) ";
            }
            if ( !lacking.empty() ) std::printf( "      countries: %s\n", lacking.c_str() );
            check( report.m_countries.size() >= 200 && lacking.empty(), "every country of the tour has its own things" );
        }
        {   // The notation of the data files (data/README.txt): a bare word goes on, a minus leaves out.
            Where      w;
            const bool good = parseWhere( "USA, CANADA, region:CHINA/TIBET, QINGHAI, fleet:ARABIA, -country:OMAN", w );
            Where      odd;
            check( good && w.m_in.m_countries.size() == 2 && w.m_in.m_regions.size() == 2 && w.m_out.m_countries.size() == 1 &&
                       whereRank( w, countryPlace( "USA" ) ) == 3 && whereRank( w, countryPlace( "CHINA", "QINGHAI" ) ) == 4 &&
                       whereRank( w, countryPlace( "UAE" ) ) == 2 && whereRank( w, countryPlace( "OMAN" ) ) == 0 &&
                       !parseWhere( "country:ATLANTIS", odd ) && !parseWhere( "fleet:MARS", odd ) &&
                       !parseWhere( "region:USA/NOWHERE", odd ),
                   "one notation says where, the most particular word ranks" );
        }
        {   // The radio: every station sounds, every line of data/radio.txt names places that are and a station that is.
            for ( const std::string &e : stationBank().m_errors ) std::printf( "      %s\n", e.c_str() );
            check( stationBank().m_errors.empty() && stationBank().m_stations.size() >= 147, "data/stations/ reads without errors" );
            const StationBank odd = parseStations( { "station A | B | EUROPE\nscale \"0 4 7\"\nchords \"0\"\nkick HOUSE 1 \"9...\"\n"
                                                     "arp PLUCK 1 60 \"0.0.0.0.0.0.0.0.\"\nbass NOPE 1 36 \"r...............\"\nwhat 1\n" } );
            check( odd.m_stations.size() == 1 && odd.m_errors.size() == 3, "a wrong line of a station is noted and left out" );
            check( radioErrors() == 0 && radioLineCount() >= 440, "data/radio.txt reads without errors" );
            std::vector<int> mix;
            const bool       mixed = parseRadioStations( "FLAMENCO  GOA SON", mix );
            int              firsts = 0, seconds = 0, thirds = 0;
            for ( int k = 0; mixed && k < 3000; ++k )
            {
                const int s = radioPick( mix, static_cast<uint64_t>( k ) );
                firsts += s == mix[0];
                seconds += s == mix[1];
                thirds += s == mix[2];
            }
            check( mixed && mix.size() == 3 && firsts > 1350 && firsts < 1650 && seconds > 600 && thirds > 600 &&
                       !parseRadioStations( "FLAMENCO NOPE", mix ) && radioPick( { 7 }, 5 ) == 7,
                   "a line of the radio may name several stations" );
            const StationBank copy = parseStations( { "station A | B | EUROPE\nscale \"0 4 7\"\nchords \"0\"\nkick HOUSE 1 \"9...9...9...9...\"\n"
                                                      "motif \"x...x...x...x...\"\nhook \"x.......x.......\"\narp PLUCK 0.5 60 \"0.1.2.3.2.1.0.1.\"\n"
                                                      "station C | D | ASIA\nlike A\nkick NINE 1 \"9.......9.......\"\nmotif \"x.x.....x.......\"\n"
                                                      "hook \"x..x....x.......\"\nstation E | F | ASIA\nlike A\n" } );
            check( copy.m_stations.size() == 2 && copy.m_errors.size() == 1 && copy.m_stations[1].m_motifs.size() == 1 &&
                       copy.m_stations[1].m_area == AreaE::ASIA && copy.m_stations[1].m_machine[0].m_type == static_cast<int>( KickE::NINE ),
                   "a station may start from another, with tunes and patterns of its own" );
            const StationBank still = parseStations( { "station A | B | EUROPE\nscale \"0 4 7\"\nchords \"0\"\n"
                                                       "kick HOUSE 1 \"9...9...9...9...\"\n" } );
            check( still.m_stations.empty() && still.m_errors.size() == 1, "a station without a motor is refused" );
            {   // What 160 stations cost at the start: the files read as often as it takes, the parsing timed.
                std::vector<std::string> texts;
                for ( const std::string &name : dataNames( "stations/" ) )
                    if ( name != "stations/README.txt" ) texts.push_back( dataText( name ) );
                const auto        from = std::chrono::steady_clock::now();
                const StationBank lot = parseStations( texts );
                const double      ms = std::chrono::duration<double, std::milli>( std::chrono::steady_clock::now() - from ).count() *
                                  160.0 / static_cast<double>( std::max<size_t>( 1, lot.m_stations.size() ) );
                std::printf( "stations: 160 would be read in %.1f ms\n", ms );
                check( ms < 25.0, "the stations are read quickly" );
            }
            std::set<std::string> names;
            bool                  sound = true;
            for ( int station = 0; station < stationCount(); ++station )
            {
                names.insert( stationName( station ) );
                // The classic ones may begin with a silent bar or two: of them three seconds, for clipping and NaN only.
                const std::vector<float> wave =
                    renderStation( 4711 + static_cast<uint64_t>( station ), station,
                                   station < ClassicStations ? 3.0f : 10.0f );
                double sum = 0.0;
                float  peak = 0.0f;
                bool   finite = true;
                for ( const float x : wave )
                {
                    finite = finite && std::isfinite( x );
                    peak = std::max( peak, std::abs( x ) );
                    sum += static_cast<double>( x ) * x;
                }
                const bool loud = station < ClassicStations || std::sqrt( sum / static_cast<double>( wave.size() ) ) > 0.01;
                const bool fine = finite && peak < 1.0f && loud;
                if ( !fine ) std::printf( "      %s: peak %.2f\n", stationName( station ), peak );
                sound = sound && fine;
            }
            check( sound && static_cast<int>( names.size() ) == stationCount(), "every station plays without clipping or a NaN" );
            auto plays = []( const char *place, const char *station )
            { return biomeDef( static_cast<BiomeE>( biomeId( place ) ) ).m_station == stationByName( station ); };
            check( plays( "SEVILLE", "FLAMENCO" ) && plays( "NEW_ORLEANS", "SECONDLINE" ) && plays( "KINGSTON", "REGGAE" ) &&
                       plays( "MUNICH", "ALPINE" ) && plays( "VIENNA", "VIENNA" ) && plays( "AMRITSAR", "BHANGRA" ) &&
                       stationByName( "REBETIKO" ) == ClassicStations + 18,
                   "places play the music of their region" );
        }
        {   // The command line: a switch the game does not know is noted, so that it ends instead of opening its window.
            char  game[] = "Sunstreak", mute[] = "--mute", odd[] = "--regions-report", out[] = "report.txt";
            char *good[] = { game, mute }, *bad[] = { game, mute, odd, out };
            check( parseCommandLine( 2, good ).m_unknown.empty() && parseCommandLine( 2, good ).m_mute &&
                       parseCommandLine( 4, bad ).m_unknown == "--regions-report",
                   "an unknown switch does not start the game" );
        }
        {   // Fast trains: half of Japan's stages; flat out the car beats the train, dawdling it loses.
            TrackParams p;
            p.m_biome = biomeId( "TOKYO" );
            Track tokyo( 13, p );
            int   races = 0;
            for ( int st = 0; st < 20; ++st )
            {
                TrainStretch ts;
                races += stageTrain( tokyo, st, ts ) ? 1 : 0;
            }
            auto race = [&]( float pace, bool &won, bool &lost )
            {
                won = lost = false;
                TrainStretch t;
                int          st = 0;
                while ( st < 20 && !stageTrain( tokyo, st, t ) ) ++st;
                PlayerCar car;
                car.reset( carSpec( 0 ), StartLine, 0.0f, tokyo );
                car.m_s = t.m_from - 240.0;
                TrainRace train;
                for ( int k = 0; k < 60 * 300 && !won && !lost; ++k )
                {
                    tokyo.generateTo( car.m_s + 2000.0 );
                    car.m_speed = train.m_running ? pace : 45.0f;
                    TrainEvents ev;
                    train.update( 1.0f / 60.0f, tokyo, car, true, ev );
                    won = won || ev.m_won;
                    lost = lost || ev.m_lost;
                    car.m_s += static_cast<double>( car.m_speed ) / 60.0;
                }
            };
            bool fastWon = false, fastLost = false, slowWon = false, slowLost = false;
            race( carSpec( 0 ).m_topSpeed, fastWon, fastLost );
            race( 40.0f, slowWon, slowLost );
            std::printf(
                "      %d train races in 20 stages of Tokyo; flat out won %d, at 144 km/h lost %d; %d trains, %d errors\n",
                races, fastWon, slowLost, static_cast<int>( trainLines().size() ), trainErrors() );
            check( races >= 4 && races <= 16 && fastWon && !fastLost && slowLost && !slowWon && trainErrors() == 0 &&
                       trainLines().size() >= 15,
                   "racing the train" );
        }
        {   // Ground lines: their distances, on a dry side, clear of the fork, the same for the same seed, hidden ends.
            int  lines = 0, wrong = 0, shapes = 0;
            bool japan = false;
            for ( const char *id : { "TOKYO", "BLACK_FOREST", "RAJASTHAN", "MOUNT_FUJI" } )
            {
                TrackParams p;
                p.m_biome = biomeId( id );
                for ( uint64_t seed = 1; seed <= 8; ++seed )
                {
                    Track       a( seed, p ), b( seed, p );
                    RailStretch line, again;
                    if ( !stageRail( a, 0, line ) ) continue;
                    ++lines;
                    japan = japan || std::string( id ) == "MOUNT_FUJI";
                    const BiomeDef &place = biomeDef( a.stageBiome( 0 ) );
                    const double    local = line.m_from - a.stageStart( 0 ), len = line.m_to - line.m_from;
                    TrainStretch    viaduct;
                    bool            good = stageRail( b, 0, again ) && again.m_from == line.m_from &&
                                again.m_to == line.m_to && again.m_side == line.m_side && len >= 5000.0 && len <= 9000.0 &&
                                local >= 1000.0 && local + len <= 11400.0 && !stageTrain( a, 0, viaduct ) &&
                                ( line.m_side < 0.0f ? place.m_terrain.m_waterLeft : place.m_terrain.m_waterRight ) <= 0.3f &&
                                place.m_relief[line.m_side < 0.0f ? 0u : 1u].m_type == ReliefE::NONE;
                    // At either end the line has drawn away from the road, into the mound over its tunnel.
                    a.generateTo( line.m_to + 500.0 );
                    for ( double s = line.m_from; s <= line.m_to; s += 250.0 )
                    {
                        const Segment &seg = a.segment( static_cast<long>( s / SegmentLength ) );
                        const float    beyond = std::abs( railLateral( a, line, s ) ) - seg.m_halfWidth;
                        good = good && beyond > 14.0f && beyond < 90.0f;
                    }
                    const float middle = std::abs( railLateral( a, line, line.m_from + len * 0.5 ) ),
                                end = std::abs( railLateral( a, line, line.m_from ) );
                    good = good && end >= middle - 1.0f && railLevel( line, line.m_from - LineMound ) >= 1.0f &&
                           railLevel( line, line.m_to + LineMound + 130.0 ) <= 0.0f &&
                           railTakes( a, line, line.m_from + len * 0.5, railLateral( a, line, line.m_from + len * 0.5 ), 1.0f ) &&
                           !railTakes( a, line, line.m_from + len * 0.5, -line.m_side * 20.0f, 1.0f );
                    // Whoever drives by meets the first train where the line begins, and another further on.
                    RailTraffic trains;
                    double      first = 0.0;
                    int         met = 0;
                    for ( double s = a.stageStart( 0 ) + 1.0; s < line.m_to; s += 3.0 )
                        if ( trains.update( 0.05f, a, s, 60.0f ) && ++met == 1 ) first = s;
                    good = good && met >= ( len > 6000.0 ? 2 : 1 ) && first > line.m_from && first < line.m_from + 900.0;
                    wrong += good ? 0 : 1;
                }
            }
            for ( const TrainLine &own : trainLines() )
            {
                if ( !own.m_ground ) continue;
                bool engine = false, coach = false, halt = own.m_halt.empty();
                for ( const DataShape &d : dataShapes() )
                {
                    engine = engine || d.m_name == "TRAIN_" + own.m_name;
                    coach = coach || d.m_name == "TRAIN_" + own.m_name + "_COACH";
                    halt = halt || d.m_name == own.m_halt;
                }
                shapes += engine && halt && ( coach || own.m_coaches == 0 || ( own.m_coaches == 1 && !own.m_engine ) ) ? 0 : 1;
            }
            std::printf( "      %d ground lines in 4 places and 8 seeds, %d wrong; %d lines without their shapes\n", lines,
                         wrong, shapes );
            check( lines >= 6 && wrong == 0 && shapes == 0 && trainErrors() == 0, "railways that go somewhere" );
        }
        {   // Level crossings (data/crossings.txt): where they lie, how long they close, the traffic and the clock.
            check( gateErrors() == 0 && gateStyles().size() >= 90, "data/crossings.txt reads without errors" );
            int         found = 0, wrong = 0, stages = 0;
            double      at = 0.0;
            uint64_t    atSeed = 0;
            TrackParams p;
            for ( const char *id : { "PAMPAS", "TOKYO", "BLACK_FOREST", "RAJASTHAN" } )
            {
                p.m_biome = biomeId( id );
                for ( uint64_t seed = 1; seed <= 4; ++seed )
                {
                    Track a( seed, p ), b( seed, p );
                    a.generateTo( 90000.0 );
                    for ( double s = 0.0; s < 90000.0; s += 500.0 ) b.generateTo( s );
                    b.generateTo( 90000.0 );
                    stages += 6;
                    for ( double s = 0.0; s < 90000.0; )
                    {
                        const LevelCrossing *c = a.levelNear( s, 500.0 );
                        if ( !c )
                        {
                            s += 500.0;
                            continue;
                        }
                        ++found;
                        const LevelCrossing *d = b.levelNear( c->m_s, 1.0 );
                        bool good = d && d->m_s == c->m_s && d->m_line == c->m_line && d->m_slope == c->m_slope &&
                                    std::abs( c->m_slope ) <= 0.5f && c->m_reach >= 200.0f && c->m_reach <= 300.0f;
                        const long j = static_cast<long>( c->m_s / SegmentLength );
                        for ( long i = j - 30; i <= j + 14; ++i )
                            good = good && std::abs( a.segment( i ).m_curve ) <= 0.0012f &&
                                   std::abs( a.segment( i ).m_grade ) <= 0.035f &&
                                   !( a.segment( i ).m_flags &
                                      ( SEG_TUNNEL | SEG_BRIDGE | SEG_FORK | SEG_ROADWORKS | SEG_JUMP | SEG_CHECKPOINT ) );
                        RailStretch line;
                        if ( stageRail( a, c->m_stage, line ) )
                            good = good && ( c->m_s < line.m_from - 399.0 || c->m_s > line.m_to + 399.0 );
                        // Nothing of the road's own stands on the rails, and the land under them is level.
                        good = good && gateTakes( *c, c->m_s + 40.0 * c->m_slope, 40.0f, 1.0f ) &&
                               !gateTakes( *c, c->m_s + 120.0, 30.0f, 1.0f ) &&
                               gateLevel( *c, c->m_s, 20.0f, 40.0f ) >= 0.99f;
                        wrong += good ? 0 : 1;
                        if ( std::string( id ) == "PAMPAS" && atSeed == 0 ) at = c->m_s, atSeed = seed;
                        s = c->m_s + 1000.0;
                    }
                }
            }
            std::printf( "      %d level crossings in %d stages, %d wrong\n", found, stages, wrong );
            check( found >= 4 && found <= stages / 2 && wrong == 0 && atSeed != 0, "level crossings lie where they may" );
            if ( atSeed != 0 )
            {
                p.m_biome = biomeId( "PAMPAS" );
                Track road( atSeed, p );
                road.generateTo( at + 3000.0 );
                {
                    // Every style, two tracks: within the triangles.
                    LevelCrossing c = *road.levelNear( at, 1.0 );
                    c.m_double = true;
                    c.m_reach = 280.0f;
                    size_t most = 0;
                    for ( size_t k = 0; k < gateStyles().size(); ++k )
                    {
                        MeshBuilder           props, near;
                        std::vector<Collider> posts;
                        c.m_style = static_cast<int>( k );
                        bakeLevelCrossing( { &road, &c, road.pointAt( at, 0.0f, 0.0f ), &props, &near, &posts,
                                             Color{ 90, 140, 60, 255 } } );
                        most = std::max( most, ( props.vertexCount() + near.vertexCount() ) / 3 );
                    }
                    std::printf( "      a level crossing: at most %zu triangles\n", most );
                    check( most > 500 && most < 3500, "a level crossing stays within its triangles" );
                }
                // A car at 150 km/h: the barrier is down before the train, and open again soon after it has arrived.
                GateRun run;
                run.m_forced = static_cast<int>( GateHowE::CLOSE );
                GateEvents  ev;
                const float dt = 1.0f / 60.0f, pace = 150.0f / 3.6f;
                run.update( dt, road, at - 399.0, 2.0f, pace, 2.2f, 0.9f, true, ev );
                run.update( dt, road, at - 398.0, 2.0f, pace, 2.2f, 0.9f, true, ev );
                float openAt = -1.0f, downAt = -1.0f;
                bool  warned = false, under = true;
                for ( float waited = 0.0f; waited < 30.0f; waited += dt )
                {
                    run.update( dt, road, at - 398.0, 2.0f, 0.0f, 2.2f, 0.9f, true, ev );
                    warned = warned || run.lamps();
                    if ( downAt < 0.0f && run.down() >= 0.99f ) downAt = waited;
                    if ( openAt < 0.0f && downAt >= 0.0f && run.down() < 0.5f ) openAt = waited;
                    if ( run.hold().m_train ) under = under && run.down() >= 0.99f;
                }
                const float arrives = 399.0f / pace;
                std::printf( "      closed: down after %.1f s, open after %.1f s, a car at 150 is there after %.1f s\n",
                             downAt, openAt, arrives );
                check( warned && under && downAt > 3.0f && downAt < GateTrainAt && openAt > 0.0f &&
                           openAt - arrives <= 7.0f,
                       "a crossing closes for seven seconds at most" );
                // Standing in front of it costs nothing.
                run.reset();
                const double wait = at - static_cast<double>( gateGap( *road.levelNear( at, 1.0 ) ) ) - 8.0;
                run.update( dt, road, at - 390.0, 2.0f, 30.0f, 2.2f, 0.9f, true, ev );
                run.update( dt, road, at - 389.0, 2.0f, 30.0f, 2.2f, 0.9f, true, ev );
                float credit = 0.0f, stood = 0.0f;
                for ( int k = 0; k < 60 * 30; ++k )
                {
                    run.update( dt, road, wait, 2.0f, 0.0f, 2.2f, 0.9f, true, ev );
                    if ( run.closed() ) stood += dt;
                    credit += ev.m_credit;
                }
                check( stood > 8.0f && std::abs( credit - stood ) < 0.2f, "the time waited at a crossing is given back" );
                // In a race nothing comes.
                run.reset();
                run.update( dt, road, at - 390.0, 2.0f, 30.0f, 2.2f, 0.9f, false, ev );
                run.update( dt, road, at - 300.0, 2.0f, 30.0f, 2.2f, 0.9f, false, ev );
                check( run.crossing() && !run.lamps() && run.down() == 0.0f, "no train in a race" );
                // The traffic of both directions stands in line and nobody is on the rails under the train.
                Models models;
                const size_t shapes = dataShapes().size();   // (no meshes: an everyday car and lorry at the end)
                models.m_traffic.resize( shapes + 2 );
                models.m_traffic[shapes + 1].m_truck = true;
                models.m_policeModel.assign( shapes, -1 );
                for ( size_t i = 0; i < shapes; ++i ) models.m_traffic[i].m_animal = PropKindE::LANDMARK;
                int onRails = 0, inLine = 0;
                for ( uint64_t seed = 3; seed <= 6; ++seed )
                {
                    PlayerCar me;
                    me.reset( carSpec( 0 ), at - 398.0, 2.0f, road );
                    Traffic traffic;
                    traffic.reset( seed, at - 1500.0 );
                    traffic.m_oncoming = 3;
                    traffic.m_density = 1.8f;
                    // The road fills as the car comes up.
                    for ( double s = at - 1300.0; s < at - 398.0; s += 40.0 * dt )
                    {
                        me.m_s = s;
                        me.m_speed = 40.0f;
                        TrafficEvents te;
                        traffic.update( dt, road, me, models, te );
                    }
                    me.m_speed = 0.0f;
                    me.m_x = 40.0f;
                    run.reset();
                    run.update( dt, road, at - 390.0, 40.0f, 30.0f, 2.2f, 0.9f, true, ev );
                    int most = 0;
                    for ( int k = 0; k < 60 * 30; ++k )
                    {
                        run.update( dt, road, at - 389.0, 40.0f, 0.0f, 2.2f, 0.9f, true, ev );
                        const int cleared = traffic.m_gate.m_cleared;
                        traffic.m_gate = run.hold();
                        traffic.m_gate.m_cleared = cleared;
                        TrafficEvents te;
                        traffic.update( dt, road, me, models, te );
                        int waiting = 0;
                        for ( const TrafficCar &c : traffic.m_cars )
                        {
                            if ( traffic.m_gate.m_train && !c.m_swim && std::abs( c.m_s - at ) < 3.0 ) ++onRails;
                            if ( traffic.m_gate.m_on && c.m_speed < 0.5f && std::abs( c.m_s - at ) < 90.0 ) ++waiting;
                        }
                        most = std::max( most, waiting );
                    }
                    inLine += most;
                    onRails += traffic.m_gate.m_cleared;
                }
                std::printf( "      4 closings: %d stood in line, %d on the rails under a train\n", inLine, onRails );
                check( onRails == 0 && inLine >= 3, "traffic waits at a crossing" );
            }
        }
        {   // The local hero: two stages in three; a fast car beats them to the checkpoint, a dawdling one loses.
            TrackParams world;
            world.m_biome = SceneryWorld;
            Track tour( 9, world );
            int   duels = 0;
            for ( int st = 0; st < 60; ++st )
            {
                double cp = 0.0;
                tour.generateTo( static_cast<double>( st + 1 ) * StageLength + 3000.0 );
                duels += stageHero( tour, st, cp ) ? 1 : 0;
            }
            auto duel = [&]( float pace, bool &won, bool &lost )
            {
                won = lost = false;
                PlayerCar car;
                car.reset( carSpec( 0 ), StartLine, 0.0f, tour );
                int    st = 0;
                double cp = 0.0;
                while ( st < 60 && !stageHero( tour, st, cp ) ) ++st;
                car.m_s = cp - 650.0;
                Traffic   none;
                LocalHero hero;
                for ( int k = 0; k < 60 * 400 && !won && !lost; ++k )
                {
                    tour.generateTo( car.m_s + 3000.0 );
                    // In the outer lane, as a driver keeps it: on the middle line it would stand in both lanes' way.
                    const Segment &here = tour.segment( static_cast<long>( car.m_s / SegmentLength ) );
                    car.m_x = laneCenter( here.m_lanes - 1, here.m_lanes, here.m_halfWidth );
                    car.m_speed = hero.m_state == HeroStateE::DUEL ? pace : 40.0f;
                    HeroEvents ev;
                    hero.update( 1.0f / 60.0f, tour, car, none, true, ev );
                    won = won || ev.m_won;
                    lost = lost || ev.m_lost;
                    car.m_s += static_cast<double>( car.m_speed ) / 60.0;
                }
            };
            bool fastWon = false, fastLost = false, slowWon = false, slowLost = false;
            duel( carSpec( 0 ).m_topSpeed, fastWon, fastLost );
            duel( 25.0f, slowWon, slowLost );
            const Phrases &jp = phrasesOf( "JAPAN" );
            std::printf(
                "      %d duels in 60 stages; flat out won %d, at 90 km/h lost %d; Japan: %s / %s; %d phrase errors\n",
                duels, fastWon, slowLost, jp.m_challenge.c_str(), jp.m_taunt.c_str(), phraseErrors() );
            check( duels >= 22 && duels <= 52 && fastWon && !fastLost && slowLost && !slowWon && phraseErrors() == 0 &&
                       jp.m_taunt == "OSOI!",
                   "the local hero's duel" );
        }
        {   // Achievements: none for a new driver, GETAWAY and MAKE WAY when earned, kept in the records file.
            Records      r;
            const size_t fresh = earnAchievements( r ).size();
            r.m_escapes = 1;
            r.m_gaveWay = 10;
            r.m_escapedFrom = { "POLICE_CAR_USA" };
            const std::vector<size_t> now = earnAchievements( r );
            const std::string         path =
                ( std::filesystem::temp_directory_path() / "sunstreak-achievements-test.txt" ).string();
            r.save( path );
            Records back;
            back.load( path );
            std::filesystem::remove( path );
            const bool getaway =
                std::find( back.m_achieved.begin(), back.m_achieved.end(), "escape1" ) != back.m_achieved.end();
            const bool makeway =
                std::find( back.m_achieved.begin(), back.m_achieved.end(), "makeway" ) != back.m_achieved.end();
            std::printf( "      %d achievements; new driver %d, then %d earned; %d police liveries to escape\n",
                         static_cast<int>( achievements().size() ), static_cast<int>( fresh ),
                         static_cast<int>( now.size() ), policeLiveries() );
            check( fresh == 0 && now.size() == 2 && getaway && makeway && back.m_escapes == 1 && back.m_gaveWay == 10 &&
                       back.m_escapedFrom.size() == 1 && achievementProgress( back, 13 ).m_need == policeLiveries() &&
                       earnAchievements( back ).empty(),
                   "achievements earned and kept" );
        }
        {   // Hitchhikers: two stages in three; stopping beside one, they get in; at pace they get there, crawling they get out.
            TrackParams world;
            world.m_biome = SceneryWorld;
            Track tour( 9, world );
            int   waiting = 0;
            for ( int st = 0; st < 60; ++st )
            {
                double s = 0.0;
                float  side = 0.0f;
                tour.generateTo( tour.stageStart( st + 1 ) );   // (whether a spot is clear needs its road)
                waiting += stageHitchhiker( tour, st, s, side ) ? 1 : 0;
            }
            auto ride = [&]( float pace, bool &picked, bool &delivered, bool &late )
            {
                picked = delivered = late = false;
                int    st = 0;
                double spot = 0.0;
                float  side = 0.0f;
                while ( st < 60 && !stageHitchhiker( tour, st, spot, side ) ) ++st;
                Passenger p;
                double    s = std::max( 50.0, spot - 800.0 );
                for ( int k = 0; k < 60 * 900 && !delivered && !late; ++k )
                {
                    tour.generateTo( s + 2000.0 );
                    // Drive up, stop beside them, then on at the pace.
                    const bool      near = p.m_state == PassengerStateE::WAITING && std::abs( s - p.m_s ) < 30.0;
                    const float     speed = p.m_state == PassengerStateE::ABOARD ? pace : near ? 5.0f : 40.0f;
                    PassengerEvents ev;
                    p.update( 1.0f / 60.0f, tour, s,
                              p.m_state == PassengerStateE::WAITING ? p.m_x - p.m_side * 2.0f : 0.0f, speed, true, ev );
                    picked = picked || ev.m_pickedUp;
                    delivered = delivered || ev.m_delivered;
                    late = late || ev.m_late;
                    s += static_cast<double>( speed ) / 60.0;
                }
            };
            bool fastPicked = false, fastDelivered = false, fastLate = false, slowPicked = false, slowDelivered = false,
                 slowLate = false;
            ride( 50.0f, fastPicked, fastDelivered, fastLate );
            ride( 12.0f, slowPicked, slowDelivered, slowLate );
            std::printf(
                "      %d hitchhikers in 60 stages; at 180 km/h delivered %d, at 43 km/h too late %d; %s / %s in Japan\n",
                waiting, fastDelivered, slowLate, helloIn( "JAPAN" ), thanksIn( "JAPAN" ) );
            check( waiting >= 28 && waiting <= 52 && fastPicked && fastDelivered && !fastLate && slowPicked &&
                       slowLate && !slowDelivered && std::string( helloIn( "JAPAN" ) ) == "KONNICHIWA" &&
                       std::string( thanksIn( "PERU" ) ) == "GRACIAS",
                   "hitchhikers: picked up, delivered or too late" );
        }
        {   // Rain: puddles gather, and at speed the tyres float in them; slower, or in the dry, they do not.
            Track road( 21 );
            road.generateTo( 6000.0 );
            int   puddles = 0;
            float x = 0.0f;
            for ( long j = 2; j < 1000; ++j ) puddles += rainPuddleAt( road, j, x ) ? 1 : 0;
            auto drive = [&]( float rain, float speed )
            {
                PlayerCar car;
                car.reset( carSpec( 0 ), StartLine, 0.0f, road );
                car.m_rain = rain;
                CarInput in;
                in.m_throttle = 1.0f;
                bool floated = false;
                for ( long j = 40; j < 1000 && !floated; ++j )
                {
                    if ( !rainPuddleAt( road, j, x ) ) continue;
                    car.m_s = ( static_cast<double>( j ) + 0.5 ) * SegmentLength;
                    car.m_x = x;
                    car.m_speed = speed;
                    car.m_aquaplane = 0.0f;
                    car.update( in, road, 1.0f / 120.0f, false );
                    floated = car.m_eventAquaplane && car.m_wetGrip < 0.2f;
                }
                return floated;
            };
            const bool fast = drive( 1.0f, 40.0f ), slow = drive( 1.0f, 20.0f ), dry = drive( 0.0f, 40.0f );
            std::printf( "      %d puddles in 5 km of rain; at 144 km/h aquaplaning %d, at 72 km/h %d, in the dry %d\n",
                         puddles, fast, slow, dry );
            check( puddles >= 6 && puddles <= 30 && fast && !slow && !dry, "puddles in the rain and aquaplaning" );
        }
        {   // Dirty air: Delhi's own index, Helsinki's, the countries' and the estimated ones; smog and litter where it is high.
            auto place = [&]( const char *id ) -> const BiomeDef &
            { return biomeDef( static_cast<BiomeE>( std::max( 0, biomeId( id ) ) ) ); };
            auto litter = [&]( const BiomeDef &d )
            {
                int n = 0;
                for ( const PropRule &r : d.m_props ) n += r.m_soft ? 1 : 0;
                return n;
            };
            const BiomeDef &delhi = place( "DELHI" ), &helsinki = place( "HELSINKI" ),
                           &rajasthan = place( "RAJASTHAN" );
            int known = 0, countries = 0;
            for ( int c = 0; c < countryTableSize(); ++c )
            {
                ++countries;
                known += roadCustoms( countryAt( c ).m_name ).m_pollution >= 0.0f ? 1 : 0;
            }
            Environment clean{};
            clean.m_fogDensity = 0.001f;
            clean.m_fogColor = clean.m_skyHorizon = Color{ 200, 210, 230, 255 };
            clean.m_saturation = 1.0f;
            const Environment dirty = withSmog( clean, smogOf( delhi ) );
            std::printf(
                "      pollution: Delhi %.0f, Helsinki %.0f, Rajasthan %.0f; %d of %d countries; litter rules %d / %d; haze %.4f\n",
                delhi.m_pollution, helsinki.m_pollution, rajasthan.m_pollution, known, countries, litter( delhi ),
                litter( helsinki ), dirty.m_fogDensity );
            check( std::abs( delhi.m_pollution - 90.0f ) < 1.0f && helsinki.m_pollution < 15.0f &&
                       std::abs( rajasthan.m_pollution - 73.0f ) < 3.0f && known == countries && litter( delhi ) >= 6 &&
                       litter( helsinki ) == 0 && smogOf( helsinki ) == 0.0f &&
                       dirty.m_fogDensity > clean.m_fogDensity * 1.5f && dirty.m_fogColor.b < dirty.m_fogColor.r &&
                       dirty.m_saturation < 0.9f,
                   "dirty air: haze and litter by Numbeo's pollution index" );
        }
        {   // The data shapes that drive: the "drives" lines, their meshes, what comes where.
            DrivesRule r;
            const bool driveRead = parseDrives( "12 city pace 0.6 truck two-wheeler paint FF0000,00FF00 in region:INDIA/GOA, country:UAE", r ) &&
                              r.m_share == 12.0f && r.m_where == DriveWhereE::CITY && r.m_pace == 0.6f && r.m_truck &&
                              r.m_twoWheeler && r.m_paints.size() == 2 && r.m_paints[1].g == 255 && r.m_hasIn && r.m_in.m_in.m_regions.size() == 1 &&
                              r.m_in.m_in.m_countries.size() == 1 && parseDrives( "3", r ) &&
                              r.m_where == DriveWhereE::ANYWHERE && !r.m_hasIn;
            bool refused = true;
            for ( const char *bad : { "", "city", "0", "101", "3 town", "3 pace", "3 pace 9", "3 paint 12345", "3 in", "3x" } )
                refused = refused && !parseDrives( bad, r );
            check( driveRead && refused, "a drives line reads, and a broken one is refused" );

            const auto &driving = signatureShapes();
            size_t      wanted = 0;
            for ( const DataShape &d : dataShapes() ) wanted += d.m_drives.empty() ? 0 : 1;
            size_t nearMost = 0, farMost = 0, nearSum = 0, farSum = 0, bikeMost = 0;
            bool   wheels = true, sizes = true, lamps = true, budget = true;
            for ( const SignatureShape &sig : driving )
            {
                const DataShape  &shape = dataShapes()[static_cast<size_t>( sig.m_shape )];
                DrivenShape       nr = buildDriven( shape, sig, 0, false, false );
                const DrivenShape far = buildDriven( shape, sig, 0, true, false );
                float             low = 1e9f;
                bool              tail = false, head = false;
                const auto       &v = nr.m_mesh.positions();
                const auto       &c = nr.m_mesh.colors();
                for ( size_t i = 0; i * 3 + 2 < v.size(); ++i )
                {
                    low = std::min( low, v[i * 3 + 1] );
                    const int red = c[i * 4], green = c[i * 4 + 1], blue = c[i * 4 + 2];
                    tail = tail || ( v[i * 3 + 2] < -nr.m_length * 0.2f && red > 180 && green < 60 && blue < 60 );
                    head = head || ( v[i * 3 + 2] > nr.m_length * 0.15f && red > 220 && green > 220 && blue > 180 );
                }
                const size_t tn = nr.m_mesh.triangleCount(), tf = far.m_mesh.triangleCount();
                const int    found = nr.m_mesh.tagWheels();
                const bool   onRoad = found >= 2 && low > -0.04f && low < 0.06f;
                const bool   fits = nr.m_width >= 0.6f && nr.m_width <= 2.65f && nr.m_length >= 1.6f && nr.m_length <= 20.0f;
                // Cars and two-wheelers as cars and two-wheelers, lorries and buses as the regions' own (above).
                const bool big = !sig.m_twoWheeler && ( sig.m_truck || nr.m_length > 5.6f );
                // (passengers or an animal on an open bed come on top of a far car's: about 200 each)
                const bool aboard = std::any_of( shape.m_lines.begin(), shape.m_lines.end(),
                                                 []( std::string_view l )
                                                 { return l.find( "person" ) != std::string_view::npos || l.rfind( "animal ", 0 ) == 0; } );
                // A two-wheeler is as round as one built in code; more for two on it or a load.
                int  persons = 0;
                bool laden = false;
                for ( std::string_view l : shape.m_lines )
                    persons += l.rfind( "person ", 0 ) == 0 ? 1 : 0, laden = laden || l.rfind( "load ", 0 ) == 0;
                // (round bodies, wheels and rods; people aboard are round too, about 1500 each beside the road)
                const bool cheap = tn <= ( sig.m_twoWheeler ? ( persons > 1 || laden ? 8500u : 6500u ) : big ? 12000u : aboard ? 12000u : 5000u ) &&
                                   tf <= ( big ? 1800u : aboard && !sig.m_twoWheeler ? 1500u : 1000u );
                if ( !onRoad || !fits || !( tail && head ) || !cheap )
                    std::printf( "      %-24s near %5zu far %4zu  %.2f x %.2f  wheels %d low %.2f  lamps %d%d\n",
                                 shape.m_name.c_str(), tn, tf, static_cast<double>( nr.m_length ),
                                 static_cast<double>( nr.m_width ), found, static_cast<double>( low ), tail, head );
                wheels = wheels && onRoad;
                sizes = sizes && fits;
                lamps = lamps && tail && head;
                budget = budget && cheap;
                ( sig.m_twoWheeler ? bikeMost : nearMost ) = std::max( sig.m_twoWheeler ? bikeMost : nearMost, tn );
                farMost = std::max( farMost, tf );
                nearSum += tn * std::max<size_t>( 1, sig.m_paints.size() );
                farSum += tf * std::max<size_t>( 1, sig.m_paints.size() );
            }
            std::printf( "      %zu shapes drive; near at most %zu (two-wheelers %zu), far at most %zu; all paints together "
                         "%zu near, %zu far\n",
                         driving.size(), nearMost, bikeMost, farMost, nearSum, farSum );
            check( driving.size() == wanted && driving.size() >= 80, "every drives line of the data is read" );
            check( wheels, "what drives has its wheels on the road" );
            check( sizes, "what drives has a plausible size" );
            check( lamps, "what drives has lamps at both ends" );
            check( budget, "what drives stays within its triangles" );

            // Every place: at most 35 per cent its own vehicles; many countries and every fleet have some.
            std::set<std::string> countries, fleets;
            bool                  capped = true;
            for ( int i = 0; i < biomeCount(); ++i )
            {
                const BiomeDef &d = biomeDef( static_cast<BiomeE>( i ) );
                if ( !d.m_country ) continue;
                for ( bool town : { false, true } )
                {
                    DrivePlace place = drivePlace( d, static_cast<BiomeE>( i ), town );
                    place.m_town = town;
                    float sum = 0.0f;
                    for ( const SignaturePick &p : signatureMix( place ) ) sum += p.m_share;
                    // (A park's visitors are its own matter: the block "National parks".)
                    capped = capped && ( place.m_park || sum <= SignatureMost + 0.01f );
                    if ( sum > 0.0f ) countries.insert( d.m_country ), fleets.insert( fleetName( static_cast<FleetE>( place.m_is.m_fleet ) ) );
                }
            }
            std::printf( "      %zu countries in %zu fleets have vehicles of their own\n", countries.size(), fleets.size() );
            check( capped && countries.size() >= 60 && fleets.size() == static_cast<size_t>( FleetE::COUNT ),
                   "countries have vehicles of their own, never more than 35 per cent" );

            {   // Each country's own share in towns: which have little or nothing (the everyday mix carries those).
                std::map<std::string, float> town;
                for ( int i = 0; i < biomeCount(); ++i )
                {
                    const BiomeDef &d = biomeDef( static_cast<BiomeE>( i ) );
                    if ( !d.m_country ) continue;
                    DrivePlace place = drivePlace( d, static_cast<BiomeE>( i ), true );
                    place.m_town = true;
                    float sum = 0.0f;
                    for ( const SignaturePick &p : signatureMix( place ) ) sum += p.m_share;
                    town[d.m_country] = std::max( town[d.m_country], sum );
                }
                for ( int c = 0; c < countryTableSize(); ++c )
                {
                    const char *name = countryAt( c ).m_name;
                    if ( !town.count( name ) )
                    {
                        DrivePlace place;
                        place.m_is = countryPlace( name );
                        place.m_town = true;
                        float sum = 0.0f;
                        for ( const SignaturePick &p : signatureMix( place ) ) sum += p.m_share;
                        town[name] = sum;
                    }
                }
                std::string none, little;
                int         nones = 0, littles = 0;
                for ( const auto &[name, sum] : town )
                    if ( sum <= 0.0f )
                        none += name + ", ", ++nones;
                    else if ( sum < 8.0f )
                        little += name + " " + std::to_string( static_cast<int>( sum ) ) + ", ", ++littles;
                std::printf( "      of %zu countries %d have no vehicle of their own in towns: %s\n", town.size(), nones,
                             none.c_str() );
                std::printf( "      %d have below 8 per cent: %s\n", littles, little.c_str() );
            }

            // The shares come out right over many draws.
            Models models;   // no meshes: one model a shape, numbered as the shapes
            for ( size_t i = 0; i < driving.size(); ++i ) models.m_signatureModel.push_back( { static_cast<int>( i ) } );
            DrivePlace india;
            india.m_is = countryPlace( "INDIA" );
            india.m_town = true;
            const std::vector<SignaturePick> mix = signatureMix( india );
            std::vector<int>                 drawn( driving.size(), 0 );
            Rng                              rng( 5 );
            constexpr int                    Draws = 200000;
            int                              none = 0;
            for ( int k = 0; k < Draws; ++k )
            {
                const int m = signaturePick( models, india, rng );
                m < 0 ? ++none : ++drawn[static_cast<size_t>( m )];
            }
            bool  right = !mix.empty();
            float sum = 0.0f;
            for ( const SignaturePick &p : mix )
            {
                sum += p.m_share;
                right = right && std::abs( 100.0f * static_cast<float>( drawn[static_cast<size_t>( p.m_signature )] ) /
                                               Draws -
                                           p.m_share ) < 0.3f;
            }
            right = right && std::abs( 100.0f * static_cast<float>( none ) / Draws - ( 100.0f - sum ) ) < 0.5f;
            check( right && sum >= 15.0f, "India's towns get their own vehicles by their shares" );
        }
        {   // What drives is built place by place (LateModels.cpp): a place asks for all its traffic can pick.
            Models models, other;   // slots only, no meshes
            models.layoutTraffic();
            other.layoutTraffic();
            std::vector<BiomeE> places;
            for ( int k = 0; k < 30; ++k )
            {
                int i = k * biomeCount() / 30;
                while ( i < biomeCount() - 1 && !biomeDef( static_cast<BiomeE>( i ) ).m_country ) ++i;
                places.push_back( static_cast<BiomeE>( i ) );
            }
            // The traffic's draws at a place, as the models' numbers.
            auto draws = []( const Models &m, BiomeE id, int rounds )
            {
                std::vector<int> out;
                const BiomeDef  &place = biomeDef( id );
                if ( !place.m_country ) return out;
                const EverydayMix *here = everydayMix( everydayData(), place.m_is );
                Rng                rng( 11 );
                for ( int k = 0; k < rounds; ++k )
                {
                    const DrivePlace at = drivePlace( place, id, k % 2 == 0 );
                    out.push_back( signaturePick( m, at, rng, k % 4 < 2 ) );
                    out.push_back( lorryPick( m, at, rng ) );
                    if ( !here ) continue;
                    const auto [body, paint] = pickEveryday( *here, rng );
                    out.push_back( m.m_everydayModel[static_cast<size_t>( body )][static_cast<size_t>( paint )] );
                    if ( here->m_two > 0.0f )
                        out.push_back( m.rideModel( pickTwo( *here, rng ), countryInfo( place.m_country ).m_fleet,
                                                    rng.rangeInt( 0, RideVariants - 1 ) ) );
                }
                return out;
            };
            bool   asked = true, alike = true;
            size_t picked = 0;
            for ( BiomeE id : places ) other.wantTraffic( id );   // others loaded, or being built
            other.finishLate();
            for ( BiomeE id : places )
            {
                const std::vector<int> slots = models.trafficSlots( id );
                const std::vector<int> got = draws( models, id, 4000 );
                for ( int m : got )
                {
                    if ( m < 0 ) continue;
                    ++picked;
                    asked = asked && std::binary_search( slots.begin(), slots.end(), m );
                }
                alike = alike && got == draws( other, id, 4000 );
            }
            for ( int i = 0; i < biomeCount(); ++i )   // and a few draws at every place of the tour
            {
                const BiomeE           id = static_cast<BiomeE>( i );
                const std::vector<int> slots = models.trafficSlots( id );
                for ( int m : draws( models, id, 40 ) )
                    if ( m >= 0 && !std::binary_search( slots.begin(), slots.end(), m ) )
                    {
                        asked = false;
                        std::printf( "      %s picks vehicle %d without asking for it\n", biomeKey( id ).c_str(), m );
                    }
            }
            check( asked && picked > 100000, "a place asks for every vehicle its traffic can pick" );
            check( alike, "what a place picks does not depend on what else is loaded" );
        }
        {   // The lorries of the places ("drives ... lorry"): picked among themselves, no part of the 35 per cent.
            DrivesRule r;
            check( parseDrives( "7 lorry city", r ) && r.m_lorry && r.m_truck && r.m_where == DriveWhereE::CITY,
                   "a lorry's drives line reads" );
            // (a dozen wheels each and round loads: up to a car's triangles; a street has 500 to 900 thousand)
            const auto &driving = signatureShapes();
            bool        apart = true, everyFleet = true;
            size_t      least = SIZE_MAX, most = 0, lorries = 0;
            for ( const SignatureShape &sig : driving )
            {
                const DataShape &shape = dataShapes()[static_cast<size_t>( sig.m_shape )];
                if ( shape.m_name.rfind( "LORRY_", 0 ) != 0 ) continue;
                const size_t n = buildDriven( shape, sig, 0, false, false ).m_mesh.triangleCount();
                if ( n < 500 || n > 9000 ) std::printf( "      %-24s %4zu triangles\n", shape.m_name.c_str(), n );
                least = std::min( least, n ), most = std::max( most, n ), ++lorries;
                apart = apart && sig.m_lorry;
            }
            std::string without;
            for ( int c = 0; c < countryTableSize(); ++c )
            {
                DrivePlace place;
                place.m_is = countryPlace( countryAt( c ).m_name );
                std::set<int> here;
                for ( bool town : { false, true } )
                {
                    place.m_town = town;
                    for ( const SignaturePick &p : lorryMix( place ) ) here.insert( p.m_signature );
                    for ( const SignaturePick &p : signatureMix( place ) )
                        apart = apart && !driving[static_cast<size_t>( p.m_signature )].m_lorry;
                }
                if ( here.size() < 3 ) without += std::string( countryAt( c ).m_name ) + ", ", everyFleet = false;
            }
            std::printf( "      %zu lorries of %zu to %zu triangles; countries with fewer than three: %s\n", lorries, least,
                         most, without.c_str() );
            check( apart && lorries >= 24 && least >= 500 && most <= 9000, "the lorries are lorries and stay cheap" );
            check( everyFleet, "every country has at least three lorries" );
        }
        {   // What comes only at its time (data/customs.txt, "on", "from", "winter", "term").
            DrivesRule r;
            check( parseDrives( "5 on SAT,SUN from 7 to 9 term", r ) && r.m_when.m_days != 0 && r.m_when.m_from == 7 &&
                       r.m_when.m_term && !parseDrives( "3 on FOO", r ) && !parseDrives( "3 from 7", r ),
                   "the words of time read in a drives line" );
            Moment morning{ true, 1, 8.0f, 100.0f / 365.0f, 50.0f, false }, saturday = morning;
            saturday.m_day = 5;
            Moment holiday = morning;
            holiday.m_date = 210.0f / 365.0f;
            check( schoolTime( morning ) && !schoolTime( saturday ) && !schoolTime( holiday ) && !schoolTime( Moment{} ),
                   "school time: a school day, in term, when the calendar runs" );

            int           weddings = 0;
            std::set<int> timed;
            bool          untouched = true;
            const auto   &driving = signatureShapes();
            for ( int c = 0; c < countryTableSize(); ++c )
            {
                DrivePlace place;
                place.m_is = countryPlace( countryAt( c ).m_name );
                place.m_town = true;
                weddings += weddingAt( place.m_is ) ? 1 : 0;
                for ( const int i : timedShapes( place ) ) timed.insert( i );
                for ( const SignaturePick &p : signatureMix( place ) )
                {
                    const auto &rules = driving[static_cast<size_t>( p.m_signature )].m_rules;
                    untouched = untouched && std::any_of( rules.begin(), rules.end(), []( const DrivesRule &x )
                                                          { return !x.m_convoy && !x.m_when.any(); } );
                }
            }
            bool named = true;
            for ( const WeddingLine &w : customs().m_weddings )
            {
                named = named && landmarkByName( w.m_lead ) >= 0;
                for ( const std::string &n : w.m_follow ) named = named && ( n == "car" || landmarkByName( n ) >= 0 );
            }
            for ( const MarketLine &m : customs().m_markets )
            {
                named = named && landmarkByName( m.m_buyers ) >= 0;
                for ( const std::string &n : m.m_stalls ) named = named && landmarkByName( n ) >= 0;
            }
            for ( const SchoolLine &l : customs().m_schools )
                named = named && ( l.m_guard.empty() || landmarkByName( l.m_guard ) >= 0 );
            std::printf( "      weddings in %d countries, %zu market lines, %zu shapes drive at their time\n", weddings,
                         customs().m_markets.size(), timed.size() );
            check( customsErrors() == 0 && named && weddings >= 25 && customs().m_markets.size() >= 40 && timed.size() >= 16,
                   "data/customs.txt reads, and every shape it names is there" );
            check( untouched, "the everyday traffic holds nothing that comes only at its time" );

            // A wedding's convoy keeps to its lane, and whoever passes it whole is wished well.
            int turkey = -1;
            for ( int i = 0; i < biomeCount() && turkey < 0; ++i )
                if ( const BiomeDef &d = biomeDef( static_cast<BiomeE>( i ) );
                     d.m_country && std::string_view( d.m_country ) == "TURKEY" && d.m_park == ParkE::NONE )
                    turkey = i;
            Models models;   // no meshes: the built-in vehicles by their numbers, the others behind them
            models.m_traffic.resize( dataShapes().size() + 2 );
            models.layoutTraffic();
            TrackParams p;
            p.m_biome = turkey;
            Track road( 11, p );
            road.generateTo( 9000.0 );
            PlayerCar me;
            me.reset( carSpec( 0 ), StartLine, 0.0f, road );
            me.m_speed = 11.0f;
            Traffic traffic;
            traffic.reset( 3, me.m_s );
            traffic.m_calendar.m_on = true;
            traffic.m_calendar.m_forcedDay = 5;
            traffic.m_calendar.m_forcedHour = 13.0f;
            traffic.m_calendar.m_weddingNow = true;
            std::vector<int> lanes;
            bool             kept = true;
            int              wishes = 0;
            for ( int k = 0; k < 60 * 30; ++k )
            {
                TrafficEvents ev;
                traffic.update( 1.0f / 60.0f, road, me, models, ev );
                me.m_s += 11.0 / 60.0;
                std::vector<int> now;
                for ( const TrafficCar &c : traffic.m_cars )
                    if ( c.m_convoy ) now.push_back( c.m_lane );
                if ( lanes.empty() ) lanes = now;
                for ( const int l : now ) kept = kept && !lanes.empty() && l == lanes.front();
                wishes += ev.m_goodWishes;
            }
            const size_t convoy = lanes.size();
            double       front = 0.0;
            for ( const TrafficCar &c : traffic.m_cars )
                if ( c.m_convoy ) front = std::max( front, c.m_s );
            me.m_s = front + 30.0;
            for ( int k = 0; k < 2; ++k )
            {
                TrafficEvents ev;
                traffic.update( 1.0f / 60.0f, road, me, models, ev );
                wishes += ev.m_goodWishes;
            }
            std::printf( "      a convoy of %zu, %d good wishes\n", convoy, wishes );
            check( turkey >= 0 && convoy >= 3 && kept && wishes == 1, "a wedding convoy keeps its lane and is passed with good wishes" );

            // A village's market on its day, none when the calendar is off.
            int stalls = 0, off = 0;
            for ( int day = 0; day < 7; ++day )
                for ( long j = 40; j < static_cast<long>( 8000.0 / SegmentLength ); ++j )
                {
                    Calendar c;
                    c.m_on = true;
                    c.m_forcedDay = day;
                    c.m_forcedHour = 10.0f;
                    stalls += marketSpot( road, c, countryPlace( "TURKEY" ), j ).m_stall ? 1 : 0;
                    c.m_on = false;
                    off += marketSpot( road, c, countryPlace( "TURKEY" ), j ).m_line ? 1 : 0;
                }
            std::printf( "      %d market stall spots over a week on 8 km\n", stalls );
            check( stalls > 0 && off == 0, "villages hold their markets on their days only" );

            // Pupils at school time: on the pavement and nowhere else.
            std::vector<Walkway> ways;
            std::vector<Zebra>   zebras;
            for ( long j = 0; j < 1000; ++j )
                for ( int side : { -1, 1 } )
                {
                    Walkway w;
                    w.m_seg = j;
                    w.m_side = static_cast<int8_t>( side );
                    w.m_kind = WalkwayE::PAVEMENT;
                    w.m_x0 = w.m_x1 = static_cast<float>( side ) * road.segment( j ).m_halfWidth;
                    w.m_width = 3.0f;
                    w.m_lift0 = w.m_lift1 = 0.15f;
                    w.m_busy = 200;
                    ways.push_back( w );
                }
            Pedestrians ped;
            ped.reset( 5, 500.0 );
            ped.m_ways.add( 0, ways, zebras );
            PedestrianWorld school;
            school.m_moment = morning;
            me.reset( carSpec( 0 ), 500.0, 0.0f, road );
            me.m_speed = 20.0f;
            int pupils = 0, astray = 0;
            for ( int k = 0; k < 30 * 100; ++k )
            {
                PedestrianEvents ev;
                me.m_s += 20.0 / 30.0;
                ped.update( 1.0f / 30.0f, road, me, PedestriansE::ON, school, ev );
                for ( const Walker &w : ped.m_walkers )
                    if ( w.m_look.m_child && w.m_look.m_carry == CarryE::BACKPACK )
                    {
                        ++pupils;
                        const float half = road.segment( static_cast<long>( w.m_s / SegmentLength ) ).m_halfWidth;
                        astray += std::abs( w.m_x ) < half - 0.05f ? 1 : 0;
                    }
            }
            std::printf( "      %d sightings of pupils, %d of them on the road\n", pupils, astray );
            check( pupils > 0 && astray == 0, "pupils walk on the pavement, never on the road" );
        }
        {   // The everyday cars of the regions (data/traffic.txt).
            const EverydayData &data = everydayData();
            check( data.m_errors == 0 && data.m_paints.size() > 15 && data.m_lines.size() > 40,
                   "data/traffic.txt reads without errors" );
            const EverydayData broken = parseEveryday(
                "paint a FFFFFF\npaint b FFF\nmix fleet:EUROPE | hatch:1 | a:1\nmix fleet:MARS | hatch:1 | a:1\n"
                "mix fleet:EUROPE | boat:1 | a:1\nmix fleet:EUROPE | hatch:1 | c:1\nmix fleet:EUROPE | hatch:0 | a:1\n"
                "mix fleet:EUROPE | hatch:1 | a:1 | trucks x\nnonsense\n" );
            check( broken.m_errors == 7 && broken.m_lines.size() == 1, "broken lines of the traffic data are refused" );
            bool mixed = true;
            for ( int c = 0; c < countryTableSize(); ++c )
            {
                const EverydayMix *mix = everydayMix( data, countryAt( c ).m_name, countryAt( c ).m_fleet );
                float              sum = 0.0f;
                if ( mix )
                    for ( float w : mix->m_bodies ) sum += w;
                mixed = mixed && sum > 0.0f && !mix->m_paints.empty();
            }
            check( mixed, "every country has a mix of everyday cars" );

            const EverydayMix *japan = everydayMix( data, "JAPAN", FleetE::EAST_ASIA );
            std::vector<int>   drawn( static_cast<size_t>( BodyE::COUNT ), 0 );
            Rng                rng( 11 );
            constexpr int      Draws = 100000;
            for ( int k = 0; k < Draws && japan; ++k ) ++drawn[static_cast<size_t>( pickEveryday( *japan, rng ).first )];
            float total = 0.0f;
            for ( float w : japan->m_bodies ) total += w;
            bool right = japan != nullptr;
            for ( size_t b = 0; b < drawn.size(); ++b )
                right = right && std::abs( static_cast<float>( drawn[b] ) / Draws - japan->m_bodies[b] / total ) < 0.01f;
            check( right, "the everyday bodies come out by their weights" );

            bool fits = true;
            for ( int b = 0; b < static_cast<int>( BodyE::COUNT ); ++b )
            {
                MeshBuilder near, far;
                buildEveryday( near, static_cast<BodyE>( b ), CarDetailE::NEAR );
                buildEveryday( far, static_cast<BodyE>( b ), CarDetailE::FAR );
                Vector3 lo{ 1e9f, 1e9f, 1e9f }, hi{ -1e9f, -1e9f, -1e9f };
                float   wide = 0.0f;
                const auto &v = near.positions();
                for ( size_t i = 0; i + 2 < v.size(); i += 3 )
                {
                    lo = Vector3Min( lo, { v[i], v[i + 1], v[i + 2] } );
                    hi = Vector3Max( hi, { v[i], v[i + 1], v[i + 2] } );
                    if ( v[i + 1] < 0.9f ) wide = std::max( wide, std::abs( v[i] ) );
                }
                const size_t tn = near.triangleCount(), tf = far.triangleCount();
                const int    wheels = near.tagWheels();
                std::printf( "      %-10s near %4zu far %3zu  %.2f x %.2f  wheels %d low %.2f\n",
                             bodyName( static_cast<BodyE>( b ) ), tn, tf, static_cast<double>( hi.z - lo.z ),
                             static_cast<double>( 2.0f * wide ), wheels, static_cast<double>( lo.y ) );
                fits = fits && tn <= 3700 && tf <= 600 && hi.z - lo.z >= 1.6f && hi.z - lo.z <= 20.0f &&
                       2.0f * wide >= 0.6f && 2.0f * wide <= 2.65f && wheels == 4 && lo.y > -0.04f && lo.y < 0.06f;
            }
            check( fits, "every everyday body stands on four wheels, in size and triangles" );
        }
        {   // The lines of regions and places: part by part over the country's (data/traffic.txt).
            const EverydayData made = parseEveryday(
                "paint a FFFFFF\npaint b 000000\nmix fleet:EUROPE | hatch:1 | a:1 | trucks 9 | two 4 moto:1\n"
                "mix country:ITALY | estate:1 | a:1 | trucks 20 | local 30 | two 12 scooter:3\n"
                "mix region:ITALY/LIGURIA, TUSCANY | - | - | two 30\nmix region:ITALY/LIGURIA | suv:1 | - | local 50\n"
                "mix place:CINQUE_TERRE | - | b:1 | two 40 moto:2\nmix region:ITALY/NOWHERE | - | - | two 3\n" );
            auto at = [&]( const char *region ) { return everydayMix( made, countryPlace( "ITALY", region ) ); };
            const EverydayMix *italy = at( nullptr ), *liguria = at( "LIGURIA" ), *tuscany = at( "TUSCANY" );
            const size_t       estate = static_cast<size_t>( BodyE::ESTATE ), suv = static_cast<size_t>( BodyE::SUV ),
                         scooter = static_cast<size_t>( TwoE::SCOOTER ), moto = static_cast<size_t>( TwoE::MOTO );
            check( made.m_errors == 1 && italy && liguria && tuscany && italy->m_two == 12.0f, "regions read in data/traffic.txt" );
            check( liguria && liguria->m_two == 30.0f && liguria->m_bodies[suv] == 1.0f && liguria->m_bodies[estate] == 0.0f &&
                       liguria->m_local == 50.0f && liguria->m_trucks == 20.0f && liguria->m_kinds[scooter] == 3.0f &&
                       liguria->m_paints == italy->m_paints,
                   "a region's line changes what it says and keeps the rest of its country's" );
            check( tuscany && tuscany->m_two == 30.0f && tuscany->m_bodies[estate] == 1.0f && tuscany->m_local == 30.0f,
                   "one line holds for several regions" );
            const EverydayMix *coast = nullptr;
            PlaceIs            is;
            for ( int i = 0; i < biomeCount() && !coast; ++i )
                if ( biomeKey( static_cast<BiomeE>( i ) ) == "CINQUE_TERRE" )
                {
                    is = placeIs( static_cast<BiomeE>( i ) );
                    coast = everydayMix( made, is );
                }
            check( coast && coast->m_two == 40.0f && coast->m_kinds[moto] == 2.0f && coast->m_kinds[scooter] == 0.0f &&
                       coast->m_bodies[suv] == 1.0f && coast->m_paints.size() == 1 && coast->m_paints[0].first == 1 &&
                       coast->m_local == 50.0f && everydayRank( made, is ) == 5 &&
                       everydayRank( made, countryPlace( "ITALY", "TUSCANY" ) ) == 4 &&
                       everydayRank( made, countryPlace( "ITALY" ) ) == 3 &&
                       everydayRank( made, countryPlace( "FRANCE" ) ) == 2,
                   "a place's line goes before its region's" );
        }
        {   // The everyday two-wheelers (data/traffic.txt, "two").
            const EverydayData &data = everydayData();
            const EverydayData  made = parseEveryday(
                "paint a FFFFFF\nmix fleet:EUROPE | hatch:1 | a:1 | two 4 tourer:3 scooter:1\n"
                "mix country:ITALY | hatch:1 | a:1 | two 12\nmix country:FRANCE | hatch:1 | a:1\n"
                "mix country:SPAIN | hatch:1 | a:1 | two 46\nmix country:SPAIN | hatch:1 | a:1 | two 4 boat:1\n" );
            const EverydayMix *italy = everydayMix( made, "ITALY", FleetE::EUROPE ),
                              *france = everydayMix( made, "FRANCE", FleetE::EUROPE );
            check( made.m_errors == 2 && italy && france && italy->m_two == 12.0f && italy->m_kinds[2] == 3.0f &&
                       france->m_two == 4.0f && france->m_kinds == italy->m_kinds,
                   "two-wheeler fields read, and a country without one takes its fleet's" );

            auto share = [&]( const char *country, FleetE fleet, bool town, bool wintry, bool flocks )
            {   // Of all the vehicles of many spawns, the per cent on two wheels.
                const EverydayMix *mix = everydayMix( data, country, fleet );
                long               two = 0, all = 0;
                for ( uint64_t seed = 1; seed <= 100 && mix; ++seed )
                {
                    Rng rng( hash64( seed ) );
                    for ( int k = 0; k < 2000; ++k )
                    {
                        const int n = twoSpawn( *mix, town, wintry, flocks, rng );
                        two += n;
                        all += n ? n : 1;
                    }
                }
                return all ? 100.0f * static_cast<float>( two ) / static_cast<float>( all ) : -1.0f;
            };
            const float vietnam = share( "VIETNAM", FleetE::SOUTHEAST_ASIA, true, false, true ),
                        rural = share( "VIETNAM", FleetE::SOUTHEAST_ASIA, false, false, true ),
                        rome = share( "ITALY", FleetE::EUROPE, true, false, false ),
                        germany = share( "GERMANY", FleetE::EUROPE, true, false, false ),
                        snow = share( "ITALY", FleetE::EUROPE, true, true, false );
            std::printf( "      two-wheelers: Vietnam %.1f town %.1f country, Italy %.1f, Germany %.1f, snow %.1f\n",
                         static_cast<double>( vietnam ), static_cast<double>( rural ), static_cast<double>( rome ),
                         static_cast<double>( germany ), static_cast<double>( snow ) );
            check( std::abs( vietnam - 45.0f ) < 1.0f && std::abs( rural - 31.5f ) < 1.0f &&
                       std::abs( rome - 15.6f ) < 0.5f && std::abs( germany - 2.6f ) < 0.3f &&
                       std::abs( snow - 1.56f ) < 0.3f,
                   "so many of the vehicles are two-wheelers as the country has, in swarms or single" );

            bool lines = true;
            for ( int c = 0; c < countryTableSize(); ++c )
                lines = lines && everydayRank( data, countryPlace( countryAt( c ).m_name ) ) == 3;
            check( lines, "every country of the tour has a line of its own" );

            const auto combos = rideCombos( data );
            bool       adults = !combos.empty(), stands = true;
            size_t     nearMost = 0, farMost = 0;
            for ( const auto &[kind, fleet] : combos )
                for ( int v = 0; v < RideVariants; ++v )
                {
                    const Ride ride = makeRide( kind, fleet, v );
                    adults = adults && !ride.m_look[0].m_child && ( !ride.m_pillion || !ride.m_look[1].m_child );
                    if ( v != 3 ) continue;
                    MeshBuilder near, far;
                    buildRide( near, ride, CarDetailE::NEAR, true );
                    buildRide( far, ride, CarDetailE::FAR, true );
                    nearMost = std::max( nearMost, near.triangleCount() );
                    farMost = std::max( farMost, far.triangleCount() );
                    float low = 1e9f;
                    for ( size_t i = 1; i < near.positions().size(); i += 3 ) low = std::min( low, near.positions()[i] );
                    const int wheels = near.tagWheels();   // a wheel in the middle counts once a side
                    stands = stands && wheels >= 2 && wheels <= 4 && low > -0.04f && low < 0.06f;
                }
            std::printf( "      %zu kinds and parts of the world, two on one: near %zu far %zu triangles\n",
                         combos.size(), nearMost, farMost );
            check( adults, "only grown-ups ride" );
            // (Two on one machine, both as round as the figures beside the road.)
            check( stands && nearMost <= 12000 && farMost <= 2500, "every two-wheeler stands on two wheels, in triangles" );
        }
        {   // The motorcycle clubs: the file reads, every club rides somewhere, no two share a name, a member builds.
            std::set<std::string> names;
            std::vector<bool>     rides( clubs().size(), false );
            for ( int b = 0; b < biomeCount(); ++b )
            {
                const BiomeDef &place = biomeDef( static_cast<BiomeE>( b ) );
                for ( int c : clubsAt( place ) ) rides[static_cast<size_t>( c )] = true;
            }
            bool everywhere = true, short_ = true;
            for ( size_t c = 0; c < clubs().size(); ++c )
            {
                names.insert( clubs()[c].m_name );
                short_ = short_ && clubs()[c].m_name.size() <= 14 && clubs()[c].m_from.size() <= 14;
                if ( !rides[c] ) std::printf( "      %s rides nowhere\n", clubs()[c].m_name.c_str() );
                everywhere = everywhere && rides[c];
            }
            check( clubErrors() == 0 && clubs().size() >= 26, "data/clubs.txt reads without errors" );
            check( everywhere, "every club has a place where it rides" );
            check( names.size() == clubs().size() && short_, "no two clubs share a name, and every name fits its patch" );
            size_t nearMost = 0, farMost = 0, patchMost = 0;
            for ( int c = 0; c < static_cast<int>( clubs().size() ); ++c )
                for ( int v = 0; v < ClubVariants; ++v )
                {
                    const Ride ride = makeClubRide( c, FleetE::NORTH_AMERICA, v );
                    MeshBuilder near, far, plain, member;
                    buildRide( near, ride, CarDetailE::NEAR, true );
                    buildRide( far, ride, CarDetailE::FAR, true );
                    nearMost = std::max( nearMost, near.triangleCount() );
                    farMost = std::max( farMost, far.triangleCount() );
                    buildFigure( ride.m_look[0], plain );
                    buildClubMember( ride.m_look[0], c, member, FigureDetailE::NEAR );
                    patchMost = std::max( patchMost, member.triangleCount() - std::min( member.triangleCount(), plain.triangleCount() ) );
                }
            std::printf( "      club riders: near %zu far %zu triangles, waistcoat and patch up to %zu\n", nearMost, farMost,
                         patchMost );
            check( nearMost <= 12000 && farMost <= 2500, "a club member on the machine keeps to its triangles" );
        }
        {   // The motorcycles: their shapes keep to their sizes, the pieces put together are the same machine, only the
            // wheels spin, and the rider holds the grips.
            auto box = []( std::initializer_list<const MeshBuilder *> meshes, Vector3 &lo, Vector3 &hi )
            {
                lo = { 1e9f, 1e9f, 1e9f };
                hi = { -1e9f, -1e9f, -1e9f };
                for ( const MeshBuilder *m : meshes )
                    for ( size_t i = 0; i + 2 < m->positions().size(); i += 3 )
                    {
                        const Vector3 p{ m->positions()[i], m->positions()[i + 1], m->positions()[i + 2] };
                        lo = Vector3Min( lo, p );
                        hi = Vector3Max( hi, p );
                    }
            };
            auto near3 = []( const MeshBuilder &m, Vector3 at )
            {
                float best = 1e9f;
                for ( size_t i = 0; i + 2 < m.positions().size(); i += 3 )
                    best = std::min( best, Vector3Distance( { m.positions()[i], m.positions()[i + 1], m.positions()[i + 2] }, at ) );
                return best;
            };
            bool sized = true, finite = true, same = true, centred = true, spin = true, held = true;
            for ( TwoE kind : { TwoE::MOTO, TwoE::TOURER, TwoE::CHOPPER, TwoE::ENDURO, TwoE::NAKED, TwoE::SPORT,
                                TwoE::ADVENTURE, TwoE::SUPERMOTO, TwoE::LIGHT, TwoE::LONGFORK, TwoE::BOBBER, TwoE::BAGGER } )
            {
                const TwoShape &s = twoShape( kind );
                const bool      own = kind >= TwoE::CHOPPER;
                for ( int v = 0; v < RideVariants; ++v )
                {
                    const Ride ride = makeRide( kind, v == 2 ? FleetE::NORTH_AMERICA : FleetE::EUROPE, v );
                    if ( v == 0 )
                    {
                        MeshBuilder solo, mine;
                        buildRide( solo, ride, CarDetailE::PLAYER, false );
                        buildRide( mine, ride, CarDetailE::PLAYER, true );
                        std::printf( "      kind %d player: %zu triangles, %zu ridden\n", static_cast<int>( kind ),
                                     solo.triangleCount(), mine.triangleCount() );
                    }
                    for ( CarDetailE detail : { CarDetailE::NEAR, CarDetailE::FAR } )
                    {
                        MeshBuilder alone, ridden;
                        buildRide( alone, ride, detail, false );
                        buildRide( ridden, ride, detail, true );
                        for ( float f : ridden.positions() ) finite = finite && std::isfinite( f );
                        Vector3 lo, hi;
                        // Left alone it leans on its stand: its size is that of the upright machine.
                        RideParts built;
                        buildRideParts( built, ride, detail );
                        MeshBuilder upright;
                        upright.append( built.m_frame, { 0.0f, 0.0f, 0.0f }, 0.0f, 1.0f );
                        upright.append( built.m_front, { 0.0f, 0.0f, 0.0f }, 0.0f, 1.0f );
                        for ( int i = 0; i < 2; ++i ) upright.append( built.m_wheel[i], built.m_axle[i], 0.0f, 1.0f );
                        box( { &upright }, lo, hi );
                        const bool fits = std::abs( hi.z - lo.z - s.m_length ) <= 0.06f &&
                                          std::abs( hi.x - lo.x - s.m_width ) <= 0.06f && std::abs( lo.y ) <= 0.03f;
                        if ( own && !fits && v == 0 )
                            std::printf( "      kind %d detail %d: length %.3f (%.2f) width %.3f (%.2f) low %.3f\n",
                                         static_cast<int>( kind ), static_cast<int>( detail ),
                                         static_cast<double>( hi.z - lo.z ), static_cast<double>( s.m_length ),
                                         static_cast<double>( hi.x - lo.x ), static_cast<double>( s.m_width ),
                                         static_cast<double>( lo.y ) );
                        sized = sized && ( !own || fits );
                        if ( v == 0 )
                            std::printf( "      kind %d detail %d: %zu triangles, %zu ridden\n", static_cast<int>( kind ),
                                         static_cast<int>( detail ), alone.triangleCount(), ridden.triangleCount() );
                    }
                    RideParts parts;
                    buildRideParts( parts, ride, CarDetailE::NEAR );
                    MeshBuilder one;
                    buildRide( one, ride, CarDetailE::NEAR, false );
                    Vector3     lo, hi, a, b;
                    box( { &one }, lo, hi );
                    MeshBuilder put;
                    put.append( parts.m_frame, { 0.0f, 0.0f, 0.0f }, 0.0f, 1.0f );
                    put.append( parts.m_front, { 0.0f, 0.0f, 0.0f }, 0.0f, 1.0f );
                    const size_t body = put.vertexCount();
                    for ( int i = 0; i < 2; ++i )
                    {
                        put.append( parts.m_wheel[i], parts.m_axle[i], 0.0f, 1.0f );
                        box( { &parts.m_wheel[i] }, a, b );
                        centred = centred && std::abs( a.y + b.y ) < 0.03f && std::abs( a.z + b.z ) < 0.03f;
                    }
                    box( { &put }, a, b );
                    // The one left alone leans, so only its length and its wheels on the ground are the same.
                    same = same && std::abs( a.z - lo.z ) < 0.01f && std::abs( b.z - hi.z ) < 0.01f && std::abs( lo.y - a.y ) < 0.04f;
                    // Only what is part of a wheel may turn with it: whatever else the shader's code catches would orbit
                    // the axle.
                    const size_t wheels = put.vertexCount();
                    put.tagWheels();
                    const std::vector<float> &uv = put.seconds();
                    size_t                    caught = 0;
                    for ( size_t i = 0; i < body && i < wheels; ++i )
                    {   // A cap right on the axle turns about itself: nobody sees that.
                        if ( uv[i * 2 + 1] > -100.0f ) continue;
                        float off = 1e9f;
                        for ( const Vector3 &axle : parts.m_axle )
                            off = std::min( off, std::hypot( put.positions()[i * 3 + 1] - axle.y,
                                                             put.positions()[i * 3 + 2] - axle.z ) );
                        caught += off > 0.085f ? 1 : 0;
                    }
                    if ( caught > 0 && v == 0 )
                        std::printf( "      kind %d: %zu vertices of the body would turn\n", static_cast<int>( kind ), caught );
                    spin = spin && ( !own || caught == 0 );
                    if ( !own ) continue;
                    const Vector3 grip = rideGrip( kind );
                    for ( float side : { -1.0f, 1.0f } )
                    {
                        const Vector3 at{ side * grip.x, grip.y, grip.z };
                        held = held && near3( parts.m_front, at ) < 0.06f && near3( parts.m_rider, at ) < 0.08f;
                    }
                }
            }
            check( finite && sized, "every motorcycle stands on the road, as long and wide as its shape says" );
            check( same, "a motorcycle's pieces put together are the machine as it drives" );
            check( centred, "a motorcycle's wheels turn about their own middles" );
            check( spin, "only a motorcycle's wheels spin" );
            check( held, "a motorcycle's rider holds the grips of its handlebar" );
            bool every = true;
            for ( int k = 0; k < static_cast<int>( TwoE::COUNT ); ++k )
            {
                bool found = false;
                for ( const auto &[kind, fleet] : rideCombos( everydayData() ) ) found = found || kind == static_cast<TwoE>( k );
                every = every && found;
            }
            check( every, "every kind of two-wheeler rides somewhere in the world" );
        }
        {   // Parked cars show the region, and the same spot the same car.
            const EverydayData &data = everydayData();
            auto street = [&]( const char *country, FleetE fleet )
            {
                std::vector<std::pair<BodyE, int>> out;
                const EverydayMix *mix = everydayMix( data, country, fleet );
                for ( uint64_t j = 0; j < 200 && mix; ++j ) out.push_back( parkedCar( *mix, hash64( j ) ) );
                return out;
            };
            const auto japan = street( "JAPAN", FleetE::EAST_ASIA ), usa = street( "USA", FleetE::NORTH_AMERICA ),
                       cuba = street( "CUBA", FleetE::LATIN );
            check( japan.size() == 200 && japan != usa && japan != cuba && usa != cuba &&
                       japan == street( "JAPAN", FleetE::EAST_ASIA ) && cuba == street( "CUBA", FleetE::LATIN ),
                   "parked cars differ by country and come out the same twice" );

            DataShape scooter;
            scooter.m_lines = { "scooter 0 0 0 0 C82A2A" };
            MeshBuilder driven, built;
            buildDataShape( driven, scooter, nullptr, true, true );
            buildScooter( built, Color{ 200, 42, 42, 255 }, CarDetailE::NEAR );
            check( driven.triangleCount() == built.triangleCount(), "a driving two-wheeler is as round as one built in code" );
        }
        {   // Two on a two-wheeler with a load: both come off in a crash, the load tumbles and lies still.
            Models models;
            models.m_traffic.resize( 1 );
            models.m_traffic[0].m_length = 1.9f;
            models.m_traffic[0].m_width = 0.8f;
            models.m_traffic[0].m_twoWheeler = true;
            models.m_traffic[0].m_pillion = true;
            models.m_traffic[0].m_load = 1;
            TrackParams p;
            p.m_biome = biomeId( "ROUTE_66" );
            Track road( 5, p );
            road.generateTo( 4000.0 );
            PlayerCar me;
            me.reset( carSpec( 0 ), StartLine, 0.0f, road );
            me.m_speed = 37.0f;
            Traffic traffic;
            traffic.reset( 7, me.m_s );
            traffic.m_density = 0.0f;
            traffic.crashNow( 0, me, road, models );
            size_t riders = 0, fallen = 0, load = 0;
            for ( int k = 0; k < 60 * 3; ++k )
            {
                TrafficEvents ev;
                traffic.update( 1.0f / 60.0f, road, me, models, ev );
                me.m_s += static_cast<double>( me.m_speed ) / 60.0;
                size_t down = 0, boxes = 0;
                for ( const TrafficCar &c : traffic.m_cars ) down += c.m_down ? 1 : 0;
                for ( const Debris &d : traffic.m_debris ) boxes += d.m_kind == 3 ? 1 : 0;
                fallen = std::max( fallen, down );
                load = std::max( load, boxes );
                riders = std::max( riders, traffic.m_riders.size() );
            }
            check( fallen > 0 && riders == 2 * fallen && load > 0, "a pair in a crash gives two riders, and the load flies off" );
        }
        {   // Every two-wheeler of the data in a crash: the riders come off in their own clothes, grown-ups with their
            // helmets, what was carried flies off, and everything comes to rest on the road.
            TrackParams p;
            p.m_biome = biomeId( "ROUTE_66" );
            Track road( 5, p );
            road.generateTo( 6000.0 );
            const auto &driving = signatureShapes();
            int         bikes = 0, pairs = 0;
            bool        fell = true, dressed = true, rest = true, loads = true;
            for ( size_t s = 0; s < driving.size(); ++s )
            {
                if ( !driving[s].m_twoWheeler ) continue;
                ++bikes;
                const DataShape &shape = dataShapes()[static_cast<size_t>( driving[s].m_shape )];
                std::vector<std::vector<std::string>> persons;
                bool                                  carries = false;
                for ( std::string_view text : shape.m_lines )
                {
                    const std::string line( text );
                    const std::vector<std::string> w = splitLine( line, ' ' );
                    if ( w.front() == "person" ) persons.push_back( w );
                    carries = carries || w.front() == "load";
                }
                const DrivenShape made = buildDriven( shape, driving[s], 0, false, false );
                const DrivenShape bare = buildDriven( shape, driving[s], 0, false, true );
                float             top = 0.0f;
                for ( size_t i = 1; i < bare.m_mesh.positions().size(); i += 3 )
                    top = std::max( top, bare.m_mesh.positions()[i] );
                if ( top > 1.45f ) std::printf( "      %s: the bare machine reaches %.2f m up\n", shape.m_name.c_str(), top );
                rest = rest && top <= 1.45f;
                Models models;
                models.m_traffic.resize( 1 );
                VehicleModel &vm = models.m_traffic[0];
                vm.m_length = made.m_length;
                vm.m_width = made.m_width;
                vm.m_twoWheeler = true;
                vm.m_pillion = persons.size() >= 2;
                vm.m_load = carries ? 1 : 0;
                for ( size_t k = 0; k < persons.size() && k < 2; ++k )
                    if ( std::find( persons[k].begin(), persons[k].end(), "helmet" ) != persons[k].end() )
                        ( k ? vm.m_helmet2 : vm.m_helmet ) = WHITE;
                models.m_signatureModel.assign( driving.size(), {} );
                models.m_signatureModel[s] = { 0 };
                pairs += vm.m_pillion ? 1 : 0;
                PlayerCar me;
                me.reset( carSpec( 0 ), StartLine, 0.0f, road );
                me.m_speed = 37.0f;
                Traffic traffic;
                traffic.reset( 7, me.m_s );
                traffic.m_density = 0.0f;
                traffic.crashNow( 0, me, road, models );
                size_t boxes = 0;
                for ( int k = 0; k < 60 * 8; ++k )
                {
                    TrafficEvents ev;
                    traffic.update( 1.0f / 60.0f, road, me, models, ev );
                    if ( k < 150 ) me.m_s += static_cast<double>( me.m_speed ) / 60.0;
                    else me.m_speed = 0.0f, me.m_x = 40.0f;
                    size_t now = 0;
                    for ( const Debris &d : traffic.m_debris ) now += d.m_kind >= 3 ? 1 : 0;
                    boxes = std::max( boxes, now );
                }
                size_t down = 0;
                for ( const TrafficCar &c : traffic.m_cars )
                {
                    if ( !c.m_down ) continue;
                    ++down;
                    rest = rest && c.m_state == WreckE::RESTS && c.m_lift > -0.01f && c.m_lift < 0.95f &&
                           c.m_hop == 0.0f;
                }
                fell = fell && down > 0 && traffic.m_riders.size() == down * persons.size();
                loads = loads && ( boxes > 0 ) == ( carries || shape.m_name == "OVERLOADED_SCOOTER" );
                for ( size_t i = 0; i < traffic.m_riders.size() && !persons.empty(); ++i )
                {
                    const Rider                    &r = traffic.m_riders[i];
                    const std::vector<std::string> &w = persons[i % persons.size()];
                    const auto at = std::find( w.begin(), w.end(), "top" );
                    char       worn[8];
                    std::snprintf( worn, sizeof( worn ), "%02X%02X%02X", r.m_look.m_topColor.r, r.m_look.m_topColor.g,
                                   r.m_look.m_topColor.b );
                    dressed = dressed && !r.m_look.m_child && r.upright() &&
                              r.m_look.m_female == ( std::find( w.begin(), w.end(), "woman" ) != w.end() ) &&
                              r.m_helmeted == ( std::find( w.begin(), w.end(), "helmet" ) != w.end() ) &&
                              at != w.end() && *( at + 2 ) == worn;
                }
            }
            check( bikes >= 12 && pairs >= 3 && fell, "every two-wheeler of the data falls, and all who sat on it come off" );
            check( dressed, "thrown riders are grown-ups in the clothes they rode in, and get up" );
            check( loads, "what a two-wheeler carried flies off" );
            check( rest, "the bare machines carry nothing high up and come to rest on the road" );
        }
        {   // No hair sticks out of a rider's helmet, whatever the hair is like: long hair only hangs out below it.
            const Color hair = { 201, 17, 233, 255 };
            int         above = 0, hanging = 0;
            for ( int style = 0; style <= static_cast<int>( HairE::HELMET ); ++style )
                for ( int kind = 0; kind < 12; ++kind )
                {
                    Look look = pickLook( LookContext{}, hash64( static_cast<uint64_t>( style * 12 + kind ) ) );
                    look.m_child = false;
                    look.m_female = look.m_longHair = kind % 2 == 1;
                    look.m_head = HeadE::NONE;
                    look.m_beard = BeardE::NONE;
                    look.m_style = static_cast<HairE>( style );
                    look.m_hair = hair;
                    MeshBuilder mb;
                    buildThrownRider( mb, look, RiderPoseE::STAND, true, WHITE, FigureDetailE::NEAR );
                    for ( size_t v = 0; v * 3 + 2 < mb.positions().size(); ++v )
                        if ( mb.colors()[v * 4] == hair.r && mb.colors()[v * 4 + 1] == hair.g && mb.colors()[v * 4 + 2] == hair.b )
                            ++( mb.positions()[v * 3 + 1] > 1.60f ? above : hanging );
                }
            check( above == 0 && hanging > 0, "no hair sticks out of a rider's helmet" );
        }
        {   // Running into something stops or turns the car, it does not lift it off the road. The hit moves the car a
            // little, which is no climb: neither in the next step nor when that is a tiny one, as when a frame leaves
            // next to nothing over. The hits are light ones at a high speed: only a fast car leaves the ground.
            Models models;
            models.m_traffic.resize( 1 );
            float highest = 0.0f;
            int   met = 0;
            for ( const char *where : { "LAGOS", "MUMBAI", "SAPA", "SWISS_ALPS" } )
            {
                TrackParams p;
                p.m_biome = biomeId( where );
                Track road( 3, p );
                road.generateTo( 3500.0 );
                for ( const Vector2 size : { Vector2{ 1.9f, 0.8f }, Vector2{ 2.7f, 1.3f }, Vector2{ 4.4f, 1.8f } } )
                    for ( int run = 0; run < 6; ++run )
                    {
                        models.m_traffic[0].m_length = size.x;
                        models.m_traffic[0].m_width = size.y;
                        models.m_traffic[0].m_twoWheeler = size.x < 2.0f;
                        const double from = 100.0 + 400.0 * run;
                        float        lift[2] = {};
                        for ( int hit = 0; hit < 2; ++hit )
                        {
                            PlayerCar me;
                            me.reset( carSpec( 0 ), from, 0.0f, road );
                            me.m_speed = 48.0f;
                            Traffic traffic;
                            traffic.reset( 7, me.m_s );
                            traffic.m_density = 0.0f;
                            if ( hit ) traffic.crashNow( size.x < 2.0f ? 0 : 1, me, road, models );
                            for ( int k = 0; k < 120 * 4; ++k )
                            {
                                TrafficEvents ev;
                                CarInput      in;
                                in.m_throttle = 0.8f;
                                const float to = traffic.m_cars.empty() ? 0.0f : traffic.m_cars.front().m_x;
                                in.m_steer = clampf( ( to - me.m_x ) * 0.5f, -1.0f, 1.0f );
                                const float was = me.m_speed;
                                const float dt = run % 2 && k % 2 ? 2.0e-5f : 1.0f / 120.0f;
                                me.update( in, road, dt, false );
                                traffic.update( dt, road, me, models, ev );
                                met += me.m_speed < was - 1.0f ? 1 : 0;
                                lift[hit] = std::max( lift[hit], static_cast<float>(
                                                                     me.m_y - road.surfaceHeight( me.m_s, me.m_x ) ) );
                            }
                        }
                        if ( lift[1] > lift[0] + 0.12f )
                            std::printf( "      %s at %.0f m, against %.1f m%s: %.2f m off the road (without %.2f)\n", where,
                                         from, static_cast<double>( size.x ), run % 2 ? ", tiny steps" : "",
                                         static_cast<double>( lift[1] ), static_cast<double>( lift[0] ) );
                        highest = std::max( highest, lift[1] - lift[0] );
                    }
            }
            std::printf( "      %d collisions, at most %.2f m off the road\n", met, static_cast<double>( highest ) );
            check( met >= 40 && highest < 0.12f, "a crash does not throw the car into the air" );
            // A step of next to no time (what may be left over of a frame) does not count as a take-off.
            TrackParams flat;
            flat.m_biome = biomeId( "LAGOS" );
            Track road( 3, flat );
            road.generateTo( 4000.0 );
            int       off = 0;
            PlayerCar me;
            me.reset( carSpec( 0 ), 100.0, 0.0f, road );
            me.m_speed = 33.0f;
            for ( int k = 0; k < 120 * 20; ++k )
            {
                CarInput in;
                in.m_throttle = 0.4f;
                in.m_steer = clampf( -me.m_x * 0.5f, -1.0f, 1.0f );
                me.update( in, road, k % 3 == 2 ? 2.0e-6f : 1.0f / 120.0f, false );
                off += me.m_airborne ? 1 : 0;
            }
            if ( off ) std::printf( "      off the ground on %d steps of a level road\n", off );
            check( off == 0, "a tiny step on a level road does not count as a take-off" );
        }
        {   // Touring friends behind one who lies on the road: they brake or go round, not through.
            Models models;
            models.m_traffic.resize( 1 );
            models.m_traffic[0].m_length = 1.9f;
            models.m_traffic[0].m_width = 0.84f;
            models.m_traffic[0].m_twoWheeler = true;
            TrackParams p;
            p.m_biome = biomeId( "ROUTE_66" );
            Track road( 5, p );
            road.generateTo( 6000.0 );
            const Segment &seg = road.segment( static_cast<long>( 600.0 / SegmentLength ) );
            Traffic        traffic;
            traffic.reset( 7, 100.0 );
            traffic.m_density = 0.0f;
            for ( int k = 0; k < 3; ++k )
            {
                TrafficCar c;
                c.m_s = 600.0 - 16.0 * k - ( k ? 25.0 : 0.0 );
                c.m_lane = 0;
                c.m_x = laneCenter( 0, seg.m_lanes, seg.m_halfWidth );
                c.m_length = 1.9f;
                c.m_width = 0.84f;
                c.m_swarm = true;
                if ( k == 0 )
                {
                    c.m_state = WreckE::RESTS;
                    c.m_down = true;
                    c.m_rest = 30.0f;
                }
                else
                    c.m_speed = c.m_cruise = 17.0f;
                traffic.m_cars.push_back( c );
            }
            PlayerCar me;
            me.reset( carSpec( 0 ), 100.0, 0.0f, road );
            me.m_x = 40.0f;
            float closest = 1e9f;
            for ( int k = 0; k < 60 * 5; ++k )
            {
                TrafficEvents ev;
                traffic.update( 1.0f / 60.0f, road, me, models, ev );
                const TrafficCar &lying = traffic.m_cars.front();
                for ( const TrafficCar &c : traffic.m_cars )
                    if ( &c != &lying && std::abs( c.m_s - lying.m_s ) < 1.9 )
                        closest = std::min( closest, std::abs( c.m_x - lying.m_x ) );
            }
            size_t down = 0;
            for ( const TrafficCar &c : traffic.m_cars ) down += c.m_down ? 1 : 0;
            check( down == 1 && closest > 0.9f && traffic.m_cars.back().m_s > 605.0,
                   "a group goes round one who lies on the road" );
        }
        {   // The police: traps in some stages; too fast past one, a chase that ends caught when the car stops, escaped when it runs.
            Models models;   // no meshes: only which patrol car a place has
            models.m_policeModel.assign( dataShapes().size(), -1 );
            int usaShape = -1, hkShape = -1, policeCars = 0;
            for ( size_t i = 0; i < dataShapes().size(); ++i )
            {
                if ( dataShapes()[i].m_name == "POLICE_CAR_USA" ) usaShape = static_cast<int>( i );
                if ( dataShapes()[i].m_name == "POLICE_CAR_HONG_KONG" ) hkShape = static_cast<int>( i );
                policeCars += dataShapes()[i].m_name.rfind( "POLICE_CAR", 0 ) == 0 ? 1 : 0;
                if ( dataShapes()[i].m_name.rfind( "POLICE_CAR", 0 ) == 0 )
                    models.m_policeModel[i] = static_cast<int>( i );
            }
            const int  route66 = biomeId( "ROUTE_66" );
            const int  hongKong = biomeId( "HONG_KONG" );
            const bool usa =
                route66 >= 0 && policeModel( models, biomeDef( static_cast<BiomeE>( route66 ) ) ) == usaShape;
            const bool hk =
                hongKong >= 0 && policeModel( models, biomeDef( static_cast<BiomeE>( hongKong ) ) ) == hkShape;
            TrackParams world;
            world.m_biome = SceneryWorld;
            Track tour( 3, world );
            int   traps = 0;
            for ( int st = 0; st < 100; ++st ) traps += policeBase( tour, st ) >= 0.0 ? 1 : 0;
            auto chase = [&]( float after, bool &chased, bool &caught, bool &escaped )
            {
                chased = caught = escaped = false;
                TrackParams p;
                p.m_biome = route66;
                Track   t( 11, p );
                Traffic none;
                int     st = 0;
                while ( st < 60 && policeBase( t, st ) < 0.0 ) ++st;
                double s = std::max( 50.0, policeBase( t, st ) - 1200.0 );
                Police police;
                for ( int k = 0; k < 60 * 240 && !caught && !escaped; ++k )
                {
                    const float speed =
                        police.m_state == PoliceStateE::CHASE && police.m_chaseTime > 3.0f ? after : 50.0f;
                    PoliceEvents ev;
                    t.generateTo( s + 2000.0 );
                    police.update( 1.0f / 60.0f, t, s, 1.5f, speed, 55.0f, none, models, true, ev );
                    chased = chased || ev.m_chase;
                    caught = caught || ev.m_caught;
                    escaped = escaped || ev.m_escaped;
                    s += static_cast<double>( speed ) / 60.0;
                }
            };
            bool runChased = false, runCaught = false, runEscaped = false, stopChased = false, stopCaught = false,
                 stopEscaped = false;
            chase( 55.0f, runChased, runCaught, runEscaped );
            chase( 2.0f, stopChased, stopCaught, stopEscaped );
            std::printf(
                "      %d police cars; %d traps in 100 stages; flat out: chased %d, escaped %d; stopping: caught %d\n",
                policeCars, traps, runChased, runEscaped, stopCaught );
            check( usa && hk && policeCars >= 40 && traps >= 20 && traps <= 46 && runChased && runEscaped &&
                       !runCaught && stopChased && stopCaught && !stopEscaped,
                   "the police of the world tour" );
        }
        {   // An ambulance or a fire engine on its run: from behind past a slow car, the traffic pulling over for it.
            Models       models;   // no meshes: sizes only, an everyday car and lorry at the end
            const size_t shapes = dataShapes().size();
            models.m_traffic.resize( shapes + 2 );
            models.m_traffic[shapes + 1].m_truck = true;
            models.m_policeModel.assign( shapes, -1 );
            int services = 0;
            for ( size_t i = 0; i < shapes; ++i )
            {
                const std::string &name = dataShapes()[i].m_name;
                const bool         service = name.rfind( "AMBULANCE", 0 ) == 0 || name.rfind( "FIRE_ENGINE", 0 ) == 0 ||
                                             name.rfind( "POLICE_CAR", 0 ) == 0;
                models.m_traffic[i].m_animal =
                    service ? PropKindE::COUNT : PropKindE::LANDMARK;   // the rest never drives
                models.m_traffic[i].m_police = service;
                models.m_traffic[i].m_length = 5.2f;
                models.m_traffic[i].m_width = 2.0f;
                if ( service ) models.m_policeModel[i] = static_cast<int>( i );
                services += name.rfind( "AMBULANCE", 0 ) == 0 || name.rfind( "FIRE_ENGINE", 0 ) == 0 ? 1 : 0;
            }
            TrackParams p;
            p.m_biome = biomeId( "ROUTE_66" );
            Track     road( 5, p );
            PlayerCar car;
            car.reset( carSpec( 0 ), StartLine, 0.0f, road );
            Traffic traffic;
            traffic.reset( 77, car.m_s );
            std::string who;
            int         gaveWay = 0, yielded = 0, after = 0;
            for ( int k = 0; k < 60 * 400 && after < 60 * 40; ++k )
            {
                after += gaveWay > 0 ? 1 : 0;   // then on for 40 s more, the siren ahead among the traffic
                road.generateTo( car.m_s + 2000.0 );
                const Segment &seg = road.segment( static_cast<long>( car.m_s / SegmentLength ) );
                car.m_speed = 20.0f;
                car.m_x = laneCenter( seg.m_lanes - 1, seg.m_lanes, seg.m_halfWidth ) + 0.4f;
                TrafficEvents ev;
                traffic.update( 1.0f / 60.0f, road, car, models, ev );
                car.m_s += 20.0 / 60.0;
                gaveWay += ev.m_gaveWay;
                for ( const TrafficCar &c : traffic.m_cars )
                {
                    if ( c.m_siren && who.empty() ) who = dataShapes()[static_cast<size_t>( c.m_model )].m_name;
                    yielded += c.m_yield > 1.9f ? 1 : 0;
                }
            }
            std::printf(
                "      %d ambulances and fire engines; on Route 66 %s came by, %d frames of cars pulling over\n",
                services, who.c_str(), yielded );
            check( services >= 40 && ( who == "AMBULANCE_USA" || who == "FIRE_ENGINE_USA" ) && gaveWay == 1 &&
                       yielded > 0,
                   "ambulances and fire engines on their runs" );
            // A flash of the headlights: the slower car ahead in the player's lane makes way and indicates; the car
            // in another lane and the one behind do not. And traffic that changes lanes indicates before it moves.
            traffic.m_cars.clear();
            const Segment &now = road.segment( static_cast<long>( car.m_s / SegmentLength ) );
            car.m_x = laneCenter( 0, now.m_lanes, now.m_halfWidth );
            car.m_speed = 40.0f;
            TrafficCar ahead, beside, behind;
            ahead.m_s = car.m_s + 40.0;
            ahead.m_x = car.m_x;
            ahead.m_lane = 0;
            ahead.m_speed = ahead.m_cruise = 22.0f;
            beside = ahead;
            beside.m_lane = now.m_lanes - 1;
            beside.m_x = laneCenter( now.m_lanes - 1, now.m_lanes, now.m_halfWidth );
            behind = ahead;
            behind.m_s = car.m_s - 30.0;
            traffic.m_cars = { ahead, beside, behind };
            const int made = traffic.flash( car );
            const bool only = traffic.m_cars[0].m_yield > 0.0f && traffic.m_cars[1].m_yield <= 0.0f &&
                              traffic.m_cars[2].m_yield <= 0.0f;
            TrafficEvents quiet;
            traffic.update( 1.0f / 60.0f, road, car, models, quiet );
            bool signalled = false;
            for ( const TrafficCar &c : traffic.m_cars ) signalled = signalled || ( c.m_yield > 0.0f && c.m_signal != 0 );
            check( made == ( now.m_lanes > 1 ? 1 : 2 ) && ( now.m_lanes == 1 || only ) && signalled,
                   "a flash of the headlights makes the car ahead give way" );
            // Oncoming traffic, on a road of two lanes: each direction keeps to its half, and what comes the other way
            // goes by a car in its own lane without a scratch.
            TrackParams q;
            q.m_biome = biomeId( "BLACK_FOREST" );
            Track     country( 3, q );
            PlayerCar me;
            me.reset( carSpec( 0 ), StartLine, 0.0f, country );
            Traffic both;
            both.reset( 91, me.m_s );
            int   met = 0, headOn = 0, strayed = 0, lanes = 0, offMet = 0;
            float ownSide = 1.0f, half = 3.5f;
            auto  works = [&]( double s )
            {
                for ( double d = -100.0; d < 220.0; d += SegmentLength )
                    if ( country.segment( static_cast<long>( ( s + d ) / SegmentLength ) ).m_blockedLanes ) return true;
                return false;
            };
            auto drive = [&]( float x, float speed, TrafficEvents &ev )
            {
                country.generateTo( me.m_s + 2000.0 );
                const Segment &seg = country.segment( static_cast<long>( me.m_s / SegmentLength ) );
                int            first = 0, last = -1;
                both.oncomingLanes( country, seg, first, last );
                lanes = seg.m_lanes;
                half = seg.m_halfWidth;
                ownSide = first == 0 ? 1.0f : -1.0f;
                me.m_speed = speed;
                me.m_x = ownSide * x * half;
                both.update( 1.0f / 60.0f, country, me, models, ev );
                me.m_s += static_cast<double>( speed ) / 60.0;
            };
            for ( int k = 0; k < 60 * 60; ++k )
            {
                // Off (as it comes): nothing the other way.
                TrafficEvents ev;
                drive( 0.5f, 12.0f, ev );
                offMet += ev.m_met;
                for ( const TrafficCar &c : both.m_cars ) offMet += c.m_oncoming ? 1 : 0;
            }
            both.m_oncoming = 2;
            for ( int k = 0; k < 60 * 300; ++k )
            {
                TrafficEvents ev;
                drive( 0.5f, 12.0f, ev );
                met += ev.m_met;
                headOn += ev.m_headOn;
                // Each on its half; only at roadworks the player's direction may cross, never the other.
                for ( const TrafficCar &c : both.m_cars )
                    if ( std::abs( c.m_s - me.m_s ) < 300.0 && ( c.m_x * ownSide > 0.0f ) == c.m_oncoming &&
                         ( c.m_oncoming || !works( c.m_s ) ) )
                        ++strayed;
            }
            std::printf( "      oncoming traffic on %d lanes: %d went by in 5 minutes, %d out of their half\n", lanes, met,
                         strayed );
            check( lanes == 2 && offMet == 0 && met >= 4 && headOn == 0 && strayed == 0,
                   "oncoming traffic keeps to its half of the road" );
            // Across the middle with one coming: it makes room at its edge, flashes its lights and sounds its horn,
            // and going by is a close call, not an overtake. Right in its lane the car meets it head-on.
            auto meet = [&]( float x, float speed, int &calls, int &overtakes, int &crashes, bool &flashed, bool &honked )
            {
                both.m_cars.clear();
                me.m_crashTimer = 0.0f;
                TrafficCar c;
                c.m_oncoming = true;
                c.m_s = me.m_s + 250.0;
                c.m_lane = ownSide > 0.0f ? 0 : 1;
                c.m_x = -ownSide * 0.5f * half;
                c.m_speed = c.m_cruise = 20.0f;
                both.m_cars.push_back( c );
                for ( int k = 0; k < 60 * 8; ++k )
                {
                    TrafficEvents ev;
                    drive( x, speed, ev );
                    calls += ev.m_closeCalls;
                    overtakes += ev.m_overtakes;
                    crashes += ev.m_headOn;
                    honked = honked || ev.m_horn > 0.0f;
                    for ( const TrafficCar &o : both.m_cars ) flashed = flashed || o.m_flash > 0.0f;
                }
            };
            int  calls = 0, overtakes = 0, crashes = 0, calls2 = 0, overtakes2 = 0, crashes2 = 0;
            bool flashed = false, honked = false, flashed2 = false, honked2 = false;
            meet( -0.22f, 40.0f, calls, overtakes, crashes, flashed, honked );
            meet( -0.5f, 30.0f, calls2, overtakes2, crashes2, flashed2, honked2 );
            check( calls == 1 && overtakes == 0 && crashes == 0 && flashed && honked, "a close call with what comes the other way" );
            check( crashes2 == 1 && calls2 == 0 && overtakes2 == 0 && me.m_crashTimer > 0.0f && flashed2,
                   "head-on in the oncoming lane" );
            // Dense: now and then what comes the other way overtakes, out in the player's half, and is back in its
            // own before it meets the car there.
            both.m_cars.clear();
            both.m_oncoming = 3;
            me.m_crashTimer = 0.0f;
            int   outFrames = 0, headOnDense = 0, metDense = 0;
            float closest = 1e9f;   // seconds before meeting the car, out in its lane
            for ( int k = 0; k < 60 * 400; ++k )
            {
                TrafficEvents ev;
                drive( 0.5f, 12.0f, ev );
                headOnDense += ev.m_headOn;
                metDense += ev.m_met;
                for ( const TrafficCar &c : both.m_cars )
                {
                    if ( c.m_overtake != 2 ) continue;
                    ++outFrames;
                    if ( c.m_s > me.m_s && std::abs( c.m_x - me.m_x ) < 0.5f * ( c.m_width + me.m_spec.m_width ) )
                        closest = std::min( closest, static_cast<float>( c.m_s - me.m_s ) / ( c.m_speed + 12.0f ) );
                }
            }
            std::printf( "      dense: %d went by in 400 s, %.1f s out overtaking, at the closest %.1f s off\n", metDense,
                         static_cast<float>( outFrames ) / 60.0f, closest > 1e8f ? -1.0f : closest );
            check( headOnDense == 0 && metDense > met && closest > 1.5f, "overtakers coming the other way" );
            // The solid line down the middle: round the hairpins of a pass, hardly ever on a straight desert road.
            auto solidShare = [&]( const char *biome )
            {
                TrackParams sp;
                sp.m_biome = biomeId( biome );
                Track t( 3, sp );
                t.generateTo( StartLine + 6000.0 );
                int n = 0, solid = 0;
                for ( long i = static_cast<long>( ( StartLine + 500.0 ) / SegmentLength );
                      i < static_cast<long>( ( StartLine + 5500.0 ) / SegmentLength ); ++i, ++n )
                    solid += t.noPassing( i ) ? 1 : 0;
                return static_cast<float>( solid ) / static_cast<float>( n );
            };
            const float pass = solidShare( "STELVIO" ), plain = solidShare( "ROUTE_66" ),
                        coast = solidShare( "AMALFI" ), forest = solidShare( "BLACK_FOREST" );
            std::printf( "      no overtaking: Stelvio %.0f %%, Amalfi %.0f %%, Black Forest %.0f %%, Route 66 %.0f %%\n",
                         pass * 100.0f, coast * 100.0f, forest * 100.0f, plain * 100.0f );
            TrackParams wp;
            wp.m_biome = biomeId( "NEW_YORK" );
            Track wide( 3, wp );
            wide.generateTo( StartLine + 1000.0 );
            const long mid = static_cast<long>( ( StartLine + 500.0 ) / SegmentLength );
            check( pass > 0.3f && plain < 0.25f && pass > plain + 0.2f &&
                       ( wide.segment( mid ).m_lanes < 4 || wide.noPassing( mid ) ),
                   "no overtaking round bends, over crests and on wide roads" );
        }
        {   // Two carriageways (data/roads.txt): a motorway, a great city avenue, and a street of three lanes.
            // A world tour that begins at a place: its first stage is that place's.
            auto tourFrom = [&]( const char *place )
            {
                TrackParams wp;
                wp.m_biome = SceneryWorld;
                auto t = std::make_unique<Track>( 11, wp, biomeId( place ) );
                t->generateTo( StartLine + 16000.0 );
                return t;
            };
            const auto    autobahn = tourFrom( "AUTOBAHN" );
            const Divided way = autobahn->divided( 0 );
            const double  next = autobahn->stageStart( 1 );
            bool          whole = way.m_carriage >= 2 && way.m_from < StartLine && way.m_to < next;
            bool          falling = false, monotone = true;
            float         before = 0.0f;
            for ( double d = StartLine; d < next; d += SegmentLength )
            {
                const Segment &g = autobahn->segment( static_cast<long>( d / SegmentLength ) );
                falling = falling || g.m_wide < before;
                monotone = monotone && ( falling ? g.m_wide <= before : g.m_wide >= before );
                before = g.m_wide;
                if ( d >= way.m_to - DividedRamp ) continue;
                int first = 0, last = -1;
                g.ownCarriage( first, last );
                whole = whole && g.motorway() && g.divided() && g.m_median != MedianE::NONE &&
                        first == way.m_carriage && last == 2 * way.m_carriage - 1;
            }
            check( whole && monotone && before == 0.0f, "a motorway runs in two carriageways until the next place" );

            // Sizes only: a car, a lorry, a scooter, a cart and a touring motorcycle.
            Models kinds;
            kinds.m_traffic.resize( 5 );
            kinds.m_traffic[1].m_truck = true;
            kinds.m_traffic[2].m_twoWheeler = true;
            kinds.m_traffic[3].m_pace = 0.3f;
            kinds.m_traffic[4].m_twoWheeler = kinds.m_traffic[4].m_group = true;
            // Three minutes along it: what comes the other way, and what of anything is where it does not belong.
            auto run = [&]( const Track &t, int oncoming, int &came, int &wrongSide, int &scored, int &slow )
            {
                PlayerCar me;
                me.reset( carSpec( 0 ), StartLine, 0.0f, t );
                Traffic traffic;
                traffic.reset( 31, me.m_s );
                traffic.m_oncoming = oncoming;
                came = wrongSide = scored = slow = 0;
                for ( int k = 0; k < 60 * 180; ++k )
                {
                    const Segment &g = t.segment( static_cast<long>( me.m_s / SegmentLength ) );
                    int            first = 0, last = -1;
                    g.ownCarriage( first, last );
                    me.m_speed = 25.0f;
                    me.m_x = g.laneX( ( first + last ) / 2 );
                    TrafficEvents ev;
                    traffic.update( 1.0f / 60.0f, t, me, kinds, ev );
                    me.m_s += 25.0 / 60.0;
                    scored += ev.m_headOn + ev.m_closeCalls + ev.m_met;
                    for ( const TrafficCar &c : traffic.m_cars )
                    {
                        const Segment &at = t.segment( static_cast<long>( c.m_s / SegmentLength ) );
                        if ( !at.divided() ) continue;
                        came += c.m_oncoming && std::abs( c.m_s - me.m_s ) < 30.0 ? 1 : 0;
                        wrongSide += ( c.m_x * static_cast<float>( at.m_ownSide ) > 0.0f ) == c.m_oncoming ? 1 : 0;
                        slow += c.m_animal || c.m_model == 2 || c.m_model == 3 ? 1 : 0;
                    }
                }
            };
            for ( int oncoming : { 2, 0 } )
            {
                int came = 0, wrongSide = 0, scored = 0, slow = 0;
                run( *autobahn, oncoming, came, wrongSide, scored, slow );
                std::printf( "      motorway, setting %d: %d frames of oncoming beside, %d wrong side, %d slow\n",
                             oncoming, came, wrongSide, slow );
                check( came > 0 && wrongSide == 0 && scored == 0 && slow == 0,
                       "the other carriageway is only for what comes the other way, and nothing slow" );
            }
            {
                const auto     bangkok = tourFrom( "BANGKOK" );
                const Segment &g = bangkok->segment( static_cast<long>( 2000.0 / SegmentLength ) );
                int            first = 0, last = -1;
                g.ownCarriage( first, last );
                int came = 0, wrongSide = 0, scored = 0, slow = 0;
                run( *bangkok, 2, came, wrongSide, scored, slow );
                check( g.divided() && !g.motorway() && g.m_ownSide < 0 && first == 0 && last == g.m_lanes / 2 - 1 &&
                           came > 0 && wrongSide == 0 && scored == 0,
                       "where they drive on the left the carriageways are swapped" );
            }
            const auto lisbon = tourFrom( "LISBON" );
            bool       inverse = true;
            for ( const Track *road : { autobahn.get(), lisbon.get() } )
                for ( long i = static_cast<long>( StartLine / SegmentLength ); i < 3000; ++i )
                {
                    const Segment &g = road->segment( i );
                    for ( int l = 0; l < g.m_lanes; ++l ) inverse = inverse && g.laneAt( g.laneX( l ) ) == l;
                }
            check( inverse, "a lane's middle lies in that lane, on one road and on two carriageways" );
            const Segment &street = lisbon->segment( static_cast<long>( 2000.0 / SegmentLength ) );
            Traffic        traffic;
            traffic.m_oncoming = 2;
            int first = 0, last = -1;
            check( street.m_lanes == 3 && !street.divided() &&
                       traffic.oncomingLanes( *lisbon, street, first, last ) == 1 && first == 0 && last == 0,
                   "a street of three lanes: one for what comes the other way, two of the car's own" );
        }
        {   // What stands beside and over a motorway (Motorway.h).
            TrackParams mp;
            mp.m_biome = biomeId( "MW_DE_A8" );
            Track      way( 11, mp );
            const long last = static_cast<long>( ( StartLine + 60000.0 ) / SegmentLength );
            way.generateTo( static_cast<double>( last + 200 ) * SegmentLength );
            const BiomeDef &place = biomeDef( static_cast<BiomeE>( biomeId( "MW_DE_A8" ) ) );
            long            road = 0, walled[2] = {}, wrong = 0, low = 0, bridges = 0, exits = 0, cut = 0;
            for ( long j = static_cast<long>( StartLine / SegmentLength ); j < last; ++j )
            {
                const Segment &g = way.segment( j );
                Overpass       o;
                if ( motorwayOverpass( way, j, o ) )
                {
                    ++bridges;
                    const float  edge = g.m_halfWidth + RumbleWidth + ShoulderWidth;
                    const double mid = ( static_cast<double>( j ) + 0.5 ) * SegmentLength;
                    for ( float along = -o.m_width * 0.5f; along <= o.m_width * 0.5f; along += 0.5f )
                        for ( float l = -edge; l <= edge; l += 1.0f )
                            low += o.m_under - way.surfaceHeight( mid + static_cast<double>( along ), l ) < 5.2 ? 1 : 0;
                }
                exits += motorwayExit( way, j ) ? 1 : 0;
                cut += motorwayLand( way, j ) != 0.0f ? 1 : 0;
                bool gate = false;
                for ( long q = j - 4; q <= j + 4; ++q )
                    gate = gate || ( way.segment( q ).m_flags & ( SEG_CHECKPOINT | SEG_START ) );
                const bool shut = ( g.m_flags & ( SEG_TUNNEL | SEG_FORK ) ) || gate;
                const bool whole = g.motorway() && g.m_wide >= 0.999f;
                road += whole && !shut ? 1 : 0;
                for ( int s = 0; s < 2; ++s )
                {
                    const bool stands = motorwayWall( way, j, s == 0 ? -1.0f : 1.0f ).m_kind != SoundWallE::NONE;
                    wrong += stands && ( shut || !whole ) ? 1 : 0;
                    walled[s] += stands && whole && !shut ? 1 : 0;
                }
            }
            const float km = static_cast<float>( road ) * SegmentLength / 1000.0f;
            float       share[2] = {};
            for ( int s = 0; s < 2; ++s ) share[s] = static_cast<float>( walled[s] ) / static_cast<float>( std::max( 1L, road ) );
            const float wanted = km * 1000.0f / place.m_overpassEvery;
            std::printf( "      motorway, %.0f km: barriers %.1f and %.1f %% (wanted %.0f), %ld bridges over it (about %.0f), "
                         "%ld exits, %ld segments cut or banked\n",
                         km, share[0] * 100.0f, share[1] * 100.0f, place.m_soundShare * 100.0f, bridges, wanted, exits, cut );
            check( std::abs( share[0] - place.m_soundShare ) < 0.05f && std::abs( share[1] - place.m_soundShare ) < 0.05f,
                   "noise barriers along their share of a motorway, on either side" );
            check( wrong == 0, "no noise barrier in a tunnel, at a fork or before a gate" );
            check( low == 0 && bridges > static_cast<long>( wanted * 0.6f ) && bridges <= static_cast<long>( wanted * 1.3f ),
                   "bridges over a motorway: about as many as wanted, 5.2 m and more over every point of the road" );
            check( exits >= 6 && exits <= 20, "an exit every few kilometres" );

            TrackParams pp;
            pp.m_biome = biomeId( "BAVARIA" );
            Track plain( 11, pp );
            plain.generateTo( static_cast<double>( 3200 ) * SegmentLength );
            bool none = true;
            for ( long j = 0; j < 3000; ++j )
            {
                Overpass o;
                none = none && motorwayWall( plain, j, -1.0f ).m_kind == SoundWallE::NONE && !motorwayOverpass( plain, j, o ) &&
                       !motorwayExit( plain, j ) && motorwayLand( plain, j ) == 0.0f && !motorwayTakes( plain, j, 1.0f, 3.0f );
            }
            check( none, "a country road has none of a motorway's things" );

            // What they cost: the triangles of a kilometre of each barrier on one side, and of each bridge.
            MeshBuilder  m, glass;
            MotorwaySite site;
            site.m_track = &way;
            site.m_props = &m;
            site.m_road = &m;
            site.m_glass = &glass;
            site.m_at = []( float t, float l, float h ) { return Vector3{ l, h, t * SegmentLength }; };
            site.m_ground = []( float, float, float ) { return 0.0f; };
            site.m_solid = []( double, float, float ) {};
            static const char *const walls[] = { "concrete", "timber", "glass", "metal", "bank", "brick" };
            for ( int k = 1; k < static_cast<int>( SoundWallE::COUNT ); ++k )
            {
                m.clear();
                glass.clear();
                for ( long j = 0; j < 200; ++j )
                {
                    site.m_j = 1000 + j;
                    WallSpot wall;
                    wall.m_kind = static_cast<SoundWallE>( k );
                    wall.m_height = 3.5f;
                    wall.m_run = 12345;
                    bakeSoundWall( site, 1.0f, wall );
                }
                std::printf( "      %-8s %5zu triangles a km and side\n", walls[k - 1],
                             ( m.vertexCount() + glass.vertexCount() ) / 3 );
            }
            static const char *const spans[] = { "beam", "frame", "arch", "girder" };
            for ( int k = 1; k < static_cast<int>( OverpassE::COUNT ); ++k )
            {
                m.clear();
                Overpass o;
                o.m_kind = static_cast<OverpassE>( k );
                o.m_under = way.segment( 1000 ).m_pos.m_y + 5.6;
                site.m_j = 1000;
                bakeOverpass( site, o );
                std::printf( "      %-8s %5zu triangles a bridge\n", spans[k - 1], m.vertexCount() / 3 );
            }
        }
        {   // The setting's key changed with its default: up to 1.4.0 an unset 0 was saved, which now means NORMAL.
#ifdef _WIN32
            const char *var = "APPDATA";
            auto        set = [&]( const std::string &value ) { _putenv_s( var, value.c_str() ); };
#else
            const char *var = "XDG_CONFIG_HOME";
            auto        set = [&]( const std::string &value ) { setenv( var, value.c_str(), 1 ); };
#endif
            const char       *old = std::getenv( var );
            const std::string kept = old ? old : "";
            const auto        dir = std::filesystem::temp_directory_path() / "sunstreak-test-settings";
            set( dir.string() );
            auto loaded = [&]( const char *line )
            {
                std::ofstream( configDirectory() + "/settings.ini" ) << line << "\n";
                Settings settings;
                loadSettings( settings );
                return settings.m_oncoming;
            };
            const int unset = loaded( "oncoming=0" ), off = loaded( "oncoming_traffic=0" ), dense = loaded( "oncoming=3" );
            // Up to 1.5.0 there were 31 stations and MY MUSIC was number 31: it still is MY MUSIC, now behind the new.
            auto radio = [&]( const char *lines )
            {
                loaded( lines );
                Settings settings;
                loadSettings( settings );
                return settings.m_station;
            };
            const int mine = radio( "radio=31\nstations=31" ), last = radio( "radio=30\nstations=31" ),
                      fresh = radio( "radio=31\nstations=50" ), music = radio( "radio=50\nstations=50" );
            check( mine == stationCount() && last == 30 && fresh == 31 && music == stationCount(), "the radio of an old settings file" );
            bool jumps = true;
            for ( int station = 0, k = 0; k < static_cast<int>( AreaE::COUNT ); ++k )
            {
                const int next = areaJump( station, 1 );
                jumps = jumps && stationArea( next ) != stationArea( station );
                station = next;
            }
            check( jumps && areaJump( -1, 1 ) == 0, "the radio jumps from area to area" );
            set( kept );
            std::error_code ec;
            std::filesystem::remove_all( dir, ec );
            check( unset == 2 && off == 0 && dense == 3, "oncoming traffic: the old setting file and the new" );
        }
        {   // Journeys: every one from a place of the route to another, London to Paris a short one.
            int  shortest = 1 << 30, longest = 0;
            bool known = !journeys().empty();
            for ( const Journey &j : journeys() )
            {
                const int n = routeStages( j.m_from, j.m_to );
                known = known && n > 0;
                shortest = std::min( shortest, n );
                longest = std::max( longest, n );
            }
            std::printf( "      %d journeys, %d to %d stages on the main way\n", static_cast<int>( journeys().size() ),
                         shortest, longest );
            check( known && journeys().size() >= 8 &&
                       journeys()[0].m_from == static_cast<BiomeE>( biomeId( "LONDON" ) ) && shortest >= 3 &&
                       routeStages( journeys()[0].m_from, journeys()[0].m_to ) < 12,
                   "journeys from place to place" );
        }
        {   // F5: the files read again give the same places, the same route and the same shapes.
            const int         places = biomeCount(), shapes = static_cast<int>( dataShapes().size() ),
                              route = static_cast<int>( worldRoute().size() );
            const std::string from = reloadData( "" );
            resetDataErrors();
            std::printf( "      read again from %s\n", from.empty() ? "the built-in copies" : from.c_str() );
            check( dataErrors() == 0 && biomeCount() == places && static_cast<int>( dataShapes().size() ) == shapes &&
                       static_cast<int>( worldRoute().size() ) == route &&
                       biomeId( "TUSCANY" ) == static_cast<int>( BiomeE::TUSCANY ),
                   "the data files read again" );
        }
    }
    {   // The work on the fields: every line reads, the machines stay in their part of the field and off the road, and
        // none has more triangles than its budget.
        check( fieldWorkErrors() == 0 && workLines().size() > 30, "data/fieldwork.txt reads" );
        check( farmErrors() == 0 && farmLines().size() > 30, "data/farm.txt reads" );
        bool     inside = true, moves = true;
        WorkPose p, q;
        for ( const WorkLine &w : workLines() )
            for ( float side : { -1.0f, 1.0f } )
            {
                const WorkArea area{ 1000.0, 1400.0, side, 14.0f, 80.0f, 9.0f, hash64( w.m_name.size() * 13 + 5 ) };
                for ( int which = 0; which < w.m_count; ++which )
                    for ( double t = 0.0; t < 4000.0; t += 3.7 )
                    {
                        if ( !workPose( area, w, which, t, p ) || !workPose( area, w, which, t + 4.0, q ) )
                        {
                            inside = false;
                            break;
                        }
                        const float across = p.m_x * side;
                        inside = inside && p.m_s >= area.m_s0 && p.m_s <= area.m_s1 && across <= area.m_out &&
                                 across >= area.m_edge + FieldWorkClear;
                        moves = moves && ( std::abs( p.m_s - q.m_s ) > 0.01 || std::abs( p.m_x - q.m_x ) > 0.01f );
                    }
            }
        check( inside, "a machine stays on its field, away from the road" );
        check( moves, "a machine does not stand still" );
        // Every machine with every implement and every form of tractor: machines 7600 triangles near (a great tractor on its
        // twin wheels with what it draws, rounded as the cars are), those with beasts as much, all 240 from afar.
        int over = 0, mostNear = 0, mostBeast = 0, mostFar = 0;
        auto weigh = [&]( MachineE m, ImplementE i, TractorE form )
        {
            MeshBuilder near, far;
            buildMachine( near, m, i, GREEN, false, form, "ROMANIA" );
            buildMachine( far, m, i, GREEN, true, form, "ROMANIA" );
            const int  n = static_cast<int>( near.triangleCount() ), f = static_cast<int>( far.triangleCount() );
            const bool beasts = m >= MachineE::OX_PLOUGH || m == MachineE::QUAD;
            ( beasts ? mostBeast : mostNear ) = std::max( beasts ? mostBeast : mostNear, n );
            mostFar = std::max( mostFar, f );
            if ( n > MachineNearBudget || f > MachineFarBudget || n == 0 || f == 0 )
            {
                std::printf( "      machine %d+%d form %d: %d near, %d far\n", static_cast<int>( m ), static_cast<int>( i ),
                             static_cast<int>( form ), n, f );
                ++over;
            }
        };
        for ( int m = static_cast<int>( MachineE::COMBINE ); m < static_cast<int>( MachineE::COUNT ); ++m )
            weigh( static_cast<MachineE>( m ), ImplementE::NONE, TractorE::LARGE );
        for ( int form = 0; form < static_cast<int>( TractorE::COUNT ); ++form )
            weigh( MachineE::TRACTOR, ImplementE::NONE, static_cast<TractorE>( form ) );
        // The implements behind the forms the lines and the places give them.
        for ( const WorkLine &w : workLines() )
        {
            if ( w.m_implement == ImplementE::NONE ) continue;
            if ( w.m_form >= 0 || w.m_machine == MachineE::WALKER )
                weigh( w.m_machine, w.m_implement, static_cast<TractorE>( std::max( 0, w.m_form ) ) );
            else
                for ( const TractorLine &t : tractorLines() )
                    for ( const TractorShare &share : w.m_machine == MachineE::OLD_TRACTOR ? t.m_old : t.m_main )
                        weigh( w.m_machine, w.m_implement, share.m_form );
        }
        std::printf( "      machines at most %d near, %d with beasts, %d far\n", mostNear, mostBeast, mostFar );
        check( over == 0, "the machines keep to their triangles" );
        check( tractorErrors() == 0 && tractorLines().size() > 30, "data/machines.txt reads" );
        std::set<int> forms, kinds;
        for ( const TractorPick &t : everyTractor() ) forms.insert( static_cast<int>( t.m_form ) );
        for ( const WorkLine &w : workLines() )
        {
            kinds.insert( static_cast<int>( w.m_machine ) );
            if ( w.m_form >= 0 ) forms.insert( w.m_form );
        }
        check( forms.size() == static_cast<size_t>( TractorE::COUNT ), "every form of tractor is at home somewhere" );
        check( kinds.size() >= static_cast<size_t>( MachineE::COUNT ) - 1, "every machine is at work somewhere" );
        bool greenAndYellow = false;
        for ( const TractorPick &t : everyTractor() )
            greenAndYellow = greenAndYellow || ( rimOf( t.m_paint ).r > 180 && rimOf( t.m_paint ).g > 150 &&
                                                 rimOf( t.m_paint ).b < 110 );
        check( !greenAndYellow, "no tractor has a yellow rim" );
        const RegionReport            report = regionReport();
        std::map<std::set<std::string>, int> same;
        int                           farming = 0, most = 0;
        std::string                   idle;
        for ( const RegionEntry &e : report.m_countries )
        {
            if ( !e.m_farms ) continue;
            ++farming;
            most = std::max( most, ++same[e.m_machines] );
            int months = 0;
            for ( int m = 0; m < 12; ++m ) months += ( e.m_workMonths >> m ) & 1;
            if ( e.m_machines.empty() || months < 8 ) idle += e.m_name + " ";
        }
        std::printf( "      %d countries farm, %d different sets of machines, the commonest %d times%s%s\n", farming,
                     static_cast<int>( same.size() ), most, idle.empty() ? "" : "; idle: ", idle.c_str() );
        check( farming > 100 && idle.empty(), "every farming country has machines or hands at work" );
        check( most * 100 <= farming * 40, "the countries do not all farm with the same machines" );
        int shapes = 0, heaviest = 0;
        for ( const char *name : { "HOP_POLES_BARE", "PLASTIC_SHEDS", "FOIL_TUNNELS", "GREY_SILOS_FARM",
                                   "RED_BARN", "STILT_GRANARY", "HAY_STOOKS", "HAY_RACKS", "FRUIT_CRATES", "HONESTY_STALL",
                                   "IRRIGATION_CANAL", "BIRD_NET" } )
            for ( const DataShape &d : dataShapes() )
                if ( d.m_name == name )
                {
                    MeshBuilder mb;
                    shapes += buildDataShape( mb, d ) == 0;
                    std::printf( "%s: %d\n", name, static_cast<int>( mb.triangleCount() ) );
                    heaviest = std::max( heaviest, static_cast<int>( mb.triangleCount() ) );
                }
        check( shapes == 12 && heaviest <= 700, "the farm's shapes read and keep to 700 triangles" );
    }
    {   // Drifting: its look leaves the line the car drives untouched; with its feel the car still keeps the road.
        TrackParams bends;
        bends.m_curvy = 9;
        bends.m_sharp = 7;
        struct Drive
        {
            double m_s = 0.0;           ///< how far it came
            float  m_x = 0.0f;          ///< where across the road it ended
            float  m_speed = 0.0f;      ///< how fast it was at the end
            float  m_widest = 0.0f;     ///< the farthest it strayed beyond the road's edge
            float  m_deepest = 0.0f;    ///< the deepest drift
            float  m_turned = 0.0f;     ///< the most the drift turned the body
            float  m_drifted = 0.0f;    ///< seconds in a drift
        };
        auto drive = [&]( int mode )
        {
            Track     t( 777, bends );
            PlayerCar car;
            car.reset( carSpec( 0 ), StartLine, 0.0f, t );
            car.m_driftMode = mode;
            Drive    d;
            CarInput in;
            for ( int i = 0; i < 120 * 60; ++i )
            {
                t.generateTo( car.m_s + 500.0 );
                // A driver who holds the middle and brakes for what the tyres will not hold.
                float bend = 0.0f;
                for ( double a = 0.0; a < 40.0 + car.m_speed * 2.6; a += SegmentLength )
                    bend = std::max( bend,
                                     std::abs( t.segment( static_cast<long>( ( car.m_s + a ) / SegmentLength ) ).m_curve ) );
                const float hold = steerLimit( std::max( car.m_speed, 25.0f ), car.m_spec.m_topSpeed ) * 0.9f;
                const float pace = std::max( 15.0f, std::sqrt( hold / ( tuning().m_centrifugal * bend + 1e-6f ) ) );
                in.m_throttle = car.m_speed < pace ? 1.0f : 0.0f;
                in.m_brake = car.m_speed > pace + 3.0f ? 1.0f : 0.0f;
                const float limit = std::max( 1.0f, steerLimit( car.m_speed, car.m_spec.m_topSpeed ) );
                in.m_steer = clampf( car.m_drift / limit - car.m_x * 0.22f - ( car.m_vx - car.m_drift ) * 0.04f, -1.0f,
                                     1.0f );
                car.update( in, t, 1.0f / 120.0f, false );
                const TrackFrame f = t.frameAt( car.m_s );
                d.m_widest = std::max( d.m_widest, std::abs( car.m_x ) - f.m_halfWidth );
                d.m_deepest = std::max( d.m_deepest, car.m_driftAmount );
                d.m_turned = std::max( d.m_turned, std::abs( car.m_driftYaw ) );
                if ( car.m_driftAmount > 0.5f ) d.m_drifted += 1.0f / 120.0f;
            }
            d.m_s = car.m_s;
            d.m_x = car.m_x;
            d.m_speed = car.m_speed;
            return d;
        };
        const Drive off = drive( 0 ), look = drive( 1 ), full = drive( 2 );
        std::printf( "      60 s of bends: no drift %.0f m (widest %+.2f m); its look %.0f m, %.1f s drifting, the body "
                     "turned %.0f degrees; its feel %.0f m (widest %+.2f m)\n",
                     off.m_s, off.m_widest, look.m_s, look.m_drifted, look.m_turned * 57.2958f, full.m_s, full.m_widest );
        check( off.m_deepest == 0.0f && off.m_turned == 0.0f, "DRIFT OFF: no drift" );
        check( look.m_drifted > 2.0f && look.m_turned > 0.12f && look.m_turned < 0.4f, "the car drifts in fast bends" );
        check( look.m_s == off.m_s && look.m_x == off.m_x && look.m_speed == off.m_speed,
               "the drift's look leaves the driving line as it is" );
        check( full.m_widest < std::max( off.m_widest, 0.0f ) + 0.5f && full.m_s > off.m_s * 0.97,
               "with the drift's feel the car keeps the road as well" );
    }
    {   // The body dips braking and squats accelerating; a slipstream makes the car faster.
        Track     t( 4242 );
        PlayerCar car, towed;
        car.reset( carSpec( 0 ), StartLine, 0.0f, t );
        towed.reset( carSpec( 0 ), StartLine, 0.0f, t );
        towed.m_draft = 1.0f;
        CarInput in;
        in.m_throttle = 1.0f;
        float squat = 0.0f, dive = 0.0f, alone = 0.0f, behind = 0.0f;   // (the best each reached: the road bends and climbs)
        for ( int i = 0; i < 120 * 40; ++i )
        {
            t.generateTo( car.m_s + 500.0 );
            for ( PlayerCar *c : { &car, &towed } )
            {
                in.m_steer = clampf( -c->m_x * 0.3f + c->m_drift / std::max( 1.0f, steerLimit( c->m_speed, c->m_spec.m_topSpeed ) ),
                                     -1.0f, 1.0f );
                c->update( in, t, 1.0f / 120.0f, false );
            }
            if ( i < 240 ) squat = std::max( squat, car.m_pitch );
            alone = std::max( alone, car.m_speed );
            behind = std::max( behind, towed.m_speed );
        }
        in.m_throttle = 0.0f;
        in.m_brake = 1.0f;
        in.m_steer = 0.0f;
        for ( int i = 0; i < 120; ++i )
        {
            car.update( in, t, 1.0f / 120.0f, false );
            dive = std::min( dive, car.m_pitch );
        }
        std::printf( "      squat %.1f degrees, dive %.1f degrees; top speed %.0f km/h, in a slipstream %.0f km/h\n",
                     squat * 57.2958f, dive * 57.2958f, alone * 3.6f, behind * 3.6f );
        check( squat > 0.005f && dive < -0.02f && car.m_braking, "the body squats and dips, the brake lights go on" );
        // How much it adds is a matter of the road as well: measured on four of them, as the middle of what each gives.
        std::vector<float> gains;
        for ( uint32_t seed : { 4242u, 77u, 1234u, 9001u } )
        {
            Track     road( seed );
            PlayerCar cars[2];
            float     best[2] = { 0.0f, 0.0f };
            for ( int k = 0; k < 2; ++k ) cars[k].reset( carSpec( 0 ), StartLine, 0.0f, road );
            cars[1].m_draft = 1.0f;
            CarInput full;
            full.m_throttle = 1.0f;
            for ( int i = 0; i < 120 * 30; ++i )
            {
                road.generateTo( std::max( cars[0].m_s, cars[1].m_s ) + 500.0 );
                for ( int k = 0; k < 2; ++k )
                {
                    PlayerCar &c = cars[k];
                    full.m_steer = clampf( -c.m_x * 0.3f + c.m_drift / std::max( 1.0f, steerLimit( c.m_speed, c.m_spec.m_topSpeed ) ),
                                           -1.0f, 1.0f );
                    c.update( full, road, 1.0f / 120.0f, false );
                    best[k] = std::max( best[k], c.m_speed );
                }
            }
            gains.push_back( best[1] / best[0] );
        }
        std::sort( gains.begin(), gains.end() );
        const float gain = 0.5f * ( gains[1] + gains[2] );
        std::printf( "      a slipstream gives %.1f to %.1f %% of speed\n", ( gains[0] - 1.0f ) * 100.0f, ( gains[3] - 1.0f ) * 100.0f );
        check( gain > 1.02f && gain < 1.12f, "a slipstream adds a little speed" );
    }
    {   // The metres drifted and the slipstream passes are kept, and earn their awards.
        Records r;
        r.m_driftMetres = 12000;
        r.m_longestDrift = 140;
        r.m_draftPasses = 100;
        r.m_closeCalls = 50;
        const std::vector<size_t> now = earnAchievements( r );
        const std::string         path = ( std::filesystem::temp_directory_path() / "sunstreak-drift-test.txt" ).string();
        r.save( path );
        Records back;
        back.load( path );
        std::filesystem::remove( path );
        auto has = [&]( const char *key )
        { return std::find( back.m_achieved.begin(), back.m_achieved.end(), key ) != back.m_achieved.end(); };
        check( now.size() == 4 && back.m_driftMetres == 12000 && back.m_longestDrift == 140 && back.m_draftPasses == 100 &&
                   back.m_closeCalls == 50 && has( "drift100" ) && has( "drift10k" ) && has( "draft100" ) &&
                   has( "closecall50" ),
               "drifts, slipstream passes and close calls in the records" );
    }
    check( trackTitle( 42 ) == trackTitle( 42 ) && trackTitle( 42 ).size() > 6, "track titles" );
    {   // Every place that writes in its own script has its name traced for the signs (tools/make_signs.py).
        int locals = 0, traced = 0;
        for ( int b = 0; b < biomeCount(); ++b )
            if ( biomeDef( static_cast<BiomeE>( b ) ).m_local )
            {
                ++locals;
                traced += scriptName( static_cast<BiomeE>( b ) ) != nullptr;
            }
        std::printf( "      %d places in their own script, %d traced\n", locals, traced );
        check( locals > 200 && traced == locals && scriptNameErrors() == 0, "place names in their own script" );
    }

    {   // The languages (data/lang/): every text of the game has its German, and the lines are sound.
        const std::vector<std::string> missing = missingTranslations( "de" ), wrong = translationErrors( "de" );
        for ( size_t i = 0; i < missing.size() && i < 40; ++i ) std::printf( "      missing: %s\n", missing[i].c_str() );
        for ( size_t i = 0; i < wrong.size() && i < 40; ++i ) std::printf( "      wrong: %s\n", wrong[i].c_str() );
        check( missing.empty(), "every text of the game has a German entry (SunstreakTests --lang-report lists them)" );
        check( wrong.empty(), "the German tables read without errors" );
        check( lang::pieces( "  STAGE 3  -  BAVARIA,  GERMANY " ).size() == 3 && lang::pieces( "A - B" ).size() == 2 &&
                   lang::text( "BACK" ) == "BACK",
               "a line is taken apart at two spaces and dashes; English stays as it is" );
        lang::setLanguage( "de" );
        std::string buffer;
        const bool  german = lang::text( "BACK" ) == "ZURÜCK" && lang::text( "  BACK  -  NOWHERE AT ALL" ) == "  ZURÜCK  -  NOWHERE AT ALL" &&
                            std::string( lang::trFormat( "STAGE %d" ) ) == "ETAPPE %d" &&
                            textWidth( "BACK", 10.0f ) == textWidth( "ZURÜCK", 10.0f ) && !guideOf( static_cast<BiomeE>( 0 ) ).empty() &&
                            guideLineErrors( "NEON | Ein schöner Satz.\n", true ) == 0;
        {
            const lang::Verbatim typed;
            check( german && lang::tr( "BACK" ) == "BACK", "German is looked up, but not what must stand as it is" );
        }
        lang::setLanguage( "en" );
    }
    {   // The travel guide (data/guide/): the reader, every sentence in its box, the card on the road screen.
        check( guideErrors() == 0, "data/guide reads without errors" );
        const std::string long110( 111, 'a' );
        check( guideLineErrors( "NEON | A sentence.\n# a comment\n" ) == 0 && guideLineErrors( "NOWHERE | A sentence.\n" ) == 1 &&
                   guideLineErrors( "NEON | One.\nNEON | Two.\n" ) == 1 && guideLineErrors( "NEON | " + long110 + "\n" ) == 1 &&
                   guideLineErrors( "NEON | Caf\xc3\xa9.\n" ) == 1 && guideLineErrors( "NEON |\nNEON\n" ) == 2,
               "the guide's reader counts wrong lines" );
        // The widest a sentence can be: the most characters, in words of ordinary length (every glyph is as wide).
        std::string full;
        while ( full.size() < GuideMost ) full += "mountains ";
        full.resize( GuideMost );
        int   sentences = 0, high = 0;
        float scales[] = { 1.0f, 1.15f, 1.3f };
        for ( float scale : scales )
        {
            setTextScale( scale );
            for ( const float screen : { 720.0f, 800.0f } )
            {
                const float unit = std::min( screen / 720.0f, 1280.0f / 1150.0f );
                const auto  fits = [&]( const std::string &text )
                {
                    const std::vector<std::string> lines = guideLines( text, unit, 1280.0f );
                    bool                           ok = !lines.empty() && lines.size() <= 2;
                    for ( const std::string &l : lines ) ok = ok && textWidth( l, GuideSize * unit ) <= 1280.0f - 80.0f * unit;
                    return ok;
                };
                high += fits( full ) ? 0 : 1;
                for ( int b = 0; b < biomeCount(); ++b )
                {
                    const std::string &said = guideOf( static_cast<BiomeE>( b ) );
                    if ( said.empty() ) continue;
                    ++sentences;
                    high += fits( said ) ? 0 : 1;
                }
            }
        }
        setTextScale( 1.0f );
        std::printf( "      %d sentences of the guide\n", sentences / 6 );
        check( sentences >= 60 && high == 0, "every sentence of the guide takes two lines at most, at every text size" );
        const BiomeE said = static_cast<BiomeE>( biomeId( "NEON" ) );
        BiomeE       silent = said;
        for ( int b = 0; b < biomeCount(); ++b )
            if ( guideOf( static_cast<BiomeE>( b ) ).empty() ) silent = static_cast<BiomeE>( b );
        GuideCard card;
        card.arrive( silent );
        check( silent == said || ( !card.due() && card.alpha() == 0.0f ), "a place without a sentence shows nothing" );
        card.arrive( said );
        card.update( 10.0f, true );
        const bool waits = card.due() && card.alpha() == 0.0f;
        card.update( 3.0f, false );
        const bool shows = card.due() && card.alpha() > 0.99f;
        card.update( GuideShown, false );
        const bool gone = !card.due();
        card.arrive( said );
        card.update( GuideGivesUp + 1.0f, true );
        check( waits && shows && gone && !card.due(), "the guide's card waits, shows for a while and goes" );
    }

    {   // People on foot: the dress of the world, the figures, the street, the car among them.
        check( peopleErrors() == 0 && peopleOutfitCount() > 100, "data/people.txt reads without errors" );
        check( peopleLineErrors( "style fleet:EUROPE | m | beard:0.5 glasses:0.2\n"
                                 "outfit fleet:EUROPE | worker | 1 | m | shirt trousers vest | hardhat:1 | tool:1 | top=808080\n" ) == 0 &&
                   peopleLineErrors( "style fleet:EUROPE | x | beard:0.5\n" ) == 1 &&
                   peopleLineErrors( "style fleet:EUROPE | m | mullet:0.5\n" ) == 1 &&
                   peopleLineErrors( "style fleet:EUROPE | m | beard:0.8 goatee:0.4\n" ) == 1 &&
                   peopleLineErrors( "style fleet:EUROPE | f | bob:1.5\n" ) == 1 &&
                   peopleLineErrors( "outfit fleet:EUROPE | astronaut | 1 | m | shirt trousers | - | - | top=808080\n" ) == 1,
               "the new lines of data/people.txt, and their mistakes" );
        {   // The others of a group are not copies, unless they wear a uniform.
            auto wears = []( int copy, bool uniform, Color what )
            {
                PersonSpec p;
                p.m_key = static_cast<uint64_t>( 41 + copy );
                p.m_copy = copy;
                p.m_uniform = uniform;
                p.m_topColor = Color{ 232, 208, 32, 255 };
                MeshBuilder m;
                buildPerson( m, p, FigureDetailE::NEAR );
                size_t n = 0;
                for ( size_t i = 0; i + 3 < m.colors().size(); i += 4 )
                    n += m.colors()[i] == what.r && m.colors()[i + 1] == what.g && m.colors()[i + 2] == what.b ? 1 : 0;
                return n;
            };
            const Color shirt = { 232, 208, 32, 255 };
            check( wears( 0, false, shirt ) > 20 && wears( 1, false, shirt ) == 0 && wears( 2, false, shirt ) == 0 &&
                       wears( 1, true, shirt ) > 20 && wears( 2, true, shirt ) > 20,
                   "copies wear their own colours, a uniform stays" );
        }
        {   // Sitting and squatting, a skirt lies over the thighs: no bare thigh stands out of it.
            bool over = true;
            for ( ActE act : { ActE::SIT, ActE::GROUND, ActE::SQUAT, ActE::RIDE } )
            {
                PersonSpec p;
                p.m_act = act;
                p.m_female = true;
                p.m_bottom = BottomE::MIDISKIRT;
                p.m_bottomColor = Color{ 10, 20, 250, 255 };
                p.m_skin = Color{ 201, 150, 101, 255 };
                MeshBuilder m;
                buildPerson( m, p, FigureDetailE::NEAR );
                auto is = [&]( size_t v, Color c )
                { return m.colors()[v * 4] == c.r && m.colors()[v * 4 + 1] == c.g && m.colors()[v * 4 + 2] == c.b; };
                // How far forward the cloth reaches, and the highest cloth and skin over the middle of the lap.
                float front = 0.0f, hips = 0.0f, cloth = -1.0f, skin = -1.0f;
                for ( size_t v = 0; v < m.vertexCount(); ++v )
                {
                    if ( !is( v, p.m_bottomColor ) ) continue;
                    front = std::max( front, m.positions()[v * 3 + 2] );
                    hips = std::max( hips, m.positions()[v * 3 + 1] );
                }
                for ( size_t v = 0; v < m.vertexCount(); ++v )
                {
                    const float x = m.positions()[v * 3], y = m.positions()[v * 3 + 1], z = m.positions()[v * 3 + 2];
                    if ( std::abs( x ) > 0.13f || z < 0.14f || z > 0.3f || y > hips + 0.05f ) continue;
                    if ( is( v, p.m_bottomColor ) ) cloth = std::max( cloth, y );
                    if ( is( v, p.m_skin ) ) skin = std::max( skin, y );
                }
                std::printf( "      skirt %s: reaches %.2f m forward, over the lap %.2f, skin %.2f\n",
                             ActNames[static_cast<size_t>( act )], front, cloth, skin );
                over = over && front > 0.28f && cloth > skin;
            }
            {   // Cross-legged: from above, nothing of the skin lies over the cloth between the knees.
                PersonSpec p;
                p.m_act = ActE::CROSS;
                p.m_female = true;
                p.m_bottom = BottomE::MIDISKIRT;
                p.m_bottomColor = Color{ 10, 20, 250, 255 };
                p.m_skin = Color{ 201, 150, 101, 255 };
                MeshBuilder m;
                buildPerson( m, p, FigureDetailE::NEAR );
                // Points over the lap: the highest triangle above each must be the cloth.
                int bare = 0, covered = 0;
                for ( float x = -0.2f; x <= 0.201f; x += 0.04f )
                    for ( float z = 0.16f; z <= 0.301f; z += 0.035f )
                    {
                        float high = -1.0f;
                        bool  cloth = false;
                        for ( size_t t = 0; t + 2 < m.vertexCount(); t += 3 )
                        {
                            const float *a = &m.positions()[t * 3], *b = a + 3, *c = a + 6;
                            const float  d = ( b[2] - c[2] ) * ( a[0] - c[0] ) + ( c[0] - b[0] ) * ( a[2] - c[2] );
                            if ( std::abs( d ) < 1e-9f ) continue;
                            const float u = ( ( b[2] - c[2] ) * ( x - c[0] ) + ( c[0] - b[0] ) * ( z - c[2] ) ) / d,
                                        v = ( ( c[2] - a[2] ) * ( x - c[0] ) + ( a[0] - c[0] ) * ( z - c[2] ) ) / d;
                            if ( u < 0.0f || v < 0.0f || u + v > 1.0f ) continue;
                            const float y = u * a[1] + v * b[1] + ( 1.0f - u - v ) * c[1];
                            if ( y > high && y < 0.45f ) high = y, cloth = m.colors()[t * 4 + 2] > m.colors()[t * 4] + 60;
                        }
                        if ( high < 0.0f ) continue;
                        ( cloth ? covered : bare ) += 1;
                    }
                std::printf( "      skirt cross: cloth on top at %d points, something else at %d\n", covered, bare );
                over = over && covered > 30 && bare == 0;
            }
            check( over, "a sitting person's skirt follows the thighs" );
        }
        {   // The new loads and looks stay light.
            size_t worst = 0, sum = 0, n = 0;
            for ( CarryE load : { CarryE::CAMERA, CarryE::TOOL, CarryE::PRAM, CarryE::DOG } )
                for ( HairE style : { HairE::AFRO, HairE::BRAIDS, HairE::DREADS, HairE::PLAITS } )
                {
                    LookContext ctx;
                    Look        look = pickLook( ctx, hash64( 99 + n ) );
                    look.m_carry = load;
                    look.m_style = style;
                    look.m_beard = BeardE::FULL;
                    look.m_glasses = GlassesE::GLASSES;
                    look.m_head = HeadE::HARDHAT;
                    MeshBuilder nr, baked;
                    buildFigure( look, nr, FigureDetailE::NEAR );
                    buildFigure( look, baked, FigureDetailE::BAKED );
                    worst = std::max( worst, nr.triangleCount() );
                    sum += baked.triangleCount(), ++n;
                }
            std::printf( "      with the heaviest loads and hair: up close max %zu, baked mean %zu\n", worst, sum / n );
            // (Round bodies, hands and heads: more triangles than the faceted figures had.)
            check( worst <= 6500 && sum / n <= 2200, "the new loads and hair stay within bounds" );
        }
        {   // Every country of the tour dresses its own people: at least one outfit line for it or for one of its regions.
            std::set<std::string> own, missing;
            for ( const std::string &line : dataLines( dataText( "people.txt" ) ) )
            {
                if ( line.rfind( "outfit ", 0 ) != 0 ) continue;
                std::string kind;
                for ( std::string word : splitLine( splitLine( line.substr( 7 ), '|' )[0], ',' ) )
                {
                    const size_t colon = word.find( ':' );
                    if ( colon != std::string::npos ) kind = word.substr( 0, colon ), word = word.substr( colon + 1 );
                    if ( kind == "country" || kind == "region" ) own.insert( word.substr( 0, word.find( '/' ) ) );
                }
            }
            for ( int b = 0; b < biomeCount(); ++b )
            {
                const char *country = biomeDef( static_cast<BiomeE>( b ) ).m_country;
                if ( country && std::strcmp( country, "-" ) != 0 && !own.count( country ) ) missing.insert( country );
            }
            for ( const std::string &country : missing ) std::printf( "      no clothes of its own: %s\n", country.c_str() );
            check( missing.empty() && own.size() > 180, "every country of the tour has outfit lines of its own" );
        }
        bool everyday = true;
        for ( int f = 0; f < static_cast<int>( FleetE::COUNT ); ++f ) everyday = everyday && peopleEveryday( static_cast<FleetE>( f ) ) > 0;
        check( everyday, "every region of the world has everyday clothes" );
        // Who wears what, where: counted over 600 people.
        auto wearing = [&]( FleetE fleet, const char *country, const char *region, bool winter, auto pred )
        {
            LookContext ctx;
            ctx.m_fleet = fleet;
            ctx.m_country = country;
            ctx.m_region = region;
            ctx.m_winter = winter;
            int n = 0;
            for ( uint64_t i = 0; i < 600; ++i ) n += pred( pickLook( ctx, hash64( i + 1000 ) ) ) ? 1 : 0;
            return n;
        };
        const int dirndl = wearing( FleetE::EUROPE, "GERMANY", "BAVARIA", false, []( const Look &l ) { return l.m_full == FullE::DIRNDL; } );
        const int dirndlElsewhere =
            wearing( FleetE::EUROPE, "GERMANY", nullptr, false, []( const Look &l ) { return l.m_full == FullE::DIRNDL; } );
        const int hose = wearing( FleetE::EUROPE, "GERMANY", "BAVARIA", false,
                                  []( const Look &l ) { return l.m_bottom == BottomE::SHORTS && ( l.m_extras & ExtraBraces ); } );
        const int kimono = wearing( FleetE::EAST_ASIA, "JAPAN", nullptr, false, []( const Look &l ) { return l.m_full == FullE::KIMONO; } );
        const int sari = wearing( FleetE::SOUTH_ASIA, "INDIA", nullptr, false, []( const Look &l ) { return l.m_full == FullE::SARI; } );
        const int shuka = wearing( FleetE::AFRICA, "KENYA", "NAROK", false, []( const Look &l ) { return l.m_full == FullE::SHUKA; } );
        const int shukaKenya = wearing( FleetE::AFRICA, "KENYA", nullptr, false, []( const Look &l ) { return l.m_full == FullE::SHUKA; } );
        const int ushanka = wearing( FleetE::EASTERN, "RUSSIA", nullptr, true, []( const Look &l ) { return l.m_head == HeadE::USHANKA; } );
        const int monks = wearing( FleetE::SOUTHEAST_ASIA, "THAILAND", nullptr, false, []( const Look &l ) { return l.m_full == FullE::MONK; } );
        const int cowboys = wearing( FleetE::NORTH_AMERICA, "USA", "TEXAS", false, []( const Look &l ) { return l.m_head == HeadE::COWBOY; } );
        const int cowboysNY = wearing( FleetE::NORTH_AMERICA, "USA", "NEW YORK", false, []( const Look &l ) { return l.m_head == HeadE::COWBOY; } );
        std::printf( "      of 600: dirndl %d (%d elsewhere in Germany), lederhosen %d, kimono %d, sari %d, shuka %d (%d in Kenya), ushanka %d, monks %d, cowboy hats %d (%d in New York)\n",
                     dirndl, dirndlElsewhere, hose, kimono, sari, shuka, shukaKenya, ushanka, monks, cowboys, cowboysNY );
        check( dirndl > 15 && dirndlElsewhere == 0 && hose > 10 && kimono > 12 && sari > 60 && shuka > 150 && shukaKenya < 40 &&
                   ushanka > 100 && monks > 3 && cowboys > 120 && cowboysNY == 0,
               "dress by country and region: Bavaria, Japan, India, the Maasai, a Russian winter, Thailand, Texas" );
        {   // A place that has lines of its own dresses its people by them, and nobody else's.
            check( peopleLineErrors( "outfit place:KYOTO | everyday | 1 | any | shirt trousers | - | - | top=FFFFFF bottom=000000" ) == 0 &&
                       peopleLineErrors( "outfit place:NOWHERE_AT_ALL | everyday | 1 | any | shirt trousers | - | - | top=FFFFFF bottom=000000" ) == 1,
                   "data/people.txt: a line may name a place, but only one there is" );
            int                      dressed = 0;
            std::vector<std::string> alike;
            for ( int b = 0; b < biomeCount(); ++b )
            {
                const BiomeDef &d = biomeDef( static_cast<BiomeE>( b ) );
                if ( peopleRank( d.m_country, d.m_region, d.m_is.m_key ) != 5 ) continue;
                ++dressed;
                std::set<int> here, around;
                for ( int winter = 0; winter < 2; ++winter )
                    for ( uint64_t i = 0; i < 400; ++i )
                    {
                        LookContext ctx;
                        ctx.m_country = d.m_country;
                        ctx.m_region = d.m_region;
                        ctx.m_fleet = countryInfo( d.m_country ).m_fleet;
                        ctx.m_winter = winter > 0;
                        around.insert( pickLook( ctx, hash64( i + 5000 ) ).m_outfit );
                        ctx.m_place = d.m_is.m_key;
                        here.insert( pickLook( ctx, hash64( i + 5000 ) ).m_outfit );
                    }
                if ( std::includes( around.begin(), around.end(), here.begin(), here.end() ) )
                    alike.push_back( biomeKey( static_cast<BiomeE>( b ) ) );
            }
            for ( const std::string &key : alike ) std::printf( "      its own clothes are never worn: %s\n", key.c_str() );
            std::printf( "      %d places dress their people by lines of their own\n", dressed );
            check( dressed > 0 && alike.empty(), "a place with clothes of its own shows them, its neighbours do not" );
        }
        {   // The people of each land: skin, hair and what is plausible on its streets.
            auto bright = []( Color c ) { return ( 30 * c.r + 59 * c.g + 11 * c.b ) / 100; };
            auto fair = [bright]( const Look &l ) { return !l.m_old && bright( l.m_hair ) > 90; };
            auto dark = [bright]( const Look &l ) { return bright( l.m_skin ) < 110; };
            int  fairWrong = 0, fairDark = 0;
            std::set<std::string> toured;
            for ( int b = 0; b < biomeCount(); ++b )
                if ( biomeDef( static_cast<BiomeE>( b ) ).m_country ) toured.insert( biomeDef( static_cast<BiomeE>( b ) ).m_country );
            for ( const std::string &name : toured )
            {
                const char *country = name.c_str();
                const FleetE fleet = countryInfo( country ).m_fleet;
                const bool   black = fleet == FleetE::EAST_ASIA || fleet == FleetE::SOUTH_ASIA || fleet == FleetE::SOUTHEAST_ASIA ||
                                     fleet == FleetE::AFRICA || std::strcmp( country, "MONGOLIA" ) == 0;
                // South Africa is mixed: its white minority's hair is in its list.
                if ( black && std::strcmp( country, "SOUTH AFRICA" ) != 0 )
                {
                    const int n = wearing( fleet, country, nullptr, false, fair );
                    if ( n ) std::printf( "      fair hair: %d in %s\n", n, country );
                    fairWrong += n;
                }
                fairDark += wearing( fleet, country, nullptr, false,
                                     [&]( const Look &l ) { return fair( l ) && bright( l.m_skin ) < 150; } );
            }
            const int sweden = wearing( FleetE::EUROPE, "SWEDEN", nullptr, false, fair );
            const int haiti = wearing( FleetE::LATIN, "HAITI", nullptr, false, dark );
            const int argentina = wearing( FleetE::LATIN, "ARGENTINA", nullptr, false, dark );
            auto inSari = []( const Look &l ) { return l.m_full == FullE::SARI; };
            auto conical = []( const Look &l ) { return l.m_head == HeadE::CONICAL; };
            auto fur = []( const Look &l ) { return l.m_head == HeadE::USHANKA; };
            auto robe = []( const Look &l ) { return !l.m_female && l.m_full == FullE::ROBE; };
            auto scarf = []( const Look &l ) { return l.m_female && l.m_head == HeadE::HEADSCARF; };
            const int saris = wearing( FleetE::SOUTH_ASIA, "PAKISTAN", nullptr, false, inSari ) +
                              wearing( FleetE::SOUTH_ASIA, "BHUTAN", nullptr, false, inSari );
            const int hatsVietnam = wearing( FleetE::SOUTHEAST_ASIA, "VIETNAM", nullptr, false, conical );
            const int hatsThailand = wearing( FleetE::SOUTHEAST_ASIA, "THAILAND", nullptr, false, conical );
            const int furRomania = wearing( FleetE::EASTERN, "ROMANIA", nullptr, true, fur );
            const int robesTunis = wearing( FleetE::ARABIA, "TUNISIA", nullptr, false, robe );
            const int robesRiyadh = wearing( FleetE::ARABIA, "SAUDI ARABIA", nullptr, false, robe );
            const int scarvesLebanon = wearing( FleetE::ARABIA, "LEBANON", nullptr, false, scarf );
            const int scarvesIndonesia = wearing( FleetE::SOUTHEAST_ASIA, "INDONESIA", nullptr, false, scarf );
            std::printf( "      of 600: fair %d in Sweden, dark skin %d in Haiti and %d in Argentina, saris %d, pointed hats %d/%d, "
                         "fur %d, robes %d/%d, scarves %d/%d\n",
                         sweden, haiti, argentina, saris, hatsVietnam, hatsThailand, furRomania, robesTunis, robesRiyadh,
                         scarvesLebanon, scarvesIndonesia );
            check( fairWrong == 0 && fairDark == 0 && sweden > 200 && haiti > 400 && argentina < 40,
                   "skin and hair are those of the land, no fair hair where there is none" );
            check( saris == 0 && hatsVietnam > 60 && hatsThailand < 30 && furRomania == 0 && robesTunis < 30 && robesRiyadh > 150 &&
                       scarvesLebanon < 120 && scarvesIndonesia > 120,
                   "everyday dress fits the country: saris, pointed hats, fur caps, robes, head scarves" );
        }
        {   // The rounded shapes: smoothed corners stay on their faces' side, and the models stay within their budgets.
            MeshBuilder cube;
            cube.box( Vector3{ 0, 0, 0 }, Vector3{ 1, 1, 1 }, Color{ 255, 255, 255, 255 } );
            const size_t count = cube.triangleCount();
            cube.smoothNormals( 0, 95.0f );
            MeshBuilder round;
            round.roundBox( Vector3{ 0, 0, 0 }, Vector3{ 1, 1, 1 }, 0.2f, Color{ 255, 255, 255, 255 }, {}, 2 );
            round.ball( Vector3{ 3, 0, 0 }, Vector3{ 1, 2, 1 }, Color{ 255, 255, 255, 255 }, 1 );
            round.limb( Vector3{ 6, 0, 0 }, Vector3{ 6, 2, 0 }, 0.5f, 0.3f, 8, Color{ 255, 255, 255, 255 } );
            const Vector3 e = round.extent();
            check( cube.triangleCount() == count && std::abs( e.y - 2.3f ) < 0.01f && e.x < 6.51f,
                   "rounding adds no triangle, and the rounded shapes keep their sizes" );

            // What the card gets is shared, and every corner of every triangle is still what it was.
            const MeshBuilder::Weld share = round.welded();
            const auto             &pos = round.positions(), &nrm = round.normals(), &uv = round.materials(), &uv2 = round.seconds();
            const auto             &col = round.colors();
            bool                    same = share.m_index.size() == round.vertexCount() && !share.m_from.empty() &&
                                           share.m_from.size() * 2 < round.vertexCount();
            for ( size_t v = 0; same && v < round.vertexCount(); ++v )
            {
                const size_t u = share.m_from[share.m_index[v]];
                for ( size_t k = 0; k < 3; ++k )
                    same = same && pos[u * 3 + k] == pos[v * 3 + k] && std::abs( nrm[u * 3 + k] - nrm[v * 3 + k] ) < 0.009f;
                for ( size_t k = 0; k < 4; ++k ) same = same && col[u * 4 + k] == col[v * 4 + k];
                for ( size_t k = 0; k < 2; ++k ) same = same && uv[u * 2 + k] == uv[v * 2 + k] && uv2[u * 2 + k] == uv2[v * 2 + k];
            }
            check( same, "shared vertices: a smooth body goes up with less than half, every corner as it was" );

            struct Group
            {
                const char *m_name;
                size_t      m_budget, m_min = SIZE_MAX, m_max = 0, m_sum = 0, m_n = 0;
                void add( size_t t ) { m_min = std::min( m_min, t ), m_max = std::max( m_max, t ), m_sum += t, ++m_n; }
            };
            Group groups[] = { { "player's cars", 8000 }, { "cars up close", 3700 }, { "cars parked", 2800 },
                               { "cars from afar", 700 },  { "lorries and buses", 9000 }, { "lorries from afar", 1900 },
                               { "other vehicles", 5000 }, { "other from afar", 800 },    { "figures up close", 5800 },
                               { "figures baked", 2100 },  { "figures from afar", 340 },  { "figures middle", 900 } };
            bool wheels = true;
            for ( int car = 0; car < CarCount; ++car )
            {
                MeshBuilder p, nr, far;
                buildCar( p, playerShape( car ), keyA( 1.0f ), CarDetailE::PLAYER );
                buildCar( nr, playerShape( car ), keyA( 1.0f ) );
                buildCar( far, playerShape( car ), keyA( 1.0f ), CarDetailE::FAR );
                groups[0].add( p.triangleCount() ), groups[1].add( nr.triangleCount() ), groups[3].add( far.triangleCount() );
                wheels = wheels && p.tagWheels() == 4 && nr.tagWheels() == 4 && far.tagWheels() == 4;
            }
            for ( const CarShape &shape : { hatchShape(), saloonShape(), vanShape(), beetleShape() } )
            {
                MeshBuilder nr, parked, far;
                buildCar( nr, shape, keyA( 1.0f ) );
                buildCar( parked, shape, keyA( 1.0f ), CarDetailE::PARKED );
                buildCar( far, shape, keyA( 1.0f ), CarDetailE::FAR );
                groups[1].add( nr.triangleCount() ), groups[2].add( parked.triangleCount() ), groups[3].add( far.triangleCount() );
                wheels = wheels && nr.tagWheels() == 4 && far.tagWheels() == 4;
            }
            for ( int b = 0; b < static_cast<int>( BodyE::COUNT ); ++b )
            {   // the regions' parked cars
                MeshBuilder parked;
                buildEveryday( parked, static_cast<BodyE>( b ), CarDetailE::PARKED );
                groups[2].add( parked.triangleCount() );
                std::printf( "      parked %-10s %4zu\n", bodyName( static_cast<BodyE>( b ) ), parked.triangleCount() );
            }
            for ( bool second : { false, true } )
                for ( const VehicleSpec &v : regionalVehicles( second ) )
                {
                    MeshBuilder nr, far;
                    v.m_build( nr, CarDetailE::NEAR );
                    v.m_build( far, CarDetailE::FAR );
                    const bool big = v.m_truck || v.m_length > 5.6f;
                    groups[big ? 4 : 6].add( nr.triangleCount() ), groups[big ? 5 : 7].add( far.triangleCount() );
                    const int found = nr.tagWheels();
                    std::printf( "      %-16s near %5zu  far %5zu  wheels %d\n", v.m_name, nr.triangleCount(), far.triangleCount(),
                                 found );
                    wheels = wheels && found >= 3;
                }
            for ( int f = 0; f < static_cast<int>( FleetE::COUNT ); ++f )
                for ( uint64_t i = 0; i < 40; ++i )
                {
                    LookContext ctx;
                    ctx.m_fleet = static_cast<FleetE>( f );
                    ctx.m_rain = i % 4 == 0;
                    ctx.m_winter = i % 5 == 0;
                    const Look look = pickLook( ctx, hash64( i * 77 + static_cast<uint64_t>( f ) ) );
                    for ( int d = 0; d < 4; ++d )
                    {
                        MeshBuilder mb;
                        buildFigure( look, mb, static_cast<FigureDetailE>( d ) );
                        groups[8 + d].add( mb.triangleCount() );
                    }
                }
            // (Those beside the road are round like what drives; farther out they stay light.)
            check( groups[9].m_sum / std::max<size_t>( 1, groups[9].m_n ) <= 1600 &&
                       groups[11].m_sum / std::max<size_t>( 1, groups[11].m_n ) <= 620,
                   "figures built into the scenery average at most 1600 triangles, 620 away from the road" );
            bool within = true;
            for ( const Group &g : groups )
            {
                std::printf( "      %-18s triangles min %5zu  mean %5zu  max %5zu  (budget %zu)\n", g.m_name, g.m_min,
                             g.m_sum / std::max<size_t>( 1, g.m_n ), g.m_max, g.m_budget );
                within = within && g.m_max <= g.m_budget;
            }
            check( within, "every vehicle and figure stays within its triangle budget" );
            check( wheels, "every vehicle's wheels are found and turn" );
        }
        {   // Sound surfaces and signals: no normal of length zero, no gloss on the edge the shader tells road by, and
            // every light the renderer puts on a vehicle sits just outside its surface.
            struct Car
            {
                std::string m_name;
                MeshBuilder m_mesh;
                float       m_length, m_width, m_height;   ///< the height of its brake lights and indicators
                bool        m_player;
            };
            std::vector<Car> cars;
            auto             put = [&]( const std::string &name, float length, float width, float height, bool player )
            {
                cars.push_back( { name, MeshBuilder{}, length, width, height, player } );
                return &cars.back().m_mesh;
            };
            cars.reserve( 80 );
            for ( int car = 0; car < CarCount; ++car )
                buildCar( *put( "player " + std::to_string( car ), carSpec( car ).m_length, carSpec( car ).m_width,
                                0.65f, true ),
                          playerShape( car ), keyA( 1.0f ), CarDetailE::PLAYER );
            buildCar( *put( "hatchback", 3.9f, 1.76f, 0.7f, false ), hatchShape(), keyA( 1.0f ) );
            buildCar( *put( "saloon", 4.6f, 1.76f, 0.7f, false ), saloonShape(), keyA( 1.0f ) );
            buildCar( *put( "van", 4.9f, 1.9f, 0.7f, false ), vanShape(), keyA( 1.0f ) );
            buildSemi( *put( "semi", 10.0f, 2.5f, 1.05f, false ), GRAY, GRAY, CarDetailE::NEAR );
            for ( bool second : { false, true } )
                for ( const VehicleSpec &v : regionalVehicles( second ) )
                    v.m_build( *put( v.m_name, v.m_length, v.m_width, v.m_truck ? 1.05f : 0.7f, false ),
                               CarDetailE::NEAR );
            for ( int v = 0; v < 3; ++v )
                buildScooter( *put( "scooter", 1.9f, 0.8f, 0.7f, false ), RED, CarDetailE::NEAR, v );

            // Its lamps, its plates and what it hits lie at half its length before and behind its origin: there it must end.
            // (The forms from afar carry no lamps that
            // would reach there by themselves; data shapes are centred by buildDriven().)
            std::string outside;
            const auto  ends = [&]( const std::string &name, const MeshBuilder &mesh, float length )
            {
                Vector3 lo{}, hi{};
                if ( !mesh.bounds( lo, hi ) ) return;
                const float front = hi.z - 0.5f * length, back = -lo.z - 0.5f * length;
                if ( std::max( std::abs( front ), std::abs( back ) ) > 0.45f )
                    outside += name + " (" + std::to_string( front ) + ", " + std::to_string( back ) + ") ";
            };
            for ( bool second : { false, true } )
                for ( const VehicleSpec &v : regionalVehicles( second ) )
                {
                    MeshBuilder far;
                    v.m_build( far, CarDetailE::FAR );
                    ends( v.m_name, far, v.m_length );
                }
            if ( !outside.empty() ) std::printf( "      not as long as they say: %s\n", outside.c_str() );
            check( outside.empty(), "every vehicle of the traffic lies in the middle of its length" );

            auto sound = []( const MeshBuilder &m, size_t &zero, size_t &edge )
            {
                const std::vector<float> &n = m.normals(), &mat = m.materials();
                for ( size_t i = 0; i + 2 < n.size(); i += 3 )
                {
                    const float len = n[i] * n[i] + n[i + 1] * n[i + 1] + n[i + 2] * n[i + 2];
                    if ( !( len > 0.98f && len < 1.02f ) ) ++zero;
                }
                for ( size_t i = 1; i < mat.size(); i += 2 )
                    if ( std::abs( mat[i] - 0.1f ) < 0.005f || std::abs( mat[i] - 0.35f ) < 0.005f ) ++edge;
            };
            // The distance to the nearest triangle, and whether anything lies further out along z.
            auto probe = []( const MeshBuilder &m, Vector3 at, float &near, bool &inside )
            {
                const std::vector<float> &v = m.positions();
                near = 1e9f;
                inside = false;
                const Ray ray{ at, { 0.0f, 0.0f, at.z < 0.0f ? -1.0f : 1.0f } };
                for ( size_t t = 0; t + 8 < v.size(); t += 9 )
                {
                    const Vector3 a{ v[t], v[t + 1], v[t + 2] }, b{ v[t + 3], v[t + 4], v[t + 5] },
                        c{ v[t + 6], v[t + 7], v[t + 8] };
                    if ( std::min( { a.z, b.z, c.z } ) > at.z + 0.2f || std::max( { a.z, b.z, c.z } ) < at.z - 0.2f )
                        continue;
                    if ( GetRayCollisionTriangle( ray, a, b, c ).hit ) inside = true;
                    // Sampled over the triangle: fine enough for a tolerance of centimetres.
                    const int steps = 1 + static_cast<int>( std::max( { Vector3Distance( a, b ), Vector3Distance( b, c ),
                                                                        Vector3Distance( c, a ) } ) /
                                                            0.015f );
                    for ( int i = 0; i <= steps; ++i )
                        for ( int j = 0; j + i <= steps; ++j )
                        {
                            const float   u = static_cast<float>( i ) / steps, w = static_cast<float>( j ) / steps;
                            const Vector3 q = Vector3Add(
                                a, Vector3Add( Vector3Scale( Vector3Subtract( b, a ), u ),
                                               Vector3Scale( Vector3Subtract( c, a ), w ) ) );
                            near = std::min( near, Vector3Distance( q, at ) );
                        }
                }
            };
            size_t zero = 0, edge = 0, checked = 0;
            int    off = 0;
            for ( const Car &car : cars )
            {
                sound( car.m_mesh, zero, edge );
                std::vector<std::pair<const char *, Vector3>> points;
                const float l = car.m_length * 0.5f, w = car.m_width;
                const bool  two = car.m_width < 1.0f;
                if ( two )
                    for ( float side : { -1.0f, 1.0f } )
                    {   // A scooter's lamps are where its model says (a little off them, so as not to start inside).
                        points.push_back( { "scooter tail", Vector3Add( ScooterTailLamp, { 0, 0, -0.01f } ) } );
                        points.push_back( { "scooter turn back", { side * ScooterTurnRear.x, ScooterTurnRear.y,
                                                                   ScooterTurnRear.z - 0.04f } } );
                        points.push_back( { "scooter turn front", { side * ScooterTurnFront.x, ScooterTurnFront.y,
                                                                    ScooterTurnFront.z + 0.04f } } );
                        points.push_back( { "scooter head", Vector3Add( ScooterHeadLamp, { 0, 0, 0.025f } ) } );
                    }
                for ( float side : { -1.0f, 1.0f } )
                {
                    if ( two ) break;
                    points.push_back( { "brake", { side * w * 0.32f, car.m_height, -l - 0.02f } } );
                    if ( car.m_player )
                        points.push_back( { "exhaust", { side * 0.4f, 0.35f, -l - 0.1f } } );
                    else
                    {
                        points.push_back( { "indicator back", { side * w * 0.44f, car.m_height, -l - 0.02f } } );
                        points.push_back( { "indicator front", { side * w * 0.44f, car.m_height, l + 0.02f } } );
                        points.push_back( { "headlight", { side * w * 0.34f, car.m_height - 0.05f, l + 0.03f } } );
                    }
                }
                points.push_back( { "plate back", { 0.0f, car.m_player ? 0.42f : 0.5f, -l - 0.02f } } );
                if ( !two && !car.m_player ) points.push_back( { "plate front", { 0.0f, 0.42f, l + 0.02f } } );
                for ( const auto &[what, at] : points )
                {
                    float near = 0.0f;
                    bool  inside = false;
                    probe( car.m_mesh, at, near, inside );
                    ++checked;
                    if ( near > 0.06f || inside )
                    {
                        ++off;
                        std::printf( "      off: %-16s %-15s x %5.2f  %s %.3f\n", car.m_name.c_str(), what, at.x,
                                     inside ? "inside" : "away", near );
                    }
                }
            }
            size_t police = 0;
            int    loose = 0;
            for ( const DataShape &shape : dataShapes() )
            {
                if ( shape.m_name.rfind( "POLICE_CAR", 0 ) != 0 && shape.m_name.rfind( "AMBULANCE", 0 ) != 0 &&
                     shape.m_name.rfind( "FIRE_ENGINE", 0 ) != 0 && shape.m_name.find( "TAXI" ) == std::string::npos )
                    continue;
                MeshBuilder m;
                buildDataShape( m, shape, nullptr, true );
                sound( m, zero, edge );
                Vector3 light{};
                auto    lamp = []( Color c ) { return ( c.r == 232 && c.g == 42 ) || ( c.r == 42 && c.g == 90 && c.b == 232 ); };
                if ( shape.m_name.rfind( "POLICE_CAR", 0 ) != 0 || !m.centreOf( lamp, light ) ) continue;
                ++police;
                float near = 0.0f;
                bool  inside = false;
                probe( m, { 0.0f, light.y, light.z }, near, inside );
                if ( near > 0.06f ) ++loose, std::printf( "      light bar off: %s %.3f\n", shape.m_name.c_str(), near );
            }
            for ( int v = 0; v < 3; ++v )
            {
                MeshBuilder near, far;
                buildScooter( near, RED, CarDetailE::NEAR );
                buildScooter( far, RED, CarDetailE::FAR );
                if ( v == 0 ) std::printf( "      scooter alone: near %zu  far %zu\n", near.triangleCount(), far.triangleCount() );
                check( near.triangleCount() <= 1800 && far.triangleCount() <= 400, "a scooter stays within its budget" );
            }
            std::printf( "      %zu vehicles, %zu signal points (%d off), %zu police light bars\n", cars.size(), checked,
                         off, police );
            check( zero == 0, "no vehicle normal is broken" );
            check( edge == 0, "no vehicle surface has a gloss on the edge of the road's" );
            check( off == 0, "brake lights, indicators, headlights, plates and exhausts sit just outside the bodies" );
            check( police > 20 && loose == 0, "every police light bar sits on its roof" );
        }
        {   // Completeness: every data shape that looks like a vehicle (wheels standing on the ground across it, or a
            // long pane of glass on a low body) is built with one of the words for real bodies. What stays boxes is
            // listed here, each with why.
            const std::pair<const char *, const char *> exceptions[] = {
                { "PADDLE_STEAMER", "a boat: its round things are the paddle wheels" },
                { "FERRIS_WHEEL", "a fairground ride" },
                { "WHALE_SKELETON", "bones" },
                { "CURITIBA_GREENHOUSE", "a glass house" },
                { "SEA_STATION", "a building in the sea" },
                { "WATER_MILL", "a water wheel" },
                { "MURCIAN_NORIA", "a water wheel" },
                { "WOODEN_WATERWHEELS", "water wheels" },
                { "PERSIAN_WHEEL", "a well's water wheel" },
                { "FISH_WHEEL", "a fishing wheel in a river" },
                { "SHERRY_BODEGA", "a building with casks" },
                { "SAKE_BREWERY", "a building" },
                { "MOON_GATE_WALL", "a round gate in a wall" },
                { "MEZCAL_PALENQUE", "a distillery with its millstone" },
                { "YAP_STONE_MONEY", "stone discs" },
                { "RAI_STONES", "stone discs" },
                { "GHOST_TOWN_SALOON", "a building" },
                { "CROP_DUSTER", "an aircraft" },
                { "BUSH_AIRSTRIP", "an aircraft on a strip" },
                { "NORIA_WHEEL", "a water wheel" },
                { "SCHOOL_WALKERS", "a child's hoop" },
                { "LOG_DECK", "stacked logs" },
                { "MARSH_MUDHIF", "a reed house" },
                { "ROUNDABOUT_ART", "a sculpture of cable drums" },
                { "FUNFAIR", "fairground rides" },
                { "LITTER_OLD_TYRES", "old tyres lying about" },
            };
            size_t real = 0, loose = 0, excused = 0;
            for ( const DataShape &shape : dataShapes() )
            {
                if ( shape.m_name.rfind( "TRAIN_", 0 ) == 0 ) continue; // Rolling stock on rails has no car body.
                if ( shape.m_name.rfind( "SOUVENIR_", 0 ) == 0 ) continue; // Toys on a shelf, not vehicles.
                bool wheels = false, pane = false, body = false, word = false;
                for ( std::string_view text : shape.m_lines )
                {
                    const std::string line( text );
                    const std::vector<std::string> w = splitLine( line, ' ' );
                    if ( w.empty() ) continue;
                    auto f = [&]( size_t i ) { return i < w.size() ? std::strtof( w[i].c_str(), nullptr ) : 0.0f; };
                    for ( const char *known : { "car", "carbody", "cabfront", "busbody", "bonnet", "scooter", "motorbike",
                                                "bicycle", "wheel", "tyre", "hull", "trainnose" } )
                        word = word || w[0] == known;
                    // A rod across the shape, lying on the ground on its own radius: a wheel.
                    if ( w[0] == "tube" && w.size() > 8 )
                        wheels = wheels || ( std::abs( f( 1 ) - f( 4 ) ) > 0.02f && std::abs( f( 2 ) - f( 5 ) ) < 0.02f &&
                                             std::abs( f( 3 ) - f( 6 ) ) < 0.02f && f( 7 ) >= 0.2f && f( 7 ) <= 1.3f &&
                                             f( 2 ) <= f( 7 ) * 1.35f );
                    if ( w[0] == "hoop" && w.size() > 7 ) wheels = wheels || ( f( 4 ) >= 0.22f && f( 2 ) <= f( 4 ) * 1.35f );
                    if ( w[0] == "box" && w.size() > 7 && std::abs( f( 1 ) ) < 0.1f )
                    {
                        const bool wide = f( 4 ) >= 0.6f && f( 4 ) <= 1.35f && f( 6 ) >= 0.6f && f( 6 ) <= 6.0f;
                        if ( w.back() == "glass" )
                            pane = pane || ( wide && f( 2 ) > 0.8f && f( 2 ) < 2.3f );
                        else
                            body = body || ( wide && f( 2 ) - f( 5 ) > 0.15f && f( 2 ) - f( 5 ) < 0.7f );
                    }
                }
                if ( word ) ++real;
                if ( word || !( wheels || ( pane && body ) ) ) continue;
                bool why = false;
                for ( const auto &[name, reason] : exceptions ) why = why || ( shape.m_name == name && *reason );
                if ( why )
                    ++excused;
                else
                    ++loose, std::printf( "      stacked boxes: %s\n", shape.m_name.c_str() );
            }
            std::printf( "      %zu data shapes with real bodies, %zu excused, %zu loose\n", real, excused, loose );
            check( loose == 0, "no vehicle of the data files is left as stacked boxes" );
        }
        // Whether nothing of the mesh lies on a ray from a point for a length. Both sides of a triangle are lit, so
        // what can be seen is decided by what lies before it, not by its winding.
        auto freeRay = []( const std::vector<float> &p, Vector3 from, Vector3 dir, float length )
        {
            for ( size_t u = 0; u + 2 < p.size() / 3; u += 3 )
            {
                const Vector3 q{ p[3 * u], p[3 * u + 1], p[3 * u + 2] };
                const Vector3 e1 = Vector3Subtract( { p[3 * u + 3], p[3 * u + 4], p[3 * u + 5] }, q ),
                              e2 = Vector3Subtract( { p[3 * u + 6], p[3 * u + 7], p[3 * u + 8] }, q ),
                              h = Vector3CrossProduct( dir, e2 ), o = Vector3Subtract( from, q );
                const float det = Vector3DotProduct( e1, h );
                if ( std::abs( det ) < 1e-7f ) continue;
                const float   a1 = Vector3DotProduct( o, h ) / det;
                const Vector3 cross = Vector3CrossProduct( o, e1 );
                const float   a2 = Vector3DotProduct( dir, cross ) / det, t = Vector3DotProduct( e2, cross ) / det;
                if ( a1 >= 0.0f && a2 >= 0.0f && a1 + a2 <= 1.0f && t > 0.0f && t < length ) return false;
            }
            return true;
        };
        {   // Vehicle fronts and rears: every rounded lorry, bus and van has glass in front and lamps at both ends.
            const std::pair<const char *, const char *> undriven[] = {
                { "CHURRO_STAND", "a stand" },
                { "STREET_FOOD_CART", "pushed by hand" },
                { "HOT_DOG_CART", "pushed by hand" },
                { "GELATO_CART", "pushed by hand" },
                { "ROAD_SWEEPERS", "a sweeper's hand cart" },
                { "AMISH_BUGGY", "drawn by a horse" },
                { "FIAKER_CARRIAGE", "drawn by horses" },
                { "CALESA", "drawn by a horse" },
                { "POUSSE_POUSSE", "pulled by a man" },
                { "ALUMINIUM_TRAILER", "a caravan" },
                { "CAMPSITE", "a parked caravan" },
                { "SHEPHERD_HUT_WAGON", "a hut on wheels" },
                { "ROADSIDE_KAFE_WAGON", "a wagon that stands for good" },
                { "PIE_CART", "a stall on wheels" },
                { "COG_RAILWAY_CAR", "on rails" },
                { "SIDECAR_MOTORBIKE", "the body is the sidecar, the motorbike carries the lamps" },
                { "PHILIPPINE_TRICYCLE", "the body is the sidecar, the motorbike carries the lamps" },
                { "MOTOTAXI", "the body is the rear seat, the motorbike carries the lamps" },
                { "STORKS_FORAGING", "the body is a farm cart standing in a field" },
                { "TAR_KETTLE_CREW", "the body is the tar kettle on its cart" },
                { "CAR_TRAIN", "on rails" },
                { "MOUNTAIN_TOY_TRAIN", "on rails" },
                { "SUGAR_TRAIN", "on rails" },
                { "STEAM_TRAIN", "on rails" },
                { "ELECTRIC_RAILWAY_TRAIN", "on rails" },
                { "DRIVE_KEKE", "three wheels, one headlamp in the middle" },
                { "DRIVE_COCO_TAXI", "three wheels, one headlamp in the middle" },
                { "DRIVE_E_TRICYCLE", "three wheels, one headlamp in the middle" },
                { "DRIVE_FARM_TRICYCLE", "three wheels, one headlamp in the middle" },
                { "DRIVE_SIDECAR", "the body is the sidecar, the motorbike carries the lamps" },
                { "DRIVE_MOTOTAXI", "the body is the rear seat, the motorbike carries the lamp" },
            };
            // These are open in front: lamps, no windscreen.
            const std::pair<const char *, const char *> open[] = {
                { "ELECTRIC_TRICYCLE", "open" },  { "COCO_TAXI", "open" },        { "KEKE_TRICYCLE", "open" },
                { "DUNE_BUGGY", "open" },         { "FARM_QUAD_BIKE", "open" },   { "STRADDLE_TRACTOR", "open" },
                { "LORRY_US_SEMI", "bonneted: the windscreen is behind the middle" },
                { "LORRY_US_BOX", "bonneted: the windscreen is behind the middle" },
                { "LORRY_US_LOGS", "bonneted: the windscreen is behind the middle" },
                { "LORRY_US_TANKER", "bonneted: the windscreen is behind the middle" },
                { "LORRY_AU_ROADTRAIN", "bonneted: the windscreen is behind the middle" },
                { "LORRY_ME_BONNET", "bonneted: the windscreen is behind the middle" },
                { "LORRY_AF_LOGS", "bonneted: the windscreen is behind the middle" },
                { "LORRY_EASTERN_SIX", "bonneted: the windscreen is behind the middle" },
                { "LORRY_LATIN_BANANAS", "bonneted: the windscreen is behind the middle" },
                { "LORRY_LATIN_CANE", "bonneted: the windscreen is behind the middle" },
                { "LORRY_ANDES", "bonneted: the windscreen is behind the middle" },
            };
            size_t seen = 0, blind = 0;
            for ( const DataShape &shape : dataShapes() )
            {
                if ( shape.m_name.rfind( "TRAIN", 0 ) == 0 ) continue;
                bool excused = false;
                for ( const auto &[name, reason] : undriven ) excused = excused || ( shape.m_name == name && *reason );
                if ( excused ) continue;
                // The body words' boxes, those that touch joined to one vehicle.
                struct Body
                {
                    float       m_x0, m_x1, m_z0, m_z1;
                    std::string m_colour;
                };
                std::vector<Body> bodies;
                for ( std::string_view text : shape.m_lines )
                {
                    const std::string line( text );
                    const std::vector<std::string> w = splitLine( line, ' ' );
                    if ( w.size() < 8 || ( w[0] != "busbody" && w[0] != "cabfront" && w[0] != "bonnet" ) ) continue;
                    auto f = [&]( size_t i ) { return std::strtof( w[i].c_str(), nullptr ); };
                    Body next{ f( 1 ) - f( 4 ), f( 1 ) + f( 4 ), f( 3 ) - f( 6 ), f( 3 ) + f( 6 ), w[7] };
                    for ( size_t i = 0; i < bodies.size(); )
                    {
                        const Body &o = bodies[i];
                        if ( o.m_x0 < next.m_x1 && next.m_x0 < o.m_x1 && o.m_z0 < next.m_z1 + 0.35f &&
                             next.m_z0 < o.m_z1 + 0.35f )
                        {
                            next = { std::min( o.m_x0, next.m_x0 ), std::max( o.m_x1, next.m_x1 ),
                                     std::min( o.m_z0, next.m_z0 ), std::max( o.m_z1, next.m_z1 ), next.m_colour };
                            bodies.erase( bodies.begin() + static_cast<std::ptrdiff_t>( i ) );
                            i = 0;
                        }
                        else
                            ++i;
                    }
                    bodies.push_back( next );
                }
                if ( bodies.empty() ) continue;
                MeshBuilder m;
                buildDataShape( m, shape, nullptr, true );
                const std::vector<float>         &p = m.positions();
                const std::vector<unsigned char> &c = m.colors();
                for ( const Body &body : bodies )
                {
                    ++seen;
                    const float cx = 0.5f * ( body.m_x0 + body.m_x1 );
                    const float middle = 0.5f * ( body.m_z0 + body.m_z1 );
                    const unsigned long hex = std::strtoul( body.m_colour.c_str(), nullptr, 16 );
                    const int rgb[3] = { static_cast<int>( hex >> 16 & 255 ), static_cast<int>( hex >> 8 & 255 ),
                                         static_cast<int>( hex & 255 ) };
                    bool        glass = false, head[2] = {}, tail[2] = {};
                    for ( const auto &[name, reason] : open ) glass = glass || ( shape.m_name == name && *reason );
                    for ( size_t v = 0; v + 2 < p.size() / 3; v += 3 )
                    {
                        const float x = ( p[3 * v] + p[3 * v + 3] + p[3 * v + 6] ) / 3.0f;
                        const float z = ( p[3 * v + 2] + p[3 * v + 5] + p[3 * v + 8] ) / 3.0f;
                        if ( x < body.m_x0 - 0.1f || x > body.m_x1 + 0.1f ) continue;
                        const int  r = c[4 * v], g = c[4 * v + 1], bl = c[4 * v + 2];
                        const int  side = x > cx ? 1 : 0;
                        const bool off = std::abs( x - cx ) > 0.15f;
                        const Vector3 a{ p[3 * v], p[3 * v + 1], p[3 * v + 2] };
                        const Vector3 n = Vector3Normalize( Vector3CrossProduct(
                            Vector3Subtract( { p[3 * v + 3], p[3 * v + 4], p[3 * v + 5] }, a ),
                            Vector3Subtract( { p[3 * v + 6], p[3 * v + 7], p[3 * v + 8] }, a ) ) );
                        const bool own = r == rgb[0] && g == rgb[1] && bl == rgb[2];
                        const float y = ( p[3 * v + 1] + p[3 * v + 4] + p[3 * v + 7] ) / 3.0f;
                        auto        seenFrom = [&]( float way )
                        { return freeRay( p, { x, y, z + way * 0.003f }, { 0.0f, 0.0f, way }, 0.6f ); };
                        const bool across = std::abs( n.z ) > 0.3f;
                        if ( !glass && r < 80 && g < 100 && bl < 130 && bl > r + 8 && across && z > middle )
                            glass = seenFrom( 1.0f );
                        if ( off && !own && !head[side] && r >= 240 && g >= 235 && bl >= 190 && bl <= 235 && across &&
                             z > middle )
                            head[side] = seenFrom( 1.0f );
                        if ( off && !own && !tail[side] && r > 180 && g < 70 && bl < 70 && std::abs( n.z ) > 0.7f &&
                             z < middle )
                            tail[side] = seenFrom( -1.0f );
                    }
                    if ( glass && head[0] && head[1] && tail[0] && tail[1] ) continue;
                    ++blind;
                    std::printf( "      blank: %s x %.2f z %.2f..%.2f%s%s%s\n", shape.m_name.c_str(), cx, body.m_z0,
                                 body.m_z1, glass ? "" : " glass", head[0] && head[1] ? "" : " head",
                                 tail[0] && tail[1] ? "" : " tail" );
                }
            }
            std::printf( "      %zu rounded lorries, buses and vans, %zu blank at an end\n", seen, blind );
            check( blind == 0, "every vehicle has a windscreen and lamps at both ends" );
        }
        {   // No flicker: on vehicles no two faces of different colour lie over each other closer than 5 mm, which the
            // depth buffer (near plane 1 m, 24 bits) keeps apart out to some 280 m.
            struct Face
            {
                Vector3 m_n;
                float   m_d;
                Vector3 m_p[3];
                unsigned m_colour;
            };
            // What is left, each with why. A police car's markings are laid onto the curved body a little above it; their
            // edges come closer than 5 mm where the body bends.
            const std::pair<const char *, const char *> close[] = {
                { "BAYOU_SHACK", "the shack's floor" },
                { "SURF_VAN", "a livery laid onto a curved tail" },
                { "YELLOW_POST_VAN", "a livery laid onto a curved tail" },
                { "SHERUT_MINIBUS", "a livery laid onto a curved tail" },
                { "COMBINE_HARVESTER", "the field it stands in" },
                { "KETTUVALLAM", "the ends of a house boat's boards" },
                { "DOLMUS", "a stripe's end at the rear face" },
                { "FILETEADO_BUS", "stripes crossing a wheel arch" },
                { "PAINTED_GOODS_TRUCK", "stripes crossing a wheel arch" },
                { "CAR_RAPIDE", "stripes crossing a wheel arch" },
                { "DIABLO_ROJO_BUS", "stripes crossing a wheel arch" },
                { "CARIBBEAN_MINIBUS", "stripes crossing a wheel arch" },
                { "ICE_CREAM_VAN", "stripes crossing a wheel arch" },
                { "MUSIC_GARBAGE_TRUCK", "stripes crossing a wheel arch" },
                { "ANGKOT", "panels crossing a wheel arch" },
                { "BOAT_ON_TRAILER", "the trailer's frame at its wheels" },
                { "AFRICAN_SCHOOL_BUS", "stripes crossing a wheel arch" },
                { "AMBULANCE_AUSTRIA", "stripes crossing a wheel arch" },
                { "AMBULANCE_RUSSIA", "stripes crossing a wheel arch" },
                { "AMBULANCE_TURKEY", "the crescent's two discs" },
                { "AMBULANCE_GULF", "the crescent's two discs" },
                { "AMBULANCE_ARABIA", "the crescent's two discs" },
                { "FIRE_ENGINE_GERMANY", "the grille behind the front stripe" },
                { "STAND_FRUIT_TRUCK", "crates on the load" },
            };
            size_t fighting = 0;
            for ( const DataShape &shape : dataShapes() )
            {
                bool vehicle = false;
                for ( std::string_view text : shape.m_lines )
                {
                    const std::string line( text );
                    const std::vector<std::string> w = splitLine( line, ' ' );
                    if ( w.empty() ) continue;
                    for ( const char *known : { "car", "carbody", "cabfront", "busbody", "bonnet", "trainnose", "hull" } )
                        vehicle = vehicle || w[0] == known;
                }
                if ( !vehicle || shape.m_name.rfind( "POLICE_CAR", 0 ) == 0 ) continue;
                bool known = false;
                for ( const auto &[name, reason] : close ) known = known || ( shape.m_name == name && *reason );
                if ( known ) continue;
                MeshBuilder m;
                buildDataShape( m, shape, nullptr, true );
                const std::vector<float>         &p = m.positions();
                const std::vector<unsigned char> &c = m.colors();
                std::map<std::tuple<int, int, int>, std::vector<Face>> facing;
                for ( size_t v = 0; v + 2 < p.size() / 3; v += 3 )
                {
                    Face f{};
                    for ( int i = 0; i < 3; ++i )
                        f.m_p[i] = { p[3 * ( v + i )], p[3 * ( v + i ) + 1], p[3 * ( v + i ) + 2] };
                    const Vector3 n = Vector3CrossProduct( Vector3Subtract( f.m_p[1], f.m_p[0] ),
                                                           Vector3Subtract( f.m_p[2], f.m_p[0] ) );
                    if ( Vector3Length( n ) < 0.01f ) continue; // Slivers and specks do not show.
                    f.m_n = Vector3Normalize( n );
                    // One normal per plane, whichever way the triangle is wound.
                    const float lead = std::abs( f.m_n.x ) > 0.5f ? f.m_n.x : std::abs( f.m_n.y ) > 0.5f ? f.m_n.y : f.m_n.z;
                    if ( lead < 0.0f ) f.m_n = Vector3Negate( f.m_n );
                    f.m_d = Vector3DotProduct( f.m_n, f.m_p[0] );
                    f.m_colour = static_cast<unsigned>( c[4 * v] << 16 | c[4 * v + 1] << 8 | c[4 * v + 2] );
                    facing[{ static_cast<int>( std::lround( f.m_n.x * 50.0f ) ),
                             static_cast<int>( std::lround( f.m_n.y * 50.0f ) ),
                             static_cast<int>( std::lround( f.m_n.z * 50.0f ) ) }]
                        .push_back( f );
                }
                size_t                                              here = 0;
                std::set<std::tuple<unsigned, unsigned, int, int>> told;
                for ( auto &[key, faces] : facing )
                {
                    std::sort( faces.begin(), faces.end(),
                               []( const Face &a, const Face &b ) { return a.m_d < b.m_d; } );
                    for ( size_t i = 0; i < faces.size(); ++i )
                        for ( size_t k = i + 1; k < faces.size() && faces[k].m_d - faces[i].m_d < 0.0048f; ++k )
                        {
                            const Face &a = faces[i], &b = faces[k];
                            if ( a.m_colour == b.m_colour || Vector3DotProduct( a.m_n, b.m_n ) < 0.9998f ) continue;
                            // Separating axes in the plane: the edges' normals of both.
                            bool apart = false;
                            for ( const Face *t : { &a, &b } )
                                for ( int e = 0; e < 3 && !apart; ++e )
                                {
                                    const Vector3 axis = Vector3Normalize( Vector3CrossProduct(
                                        a.m_n, Vector3Subtract( t->m_p[( e + 1 ) % 3], t->m_p[e] ) ) );
                                    float lo[2] = { 1e9f, 1e9f }, hi[2] = { -1e9f, -1e9f };
                                    for ( int q = 0; q < 3; ++q )
                                    {
                                        const float s[2] = { Vector3DotProduct( axis, a.m_p[q] ),
                                                             Vector3DotProduct( axis, b.m_p[q] ) };
                                        for ( int h = 0; h < 2; ++h )
                                            lo[h] = std::min( lo[h], s[h] ), hi[h] = std::max( hi[h], s[h] );
                                    }
                                    apart = std::min( hi[0], hi[1] ) - std::max( lo[0], lo[1] ) < 0.01f;
                                }
                            if ( apart ) continue;
                            // The smaller triangle is the detail; it flickers where one side of the pair lies open.
                            auto area = []( const Face &t )
                            {
                                return Vector3Length( Vector3CrossProduct( Vector3Subtract( t.m_p[1], t.m_p[0] ),
                                                                           Vector3Subtract( t.m_p[2], t.m_p[0] ) ) );
                            };
                            const bool    first = area( a ) <= area( b );
                            const Face   &low = first ? a : b, &other = first ? b : a;
                            const Vector3 at = Vector3Scale(
                                Vector3Add( Vector3Add( low.m_p[0], low.m_p[1] ), low.m_p[2] ), 1.0f / 3.0f );
                            float way = 0.0f;
                            for ( const float side : { 1.0f, -1.0f } )
                                if ( way == 0.0f && low.m_n.y * side > -0.7f &&
                                     freeRay( p, Vector3Add( at, Vector3Scale( low.m_n, side * 0.012f ) ),
                                              Vector3Scale( low.m_n, side ), 1.0f ) )
                                    way = side;
                            if ( way == 0.0f ) continue;
                            ++here;
                            if ( told.size() >= 24 ||
                                 !told.insert( { low.m_colour, other.m_colour, std::get<0>( key ) + std::get<1>( key ) * 101 +
                                                                                   std::get<2>( key ) * 10007,
                                                 static_cast<int>( std::lround( low.m_d * 20.0f ) ) } )
                                      .second )
                                continue;
                            std::printf( "      clash %s n %.2f %.2f %.2f d %.4f o %.4f at %.3f %.3f %.3f %06X %06X\n",
                                         shape.m_name.c_str(), way * low.m_n.x, way * low.m_n.y, way * low.m_n.z,
                                         way * low.m_d, way * other.m_d, at.x, at.y, at.z, low.m_colour, other.m_colour );
                        }
                }
                if ( here == 0 ) continue;
                ++fighting;
                std::printf( "      flicker: %s %zu pairs\n", shape.m_name.c_str(), here );
            }
            std::printf( "      %zu vehicle shapes with faces over each other\n", fighting );
            check( fighting == 0, "no two faces of a vehicle flicker" );
        }
        {   // The figures: every look builds, in a person's size.
            bool   sound = true;
            size_t most = 0, sum = 0;
            for ( int f = 0; f < static_cast<int>( FleetE::COUNT ); ++f )
                for ( uint64_t i = 0; i < 40; ++i )
                {
                    LookContext ctx;
                    ctx.m_fleet = static_cast<FleetE>( f );
                    ctx.m_rain = i % 4 == 0;
                    ctx.m_winter = i % 5 == 0;
                    MeshBuilder mb;
                    buildFigure( pickLook( ctx, hash64( i * 77 + static_cast<uint64_t>( f ) ) ), mb );
                    const Vector3 e = mb.extent();
                    most = std::max( most, mb.triangleCount() );
                    sum += mb.triangleCount();
                    sound = sound && mb.triangleCount() > 60 && e.x < 0.95f && e.z < 0.95f && e.y < 2.3f && e.y > 1.5f;
                }
            std::printf( "      the largest figure: %zu triangles, mean %zu\n", most, sum / ( 12 * 40 ) );
            // (Round heads, hands and shoes; the mean is near 4000, only the most laden come near this.)
            check( sound && most <= 5800, "every figure builds in a person's size" );
        }
        {   // The street: pavements on both sides of a stretch, a zebra crossing, the car passing at 20 m/s.
            TrackParams p;
            p.m_biome = 0;
            Track t( 31, p );
            t.generateTo( 6000.0 );
            std::vector<Walkway> ways;
            std::vector<Zebra>   zebras;
            auto                 edgeOf = [&]( long j ) { return t.segment( j ).m_halfWidth + RumbleWidth + ShoulderWidth; };
            for ( long j = 150; j < 450; ++j )
                for ( int side : { -1, 1 } )
                {
                    Walkway w;
                    w.m_seg = j;
                    w.m_side = static_cast<int8_t>( side );
                    w.m_kind = WalkwayE::PAVEMENT;
                    w.m_x0 = w.m_x1 = static_cast<float>( side ) * edgeOf( j );
                    w.m_width = 3.0f;
                    w.m_lift0 = w.m_lift1 = 0.15f;
                    w.m_busy = 200;
                    w.m_flags = j % 7 == 0 ? WalkShop : 0;
                    ways.push_back( w );
                }
            for ( double s : { 1500.0, 1800.0 } ) zebras.push_back( { s, edgeOf( static_cast<long>( s / SegmentLength ) ) } );
            PlayerCar car;
            car.reset( carSpec( 0 ), 1000.0, 0.0f, t );
            const float dt = 1.0f / 30.0f;
            auto        drive = [&]( Pedestrians &ped, PedestriansE mode, const PedestrianWorld &pw, double from, float speed, int steps,
                                     auto visit )
            {
                PedestrianEvents ev;
                car.m_s = from;
                car.m_speed = speed;
                for ( int i = 0; i < steps; ++i )
                {
                    car.m_s += static_cast<double>( speed * dt );
                    ped.update( dt, t, car, mode, pw, ev );
                    visit( ev );
                }
            };
            PedestrianWorld day, night, storm;
            night.m_dark = 1.0f;
            storm.m_storm = true;
            int    offWalkway = 0, onRoad = 0, hits = 0, crossings = 0, shown = 0;
            size_t most = 0;
            Pedestrians ped;
            ped.reset( 5, 1000.0 );
            ped.m_ways.add( 0, ways, zebras );
            drive( ped, PedestriansE::ON, day, 1000.0, 20.0f, 1800,
                   [&]( const PedestrianEvents &ev )
                   {
                       hits += ev.m_hits;
                       most = std::max( most, ped.m_walkers.size() );
                       for ( const Walker &w : ped.m_walkers )
                       {
                           const long  j = static_cast<long>( w.m_s / SegmentLength );
                           const float edge = edgeOf( j );
                           if ( w.m_state == WalkerStateE::CROSS )
                           {
                               ++crossings;
                               if ( std::abs( w.m_x ) < edge - 0.3f && w.m_s - car.m_s > 0.0 && w.m_s - car.m_s < 60.0 ) ++onRoad;
                           }
                           else if ( w.m_state != WalkerStateE::TUMBLE && w.m_state != WalkerStateE::LIE )
                           {
                               const float out = std::abs( w.m_x ) - edge;
                               if ( out < -0.02f || out > 3.02f || ( w.m_x < 0.0f ) != ( w.m_side < 0 ) ) ++offWalkway;
                           }
                           ++shown;
                       }
                   } );
            std::printf( "      the street by day: %d people spawned, at most %zu at once, %d crossing sightings\n", ped.m_spawned,
                         most, crossings );
            check( ped.m_spawned > 40 && most <= PedestrianMax && offWalkway == 0 && hits == 0 && shown > 500,
                   "walkers stay on their pavements and are never hit with the setting ON" );
            check( onRoad == 0, "nobody is on the road ahead of the car near enough to be a danger" );
            Pedestrians nightPed, stormPed;
            nightPed.reset( 5, 1000.0 );
            nightPed.m_ways.add( 0, ways, zebras );
            stormPed.reset( 5, 1000.0 );
            stormPed.m_ways.add( 0, ways, zebras );
            drive( nightPed, PedestriansE::ON, night, 1000.0, 20.0f, 1800, []( const PedestrianEvents & ) {} );
            drive( stormPed, PedestriansE::ON, storm, 1000.0, 20.0f, 1800, []( const PedestrianEvents & ) {} );
            std::printf( "      at night %d against %d by day, in a storm %d\n", nightPed.m_spawned, ped.m_spawned, stormPed.m_spawned );
            check( nightPed.m_spawned > 0 && nightPed.m_spawned * 5 < ped.m_spawned && stormPed.m_spawned == 0,
                   "about a tenth of the people are out at night, nobody in a storm" );
            // The zebra crossing: with the car standing a way off, people cross.
            Pedestrians zebra;
            zebra.reset( 9, 1300.0 );
            zebra.m_ways.add( 0, ways, zebras );
            int crossed = 0;
            drive( zebra, PedestriansE::ON, day, 1300.0, 0.0f, 1500,
                   [&]( const PedestrianEvents & )
                   {
                       for ( const Walker &w : zebra.m_walkers ) crossed += w.m_state == WalkerStateE::CROSS ? 1 : 0;
                   } );
            check( crossed > 0, "people cross at a zebra crossing while the car stands" );
            {   // A car standing 10 m before the zebra: nobody sets out across it.
                Pedestrians near;
                near.reset( 9, 1480.0 );
                near.m_ways.add( 0, ways, zebras );
                int started = 0;
                drive( near, PedestriansE::ON, day, 1490.0, 0.0f, 1200,
                       [&]( const PedestrianEvents & )
                       {
                           for ( const Walker &w : near.m_walkers )
                               started += w.m_state == WalkerStateE::CROSS && std::abs( w.m_s - 1500.0 ) < 3.0 ? 1 : 0;
                       } );
                check( started == 0, "nobody starts to cross with the car standing 10 m before the zebra" );
            }
            {   // Somebody with a pushchair in the middle of the road, the car upon them at 110 km/h: they leap aside.
                int touched = 0;
                for ( float x : { -1.5f, -0.2f, 0.0f, 0.8f, 2.0f } )
                {
                    Pedestrians pram;
                    pram.reset( 9, 1480.0 );
                    pram.m_ways.add( 0, ways, zebras );
                    Walker w;
                    w.m_s = 1500.0;
                    w.m_x = x;
                    w.m_edge = edgeOf( static_cast<long>( 1500.0 / SegmentLength ) );
                    w.m_xTo = w.m_edge + 0.45f;
                    w.m_speed = 1.3f;
                    w.m_state = WalkerStateE::CROSS;
                    w.m_id = 777777;
                    w.m_look.m_carry = CarryE::PRAM;
                    pram.m_walkers.push_back( w );
                    drive( pram, PedestriansE::CAN_BE_HIT, day, 1485.0, 30.0f, 30,
                           [&]( const PedestrianEvents & )
                           {
                               for ( const Walker &q : pram.m_walkers )
                                   if ( q.m_look.m_carry == CarryE::PRAM && std::abs( q.m_s - car.m_s ) < 2.0 &&
                                        std::abs( q.m_x - car.m_x ) < car.m_spec.m_width * 0.5f )
                                       ++touched;
                           } );
                }
                check( touched == 0, "somebody with a pushchair leaps out of the way on a crossing" );
            }
            {   // The spawn refills after a storm and after the cap.
                Pedestrians again;
                again.reset( 5, 1000.0 );
                again.m_ways.add( 0, ways, zebras );
                PedestrianEvents ev;
                car.m_s = 1000.0;
                car.m_speed = 0.0f;
                again.update( dt, t, car, PedestriansE::ON, storm, ev );
                const int inStorm = again.m_spawned;
                again.update( dt, t, car, PedestriansE::ON, day, ev );
                check( inStorm == 0 && again.m_spawned > 5, "the street fills in after a storm has passed" );
                Pedestrians capped;
                capped.reset( 5, 1000.0 );
                capped.m_ways.add( 0, ways, zebras );
                for ( int i = 0; i < static_cast<int>( PedestrianMax ); ++i ) capped.add( t, 1000.0 + 3.0 * i, 1, 0.5f, WalkerStateE::STAND, 90 + i, day );
                const double reached = capped.spawn( t, 1000.0, 1300.0, day );
                capped.m_walkers.clear();
                const int before = capped.m_spawned;
                const double rest = capped.spawn( t, reached, 1300.0, day );
                check( reached < 1300.0 && rest == 1300.0 && capped.m_spawned > before,
                       "the cells that met the cap get their people when there is room again" );
            }
            // A car on the pavement: they jump aside (ON), or are knocked over (CAN BE HIT).
            int jumps = 0, knocked = 0, alive = 0;
            for ( PedestriansE mode : { PedestriansE::ON, PedestriansE::CAN_BE_HIT } )
            {
                Pedestrians one;
                one.reset( 3, 1380.0 );
                one.m_ways.add( 0, ways, zebras );
                const float x = edgeOf( 280 ) + 1.5f;
                Walker     *w = one.add( t, 1400.0, 1, 0.5f, WalkerStateE::STAND, 77, storm );
                check( w != nullptr, "a person can be put on a pavement" );
                car.m_x = x;
                int hit = 0, jump = 0;
                drive( one, mode, storm, 1385.0, 15.0f, 60,
                       [&]( const PedestrianEvents &ev )
                       {
                           hit += ev.m_hits;
                           jump += ev.m_jumps;
                       } );
                if ( mode == PedestriansE::ON )
                {
                    jumps = jump;
                    alive = hit == 0 && !one.m_walkers.empty() && one.m_walkers[0].m_state == WalkerStateE::STAND ? 1 : 0;
                }
                else
                {
                    knocked = hit;
                }
            }
            std::printf( "      car on the pavement: %d jump(s) with ON, %d knocked over with CAN BE HIT\n", jumps, knocked );
            check( jumps > 0 && alive == 1 && knocked == 1, "a hit happens only with CAN BE HIT" );
        }
    }
    {   // Data shapes are built when first asked for (ShapeCache): none at the start, the same meshes whoever asks first.
        Models models;
        models.buildScenery();
        size_t bytes = 0;
        check( models.shapesBuilt( bytes ) == 0, "no data shape without moving parts is built at the start" );
        const uint64_t first = static_cast<uint64_t>( compiledLandmarks() );
        bool           same = true, shared = true;
        for ( uint64_t i = 0; i < dataShapes().size(); i += 97 )
        {
            const DataShape &shape = dataShapes()[i];
            const MeshBuilder *seen[2] = {};
            std::thread        other( [&] { seen[0] = &models.prop( PropKindE::LANDMARK, first + i ); } );
            seen[1] = &models.prop( PropKindE::LANDMARK, first + i );
            other.join();
            shared = shared && seen[0] == seen[1];
            MeshBuilder            direct;
            std::vector<PartModel> parts;
            buildDataShape( direct, shape, &parts );
            same = same && direct.positions() == seen[0]->positions() && direct.colors() == seen[0]->colors();
            const Vector3 e = direct.extent();
            same = same && models.landmarkFootprint( static_cast<int>( first + i ) ) == 2.0f * std::max( e.x, e.z );
        }
        check( shared, "two threads asking for a shape get the same one" );
        check( same, "a shape built on first use is the one its lines give" );
        // Who is asked for every stage stays where it is; who is not goes after two, and comes back the same.
        std::vector<uint64_t> still;   // shapes without moving parts
        for ( uint64_t i = 0; i < dataShapes().size() && still.size() < 2; ++i )
        {
            const auto &lines = dataShapes()[i].m_lines;
            if ( std::none_of( lines.begin(), lines.end(), []( std::string_view l ) { return l.rfind( "part ", 0 ) == 0; } ) )
                still.push_back( first + i );
        }
        const MeshBuilder *kept = &models.prop( PropKindE::LANDMARK, still[0] );
        const auto         gone = models.prop( PropKindE::LANDMARK, still[1] ).positions();
        bool               stays = true;
        size_t             built[4] = { models.shapesBuilt( bytes ) };
        for ( int stage = 1; stage < 4; ++stage )
        {
            models.nextStage();
            stays = stays && &models.prop( PropKindE::LANDMARK, still[0] ) == kept;
            built[stage] = models.shapesBuilt( bytes );
        }
        const bool taken = models.shapesRetired();
        while ( models.shapesRetired() ) models.dropOld( 6, true );
        check( stays && taken && built[0] > 100 && built[2] == built[0] && built[3] == 1,
               "a data shape nobody has asked for in two stages is thrown away, one in use is not" );
        check( models.prop( PropKindE::LANDMARK, still[1] ).positions() == gone, "a shape thrown away is built again the same" );
    }
    {   // National parks ("park KIND"): who is there and who is not, the gate, the lay-bys, the roaming animals.
        Models models;
        models.buildPropModels();
        World world;
        world.init( &models );
        int  parks = 0;
        int  lively = 0;
        bool visitors = true, others = true;
        for ( int b = 0; b < biomeCount(); ++b )
        {
            const BiomeDef &d = biomeDef( static_cast<BiomeE>( b ) );
            DrivePlace      place = drivePlace( d, static_cast<BiomeE>( b ), false );
            float           sum = 0.0f;
            for ( const SignaturePick &p : signatureMix( place ) ) sum += p.m_share;
            if ( d.m_park == ParkE::NONE )
            {
                others = others && ( d.m_piste || d.m_roam.empty() ) && !d.m_parkName;
                continue;
            }
            ++parks;
            lively += d.m_parkName && !d.m_roam.empty() ? 1 : 0;
            visitors = visitors && fieldWild( d.m_is );
            visitors = visitors && std::abs( sum - ParkShare ) < 0.5f;
        }
        check( parks >= 30 && lively >= 30 && others, "national parks are named and have animals that roam; no other place has" );
        check( visitors, "a national park is wild land, and two thirds of its traffic are its visitors" );
        check( models.shapeVariant( "PARK_VAN" ) >= 0 && models.shapeVariant( "PARK_VIEW_RAIL" ) >= 0 &&
                   models.shapeVariant( "PARK_PILLAR_LOG" ) >= 0 && models.shapeVariant( "PARK_RANGER_A" ) >= 0,
               "the parks' shapes are there" );

        bool alone = true, gates = true, bays = true, spaced = true, beside = true, few = true;
        int  found = 0, animals = 0, herds = 0;
        for ( const char *id : { "KRUGER", "YOSEMITE", "SERENGETI", "MAASAI_MARA" } )
        {
            TrackParams params;
            params.m_biome = biomeId( id );
            Track track( 1234, params );
            track.generateTo( 9000.0 );
            const long gate = parkGate( track, 0 );
            gates = gates && gate >= ParkGateAt && gate < ParkGateAt + 200;
            bool posts = false;
            for ( long q = 0; q < 30; ++q )
            {
                BakedChunk c;
                c.m_index = q;
                world.bake( track, c );
                alone = alone && c.m_walkways.empty();
                alone = alone && c.m_dogs.empty() && c.m_games.empty();
                int pillars = 0;
                for ( const Collider &k : c.m_colliders )
                    pillars += std::abs( k.m_s - static_cast<double>( gate ) * SegmentLength ) < 0.1 && k.m_radius == 0.8f;
                posts = posts || pillars == 2;
            }
            gates = gates && posts;
            long last = -1;
            for ( long j = 0; j < 1500; ++j )
            {
                ParkView view;
                if ( !parkViewAt( track, j, view ) ) continue;
                const Segment &seg = track.segment( j );
                bays = bays && !( seg.m_flags & ( SEG_TUNNEL | SEG_BRIDGE ) ) && ( view.m_side == 1 || view.m_side == -1 );
                if ( view.m_from == last ) continue;
                // 600 to 900 m apart, or a whole number of stretches more where one had no room.
                if ( last >= 0 ) spaced = spaced && view.m_from - last >= ParkViewCell - ParkViewJitter;
                last = view.m_from;
                ++found;
            }
            Roamers roamers;
            roamers.reset( 7, 0.0 );
            for ( int k = 0; k < 60 * 100; ++k )
            {
                const double car = static_cast<double>( k ) * 0.6;   // 36 m/s
                roamers.update( 1.0f / 60.0f, track, car );
                few = few && roamers.count() <= RoamAnimals && static_cast<int>( roamers.m_groups.size() ) <= RoamGroups;
                if ( k % 60 ) continue;
                animals += roamers.count();
                herds += static_cast<int>( roamers.m_groups.size() );
                for ( const RoamGroup &g : roamers.m_groups )
                    for ( const Roamer &a : g.m_animals )
                    {
                        const Segment &seg = track.segment( std::max( 0L, static_cast<long>( a.m_s / SegmentLength ) ) );
                        beside = beside && std::abs( a.m_x ) >= seg.m_halfWidth + RumbleWidth + ShoulderWidth + RoamLeast - 0.6f;
                    }
            }
        }
        std::printf( "      %d parks; %d lay-bys on 4 x 7.5 km; %d animals in %d groups over 400 looks\n", parks, found, animals, herds );
        check( alone, "in a national park nobody walks, and there is no village life" );
        check( gates, "a park's gate stands where its stage begins" );
        check( bays && spaced && found >= 16, "a park's lay-bys stand every 600 m or more, on plain road" );
        check( beside && few && animals > 400, "roaming animals stay off the road, at most three groups and 40" );
    }
    if ( std::getenv( "SUNSTREAK_TRIS" ) )
    {   // Triangles of the chunks of every place, at midsummer and in spring (on request: it takes a while).
        Models models;
        models.buildPropModels();
        World world;
        world.init( &models );
        TrackParams params;
        params.m_biome = SceneryWorld;
        size_t      most = 0, mostFarm = 0, sum = 0, n = 0;
        std::string where, whereFarm;
        for ( int b = 0; b < biomeCount(); ++b )
        {
            const BiomeDef &d = biomeDef( static_cast<BiomeE>( b ) );
            if ( !d.m_country || d.m_underwater ) continue;
            const bool farm = !d.m_town && !fieldWild( d.m_is ) && fieldRule( d.m_is );
            Track track( 1234, params, b );
            track.generateTo( 4000.0 );
            for ( long q : { 1L, 4L } )
            {
                BakedChunk c;
                c.m_index = q;
                world.bake( track, c );
                const size_t t = c.m_ground.triangleCount() + c.m_props.triangleCount() + c.m_scenery.triangleCount() +
                                 c.m_sceneryFar.triangleCount() + c.m_glass.triangleCount() + c.m_decals.triangleCount() +
                                 c.m_life.triangleCount();
                if ( t > most ) most = t, where = biomeKey( static_cast<BiomeE>( b ) );
                if ( farm )
                {
                    sum += t, ++n;
                    if ( t > mostFarm ) mostFarm = t, whereFarm = biomeKey( static_cast<BiomeE>( b ) );
                }
            }
        }
        std::printf( "      chunk triangles: most %zu (%s); farmland most %zu (%s), mean %zu\n", most, where.c_str(), mostFarm,
                     whereFarm.c_str(), sum / std::max<size_t>( n, 1 ) );
    }
    {   // Canyons and rock walls (Relief.h): the words, where they stand, that they keep off the road and join up.
        ReliefSide two[2];
        const bool read = parseRelief( ReliefE::GORGE, { "right", "16", "260", "700", "4", "C86A3C", "E0A070", "river", "4A7A78" }, two );
        check( read && two[0].m_type == ReliefE::NONE && two[1].m_type == ReliefE::GORGE && two[1].m_river && two[1].m_colours == 2 &&
                   parseRelief( ReliefE::CLIFFS, { "both", "30", "260", "granite", "B8B6B0", "6E6A66", "gap", "0.2", "falls", "0.5" }, two ) &&
                   two[0].m_type == ReliefE::CLIFFS && two[1].m_falls == 0.5f &&
                   !parseRelief( ReliefE::GORGE, { "up", "16", "260", "700", "4", "C86A3C", "E0A070" }, two ) &&
                   !parseRelief( ReliefE::GORGE, { "left", "16", "260", "700", "4", "C86A3C" }, two ) &&
                   !parseRelief( ReliefE::CLIFFS, { "left", "30", "260", "chalk", "B8B6B0", "6E6A66" }, two ),
               "the words gorge and cliffs are read, wrong lines are not" );
        int stands = 0, wrong = 0, onRoad = 0, seams = 0;
        for ( const char *name : { "GRAND_CANYON", "YOSEMITE", "COPPER_CANYON", "FIORDLAND", "TAROKO", "VERDON", "DESERT", "CHIAPAS" } )
        {
            const int id = biomeId( name );
            TrackParams p;
            p.m_biome = id;
            Track t( 3, p );
            t.generateTo( 8000.0 );
            for ( long j = 0; j < 1200; ++j )
                for ( int s = 0; s < 2; ++s )
                {
                    const ReliefAt at = reliefAt( t, j, s );
                    if ( at.m_f <= 0.0f ) continue;
                    ++stands;
                    if ( t.segment( j ).m_flags & ( SEG_TUNNEL | SEG_BRIDGE | SEG_FORK ) ) ++wrong;
                    if ( j % 8 ) continue;
                    // No point of it comes down on the road, however the road winds.
                    const Vec3d zero{};
                    for ( float a = at.m_side->m_start; a < 1000.0f; a += 60.0f )
                    {
                        const Vector3 q = reliefPoint( t, j, s, a, zero );
                        for ( long k = std::max( 0L, j - 250 ); k < j + 250; k += 2 )
                        {
                            const Segment &o = t.segment( k );
                            if ( std::hypot( q.x - static_cast<float>( o.m_pos.m_x ), q.z - static_cast<float>( o.m_pos.m_z ) ) <
                                 o.m_halfWidth + 2.0f )
                            {
                                ++onRoad;
                                break;
                            }
                        }
                    }
                    // Neighbouring chunks see the same point, also one that has forgotten the road far behind.
                    Track later = t;
                    later.discardBefore( static_cast<double>( j ) * SegmentLength - 400.0 );
                    const Vec3d   there = t.segment( j + 16 ).m_pos;
                    const Vector3 a = reliefPoint( t, j, s, 300.0f, zero ), b = reliefPoint( later, j, s, 300.0f, there );
                    if ( std::hypot( a.x - ( b.x + static_cast<float>( there.m_x ) ), a.z - ( b.z + static_cast<float>( there.m_z ) ) ) > 0.05f )
                        ++seams;
                }
        }
        std::printf( "      relief: %d segment sides, %d in tunnels or on bridges, %d points near the road, %d seams\n", stands,
                     wrong, onRoad, seams );
        check( stands > 2000 && wrong == 0 && onRoad == 0 && seams == 0,
               "canyons and walls stand in their places, never over the road, and chunks join up" );
        TrackParams p;
        p.m_biome = biomeId( "GRAND_CANYON" );
        Track t( 3, p );
        t.generateTo( 8000.0 );
        long j = 100;
        while ( j < 1200 && reliefAt( t, j, 1 ).m_f < 1.0f ) ++j;
        const Terrain terrain = biomeDef( static_cast<BiomeE>( p.m_biome ) ).m_terrain;
        const float   edge = t.segment( j ).m_halfWidth + RumbleWidth + ShoulderWidth;
        check( reliefAt( t, j, 0 ).m_side == nullptr && World::terrainHeight( t, j, edge + 180.0f, terrain, edge ) < -200.0f &&
                   reliefTakes( t, j, edge + 100.0f, edge ) && !reliefTakes( t, j, edge + 5.0f, edge ) &&
                   !reliefTakes( t, j, -( edge + 100.0f ), edge ),
               "the ground beside the Grand Canyon drops away on the right" );
    }
    {   // The farmland (data/fields.txt, Fields.h): the lines, the same field from every spot of it, sizes within the line.
        check( fieldErrors() == 0, "data/fields.txt reads without errors" );
        int farmed = 0, wild = 0, noRule = 0, black = 0;
        for ( int b = 0; b < biomeCount(); ++b )
        {
            const BiomeDef &d = biomeDef( static_cast<BiomeE>( b ) );
            const Color crop = d.m_surface.m_fieldA;
            if ( d.m_surface.m_fields > 0.0f && crop.r + crop.g + crop.b == 0 ) ++black;
            if ( !d.m_country || d.m_underwater || d.m_town ) continue;
            if ( fieldWild( d.m_is ) ) ++wild;
            else if ( fieldRule( d.m_is ) ) ++farmed;
            else ++noRule;
        }
        std::printf( "      %d places with farmland, %d wild, %d without a line\n", farmed, wild, noRule );
        check( farmed > 300 && wild > 150 && noRule == 0, "every place is farmland or wild" );
        check( black == 0, "no place has fields without a colour" );
        TrackParams world;
        world.m_biome = SceneryWorld;
        const SeasonClock seasons;
        long          asked = 0, found = 0, wrong = 0, sizes = 0, places = 0;
        for ( int b = 0; b < biomeCount(); b += 3 )
        {
            const BiomeDef &d = biomeDef( static_cast<BiomeE>( b ) );
            if ( !d.m_country || d.m_underwater || d.m_town || fieldWild( d.m_is ) ) continue;
            if ( ++places > 40 ) break;
            Track track( 1234, world, b );
            track.generateTo( 3000.0 );
            const FieldRule *rule = fieldRule( biomeDef( track.stageBiome( 0 ) ).m_is );
            for ( long j = 40; j < 500; j += 7 )
                for ( int side : { -1, 1 } )
                    for ( int band = FieldFirstBand; band <= FieldLastBand; band += 2 )
                    {
                        Field f;
                        ++asked;
                        if ( !fieldAt( track, seasons, 1234, j, side, band, f ) ) continue;
                        ++found;
                        if ( f.m_first > j || f.m_last < j || f.m_band0 > band || f.m_band1 < band ) ++wrong;
                        for ( long q : { f.m_first, ( f.m_first + f.m_last ) / 2, f.m_last } )
                            for ( int k : { f.m_band0, f.m_band1 } )
                            {
                                Field o;
                                if ( fieldAt( track, seasons, 1234, q, side, k, o ) &&
                                     ( o.m_first != f.m_first || o.m_last != f.m_last || o.m_band0 != f.m_band0 ||
                                       o.m_band1 != f.m_band1 || o.m_hash != f.m_hash || o.m_crop != f.m_crop ) )
                                    ++wrong;
                            }
                        const float length = static_cast<float>( f.m_last - f.m_first + 1 ) * SegmentLength;
                        if ( !rule || length < rule->m_length[0] - SegmentLength - 0.1f || length > rule->m_length[1] + SegmentLength + 0.1f )
                            ++sizes;
                    }
        }
        std::printf( "      %ld of %ld spots in a field; %ld answers differ, %ld lengths outside their line\n", found, asked, wrong, sizes );
        check( found > asked / 20 && wrong == 0, "the same field from every segment and band of it" );
        check( sizes * 50 < found, "fields as long as their line says" );
    }
    {   // The wood at the roadside: in wooded places along a good part of the way, never in farmland, deserts or at a village.
        const SeasonClock seasons;
        int               wooded = 0, thin = 0, inFields = 0, inHouses = 0;
        for ( int b = 0; b < biomeCount(); ++b )
        {
            const BiomeDef &d = biomeDef( static_cast<BiomeE>( b ) );
            if ( !d.m_country || d.m_underwater ) continue;
            const bool deep = d.m_park == ParkE::FOREST || d.m_park == ParkE::JUNGLE;   // wood nearly everywhere
            const bool woods = placeTreeShare( d ) >= ( deep ? 0.3f : 0.45f ) && d.m_climate != ClimateE::ARID && !d.m_town;
            long       close = 0;
            for ( long j = 0; j < 4000; j += 5 )
                for ( int side : { -1, 1 } )
                {
                    const float w = woodClose( d, 1234, j, side );
                    close += w > 0.5f ? 1 : 0;
                    if ( w > 0.0f && placeHasHouses( d ) && inVillage( 1234, j ) ) ++inHouses;
                }
            if ( !woods && close > 0 ) ++thin;
            wooded += woods && close > 1600 * 15 / 100 && close < 1600 * ( deep ? 97 : 70 ) / 100 ? 1 : 0;
        }
        for ( const char *name : { "BLACK_FOREST", "FINNISH_LAKELAND", "OREGON_COAST", "CONGO_BASIN", "SMOKY_MOUNTAINS" } )
        {   // Where to look at it in the game's own seed 3.
            const BiomeDef &d = biomeDef( static_cast<BiomeE>( biomeId( name ) ) );
            for ( long j = 60, run = 0; j < 480; ++j )
                if ( run = woodClose( d, 3, j, -1 ) > 0.9f && woodClose( d, 3, j, 1 ) > 0.9f ? run + 1 : 0; run == 24 )
                {
                    std::printf( "      %s, seed 3: wood on both sides from %ld m\n", name, ( j - 24 ) * 5 );
                    break;
                }
        }
        TrackParams world;
        world.m_biome = SceneryWorld;
        const int forest = biomeId( "BLACK_FOREST" );
        Track     track( 1234, world, forest );
        track.generateTo( 3000.0 );
        for ( long j = 40; j < 500; j += 3 )
            for ( int side : { -1, 1 } )
                for ( int band = FieldFirstBand; band <= FieldLastBand; ++band )
                {
                    Field f;
                    if ( woodClose( biomeDef( track.stageBiome( 0 ) ), 1234, j, side ) > 0.0f && track.stageAt( static_cast<double>( j ) * SegmentLength ) == 0 &&
                         fieldAt( track, seasons, 1234, j, side, band, f ) )
                        ++inFields;
                }
        std::printf( "      %d places where the wood comes to the road; %d without woods, %d in fields, %d at houses\n", wooded, thin, inFields, inHouses );
        check( wooded > 40 && thin == 0 && inFields == 0 && inHouses == 0, "the wood comes to the road in wooded places only" );
    }
    {   // Crops of the farmland: every country with fields grows at least three things, rice where there are paddies.
        std::map<std::string, std::set<int>> grown;
        int dryPaddies = 0, paddies = 0;
        for ( int b = 0; b < biomeCount(); ++b )
        {
            const BiomeDef &d = biomeDef( static_cast<BiomeE>( b ) );
            if ( !d.m_country || d.m_underwater || d.m_town || fieldWild( d.m_is ) ) continue;
            LifeContext ctx;
            lifeHere( ctx, d );
            ctx.m_climate = d.m_climate;
            ctx.m_altitude = d.m_altitude;
            const FieldRule *rule = fieldRule( d.m_is );
            const bool       wet = rule && rule->m_layout == FieldLayoutE::PADDIES;
            if ( wet ) ++paddies;
            for ( int m = 0; m < 12; ++m )
            {
                bool rice = false;
                for ( const PlantLine *l : plantsFor( cropLines(), ctx, m, false ).m_lines )
                {
                    const std::string name = cropLooks()[static_cast<size_t>( l->m_look )].m_name;
                    // (Bare ground, stubble and plain meadow are no crop of a country's own.)
                    if ( name != "ploughed" && name != "meadow" && name != "orchard_bare" && name.rfind( "stubble", 0 ) != 0 )
                        grown[d.m_country].insert( l->m_look );
                    rice = rice || std::string( cropLooks()[static_cast<size_t>( l->m_look )].m_name ).rfind( "rice", 0 ) == 0;
                }
                if ( wet && !rice ) ++dryPaddies;
            }
        }
        int few = 0;
        for ( const auto &[country, looks] : grown )
            if ( looks.size() < 3 )
            {
                ++few;
                std::printf( "      fewer than three crops: %s\n", country.c_str() );
            }
        std::printf( "      %zu countries with fields, %d with little; %d places with paddies, %d place-months without rice\n", grown.size(), few,
                     paddies, dryPaddies );
        check( few == 0, "every country with farmland has crops of its own" );
        check( dryPaddies == 0, "rice in the paddies all year" );
    }
    {   // The roadside's plants and crops: data/verge.txt and data/crops.txt, where each grows, the caps.
        check( cropErrors() == 0 && vergeErrors() == 0 && cropLines().size() > 60 && vergeLines().size() > 60,
               "data/crops.txt and data/verge.txt read without errors" );
        auto ctxOf = [&]( const char *country, const char *region, ClimateE climate, float altitude = 0.0f )
        {
            const CountryInfo &ci = countryInfo( country );
            LifeContext        ctx;
            ctx.m_country = country;
            ctx.m_is = countryPlace( country );
            ctx.m_is = countryPlace( country, region );
            ctx.m_region = region;
            ctx.m_fleet = ci.m_fleet;
            ctx.m_climate = climate;
            ctx.m_altitude = altitude;
            return ctx;
        };
        // What grows (by the name of its look) at a place in a month; the lines' shares.
        auto grows = [&]( const std::vector<PlantLine> &lines, const LifeContext &ctx, int month, bool water, const char *look )
        {
            const PlantChoice ch = plantsFor( lines, ctx, month, water );
            for ( const PlantLine *l : ch.m_lines )
                if ( std::string( l->m_crop ? cropLooks()[static_cast<size_t>( l->m_look )].m_name
                                            : plantLooks()[static_cast<size_t>( l->m_look )].m_name ) == look )
                    return true;
            return false;
        };
        // Every place with fields gets a crop or bare earth in every month.
        int  places = 0, empty = 0;
        for ( int b = 0; b < biomeCount(); ++b )
        {
            const BiomeDef &d = biomeDef( static_cast<BiomeE>( b ) );
            if ( !d.m_country || d.m_underwater || !( d.m_surface.m_fields > 0.0f ) ) continue;
            ++places;
            LifeContext ctx = ctxOf( d.m_country, d.m_region, d.m_climate, d.m_altitude );
            ctx.m_is = d.m_is;
            for ( int m = 0; m < 12; ++m )
                if ( plantsFor( cropLines(), ctx, m, false ).m_total <= 0.0f ) ++empty;
        }
        std::printf( "      %d places have fields; %d place-months without a crop\n", places, empty );
        check( places > 60 && empty == 0, "every place with fields gets a crop or bare earth in every month" );
        const LifeContext spain = ctxOf( "SPAIN", "", ClimateE::TEMPERATE ), provence = ctxOf( "FRANCE", "PROVENCE", ClimateE::TEMPERATE ),
                          dutch = ctxOf( "NETHERLANDS", "", ClimateE::TEMPERATE ), malay = ctxOf( "MALAYSIA", "", ClimateE::TROPICAL ),
                          malayDry = ctxOf( "MALAYSIA", "", ClimateE::ARID ), norway = ctxOf( "NORWAY", "", ClimateE::COLD ),
                          ukraine = ctxOf( "UKRAINE", "", ClimateE::TEMPERATE ), jalisco = ctxOf( "MEXICO", "JALISCO", ClimateE::ARID ),
                          germany = ctxOf( "GERMANY", "BAVARIA", ClimateE::TEMPERATE ), france = ctxOf( "FRANCE", "BRITTANY", ClimateE::TEMPERATE );
        bool never = true, ever = true;
        for ( int m = 0; m < 12; ++m )
        {
            never = never && !grows( cropLines(), spain, m, false, "tulips" ) && !grows( cropLines(), norway, m, false, "sunflowers" ) &&
                    !grows( cropLines(), malayDry, m, false, "oil_palms" ) && !grows( cropLines(), france, m, false, "agave" ) &&
                    !grows( cropLines(), germany, m, false, "olives" ) && !grows( cropLines(), spain, m, false, "agave" );
            if ( m <= 4 || m >= 8 ) never = never && !grows( cropLines(), provence, m, false, "lavender" );
            if ( m >= 11 || m <= 1 ) never = never && !grows( cropLines(), france, m, false, "wheat" ) && !grows( cropLines(), france, m, false, "maize" );
        }
        ever = grows( cropLines(), provence, 6, false, "lavender" ) && grows( cropLines(), dutch, 3, false, "tulips" ) &&
               grows( cropLines(), ukraine, 6, false, "sunflowers" ) && grows( cropLines(), malay, 5, false, "oil_palms" ) &&
               grows( cropLines(), jalisco, 5, false, "agave" ) && grows( cropLines(), germany, 3, false, "rapeseed" ) &&
               grows( cropLines(), france, 5, false, "wheat" ) && grows( cropLines(), france, 8, false, "stubble_round" ) &&
               grows( cropLines(), france, 8, false, "maize" ) && grows( cropLines(), france, 0, false, "ploughed" ) &&
               grows( cropLines(), spain, 1, false, "olives" );
        check( never, "no crop where it does not belong: no tulips in Spain, no lavender in winter, no oil palms in the arid" );
        check( ever, "lavender in Provence in July, tulips in April, sunflowers in Ukraine, agave in Jalisco, rapeseed in Germany in spring" );
        const LifeContext iceland = ctxOf( "ICELAND", "", ClimateE::COLD ), scotland = ctxOf( "SCOTLAND", "", ClimateE::TEMPERATE ),
                          texas = ctxOf( "USA", "TEXAS", ClimateE::ARID ), egypt = ctxOf( "EGYPT", "", ClimateE::ARID ),
                          india = ctxOf( "INDIA", "KERALA", ClimateE::TROPICAL ), kenya = ctxOf( "KENYA", "", ClimateE::TROPICAL ),
                          brazil = ctxOf( "BRAZIL", "", ClimateE::TROPICAL );
        check( grows( vergeLines(), iceland, 6, false, "lupin_blue" ) && grows( vergeLines(), scotland, 7, false, "heather" ) &&
                   grows( vergeLines(), texas, 3, false, "lupin_blue" ) && grows( vergeLines(), kenya, 7, false, "grass_gold" ) &&
                   grows( vergeLines(), brazil, 5, false, "fern" ) && grows( vergeLines(), iceland, 6, false, "cotton_grass" ) &&
                   grows( vergeLines(), france, 4, false, "flowers_red" ) && grows( vergeLines(), egypt, 5, true, "papyrus" ) &&
                   grows( vergeLines(), india, 5, true, "lotus" ) && grows( vergeLines(), france, 6, true, "lilies" ) &&
                   grows( vergeLines(), germany, 6, true, "cattails" ),
               "lupins in Iceland, heather in Scotland, bluebonnets in Texas, golden grass in Kenya, ferns in Brazil, papyrus, lotus, lilies" );
        check( !grows( vergeLines(), spain, 7, false, "heather" ) && !grows( vergeLines(), norway, 7, true, "papyrus" ) &&
                   !grows( vergeLines(), scotland, 1, false, "flowers_red" ) && !grows( vergeLines(), iceland, 6, true, "lotus" ),
               "no heather in Spain, no papyrus in Norway, no poppies in January" );
        // The shapes are a few triangles each, and the scatter keeps to its rules.
        size_t most = 0;
        for ( size_t l = 0; l < plantLooks().size(); ++l )
        {
            MeshBuilder m;
            plantAppend( m, static_cast<int>( l ), Vector3{ 0, 0, 0 }, 0.0f, 1.0f, 1 );
            most = std::max( most, m.triangleCount() );
        }
        check( most > 0 && most <= 28, "every plant is a few triangles" );
        bool keepsOff = true, near = true;
        int  placed = 0, perChunk = 0;
        {
            VergeCell cell;
            cell.m_seed = 7;
            cell.m_choice = plantsFor( vergeLines(), france, 5, false );
            cell.m_free = []( float u, float d ) { return !( u < 2.5f && d < 4.0f ); };   // a patch of a scene
            std::vector<std::pair<float, float>> asked;
            cell.m_ground = [&]( float u, float d )
            {
                asked.emplace_back( u, d );
                return Vector3{ u, 0.0f, d };
            };
            int left = VergeMaxPlants;
            for ( long j = 0; j < 32 && left > 0; ++j )
            {
                MeshBuilder m;
                cell.m_segment = j;
                const int n = vergeScatter( cell, m, left );
                left -= n;
                placed += n;
            }
            perChunk = placed;
            for ( const auto &[u, d] : asked )
            {
                keepsOff = keepsOff && !( u < 2.5f && d < 4.0f ) && d >= VergeNear - 1e-4f;
                near = near && d <= VergeReach + 1e-4f;
            }
            MeshBuilder none;
            VergeCell   zero = cell;
            zero.m_choice = PlantChoice{};
            check( vergeScatter( zero, none, 10 ) == 0 && vergeScatter( cell, none, 0 ) == 0, "no plants where nothing grows or no room is left" );
        }
        std::printf( "      %d plants in 32 cells of a spring verge in France (cap %d)\n", placed, VergeMaxPlants );
        check( placed > 40 && perChunk <= VergeMaxPlants && keepsOff && near,
               "plants keep off the shoulder, the patches of the life scenes and stay within the verge, and the cap holds" );
    }
    {   // Shops: the words have their letters, every part of the world has shops in its own language, both copies keep to
        // their budgets and nothing sticks out further than the pavement allows.
        check( shopErrors() == 0 && shopWordCount() > 600, "data/shops.txt and shop-words.txt read without errors" );
        size_t heaviest = 0, farthest = 0, total = 0, built = 0;
        float  deepest = 0.0f;
        std::set<std::string> languages;
        bool   everywhere = true;
        std::map<std::string, std::string> spoken;   // of the last shop of a country: its first language
        for ( int b = 0; b < biomeCount(); ++b )
        {
            const BiomeDef &place = biomeDef( static_cast<BiomeE>( b ) );
            if ( !place.m_country ) continue;
            for ( uint64_t i = 0; i < 40; ++i )
            {
                ShopFront shop;
                shop.m_seed = i * 977 + static_cast<uint64_t>( b );
                shop.m_place = &place;
                const ShopChoice choice = shopChoice( shop );
                everywhere = everywhere && !choice.m_word.empty();
                languages.insert( choice.m_lang );
                spoken[place.m_country] = choice.m_lang;
                MeshBuilder near, far;
                buildShop( shop, near, far );
                buildShopGoods( shop, near );
                heaviest = std::max( heaviest, near.triangleCount() );
                farthest = std::max( farthest, far.triangleCount() );
                total += near.triangleCount();
                ++built;
                for ( size_t v = 0; v < near.positions().size(); v += 3 )
                    if ( near.positions()[v + 1] < 2.0f ) deepest = std::max( deepest, near.positions()[v] );
            }
        }
        std::printf( "      %zu shop words in %zu languages; near %zu triangles at most, %zu on average, far %zu; goods %.2f m out\n",
                     shopWordCount(), languages.size(), heaviest, total / built, farthest, static_cast<double>( deepest ) );
        check( everywhere && languages.size() > 35, "every country's shops have a word in its language" );
        // Countries without a line of their own have that of their part of the world, not the one for all places.
        check( spoken["RUSSIA"] == "ru" && spoken["USA"] == "usen" && spoken["ENGLAND"] == "uken" &&
                   spoken["AUSTRALIA"] == "aus" && spoken["COLOMBIA"] == "es",
               "a line for a part of the world counts before the line for all places" );
        check( heaviest <= ShopNearBudget && total / built <= 450 && farthest <= ShopFarBudget, "shops keep to their triangle budgets" );
        check( deepest < 1.45f, "goods and posts leave the pavement free" );
    }

    {   // Shop signs are in the language of the country: who had a neighbour's words has its own now.
        std::map<std::string, std::set<std::string>> heard;   // per country and per place: the words and languages seen
        std::map<std::string, std::set<std::string>> words;
        for ( int b = 0; b < biomeCount(); ++b )
        {
            const BiomeDef &place = biomeDef( static_cast<BiomeE>( b ) );
            if ( !place.m_country ) continue;
            for ( uint64_t i = 0; i < 60; ++i )
            {
                ShopFront shop;
                shop.m_seed = i * 7919 + static_cast<uint64_t>( b );
                shop.m_place = &place;
                const ShopChoice choice = shopChoice( shop );
                for ( const std::string &key : { std::string( place.m_country ), std::string( place.m_name ),
                                                 std::string( place.m_name ) + ", " + place.m_country } )
                {
                    heard[key].insert( choice.m_lang );
                    words[key].insert( choice.m_word );
                }
            }
        }
        const std::pair<const char *, const char *> expected[] = {
            { "ESTONIA", "et" }, { "LATVIA", "lv" },   { "LITHUANIA", "lt" }, { "GEORGIA", "ka" }, { "ARMENIA", "hy" },
            { "AZERBAIJAN", "az" }, { "ICELAND", "is" }, { "MEXICO", "mx" }, { "BRAZIL", "ptbr" }, { "AUSTRIA", "deat" },
            { "BARCELONA", "ca" }, { "MADRID", "eses" }, { "VALENCIA, SPAIN", "eses" }, { "BRASILIA", "ptbr" },
            { "CONNEMARA", "ga" }, { "VALLETTA", "mt" }, { "MUMBAI", "mr" }, { "TIBET", "bo" }, { "DARJEELING", "ne" },
            { "DUBLIN", "uken" }, { "PARIS", "fr" }, { "LISBON", "pt" } };
        bool own = true;
        for ( const auto &[key, lang] : expected )
        {
            const bool right = heard[key] == std::set<std::string>{ lang };
            if ( !right ) std::printf( "      %s does not write %s\n", key, lang );
            own = own && right;
        }
        check( own, "the shops of a country write its own language" );
        check( words["SPAIN"].count( "ABARROTES" ) == 0 && words["SPAIN"].count( "TAQUERÍA" ) == 0 &&
                   words["ARGENTINA"].count( "ABARROTES" ) == 0 && words["BRAZIL"].count( "TALHO" ) == 0,
               "no shop carries a word of another country" );
    }

    {   // Dwellings' ground floors: every place has a line, a house is of one piece, budgets and reach.
        check( homeErrors() == 0, "the home lines of data/shops.txt read without errors" );
        size_t heaviest = 0, farthest = 0;
        float  wallOut = 0.0f, lowOut = 0.0f, thingOut = 0.0f, across = 0.0f;
        bool   everywhere = true, onePiece = true;
        std::set<std::string> doors, windows;
        for ( int b = 0; b < biomeCount(); ++b )
        {
            const BiomeDef &place = biomeDef( static_cast<BiomeE>( b ) );
            if ( !place.m_country ) continue;
            for ( uint64_t i = 0; i < 60; ++i )
            {
                HomeFront home;
                home.m_bay.m_seed = i * 977 + static_cast<uint64_t>( b );
                home.m_bay.m_place = &place;
                home.m_bay.m_width = 4.0f + 9.0f * static_cast<float>( i % 7 ) / 6.0f;
                home.m_house = i / 3 * 7919 + static_cast<uint64_t>( b );
                home.m_role = static_cast<HomeBayE>( i % 3 );
                const HomeChoice choice = homeChoice( home );
                everywhere = everywhere && !choice.m_door.empty();
                doors.insert( choice.m_door );
                windows.insert( choice.m_window );
                HomeFront other = home;
                other.m_bay.m_seed += 1;
                onePiece = onePiece && homeChoice( other ).m_window == choice.m_window && homeChoice( other ).m_door == choice.m_door;
                MeshBuilder near, far, things;
                buildHome( home, near, far );
                buildHomeThings( home, things );
                heaviest = std::max( heaviest, near.triangleCount() + things.triangleCount() );
                farthest = std::max( farthest, far.triangleCount() );
                // The wall faces +x, so x is how far a vertex stands out and z runs along the front.
                for ( const MeshBuilder *m : { &near, &things } )
                    for ( size_t v = 0; v < m->positions().size(); v += 3 )
                    {
                        const float x = m->positions()[v], y = m->positions()[v + 1];
                        if ( m == &things )
                            thingOut = std::max( thingOut, x );
                        else if ( y < 0.5f )
                            lowOut = std::max( lowOut, x );
                        else
                            wallOut = std::max( wallOut, x );
                        across = std::max( across, std::abs( m->positions()[v + 2] ) - home.m_bay.m_width * 0.5f );
                    }
            }
        }
        std::printf( "      homes: near %zu triangles at most, far %zu; out %.2f m, steps %.2f, things %.2f, past the bay %.2f\n",
                     heaviest, farthest, static_cast<double>( wallOut ), static_cast<double>( lowOut ),
                     static_cast<double>( thingOut ), static_cast<double>( across ) );
        check( everywhere && doors.size() == 7 && windows.size() == 6, "every place has a home line, all kinds occur" );
        check( onePiece, "the bays of a house share its door and windows" );
        check( heaviest <= HomeNearBudget && farthest <= HomeFarBudget, "dwellings keep to their triangle budgets" );
        check( wallOut <= 0.36f && lowOut <= 0.6f && thingOut <= 0.6f && across <= 0.0f,
               "dwellings leave the pavement and their neighbours free" );
    }

    {   // Clean or worn (data/upkeep.txt): every place has values, and wear stays off panes and lamps.
        check( upkeepErrors() == 0, "data/upkeep.txt reads without errors" );
        bool ranged = true, shares = true;
        for ( int b = 0; b < biomeCount(); ++b )
        {
            const Upkeep &u = upkeepOf( biomeDef( static_cast<BiomeE>( b ) ) );
            for ( float w : u.m_wall ) ranged = ranged && w >= 0.0f && w <= 1.0f;
            ranged = ranged && u.m_fresh >= 0.4f && u.m_fresh <= 1.0f && u.m_carShare >= 0.0f && u.m_carShare <= 1.0f &&
                     u.m_carAmount >= 0.0f && u.m_carAmount <= CarDirtMost;
            // The fresh houses and the worn ones add up to all of them.
            int fresh = 0;
            for ( uint64_t h = 0; h < 400; ++h ) fresh += upkeepHouse( u, hash64( h ), true ).fresh();
            shares = shares && static_cast<float>( fresh ) / 400.0f >= u.m_fresh - 0.09f;
        }
        check( ranged, "every place has its upkeep in range" );
        check( shares, "as many houses stay fresh as a place says, or more" );
        auto of = []( const char *id ) -> const Upkeep & { return upkeepOf( biomeDef( static_cast<BiomeE>( biomeId( id ) ) ) ); };
        const auto wall = [&]( const char *id, WearE k ) { return of( id ).m_wall[static_cast<size_t>( k )]; };
        check( wall( "SWISS_ALPS", WearE::DUST ) < wall( "CAIRO", WearE::DUST ), "Switzerland is cleaner than Cairo" );
        check( wall( "VENICE", WearE::DAMP ) > wall( "MADRID", WearE::DAMP ), "Venice is damper than Madrid" );

        const Color keys[3] = { { 220, 200, 160, 255 }, { 120, 60, 50, 255 }, { 240, 240, 240, 255 } };
        MeshBuilder house;
        house.quad( { 0, 0, 0 }, { 4, 0, 0 }, { 4, 3, 0 }, { 0, 3, 0 }, keyA() );   // the wall
        house.pane( { 1, 1, 0.01f }, { 2, 1, 0.01f }, { 2, 2, 0.01f }, { 1, 2, 0.01f }, keyC(), true, 3 );
        house.quad( { 3, 1, 0.01f }, { 3.5f, 1, 0.01f }, { 3.5f, 2, 0.01f }, { 3, 2, 0.01f }, keys[2], Mat{ 1.0f, 0.0f } );
        MeshBuilder chunk;
        chunk.append( house, Vector3{}, 0.0f, 1.0f, 1.0f, keys );
        const size_t triangles = chunk.triangleCount();
        HouseWear    worn;
        worn.m_level[0] = worn.m_level[1] = worn.m_level[3] = 2;
        chunk.wear( 0, &house, 0.0f, worn, true );
        bool walls = true, clean = true;
        for ( size_t v = 0; v < chunk.vertexCount(); ++v )
        {
            float emissive = 0.0f, gloss = 0.0f;
            Color colour{};
            chunk.vertexLook( v, emissive, gloss, colour );
            if ( v < 6 )
                walls = walls && emissive >= WornBase;
            else
                clean = clean && emissive < WornBase && colour.a == 255;
        }
        check( walls, "a wall's wear is coded into its vertices" );
        check( clean, "no wear lies on a pane or a glowing face" );
        check( chunk.triangleCount() == triangles, "wear adds no triangle" );
        const CarDirt dirt = upkeepCars( of( "CAIRO" ), 0.0f );
        check( upkeepCarGrime( dirt, 5, 9.0f, 0.0f ) <= CarDirtMost, "no car is dirtier than its paint can bear" );
    }

    {   // End walls: every place with a line, budgets, nothing further out than 0.35 m or beyond the face.
        check( endWallErrors() == 0, "data/walls.txt reads without errors" );
        std::vector<const BiomeDef *> towns;
        bool                          everywhere = true;
        for ( int b = 0; b < biomeCount(); ++b )
        {
            const BiomeDef &place = biomeDef( static_cast<BiomeE>( b ) );
            if ( !place.m_country ) continue;
            int sum = 0;
            for ( int w : endKinds( place ) ) sum += w;
            everywhere = everywhere && sum > 0;
            if ( placeStyles( place ).m_any ) towns.push_back( &place );
        }
        size_t heaviest = 0, farthest = 0, walled = 0, ends = 0;
        float  out = 0.0f, past = 0.0f;
        std::string        worst;
        std::set<EndKindE> kinds;
        std::set<const DataShape *> seen;
        for ( const BuildingStyle *style : buildingStyles() )
            for ( const auto &which : style->m_shapes )
            {
                const DataShape *shape = nullptr;
                for ( const DataShape &d : dataShapes() )
                    if ( d.m_name == landmarkName( which.first ) ) shape = &d;
                if ( !shape || style->m_lot == 0 || !seen.insert( shape ).second ) continue;
                MeshBuilder            mesh;
                std::vector<PartModel> parts;
                buildDataShape( mesh, *shape, &parts );
                const HouseEnds house = endsOf( mesh );
                for ( int end = 0; end < 2; ++end )
                {
                    const EndFace &face = house.m_end[end];
                    ++ends;
                    if ( face.m_columns == 0 ) continue;
                    ++walled;
                    const float left = face.m_left, right = left + static_cast<float>( face.m_columns ) * EndCell;
                    const float height = static_cast<float>( face.m_rows ) * EndCell;
                    // Two dozen towns for each end, others for the next: together the houses meet every town.
                    const size_t step = std::max<size_t>( 3, towns.size() / 24 );
                    for ( size_t t = ends % step; t < towns.size(); t += step )
                    {
                        EndSite site;
                        site.m_origin = Vector3{ 0.0f, 0.0f, face.m_side * face.m_plane };
                        site.m_out = Vector3{ 0.0f, 0.0f, face.m_side };
                        site.m_place = towns[t];
                        site.m_seed = hash64( t * 977 + ends );
                        site.m_shops = ( t & 1 ) != 0;
                        MeshBuilder    near, far;
                        const EndKindE kind = buildEndWall( house, end, site, near, far );
                        if ( kind != EndKindE::COUNT ) kinds.insert( kind );
                        heaviest = std::max( heaviest, near.triangleCount() );
                        farthest = std::max( farthest, far.triangleCount() );
                        for ( const MeshBuilder *m : { &near, &far } )
                            for ( size_t i = 0; i + 2 < m->positions().size(); i += 3 )
                            {
                                const float x = m->positions()[i], y = m->positions()[i + 1], z = m->positions()[i + 2];
                                out = std::max( out, face.m_side * z - face.m_plane );
                                const float over = std::max( { left - x, x - right, y - height, -y - 0.45f } );   // (a plinth goes into the ground)
                                if ( over > past )
                                {
                                    past = over;
                                    worst = shape->m_name + " in " + towns[t]->m_name + ", wall " + std::to_string( static_cast<int>( kind ) );
                                }
                            }
                    }
                }
            }
        std::printf( "      end walls: %zu of %zu ends, near %zu triangles at most, far %zu; out %.2f m, past the face %.2f (%s), %zu kinds\n",
                     walled, ends, heaviest, farthest, out, past, worst.c_str(), kinds.size() );
        check( everywhere, "every place has a wall line" );
        check( walled > ends / 2 && kinds.size() >= 10, "house ends are found and dressed in many ways" );
        check( heaviest <= EndNearBudget && farthest <= EndFarBudget, "end walls keep to their triangle budgets" );
        check( out <= 0.36f && past <= 0.05f, "end walls stay on their own face" );
    }

    {   // How the towns are built: the lines read, the houses of closed rows fit their lots, their fronts leave the shops room.
        check( architectureErrors() == 0 && !buildingStyles().empty(), "data/architecture.txt reads without errors" );
        bool   fits = true, flat = true, light = true, painted = true;
        size_t heaviest = 0;
        for ( const BuildingStyle *style : buildingStyles() )
            for ( const auto &which : style->m_shapes )
            {
                const DataShape *shape = nullptr;
                for ( const DataShape &d : dataShapes() )
                    if ( d.m_name == landmarkName( which.first ) ) shape = &d;
                if ( !shape ) continue;   // (one of the compiled landmarks)
                MeshBuilder            mesh;
                std::vector<PartModel> parts;
                buildDataShape( mesh, *shape, &parts );
                Vector3 lo{}, hi{}, all0{}, all1{};
                if ( !mesh.baseBox( 0.3f, lo, hi ) || !mesh.bounds( all0, all1 ) )
                {
                    std::printf( "      %s has no foot\n", shape->m_name.c_str() );
                    fits = false;
                    continue;
                }
                const float half = static_cast<float>( style->m_lot ) * SegmentLength * 0.5f;
                if ( half > 0.0f && ( std::abs( hi.z - half ) > 0.05f || std::abs( lo.z + half ) > 0.05f ||
                                      all1.z > half + 0.06f || all0.z < -half - 0.06f ) )
                {
                    std::printf( "      %s: foot z %.2f to %.2f, all z %.2f to %.2f, its lot %.1f\n", shape->m_name.c_str(), lo.z,
                                 hi.z, all0.z, all1.z, half * 2.0f );
                    fits = false;
                }
                // Up to 4.2 m nothing stands out of the front, where the shops go.
                float                     out = 0.0f;
                const std::vector<float> &at = mesh.positions();
                for ( size_t i = 0; i + 2 < at.size(); i += 3 )
                    if ( at[i + 1] < 4.15f ) out = std::max( out, at[i] - hi.x );
                if ( out > 0.12f )
                {
                    std::printf( "      %s stands %.2f m out of its front below 4.2 m\n", shape->m_name.c_str(), out );
                    flat = false;
                }
                // A key colour that was darkened as if it were a plain one: magenta, cyan or yellow in the street.
                bool torn = false;
                for ( size_t v = 0; v + 3 < mesh.colors().size(); v += 4 )
                {
                    const unsigned char *c = mesh.colors().data() + v;
                    torn = torn || ( c[1] == 0 && c[0] == c[2] && c[0] > 1 ) || ( c[0] == 0 && c[1] == c[2] && c[1] > 1 ) ||
                           ( c[2] == 0 && c[0] == c[1] && c[0] > 1 );
                }
                if ( torn ) std::printf( "      %s has a torn key colour\n", shape->m_name.c_str() );
                painted = painted && !torn;
                // Round wheels of what is parked before them, round bicycles and animals: a fifth more than boxes and
                // octagons. Who stands at its door is as round as anybody beside the road, and counted on top.
                size_t people = 0;
                for ( std::string_view l : shape->m_lines ) people += l.find( "person " ) != std::string_view::npos ? 1 : 0;
                const size_t tris = mesh.triangleCount(), most = ( all1.y > 34.0f ? 1800 : 1300 ) + 1600 * people;
                heaviest = std::max( heaviest, tris );
                if ( tris > most )
                {
                    std::printf( "      %s has %zu triangles (at most %zu)\n", shape->m_name.c_str(), tris, most );
                    light = false;
                }
            }
        std::printf( "      %zu lines of architecture, the heaviest building %zu triangles\n", buildingStyles().size(), heaviest );
        check( fits, "the houses of closed rows fill their lots exactly" );
        check( flat, "the fronts of town buildings leave the shops their place" );
        check( light, "town buildings keep to their budget of triangles" );
        check( painted, "town buildings take the colours of their street all over" );
        const auto styled = []( const char *place )
        {
            for ( int b = 0; b < biomeCount(); ++b )
            {
                const BiomeDef &d = biomeDef( static_cast<BiomeE>( b ) );
                if ( d.m_name && std::string( d.m_name ) == place ) return placeStyles( d ).m_any;
            }
            return false;
        };
        check( styled( "PARIS" ) && styled( "BANGKOK" ), "Paris and Bangkok are built in their own way" );
    }
    {   // The sounds of the places: the table reads, every country hears what belongs to it, the same road the same sounds.
        check( soundErrors() == 0 && soundLines().size() > 40, "data/sounds.txt reads without errors" );
        bool all = true, bounds = true;
        for ( int k = 0; k < SoundCount; ++k )
        {
            const SoundE s = static_cast<SoundE>( k );
            all = all && soundByName( soundName( s ) ) == s &&
                  std::any_of( soundLines().begin(), soundLines().end(),
                               [s]( const SoundLine &l ) { return l.m_sound == s; } );
        }
        check( all, "every sound of the places has its name and a line that puts it somewhere" );
        const auto heard = []( const char *place, SoundE sound )
        {
            for ( int b = 0; b < biomeCount(); ++b )
            {
                const BiomeDef &d = biomeDef( static_cast<BiomeE>( b ) );
                if ( !d.m_name || std::string( d.m_name ) != place ) continue;
                const SoundPlace p = soundPlaceOf( d );
                return std::any_of( soundLines().begin(), soundLines().end(),
                                    [&]( const SoundLine &l ) { return l.m_sound == sound && soundFits( l, p ); } );
            }
            return false;
        };
        check( heard( "MARRAKECH", SoundE::CALL ) && heard( "ISTANBUL", SoundE::CALL ) && !heard( "ROME", SoundE::CALL ) &&
                   !heard( "BALI", SoundE::CALL ) && !heard( "SAHARA DUNES", SoundE::CALL ),
               "a call from a minaret in Marrakech and Istanbul, none in Rome, on Bali or among the dunes" );
        check( heard( "KYOTO", SoundE::TEMPLE_BELL ) && !heard( "PARIS", SoundE::TEMPLE_BELL ) &&
                   heard( "ROME", SoundE::CHURCH_BELLS ) && !heard( "KYOTO", SoundE::CHURCH_BELLS ) &&
                   heard( "BALI", SoundE::GAMELAN ) && heard( "SAHARA DUNES", SoundE::DESERT_WIND ),
               "temple bells in Kyoto, church bells in Rome, gamelan on Bali, wind over the Sahara" );
        const SoundPlace town = []
        {
            for ( int b = 0; b < biomeCount(); ++b )
            {
                const BiomeDef &d = biomeDef( static_cast<BiomeE>( b ) );
                if ( d.m_name && std::string( d.m_name ) == "MARRAKECH" ) return soundPlaceOf( d );
            }
            return SoundPlace{};
        }();
        const auto placeAt = [&]( double ) -> const SoundPlace & { return town; };
        std::vector<SoundSource> one, two, part;
        soundSources( 77, 0.0, 30000.0, placeAt, one );
        soundSources( 77, 0.0, 30000.0, placeAt, two );
        soundSources( 77, 10000.0, 12000.0, placeAt, part );
        bool same = !one.empty() && one.size() == two.size();
        for ( size_t i = 0; same && i < one.size(); ++i )
            same = one[i].m_id == two[i].m_id && one[i].m_s == two[i].m_s && one[i].m_off == two[i].m_off;
        for ( const SoundSource &a : part )
            same = same && std::any_of( one.begin(), one.end(), [&]( const SoundSource &b ) { return a.m_id == b.m_id; } );
        for ( const SoundSource &a : one )
            bounds = bounds && a.m_off >= SoundNearest && a.m_off <= SoundFarthest && a.m_loud > 0.0f && a.m_loud <= 1.0f &&
                     a.m_reach <= SoundReachMost && a.m_id != 0;
        check( same, "equal seed, equal places, however much of the road is asked for" );
        // Driving through: never more than three, never one of them twice, the levels within 0..1.
        SoundStage stage;
        int        most = 0;
        SoundEar   ear;
        ear.m_speed = 50.0f;
        ear.m_time = SoundDay | SoundPrayer;
        for ( double s = 0.0; s < 30000.0; s += 5.0 )
        {
            ear.m_s = s;
            const SoundFeeds &f = stage.update( one, ear );
            int               n = 0;
            for ( int i = 0; i < SoundSlots; ++i )
            {
                if ( !f[i].m_id ) continue;
                ++n;
                bounds = bounds && f[i].m_gain >= 0.0f && f[i].m_gain <= 1.0f && std::abs( f[i].m_pan ) <= 1.0f &&
                         f[i].m_pitch > 0.9f && f[i].m_pitch < 1.1f;
                for ( int j = 0; j < i; ++j ) bounds = bounds && f[j].m_sound != f[i].m_sound;
            }
            most = std::max( most, n );
        }
        check( bounds && most >= 1 && most <= SoundSlots, "at most three sources at a time, their levels within bounds" );
        std::printf( "      %zu lines of sounds, %zu sources in 30 km of Marrakech, at most %d at once\n", soundLines().size(),
                     one.size(), most );
    }
    {   // Every sound of the places synthesised offline: audible, never above -6 dBFS, silent again at the end.
        bool  loud = true, quiet = true, ends = true;
        float least = 1.0f, most = 0.0f;
        for ( int k = 0; k < SoundCount; ++k )
        {
            const std::vector<float> buf = Audio::renderPlaces( { static_cast<SoundE>( k ) }, 8.0f );
            float                    peak = 0.0f;
            for ( const float v : buf ) peak = std::max( peak, std::isfinite( v ) ? std::abs( v ) : 10.0f );
            least = std::min( least, peak );
            most = std::max( most, peak );
            loud = loud && peak > 0.02f;
            quiet = quiet && peak <= 0.5f;
            ends = ends && std::abs( buf[0] ) < 0.001f && std::abs( buf[buf.size() - 2] ) < 0.002f;
        }
        check( loud && quiet, "every sound of the places is heard and stays below -6 dBFS" );
        check( ends, "they start and end in silence" );
        std::printf( "      peaks of the places' sounds %.1f to %.1f dBFS\n", 20.0f * std::log10( least ),
                     20.0f * std::log10( most ) );
    }
    {   // The look of the streets (data/streetscape.txt): the lines read, lamps, furniture and trees keep their budgets.
        check( streetscapeErrors() == 0, "data/streetscape.txt reads without errors" );
        std::map<std::string, std::string> streets;   // of a country's last place: the shapes its pavements may have
        for ( int b = 0; b < biomeCount(); ++b )
        {
            const BiomeDef &place = biomeDef( static_cast<BiomeE>( b ) );
            if ( !place.m_country ) continue;
            std::set<int> shapes;
            for ( const FurnitureGroup &group : streetStyle( place ).m_furniture )   // (none at all in some old towns)
                shapes.insert( group.m_shapes.begin(), group.m_shapes.end() );
            std::string &all = streets[place.m_country];
            all.clear();
            for ( int shape : shapes ) all += std::to_string( shape ) + " ";
        }
        check( streets["USA"] != streets["GERMANY"] && streets["GERMANY"] != streets["RUSSIA"] &&
                   streets["USA"] != streets["AUSTRALIA"],
               "the pavements of the parts of the world have furniture of their own" );
        std::vector<LampLine> lamps;
        std::vector<int>      furniture;
        streetShapes( lamps, furniture );
        auto built = []( int variant )
        {
            MeshBuilder m;
            const long  shape = variant - compiledLandmarks();
            if ( shape >= 0 ) buildDataShape( m, dataShapes()[static_cast<size_t>( shape )] );
            return m;
        };
        bool   lampsFit = true, furnitureFits = true, treesFit = true;
        size_t heaviestLamp = 0, heaviestPiece = 0;
        for ( const LampLine &lamp : lamps )
        {
            const MeshBuilder m = built( lamp.m_shape );
            heaviestLamp = std::max( heaviestLamp, m.triangleCount() );
            // The light on the road lies where the lamp's glowing parts are.
            float  x = 0.0f;
            size_t n = 0;
            for ( size_t v = 0; v < m.vertexCount(); ++v )
                // (a twin lamp's second head behind the post does not light the road)
                if ( m.materials()[v * 2] > 0.5f && m.colors()[v * 4 + 2] == 1 && m.positions()[v * 3] > -0.3f )
                    x += m.positions()[v * 3], ++n;
            const bool fits = m.triangleCount() <= 260 && n > 0 && std::abs( x / static_cast<float>( n ) - lamp.m_reach ) < 0.8f;
            if ( !fits )
                std::printf( "      lamp %s: %zu triangles, light at %.2f, reach %.2f\n", landmarkName( lamp.m_shape ).c_str(),
                             m.triangleCount(), n ? static_cast<double>( x / static_cast<float>( n ) ) : -1.0,
                             static_cast<double>( lamp.m_reach ) );
            lampsFit = lampsFit && fits;
        }
        for ( int shape : furniture )
        {
            const MeshBuilder m = built( shape );
            heaviestPiece = std::max( heaviestPiece, m.triangleCount() );
            if ( m.triangleCount() > 900 )   // (round wheels, drums and pots close by)
            {
                std::printf( "      furniture %s: %zu triangles\n", landmarkName( shape ).c_str(), m.triangleCount() );
                furnitureFits = false;
            }
        }
        for ( int t = 0; t < static_cast<int>( TreeE::COUNT ); ++t )
        {
            if ( static_cast<TreeE>( t ) == TreeE::PALM ) continue;
            const MeshBuilder &near = streetTree( static_cast<TreeE>( t ), 2, false );
            const MeshBuilder &far = streetTree( static_cast<TreeE>( t ), 2, true );
            Vector3            lo, hi;
            // Over the road nothing hangs low: a crown reaches no further than the shoulder.
            const bool fits = near.triangleCount() >= 180 && near.triangleCount() <= StreetTreeBudget && far.triangleCount() <= 80 &&
                              near.bounds( lo, hi ) && hi.x < 3.8f && lo.x > -3.8f && lo.y > -0.01f;
            if ( !fits ) std::printf( "      tree %d: %zu / %zu triangles\n", t, near.triangleCount(), far.triangleCount() );
            treesFit = treesFit && fits;
        }
        std::printf( "      %zu lamps (heaviest %zu triangles), %zu pieces of furniture named (heaviest %zu)\n", lamps.size(),
                     heaviestLamp, furniture.size(), heaviestPiece );
        check( lampsFit && !lamps.empty(), "street lamps keep to their triangles and light where they hang" );
        check( furnitureFits && !furniture.empty(), "pavement furniture keeps to its triangles" );
        check( treesFit, "street trees keep to their triangles and off the road" );
        // The far copy of a street tree is as high and as wide as the close one; under snow a crown turns white on top and
        // keeps its green underneath.
        bool alike = true, white = true;
        for ( int t = 0; t < static_cast<int>( TreeE::COUNT ); ++t )
        {
            if ( static_cast<TreeE>( t ) == TreeE::PALM ) continue;
            for ( int v = 0; v < 3; ++v )
            {
                Vector3 nl{}, nh{}, fl{}, fh{};
                streetTree( static_cast<TreeE>( t ), v, false ).bounds( nl, nh );
                streetTree( static_cast<TreeE>( t ), v, true ).bounds( fl, fh );
                alike = alike && std::abs( fh.y - nh.y ) < 0.08f * nh.y && std::abs( ( fh.x - fl.x ) - ( nh.x - nl.x ) ) < 0.25f * ( nh.x - nl.x );
            }
            SeasonLook winter;
            winter.m_winter = 1.0f;
            const Color keys[3] = { { 80, 130, 50, 255 }, { 240, 150, 30, 255 }, { 255, 255, 255, 255 } };
            MeshBuilder snowed;
            snowed.append( streetTree( static_cast<TreeE>( t ), 1, false ), Vector3{}, 0.0f, 1.0f, 1.0f, keys, &winter );
            size_t pale = 0, green = 0;
            for ( size_t i = 0; i + 3 < snowed.colors().size(); i += 4 )
            {
                const int r = snowed.colors()[i], g = snowed.colors()[i + 1], b = snowed.colors()[i + 2];
                pale += r > 140 && g > 160 && b > 140 && b * 10 > g * 8;
                green += g > r + 12 && g > b + 12;
            }
            const size_t all = snowed.vertexCount();
            white = white && pale > all / 8 && green > all / 10;
            if ( !( pale > all / 8 && green > all / 10 ) ) std::printf( "      tree %d in snow: %zu white, %zu green of %zu\n", t, pale, green, all );
        }
        check( alike, "a street tree does not change its size where the far copy takes over" );
        check( white, "snow lies on top of the crowns and leaves them green underneath" );
    }
    {   // Round trees close by: each within its budget, above the ground and no wider than the form that keeps it off the
        // road; from afar the lighter forms stay as they were.
        Models models;
        models.buildPropModels();
        const auto reach = []( const MeshBuilder &m )
        {
            Vector3 lo{}, hi{};
            m.bounds( lo, hi );
            return std::max( { -lo.x, hi.x, -lo.z, hi.z } );
        };
        bool   budgets = true, grounded = true, narrow = true;
        size_t round = 0;
        for ( int k = 0; k < static_cast<int>( PropKindE::COUNT ); ++k )
        {
            const auto   kind = static_cast<PropKindE>( k );
            const bool   small = kind == PropKindE::BUSH || kind == PropKindE::SHRUB || kind == PropKindE::FLOWER_BUSH ||
                               kind == PropKindE::HEDGE || kind == PropKindE::FERN || kind == PropKindE::REEDS ||
                               kind == PropKindE::GRASS_TUFT || kind == PropKindE::LUPIN;
            for ( uint64_t v = 0; v < 8 && v == models.variantIndex( kind, v ); ++v )
            {
                const MeshBuilder &near = models.propRound( kind, v );
                const MeshBuilder &old = models.prop( kind, v );
                if ( &near == &old ) break;
                ++round;
                Vector3 lo{}, hi{};
                near.bounds( lo, hi );
                const bool fit = near.triangleCount() <= ( small ? BushBudget : TreeBudget );
                const bool low = lo.y > -0.05f;
                const bool thin = reach( near ) <= reach( old ) * 1.1f + 0.45f;
                std::printf( "      tree prop %2d.%d: %3zu -> %3zu triangles (far %3zu), reach %.1f -> %.1f m%s\n", k,
                             static_cast<int>( v ), old.triangleCount(), near.triangleCount(),
                             models.propFar( kind, v ).triangleCount(), static_cast<double>( reach( old ) ),
                             static_cast<double>( reach( near ) ), fit && low && thin ? "" : "  <-" );
                budgets = budgets && fit;
                grounded = grounded && low;
                narrow = narrow && thin;
            }
        }
        check( round > 60, "trees, palms and bushes have round forms close by" );
        check( budgets, "round trees and bushes keep to their triangles" );
        check( grounded, "no round tree reaches below the ground" );
        check( narrow, "no round tree reaches much further out than the form its place was measured by" );
    }
    {   // The species of data/flora.txt: every line reads, every species grows somewhere, each copy within its budget, and
        // the right trees in the right land.
        const auto &all = floraSpecies();
        check( floraErrors() == 0 && all.size() >= 45, "data/flora.txt reads without errors and has many species" );
        bool   planted = true, budgets = true, above = true;
        size_t most[3] = {}, sum[3] = {};
        const size_t limit[3] = { StreetTreeBudget, FloraMidBudget, FloraFarBudget };
        for ( size_t i = 0; i < all.size(); ++i )
        {
            if ( !floraPlanted( static_cast<int>( i ) ) ) std::printf( "      %s grows nowhere\n", all[i].m_name.c_str() ), planted = false;
            for ( int v = 0; v < FloraVariants; ++v )
                for ( int l = 0; l < 3; ++l )
                {
                    const MeshBuilder &m = floraMesh( static_cast<int>( i ), v, static_cast<FloraLodE>( l ) );
                    const size_t       n = m.triangleCount();
                    most[l] = std::max( most[l], n ), sum[l] += n;
                    Vector3 lo{}, hi{};
                    if ( n == 0 || n > limit[l] )
                        std::printf( "      %s copy %d: %zu triangles\n", all[i].m_name.c_str(), l, n ), budgets = false;
                    if ( !m.bounds( lo, hi ) || lo.y < -0.05f ) std::printf( "      %s reaches below the ground\n", all[i].m_name.c_str() ), above = false;
                }
        }
        const size_t meshes = all.size() * FloraVariants;
        std::printf( "      %zu species, triangles close %zu (most %zu), further %zu (%zu), afar %zu (%zu)\n", all.size(), sum[0] / meshes,
                     most[0], sum[1] / meshes, most[1], sum[2] / meshes, most[2] );
        check( planted, "every species grows somewhere" );
        check( budgets, "species keep to their triangles" );
        check( above, "no species reaches below the ground" );
        auto grows = [&]( BiomeE place, PropKindE prop, const char *name )
        {
            for ( const auto &[species, upTo] : floraAt( biomeDef( place ), prop ) )
                if ( all[static_cast<size_t>( species )].m_name == name ) return true;
            return false;
        };
        check( grows( BiomeE::MEADOW, PropKindE::BROADLEAF, "beech" ) && !grows( BiomeE::MEADOW, PropKindE::BROADLEAF, "mango" ),
               "beeches grow in Germany, mangoes do not" );
        check( floraByName( "jacaranda" ) >= 0 && floraByName( "nothing" ) == -1, "species are found by name" );
        // A southern spring is a northern autumn: what blossoms in May up north blossoms in November down south.
        BiomeE south = BiomeE::COUNT;
        for ( int b = 0; b < static_cast<int>( BiomeE::COUNT ) && south == BiomeE::COUNT; ++b )
        {
            GeoPoint at;
            if ( placeLocation( static_cast<BiomeE>( b ), at ) && at.m_lat < -20.0f ) south = static_cast<BiomeE>( b );
        }
        const FloraSpecies &jacaranda = all[static_cast<size_t>( floraByName( "jacaranda" ) )];
        auto                colour = [&]( BiomeE place, int month )
        {
            SeasonLook look;
            Color      keys[3] = {};
            floraColours( jacaranda, month, biomeDef( place ), look, 0.5f, keys );
            return keys[0];
        };
        check( south != BiomeE::COUNT && colour( BiomeE::MEADOW, 4 ).b > colour( BiomeE::MEADOW, 4 ).g &&
                   colour( south, 10 ).b > colour( south, 10 ).g && colour( south, 4 ).g > colour( south, 4 ).b,
               "a species blossoms in its hemisphere's spring" );
        // What a chunk of forest takes: the old general trees against the species that stand in for them.
        Models models;
        models.buildPropModels();
        size_t before[2] = {}, after[2] = {};
        for ( PropKindE kind : { PropKindE::BROADLEAF, PropKindE::PINE, PropKindE::OAK, PropKindE::SPRUCE } )
            for ( uint64_t v = 0; v < 2; ++v )
            {
                before[0] += models.prop( kind, v ).triangleCount();
                before[1] += models.propFar( kind, v ).triangleCount();
                for ( const auto &[species, upTo] : floraAt( biomeDef( BiomeE::MEADOW ), kind ) )
                {
                    const float n = static_cast<float>( floraAt( biomeDef( BiomeE::MEADOW ), kind ).size() );
                    after[0] += static_cast<size_t>( static_cast<float>( floraMesh( species, static_cast<int>( v ), FloraLodE::MID ).triangleCount() ) / n );
                    after[1] += static_cast<size_t>( static_cast<float>( floraMesh( species, static_cast<int>( v ), FloraLodE::FAR ).triangleCount() ) / n );
                }
            }
        std::printf( "      a tree of the meadows further out %zu -> %zu triangles, afar %zu -> %zu\n", before[0] / 8, after[0] / 8,
                     before[1] / 8, after[1] / 8 );
    }
    {   // Blossom keeps to its months, six months on south of the equator, for the trees along the streets too.
        const int joburg = biomeId( "JOHANNESBURG" ), kyoto = biomeId( "KYOTO" ), berlin = biomeId( "BLACK_FOREST" );
        check( joburg >= 0 && kyoto >= 0 && berlin >= 0, "the places of the blossom test are there" );
        const BiomeDef &south = biomeDef( static_cast<BiomeE>( joburg ) ), &japan = biomeDef( static_cast<BiomeE>( kyoto ) ),
                       &north = biomeDef( static_cast<BiomeE>( berlin ) );
        auto street = [&]( TreeE tree, int month, const BiomeDef &place )
        {
            SeasonLook look;
            return streetLeaf( tree, look, 1, month, place );
        };
        auto purple = []( Color c ) { return c.b > c.g + 30; };
        auto pink = []( Color c ) { return c.r > 200 && c.b > 150; };
        auto red = []( Color c ) { return c.r > c.g + 80; };
        check( purple( street( TreeE::JACARANDA, 10, south ) ) && !purple( street( TreeE::JACARANDA, 4, south ) ),
               "jacarandas are purple in Johannesburg in November, green in May" );
        check( pink( street( TreeE::CHERRY, 3, japan ) ) && !pink( street( TreeE::CHERRY, 9, japan ) ), "cherries blossom in Japan in April" );
        check( red( street( TreeE::FLAMETREE, 5, north ) ) && !red( street( TreeE::FLAMETREE, 11, north ) ), "flame trees flower in their summer" );
        const int almond = floraByName( "almond" ), chestnut = floraByName( "horse chestnut" );
        check( almond >= 0 && floraBlooms( floraSpecies()[static_cast<size_t>( almond )], 1, north ) &&
                   !floraBlooms( floraSpecies()[static_cast<size_t>( almond )], 6, north ) &&
                   floraBlooms( floraSpecies()[static_cast<size_t>( almond )], 7, south ),
               "almonds blossom in February, in August down south" );
        check( chestnut >= 0 && ( floraSpecies()[static_cast<size_t>( chestnut )].m_dotMonths & ( 1u << 4 ) ),
               "the horse chestnut lights its candles in May" );
        bool bare = true;
        for ( size_t i = 0; i < floraSpecies().size(); ++i )
            for ( int l = 0; l < 3; ++l )
            {
                const size_t       limit[3] = { TreeBudget, FloraMidBudget, FloraFarBudget };
                const MeshBuilder &m = floraBare( static_cast<int>( i ), 0, static_cast<FloraLodE>( l ) );
                Vector3            lo{}, hi{};
                if ( !floraSpecies()[i].m_evergreen )
                {
                    const bool fit = m.triangleCount() > 0 && m.triangleCount() <= limit[l] && m.bounds( lo, hi ) && lo.y > -0.05f;
                    if ( !fit ) std::printf( "      bare %s copy %d: %zu triangles, low %.2f\n", floraSpecies()[i].m_name.c_str(), l, m.triangleCount(), static_cast<double>( lo.y ) );
                    bare = bare && fit;
                }
            }
        check( bare, "bare trees keep to their triangles and stand on the ground" );
    }
    {   // Every country of the tour has a mix of its own trees and bushes.
        std::map<std::string, std::set<int>> mix;
        for ( int b = 0; b < biomeCount(); ++b )
        {
            const BiomeDef &place = biomeDef( static_cast<BiomeE>( b ) );
            LifeContext     ctx;
            lifeHere( ctx, place );
            if ( !ctx.m_country ) continue;
            auto &mine = mix[std::string( ctx.m_country )];
            for ( int prop = 0; prop < static_cast<int>( PropKindE::COUNT ); ++prop )
                for ( const auto &[species, sum] : floraAt( place, static_cast<PropKindE>( prop ) ) ) mine.insert( species ), (void)sum;
        }
        int poor = 0;
        for ( const auto &[country, species] : mix )
            if ( species.size() < 4 ) std::printf( "      %s: only %zu species\n", country.c_str(), species.size() ), ++poor;
        check( poor <= 0 && mix.size() > 100, "every country of the tour has at least 4 species" );
    }

    {   // What a chunk of forest takes: the heaviest of the first ten in a few wooded places, in June and in January.
        Models models;
        models.buildPropModels();
        const char *woods[] = { "BLACK_FOREST", "AUTUMN", "MEADOW", "FOREST", "TUSCANY" };
        for ( float date : { 0.45f, 0.04f } )
        {
            size_t most = 0, mostFar = 0, all = 0;
            for ( const char *name : woods )
            {
                const int id = biomeId( name );
                if ( id < 0 ) continue;
                TrackParams p;
                p.m_biome = id;
                Track t( 3, p );
                World w;
                w.init( &models );
                w.m_seasons.m_today = date;
                for ( long i = 0; i < 10; ++i )
                {
                    BakedChunk c;
                    c.m_index = i;
                    w.buildChunk( t, c );
                    const size_t common = c.m_ground.triangleCount() + c.m_props.triangleCount() + c.m_decals.triangleCount();
                    const size_t near = common + c.m_scenery.triangleCount(), far = common + c.m_sceneryFar.triangleCount();
                    most = std::max( most, near ), mostFar = std::max( mostFar, far ), all += near;
                }
            }
            std::printf( "      CHUNK date %.2f: heaviest %zu triangles up close, %zu from afar, mean %zu\n",
                         static_cast<double>( date ), most, mostFar, all / 50 );
            // At most a tenth more than before the new plants (4ff83d3, the same test there), and since the farmland
            // beside some of these woods (src/Fields.h) what its fields add: up to 2500 triangles up close, 700 from afar.
            // Where the wood comes up to the road (woodClose()) its first row stands there in the species' own form: 900 more.
            const size_t before = date > 0.2f ? 12101 : 11829;
            // (and 3600 up close, 300 from afar since the animals are round: 1200 triangles up close, 520 in a herd;
            // another 1500 for the people of the fields, rounder than they were)
            check( most > 0 && most <= before * 11 / 10 + 2500 + 900 + 3600 + 1500 && mostFar <= 7219 * 11 / 10 + 1300,
                   "the heaviest forest chunk grew by a tenth, its fields and its roadside trees at most" );
        }
    }
    {   // Street and village life: where each scene belongs, that it keeps off the road, the caps.
        check( lifeErrors() == 0 && lifeScenes().size() > 60, "data/life.txt reads without errors" );
        // Every region of the world has scenes: counted by the countries of the region, over the seasons.
        std::vector<int> perFleet( static_cast<size_t>( FleetE::COUNT ), 0 );
        for ( int i = 0; i < countryTableSize(); ++i )
        {
            const CountryInfo &ci = countryAt( i );
            for ( const LifeScene &sc : lifeScenes() )
                for ( uint8_t season : { LifeSpring, LifeSummer, LifeAutumn, LifeWinter } )
                {
                    LifeContext ctx;
                    ctx.m_fleet = ci.m_fleet;
                    ctx.m_country = ci.m_name;
                    ctx.m_is = countryPlace( ci.m_name );
                    ctx.m_season = season;
                    ctx.m_fresh = true;
                    if ( lifeBelongs( sc, ctx ) ) ++perFleet[static_cast<size_t>( ci.m_fleet )];
                }
        }
        bool fleets = true;
        for ( int n : perFleet ) fleets = fleets && n > 40;
        check( fleets, "every region of the world gets scenes" );
        auto has = [&]( LifeKindE kind, const char *country, uint8_t season )
        {
            const CountryInfo &ci = countryInfo( country );
            for ( const LifeScene &sc : lifeScenes() )
            {
                LifeContext ctx;
                ctx.m_fleet = ci.m_fleet;
                ctx.m_country = country;
                ctx.m_is = countryPlace( country );
                ctx.m_season = season;
                ctx.m_fresh = sc.m_water != 2;
                if ( sc.m_kind == kind && lifeBelongs( sc, ctx ) ) return true;
            }
            return false;
        };
        bool never = true;
        for ( uint8_t season : { LifeSpring, LifeSummer, LifeAutumn, LifeWinter } )
            never = never && !has( LifeKindE::CRICKET, "BRAZIL", season ) && !has( LifeKindE::CRICKET, "GERMANY", season ) &&
                    !has( LifeKindE::BASEBALL, "GERMANY", season ) && !has( LifeKindE::PETANQUE, "SPAIN", season ) &&
                    !has( LifeKindE::HURLING, "FRANCE", season ) && !has( LifeKindE::TAI_CHI, "JAPAN", season ) &&
                    !has( LifeKindE::TAKRAW, "BRAZIL", season ) && !has( LifeKindE::PADDY, "NORWAY", season );
        check( never, "a scene never comes where it does not belong: no cricket in Brazil, no hurling in France" );
        check( has( LifeKindE::CRICKET, "INDIA", LifeSummer ) && has( LifeKindE::BASEBALL, "JAPAN", LifeSummer ) &&
                   has( LifeKindE::PETANQUE, "FRANCE", LifeSummer ) && has( LifeKindE::HURLING, "IRELAND", LifeSummer ) &&
                   has( LifeKindE::TAKRAW, "THAILAND", LifeSummer ) && has( LifeKindE::KITES, "AFGHANISTAN", LifeSummer ) &&
                   has( LifeKindE::TAI_CHI, "CHINA", LifeSummer ) && has( LifeKindE::CAFE, "ITALY", LifeSummer ) &&
                   has( LifeKindE::STREET_FOOD, "VIETNAM", LifeSummer ) && has( LifeKindE::TEA_HOUSE, "TURKEY", LifeSummer ),
               "cricket in India, baseball in Japan, petanque in France, hurling in Ireland, takraw in Thailand, tea houses in Turkey" );
        bool seasons = true;
        for ( uint8_t season : { LifeSpring, LifeSummer, LifeAutumn } )
            seasons = seasons && !has( LifeKindE::ICE_HOCKEY, "CANADA", season ) && !has( LifeKindE::ICE_HOCKEY, "RUSSIA", season ) &&
                      ( season == LifeAutumn || !has( LifeKindE::GRAPE_HARVEST, "FRANCE", season ) );
        check( seasons && has( LifeKindE::ICE_HOCKEY, "CANADA", LifeWinter ) && has( LifeKindE::GRAPE_HARVEST, "FRANCE", LifeAutumn ) &&
                   !has( LifeKindE::SWIMMERS, "FRANCE", LifeWinter ) && has( LifeKindE::SWIMMERS, "FRANCE", LifeSummer ) &&
                   !has( LifeKindE::HAY_MAKING, "GERMANY", LifeWinter ) && has( LifeKindE::HAY_MAKING, "GERMANY", LifeSummer ),
               "no ice hockey in summer, the grape harvest in autumn, swimmers in summer, hay in summer" );
        {   // Where a scene is built: off the road, within its reach, never more people than the cap.
            bool        sound = true, nothingBehind = true;
            size_t      mostTriangles = 0;
            int         built = 0;
            float       sittingTop = 0.0f, standingTop = 0.0f, bentTop = 9.0f;
            for ( const LifeScene &sc : lifeScenes() )
            {
                if ( sc.m_kind >= LifeKindE::SELLERS ) continue;
                const LifeReach rc = lifeReach( sc.m_kind );
                MeshBuilder     things, people;
                LifeOut         out;
                out.m_things = &things;
                out.m_people = &people;
                LifeSite site;
                // Flat ground: x is away from the road (v), z along it (u).
                site.m_ground = []( float u, float v ) { return Vector3{ v, 0.0f, u }; };
                site.m_forward = Vector3{ 0.0f, 0.0f, 1.0f };
                site.m_outward = Vector3{ 1.0f, 0.0f, 0.0f };
                const std::vector<int> &of = sc.m_where.m_in.m_countries;
                site.m_ctx.m_country = of.empty() ? nullptr : countryAt( of[0] ).m_name;
                site.m_ctx.m_fleet = countryInfo( site.m_ctx.m_country ).m_fleet;
                site.m_ctx.m_is = countryPlace( site.m_ctx.m_country );
                site.m_ctx.m_winter = sc.m_seasons == LifeWinter;
                site.m_waterY = sc.m_place == LifePlaceE::WATER ? 0.4f : -1e9f;
                site.m_seed = 99;
                if ( !lifeBuild( sc, site, out ) ) continue;
                ++built;
                Vector3 lo{}, hi{}, plo{}, phi{};
                auto inside = [&]( Vector3 a, Vector3 z )
                {
                    const bool in = a.x >= -0.06f && z.x <= rc.m_depth + 3.0f + ( sc.m_kind == LifeKindE::KITES ? 12.0f : 0.0f ) &&
                                    a.z >= -rc.m_along * 0.5f - 3.0f && z.z <= rc.m_along * 0.5f + 3.0f;
                    if ( !in )
                        std::printf( "      %s reaches out of its room: away %.1f..%.1f (of %.1f), along %.1f..%.1f (of %.1f)\n",
                                     lifeKindName( sc.m_kind ), static_cast<double>( a.x ), static_cast<double>( z.x ),
                                     static_cast<double>( rc.m_depth ), static_cast<double>( a.z ), static_cast<double>( z.z ),
                                     static_cast<double>( rc.m_along ) );
                    return in;
                };
                if ( things.bounds( lo, hi ) ) sound = inside( lo, hi ) && sound;
                if ( people.bounds( plo, phi ) )
                {
                    sound = inside( plo, phi ) && sound;
                    if ( std::getenv( "SUNSTREAK_TEST_POSES" ) )
                        std::printf( "      %-14s feet at %.2f, heads at %.2f\n", lifeKindName( sc.m_kind ), static_cast<double>( plo.y ), static_cast<double>( phi.y ) );
                    if ( sc.m_kind == LifeKindE::BENCH ) sittingTop = std::max( sittingTop, phi.y );
                    if ( sc.m_kind == LifeKindE::FOOTBALL ) standingTop = std::max( standingTop, phi.y );
                    if ( sc.m_kind == LifeKindE::PADDY ) bentTop = std::min( bentTop, phi.y );
                }
                nothingBehind = nothingBehind && ( sc.m_place == LifePlaceE::TOWN || rc.m_near >= 3.0f ) && out.m_peopleCount <= out.m_cap;
                mostTriangles = std::max( mostTriangles, things.triangleCount() + people.triangleCount() );
            }
            std::printf( "      %d scenes built; the largest %zu triangles; a person on a bench is %.2f m high, standing %.2f, bent in a paddy %.2f\n",
                         built, mostTriangles, static_cast<double>( sittingTop ), static_cast<double>( standingTop ), static_cast<double>( bentTop ) );
            check( built > 60 && sound, "every scene stays inside its reach, away from the road" );
            check( nothingBehind, "scenes start beyond the edge of the road" );
            check( mostTriangles < 40000 && sittingTop > 1.0f && sittingTop < 1.6f && standingTop > 1.5f && bentTop < 1.65f,
                   "people sit, stand and bend: a figure on a bench lower than a standing one" );
        }
        {   // The caps: a chunk holds at most LifeMaxPeople people however many scenes come.
            MeshBuilder things, people;
            LifeOut     out;
            out.m_things = &things;
            out.m_people = &people;
            LifeSite site;
            site.m_ground = []( float u, float v ) { return Vector3{ v, 0.0f, u }; };
            site.m_ctx.m_country = "ENGLAND";
            site.m_ctx.m_is = countryPlace( "ENGLAND" );
            site.m_ctx.m_fleet = FleetE::BRITISH;
            for ( uint64_t k = 0; k < 30; ++k )
            {
                site.m_seed = k + 1;
                for ( const LifeScene &sc : lifeScenes() )
                    if ( sc.m_kind == LifeKindE::FOOTBALL || sc.m_kind == LifeKindE::CRICKET || sc.m_kind == LifeKindE::HURLING )
                        lifeBuild( sc, site, out );
            }
            check( out.m_peopleCount == LifeMaxPeople && people.triangleCount() < 400000, "a chunk never holds more people than the cap" );
            LifeWeather day, night, storm, rain, off;
            night.m_dark = 1.0f;
            storm.m_storm = true;
            rain.m_rain = 0.6f;
            off.m_off = true;
            int visible = 0;
            for ( long c = 0; c < 1000; ++c ) visible += lifeVisible( c, lifePresence( night ) ) ? 1 : 0;
            check( lifeFairPresence( day ) == 1.0f && lifeFairPresence( rain ) == 0.0f && lifeFairWeather( LifeKindE::CAFE ) &&
                       !lifeFairWeather( LifeKindE::BUS_STOP ),
                   "a cafe's guests go in when it rains, who waits for the bus stays" );
            check( lifePresence( day ) == 1.0f && lifePresence( night ) < 0.15f && lifePresence( rain ) < 0.7f &&
                       lifePresence( storm ) == 0.0f && lifePresence( off ) == 0.0f && visible > 60 && visible < 160,
                   "fewer people at night and in the rain, none in a storm or with the setting off" );
        }
        {   // Riders along the verge: who rides what, and that the figures are sound.
            auto ride = [&]( const char *country, float &share )
            {
                LifeContext ctx;
                ctx.m_country = country;
                ctx.m_is = countryPlace( country );
                ctx.m_fleet = countryInfo( country ).m_fleet;
                return lifeRider( ctx, share );
            };
            float nl = 0.0f, bd = 0.0f, pk = 0.0f, br = 0.0f, ng = 0.0f;
            check( ride( "NETHERLANDS", nl ) == RideBicycle && nl > 0.9f && ride( "BANGLADESH", bd ) == RideRickshaw &&
                       ride( "PAKISTAN", pk ) == RideCart && ride( "NIGERIA", ng ) == RideBicycle && ride( "CHINA", br ) == RideBicycle,
                   "bicycles in the Netherlands and China, cycle rickshaws in Bangladesh, hand carts in Pakistan" );
            bool sound = true;
            for ( uint8_t r : { RideBicycle, RideRickshaw, RideCart } )
                for ( uint64_t i = 0; i < 12; ++i )
                {
                    LookContext lc;
                    lc.m_fleet = static_cast<FleetE>( i % static_cast<uint64_t>( FleetE::COUNT ) );
                    MeshBuilder mb;
                    buildRider( mb, pickLook( lc, hash64( i + 5 ) ), r );
                    Vector3 lo{}, hi{};
                    sound = sound && mb.bounds( lo, hi ) && lo.y > -0.05f && hi.y > 1.5f && hi.y < 2.2f && lo.z > -3.0f && hi.z < 1.2f &&
                            std::abs( lo.x ) < 1.0f && mb.triangleCount() > 150 && mb.triangleCount() < 7000;
                }
            check( sound, "every rider builds: wheels on the ground, a person's height, a bicycle's length" );
        }
        {   // Crops only where they grow: wet, high or low; the reader rejects a bad number.
            auto ctxOf = [&]( const BiomeDef &d, uint8_t season )
            {
                LifeContext c;
                c.m_country = d.m_country;
                c.m_region = d.m_region;
                c.m_is = d.m_is;
                c.m_fleet = countryInfo( d.m_country ).m_fleet;
                c.m_season = season;
                c.m_fresh = d.m_fresh;
                c.m_climate = d.m_climate;
                c.m_altitude = d.m_altitude;
                return c;
            };
            auto hasKind = [&]( LifeKindE kind, const LifeContext &c )
            {
                for ( const LifeScene &sc : lifeScenes() )
                    if ( sc.m_kind == kind && lifeBelongs( sc, c ) ) return true;
                return false;
            };
            int  places = 0, arid = 0, high = 0;
            bool right = true, tea = true, sums = true;
            float worst = 0.0f;
            std::string worstAt;
            int         owned = 0;
            std::set<std::string> over;
            for ( int b = 0; b < biomeCount(); ++b )
            {
                const BiomeDef &d = biomeDef( static_cast<BiomeE>( b ) );
                if ( !d.m_country ) continue;
                ++places;
                for ( uint8_t season : { LifeSpring, LifeSummer, LifeAutumn, LifeWinter } )
                {
                    const LifeContext c = ctxOf( d, season );
                    const bool        isArid = d.m_climate == ClimateE::ARID;
                    right = right && !( isArid && ( hasKind( LifeKindE::PADDY, c ) || hasKind( LifeKindE::CANE_CUTTING, c ) ||
                                                   hasKind( LifeKindE::TEA_PICKING, c ) ) ) &&
                            !( d.m_altitude > 2300.0f && hasKind( LifeKindE::PADDY, c ) ) &&
                            !( d.m_altitude > 1200.0f && hasKind( LifeKindE::CANE_CUTTING, c ) ) &&
                            !( d.m_altitude > 1500.0f && hasKind( LifeKindE::COTTON_PICKING, c ) ) &&
                            !( d.m_altitude > 1300.0f && hasKind( LifeKindE::GRAPE_HARVEST, c ) );
                    // The chances that fit one place of one kind add up to little.
                    for ( LifePlaceE kind : { LifePlaceE::TOWN, LifePlaceE::VILLAGE, LifePlaceE::FIELD, LifePlaceE::WATER } )
                        for ( bool fresh : { false, true } )
                        {
                            LifeContext cc = c;
                            cc.m_fresh = fresh;
                            float sum = 0.0f;
                            bool  own = false;   // a place with a line of its own (the tea gardens) is tuned by hand
                            for ( const LifeScene &sc : lifeScenes() )
                                if ( sc.m_kind < LifeKindE::SELLERS && sc.m_place == kind && lifeBelongs( sc, cc ) )
                                {
                                    sum += sc.m_chance;
                                    for ( const int pn : sc.m_where.m_in.m_places ) own = own || pn == d.m_is.m_key;
                                }
                            if ( own )
                            {
                                ++owned;
                                continue;
                            }
                            if ( sum > worst )
                            {
                                worst = sum;
                                worstAt = std::string( d.m_name ? d.m_name : "?" ) + " / kind " + std::to_string( static_cast<int>( kind ) ) +
                                          " / season " + std::to_string( static_cast<int>( season ) ) + ( fresh ? " fresh" : " sea" );
                            }
                            sums = sums && sum <= 0.45f + 1e-4f;
                            if ( sum > 0.45f + 1e-4f ) over.insert( std::string( d.m_country ) + " kind " + std::to_string( static_cast<int>( kind ) ) + " season " + std::to_string( static_cast<int>( season ) ) + " " + std::to_string( sum ) );
                        }
                }
                if ( std::strcmp( d.m_country, "INDIA" ) == 0 )
                {
                    arid += d.m_climate == ClimateE::ARID ? 1 : 0;
                    high += d.m_altitude > 2300.0f ? 1 : 0;
                }
            }
            auto named = [&]( const char *name )
            {
                for ( int b = 0; b < biomeCount(); ++b )
                    if ( biomeDef( static_cast<BiomeE>( b ) ).m_name && std::strcmp( biomeDef( static_cast<BiomeE>( b ) ).m_name, name ) == 0 )
                        return ctxOf( biomeDef( static_cast<BiomeE>( b ) ), LifeSummer );
                return LifeContext{};
            };
            tea = !hasKind( LifeKindE::TEA_PICKING, named( "PUNJAB" ) ) && !hasKind( LifeKindE::TEA_PICKING, named( "MEKONG DELTA" ) ) &&
                  hasKind( LifeKindE::TEA_PICKING, named( "DARJEELING" ) );
            std::printf( "      %d places; %d arid and %d high Indian ones; the largest sum of chances %.2f (%s), %d left out with a line of their own\n", places, arid, high,
                         static_cast<double>( worst ), worstAt.c_str(), owned );
            check( right && tea && arid > 0 && high > 0, "no tea in the plains of the Punjab or the Mekong delta, none of the lowland crops in arid or high places" );
            for ( const std::string &o : over ) std::printf( "      over: %s\n", o.c_str() );
            check( sums, "the chances that fit one place, kind of place and season add up to at most 0.45" );
            {   // Varanasi has scenes of its own (the bathers at the ghats), so the test above leaves it out: its sums here.
                const BiomeE vns = static_cast<BiomeE>( biomeId( "VARANASI" ) );
                float        worstVns = 0.0f;
                bool         bathes = false, others = false;
                for ( uint8_t season : { LifeSpring, LifeSummer, LifeAutumn, LifeWinter } )
                    for ( LifePlaceE kind : { LifePlaceE::TOWN, LifePlaceE::VILLAGE, LifePlaceE::FIELD, LifePlaceE::WATER } )
                    {
                        const LifeContext c = ctxOf( biomeDef( vns ), season );
                        float             sum = 0.0f;
                        for ( const LifeScene &sc : lifeScenes() )
                            if ( sc.m_kind < LifeKindE::SELLERS && sc.m_place == kind && lifeBelongs( sc, c ) )
                            {
                                sum += sc.m_chance;
                                bathes = bathes || sc.m_kind == LifeKindE::BATHING;
                                others = others || ( kind == LifePlaceE::WATER && sc.m_kind == LifeKindE::ANGLERS );
                            }
                        worstVns = std::max( worstVns, sum );
                    }
                std::printf( "      Varanasi: the largest sum of chances %.2f\n", static_cast<double>( worstVns ) );
                check( worstVns <= 0.45f + 1e-4f && bathes && !others,
                       "Varanasi has bathers at its ghats and its chances add up to at most 0.45" );
                LifeScene left;
                check( lifeParseWhere( "all, -place:VARANASI", left ) && left.m_where.m_out.m_places.size() == 1 &&
                           !lifeParseWhere( "-place:NOWHERE", left ),
                       "a scene can leave a place out" );
            }
            LifeScene opt;
            check( lifeParseOption( "wet", opt ) && opt.m_wet && lifeParseOption( "above=500", opt ) && opt.m_above == 500.0f &&
                       lifeParseOption( "below=2300", opt ) && opt.m_below == 2300.0f && !lifeParseOption( "above=high", opt ) &&
                       !lifeParseOption( "below=", opt ) && !lifeParseOption( "below=12x", opt ) && !lifeParseOption( "damp", opt ),
                   "the reader takes wet, above=N and below=N and rejects a bad number" );
        }
        {   // Birds that fly up: they take off before the car arrives, rise and leave the road.
            bool early = true, rises = true, leaves = true, range = true;
            for ( float v : { 3.0f, 20.0f, 50.0f, 83.4f } )
            {
                const float r = birdTakeOffRange( v );
                range = range && r >= 35.0f && r <= 60.0f && birdsTakeOff( static_cast<double>( r ) - 1.0, v ) &&
                        !birdsTakeOff( static_cast<double>( r ) + 1.0, v );
                // The flock is seen to take off one frame (at 30 per second) late: the car is that much nearer.
                const double gap = static_cast<double>( r ) - static_cast<double>( v ) / 30.0;
                for ( uint64_t k = 0; k < 400; ++k )
                {
                    const BirdFlight f = birdFlight( k * 7 + 1, static_cast<float>( k % 13 ) - 6.0f );
                    early = early && birdPath( f, static_cast<float>( gap / static_cast<double>( v ) ) ).m_height >= BirdHeight;
                }
            }
            for ( uint64_t k = 0; k < 400; ++k )
            {
                const float    x0 = static_cast<float>( k % 15 ) - 7.0f;
                const BirdFlight f = birdFlight( k * 13 + 5, x0 );
                float          last = -1.0f;
                for ( float t = 0.0f; t <= 5.0f; t += 0.1f )
                {
                    const float h = birdPath( f, t ).m_height;
                    rises = rises && h >= last - 1e-5f;
                    last = h;
                }
                const BirdPlace p = birdPath( f, 2.0f );
                leaves = leaves && std::abs( x0 + p.m_across ) > 7.0f && p.m_height > 5.0f && last > 10.0f;
            }
            check( range && early, "birds take off 35 to 60 m ahead, sooner at speed, and are 2.5 m up before the car arrives at 300 km/h" );
            check( rises && leaves, "a bird's path rises and leaves the road's width within two seconds" );
            // A flock's life on a road: it appears ahead, takes off as the car comes, is gone after a few seconds; the caps hold.
            TrackParams tp;
            tp.m_biome = 0;
            Track t( 41, tp );
            t.generateTo( 9000.0 );
            Critters cr;
            cr.reset( 7, 1000.0 );
            PlayerCar car;
            car.reset( carSpec( 0 ), 1000.0, 0.0f, t );
            CritterWorld day, night;
            night.m_dark = 1.0f;
            const float dt = 1.0f / 30.0f;
            int         flocksMax = 0, birdsMax = 0, flew = 0, tooLate = 0;
            for ( int i = 0; i < 3 * 30 * 60; ++i )
            {
                car.m_s += static_cast<double>( 40.0f * dt );
                car.m_speed = 40.0f;
                cr.update( dt, t, car, day );
                int birds = 0;
                for ( const Flock &f : cr.m_flocks )
                {
                    birds += static_cast<int>( f.m_birds.size() );
                    if ( f.m_flying && f.m_t < 0.05f ) ++flew;
                    if ( !f.m_flying && f.m_s - car.m_s < 30.0 ) ++tooLate;
                }
                flocksMax = std::max( flocksMax, static_cast<int>( cr.m_flocks.size() ) );
                birdsMax = std::max( birdsMax, birds );
            }
            Critters dark;
            dark.reset( 7, 1000.0 );
            car.m_s = 1000.0;
            for ( int i = 0; i < 600; ++i )
            {
                car.m_s += static_cast<double>( 40.0f * dt );
                dark.update( dt, t, car, night );
            }
            std::printf( "      %d flocks came, %d took off; at most %d flocks and %d birds at once; none by night: %d\n",
                         cr.m_spawned, flew, flocksMax, birdsMax, dark.m_spawned );
            check( cr.m_spawned > 8 && flew > 8 && tooLate == 0 && flocksMax <= CritterFlocks && birdsMax <= CritterBirds && dark.m_spawned == 0,
                   "flocks appear ahead, take off before the car is near, keep to the caps and do not sit at night" );
        }
        {   // Dogs that run along: they get up when the car passes close and slowly, stay beyond the shoulder, stop.
            DogSpot spot;
            spot.m_s = 500.0;
            spot.m_x = 9.0f;
            spot.m_edge = 8.0f;
            bool outside = true, stops = true, fast = true, stayed = true, ran = true;
            for ( float speedMs : { 8.0f, 20.0f, 50.0f } )
                for ( float carX : { -3.0f, 0.0f, 3.0f } )
                {
                    Critters cr;
                    cr.reset( 3, 0.0 );
                    cr.add( 1, { spot } );
                    PlayerCar car;
                    car.m_x = carX;
                    car.m_speed = speedMs;
                    CritterWorld w;
                    double       runFor = 0.0, farthest = 0.0;
                    for ( int i = 0; i < 20 * 30; ++i )
                    {
                        car.m_s = 400.0 + static_cast<double>( speedMs ) * static_cast<double>( i ) / 30.0;
                        Dog &d = cr.m_dogs[0];
                        dogStep( d, 1.0f / 30.0f, car.m_s, car.m_x, speedMs, true );
                        outside = outside && std::abs( d.m_x ) >= spot.m_edge;
                        if ( d.m_state == DogStateE::RUN )
                        {
                            runFor += 1.0 / 30.0;
                            fast = fast && d.m_speed <= DogRunSpeed + 1e-3f;
                        }
                        farthest = std::max( farthest, d.m_s - spot.m_s );
                    }
                    const Dog &d = cr.m_dogs[0];
                    if ( speedMs < DogWakeSpeed )
                    {
                        ran = ran && runFor >= 3.0 && runFor <= 6.2 && farthest > 5.0;
                        stops = stops && d.m_state != DogStateE::RUN && d.m_done;
                    }
                    else
                    {
                        stayed = stayed && runFor == 0.0;
                    }
                }
            check( outside && fast, "a running dog never comes inside the shoulder's outer edge and runs at 35 km/h at most" );
            check( ran && stops && stayed, "a dog runs three to six seconds when the car passes close at under 120 km/h, then stops; not for a faster car" );
            check( !dogWakes( 5.0, 3.0f, 0.0f ) && !dogWakes( 5.0, 3.0f, 3.0f ) && dogWakes( 5.0, 3.0f, 8.0f ),
                   "a standing car does not wake a dog" );
            // At most two run at once.
            Critters cr;
            cr.reset( 3, 0.0 );
            std::vector<DogSpot> five;
            for ( int i = 0; i < 5; ++i )
            {
                DogSpot s2 = spot;
                s2.m_s = 500.0 + 3.0 * i;
                five.push_back( s2 );
            }
            cr.add( 1, five );
            Track dummy( 5, TrackParams{} );
            dummy.generateTo( 800.0 );
            PlayerCar car;
            car.m_s = 495.0;
            car.m_x = 0.0f;
            car.m_speed = 10.0f;
            int most = 0;
            for ( int i = 0; i < 90; ++i )
            {
                cr.update( 1.0f / 30.0f, dummy, car, CritterWorld{} );
                int n = 0;
                for ( const Dog &d : cr.m_dogs ) n += d.m_state == DogStateE::RUN ? 1 : 0;
                most = std::max( most, n );
            }
            check( most == CritterRunners, "at most two dogs run at once" );
        }
        {   // Sellers stand where a person would: out of the solid parts of the stand, behind its counter or beside it.
            int  stands = 0, behind = 0, inside = 0;
            for ( const DataShape &sh : dataShapes() )
            {
                if ( !lifeIsStand( sh.m_name ) ) continue;
                MeshBuilder m;
                buildDataShape( m, sh );
                float x = 0.0f, z = 0.0f;
                bool  back = false;
                if ( !lifeSellerSpot( m, x, z, back ) ) continue;
                ++stands;
                behind += back ? 1 : 0;
                inside += m.blocked( x, z, 0.25f, 0.15f, 1.6f ) ? 1 : 0;
            }
            std::printf( "      %d stand shapes: %d with the seller behind a counter, the rest beside; %d inside something solid\n",
                         stands, behind, inside );
            check( stands > 50 && inside == 0, "no seller stands inside a solid part of a stand" );
        }
        check( lifeIsStand( "STAND_HONESTY_DE" ) && lifeIsStand( "CHAI_STALL" ) && lifeIsStand( "TIANGUIS_MARKET" ) && !lifeIsStand( "TEA_PLUCKERS" ),
               "which shapes are stands" );
    }

    {   // The games are played: the players run about inside their patch, off the road, to the caps; laundry on lines.
        auto has = [&]( LifeKindE kind, const char *country, uint8_t season )
        {
            const CountryInfo &ci = countryInfo( country );
            for ( const LifeScene &sc : lifeScenes() )
            {
                LifeContext ctx;
                ctx.m_fleet = ci.m_fleet;
                ctx.m_country = country;
                ctx.m_is = countryPlace( country );
                ctx.m_season = season;
                if ( sc.m_kind == kind && lifeBelongs( sc, ctx ) ) return true;
            }
            return false;
        };
        // What the baker leaves for every game: a patch beyond the road, players inside it, within the cap.
        std::set<LifeKindE> patched;
        bool bakedSound = true, standing = true;
        for ( const LifeScene &sc : lifeScenes() )
        {
            if ( sc.m_kind != LifeKindE::FOOTBALL && sc.m_kind != LifeKindE::CRICKET && sc.m_kind != LifeKindE::BASEBALL &&
                 sc.m_kind != LifeKindE::BASKETBALL && sc.m_kind != LifeKindE::HURLING && sc.m_kind != LifeKindE::TAKRAW &&
                 sc.m_kind != LifeKindE::ICE_HOCKEY )
                continue;
            for ( bool run : { true, false } )
            {
                MeshBuilder            things, people;
                LifeOut                out;
                std::vector<PlayPatch> games;
                out.m_things = &things;
                out.m_people = &people;
                if ( run ) out.m_games = &games;
                LifeSite site;
                site.m_ground = []( float u, float v ) { return Vector3{ v, 0.0f, u }; };
                const std::vector<int> &of = sc.m_where.m_in.m_countries;
                site.m_ctx.m_country = of.empty() ? nullptr : countryAt( of[0] ).m_name;
                site.m_ctx.m_fleet = countryInfo( site.m_ctx.m_country ).m_fleet;
                site.m_ctx.m_is = countryPlace( site.m_ctx.m_country );
                site.m_ctx.m_winter = sc.m_seasons == LifeWinter;
                site.m_seed = 5;
                if ( !lifeBuild( sc, site, out ) ) continue;
                if ( !run )
                {
                    // Without a list for the patches the players stand, as they did.
                    standing = standing && people.triangleCount() > 0;
                    continue;
                }
                const LifeReach rc = lifeReach( sc.m_kind );
                bakedSound = bakedSound && games.size() == 1 && !games[0].m_players.empty() && games[0].m_players.size() <= PlayPerGame;
                if ( games.empty() )
                {
                    std::printf( "      %s left no patch\n", lifeKindName( sc.m_kind ) );
                    continue;
                }
                patched.insert( sc.m_kind );
                const PlayPatch &g = games[0];
                bakedSound = bakedSound && g.m_field.m_x0 >= 2.0f && g.m_field.m_x1 <= rc.m_depth &&
                             g.m_field.m_s0 >= -rc.m_along * 0.5f && g.m_field.m_s1 <= rc.m_along * 0.5f;
                for ( const PlayerSpec &p : g.m_players )
                    bakedSound = bakedSound && playInside( g.m_field, p.m_s, p.m_x ) && p.m_look.m_key != 0;
                if ( !bakedSound )
                    std::printf( "      %s: %zu players, field %.1f..%.1f x %.1f..%.1f\n", lifeKindName( sc.m_kind ), g.m_players.size(),
                                 g.m_field.m_s0, g.m_field.m_s1, static_cast<double>( g.m_field.m_x0 ), static_cast<double>( g.m_field.m_x1 ) );
            }
        }
        check( patched.size() == 7 && bakedSound && standing,
               "every game leaves a patch of at most eight players inside its room, beyond the road, and stands as statues without one" );
        // Players keep to the patch for a long run, off the road, whatever the game.
        PlayPatch base;
        base.m_field = PlayField{ 500.0, 530.0, 14.0f, 30.0f };
        base.m_edge = 8.0f;
        base.m_seed = 21;
        for ( int i = 0; i < 8; ++i )
        {
            PlayerSpec ps;
            ps.m_s = 505.0 + 3.0 * i;
            ps.m_x = 16.0f + 1.5f * static_cast<float>( i );
            ps.m_yaw = 0.4f * static_cast<float>( i );
            ps.m_look.m_key = 100 + static_cast<uint64_t>( i );
            base.m_players.push_back( ps );
        }
        bool  stays = true, offRoad = true, moved = true, turned = true, sprinted = true, glided = true, stopped = true, ballIn = true;
        for ( PlayKindE kind : { PlayKindE::FOOTBALL, PlayKindE::CRICKET, PlayKindE::BASEBALL, PlayKindE::BASKETBALL,
                                 PlayKindE::HURLING, PlayKindE::TAKRAW, PlayKindE::ICE_HOCKEY } )
        {
            PlayPatch patch = base;
            patch.m_kind = kind;
            patch.m_ball.m_mode = kind == PlayKindE::CRICKET || kind == PlayKindE::BASEBALL ? PlayBallE::LOB : PlayBallE::PASS;
            patch.m_ball.m_aS = 520.0;
            patch.m_ball.m_aX = 20.0f;
            patch.m_ball.m_bS = 510.0;
            patch.m_ball.m_bX = 22.0f;
            if ( kind == PlayKindE::TAKRAW )
                for ( size_t i = 0; i < patch.m_players.size(); ++i )
                {
                    patch.m_players[i].m_zoned = true;
                    patch.m_players[i].m_zone = i % 2 ? PlayField{ 500.0, 514.0, 14.0f, 30.0f } : PlayField{ 516.0, 530.0, 14.0f, 30.0f };
                    patch.m_players[i].m_s = patch.m_players[i].m_zone.m_s0 + 3.0;
                }
            std::vector<Player> players( patch.m_players.size() );
            for ( size_t i = 0; i < players.size(); ++i ) playerInit( players[i], patch.m_players[i], patch.m_field, hash64( 7 + i ) );
            PlayBall ball;
            ball.m_holder = 0;
            ball.m_timer = 1.0f;
            ball.m_shown = patch.m_ball.m_mode == PlayBallE::PASS;
            double     travelled = 0.0;
            bool       sawTurn = false, sawStand = false, sawSprint = false, sawGlide = false, sawBall = false, sawNoBall = false;
            const float dt = 1.0f / 30.0f;
            for ( int step = 0; step < 30 * 600; ++step )
            {
                for ( Player &p : players )
                {
                    const double s0 = p.m_s;
                    playerStep( p, kind, dt );
                    travelled += std::abs( p.m_s - s0 );
                    stays = stays && playInside( p.m_zone, p.m_s, p.m_x ) && playInside( patch.m_field, p.m_s, p.m_x );
                    offRoad = offRoad && std::abs( p.m_x ) >= patch.m_edge + 5.0f;
                    sawTurn = sawTurn || p.m_state == PlayStateE::TURN;
                    sawStand = sawStand || p.m_state == PlayStateE::STAND;
                    sawSprint = sawSprint || p.m_state == PlayStateE::SPRINT;
                    sawGlide = sawGlide || p.m_state == PlayStateE::GLIDE;
                }
                playBallStep( ball, patch.m_ball, kind, players, patch.m_seed, dt );
                if ( ball.m_shown )
                {
                    sawBall = true;
                    ballIn = ballIn && playInside( patch.m_field, ball.m_s, ball.m_x ) && ball.m_h >= 0.0f && ball.m_h < 5.0f;
                }
                else
                {
                    sawNoBall = true;
                }
            }
            moved = moved && travelled > 50.0;
            turned = turned && sawTurn;
            stopped = stopped && sawStand;
            if ( kind == PlayKindE::ICE_HOCKEY )
                glided = glided && sawGlide && !sawSprint;
            else if ( kind == PlayKindE::FOOTBALL || kind == PlayKindE::HURLING || kind == PlayKindE::BASKETBALL )
                sprinted = sprinted && sawSprint && !sawGlide;
            if ( patch.m_ball.m_mode == PlayBallE::LOB ) ballIn = ballIn && sawBall && sawNoBall;
            else ballIn = ballIn && sawBall;
        }
        check( stays && offRoad, "ten minutes of play: nobody leaves the patch or his zone, nobody reaches the road or the shoulder" );
        check( moved && turned && stopped && sprinted && glided, "players jog, sprint a few metres, stop and turn; on ice they glide" );
        check( ballIn, "the ball stays in the patch: carried and passed, or flying now and then" );
        {   // The same start gives the same play; the next leg is a pure function.
            const PlayLeg a = playNextLeg( PlayKindE::FOOTBALL, base.m_field, 9, 3, 510.0, 20.0f ), b = playNextLeg( PlayKindE::FOOTBALL, base.m_field, 9, 3, 510.0, 20.0f );
            PlayLeg       c = a;
            bool          inZone = a.m_s == b.m_s && a.m_x == b.m_x && a.m_speed == b.m_speed;
            for ( uint32_t k = 0; k < 400; ++k )
            {
                c = playNextLeg( PlayKindE::ICE_HOCKEY, base.m_field, 4 + k, k, 515.0, 22.0f );
                inZone = inZone && playInside( base.m_field, c.m_s, c.m_x );
            }
            double s = 100.0;
            float  x = -100.0f;
            playClamp( base.m_field, s, x, 1.0f );
            check( inZone && s == 501.0 && x == 15.0f, "the next leg is the same for the same numbers and ends inside the patch; playClamp keeps a margin" );
        }
        {   // The caps: at most sixteen players over all the games, only near the car, none at night or with the setting off.
            Players ps;
            ps.reset( 5 );
            std::vector<PlayPatch> five;
            for ( int i = 0; i < 5; ++i )
            {
                PlayPatch p = base;
                p.m_seed = 100 + static_cast<uint64_t>( i );
                p.m_field = PlayField{ 500.0 + 70.0 * i, 530.0 + 70.0 * i, 14.0f, 30.0f };
                for ( PlayerSpec &q : p.m_players ) q.m_s += 70.0 * i;
                five.push_back( p );
            }
            // Chunks whose people are out in daylight (lifeVisible with presence 1 is true for every chunk).
            ps.add( 7, five );
            size_t most = 0, far = 0, night = 0, off = 0;
            for ( int step = 0; step < 90; ++step )
            {
                ps.update( 1.0f / 30.0f, 450.0, 1.0f );
                most = std::max( most, ps.count() );
            }
            Players distant;
            distant.reset( 5 );
            distant.add( 7, five );
            distant.update( 1.0f / 30.0f, 5000.0, 1.0f );
            far = distant.count();
            Players dark;
            dark.reset( 5 );
            dark.add( 7, five );
            dark.update( 1.0f / 30.0f, 450.0, 0.0f );
            night = dark.count();
            off = night;
            ps.update( 1.0f / 30.0f, 450.0, 0.0f );
            const size_t gone = ps.count();
            check( most >= 8 && most <= PlayMax && far == 0 && night == 0 && off == 0 && gone == 0,
                   "at most sixteen players at once, none far from the car, none at night or with PEDESTRIANS off" );
        }
        check( has( LifeKindE::FLAG_POLE, "USA", LifeSummer ) && has( LifeKindE::FLAG_POLE, "DENMARK", LifeWinter ) &&
                   has( LifeKindE::FLAG_POLE, "NORWAY", LifeSummer ) && has( LifeKindE::FLAG_POLE, "SWEDEN", LifeSummer ) &&
                   has( LifeKindE::FLAG_POLE, "FINLAND", LifeSummer ) && has( LifeKindE::FLAG_POLE, "SWITZERLAND", LifeSummer ) &&
                   has( LifeKindE::FLAG_POLE, "TURKEY", LifeSummer ) && has( LifeKindE::FLAG_POLE, "GREECE", LifeSummer ) &&
                   has( LifeKindE::FLAG_POLE, "CANADA", LifeSummer ) && has( LifeKindE::FLAG_POLE, "THAILAND", LifeSummer ) &&
                   !has( LifeKindE::FLAG_POLE, "FRANCE", LifeSummer ) && !has( LifeKindE::FLAG_POLE, "BRAZIL", LifeSummer ) &&
                   has( LifeKindE::BUNTING, "ENGLAND", LifeSummer ) && has( LifeKindE::BUNTING, "FRANCE", LifeSummer ) &&
                   has( LifeKindE::BUNTING, "MEXICO", LifeSummer ) && has( LifeKindE::BUNTING, "PERU", LifeSummer ) &&
                   !has( LifeKindE::BUNTING, "FRANCE", LifeWinter ) && !has( LifeKindE::BUNTING, "JAPAN", LifeSummer ),
               "flags on poles where it is the custom, bunting in Britain, France in summer, Latin America and Mexico" );
        {   // Laundry on lines: where the data says, within the cap, in the colours of the country.
            check( has( LifeKindE::WASHING_LINE, "ITALY", LifeSummer ) && has( LifeKindE::WASHING_LINE, "PORTUGAL", LifeAutumn ) &&
                       has( LifeKindE::WASHING_LINE, "INDIA", LifeSummer ) && has( LifeKindE::WASHING_LINE, "BRAZIL", LifeSummer ) &&
                       has( LifeKindE::WASHING_LINE, "THAILAND", LifeSummer ) && has( LifeKindE::WASHING_LINE, "CHINA", LifeSummer ) &&
                       has( LifeKindE::WASHING_LINE, "NIGERIA", LifeSummer ) && has( LifeKindE::WASHING_LINE, "POLAND", LifeSummer ),
                   "washing lines in the Mediterranean, Latin America, Asia, Africa and Eastern Europe" );
            check( !has( LifeKindE::WASHING_LINE, "ITALY", LifeWinter ) && !has( LifeKindE::WASHING_LINE, "CANADA", LifeWinter ) &&
                       !has( LifeKindE::WASHING_LINE, "RUSSIA", LifeWinter ) && !has( LifeKindE::WASHING_LINE, "INDIA", LifeWinter ) &&
                       !has( LifeKindE::WASHING_LINE, "NORWAY", LifeSpring ) && !has( LifeKindE::WASHING_LINE, "CANADA", LifeAutumn ) &&
                       has( LifeKindE::WASHING_LINE, "NORWAY", LifeSummer ),
                   "none in winter, rare in the north and in North America: only in summer" );
            MeshBuilder things, people;
            LifeOut     out;
            out.m_things = &things;
            out.m_people = &people;
            LifeSite site;
            site.m_ground = []( float u, float v ) { return Vector3{ v, 0.0f, u }; };
            bool within = true, colours = true;
            for ( const char *country : { "ITALY", "INDIA", "THAILAND", "BRAZIL", "NIGERIA", "CHINA" } )
            {
                site.m_ctx.m_country = country;
                site.m_ctx.m_is = countryPlace( country );
                site.m_ctx.m_fleet = countryInfo( country ).m_fleet;
                for ( uint64_t k = 1; k <= 24; ++k )
                {
                    site.m_seed = k;
                    MeshBuilder t1, p1;
                    LifeOut     one;
                    one.m_things = &t1;
                    one.m_people = &p1;
                    for ( const LifeScene &sc : lifeScenes() )
                        if ( sc.m_kind == LifeKindE::WASHING_LINE )
                        {
                            lifeBuild( sc, site, one );
                            break;
                        }
                    Vector3 lo{}, hi{};
                    if ( t1.bounds( lo, hi ) )
                        within = within && lo.x >= -0.1f && hi.x <= lifeReach( LifeKindE::WASHING_LINE ).m_depth + 3.0f &&
                                 lo.z >= -6.0f && hi.z <= 6.0f && one.m_clothCount <= LifeMaxCloths;
                    colours = colours && ( one.m_clothCount == 0 || p1.triangleCount() >= static_cast<size_t>( one.m_clothCount ) * 4 );
                    for ( const LifeScene &sc : lifeScenes() )
                        if ( sc.m_kind == LifeKindE::WASHING_LINE ) lifeBuild( sc, site, out );
                }
            }
            check( within && colours && out.m_clothCount == LifeMaxCloths,
                   "laundry stays inside the scene's room, a few quads a piece, and a chunk never holds more than the cap" );
        }
    }

    {   // Collisions: momentum is kept, the light one gives way, what slides comes to rest, nobody stays lying.
        auto box = []( double s, float x, float vs, float length, float width, float mass )
        {
            CrashBody b;
            b.m_s = s;
            b.m_x = x;
            b.m_vs = vs;
            b.m_halfLength = length * 0.5f;
            b.m_halfWidth = width * 0.5f;
            b.m_mass = mass;
            return b;
        };
        CrashBody a = box( 100.0, 0.0f, 30.0f, 4.4f, 1.8f, PlayerMass ), b = box( 103.9, 0.7f, -8.0f, 4.6f, 1.8f, 1050.0f );
        a.m_vx = 2.0f;
        b.m_yaw = 0.3f;
        const float  ps = a.m_mass * a.m_vs + b.m_mass * b.m_vs, px = a.m_mass * a.m_vx + b.m_mass * b.m_vx;
        CrashContact c;
        const bool   met = crashContact( a, b, c );
        const CrashImpulse hit = crashResolve( a, b, c );
        check( met && hit.m_closing > 30.0f &&
                   std::abs( a.m_mass * a.m_vs + b.m_mass * b.m_vs - ps ) < 0.5f &&
                   std::abs( a.m_mass * a.m_vx + b.m_mass * b.m_vx - px ) < 0.5f,
               "a collision keeps the momentum" );
        CrashBody car = box( 0.0, 0.0f, 30.0f, 4.4f, 1.8f, PlayerMass ), bike = box( 3.0, 0.0f, 0.0f, 1.9f, 0.8f, ScooterMass );
        crashContact( car, bike, c );
        crashResolve( car, bike, c, 0.05f );
        std::printf( "      car 30 m/s into a scooter: car %.1f, scooter %.1f m/s\n", car.m_vs, bike.m_vs );
        check( car.m_vs > 0.85f * 30.0f && bike.m_vs > car.m_vs, "a scooter flies, the car hardly slows" );
        car = box( 0.0, 0.0f, 30.0f, 4.4f, 1.8f, PlayerMass );
        CrashBody lorry = box( 7.0, 0.0f, 0.0f, 10.0f, 2.5f, crashMass( 10.0f, 2.5f, true, false ) );
        crashContact( car, lorry, c );
        crashResolve( car, lorry, c );
        std::printf( "      car 30 m/s into a lorry of %.0f kg: lorry %.1f m/s\n", lorry.m_mass, lorry.m_vs );
        check( lorry.m_vs < 3.5f && car.m_vs < 4.0f, "a lorry hardly moves" );
        CrashBody loose = box( 0.0, 0.0f, 40.0f, 4.4f, 1.8f, 1250.0f );
        loose.m_vx = 10.0f;
        loose.m_spin = 7.0f;
        int steps = 0;
        while ( steps < 60 * 20 && !crashSlide( loose, SlideFriction, 1.0f / 60.0f ) ) ++steps;
        std::printf( "      from 40 m/s it rests after %.1f s and %.0f m\n", steps / 60.0, loose.m_s );
        check( steps < 60 * 8 && loose.m_vs == 0.0f && loose.m_spin == 0.0f, "what slides comes to rest" );
        CrashBody one = box( 5.0, 1.0f, 0.0f, 4.0f, 1.8f, 1000.0f ), two = one;
        const bool same = crashContact( one, two, c );
        crashResolve( one, two, c );
        check( same && std::isfinite( one.m_s + two.m_s ) && std::isfinite( one.m_x + two.m_x + one.m_spin + two.m_spin ),
               "no nonsense with two bodies in one place" );

        // In the traffic: five scooters, then a saloon, then a lorry.
        Models models;   // no meshes: sizes and masses only
        models.m_traffic.resize( 3 );
        models.m_traffic[0].m_length = 1.9f;
        models.m_traffic[0].m_width = 0.8f;
        models.m_traffic[0].m_twoWheeler = true;
        models.m_traffic[1].m_length = 4.6f;
        models.m_traffic[1].m_width = 1.76f;
        models.m_traffic[2].m_length = 10.0f;
        models.m_traffic[2].m_width = 2.5f;
        models.m_traffic[2].m_truck = true;
        TrackParams p;
        p.m_biome = biomeId( "ROUTE_66" );
        Track road( 5, p );
        road.generateTo( 4000.0 );
        for ( int kind = 0; kind < 3; ++kind )
        {
            PlayerCar me;
            me.reset( carSpec( 0 ), StartLine, 0.0f, road );
            const Segment &seg = road.segment( static_cast<long>( me.m_s / SegmentLength ) );
            me.m_x = laneCenter( seg.m_lanes - 1, seg.m_lanes, seg.m_halfWidth );
            me.m_speed = 37.0f;
            Traffic traffic;
            traffic.reset( 7, me.m_s );
            traffic.m_density = 0.0f;
            traffic.crashNow( kind, me, road, models );
            me.m_x += 0.5f;   // not quite square on
            const size_t set = traffic.m_cars.size();
            float        jump = 0.0f, slowest = 1e9f, strongest = 0.0f, otherMost = 0.0f, riderLongest = 0.0f;
            std::vector<float> off;   // how long each rider has been off their feet
            size_t       riders = 0, down = 0;
            bool         finite = true, slid = false;
            for ( int k = 0; k < 60 * 9; ++k )
            {
                const float   x = me.m_x;
                TrafficEvents ev;
                traffic.update( 1.0f / 60.0f, road, me, models, ev );
                jump = std::max( jump, std::abs( me.m_x - x ) );
                strongest = std::max( strongest, ev.m_hit );
                if ( kind > 0 && ev.m_hit > 0.0f && slowest > 1e8f ) slowest = me.m_speed;   // after the first hit
                if ( kind == 0 && k < 150 ) slowest = std::min( slowest, me.m_speed );
                // The car drives on for two seconds, then stands where it is.
                if ( k < 150 ) me.m_s += static_cast<double>( me.m_speed ) / 60.0;
                else me.m_speed = 0.0f, me.m_x = seg.m_halfWidth + 20.0f;
                riders = std::max( riders, traffic.m_riders.size() );
                off.resize( std::max( off.size(), traffic.m_riders.size() ), 0.0f );
                for ( size_t i = 0; i < traffic.m_riders.size(); ++i )
                {
                    const Rider &r = traffic.m_riders[i];
                    if ( !r.upright() ) riderLongest = std::max( riderLongest, off[i] += 1.0f / 60.0f );
                    finite = finite && std::isfinite( r.m_s ) && std::isfinite( r.m_x + r.m_h );
                }
                size_t now = 0;
                for ( const TrafficCar &other : traffic.m_cars )
                {
                    finite = finite && std::isfinite( other.m_s ) && std::isfinite( other.m_x + other.m_yaw + other.m_speed );
                    now += other.m_down ? 1 : 0;
                    slid = slid || other.m_state == WreckE::LOOSE;
                    if ( kind > 0 ) otherMost = std::max( otherMost, other.m_speed );
                }
                down = std::max( down, now );
                finite = finite && std::isfinite( me.m_speed + me.m_x );
            }
            std::printf( "      crash %d: hit %.2f, car then %.1f of 37 m/s, %zu down, %zu riders (%.1f s off their feet), "
                         "sideways %.2f m a step, the other up to %.1f m/s\n",
                         kind, strongest, slowest, down, riders, riderLongest, jump, otherMost );
            if ( kind == 0 )
                check( set == 5 && down >= 2 && riders == down && riderLongest < 6.0f && slowest > 18.5f && jump < 0.3f && finite,
                       "into a swarm of scooters: they fall, the riders get up, the car goes on" );
            else if ( kind == 1 )
                check( set == 1 && slid && slowest >= 0.4f * 37.0f && jump < 0.3f && finite && strongest > 0.6f,
                       "into a saloon: it slides, the car never jumps sideways" );
            else
                check( set == 1 && !slid && slowest >= 0.4f * 37.0f && jump < 0.3f && finite && otherMost < 14.0f,
                       "into a lorry: it hardly moves" );
        }
    }

    {   // Running into the back of a lorry spins the car only from 18 m/s closing; the patrol car can be touched and
        // does not run into what it chases.
        TrackParams p;
        p.m_biome = biomeId( "ROUTE_66" );
        Track road( 5, p );
        road.generateTo( 6000.0 );
        auto rearEnd = [&]( float closing )
        {
            PlayerCar me;
            me.reset( carSpec( 0 ), 500.0, 0.0f, road );
            me.m_speed = 10.0f + closing;
            CrashBody lorry;
            lorry.m_s = me.m_s + 0.5 * me.m_spec.m_length + 4.9;
            lorry.m_vs = 10.0f;
            lorry.m_halfLength = 5.0f;
            lorry.m_halfWidth = 1.2f;
            lorry.m_mass = 13000.0f;
            PlayerHit  hit;
            const bool met = crashPlayer( me, lorry, 1.0f / 60.0f, hit );
            return met && me.m_crashTimer > 0.0f;
        };
        check( !rearEnd( 14.0f ) && !rearEnd( 17.5f ) && rearEnd( 18.5f ), "a rear-end hit is a crash from 18 m/s closing" );

        Models models;
        models.m_traffic.resize( 1 );
        PlayerCar me;
        me.reset( carSpec( 0 ), 500.0, 0.0f, road );
        me.m_speed = 30.0f;
        Police police;
        police.m_state = PoliceStateE::PARKED;
        police.m_model = 0;
        police.m_s = me.m_s + 4.0;
        police.m_x = 0.6f;
        PlayerHit  hit;
        const bool met = police.bump( me, models, 1.0f / 60.0f, hit );
        check( met && me.m_speed < 30.0f && police.m_speed > 5.0f && police.m_state == PoliceStateE::PARKED,
               "the parked patrol car is in the way like any car" );

        // A chase, the car braking hard to a stop in front of it: never a touch, and caught in the end.
        Traffic none;
        me.reset( carSpec( 0 ), 800.0, 0.0f, road );
        me.m_speed = 50.0f;
        Police chase;
        chase.m_state = PoliceStateE::CHASE;
        chase.m_model = 0;
        chase.m_s = me.m_s - 60.0;
        chase.m_speed = 50.0f;
        int  touches = 0;
        bool caught = false;
        for ( int k = 0; k < 60 * 30 && !caught; ++k )
        {
            if ( k > 240 ) me.m_speed = std::max( 0.0f, me.m_speed - 24.0f / 60.0f );
            me.m_s += static_cast<double>( me.m_speed ) / 60.0;
            PoliceEvents ev;
            chase.update( 1.0f / 60.0f, road, me.m_s, me.m_x, me.m_speed, 55.0f, none, models, true, ev );
            touches += chase.bump( me, models, 1.0f / 60.0f, hit ) ? 1 : 0;
            caught = caught || ev.m_caught;
        }
        std::printf( "      the car brakes to a stop in a chase: %d touches, caught %d\n", touches, caught );
        check( touches == 0 && caught, "the patrol car does not ram the car it chases" );
    }

    {   // A rider lying where the car stands is moved out from under it, sideways, also with the car creeping.
        TrackParams p;
        p.m_biome = biomeId( "ROUTE_66" );
        Track road( 5, p );
        road.generateTo( 6000.0 );
        Models models;
        models.m_traffic.resize( 1 );
        for ( float speed : { 0.0f, 0.6f } )
        {
            Traffic traffic;
            traffic.reset( 3, 500.0 );
            traffic.m_density = 0.0f;
            PlayerCar me;
            me.reset( carSpec( 0 ), 500.0, 0.0f, road );
            me.m_speed = speed;
            Rider r;
            r.m_state = RiderStateE::LIES;
            r.m_timer = 30.0f;
            r.m_s = me.m_s + 0.4;
            r.m_x = 0.2f;
            r.m_h = RiderRest;
            traffic.m_riders.push_back( r );
            TrafficEvents ev;
            for ( int k = 0; k < 90; ++k ) traffic.update( 1.0f / 60.0f, road, me, models, ev );
            check( traffic.m_riders.size() == 1 && traffic.m_riders[0].m_x - me.m_x >= me.m_spec.m_width * 0.5f + 0.75f,
                   "nobody lies under the car that stands or creeps" );
        }
    }

    {   // Round a wreck on three lanes: one change out of the blocked lane and past without a touch; with every lane
        // blocked a stop behind. What was hit is off its call.
        int three = -1;
        for ( int i = 0; i < biomeCount() && three < 0; ++i )
            if ( biomeDef( static_cast<BiomeE>( i ) ).m_lanes == 3 ) three = i;
        TrackParams p;
        p.m_biome = three;
        Track road( 5, p );
        road.generateTo( 6000.0 );
        double from = 500.0;
        for ( double s = from; s < from + 500.0 && s < 5000.0; s += SegmentLength )
        {
            const Segment &g = road.segment( static_cast<long>( s / SegmentLength ) );
            if ( g.m_lanes != 3 || g.m_blockedLanes || ( g.m_flags & SEG_FORK ) ) from = s + SegmentLength;
        }
        check( three >= 0 && from < 4000.0, "a straight three-lane road for the wreck" );
        Models models;   // no meshes: sizes and masses only
        models.m_traffic.resize( 1 );
        models.m_traffic[0].m_length = 4.6f;
        models.m_traffic[0].m_width = 1.76f;
        for ( int scene = 0; scene < 3; ++scene )   // the wreck in one edge lane, in the other, in all three
        {
            const Segment &seg = road.segment( static_cast<long>( from / SegmentLength ) );
            const int      lane = scene == 1 ? 2 : 0;
            Traffic        traffic;
            traffic.reset( 3, from );
            traffic.m_density = 0.0f;
            PlayerCar me;
            me.reset( carSpec( 0 ), from, 40.0f, road );
            me.m_x = 40.0f;
            TrafficCar wreck;
            wreck.m_length = 4.6f;
            wreck.m_width = 1.76f;
            wreck.m_s = from + 160.0;
            wreck.m_state = WreckE::RESTS;
            wreck.m_damage = 1.0f;
            wreck.m_siren = 1;
            for ( int l = 0; l < 3; ++l )
                if ( l == lane || scene == 2 )
                {
                    wreck.m_lane = l;
                    wreck.m_x = laneCenter( l, 3, seg.m_halfWidth );
                    traffic.m_cars.push_back( wreck );
                }
            TrafficCar car = wreck;
            car.m_state = WreckE::DRIVES;
            car.m_damage = 0.0f;
            car.m_siren = 0;
            car.m_s = from + 60.0;
            car.m_lane = lane;
            car.m_x = laneCenter( lane, 3, seg.m_halfWidth );
            car.m_speed = car.m_cruise = 80.0f / 3.6f;
            traffic.m_cars.push_back( car );
            const size_t count = traffic.m_cars.size();
            int          changes = 0, was = lane;
            bool         touched = false;
            for ( int k = 0; k < 120 * 10 && traffic.m_cars.size() == count; ++k )
            {
                TrafficEvents ev;
                traffic.update( 1.0f / 120.0f, road, me, models, ev );
                touched = touched || !ev.m_crashes.empty();
                changes += traffic.m_cars.back().m_lane != was ? 1 : 0;
                was = traffic.m_cars.back().m_lane;
            }
            const TrafficCar &after = traffic.m_cars.back();
            std::printf( "      wreck %d: %d lane changes, the car %.1f m past it at %.1f m/s\n", scene, changes,
                         after.m_s - wreck.m_s, after.m_speed );
            if ( scene < 2 )
                check( changes == 1 && !touched && after.m_s > wreck.m_s + 20.0,
                       "a car changes lanes once and passes a wreck without touching it" );
            else
                check( changes == 0 && !touched && after.m_speed < 0.5f && after.m_s < wreck.m_s - 4.6,
                       "with every lane blocked it stops behind" );
            check( traffic.m_cars.front().m_siren == 0, "what was hit has no siren" );
        }
    }

    {   // A sliding vehicle's mark has as many pieces at any frame rate.
        int pieces[3] = {};
        for ( int rate = 0; rate < 3; ++rate )
        {
            const int fps = rate == 0 ? 30 : rate == 1 ? 60 : 240;
            TrailMark last, begin;
            for ( int k = 0; k <= 3 * fps; ++k )
            {
                const float time = static_cast<float>( k ) / static_cast<float>( fps );
                const float way = 20.0f * time - 3.0f * time * time;   // slowing from 20 m/s
                while ( trailNext( last, static_cast<double>( way ), 0.1f * way, 0.0f, TrailPiece, begin ) )
                    ++pieces[rate];
            }
        }
        std::printf( "      mark pieces at 30, 60, 240 frames: %d %d %d\n", pieces[0], pieces[1], pieces[2] );
        check( pieces[0] > 70 && pieces[0] == pieces[1] && pieces[1] == pieces[2],
               "marks do not depend on the frame rate" );
    }

    {   // How far what was hit slides: two-wheelers and their riders come to rest soon, a car within a short way.
        TrackParams p;
        p.m_biome = biomeId( "ROUTE_66" );
        Track road( 5, p );
        road.generateTo( 6000.0 );
        Models models;
        models.m_traffic.resize( 3 );
        models.m_traffic[0].m_length = 1.9f, models.m_traffic[0].m_width = 0.8f, models.m_traffic[0].m_twoWheeler = true;
        models.m_traffic[1].m_length = 4.6f, models.m_traffic[1].m_width = 1.76f;
        models.m_traffic[2].m_length = 10.0f, models.m_traffic[2].m_width = 2.5f, models.m_traffic[2].m_truck = true;
        for ( int kind : { 0, 1 } )
        {
            float farthest = 0.0f, longest = 0.0f, riderFar = 0.0f;
            int   rested = 0, hits = 0;
            float speed = 0.0f;
            for ( uint64_t seed = 1; seed <= 6; ++seed )
            {
                Traffic traffic;
                traffic.reset( seed, 500.0 );
                traffic.m_density = 0.0f;
                PlayerCar me;
                me.reset( carSpec( 0 ), 500.0, 0.0f, road );
                me.m_speed = 37.0f;
                traffic.crashNow( kind, me, road, models );
                me.m_x += 0.5f;
                const float theirs = traffic.m_cars.empty() ? 0.0f : traffic.m_cars[0].m_speed;
                std::vector<double> fell( traffic.m_cars.size(), -1.0 ), thrown;
                std::vector<int>    since( traffic.m_cars.size(), 0 ), done( traffic.m_cars.size(), 0 );
                for ( int k = 0; k < 60 * 10; ++k )
                {
                    TrafficEvents ev;
                    traffic.update( 1.0f / 60.0f, road, me, models, ev );
                    me.m_s += static_cast<double>( me.m_speed ) / 60.0;
                    // Once the swarm is through (or the car has been hit) the player leaves the road.
                    if ( k > 150 || ( kind == 1 && ev.m_hit > 0.0f ) )
                    {
                        if ( k > 0 && me.m_speed > 0.0f ) speed += ( me.m_speed - theirs ) / ( 37.0f - theirs ) / 6.0f;
                        me.m_speed = 0.0f;
                        me.m_x = 40.0f;
                    }
                    for ( size_t i = 0; i < traffic.m_cars.size() && i < fell.size(); ++i )
                    {
                        const TrafficCar &c = traffic.m_cars[i];
                        if ( fell[i] < 0.0 && c.m_state == WreckE::LOOSE ) fell[i] = c.m_s, since[i] = k, ++hits;
                        if ( fell[i] >= 0.0 && !done[i] && c.m_state == WreckE::RESTS )
                        {
                            done[i] = 1, ++rested;
                            farthest = std::max( farthest, static_cast<float>( std::abs( c.m_s - fell[i] ) ) );
                            longest = std::max( longest, static_cast<float>( k - since[i] ) / 60.0f );
                        }
                    }
                    thrown.resize( traffic.m_riders.size(), -1.0 );
                    for ( size_t i = 0; i < traffic.m_riders.size(); ++i )
                    {
                        const Rider &r = traffic.m_riders[i];
                        if ( thrown[i] < 0.0 ) thrown[i] = r.m_s;
                        if ( r.m_state == RiderStateE::LIES )
                            riderFar = std::max( riderFar, static_cast<float>( std::abs( r.m_s - thrown[i] ) ) );
                    }
                }
            }
            std::printf( "      slides %d: %d of %d at rest, farthest %.1f m, longest %.2f s, riders %.1f m, car kept %.0f %%\n",
                         kind, rested, hits, farthest, longest, riderFar, speed * 100.0f );
            if ( kind == 0 )
            {
                check( hits > 0 && rested == hits && farthest <= 18.0f && longest <= 2.2f,
                       "a fallen two-wheeler lies still within 18 m and 2.2 s" );
                check( riderFar > 0.0f && riderFar <= 8.0f, "a thrown rider stops within 8 m" );
                check( speed > 0.5f, "the car keeps more than half of the difference after five two-wheelers" );
            }
            else
                check( hits == 6 && rested == 6 && farthest <= 35.0f, "a rear-ended car comes to rest within 35 m" );
        }
    }

    {   // Every person of the data shapes is a figure of the `person` word: nothing that looks like a head of skin, or
        // like a head on a body, is built from blobs outside it, but for the animals and the ornaments listed here.
        const std::pair<const char *, const char *> notPeople[] = {
            { "ROOFED_CRUCIFIX", "a carved figure on a cross" },
            { "ALLOTMENT_PLOT", "a garden gnome" },
            { "SAXON_POST_PILLAR", "a stone ornament" },
            { "HITCHING_POSTS", "carved posts" },
            { "MACUTI_HOUSE", "coconuts" },
            { "ROADSIDE_BUDDHA", "a seated statue of its own form" },
            { "JIZO_STATUES", "small stone figures" },
            { "GUARDIAN_LIONS", "stone lions" },
            { "KIWIFRUIT_PERGOLA", "fruit" },
            { "SCARECROW", "a scarecrow" },
            { "CUTE_BARRICADES", "painted frogs" },
            { "STAND_PUMPKINS", "pumpkins" },
            { "STAND_MELONS_FR", "melons" },
        };
        std::set<std::string> allowed;
        for ( const auto &e : notPeople ) allowed.insert( e.first );
        int                   figures = 0, shapesWith = 0, errors = 0;
        std::set<std::string> found, byHand;
        for ( const DataShape &sh : dataShapes() )
        {
            if ( sh.m_name.rfind( "SOUVENIR_", 0 ) == 0 ) continue; // Dolls and carved things on a shelf.
            std::vector<Vector3> heads, bodies;
            bool                 skinHead = false, person = false;
            for ( std::string_view text : sh.m_lines )
            {
                const std::string line( text );
                const std::vector<std::string> w = splitLine( line, ' ' );
                person = person || w.front() == "person";
                const std::string &last = w.back();
                if ( w.front() != "blob" || w.size() < 8 || last == "lit" || last == "glow" || last == "glass" ||
                     last == "shiny" || last == "water" )
                    continue;
                float v[6];
                for ( size_t i = 0; i < 6; ++i ) v[i] = std::strtof( w[i + 1].c_str(), nullptr );
                const float least = std::min( { v[3], v[4], v[5] } ), most = std::max( { v[3], v[4], v[5] } );
                if ( least >= 0.06f && most <= 0.2f && most < 1.6f * least && v[1] > 0.4f )
                {
                    heads.push_back( Vector3{ v[0], v[1], v[2] } );
                    const unsigned long c = w[7].size() == 6 ? std::strtoul( w[7].c_str(), nullptr, 16 ) : 0;
                    const int r = static_cast<int>( c >> 16 ), g = static_cast<int>( c >> 8 & 255 ), b = static_cast<int>( c & 255 );
                    skinHead = skinHead || ( r > g && g >= b && r >= 80 && r - b >= 20 && r - b <= 135 && 100 * g >= 55 * r );
                }
                if ( v[3] >= 0.09f && v[3] <= 0.26f && v[4] >= 0.25f && v[4] <= 0.55f && v[5] >= 0.09f && v[5] <= 0.26f )
                    bodies.push_back( Vector3{ v[0], v[1], v[2] } );
            }
            bool stacked = false;
            for ( const Vector3 &h : heads )
                for ( const Vector3 &b : bodies )
                    stacked = stacked || ( std::abs( h.x - b.x ) < 0.15f && std::abs( h.z - b.z ) < 0.15f && h.y - b.y >= 0.3f &&
                                           h.y - b.y <= 0.65f );
            if ( skinHead || stacked )
            {
                if ( allowed.count( sh.m_name ) )
                    found.insert( sh.m_name );
                else
                    byHand.insert( sh.m_name );
            }
            if ( !person ) continue;
            ++shapesWith;
            MeshBuilder            m;
            std::vector<PartModel> parts;
            errors += buildDataShape( m, sh, &parts );
        }
        for ( const std::string &n : byHand ) std::printf( "      a person built by hand? %s\n", n.c_str() );
        std::printf( "      %d data shapes with people\n", shapesWith );
        check( byHand.empty(), "every person of the data shapes is a figure, not blobs and boxes" );
        check( shapesWith > 200 && errors == 0, "the person lines of the data shapes read" );
        for ( const std::string &n : allowed )
            if ( !found.count( n ) ) std::printf( "      not needed: %s\n", n.c_str() );
        check( found.size() == allowed.size(), "no exception of that list is left over" );
        figures = 0;
        for ( int a = 0; a < static_cast<int>( ActE::COUNT ); ++a )
        {   // Each act: a figure that stands on the ground or on its seat, and reaches what it is told to.
            PersonSpec p;
            p.m_act = static_cast<ActE>( a );
            MeshBuilder m;
            buildPerson( m, p, FigureDetailE::BAKED );
            Vector3 lo{}, hi{};
            const bool any = m.bounds( lo, hi );
            const bool ground = p.m_act == ActE::RIDE || p.m_act == ActE::SWIM || ( any && lo.y > -0.12f && lo.y < 0.12f );
            if ( !ground ) std::printf( "      %s: from %.2f to %.2f\n", ActNames[a], static_cast<double>( lo.y ), static_cast<double>( hi.y ) );
            figures += any && ground && m.simplified( 0.5f ).triangleCount() > 60 ? 1 : 0;
        }
        check( figures == static_cast<int>( ActE::COUNT ), "every act stands on the ground and is still a figure from afar" );
        PersonSpec p;
        p.m_act = ActE::HOLD;
        p.m_yaw = 1.2f;
        p.m_pos = Vector3{ 2.0f, 0.5f, -1.0f };
        const Vector3 ahead = headingForward( p.m_yaw ), at = { p.m_pos.x + ahead.x * 0.4f, 1.55f, p.m_pos.z + ahead.z * 0.4f };
        p.m_hands = { at };
        Vector3 hands[2];
        personHands( p, hands );
        check( std::min( Vector3Distance( hands[0], at ), Vector3Distance( hands[1], at ) ) < 0.15f, "a hand reaches what it is told to" );
    }
    {   // ---- The animals (Animals.h) ----------------------------------------------------------------------------
        const std::vector<std::string> kinds = animalKinds();
        std::string                    over, floating, inside;
        for ( const std::string &kind : kinds )
            for ( int herd = 0; herd < 2; ++herd )
            {
                AnimalSpec one;
                one.m_kind = kind;
                one.m_herd = herd == 1;
                MeshBuilder near, far;
                buildAnimal( near, one, AnimalDetailE::NEAR );
                buildAnimal( far, one, AnimalDetailE::FAR );
                const int budget = animalBudget( one, AnimalDetailE::NEAR );   // the model of its own, the richest
                if ( near.triangleCount() == 0 || static_cast<int>( near.triangleCount() ) > budget || far.triangleCount() == 0 ||
                     far.triangleCount() > std::max<size_t>( 120, near.triangleCount() * 45 / 100 ) )
                    over += " " + kind + "(" + std::to_string( near.triangleCount() ) + "/" + std::to_string( far.triangleCount() ) + "/" +
                            std::to_string( budget ) + ")";
                // A closed skin with its faces outwards encloses a positive volume.
                const std::vector<float> &p = near.positions();
                double                    volume = 0.0;
                for ( size_t i = 0; i + 8 < p.size(); i += 9 )
                    volume += Vector3DotProduct( Vector3{ p[i], p[i + 1], p[i + 2] },
                                                 Vector3CrossProduct( Vector3{ p[i + 3], p[i + 4], p[i + 5] },
                                                                      Vector3{ p[i + 6], p[i + 7], p[i + 8] } ) );
                if ( volume <= 0.0 ) inside += " " + kind;
            }
        if ( !over.empty() ) std::printf( "      over the budget:%s\n", over.c_str() );
        if ( !inside.empty() ) std::printf( "      inside out:%s\n", inside.c_str() );
        check( kinds.size() > 150 && over.empty(), "every species builds in both details within its budget" );
        check( inside.empty(), "the skins of the animals face outwards" );

        // Feet on the ground: all that walk or stand on land.
        const std::set<std::string> swimmers = { "fish",     "yellowfish", "bluefish",     "clownfish",  "cod",       "sardine",
                                                 "tuna",     "barracuda",  "wrasse",       "coelacanth", "mola",      "shark",
                                                 "greatwhite", "hammerhead", "whaleshark", "tunashark",  "whale",     "blackwhale",
                                                 "orca",     "beluga",     "narwhal",      "dolphin",    "riverdolphin", "manta",
                                                 "seal",     "sealion",    "sealashore",   "walrus",     "dugong",    "squid",
                                                 "octopus",  "crab",       "spidercrab",   "seapenguin" };
        for ( const std::string &kind : kinds )
        {
            if ( swimmers.count( kind ) ) continue;
            AnimalSpec one;
            one.m_kind = kind;
            MeshBuilder near;
            buildAnimal( near, one, AnimalDetailE::NEAR );
            Vector3 lo{}, hi{};
            if ( near.bounds( lo, hi ) && std::abs( lo.y ) > 0.03f ) floating += " " + kind + "(" + std::to_string( lo.y ) + ")";
        }
        if ( !floating.empty() ) std::printf( "      not on the ground:%s\n", floating.c_str() );
        check( floating.empty(), "standing animals have their feet on the ground" );

        // No land animal has two tails (a species that starts as a copy says its own in place of the copied one).
        std::string tails;
        for ( const std::string &kind : kinds )
            if ( !animalSwims( kind ) && animalTails( kind ) > 1 ) tails += " " + kind;
        if ( !tails.empty() ) std::printf( "      more than one tail:%s\n", tails.c_str() );
        check( tails.empty(), "no land animal has more than one tail" );

        // Ears, eyes, fins and horns sit on the body, in every pose.
        std::string loose;
        for ( const std::string &kind : kinds )
        {
            float worst = 0.0f;
            int   in = 0;
            for ( int pose = 0; pose < static_cast<int>( AnimalPoseE::COUNT ); ++pose )
            {
                AnimalSpec one;
                one.m_kind = kind;
                one.m_pose = static_cast<AnimalPoseE>( pose );
                const float off = animalLoosest( one );
                if ( off > worst ) worst = off, in = pose;
            }
            if ( worst > 0.04f ) loose += " " + kind + "(" + AnimalPoseNames[in] + " " + std::to_string( worst ) + ")";
        }
        if ( !loose.empty() ) std::printf( "      roots off the body:%s\n", loose.c_str() );
        check( loose.empty(), "ears, eyes, fins and horns grow out of the body" );

        // The animals built in code stay as long and as broad as they were (traffic hits them as boxes).
        struct Old
        {
            const char *m_kind;   ///< the species
            float       m_back;   ///< as ModelsWorld.cpp places it
            float       m_long;   ///< the length of the old mesh
            float       m_wide;   ///< and its width
        };
        const Old was[] = { { "cow", 1.65f, 3.0f, 0.84f },      { "sheep", 1.05f, 1.6f, 0.72f },
                            { "horse", 1.7f, 3.1f, 0.64f },     { "camel", 2.25f, 3.2f, 0.72f },
                            { "elephant", 3.1f, 5.0f, 2.6f },   { "giraffe", 2.9f, 3.2f, 0.64f },
                            { "zebra", 1.6f, 3.0f, 0.68f },     { "llama", 1.3f, 2.0f, 0.64f },
                            { "bison", 1.95f, 3.3f, 1.1f },     { "moose", 2.2f, 3.3f, 1.8f },
                            { "reindeer", 1.35f, 2.3f, 0.9f },  { "yak", 1.65f, 2.9f, 1.1f } };
        std::string resized;
        for ( const Old &o : was )
        {
            AnimalSpec one;
            one.m_kind = o.m_kind;
            one.m_pose = AnimalPoseE::WALK;
            one.m_backHeight = o.m_back;
            MeshBuilder near;
            buildAnimal( near, one, AnimalDetailE::NEAR );
            Vector3 lo{}, hi{};
            near.bounds( lo, hi );
            const float length = hi.z - lo.z, width = hi.x - lo.x;
            if ( std::abs( length / o.m_long - 1.0f ) > 0.25f || width > o.m_wide * 1.5f || width < o.m_wide * 0.6f )
            {
                std::printf( "      %s: %.2f long (was %.2f), %.2f wide (was %.2f)\n", o.m_kind, length, o.m_long, width, o.m_wide );
                resized += o.m_kind;
            }
        }
        check( resized.empty(), "the animals on the road keep their length and width" );

        // A dog's half at another size keeps its limbs' marks and moves their pivots (else the shader lets it fly).
        auto limbs = []( float scale )
        {
            AnimalSpec dog;
            dog.m_kind = "dog";
            dog.m_scale = scale;
            std::map<int, float> out;
            MeshBuilder          posed;
            posed.appendPosed(
                animalHalf( dog, true, 0.0f ),
                [&]( Vector3 q, int limb, float pivot )
                {
                    if ( limb >= 0 ) out[limb] = pivot;
                    return q;
                },
                Vector3{ 0.0f, 0.0f, 0.0f }, 0.0f, 1.0f );
            return out;
        };
        const std::map<int, float> whole = limbs( 1.0f ), small = limbs( 0.9f );
        bool                       swings = whole.size() == 2 && small.size() == 2;
        for ( const auto &[limb, pivot] : whole )
            swings = swings && small.count( limb ) && std::abs( small.at( limb ) - 0.9f * pivot ) < 0.002f;
        check( swings, "a scaled dog's legs still swing about its hips" );

        // Completeness: nothing that names an animal is still two or more blobs without the word "animal".
        const char *const words[] = {
            "wildebeest", "springbok", "orangutan", "jaguar",  "caiman",   "wombat",   "sloth",    "longhorn", "muskie",   "camel",
            "horse",      "cow",       "cattle",    "ox",      "oxen",     "bull",     "goat",     "sheep",    "dog",      "cat",
            "pig",        "elephant",  "deer",      "bird",    "parrot",   "monkey",   "bear",     "fish",     "duck",     "goose",
            "geese",      "hen",       "chicken",   "rooster", "llama",    "yak",      "buffalo",  "donkey",   "mule",     "whale",
            "seal",       "reindeer",  "eagle",     "owl",     "swan",     "stork",    "crane",    "penguin",  "snake",    "lizard",
            "turtle",     "frog",      "lion",      "tiger",   "wolf",     "wolves",   "fox",      "hare",     "rabbit",   "bison",
            "moose",      "kangaroo",  "panda",     "koala",   "ibex",     "pelican",  "gull",     "heron",    "flamingo", "ostrich",
            "emu",        "otter",     "beaver",    "squirrel", "tapir",   "pony",     "zebu",     "alpaca",   "giraffe",  "zebra",
            "rhino",      "hippo",     "antelope",  "lynx",    "boar",     "raccoon",  "iguana",   "crab",     "lobster",  "bat",
            "vulture",    "falcon",    "peacock",   "animal",  "herd",     "flock",    "dolphin",  "crocodile", "alligator", "lamb" };
        // What stays as it is, each for its reason.
        const std::pair<const char *, const char *> kept[] = {
            { "ARTS_SCIENCES", "a museum like a whale" },       { "BLACK_BULL_BILLBOARD", "a flat silhouette" },
            { "BARCELOS_ROOSTER", "the painted folk figure" },  { "T_PILLAR", "a carved stone" },
            { "DRYSTONE_WALL_GRID", "walls and bushes" },       { "DALA_HORSE", "the painted wooden toy" },
            { "FANTASY_COFFINS", "coffins" },                   { "PAINTED_MUD_HOUSE", "a painted wall" },
            { "LOBSTER_SHACK", "buoys" },                       { "HEX_SIGN_BARN", "painted signs" },
            { "TOTEM_POLE", "carved figures" },                 { "PARRILLA_GRILL", "meat on the fire" },
            { "WILLYS_JEEP", "a jeep's load" },                 { "CONCH_SHELL_PILE", "shells" },
            { "CORRUGATED_SHEEP", "made of corrugated iron" },  { "GIANT_MUSKIE", "a fibreglass fish" },
            { "LAMB_ON_THE_CROSS", "meat on the fire" },        { "WHALE_FLUKE", "a tail in the air" },
            { "GIANT_MANEKI_NEKO", "the beckoning cat figure" },{ "JEEPNEY", "chrome ornaments" },
            { "SARDINE_GRILL", "fish on the grill" },           { "SPIT_ROAST_LAMB", "meat on the spit" },
            { "FISH_SMOKEHOUSE", "smoke" },                     { "BIG_LOBSTER", "a giant ornament" },
            { "SILO_ART", "a mural" },                          { "PINATA_STALL", "paper figures" },
            { "FLYING_FOXES", "bats hanging head down" },       { "FISH_MARKET_TABLES", "fish on a table" },
            { "ROCK_ART_OVERHANG", "paintings" },               { "CUTE_BARRICADES", "plastic frog barriers" },
            { "SORGHUM_FIELD", "a scarecrow boy's field" },     { "GIANT_HANUMAN", "a god's statue" },
            { "GIANT_SHIVA", "a god's statue" },                { "STONE_CARVING_YARD", "half carved blocks" },
            { "LION_DANCE", "a costume" },                      { "ASADO_CROSS", "meat on the fire" },
            { "METAL_ART_STALL", "flat metal work" },           { "KINDERGARTEN_BUS", "a bus with a face" },
            { "TRAIN_SHINKANSEN", "a train" },                  { "STAND_SMOKED_FISH", "smoked fish" },
            { "STAND_SPIT_ROAST", "meat on the spit" },         { "STAND_PACIFIC", "fish on a string" },
            { "RH_BRASS_LIZARD", "a neon sign; its blobs are cactus tips and lamps" } };
        std::string left;
        for ( const DataShape &sh : dataShapes() )
        {
            std::string text = sh.m_name;
            int         blobs = 0, animals = 0;
            for ( std::string_view raw : sh.m_lines )
            {
                const std::string line( raw );
                const std::vector<std::string> w = splitLine( line, ' ' );
                if ( w.empty() ) continue;
                if ( w[0][0] == '#' ) text += " " + line;
                if ( w[0] == "blob" ) ++blobs;
                if ( w[0] == "animal" ) ++animals;
            }
            if ( blobs < 2 || animals > 0 ) continue;
            for ( char &c : text ) c = std::isalpha( static_cast<unsigned char>( c ) ) ? static_cast<char>( std::tolower( static_cast<unsigned char>( c ) ) ) : ' ';
            text = " " + text + " ";
            bool names = false;
            for ( const char *w : words )
                for ( const char *ending : { " ", "s ", "es " } )
                    names = names || text.find( std::string( " " ) + w + ending ) != std::string::npos;
            if ( !names ) continue;
            bool excused = false;
            for ( const auto &[name, why] : kept ) excused = excused || sh.m_name == name;
            if ( !excused ) left += " " + sh.m_name;
        }
        if ( !left.empty() ) std::printf( "      still blobs:%s\n", left.c_str() );
        check( left.empty(), "no animal is left as a heap of blobs" );
    }
    {   // The water side of the towns (data/waterfronts.txt, Waterfront.h).
        check( frontErrors() == 0, "data/waterfronts.txt reads without errors" );
        const bool list = std::getenv( "SUNSTREAK_TEST_WATERFRONTS" ) != nullptr;
        bool       all = true;
        int        towns = 0;
        int        count[static_cast<int>( FrontE::COUNT )] = {};
        const BiomeDef *sample[static_cast<int>( FrontE::COUNT )] = {};
        for ( int b = 0; b < biomeCount(); ++b )
        {
            const BiomeDef &d = biomeDef( static_cast<BiomeE>( b ) );
            const bool      left = d.m_terrain.m_waterLeft > 0.5f, right = d.m_terrain.m_waterRight > 0.5f;
            if ( !d.m_country || !( left || right ) || !townPlace( d ) ) continue;
            ++towns;
            all = all && frontParticular( d ) > 0;
            const int kind = static_cast<int>( frontLook( d ).m_kind );
            ++count[kind];
            if ( !sample[kind] ) sample[kind] = &d;
            if ( list )
                std::printf( "      WATER %s | %s | %s | %s%s | level %.1f | kind %d line %d\n", d.m_name ? d.m_name : "?",
                             d.m_country, d.m_region ? d.m_region : "", left ? "L" : "", right ? "R" : "",
                             static_cast<double>( d.m_terrain.m_seaLevel ), kind, frontParticular( d ) );
        }
        std::printf( "      %d towns by the water: %d promenade, %d canal, %d lagoon, %d malecon, %d riverside, %d harbour\n",
                     towns, count[0], count[1], count[2], count[3], count[4], count[5] );
        check( all && towns > 40, "every town by the water has a waterfront" );
        // The land's rows end at the wall.
        {
            bool low = true, outward = true;
            for ( float canal : { 0.0f, 26.0f } )
            {
                FrontLook look;
                look.m_canal = canal;
                float lateral[11], height[11];
                for ( int k = 0; k < 11; ++k ) lateral[k] = 6.0f + 3.0f * static_cast<float>( k * k ), height[k] = 4.0f * k;
                frontLand( look, 6.0f, -4.0f, 1.0f, lateral, height, 11 );
                for ( int k = 0; k < 11; ++k ) low = low && height[k] <= 0.0f;
                for ( int k = 1; k < 11; ++k ) outward = outward && lateral[k] > lateral[k - 1];
            }
            check( low && outward, "the land at a waterfront never rises above the pavement" );
        }
        // Every kind, 100 m of it on a straight level road: nothing tall within 3 m of the road, within the budgets.
        Models models;
        models.buildScenery();
        bool clear = true, near6000 = true, far800 = true;
        for ( int kind = 0; kind < static_cast<int>( FrontE::COUNT ); ++kind )
        {
            const BiomeDef *place = sample[kind];
            if ( !place ) continue;
            // Once without the trees (they may stand near the road, as lamps and posts do), once with them.
            for ( const bool trees : { false, true } )
            {
                MeshBuilder           ground, near, far, people;
                std::vector<Collider> colliders;
                LifeOut               life;
                life.m_things = &near;
                life.m_people = &people;
                life.m_cap = 5;
                FrontLook look = frontLook( *place );
                if ( !trees ) look.m_tree = -1;
                for ( int j = 0; j < 20; ++j )
                {
                    FrontSite site;
                    site.m_j = 100 + j;
                    site.m_seed = 3;
                    site.m_look = &look;
                    site.m_water = -1.4f;
                    site.m_edge = 0.0f;
                    // The town's own houses on a canal's far quay.
                    const PlaceStyles &styles = placeStyles( *place );
                    for ( size_t r = 0; styles.m_any && r < styles.m_ofRule.size() && !site.m_houses; ++r )
                    {
                        const BuildingStyle *style = styles.m_front[r] ? styles.m_front[r] : styles.m_ofRule[r];
                        if ( style && style->m_lot > 0 ) site.m_houses = style;
                    }
                    site.m_ctx.m_country = place->m_country;
                    site.m_ctx.m_is = countryPlace( place->m_country );
                    site.m_ctx.m_fleet = countryInfo( place->m_country ).m_fleet;
                    site.m_at = [j]( float t, float away, float y )
                    { return Vector3{ away, y, ( static_cast<float>( j ) + t ) * SegmentLength }; };
                    buildWaterfront( site, FrontOut{ ground, near, far, colliders, models, life } );
                }
                for ( const MeshBuilder *m : { &ground, &near, &far, &people } )
                {
                    const std::vector<float> &p = m->positions();
                    for ( size_t i = 0; !trees && i + 2 < p.size(); i += 3 )
                        clear = clear && ( p[i] >= 3.0f || p[i + 1] <= 1.1f );
                }
                if ( !trees ) continue;
                const size_t nearTris = ground.triangleCount() + near.triangleCount() + people.triangleCount(),
                             farTris = ground.triangleCount() + far.triangleCount();
                std::printf( "      %s: %zu triangles near (%zu of them people), %zu far, per 100 m\n", place->m_name,
                             nearTris, people.triangleCount(), farTris );
                // (The people on a waterfront stand beside the road and are round: up to 7000 of these.)
                near6000 = near6000 && nearTris <= 13000;
                far800 = far800 && farTris <= 800;
            }
        }
        check( clear, "nothing over 1.1 m within 3 m of the road on a waterfront" );
        check( near6000 && far800, "a waterfront keeps its triangle budgets" );
    }
    {   // Pavements (data/pavements.txt) and side streets (SideStreet.h).
        check( pavementErrors() == 0, "data/pavements.txt reads without errors" );
        auto kindOf = [&]( const char *name, PaveE kind )
        {
            for ( int b = 0; b < biomeCount(); ++b )
            {
                const BiomeDef &d = biomeDef( static_cast<BiomeE>( b ) );
                if ( d.m_name && std::string( d.m_name ) == name ) return pavementLook( d ).m_kind == kind;
            }
            return false;
        };
        check( kindOf( "NEW YORK", PaveE::CONCRETE ) && kindOf( "LISBON", PaveE::WAVES ) &&
                   kindOf( "PARIS", PaveE::SLABS ) && kindOf( "TOKYO", PaveE::TACTILE ),
               "the famous towns have their pavements" );
        Models models;
        models.buildScenery();
        size_t       most = 0, mostFar = 0, towns = 0;
        bool         clear = true;
        for ( int b = 0; b < biomeCount(); ++b )
        {
            const BiomeDef &place = biomeDef( static_cast<BiomeE>( b ) );
            const PlaceStyles &styles = placeStyles( place );
            if ( !place.m_country || !styles.m_any ) continue;
            ++towns;
            SideSite site;
            site.m_seed = 977u * static_cast<uint64_t>( b );
            site.m_edge = 9.0f;
            site.m_rule = &place;
            site.m_styles = &styles;
            for ( size_t r = 0; r < place.m_props.size(); ++r )
                if ( styles.m_ofRule[r] ) site.m_houses.emplace_back( r, static_cast<float>( site.m_houses.size() + 1 ) );
            site.m_ground = []( float d, float w, float lift ) { return Vector3{ d, lift, w }; };
            MeshBuilder           road, near, far;
            std::vector<Collider> colliders;
            buildSideStreet( site, models, SideMeshes{ road, near, far, colliders } );
            most = std::max( most, road.triangleCount() + near.triangleCount() );
            mostFar = std::max( mostFar, road.triangleCount() + far.triangleCount() );
            // Behind the road's pavement everything that stands, and nothing but the roadway before it.
            Vector3 lo{}, hi{};
            if ( near.bounds( lo, hi ) ) clear = clear && lo.x >= site.m_pave - 0.05f;
            if ( far.bounds( lo, hi ) ) clear = clear && lo.x >= site.m_pave - 0.05f;
            for ( size_t v = 0; v * 3 < road.positions().size(); ++v )
                clear = clear && road.positions()[v * 3] >= -0.01f &&
                        ( road.positions()[v * 3 + 1] < 0.1f || road.positions()[v * 3] >= site.m_pave - 0.05f );
            for ( const Collider &col : colliders ) clear = clear && col.m_x > site.m_edge + site.m_pave;
        }
        std::printf( "      side streets of %zu towns: up close at most %zu triangles, from afar %zu\n", towns, most, mostFar );
        check( towns > 100 && most <= SideNearBudget && mostFar <= SideFarBudget, "side streets keep their budgets" );
        check( clear, "nothing of a side street stands on the road or its pavement" );
    }
    if ( const char *dump = std::getenv( "SUNSTREAK_DUMP" ) )
    {
        std::FILE *out = std::fopen( dump, "w" );
        for ( const DataShape &sh : dataShapes() )
        {
            MeshBuilder            m;
            std::vector<PartModel> parts;
            buildDataShape( m, sh, &parts );
            for ( const PartModel &p : parts ) m.append( p.m_mesh, Vector3{ 0, 0, 0 }, 0.0f, 1.0f );
            const Vector3 e = m.extent();
            const float   size = std::max( { e.x, e.y, e.z } );
            MeshBuilder   far;
            if ( vehicleShape( sh ) )
                buildDataShape( far, sh );
            else if ( size >= 1.5f )
                far = m.simplified( std::clamp( size * 0.025f, 0.3f, 2.0f ) );
            std::fprintf( out, "%s %zu %zu\n", sh.m_name.c_str(), m.triangleCount(), far.triangleCount() );
        }
        std::fclose( out );
    }
    {   // Out of view is not drawn, and only what is out of view: the box round a chunk holds all of its meshes.
        BakedChunk c;
        c.m_ground.tri( { -40, 0, 0 }, { 40, 0, 0 }, { 0, 0, 80 }, WHITE );
        c.m_scenery.tri( { 200, 30, 10 }, { 210, 0, 10 }, { 200, 0, 20 }, WHITE );
        c.m_glass.tri( { 0, -12, 5 }, { 1, -12, 5 }, { 0, -12, 6 }, WHITE );
        boundChunk( c );
        bool holds = true;
        for ( const MeshBuilder *m : { &c.m_ground, &c.m_scenery, &c.m_glass } )
            for ( size_t i = 0; i + 2 < m->positions().size(); i += 3 )
            {
                const float *p = &m->positions()[i];
                holds = holds && p[0] >= c.m_bounds.m_min.x && p[0] <= c.m_bounds.m_max.x && p[1] >= c.m_bounds.m_min.y &&
                        p[1] <= c.m_bounds.m_max.y && p[2] >= c.m_bounds.m_min.z && p[2] <= c.m_bounds.m_max.z;
            }
        check( holds, "a chunk's box holds everything of it" );
        const ViewVolume view = ViewVolume::of( { 0, 0, 1 }, { 0, 1, 0 }, 60.0f, 16.0f / 9.0f, 0.3f, 2600.0f, 2.2e-5f );
        auto             at = [&]( float x, float y, float z )
        { return view.sees( Bounds{ { x - 1, y - 1, z - 1 }, { x + 1, y + 1, z + 1 } } ); };
        check( at( 0, 0, 100 ) && at( 0, 0, 2000 - 100 ) && !at( 0, 0, -100 ) && !at( 500, 0, 100 ) &&
                   !at( -500, 0, 100 ) && !at( 0, 300, 100 ) && !at( 0, 0, 3000 ),
               "only what lies in the view's pyramid counts as seen" );
        // Far off, the bend pulls a high thing down into view, and the test knows it.
        check( at( 0, 595, 1000 ) && !at( 0, 700, 1000 ), "the planet bend is in the test of what is seen" );
        const LightVolume sun{ { 0, 0, 0 }, { 1, 0, 0 }, { 0, 0, 1 }, 80.0f };
        check( sun.sees( Bounds{ { 70, 0, 0 }, { 90, 5, 5 } } ) && !sun.sees( Bounds{ { 90, 0, 0 }, { 95, 5, 5 } } ) &&
                   !sun.sees( Bounds{} ),
               "the shadow map takes what reaches into its square" );
    }
    {   // A chunk's vertex data goes in slices: all of it, in order, never more than the budget at once.
        const std::vector<size_t> sizes = { 2500, 0, 700, 1000 };
        UploadCursor              at;
        std::vector<size_t>       gone( sizes.size(), 0 );
        bool                      ordered = true, done = false;
        size_t                    last = 0;
        int                       frames = 0;
        for ( ; !done && frames < 20; ++frames )
        {
            size_t now = 0;
            done = at.advance( sizes, 1024,
                               [&]( size_t stream, size_t offset, size_t bytes )
                               {
                                   ordered = ordered && stream >= last && offset == gone[stream];
                                   last = stream;
                                   gone[stream] += bytes;
                                   now += bytes;
                               } );
            ordered = ordered && now <= 1024;
        }
        check( done && ordered && gone == sizes && frames == 5, "a chunk's data is copied whole, in order, a budget at a time" );
    }
    {   // The squares answer what stands over a spot just as a walk over all triangles does.
        MeshBuilder m;
        for ( int i = 0; i < 400; ++i )
        {
            const float x = static_cast<float>( ( i * 37 ) % 211 ) - 100.0f, z = static_cast<float>( ( i * 53 ) % 97 );
            const float y = static_cast<float>( i % 7 ), w = i % 100 == 0 ? 150.0f : 1.0f + static_cast<float>( i % 5 );
            m.tri( { x, y, z }, { x + w, y + 1, z }, { x, y, z + w * 0.5f }, WHITE );
            m.tri( { x, y, z }, { x, y + 4, z }, { x + w, y, z }, WHITE );   // a wall: a line seen from above
        }
        const BlockGrid grid( m );
        int             same = 0, hit = 0;
        for ( int i = 0; i < 2000; ++i )
        {
            // (Off the walls' own lines: exactly on one, the walk counts a wall however far along it.)
            const float x = static_cast<float>( ( i * 29 ) % 2503 ) * 0.1f - 120.0137f;
            const float z = static_cast<float>( ( i * 17 ) % 1201 ) * 0.1f - 9.9863f;
            const float r = static_cast<float>( i % 4 ) * 0.7f, y0 = static_cast<float>( i % 9 ) - 1.0f;
            const bool  a = m.blocked( x, z, r, y0, y0 + 2.0f );
            same += a == grid.blocked( x, z, r, y0, y0 + 2.0f );
            hit += a;
        }
        check( same == 2000 && hit > 50 && hit < 1950, "the block grid answers as the walk over every triangle" );
    }
    {   // Appending writes every array itself: places, painted keys, a season that changes nothing.
        MeshBuilder src, plain, summer;
        src.tri( { 1, 0, 0 }, { 1, 2, 0 }, { 1, 0, 2 }, keyA( 1.0f ), Mat{ 0.25f, 0.5f } );
        const Color      keys[3] = { { 200, 100, 50, 255 }, { 1, 2, 3, 255 }, { 4, 5, 6, 255 } };
        const SeasonLook still{};
        for ( int i = 0; i < 3; ++i ) plain.append( src, { 10.0f, 1.0f, 0.0f }, 0.0f, 2.0f, 1.0f, keys );
        for ( int i = 0; i < 3; ++i ) summer.append( src, { 10.0f, 1.0f, 0.0f }, 0.0f, 2.0f, 1.0f, keys, &still );
        check( plain.vertexCount() == 9 && plain.colors().size() == 36 && plain.materials().size() == 18 &&
                   plain.normals().size() == 27,
               "appending three times gives nine whole vertices" );
        check( plain.positions() == summer.positions() && plain.colors() == summer.colors(), "a still season changes nothing" );
        check( plain.colors()[0] == 200 && plain.colors()[1] == 100 && plain.colors()[3] == 255, "the key colour is painted" );
        check( plain.positions()[4] == 5.0f && plain.materials()[0] == 0.25f && plain.materials()[1] == 0.5f,
               "scaled, moved, its material kept" );
    }
    roundTests();
    motorcycleTests();
    sledTests( check );
    packTests();
    {   // The lane behind a snow plough.
        ClearedStrip ahead;   // one that drives the player's way: behind it is below it
        ahead.m_blade = 1000.0;
        ahead.m_far = 1000.0 - ClearedLength;
        ClearedStrip against = ahead;   // one coming the other way: behind it is above it
        against.m_far = 1000.0 + ClearedLength;
        check( clearedShare( ahead, 999.0 ) == 1.0f && clearedShare( ahead, 1001.0 ) == 0.0f &&
                   clearedShare( against, 1001.0 ) == 1.0f && clearedShare( against, 999.0 ) == 0.0f,
               "a plough's lane lies behind its blade, whichever way it drives" );
        check( clearedShare( ahead, ahead.m_far + 0.5 * ClearedFade ) == 0.5f && clearedShare( ahead, ahead.m_far - 1.0 ) == 0.0f &&
                   ClearedLength >= 400.0,
               "it fades back to snow at its far end" );
        check( ploughShape( "CU_PLOUGH_FI" ) && !ploughShape( "CU_WED_DE" ), "a plough is known by its shape" );
    }
    {   // A town's market: one a stage, 60 to 150 m of it, on the same spot for the same seed.
        Track way( 7 );
        way.generateTo( way.stageStart( 4 ) );
        bool fits = true;
        for ( int st = 0; st < 3; ++st )
        {
            const TownMarket m = townMarket( way, st ), again = townMarket( way, st );
            const double     length = static_cast<double>( m.m_count ) * SegmentLength;
            fits = fits && m.m_from == again.m_from && length >= 60.0 && length <= 150.0 && m.m_from >= way.stageSegment( st ) &&
                   m.m_from + m.m_count <= way.stageSegment( st + 1 ) && std::abs( m.m_side ) == 1.0f;
        }
        check( fits, "a town's market lies within its stage, 60 to 150 m long" );
    }
    splitTests( check );
    routePlanTests( check );
    careerTests( check );
    seaRoadTests( check );
    parallelBakeTests();
    pisteTests();
    std::printf( "%d failure(s)\n", g_failures );
    return g_failures;
}
