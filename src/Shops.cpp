/**
 * @file Shops.cpp
 * @brief Reads data/shops.txt and data/shop-words.txt and builds the shops. All of a shop is laid out in its wall's own
 *        frame (u to the right of who looks at it, v up, d out of the wall), so no sign can come out mirrored on either
 *        side of the road.
 * @author Rene Weller
 */
#include "Shops.h"

#include "Data.h"
#include "Life.h"
#include "Rng.h"

#include <raymath.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <map>
#include <string>
#include <unordered_map>

namespace sunstreak
{
namespace
{

constexpr float Unit = 1.0f / 64.0f;   ///< data/shop-words.txt's units per em

/** @brief A set of goods that may stand before a door. */
enum class GoodsE
{
    FRUIT, VEG, BREAD, FLOWERS, CLOTHES, SCARVES, CARPETS, SPICES, SACKS, POTTERY, COPPER, STOOLS, GAS, TYRES, SOUVENIRS,
    MENU, CAFE, BICYCLES, BOOKS, NEWS, SHOES, HOUSEHOLD, DRINKS, PLANTS, PHONES, FABRIC, JARS, FISH, BARRELS, TOYS,
    FURNITURE, COUNT
};

/** @brief The goods as data/shops.txt names them, in the order of GoodsE. */
constexpr std::array<const char *, static_cast<size_t>( GoodsE::COUNT )> GoodsNames = {
    "FRUIT", "VEG",   "BREAD",  "FLOWERS", "CLOTHES",  "SCARVES", "CARPETS", "SPICES", "SACKS",     "POTTERY", "COPPER",
    "STOOLS", "GAS",  "TYRES",  "SOUVENIRS", "MENU",   "CAFE",    "BICYCLES", "BOOKS", "NEWS",      "SHOES",   "HOUSEHOLD",
    "DRINKS", "PLANTS", "PHONES", "FABRIC", "JARS",    "FISH",    "BARRELS", "TOYS",   "FURNITURE" };

/** @brief How a sign is made. */
enum class SignE { PAINTED, ENAMEL, GILT, LIGHTBOX, NEON, WALL, BANNER, COUNT };
/** @brief What shades a shop's front. */
enum class ShadeE { STRIPE, PLAIN, TIN, NOREN, COUNT };
/** @brief What a shop's door is. */
enum class DoorE { WOOD, GLASS, GATE, COUNT };

/** @brief The sign styles' names. */
constexpr std::array<const char *, static_cast<size_t>( SignE::COUNT )> SignNames = { "PAINTED", "ENAMEL", "GILT",
                                                                                      "LIGHTBOX", "NEON", "WALL", "BANNER" };
/** @brief The shades' names. */
constexpr std::array<const char *, static_cast<size_t>( ShadeE::COUNT )> ShadeNames = { "STRIPE", "PLAIN", "TIN", "NOREN" };
/** @brief The doors' names. */
constexpr std::array<const char *, static_cast<size_t>( DoorE::COUNT )> DoorNames = { "WOOD", "GLASS", "GATE" };

/** @brief A word as filled letters. */
struct Letters
{
    float                 m_width = 0.0f;   ///< in ems
    float                 m_low = 0.0f;     ///< its lowest point above the baseline
    float                 m_high = 0.0f;    ///< and its highest
    std::vector<Vector2>  m_points;         ///< x from the left, y up from the baseline
    std::vector<uint16_t> m_tris;           ///< three points each
};

/** @brief A word of a language and what it names. */
struct Word
{
    std::string m_trade;   ///< the trade
    std::string m_text;    ///< the word
};

/** @brief A line "look": how the shops of a part of the world look. */
struct Look
{
    LifeScene                            m_where;     ///< where
    std::vector<std::vector<std::string>> m_langs;    ///< the choices of language, one or two each
    std::vector<int>                     m_signs;     ///< sign styles, one entry per weight
    std::vector<std::pair<Color, Color>> m_colours;   ///< board and ink
    std::vector<int>                     m_shades;    ///< shades
    std::vector<int>                     m_doors;     ///< doors
    std::vector<GoodsE>                  m_extra;     ///< the country's own goods
    float                                m_awning = 0.0f;    ///< share of shops with a shade
    float                                m_shutter = 0.0f;   ///< with a shutter half down
    float                                m_blade = 0.0f;     ///< with a sign hung out
    float                                m_tall = 0.0f;      ///< with a tall sign across the pavement
    float                                m_cross = 0.0f;     ///< of the pharmacies with a green cross
    float                                m_goods = 0.0f;     ///< with goods in front
};

/** @brief All that is read. */
struct Shops
{
    std::unordered_map<std::string, std::vector<GoodsE>> m_trades;    ///< the goods of every trade
    std::map<std::string, std::vector<Word>>             m_words;     ///< per language
    std::unordered_map<std::string, Letters>             m_letters;   ///< "lang|word"
    std::vector<Look>                                    m_looks;     ///< in the file's order
    std::unordered_map<const BiomeDef *, const Look *>   m_places;    ///< the look of every place
    size_t                                               m_wordCount = 0;   ///< words
    int                                                  m_errors = 0;      ///< wrong lines
};

/**
 * @brief The place of a name in a table.
 * @param[in] names  the table
 * @param[in] word   the name
 * @return its index, or -1
 */
template <size_t N>
int indexOf( const std::array<const char *, N> &names, const std::string &word )
{
    for ( size_t i = 0; i < N; ++i )
        if ( word == names[i] ) return static_cast<int>( i );
    return -1;
}

/**
 * @brief Reads "NAME*W,NAME" into one entry per weight.
 * @param[in]  text   the list
 * @param[in]  names  the known names
 * @param[out] out    the indices
 * @return false if a name or a weight is wrong
 */
template <size_t N>
bool weighted( const std::string &text, const std::array<const char *, N> &names, std::vector<int> &out )
{
    out.clear();
    for ( const std::string &word : splitLine( text, ',' ) )
    {
        const size_t star = word.find( '*' );
        const int    at = indexOf( names, word.substr( 0, star ) );
        const int    weight = star == std::string::npos ? 1 : std::atoi( word.c_str() + star + 1 );
        if ( at < 0 || weight < 1 || weight > 9 ) return false;
        out.insert( out.end(), static_cast<size_t>( weight ), at );
    }
    return !out.empty();
}

/**
 * @brief A colour RRGGBB.
 * @param[in]  text  six hex digits
 * @param[out] out   the colour
 * @return false if it is none
 */
bool readColour( const std::string &text, Color &out )
{
    char               *end = nullptr;
    const unsigned long v = std::strtoul( text.c_str(), &end, 16 );
    out = Color{ static_cast<unsigned char>( v >> 16 ), static_cast<unsigned char>( v >> 8 ), static_cast<unsigned char>( v ), 255 };
    return text.size() == 6 && !*end;
}

/**
 * @brief One option of a look, KEY=VALUE.
 * @param[in]     word  the option
 * @param[in,out] look  the look
 * @return false if it is wrong
 */
bool readOption( const std::string &word, Look &look )
{
    const size_t eq = word.find( '=' );
    if ( eq == std::string::npos ) return false;
    const std::string key = word.substr( 0, eq ), value = word.substr( eq + 1 );
    const float       share = std::strtof( value.c_str(), nullptr );
    if ( key == "lang" )
    {
        look.m_langs.clear();
        for ( const std::string &choice : splitLine( value, ',' ) ) look.m_langs.push_back( splitLine( choice, '+' ) );
        return !look.m_langs.empty();
    }
    if ( key == "signs" ) return weighted( value, SignNames, look.m_signs );
    if ( key == "shade" ) return weighted( value, ShadeNames, look.m_shades );
    if ( key == "door" ) return weighted( value, DoorNames, look.m_doors );
    if ( key == "colours" )
    {
        look.m_colours.clear();
        for ( const std::string &pair : splitLine( value, ',' ) )
        {
            const std::vector<std::string> two = splitLine( pair, '/' );
            Color                          a{}, b{};
            if ( two.size() != 2 || !readColour( two[0], a ) || !readColour( two[1], b ) ) return false;
            look.m_colours.emplace_back( a, b );
        }
        return !look.m_colours.empty();
    }
    if ( key == "extra" )
    {
        for ( const std::string &name : splitLine( value, ',' ) )
        {
            const int at = indexOf( GoodsNames, name );
            if ( at < 0 ) return false;
            look.m_extra.push_back( static_cast<GoodsE>( at ) );
        }
        return true;
    }
    float *out = key == "awning"    ? &look.m_awning
                 : key == "shutter" ? &look.m_shutter
                 : key == "blade"   ? &look.m_blade
                 : key == "tall"    ? &look.m_tall
                 : key == "cross"   ? &look.m_cross
                 : key == "goods"   ? &look.m_goods
                                    : nullptr;
    if ( !out ) return false;
    *out = share;
    return share >= 0.0f && share <= 1.0f;
}

/**
 * @brief How particular the words are by which a line belongs to a place (as for data/architecture.txt).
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
    return place.m_country && has( where.m_countries, place.m_country ) ? 2 : 1;
}

/**
 * @brief Reads the traced letters.
 * @param[in,out] out  where to
 */
void readLetters( Shops &out )
{
    for ( const std::string &line : dataLines( dataText( "shop-words.txt" ) ) )
    {
        const std::vector<std::string> f = splitLine( line, '|' );
        if ( f.size() != 7 )
        {
            ++out.m_errors;
            continue;
        }
        Letters l;
        l.m_width = static_cast<float>( std::atoi( f[2].c_str() ) ) * Unit;
        l.m_low = static_cast<float>( std::atoi( f[3].c_str() ) ) * Unit;
        l.m_high = static_cast<float>( std::atoi( f[4].c_str() ) ) * Unit;
        const char *p = f[5].c_str();
        char       *end = nullptr;
        while ( *p )
        {
            const long x = std::strtol( p, &end, 10 );
            if ( end == p || *end != ',' ) break;
            const long y = std::strtol( end + 1, &end, 10 );
            l.m_points.push_back( Vector2{ static_cast<float>( x ) * Unit, static_cast<float>( y ) * Unit } );
            p = end;
        }
        p = f[6].c_str();
        bool good = true;
        while ( *p )
        {
            const long i = std::strtol( p, &end, 10 );
            if ( end == p ) break;
            good = good && i >= 0 && static_cast<size_t>( i ) < l.m_points.size();
            l.m_tris.push_back( static_cast<uint16_t>( i ) );
            p = end;
        }
        if ( !good || l.m_tris.empty() || l.m_tris.size() % 3 || !( l.m_width > 0.0f ) || !( l.m_high > l.m_low ) )
            ++out.m_errors;
        else
            out.m_letters.emplace( f[0] + "|" + f[1], std::move( l ) );
    }
}

/**
 * @brief Reads one line of data/shops.txt.
 * @param[in]     line  the line
 * @param[in,out] out   where to
 * @return false if something of it is wrong
 */
bool readLine( const std::string &line, Shops &out )
{
    const std::vector<std::string> f = splitLine( line, '|' );
    if ( f.size() < 3 ) return false;
    if ( f[0] == "trade" )
    {
        std::vector<GoodsE> &goods = out.m_trades[f[1]];
        for ( const std::string &name : splitLine( f[2], ',' ) )
        {
            const int at = indexOf( GoodsNames, name );
            if ( at < 0 ) return false;
            goods.push_back( static_cast<GoodsE>( at ) );
        }
        return !goods.empty();
    }
    if ( f[0] == "word" )
    {
        bool good = true;
        for ( const std::string &entry : splitLine( f[2], ';' ) )
        {
            const size_t colon = entry.find( ':' );
            if ( colon == std::string::npos )
            {
                good = false;
                continue;
            }
            const size_t      from = entry.find_first_not_of( ' ' ), start = entry.find_first_not_of( ' ', colon + 1 );
            const std::string trade = entry.substr( from, colon - from );
            const std::string text = start == std::string::npos ? "" : entry.substr( start, entry.find_last_not_of( ' ' ) + 1 - start );
            if ( !out.m_trades.count( trade ) || !out.m_letters.count( f[1] + "|" + text ) )
            {
                good = false;
                continue;
            }
            out.m_words[f[1]].push_back( { trade, text } );
            ++out.m_wordCount;
        }
        return good;
    }
    if ( f[0] != "look" ) return false;
    Look look;
    if ( !lifeParseWhere( f[1], look.m_where ) ) return false;
    bool good = true;
    for ( const std::string &word : splitLine( f[2], ' ' ) )
        if ( !word.empty() ) good = readOption( word, look ) && good;
    for ( const std::vector<std::string> &choice : look.m_langs )
        for ( const std::string &lang : choice ) good = good && out.m_words.count( lang );
    if ( !good || look.m_langs.empty() || look.m_signs.empty() || look.m_colours.empty() ) return false;
    if ( look.m_shades.empty() ) look.m_shades = { static_cast<int>( ShadeE::PLAIN ) };
    if ( look.m_doors.empty() ) look.m_doors = { static_cast<int>( DoorE::WOOD ), static_cast<int>( DoorE::GLASS ) };
    out.m_looks.push_back( std::move( look ) );
    return true;
}

/**
 * @brief The files, read once and again after the data was reloaded.
 * @return what they say
 */
const Shops &shops()
{
    static DataCache<Shops> cache;
    return cache.get(
        []
        {
            Shops out;
            readLetters( out );
            for ( const std::string &line : dataLines( dataText( "shops.txt" ) ) )
                if ( !readLine( line, out ) ) ++out.m_errors;
            if ( out.m_looks.empty() )
            {
                ++out.m_errors;
                return out;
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
                int best = 0;
                for ( const Look &look : out.m_looks )
                {
                    const int fits = particular( look.m_where, ctx );
                    if ( fits <= best ) continue;
                    best = fits;
                    out.m_places[&place] = &look;
                }
            }
            return out;
        } );
}

/** @brief A shop's own dice. */
struct Dice
{
    uint64_t m_state;   ///< moves on with every throw
    /**
     * @brief The next number.
     * @return 64 bits
     */
    uint64_t next() { return m_state = hash64( m_state ); }
    /**
     * @brief A number 0..1.
     * @return it
     */
    float unit() { return static_cast<float>( next() >> 40 ) * ( 1.0f / 16777216.0f ); }
    /**
     * @brief One of a list.
     * @param[in] list  not empty
     * @return an entry
     */
    template <typename T>
    const T &of( const std::vector<T> &list ) { return list[static_cast<size_t>( next() % list.size() )]; }
};

/** @brief All that is decided about a shop, the same for its front and its goods. */
struct Plan
{
    const Look    *m_look = nullptr;       ///< the look of its place
    const Word    *m_word = nullptr;       ///< its word
    const Word    *m_other = nullptr;      ///< in the second script (or nullptr)
    std::string    m_lang;                 ///< the sign's language
    std::string    m_second;               ///< and the second (empty: none)
    SignE          m_sign = SignE::PAINTED;   ///< how the sign is made
    ShadeE         m_shade = ShadeE::PLAIN;   ///< what shades it
    DoorE          m_door = DoorE::WOOD;      ///< its door
    Color          m_board{};                 ///< the sign's board
    Color          m_ink{};                   ///< and its letters
    bool           m_awning = false;          ///< it has a shade
    bool           m_shutter = false;         ///< a shutter half down
    bool           m_blade = false;           ///< a small sign hung out
    bool           m_tall = false;            ///< a tall sign across the pavement
    bool           m_cross = false;           ///< a pharmacy's cross
    bool           m_doorLeft = false;        ///< the door at the window's left
    GoodsE         m_goods = GoodsE::COUNT;   ///< what stands in front (COUNT: nothing)
    uint64_t       m_more = 0;                ///< further dice
};

/**
 * @brief Decides what a shop is.
 * @param[in]  shop  which
 * @param[out] p     the decisions
 * @return false where there is nothing to decide with
 */
bool plan( const ShopFront &shop, Plan &p )
{
    const Shops &s = shops();
    if ( s.m_looks.empty() ) return false;
    const auto at = s.m_places.find( shop.m_place );
    p.m_look = at == s.m_places.end() ? &s.m_looks.front() : at->second;
    const Look &look = *p.m_look;
    Dice        dice{ shop.m_seed ^ 0x5140905ull };
    const std::vector<std::string> &langs = dice.of( look.m_langs );
    const auto                      words = s.m_words.find( langs[0] );
    if ( words == s.m_words.end() ) return false;
    p.m_lang = langs[0];
    p.m_word = &dice.of( words->second );
    if ( langs.size() > 1 )
    {
        const auto second = s.m_words.find( langs[1] );
        if ( second != s.m_words.end() )
            for ( const Word &w : second->second )
                if ( w.m_trade == p.m_word->m_trade )
                {
                    p.m_second = langs[1];
                    p.m_other = &w;
                    break;
                }
    }
    p.m_sign = static_cast<SignE>( dice.of( look.m_signs ) );
    p.m_shade = static_cast<ShadeE>( dice.of( look.m_shades ) );
    p.m_door = static_cast<DoorE>( dice.of( look.m_doors ) );
    const std::pair<Color, Color> &colours = dice.of( look.m_colours );
    p.m_board = colours.first;
    p.m_ink = colours.second;
    p.m_awning = dice.unit() < look.m_awning;
    p.m_shutter = dice.unit() < look.m_shutter;
    p.m_blade = dice.unit() < look.m_blade;
    p.m_tall = dice.unit() < look.m_tall && s.m_letters.count( p.m_lang + "^|" + p.m_word->m_text );
    p.m_cross = p.m_word->m_trade == "PHARMACY" && dice.unit() < look.m_cross;
    p.m_doorLeft = dice.unit() < 0.5f;
    if ( dice.unit() < look.m_goods )
    {
        // Mostly what the trade sells, now and then what stands about everywhere in the country.
        const std::vector<GoodsE> &sold = s.m_trades.at( p.m_word->m_trade );
        p.m_goods = !look.m_extra.empty() && dice.unit() < 0.35f ? dice.of( look.m_extra ) : dice.of( sold );
    }
    p.m_more = dice.next();
    return true;
}

/**
 * @brief A colour made lighter or darker.
 * @param[in] c  the colour
 * @param[in] k  the factor
 * @return the new one
 */
Color tone( Color c, float k )
{
    auto f = [k]( unsigned char v ) { return static_cast<unsigned char>( std::clamp( static_cast<float>( v ) * k, 0.0f, 255.0f ) ); };
    return Color{ f( c.r ), f( c.g ), f( c.b ), 255 };
}

/**
 * @brief An upright plane to draw on: the wall itself or a sign that stands out from it. u runs to the right of who
 *        looks at it, v up, d towards them.
 */
struct Face
{
    MeshBuilder &m_mesh;     ///< where the triangles go
    Vector3      m_origin;   ///< u, v, d = 0
    Vector3      m_normal;   ///< towards the viewer (unit, level)

