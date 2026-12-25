/**
 * @file Flora.cpp
 * @brief Reading data/flora.txt and choosing what grows where.
 * @author Rene Weller
 */
#include "Flora.h"

#include "Data.h"
#include "Life.h"
#include "MathUtil.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <unordered_map>

namespace sunstreak
{

namespace
{

/** @brief The props a line may name. */
struct PropName
{
    const char *m_name;   ///< as the file writes it
    PropKindE   m_kind;   ///< the prop
};

/** @brief Them all. */
constexpr PropName Props[] = {
    { "BROADLEAF", PropKindE::BROADLEAF }, { "OAK", PropKindE::OAK },         { "PINE", PropKindE::PINE },
    { "SNOW_PINE", PropKindE::SNOW_PINE }, { "SPRUCE", PropKindE::SPRUCE },   { "BUSH", PropKindE::BUSH },
    { "SHRUB", PropKindE::SHRUB },         { "FLOWER_BUSH", PropKindE::FLOWER_BUSH }, { "PALM", PropKindE::PALM },
    { "ACACIA", PropKindE::ACACIA },       { "JUNGLE_TREE", PropKindE::JUNGLE_TREE }, { "EUCALYPTUS", PropKindE::EUCALYPTUS },
    { "CACTUS", PropKindE::CACTUS },       { "CYPRESS", PropKindE::CYPRESS },
};
constexpr size_t PropCount = std::size( Props );   ///< how many of them

/** @brief The forms as the file writes them, in the order of CrownE. */
constexpr const char *FormNames[] = { "BALL",  "DOME",    "OVAL",      "SPREAD",  "UMBRELLA", "FLAT",    "VASE",   "OPEN",
                                      "SLIM",  "CLOUD",   "WEEP",      "GNARL",   "BOTTLE",   "BANYAN",  "SHRUB",  "COLUMN",
                                      "FIR",   "SPIRE",   "LARCH",     "SCOTS",   "CEDAR",    "ARAUCARIA", "NORFOLK", "COCONUT",
                                      "ROYAL", "FANPALM", "OILPALM",   "DOUM",    "ARECA",    "SAGUARO", "OCOTILLO" };
static_assert( std::size( FormNames ) == static_cast<size_t>( CrownE::COUNT ) );

/** @brief One "p" line. */
struct Planting
{
    LifeScene m_where;           ///< where (and above, below, wet)
    uint8_t   m_climates = 0;    ///< the climates it grows in, a bit per ClimateE (0: any)
    size_t    m_prop = 0;        ///< an index into Props
    int       m_species = -1;    ///< what grows
    float     m_share = 0.1f;    ///< how much of that prop
    bool    m_also = false;   ///< joins the mix of the most particular lines instead of taking part in the ranking
};

/** @brief One "avenue" line. */
struct Avenue
{
    LifeScene   m_where;    ///< where it counts
    FloraAvenue m_avenue;   ///< what is planted
};

/** @brief The file as read. */
struct Flora
{
    std::vector<FloraSpecies> m_species;   ///< the species
    std::vector<bool>         m_used;      ///< planted by some line
    std::unordered_map<const BiomeDef *, std::vector<FloraAvenue>> m_avenues;   ///< the avenues of every place
    std::unordered_map<const BiomeDef *, FloraFloor>               m_floors;   ///< under the trees, per place
    std::unordered_map<const BiomeDef *, std::vector<FloraCarpet>> m_carpets;  ///< the flower carpets of every place
    /** @brief Per place and prop: species and the running sum of their shares. */
    std::unordered_map<const BiomeDef *, std::array<std::vector<std::pair<int, float>>, PropCount>> m_places;
    std::unordered_map<const BiomeDef *, bool> m_south;   ///< places south of the equator
    int m_errors = 0;                                     ///< wrong lines
};

/**
 * @brief A colour written as six hex digits.
 * @param[in]  text  "7a9a40"
 * @param[out] col   the colour
 * @return false if it is none
 */
bool readColour( const std::string &text, Color &col )
{
    char      *end = nullptr;
    const long v = std::strtol( text.c_str(), &end, 16 );
    if ( text.size() != 6 || *end != 0 ) return false;
    col = Color{ static_cast<unsigned char>( v >> 16 ), static_cast<unsigned char>( ( v >> 8 ) & 255 ),
                 static_cast<unsigned char>( v & 255 ), 255 };
    return true;
}

/**
 * @brief "RRGGBB@M-M": a colour and its months.
 * @param[in]  text    the value
 * @param[out] col     the colour
 * @param[out] months  bit 0 January
 * @return false if it is wrong
 */
bool readWhen( const std::string &text, Color &col, uint16_t &months )
{
    const size_t at = text.find( '@' );
    if ( at == std::string::npos || !readColour( text.substr( 0, at ), col ) ) return false;
    char      *end = nullptr;
    const long a = std::strtol( text.c_str() + at + 1, &end, 10 );
    if ( *end != '-' ) return false;
    const long b = std::strtol( end + 1, &end, 10 );
    if ( *end != 0 || a < 1 || a > 12 || b < 1 || b > 12 ) return false;
    months = 0;
    for ( long m = a - 1;; m = ( m + 1 ) % 12 )
    {
        months = static_cast<uint16_t>( months | ( 1u << m ) );
        if ( m == b - 1 ) break;
    }
    return true;
}

/**
 * @brief species | NAME | FORM | height | width | trunk | bark[/patch] | leaf | turn [| bloom=..] [| dots=..] [| moss]
 * @param[in]  f    the fields
 * @param[out] out  the species
 * @return false if it is wrong
 */
bool readSpecies( const std::vector<std::string> &f, FloraSpecies &out )
{
    if ( f.size() < 9 ) return false;
    out.m_name = f[1];
    const auto form = std::find( std::begin( FormNames ), std::end( FormNames ), f[2] );
    if ( form == std::end( FormNames ) ) return false;
    out.m_form = static_cast<CrownE>( form - std::begin( FormNames ) );
    out.m_height = std::strtof( f[3].c_str(), nullptr );
    out.m_width = std::strtof( f[4].c_str(), nullptr );
    out.m_trunk = std::strtof( f[5].c_str(), nullptr );
    if ( out.m_height < 0.5f || out.m_height > 30.0f || out.m_width < 0.5f || out.m_width > 14.0f || out.m_trunk >= out.m_height )
        return false;
    const size_t slash = f[6].find( '/' );
    if ( !readColour( f[6].substr( 0, slash ), out.m_bark ) ) return false;
    out.m_patch = out.m_bark;
    if ( slash != std::string::npos && !readColour( f[6].substr( slash + 1 ), out.m_patch ) ) return false;
    if ( !readColour( f[7], out.m_leaf ) ) return false;
    if ( f[8] == "evergreen" )
        out.m_evergreen = true;
    else if ( f[8] != "-" && !readColour( f[8], out.m_turn ) )
        return false;
    for ( size_t k = 9; k < f.size(); ++k )
    {
        if ( f[k].rfind( "bloom=", 0 ) == 0 )
        {
            if ( !readWhen( f[k].substr( 6 ), out.m_bloom, out.m_bloomMonths ) ) return false;
        }
        else if ( f[k].rfind( "dots=", 0 ) == 0 )
        {
            if ( !readWhen( f[k].substr( 5 ), out.m_dots, out.m_dotMonths ) ) return false;
        }
        else if ( f[k] == "moss" )
            out.m_moss = true;
        else
            return false;
    }
    return true;
}

/**
 * @brief p | PROP | WHERE | SPECIES | SHARE [| OPTION ...]
 * @param[in]  f     the fields
 * @param[in]  line  the line, for the log
 * @param[in]  all   the species read so far
 * @param[out] out   the planting
 * @return false if it is wrong
 */
bool readPlanting( const std::vector<std::string> &f, const std::string &line, const std::vector<FloraSpecies> &all,
                   Planting &out )
{
    if ( f.size() < 5 || !lifeParseWhere( f[2], out.m_where, "flora.txt", line ) ) return false;
    size_t p = 0;
    while ( p < PropCount && f[1] != Props[p].m_name ) ++p;
    if ( p == PropCount ) return false;
    out.m_prop = p;
    for ( size_t i = 0; i < all.size(); ++i )
        if ( all[i].m_name == f[3] ) out.m_species = static_cast<int>( i );
    out.m_share = std::strtof( f[4].c_str(), nullptr );
    if ( out.m_species < 0 || !( out.m_share > 0.0f && out.m_share <= 1.0f ) ) return false;
    for ( size_t k = 5; k < f.size(); ++k )
    {
        const auto climate = [&]( ClimateE c ) { out.m_climates |= static_cast<uint8_t>( 1u << static_cast<unsigned>( c ) ); };
        if ( f[k] == "dry" )
            climate( ClimateE::ARID );
        else if ( f[k] == "humid" )
            climate( ClimateE::TROPICAL );
        else if ( f[k] == "cool" )
            climate( ClimateE::COLD );
        else if ( f[k] == "mild" )
            climate( ClimateE::TEMPERATE );
        else if ( f[k] == "also" )
            out.m_also = true;
        else if ( !lifeParseOption( f[k], out.m_where ) )
            return false;
    }
    return true;
}

/**
 * @brief avenue | WHERE | SPECIES | spacing (m) | chance
 * @param[in]  f     the fields
 * @param[in]  line  the line, for the log
 * @param[in]  all   the species read so far
 * @param[out] out   the avenue
 * @return false if it is wrong
 */
bool readAvenue( const std::vector<std::string> &f, const std::string &line, const std::vector<FloraSpecies> &all, Avenue &out )
{
    if ( f.size() != 5 || !lifeParseWhere( f[1], out.m_where, "flora.txt", line ) ) return false;
    out.m_avenue.m_species = -1;
    for ( size_t i = 0; i < all.size(); ++i )
        if ( all[i].m_name == f[2] ) out.m_avenue.m_species = static_cast<int>( i );
    const float spacing = std::strtof( f[3].c_str(), nullptr );
    out.m_avenue.m_every = static_cast<int>( spacing / 5.0f + 0.5f );
    out.m_avenue.m_chance = std::strtof( f[4].c_str(), nullptr );
    return out.m_avenue.m_species >= 0 && spacing >= 5.0f && spacing <= 40.0f && out.m_avenue.m_chance > 0.0f && out.m_avenue.m_chance <= 1.0f;
}

/** @brief A "floor" or "bloom" line. */
struct Cover
{
    LifeScene   m_where;          ///< where it counts
    int         m_floor = -1;     ///< a FloorE, or -1 for a carpet
    float       m_share = 0.0f;   ///< of a floor kind
    FloraCarpet m_carpet;         ///< of a carpet
};

/** @brief The floor kinds as data/flora.txt names them. */
constexpr const char *FloorNames[static_cast<int>( FloorE::COUNT )] = {
    "fern",      "bilberry",  "bamboo_grass", "palmetto", "broadleaf", "bracken", "fallen_log",
    "log_stack", "young_rows", "high_seat",   "stump",    "ivy",       "kudzu",   "liana" };

/**
 * @brief floor | WHERE | KIND | share [| option]  or  bloom | WHERE | RRGGBB\@M-M | cover [| trees] [| option]
 * @param[in]  f     the fields
 * @param[in]  line  the line, for the log
 * @param[out] out   the cover
 * @return false if it is wrong
 */
bool readCover( const std::vector<std::string> &f, const std::string &line, Cover &out )
{
    if ( f.size() < 4 || !lifeParseWhere( f[1], out.m_where, "flora.txt", line ) ) return false;
    const float share = std::strtof( f[3].c_str(), nullptr );
    if ( !( share > 0.0f && share <= 1.0f ) ) return false;
    if ( f[0] == "floor" )
    {
        for ( int k = 0; k < static_cast<int>( FloorE::COUNT ); ++k )
            if ( f[2] == FloorNames[k] ) out.m_floor = k;
        out.m_share = share;
        if ( out.m_floor < 0 ) return false;
    }
    else
    {
        if ( !readWhen( f[2], out.m_carpet.m_colour, out.m_carpet.m_months ) ) return false;
        out.m_carpet.m_cover = share;
    }
    for ( size_t k = 4; k < f.size(); ++k )
    {
        if ( f[k] == "trees" )
            out.m_carpet.m_trees = true;
        else if ( !lifeParseOption( f[k], out.m_where ) )
            return false;
    }
    return true;
}

/**
 * @brief Reads the file and works out every place's choice.
 * @return it
 */
Flora readFlora()
{
    Flora                 out;
    std::vector<Planting> plantings;
    std::vector<Avenue>   avenues;
    std::vector<Cover>    covers;
    for ( const std::string &line : dataLines( dataText( "flora.txt" ) ) )
    {
        const std::vector<std::string> f = splitLine( line, '|' );
        FloraSpecies                   s;
        Planting                       p;
        Avenue                         a;
        Cover                          g;
        if ( !f.empty() && f[0] == "species" && readSpecies( f, s ) )
            out.m_species.push_back( std::move( s ) );
        else if ( !f.empty() && f[0] == "p" && readPlanting( f, line, out.m_species, p ) )
            plantings.push_back( std::move( p ) );
        else if ( !f.empty() && f[0] == "avenue" && readAvenue( f, line, out.m_species, a ) )
            avenues.push_back( std::move( a ) );
        else if ( !f.empty() && ( f[0] == "floor" || f[0] == "bloom" ) && readCover( f, line, g ) )
            covers.push_back( std::move( g ) );
        else
            ++out.m_errors;
    }
    out.m_used.assign( out.m_species.size(), false );
    for ( const Planting &p : plantings ) out.m_used[static_cast<size_t>( p.m_species )] = true;
    for ( const Avenue &a : avenues ) out.m_used[static_cast<size_t>( a.m_avenue.m_species )] = true;
    for ( int b = 0; b < biomeCount(); ++b )   // (the places of data/places too)
    {
        const BiomeDef &place = biomeDef( static_cast<BiomeE>( b ) );
        GeoPoint        at;
        out.m_south[&place] = placeLocation( static_cast<BiomeE>( b ), at ) && at.m_lat < 0.0f;
        LifeContext ctx;
        lifeHere( ctx, place );
        ctx.m_altitude = place.m_altitude;
        ctx.m_climate = place.m_climate;
        ctx.m_season = LifeAnyTime;
        auto &mine = out.m_places[&place];
        for ( size_t prop = 0; prop < PropCount; ++prop )
        {
            // Of the lines that belong here the most particular count, and they share the prop among them.
            int                           best = 0;
            std::vector<const Planting *> fit, also;
            for ( const Planting &p : plantings )
            {
                if ( p.m_prop != prop ) continue;
                if ( p.m_climates && !( p.m_climates & ( 1u << static_cast<unsigned>( ctx.m_climate ) ) ) ) continue;
                const int rank = lifeParticular( p.m_where, ctx );
                if ( rank < 1 ) continue;
                if ( p.m_also )
                {
                    also.push_back( &p );
                    continue;
                }
                if ( rank < best ) continue;
                if ( rank > best ) fit.clear(), best = rank;
                fit.push_back( &p );
            }
            float sum = 0.0f;
            for ( const Planting *p : fit ) mine[prop].emplace_back( p->m_species, sum += p->m_share );
            for ( const Planting *p : also ) mine[prop].emplace_back( p->m_species, sum += p->m_share );
        }
        // The floor of the woods and the carpets: every line that fits counts.
        for ( const Cover &g : covers )
        {
            if ( lifeParticular( g.m_where, ctx ) < 1 ) continue;
            if ( g.m_floor >= 0 )
                out.m_floors[&place].m_share[g.m_floor] = std::max( out.m_floors[&place].m_share[g.m_floor], g.m_share );
            else
                out.m_carpets[&place].push_back( g.m_carpet );
        }
        // The avenues: of those that fit, the most particular.
        int best = 0;
        for ( const Avenue &a : avenues )
        {
            const int rank = lifeParticular( a.m_where, ctx );
            if ( rank < 1 || rank < best ) continue;
            if ( rank > best ) out.m_avenues[&place].clear(), best = rank;
            out.m_avenues[&place].push_back( a.m_avenue );
        }
    }
    return out;
}

/**
 * @brief The file, read once.
 * @return it
 */
const Flora &flora()
{
    static DataCache<Flora> cache;
    return cache.get(
        []
        {
            whereReady();
            return readFlora();
        } );
}

}   // namespace

const FloraFloor &floraFloor( const BiomeDef &place )
{
    static const FloraFloor none;
    const auto              found = flora().m_floors.find( &place );
    return found == flora().m_floors.end() ? none : found->second;
}

const std::vector<FloraCarpet> &floraCarpets( const BiomeDef &place )
{
    static const std::vector<FloraCarpet> none;
    const auto                            found = flora().m_carpets.find( &place );
    return found == flora().m_carpets.end() ? none : found->second;
}

const std::vector<FloraAvenue> &floraAvenues( const BiomeDef &place )
{
    static const std::vector<FloraAvenue> none;
    const auto                            found = flora().m_avenues.find( &place );
    return found == flora().m_avenues.end() ? none : found->second;
}

const std::vector<FloraSpecies> &floraSpecies()
{
    return flora().m_species;
}

int floraByName( const std::string &name )
{
    const auto &all = flora().m_species;
    for ( size_t i = 0; i < all.size(); ++i )
        if ( all[i].m_name == name ) return static_cast<int>( i );
    return -1;
}

int floraErrors()
{
    return flora().m_errors;
}

bool floraPlanted( int species )
{
    return flora().m_used[static_cast<size_t>( species )];
}

const std::vector<std::pair<int, float>> &floraAt( const BiomeDef &place, PropKindE prop )
{
    static const std::vector<std::pair<int, float>> none;
    const auto &places = flora().m_places;
    const auto  it = places.find( &place );
    if ( it == places.end() ) return none;
    for ( size_t p = 0; p < PropCount; ++p )
        if ( Props[p].m_kind == prop ) return it->second[p];
    return none;
}

int floraPick( const BiomeDef &place, PropKindE prop, float roll )
{
    const auto &choice = floraAt( place, prop );
    if ( choice.empty() ) return -1;
    const float at = roll * choice.back().second;
    for ( const auto &[species, upTo] : choice )
        if ( at < upTo ) return species;
    return choice.back().first;
}

int floraLocalMonth( int month, const BiomeDef &place )
{
    const auto south = flora().m_south.find( &place );
    return south != flora().m_south.end() && south->second ? ( month + 6 ) % 12 : month;
}

bool floraBlooms( const FloraSpecies &species, int month, const BiomeDef &place )
{
    return species.m_bloom.a && ( species.m_bloomMonths & ( 1u << floraLocalMonth( month, place ) ) ) != 0;
}

bool floraWhiteGround( const BiomeDef &place )
{
    const Color c = place.m_surface.m_groundA;
    return c.r > 180 && c.g > 195 && c.b > 200;
}

void floraColours( const FloraSpecies &species, int month, const BiomeDef &place, SeasonLook &look, float pick, Color keys[3] )
{
    const int  m = floraLocalMonth( month, place );
    const auto now = [m]( uint16_t months ) { return ( months & ( 1u << m ) ) != 0; };
    Color      leaf = species.m_leaf;
    if ( species.m_bloom.a && now( species.m_bloomMonths ) )
        leaf = lerpColor( leaf, species.m_bloom, 0.9f );
    else if ( !species.m_evergreen )
    {
        static const Color usual[3] = { { 214, 140, 40, 255 }, { 196, 92, 40, 255 }, { 214, 176, 60, 255 } };
        const Color        turned = species.m_turn.a ? species.m_turn : usual[static_cast<int>( pick * 3.0f ) % 3];
        leaf = lerpColor( leaf, turned, clampf( look.m_autumn * 1.1f, 0.0f, 1.0f ) );
        leaf = lerpColor( leaf, Color{ 112, 100, 88, 255 }, 0.65f * look.m_bare );
        leaf = lerpColor( leaf, Color{ 124, 196, 84, 255 }, 0.3f * look.m_spring );
    }
    look.m_autumn = look.m_bare = look.m_spring = 0.0f;
    const float k = 0.92f + 0.16f * pick;
    keys[0] = scaleColor( leaf, k );
    keys[1] = species.m_dots.a && now( species.m_dotMonths ) ? species.m_dots : keys[0];
    keys[2] = Color{ 255, 255, 255, 255 };
}

}   // namespace sunstreak
