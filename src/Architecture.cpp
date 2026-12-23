/**
 * @file Architecture.cpp
 * @brief Reads data/architecture.txt and works out what the buildings of every place look like.
 * @author Rene Weller
 */
#include "Architecture.h"

#include "Data.h"
#include "Life.h"

#include <algorithm>
#include <cstdlib>
#include <list>
#include <numeric>
#include <string>
#include <unordered_map>

namespace sunstreak
{
namespace
{

/** @brief A line of the file: a style, the buildings it replaces and where. */
struct StyleLine
{
    BuildingStyle          m_style;   ///< what stands there
    std::vector<PropKindE> m_kinds;   ///< the general buildings it takes the place of
    LifeScene              m_where;   ///< where
};

/** @brief All that is worked out from the file. */
struct Architecture
{
    std::list<StyleLine>                              m_lines;        ///< (a list: the places point into it)
    std::unordered_map<const BiomeDef *, PlaceStyles> m_places;       ///< the places that have a style
    int                                               m_errors = 0;   ///< wrong lines
};

/**
 * @brief Reads a list of colours.
 * @param[in]  text  RRGGBB,RRGGBB ...
 * @param[out] out   the colours
 * @return false if one is wrong
 */
bool colours( const std::string &text, std::vector<Color> &out )
{
    for ( const std::string &word : splitLine( text, ',' ) )
    {
        char               *end = nullptr;
        const unsigned long v = std::strtoul( word.c_str(), &end, 16 );
        if ( word.size() != 6 || *end ) return false;
        out.push_back( Color{ static_cast<unsigned char>( v >> 16 ), static_cast<unsigned char>( v >> 8 ),
                              static_cast<unsigned char>( v ), 255 } );
    }
    return !out.empty();
}

/**
 * @brief Reads one line: KINDS | WHERE | SHAPES [| option ...].
 * @param[in]  line  the line
 * @param[out] out   what it says
 * @return false if something of it is wrong
 */
bool readLine( const std::string &line, StyleLine &out )
{
    const std::vector<std::string> f = splitLine( line, '|' );
    if ( f.size() < 3 || !lifeParseWhere( f[1], out.m_where ) ) return false;
    for ( const std::string &name : splitLine( f[0], ',' ) )
    {
        const int kind = propKindByName( name );
        if ( kind < 0 ) return false;
        out.m_kinds.push_back( static_cast<PropKindE>( kind ) );
    }
    float sum = 0.0f;
    for ( const std::string &word : splitLine( f[2], ' ' ) )
    {
        const size_t star = word.find( '*' );
        const int    shape = landmarkByName( word.substr( 0, star ) );
        const float  weight = star == std::string::npos ? 1.0f : std::strtof( word.c_str() + star + 1, nullptr );
        if ( shape < 0 || !( weight > 0.0f ) ) return false;
        sum += weight;
        out.m_style.m_shapes.emplace_back( shape, sum );
    }
    for ( size_t i = 3; i < f.size(); ++i )
    {
        const size_t      eq = f[i].find( '=' );
        const std::string word = f[i].substr( 0, eq ), value = eq == std::string::npos ? "" : f[i].substr( eq + 1 );
        if ( word == "lot" )
            out.m_style.m_lot = std::atoi( value.c_str() );
        else if ( word == "front" )
            out.m_style.m_front = std::strtof( value.c_str(), nullptr );
        else if ( !( word == "walls" && colours( value, out.m_style.m_walls ) ) &&
                  !( word == "roofs" && colours( value, out.m_style.m_roofs ) ) )
            return false;
    }
    return !out.m_kinds.empty() && !out.m_style.m_shapes.empty() && out.m_style.m_lot >= 0 && out.m_style.m_lot <= 4 &&
           out.m_style.m_front >= 0.0f && out.m_style.m_front <= 1.0f;
}

/**
 * @brief How particular the words are by which a line belongs to a place.
 * @param[in] where  the line's words
 * @param[in] place  the place
 * @return 4 it names the place, 3 its region, 2 its country, 1 its part of the world, 0 it does not belong there
 */
int particular( const LifeScene &where, const LifeContext &place )
{
    if ( !lifeBelongs( where, place ) ) return 0;
    auto has = []( const std::vector<std::string> &list, const std::string &word )
    { return std::find( list.begin(), list.end(), word ) != list.end(); };
    if ( place.m_place && has( where.m_places, place.m_place ) ) return 4;
    if ( place.m_region && has( where.m_regions, std::string( place.m_country ) + ":" + place.m_region ) ) return 3;
    return has( where.m_countries, place.m_country ) ? 2 : 1;
}

/**
 * @brief The file, read once and again after the data was reloaded.
 * @return what it says
 */
const Architecture &architecture()
{
    static DataCache<Architecture> cache;
    return cache.get(
        []
        {
            Architecture out;
            for ( const std::string &line : dataLines( dataText( "architecture.txt" ) ) )
            {
                StyleLine s;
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
                ctx.m_country = place.m_country;
                ctx.m_region = place.m_region;
                ctx.m_place = place.m_name;
                ctx.m_fleet = countryInfo( place.m_country ).m_fleet;
                ctx.m_climate = place.m_climate;
                ctx.m_altitude = place.m_altitude;
                PlaceStyles styles;
                styles.m_ofRule.resize( place.m_props.size() );
                styles.m_front.resize( place.m_props.size() );
                for ( size_t r = 0; r < place.m_props.size(); ++r )
                {
                    const PropRule &pr = place.m_props[r];
                    int             best[2] = {};
                    if ( pr.m_perStage > 0 || pr.m_onWater || pr.m_variant >= 0 ) continue;
                    for ( const StyleLine &s : out.m_lines )
                    {
                        if ( std::find( s.m_kinds.begin(), s.m_kinds.end(), pr.m_kind ) == s.m_kinds.end() ) continue;
                        const size_t front = s.m_style.m_front > 0.0f ? 1 : 0;
                        const int    fits = particular( s.m_where, ctx );
                        if ( fits <= best[front] ) continue;
                        best[front] = fits;
                        ( front ? styles.m_front : styles.m_ofRule )[r] = &s.m_style;
                    }
                    for ( const BuildingStyle *s : { styles.m_ofRule[r], styles.m_front[r] } )
                    {
                        styles.m_any = styles.m_any || s;
                        if ( s && s->m_lot > 0 ) styles.m_block = std::lcm( styles.m_block, s->m_lot );
                    }
                }
                if ( styles.m_any ) out.m_places.emplace( &place, std::move( styles ) );
            }
            return out;
        } );
}

}   // namespace

int BuildingStyle::pick( uint64_t hash ) const
{
    const float roll = static_cast<float>( hash % 9973 ) / 9973.0f * m_shapes.back().second;
    for ( const auto &[shape, upTo] : m_shapes )
        if ( roll < upTo ) return shape;
    return m_shapes.back().first;
}

const PlaceStyles &placeStyles( const BiomeDef &place )
{
    static const PlaceStyles none;
    const auto              &places = architecture().m_places;
    const auto               it = places.find( &place );
    return it == places.end() ? none : it->second;
}

std::vector<const BuildingStyle *> buildingStyles()
{
    std::vector<const BuildingStyle *> out;
    for ( const StyleLine &s : architecture().m_lines ) out.push_back( &s.m_style );
    return out;
}

int architectureErrors()
{
    return architecture().m_errors;
}

}   // namespace sunstreak