    /**
     * @brief The viewer's right.
     * @return a unit vector
     */
    Vector3 right() const { return Vector3{ m_normal.z, 0.0f, -m_normal.x }; }

    /**
     * @brief A point.
     * @param[in] u  to the right
     * @param[in] v  up
     * @param[in] d  out
     * @return it
     */
    Vector3 at( float u, float v, float d ) const
    {
        const Vector3 r = right();
        return Vector3{ m_origin.x + r.x * u + m_normal.x * d, m_origin.y + v, m_origin.z + r.z * u + m_normal.z * d };
    }

    /**
     * @brief A rectangle facing the viewer.
     * @param[in] u0   left
     * @param[in] u1   right
     * @param[in] v0   foot
     * @param[in] v1   head
     * @param[in] d    how far out
     * @param[in] col  colour
     * @param[in] mat  material
     */
    void rect( float u0, float u1, float v0, float v1, float d, Color col, Mat mat = {} ) const
    {
        m_mesh.quad( at( u0, v0, d ), at( u1, v0, d ), at( u1, v1, d ), at( u0, v1, d ), col, mat );
    }

    /**
     * @brief A box without its back (ten triangles).
     * @param[in] u0   left
     * @param[in] u1   right
     * @param[in] v0   foot
     * @param[in] v1   head
     * @param[in] d0   its back
     * @param[in] d1   its front
     * @param[in] col  colour
     * @param[in] mat  material
     */
    void box( float u0, float u1, float v0, float v1, float d0, float d1, Color col, Mat mat = {} ) const
    {
        rect( u0, u1, v0, v1, d1, col, mat );
        m_mesh.quad( at( u0, v0, d0 ), at( u0, v0, d1 ), at( u0, v1, d1 ), at( u0, v1, d0 ), tone( col, 0.85f ), mat );
        m_mesh.quad( at( u1, v0, d1 ), at( u1, v0, d0 ), at( u1, v1, d0 ), at( u1, v1, d1 ), tone( col, 0.85f ), mat );
        m_mesh.quad( at( u0, v1, d1 ), at( u1, v1, d1 ), at( u1, v1, d0 ), at( u0, v1, d0 ), tone( col, 1.08f ), mat );
        m_mesh.quad( at( u0, v0, d0 ), at( u1, v0, d0 ), at( u1, v0, d1 ), at( u0, v0, d1 ), tone( col, 0.65f ), mat );
    }

