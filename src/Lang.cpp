/**
 * @file Lang.cpp
 * @brief Reading the language tables and looking texts up in them.
 * @author Rene Weller
 */
#include "Lang.h"

#include "Biome.h"
#include "Data.h"

#ifdef _WIN32
extern "C" __declspec( dllimport ) unsigned short __stdcall GetUserDefaultUILanguage();
#endif

#include <algorithm>
#include <cstdlib>
#include <functional>
#include <unordered_map>

namespace sunstreak::lang
{

namespace
{

/** @brief Finds by a view as by a string, without making one. */
struct ViewHash
{
    using is_transparent = void;   ///< lets find() take a view
    /**
     * @brief The hash of a text.
     * @param[in] s  the text
     * @return it
     */
    size_t operator()( std::string_view s ) const { return std::hash<std::string_view>{}( s ); }
};

/** @brief English to the language shown. */
using TableT = std::unordered_map<std::string, std::string, ViewHash, std::equal_to<>>;

TableT           g_table;            ///< the language shown (empty: English)
std::string      g_code = "en";      ///< its code
thread_local int g_verbatim = 0;     ///< how many Verbatim live

/**
 * @brief Reads a language's tables.
 * @param[in] code  the language
 */
void load( const std::string &code )
{
    g_table.clear();
    if ( code == "en" ) return;
    for ( auto &[english, other] : entries( dataText( "lang/" + code + ".txt" ) ) )
        if ( english != "@NAME" ) g_table[std::move( english )] = std::move( other );
    // Places are named by their IDs; what the table lacks keeps its name.
    for ( const auto &[id, name] : entries( dataText( "lang/" + code + "-places.txt" ) ) )
        if ( const int b = biomeId( id ); b >= 0 )
            if ( const char *english = biomeDef( static_cast<BiomeE>( b ) ).m_name ) g_table.try_emplace( english, name );
}

}   // namespace

std::vector<std::pair<std::string, std::string>> entries( const std::string &file )
{
    std::vector<std::pair<std::string, std::string>> out;
    size_t                                           at = 0;
    while ( at < file.size() )
    {
        size_t end = file.find( '\n', at );
        if ( end == std::string::npos ) end = file.size();
        std::string_view line = std::string_view( file ).substr( at, end - at );
        at = end + 1;
        while ( !line.empty() && ( line.back() == '\r' || line.back() == ' ' ) ) line.remove_suffix( 1 );
        if ( line.empty() || line.front() == '#' ) continue;
        const size_t bar = line.find( " | " );
        if ( bar == std::string_view::npos ) continue;
        std::string_view a = line.substr( 0, bar ), b = line.substr( bar + 3 );
        while ( !a.empty() && a.back() == ' ' ) a.remove_suffix( 1 );
        while ( !b.empty() && b.front() == ' ' ) b.remove_prefix( 1 );
        out.emplace_back( std::string( a ), std::string( b ) );
    }
    return out;
}

const std::vector<Language> &languages()
{
    static const std::vector<Language> all = []
    {
        std::vector<Language> found = { { "en", "ENGLISH" } };
        for ( const std::string &file : dataNames( "lang/" ) )
        {
            // lang/de.txt is a language; de-places.txt, the guide's folder and the README are not.
            const std::string stem = file.substr( 5, file.size() - 9 );
            if ( stem.size() < 2 || stem.size() > 3 || stem == "en" ) continue;
            for ( const auto &[key, value] : entries( dataText( file ) ) )
                if ( key == "@NAME" ) found.push_back( { stem, value } );
        }
        return found;
    }();
    return all;
}

std::string systemLanguage()
{
#ifdef _WIN32
    // The primary language of the user's Windows (the low ten bits).
    switch ( GetUserDefaultUILanguage() & 0x3FF )
    {
    case 0x07: return "de";
    case 0x0A: return "es";
    case 0x0C: return "fr";
    case 0x10: return "it";
    case 0x13: return "nl";
    case 0x15: return "pl";
    case 0x16: return "pt";
    default: return "en";
    }
#else
    for ( const char *var : { "LC_ALL", "LC_MESSAGES", "LANG" } )
        if ( const char *v = std::getenv( var ); v && *v )
        {
            const std::string locale = v;
            return locale.size() >= 2 && locale != "C" ? locale.substr( 0, 2 ) : std::string( "en" );
        }
    return "en";
#endif
}

void setLanguage( std::string_view code )
{
    std::string wanted = code == "auto" ? systemLanguage() : std::string( code );
    const auto &all = languages();
    if ( std::none_of( all.begin(), all.end(), [&]( const Language &l ) { return l.m_code == wanted; } ) ) wanted = "en";
    g_code = wanted;
    load( g_code );
}

const std::string &current()
{
    return g_code;
}

std::string_view tr( std::string_view english )
{
    if ( g_table.empty() || g_verbatim > 0 ) return english;
    const auto at = g_table.find( english );
    return at == g_table.end() ? english : std::string_view( at->second );
}

std::vector<std::pair<size_t, size_t>> pieces( std::string_view line )
{
    std::vector<std::pair<size_t, size_t>> out;
    size_t                                 from = 0;
    auto                                   take = [&]( size_t to )
    {
        size_t a = from, b = to;
        while ( a < b && line[a] == ' ' ) ++a;
        while ( b > a && line[b - 1] == ' ' ) --b;
        if ( b > a ) out.emplace_back( a, b - a );
    };
    for ( size_t i = 0; i < line.size(); ++i )
    {
        // A separator starts with two spaces, with a comma before two, or is a dash between spaces.
        const bool comma = line[i] == ',' && line.substr( i + 1, 2 ) == "  ";
        const bool dash = line.substr( i, 3 ) == " - ";
        if ( !comma && !dash && !( line[i] == ' ' && i + 1 < line.size() && line[i + 1] == ' ' ) ) continue;
        take( i );
        size_t j = dash ? i + 3 : i + 1;
        while ( j < line.size() && ( line[j] == ' ' || ( line[j] == '-' && line.substr( j + 1, 2 ) == "  " ) ) ) ++j;
        from = j;
        i = j - 1;
    }
    take( line.size() );
    return out;
}

std::string_view trLine( std::string_view english, std::string &buffer )
{
    if ( g_table.empty() || g_verbatim > 0 ) return english;
    if ( const auto at = g_table.find( english ); at != g_table.end() ) return at->second;
    // Without a separator and with nothing around it there is only the whole: no work, no memory.
    if ( english.find( "  " ) == std::string_view::npos && english.find( " - " ) == std::string_view::npos &&
         ( english.empty() || ( english.front() != ' ' && english.back() != ' ' ) ) )
        return english;
    size_t copied = 0;
    bool   any = false;
    for ( const auto &[a, n] : pieces( english ) )
    {
        const auto at = g_table.find( english.substr( a, n ) );
        if ( at == g_table.end() ) continue;
        if ( !any ) buffer.clear();
        any = true;
        buffer.append( english.substr( copied, a - copied ) );
        buffer.append( at->second );
        copied = a + n;
    }
    if ( !any ) return english;
    buffer.append( english.substr( copied ) );
    return buffer;
}

std::string text( std::string_view english )
{
    std::string buffer;
    return std::string( trLine( english, buffer ) );
}

const char *trFormat( const char *f )
{
    thread_local std::string buffer, out;
    const std::string_view   t = trLine( f, buffer );
    if ( t.data() == f ) return f;
    out.assign( t );
    return out.c_str();
}

Verbatim::Verbatim()
{
    ++g_verbatim;
}

Verbatim::~Verbatim()
{
    --g_verbatim;
}

}   // namespace sunstreak::lang
