/**
 * @file Homes.cpp
 * @brief Reads the "home" lines of data/shops.txt and builds the dwellings' ground floors. The house decides what its
 *        door, windows and colours are, the bay which windows are lit and what hangs or stands there.
 * @author Rene Weller
 */
#include "Homes.h"

#include "Data.h"
#include "Life.h"
#include "WallFace.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <unordered_map>
#include <utility>

namespace sunstreak
{
namespace
{

/** @brief What a house's door is. */
enum class HouseDoorE { PANEL, CARRIAGE, STUDDED, STEEL, LATTICE, GARAGE, STEPS, COUNT };
/** @brief What a ground floor's window is. */
enum class PaneE { SILL, BARS, SHUTTER, LATTICE, BLIND, CURTAIN, COUNT };
/** @brief The small things on the wall and before it. */
enum class ExtraE { PLATE, BELL, LAMP, LETTERS, GASBOX, AIRCON, PIPE, LANTERN, CANOPY, BENCH, POTS, BICYCLE, COUNT };

/** @brief The doors as data/shops.txt names them. */
constexpr std::array<const char *, static_cast<size_t>( HouseDoorE::COUNT )> DoorWords = {
    "PANEL", "CARRIAGE", "STUDDED", "STEEL", "LATTICE", "GARAGE", "STEPS" };
/** @brief The windows' names. */
constexpr std::array<const char *, static_cast<size_t>( PaneE::COUNT )> PaneWords = { "SILL",    "BARS",  "SHUTTER",
                                                                                      "LATTICE", "BLIND", "CURTAIN" };
/** @brief The small things' names; from BENCH on they stand on the pavement. */
constexpr std::array<const char *, static_cast<size_t>( ExtraE::COUNT )> ExtraWords = {
    "PLATE", "BELL", "LAMP", "LETTERS", "GASBOX", "AIRCON", "PIPE", "LANTERN", "CANOPY", "BENCH", "POTS", "BICYCLE" };

/** @brief One "home" line. */
struct HomeLook
{
    LifeScene                            m_where;          ///< where it counts
    std::vector<int>                     m_doors;          ///< one entry per weight
    std::vector<int>                     m_windows;        ///< likewise
    std::vector<int>                     m_wall;           ///< things on the wall
    std::vector<int>                     m_ground;         ///< things on the pavement
    std::vector<std::pair<Color, Color>> m_colours;        ///< wood and frame
    std::vector<Color>                   m_stones;         ///< surrounds, sills, plinths
    float                                m_plinth = 0.0f;  ///< of the houses with a plinth
    float                                m_arch = 0.0f;    ///< with round heads
};

/** @brief All that is read. */
struct Homes
{
    std::vector<HomeLook>                                  m_looks;    ///< in the file's order
    std::unordered_map<const BiomeDef *, const HomeLook *> m_places;   ///< the look of every place
    int                                                    m_errors = 0;   ///< wrong lines
};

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
        const size_t      star = word.find( '*' );
        const std::string name = word.substr( 0, star );
        const int         weight = star == std::string::npos ? 1 : std::atoi( word.c_str() + star + 1 );
        size_t            at = 0;
        while ( at < N && name != names[at] ) ++at;
        if ( at == N || weight < 1 || weight > 9 ) return false;
        out.insert( out.end(), static_cast<size_t>( weight ), static_cast<int>( at ) );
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
 * @brief One option of a line, KEY=VALUE.
 * @param[in]     word  the option
 * @param[in,out] look  the line
 * @return false if it is wrong
 */
bool readOption( const std::string &word, HomeLook &look )
{
    const size_t eq = word.find( '=' );
    if ( eq == std::string::npos ) return false;
    const std::string key = word.substr( 0, eq ), value = word.substr( eq + 1 );
    if ( key == "doors" ) return weighted( value, DoorWords, look.m_doors );
    if ( key == "windows" ) return weighted( value, PaneWords, look.m_windows );
    if ( key == "extras" )
    {
        std::vector<int> all;
        if ( !weighted( value, ExtraWords, all ) ) return false;
        for ( int e : all ) ( e < static_cast<int>( ExtraE::BENCH ) ? look.m_wall : look.m_ground ).push_back( e );
        return true;
    }
    if ( key == "colours" )
    {
        for ( const std::string &pair : splitLine( value, ',' ) )
        {
            const std::vector<std::string> two = splitLine( pair, '/' );
            Color                          a{}, b{};
            if ( two.size() != 2 || !readColour( two[0], a ) || !readColour( two[1], b ) ) return false;
            look.m_colours.emplace_back( a, b );
        }
        return !look.m_colours.empty();
    }
    if ( key == "stone" )
    {
        for ( const std::string &one : splitLine( value, ',' ) )
        {
            Color c{};
            if ( !readColour( one, c ) ) return false;
            look.m_stones.push_back( c );
        }
        return !look.m_stones.empty();
    }
    float *out = key == "plinth" ? &look.m_plinth : key == "arch" ? &look.m_arch : nullptr;
    if ( !out ) return false;
    *out = std::strtof( value.c_str(), nullptr );
    return *out >= 0.0f && *out <= 1.0f;
}

/**
 * @brief The lines, read once and again after the data was reloaded.
 * @return what they say
 */
const Homes &homes()
{
    static DataCache<Homes> cache;
    return cache.get(
        []
        {
            Homes out;
            for ( const std::string &line : dataLines( dataText( "shops.txt" ) ) )
            {
                const std::vector<std::string> f = splitLine( line, '|' );
                if ( f.empty() || f[0] != "home" ) continue;
                HomeLook look;
                bool     good = f.size() == 3 && lifeParseWhere( f[1], look.m_where );
                if ( good )
                    for ( const std::string &word : splitLine( f[2], ' ' ) )
                        if ( !word.empty() ) good = readOption( word, look ) && good;
                if ( !good || look.m_doors.empty() || look.m_windows.empty() || look.m_colours.empty() )
                {
                    ++out.m_errors;
                    continue;
                }
                if ( look.m_stones.empty() ) look.m_stones = { Color{ 184, 176, 160, 255 } };
                out.m_looks.push_back( std::move( look ) );
            }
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
                for ( const HomeLook &look : out.m_looks )
                {
                    const int fits = lifeParticular( look.m_where, ctx );
                    if ( fits <= best ) continue;
                    best = fits;
                    out.m_places[&place] = &look;
                }
            }
            return out;
        } );
}

/** @brief All that a house decides. */
struct House
{
    const HomeLook *m_look = nullptr;            ///< its place's line
    HouseDoorE      m_door = HouseDoorE::PANEL;  ///< the door
    PaneE           m_pane = PaneE::SILL;        ///< the windows
    Color           m_wood{};                    ///< doors and shutters
    Color           m_frame{};                   ///< window frames
    Color           m_stone{};                   ///< surrounds and plinth
    bool            m_arch = false;              ///< round heads
    bool            m_plinth = false;            ///< a plinth
    bool            m_band = false;              ///< a band above the openings
};

/**
 * @brief Decides what a house is.
 * @param[in]  home  one of its bays
 * @param[out] h     the decisions
 * @return false where there is nothing to decide with
 */
bool decide( const HomeFront &home, House &h )
{
    const Homes &all = homes();
    if ( all.m_looks.empty() ) return false;
    const auto at = all.m_places.find( home.m_bay.m_place );
    h.m_look = at == all.m_places.end() ? &all.m_looks.front() : at->second;
    const HomeLook &look = *h.m_look;
    Dice            dice{ home.m_house ^ 0x40FE5ull };
    h.m_door = static_cast<HouseDoorE>( dice.of( look.m_doors ) );
    h.m_pane = static_cast<PaneE>( dice.of( look.m_windows ) );
    const std::pair<Color, Color> &colours = dice.of( look.m_colours );
    h.m_wood = colours.first;
    h.m_frame = colours.second;
    h.m_stone = dice.of( look.m_stones );
    h.m_arch = dice.unit() < look.m_arch;
    h.m_plinth = dice.unit() < look.m_plinth;
    h.m_band = dice.unit() < 0.5f;
    // A carriage gate is the one door of a whole house, a garage is never that.
    if ( home.m_role != HomeBayE::MAIN && h.m_door == HouseDoorE::CARRIAGE ) h.m_door = HouseDoorE::PANEL;
    if ( home.m_role == HomeBayE::MAIN && h.m_door == HouseDoorE::GARAGE ) h.m_door = HouseDoorE::PANEL;
    return true;
}

/** @brief A door or a window: its middle and its half width. */
struct Opening
{
    float m_u;      ///< along the wall
    float m_half;   ///< half its width
    bool  m_door;   ///< a door
};

/** @brief Where a bay's openings lie. */
struct Bay
{
    float                m_half = 3.0f;   ///< half the bay's width
    std::vector<Opening> m_open;          ///< doors and windows
};

/**
 * @brief Lays out a bay.
 * @param[in] home  which
 * @param[in] h     its house
 * @return the openings
 */
Bay layout( const HomeFront &home, const House &h )
{
    Bay b;
    b.m_half = home.m_bay.m_width * 0.5f;
    Dice        dice{ home.m_bay.m_seed ^ 0x1A70ull };
    const float room = 2.0f * b.m_half - 0.6f;
    const bool  wide = h.m_door == HouseDoorE::CARRIAGE || h.m_door == HouseDoorE::GARAGE;
    const float door = wide ? std::min( 2.4f, room * 0.55f ) : std::min( home.m_role == HomeBayE::MAIN ? 1.35f : 1.1f, room * 0.5f );
    if ( home.m_role == HomeBayE::MAIN )
    {
        b.m_open.push_back( { 0.0f, door * 0.5f, true } );
        const float side = b.m_half - 0.3f - door * 0.5f - 0.35f;
        if ( side >= 0.95f )
            for ( float s : { -1.0f, 1.0f } )
                b.m_open.push_back( { s * ( door * 0.5f + 0.35f + side * 0.5f ), std::min( 0.75f, side * 0.5f - 0.1f ), false } );
        return b;
    }
    const bool beside = home.m_role == HomeBayE::BESIDE;
    const int  windows = beside ? ( room >= 5.2f ? 2 : 1 ) : std::clamp( static_cast<int>( room / 2.3f ), 1, 3 );
    const int  n = windows + ( beside ? 1 : 0 );
    const int  doorAt = beside ? ( dice.unit() < 0.5f ? 0 : n - 1 ) : -1;
    const float slot = room / static_cast<float>( n );
    for ( int i = 0; i < n; ++i )
    {
        const float u = -room * 0.5f + slot * ( static_cast<float>( i ) + 0.5f );
        if ( i == doorAt )
            b.m_open.push_back( { u, std::min( door, slot - 0.4f ) * 0.5f, true } );
        else
            b.m_open.push_back( { u, std::min( 1.45f, slot - 0.6f ) * 0.5f, false } );
    }
    return b;
}

constexpr Color Iron{ 40, 40, 44, 255 };       ///< bars, railings, brackets
constexpr Color Brass{ 204, 172, 90, 255 };    ///< knobs, plates, studs
constexpr float WindowFoot = 1.0f;             ///< the windows' sill

/**
 * @brief A half disc (or a flatter one) over an opening, five triangles.
 * @param[in] f     the wall
 * @param[in] u     its middle
 * @param[in] v     its foot
 * @param[in] half  half its width
 * @param[in] rise  its height
 * @param[in] d     how far out
 * @param[in] col   colour
 * @param[in] mat   material
 */
void cap( const Face &f, float u, float v, float half, float rise, float d, Color col, Mat mat = {} )
{
    for ( int i = 0; i < 5; ++i )
    {
        const float a = static_cast<float>( i ) * PI / 5.0f, b = static_cast<float>( i + 1 ) * PI / 5.0f;
        f.m_mesh.tri( f.at( u, v, d ), f.at( u + std::cos( a ) * half, v + std::sin( a ) * rise, d ),
                      f.at( u + std::cos( b ) * half, v + std::sin( b ) * rise, d ), col, mat );
    }
}

/**
 * @brief The colour and material of a pane, lit or dark: a lit one is dim by day and bright from dusk on.
 * @param[in]  lit  whether someone is at home
 * @param[out] col  its colour
 * @return its material
 */
Mat pane( bool lit, Color &col )
{
    col = lit ? Color{ 140, 116, 84, 255 } : Color{ 62, 76, 92, 255 };
    return lit ? Mat{ 0.85f, 0.6f } : Mat{ 0.0f, 0.85f };
}

/**
 * @brief The house door with its surround.
 * @param[in] f     the wall
 * @param[in] o     where
 * @param[in] h     the house
 * @param[in] dice  the bay's dice
 */
void houseDoor( const Face &f, const Opening &o, const House &h, Dice &dice )
{
    const float u0 = o.m_u - o.m_half, u1 = o.m_u + o.m_half;
    const Color wood = h.m_wood, dark = tone( wood, 0.7f );
    const bool  steps = h.m_door == HouseDoorE::STEPS, garage = h.m_door == HouseDoorE::GARAGE;
    const bool  arched = !garage && ( h.m_arch || h.m_door == HouseDoorE::CARRIAGE );
    const float foot = steps ? 0.45f : 0.0f;
    const float head = garage ? 2.6f : steps ? 2.9f : 2.55f;
    const float rise = std::min( o.m_half, 0.55f );
    const float top = head + ( arched ? 0.0f : garage ? 0.14f : 0.5f );
    f.rect( u0 - 0.14f, u1 + 0.14f, 0.0f, arched ? head : top + 0.14f, 0.03f, h.m_stone );
    if ( arched )
    {
        cap( f, o.m_u, head, o.m_half + 0.14f, rise + 0.14f, 0.03f, h.m_stone );
        // Under the arch a fanlight, or the gate's own wood.
        if ( h.m_door == HouseDoorE::CARRIAGE )
            cap( f, o.m_u, head, o.m_half, rise, 0.045f, dark );
        else
        {
            Color     glass{};
            const Mat mat = pane( dice.unit() < 0.5f, glass );
            cap( f, o.m_u, head, o.m_half, rise, 0.045f, glass, mat );
        }
    }
    else if ( !garage )
    {
        Color     glass{};
        const Mat mat = pane( dice.unit() < 0.5f, glass );
        f.rect( u0, u1, head + 0.08f, top, 0.045f, glass, mat );
        f.rect( o.m_u - 0.025f, o.m_u + 0.025f, head + 0.08f, top, 0.05f, h.m_frame );
    }
    switch ( h.m_door )
    {
    case HouseDoorE::PANEL:
    case HouseDoorE::STEPS:
        f.rect( u0, u1, foot, head, 0.045f, wood );
        for ( float s : { -1.0f, 1.0f } )
        {
            const float a = o.m_u + s * o.m_half * 0.5f, w = o.m_half * 0.32f;
            f.rect( a - w, a + w, foot + 0.25f, foot + 0.95f, 0.055f, dark );
            f.rect( a - w, a + w, foot + 1.15f, head - 0.2f, 0.055f, dark );
        }
        f.rect( o.m_u + 0.05f, o.m_u + 0.14f, foot + 1.05f, foot + 1.14f, 0.065f, Brass, Mat{ 0.0f, 0.9f } );
        break;
    case HouseDoorE::CARRIAGE:
        f.rect( u0, u1, 0.0f, head, 0.045f, wood );
        f.rect( o.m_u - 0.02f, o.m_u + 0.02f, 0.0f, head, 0.06f, Iron );
        for ( float s : { -1.0f, 1.0f } )
        {
            const float a = o.m_u + s * o.m_half * 0.5f, w = o.m_half * 0.36f;
            f.rect( a - w, a + w, 0.22f, 0.95f, 0.055f, dark );
            f.rect( a - w, a + w, 1.2f, 2.3f, 0.055f, dark );
            f.rect( o.m_u + s * 0.16f - 0.05f, o.m_u + s * 0.16f + 0.05f, 1.05f, 1.15f, 0.065f, Brass, Mat{ 0.0f, 0.9f } );
        }
        break;
    case HouseDoorE::STUDDED:
        f.rect( u0, u1, 0.0f, head, 0.045f, wood );
        f.rect( o.m_u - 0.02f, o.m_u + 0.02f, 0.0f, head, 0.052f, dark );
        for ( int row = 0; row < 4; ++row )
            for ( int i = 0; i < 4; ++i )
            {
                const float a = u0 + 2.0f * o.m_half * ( static_cast<float>( i ) + 0.5f ) / 4.0f,
                            v = 0.35f + 0.6f * static_cast<float>( row );
                f.m_mesh.tri( f.at( a - 0.05f, v, 0.06f ), f.at( a + 0.05f, v, 0.06f ), f.at( a, v + 0.09f, 0.06f ), Brass,
                              Mat{ 0.0f, 0.8f } );
            }
        break;
    case HouseDoorE::STEEL:
        f.rect( u0, u1, 0.0f, head, 0.045f, wood );
        f.rect( u0 + 0.06f, u1 - 0.06f, 0.06f, 0.4f, 0.052f, dark );
        f.rect( o.m_u - 0.2f, o.m_u + 0.2f, 1.6f, 2.05f, 0.052f, Color{ 64, 74, 86, 255 }, Mat{ 0.0f, 0.8f } );
        for ( float a : { -0.07f, 0.07f } ) f.rect( o.m_u + a - 0.012f, o.m_u + a + 0.012f, 1.6f, 2.05f, 0.06f, Iron );
        f.rect( u1 - 0.18f, u1 - 0.08f, 1.05f, 1.11f, 0.065f, Color{ 190, 192, 196, 255 }, Mat{ 0.0f, 0.9f } );
        break;
    case HouseDoorE::LATTICE:
    {
        Color     glass{};
        const Mat mat = pane( dice.unit() < 0.5f, glass );
        f.rect( u0, u1, 0.0f, head, 0.04f, glass, mat );
        for ( int i = 0; i <= 7; ++i )
        {
            const float a = u0 + 2.0f * o.m_half * static_cast<float>( i ) / 7.0f;
            f.rect( a - 0.025f, a + 0.025f, 0.0f, head, 0.06f, wood );
        }
        for ( float v : { 0.05f, 0.75f, 1.75f, head - 0.06f } ) f.rect( u0, u1, v, v + 0.07f, 0.065f, wood );
        break;
    }
    case HouseDoorE::GARAGE:
        for ( int i = 0; i < 10; ++i )
        {
            const float v = 0.26f * static_cast<float>( i );
            f.rect( u0, u1, v, v + 0.26f, 0.045f, tone( wood, i % 2 ? 1.0f : 0.82f ) );
        }
        f.box( u0 - 0.05f, u1 + 0.05f, head, head + 0.2f, 0.03f, 0.14f, tone( wood, 0.75f ) );
        f.rect( o.m_u - 0.1f, o.m_u + 0.1f, 0.5f, 0.56f, 0.06f, Iron );
        break;
    case HouseDoorE::COUNT: break;
    }
    if ( !steps ) return;
    for ( int i = 0; i < 3; ++i )   // the stoop, each step a little shallower than the one below
    {
        const float v = 0.15f * static_cast<float>( i );
        const float d = 0.58f - 0.17f * static_cast<float>( i ), a = u0 - 0.1f, b = u1 + 0.1f;
        f.rect( a, b, v, v + 0.15f, d, tone( h.m_stone, 0.86f ) );   // riser, tread and the two ends; no underside
        f.m_mesh.quad( f.at( a, v + 0.15f, d ), f.at( b, v + 0.15f, d ), f.at( b, v + 0.15f, 0.04f ), f.at( a, v + 0.15f, 0.04f ),
                       tone( h.m_stone, 1.04f ) );
        for ( float s : { a, b } )
            f.m_mesh.quad( f.at( s, v, 0.04f ), f.at( s, v, d ), f.at( s, v + 0.15f, d ), f.at( s, v + 0.15f, 0.04f ),
                           tone( h.m_stone, 0.76f ) );
    }
    for ( float s : { u0 - 0.1f, u1 + 0.1f } )   // the railing
    {
        f.m_mesh.quad( f.at( s, 0.0f, 0.3f ), f.at( s, 0.0f, 0.34f ), f.at( s, 1.05f, 0.34f ), f.at( s, 1.05f, 0.3f ), Iron );
        f.m_mesh.quad( f.at( s, 1.02f, 0.34f ), f.at( s, 1.07f, 0.34f ), f.at( s, 1.37f, 0.04f ), f.at( s, 1.32f, 0.04f ), Iron );
    }
}

/**
 * @brief A window of the ground floor.
 * @param[in] f     the wall
 * @param[in] o     where
 * @param[in] h     the house
 * @param[in] lit   a light behind it
 * @param[in] open  shutters laid back instead of shut
 */
void houseWindow( const Face &f, const Opening &o, const House &h, bool lit, bool open )
{
    const float u0 = o.m_u - o.m_half, u1 = o.m_u + o.m_half, v0 = WindowFoot, v1 = h.m_arch ? 2.4f : 2.75f;
    const float rise = std::min( o.m_half, 0.45f );
    f.rect( u0 - 0.09f, u1 + 0.09f, v0 - 0.06f, h.m_arch ? v1 : v1 + 0.12f, 0.03f, h.m_frame );
    f.rect( u0 - 0.13f, u1 + 0.13f, v0 - 0.12f, v0, 0.13f, tone( h.m_stone, 0.92f ) );   // the sill: front and top
    f.m_mesh.quad( f.at( u0 - 0.13f, v0, 0.13f ), f.at( u1 + 0.13f, v0, 0.13f ), f.at( u1 + 0.13f, v0, 0.03f ),
                   f.at( u0 - 0.13f, v0, 0.03f ), tone( h.m_stone, 1.08f ) );
    Color     glass{};
    const Mat mat = pane( lit, glass );
    f.rect( u0, u1, v0, v1, 0.04f, glass, mat );
    if ( h.m_arch )
    {
        cap( f, o.m_u, v1, o.m_half + 0.11f, rise + 0.11f, 0.03f, h.m_frame );
        cap( f, o.m_u, v1, o.m_half, rise, 0.045f, glass, mat );
        f.rect( u0, u1, v1 - 0.04f, v1 + 0.02f, 0.052f, h.m_frame );
    }
    auto upright = [&]( float u, float half, float d, Color col ) { f.rect( u - half, u + half, v0, v1, d, col ); };
    auto level = [&]( float v, float half, float d, Color col ) { f.rect( u0, u1, v - half, v + half, d, col ); };
    switch ( h.m_pane )
    {
    case PaneE::SILL:
        upright( o.m_u, 0.03f, 0.05f, h.m_frame );
        level( v0 + ( v1 - v0 ) * 0.68f, 0.03f, 0.052f, h.m_frame );
        level( v0 + ( v1 - v0 ) * 0.34f, 0.02f, 0.054f, h.m_frame );
        break;
    case PaneE::BARS:
        upright( o.m_u, 0.025f, 0.05f, h.m_frame );
        for ( int i = 0; i < 4; ++i ) upright( u0 + 2.0f * o.m_half * ( static_cast<float>( i ) + 0.5f ) / 4.0f, 0.018f, 0.1f, Iron );
        for ( float v : { v0 + 0.12f, v1 - 0.15f } ) level( v, 0.022f, 0.105f, Iron );
        break;
    case PaneE::SHUTTER:
    {
        upright( o.m_u, 0.02f, 0.048f, h.m_frame );
        for ( float s : { -1.0f, 1.0f } )
        {
            // Shut, the leaves meet in the middle; laid back, they lie on the wall beside the window.
            const float a = o.m_u + s * ( open ? o.m_half * 1.5f + 0.1f : o.m_half * 0.5f ), w = o.m_half * 0.5f - 0.01f;
            f.rect( a - w, a + w, v0, v1, 0.07f, h.m_wood );
            for ( int k = 0; k < 3; ++k )
            {
                const float v = v0 + 0.25f + ( v1 - v0 - 0.5f ) * static_cast<float>( k ) / 2.0f;
                f.rect( a - w + 0.06f, a + w - 0.06f, v - 0.035f, v + 0.035f, 0.076f, tone( h.m_wood, 0.68f ) );
            }
        }
        break;
    }
    case PaneE::LATTICE:
        for ( int i = 0; i <= 5; ++i ) upright( u0 + 2.0f * o.m_half * static_cast<float>( i ) / 5.0f, 0.022f, 0.09f, h.m_wood );
        for ( int i = 0; i <= 4; ++i ) level( v0 + ( v1 - v0 ) * static_cast<float>( i ) / 4.0f, 0.025f, 0.095f, h.m_wood );
        break;
    case PaneE::BLIND:
    {
        const float low = v1 - ( v1 - v0 ) * ( lit ? 0.35f : 0.65f );
        upright( o.m_u, 0.025f, 0.048f, h.m_frame );
        f.rect( u0, u1, low, v1, 0.055f, Color{ 214, 204, 180, 255 }, lit ? Mat{ 0.3f, 0.0f } : Mat{} );
        level( low, 0.03f, 0.065f, h.m_wood );
        f.box( u0 - 0.03f, u1 + 0.03f, v1 - 0.06f, v1 + 0.08f, 0.04f, 0.12f, h.m_wood );
        break;
    }
    case PaneE::CURTAIN:
        for ( float s : { -1.0f, 1.0f } )   // tied back to the sides
        {
            const float a = o.m_u + s * o.m_half;
            f.m_mesh.tri( f.at( a, v1, 0.05f ), f.at( a - s * o.m_half * 0.85f, v1, 0.05f ), f.at( a, v0 + 0.55f, 0.05f ),
                          Color{ 222, 214, 196, 255 }, lit ? Mat{ 0.4f, 0.0f } : Mat{} );
            f.rect( std::min( a, a - s * 0.16f ), std::max( a, a - s * 0.16f ), v0, v0 + 0.55f, 0.05f, Color{ 214, 206, 188, 255 } );
        }
        upright( o.m_u, 0.03f, 0.056f, h.m_frame );
        level( v1 - 0.3f, 0.025f, 0.058f, h.m_frame );
        break;
    case PaneE::COUNT: break;
    }
}

/**
 * @brief The free stretches of the wall between the openings (which lie left to right).
 * @param[in] bay  the bay
 * @return from and to, left to right
 */
std::vector<std::pair<float, float>> gaps( const Bay &bay )
{
    std::vector<std::pair<float, float>> out;
    float                                from = -bay.m_half + 0.08f;
    for ( const Opening &o : bay.m_open )
    {
        const float a = o.m_u - o.m_half - 0.16f, b = o.m_u + o.m_half + 0.16f;
        if ( a > from ) out.emplace_back( from, a );
        from = std::max( from, b );
    }
    if ( bay.m_half - 0.08f > from ) out.emplace_back( from, bay.m_half - 0.08f );
    return out;
}

/**
 * @brief Takes a place of a width out of the free stretches.
 * @param[in,out] free  the stretches
 * @param[in]     wide  what is wanted
 * @param[in]     dice  the bay's dice
 * @param[out]    u     its middle
 * @return false if nothing is wide enough
 */
bool take( std::vector<std::pair<float, float>> &free, float wide, Dice &dice, float &u )
{
    const size_t n = free.size();
    const size_t first = n ? static_cast<size_t>( dice.next() % n ) : 0;
    for ( size_t k = 0; k < n; ++k )
    {
        std::pair<float, float> &g = free[( first + k ) % n];
        if ( g.second - g.first < wide ) continue;
        u = g.first + wide * 0.5f;
        g.first += wide + 0.06f;
        return true;
    }
    return false;
}

/**
 * @brief One thing on the wall.
 * @param[in]     f     the wall
 * @param[in]     what  which
 * @param[in]     bay   the bay
 * @param[in]     h     the house
 * @param[in,out] free  the free stretches
 * @param[in]     dice  the bay's dice
 */
void onWall( const Face &f, ExtraE what, const Bay &bay, const House &h, std::vector<std::pair<float, float>> &free, Dice &dice )
{
    float u = 0.0f;
    switch ( what )
    {
    case ExtraE::PLATE:
        if ( !take( free, 0.3f, dice, u ) ) return;
        f.rect( u - 0.13f, u + 0.13f, 1.85f, 2.08f, 0.045f, Color{ 32, 56, 120, 255 }, Mat{ 0.15f, 0.6f } );
        f.rect( u - 0.07f, u + 0.07f, 1.93f, 2.0f, 0.05f, Color{ 232, 232, 226, 255 }, Mat{ 0.15f, 0.6f } );
        break;
    case ExtraE::BELL:
        if ( !take( free, 0.24f, dice, u ) ) return;
        f.rect( u - 0.1f, u + 0.1f, 1.15f, 1.55f, 0.045f, Brass, Mat{ 0.0f, 0.8f } );
        for ( int i = 0; i < 4; ++i )
            f.rect( u - 0.06f, u + 0.02f, 1.2f + 0.08f * static_cast<float>( i ), 1.24f + 0.08f * static_cast<float>( i ), 0.05f, Iron );
        break;
    case ExtraE::LAMP:
        if ( !take( free, 0.32f, dice, u ) ) return;
        f.rod( u, 2.75f, 0.03f, u, 2.75f, 0.2f, 0.018f, Iron );
        f.box( u - 0.09f, u + 0.09f, 2.45f, 2.72f, 0.12f, 0.28f, Color{ 236, 200, 130, 255 }, Mat{ 0.85f, 0.3f } );
        f.box( u - 0.12f, u + 0.12f, 2.72f, 2.77f, 0.09f, 0.31f, Iron );
        break;
    case ExtraE::LETTERS:
        if ( !take( free, 0.55f, dice, u ) ) return;
        f.box( u - 0.24f, u + 0.24f, 1.05f, 1.5f, 0.03f, 0.13f, Color{ 120, 124, 128, 255 }, Mat{ 0.0f, 0.5f } );
        for ( float a : { -0.12f, 0.12f } )
            for ( float v : { 1.18f, 1.37f } ) f.rect( u + a - 0.08f, u + a + 0.08f, v, v + 0.035f, 0.135f, Iron );
        break;
    case ExtraE::GASBOX:
        if ( !take( free, 0.5f, dice, u ) ) return;
        f.box( u - 0.22f, u + 0.22f, 0.62f, 1.2f, 0.03f, 0.18f, Color{ 190, 186, 170, 255 } );
        f.rect( u - 0.05f, u + 0.05f, 0.86f, 0.96f, 0.185f, Iron );
        f.rod( u, -0.1f, 0.09f, u, 0.62f, 0.09f, 0.025f, Color{ 120, 116, 104, 255 } );
        break;
    case ExtraE::AIRCON:
    {
        // Above one of the windows.
        if ( bay.m_open.empty() ) return;
        const Opening &o = bay.m_open[static_cast<size_t>( dice.next() % bay.m_open.size() )];
        if ( o.m_door ) return;
        f.box( o.m_u - 0.42f, o.m_u + 0.42f, 3.35f, 3.9f, 0.03f, 0.3f, Color{ 214, 214, 208, 255 } );
        f.rect( o.m_u - 0.32f, o.m_u + 0.1f, 3.43f, 3.82f, 0.305f, Color{ 96, 100, 104, 255 } );
        break;
    }
    case ExtraE::PIPE:
    {
        const float s = dice.unit() < 0.5f ? -1.0f : 1.0f, a = s * ( bay.m_half - 0.14f );
        f.rod( a, -0.2f, 0.09f, a, 4.2f, 0.09f, 0.055f, Color{ 112, 112, 116, 255 } );
        for ( float v : { 1.1f, 3.0f } ) f.rect( a - 0.09f, a + 0.09f, v, v + 0.06f, 0.15f, Iron );
        break;
    }
    case ExtraE::LANTERN:
        for ( const Opening &o : bay.m_open )
        {
            if ( !o.m_door ) continue;
            for ( float s : { -1.0f, 1.0f } )
            {
                const float a = o.m_u + s * ( o.m_half + 0.22f );
                if ( std::abs( a ) > bay.m_half - 0.2f ) continue;
                f.box( a - 0.13f, a + 0.13f, 2.34f, 2.66f, 0.07f, 0.31f, Color{ 206, 40, 32, 255 }, Mat{ 0.85f, 0.2f } );
                f.rect( a - 0.09f, a + 0.09f, 2.66f, 2.72f, 0.3f, Brass );
                f.rect( a - 0.03f, a + 0.03f, 2.16f, 2.34f, 0.19f, Brass );
            }
        }
        break;
    case ExtraE::CANOPY:
        for ( const Opening &o : bay.m_open )
        {
            if ( !o.m_door || h.m_arch || h.m_door == HouseDoorE::CARRIAGE || h.m_door == HouseDoorE::GARAGE ) continue;
            const float v = h.m_door == HouseDoorE::STEPS ? 3.55f : 3.2f;
            f.box( o.m_u - o.m_half - 0.2f, o.m_u + o.m_half + 0.2f, v, v + 0.09f, 0.03f, 0.34f, tone( h.m_wood, 0.9f ) );
            for ( float a : { o.m_u - o.m_half - 0.1f, o.m_u + o.m_half + 0.1f } )
                f.m_mesh.tri( f.at( a, v, 0.04f ), f.at( a, v, 0.3f ), f.at( a, v - 0.3f, 0.04f ), Iron );
        }
        break;
    default: break;
    }
}

/**
 * @brief The layout with the openings left to right.
 * @param[in] home  which
 * @param[in] h     its house
 * @return the bay
 */
Bay sortedLayout( const HomeFront &home, const House &h )
{
    Bay b = layout( home, h );
    std::sort( b.m_open.begin(), b.m_open.end(), []( const Opening &a, const Opening &c ) { return a.m_u < c.m_u; } );
    return b;
}

}   // namespace

