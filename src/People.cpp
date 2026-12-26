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

std::array<TrunkRing, TrunkRings> figureTrunk( bool female, float fat, bool old )
{
    const float shoulder = female ? 0.132f : 0.154f, hip = female ? 0.172f : 0.15f, depth = female ? 0.093f : 0.10f;
    const float waist = female ? 0.122f : 0.132f, chest = female ? 0.132f : 0.15f;
    const float bust = female ? 1.14f : 1.05f, lean = female ? 0.01f : 0.004f, stoop = old ? -0.012f : 0.0f;
    // Rounded over the hips and the shoulders: no corner where the trunk turns in to the legs and to the neck.
    return { { { 0.855f, hip * 0.80f, depth * 0.82f, 0 },
               { 0.885f, hip * 0.93f + fat * 0.5f, depth * 0.97f + fat * 0.5f, -0.003f },
               { 0.95f, hip + fat, depth * 1.05f + fat, -0.005f },
               { 1.08f, waist + fat, depth * 0.88f + fat, 0 },
               { 1.17f, ( waist + chest ) * 0.5f + fat, depth * ( 0.88f + bust ) * 0.5f + fat, lean * 0.6f },
               { 1.26f, chest + fat, depth * bust + fat, lean },
               { 1.335f, ( chest + shoulder ) * 0.5f + 0.003f + fat, depth * 1.01f + fat, stoop * 0.5f },
               { 1.39f, shoulder * 0.97f + fat, depth * 0.89f + fat, stoop },
               { 1.428f, shoulder * 0.89f + fat * 0.8f, depth * 0.77f + fat * 0.8f, stoop * 0.8f },
               { 1.46f, shoulder * 0.63f + fat * 0.5f, depth * 0.63f + fat * 0.5f, stoop * 0.5f },
               { 1.49f, 0.05f, 0.05f, 0 } } };
}

float figureHem( const Look &L )
{
    switch ( L.m_full )
    {
    case FullE::ROBE: return 0.06f;
    case FullE::WIDEROBE: return 0.06f;
    case FullE::KIMONO: return 0.05f;
    case FullE::MONK: return 0.10f;
    case FullE::DRESS: return 0.48f;
    case FullE::LONGDRESS: return 0.10f;
    case FullE::HANBOK: return 0.06f;
    case FullE::DIRNDL: return 0.36f;
    case FullE::SARI: return 0.06f;
    case FullE::SHUKA: return 0.42f;
    case FullE::NONE: break;
    }
    switch ( L.m_bottom )
    {
    case BottomE::SKIRT: return 0.52f;
    case BottomE::MIDISKIRT: return 0.34f;
    case BottomE::LONGSKIRT: return 0.08f;
    case BottomE::WRAP: return 0.07f;
    case BottomE::KILT: return 0.50f;
    default: return 0.0f;
    }
}

