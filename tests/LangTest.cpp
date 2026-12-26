/**
 * @file LangTest.cpp
 * @brief Collecting the game's texts from the code and the data, and checking the language tables against them.
 * @author Rene Weller
 */
#include "LangTest.h"

#include "Achievements.h"
#include "Biome.h"
#include "Career.h"
#include "Data.h"
#include "Festival.h"
#include "Lang.h"
#include "League.h"
#include "Models.h"
#include "VectorFont.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>

using namespace sunstreak;

namespace
{

/**
 * @brief A file's bytes.
 * @param[in] path  the file
 * @return them (empty if it cannot be read)
 */
std::string readFile( const std::filesystem::path &path )
{
    std::ifstream     in( path, std::ios::binary );
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

/**
 * @brief The string literals of a source file, neighbours joined as the compiler joins them.
 * @param[in] code  the file
 * @return them, escapes kept as written but for \" and \\ ("\n" stays two characters)
 */
std::vector<std::string> literals( const std::string &code )
{
    std::vector<std::string> out;
    bool                     joins = false;   // nothing but space since the last literal
    for ( size_t i = 0; i < code.size(); ++i )
    {
        const char c = code[i];
        if ( c == '/' && i + 1 < code.size() && code[i + 1] == '/' )
        {
            i = std::min( code.find( '\n', i ), code.size() );
        }
        else if ( c == '/' && i + 1 < code.size() && code[i + 1] == '*' )
        {
            const size_t end = code.find( "*/", i + 2 );
            i = end == std::string::npos ? code.size() : end + 1;
        }
        else if ( c == '#' && code.compare( i, 8, "#include" ) == 0 )
        {
            i = std::min( code.find( '\n', i ), code.size() );
            joins = false;
        }
        else if ( c == '\'' && !( i > 0 && std::isalnum( static_cast<unsigned char>( code[i - 1] ) ) ) )
        {
            for ( ++i; i < code.size() && code[i] != '\''; ++i )
                if ( code[i] == '\\' ) ++i;
            joins = false;
        }
        else if ( c == '"' )
        {
            std::string s;
            for ( ++i; i < code.size() && code[i] != '"'; ++i )
            {
                if ( code[i] == '\\' && i + 1 < code.size() && ( code[i + 1] == '"' || code[i + 1] == '\\' ) ) ++i;
                else if ( code[i] == '\\' && i + 1 < code.size() ) s += code[i++];
                s += code[i];
            }
            if ( joins )
                out.back() += s;
            else
                out.push_back( s );
            joins = true;
        }
        else if ( !std::isspace( static_cast<unsigned char>( c ) ) )
        {
            joins = false;
        }
    }
    return out;
}

/**
 * @brief The printf placeholders of a text, in order.
 * @param[in] s  the text
 * @return them, one after the other
 */
std::string placeholders( const std::string &s )
{
    std::string out;
    for ( size_t i = 0; i < s.size(); ++i )
    {
        if ( s[i] != '%' ) continue;
        if ( i + 1 < s.size() && s[i + 1] == '%' )
        {
            ++i;
            continue;
        }
        size_t j = i + 1;
        while ( j < s.size() && std::string( "-+#0123456789.*l" ).find( s[j] ) != std::string::npos ) ++j;
        // ("100% OF IT" is no placeholder: only a conversion letter makes one.)
        if ( j < s.size() && std::string( "diufFeEgGxXcs" ).find( s[j] ) != std::string::npos )
        {
            out += s.substr( i, j - i + 1 ) + " ";
            i = j;
        }
    }
    return out;
}

/**
 * @brief Whether a text is one for the screen: two capitals in it and no small letter, apart from placeholders and escapes.
 * @param[in] s  the text
 * @return true if it is
 */
bool screenText( const std::string &s )
{
    int capitals = 0;
    for ( size_t i = 0; i < s.size(); ++i )
    {
        if ( s[i] == '\\' )
        {
            ++i;
            continue;
        }
        if ( s[i] == '%' )
        {
            size_t j = i + 1;
            while ( j < s.size() && std::string( "-+#0123456789.*l" ).find( s[j] ) != std::string::npos ) ++j;
            i = j;
            continue;
        }
        if ( std::islower( static_cast<unsigned char>( s[i] ) ) ) return false;
        capitals += std::isupper( static_cast<unsigned char>( s[i] ) ) ? 1 : 0;
    }
    return capitals >= 2;
}

/** @brief What needs no entry. */
struct Exceptions
{
    std::set<std::string> m_files;   ///< source files whose literals are names of things, not texts
    std::set<std::string> m_words;   ///< single texts
};

/**
 * @brief Reads tests/lang-exceptions.txt.
 * @return it
 */
Exceptions exceptions()
{
    Exceptions e;
    for ( const std::string &line : dataLines( readFile( std::filesystem::path( SUNSTREAK_SOURCE_DIR ) / "tests" /
                                                         "lang-exceptions.txt" ) ) )
    {
        if ( line.rfind( "file ", 0 ) == 0 )
            e.m_files.insert( line.substr( 5 ) );
        else if ( line.rfind( "word ", 0 ) == 0 )
            e.m_words.insert( line.substr( 5 ) );
    }
    return e;
}

/**
 * @brief Everything a language must have: text to where it comes from.
 * @return them
 */
std::map<std::string, std::string> wanted()
{
    std::map<std::string, std::string> out;
    const Exceptions                   except = exceptions();
    auto                               add = [&]( const std::string &s, const std::string &where )
    {
        if ( screenText( s ) && !except.m_words.count( s ) ) out.try_emplace( s, where );
    };
    for ( const auto &e : std::filesystem::directory_iterator( std::filesystem::path( SUNSTREAK_SOURCE_DIR ) / "src" ) )
    {
        const std::string file = e.path().filename().string();
        if ( except.m_files.count( file ) ) continue;
        for ( const std::string &literal : literals( readFile( e.path() ) ) )
        {
            // Names with underscores are IDs of places, shapes and variables.
            if ( literal.find( '_' ) != std::string::npos ) continue;
            // A hint's buttons are drawn each on its own, the words between them as lines.
            std::vector<std::string> parts( 1 );
            for ( size_t i = 0; i < literal.size(); ++i )
            {
                const size_t end = literal[i] == '[' ? literal.find( ']', i ) : std::string::npos;
                if ( end != std::string::npos && screenText( literal.substr( i + 1, end - i - 1 ) + "XX" ) )
                {
                    parts.push_back( literal.substr( i + 1, end - i - 1 ) );
                    parts.emplace_back();
                    i = end;
                }
                else
                {
                    parts.back() += literal[i];
                }
            }
            for ( const std::string &part : parts )
                for ( const auto &[a, n] : lang::pieces( part ) ) add( part.substr( a, n ), file );
        }
    }
    // The data's names.
    for ( int c = 0; c < countryTableSize(); ++c ) add( countryAt( c ).m_name, "countries.txt" );
    for ( const Festival &f : festivals() )
    {
        add( f.m_name, "festivals.txt" );
        add( f.m_what, "festivals.txt" );
    }
    for ( int b = 0; b < biomeCount(); ++b )
        if ( const char *legend = biomeDef( static_cast<BiomeE>( b ) ).m_legend ) add( legend, "places: legend" );
    for ( const Journey &j : journeys() ) add( j.m_sub, "journeys.txt" );
    for ( int division = 0; division < 3; ++division )
        for ( const LeagueRival &r : leagueRivals( division ) )
            for ( const std::string &line : { r.m_about, r.m_before, r.m_won, r.m_lost } ) add( line, "league.txt" );
    for ( const Goods &g : careerGoods() )
    {
        add( g.m_name, "goods.txt" );
        add( g.m_line, "goods.txt" );
    }
    // (The 16,000 landmark shapes keep their names: the album and the viewer show them as the data call them.)
    for ( int i = 0; i < PaintCount; ++i ) add( paintName( i ), "paints" );
    for ( int i = 0; i < RimCount; ++i ) add( rimName( i ), "rims" );
    for ( int i = 0; i < DecalCount; ++i ) add( decalName( i ), "decals" );
    return out;
}

}   // namespace

std::vector<std::string> missingTranslations( const std::string &code )
{
    std::set<std::string> have;
    for ( const auto &[english, other] : lang::entries( dataText( "lang/" + code + ".txt" ) ) ) have.insert( english );
    std::vector<std::string> missing;
    for ( const auto &[s, where] : wanted() )
        if ( !have.count( s ) ) missing.push_back( s + "    (" + where + ")" );
    return missing;
}

std::vector<std::string> translationErrors( const std::string &code )
{
    std::vector<std::string>                 wrong;
    std::map<std::string, std::string>       table;
    std::vector<std::pair<Vector2, Vector2>> strokes;
    auto drawable = [&]( const std::string &s )
    {
        for ( size_t i = 0; i < s.size(); )
        {
            size_t end = i + 1;
            while ( end < s.size() && ( s[end] & 0xC0 ) == 0x80 ) ++end;
            const std::string_view one = std::string_view( s ).substr( i, end - i );
            i = end;
            if ( one == " " ) continue;
            strokes.clear();
            textStrokes( one, strokes );
            if ( strokes.empty() ) return false;
        }
        return true;
    };
    for ( const std::string file : { "lang/" + code + ".txt", "lang/" + code + "-places.txt" } )
    {
        std::set<std::string> seen;
        for ( const auto &[key, value] : lang::entries( dataText( file ) ) )
        {
            const bool place = file.find( "-places" ) != std::string::npos;
            if ( !seen.insert( key ).second ) wrong.push_back( file + ": twice: " + key );
            if ( place && biomeId( key ) < 0 ) wrong.push_back( file + ": unknown place: " + key );
            if ( value.empty() || !drawable( value ) ) wrong.push_back( file + ": the font cannot draw: " + value );
            if ( !place && placeholders( key ) != placeholders( value ) ) wrong.push_back( file + ": placeholders: " + key );
            if ( !place && key.find( "  " ) != std::string::npos )
                wrong.push_back( file + ": two spaces in a key never match: " + key );
            if ( !place ) table[key] = value;
        }
    }
    // A translation is looked up again on its way to the screen: it must not be another English text.
    for ( const auto &[key, value] : table )
        if ( const auto at = table.find( value ); value != key && at != table.end() && at->second != value )
            wrong.push_back( "translated twice: " + key + " -> " + value + " -> " + at->second );
    return wrong;
}