void buildHome( const HomeFront &home, MeshBuilder &near, MeshBuilder &far )
{
    House h;
    if ( !decide( home, h ) ) return;
    const Face f{ near, home.m_bay.m_wall, home.m_bay.m_out }, g{ far, home.m_bay.m_wall, home.m_bay.m_out };
    const Bay  bay = sortedLayout( home, h );
    const float hw = bay.m_half;
    Dice        dice{ home.m_bay.m_seed ^ 0x3A11ull };
    if ( h.m_plinth )
    {
        const Color foot = tone( h.m_stone, 0.78f );
        f.rect( -hw, hw, -0.4f, 0.55f, 0.022f, foot );
        f.rect( -hw, hw, 0.55f, 0.62f, 0.026f, tone( h.m_stone, 1.06f ) );
    }
    if ( h.m_band )
    {
        f.rect( -hw, hw, 3.93f, 4.08f, 0.024f, h.m_stone );
        f.rect( -hw, hw, 3.9f, 3.93f, 0.024f, tone( h.m_stone, 0.7f ) );
    }
    const bool shutters = h.m_pane == PaneE::SHUTTER;
    Bay        covered = bay;   // shutters laid back take their room on the wall too
    for ( const Opening &o : bay.m_open )
    {
        if ( o.m_door )
        {
            houseDoor( f, o, h, dice );
            const bool  arched = h.m_arch || h.m_door == HouseDoorE::CARRIAGE;
            const float top = h.m_door == HouseDoorE::GARAGE ? 2.6f : arched ? 2.9f : 3.05f;
            g.rect( o.m_u - o.m_half, o.m_u + o.m_half, 0.0f, top, 0.05f, h.m_wood );
            continue;
        }
        const bool lit = dice.unit() < 0.5f;
        // Laid back only where the wall beside the window has room for the leaves.
        bool roomy = 2.0f * o.m_half + 0.12f < hw - std::abs( o.m_u );
        for ( const Opening &p : bay.m_open )
            if ( &p != &o ) roomy = roomy && std::abs( p.m_u - o.m_u ) > 2.0f * o.m_half + p.m_half + 0.3f;
        const bool open = shutters && roomy && dice.unit() < 0.4f;
        houseWindow( f, o, h, lit, open );
        if ( open ) covered.m_open[static_cast<size_t>( &o - bay.m_open.data() )].m_half = 2.0f * o.m_half + 0.1f;
        Color     glass{};
        const Mat mat = pane( lit, glass );
        const bool shut = shutters && !open;
        g.rect( o.m_u - o.m_half, o.m_u + o.m_half, WindowFoot, 2.75f, 0.05f, shut ? h.m_wood : glass, shut ? Mat{} : mat );
    }
    // Two things on the wall, not the same twice.
    std::vector<std::pair<float, float>> free = gaps( covered );
    const std::vector<int>              &wall = h.m_look->m_wall;
    if ( wall.empty() ) return;
    const int one = dice.of( wall );
    onWall( f, static_cast<ExtraE>( one ), bay, h, free, dice );
    const int two = dice.of( wall );
    if ( two != one && bay.m_open.size() < 3 ) onWall( f, static_cast<ExtraE>( two ), bay, h, free, dice );
}