void buildFigure( const Look &L, MeshBuilder &m, FigureDetailE detail )
{
    const bool f = L.m_female;
    // 0 up close, 1 baked into the world (beside the road as round as what drives, farther out lighter), 2 from afar
    const int  lvl = detail == FigureDetailE::NEAR ? 0 : detail == FigureDetailE::FAR ? 2 : 1;
    const bool mid = detail == FigureDetailE::MIDDLE;
    // A count of sides or steps for each distance: up close, baked beside the road, baked farther out, from afar.
    auto q = [&]( int closeUp, int beside, int out, int afar )
    { return detail == FigureDetailE::NEAR ? closeUp : detail == FigureDetailE::BAKED ? beside : mid ? out : afar; };
    // Half widths: of the torso at the shoulder, the hip and the depth; men broad above, women at the hip.
    const float shoulder = f ? 0.132f : 0.154f, hip = f ? 0.172f : 0.15f, depth = f ? 0.093f : 0.10f;
    const float waist = f ? 0.122f : 0.132f;
    constexpr float HipY = 0.90f, KneeY = 0.43f, ShoulderY = 1.41f, ElbowY = 1.12f, TopY = 1.49f, Square = 0.86f;
    const Color skin = L.m_skin, skinDark = scaleColor( L.m_skin, 0.86f );
    const Color top = L.m_topColor, bot = L.m_bottomColor, acc = L.m_accent, white = { 232, 230, 222, 255 };
    auto        V = []( float x, float y, float z ) { return Vector3{ x, y, z }; };
    // A level ring of a round shape: height, half width, half depth, how far forward its middle lies.
    struct Ring
    {
        float m_y, m_rx, m_rz, m_z;
        float m_x = 0.0f;      ///< and how far to the side
        float m_wave = 0.0f;   ///< how deep the cloth's folds are here, of the radius
    };
    const int folds = lvl == 0 ? 8 : 5;   // soft folds round a skirt
    // A round shape through such rings with n sides; from the middle distance on every other ring is left out.
    // square < 1 flattens its front and flanks.
    auto lathe = [&]( std::vector<Ring> rs, float x, Color c, int n, bool caps = true, float square = 1.0f, bool all = false )
    {
        if ( ( mid || lvl == 2 ) && rs.size() > 3 && !all )
        {
            std::vector<Ring> fewer{ rs.front() };
            if ( mid )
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
                const float k = 1.0f + r.m_wave * std::cos( static_cast<float>( folds ) * ( a - PI * 0.5f ) );
                ring.push_back( V( x + r.m_x + k * r.m_rx * std::copysign( std::pow( std::abs( cs ), square ), cs ), r.m_y,
                                   r.m_z + k * r.m_rz * std::copysign( std::pow( std::abs( sn ), square ), sn ) ) );
            }
            rings.push_back( std::move( ring ) );
        }
        m.loft( rings, c, {}, 72.0f, caps );
    };
    // A ball, an ellipsoid, a box with round edges, a rod: each as fine as the distance and the size ask.
    auto ball = [&]( float x, float y, float z, float rx, float ry, float rz, Color c )
    {
        const float big = std::max( { rx, ry, rz } );
        m.ball( V( x, y, z ), V( rx, ry, rz ), c, lvl == 0 ? ( big > 0.07f ? 2 : 1 ) : lvl == 1 && !mid && big > 0.05f ? 1 : 0 );
    };
    auto box = [&]( float x, float y, float z, float hx, float hy, float hz, Color c )
    {
        if ( lvl == 0 || ( lvl == 1 && !mid ) )
            m.roundBox( V( x, y, z ), V( hx, hy, hz ), std::min( { hx, hy, hz } ) * 0.8f, c, {},
                        lvl == 0 && std::max( { hx, hy, hz } ) > 0.07f ? 2 : 1 );
        else
            m.box( V( x, y, z ), V( hx, hy, hz ), c );
    };
    auto rod = [&]( Vector3 a, Vector3 b, float ra, float rb, Color c )
    { m.limb( a, b, ra, rb, q( 12, 8, 4, 3 ), c, {}, lvl == 0 || ( lvl == 1 && !mid ) ? 1 : 0 ); };
    // A ring of cloth or brim: a tube bent round, tilted a little to one side if asked.
    auto torus = [&]( float x, float y, float z, float rx, float rz, float r, float tilt, Color c )
    {
        const int    n = q( 24, 14, 8, 6 ), round = q( 6, 4, 3, 3 );
        const size_t first = m.vertexCount();
        auto         p = [&]( int i, int j )
        {
            const float a = Tau * static_cast<float>( i % n ) / static_cast<float>( n );
            const float b = Tau * static_cast<float>( j % round ) / static_cast<float>( round );
            const float out = r * std::cos( b );
            return V( x + std::sin( a ) * ( rx + out ), y + r * std::sin( b ) + std::sin( a ) * tilt * rx,
                      z + std::cos( a ) * ( rz + out ) );
        };
        for ( int i = 0; i < n; ++i )
            for ( int j = 0; j < round; ++j ) m.quad( p( i, j ), p( i + 1, j ), p( i + 1, j + 1 ), p( i, j + 1 ), c );
        m.smoothNormals( first, 80.0f );
    };
    // A flat piece of cloth or a mark between four points.
    auto cloth = [&]( Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color col ) { m.quad( a, b, c, d, col ); };

    // What the garments cover: the hem of the skirt-like lower garment, how far it flares, the sleeves.
    const float hem = figureHem( L );
    float       hemR = 0.0f;
    Color lower = bot, upper = top, sleeveColor = top;
    int   sleeve = 2;   // 0 bare, 1 short, 2 long, 3 wide
    bool  longHem = false;
    switch ( L.m_full )
    {
    case FullE::ROBE: hemR = 0.27f, lower = top; break;
    case FullE::WIDEROBE: hemR = 0.32f, lower = top, sleeve = 3; break;
    case FullE::KIMONO: hemR = 0.21f, lower = top, sleeve = 3; break;
    case FullE::MONK: hemR = 0.26f, lower = top, sleeve = 0; break;
    case FullE::DRESS: hemR = 0.30f, lower = top, sleeve = 1; break;
    case FullE::LONGDRESS: hemR = 0.33f, lower = top, sleeve = 1; break;
    case FullE::HANBOK: hemR = 0.37f, lower = bot; break;
    case FullE::DIRNDL: hemR = 0.30f, lower = bot, sleeve = 1, sleeveColor = white; break;
    case FullE::SARI: hemR = 0.21f, lower = bot, sleeve = 1; break;
    case FullE::SHUKA: hemR = 0.27f, lower = top, sleeve = 0; break;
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
        case BottomE::SKIRT: hemR = 0.27f; break;
        case BottomE::MIDISKIRT: hemR = 0.28f; break;
        case BottomE::LONGSKIRT: hemR = 0.32f; break;
        case BottomE::WRAP: hemR = 0.19f; break;
        case BottomE::KILT: hemR = 0.24f; break;
        default: break;
        }
        break;
    }
    longHem = hem > 0.0f && hem < 0.25f;

    // A shoe: a flat sole, round heel and toe, lofted from the back to the front.
    auto shoe = [&]( float x, Color c )
    {
        struct Cut
        {
            float m_z, m_w, m_h;
        };
        static constexpr Cut cuts[] = { { -0.079f, 0.020f, 0.048f }, { -0.066f, 0.041f, 0.072f }, { -0.030f, 0.051f, 0.084f },
                                        { 0.022f, 0.052f, 0.075f },  { 0.072f, 0.055f, 0.056f },  { 0.112f, 0.050f, 0.043f },
                                        { 0.136f, 0.036f, 0.031f },  { 0.146f, 0.014f, 0.019f } };
        const int n = q( 12, 6, 6, 4 );
        std::vector<std::vector<Vector3>> rings;
        for ( size_t k = 0; k < std::size( cuts ); ++k )
        {
            if ( lvl == 1 && ( k == 1 || k == 3 || k == 6 ) ) continue;
            std::vector<Vector3> ring;
            for ( int i = 0; i < n; ++i )
            {
                const float a = Tau * ( static_cast<float>( i ) + 0.5f ) / static_cast<float>( n );
                const float cs = std::cos( a ), sn = std::sin( a );
                ring.push_back( V( x + cuts[k].m_w * std::copysign( std::pow( std::abs( cs ), 0.8f ), cs ),
                                   cuts[k].m_h * 0.5f * ( 1.0f + std::copysign( std::pow( std::abs( sn ), 0.6f ), sn ) ),
                                   cuts[k].m_z ) );
            }
            rings.push_back( std::move( ring ) );
        }
        m.loft( rings, c, {}, 75.0f, true );
    };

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
            if ( mid )
            {
                lathe( { { KneeY, 0.052f, 0.056f, 0.0f }, { HipY + 0.02f, 0.077f, 0.083f, 0.0f } }, x, legUp, 7, false );
                lathe( { { 0.07f, 0.042f, 0.046f, 0.0f }, { KneeY, 0.052f, 0.056f, 0.0f } }, x, legLow, 7, false );
                box( x, 0.042f, 0.032f, 0.05f, 0.042f, 0.11f, L.m_shoe );
            }
            else
            {
                // Rings above and below the knee: there the leg bends softly (Life.cpp, poseVertex).
                const int         n = q( 12, 6, 7, 4 );
                std::vector<Ring> up{ { KneeY, 0.051f + loose, 0.054f + loose, 0.0f },
                                      { KneeY + 0.04f, 0.052f + loose, 0.056f + loose, 0.0f } };
                if ( lvl == 0 ) up.push_back( { 0.56f, 0.058f + loose, 0.063f + loose, 0.0f } );
                up.push_back( { 0.70f, 0.067f + loose * 0.5f, 0.074f, -0.002f } );
                if ( lvl == 0 ) up.push_back( { 0.82f, 0.074f, 0.081f, -0.004f } );
                up.push_back( { HipY + 0.02f, 0.076f, 0.082f, -0.005f } );
                std::vector<Ring> low{ { 0.062f, 0.037f + loose, 0.041f + loose, 0.0f },
                                       { 0.11f, 0.037f + loose, 0.040f + loose, 0.0f } };
                if ( lvl == 0 ) low.push_back( { 0.2f, 0.043f + loose, 0.047f + loose, -0.004f } );
                low.push_back( { 0.30f, 0.055f + loose, 0.061f + loose, -0.01f } );
                if ( lvl == 1 ) up.erase( up.begin() + 2 ), low.erase( low.begin() + 1 );
                if ( lvl == 0 ) low.push_back( { 0.36f, 0.053f + loose, 0.058f + loose, -0.006f } );
                low.push_back( { KneeY - 0.035f, 0.050f + loose, 0.053f + loose, -0.001f } );
                low.push_back( { KneeY, 0.051f + loose, 0.054f + loose, 0.0f } );
                lathe( up, x, legUp, n, false );
                lathe( low, x, legLow, n, false );
                shoe( x, L.m_shoe );
            }
        }
        m.tagLimb( first, longHem ? 4 + side : side, HipY );
    }

    // The torso, its outline at a height: half width and half depth.
    const bool  wideTop = L.m_top == TopE::JACKET || L.m_top == TopE::COAT || L.m_extras & ExtraVest;
    const float fat = wideTop ? 0.016f : 0.0f;
    Ring        trunk[TrunkRings];
    for ( size_t i = 0; const TrunkRing &r : figureTrunk( f, fat, L.m_old ) ) trunk[i++] = { r.m_y, r.m_rx, r.m_rz, r.m_z };
    auto trunkAt = [&]( float y )
    {
        size_t i = 0;
        while ( i < TrunkRings - 2 && y > trunk[i + 1].m_y ) ++i;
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
        if ( lvl == 1 && !mid && rs.size() > 6 ) rs.erase( rs.begin() + 4 ), rs.erase( rs.begin() + 1 );
        lathe( rs, 0.0f, c, q( 18, 10, 8, 4 ), true, Square );
    };
    // The front (+1) or back (-1) of the torso at a place across and a height, standing off by lift: what is sewn or
    // hung on a garment lies on its round surface there.
    auto surf = [&]( float x, float y, float way, float lift )
    {
        const Ring  r = trunkAt( y );
        const float c = std::pow( std::min( std::abs( x ) / r.m_rx, 0.95f ), 1.0f / Square );
        return V( x, y, r.m_z + way * ( r.m_rz * std::pow( std::sqrt( std::max( 0.0f, 1.0f - c * c ) ), Square ) + lift ) );
    };
    auto face = [&]( float y, float way, float lift ) { return surf( 0.0f, y, way, lift ).z; };
    // A strip of cloth lying on the trunk: from height y0 to y1, its edges at x0..x1 below and x2..x3 above.
    auto onTrunk = [&]( float y0, float x0, float x1, float y1, float x2, float x3, float way, float lift, Color c )
    {
        const int    across = lvl == 0 ? std::max( 1, static_cast<int>( std::abs( x1 - x0 ) / 0.028f ) ) : 1;
        const int    up = lvl == 0 ? std::max( 1, static_cast<int>( std::abs( y1 - y0 ) / 0.06f ) ) : 1;
        const size_t first = m.vertexCount();
        auto         p = [&]( int i, int j )
        {
            const float t = static_cast<float>( j ) / static_cast<float>( up ), u = static_cast<float>( i ) / static_cast<float>( across );
            const float y = lerpf( y0, y1, t );
            return surf( lerpf( lerpf( x0, x2, t ), lerpf( x1, x3, t ), u ), y, way, lift );
        };
        for ( int i = 0; i < across; ++i )
            for ( int j = 0; j < up; ++j ) cloth( p( i, j ), p( i + 1, j ), p( i + 1, j + 1 ), p( i, j + 1 ), c );
        m.smoothNormals( first, 60.0f );
    };
    // A skirt, a robe or a coat's tails: from a hem up to a waist, flaring downward, hanging in soft folds.
    auto skirtR = [&]( float y, float y0, float r0, float y1, float r1 )
    {
        const float t = clampf( ( y - y0 ) / std::max( 0.01f, y1 - y0 ), 0.0f, 1.0f );
        return lerpf( r0, r1, t ) - ( r0 - r1 ) * 0.22f * std::sin( PI * t );
    };
    // How deep its folds are at a height: deepest at the hem, none at the waist.
    auto foldAt = [&]( float y, float y0, float r0, float y1 )
    {
        if ( mid || lvl == 2 ) return 0.0f;
        const float t = clampf( ( y - y0 ) / std::max( 0.01f, y1 - y0 ), 0.0f, 1.0f );
        return ( r0 > 0.25f ? 0.055f : 0.025f ) * ( 1.0f - t ) * ( 1.0f - 0.3f * t );
    };
    auto skirt = [&]( float y0, float r0, float y1, float r1, Color c )
    {
        // Rings at the knee and the hips too: there the cloth bends when its wearer sits (Life.cpp, poseVertex).
        std::vector<float> at{ y0, y1 };
        for ( float y : { 0.24f, KneeY, 0.66f, HipY - 0.1f, y1 - 0.08f } )
            if ( y > y0 + 0.04f && y < y1 - 0.04f ) at.push_back( y );
        if ( lvl == 0 )
            for ( float y : { y0 + 0.025f, KneeY + 0.11f, y1 - 0.06f } )
                if ( y > y0 + 0.02f && y < y1 - 0.02f ) at.push_back( y );
        // And close about the knee, so that it bends there in a curve.
        if ( !mid && lvl < 2 )
            for ( float y : { KneeY - 0.05f, KneeY + 0.05f } )
                if ( y > y0 + 0.02f && y < y1 - 0.02f ) at.push_back( y );
        std::sort( at.begin(), at.end() );
        std::vector<Ring> rs;
        const Ring        waistAt = trunkAt( y1 );
        for ( float y : at )
        {
            const float t = clampf( ( y - y0 ) / std::max( 0.01f, y1 - y0 ), 0.0f, 1.0f ), r = skirtR( y, y0, r0, y1, r1 );
            // At the waist the trunk's own section, half a centimetre out; below it widens in a curve, never inside the hips.
            const float u = clampf( ( y1 - y ) / 0.2f, 0.0f, 1.0f ), out = std::sin( u * PI * 0.5f );
            float       rx = lerpf( waistAt.m_rx + 0.005f, r, out ), rz = lerpf( waistAt.m_rz + 0.005f, r * lerpf( 0.88f, 0.72f, t ), out );
            if ( y > HipY - 0.05f )
            {
                const Ring w = trunkAt( y );
                rx = std::max( rx, w.m_rx + 0.006f ), rz = std::max( rz, w.m_rz + 0.006f );
            }
            rs.push_back( { y, rx, rz, lerpf( waistAt.m_z, 0.0f, out ), 0.0f, foldAt( y, y0, r0, y1 ) * out } );
        }
        lathe( rs, 0.0f, c, q( 28, 14, 10, 4 ), false, Square, lvl < 2 );
    };
    // A band of cloth round (part of) a skirt's front: an apron, a sash, a stripe. Angles from straight ahead; wy0 and
    // wy1 are the folds it lies on.
    auto wrapBand = [&]( float y0, float r0, float y1, float r1, float zk, float from, float to, Color c, float wy0 = 0.0f,
                         float wy1 = 0.0f )
    {
        const float per = lvl == 0 ? 5.0f : mid ? 1.2f : 2.5f;
        const int   n = lvl == 2 ? 1 : std::max( 3, static_cast<int>( ( to - from ) * per ) );
        auto        p = [&]( int i, float y, float r, float wave )
        {
            const float a = lerpf( from, to, static_cast<float>( i ) / static_cast<float>( n ) );
            const float k = 1.0f + wave * std::cos( static_cast<float>( folds ) * a );
            return V( std::sin( a ) * r * k, y, std::cos( a ) * r * k * zk );
        };
        const size_t first = m.vertexCount();
        for ( int i = 0; i < n; ++i )
            cloth( p( i, y0, r0, wy0 ), p( i + 1, y0, r0, wy0 ), p( i + 1, y1, r1, wy1 ), p( i, y1, r1, wy1 ), c );
        m.smoothNormals( first, 60.0f );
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
        auto at = [&]( float y ) { return skirtR( y, hem, hemR, 1.0f, waist ) + 0.012f; };
        wrapBand( 0.40f, at( 0.40f ), 0.68f, at( 0.68f ), 0.86f, -0.85f, 0.85f, acc, foldAt( 0.40f, hem, hemR, 1.0f ),
                  foldAt( 0.68f, hem, hemR, 1.0f ) );
        wrapBand( 0.68f, at( 0.68f ), 1.0f, waist + 0.026f, 0.8f, -0.85f, 0.85f, acc, foldAt( 0.68f, hem, hemR, 1.0f ) );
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
        torso( HipY - 0.045f, 1.0f, bot, -0.003f );
        torso( 1.0f, TopY, upper, 0.0f );
        if ( lvl == 0 ) torso( 0.985f, 1.015f, scaleColor( bot, 0.6f ), 0.002f );   // the belt
    }
    else
        torso( HipY - 0.04f, TopY, upper, 0.0f );
    m.smoothNormals( body, 72.0f );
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
        const float w = mid || lvl == 2 ? 0.0f : 0.04f;
        lathe( { { 0.74f, 0.37f, 0.27f, 0, 0, w }, { 0.86f, 0.345f, 0.245f, 0, 0, w * 0.8f }, { 0.98f, 0.31f, 0.21f, 0, 0, w * 0.6f },
                 { 1.12f, 0.28f, 0.185f, 0, 0, w * 0.4f }, { 1.26f, 0.25f, 0.16f, 0 }, { 1.36f, 0.215f, 0.14f, 0 },
                 { 1.43f, 0.165f, 0.11f, 0 }, { 1.48f, 0.065f, 0.06f, 0 } },
               0.0f, top, q( 32, 20, 10, 5 ), false );
        // A band of the other colour round its hem.
        lathe( { { 0.75f, 0.375f, 0.275f, 0, 0, w }, { 0.82f, 0.36f, 0.259f, 0, 0, w * 0.9f } }, 0.0f, acc, q( 32, 20, 10, 5 ),
               false );
    }
    if ( L.m_bottom == BottomE::KILT && L.m_full == FullE::NONE )
    {
        if ( lvl < 2 )
            for ( float h : { 0.58f, 0.68f, 0.78f } )
                wrapBand( h, skirtR( h, hem, hemR, 1.0f, hip ) + 0.006f, h + 0.03f, skirtR( h + 0.03f, hem, hemR, 1.0f, hip ) + 0.006f,
                          0.84f, -PI, PI, scaleColor( acc, 0.7f ), foldAt( h, hem, hemR, 1.0f ), foldAt( h + 0.03f, hem, hemR, 1.0f ) );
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
        wrapBand( 0.38f, z / 0.82f + 0.025f, 0.98f, hip + 0.02f, 0.82f, -0.8f, 0.8f, acc,
                  hem > 0.0f ? foldAt( 0.38f, hem, hemR, 1.0f ) : 0.0f );
    }
    if ( L.m_extras & ExtraBraces && lvl < 2 )
        for ( float sx : { -1.0f, 1.0f } )
            for ( float way : { -1.0f, 1.0f } )
                onTrunk( 0.98f, sx * 0.060f, sx * 0.088f, 1.43f, sx * 0.060f, sx * 0.088f, way, 0.007f, acc );
    if ( L.m_extras & ExtraVest )
    {
        // Open down the front: the shirt shows between its halves.
        torso( 1.0f, 1.42f, acc, 0.016f );
        onTrunk( 1.0f, -0.028f, 0.028f, 1.26f, -0.045f, 0.045f, 1, 0.022f, upper );
        onTrunk( 1.26f, -0.045f, 0.045f, 1.42f, -0.06f, 0.06f, 1, 0.022f, upper );
    }
    if ( L.m_extras & ExtraShawl )
    {
        const float w = mid || lvl == 2 ? 0.0f : 0.03f;
        lathe( { { 1.22f, shoulder + 0.11f, depth + 0.075f, 0, 0, w }, { 1.30f, shoulder + 0.108f, depth + 0.07f, 0, 0, w },
                 { 1.385f, shoulder + 0.086f, depth + 0.052f, 0 }, { 1.45f, shoulder + 0.02f, depth + 0.02f, 0 },
                 { 1.49f, 0.072f, 0.068f, 0 } },
               0.0f, acc, q( 28, 18, 10, 5 ), false );
    }
    if ( L.m_extras & ExtraScarf )
    {
        torus( 0.0f, 1.475f, 0.0f, 0.058f, 0.057f, 0.026f, 0.12f, acc );
        onTrunk( 1.23f, 0.012f, 0.070f, 1.45f, 0.020f, 0.060f, 1, 0.014f, acc );
    }
    // A cloth from one shoulder across the chest to the other hip.
    auto drape = [&]( Color c, float wide, float low, float lift )
    {
        const int    n = lvl == 0 ? 10 : lvl == 1 ? ( mid ? 2 : 4 ) : 1, across = lvl == 0 ? 3 : 1;
        const size_t first = m.vertexCount();
        for ( float way : { -1.0f, 1.0f } )
            for ( int i = 0; i < n; ++i )
                for ( int j = 0; j < across; ++j )
                {
                    auto p = [&]( int k, int l )
                    {
                        const float t = static_cast<float>( k ) / static_cast<float>( n );
                        const float e = static_cast<float>( l ) / static_cast<float>( across ) - 0.5f;
                        const float y = lerpf( TopY - 0.03f, low, t ), x = lerpf( -0.09f, 0.08f, t ) + e * wide;
                        return surf( x, y, way, lift );
                    };
                    cloth( p( i, j ), p( i, j + 1 ), p( i + 1, j + 1 ), p( i + 1, j ), c );
                }
        m.smoothNormals( first, 60.0f );
    };
    if ( L.m_full == FullE::SARI ) drape( bot, 0.1f, 1.0f, 0.014f );   // the end of the cloth over the left shoulder
    if ( L.m_full == FullE::SHUKA )
    {
        // A second cloth knotted on one shoulder, a bead collar, stripes.
        ball( 0.12f, 1.425f, 0.0f, 0.07f, 0.05f, 0.075f, acc );
        torus( 0.0f, 1.452f, 0.0f, 0.09f, 0.075f, 0.016f, 0.0f, Color{ 200, 80, 60, 255 } );
        for ( float h : { 0.55f, 0.88f, 1.2f } )
            wrapBand( h, skirtR( h, hem, hemR, 1.34f, shoulder ) + 0.006f, h + 0.03f, skirtR( h + 0.03f, hem, hemR, 1.34f, shoulder ) + 0.006f,
                      0.8f, -PI, PI, acc, foldAt( h, hem, hemR, 1.34f ), foldAt( h + 0.03f, hem, hemR, 1.34f ) );
    }
    if ( L.m_full == FullE::MONK ) drape( scaleColor( top, 0.88f ), 0.12f, 1.02f, 0.014f );   // the cloth over the left shoulder
    // The collar or the neckline's trim.
    Color collar{ 0, 0, 0, 0 };
    if ( L.m_full == FullE::KIMONO ) collar = white;
    if ( L.m_full == FullE::WIDEROBE || L.m_full == FullE::ROBE ) collar = acc;
    if ( L.m_full == FullE::DIRNDL || L.m_top == TopE::TUNIC || L.m_full == FullE::HANBOK ) collar = scaleColor( acc, 0.9f );
    if ( L.m_full == FullE::NONE && ( L.m_top == TopE::SHIRT || L.m_top == TopE::JACKET || L.m_top == TopE::COAT ) && lvl == 0 )
        collar = L.m_top == TopE::SHIRT ? scaleColor( top, 1.15f ) : white;
    if ( collar.a && lvl < 2 && !mid )
        for ( float sx : { -1.0f, 1.0f } )
            onTrunk( 1.34f, sx * 0.006f, sx * 0.026f, 1.45f, sx * 0.022f, sx * 0.056f, 1, 0.009f, collar );

    // The arms: shoulder, upper arm, elbow, forearm and a hand with its thumb, swinging about the shoulder; the hand
    // that holds something does not swing.
    const bool holds = L.m_umbrella || L.m_carry == CarryE::SHOPPING || L.m_carry == CarryE::JERRYCAN ||
                       L.m_carry == CarryE::STICK || L.m_carry == CarryE::TOOL || L.m_carry == CarryE::DOG;
    const bool both = L.m_carry == CarryE::PRAM;   // both hands on its handle
    // A hand: the wrist, the palm with the fingers closed and curled a little, the thumb before it.
    auto hand = [&]( float x, float y, float z, float sx )
    {
        if ( mid || lvl == 2 )
        {
            m.box( V( x, y, z ), V( 0.023f, 0.056f, 0.036f ), skin );   // from afar a block does
            return;
        }
        struct Cut
        {
            float m_y, m_rx, m_rz, m_in;
        };
        static constexpr Cut cuts[] = { { 0.052f, 0.018f, 0.024f, 0.0f },    { 0.032f, 0.022f, 0.032f, 0.0f },
                                        { 0.006f, 0.022f, 0.040f, 0.001f },  { -0.022f, 0.019f, 0.039f, 0.004f },
                                        { -0.044f, 0.016f, 0.033f, 0.010f }, { -0.058f, 0.009f, 0.020f, 0.016f } };
        std::vector<Ring> rs;
        for ( size_t k = std::size( cuts ); k-- > 0; )
        {
            if ( lvl == 1 && ( k == 1 || k == 3 ) ) continue;
            rs.push_back( { y + cuts[k].m_y, cuts[k].m_rx, cuts[k].m_rz, z, -sx * cuts[k].m_in } );
        }
        lathe( rs, x, skin, q( 9, 5, 4, 4 ), true, 0.8f, true );
        m.limb( V( x - sx * 0.008f, y + 0.026f, z + 0.026f ), V( x - sx * 0.02f, y - 0.022f, z + 0.048f ), 0.0135f, 0.0095f,
                q( 6, 4, 4, 3 ), skin, {}, lvl == 0 ? 1 : 0 );
    };
    // The arm's axis at the shoulder: inside the torso's edge, the deltoid rounding out over it (all over about 0.42 m
    // a man, 0.37 m a woman). Below it hangs close, clear of the hips, the forearm a little forward.
    const float thick = ( f ? 0.88f : 1.0f ) + ( wideTop ? 0.1f : 0.0f );
    const float armX = f ? 0.142f : 0.163f, clear = f ? 0.016f : 0.0f;
    const float handX = armX + 0.040f + clear, handZ = 0.064f;
    const int   armN = q( 11, 6, 5, 4 );
    for ( int side = 0; side < 2; ++side )
    {
        const float  sx = side == 0 ? -1.0f : 1.0f, x = sx * armX;
        const size_t first = m.vertexCount();
        const bool   bent = both || ( side == 1 && ( L.m_umbrella || L.m_carry == CarryE::STICK || L.m_carry == CarryE::TOOL ) );
        const Color  cover = sleeve == 0 ? skin : sleeveColor;
        const float  up = sleeve == 0 ? 0.0f : 0.005f;
        // A ring of the arm: its height, how far out of the shoulder's axis, its radius, how far forward.
        auto at = [&]( float y, float out, float r, float z ) { return Ring{ y, r * thick, r * 1.06f * thick, z, sx * out }; };
        // The deltoid, from inside the torso out and down: a round cap, no edge on the shoulder.
        const Ring deltoid[5] = { at( 1.448f, -0.060f, 0.010f, 0 ), at( 1.441f, -0.045f, 0.025f + up, 0 ),
                                  at( 1.427f, -0.029f, 0.036f + up, 0 ), at( 1.408f, -0.013f, 0.044f + up, 0 ),
                                  at( 1.378f, 0.000f, 0.048f + up, 0 ) };
        // The deltoid's rings, from below, after what hangs under it.
        auto capped = [&]( std::vector<Ring> rs )
        {
            if ( lvl == 0 )
                for ( int i = 4; i >= 0; --i ) rs.push_back( deltoid[i] );
            else
                for ( int i : { 4, 1 } ) rs.push_back( deltoid[i] );
            return rs;
        };
        if ( bent )
        {
            // Out in front, the hand at the height of the chest.
            const Vector3 to = V( x + sx * 0.03f, 1.08f, 0.2f ), joint = V( x + sx * 0.024f, 1.13f, 0.0f );
            if ( lvl < 2 ) lathe( capped( { at( 1.30f, 0.006f, 0.042f + up, 0 ) } ), x, cover, armN, false );
            rod( V( x, 1.38f, 0.0f ), joint, 0.043f * thick, 0.034f * thick, cover );
            rod( joint, to, 0.034f * thick, 0.026f, sleeve == 1 ? skin : cover );
            hand( to.x, to.y, to.z, sx );
        }
        else if ( sleeve == 3 )
        {
            // Wide hanging sleeves.
            const float w = mid || lvl == 2 ? 0.0f : 0.04f;
            lathe( capped( { { 0.80f, 0.045f, 0.095f, handZ, sx * 0.04f, w }, { 0.89f, 0.050f, 0.095f, 0.047f, sx * 0.035f, w },
                             { 0.98f, 0.052f, 0.088f, 0.03f, sx * 0.03f, w * 0.7f }, { ElbowY, 0.048f, 0.068f, 0, sx * 0.018f },
                             { 1.30f, 0.048f, 0.056f, 0, sx * 0.004f } } ),
                   x, sleeveColor, q( 16, 8, 6, 4 ), false );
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
            const float eo = 0.018f + clear * 0.5f;   // how far out the elbow is
            // From the wrist to just over the elbow, with rings on both sides of the joint so that it bends softly.
            std::vector<Ring> fore{ at( 0.83f, 0.038f + clear, wrist / thick, handZ - 0.006f ) };
            if ( lvl == 0 ) fore.push_back( at( 0.90f, 0.034f + clear, 0.028f, 0.048f ) );
            fore.push_back( at( 0.98f, 0.030f + clear, 0.035f, 0.030f ) );
            if ( lvl == 0 ) fore.push_back( at( 1.05f, 0.024f + clear * 0.7f, 0.037f, 0.015f ) );
            fore.push_back( at( ElbowY - 0.035f, eo + 0.002f, 0.033f, 0.004f ) );
            fore.push_back( at( ElbowY, eo, 0.031f, 0 ) );
            if ( sleeve == 1 )
            {
                // A short sleeve: it ends a hand above the elbow, standing off the arm, its edge rounded.
                lathe( capped( { at( 1.250f, 0.009f, 0.043f, 0 ), at( 1.262f, 0.008f, 0.050f, 0 ),
                                 at( 1.32f, 0.004f, 0.050f, 0 ) } ),
                       x, cover, armN, false );
                fore.push_back( at( ElbowY + 0.035f, eo - 0.002f, 0.033f, 0 ) );
                fore.push_back( at( 1.27f, 0.008f, 0.037f, 0 ) );
                lathe( fore, x, skin, armN, false );
            }
            else
            {
                if ( sleeve == 2 )
                    for ( size_t i = 1; i < fore.size(); ++i ) fore[i].m_rx += up, fore[i].m_rz += up;
                fore.push_back( at( ElbowY + 0.035f, eo - 0.002f, 0.033f + up, 0 ) );
                if ( lvl == 0 ) fore.push_back( at( 1.22f, 0.010f, 0.040f + up, 0 ) );
                fore.push_back( at( 1.32f, 0.003f, 0.046f + up, 0 ) );
                lathe( capped( fore ), x, cover, armN, false );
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
    // The head's outline at a height: a soft curve through those cuts.
    auto headAt = [&]( float y )
    {
        int k = 0;
        while ( k < 5 && y > head[k + 1].m_y ) ++k;
        const float t = clampf( ( y - head[k].m_y ) / ( head[k + 1].m_y - head[k].m_y ), 0.0f, 1.0f );
        const Ring &a = head[std::max( 0, k - 1 )], &b = head[k], &c = head[k + 1], &d = head[std::min( 6, k + 2 )];
        auto        curve = [&]( float Ring::*v )
        {
            const float m0 = ( c.*v - a.*v ) * 0.5f, m1 = ( d.*v - b.*v ) * 0.5f, t2 = t * t, t3 = t2 * t;
            const float got = ( 2 * t3 - 3 * t2 + 1 ) * b.*v + ( t3 - 2 * t2 + t ) * m0 * 0.8f + ( -2 * t3 + 3 * t2 ) * c.*v +
                              ( t3 - t2 ) * m1 * 0.8f;
            return clampf( got, std::min( b.*v, c.*v ) - 0.004f, std::max( b.*v, c.*v ) + 0.004f );
        };
        return Ring{ y, curve( &Ring::m_rx ), curve( &Ring::m_rz ), curve( &Ring::m_z ) };
    };
    // Where the face's front is at a place across and a height, standing off by lift: what is drawn on it lies on it.
    auto onFace = [&]( float x, float y, float lift )
    {
        const Ring  r = headAt( y );
        const float s = clampf( x / r.m_rx, -0.97f, 0.97f );
        return V( x, y, r.m_z + r.m_rz * std::sqrt( 1.0f - s * s ) + lift );
    };
    // The neck, running out into the shoulders below and into the head above.
    if ( lvl < 2 )
        lathe( { { 1.438f, ( f ? 0.068f : 0.082f ), 0.064f, -0.004f }, { 1.466f, ( f ? 0.048f : 0.058f ), 0.052f, -0.004f },
                 { 1.492f, ( f ? 0.038f : 0.047f ), 0.044f, -0.003f }, { 1.525f, ( f ? 0.036f : 0.044f ), 0.042f, 0.0f },
                 { 1.575f, ( f ? 0.038f : 0.046f ), 0.044f, 0.0f } },
               0.0f, skin, q( 11, 6, 6, 4 ), false );
    else
        rod( V( 0, 1.44f, -0.004f ), V( 0, 1.555f, 0.0f ), f ? 0.038f : 0.047f, f ? 0.036f : 0.044f, skin );
    // All from here to the hat is built at one size, then made larger about the neck: a child's head is larger still,
    // an old head is carried forward.
    const size_t  headFirst = m.vertexCount();
    const float   headK = L.m_child ? 1.24f : 1.06f;
    const Vector3 neck = V( 0, 1.53f, 0 ), stoop = V( 0, L.m_old ? -0.012f : 0.0f, L.m_old ? 0.022f : 0.0f );
    // A small oval on the face (an eye, a lens).
    auto oval = [&]( float cx, float cy, float rx, float ry, float lift, int n, Color c )
    {
        const size_t first = m.vertexCount();
        for ( int i = 0; i < n; ++i )
        {
            const float a = Tau * static_cast<float>( i ) / static_cast<float>( n ),
                        b = Tau * static_cast<float>( i + 1 ) / static_cast<float>( n );
            m.tri( onFace( cx, cy, lift ), onFace( cx + rx * std::cos( a ), cy + ry * std::sin( a ), lift ),
                   onFace( cx + rx * std::cos( b ), cy + ry * std::sin( b ), lift ), c );
        }
        m.smoothNormals( first, 60.0f );
    };
    if ( lvl == 0 || ( lvl == 1 && !mid ) )
    {
        // The nose, small and round.
        m.limb( V( 0, 1.647f, onFace( 0, 1.647f, -0.006f ).z ), V( 0, 1.612f, onFace( 0, 1.612f, 0.008f ).z ), 0.0055f, 0.012f,
                q( 7, 4, 4, 3 ), skin, {}, lvl == 0 ? 2 : 0 );
        const Color eye = { 38, 28, 24, 255 }, brow = scaleColor( L.m_hair, 0.6f ), lips = scaleColor( skin, 0.68f );
        for ( float sx : { -1.0f, 1.0f } )
        {
            oval( sx * 0.034f, 1.649f, 0.0115f, 0.0105f, 0.0022f, q( 9, 5, 4, 4 ), eye );
            // The brow, arched.
            const int n = lvl == 0 ? 3 : 1;
            for ( int i = 0; i < n; ++i )
            {
                const float u0 = static_cast<float>( i ) / static_cast<float>( n ), u1 = static_cast<float>( i + 1 ) / static_cast<float>( n );
                auto        p = [&]( float u, float h )
                { return onFace( sx * lerpf( 0.016f, 0.053f, u ), 1.668f + h + 0.004f * std::sin( PI * u ), 0.0024f ); };
                cloth( p( u0, 0 ), p( u1, 0 ), p( u1, 0.0072f ), p( u0, 0.0072f ), brow );
            }
            // The mouth, its corners a little up.
            for ( int i = 0; i < n; ++i )
            {
                const float u0 = static_cast<float>( i ) / static_cast<float>( n ), u1 = static_cast<float>( i + 1 ) / static_cast<float>( n );
                auto        p = [&]( float u, float h )
                { return onFace( sx * u * 0.027f, 1.566f + 0.009f * u * u + h * ( 1.0f - 0.4f * u ), 0.0022f ); };
                cloth( p( u0, 0 ), p( u1, 0 ), p( u1, 0.0075f ), p( u0, 0.0075f ), lips );
            }
        }
    }
    else if ( lvl == 1 )
        for ( float sx : { -1.0f, 1.0f } ) oval( sx * 0.035f, 1.649f, 0.008f, 0.011f, 0.004f, 4, Color{ 38, 28, 24, 255 } );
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
        const int    around = q( 22, 12, 9, 5 ), down = q( 7, 4, 3, 1 );
        const size_t first = m.vertexCount();
        auto         at = [&]( int i, int j )
        {
            const float a = Tau * static_cast<float>( i % around ) / static_cast<float>( around );   // 0 ahead
            // A parting: the hairline lies higher on one side of the forehead than on the other.
            const float low = lineAt( { front, flank, back, part, c }, a );
            const float crown = 1.758f + grow + lift;
            const float t = static_cast<float>( j ) / static_cast<float>( down );
            const float y = lerpf( crown, low, std::pow( t, 1.3f ) );   // closer rings at the top: a round crown
            // Over the crown a dome, not the skull's last cuts: they would end in a knob.
            constexpr float Dome = 1.69f;
            Ring            h = headAt( std::min( y, Dome ) );
            if ( y > Dome )
            {
                const float u = clampf( ( y - Dome ) / ( crown - Dome ), 0.0f, 1.0f ), round = std::sqrt( 1.0f - u * u );
                h.m_rx = ( h.m_rx + grow ) * round - grow, h.m_rz = ( h.m_rz + grow ) * round - grow;
            }
            // Below the ears it keeps its width and hangs free.
            const float free = y < 1.62f ? 1.0f : 0.0f;
            const float rx = std::max( h.m_rx, free * 0.092f ) + grow, rz = std::max( h.m_rz, free * 0.095f ) + grow;
            const float z = h.m_z * ( 1.0f - free );
            if ( j == 0 ) return V( 0.0f, crown, -0.01f );
            return V( std::sin( a ) * rx, y, z + std::cos( a ) * rz );
        };
        for ( int i = 0; i < around; ++i )
        {
            m.tri( at( i, 0 ), at( i + 1, 1 ), at( i, 1 ), c );   // the crown is one point
            for ( int j = 1; j < down; ++j ) m.quad( at( i, j ), at( i + 1, j ), at( i + 1, j + 1 ), at( i, j + 1 ), c );
        }
        m.smoothNormals( first, 75.0f );
    };
    const HeadE hd = L.m_head;
    const bool  covered = hd == HeadE::HEADSCARF || hd == HeadE::TURBAN || hd == HeadE::KEFFIYEH ||
                         hd == HeadE::USHANKA || hd == HeadE::CHULLO || hd == HeadE::SHAVED || hd == HeadE::KUFI;
    // A band of hair round a part of the head (angles from straight ahead).
    auto band = [&]( float y0, float y1, float from, float to, float grow, Color c, float narrow = 0.0f )
    {
        const bool wide = std::abs( to - from ) > 2.0f;
        const int  n = wide ? q( 18, 10, 4, 4 ) : q( 5, 3, 3, 3 ), rows = lvl == 0 ? 3 : 1;
        auto       p = [&]( int i, int j )
        {
            // (narrow: how far the upper edge draws in from its first end)
            const float up = static_cast<float>( j ) / static_cast<float>( rows );
            const float a = lerpf( from + ( to - from ) * narrow * up, to, static_cast<float>( i ) / static_cast<float>( n ) );
            const Ring  r = headAt( lerpf( y0, y1, static_cast<float>( j ) / static_cast<float>( rows ) ) );
            return V( std::sin( a ) * ( r.m_rx + grow ), r.m_y, r.m_z + std::cos( a ) * ( r.m_rz + grow ) );
        };
        const size_t first = m.vertexCount();
        for ( int i = 0; i < n; ++i )
            for ( int j = 0; j < rows; ++j ) cloth( p( i, j ), p( i + 1, j ), p( i + 1, j + 1 ), p( i, j + 1 ), c );
        m.smoothNormals( first, 70.0f );
    };
    // A lock or a braid from one point to another.
    auto lock = [&]( Vector3 a, Vector3 b, float r )
    { m.limb( a, b, r, r * 0.65f, q( 7, 5, 3, 3 ), L.m_hair, {}, mid ? 0 : 1 ); };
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
        if ( style == HairE::AFRO && bareHead ) ball( 0, 1.715f, -0.032f, 0.138f, 0.112f, 0.128f, L.m_hair );
        if ( style == HairE::CURLS && bareHead && lvl == 0 )
            for ( int i = 0; i < 11; ++i )
            {
                const float a = Tau * static_cast<float>( i ) / 11.0f;
                m.ball( V( std::sin( a ) * 0.082f, 1.732f + 0.01f * static_cast<float>( i % 2 ), std::cos( a ) * 0.075f - 0.02f ),
                        V( 0.036f, 0.032f, 0.036f ), L.m_hair, 1 );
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
        // Hair falling down the back, to a height: a soft mass with a rounded end.
        auto fall = [&]( float to, float wide )
        {
            lathe( { { to, 0.028f * wide, 0.010f, -depth - 0.014f }, { to + 0.022f, 0.062f * wide, 0.026f, -depth - 0.012f },
                     { 1.50f, 0.098f * wide, 0.042f, -0.084f }, { 1.56f, 0.107f * wide, 0.050f, -0.077f },
                     { 1.62f, 0.108f, 0.055f, -0.068f }, { 1.70f, 0.082f, 0.042f, -0.055f } },
                   0.0f, L.m_hair, q( 16, 10, 8, 4 ) );
        };
        auto bun = [&]()
        {
            if ( lvl < 2 ) ball( 0, bare ? 1.71f : 1.60f, -0.115f, 0.055f, 0.05f, 0.048f, L.m_hair );
        };
        if ( longHair && cutNo == 1 && style != HairE::STRAIGHT )
        {
            // A ponytail.
            shell( 1.716f, 1.645f, 1.59f, grow - 0.004f, L.m_hair, lift * 0.5f );
            lathe( { { 1.385f, 0.006f, 0.006f, -0.152f }, { 1.43f, 0.022f, 0.021f, -0.153f }, { 1.52f, 0.038f, 0.036f, -0.145f },
                     { 1.60f, 0.033f, 0.034f, -0.13f }, { 1.66f, 0.024f, 0.028f, -0.11f } },
                   0.0f, L.m_hair, q( 12, 8, 7, 3 ) );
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
        // The hair before the ears, ending in a point.
        if ( lvl == 0 && !( f && !longHair && cutNo == 0 ) )
            for ( float sx : { -1.0f, 1.0f } )
                m.limb( V( sx * 0.092f, 1.668f, 0.034f ), V( sx * 0.091f, 1.606f, 0.034f ), 0.011f, 0.004f, 6, L.m_hair, {}, 1 );
    }
    // The beard, in the hair's colour; a short one shows the skin through.
    if ( L.m_beard != BeardE::NONE && !L.m_child && lvl < 2 )
    {
        const bool  shortOne = L.m_beard == BeardE::SHORT;
        const Color bc = shortOne ? lerpColor( skin, L.m_hair, 0.62f ) : L.m_hair;
        auto        moustache = [&]( float wide )
        {
            for ( float sx : { -1.0f, 1.0f } )
                m.limb( onFace( 0.0f, 1.590f, 0.002f ), onFace( sx * wide, 1.580f, 0.0f ), 0.0085f, 0.0035f, q( 7, 5, 4, 3 ), bc,
                        {}, mid ? 0 : 1 );
        };
        if ( L.m_beard == BeardE::FULL || shortOne )
        {
            band( 1.524f, 1.562f, -1.9f, 1.9f, shortOne ? 0.004f : 0.012f, bc );
            for ( float sx : { -1.0f, 1.0f } ) band( 1.562f, 1.63f, sx * 1.0f, sx * 1.75f, shortOne ? 0.003f : 0.008f, bc, 0.7f );
            moustache( 0.036f );
            if ( !shortOne ) ball( 0, 1.522f, 0.062f, 0.048f, 0.034f, 0.039f, bc );
        }
        else if ( L.m_beard == BeardE::GOATEE )
        {
            ball( 0, 1.535f, 0.078f, 0.027f, 0.028f, 0.022f, bc );
            moustache( 0.03f );
        }
        else
            moustache( 0.042f );
    }
    // Glasses: round frames about the eyes, or dark panes.
    if ( L.m_glasses != GlassesE::NONE && lvl < 2 )
    {
        const bool  dark = L.m_glasses == GlassesE::SUNGLASSES;
        const Color frame = { 34, 30, 32, 255 };
        const float z = 0.112f;
        for ( float sx : { -1.0f, 1.0f } )
        {
            const int n = q( 14, 8, 6, 4 );
            auto      p = [&]( int i, float k )
            {
                const float a = Tau * static_cast<float>( i ) / static_cast<float>( n );
                const float x = sx * 0.035f + std::cos( a ) * 0.0235f * k;
                return V( x, 1.649f + std::sin( a ) * 0.0185f * k, z - std::max( 0.0f, std::abs( x ) - 0.012f ) * 0.18f );
            };
            for ( int i = 0; i < n; ++i )
                if ( dark )
                    m.tri( V( sx * 0.035f, 1.649f, z - 0.004f ), p( i, 1.0f ), p( i + 1, 1.0f ), frame );
                else
                    cloth( p( i, 0.82f ), p( i + 1, 0.82f ), p( i + 1, 1.05f ), p( i, 1.05f ), frame );
            if ( lvl == 0 ) m.tube( V( sx * 0.058f, 1.657f, z - 0.008f ), V( sx * 0.101f, 1.648f, 0.004f ), 0.003f, 4, frame );
        }
        m.tube( V( -0.013f, 1.656f, z ), V( 0.013f, 1.656f, z ), 0.0028f, 4, frame );
    }
    const Color hc = L.m_headColor;
    // A brim round the head with a rounded edge, and a crown on it.
    const int hatN = q( 28, 16, 10, 5 );
    auto      brim = [&]( float y, float r, Color c )
    {
        lathe( { { y - 0.001f, r * 0.96f, r * 0.96f, 0 }, { y + 0.006f, r, r, 0 }, { y + 0.013f, r * 0.96f, r * 0.96f, 0 } }, 0.0f,
               c, hatN, true, 1.0f, lvl == 0 );
    };
    auto crown = [&]( float y, float r, float h, Color c )
    {
        lathe( { { y, r, r * 1.04f, -0.004f }, { y + h * 0.5f, r * 0.96f, r, -0.005f }, { y + h * 0.78f, r * 0.89f, r * 0.93f, -0.006f },
                 { y + h * 0.93f, r * 0.74f, r * 0.78f, -0.007f }, { y + h, r * 0.45f, r * 0.48f, -0.008f } },
               0.0f, c, q( 26, 16, 10, 5 ), true, 1.0f, lvl == 0 );
    };
    // The peak of a cap: curved round the forehead and down at its sides.
    auto peak = [&]( float y, float reach, float len, Color c )
    {
        const int    n = q( 14, 8, 4, 3 );
        const size_t first = m.vertexCount();
        auto         p = [&]( int i, bool outer, float lower )
        {
            const float t = 2.0f * static_cast<float>( i ) / static_cast<float>( n ) - 1.0f, a = t * 0.82f;
            const float grow = outer ? len * std::cos( a * 1.75f ) : 0.0f;
            return V( std::sin( a ) * ( 0.108f + grow * 0.25f ), y - 0.02f * t * t - ( outer ? 0.008f : 0.0f ) - lower,
                      std::cos( a ) * reach + grow );
        };
        for ( int i = 0; i < n; ++i )
        {
            cloth( p( i, false, 0 ), p( i + 1, false, 0 ), p( i + 1, true, 0 ), p( i, true, 0 ), c );
            cloth( p( i, false, 0.008f ), p( i, true, 0.008f ), p( i + 1, true, 0.008f ), p( i + 1, false, 0.008f ), c );
            cloth( p( i, true, 0 ), p( i + 1, true, 0 ), p( i + 1, true, 0.008f ), p( i, true, 0.008f ), c );
        }
        m.smoothNormals( first, 60.0f );
    };
    switch ( hd )
    {
    case HeadE::CAP:
        shell( 1.712f, 1.695f, 1.67f, 0.017f, hc );
        peak( 1.718f, 0.114f, 0.072f, scaleColor( hc, 0.85f ) );
        if ( lvl == 0 ) ball( 0, 1.775f, -0.01f, 0.012f, 0.007f, 0.012f, scaleColor( hc, 0.85f ) );
        break;
    case HeadE::HAT:
        brim( 1.712f, 0.2f, hc );
        crown( 1.72f, 0.108f, 0.1f, hc );
        if ( lvl == 0 ) torus( 0.0f, 1.734f, -0.004f, 0.106f, 0.11f, 0.008f, 0.0f, scaleColor( hc, 0.65f ) );
        break;
    case HeadE::COWBOY:
        // The wide brim turned up at its sides.
        lathe( { { 1.716f, 0.22f, 0.21f, 0 }, { 1.722f, 0.255f, 0.228f, 0 }, { 1.738f, 0.265f, 0.205f, 0 } }, 0.0f, hc, hatN, true,
               1.0f, lvl == 0 );
        crown( 1.72f, 0.106f, 0.12f, hc );
        lathe( { { 1.732f, 0.108f, 0.113f, -0.004f }, { 1.758f, 0.106f, 0.111f, -0.004f } }, 0.0f, scaleColor( hc, 0.6f ),
               q( 26, 16, 10, 5 ), false );
        break;
    case HeadE::HARDHAT:
        lathe( { { 1.70f, 0.12f, 0.128f, -0.004f }, { 1.73f, 0.116f, 0.123f, -0.005f }, { 1.757f, 0.103f, 0.11f, -0.006f },
                 { 1.778f, 0.082f, 0.088f, -0.007f }, { 1.794f, 0.052f, 0.056f, -0.008f }, { 1.802f, 0.012f, 0.012f, -0.008f } },
               0.0f, hc, q( 26, 16, 10, 5 ) );
        brim( 1.702f, 0.14f, hc );
        if ( lvl == 0 ) m.limb( V( 0, 1.775f, 0.086f ), V( 0, 1.806f, -0.005f ), 0.012f, 0.014f, 8, hc, {}, 2 );
        break;
    case HeadE::BOWLER:
        ball( 0, 1.745f, -0.004f, 0.112f, 0.085f, 0.116f, hc );
        brim( 1.715f, 0.165f, hc );
        break;
    case HeadE::BERET:
        ball( 0.028f, 1.758f, -0.008f, 0.148f, 0.04f, 0.138f, hc );
        torus( 0.004f, 1.738f, -0.008f, 0.098f, 0.104f, 0.01f, 0.0f, hc );
        break;
    case HeadE::CONICAL:
        lathe( { { 1.695f, 0.265f, 0.265f, 0 }, { 1.702f, 0.282f, 0.282f, 0 }, { 1.74f, 0.218f, 0.218f, 0 },
                 { 1.782f, 0.148f, 0.148f, 0 }, { 1.825f, 0.066f, 0.066f, 0 }, { 1.852f, 0.012f, 0.012f, 0 } },
               0.0f, hc, hatN, false );
        break;
    case HeadE::STRAW:
        brim( 1.712f, 0.27f, hc );
        crown( 1.72f, 0.102f, 0.085f, hc );
        lathe( { { 1.728f, 0.105f, 0.108f, -0.004f }, { 1.75f, 0.103f, 0.106f, -0.004f } }, 0.0f, acc, q( 26, 16, 10, 5 ), false );
        break;
    case HeadE::TURBAN:
        // Round wound folds, crossing over the brow.
        ball( 0, 1.742f, -0.006f, 0.118f, 0.085f, 0.124f, hc );
        lathe( { { 1.672f, 0.102f, 0.11f, -0.004f }, { 1.686f, 0.115f, 0.122f, -0.004f }, { 1.712f, 0.118f, 0.125f, -0.004f },
                 { 1.732f, 0.108f, 0.115f, -0.004f } },
               0.0f, scaleColor( hc, 0.88f ), q( 26, 16, 10, 5 ), false );
        torus( 0.0f, 1.714f, -0.004f, 0.102f, 0.11f, 0.022f, 0.26f, hc );
        if ( !mid && lvl < 2 )
        {
            torus( 0.0f, 1.722f, -0.006f, 0.100f, 0.108f, 0.021f, -0.26f, scaleColor( hc, 0.94f ) );
            torus( 0.0f, 1.766f, -0.008f, 0.076f, 0.082f, 0.018f, 0.14f, hc );
        }
        break;
    case HeadE::HEADSCARF:
        shell( 1.71f, 1.54f, 1.49f, 0.02f, hc );
        lathe( { { 1.43f, 0.03f, 0.012f, -0.10f }, { 1.46f, 0.074f, 0.032f, -0.09f }, { 1.52f, 0.092f, 0.043f, -0.08f },
                 { 1.58f, 0.095f, 0.045f, -0.072f } },
               0.0f, hc, q( 16, 10, 8, 4 ) );
        break;
    case HeadE::USHANKA:
    case HeadE::CHULLO:
        shell( 1.70f, 1.67f, 1.62f, 0.024f, hc );
        for ( float sx : { -1.0f, 1.0f } ) ball( sx * 0.111f, 1.622f, -0.008f, 0.02f, 0.075f, 0.058f, hd == HeadE::CHULLO ? acc : hc );
        if ( hd == HeadE::CHULLO )
        {
            torus( 0.0f, 1.73f, -0.006f, 0.108f, 0.118f, 0.012f, 0.0f, acc );
            ball( 0, 1.80f, -0.01f, 0.03f, 0.032f, 0.03f, acc );
        }
        else
        {
            lathe( { { 1.71f, 0.122f, 0.132f, -0.004f }, { 1.74f, 0.126f, 0.135f, -0.004f }, { 1.775f, 0.11f, 0.117f, -0.006f },
                     { 1.797f, 0.082f, 0.087f, -0.008f }, { 1.806f, 0.04f, 0.044f, -0.008f } },
                   0.0f, hc, q( 24, 14, 10, 5 ) );
        }
        break;
    case HeadE::FEZ:
        lathe( { { 1.722f, 0.09f, 0.095f, -0.004f }, { 1.818f, 0.071f, 0.075f, -0.008f }, { 1.83f, 0.064f, 0.068f, -0.008f },
                 { 1.834f, 0.05f, 0.054f, -0.008f } },
               0.0f, hc, q( 24, 14, 10, 5 ) );
        m.tube( V( 0, 1.834f, -0.008f ), V( 0.058f, 1.83f, -0.018f ), 0.004f, 4, Color{ 30, 30, 30, 255 } );
        ball( 0.063f, 1.79f, -0.019f, 0.012f, 0.038f, 0.012f, Color{ 30, 30, 30, 255 } );
        break;
    case HeadE::KUFI: shell( 1.718f, 1.70f, 1.68f, 0.012f, hc ); break;
    case HeadE::KEFFIYEH:
        shell( 1.705f, 1.57f, 1.52f, 0.018f, hc );
        torus( 0.0f, 1.734f, -0.006f, 0.106f, 0.116f, 0.011f, 0.0f, Color{ 30, 30, 32, 255 } );
        for ( float sx : { -1.0f, 1.0f } ) ball( sx * 0.108f, 1.52f, -0.012f, 0.018f, 0.098f, 0.058f, hc );
        break;
    case HeadE::BEANIE:
        shell( 1.70f, 1.665f, 1.645f, 0.02f, hc );
        torus( 0.0f, 1.69f, -0.004f, 0.103f, 0.112f, 0.012f, 0.0f, scaleColor( hc, 0.9f ) );
        break;
    case HeadE::FLATCAP:
        ball( 0, 1.74f, 0.012f, 0.116f, 0.038f, 0.128f, hc );
        peak( 1.724f, 0.112f, 0.042f, scaleColor( hc, 0.85f ) );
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
            for ( float y : { 1.528f, 1.542f, 1.565f, 1.595f, 1.625f, 1.655f, 1.685f, 1.712f, 1.735f, 1.748f, 1.755f } )
                rows.push_back( headAt( y ) );
        else if ( lvl == 1 && !mid )
            for ( float y : { 1.528f, 1.56f, 1.605f, 1.66f, 1.715f, 1.755f } ) rows.push_back( headAt( y ) );
        else if ( lvl == 1 )
            rows = { head[0], { 1.565f, 0.078f * jaw, 0.085f, 0.010f }, head[3], { 1.718f, 0.082f, 0.092f, -0.006f } };
        else
            rows = { { 1.548f, 0.07f * jaw, 0.075f, 0.012f }, head[4] };
        const int     n = q( 20, 12, 8, 5 );
        const Vector3 crownPoint = V( 0.0f, lvl == 2 ? 1.755f : 1.764f, -0.01f ), chin = V( 0.0f, rows.front().m_y - 0.012f, rows.front().m_z );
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
            m.tri( crownPoint, at( i + 1, apex ), at( i, apex ), hi[u] >= apex && lo[u] < apex - 1e-4f ? c : skin );
            m.tri( chin, at( i, bottom ), at( i + 1, bottom ), skin );
        }
        m.smoothNormals( first, 75.0f );
    }
    // The ears, where no hair and no flap hangs over them.
    if ( lvl == 0 || ( lvl == 1 && !mid ) )
    {
        float low = 2.0f;
        for ( const Cover &k : covers ) low = std::min( low, k.m_flank );
        if ( low > 1.625f )
            for ( float sx : { -1.0f, 1.0f } ) m.ball( V( sx * 0.094f, 1.622f, -0.004f ), V( 0.012f, 0.026f, 0.018f ), skinDark, lvl == 0 ? 1 : 0 );
    }
    m.scaleSince( headFirst, neck, headK, stoop );

    // What is carried (what rides on the head moves with it).
    const size_t loadFirst = m.vertexCount();
    switch ( L.m_carry )
    {
    case CarryE::BAG:
        box( 0.235f, 0.95f, 0.0f, 0.045f, 0.1f, 0.12f, scaleColor( acc, 0.9f ) );
        m.tube( V( -0.085f, 1.47f, 0.0f ), V( 0.235f, 1.04f, 0.0f ), 0.012f, q( 7, 5, 4, 4 ), scaleColor( acc, 0.7f ) );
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
        lathe( { { 1.73f, 0.11f, 0.11f, 0 }, { 1.76f, 0.145f, 0.145f, 0 }, { 1.80f, 0.17f, 0.17f, 0 }, { 1.89f, 0.2f, 0.2f, 0 } }, 0.0f,
               Color{ 156, 112, 62, 255 }, q( 24, 14, 10, 4 ) );
        if ( lvl == 0 ) torus( 0.0f, 1.89f, 0.0f, 0.195f, 0.195f, 0.012f, 0.0f, Color{ 130, 92, 50, 255 } );
        ball( 0, 1.89f, 0, 0.175f, 0.075f, 0.175f, acc );
        break;
    case CarryE::BUNDLE:
        ball( 0, 1.86f, 0, 0.22f, 0.14f, 0.18f, L.m_accent );
        lathe( { { 1.75f, 0.1f, 0.1f, 0 }, { 1.79f, 0.095f, 0.095f, 0 } }, 0.0f, Color{ 120, 90, 60, 255 }, q( 20, 12, 8, 4 ) );
        break;
    case CarryE::JAR:
        lathe( { { 1.755f, 0.07f, 0.07f, 0 }, { 1.79f, 0.112f, 0.112f, 0 }, { 1.83f, 0.135f, 0.135f, 0 }, { 1.87f, 0.146f, 0.146f, 0 },
                 { 1.91f, 0.14f, 0.14f, 0 }, { 1.95f, 0.108f, 0.108f, 0 }, { 1.98f, 0.065f, 0.065f, 0 }, { 2.015f, 0.062f, 0.062f, 0 },
                 { 2.04f, 0.075f, 0.075f, 0 } },
               0.0f, Color{ 176, 100, 62, 255 }, q( 24, 14, 10, 4 ) );
        break;
    case CarryE::CAMERA:
        box( 0, 1.17f, depth + 0.062f, 0.052f, 0.036f, 0.024f, Color{ 34, 34, 36, 255 } );
        ball( 0, 1.17f, depth + 0.09f, 0.022f, 0.022f, 0.02f, Color{ 90, 100, 120, 255 } );
        for ( float sx : { -1.0f, 1.0f } )
            m.tube( V( sx * 0.045f, 1.2f, depth + 0.062f ), V( sx * 0.075f, 1.445f, 0.058f ), 0.006f, 4, Color{ 34, 34, 36, 255 } );
        break;
    case CarryE::TOOL:
        m.tube( V( armX + 0.03f, 0.95f, 0.26f ), V( armX + 0.02f, 1.75f, -0.34f ), 0.018f, q( 8, 6, 4, 4 ), Color{ 130, 98, 62, 255 } );
        box( armX + 0.02f, 1.74f, -0.38f, 0.085f, 0.055f, 0.012f, Color{ 110, 112, 118, 255 } );
        break;
    case CarryE::PRAM:
    {
        const Color frame = { 60, 60, 66, 255 };
        box( 0, 0.70f, 0.66f, 0.19f, 0.11f, 0.27f, acc );
        ball( 0, 0.86f, 0.55f, 0.19f, 0.13f, 0.14f, scaleColor( acc, 0.8f ) );
        m.tube( V( -0.19f, 1.08f, 0.24f ), V( 0.19f, 1.08f, 0.24f ), 0.013f, q( 8, 6, 4, 4 ), frame );
        for ( float sx : { -0.19f, 0.19f } )
        {
            m.tube( V( sx, 1.08f, 0.24f ), V( sx, 0.14f, 0.80f ), 0.012f, q( 6, 5, 3, 3 ), frame );
            m.tube( V( sx, 0.68f, 0.48f ), V( sx, 0.14f, 0.40f ), 0.012f, q( 6, 5, 3, 3 ), frame );
            for ( float z : { 0.40f, 0.80f } )
                m.tube( V( sx - 0.02f, 0.11f, z ), V( sx + 0.02f, 0.11f, z ), 0.085f, q( 18, 12, 8, 5 ), Color{ 30, 30, 32, 255 }, {},
                        true );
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
    case CarryE::STICK: m.tube( V( armX + 0.03f, 0.0f, 0.2f ), V( armX + 0.03f, 1.5f, 0.2f ), 0.018f, q( 8, 6, 4, 4 ), Color{ 110, 80, 52, 255 } ); break;
    default: break;
    }
    if ( L.m_carry == CarryE::BASKET || L.m_carry == CarryE::BUNDLE || L.m_carry == CarryE::JAR )
        m.scaleSince( loadFirst, neck, headK, stoop );
    if ( L.m_umbrella )
    {
        const float x = armX + 0.03f;
        m.tube( V( x, 1.05f, 0.2f ), V( x, 2.1f, 0.2f ), 0.01f, q( 7, 5, 4, 3 ), Color{ 40, 40, 44, 255 } );
        static const Color umbrellas[] = { { 200, 50, 50, 255 }, { 40, 70, 150, 255 },  { 40, 40, 44, 255 },
                                           { 220, 190, 50, 255 }, { 50, 130, 80, 255 }, { 210, 120, 40, 255 } };
        lathe( { { 1.93f, 0.52f, 0.52f, 0.2f }, { 1.978f, 0.458f, 0.458f, 0.2f }, { 2.02f, 0.38f, 0.38f, 0.2f },
                 { 2.056f, 0.29f, 0.29f, 0.2f }, { 2.084f, 0.19f, 0.19f, 0.2f }, { 2.102f, 0.085f, 0.085f, 0.2f },
                 { 2.108f, 0.012f, 0.012f, 0.2f } },
               x, umbrellas[( top.r + top.g + top.b ) % 6], q( 28, 18, 10, 6 ), false );
    }
    if ( L.m_rocker.m_on ) buildRockerExtras( L, m, detail );
}

}   // namespace sunstreak
