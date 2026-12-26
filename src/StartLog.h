/**
 * @file StartLog.h
 * @brief Where the time of the start goes: with SUNSTREAK_STARTLOG=file set, every mark adds a line to that file (for
 *        testing; without it a mark costs one comparison).
 * @author Rene Weller
 */
#pragma once

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>

namespace sunstreak
{

/** @brief Bytes of vertex buffers made so far (a running total, for the start log). */
inline std::atomic<long long> g_uploadedBytes{ 0 };

/**
 * @brief Notes that a phase of the start is over.
 * @param[in] what  the phase just finished
 */
inline void startMark( const char *what )
{
    using Clock = std::chrono::steady_clock;
    static const char             *path = std::getenv( "SUNSTREAK_STARTLOG" );
    static const Clock::time_point first = Clock::now();
    static Clock::time_point       last = first;
    if ( !path ) return;
    const Clock::time_point now = Clock::now();
    if ( std::FILE *f = std::fopen( path, "a" ) )
    {
        std::fprintf( f, "%8.1f ms %+8.1f  %7.1f MB up  %s\n", std::chrono::duration<double, std::milli>( now - first ).count(),
                      std::chrono::duration<double, std::milli>( now - last ).count(),
                      static_cast<double>( g_uploadedBytes.load() ) / 1048576.0, what );
        std::fclose( f );
    }
    last = now;
}

}   // namespace sunstreak