void buildHomeThings( const HomeFront &home, MeshBuilder &near )
{
    House h;
    if ( !decide( home, h ) || h.m_look->m_ground.empty() ) return;
    Dice dice{ home.m_bay.m_seed ^ 0x7416ull };
    if ( dice.unit() > 0.55f ) return;
    const Face f{ near, home.m_bay.m_wall, home.m_bay.m_out };
    const Bay  bay = sortedLayout( home, h );
    const auto what = static_cast<ExtraE>( dice.of( h.m_look->m_ground ) );
    // The door stays free; under the windows anything may stand.
    std::vector<std::pair<float, float>> free;
    float                                from = -bay.m_half + 0.1f;
    for ( const Opening &o : bay.m_open )
    {
        if ( !o.m_door ) continue;
        if ( o.m_u - o.m_half - 0.2f > from ) free.emplace_back( from, o.m_u - o.m_half - 0.2f );
        from = o.m_u + o.m_half + 0.2f;
    }
    if ( bay.m_half - 0.1f > from ) free.emplace_back( from, bay.m_half - 0.1f );
    float       u = 0.0f;
    const Color wood = h.m_wood;
    if ( what == ExtraE::BENCH )
    {
        if ( !take( free, 1.6f, dice, u ) ) return;
        f.box( u - 0.75f, u + 0.75f, 0.42f, 0.49f, 0.1f, 0.52f, tone( wood, 1.25f ) );
        f.box( u - 0.75f, u + 0.75f, 0.66f, 0.9f, 0.09f, 0.14f, tone( wood, 1.25f ) );
        for ( float s : { -0.65f, 0.65f } ) f.box( u + s - 0.04f, u + s + 0.04f, 0.0f, 0.42f, 0.14f, 0.46f, Iron );
    }
    else if ( what == ExtraE::POTS )
    {
        if ( !take( free, 1.0f, dice, u ) ) return;
        const Color clay = dice.unit() < 0.3f ? Color{ 52, 92, 130, 255 } : Color{ 174, 98, 62, 255 };
        for ( float s : { -0.24f, 0.24f } )
        {
            const float k = 0.75f + 0.35f * dice.unit();
            const Color leaf = tone( Color{ 62, 116, 54, 255 }, 0.85f + 0.3f * dice.unit() );
            f.can( u + s, 0.0f, 0.3f, 0.12f * k, 0.18f * k, 0.34f * k, 5, clay );
            if ( s < 0.0f )   // one bushy, one upright
                f.lump( u + s, 0.54f * k, 0.3f, Vector3{ 0.21f * k, 0.27f * k, 0.21f * k }, leaf, dice.next() );
            else
                f.can( u + s, 0.3f * k, 0.3f, 0.17f * k, 0.0f, 0.75f * k, 6, leaf );
        }
    }
    else if ( what == ExtraE::BICYCLE )
    {
        if ( !take( free, 1.8f, dice, u ) ) return;
        static const std::array<Color, 4> paints = { { { 34, 34, 38, 255 }, { 150, 36, 34, 255 }, { 36, 90, 120, 255 }, { 60, 110, 80, 255 } } };
        const Color paint = paints[static_cast<size_t>( dice.next() % paints.size() )];
        const float r = 0.34f, d = 0.26f;
        for ( float w : { -0.52f, 0.52f } )
            for ( int k = 0; k < 8; ++k )
            {
                const float a = static_cast<float>( k ) * PI / 4.0f, b = a + PI / 4.0f;
                f.m_mesh.quad( f.at( u + w + std::cos( a ) * r, r + std::sin( a ) * r, d ),
                               f.at( u + w + std::cos( b ) * r, r + std::sin( b ) * r, d ),
                               f.at( u + w + std::cos( b ) * r * 0.82f, r + std::sin( b ) * r * 0.82f, d ),
                               f.at( u + w + std::cos( a ) * r * 0.82f, r + std::sin( a ) * r * 0.82f, d ), Iron );
            }
        // A bar of the frame as a flat strip.
        auto bar = [&]( float u0, float v0, float u1, float v1 )
        {
            f.m_mesh.quad( f.at( u + u0 - 0.02f, v0, d + 0.01f ), f.at( u + u0 + 0.02f, v0, d + 0.01f ),
                           f.at( u + u1 + 0.02f, v1, d + 0.01f ), f.at( u + u1 - 0.02f, v1, d + 0.01f ), paint );
        };
        bar( -0.52f, r, -0.12f, 0.82f );
        bar( 0.02f, 0.34f, 0.38f, 0.82f );
        bar( 0.02f, 0.34f, -0.15f, 0.94f );
        bar( 0.52f, r, 0.34f, 1.0f );
        f.rect( u - 0.14f, u + 0.38f, 0.8f, 0.84f, d + 0.012f, paint );
        f.rect( u - 0.52f, u + 0.02f, r - 0.02f, r + 0.02f, d + 0.014f, paint );
        f.rect( u - 0.27f, u - 0.04f, 0.92f, 0.98f, d + 0.016f, Iron );
        f.rect( u + 0.22f, u + 0.42f, 0.98f, 1.02f, d + 0.016f, Iron );
    }
}

HomeChoice homeChoice( const HomeFront &home )
{
    HomeChoice out;
    House      h;
    if ( !decide( home, h ) ) return out;
    out.m_door = DoorWords[static_cast<size_t>( h.m_door )];
    out.m_window = PaneWords[static_cast<size_t>( h.m_pane )];
    out.m_arch = h.m_arch;
    out.m_plinth = h.m_plinth;
    return out;
}

int homeErrors()
{
    return homes().m_errors;
}

}   // namespace sunstreak