    /**
     * @brief A word, as large as fits, centred.
     * @param[in] letters  the word
     * @param[in] cu       its middle
     * @param[in] cv       its middle
     * @param[in] wide     the most it may take across
     * @param[in] high     and up
     * @param[in] d        how far out
     * @param[in] col      colour
     * @param[in] mat      material
     */
    void word( const Letters &letters, float cu, float cv, float wide, float high, float d, Color col, Mat mat ) const
    {
        const float k = std::min( wide / letters.m_width, high / ( letters.m_high - letters.m_low ) );
        const float u0 = cu - letters.m_width * k * 0.5f, v0 = cv - ( letters.m_low + letters.m_high ) * k * 0.5f;
        auto        point = [&]( uint16_t i )
        { return at( u0 + letters.m_points[i].x * k, v0 + letters.m_points[i].y * k, d ); };
        for ( size_t i = 0; i + 2 < letters.m_tris.size(); i += 3 )
            m_mesh.tri( point( letters.m_tris[i] ), point( letters.m_tris[i + 1] ), point( letters.m_tris[i + 2] ), col, mat );
    }

    /**
     * @brief A standing cylinder's side and lid.
     * @param[in] u       its axis
     * @param[in] v       its foot
     * @param[in] d       its axis
     * @param[in] r0      radius below
     * @param[in] r1      radius above
     * @param[in] height  height
     * @param[in] sides   corners
     * @param[in] col     colour
     */
    void can( float u, float v, float d, float r0, float r1, float height, int sides, Color col ) const
    {
        m_mesh.cylinder( at( u, v, d ), r0, r1, height, sides, col );
    }

    /**
     * @brief A lump.
     * @param[in] u     its middle
     * @param[in] v     its middle
     * @param[in] d     its middle
     * @param[in] size  its radius across, up and out
     * @param[in] col   colour
     * @param[in] seed  its shape
     */
    void lump( float u, float v, float d, Vector3 size, Color col, uint64_t seed ) const
    {
        const Vector3 r = right();
        const Vector3 radius = { std::abs( r.x ) * size.x + std::abs( m_normal.x ) * size.z, size.y,
                                 std::abs( r.z ) * size.x + std::abs( m_normal.z ) * size.z };
        m_mesh.blob( at( u, v, d ), radius, col, static_cast<unsigned>( seed ), 0.25f );
    }

