/**
 * @file StationTool.cpp
 * @brief "SunstreakTests --station KEY|all SEED SECONDS OUTDIR [--stems]": a station by itself as WAV files, without a
 *        window or a sound device, for tools/radio/measure.py.
 * @author Rene Weller
 */
#include "Music.h"
#include "MusicRegions.h"
#include "StationData.h"

#include <raylib.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <string>

/// @cond
#ifdef _WIN32
// (declared by hand: windows.h and raylib.h name some functions alike)
extern "C" __declspec( dllimport ) void *__stdcall GetCurrentThread();
extern "C" __declspec( dllimport ) int __stdcall GetThreadTimes( void *thread, unsigned long long *created,
                                                                 unsigned long long *ended, unsigned long long *kernel,
                                                                 unsigned long long *user );
#endif
/// @endcond

namespace
{

/**
 * @brief How long this thread has computed: other programs on the machine do not count.
 * @return seconds
 */
double computedSeconds()
{
#ifdef _WIN32
    unsigned long long created = 0, ended = 0, kernel = 0, user = 0;
    GetThreadTimes( GetCurrentThread(), &created, &ended, &kernel, &user );
    return static_cast<double>( kernel + user ) * 1e-7;
#else
    return static_cast<double>( std::clock() ) / CLOCKS_PER_SEC;
#endif
}

/** @brief The parts' names, by StemE. */
const char *const StemNames[] = { "drums", "hats", "bass", "chords", "lead", "comp", "synth", "perc" };

/**
 * @brief Writes samples as a 32-bit WAV.
 *
 * @param[in] path  where
 *
 * @param[in] wave  interleaved stereo
 *
 * @return success
 */
bool writeWav( const std::string &path, std::vector<float> &wave )
{
    Wave w{};
    w.frameCount = static_cast<unsigned>( wave.size() / 2 );
    w.sampleRate = 48000;
    w.sampleSize = 32;
    w.channels = 2;
    w.data = wave.data();
    return ExportWave( w, path.c_str() );
}

}   // namespace

/**
 * @brief The tool.
 *
 * @param[in] argc  what follows "--station": their number
 *
 * @param[in] argv  and they
 *
 * @return 0, 1 if a file could not be written or a station's data is wrong, 2 for a wrong call
 */
int stationTool( int argc, char **argv )
{
    using namespace sunstreak;
    if ( argc < 4 )
    {
        std::fprintf( stderr, "--station KEY|NUMBER|all SEED SECONDS OUTDIR [--stems] [--drive 0..1]\n" );
        return 2;
    }
    SetTraceLogLevel( LOG_WARNING );
    const std::string want = argv[0];
    const uint64_t    seed = std::strtoull( argv[1], nullptr, 10 );
    const float       seconds = static_cast<float>( std::atof( argv[2] ) );
    const std::string dir = argv[3];
    bool              stems = false;
    float             drive = 0.5f;
    for ( int i = 4; i < argc; ++i )
    {
        if ( std::strcmp( argv[i], "--stems" ) == 0 ) stems = true;
        if ( std::strcmp( argv[i], "--drive" ) == 0 && i + 1 < argc ) drive = static_cast<float>( std::atof( argv[++i] ) );
    }
    const StationBank &bank = stationBank();
    for ( const std::string &e : bank.m_errors ) std::printf( "error %s\n", e.c_str() );
    std::filesystem::create_directories( dir );
    bool ok = true;
    int  found = 0;
    for ( int station = 0; station < stationCount(); ++station )
    {
        const int   mine = station - ClassicStations;
        std::string key = mine >= 0 ? bank.m_stations[static_cast<size_t>( mine )].m_key : std::to_string( station );
        if ( !( want == "all" ? mine >= 0 : want == key || want == std::to_string( station ) ) ) continue;
        ++found;
        const std::string stem = dir + "/" + key + "-" + std::to_string( seed );
        std::string       log;
        const double      from = computedSeconds();
        std::vector<float> wave = renderStation( seed, station, seconds, ~0u, mine >= 0 ? &log : nullptr, drive );
        const double       took = computedSeconds() - from;
        ok = writeWav( stem + ".wav", wave ) && ok;
        float trim = 1.0f;
        if ( mine >= 0 ) trim = bank.m_stations[static_cast<size_t>( mine )].m_trim;
        std::ofstream( stem + ".txt" ) << "station " << station << " " << key << "\nname " << stationName( station )
                                       << "\ncost " << took / seconds << "\ntrim " << trim << "\n"
                                       << log;
        if ( stems && mine >= 0 )
            for ( int s = 0; s < static_cast<int>( StemE::COUNT ); ++s )
            {
                std::vector<float> part = renderStation( seed, station, seconds, 1u << s, nullptr, drive );
                ok = writeWav( stem + "-" + StemNames[s] + ".wav", part ) && ok;
            }
        std::printf( "rendered %s\n", stem.c_str() );
    }
    if ( !found )
    {
        std::fprintf( stderr, "no such station: %s\n", want.c_str() );
        return 2;
    }
    return ok && bank.m_errors.empty() ? 0 : 1;
}
