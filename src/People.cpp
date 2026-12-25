/**
 * @file People.cpp
 * @brief Reading data/people.txt, picking a person's look, and building the figure of a look.
 * @author Rene Weller
 */
#include "People.h"
#include "Rockers.h"
#include "Where.h"

#include "Data.h"
#include "Life.h"
#include "MathUtil.h"
#include "Rng.h"

#include <algorithm>
#include <cstring>
#include <array>
#include <cmath>
#include <iterator>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

namespace sunstreak
{

namespace
{

int g_peopleErrors = 0;   ///< lines of data/people.txt that did not parse

/** @brief The outfits, skin and hair tones of one scope (a region of the world, a country, a part of a country, a place). */
struct PeopleScope
{
    std::vector<int>   m_outfits;   ///< indices into PeopleData::m_outfits
    std::vector<Color> m_skin;      ///< skin tones
    std::vector<Color> m_hair;      ///< hair colours
    /** @brief The chances of the styles, of men and of women (StyleE). */
    std::array<std::array<float, static_cast<size_t>( StyleE::COUNT )>, 2> m_style{};
    std::array<bool, 2> m_styled{};   ///< a style line was given for them
};

/** @brief Everything data/people.txt says. */
struct PeopleData
{
    std::vector<Outfit>               m_outfits;   ///< every outfit
    std::map<std::string, PeopleScope> m_scopes;    ///< by "fleet:NAME", "country:NAME", "region:COUNTRY/REGION" or "place:NUMBER"
};

/**
 * @brief A colour from six hex digits.
 * @param[in]  text  "RRGGBB"
 * @param[out] out   the colour
 * @return false if it is none
 */
bool parseColor( const std::string &text, Color &out )
{
    if ( text.size() != 6 ) return false;
    for ( char ch : text )
        if ( !std::isxdigit( static_cast<unsigned char>( ch ) ) ) return false;
    const unsigned long v = std::strtoul( text.c_str(), nullptr, 16 );
    out = Color{ static_cast<unsigned char>( v >> 16 ), static_cast<unsigned char>( v >> 8 ),
                 static_cast<unsigned char>( v ), 255 };
    return true;
}

/**
 * @brief A list of colours, "RRGGBB,RRGGBB".
 * @param[in]  text  the list
 * @param[out] out   the colours (appended)
 * @return false if one is wrong
 */
bool parseColors( const std::string &text, std::vector<Color> &out )
{
    bool ok = true;
    for ( const std::string &w : splitLine( text, ',' ) )
    {
        Color c;
        if ( parseColor( w, c ) )
            out.push_back( c );
        else
            ok = false;
    }
    return ok && !out.empty();
}

/**
 * @brief The scopes a scope word names: parts of the world, countries, regions and places (data/README.txt).
 * @param[in]  word  the word
 * @param[out] keys  the scopes' keys
 * @return false if it is wrong (an unknown fleet, country, region or place, or a kind people are not dressed by)
 */
bool parseScope( const std::string &word, std::vector<std::string> &keys )
{
    for ( const WhereWord &w : whereWords( word ) )
    {
        Where one;
        if ( w.m_not )
            return false;
        else if ( w.m_kind == WhereKindE::FLEET && fleetByName( w.m_name ) >= 0 )
            keys.push_back( "fleet:" + w.m_name );
        else if ( w.m_kind == WhereKindE::COUNTRY && countryIndex( w.m_name.c_str() ) >= 0 )
            keys.push_back( "country:" + w.m_name );
        else if ( w.m_kind == WhereKindE::REGION && parseWhere( "region:" + w.m_name, one ) )
            keys.push_back( "region:" + w.m_name );
        else if ( w.m_kind == WhereKindE::PLACE && parseWhere( "place:" + w.m_name, one ) )
            keys.push_back( "place:" + std::to_string( one.m_in.m_places.front() ) );
        else
            return false;
    }
    return !keys.empty();
}

/**
 * @brief Parses a garment word of an outfit into the outfit.
 * @param[in]     w  the word
 * @param[in,out] o  the outfit
 * @return false if it is none
 */
bool parseGarment( const std::string &w, Outfit &o )
{
    struct Top { const char *m_name; TopE m_v; };
    struct Bottom { const char *m_name; BottomE m_v; };
    struct Full { const char *m_name; FullE m_v; };
    struct Extra { const char *m_name; uint8_t m_v; };
    static const Top    tops[] = { { "tshirt", TopE::TSHIRT },   { "shirt", TopE::SHIRT },
                                   { "jacket", TopE::JACKET },   { "coat", TopE::COAT },
                                   { "tunic", TopE::TUNIC },     { "sleeveless", TopE::SLEEVELESS },
                                   { "poncho", TopE::PONCHO } };
    static const Bottom bottoms[] = { { "trousers", BottomE::TROUSERS },   { "shorts", BottomE::SHORTS },
                                      { "skirt", BottomE::SKIRT },         { "midiskirt", BottomE::MIDISKIRT },
                                      { "longskirt", BottomE::LONGSKIRT }, { "wrap", BottomE::WRAP },
                                      { "kilt", BottomE::KILT } };
    static const Full   fulls[] = { { "robe", FullE::ROBE },         { "widerobe", FullE::WIDEROBE },
                                    { "kimono", FullE::KIMONO },     { "monk", FullE::MONK },
                                    { "dress", FullE::DRESS },       { "longdress", FullE::LONGDRESS },
                                    { "hanbok", FullE::HANBOK },     { "dirndl", FullE::DIRNDL },
                                    { "sari", FullE::SARI },         { "shuka", FullE::SHUKA } };
    static const Extra  extras[] = { { "apron", ExtraApron }, { "sash", ExtraSash },   { "braces", ExtraBraces },
                                     { "shawl", ExtraShawl }, { "vest", ExtraVest },   { "scarf", ExtraScarf } };
    for ( const Top &t : tops )
        if ( w == t.m_name ) return o.m_top = t.m_v, true;
    for ( const Bottom &b : bottoms )
        if ( w == b.m_name ) return o.m_bottom = b.m_v, true;
    for ( const Full &f : fulls )
        if ( w == f.m_name ) return o.m_full = f.m_v, true;
    for ( const Extra &e : extras )
        if ( w == e.m_name ) return o.m_extras = static_cast<uint8_t>( o.m_extras | e.m_v ), true;
    return false;
}

/**
 * @brief Headwear words with their chances, "cap:0.2 hat:0.1" (or "-").
 * @param[in]  text  the field
 * @param[out] out   the headwear
 * @return false if one is wrong
 */
bool parseHeads( const std::string &text, std::vector<HeadChance> &out )
{
    static const char *const names[] = { "none",   "cap",    "hat",    "cowboy",    "bowler", "beret",
                                         "conical", "straw", "turban", "headscarf", "ushanka", "chullo",
                                         "fez",     "kufi",  "keffiyeh", "beanie",  "flatcap", "shaved",
                                         "hardhat" };
    if ( text == "-" ) return true;
    for ( const std::string &w : splitLine( text, ' ' ) )
    {
        const size_t colon = w.find( ':' );
        const std::string name = w.substr( 0, colon );
        const float       chance = colon == std::string::npos ? 1.0f : static_cast<float>( std::atof( w.c_str() + colon + 1 ) );
        bool              found = false;
        for ( size_t k = 0; k < std::size( names ); ++k )
            if ( name == names[k] )
            {
                out.push_back( { static_cast<HeadE>( k ), chance } );
                found = true;
            }
        if ( !found || chance < 0.0f || chance > 1.0f ) return false;
    }
    return true;
}

/**
 * @brief Loads with their chances, "bag:0.2 basket:0.1" (or "-").
 * @param[in]  text  the field
 * @param[out] out   the loads
 * @return false if one is wrong
 */
bool parseCarries( const std::string &text, std::vector<CarryChance> &out )
{
    static const char *const names[] = { "none",  "bag",      "backpack", "shopping", "basket", "bundle", "jar",
                                         "stick", "jerrycan", "camera",   "tool",     "pram",   "dog" };
    if ( text == "-" ) return true;
    for ( const std::string &w : splitLine( text, ' ' ) )
    {
        const size_t colon = w.find( ':' );
        const std::string name = w.substr( 0, colon );
        const float       chance = colon == std::string::npos ? 1.0f : static_cast<float>( std::atof( w.c_str() + colon + 1 ) );
        bool              found = false;
        for ( size_t k = 0; k < std::size( names ); ++k )
            if ( name == names[k] )
            {
                out.push_back( { static_cast<CarryE>( k ), chance } );
                found = true;
            }
        if ( !found || chance < 0.0f || chance > 1.0f ) return false;
    }
    return true;
}

/**
 * @brief Reads a `style` line's chances, "beard:0.2 glasses:0.1".
 * @param[in]  text  the field
 * @param[out] out   the chances by StyleE
 * @return false if a word or a number is wrong, or the hair styles or the beards add up to more than one
 */
bool parseStyles( const std::string &text, std::array<float, static_cast<size_t>( StyleE::COUNT )> &out )
{
    static const char *const names[] = { "beard",  "shortbeard", "goatee", "moustache", "glasses", "sunglasses",
                                         "afro",   "braids",     "dreads", "curls",     "topknot", "bald",
                                         "bob",    "straight",   "plaits", "bun",       "parasol" };
    out.fill( 0.0f );
    for ( const std::string &w : splitLine( text, ' ' ) )
    {
        const size_t colon = w.find( ':' );
        if ( colon == std::string::npos ) return false;
        const float chance = static_cast<float>( std::atof( w.c_str() + colon + 1 ) );
        size_t      k = 0;
        while ( k < std::size( names ) && w.substr( 0, colon ) != names[k] ) ++k;
        if ( k == std::size( names ) || !( chance > 0.0f && chance <= 1.0f ) ) return false;
        out[k] = chance;
    }
    float beards = 0.0f, hairs = 0.0f;
    for ( size_t k = 0; k <= static_cast<size_t>( StyleE::MOUSTACHE ); ++k ) beards += out[k];
    for ( size_t k = static_cast<size_t>( StyleE::AFRO ); k <= static_cast<size_t>( StyleE::BUN ); ++k ) hairs += out[k];
    return beards <= 1.001f && hairs <= 1.001f;
}

/**
 * @brief Reads the lines of a text in the form of data/people.txt.
 * @param[in]  text    the text
 * @param[out] out     what they say
 * @param[out] errors  how many did not read
 */
void parsePeople( const std::string &text, PeopleData &out, int &errors )
{
            for ( const std::string &line : dataLines( text ) )
            {
                const std::vector<std::string> parts = splitLine( line, '|' );
                // The first field: a keyword and a scope (whose names may hold spaces).
                std::vector<std::string> head;
                if ( !parts.empty() && parts[0].find( ' ' ) != std::string::npos )
                {
                    const size_t sp = parts[0].find( ' ' );
                    head.push_back( parts[0].substr( 0, sp ) );
                    head.push_back( splitLine( parts[0].substr( sp + 1 ), '|' ).empty() ? std::string() : splitLine( parts[0].substr( sp + 1 ), '|' )[0] );
                }
                if ( head.size() != 2 )
                {
                    ++errors;
                    continue;
                }
                std::vector<std::string> keys;
                if ( !parseScope( head[1], keys ) )
                {
                    ++errors;
                    continue;
                }
                // style SCOPE | WHO | word:chance ...
                if ( head[0] == "style" )
                {
                    std::array<float, static_cast<size_t>( StyleE::COUNT )> chances;
                    if ( parts.size() != 3 || ( parts[1] != "m" && parts[1] != "f" && parts[1] != "any" ) ||
                         !parseStyles( parts[2], chances ) )
                    {
                        ++errors;
                        continue;
                    }
                    for ( const std::string &k : keys )
                        for ( int s = 0; s < 2; ++s )
                            if ( parts[1] == "any" || ( parts[1] == "f" ) == ( s == 1 ) )
                            {
                                out.m_scopes[k].m_style[static_cast<size_t>( s )] = chances;
                                out.m_scopes[k].m_styled[static_cast<size_t>( s )] = true;
                            }
                    continue;
                }
                if ( head[0] == "skin" || head[0] == "hair" )
                {
                    std::vector<Color> colors;
                    std::string        joined;
                    if ( parts.size() == 2 )
                        for ( const std::string &w : splitLine( parts[1], ' ' ) ) joined += ( joined.empty() ? "" : "," ) + w;
                    if ( parts.size() != 2 || !parseColors( joined, colors ) )
                    {
                        ++errors;
                        continue;
                    }
                    for ( const std::string &k : keys )
                        ( head[0] == "skin" ? out.m_scopes[k].m_skin : out.m_scopes[k].m_hair ) = colors;
                    continue;
                }
                // outfit SCOPE | KIND | SHARE | WHO | GARMENTS | HEAD | CARRY | COLOURS | WHEN
                if ( head[0] != "outfit" || parts.size() < 8 || parts.size() > 9 )
                {
                    ++errors;
                    continue;
                }
                Outfit o;
                bool   ok = true;
                static const char *const kinds[] = { "everyday", "school", "worker", "tourist", "jogger",
                                                     "nurse",    "monk",   "farmer", "office" };
                if ( parts[1] == "traditional" )
                    o.m_traditional = true;
                else
                {
                    size_t k = 0;
                    while ( k < std::size( kinds ) && parts[1] != kinds[k] ) ++k;
                    ok = k < std::size( kinds );
                    if ( ok ) o.m_kind = static_cast<KindE>( k );
                }
                o.m_share = static_cast<float>( std::atof( parts[2].c_str() ) );
                ok = ok && o.m_share > 0.0f && o.m_share <= 100.0f;
                if ( parts[3] == "m" )
                    o.m_who = 1;
                else if ( parts[3] == "f" )
                    o.m_who = 2;
                else if ( parts[3] != "any" )
                    ok = false;
                for ( const std::string &w : splitLine( parts[4], ' ' ) ) ok = parseGarment( w, o ) && ok;
                ok = ok && ( o.m_full != FullE::NONE || o.m_top != TopE::NONE );
                ok = parseHeads( parts[5], o.m_heads ) && ok;
                ok = parseCarries( parts[6], o.m_carries ) && ok;
                for ( const std::string &w : splitLine( parts[7], ' ' ) )
                {
                    const size_t      eq = w.find( '=' );
                    const std::string key = w.substr( 0, eq );
                    std::vector<Color> *to = key == "top"      ? &o.m_topColors
                                             : key == "bottom" ? &o.m_bottomColors
                                             : key == "accent" ? &o.m_accentColors
                                             : key == "head"   ? &o.m_headColors
                                                               : nullptr;
                    if ( w != "-" && ( !to || eq == std::string::npos || !parseColors( w.substr( eq + 1 ), *to ) ) )
                        ok = false;
                }
                if ( parts.size() == 9 )
                {
                    if ( parts[8] == "winter" )
                        o.m_when = 1;
                    else if ( parts[8] == "warm" )
                        o.m_when = 2;
                    else if ( parts[8] == "rain" )
                        o.m_when = 3;
                    else if ( parts[8] != "-" )
                        ok = false;
                }
                if ( !ok )
                {
                    ++errors;
                    continue;
                }
                out.m_outfits.push_back( o );
                for ( const std::string &k : keys ) out.m_scopes[k].m_outfits.push_back( static_cast<int>( out.m_outfits.size() ) - 1 );
            }
}

/**
 * @brief The data file, read once and again after the data was reloaded.
 * @return the data
 */
const PeopleData &people()
{
    static DataCache<PeopleData> cache;
    return cache.get(
        []
        {
            g_peopleErrors = 0;
            PeopleData out;
            parsePeople( dataText( "people.txt" ), out, g_peopleErrors );
            return out;
        } );
}

/** @brief How many scopes a place has: itself, its part of the country, the country, the region of the world. */
constexpr int ScopeCount = 4;

/**
 * @brief The scopes of a place, from the most particular to the region of the world.
 * @param[in]  d       the data
 * @param[in]  ctx     where
 * @param[out] scopes  the place, the part of the country, the country, the region of the world (nullptr where nothing
 *                     is said)
 */
void scopesOf( const PeopleData &d, const LookContext &ctx, const PeopleScope *scopes[ScopeCount] )
{
    auto find = [&]( const std::string &key ) -> const PeopleScope *
    {
        const auto it = d.m_scopes.find( key );
        return it == d.m_scopes.end() ? nullptr : &it->second;
    };
    scopes[0] = ctx.m_place >= 0 ? find( "place:" + std::to_string( ctx.m_place ) ) : nullptr;
    scopes[1] = ctx.m_country && ctx.m_region ? find( std::string( "region:" ) + ctx.m_country + "/" + ctx.m_region ) : nullptr;
    scopes[2] = ctx.m_country ? find( std::string( "country:" ) + ctx.m_country ) : nullptr;
    scopes[3] = find( std::string( "fleet:" ) + fleetName( ctx.m_fleet ) );
}

/**
 * @brief Whether an outfit suits a person and the moment.
 * @param[in] o       the outfit
 * @param[in] female  the person
 * @param[in] ctx     where and when
 * @return true if it does
 */
bool suits( const Outfit &o, bool female, const LookContext &ctx )
{
    if ( o.m_who == 1 && female ) return false;
    if ( o.m_who == 2 && !female ) return false;
    if ( o.m_when == 1 && !ctx.m_winter ) return false;
    if ( o.m_when == 2 && ctx.m_winter ) return false;
    if ( o.m_when == 3 && !ctx.m_rain ) return false;
    return true;
}

/**
 * @brief One of a list by a number 0..1.
 * @param[in] list      the colours
 * @param[in] u         the number
 * @param[in] fallback  the colour if the list is empty
 * @return the colour
 */
Color pickColor( const std::vector<Color> &list, float u, Color fallback )
{
    if ( list.empty() ) return fallback;
    return list[std::min( list.size() - 1, static_cast<size_t>( u * static_cast<float>( list.size() ) ) )];
}

/**
 * @brief How bright a colour looks.
 * @param[in] c  the colour
 * @return 0..255
 */
float luma( Color c )
{
    return 0.3f * static_cast<float>( c.r ) + 0.59f * static_cast<float>( c.g ) + 0.11f * static_cast<float>( c.b );
}

/**
 * @brief Whether the fur cap is what one wears against the cold there (elsewhere it is a woollen cap).
 * @param[in] country  the country (may be nullptr)
 * @return true if it is
 */
bool furCapLand( const char *country )
{
    if ( !country ) return false;
    for ( const char *c : { "RUSSIA", "BELARUS", "KAZAKHSTAN", "KYRGYZSTAN", "MONGOLIA" } )
        if ( std::strcmp( country, c ) == 0 ) return true;
    return false;
}

/** @brief The hair of the old: iron grey, grey and white. */
const std::vector<Color> GreyHair = { { 138, 134, 132, 255 }, { 176, 176, 178, 255 }, { 176, 176, 178, 255 }, { 218, 216, 212, 255 } };

}   // namespace

int peopleErrors()
{
    return ( people(), g_peopleErrors );
}

int peopleRank( const char *country, const char *region, int place )
{
    LookContext ctx;
    ctx.m_country = country;
    ctx.m_region = region;
    ctx.m_place = place;
    ctx.m_fleet = countryInfo( country ).m_fleet;
    const PeopleScope *scopes[ScopeCount];
    scopesOf( people(), ctx, scopes );
    for ( int k = 0; k < ScopeCount; ++k )
        if ( scopes[k] ) return 5 - k;
    return 0;
}

int peopleOutfitCount()
{
    return static_cast<int>( people().m_outfits.size() );
}

int peopleEveryday( FleetE fleet )
{
    const PeopleData &d = people();
    const auto        it = d.m_scopes.find( std::string( "fleet:" ) + fleetName( fleet ) );
    if ( it == d.m_scopes.end() ) return 0;
    int n = 0;
    for ( int i : it->second.m_outfits )
    {
        const Outfit &o = d.m_outfits[static_cast<size_t>( i )];
        n += o.m_traditional || o.m_kind != KindE::ORDINARY ? 0 : 1;
    }
    return n;
}

const Outfit &peopleOutfit( int index )
{
    return people().m_outfits[static_cast<size_t>( index )];
}

int peopleLineErrors( const std::string &text )
{
    PeopleData out;
    int        errors = 0;
    parsePeople( text, out, errors );
    return errors;
}

float styleChance( const LookContext &ctx, bool female, StyleE style )
{
    const PeopleScope *scopes[ScopeCount];
    scopesOf( people(), ctx, scopes );
    const size_t s = female ? 1 : 0;
    for ( const PeopleScope *sc : scopes )
        if ( sc && sc->m_styled[s] ) return sc->m_style[s][static_cast<size_t>( style )];
    return 0.0f;
}

void pickStyle( const LookContext &ctx, uint64_t seed, Look &look )
{
    look.m_style = HairE::DEFAULT;
    look.m_beard = BeardE::NONE;
    look.m_glasses = GlassesE::NONE;
    auto chance = [&]( StyleE s ) { return styleChance( ctx, look.m_female, s ); };
    float u = hashFloat( seed, 201 );
    for ( int k = static_cast<int>( StyleE::AFRO ); k <= static_cast<int>( StyleE::BUN ); ++k )
    {
        const float c = chance( static_cast<StyleE>( k ) );
        if ( u < c )
        {
            look.m_style = static_cast<HairE>( k - static_cast<int>( StyleE::AFRO ) + 1 );
            break;
        }
        u -= c;
    }
    // A child is not bald and has no beard.
    if ( look.m_child && look.m_style == HairE::BALD ) look.m_style = HairE::DEFAULT;
    if ( !look.m_female && !look.m_child )
    {
        float v = hashFloat( seed, 202 );
        for ( int k = 0; k <= static_cast<int>( StyleE::MOUSTACHE ); ++k )
        {
            const float c = chance( static_cast<StyleE>( k ) );
            if ( v < c )
            {
                look.m_beard = static_cast<BeardE>( k + 1 );
                break;
            }
            v -= c;
        }
    }
    const float g = hashFloat( seed, 203 ), age = look.m_old ? 2.5f : look.m_child ? 0.4f : 1.0f;
    if ( g < chance( StyleE::GLASSES ) * age )
        look.m_glasses = GlassesE::GLASSES;
    else if ( !look.m_child && hashFloat( seed, 204 ) < chance( StyleE::SUNGLASSES ) && !ctx.m_rain && !ctx.m_winter )
        look.m_glasses = GlassesE::SUNGLASSES;
}

Look pickLook( const LookContext &ctx, uint64_t seed )
{
    const PeopleData &d = people();
    // The scopes from the most particular to the region of the world.
    const PeopleScope *scopes[ScopeCount];
    scopesOf( d, ctx, scopes );
    const uint64_t person = seed >> 3, variant = seed & 7;
    auto           roll = [&]( uint64_t k ) { return hashFloat( person * 0x9E3779B1ull + 17, k ); };

    Look look;
    look.m_female = roll( 1 ) < 0.5f;
    // The outfit: that of the kind wanted, else traditional dress by the share of the first scope that has any, else
    // the everyday clothes.
    int chosen = -1;
    for ( int attempt = 0; attempt < 2 && chosen < 0 && ctx.m_kind != KindE::ORDINARY; ++attempt )
    {
        for ( const PeopleScope *sc : scopes )
        {
            if ( !sc ) continue;
            auto fits = [&]( int i )
            {
                const Outfit &o = d.m_outfits[static_cast<size_t>( i )];
                return o.m_kind == ctx.m_kind && suits( o, look.m_female, ctx );
            };
            float total = 0.0f;
            for ( int i : sc->m_outfits )
                if ( fits( i ) ) total += d.m_outfits[static_cast<size_t>( i )].m_share;
            if ( total <= 0.0f ) continue;
            float u = roll( 4 ) * total;
            for ( int i : sc->m_outfits )
            {
                if ( !fits( i ) ) continue;
                chosen = i;
                u -= d.m_outfits[static_cast<size_t>( i )].m_share;
                if ( u < 0.0f ) break;
            }
            break;
        }
        if ( chosen < 0 ) look.m_female = !look.m_female;
    }
    if ( chosen < 0 ) look.m_female = roll( 1 ) < 0.5f;
    for ( int attempt = 0; attempt < 2 && chosen < 0; ++attempt )
    {
        for ( const PeopleScope *sc : scopes )
        {
            if ( !sc ) continue;
            float total = 0.0f;
            for ( int i : sc->m_outfits )
            {
                const Outfit &o = d.m_outfits[static_cast<size_t>( i )];
                if ( o.m_traditional && suits( o, look.m_female, ctx ) ) total += o.m_share;
            }
            if ( total <= 0.0f ) continue;
            float u = roll( 2 ) * 100.0f;
            for ( int i : sc->m_outfits )
            {
                const Outfit &o = d.m_outfits[static_cast<size_t>( i )];
                if ( !o.m_traditional || !suits( o, look.m_female, ctx ) ) continue;
                if ( u < o.m_share )
                {
                    chosen = i;
                    break;
                }
                u -= o.m_share;
            }
            break;
        }
        if ( chosen >= 0 ) break;
        for ( const PeopleScope *sc : scopes )
        {
            if ( !sc ) continue;
            float total = 0.0f;
            for ( int i : sc->m_outfits )
            {
                const Outfit &o = d.m_outfits[static_cast<size_t>( i )];
                if ( !o.m_traditional && o.m_kind == KindE::ORDINARY && suits( o, look.m_female, ctx ) ) total += o.m_share;
            }
            if ( total <= 0.0f ) continue;
            float u = roll( 3 ) * total;
            for ( int i : sc->m_outfits )
            {
                const Outfit &o = d.m_outfits[static_cast<size_t>( i )];
                if ( o.m_traditional || o.m_kind != KindE::ORDINARY || !suits( o, look.m_female, ctx ) ) continue;
                chosen = i;
                if ( u < o.m_share ) break;
                u -= o.m_share;
            }
            break;
        }
        // Nothing for this sex: the other one (a data file of only men's or only women's dress).
        if ( chosen < 0 ) look.m_female = !look.m_female;
    }
    look.m_outfit = chosen;
    Outfit fallback;
    fallback.m_top = TopE::TSHIRT;
    fallback.m_bottom = BottomE::TROUSERS;
    const Outfit &o = chosen >= 0 ? d.m_outfits[static_cast<size_t>( chosen )] : fallback;
    look.m_traditional = o.m_traditional;
    look.m_top = o.m_top;
    look.m_bottom = o.m_full == FullE::NONE && o.m_bottom == BottomE::NONE ? BottomE::TROUSERS : o.m_bottom;
    look.m_full = o.m_full;
    look.m_extras = o.m_extras;
    look.m_kind = o.m_kind;
    look.m_child = o.m_kind == KindE::SCHOOL;

    // What the variant decides: tones, colours, headwear and load.
    const uint64_t vh = hash64( static_cast<uint64_t>( chosen + 2 ) * 977 + variant * 31 + ( look.m_female ? 7 : 0 ) +
                                ( ctx.m_winter ? 4001 : 0 ) + ( ctx.m_rain ? 9001 : 0 ) + ( ctx.m_rural ? 1301 : 0 ) );
    auto           vroll = [&]( uint64_t k ) { return hashFloat( vh, k ); };
    const PeopleScope *skins = nullptr, *hairs = nullptr;
    for ( const PeopleScope *sc : scopes )
    {
        if ( sc && !skins && !sc->m_skin.empty() ) skins = sc;
        if ( sc && !hairs && !sc->m_hair.empty() ) hairs = sc;
    }
    look.m_skin = pickColor( skins ? skins->m_skin : std::vector<Color>(), vroll( 1 ), Color{ 214, 170, 140, 255 } );
    look.m_hair = pickColor( hairs ? hairs->m_hair : std::vector<Color>(), vroll( 2 ), Color{ 52, 38, 28, 255 } );
    // In a mixed land skin and hair are drawn apart: dark skin takes dark hair, not the fair of the same list.
    if ( luma( look.m_skin ) < 150.0f && luma( look.m_hair ) > 55.0f )
        look.m_hair = variant % 2 ? Color{ 30, 26, 24, 255 } : Color{ 42, 32, 24, 255 };
    look.m_old = vroll( 3 ) < 0.12f && ( o.m_kind == KindE::ORDINARY || o.m_kind == KindE::MONK || o.m_kind == KindE::FARMER );
    if ( look.m_old ) look.m_hair = pickColor( GreyHair, vroll( 15 ), Color{ 176, 176, 178, 255 } );
    look.m_topColor = pickColor( o.m_topColors, vroll( 4 ), Color{ 110, 120, 140, 255 } );
    look.m_bottomColor = pickColor( o.m_bottomColors, vroll( 5 ), Color{ 52, 60, 84, 255 } );
    look.m_accent = pickColor( o.m_accentColors, vroll( 6 ), scaleColor( look.m_topColor, 0.7f ) );
    look.m_headColor = pickColor( o.m_headColors, vroll( 7 ), scaleColor( look.m_topColor, 0.8f ) );
    look.m_shoe = vroll( 8 ) < 0.5f ? Color{ 36, 32, 30, 255 } : Color{ 84, 62, 44, 255 };
    look.m_longHair = look.m_female && vroll( 9 ) < 0.6f;
    {
        float u = vroll( 10 );
        for ( const HeadChance &h : o.m_heads )
        {
            if ( u < h.m_chance )
            {
                look.m_head = h.m_head;
                break;
            }
            u -= h.m_chance;
        }
    }
    {
        float u = vroll( 11 );
        const float boost = ctx.m_rural ? 2.0f : 1.0f;
        for ( const CarryChance &c : o.m_carries )
        {
            if ( u < c.m_chance * boost )
            {
                look.m_carry = c.m_carry;
                break;
            }
            u -= c.m_chance * boost;
        }
    }
    // The cold: sleeves, long legs, something on the head.
    if ( ctx.m_winter && !o.m_traditional )
    {
        if ( look.m_top == TopE::TSHIRT || look.m_top == TopE::SLEEVELESS ) look.m_top = TopE::JACKET;
        if ( look.m_bottom == BottomE::SHORTS ) look.m_bottom = BottomE::TROUSERS;
        if ( ( look.m_top == TopE::SHIRT || look.m_top == TopE::JACKET ) && vroll( 12 ) < 0.5f ) look.m_top = TopE::COAT;
        look.m_extras = static_cast<uint8_t>( look.m_extras | ExtraScarf );
        if ( look.m_head == HeadE::NONE && vroll( 13 ) < 0.7f ) look.m_head = furCapLand( ctx.m_country ) ? HeadE::USHANKA : HeadE::BEANIE;
    }
    if ( look.m_full == FullE::MONK ) look.m_head = HeadE::SHAVED;
    pickStyle( ctx, hash64( vh + 91 ), look );
    // Some of the old walk with a stick.
    if ( look.m_old && look.m_carry == CarryE::NONE && vroll( 14 ) < 0.35f ) look.m_carry = CarryE::STICK;
    // A load on the head leaves the hands free, an umbrella takes one.
    if ( ctx.m_rain && roll( 5 ) < 0.65f )
    {
        look.m_umbrella = true;
        if ( look.m_carry == CarryE::BASKET || look.m_carry == CarryE::BUNDLE || look.m_carry == CarryE::JAR ||
             look.m_carry == CarryE::STICK || look.m_carry == CarryE::SHOPPING || look.m_carry == CarryE::JERRYCAN )
            look.m_carry = CarryE::NONE;
    }
    // Against the sun: where the style lines say so.
    if ( ctx.m_sunny && !ctx.m_rain && !ctx.m_winter && look.m_carry == CarryE::NONE && !look.m_child &&
         hashFloat( person * 77 + 5, 6 ) < styleChance( ctx, look.m_female, StyleE::PARASOL ) )
        look.m_umbrella = true;

    look.m_key = hash64( static_cast<uint64_t>( look.m_top ) | static_cast<uint64_t>( look.m_bottom ) << 4 |
                         static_cast<uint64_t>( look.m_full ) << 8 | static_cast<uint64_t>( look.m_extras ) << 12 |
                         static_cast<uint64_t>( look.m_head ) << 20 | static_cast<uint64_t>( look.m_carry ) << 26 |
                         static_cast<uint64_t>( look.m_umbrella ) << 30 | static_cast<uint64_t>( look.m_female ) << 31 |
                         static_cast<uint64_t>( look.m_longHair ) << 32 | static_cast<uint64_t>( look.m_child ) << 33 |
                         static_cast<uint64_t>( look.m_style ) << 34 | static_cast<uint64_t>( look.m_beard ) << 38 |
                         static_cast<uint64_t>( look.m_glasses ) << 41 );
    for ( const Color &c : { look.m_skin, look.m_hair, look.m_topColor, look.m_bottomColor, look.m_accent,
                             look.m_headColor, look.m_shoe } )
        look.m_key = hash64( look.m_key ^ ( static_cast<uint64_t>( c.r ) << 16 | static_cast<uint64_t>( c.g ) << 8 | c.b ) );
    return look;
}

std::array<TrunkRing, 7> figureTrunk( bool female, float fat, bool old )
{
    const float shoulder = female ? 0.132f : 0.154f, hip = female ? 0.172f : 0.15f, depth = female ? 0.093f : 0.10f;
    const float waist = female ? 0.122f : 0.132f, chest = female ? 0.132f : 0.15f;
    return { { { 0.86f, hip * 0.88f, depth * 0.9f, 0 },
               { 0.95f, hip + fat, depth * 1.05f + fat, -0.005f },
               { 1.08f, waist + fat, depth * 0.88f + fat, 0 },
               { 1.26f, chest + fat, depth * ( female ? 1.14f : 1.05f ) + fat, female ? 0.01f : 0.004f },
               { 1.38f, shoulder + fat, depth * 0.92f + fat, old ? -0.012f : 0.0f },
               { 1.445f, shoulder * 0.70f + fat * 0.5f, depth * 0.70f + fat * 0.5f, old ? -0.006f : 0.0f },
               { 1.49f, 0.048f, 0.048f, 0 } } };
}

void buildFigure( const Look &L, MeshBuilder &m, FigureDetailE detail )
{
    const bool  f = L.m_female;
    const int   lvl = static_cast<int>( detail );   // 0 up close, 1 baked into the world, 2 from afar
    // Half widths: of the torso at the shoulder, the hip and the depth; men broad above, women at the hip.
    const float shoulder = f ? 0.132f : 0.154f, hip = f ? 0.172f : 0.15f, depth = f ? 0.093f : 0.10f;
    const float waist = f ? 0.122f : 0.132f;
    constexpr float HipY = 0.90f, KneeY = 0.43f, ShoulderY = 1.41f, ElbowY = 1.12f, TopY = 1.49f;
    const Color skin = L.m_skin, skinDark = scaleColor( L.m_skin, 0.86f );
    const Color top = L.m_topColor, bot = L.m_bottomColor, acc = L.m_accent, white = { 232, 230, 222, 255 };
    auto        V = []( float x, float y, float z ) { return Vector3{ x, y, z }; };
    // A level ring of a round shape: height, half width, half depth, how far forward its middle lies.
    struct Ring
    {
        float m_y, m_rx, m_rz, m_z;
        float m_x = 0.0f;   ///< and how far to the side
    };
    // A round shape through such rings, coarser the farther it is seen from; square < 1 flattens its front and flanks.
    auto lathe = [&]( std::vector<Ring> rs, float x, Color c, int sides, bool caps = true, float square = 1.0f, bool all = false )
    {
        const int n = lvl == 0 ? sides : lvl == 1 ? std::max( 4, ( sides + 1 ) / 2 ) : std::max( 3, sides / 3 );
        if ( lvl > 0 && rs.size() > 3 && !all )
        {
            std::vector<Ring> fewer{ rs.front() };
            if ( lvl == 1 )
                for ( size_t i = 2; i + 1 < rs.size(); i += 2 ) fewer.push_back( rs[i] );
            else
                fewer.push_back( rs[rs.size() / 2] );
            fewer.push_back( rs.back() );
            rs = std::move( fewer );
        }
        std::vector<std::vector<Vector3>> rings;
        for ( const Ring &r : rs )
        {
            std::vector<Vector3> ring;
            for ( int i = 0; i < n; ++i )
            {
                const float a = Tau * ( static_cast<float>( i ) + 0.5f ) / static_cast<float>( n );
                const float cs = std::cos( a ), sn = std::sin( a );
                ring.push_back( V( x + r.m_x + r.m_rx * std::copysign( std::pow( std::abs( cs ), square ), cs ), r.m_y,
                                   r.m_z + r.m_rz * std::copysign( std::pow( std::abs( sn ), square ), sn ) ) );
            }
            rings.push_back( std::move( ring ) );
        }
        m.loft( rings, c, {}, 62.0f, caps );
    };
    // A ball, an ellipsoid, a box with round edges, a rod: each as fine as the distance asks.
    auto ball = [&]( float x, float y, float z, float rx, float ry, float rz, Color c )
    { m.ball( V( x, y, z ), V( rx, ry, rz ), c, lvl == 0 ? 1 : 0 ); };
    auto box = [&]( float x, float y, float z, float hx, float hy, float hz, Color c )
    {
        if ( lvl == 0 )
            m.roundBox( V( x, y, z ), V( hx, hy, hz ), std::min( { hx, hy, hz } ) * 0.8f, c );
        else
            m.box( V( x, y, z ), V( hx, hy, hz ), c );
    };
    auto rod = [&]( Vector3 a, Vector3 b, float ra, float rb, Color c )
    { m.limb( a, b, ra, rb, lvl == 0 ? 8 : lvl == 1 ? 4 : 3, c, {}, lvl == 0 ? 1 : 0 ); };
    // A flat piece of cloth or a mark between four points.
    auto cloth = [&]( Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color col ) { m.quad( a, b, c, d, col ); };

    // What the garments cover: the hem of the skirt-like lower garment, how far it flares, the sleeves.
    float hem = 0.0f, hemR = 0.0f;
    Color lower = bot, upper = top, sleeveColor = top;
    int   sleeve = 2;   // 0 bare, 1 short, 2 long, 3 wide
    bool  longHem = false;
    switch ( L.m_full )
    {
    case FullE::ROBE: hem = 0.06f, hemR = 0.27f, lower = top; break;
    case FullE::WIDEROBE: hem = 0.06f, hemR = 0.32f, lower = top, sleeve = 3; break;
    case FullE::KIMONO: hem = 0.05f, hemR = 0.21f, lower = top, sleeve = 3; break;
    case FullE::MONK: hem = 0.10f, hemR = 0.26f, lower = top, sleeve = 0; break;
    case FullE::DRESS: hem = 0.48f, hemR = 0.30f, lower = top, sleeve = 1; break;
    case FullE::LONGDRESS: hem = 0.10f, hemR = 0.33f, lower = top, sleeve = 1; break;
    case FullE::HANBOK: hem = 0.06f, hemR = 0.37f, lower = bot; break;
    case FullE::DIRNDL: hem = 0.36f, hemR = 0.30f, lower = bot, sleeve = 1, sleeveColor = white; break;
    case FullE::SARI: hem = 0.06f, hemR = 0.21f, lower = bot, sleeve = 1; break;
    case FullE::SHUKA: hem = 0.42f, hemR = 0.27f, lower = top, sleeve = 0; break;
    case FullE::NONE:
        switch ( L.m_top )
        {
        case TopE::TSHIRT: sleeve = 1; break;
        case TopE::SLEEVELESS: sleeve = 0; break;
        case TopE::PONCHO: sleeve = 0; break;
        default: break;
        }
        switch ( L.m_bottom )
        {
        case BottomE::SKIRT: hem = 0.52f, hemR = 0.27f; break;
        case BottomE::MIDISKIRT: hem = 0.34f, hemR = 0.28f; break;
        case BottomE::LONGSKIRT: hem = 0.08f, hemR = 0.32f; break;
        case BottomE::WRAP: hem = 0.07f, hemR = 0.19f; break;
        case BottomE::KILT: hem = 0.50f, hemR = 0.24f; break;
        default: break;
        }
        break;
    }
    longHem = hem > 0.0f && hem < 0.25f;

    // The legs: thigh, knee, calf and ankle, coloured by what covers them, round shoes, swinging about the hip.
    Color legUp = skin, legLow = skin;
    if ( longHem )
        legUp = legLow = lower;
    else if ( hem > 0.0f && L.m_bottom == BottomE::KILT && L.m_full == FullE::NONE )
        legLow = scaleColor( acc, 0.85f );
    else if ( hem > 0.0f )
        legUp = legLow = skin;
    else if ( L.m_bottom == BottomE::SHORTS )
        legUp = bot, legLow = skin;
    else
        legUp = legLow = bot;
    const float loose = legLow.r == bot.r && legLow.g == bot.g && legLow.b == bot.b ? 0.008f : 0.0f;
    for ( int side = 0; side < 2; ++side )
    {
        const float  sx = side == 0 ? -1.0f : 1.0f, x = sx * 0.083f;
        const size_t first = m.vertexCount();
        if ( lvl == 2 )
        {
            rod( V( x, HipY, 0 ), V( x, KneeY, 0 ), 0.088f, 0.063f, legUp );
            rod( V( x, KneeY, 0 ), V( x, 0.02f, 0.01f ), 0.063f, 0.054f, legLow );
        }
        else
        {
            if ( lvl == 0 )
            {
                lathe( { { KneeY, 0.051f + loose, 0.054f + loose, 0.0f },
                         { 0.56f, 0.057f + loose, 0.062f + loose, 0.0f },
                         { 0.74f, 0.069f, 0.076f, -0.003f },
                         { HipY + 0.02f, 0.077f, 0.083f, -0.005f } },
                       x, legUp, 8 );
                lathe( { { 0.075f, 0.037f + loose, 0.04f + loose, 0.0f },
                         { 0.2f, 0.043f + loose, 0.046f + loose, -0.004f },
                         { 0.32f, 0.056f + loose, 0.062f + loose, -0.01f },
                         { KneeY, 0.051f + loose, 0.054f + loose, 0.0f } },
                       x, legLow, 8 );
                m.roundBox( V( x, 0.042f, 0.032f ), V( 0.052f, 0.042f, 0.112f ), 0.036f, L.m_shoe );
            }
            else
            {
                lathe( { { KneeY, 0.052f, 0.056f, 0.0f }, { HipY + 0.02f, 0.077f, 0.083f, 0.0f } }, x, legUp, 7, false );
                lathe( { { 0.07f, 0.042f, 0.046f, 0.0f }, { KneeY, 0.052f, 0.056f, 0.0f } }, x, legLow, 7, false );
                box( x, 0.042f, 0.032f, 0.05f, 0.042f, 0.11f, L.m_shoe );
            }
        }
        m.tagLimb( first, longHem ? 4 + side : side, HipY );
    }

    // The torso, its outline at a height: half width and half depth.
    const bool  wideTop = L.m_top == TopE::JACKET || L.m_top == TopE::COAT || L.m_extras & ExtraVest;
    const float fat = wideTop ? 0.016f : 0.0f;
    Ring        trunk[7];
    for ( size_t i = 0; const TrunkRing &r : figureTrunk( f, fat, L.m_old ) ) trunk[i++] = { r.m_y, r.m_rx, r.m_rz, r.m_z };
    auto trunkAt = [&]( float y )
    {
        int i = 0;
        while ( i < 5 && y > trunk[i + 1].m_y ) ++i;
        const float t = clampf( ( y - trunk[i].m_y ) / ( trunk[i + 1].m_y - trunk[i].m_y ), 0.0f, 1.0f );
        return Ring{ y, lerpf( trunk[i].m_rx, trunk[i + 1].m_rx, t ), lerpf( trunk[i].m_rz, trunk[i + 1].m_rz, t ),
                     lerpf( trunk[i].m_z, trunk[i + 1].m_z, t ) };
    };
    // A piece of the torso between two heights, standing off it by grow.
    auto torso = [&]( float y0, float y1, Color c, float grow )
    {
        std::vector<Ring> rs{ trunkAt( y0 ) };
        for ( const Ring &r : trunk )
            if ( r.m_y > y0 + 0.02f && r.m_y < y1 - 0.02f ) rs.push_back( r );
        rs.push_back( trunkAt( y1 ) );
        for ( Ring &r : rs ) r.m_rx += grow, r.m_rz += grow;
        lathe( rs, 0.0f, c, 12, true, 0.86f );
    };
    // The front (+1) or back (-1) of the torso at a height.
    auto face = [&]( float y, float way, float lift )
    {
        const Ring r = trunkAt( y );
        return r.m_z + way * ( r.m_rz * ( lvl == 0 ? 1.0f : 0.95f ) + lift );
    };
    // A skirt, a robe or a coat's tails: from a hem up to a waist, flaring downward.
    auto skirtR = [&]( float y, float y0, float r0, float y1, float r1 )
    {
        const float t = clampf( ( y - y0 ) / std::max( 0.01f, y1 - y0 ), 0.0f, 1.0f );
        return lerpf( r0, r1, t ) - ( r0 - r1 ) * 0.22f * std::sin( PI * t );
    };
    auto skirt = [&]( float y0, float r0, float y1, float r1, Color c )
    {
        // Rings at the knee and the hips too: there the cloth bends when its wearer sits (Life.cpp, poseVertex).
        std::vector<float> at{ y0, y1 };
        for ( float y : { 0.24f, KneeY, 0.66f, HipY - 0.1f } )
            if ( y > y0 + 0.04f && y < y1 - 0.04f ) at.push_back( y );
        std::sort( at.begin(), at.end() );
        std::vector<Ring> rs;
        for ( float y : at )
        {
            const float t = clampf( ( y - y0 ) / std::max( 0.01f, y1 - y0 ), 0.0f, 1.0f ), r = skirtR( y, y0, r0, y1, r1 );
            rs.push_back( { y, r, r * lerpf( 0.88f, 0.72f, t ), 0.0f } );
        }
        lathe( rs, 0.0f, c, 14, false, 1.0f, lvl < 2 );
    };
    // A band of cloth round (part of) a skirt's front: an apron, a sash, a stripe. Angles from straight ahead.
    auto wrapBand = [&]( float y0, float r0, float y1, float r1, float zk, float from, float to, Color c )
    {
        const int n = lvl == 0 ? std::max( 3, static_cast<int>( ( to - from ) * 2.5f ) ) : lvl == 1 ? 3 : 1;
        auto      p = [&]( int i, float y, float r )
        {
            const float a = lerpf( from, to, static_cast<float>( i ) / static_cast<float>( n ) );
            return V( std::sin( a ) * r, y, std::cos( a ) * r * zk );
        };
        const size_t first = m.vertexCount();
        for ( int i = 0; i < n; ++i ) cloth( p( i, y0, r0 ), p( i + 1, y0, r0 ), p( i + 1, y1, r1 ), p( i, y1, r1 ), c );
        m.smoothNormals( first, 50.0f );
    };

    const bool trousers = L.m_full == FullE::NONE && ( L.m_bottom == BottomE::TROUSERS || L.m_bottom == BottomE::SHORTS ) &&
                          L.m_top != TopE::COAT && L.m_top != TopE::TUNIC;
    const size_t body = m.vertexCount();
    if ( L.m_full == FullE::HANBOK )
    {
        torso( 1.10f, TopY, upper, 0.0f );
        skirt( hem, hemR, 1.20f, 0.13f, lower );
        cloth( V( -0.028f, 1.06f, depth + 0.045f ), V( 0.028f, 1.06f, depth + 0.045f ), V( 0.018f, 1.30f, face( 1.30f, 1, 0.008f ) ),
               V( -0.018f, 1.30f, face( 1.30f, 1, 0.008f ) ), acc );
    }
    else if ( L.m_full == FullE::DIRNDL )
    {
        torso( HipY - 0.04f, TopY, white, -0.004f );
        torso( 0.98f, 1.30f, upper, 0.006f );
        skirt( hem, hemR, 1.0f, waist + 0.012f, lower );
        // The apron, down the front of the skirt.
        wrapBand( 0.40f, skirtR( 0.40f, hem, hemR, 1.0f, waist ) + 0.012f, 0.68f, skirtR( 0.68f, hem, hemR, 1.0f, waist ) + 0.012f,
                  0.86f, -0.85f, 0.85f, acc );
        wrapBand( 0.68f, skirtR( 0.68f, hem, hemR, 1.0f, waist ) + 0.012f, 1.0f, waist + 0.026f, 0.8f, -0.85f, 0.85f, acc );
    }
    else if ( L.m_full == FullE::SARI )
    {
        // The blouse is short: the middle shows between it and the wrap.
        torso( HipY - 0.04f, 1.07f, lower, 0.004f );
        torso( 1.07f, 1.30f, skin, -0.006f );
        torso( 1.30f, TopY, upper, 0.0f );
    }
    else if ( trousers && lvl < 2 )
    {
        torso( HipY - 0.04f, 1.0f, bot, -0.003f );
        torso( 1.0f, TopY, upper, 0.0f );
        if ( lvl == 0 ) torso( 0.985f, 1.015f, scaleColor( bot, 0.6f ), 0.004f );   // the belt
    }
    else
        torso( HipY - 0.04f, TopY, upper, 0.0f );
    m.smoothNormals( body, 55.0f );
    if ( hem > 0.0f && L.m_full != FullE::HANBOK && L.m_full != FullE::DIRNDL )
    {
        const float cut = L.m_full == FullE::SHUKA ? 1.34f : 1.0f;
        skirt( hem, hemR, cut, L.m_full == FullE::SHUKA ? shoulder : hip + 0.008f, lower );
    }
    // A coat or a tunic over trousers hangs to the knee or the thigh.
    if ( L.m_full == FullE::NONE && ( L.m_top == TopE::COAT || L.m_top == TopE::TUNIC ) &&
         ( L.m_bottom == BottomE::TROUSERS || L.m_bottom == BottomE::SHORTS || L.m_bottom == BottomE::WRAP ) )
    {
        const float h = L.m_top == TopE::COAT ? 0.50f : 0.62f;
        skirt( h, L.m_top == TopE::COAT ? 0.23f : 0.2f, 1.02f, waist + fat + 0.006f, top );
    }
    if ( L.m_full == FullE::NONE && L.m_top == TopE::PONCHO )
    {
        lathe( { { 0.74f, 0.37f, 0.27f, 0 }, { 0.98f, 0.31f, 0.21f, 0 }, { 1.26f, 0.25f, 0.16f, 0 }, { 1.42f, 0.18f, 0.12f, 0 },
                 { 1.48f, 0.065f, 0.06f, 0 } },
               0.0f, top, 16, false );
        // A band of the other colour round its hem.
        lathe( { { 0.75f, 0.375f, 0.275f, 0 }, { 0.82f, 0.36f, 0.258f, 0 } }, 0.0f, acc, 16, false );
    }
    if ( L.m_bottom == BottomE::KILT && L.m_full == FullE::NONE )
    {
        if ( lvl < 2 )
            for ( float h : { 0.58f, 0.68f, 0.78f } )
                wrapBand( h, skirtR( h, hem, hemR, 1.0f, hip ) + 0.006f, h + 0.03f, skirtR( h + 0.03f, hem, hemR, 1.0f, hip ) + 0.006f,
                          0.84f, -PI, PI, scaleColor( acc, 0.7f ) );
        box( 0, 0.75f, hemR * 0.82f, 0.05f, 0.07f, 0.022f, Color{ 60, 50, 40, 255 } );   // the sporran
    }
    if ( L.m_bottom == BottomE::WRAP && L.m_full == FullE::NONE ) ball( 0.05f, 0.99f, depth + 0.028f, 0.05f, 0.04f, 0.028f, scaleColor( bot, 0.8f ) );   // the knot
    if ( L.m_full == FullE::KIMONO || ( L.m_extras & ExtraSash ) )
    {
        const float h = L.m_full == FullE::KIMONO ? 0.2f : 0.07f;
        torso( 0.97f, 0.97f + h, acc, 0.028f );
        if ( L.m_full == FullE::KIMONO ) box( 0, 1.07f, -depth - 0.065f, 0.11f, 0.095f, 0.038f, acc );   // the bow
    }
    if ( L.m_extras & ExtraApron )
    {
        const float z = hem > 0.0f ? skirtR( 0.7f, hem, hemR, 1.0f, hip ) * 0.82f : depth + 0.05f;
        wrapBand( 0.38f, z / 0.82f + 0.025f, 0.98f, hip + 0.02f, 0.82f, -0.8f, 0.8f, acc );
    }
    if ( L.m_extras & ExtraBraces && lvl < 2 )
        for ( float sx : { -1.0f, 1.0f } )
            for ( float way : { -1.0f, 1.0f } )
                for ( float y = 0.98f; y < 1.4f; y += 0.14f )
                    cloth( V( sx * 0.058f, y, face( y, way, 0.007f ) ), V( sx * 0.092f, y, face( y, way, 0.007f ) ),
                           V( sx * 0.092f, y + 0.14f, face( y + 0.14f, way, 0.007f ) ),
                           V( sx * 0.058f, y + 0.14f, face( y + 0.14f, way, 0.007f ) ), acc );
    if ( L.m_extras & ExtraVest )
    {
        // Open down the front: the shirt shows between its halves.
        torso( 1.0f, 1.42f, acc, 0.016f );
        cloth( V( -0.028f, 1.0f, face( 1.0f, 1, 0.022f ) ), V( 0.028f, 1.0f, face( 1.0f, 1, 0.022f ) ),
               V( 0.045f, 1.26f, face( 1.26f, 1, 0.024f ) ), V( -0.045f, 1.26f, face( 1.26f, 1, 0.024f ) ), upper );
        cloth( V( -0.045f, 1.26f, face( 1.26f, 1, 0.024f ) ), V( 0.045f, 1.26f, face( 1.26f, 1, 0.024f ) ),
               V( 0.06f, 1.42f, face( 1.42f, 1, 0.022f ) ), V( -0.06f, 1.42f, face( 1.42f, 1, 0.022f ) ), upper );
    }
    if ( L.m_extras & ExtraShawl )
        lathe( { { 1.22f, shoulder + 0.11f, depth + 0.075f, 0 }, { 1.37f, shoulder + 0.098f, depth + 0.06f, 0 },
                 { 1.49f, 0.075f, 0.07f, 0 } },
               0.0f, acc, 14, false );
    if ( L.m_extras & ExtraScarf )
    {
        lathe( { { 1.43f, 0.07f, 0.07f, 0 }, { 1.47f, 0.088f, 0.085f, 0 }, { 1.52f, 0.062f, 0.062f, 0 } }, 0.0f, acc, 10, false );
        box( 0.04f, 1.33f, face( 1.33f, 1, 0.022f ), 0.032f, 0.1f, 0.012f, acc );
    }
    // A cloth from one shoulder across the chest to the other hip.
    auto drape = [&]( Color c, float wide, float low, float lift )
    {
        const int    n = lvl == 0 ? 6 : lvl == 1 ? 2 : 1;
        const size_t first = m.vertexCount();
        for ( float way : { -1.0f, 1.0f } )
            for ( int i = 0; i < n; ++i )
            {
                auto p = [&]( int k, float e )
                {
                    const float t = static_cast<float>( k ) / static_cast<float>( n );
                    const float y = lerpf( TopY - 0.015f, low, t ), x = lerpf( -0.11f, 0.08f, t ) + e * wide;
                    return V( x, y, face( y, way, lift ) );
                };
                cloth( p( i, -0.5f ), p( i, 0.5f ), p( i + 1, 0.5f ), p( i + 1, -0.5f ), c );
            }
        m.smoothNormals( first, 50.0f );
    };
    if ( L.m_full == FullE::SARI ) drape( bot, 0.1f, 1.0f, 0.014f );   // the end of the cloth over the left shoulder
    if ( L.m_full == FullE::SHUKA )
    {
        // A second cloth knotted on one shoulder, a bead collar, stripes.
        ball( 0.13f, 1.43f, 0.0f, 0.07f, 0.05f, 0.075f, acc );
        lathe( { { 1.42f, 0.135f, 0.11f, 0 }, { 1.465f, 0.085f, 0.075f, 0 } }, 0.0f, Color{ 200, 80, 60, 255 }, 12, false );
        for ( float h : { 0.55f, 0.88f, 1.2f } )
            wrapBand( h, skirtR( h, hem, hemR, 1.34f, shoulder ) + 0.006f, h + 0.03f, skirtR( h + 0.03f, hem, hemR, 1.34f, shoulder ) + 0.006f,
                      0.8f, -PI, PI, acc );
    }
    if ( L.m_full == FullE::MONK ) drape( scaleColor( top, 0.88f ), 0.12f, 1.02f, 0.014f );   // the cloth over the left shoulder
    // The collar or the neckline's trim.
    Color collar{ 0, 0, 0, 0 };
    if ( L.m_full == FullE::KIMONO ) collar = white;
    if ( L.m_full == FullE::WIDEROBE || L.m_full == FullE::ROBE ) collar = acc;
    if ( L.m_full == FullE::DIRNDL || L.m_top == TopE::TUNIC || L.m_full == FullE::HANBOK ) collar = scaleColor( acc, 0.9f );
    if ( L.m_full == FullE::NONE && ( L.m_top == TopE::SHIRT || L.m_top == TopE::JACKET || L.m_top == TopE::COAT ) && lvl == 0 )
        collar = L.m_top == TopE::SHIRT ? scaleColor( top, 1.15f ) : white;
    if ( collar.a && lvl < 2 )
        for ( float sx : { -1.0f, 1.0f } )
            cloth( V( sx * 0.004f, 1.33f, face( 1.33f, 1, 0.009f ) ), V( sx * 0.03f, 1.36f, face( 1.36f, 1, 0.009f ) ),
                   V( sx * 0.058f, 1.455f, face( 1.455f, 1, 0.012f ) ), V( sx * 0.02f, 1.455f, face( 1.455f, 1, 0.012f ) ), collar );

    // The arms: shoulder, upper arm, elbow, forearm and a hand with its thumb, swinging about the shoulder; the hand
    // that holds something does not swing.
    const bool holds = L.m_umbrella || L.m_carry == CarryE::SHOPPING || L.m_carry == CarryE::JERRYCAN ||
                       L.m_carry == CarryE::STICK || L.m_carry == CarryE::TOOL || L.m_carry == CarryE::DOG;
    const bool both = L.m_carry == CarryE::PRAM;   // both hands on its handle
    auto hand = [&]( float x, float y, float z, float sx )
    {
        if ( lvl == 0 )
            m.ball( V( x, y, z ), V( 0.032f, 0.062f, 0.044f ), skin, 0 );
        else
            m.box( V( x, y, z ), V( 0.028f, 0.056f, 0.038f ), skin );   // from afar a block does
        if ( lvl == 0 )
            m.limb( V( x - sx * 0.01f, y + 0.022f, z + 0.026f ), V( x - sx * 0.018f, y - 0.024f, z + 0.052f ), 0.015f, 0.011f, 5,
                    skin );
    };
    // The arm's axis at the shoulder: inside the torso's edge, the deltoid rounding out over it (all over about 0.42 m
    // a man, 0.37 m a woman). Below it hangs close, clear of the hips, the forearm a little forward.
    const float thick = ( f ? 0.88f : 1.0f ) + ( wideTop ? 0.1f : 0.0f );
    const float armX = f ? 0.142f : 0.163f, clear = f ? 0.016f : 0.0f;
    const float handX = armX + 0.040f + clear, handZ = 0.064f;
    for ( int side = 0; side < 2; ++side )
    {
        const float  sx = side == 0 ? -1.0f : 1.0f, x = sx * armX;
        const size_t first = m.vertexCount();
        const bool   bent = both || ( side == 1 && ( L.m_umbrella || L.m_carry == CarryE::STICK || L.m_carry == CarryE::TOOL ) );
        const Color  cover = sleeve == 0 ? skin : sleeveColor;
        const float  up = sleeve == 0 ? 0.0f : 0.005f;
        // A ring of the arm: its height, how far out of the shoulder's axis, its radius, how far forward.
        auto at = [&]( float y, float out, float r, float z ) { return Ring{ y, r * thick, r * 1.06f * thick, z, sx * out }; };
        // The deltoid, from inside the torso out and down.
        const Ring deltoid[3] = { at( 1.455f, -0.048f, 0.010f, 0 ), at( 1.437f, -0.022f, 0.034f + up, 0 ),
                                  at( 1.398f, -0.002f, 0.047f + up, 0 ) };
        const Ring elbow = at( ElbowY, 0.018f + clear * 0.5f, 0.031f + up, 0 );
        if ( bent )
        {
            // Out in front, the hand at the height of the chest.
            const Vector3 to = V( x + sx * 0.03f, 1.08f, 0.2f ), joint = V( x + sx * 0.024f, 1.13f, 0.0f );
            if ( lvl < 2 ) lathe( { at( 1.30f, 0.006f, 0.040f + up, 0 ), deltoid[2], deltoid[1], deltoid[0] }, x, cover, 7, false );
            rod( V( x, 1.38f, 0.0f ), joint, 0.043f * thick, 0.034f * thick, cover );
            rod( joint, to, 0.034f * thick, 0.026f, sleeve == 1 ? skin : cover );
            hand( to.x, to.y, to.z, sx );
        }
        else if ( sleeve == 3 )
        {
            // Wide hanging sleeves.
            lathe( { { 0.80f, 0.045f, 0.095f, handZ, sx * 0.04f }, { 0.98f, 0.052f, 0.088f, 0.03f, sx * 0.03f },
                     { ElbowY, 0.048f, 0.068f, 0, sx * 0.018f }, { 1.30f, 0.048f, 0.056f, 0, sx * 0.004f }, deltoid[2], deltoid[1],
                     deltoid[0] },
                   x, sleeveColor, 8, false );
            hand( sx * handX, 0.775f, handZ, sx );
        }
        else if ( lvl == 2 )
        {
            const Vector3 joint = V( x - sx * 0.008f, ElbowY, 0 );
            rod( V( x - sx * 0.04f, 1.42f, 0 ), joint, 0.062f * thick, 0.044f * thick, cover );
            rod( joint, V( x + sx * 0.004f, 0.8f, handZ ), 0.044f * thick, 0.036f, sleeve == 2 ? sleeveColor : skin );
        }
        else
        {
            const float wrist = sleeve == 2 ? 0.029f : 0.022f;
            const Ring  fore[3] = { at( 0.83f, 0.038f + clear, wrist / thick, handZ - 0.006f ),
                                     at( 0.98f, 0.030f + clear, 0.033f, 0.030f ), at( 1.05f, 0.024f + clear * 0.7f, 0.038f, 0.015f ) };
            if ( sleeve == 1 )
            {
                // A short sleeve: it ends a hand above the elbow, standing off the arm.
                const Ring cuff = at( 1.25f, 0.009f, 0.047f, 0 ), under = at( 1.25f, 0.009f, 0.036f, 0 );
                lathe( { cuff, at( 1.32f, 0.004f, 0.049f, 0 ), deltoid[2], deltoid[1], deltoid[0] }, x, cover, 7, false );
                lathe( { fore[0], fore[1], fore[2], elbow, under }, x, skin, 7, false );
            }
            else
            {
                lathe( { elbow, at( 1.22f, 0.010f, 0.039f + up, 0 ), at( 1.32f, 0.003f, 0.045f + up, 0 ), deltoid[2], deltoid[1],
                         deltoid[0] },
                       x, cover, 7, false );
                Ring low[4] = { fore[0], fore[1], fore[2], elbow };
                if ( sleeve == 2 )
                    for ( int i = 1; i < 3; ++i ) low[i].m_rx += up, low[i].m_rz += up;
                lathe( { low[0], low[1], low[2], low[3] }, x, sleeve == 2 ? sleeveColor : skin, 7, false );
            }
            hand( sx * handX, 0.80f, handZ, sx );
        }
        if ( bent && sleeve == 3 ) hand( sx * handX, 0.775f, handZ, sx );
        if ( !both && ( !( side == 1 && holds ) || bent ) ) m.tagLimb( first, side == 0 ? 2 : 3, ShoulderY );
    }

    // The head: neck, a face with its jaw, nose, ears and eyes, hair with a hairline, headwear.
    const float jaw = f ? 0.92f : 1.0f;
    const Ring  head[7] = { { 1.528f, 0.040f * jaw, 0.048f, 0.030f }, { 1.552f, 0.071f * jaw, 0.078f, 0.014f },
                            { 1.595f, 0.086f * jaw, 0.092f, 0.006f }, { 1.645f, 0.094f, 0.101f, 0.0f },
                            { 1.695f, 0.091f, 0.101f, -0.004f },      { 1.735f, 0.072f, 0.082f, -0.008f },
                            { 1.755f, 0.03f, 0.036f, -0.01f } };
    rod( V( 0, 1.44f, -0.004f ), V( 0, 1.555f, 0.0f ), f ? 0.038f : 0.047f, f ? 0.036f : 0.044f, skin );
    // All from here to the hat is built at one size, then made larger about the neck: a child's head is larger still,
    // an old head is carried forward.
    const size_t  headFirst = m.vertexCount();
    const float   headK = L.m_child ? 1.24f : 1.06f;
    const Vector3 neck = V( 0, 1.53f, 0 ), stoop = V( 0, L.m_old ? -0.012f : 0.0f, L.m_old ? 0.022f : 0.0f );
    if ( lvl == 0 )
    {
        const size_t  nose = m.vertexCount();
        const Vector3 bridge = V( 0, 1.652f, 0.098f ), tip = V( 0, 1.605f, 0.124f ), under = V( 0, 1.593f, 0.097f );
        for ( float sx : { -1.0f, 1.0f } )
        {
            const Vector3 wing = V( sx * 0.018f, 1.6f, 0.095f );
            m.tri( bridge, wing, tip, skin );
            m.tri( tip, wing, under, skinDark );
        }
        m.smoothNormals( nose, 40.0f );
        const Color eye = { 38, 28, 24, 255 }, brow = scaleColor( L.m_hair, 0.6f ), lips = scaleColor( skin, 0.68f );
        for ( float sx : { -1.0f, 1.0f } )
        {
            m.quad( V( sx * 0.022f, 1.638f, 0.1025f ), V( sx * 0.047f, 1.638f, 0.097f ), V( sx * 0.047f, 1.659f, 0.097f ),
                    V( sx * 0.022f, 1.659f, 0.1025f ), eye );
            m.quad( V( sx * 0.016f, 1.668f, 0.1035f ), V( sx * 0.052f, 1.670f, 0.095f ), V( sx * 0.052f, 1.677f, 0.095f ),
                    V( sx * 0.016f, 1.677f, 0.1035f ), brow );
            // The mouth, its corners a little up.
            m.quad( V( 0, 1.563f, 0.0945f ), V( sx * 0.027f, 1.573f, 0.089f ), V( sx * 0.027f, 1.579f, 0.089f ), V( 0, 1.571f, 0.096f ),
                    lips );
        }
    }
    else if ( lvl == 1 )
        for ( float sx : { -1.0f, 1.0f } )
            m.quad( V( sx * 0.028f, 1.637f, 0.100f ), V( sx * 0.042f, 1.637f, 0.095f ), V( sx * 0.042f, 1.660f, 0.095f ),
                    V( sx * 0.028f, 1.660f, 0.100f ), Color{ 38, 28, 24, 255 } );
    // A cap over the head (hair, a scarf, a woollen hat): from the crown down to a line that is high over the face,
    // lower at the ears and lowest at the nape, standing off the head by grow.
    // Where the head is covered, by hair or by what is worn: the skull is built last, and there in that colour, so
    // that none of its skin can come through.
    struct Cover
    {
        float m_front, m_flank, m_back, m_part;   ///< the line down to which it covers
        Color m_color;                            ///< its colour
    };
    std::vector<Cover> covers;
    // The height of a cover's line at an angle from straight ahead.
    auto lineAt = []( const Cover &k, float a )
    {
        const float ahead = std::cos( a );
        return ahead > 0.0f ? lerpf( k.m_flank, k.m_front + k.m_part * std::sin( a ), std::pow( ahead, 0.6f ) )
                            : lerpf( k.m_flank, k.m_back, -ahead );
    };
    auto shell = [&]( float front, float flank, float back, float grow, Color c, float lift = 0.0f, float part = 0.0f )
    {
        covers.push_back( { front, flank, back, part, c } );
        const int    around = lvl == 0 ? 14 : lvl == 1 ? 9 : 5, down = lvl == 0 ? 4 : lvl == 1 ? 3 : 1;
        const size_t first = m.vertexCount();
        auto         at = [&]( int i, int j )
        {
            const float a = Tau * static_cast<float>( i % around ) / static_cast<float>( around );   // 0 ahead
            // A parting: the hairline lies higher on one side of the forehead than on the other.
            const float low = lineAt( { front, flank, back, part, c }, a );
            const float crown = 1.758f + grow + lift;
            const float t = static_cast<float>( j ) / static_cast<float>( down );
            const float y = lerpf( crown, low, std::pow( t, 1.3f ) );   // closer rings at the top: a round crown
            int         k = 0;
            while ( k < 5 && y > head[k + 1].m_y ) ++k;
            const float u = clampf( ( y - head[k].m_y ) / ( head[k + 1].m_y - head[k].m_y ), 0.0f, 1.0f );
            // Below the ears it keeps its width and hangs free.
            const float free = y < 1.62f ? 1.0f : 0.0f;
            float       rx = lerpf( head[k].m_rx, head[k + 1].m_rx, u ), rz = lerpf( head[k].m_rz, head[k + 1].m_rz, u );
            rx = std::max( rx, free * 0.092f ) + grow, rz = std::max( rz, free * 0.095f ) + grow;
            const float z = lerpf( head[k].m_z, head[k + 1].m_z, u ) * ( 1.0f - free );
            if ( j == 0 ) return V( 0.0f, crown, -0.01f );
            return V( std::sin( a ) * rx, y, z + std::cos( a ) * rz );
        };
        for ( int i = 0; i < around; ++i )
        {
            m.tri( at( i, 0 ), at( i + 1, 1 ), at( i, 1 ), c );   // the crown is one point
            for ( int j = 1; j < down; ++j ) m.quad( at( i, j ), at( i + 1, j ), at( i + 1, j + 1 ), at( i, j + 1 ), c );
        }
        m.smoothNormals( first, 60.0f );
    };
    const HeadE hd = L.m_head;
    const bool  covered = hd == HeadE::HEADSCARF || hd == HeadE::TURBAN || hd == HeadE::KEFFIYEH ||
                         hd == HeadE::USHANKA || hd == HeadE::CHULLO || hd == HeadE::SHAVED || hd == HeadE::KUFI;
    // The head's outline at a height, and a band of hair round a part of it (angles from straight ahead).
    auto headAt = [&]( float y )
    {
        int k = 0;
        while ( k < 5 && y > head[k + 1].m_y ) ++k;
        const float u = clampf( ( y - head[k].m_y ) / ( head[k + 1].m_y - head[k].m_y ), 0.0f, 1.0f );
        return Ring{ y, lerpf( head[k].m_rx, head[k + 1].m_rx, u ), lerpf( head[k].m_rz, head[k + 1].m_rz, u ),
                     lerpf( head[k].m_z, head[k + 1].m_z, u ) };
    };
    auto band = [&]( float y0, float y1, float from, float to, float grow, Color c )
    {
        const int n = lvl > 0 ? 4 : to - from > 2.0f ? 8 : 3, rows = lvl == 0 && to - from > 2.0f ? 2 : 1;
        auto      p = [&]( int i, int j )
        {
            const float a = lerpf( from, to, static_cast<float>( i ) / static_cast<float>( n ) );
            const Ring  r = headAt( lerpf( y0, y1, static_cast<float>( j ) / static_cast<float>( rows ) ) );
            return V( std::sin( a ) * ( r.m_rx + grow ), r.m_y, r.m_z + std::cos( a ) * ( r.m_rz + grow ) );
        };
        const size_t first = m.vertexCount();
        for ( int i = 0; i < n; ++i )
            for ( int j = 0; j < rows; ++j ) cloth( p( i, j ), p( i + 1, j ), p( i + 1, j + 1 ), p( i, j + 1 ), c );
        m.smoothNormals( first, 60.0f );
    };
    // A lock or a braid from one point to another.
    auto lock = [&]( Vector3 a, Vector3 b, float r ) { m.limb( a, b, r, r * 0.7f, 3, L.m_hair, {}, 0 ); };
    const HairE style = L.m_style;
    const bool  bareHead = hd == HeadE::NONE;
    if ( !covered && style == HairE::BALD )
    {
        band( 1.60f, 1.69f, PI * 0.4f, PI * 1.6f, 0.007f, L.m_hair );
    }
    else if ( !covered && style == HairE::HELMET )
    {
        if ( L.m_longHair && lvl < 2 ) lock( V( 0, 1.56f, -0.095f ), V( 0, 1.38f, -depth - 0.045f ), 0.036f );
    }
    else if ( !covered && ( style == HairE::AFRO || style == HairE::CURLS || style == HairE::BRAIDS || style == HairE::DREADS ||
                            style == HairE::TOPKNOT || style == HairE::PLAITS || style == HairE::BUN ) )
    {
        const float grow = style == HairE::CURLS && bareHead ? 0.026f : bareHead ? 0.014f : 0.009f;
        shell( 1.712f, 1.64f, 1.585f, grow, L.m_hair, bareHead ? 0.012f : 0.0f );
        if ( style == HairE::AFRO && bareHead )
        {
            if ( lvl < 2 )
                m.ball( V( 0, 1.715f, -0.032f ), V( 0.138f, 0.112f, 0.128f ), L.m_hair, 1 );
            else
                ball( 0, 1.71f, -0.03f, 0.13f, 0.11f, 0.12f, L.m_hair );
        }
        if ( style == HairE::CURLS && bareHead && lvl == 0 )
            for ( int i = 0; i < 9; ++i )
            {
                const float a = Tau * static_cast<float>( i ) / 9.0f;
                m.ball( V( std::sin( a ) * 0.082f, 1.732f + 0.01f * static_cast<float>( i % 2 ), std::cos( a ) * 0.075f - 0.02f ),
                        V( 0.036f, 0.032f, 0.036f ), L.m_hair, 0 );
            }
        if ( style == HairE::BRAIDS && lvl < 2 )
            for ( int i = 0, n = lvl == 0 ? 7 : 4; i < n; ++i )
            {
                const float a = PI * ( 0.55f + 0.9f * static_cast<float>( i ) / static_cast<float>( n - 1 ) );
                lock( V( std::sin( a ) * 0.092f, 1.66f, std::cos( a ) * 0.096f ), V( std::sin( a ) * 0.11f, 1.40f, std::cos( a ) * 0.115f ),
                      0.016f );
            }
        if ( style == HairE::DREADS && lvl < 2 )
            for ( int i = 0, n = lvl == 0 ? 9 : 5; i < n; ++i )
            {
                const float a = PI * ( 0.38f + 1.24f * static_cast<float>( i ) / static_cast<float>( n - 1 ) );
                lock( V( std::sin( a ) * 0.094f, 1.70f, std::cos( a ) * 0.098f ),
                      V( std::sin( a ) * 0.114f, 1.47f + 0.05f * static_cast<float>( i % 2 ), std::cos( a ) * 0.117f ), 0.024f );
            }
        if ( style == HairE::PLAITS && lvl < 2 )
            for ( float sx : { -1.0f, 1.0f } )
            {
                lock( V( sx * 0.092f, 1.60f, -0.02f ), V( sx * 0.11f, 1.45f, 0.055f ), 0.03f );
                lock( V( sx * 0.11f, 1.45f, 0.055f ), V( sx * 0.10f, 1.28f, depth + 0.07f ), 0.024f );
            }
        if ( style == HairE::TOPKNOT && bareHead && lvl < 2 ) ball( 0, 1.80f, -0.015f, 0.046f, 0.042f, 0.046f, L.m_hair );
        if ( style == HairE::BUN && ( lvl < 2 || bareHead ) ) ball( 0, bareHead ? 1.70f : 1.60f, -0.12f, 0.055f, 0.05f, 0.048f, L.m_hair );
    }
    else if ( !covered )
    {
        // Three cuts for each, the look's key choosing; under a hat no volume that would poke through it.
        const int   cutNo = style == HairE::BOB ? 0 : static_cast<int>( ( L.m_key >> 9 ) % 3 );
        const bool  longHair = style == HairE::STRAIGHT || ( L.m_longHair && style != HairE::BOB );
        const bool  bare = hd == HeadE::NONE;
        const float grow = bare ? ( f ? 0.02f : 0.014f ) : 0.009f, lift = bare ? 0.012f : 0.0f;
        // Hair falling down the back, to a height.
        auto fall = [&]( float to, float wide )
        {
            lathe( { { to, 0.055f * wide, 0.022f, -depth - 0.012f }, { 1.50f, 0.098f * wide, 0.042f, -0.084f },
                     { 1.62f, 0.108f, 0.055f, -0.068f }, { 1.70f, 0.082f, 0.042f, -0.055f } },
                   0.0f, L.m_hair, 8 );
        };
        auto bun = [&]()
        {
            if ( lvl < 2 ) ball( 0, bare ? 1.71f : 1.60f, -0.115f, 0.055f, 0.05f, 0.048f, L.m_hair );
        };
        if ( longHair && cutNo == 1 && style != HairE::STRAIGHT )
        {
            // A ponytail.
            shell( 1.716f, 1.645f, 1.59f, grow - 0.004f, L.m_hair, lift * 0.5f );
            lathe( { { 1.40f, 0.012f, 0.012f, -0.15f }, { 1.52f, 0.038f, 0.036f, -0.145f }, { 1.66f, 0.024f, 0.028f, -0.11f } }, 0.0f,
                   L.m_hair, 7 );
        }
        else if ( longHair )
        {
            // Long and loose, with a parting or a fringe.
            shell( cutNo == 0 ? 1.71f : 1.688f, 1.615f, 1.55f, grow, L.m_hair, lift, cutNo == 0 ? 0.022f : 0.0f );
            fall( cutNo == 0 ? 1.34f : 1.40f, cutNo == 0 ? 1.12f : 1.0f );
        }
        else if ( style == HairE::BOB || ( f && cutNo == 0 ) )
            shell( 1.69f, 1.555f, 1.54f, grow + 0.008f, L.m_hair, lift * 0.5f );   // a bob, to the jaw, with a fringe
        else if ( f && cutNo == 1 )
        {
            shell( 1.716f, 1.64f, 1.585f, grow - 0.006f, L.m_hair, lift * 0.5f, 0.012f );
            bun();
        }
        else if ( f )
            shell( 1.705f, 1.605f, 1.575f, grow, L.m_hair, lift, -0.026f );
        else if ( cutNo == 0 )
            shell( 1.712f, 1.645f, 1.59f, grow, L.m_hair, lift, 0.024f );   // a parting
        else if ( cutNo == 1 )
            shell( 1.692f, 1.645f, 1.595f, grow, L.m_hair, lift * 0.6f );   // a fringe
        else
            shell( 1.728f, 1.655f, 1.61f, grow - 0.005f, L.m_hair, lift * 2.4f );   // short, standing up in front
        // The hair before the ears.
        if ( lvl == 0 && !( f && !longHair && cutNo == 0 ) )
            for ( float sx : { -1.0f, 1.0f } )
                cloth( V( sx * 0.097f, 1.665f, 0.052f ), V( sx * 0.099f, 1.665f, 0.018f ), V( sx * 0.098f, 1.60f, 0.022f ),
                       V( sx * 0.094f, 1.60f, 0.04f ), L.m_hair );
    }
    // The beard, in the hair's colour; a short one shows the skin through.
    if ( L.m_beard != BeardE::NONE && !L.m_child && lvl < 2 )
    {
        const bool  shortOne = L.m_beard == BeardE::SHORT;
        const Color bc = shortOne ? lerpColor( skin, L.m_hair, 0.62f ) : L.m_hair;
        auto        moustache = [&]( float wide )
        {
            for ( float sx : { -1.0f, 1.0f } )
                cloth( V( 0, 1.590f, 0.104f ), V( sx * wide, 1.582f, 0.092f ), V( sx * wide * 0.8f, 1.594f, 0.097f ), V( 0, 1.599f, 0.106f ), bc );
        };
        if ( L.m_beard == BeardE::FULL || shortOne )
        {
            band( 1.524f, 1.562f, -1.9f, 1.9f, shortOne ? 0.004f : 0.012f, bc );
            for ( float sx : { -1.0f, 1.0f } ) band( 1.562f, 1.63f, sx * 1.0f, sx * 1.75f, shortOne ? 0.003f : 0.008f, bc );
            moustache( 0.036f );
            if ( !shortOne ) m.ball( V( 0, 1.522f, 0.062f ), V( 0.046f, 0.034f, 0.038f ), bc, 0 );
        }
        else if ( L.m_beard == BeardE::GOATEE )
        {
            m.ball( V( 0, 1.535f, 0.078f ), V( 0.027f, 0.028f, 0.022f ), bc, 0 );
            moustache( 0.03f );
        }
        else
            moustache( 0.042f );
    }
    // Glasses: the frames round the eyes, or dark panes.
    if ( L.m_glasses != GlassesE::NONE && lvl < 2 )
    {
        const bool  dark = L.m_glasses == GlassesE::SUNGLASSES;
        const Color frame = { 34, 30, 32, 255 };
        const float z = 0.112f;
        for ( float sx : { -1.0f, 1.0f } )
        {
            if ( dark )
                cloth( V( sx * 0.012f, 1.634f, z ), V( sx * 0.058f, 1.634f, z - 0.008f ), V( sx * 0.058f, 1.664f, z - 0.008f ),
                       V( sx * 0.012f, 1.664f, z ), frame );
            else
                for ( float y : { 1.632f, 1.666f } )
                    cloth( V( sx * 0.012f, y, z ), V( sx * 0.058f, y, z - 0.008f ), V( sx * 0.058f, y + 0.005f, z - 0.008f ),
                           V( sx * 0.012f, y + 0.005f, z ), frame );
            if ( lvl == 0 )
            {
                if ( !dark )
                    cloth( V( sx * 0.056f, 1.632f, z - 0.008f ), V( sx * 0.061f, 1.632f, z - 0.009f ),
                           V( sx * 0.061f, 1.67f, z - 0.009f ), V( sx * 0.056f, 1.67f, z - 0.008f ), frame );
                m.tube( V( sx * 0.058f, 1.66f, z - 0.008f ), V( sx * 0.101f, 1.65f, 0.004f ), 0.003f, 3, frame );
            }
        }
        box( 0, 1.657f, z, 0.012f, 0.003f, 0.002f, frame );
    }
    const Color hc = L.m_headColor;
    // A brim round the head, and a crown on it.
    auto brim = [&]( float y, float r, Color c ) { lathe( { { y, r, r, 0 }, { y + 0.012f, r * 0.97f, r * 0.97f, 0 } }, 0.0f, c, 16 ); };
    auto crown = [&]( float y, float r, float h, Color c )
    {
        lathe( { { y, r, r * 1.04f, -0.004f }, { y + h * 0.75f, r * 0.9f, r * 0.94f, -0.006f }, { y + h, r * 0.62f, r * 0.66f, -0.008f } },
               0.0f, c, 14 );
    };
    switch ( hd )
    {
    case HeadE::CAP:
        shell( 1.712f, 1.695f, 1.67f, 0.017f, hc );
        box( 0, 1.718f, 0.14f, 0.068f, 0.008f, 0.05f, scaleColor( hc, 0.85f ) );
        break;
    case HeadE::HAT:
        brim( 1.712f, 0.2f, hc );
        crown( 1.72f, 0.108f, 0.1f, hc );
        break;
    case HeadE::COWBOY:
        lathe( { { 1.718f, 0.25f, 0.23f, 0 }, { 1.732f, 0.262f, 0.2f, 0 } }, 0.0f, hc, 16 );
        crown( 1.72f, 0.106f, 0.12f, hc );
        lathe( { { 1.732f, 0.108f, 0.112f, -0.004f }, { 1.756f, 0.106f, 0.11f, -0.004f } }, 0.0f, scaleColor( hc, 0.6f ), 14, false );
        break;
    case HeadE::HARDHAT:
        lathe( { { 1.70f, 0.12f, 0.128f, -0.004f }, { 1.755f, 0.105f, 0.112f, -0.006f }, { 1.79f, 0.066f, 0.07f, -0.008f },
                 { 1.80f, 0.01f, 0.01f, -0.008f } },
               0.0f, hc, 14 );
        brim( 1.702f, 0.14f, hc );
        break;
    case HeadE::BOWLER:
        ball( 0, 1.745f, -0.004f, 0.112f, 0.085f, 0.116f, hc );
        brim( 1.715f, 0.165f, hc );
        break;
    case HeadE::BERET: ball( 0.028f, 1.758f, -0.008f, 0.148f, 0.036f, 0.138f, hc ); break;
    case HeadE::CONICAL:
        lathe( { { 1.70f, 0.28f, 0.28f, 0 }, { 1.78f, 0.15f, 0.15f, 0 }, { 1.85f, 0.015f, 0.015f, 0 } }, 0.0f, hc, 16, false );
        break;
    case HeadE::STRAW:
        brim( 1.712f, 0.27f, hc );
        crown( 1.72f, 0.102f, 0.085f, hc );
        lathe( { { 1.728f, 0.105f, 0.108f, -0.004f }, { 1.75f, 0.103f, 0.106f, -0.004f } }, 0.0f, acc, 14, false );
        break;
    case HeadE::TURBAN:
        ball( 0, 1.742f, -0.006f, 0.124f, 0.085f, 0.13f, hc );
        lathe( { { 1.672f, 0.102f, 0.11f, -0.004f }, { 1.70f, 0.122f, 0.128f, -0.004f }, { 1.728f, 0.11f, 0.118f, -0.004f } }, 0.0f,
               scaleColor( hc, 0.85f ), 14, false );
        break;
    case HeadE::HEADSCARF:
        shell( 1.71f, 1.54f, 1.49f, 0.02f, hc );
        lathe( { { 1.45f, 0.07f, 0.03f, -0.09f }, { 1.57f, 0.095f, 0.045f, -0.075f } }, 0.0f, hc, 8 );
        break;
    case HeadE::USHANKA:
    case HeadE::CHULLO:
        shell( 1.70f, 1.67f, 1.62f, 0.024f, hc );
        for ( float sx : { -1.0f, 1.0f } ) box( sx * 0.11f, 1.625f, -0.008f, 0.018f, 0.07f, 0.058f, hd == HeadE::CHULLO ? acc : hc );
        if ( hd == HeadE::CHULLO )
        {
            lathe( { { 1.718f, 0.118f, 0.128f, -0.005f }, { 1.742f, 0.112f, 0.122f, -0.006f } }, 0.0f, acc, 14, false );
            ball( 0, 1.80f, -0.01f, 0.03f, 0.032f, 0.03f, acc );
        }
        else
            lathe( { { 1.71f, 0.122f, 0.132f, -0.004f }, { 1.775f, 0.108f, 0.115f, -0.006f }, { 1.80f, 0.07f, 0.075f, -0.008f } }, 0.0f,
                   hc, 12 );
        break;
    case HeadE::FEZ:
        lathe( { { 1.722f, 0.09f, 0.095f, -0.004f }, { 1.83f, 0.07f, 0.074f, -0.008f } }, 0.0f, hc, 12 );
        box( 0.045f, 1.80f, -0.02f, 0.008f, 0.04f, 0.008f, Color{ 30, 30, 30, 255 } );
        break;
    case HeadE::KUFI: shell( 1.718f, 1.70f, 1.68f, 0.012f, hc ); break;
    case HeadE::KEFFIYEH:
        shell( 1.705f, 1.57f, 1.52f, 0.018f, hc );
        lathe( { { 1.722f, 0.116f, 0.126f, -0.005f }, { 1.744f, 0.112f, 0.122f, -0.006f } }, 0.0f, Color{ 30, 30, 32, 255 }, 14, false );
        for ( float sx : { -1.0f, 1.0f } ) box( sx * 0.11f, 1.52f, -0.012f, 0.014f, 0.085f, 0.055f, hc );
        break;
    case HeadE::BEANIE: shell( 1.70f, 1.665f, 1.645f, 0.02f, hc ); break;
    case HeadE::FLATCAP:
        ball( 0, 1.74f, 0.012f, 0.116f, 0.038f, 0.128f, hc );
        box( 0, 1.722f, 0.132f, 0.07f, 0.008f, 0.032f, scaleColor( hc, 0.85f ) );
        break;
    default: break;
    }
    // Hats without a cap of their own cover the crown down to their brim.
    float brimAt = 0.0f;
    switch ( hd )
    {
    case HeadE::HAT:
    case HeadE::STRAW:
    case HeadE::BOWLER:
    case HeadE::COWBOY: brimAt = 1.72f; break;
    case HeadE::HARDHAT:
    case HeadE::CONICAL: brimAt = 1.71f; break;
    case HeadE::TURBAN: brimAt = 1.69f; break;
    case HeadE::FEZ:
    case HeadE::FLATCAP: brimAt = 1.73f; break;
    case HeadE::BERET: brimAt = 1.74f; break;
    default: break;
    }
    if ( brimAt > 0.0f ) covers.push_back( { brimAt, brimAt, brimAt, 0.0f, hc } );
    // The skull: a round head with a soft chin.
    {
        std::vector<Ring> rows;
        if ( lvl == 0 )
        {
            rows.assign( std::begin( head ), std::end( head ) );
        }
        else if ( lvl == 1 )
            rows = { head[0], { 1.565f, 0.078f * jaw, 0.085f, 0.010f }, head[3], { 1.718f, 0.082f, 0.092f, -0.006f } };
        else
            rows = { { 1.548f, 0.07f * jaw, 0.075f, 0.012f }, head[4] };
        const int     n = lvl == 0 ? 12 : lvl == 1 ? 8 : 5;
        const Vector3 peak = V( 0.0f, lvl == 2 ? 1.755f : 1.764f, -0.01f ), chin = V( 0.0f, rows.front().m_y - 0.012f, rows.front().m_z );
        const float   bottom = rows.front().m_y, apex = rows.back().m_y;
        auto          angle = [&]( int i ) { return Tau * static_cast<float>( i % n ) / static_cast<float>( n ); };
        auto          at = [&]( int i, float y )
        {
            size_t k = 0;
            while ( k + 2 < rows.size() && y > rows[k + 1].m_y ) ++k;
            const float u = clampf( ( y - rows[k].m_y ) / ( rows[k + 1].m_y - rows[k].m_y ), 0.0f, 1.0f );
            return V( std::sin( angle( i ) ) * lerpf( rows[k].m_rx, rows[k + 1].m_rx, u ), y,
                      lerpf( rows[k].m_z, rows[k + 1].m_z, u ) + std::cos( angle( i ) ) * lerpf( rows[k].m_rz, rows[k + 1].m_rz, u ) );
        };
        // Per column: skin up to `lo`, the cover's colour up to `hi`, skin again above (the crown of a bald head).
        std::vector<float> lo( static_cast<size_t>( n ), apex ), hi( static_cast<size_t>( n ), apex );
        std::vector<Color> col( static_cast<size_t>( n ), skin );
        for ( int i = 0; i < n; ++i )
        {
            const size_t u = static_cast<size_t>( i );
            const float  a = angle( i );
            for ( const Cover &k : covers )
            {
                const float y = clampf( lineAt( k, a ) - 0.008f, bottom, apex );
                if ( y < lo[u] ) lo[u] = y, col[u] = k.m_color;
            }
            // Bald: the rim behind has the hair's colour; in front the same heights, in skin, so that it ends cleanly.
            if ( !covered && style == HairE::BALD && lo[u] > 1.60f )
            {
                lo[u] = 1.60f, hi[u] = 1.69f;
                if ( std::cos( a ) < 0.35f ) col[u] = L.m_hair;
            }
        }
        const size_t first = m.vertexCount();
        for ( int i = 0; i < n; ++i )
        {
            const size_t u = static_cast<size_t>( i ), v = static_cast<size_t>( ( i + 1 ) % n );
            const bool   plain = col[u].r == skin.r && col[u].g == skin.g && col[u].b == skin.b;
            const Color  c = !covered && style == HairE::BALD && hi[u] < apex ? ( plain || ( col[v].r == skin.r && col[v].g == skin.g && col[v].b == skin.b ) ? skin : col[u] )
                             : plain ? col[v]
                                     : col[u];
            const float  from[3][2] = { { bottom, bottom }, { lo[u], lo[v] }, { hi[u], hi[v] } };
            const float  to[3][2] = { { lo[u], lo[v] }, { hi[u], hi[v] }, { apex, apex } };
            for ( int band3 = 0; band3 < 3; ++band3 )
                for ( size_t j = 0; j + 1 < rows.size(); ++j )
                {
                    const float y00 = clampf( rows[j].m_y, from[band3][0], std::max( from[band3][0], to[band3][0] ) ),
                                y01 = clampf( rows[j + 1].m_y, from[band3][0], std::max( from[band3][0], to[band3][0] ) ),
                                y10 = clampf( rows[j].m_y, from[band3][1], std::max( from[band3][1], to[band3][1] ) ),
                                y11 = clampf( rows[j + 1].m_y, from[band3][1], std::max( from[band3][1], to[band3][1] ) );
                    if ( y01 - y00 < 1e-4f && y11 - y10 < 1e-4f ) continue;
                    m.quad( at( i, y01 ), at( i + 1, y11 ), at( i + 1, y10 ), at( i, y00 ), band3 == 1 ? c : skin );
                }
            m.tri( peak, at( i + 1, apex ), at( i, apex ), hi[u] >= apex && lo[u] < apex - 1e-4f ? c : skin );
            m.tri( chin, at( i, bottom ), at( i + 1, bottom ), skin );
        }
        m.smoothNormals( first, 75.0f );
    }
    // The ears, where no hair and no flap hangs over them.
    if ( lvl == 0 )
    {
        float low = 2.0f;
        for ( const Cover &k : covers ) low = std::min( low, k.m_flank );
        if ( low > 1.625f )
            for ( float sx : { -1.0f, 1.0f } ) m.ball( V( sx * 0.094f, 1.622f, -0.004f ), V( 0.012f, 0.026f, 0.018f ), skinDark, 0 );
    }
    m.scaleSince( headFirst, neck, headK, stoop );

    // What is carried (what rides on the head moves with it).
    const size_t loadFirst = m.vertexCount();
    switch ( L.m_carry )
    {
    case CarryE::BAG:
        box( 0.235f, 0.95f, 0.0f, 0.045f, 0.1f, 0.12f, scaleColor( acc, 0.9f ) );
        m.tube( V( -0.1f, 1.47f, 0.0f ), V( 0.235f, 1.04f, 0.0f ), 0.014f, 4, scaleColor( acc, 0.7f ) );
        break;
    case CarryE::BACKPACK:
        box( 0, 1.17f, -depth - 0.085f, 0.135f, 0.2f, 0.08f, scaleColor( acc, 0.9f ) );
        if ( lvl == 0 ) box( 0, 1.08f, -depth - 0.165f, 0.095f, 0.085f, 0.022f, scaleColor( acc, 0.75f ) );
        break;
    case CarryE::SHOPPING:
        box( 0.27f, 0.66f, 0.05f, 0.06f, 0.1f, 0.05f, acc );
        m.tube( V( 0.27f, 0.76f, 0.05f ), V( handX, 0.81f, handZ ), 0.008f, 4, scaleColor( acc, 0.7f ) );
        break;
    case CarryE::JERRYCAN: box( 0.29f, 0.66f, 0.05f, 0.085f, 0.14f, 0.05f, Color{ 214, 184, 44, 255 } ); break;
    case CarryE::BASKET:
        lathe( { { 1.73f, 0.11f, 0.11f, 0 }, { 1.80f, 0.17f, 0.17f, 0 }, { 1.89f, 0.2f, 0.2f, 0 } }, 0.0f, Color{ 156, 112, 62, 255 }, 12 );
        ball( 0, 1.89f, 0, 0.175f, 0.075f, 0.175f, acc );
        break;
    case CarryE::BUNDLE:
        ball( 0, 1.86f, 0, 0.22f, 0.14f, 0.18f, L.m_accent );
        lathe( { { 1.75f, 0.1f, 0.1f, 0 }, { 1.79f, 0.095f, 0.095f, 0 } }, 0.0f, Color{ 120, 90, 60, 255 }, 10 );
        break;
    case CarryE::JAR:
        lathe( { { 1.755f, 0.07f, 0.07f, 0 }, { 1.83f, 0.135f, 0.135f, 0 }, { 1.91f, 0.14f, 0.14f, 0 }, { 1.98f, 0.065f, 0.065f, 0 },
                 { 2.04f, 0.075f, 0.075f, 0 } },
               0.0f, Color{ 176, 100, 62, 255 }, 12 );
        break;
    case CarryE::CAMERA:
        box( 0, 1.17f, depth + 0.062f, 0.052f, 0.036f, 0.024f, Color{ 34, 34, 36, 255 } );
        ball( 0, 1.17f, depth + 0.09f, 0.022f, 0.022f, 0.02f, Color{ 90, 100, 120, 255 } );
        for ( float sx : { -1.0f, 1.0f } )
            m.tube( V( sx * 0.045f, 1.2f, depth + 0.062f ), V( sx * 0.075f, 1.45f, 0.06f ), 0.006f, 3, Color{ 34, 34, 36, 255 } );
        break;
    case CarryE::TOOL:
        m.tube( V( armX + 0.03f, 0.95f, 0.26f ), V( armX + 0.02f, 1.75f, -0.34f ), 0.018f, lvl == 0 ? 6 : 4, Color{ 130, 98, 62, 255 } );
        box( armX + 0.02f, 1.74f, -0.38f, 0.085f, 0.055f, 0.012f, Color{ 110, 112, 118, 255 } );
        break;
    case CarryE::PRAM:
    {
        const Color frame = { 60, 60, 66, 255 };
        box( 0, 0.70f, 0.66f, 0.19f, 0.11f, 0.27f, acc );
        ball( 0, 0.86f, 0.55f, 0.19f, 0.13f, 0.14f, scaleColor( acc, 0.8f ) );
        m.tube( V( -0.19f, 1.08f, 0.24f ), V( 0.19f, 1.08f, 0.24f ), 0.013f, 4, frame );
        for ( float sx : { -0.19f, 0.19f } )
        {
            m.tube( V( sx, 1.08f, 0.24f ), V( sx, 0.14f, 0.80f ), 0.012f, 3, frame );
            m.tube( V( sx, 0.68f, 0.48f ), V( sx, 0.14f, 0.40f ), 0.012f, 3, frame );
            for ( float z : { 0.40f, 0.80f } )
                m.cylinder( V( sx, 0.04f, z ), 0.075f, 0.075f, 0.14f, lvl == 0 ? 8 : 5, Color{ 30, 30, 32, 255 } );
        }
        break;
    }
    case CarryE::DOG:
    {
        const Color coat = lifeDogCoat( static_cast<int>( ( L.m_key >> 13 ) & 3 ) );
        const float x = handX + 0.36f;
        if ( lvl < 2 )
        {
            MeshBuilder dog = lifeDog( coat, false );
            if ( lvl == 1 ) dog = dog.simplified( 0.07f );
            m.append( dog, V( x, 0.0f, 0.18f ), 0.0f, 1.0f );
        }
        else
            box( x, 0.34f, 0.18f, 0.09f, 0.14f, 0.3f, coat );
        m.tube( V( handX, 0.80f, handZ ), V( x, 0.52f, 0.36f ), 0.006f, 3, Color{ 150, 40, 40, 255 } );
        break;
    }
    case CarryE::STICK: m.tube( V( armX + 0.03f, 0.0f, 0.2f ), V( armX + 0.03f, 1.5f, 0.2f ), 0.018f, lvl == 0 ? 7 : 4, Color{ 110, 80, 52, 255 } ); break;
    default: break;
    }
    if ( L.m_carry == CarryE::BASKET || L.m_carry == CarryE::BUNDLE || L.m_carry == CarryE::JAR )
        m.scaleSince( loadFirst, neck, headK, stoop );
    if ( L.m_umbrella )
    {
        const float x = armX + 0.03f;
        m.tube( V( x, 1.05f, 0.2f ), V( x, 2.1f, 0.2f ), 0.01f, lvl == 0 ? 6 : 4, Color{ 40, 40, 44, 255 } );
        static const Color umbrellas[] = { { 200, 50, 50, 255 }, { 40, 70, 150, 255 },  { 40, 40, 44, 255 },
                                           { 220, 190, 50, 255 }, { 50, 130, 80, 255 }, { 210, 120, 40, 255 } };
        lathe( { { 1.93f, 0.52f, 0.52f, 0.2f }, { 2.02f, 0.38f, 0.38f, 0.2f }, { 2.08f, 0.19f, 0.19f, 0.2f }, { 2.105f, 0.012f, 0.012f, 0.2f } },
               x, umbrellas[( top.r + top.g + top.b ) % 6], 12, false );
    }
    if ( L.m_rocker.m_on ) buildRockerExtras( L, m, detail );
}

}   // namespace sunstreak