    /**
     * @brief A thin rod.
     * @param[in] u0   one end
     * @param[in] v0   one end
     * @param[in] d0   one end
     * @param[in] u1   the other
     * @param[in] v1   the other
     * @param[in] d1   the other
     * @param[in] r    radius
     * @param[in] col  colour
     */
    void rod( float u0, float v0, float d0, float u1, float v1, float d1, float r, Color col ) const
    {
        m_mesh.tube( at( u0, v0, d0 ), at( u1, v1, d1 ), r, 4, col );
    }
};

constexpr Color Cream{ 240, 234, 214, 255 };   ///< the light stripe of awnings, letters on cloth
constexpr Color Dark{ 44, 42, 42, 255 };       ///< frames

/**
 * @brief The window with a hint of the inside: a lit back and shelves with goods of many colours.
 * @param[in] f     the wall
 * @param[in] u0    left
 * @param[in] u1    right
 * @param[in] v0    sill
 * @param[in] v1    head
 * @param[in] dice  the shop's dice
 * @param[in] open  an open front without glass (darker inside)
 */
void window( const Face &f, float u0, float u1, float v0, float v1, Dice &dice, bool open )
{
    static const std::array<Color, 8> wares = { { { 200, 60, 50, 255 }, { 232, 180, 50, 255 }, { 60, 120, 190, 255 },
                                                  { 70, 150, 80, 255 }, { 235, 228, 210, 255 }, { 170, 90, 160, 255 },
                                                  { 220, 120, 40, 255 }, { 120, 80, 50, 255 } } };
    const Mat glow{ open ? 0.22f : 0.38f, open ? 0.0f : 0.7f };
    f.rect( u0, u1, v0, v1, 0.04f, open ? Color{ 92, 76, 62, 255 } : Color{ 170, 148, 108, 255 }, glow );
    const float step = ( v1 - v0 ) / 3.0f;
    for ( int shelf = 0; shelf < 3; ++shelf )
    {
        const float y = v0 + step * static_cast<float>( shelf ) + 0.12f;
        f.rect( u0 + 0.06f, u1 - 0.06f, y - 0.05f, y, 0.046f, Color{ 98, 70, 46, 255 }, Mat{ 0.1f, 0.0f } );
        const int   n = 2 + static_cast<int>( dice.next() % 3 );
        const float slot = ( u1 - u0 - 0.2f ) / static_cast<float>( n );
        for ( int i = 0; i < n; ++i )
        {
            const float a = u0 + 0.1f + slot * static_cast<float>( i ) + slot * 0.1f;
            f.rect( a, a + slot * ( 0.45f + 0.4f * dice.unit() ), y, y + step * ( 0.3f + 0.4f * dice.unit() ), 0.048f,
                    wares[static_cast<size_t>( dice.next() % wares.size() )], glow );
        }
    }
}

/**
 * @brief The door.
 * @param[in] f     the wall
 * @param[in] u0    left
 * @param[in] u1    right
 * @param[in] kind  wood or glass
 * @param[in] paint its wood's colour
 */
void door( const Face &f, float u0, float u1, DoorE kind, Color paint )
{
    f.rect( u0 - 0.07f, u1 + 0.07f, 0.0f, 2.62f, 0.042f, Dark );
    if ( kind == DoorE::GLASS )
    {
        f.rect( u0, u1, 0.05f, 2.45f, 0.05f, Color{ 190, 194, 196, 255 } );
        f.rect( u0 + 0.08f, u1 - 0.08f, 0.18f, 2.36f, 0.056f, Color{ 150, 160, 150, 255 }, Mat{ 0.35f, 0.8f } );
        f.rect( u0 + 0.14f, u1 - 0.14f, 1.02f, 1.08f, 0.062f, Color{ 210, 212, 214, 255 } );
    }
    else
    {
        f.rect( u0, u1, 0.05f, 2.45f, 0.05f, paint );
        f.rect( u0 + 0.14f, u1 - 0.14f, 0.25f, 1.05f, 0.056f, tone( paint, 0.75f ) );
        f.rect( u0 + 0.14f, u1 - 0.14f, 1.25f, 2.25f, 0.056f, tone( paint, 0.75f ) );
        f.box( u1 - 0.18f, u1 - 0.1f, 1.08f, 1.16f, 0.056f, 0.1f, Color{ 210, 180, 90, 255 }, Mat{ 0.0f, 0.9f } );
    }
}

/**
 * @brief A shutter's slats, hung from a height.
 * @param[in] f     the wall
 * @param[in] u0    left
 * @param[in] u1    right
 * @param[in] v0    its foot
 * @param[in] v1    its head
 * @param[in] col   colour
 */
void shutter( const Face &f, float u0, float u1, float v0, float v1, Color col )
{
    const int n = std::max( 2, static_cast<int>( ( v1 - v0 ) / 0.14f ) );
    for ( int i = 0; i < n; ++i )
    {
        const float a = v0 + ( v1 - v0 ) * static_cast<float>( i ) / static_cast<float>( n ),
                    b = v0 + ( v1 - v0 ) * static_cast<float>( i + 1 ) / static_cast<float>( n );
        f.rect( u0, u1, a, b, 0.075f, tone( col, i % 2 ? 1.0f : 0.84f ) );
    }
    f.box( u0, u1, v1, v1 + 0.14f, 0.04f, 0.13f, tone( col, 0.9f ) );
}

/**
 * @brief The shade over the front: an awning with a scalloped hem, a tin roof on posts, or noren curtains.
 * @param[in] f     the wall
 * @param[in] hw    half the shop's width
 * @param[in] p     the shop's decisions
 * @param[in] dice  its dice
 */
void shade( const Face &f, float hw, const Plan &p, Dice &dice )
{
    MeshBuilder &m = f.m_mesh;
    if ( p.m_shade == ShadeE::NOREN )
    {
        static const std::array<Color, 4> cloth = { { { 30, 40, 84, 255 }, { 140, 30, 36, 255 }, { 232, 226, 210, 255 },
                                                      { 40, 70, 60, 255 } } };
        const Color col = cloth[static_cast<size_t>( dice.next() % cloth.size() )];
        const Color mark = col.r > 200 ? Color{ 40, 40, 60, 255 } : Cream;
        const float w = std::min( hw * 1.5f, 3.2f );
        f.rod( -w * 0.5f - 0.1f, 2.68f, 0.14f, w * 0.5f + 0.1f, 2.68f, 0.14f, 0.025f, Color{ 90, 66, 40, 255 } );
        for ( int i = 0; i < 4; ++i )
        {
            const float a = -w * 0.5f + w * 0.25f * static_cast<float>( i ) + 0.025f, b = a + w * 0.25f - 0.05f;
            f.rect( a, b, 2.05f, 2.66f, 0.13f, col );
            f.rect( ( a + b ) * 0.5f - 0.09f, ( a + b ) * 0.5f + 0.09f, 2.26f, 2.44f, 0.135f, mark );
        }
        return;
    }
    const float deep = 0.9f + 0.5f * dice.unit(), u0 = -hw - 0.08f, u1 = hw + 0.08f;
    if ( p.m_shade == ShadeE::TIN )
    {
        const bool  rusty = dice.unit() < 0.4f;
        const Color tin = rusty ? Color{ 150, 100, 72, 255 } : Color{ 160, 168, 172, 255 };
        const int   n = 12;
        for ( int i = 0; i < n; ++i )
        {
            const float a = u0 + ( u1 - u0 ) * static_cast<float>( i ) / n, b = u0 + ( u1 - u0 ) * static_cast<float>( i + 1 ) / n;
            m.quad( f.at( a, 3.02f, 0.08f ), f.at( b, 3.02f, 0.08f ), f.at( b, 2.72f, deep ), f.at( a, 2.72f, deep ),
                    tone( tin, i % 2 ? 1.08f : 0.86f ), Mat{ 0.0f, 0.4f } );
        }
        for ( float u : { u0 + 0.1f, u1 - 0.1f } )
            f.rod( u, 0.0f, std::min( deep - 0.05f, 1.08f ), u, 2.76f, std::min( deep - 0.05f, 1.08f ), 0.035f,
                   Color{ 110, 96, 82, 255 } );
        return;
    }
    const bool  stripes = p.m_shade == ShadeE::STRIPE;
    const int   n = std::max( 4, static_cast<int>( ( u1 - u0 ) / 0.55f ) );
    const Color base = p.m_board.r + p.m_board.g + p.m_board.b > 600 ? p.m_ink : p.m_board;
    for ( int i = 0; i < n; ++i )
    {
        const float a = u0 + ( u1 - u0 ) * static_cast<float>( i ) / static_cast<float>( n ),
                    b = u0 + ( u1 - u0 ) * static_cast<float>( i + 1 ) / static_cast<float>( n );
        const Color col = stripes && i % 2 ? Cream : tone( base, 1.25f );
        m.quad( f.at( a, 3.02f, 0.1f ), f.at( b, 3.02f, 0.1f ), f.at( b, 2.66f, deep ), f.at( a, 2.66f, deep ), col );
        // The hem: a short drop with a scallop under it.
        f.rect( a, b, 2.53f, 2.66f, deep, tone( col, 0.92f ) );
        m.tri( f.at( a, 2.53f, deep ), f.at( ( a + b ) * 0.5f, 2.45f, deep ), f.at( b, 2.53f, deep ), tone( col, 0.92f ) );
    }
    for ( float u : { u0, u1 } )
        m.tri( f.at( u, 3.02f, 0.1f ), f.at( u, 2.66f, deep ), f.at( u, 2.66f, 0.1f ), tone( base, 0.9f ) );
}

/**
 * @brief The sign above the front.
 * @param[in] f     the wall
 * @param[in] hw    half the shop's width
 * @param[in] p     the shop's decisions
 * @param[in] dice  its dice
 */
void sign( const Face &f, float hw, const Plan &p, Dice &dice )
{
    const Shops &s = shops();
    const float  v0 = 3.08f, v1 = 3.96f;
    float        sw = hw * ( 0.82f + 0.18f * dice.unit() );
    const bool   light = p.m_sign == SignE::LIGHTBOX, neon = p.m_sign == SignE::NEON, gilt = p.m_sign == SignE::GILT;
    Color        board = p.m_board, ink = p.m_ink;
    Mat          boardMat{ 0.22f, 0.0f }, inkMat{ 0.45f, 0.2f };
    float        front = 0.12f;
    if ( light )
    {
        boardMat = { 0.7f, 0.2f };
        inkMat = { 0.3f, 0.2f };
    }
    if ( neon )
    {
        // Tubes on a dark board: the ink glows, the board does not.
        ink = p.m_board.r + p.m_board.g + p.m_board.b < 160 ? p.m_ink : tone( p.m_board, 1.3f );
        board = Color{ 24, 22, 30, 255 };
        boardMat = { 0.0f, 0.3f };
        inkMat = { 1.0f, 0.2f };
    }
    if ( gilt )
    {
        ink = Color{ 222, 184, 92, 255 };
        if ( board.r + board.g + board.b > 330 ) board = tone( board, 0.22f );
        boardMat = { 0.05f, 0.5f };
        inkMat = { 0.4f, 0.95f };
    }
    if ( p.m_sign == SignE::WALL )
    {
        // Painted straight on the plaster, a stripe above and below.
        sw = hw + 0.2f;
        front = 0.036f;
        f.rect( -sw, sw, v0, v1, front, board, boardMat );
        f.rect( -sw, sw, v0 + 0.03f, v0 + 0.09f, front + 0.004f, ink, inkMat );
        f.rect( -sw, sw, v1 - 0.09f, v1 - 0.03f, front + 0.004f, ink, inkMat );
    }
    else if ( p.m_sign == SignE::BANNER )
    {
        front = 0.1f;
        f.rect( -sw, sw, v0 + 0.06f, v1, front, board, boardMat );
        for ( float u : { -sw, 0.0f } )   // the cloth sags between its ties
            f.m_mesh.tri( f.at( u, v0 + 0.06f, front ), f.at( u + sw * 0.5f, v0 - 0.05f, front ), f.at( u + sw, v0 + 0.06f, front ),
                          board, boardMat );
        for ( float u : { -sw, sw } ) f.rod( u, v1, front, u * 1.06f, 4.1f, 0.04f, 0.012f, Dark );
    }
    else
    {
        f.box( -sw, sw, v0, v1, 0.03f, front, board, boardMat );
        if ( p.m_sign == SignE::ENAMEL || neon || gilt )
        {
            const Color rim = gilt ? ink : p.m_sign == SignE::ENAMEL ? Cream : ink;
            const float in = 0.05f, t = 0.028f, d = front + 0.004f;
            f.rect( -sw + in, sw - in, v0 + in, v0 + in + t, d, rim, inkMat );
            f.rect( -sw + in, sw - in, v1 - in - t, v1 - in, d, rim, inkMat );
            f.rect( -sw + in, -sw + in + t, v0 + in, v1 - in, d, rim, inkMat );
            f.rect( sw - in - t, sw - in, v0 + in, v1 - in, d, rim, inkMat );
        }
    }
    const float    d = front + 0.008f;
    const auto     main = s.m_letters.find( p.m_lang + "|" + p.m_word->m_text );
    const Letters *other = nullptr;
    if ( p.m_other && !p.m_tall )
    {
        const auto at = s.m_letters.find( p.m_second + "|" + p.m_other->m_text );
        if ( at != s.m_letters.end() ) other = &at->second;
    }
    if ( main == s.m_letters.end() ) return;
    const float wide = 2.0f * sw - 0.3f;
    if ( other )
    {
        f.word( main->second, 0.0f, v0 + 0.58f, wide, 0.46f, d, ink, inkMat );
        f.word( *other, 0.0f, v0 + 0.18f, wide, 0.24f, d, ink, inkMat );
    }
    else
        f.word( main->second, 0.0f, ( v0 + v1 ) * 0.5f, wide, 0.56f, d, ink, inkMat );
}

/**
 * @brief The signs that stand out from the wall: a tall one with its characters stacked, a small hung one, a
 *        pharmacy's cross. Their faces look along the road, so the drivers read them from afar.
 * @param[in] f     the wall
 * @param[in] hw    half the shop's width
 * @param[in] p     the shop's decisions
 */
void hung( const Face &f, float hw, const Plan &p )
{
    const Vector3 r = f.right();
    // Calls draw once for each of the two faces of a board standing out at u, its middle d0 out from the wall.
    auto both = [&]( float u, float d0, auto draw )
    {
        for ( float side : { -1.0f, 1.0f } )
            draw( Face{ f.m_mesh, f.at( u, 0.0f, d0 ), Vector3Scale( r, side ) } );
    };
    const float end = hw - 0.12f;
    if ( p.m_tall )
    {
        const auto at = shops().m_letters.find( p.m_lang + "^|" + p.m_word->m_text );
        if ( at != shops().m_letters.end() )
        {
            const Letters &l = at->second;
            const float    high = std::min( 4.3f, 0.6f * ( l.m_high - l.m_low ) + 0.3f ), v0 = 4.45f;
            const bool     lit = p.m_sign != SignE::PAINTED;
            const Color    board = p.m_sign == SignE::NEON ? Color{ 24, 22, 30, 255 } : p.m_board;
            const Color    ink = p.m_sign == SignE::NEON ? tone( p.m_ink, 1.2f ) : p.m_ink;
            const float    u = p.m_doorLeft ? -end : end;
            f.box( u - 0.06f, u + 0.06f, v0, v0 + high, 0.14f, 0.86f, tone( board, 0.6f ) );
            both( u, 0.5f,
                  [&]( const Face &face )
                  {
                      face.rect( -0.33f, 0.33f, v0 + 0.04f, v0 + high - 0.04f, 0.065f, board,
                                 Mat{ p.m_sign == SignE::NEON ? 0.0f : lit ? 0.7f : 0.2f, 0.2f } );
                      face.word( l, 0.0f, v0 + high * 0.5f, 0.52f, high - 0.22f, 0.072f, ink,
                                 Mat{ p.m_sign == SignE::NEON ? 1.0f : 0.35f, 0.2f } );
                  } );
            for ( float v : { v0 + 0.15f, v0 + high - 0.15f } ) f.rod( u, v, 0.0f, u, v, 0.16f, 0.025f, Dark );
        }
    }
    else if ( p.m_blade && !p.m_cross )
    {
        const float u = p.m_doorLeft ? -end : end;
        f.rod( u, 3.72f, 0.0f, u, 3.72f, 0.86f, 0.018f, Dark );
        f.box( u - 0.02f, u + 0.02f, 3.1f, 3.66f, 0.28f, 0.84f, p.m_board, Mat{ 0.35f, 0.3f } );
        both( u, 0.56f,
              [&]( const Face &face )
              {
                  const Color gold{ 222, 186, 90, 255 };
                  for ( int k = 0; k < 6; ++k )   // a ring of gilt, the old emblem's shape
                  {
                      const float a = static_cast<float>( k ) * PI / 3.0f, b = a + PI / 3.0f;
                      face.m_mesh.quad( face.at( std::cos( a ) * 0.19f, 3.38f + std::sin( a ) * 0.19f, 0.025f ),
                                        face.at( std::cos( b ) * 0.19f, 3.38f + std::sin( b ) * 0.19f, 0.025f ),
                                        face.at( std::cos( b ) * 0.11f, 3.38f + std::sin( b ) * 0.11f, 0.025f ),
                                        face.at( std::cos( a ) * 0.11f, 3.38f + std::sin( a ) * 0.11f, 0.025f ), gold,
                                        Mat{ 0.45f, 0.9f } );
                  }
              } );
    }
    if ( p.m_cross )
    {
        const float u = p.m_doorLeft ? end : -end;
        const Color green{ 30, 220, 100, 255 };
        f.rod( u, 3.42f, 0.0f, u, 3.42f, 0.3f, 0.02f, Dark );
        f.box( u - 0.04f, u + 0.04f, 3.3f, 3.54f, 0.28f, 0.9f, green, Mat{ 0.85f, 0.2f } );
        f.box( u - 0.04f, u + 0.04f, 3.11f, 3.73f, 0.47f, 0.71f, green, Mat{ 0.85f, 0.2f } );
    }
}

/**
 * @brief The goods before the window: sets of boxes, lumps and cans between u0 and u1, at most 1.1 m out.
 * @param[in] f     the wall
 * @param[in] what  which set
 * @param[in] u0    left
 * @param[in] u1    right
 * @param[in] dice  the shop's dice
 */
void goods( const Face &f, GoodsE what, float u0, float u1, Dice &dice )
{
    static const std::array<Color, 8> bright = { { { 214, 52, 40, 255 }, { 240, 176, 30, 255 }, { 48, 120, 200, 255 },
                                                   { 60, 160, 80, 255 }, { 232, 226, 208, 255 }, { 190, 60, 140, 255 },
                                                   { 240, 120, 30, 255 }, { 30, 160, 170, 255 } } };
    auto colour = [&] { return bright[static_cast<size_t>( dice.next() % bright.size() )]; };
    const Color wood{ 140, 100, 62, 255 }, metal{ 130, 134, 140, 255 }, black{ 34, 34, 36, 255 };
    const float span = u1 - u0;
    // So many things of a width in a row, and where the i-th of them stands.
    auto count = [&]( float each, int most ) { return std::clamp( static_cast<int>( span / each ), 1, most ); };
    auto place = [&]( int i, int n ) { return u0 + span * ( static_cast<float>( i ) + 0.5f ) / static_cast<float>( n ); };
    // A crate or a tray tilted towards the street with a heap of things in it.
    auto heap = [&]( float u, float half, float v, Color what0, int lumps, float size )
    {
        f.box( u - half, u + half, 0.0f, v, 0.3f, 0.86f, wood );
        for ( int k = 0; k < lumps; ++k )
            f.lump( u + half * ( -0.55f + 1.1f * static_cast<float>( k % 3 ) * 0.5f ),
                    v + 0.04f, 0.45f + 0.26f * static_cast<float>( k / 3 ), Vector3{ size, size * 0.7f, size }, what0, dice.next() );
    };
    // A flight of shelves with small boxes on them.
    auto stand = [&]( float u, float half, int levels, int per )
    {
        for ( float s : { -half, half } ) f.rod( u + s, 0.0f, 0.35f, u + s, 0.4f * static_cast<float>( levels ) + 0.1f, 0.35f, 0.02f, metal );
        for ( int l = 0; l < levels; ++l )
        {
            const float v = 0.25f + 0.4f * static_cast<float>( l );
            f.box( u - half, u + half, v, v + 0.03f, 0.2f, 0.55f, metal );
            for ( int k = 0; k < per; ++k )
            {
                const float a = u - half + 2.0f * half * static_cast<float>( k ) / static_cast<float>( per ) + 0.03f;
                f.box( a, a + 2.0f * half / static_cast<float>( per ) - 0.07f, v + 0.03f, v + 0.18f + 0.1f * dice.unit(), 0.28f,
                       0.46f, colour() );
            }
        }
    };
    // A rail on two legs with cloth hanging from it.
    auto rail = [&]( float top, float foot, int n )
    {
        const float a = u0 + 0.1f, b = std::min( u1 - 0.1f, u0 + 2.2f );
        for ( float u : { a, b } ) f.rod( u, 0.0f, 0.6f, u, top, 0.6f, 0.022f, metal );
        f.rod( a, top, 0.6f, b, top, 0.6f, 0.018f, metal );
        const float w = ( b - a ) / static_cast<float>( n );
        for ( int i = 0; i < n; ++i )
        {
            const float u = a + w * static_cast<float>( i );
            f.box( u + 0.02f, u + w - 0.03f, foot + 0.2f * dice.unit(), top - 0.04f, 0.48f, 0.72f, colour() );
        }
    };
    auto table = [&]( float u, float half, float v )
    {
        f.box( u - half, u + half, v - 0.05f, v, 0.25f, 0.85f, wood );
        for ( float s : { -half + 0.05f, half - 0.05f } ) f.rod( u + s, 0.0f, 0.55f, u + s, v - 0.05f, 0.55f, 0.03f, wood );
    };
    auto stool = [&]( float u, float d, Color col )
    {
        f.can( u, 0.0f, d, 0.15f, 0.11f, 0.3f, 6, col );
    };
    // A wheel seen from the side.
    auto wheel = [&]( float u, float v, float d, float r )
    {
        for ( int k = 0; k < 8; ++k )
        {
            const float a = static_cast<float>( k ) * PI / 4.0f, b = a + PI / 4.0f;
            f.m_mesh.quad( f.at( u + std::cos( a ) * r, v + std::sin( a ) * r, d ),
                           f.at( u + std::cos( b ) * r, v + std::sin( b ) * r, d ),
                           f.at( u + std::cos( b ) * r * 0.82f, v + std::sin( b ) * r * 0.82f, d ),
                           f.at( u + std::cos( a ) * r * 0.82f, v + std::sin( a ) * r * 0.82f, d ), black );
        }
    };
    switch ( what )
    {
    case GoodsE::FRUIT:
    case GoodsE::VEG:
    {
        static const std::array<Color, 6> fruit = { { { 240, 130, 24, 255 }, { 206, 36, 40, 255 }, { 246, 210, 40, 255 },
                                                      { 110, 170, 40, 255 }, { 120, 40, 100, 255 }, { 230, 80, 40, 255 } } };
        static const std::array<Color, 6> veg = { { { 80, 150, 60, 255 }, { 206, 50, 36, 255 }, { 120, 50, 120, 255 },
                                                    { 236, 130, 40, 255 }, { 220, 216, 180, 255 }, { 50, 110, 50, 255 } } };
        const auto &set = what == GoodsE::FRUIT ? fruit : veg;
        const int   n = count( 0.72f, 3 );
        for ( int i = 0; i < n; ++i )
            heap( place( i, n ), 0.3f, 0.45f + 0.12f * static_cast<float>( i % 2 ), set[static_cast<size_t>( dice.next() % 6 )], 3, 0.14f );
        break;
    }
    case GoodsE::BREAD:
    {
        const int n = count( 0.75f, 2 );
        for ( int i = 0; i < n; ++i )
        {
            const float u = place( i, n );
            f.can( u, 0.0f, 0.55f, 0.2f, 0.3f, 0.55f, 8, Color{ 176, 134, 80, 255 } );
            for ( int k = 0; k < 3; ++k )   // long loaves standing in the basket
                f.rod( u - 0.12f + 0.12f * static_cast<float>( k ), 0.4f, 0.55f, u - 0.18f + 0.18f * static_cast<float>( k ), 1.05f,
                       0.5f + 0.06f * static_cast<float>( k ), 0.045f, Color{ 204, 148, 72, 255 } );
        }
        break;
    }
    case GoodsE::FLOWERS:
    {
        const int n = count( 0.42f, 4 );
        for ( int i = 0; i < n; ++i )
        {
            const float u = place( i, n ), d = i % 2 ? 0.75f : 0.4f;
            f.can( u, 0.0f, d, 0.11f, 0.16f, 0.38f, 6, metal );
            f.lump( u, 0.5f, d, Vector3{ 0.19f, 0.14f, 0.19f }, Color{ 60, 120, 50, 255 }, dice.next() );
            f.lump( u, 0.64f, d, Vector3{ 0.15f, 0.11f, 0.15f }, colour(), dice.next() );
        }
        break;
    }
    case GoodsE::CLOTHES: rail( 1.65f, 0.55f, 7 ); break;
    case GoodsE::SCARVES:
        rail( 1.95f, 0.7f, 9 );
        break;
    case GoodsE::FABRIC:
    {
        table( ( u0 + u1 ) * 0.5f, std::min( 0.9f, span * 0.45f ), 0.6f );
        for ( int i = 0; i < 9; ++i )   // bolts of cloth piled up
        {
            const float u = ( u0 + u1 ) * 0.5f - 0.7f + 0.33f * static_cast<float>( i % 5 ), v = 0.6f + ( i < 5 ? 0.0f : 0.17f );
            f.box( u, u + 0.3f, v, v + 0.16f, 0.3f, 0.8f, colour() );
        }
        break;
    }
    case GoodsE::CARPETS:
    {
        static const std::array<Color, 5> wool = { { { 150, 30, 36, 255 }, { 180, 80, 30, 255 }, { 36, 50, 100, 255 },
                                                     { 40, 100, 80, 255 }, { 190, 150, 90, 255 } } };
        const int n = count( 0.85f, 3 );
        for ( int i = 0; i < n; ++i )   // hung against the window, borders and a medallion
        {
            const float u = place( i, n ), top = 1.9f + 0.25f * dice.unit();
            const Color a = wool[static_cast<size_t>( dice.next() % 5 )], b = wool[static_cast<size_t>( dice.next() % 5 )];
            f.box( u - 0.38f, u + 0.38f, 0.3f, top, 0.12f, 0.16f, a );
            f.rect( u - 0.29f, u + 0.29f, 0.42f, top - 0.12f, 0.165f, tone( b, 1.2f ) );
            f.rect( u - 0.22f, u + 0.22f, 0.52f, top - 0.22f, 0.17f, a );
            f.rect( u - 0.1f, u + 0.1f, 0.3f + top * 0.4f, 0.3f + top * 0.62f, 0.175f, Color{ 224, 190, 120, 255 } );
        }
        for ( int i = 0; i < 3; ++i )   // and rolls standing at the end
            f.can( u1 - 0.15f - 0.2f * static_cast<float>( i ), 0.0f, 0.55f, 0.09f, 0.09f, 1.2f + 0.3f * dice.unit(), 6,
                   wool[static_cast<size_t>( dice.next() % 5 )] );
        break;
    }
    case GoodsE::SPICES:
    case GoodsE::SACKS:
    {
        static const std::array<Color, 6> spice = { { { 200, 60, 30, 255 }, { 226, 160, 20, 255 }, { 120, 130, 50, 255 },
                                                      { 130, 70, 40, 255 }, { 214, 110, 20, 255 }, { 90, 40, 60, 255 } } };
        static const std::array<Color, 3> grain = { { { 224, 208, 160, 255 }, { 190, 140, 90, 255 }, { 236, 232, 220, 255 } } };
        const int n = count( 0.48f, 4 );
        for ( int i = 0; i < n; ++i )
        {
            const float u = place( i, n ), d = i % 2 ? 0.78f : 0.5f;
            f.can( u, 0.0f, d, 0.22f, 0.18f, 0.42f, 8, Color{ 186, 160, 112, 255 } );
            f.can( u, 0.4f, d, 0.17f, 0.0f, what == GoodsE::SPICES ? 0.3f : 0.1f, 8,
                   what == GoodsE::SPICES ? spice[static_cast<size_t>( dice.next() % 6 )] : grain[static_cast<size_t>( dice.next() % 3 )] );
        }
        break;
    }
    case GoodsE::POTTERY:
    case GoodsE::COPPER:
    {
        const bool  copper = what == GoodsE::COPPER;
        const int   n = count( 0.4f, 5 );
        for ( int i = 0; i < n; ++i )   // pots with a belly and a neck
        {
            const float u = place( i, n ), d = i % 2 ? 0.8f : 0.45f, k = 0.7f + 0.6f * dice.unit();
            const Color c = copper ? tone( Color{ 196, 110, 62, 255 }, 0.85f + 0.3f * dice.unit() )
                                   : ( dice.unit() < 0.35f ? Color{ 40, 100, 150, 255 } : Color{ 180, 100, 62, 255 } );
            f.can( u, 0.0f, d, 0.09f * k, 0.18f * k, 0.22f * k, 7, c );
            f.can( u, 0.22f * k, d, 0.18f * k, 0.07f * k, 0.18f * k, 7, tone( c, 1.1f ) );
            f.can( u, 0.4f * k, d, 0.06f * k, 0.1f * k, 0.1f * k, 7, c );
        }
        break;
    }
    case GoodsE::STOOLS:
    {
        const float u = ( u0 + u1 ) * 0.5f;
        f.can( u - 0.35f, 0.0f, 0.55f, 0.2f, 0.2f, 0.3f, 8, black );   // the soup pot on its stove
        f.can( u - 0.35f, 0.3f, 0.55f, 0.24f, 0.26f, 0.32f, 8, metal );
        f.can( u - 0.35f, 0.62f, 0.55f, 0.27f, 0.04f, 0.09f, 8, tone( metal, 1.2f ) );
        f.can( u + 0.45f, 0.0f, 0.55f, 0.06f, 0.06f, 0.46f, 6, metal );
        f.can( u + 0.45f, 0.46f, 0.55f, 0.3f, 0.3f, 0.04f, 8, colour() );
        const Color plastic = dice.unit() < 0.5f ? Color{ 214, 44, 40, 255 } : Color{ 40, 100, 196, 255 };
        for ( float s : { -0.05f, 0.95f } ) stool( u + s, 0.75f, plastic );
        stool( u + 0.45f, 0.95f, plastic );
        break;
    }
    case GoodsE::GAS:
    {
        const int   n = count( 0.34f, 5 );
        const Color paint = dice.unit() < 0.5f ? Color{ 196, 40, 36, 255 } : Color{ 40, 90, 170, 255 };
        for ( int i = 0; i < n; ++i )
        {
            const float u = place( i, n );
            f.can( u, 0.0f, 0.42f, 0.14f, 0.14f, 0.55f, 7, paint );
            f.can( u, 0.55f, 0.42f, 0.14f, 0.05f, 0.1f, 7, tone( paint, 1.15f ) );
            f.can( u, 0.65f, 0.42f, 0.05f, 0.05f, 0.07f, 4, metal );
        }
        break;
    }
    case GoodsE::TYRES:
    {
        const int n = count( 0.75f, 3 );
        for ( int i = 0; i < n; ++i )
        {
            const float u = place( i, n );
            const int   high = 2 + static_cast<int>( dice.next() % 3 );
            for ( int k = 0; k < high; ++k )
            {
                const float v = 0.21f * static_cast<float>( k );
                f.can( u + 0.04f * ( dice.unit() - 0.5f ), v, 0.62f, 0.33f, 0.33f, 0.18f, 8, black );
            }
            f.can( u, 0.21f * static_cast<float>( high ) - 0.025f, 0.62f, 0.16f, 0.16f, 0.01f, 6, metal );
        }
        break;
    }
    case GoodsE::SOUVENIRS:
    {
        const float u = u0 + std::min( 0.7f, span * 0.5f );
        stand( u, 0.45f, 3, 4 );
        if ( span > 2.0f )   // a spinner of cards beside it
        {
            f.rod( u1 - 0.4f, 0.0f, 0.65f, u1 - 0.4f, 1.6f, 0.65f, 0.025f, metal );
            for ( int l = 0; l < 4; ++l )
                f.box( u1 - 0.58f, u1 - 0.22f, 0.55f + 0.27f * static_cast<float>( l ), 0.76f + 0.27f * static_cast<float>( l ), 0.6f,
                       0.7f, colour() );
        }
        break;
    }
    case GoodsE::MENU:
    {
        const float u = u0 + 0.45f;   // a chalk board on two legs
        for ( float s : { -0.26f, 0.26f } ) f.rod( u + s, 0.0f, 0.95f, u + s, 1.15f, 0.75f, 0.022f, wood );
        f.box( u - 0.3f, u + 0.3f, 0.3f, 1.12f, 0.78f, 0.82f, Color{ 40, 52, 46, 255 } );
        for ( int k = 0; k < 4; ++k )
            f.rect( u - 0.22f, u - 0.22f + 0.2f + 0.22f * dice.unit(), 0.92f - 0.15f * static_cast<float>( k ),
                    0.96f - 0.15f * static_cast<float>( k ), 0.822f, k ? Cream : Color{ 240, 200, 90, 255 } );
        if ( span > 1.6f ) f.can( u1 - 0.3f, 0.0f, 0.45f, 0.2f, 0.26f, 0.45f, 8, Color{ 170, 96, 64, 255 } );
        if ( span > 1.6f ) f.lump( u1 - 0.3f, 0.75f, 0.45f, Vector3{ 0.3f, 0.36f, 0.3f }, Color{ 58, 112, 52, 255 }, dice.next() );
        break;
    }
    case GoodsE::CAFE:
    {
        const int   n = count( 1.5f, 2 );
        const Color seat = dice.unit() < 0.5f ? Color{ 176, 130, 80, 255 } : Color{ 50, 80, 66, 255 };
        for ( int i = 0; i < n; ++i )   // a round table with a chair at each side, along the wall
        {
            const float u = place( i, n );
            f.can( u, 0.0f, 0.65f, 0.03f, 0.03f, 0.7f, 4, black );
            f.can( u, 0.7f, 0.65f, 0.32f, 0.32f, 0.035f, 8, Color{ 226, 224, 216, 255 } );
            f.can( u - 0.1f, 0.735f, 0.62f, 0.035f, 0.042f, 0.08f, 5, Cream );
            for ( float s : { -1.0f, 1.0f } )
            {
                const float c = u + s * 0.52f;
                f.box( c - 0.18f, c + 0.18f, 0.44f, 0.48f, 0.46f, 0.84f, seat );
                for ( float l : { -0.15f, 0.15f } ) f.rod( c + l, 0.0f, 0.65f, c + l, 0.44f, 0.65f, 0.018f, black );
                f.box( c + s * 0.14f - 0.02f, c + s * 0.14f + 0.02f, 0.48f, 0.92f, 0.48f, 0.82f, seat );
            }
        }
        break;
    }
    case GoodsE::BICYCLES:
    {
        const int   n = count( 1.75f, 2 );
        const Color paint = colour();
        for ( int i = 0; i < n; ++i )
        {
            const float u = place( i, n ), d = 0.45f + 0.28f * static_cast<float>( i ), r = 0.34f;
            wheel( u - 0.52f, r, d, r );
            wheel( u + 0.52f, r, d, r );
            f.rod( u - 0.52f, r, d, u - 0.12f, 0.82f, d, 0.02f, paint );
            f.rod( u - 0.12f, 0.82f, d, u + 0.38f, 0.82f, d, 0.02f, paint );
            f.rod( u + 0.52f, r, d, u + 0.36f, 0.98f, d, 0.02f, paint );
            f.rod( u - 0.52f, r, d, u + 0.02f, 0.34f, d, 0.018f, paint );
            f.rod( u + 0.02f, 0.34f, d, u + 0.38f, 0.82f, d, 0.02f, paint );
            f.rod( u + 0.02f, 0.34f, d, u - 0.15f, 0.92f, d, 0.02f, paint );
            f.box( u - 0.27f, u - 0.05f, 0.9f, 0.96f, d - 0.05f, d + 0.05f, black );
            f.rod( u + 0.36f, 0.98f, d - 0.2f, u + 0.36f, 0.98f, d + 0.2f, 0.018f, black );
        }
        break;
    }
    case GoodsE::BOOKS:
    case GoodsE::NEWS:
    {
        const float u = ( u0 + u1 ) * 0.5f, half = std::min( 0.85f, span * 0.45f );
        if ( what == GoodsE::NEWS )
        {
            stand( u, half * 0.7f, 3, 4 );
            break;
        }
        table( u, half, 0.72f );
        for ( int i = 0; i < 10; ++i )   // books lying and standing
        {
            const float a = u - half + 0.04f + ( 2.0f * half - 0.3f ) * static_cast<float>( i % 5 ) / 4.0f, d = i < 5 ? 0.3f : 0.58f;
            f.box( a, a + 0.22f, 0.72f, 0.76f + 0.1f * dice.unit(), d, d + 0.22f, colour() );
        }
        break;
    }
    case GoodsE::SHOES:
    {
        const int n = count( 0.3f, 5 );
        stand( u0 + std::min( 0.8f, span * 0.5f ), std::min( 0.7f, span * 0.45f ), 2, n );
        break;
    }
    case GoodsE::HOUSEHOLD:
    {
        const int n = count( 0.55f, 3 );
        for ( int i = 0; i < n; ++i )   // plastic tubs and buckets stacked, brooms behind
        {
            const float u = place( i, n );
            const Color c = colour();
            for ( int k = 0; k < 3; ++k )
                f.can( u, 0.12f * static_cast<float>( k ), 0.66f, 0.2f, 0.25f, 0.11f, 7, tone( c, k % 2 ? 0.85f : 1.0f ) );
            f.rod( u + 0.2f, 0.0f, 0.35f, u + 0.05f, 1.45f, 0.1f, 0.016f, wood );
            f.box( u + 0.1f, u + 0.3f, 0.0f, 0.22f, 0.3f, 0.42f, colour() );
        }
        break;
    }
    case GoodsE::DRINKS:
    {
        const int n = count( 0.55f, 3 );
        for ( int i = 0; i < n; ++i )   // stacked crates with bottle necks on top
        {
            const float u = place( i, n );
            const Color c = colour();
            const int   high = 2 + static_cast<int>( dice.next() % 2 );
            for ( int k = 0; k < high; ++k )
                f.box( u - 0.22f, u + 0.22f, 0.3f * static_cast<float>( k ), 0.3f * static_cast<float>( k ) + 0.27f, 0.3f, 0.72f,
                       tone( c, k % 2 ? 0.8f : 1.0f ) );
            for ( int k = 0; k < 4; ++k )
                f.can( u - 0.13f + 0.26f * static_cast<float>( k % 2 ), 0.3f * static_cast<float>( high ) - 0.03f,
                       0.4f + 0.22f * static_cast<float>( k / 2 ), 0.035f, 0.02f, 0.13f, 4, Color{ 60, 120, 80, 255 } );
        }
        break;
    }
    case GoodsE::PLANTS:
    {
        for ( float u : { u0 + 0.3f, u1 - 0.3f } )
        {
            f.can( u, 0.0f, 0.4f, 0.17f, 0.23f, 0.42f, 8, Color{ 170, 96, 64, 255 } );
            f.lump( u, 0.7f, 0.4f, Vector3{ 0.27f, 0.34f, 0.27f }, Color{ 56, 110, 50, 255 }, dice.next() );
            f.lump( u + 0.08f, 0.98f, 0.42f, Vector3{ 0.16f, 0.2f, 0.16f }, Color{ 76, 134, 58, 255 }, dice.next() );
        }
        break;
    }
    case GoodsE::PHONES:
    {
        const float u = u0 + std::min( 0.6f, span * 0.5f );   // a lit glass counter
        f.box( u - 0.5f, u + 0.5f, 0.0f, 0.85f, 0.2f, 0.66f, Color{ 190, 200, 206, 255 } );
        f.rect( u - 0.44f, u + 0.44f, 0.45f, 0.8f, 0.664f, Color{ 200, 236, 244, 255 }, Mat{ 0.6f, 0.8f } );
        for ( int k = 0; k < 6; ++k )
            f.rect( u - 0.38f + 0.13f * static_cast<float>( k ), u - 0.3f + 0.13f * static_cast<float>( k ), 0.5f, 0.68f, 0.668f, black );
        f.box( u - 0.4f, u + 0.4f, 0.95f, 1.3f, 0.3f, 0.36f, colour(), Mat{ 0.5f, 0.2f } );
        for ( float s : { -0.3f, 0.3f } ) f.rod( u + s, 0.85f, 0.33f, u + s, 0.95f, 0.33f, 0.015f, metal );
        break;
    }
    case GoodsE::JARS:
    {
        const float u = ( u0 + u1 ) * 0.5f, half = std::min( 0.7f, span * 0.45f );
        table( u, half, 0.75f );
        for ( int i = 0; i < 5; ++i )
        {
            const float a = u - half + 0.14f + ( 2.0f * half - 0.28f ) * static_cast<float>( i ) / 4.0f;
            f.can( a, 0.75f, 0.55f, 0.11f, 0.11f, 0.24f, 7, colour() );
            f.can( a, 0.99f, 0.55f, 0.08f, 0.08f, 0.04f, 5, metal );
        }
        break;
    }
    case GoodsE::FISH:
    {
        const float u = ( u0 + u1 ) * 0.5f, half = std::min( 0.85f, span * 0.45f );
        table( u, half, 0.7f );
        f.box( u - half + 0.04f, u + half - 0.04f, 0.7f, 0.78f, 0.3f, 0.8f, Color{ 220, 236, 244, 255 }, Mat{ 0.1f, 0.6f } );
        for ( int i = 0; i < 6; ++i )
        {
            const float a = u - half + 0.2f + ( 2.0f * half - 0.4f ) * static_cast<float>( i % 3 ) / 2.0f, d = i < 3 ? 0.42f : 0.66f;
            f.lump( a, 0.8f, d, Vector3{ 0.2f, 0.035f, 0.07f }, i % 2 ? Color{ 150, 160, 172, 255 } : Color{ 224, 120, 100, 255 },
                    dice.next() );
        }
        break;
    }
    case GoodsE::BARRELS:
    {
        const int n = count( 0.8f, 2 );
        for ( int i = 0; i < n; ++i )
        {
            const float u = place( i, n );
            f.can( u, 0.0f, 0.62f, 0.25f, 0.31f, 0.4f, 9, wood );
            f.can( u, 0.4f, 0.62f, 0.31f, 0.25f, 0.4f, 9, tone( wood, 0.9f ) );
            f.can( u, 0.38f, 0.62f, 0.325f, 0.325f, 0.04f, 9, black );
            f.can( u, 0.8f, 0.62f, 0.05f, 0.05f, 0.22f, 5, Color{ 50, 90, 50, 255 } );
        }
        break;
    }
    case GoodsE::TOYS:
    {
        stand( u0 + std::min( 0.7f, span * 0.5f ), 0.45f, 2, 4 );
        if ( span > 1.8f )
            for ( int i = 0; i < 3; ++i )
                f.lump( u1 - 0.3f - 0.3f * static_cast<float>( i ), 0.18f, 0.6f, Vector3{ 0.18f, 0.18f, 0.18f }, colour(), dice.next() );
        break;
    }
    case GoodsE::FURNITURE:
    {
        const float u = ( u0 + u1 ) * 0.5f;
        table( u + 0.35f, 0.4f, 0.68f );
        f.box( u - 0.75f, u - 0.25f, 0.4f, 0.46f, 0.3f, 0.8f, wood );
        f.box( u - 0.75f, u - 0.69f, 0.46f, 1.1f, 0.3f, 0.8f, wood );
        for ( float s : { -0.7f, -0.3f } ) f.rod( u + s, 0.0f, 0.55f, u + s, 0.4f, 0.55f, 0.03f, wood );
        f.can( u + 0.35f, 0.68f, 0.55f, 0.1f, 0.06f, 0.28f, 7, colour() );
        break;
    }
    case GoodsE::COUNT: break;
    }
}

/** @brief Where the door and the window of a shop lie. */
struct Layout
{
    float m_half;                 ///< half the width of the front
    float m_door0;                ///< the door's left edge
    float m_door1;                ///< and right
    float m_win0;                 ///< the window's left edge
    float m_win1;                 ///< and right
};

/**
 * @brief The layout of a front.
 * @param[in] shop  the shop
 * @param[in] p     its decisions
 * @return where the door and the window lie
 */
Layout layout( const ShopFront &shop, const Plan &p )
{
    const float hw = shop.m_width * 0.5f - 0.35f, door = std::min( 1.0f, hw * 0.6f );
    Layout      l{ hw, 0.0f, 0.0f, 0.0f, 0.0f };
    l.m_door0 = p.m_doorLeft ? -hw + 0.15f : hw - 0.15f - door;
    l.m_door1 = l.m_door0 + door;
    l.m_win0 = p.m_doorLeft ? l.m_door1 + 0.2f : -hw + 0.15f;
    l.m_win1 = p.m_doorLeft ? hw - 0.15f : l.m_door0 - 0.2f;
    return l;
}

}   // namespace

void buildShop( const ShopFront &shop, MeshBuilder &near, MeshBuilder &far )
{
    Plan p;
    if ( !plan( shop, p ) ) return;
    const Face   f{ near, shop.m_wall, shop.m_out }, g{ far, shop.m_wall, shop.m_out };
    const Layout l = layout( shop, p );
    const float  hw = l.m_half, top = shop.m_height;
    Dice         dice{ p.m_more };
    static const std::array<Color, 6> woods = { { { 96, 58, 36, 255 }, { 40, 76, 62, 255 }, { 36, 52, 90, 255 },
                                                  { 110, 36, 34, 255 }, { 150, 112, 72, 255 }, { 60, 60, 66, 255 } } };
    const Color paint = woods[static_cast<size_t>( dice.next() % woods.size() )];
    const Color frame = p.m_sign == SignE::WALL ? p.m_board : p.m_door == DoorE::GATE ? Color{ 80, 76, 72, 255 } : tone( paint, 0.8f );
    f.rect( -hw, hw, 0.0f, top, 0.03f, frame );
    if ( p.m_door == DoorE::GATE )
    {
        // An open front: shelves right down to the floor, the gate rolled up under the sign.
        window( f, -hw + 0.18f, hw - 0.18f, 0.12f, 2.6f, dice, true );
        shutter( f, -hw + 0.18f, hw - 0.18f, p.m_shutter ? 1.75f : 2.5f, 2.78f, Color{ 122, 136, 138, 255 } );
    }
    else
    {
        door( f, l.m_door0, l.m_door1, p.m_door, paint );
        window( f, l.m_win0, l.m_win1, 0.62f, 2.55f, dice, false );
        f.box( l.m_win0 - 0.06f, l.m_win1 + 0.06f, 0.54f, 0.62f, 0.03f, 0.1f, tone( frame, 1.3f ) );
        const float mid = ( l.m_win0 + l.m_win1 ) * 0.5f;
        f.rect( mid - 0.035f, mid + 0.035f, 0.62f, 2.55f, 0.056f, frame );
        f.rect( l.m_win0, l.m_win1, 2.12f, 2.17f, 0.058f, frame );
        if ( p.m_shutter ) shutter( f, l.m_win0 - 0.05f, l.m_win1 + 0.05f, 1.6f, 2.6f, Color{ 134, 138, 142, 255 } );
    }
    sign( f, hw, p, dice );
    if ( p.m_awning ) shade( f, hw, p, dice );
    hung( f, hw, p );

    // From afar: the frame, the pane and the sign board.
    g.rect( -hw, hw, 0.0f, top, 0.03f, frame );
    g.rect( l.m_win0, l.m_win1, 0.6f, 2.55f, 0.05f, Color{ 170, 148, 108, 255 }, Mat{ 0.4f, 0.7f } );
    g.box( -hw * 0.9f, hw * 0.9f, 3.08f, 3.96f, 0.03f, 0.12f, p.m_sign == SignE::NEON ? tone( p.m_ink, 0.7f ) : p.m_board,
           Mat{ p.m_sign == SignE::LIGHTBOX || p.m_sign == SignE::NEON ? 0.7f : 0.25f, 0.2f } );
    if ( p.m_tall )
    {
        const float u = p.m_doorLeft ? -( hw - 0.12f ) : hw - 0.12f;
        far.quad( g.at( u, 4.45f, 0.14f ), g.at( u, 4.45f, 0.86f ), g.at( u, 6.2f, 0.86f ), g.at( u, 6.2f, 0.14f ), p.m_board,
                  Mat{ 0.7f, 0.2f } );
    }
}

void buildShopGoods( const ShopFront &shop, MeshBuilder &near )
{
    Plan p;
    if ( !plan( shop, p ) || p.m_goods == GoodsE::COUNT ) return;
    const Face   f{ near, shop.m_wall, shop.m_out };
    const Layout l = layout( shop, p );
    Dice         dice{ p.m_more ^ 0x600D5ull };
    // In front of the window, so that the door stays free; a tin roof's posts stand at its ends.
    const bool gate = p.m_door == DoorE::GATE;
    const float u0 = gate ? -l.m_half + 0.3f : l.m_win0, u1 = gate ? l.m_half - 0.9f : l.m_win1;
    if ( u1 - u0 > 0.8f ) goods( f, p.m_goods, u0, u1, dice );
}

ShopChoice shopChoice( const ShopFront &shop )
{
    ShopChoice out;
    Plan       p;
    if ( !plan( shop, p ) ) return out;
    out.m_trade = p.m_word->m_trade;
    out.m_lang = p.m_lang;
    out.m_word = p.m_word->m_text;
    out.m_second = p.m_second;
    if ( p.m_other ) out.m_other = p.m_other->m_text;
    return out;
}

int shopErrors()
{
    return shops().m_errors;
}

size_t shopWordCount()
{
    return shops().m_wordCount;
}

}   // namespace sunstreak
