/**
 * @file Upkeep.cpp
 * @brief Reading data/upkeep.txt and deriving what it does not say.
 * @author Rene Weller
 */
#include "Upkeep.h"

#include "Climate.h"
#include "Data.h"
#include "Local.h"
#include "MathUtil.h"
#include "Rng.h"
#include "Where.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace sunstreak
{

namespace
{

int g_upkeepErrors = 0;   ///< lines of data/upkeep.txt that were wrong

/** @brief One line of the file. */
struct UpkeepLine
{
    int   m_what = 0;        ///< a WearE, or LineFresh or LineCars
    float m_a = 0.0f;        ///< the amount, or the share of fresh houses or dirty cars (0..1)
    float m_b = 0.0f;        ///< the cars' amount
    Where m_where;           ///< where it belongs
};

constexpr int LineFresh = static_cast<int>( WearKinds );   ///< a "fresh" line
constexpr int LineCars = LineFresh + 1;                    ///< a "cars" line

/**
 * @brief The lines of the file.
 * @return them
 */
std::vector<UpkeepLine> readLines()
{
    std::vector<UpkeepLine> out;
    g_upkeepErrors = 0;
    for ( const std::string &line : dataLines( dataText( "upkeep.txt" ) ) )
    {
        const std::vector<std::string> parts = splitLine( line, '|' );
        const std::vector<std::string> w = parts.size() == 2 ? splitLine( parts[0], ' ' ) : std::vector<std::string>{};
        UpkeepLine                     l;
        l.m_what = -1;
        if ( w.size() == 3 && w[0] == "walls" )
        {
            static const char *const kinds[WearKinds] = { "soot", "damp", "peel", "dust" };
            for ( size_t k = 0; k < WearKinds; ++k )
                if ( w[1] == kinds[k] ) l.m_what = static_cast<int>( k );
            l.m_a = std::strtof( w[2].c_str(), nullptr );
            if ( l.m_a < 0.0f || l.m_a > 1.0f ) l.m_what = -1;
        }
        else if ( w.size() == 2 && w[0] == "fresh" )
        {
            l.m_what = LineFresh;
            l.m_a = std::strtof( w[1].c_str(), nullptr ) / 100.0f;
            if ( l.m_a < 0.4f || l.m_a > 1.0f ) l.m_what = -1;
        }
        else if ( w.size() == 3 && w[0] == "cars" )
        {
            l.m_what = LineCars;
            l.m_a = std::strtof( w[1].c_str(), nullptr ) / 100.0f;
            l.m_b = std::strtof( w[2].c_str(), nullptr );
            if ( l.m_a < 0.0f || l.m_a > 1.0f || l.m_b < 0.0f || l.m_b > CarDirtMost ) l.m_what = -1;
        }
        if ( l.m_what < 0 || !parseWhere( parts[1], l.m_where, "upkeep.txt", line ) )
        {
            ++g_upkeepErrors;
            continue;
        }
        out.push_back( std::move( l ) );
    }
    return out;
}

/**
 * @brief The colour of the land's dust, from the ground beside its roads and how dry it is.
 * @param[in] d    the place
 * @param[in] dry  a land of little rain
 * @return it
 */
DustToneE toneOf( const BiomeDef &d, bool dry )
{
    const Color c = d.m_surface.m_shoulder;
    if ( c.r > c.g * 1.3f && c.r > c.b * 1.6f ) return DustToneE::LATERITE;
    if ( dry || ( c.r + c.g + c.b > 420 && c.r > c.b * 1.15f ) ) return DustToneE::SAND;
    return DustToneE::EARTH;
}

/**
 * @brief What a place's air, climate and roads make of it.
 * @param[in] d      the place
 * @param[in] biome  and its number
 * @return its upkeep without the file's lines
 */
Upkeep derived( const BiomeDef &d, BiomeE biome )
{
    Upkeep u;
    if ( !d.m_country || d.m_underwater ) return u;
    const PlaceClimate *c = placeClimate( biome );
    float               mean = 12.0f;
    if ( c )
    {
        mean = 0.0f;
        for ( float t : c->m_t ) mean += t / 12.0f;
    }
    const float unpaved = d.m_unpaved ? 1.0f : clampf( d.m_gravel, 0.0f, 1.0f );
    const float arid = c ? 1.0f - smoothstepf( 150.0f, 650.0f, c->m_rain ) : 0.0f;
    const float damp = c ? 0.9f * smoothstepf( 900.0f, 2300.0f, c->m_rain ) * smoothstepf( 10.0f, 23.0f, mean ) : 0.0f;
    float      *wall = u.m_wall;
    wall[static_cast<size_t>( WearE::SOOT )] = 0.75f * smogOf( d );
    wall[static_cast<size_t>( WearE::DAMP )] = damp;
    wall[static_cast<size_t>( WearE::PEEL )] = 0.3f * damp;
    wall[static_cast<size_t>( WearE::DUST )] = clampf( 0.75f * arid + 0.5f * unpaved, 0.0f, 1.0f );
    const float worst = std::max( { wall[0], wall[1], wall[3] } );
    u.m_fresh = clampf( 0.92f - 0.6f * worst, 0.4f, 0.92f );
    u.m_tone = toneOf( d, c && c->m_rain < 300.0f );
    u.m_salt = c && c->m_cold < 0.0f;
    u.m_carShare = clampf( 0.08f + 0.5f * wall[3] + 0.5f * unpaved, 0.0f, 0.85f );
    u.m_carAmount = clampf( 0.12f + 0.3f * wall[3] + 0.2f * unpaved, 0.0f, 0.5f );
    return u;
}

/**
 * @brief Every place's upkeep.
 * @return one per biome
 */
std::vector<Upkeep> build()
{
    const std::vector<UpkeepLine> lines = readLines();
    std::vector<Upkeep>           out;
    out.reserve( static_cast<size_t>( biomeCount() ) );
    for ( int i = 0; i < biomeCount(); ++i )
    {
        const BiomeE    b = static_cast<BiomeE>( i );
        const BiomeDef &d = biomeDef( b );
        Upkeep          u = derived( d, b );
        if ( d.m_country && !d.m_underwater )
        {
            int best[LineCars + 1] = {};
            for ( const UpkeepLine &l : lines )
            {
                const int rank = whereRank( l.m_where, placeIs( b ) );
                if ( rank == 0 || rank < best[l.m_what] ) continue;
                best[l.m_what] = rank;
                if ( l.m_what == LineFresh )
                    u.m_fresh = l.m_a, u.m_freshRank = static_cast<uint8_t>( rank );
                else if ( l.m_what == LineCars )
                    u.m_carShare = l.m_a, u.m_carAmount = l.m_b, u.m_carRank = static_cast<uint8_t>( rank );
                else
                    u.m_wall[l.m_what] = l.m_a, u.m_wallRank[l.m_what] = static_cast<uint8_t>( rank );
            }
        }
        out.push_back( u );
    }
    return out;
}

/**
 * @brief The table, built when the data changes.
 * @return it
 */
const std::vector<Upkeep> &table()
{
    whereReady();
    static DataCache<std::vector<Upkeep>> cache;
    return cache.get( build );
}

}   // namespace

const Upkeep &upkeepOf( const BiomeDef &place )
{
    // The places stand in one table: a reference into it gives its number.
    const std::vector<Upkeep> &all = table();
    const auto                 i = static_cast<size_t>( &place - &biomeDef( static_cast<BiomeE>( 0 ) ) );
    static const Upkeep        none;
    return i < all.size() ? all[i] : none;
}

int upkeepErrors()
{
    table();
    return g_upkeepErrors;
}

HouseWear upkeepHouse( const Upkeep &place, uint64_t hash, bool peels )
{
    HouseWear out;
    out.m_tone = place.m_tone;
    if ( hashFloat( hash, 1 ) < place.m_fresh ) return out;
    for ( size_t k = 0; k < WearKinds; ++k )
    {
        const float amount = place.m_wall[k];
        if ( amount < 0.04f || ( !peels && k == static_cast<size_t>( WearE::PEEL ) ) ) continue;
        if ( hashFloat( hash, 2 + k ) > 0.85f ) continue;   // not every worn house has all of them
        const float level = amount * ( 0.7f + 0.7f * hashFloat( hash, 10 + k ) ) * 2.0f + hashFloat( hash, 20 + k );
        out.m_level[k] = static_cast<uint8_t>( std::clamp( static_cast<int>( level ), 0, 2 ) );
    }
    return out;
}

bool upkeepPeels( PropKindE kind, uint64_t variant )
{
    if ( kind == PropKindE::HUT || kind == PropKindE::CABIN || kind == PropKindE::BARN || kind == PropKindE::SNOW_HOUSE ||
         kind == PropKindE::NEON_TOWER )
        return false;
    const long shape = static_cast<long>( variant ) - compiledLandmarks();
    if ( kind != PropKindE::LANDMARK || shape < 0 || shape >= static_cast<long>( dataShapes().size() ) ) return true;
    const std::string &name = dataShapes()[static_cast<size_t>( shape )].m_name;
    for ( const char *word : { "STONE", "BRICK", "TIMBER", "LOG", "WOOD", "THATCH", "HUT", "TUKUL", "BARN", "CABIN",
                                    "CHALET", "GRANITE", "TEZONTLE", "CANTERA", "TILES", "GLASS" } )
        if ( name.find( word ) != std::string::npos ) return false;
    return true;
}

CarDirt upkeepCars( const Upkeep &place, float winter )
{
    static const Color tones[] = { { 158, 90, 60, 255 }, { 178, 150, 108, 255 }, { 120, 106, 88, 255 } };
    CarDirt            out;
    out.m_share = place.m_carShare;
    out.m_amount = place.m_carAmount;
    out.m_color = tones[static_cast<size_t>( place.m_tone )];
    if ( place.m_salt && winter > 0.3f )
    {   // A grey film of road salt on most.
        out.m_share = std::max( out.m_share, 0.75f * winter );
        out.m_amount = std::max( out.m_amount, 0.36f );
        out.m_color = Color{ 168, 170, 174, 255 };
    }
    return out;
}

float upkeepCarGrime( const CarDirt &dirt, uint64_t hash, float factor, float rain )
{
    if ( hashFloat( hash, 71 ) >= dirt.m_share ) return 0.0f;
    const float grime = dirt.m_amount * ( 0.6f + 0.8f * hashFloat( hash, 72 ) ) * factor * ( rain > 0.2f ? 0.5f : 1.0f );
    return clampf( grime, 0.0f, CarDirtMost );
}

}   // namespace sunstreak
