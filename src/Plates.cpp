/**
 * @file Plates.cpp
 * @brief Reading data/plates.txt and choosing the plate of a car.
 * @author Rene Weller
 */
#include "Plates.h"

#include "Data.h"
#include "Rng.h"

#include <algorithm>
#include <cstdlib>
#include <map>

namespace sunstreak
{

namespace
{

int g_errors = 0;   ///< wrong lines at the last read

/** @brief A weighted list that belongs somewhere (letters, code, visitors). */
struct PlateList
{
    LifeScene                                m_where;     ///< where it holds
    std::vector<std::pair<std::string, int>> m_items;     ///< codes or countries and their weights
    std::string                              m_letters;   ///< letters: the Latin ones
    std::vector<std::string>                 m_script;    ///< and those of the country's own script
};

/** @brief The whole of data/plates.txt. */
struct PlateData
{
    std::vector<PlateStyle>  m_styles;     ///< the plate lines
    std::vector<PlateList>   m_letters;    ///< the letter lines
    std::vector<PlateList>   m_codes;      ///< the code lines
    std::vector<PlateList>   m_visitors;   ///< the visitor lines
    std::vector<std::string> m_never;      ///< the forbidden groups
    /** @brief The codes of every place of a country, together: for where no line says. */
    std::map<std::string, std::vector<std::pair<std::string, int>>> m_pool;
};

/**
 * @brief A colour written RRGGBB.
 * @param[in]  hex  the word
 * @param[out] out  the colour
 * @return false if it is none
 */
bool parseColor( const std::string &hex, Color &out )
{
    if ( hex.size() != 6 || hex.find_first_not_of( "0123456789ABCDEFabcdef" ) != std::string::npos ) return false;
    const unsigned long v = std::strtoul( hex.c_str(), nullptr, 16 );
    out = Color{ static_cast<unsigned char>( v >> 16 ), static_cast<unsigned char>( v >> 8 ),
                 static_cast<unsigned char>( v ), 255 };
    return true;
}

/**
 * @brief Splits "NAME:N NAME:N": a name may have blanks, the weight follows its colon (1 without).
 * @param[in]  text  the field
 * @param[out] out   names and weights
 * @return false if a weight is wrong
 */
bool parseWeights( const std::string &text, std::vector<std::pair<std::string, int>> &out )
{
    std::string name;
    bool        ok = true;
    for ( const std::string &word : splitLine( text, ' ' ) )
    {
        const size_t colon = word.rfind( ':' );
        if ( colon == std::string::npos )
        {
            name += ( name.empty() ? "" : " " ) + word;
            continue;
        }
        name += ( name.empty() ? "" : " " ) + word.substr( 0, colon );
        const int weight = std::atoi( word.c_str() + colon + 1 );
        ok = ok && weight > 0 && !name.empty();
        if ( weight > 0 ) out.emplace_back( name, weight );
        name.clear();
    }
    if ( !name.empty() ) out.emplace_back( name, 1 );
    return ok && !out.empty();
}

/**
 * @brief One entry of the DECOR field.
 * @param[in]  words  its words
 * @param[out] d      the entry
 * @return false if it cannot be read
 */
bool parseDecor( const std::vector<std::string> &words, PlateDecor &d )
{
    static const char *const sides[] = { "left", "right", "top", "bottom", "corner" };
    auto                     side = [&]( size_t i )
    {
        for ( int k = 0; k < 5 && i < words.size(); ++k )
            if ( words[i] == sides[k] )
            {
                d.m_side = static_cast<PlateSideE>( k );
                return true;
            }
        return false;
    };
    auto colour = [&]( size_t i, Color &c ) { return i < words.size() && parseColor( words[i], c ); };
    const std::string &head = words[0];
    if ( head == "band" )
    {
        d.m_type = PlateDecorE::BAND;
        if ( !side( 1 ) || !colour( 2, d.m_color ) ) return false;
        for ( size_t i = 3; i < words.size(); ++i )
        {
            if ( words[i] == "stars" )
                d.m_stars = true;
            else if ( words[i] == "ink" )
            {
                if ( !colour( ++i, d.m_ink ) ) return false;
            }
            else
                d.m_text += ( d.m_text.empty() ? "" : " " ) + words[i];
        }
        return true;
    }
    if ( head == "code" )
    {
        d.m_type = PlateDecorE::CODE;
        return words.size() == 2 && side( 1 );
    }
    if ( head == "flag" || head == "shield" )
    {
        d.m_type = head == "flag" ? PlateDecorE::FLAG : PlateDecorE::SHIELD;
        if ( !side( 1 ) ) return false;
        size_t i = 2;
        if ( head == "flag" && i < words.size() && ( words[i] == "H" || words[i] == "V" ) )
            d.m_vertical = words[i++] == "V";
        for ( ; i < words.size(); ++i )
        {
            Color c;
            if ( !colour( i, c ) ) return false;
            d.m_colors.push_back( c );
        }
        return !d.m_colors.empty();
    }
    if ( head == "line" )
    {
        d.m_type = PlateDecorE::STRIPE;
        return words.size() == 3 && side( 1 ) && colour( 2, d.m_color );
    }
    if ( head == "seal" )
    {
        d.m_type = PlateDecorE::SEAL;
        return words.size() == 3 && colour( 1, d.m_color ) && colour( 2, d.m_color2 );
    }
    if ( head == "tuv" )
    {
        d.m_type = PlateDecorE::TUV;
        return words.size() == 1;
    }
    if ( head == "sticker" )
    {
        d.m_type = PlateDecorE::STICKER;
        return words.size() == 3 && side( 1 ) && colour( 2, d.m_color );
    }
    if ( head == "motif" )
    {
        d.m_type = PlateDecorE::MOTIF;
        static const char *const motifs[] = { "sun", "mountain", "palm", "tree", "wave", "star", "maple", "cactus",
                                              "hills" };
        if ( words.size() != 3 || !colour( 2, d.m_color ) ) return false;
        d.m_text = words[1];
        return std::find( std::begin( motifs ), std::end( motifs ), words[1] ) != std::end( motifs );
    }
    d.m_type = head == "emboss" ? PlateDecorE::EMBOSS : PlateDecorE::NOFRONT;
    return words.size() == 1 && ( head == "emboss" || head == "nofront" );
}

/**
 * @brief A "plate" line after its WHERE.
 * @param[in]  f  the fields
 * @param[out] s  the style
 * @return false if a field is wrong
 */
bool parseStyle( const std::vector<std::string> &f, PlateStyle &s )
{
    if ( f.size() < 4 ) return false;
    bool ok = parseWeights( f[1], s.m_patterns );
    static const char *const shapes[] = { "long", "wide", "half", "cn", "square", "small" };
    const auto *const        shape = std::find( std::begin( shapes ), std::end( shapes ), f[2] );
    if ( shape == std::end( shapes ) ) return false;
    s.m_shape = static_cast<PlateShapeE>( shape - std::begin( shapes ) );
    bool                           hasRear = false, hasFace = false;
    const std::vector<std::string> c = splitLine( f[3], ' ' );
    for ( size_t i = 0; i + 1 < c.size(); i += 2 )
    {
        Color v;
        if ( !parseColor( c[i + 1], v ) ) return false;
        if ( c[i] == "face" )
            s.m_face = v, hasFace = true;
        else if ( c[i] == "rear" )
            s.m_rear = v, hasRear = true;
        else if ( c[i] == "ink" )
            s.m_ink = v;
        else if ( c[i] == "rim" )
            s.m_rim = v, s.m_hasRim = true;
        else if ( c[i] == "fade" )
            s.m_fade = v, s.m_hasFade = true;
        else
            return false;
    }
    ok = ok && hasFace && c.size() % 2 == 0;
    if ( !hasRear ) s.m_rear = s.m_face;
    static const char *const kinds[] = { "car", "truck", "taxi", "bus", "kei", "electric", "two-wheeler" };
    for ( size_t i = 4; i < f.size(); ++i )
    {
        const std::vector<std::string> head = splitLine( f[i], ' ' );
        if ( !head.empty() && ( head[0] == "for" || head[0] == "share" ) )
        {
            for ( size_t w = head[0] == "for" ? 1 : 0; w < head.size(); ++w )
            {
                if ( head[w] == "share" && w + 1 < head.size() )
                {
                    s.m_share = static_cast<float>( std::atof( head[++w].c_str() ) );
                    ok = ok && s.m_share > 0.0f;
                    continue;
                }
                const auto *const k = std::find( std::begin( kinds ), std::end( kinds ), head[w] );
                if ( k == std::end( kinds ) )
                    ok = false;
                else
                    s.m_kinds |= 1u << static_cast<unsigned>( k - std::begin( kinds ) );
            }
            continue;
        }
        for ( const std::string &entry : splitLine( f[i], ';' ) )
        {
            const std::vector<std::string> words = splitLine( entry, ' ' );
            if ( words.empty() ) continue;
            PlateDecor d;
            if ( parseDecor( words, d ) )
                s.m_decor.push_back( d );
            else
                ok = false;
        }
    }
    return ok;
}

/**
 * @brief The data, read once and again after the data was reloaded.
 * @return it
 */
const PlateData &data()
{
    static DataCache<PlateData> cache;
    return cache.get(
        []
        {
            g_errors = 0;
            PlateData out;
            for ( const std::string &line : dataLines( dataText( "plates.txt" ) ) )
            {
                std::vector<std::string> f = splitLine( line, '|' );
                if ( f.empty() ) continue;
                const size_t      blank = f[0].find( ' ' );
                const std::string key = f[0].substr( 0, blank );
                if ( key == "never" )
                {
                    for ( size_t i = 1; i < f.size(); ++i )
                        for ( const std::string &w : splitLine( f[i], ' ' ) ) out.m_never.push_back( w );
                    continue;
                }
                LifeScene where;
                if ( blank == std::string::npos || f.size() < 2 || !lifeParseWhere( f[0].substr( blank + 1 ), where ) )
                {
                    ++g_errors;
                    continue;
                }
                if ( key == "plate" )
                {
                    PlateStyle s;
                    s.m_where = where;
                    if ( parseStyle( f, s ) )
                        out.m_styles.push_back( s );
                    else
                        ++g_errors;
                    continue;
                }
                PlateList list;
                list.m_where = where;
                bool ok = false;
                if ( key == "letters" )
                {
                    list.m_letters = f[1];
                    std::erase( list.m_letters, ' ' );
                    ok = !list.m_letters.empty();
                    if ( f.size() > 2 )
                    {
                        const std::vector<std::string> w = splitLine( f[2], ' ' );
                        ok = ok && w.size() > 1 && w[0] == "script";
                        for ( size_t i = 1; i < w.size(); ++i ) list.m_script.push_back( w[i] );
                    }
                    if ( ok ) out.m_letters.push_back( list );
                }
                else if ( key == "code" )
                {
                    ok = parseWeights( f[1], list.m_items );
                    if ( ok ) out.m_codes.push_back( list );
                }
                else if ( key == "visitors" )
                {
                    ok = parseWeights( f[1], list.m_items );
                    for ( const auto &[name, weight] : list.m_items ) ok = ok && countryIndex( name.c_str() ) >= 0;
                    if ( ok ) out.m_visitors.push_back( list );
                }
                if ( !ok ) ++g_errors;
            }
            // A country's codes together: for its places without a line, and for its cars abroad.
            std::map<std::string, std::string> countryOfPlace;
            for ( int b = 0; b < biomeCount(); ++b )
            {
                const BiomeDef &d = biomeDef( static_cast<BiomeE>( b ) );
                if ( d.m_country && d.m_name ) countryOfPlace[d.m_name] = d.m_country;
            }
            for ( const PlateList &list : out.m_codes )
                for ( const std::string &place : list.m_where.m_places )
                {
                    const auto at = countryOfPlace.find( place );
                    if ( at == countryOfPlace.end() ) continue;
                    auto &pool = out.m_pool[at->second];
                    for ( const auto &[code, weight] : list.m_items )
                    {
                        const auto same = std::find_if( pool.begin(), pool.end(),
                                                        [&]( const auto &p ) { return p.first == code; } );
                        if ( same == pool.end() )
                            pool.emplace_back( code, weight );
                        else
                            same->second += weight;
                    }
                }
            return out;
        } );
}

/**
 * @brief How particular a line is to a car's home.
 * @param[in] where  the line's WHERE
 * @param[in] car    the car's home
 * @return 0 (not for it) .. 5 (its very place)
 */
int rank( const LifeScene &where, const PlateContext &car )
{
    LifeContext c;
    c.m_fleet = car.m_fleet;
    c.m_country = car.m_country;
    c.m_region = car.m_region;
    c.m_place = car.m_place;
    return lifeParticular( where, c );
}

/**
 * @brief The most particular of a list's lines for a car, the first of equals.
 * @param[in] lines  the lines
 * @param[in] car    the car's home
 * @return it, or nullptr
 */
const PlateList *best( const std::vector<PlateList> &lines, const PlateContext &car )
{
    const PlateList *found = nullptr;
    int              top = 0;
    for ( const PlateList &l : lines )
    {
        const int r = rank( l.m_where, car );
        if ( r > top ) top = r, found = &l;
    }
    return found;
}

/**
 * @brief One of a weighted list.
 * @param[in] items  names and weights
 * @param[in] roll   a number
 * @return the name (empty: the list is)
 */
std::string weighted( const std::vector<std::pair<std::string, int>> &items, uint64_t roll )
{
    int sum = 0;
    for ( const auto &item : items ) sum += item.second;
    if ( sum <= 0 ) return {};
    int at = static_cast<int>( roll % static_cast<uint64_t>( sum ) );
    for ( const auto &[name, weight] : items )
        if ( ( at -= weight ) < 0 ) return name;
    return items.back().first;
}

/** @brief The lines of the most particular scope that has one for a kind. */
struct Picked
{
    std::vector<int> m_lines;   ///< their indices
};

/**
 * @brief The plate lines that stand for a kind at a car's home.
 * @param[in] car    the home
 * @param[in] kinds  the wanted bits (0: the lines that name no kind)
 * @return them
 */
Picked pick( const PlateContext &car, uint32_t kinds )
{
    const PlateData &d = data();
    Picked           out;
    int              top = 0;
    for ( size_t i = 0; i < d.m_styles.size(); ++i )
    {
        const PlateStyle &s = d.m_styles[i];
        if ( kinds ? !( s.m_kinds & kinds ) : s.m_kinds != 0 ) continue;
        const int r = rank( s.m_where, car );
        if ( r == 0 || r < top ) continue;
        if ( r > top ) out.m_lines.clear(), top = r;
        out.m_lines.push_back( static_cast<int>( i ) );
    }
    return out;
}

/**
 * @brief The share of each picked line: the ones without one split what the others leave.
 * @param[in] p  the lines
 * @return per cent, a share per line
 */
std::vector<float> shares( const Picked &p )
{
    const PlateData &d = data();
    float            said = 0.0f;
    int              silent = 0;
    for ( int i : p.m_lines )
        if ( d.m_styles[static_cast<size_t>( i )].m_share < 0.0f )
            ++silent;
        else
            said += d.m_styles[static_cast<size_t>( i )].m_share;
    const float rest = silent ? std::max( 1.0f, 100.0f - said ) / static_cast<float>( silent ) : 0.0f;
    std::vector<float> out;
    for ( int i : p.m_lines )
    {
        const float s = d.m_styles[static_cast<size_t>( i )].m_share;
        out.push_back( s < 0.0f ? rest : s );
    }
    return out;
}

/**
 * @brief The line a car's plate is drawn from.
 * @param[in] car   its home
 * @param[in] kind  what it is (changed to ELECTRIC for the share of electric cars)
 * @param[in] seed  its number
 * @return the index, or -1
 */
int chooseStyle( const PlateContext &car, PlateKindE &kind, uint64_t seed )
{
    auto bit = []( PlateKindE k ) { return 1u << static_cast<unsigned>( k ); };
    if ( kind == PlateKindE::CAR )
    {   // Where electric cars have plates of their own, some cars are electric.
        const Picked electric = pick( car, bit( PlateKindE::ELECTRIC ) );
        if ( !electric.m_lines.empty() )
        {
            const float said = data().m_styles[static_cast<size_t>( electric.m_lines[0] )].m_share;
            if ( static_cast<float>( hash64( seed + 11 ) % 100 ) < ( said > 0.0f ? said : 20.0f ) )
            {
                kind = PlateKindE::ELECTRIC;
                return electric.m_lines[0];
            }
        }
    }
    Picked p = pick( car, bit( kind ) );
    if ( p.m_lines.empty() ) p = pick( car, 0 );
    if ( p.m_lines.empty() ) p = pick( car, bit( PlateKindE::CAR ) );
    else if ( kind == PlateKindE::CAR )
    {   // Lines that name no kind stand beside those that name cars, where they are as particular.
        const Picked plain = pick( car, 0 );
        if ( !plain.m_lines.empty() && plain.m_lines != p.m_lines )
        {
            const int a = rank( data().m_styles[static_cast<size_t>( plain.m_lines[0] )].m_where, car );
            const int b = rank( data().m_styles[static_cast<size_t>( p.m_lines[0] )].m_where, car );
            if ( a > b )
                p = plain;
            else if ( a == b )
                p.m_lines.insert( p.m_lines.end(), plain.m_lines.begin(), plain.m_lines.end() );
        }
    }
    if ( p.m_lines.empty() ) return -1;
    const std::vector<float> s = shares( p );
    float                    sum = 0.0f;
    for ( float v : s ) sum += v;
    float at = static_cast<float>( hash64( seed + 12 ) % 10000 ) / 10000.0f * sum;
    for ( size_t i = 0; i < s.size(); ++i )
        if ( ( at -= s[i] ) < 0.0f ) return p.m_lines[i];
    return p.m_lines.back();
}

/**
 * @brief Whether a group of letters is not given out.
 * @param[in] group  the letters
 * @return true if it holds one of the forbidden ones
 */
bool forbidden( const std::string &group )
{
    for ( const std::string &n : data().m_never )
        if ( n.size() >= 2 && group.find( n ) != std::string::npos ) return true;
    return false;
}

/**
 * @brief Whether a state of North America gives no plate for the front.
 * @param[in] region  its name
 * @return true if only the rear has one
 */
bool rearOnly( const char *region )
{
    static const char *const list[] = {
        "ALABAMA", "ARIZONA", "ARKANSAS", "DELAWARE", "FLORIDA", "GEORGIA", "INDIANA", "KANSAS", "KENTUCKY",
        "LOUISIANA", "MICHIGAN", "MISSISSIPPI", "NEW MEXICO", "NORTH CAROLINA", "OKLAHOMA", "PENNSYLVANIA",
        "SOUTH CAROLINA", "TENNESSEE", "WEST VIRGINIA", "ALBERTA", "SASKATCHEWAN", "NEW BRUNSWICK", "NOVA SCOTIA",
        "PRINCE EDWARD ISLAND", "QUEBEC", "NORTHWEST TERRITORIES", "YUKON", "NUNAVUT"
    };
    return region && std::find_if( std::begin( list ), std::end( list ),
                                   [&]( const char *s ) { return std::string( s ) == region; } ) != std::end( list );
}

/**
 * @brief Writes a pattern out.
 * @param[in]     pattern  the pattern
 * @param[in]     car      the car's home
 * @param[in]     seed     its number
 * @param[in,out] plate    the plate (its code drawn already)
 * @return false if a forbidden group came out
 */
bool write( const std::string &pattern, const PlateContext &car, uint64_t seed, Plate &plate )
{
    const PlateList  *letters = best( data().m_letters, car );
    const std::string latin = letters ? letters->m_letters : std::string( "ABCDEFGHJKLMNPRSTUVWXYZ" );
    std::string       line, group;
    plate.m_text = {};
    int      lines = 0;
    uint64_t n = 0;
    bool     ok = true;
    auto     roll = [&]() { return hash64( seed * 31 + ++n ); };
    auto     endGroup = [&]()
    {
        ok = ok && !forbidden( group );
        group.clear();
    };
    bool small = false;
    auto endLine = [&]()
    {
        if ( lines < 2 ) plate.m_text[static_cast<size_t>( lines++ )] = ( small ? std::string( 1, PlateSmall ) : "" ) + line;
        line.clear();
        small = false;
    };
    for ( size_t i = 0; i < pattern.size(); ++i )
    {
        const char c = pattern[i];
        if ( c == 'A' )
        {
            const char l = latin[roll() % latin.size()];
            line += l;
            group += l;
            continue;
        }
        endGroup();
        if ( c == '9' )
            line += static_cast<char>( '0' + roll() % 10 );
        else if ( c == '1' )
            line += static_cast<char>( '1' + roll() % 9 );
        else if ( c == '@' )
            line += plate.m_code;
        else if ( c == '~' )
        {
            if ( letters && !letters->m_script.empty() )
                line += letters->m_script[roll() % letters->m_script.size()];
            else
                line += latin[roll() % latin.size()];
        }
        else if ( c == '_' )
            line += ' ';
        else if ( c == '*' )
            line += PlateSeal;
        else if ( c == '/' )
            endLine();
        else if ( c == '$' )
        {
            std::string name = car.m_region ? car.m_region : car.m_country ? car.m_country : "";
            std::replace( name.begin(), name.end(), '_', ' ' );
            small = small || line.empty();
            line += name;
        }
        else if ( c == '\\' && i + 1 < pattern.size() )
            line += pattern[++i];
        else
            line += c;
    }
    endGroup();
    endLine();
    plate.m_lines = lines;
    return ok;
}

/**
 * @brief Fills in a plate from its line.
 * @param[in]     style  the line's index
 * @param[in]     car    the car's home
 * @param[in]     kind   what it is
 * @param[in]     seed   its number
 * @param[in]     year   the computer's year
 * @return the plate
 */
Plate fill( int style, const PlateContext &car, PlateKindE kind, uint64_t seed, int year )
{
    const PlateData  &d = data();
    const PlateStyle &s = plateStyle( style );
    Plate             p;
    p.m_style = style;
    p.m_shape = s.m_shape;
    p.m_country = car.m_country ? car.m_country : "";
    p.m_year = year + static_cast<int>( hash64( seed + 13 ) % 3 );
    p.m_month = 1 + static_cast<int>( hash64( seed + 14 ) % 12 );
    p.m_frontless = rearOnly( car.m_region );
    for ( const PlateDecor &deco : s.m_decor ) p.m_frontless = p.m_frontless || deco.m_type == PlateDecorE::NOFRONT;

    // The local code: the line of its place, region or country; else the country's codes together.
    const PlateList *codes = best( d.m_codes, car );
    if ( codes )
        p.m_code = weighted( codes->m_items, hash64( seed + 15 ) );
    else if ( car.m_country )
    {
        const auto pool = d.m_pool.find( car.m_country );
        if ( pool != d.m_pool.end() ) p.m_code = weighted( pool->second, hash64( seed + 15 ) );
    }
    const std::string pattern = s.m_patterns.empty() ? std::string( "AA_999" ) : weighted( s.m_patterns, hash64( seed + 16 ) );
    if ( p.m_code.empty() && pattern.find( '@' ) != std::string::npos )
    {   // No code known: two letters stand for it.
        const PlateList  *letters = best( d.m_letters, car );
        const std::string latin = letters ? letters->m_letters : std::string( "ABCDEFGHJKLMNPRSTUVWXYZ" );
        for ( int i = 0; i < 2; ++i ) p.m_code += latin[hash64( seed + 17 + static_cast<uint64_t>( i ) ) % latin.size()];
    }
    for ( uint64_t tries = 0; tries < 32; ++tries )
        if ( write( pattern, car, seed + tries * 1000003ull, p ) ) break;

    // A two-wheeler's small plate, and a square one, break a long line in two.
    if ( kind == PlateKindE::TWO_WHEELER && !( s.m_kinds & ( 1u << static_cast<unsigned>( kind ) ) ) )
        p.m_shape = PlateShapeE::SMALL;
    if ( ( p.m_shape == PlateShapeE::SMALL || p.m_shape == PlateShapeE::SQUARE ) && p.m_lines == 1 )
    {
        const std::string line = p.m_text[0];
        size_t            at = std::string::npos;
        const size_t      half = line.size() / 2;
        for ( size_t i = 1; i + 1 < line.size(); ++i )
            if ( ( line[i] == ' ' || line[i] == PlateSeal || line[i] == '-' ) &&
                 ( at == std::string::npos ||
                   std::abs( static_cast<int>( i ) - static_cast<int>( half ) ) <
                       std::abs( static_cast<int>( at ) - static_cast<int>( half ) ) ) )
                at = i;
        if ( at != std::string::npos )
        {
            p.m_text[0] = line.substr( 0, at + ( line[at] == PlateSeal ? 1 : 0 ) );
            p.m_text[1] = line.substr( at + 1 );
            p.m_lines = 2;
        }
    }
    return p;
}

}   // namespace

PlateContext plateContext( BiomeE place )
{
    const BiomeDef &d = biomeDef( place );
    PlateContext    c;
    c.m_country = d.m_country;
    c.m_region = d.m_region;
    c.m_place = d.m_name;
    c.m_fleet = countryInfo( d.m_country ).m_fleet;
    return c;
}

PlateContext plateContextOf( const char *country )
{
    PlateContext c;
    c.m_country = country;
    c.m_fleet = countryInfo( country ).m_fleet;
    return c;
}

Plate plateFor( const PlateContext &where, PlateKindE kind, uint64_t seed, int year )
{
    PlateContext car = where;
    // Now and then a visitor from next door, with its own country's plate and codes.
    if ( const PlateList *v = best( data().m_visitors, where ) )
    {
        int sum = 0;
        for ( const auto &item : v->m_items ) sum += item.second;
        if ( static_cast<int>( hash64( seed + 10 ) % 100 ) < sum )
        {
            const std::string from = weighted( v->m_items, hash64( seed + 9 ) );
            const int         index = countryIndex( from.c_str() );
            if ( index >= 0 )
            {
                // The table's own spelling, which lives as long as the game.
                const char *name = countryInfo( from.c_str() ).m_name;
                car = plateContextOf( name );
            }
        }
    }
    const int style = chooseStyle( car, kind, seed );
    return fill( style, car, kind, seed, year );
}

Plate plateFor( BiomeE place, PlateKindE kind, uint64_t seed, int year )
{
    return plateFor( plateContext( place ), kind, seed, year );
}

Plate playerPlate( const char *country, const std::string &text, int year )
{
    const PlateContext car = plateContextOf( country );
    Picked             p = pick( car, 1u << static_cast<unsigned>( PlateKindE::CAR ) );
    if ( p.m_lines.empty() ) p = pick( car, 0 );
    int style = -1;
    if ( !p.m_lines.empty() )
    {   // The present series: the one with the largest share.
        const std::vector<float> s = shares( p );
        style = p.m_lines[static_cast<size_t>( std::max_element( s.begin(), s.end() ) - s.begin() )];
    }
    Plate out = fill( style, car, PlateKindE::CAR, 1, year );
    std::string line = text;
    for ( const PlateDecor &d : plateStyle( style ).m_decor )
        if ( d.m_type == PlateDecorE::SEAL || d.m_type == PlateDecorE::TUV )
        {   // The seal sits at the first blank.
            if ( const size_t blank = line.find( ' ' ); blank != std::string::npos ) line[blank] = PlateSeal;
            break;
        }
    out.m_text = { line, std::string() };
    out.m_lines = 1;
    out.m_code.clear();
    out.m_year = year + 1;
    return out;
}

Plate plateOfStyle( int style, const PlateContext &where, PlateKindE kind, uint64_t seed, int year )
{
    return fill( style, where, kind, seed, year );
}

const PlateStyle &plateStyle( int index )
{
    static const PlateStyle plain;
    const PlateData        &d = data();
    return index >= 0 && index < static_cast<int>( d.m_styles.size() ) ? d.m_styles[static_cast<size_t>( index )] : plain;
}

int plateStyleCount()
{
    return static_cast<int>( data().m_styles.size() );
}

const std::vector<std::string> &plateNever()
{
    return data().m_never;
}

int plateErrors()
{
    data();
    return g_errors;
}

std::vector<std::string> plateForeignWords()
{
    std::vector<std::string> out;
    auto                     add = [&]( const std::string &w )
    {
        if ( std::any_of( w.begin(), w.end(), []( char c ) { return static_cast<unsigned char>( c ) >= 0x80; } ) )
            out.push_back( w );
    };
    const PlateData &d = data();
    for ( const PlateStyle &s : d.m_styles )
    {
        for ( const auto &p : s.m_patterns ) add( p.first );
        for ( const PlateDecor &deco : s.m_decor ) add( deco.m_text );
    }
    for ( const PlateList &l : d.m_codes )
        for ( const auto &item : l.m_items ) add( item.first );
    for ( const PlateList &l : d.m_letters )
    {
        add( l.m_letters );
        for ( const std::string &w : l.m_script ) add( w );
    }
    return out;
}

}   // namespace sunstreak
