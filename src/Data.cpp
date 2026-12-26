/**
 * @file Data.cpp
 * @brief Reading the data files: from the folder SUNSTREAK_DATA names, else from the copies built into the program.
 * @author Rene Weller
 */
#include "Data.h"
#include "StartLog.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string_view>
#include <thread>

namespace sunstreak
{

namespace
{

std::string      g_found;             ///< the data folder a reload found (empty: none)
std::atomic<int> g_generation{ 0 };   ///< bumped by every reload

/**
 * @brief The folder that overrides the built-in data.
 * @return its path, or empty
 */
std::string overrideDir()
{
    const char *dir = std::getenv( "SUNSTREAK_DATA" );
    return dir ? std::string( dir ) : g_found;
}

/**
 * @brief Trims spaces, tabs and carriage returns.
 * @param[in] s  the text
 * @return it, trimmed
 */
std::string trim( const std::string &s )
{
    const size_t a = s.find_first_not_of( " \t\r\n" );
    if ( a == std::string::npos ) return {};
    const size_t b = s.find_last_not_of( " \t\r\n" );
    return s.substr( a, b - a + 1 );
}

}   // namespace

std::string dataText( const std::string &name )
{
    const std::string dir = overrideDir();
    if ( !dir.empty() )
    {
        std::ifstream in( dir + "/" + name, std::ios::binary );
        if ( in )
        {
            std::stringstream ss;
            ss << in.rdbuf();
            return ss.str();
        }
    }
    for ( const EmbeddedFile &f : embeddedFiles() )
        if ( name == f.m_name ) return std::string( reinterpret_cast<const char *>( f.m_data ), f.m_size );
    return {};
}

std::string_view dataBuiltIn( const std::string &name )
{
    const std::string dir = overrideDir();
    if ( !dir.empty() && std::ifstream( dir + "/" + name, std::ios::binary ) ) return {};
    for ( const EmbeddedFile &f : embeddedFiles() )
        if ( name == f.m_name ) return { reinterpret_cast<const char *>( f.m_data ), f.m_size };
    return {};
}

std::vector<std::string> dataNames( const std::string &prefix )
{
    std::vector<std::string> names;
    const std::string        dir = overrideDir();
    if ( !dir.empty() )
    {
        std::error_code ec;
        for ( const auto &e : std::filesystem::recursive_directory_iterator( dir, ec ) )
        {
            if ( !e.is_regular_file() ) continue;
            std::string rel = std::filesystem::relative( e.path(), dir, ec ).generic_string();
            if ( rel.rfind( prefix, 0 ) == 0 && e.path().extension() == ".txt" ) names.push_back( rel );
        }
    }
    for ( const EmbeddedFile &f : embeddedFiles() )
        if ( std::string( f.m_name ).rfind( prefix, 0 ) == 0 &&
             std::find( names.begin(), names.end(), f.m_name ) == names.end() )
            names.push_back( f.m_name );
    std::sort( names.begin(), names.end() );
    return names;
}

std::vector<std::string> dataLines( const std::string &text )
{
    std::vector<std::string> lines;
    std::stringstream        ss( text );
    std::string              line;
    while ( std::getline( ss, line ) )
    {
        const size_t hash = line.find( '#' );
        if ( hash != std::string::npos ) line.erase( hash );
        line = trim( line );
        if ( !line.empty() ) lines.push_back( line );
    }
    return lines;
}

std::vector<std::string> splitLine( const std::string &line, char sep )
{
    std::vector<std::string> parts;
    std::string              cur;
    for ( char c : line + sep )
    {
        if ( c == sep || ( sep == ' ' && c == '\t' ) )
        {
            cur = trim( cur );
            if ( !cur.empty() || sep != ' ' ) parts.push_back( cur );
            cur.clear();
        }
        else
        {
            cur += c;
        }
    }
    return parts;
}

int dataGeneration()
{
    return g_generation.load( std::memory_order_acquire );
}

std::string reloadData( const std::string &programDir )
{
    namespace fs = std::filesystem;
    g_found.clear();
    std::error_code ec;
    for ( fs::path base : { fs::current_path( ec ), fs::path( programDir ) } )
        for ( int up = 0; up < 4 && g_found.empty() && !base.empty(); ++up, base = base.parent_path() )
            if ( fs::is_directory( base / "data" / "places", ec ) ) g_found = ( base / "data" ).string();
    g_generation.fetch_add( 1, std::memory_order_acq_rel );
    return overrideDir();
}

namespace
{

/**
 * @brief Reads the shapes of one file. (Half a million lines go through here at the start: no copies on the way.)
 * @param[in] text      the file
 * @param[in] creature  it is one of data/creatures
 * @param[in] builtIn   the text stays: its lines are kept as places in it
 * @return its shapes, in order
 */
std::vector<DataShape> readShapes( std::string_view text, bool creature, bool builtIn )
{
    std::vector<DataShape> out;   // (lines before a file's first shape belong to none)
    constexpr const char  *Blank = " \t\r\n";
    auto                   trimmed = []( std::string_view s )
    {
        const size_t a = s.find_first_not_of( Blank );
        return a == std::string_view::npos ? std::string_view() : s.substr( a, s.find_last_not_of( Blank ) - a + 1 );
    };
    for ( size_t at = 0; at < text.size(); )
    {
        const size_t     end = std::min( text.find( '\n', at ), text.size() );
        std::string_view line = text.substr( at, end - at );
        at = end + 1;
        line = trimmed( line.substr( 0, line.find( '#' ) ) );
        if ( line.empty() ) continue;
        if ( line.starts_with( "shape " ) )
        {
            if ( !out.empty() ) out.back().m_lines.shrink_to_fit();
            out.push_back( DataShape{ std::string( trimmed( line.substr( 6 ) ) ), {}, creature } );
        }
        else if ( out.empty() )
            continue;
        else if ( line.starts_with( "home " ) )
            out.back().m_homes.emplace_back( line.substr( 5 ) );
        else if ( line.starts_with( "litter " ) )
            out.back().m_litter = trimmed( line.substr( 7 ) );
        else if ( line.starts_with( "drives " ) )
            out.back().m_drives.emplace_back( trimmed( line.substr( 7 ) ) );
        else if ( builtIn )
            out.back().m_lines.borrow( text, line );
        else
            out.back().m_lines.push_back( line );
    }
    if ( !out.empty() ) out.back().m_lines.shrink_to_fit();
    return out;
}

}   // namespace

const std::vector<DataShape> &dataShapes()
{
    static DataCache<std::vector<DataShape>> cache;
    return cache.get(
        []
        {
            startMark( "  (before data shapes)" );
            // Every file on its own, on a few threads; put together in the files' order.
            const std::vector<std::string>      files = dataNames( "landmarks/" ), more = dataNames( "creatures/" );
            const size_t                        count = files.size() + more.size();
            std::vector<std::vector<DataShape>> parts( count );
            std::atomic<size_t>                 next{ 0 };
            auto                                work = [&]
            {
                for ( size_t i = next++; i < count; i = next++ )
                {
                    const bool creature = i >= files.size();
                    const std::string     &name = creature ? more[i - files.size()] : files[i];
                    const std::string_view kept = dataBuiltIn( name );
                    parts[i] = kept.empty() ? readShapes( dataText( name ), creature, false )
                                            : readShapes( kept, creature, true );
                }
            };
            std::vector<std::thread> helpers;
            for ( unsigned k = 1; k < std::min( 4u, std::thread::hardware_concurrency() ); ++k ) helpers.emplace_back( work );
            work();
            for ( std::thread &t : helpers ) t.join();
            size_t all = 0;
            for ( const auto &p : parts ) all += p.size();
            std::vector<DataShape> out;
            out.reserve( all );
            for ( auto &p : parts ) std::move( p.begin(), p.end(), std::back_inserter( out ) );
            startMark( "  (data shapes parsed)" );
            return out;
        } );
}

}   // namespace sunstreak
