/**
 * @file MemLogSystem.cpp
 * @brief The system's counts of the process's memory, apart from MemLog.cpp because the Windows headers and raylib's do
 *        not go together.
 *
 * @author Rene Weller
 */
#include "MemLog.h"

#if defined( _WIN32 )
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <psapi.h>
#else
#include <fstream>
#endif

namespace sunstreak
{

ProcessMemory processMemory()
{
    ProcessMemory out;
#if defined( _WIN32 )
    PROCESS_MEMORY_COUNTERS_EX c{};
    if ( K32GetProcessMemoryInfo( GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS *>( &c ), sizeof c ) )
    {
        out.m_working = c.WorkingSetSize;
        out.m_private = c.PrivateUsage;
        out.m_peakWorking = c.PeakWorkingSetSize;
    }
#else
    std::ifstream in( "/proc/self/status" );
    std::string   word;
    size_t        kb = 0;
    while ( in >> word )
    {
        if ( word == "VmRSS:" && in >> kb ) out.m_working = kb * 1024;
        if ( word == "VmData:" && in >> kb ) out.m_private = kb * 1024;
        if ( word == "VmHWM:" && in >> kb ) out.m_peakWorking = kb * 1024;
    }
#endif
    return out;
}

}   // namespace sunstreak
