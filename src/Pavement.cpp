/**
 * @file Pavement.cpp
 * @brief Reads data/pavements.txt and lays the pavement quads.
 * @author Rene Weller
 */
#include "Pavement.h"

#include "Data.h"
#include "Life.h"
#include "MathUtil.h"

#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <string>
#include <unordered_map>

namespace sunstreak
{
namespace
{

/** @brief The names of the patterns in the file, in the order of PaveE. */
constexpr const char *PaveNames[] = { "SLABS",    "BRICK", "SETTS",    "WAVES", "HEX",    "CHECKER",
                                      "TERRAZZO", "TILES", "CONCRETE", "EARTH", "TIMBER", "TACTILE" };
static_assert( std::size( PaveNames ) == static_cast<size_t>( PaveE::COUNT ) );

/** @brief A line of the file: what it says and where it holds. */
struct PaveLine
{
    LifeScene    m_where;   ///< where
    PavementLook m_look;    ///< what
};

/** @brief All that is worked out from the file. */
struct Pavements
{
    std::unordered_map<const BiomeDef *, PavementLook> m_places;       ///< the places' pavements
    std::unordered_map<const BiomeDef *, int> m_ranks;   ///< how particular its line is
    int                                                m_errors = 0;   ///< wrong lines
};

/**
 * @brief Reads a colour written as RRGGBB.
 * @param[in]  text  the word
 * @param[out] out   the colour
 * @return false if it is none
 */
bool readColour( const std::string &text, Color &out )
{
    if ( text.size() != 6 || text.find_first_not_of( "0123456789ABCDEFabcdef" ) != std::string::npos ) return false;
    const unsigned long v = std::strtoul( text.c_str(), nullptr, 16 );
    out = Color{ static_cast<unsigned char>( v >> 16 ), static_cast<unsigned char>( ( v >> 8 ) & 255 ),
                 static_cast<unsigned char>( v & 255 ), 255 };
    return true;
}

/**
 * @brief Reads one line: KIND | WHERE | COLOUR COLOUR [| kerb=A,B] [| size=M].
 * @param[in]  line  the line
 * @param[out] out   what it says
 * @return false if something of it is wrong
 */
bool readLine( const std::string &line, PaveLine &out )
{
    const std::vector<std::string> f = splitLine( line, '|' );
    if ( f.size() < 3 || !lifeParseWhere( f[1], out.m_where, "pavements.txt", line ) ) return false;
    const auto kind = std::find_if( std::begin( PaveNames ), std::end( PaveNames ),
                                    [&]( const char *n ) { return f[0] == n; } );
    if ( kind == std::end( PaveNames ) ) return false;
    PavementLook &look = out.m_look;
    look.m_kind = static_cast<PaveE>( kind - std::begin( PaveNames ) );
    const std::vector<std::string> colours = splitLine( f[2], ' ' );
    if ( colours.size() != 2 || !readColour( colours[0], look.m_a ) || !readColour( colours[1], look.m_b ) ) return false;
    for ( size_t i = 3; i < f.size(); ++i )
    {
        if ( f[i].rfind( "kerb=", 0 ) == 0 )
        {
            const std::vector<std::string> two = splitLine( f[i].substr( 5 ), ',' );
            if ( two.size() != 2 || !readColour( two[0], look.m_kerb[0] ) || !readColour( two[1], look.m_kerb[1] ) )
                return false;
        }
        else if ( f[i].rfind( "size=", 0 ) == 0 )
        {
            look.m_size = std::strtof( f[i].c_str() + 5, nullptr );
            if ( !( look.m_size >= 0.1f && look.m_size <= 4.0f ) ) return false;
        }
        else
            return false;
    }
    return true;
}

/**
 * @brief The file, read once and again after the data was reloaded.
 * @return what it says
 */
const Pavements &pavements()
{
    static DataCache<Pavements> cache;
    return cache.get(
        []
        {
            Pavements             out;
            std::vector<PaveLine> lines;
            for ( const std::string &line : dataLines( dataText( "pavements.txt" ) ) )
            {
                PaveLine p;
                if ( readLine( line, p ) )
                    lines.push_back( std::move( p ) );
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
                int best = 0;
                for ( const PaveLine &p : lines )
                {
                    const int fits = lifeParticular( p.m_where, ctx );
                    if ( fits <= best ) continue;
                    best = fits;
                    out.m_places[&place] = p.m_look;
                    out.m_ranks[&place] = fits;
                }
            }
            return out;
        } );
}

/**
 * @brief A colour as one number of 16 bits (5, 6 and 5): a float holds it exactly.
 * @param[in] c  the colour
 * @return the number
 */
float packed( Color c )
{
    return static_cast<float>( ( c.r >> 3 ) * 2048 + ( c.g >> 2 ) * 32 + ( c.b >> 3 ) );
}

}   // namespace

const PavementLook &pavementLook( const BiomeDef &place )
{
    static const PavementLook plain;
    const auto               &places = pavements().m_places;
    const auto                it = places.find( &place );
    return it == places.end() ? plain : it->second;
}

int pavementErrors()
{
    return pavements().m_errors;
}

int pavementRank( const BiomeDef &place )
{
    const auto &ranks = pavements().m_ranks;
    const auto  it = ranks.find( &place );
    return it == ranks.end() ? 0 : it->second;
}

void paveQuad( MeshBuilder &ground, const Vector3 p[4], const Vector2 at[4], const float lamp[4], const PavementLook &look )
{
    Color col[4];
    Mat   mat[4];
    const float size = std::floor( clampf( look.m_size, 0.1f, 4.0f ) * 10.0f + 0.5f );
    for ( int v = 0; v < 4; ++v )
    {
        col[v] = look.m_a;
        // The lamp light travels in the colour's alpha (the ground pass writes its own).
        col[v].a = static_cast<unsigned char>( 255.0f * ( 1.0f - clampf( lamp[v], 0.0f, 1.0f ) ) );
        mat[v] = Mat{ -( 1000.0f + 100.0f * static_cast<float>( look.m_kind ) + size ), packed( look.m_b ) };
    }
    ground.quadSecond( p, col, mat, at );
}

}   // namespace sunstreak
