/**
 * @file Clubs.cpp
 * @brief Reading data/clubs.txt and saying which clubs ride where.
 * @author Rene Weller
 */
#include "Clubs.h"

#include "Data.h"
#include "Rng.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <unordered_map>

namespace sunstreak
{
namespace
{

/** @brief The pictures as data/clubs.txt names them. */
constexpr std::array<const char *, static_cast<size_t>( EmblemE::COUNT )> EmblemWords = {
    "WINGS", "SKULL", "COMPASS", "ANCHOR", "BOLT", "BIRD", "WOLF", "PISTONS", "CROWN", "FLAME", "HORNS", "SUN" };

/** @brief A "packs" line. */
struct PackLine
{
    LifeScene m_where;           ///< where it counts
    float     m_often = 0.0f;    ///< packs per 100 km
};

/** @brief What a place has. */
struct PlaceClubs
{
    float            m_often = 0.0f;   ///< packs per 100 km
    std::vector<int> m_clubs;          ///< the clubs of its most particular lines
};

/** @brief All that is read. */
struct ClubData
{
    std::vector<Club>                                m_clubs;        ///< in the file's order
    std::vector<PackLine>                            m_packs;        ///< the "packs" lines
    std::unordered_map<const BiomeDef *, PlaceClubs> m_places;       ///< by place
    int                                              m_errors = 0;   ///< wrong lines
};

/**
 * @brief Reads a colour of six hexadecimal digits.
 * @param[in]  text  the digits
 * @param[out] out   the colour
 * @return false if it is none
 */
bool readColour( const std::string &text, Color &out )
{
    char      *end = nullptr;
    const long v = std::strtol( text.c_str(), &end, 16 );
    if ( text.size() != 6 || !end || *end ) return false;
    out = Color{ static_cast<unsigned char>( v >> 16 ), static_cast<unsigned char>( v >> 8 & 255 ),
                 static_cast<unsigned char>( v & 255 ), 255 };
    return true;
}

/**
 * @brief Reads a "club" line: club NAME | FROM | WHERE | EMBLEM VEST GROUND INK | WEIGHT LEAST MOST.
 * @param[in]  f     its fields, the first without the word "club"
 * @param[in]  line  the line, for the log
 * @param[out] out   the club
 * @return false if something is wrong
 */
bool readClub( const std::vector<std::string> &f, const std::string &line, Club &out )
{
    if ( f.size() != 5 || f[0].empty() || !lifeParseWhere( f[2], out.m_where, "clubs.txt", line ) ) return false;
    out.m_name = f[0];
    out.m_from = f[1];
    const std::vector<std::string> look = splitLine( f[3], ' ' ), pack = splitLine( f[4], ' ' );
    if ( look.size() != 4 || pack.size() != 3 ) return false;
    const auto at = std::find( EmblemWords.begin(), EmblemWords.end(), look[0] );
    if ( at == EmblemWords.end() ) return false;
    out.m_emblem = static_cast<EmblemE>( at - EmblemWords.begin() );
    if ( !readColour( look[1], out.m_vest ) || !readColour( look[2], out.m_ground ) || !readColour( look[3], out.m_ink ) )
        return false;
    out.m_often = static_cast<float>( std::atof( pack[0].c_str() ) );
    out.m_least = std::atoi( pack[1].c_str() );
    out.m_most = std::atoi( pack[2].c_str() );
    return out.m_often > 0.0f && out.m_least >= 3 && out.m_most >= out.m_least && out.m_most <= 14;
}

/**
 * @brief The clubs, read once and again after the data was reloaded.
 * @return what the file says
 */
const ClubData &clubData()
{
    static DataCache<ClubData> cache;
    return cache.get(
        []
        {
            ClubData out;
            for ( const std::string &line : dataLines( dataText( "clubs.txt" ) ) )
            {
                std::vector<std::string> f = splitLine( line, '|' );
                if ( f.empty() ) continue;
                const size_t      blank = f[0].find( ' ' );
                const std::string word = f[0].substr( 0, blank );
                if ( word == "club" && blank != std::string::npos )
                {
                    f[0] = f[0].substr( blank + 1 );
                    Club club;
                    if ( readClub( f, line, club ) )
                        out.m_clubs.push_back( std::move( club ) );
                    else
                        ++out.m_errors;
                }
                else if ( word == "packs" && blank != std::string::npos && f.size() == 2 )
                {
                    PackLine packs;
                    packs.m_often = static_cast<float>( std::atof( f[0].c_str() + blank + 1 ) );
                    if ( packs.m_often >= 0.0f && packs.m_often <= 40.0f &&
                         lifeParseWhere( f[1], packs.m_where, "clubs.txt", line ) )
                        out.m_packs.push_back( std::move( packs ) );
                    else
                        ++out.m_errors;
                }
                else
                    ++out.m_errors;
            }
            for ( int b = 0; b < biomeCount(); ++b )
            {
                const BiomeDef &place = biomeDef( static_cast<BiomeE>( b ) );
                if ( !place.m_country || place.m_piste ) continue;
                LifeContext ctx;
                lifeHere( ctx, place );
                ctx.m_climate = place.m_climate;
                ctx.m_altitude = place.m_altitude;
                PlaceClubs here;
                int        best = 0, closest = 0;
                for ( const PackLine &packs : out.m_packs )
                    if ( const int fits = lifeParticular( packs.m_where, ctx ); fits > best )
                        best = fits, here.m_often = packs.m_often;
                for ( size_t c = 0; c < out.m_clubs.size(); ++c )
                {
                    const int fits = lifeParticular( out.m_clubs[c].m_where, ctx );
                    if ( fits <= 0 || fits < closest ) continue;
                    if ( fits > closest ) here.m_clubs.clear();
                    closest = fits;
                    here.m_clubs.push_back( static_cast<int>( c ) );
                }
                if ( here.m_often > 0.0f && !here.m_clubs.empty() ) out.m_places[&place] = std::move( here );
            }
            return out;
        } );
}

/**
 * @brief What a place has.
 * @param[in] place  the place
 * @return its packs and clubs (nullptr: none ride there)
 */
const PlaceClubs *placeClubs( const BiomeDef &place )
{
    const auto &places = clubData().m_places;
    const auto  at = places.find( &place );
    return at == places.end() ? nullptr : &at->second;
}

}   // namespace

const std::vector<Club> &clubs()
{
    return clubData().m_clubs;
}

float packsAt( const BiomeDef &place )
{
    const PlaceClubs *here = placeClubs( place );
    return here ? here->m_often : 0.0f;
}

const std::vector<int> &clubsAt( const BiomeDef &place )
{
    static const std::vector<int> none;
    const PlaceClubs             *here = placeClubs( place );
    return here ? here->m_clubs : none;
}

int clubAt( const BiomeDef &place, uint64_t seed )
{
    const std::vector<int> &here = clubsAt( place );
    float                   sum = 0.0f;
    for ( int c : here ) sum += clubs()[static_cast<size_t>( c )].m_often;
    float draw = hashFloat( seed, 0xC1B5u ) * sum;
    for ( int c : here )
        if ( draw -= clubs()[static_cast<size_t>( c )].m_often; draw < 0.0f ) return c;
    return here.empty() ? -1 : here.back();
}

int clubIndex( const std::string &name )
{
    const std::vector<Club> &all = clubs();
    const auto at = std::find_if( all.begin(), all.end(), [&]( const Club &c ) { return c.m_name == name; } );
    return at == all.end() ? -1 : static_cast<int>( at - all.begin() );
}

int clubErrors()
{
    return clubData().m_errors;
}

}   // namespace sunstreak
