/**
 * @file Phrases.cpp
 * @brief Reads data/phrases.txt.
 * @author Rene Weller
 */
#include "Phrases.h"
#include "Where.h"

#include "Biome.h"
#include "Data.h"

#include <map>

namespace sunstreak
{

namespace
{

int g_phraseErrors = 0;   ///< wrong lines in the last read

/** @brief The phrases by key (a country, fleet:NAME or default). */
using PhraseMapT = std::map<std::string, Phrases>;

/**
 * @brief The file's phrases, read again after a reload.
 * @return them
 */
const PhraseMapT &phrases()
{
    static DataCache<PhraseMapT> cache;
    return cache.get(
        []
        {
            g_phraseErrors = 0;
            PhraseMapT out;
            for ( const std::string &line : dataLines( dataText( "phrases.txt" ) ) )
            {
                const std::vector<std::string> f = splitLine( line, '|' );
                if ( f.size() != 7 || f[0].empty() )
                {
                    ++g_phraseErrors;
                    continue;
                }
                // One word: "all", a part of the world or a country (data/README.txt).
                const std::vector<WhereWord> words = whereWords( f[0] );
                const bool known = words.size() == 1 && !words[0].m_not &&
                                   ( f[0] == "all" ||
                                     ( words[0].m_kind == WhereKindE::FLEET && fleetByName( words[0].m_name ) >= 0 ) ||
                                     countryIndex( f[0].c_str() ) >= 0 );
                if ( !known ) ++g_phraseErrors;
                Phrases p{ f[1], f[2], f[3], f[4], f[5], {} };
                for ( const std::string &name : splitLine( f[6], ',' ) )
                    if ( !name.empty() ) p.m_names.push_back( name );
                if ( p.m_names.empty() ) ++g_phraseErrors;
                out[f[0]] = std::move( p );
            }
            if ( !out.count( "all" ) )
            {
                ++g_phraseErrors;
                out["all"] = Phrases{ "HELLO", "THANKS", "RACE YOU!", "TOO SLOW!", "DAMN!", { "ALEX" } };
            }
            return out;
        } );
}

}   // namespace

const Phrases &phrasesOf( const char *country )
{
    const PhraseMapT &all = phrases();
    if ( country )
    {
        auto it = all.find( country );
        if ( it != all.end() ) return it->second;
        it = all.find( std::string( "fleet:" ) + fleetName( countryInfo( country ).m_fleet ) );
        if ( it != all.end() ) return it->second;
    }
    return all.at( "all" );
}

int phraseErrors()
{
    phrases();
    return g_phraseErrors;
}

int phraseRank( const char *country )
{
    const PhraseMapT &all = phrases();
    if ( !country ) return 1;
    if ( all.count( country ) ) return 3;
    return all.count( std::string( "fleet:" ) + fleetName( countryInfo( country ).m_fleet ) ) ? 2 : 1;
}

}   // namespace sunstreak
