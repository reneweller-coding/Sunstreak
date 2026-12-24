/**
 * @file Streetscape.cpp
 * @brief Reads data/streetscape.txt and works out how the street of every place looks.
 * @author Rene Weller
 */
#include "Streetscape.h"

#include "Flora.h"

#include "Data.h"
#include "Life.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <string>
#include <unordered_map>

namespace sunstreak
{
namespace
{

/** @brief The names of the trees in the file, in the order of TreeE. */
constexpr const char *TreeNames[] = { "PLANE", "LINDEN", "CHERRY",    "GINKGO", "PALM",    "BANYAN",
                                      "NEEM",  "JACARANDA", "ORANGE", "CYPRESS", "MAPLE",
                                      "FLAMETREE", "POPLAR",  "WILLOW" };
static_assert( std::size( TreeNames ) == static_cast<size_t>( TreeE::COUNT ) );

/** @brief The kinds of lines. */
enum class LineE
{
    LAMP,        ///< the street lamp
    WIRES,       ///< overhead cables
    TREE,        ///< street trees
    FURNITURE,   ///< what stands on the pavement
    COUNT        ///< the number of kinds
};

/** @brief A line of the file: what it says and where it holds. */
struct StreetLine
{
    LineE       m_kind = LineE::LAMP;   ///< its kind
    LifeScene   m_where;                ///< where
    StreetStyle m_style;                ///< only the fields of its kind are set
};

/** @brief All that is worked out from the file. */
struct Streetscape
{
    std::vector<StreetLine>                          m_lines;        ///< the lines
    std::unordered_map<const BiomeDef *, StreetStyle> m_places;      ///< the places' looks
    std::unordered_map<const BiomeDef *, StreetRanks>  m_ranks;   ///< how particular their lines are
    int                                              m_errors = 0;   ///< wrong lines
};

/**
 * @brief Reads a word with an optional weight: NAME or NAME*WEIGHT.
 * @param[in]  word    the word
 * @param[out] name    NAME
 * @return the weight (0 or less: wrong)
 */
float weighted( const std::string &word, std::string &name )
{
    const size_t star = word.find( '*' );
    name = word.substr( 0, star );
    return star == std::string::npos ? 1.0f : std::strtof( word.c_str() + star + 1, nullptr );
}

/**
 * @brief Reads one line: KIND | WHERE | WHAT [| reach=X].
 * @param[in]  line  the line
 * @param[out] out   what it says
 * @return false if something of it is wrong
 */
bool readLine( const std::string &line, StreetLine &out )
{
    const std::vector<std::string> f = splitLine( line, '|' );
    if ( f.size() < 3 || !lifeParseWhere( f[1], out.m_where, "streetscape.txt", line ) ) return false;
    const std::vector<std::string> words = splitLine( f[2], ' ' );
    if ( words.empty() ) return false;
    StreetStyle &s = out.m_style;
    float        sum = 0.0f;
    if ( f[0] == "lamp" )
    {
        out.m_kind = LineE::LAMP;
        if ( words.front() == "HUNG" )
            s.m_hung = true, s.m_reach = 0.0f;
        else if ( words.front() != "PLAIN" && ( s.m_lamp = landmarkByName( words.front() ) ) < 0 )
            return false;
        for ( size_t i = 3; i < f.size(); ++i )
        {
            if ( f[i].rfind( "reach=", 0 ) != 0 ) return false;
            s.m_reach = std::strtof( f[i].c_str() + 6, nullptr );
        }
        return words.size() == 1 && s.m_reach >= 0.0f && s.m_reach <= 4.0f;
    }
    if ( f.size() != 3 ) return false;
    if ( f[0] == "wires" )
    {
        out.m_kind = LineE::WIRES;
        for ( const std::string &w : words )
            if ( w == "tangle" )
                s.m_wires |= WiresTangle;
            else if ( w == "tidy" )
                s.m_wires |= WiresTidy;
            else if ( w == "loose" )
                s.m_wires |= WiresLoose;
            else if ( w == "tram" )
                s.m_wires |= WiresTram;
            else if ( w != "none" )
                return false;
        return true;
    }
    if ( f[0] == "tree" )
    {
        out.m_kind = LineE::TREE;
        for ( const std::string &word : words )
        {
            std::string name;
            const float weight = weighted( word, name );
            if ( name == "none" ) continue;
            const auto at = std::find_if( std::begin( TreeNames ), std::end( TreeNames ),
                                          [&]( const char *n ) { return name == n; } );
            int species = static_cast<int>( at - std::begin( TreeNames ) );
            if ( at == std::end( TreeNames ) )
            {   // A species of data/flora.txt, written as one word: YELLOW_IPE.
                std::string flora = name;
                std::transform( flora.begin(), flora.end(), flora.begin(),
                                []( unsigned char c ) { return c == '_' ? ' ' : static_cast<char>( std::tolower( c ) ); } );
                const int found = floraByName( flora );
                if ( found < 0 ) return false;
                species += found;
            }
            if ( !( weight > 0.0f ) ) return false;
            sum += weight;
            s.m_trees.emplace_back( static_cast<TreeE>( species ), sum );
        }
        return true;
    }
    if ( f[0] != "furniture" ) return false;
    out.m_kind = LineE::FURNITURE;
    for ( const std::string &word : words )
    {
        std::string    names;
        const float    weight = weighted( word, names );
        FurnitureGroup group;
        if ( names == "none" ) continue;
        for ( const std::string &name : splitLine( names, '+' ) )
        {
            const int shape = landmarkByName( name );
            if ( shape < 0 ) return false;
            group.m_shapes.push_back( shape );
        }
        if ( group.m_shapes.empty() || group.m_shapes.size() > 3 || !( weight > 0.0f ) ) return false;
        group.m_upTo = sum += weight;
        s.m_furniture.push_back( std::move( group ) );
    }
    return true;
}

/**
 * @brief The file, read once and again after the data was reloaded.
 * @return what it says
 */
const Streetscape &streetscape()
{
    static DataCache<Streetscape> cache;
    floraSpecies();   // read first: its names are asked while this file is read, and no cache is filled from inside another
    return cache.get(
        []
        {
            Streetscape out;
            for ( const std::string &line : dataLines( dataText( "streetscape.txt" ) ) )
            {
                StreetLine s;
                if ( readLine( line, s ) )
                    out.m_lines.push_back( std::move( s ) );
                else
                    ++out.m_errors;
            }
            for ( int b = 0; b < biomeCount(); ++b )
            {
                const BiomeDef &place = biomeDef( static_cast<BiomeE>( b ) );
                if ( !place.m_country ) continue;
                LifeContext ctx;
                lifeHere( ctx, place );
                ctx.m_climate = place.m_climate;
                ctx.m_altitude = place.m_altitude;
                StreetStyle style;
                int         best[static_cast<size_t>( LineE::COUNT )] = {};
                for ( const StreetLine &s : out.m_lines )
                {
                    const size_t k = static_cast<size_t>( s.m_kind );
                    const int    fits = lifeParticular( s.m_where, ctx );
                    if ( fits <= best[k] ) continue;
                    best[k] = fits;
                    switch ( s.m_kind )
                    {
                    case LineE::LAMP:
                        style.m_lamp = s.m_style.m_lamp;
                        style.m_reach = s.m_style.m_reach;
                        style.m_hung = s.m_style.m_hung;
                        break;
                    case LineE::WIRES: style.m_wires = s.m_style.m_wires; break;
                    case LineE::TREE: style.m_trees = s.m_style.m_trees; break;
                    default: style.m_furniture = s.m_style.m_furniture; break;
                    }
                }
                out.m_places.emplace( &place, std::move( style ) );
                out.m_ranks[&place] = { best[static_cast<size_t>( LineE::LAMP )], best[static_cast<size_t>( LineE::TREE )],
                                        best[static_cast<size_t>( LineE::WIRES )],
                                        best[static_cast<size_t>( LineE::FURNITURE )] };
            }
            return out;
        } );
}

}   // namespace

TreeE StreetStyle::tree( uint64_t hash ) const
{
    const float roll = static_cast<float>( hash % 9973 ) / 9973.0f * m_trees.back().second;
    for ( const auto &[species, upTo] : m_trees )
        if ( roll < upTo ) return species;
    return m_trees.back().first;
}

const FurnitureGroup &StreetStyle::furniture( uint64_t hash ) const
{
    const float roll = static_cast<float>( hash % 9973 ) / 9973.0f * m_furniture.back().m_upTo;
    for ( const FurnitureGroup &g : m_furniture )
        if ( roll < g.m_upTo ) return g;
    return m_furniture.back();
}

const StreetStyle &streetStyle( const BiomeDef &place )
{
    static const StreetStyle none;
    const auto              &places = streetscape().m_places;
    const auto               it = places.find( &place );
    return it == places.end() ? none : it->second;
}

void streetShapes( std::vector<LampLine> &lamps, std::vector<int> &furniture )
{
    for ( const StreetLine &s : streetscape().m_lines )
    {
        if ( s.m_kind == LineE::LAMP && s.m_style.m_lamp >= 0 ) lamps.push_back( { s.m_style.m_lamp, s.m_style.m_reach } );
        for ( const FurnitureGroup &g : s.m_style.m_furniture )
            furniture.insert( furniture.end(), g.m_shapes.begin(), g.m_shapes.end() );
    }
}

int streetscapeErrors()
{
    return streetscape().m_errors;
}

StreetRanks streetRanks( const BiomeDef &place )
{
    const auto &ranks = streetscape().m_ranks;
    const auto  it = ranks.find( &place );
    return it == ranks.end() ? StreetRanks{} : it->second;
}

}   // namespace sunstreak
