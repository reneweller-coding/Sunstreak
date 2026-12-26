/**
 * @file Guide.cpp
 * @brief Reading data/guide/ and laying its sentences out.
 * @author Rene Weller
 */
#include "Guide.h"

#include "Lang.h"

#include "Data.h"
#include "VectorFont.h"

#include <algorithm>
#include <cstdio>
#include <utility>

namespace sunstreak
{

namespace
{

/** @brief The sentences as read. */
struct GuideTable
{
    std::vector<std::string> m_sentences;    ///< by the place's number (empty: none)
    int                      m_errors = 0;   ///< lines that were wrong
};

/**
 * @brief Whether every character of a sentence is one the game's font draws.
 * @param[in]  text        the sentence
 * @param[in]  translated  a translation: letters beyond ASCII are allowed
 * @param[out] length      its characters
 * @return true if it is
 */
bool drawable( const std::string &text, bool translated, size_t &length )
{
    std::vector<std::pair<Vector2, Vector2>> strokes;
    length = 0;
    for ( size_t i = 0; i < text.size(); ++length )
    {
        size_t end = i + 1;
        while ( end < text.size() && ( text[end] & 0xC0 ) == 0x80 ) ++end;
        const std::string_view one = std::string_view( text ).substr( i, end - i );
        i = end;
        if ( one == " " ) continue;
        strokes.clear();
        // The English sentences are plain ASCII; a translation has its language's letters.
        if ( !translated && ( one[0] < 33 || one[0] > 126 ) ) return false;
        textStrokes( one, strokes );
        if ( strokes.empty() ) return false;
    }
    return true;
}

/**
 * @brief Reads the lines of one file into the table.
 * @param[in]     text   the file
 * @param[in]     file   its name, for the log
 * @param[in,out] table  the sentences so far
 * @param[in]     translated  a file of a translation (longer sentences, letters beyond ASCII)
 */
void readInto( const std::string &text, const std::string &file, GuideTable &table, bool translated = false )
{
    for ( const std::string &line : dataLines( text ) )
    {
        std::vector<std::string> parts = splitLine( line, '|' );
        // (Capitals write the German sharp s as SS, as the menus do.)
        if ( translated && parts.size() == 2 )
            for ( size_t at = 0; ( at = parts[1].find( "\xC3\x9F", at ) ) != std::string::npos; at += 2 ) parts[1].replace( at, 2, "ss" );
        const int                      place = parts.size() == 2 ? biomeId( parts[0] ) : -1;
        const char                    *wrong = nullptr;
        if ( parts.size() != 2 || parts[1].empty() )
            wrong = "not PLACE_ID | SENTENCE";
        else if ( place < 0 )
            wrong = "unknown place";
        else if ( size_t length = 0; !drawable( parts[1], translated, length ) )
            wrong = "a character the font cannot draw";
        else if ( length > ( translated ? GuideMostTranslated : GuideMost ) )
            wrong = "too long";
        else if ( !table.m_sentences[static_cast<size_t>( place )].empty() )
            wrong = "a second sentence for the place";
        if ( wrong )
        {
            std::fprintf( stderr, "%s: %s: %s\n", file.c_str(), wrong, line.c_str() );
            ++table.m_errors;
            continue;
        }
        table.m_sentences[static_cast<size_t>( place )] = parts[1];
    }
}

/**
 * @brief Every file of data/guide/.
 * @return the sentences
 */
GuideTable build()
{
    GuideTable table;
    table.m_sentences.resize( static_cast<size_t>( biomeCount() ) );
    for ( const std::string &name : dataNames( "guide/" ) ) readInto( dataText( name ), name, table );
    return table;
}

/**
 * @brief The table, built when the data changes.
 * @return it
 */
const GuideTable &guideTable()
{
    biomeCount();   // the places first: they are built from the data too
    static DataCache<GuideTable> cache;
    return cache.get( build );
}

/**
 * @brief The sentences of the language shown (data/lang/CODE-guide/), read again when it or the data changes.
 * @return them (empty in English)
 */
const GuideTable &translatedTable()
{
    static GuideTable  table;
    static std::string code;
    static int         generation = -1;
    if ( code != lang::current() || generation != dataGeneration() )
    {
        code = lang::current();
        generation = dataGeneration();
        table = {};
        table.m_sentences.resize( static_cast<size_t>( biomeCount() ) );
        if ( code != "en" )
            for ( const std::string &name : dataNames( "lang/" + code + "-guide/" ) )
                readInto( dataText( name ), name, table, true );
    }
    return table;
}

}   // namespace

const std::string &guideOf( BiomeE place )
{
    static const std::string none;
    const GuideTable        &table = guideTable();
    const auto               i = static_cast<size_t>( place );
    if ( lang::current() != "en" )
        if ( const GuideTable &other = translatedTable(); i < other.m_sentences.size() && !other.m_sentences[i].empty() )
            return other.m_sentences[i];
    return i < table.m_sentences.size() ? table.m_sentences[i] : none;
}

int guideErrors()
{
    return guideTable().m_errors;
}

int guideLineErrors( const std::string &text, bool translated )
{
    GuideTable table;
    table.m_sentences.resize( static_cast<size_t>( biomeCount() ) );
    readInto( text, "a test", table, translated );
    return table.m_errors;
}

std::vector<std::string> guideWrap( std::string_view text, float size, float width )
{
    std::vector<std::string> lines;
    std::string              line;
    size_t                   at = 0;
    while ( at < text.size() )
    {
        const size_t           end = std::min( text.find( ' ', at ), text.size() );
        const std::string_view word = text.substr( at, end - at );
        at = end + 1;
        if ( word.empty() ) continue;
        const std::string longer = line.empty() ? std::string( word ) : line + ' ' + std::string( word );
        if ( !line.empty() && textWidth( longer, size ) > width )
        {
            lines.push_back( line );
            line = std::string( word );
        }
        else
        {
            line = longer;
        }
    }
    if ( !line.empty() ) lines.push_back( line );
    return lines;
}

std::vector<std::string> guideLines( std::string_view text, float unit, float screen )
{
    // Larger text takes wider lines rather than a third one.
    const float width = std::min( GuideWidth * unit * textScale(), screen - 80.0f * unit );
    const float size = GuideSize * unit;
    std::vector<std::string> lines = guideWrap( text, size, width );
    if ( lines.size() != 2 ) return lines;
    // Two lines of about the same length read better than a full one with a word left over.
    for ( float narrow = textWidth( text, size ) * 0.5f; narrow < width; narrow += size )
    {
        std::vector<std::string> even = guideWrap( text, size, narrow );
        if ( even.size() == 2 ) return even;
    }
    return lines;
}

std::vector<BiomeE> guidePlaces( std::string_view country, std::string_view region )
{
    std::vector<BiomeE> places;
    for ( BiomeE b : worldRoute() )
    {
        const BiomeDef &d = biomeDef( b );
        if ( d.m_country && country == d.m_country && region == ( d.m_region ? d.m_region : d.m_country ) &&
             std::find( places.begin(), places.end(), b ) == places.end() )
            places.push_back( b );
    }
    return places;
}

void GuideCard::arrive( BiomeE place )
{
    m_place = place;
    m_due = !guideOf( place ).empty();
    m_age = 0.0f;
    m_waited = 0.0f;
}

void GuideCard::update( float dt, bool held )
{
    if ( !m_due ) return;
    if ( held )
        m_waited += dt;
    else
        m_age += dt;
    if ( m_age >= GuideShown || m_waited >= GuideGivesUp ) m_due = false;
}

float GuideCard::alpha() const
{
    if ( !m_due ) return 0.0f;
    return std::clamp( std::min( m_age * 2.5f, GuideShown - m_age ), 0.0f, 1.0f );
}

}   // namespace sunstreak
