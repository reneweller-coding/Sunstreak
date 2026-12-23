/**
 * @file PlaceSounds.cpp
 * @brief Reads data/sounds.txt, puts the sources beside the road and chooses which of them are heard.
 * @author Rene Weller
 */
#include "PlaceSounds.h"

#include "Audio.h"
#include "Data.h"
#include "MathUtil.h"
#include "Rng.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace sunstreak
{
namespace
{

/** @brief The names of the sounds, in SoundE's order. */
const char *const SoundNames[] = {
    "church_bells", "mission_bell", "orthodox_bells", "temple_bell", "brass_bells",  "gamelan",     "gongs_chimes",
    "call",         "market",       "playground",     "football",    "accordion",    "bandoneon",   "mariachi",
    "oud",          "sitar",        "erhu",           "koto",        "kora",         "mbira",       "steelpan",
    "bagpipe",      "balalaika",    "andean_flute",   "didgeridoo",  "tuktuks",      "scooters",    "tram_bell",
    "train_horn",   "train_whistle", "ship_horn",     "ice_cream",   "jp_crossing",  "ped_signal",  "seagulls",
    "tropical_birds", "parrots",    "howlers",        "elephants",   "hyenas",       "wolves",      "loons",
    "frogs",        "sheep_bells",  "rooster",        "dogs",        "wind_chimes",  "woodpecker",  "desert_wind" };
static_assert( std::size( SoundNames ) == static_cast<size_t>( SoundCount ) );

/** @brief All that is read from the file. */
struct Sounds
{
    std::vector<SoundLine> m_lines;        ///< its lines
    int                    m_errors = 0;   ///< wrong ones
};

/**
 * @brief Reads the place column: town, village, field, coast, lake, any, shape:NAME.
 * @param[in]     text  the column
 * @param[in,out] line  the line it belongs to
 * @return false if a word is wrong
 */
bool readPlaces( const std::string &text, SoundLine &line )
{
    for ( const std::string &word : splitLine( text, ',' ) )
    {
        if ( word == "town" )
            line.m_kinds |= PlaceTown;
        else if ( word == "village" )
            line.m_kinds |= PlaceVillage;
        else if ( word == "field" )
            line.m_kinds |= PlaceField;
        else if ( word == "coast" )
            line.m_kinds |= PlaceCoast;
        else if ( word == "lake" )
            line.m_kinds |= PlaceLake;
        else if ( word == "any" )
            line.m_kinds |= PlaceAny;
        else if ( word.rfind( "shape:", 0 ) == 0 )
        {
            const std::string name = word.substr( 6 );
            const int         kind = propKindByName( name ), mark = landmarkByName( name );
            if ( kind < 0 && mark < 0 ) return false;
            if ( kind >= 0 ) line.m_shapeKinds.push_back( kind );
            if ( mark >= 0 ) line.m_shapeMarks.push_back( mark );
        }
        else
            return false;
    }
    return line.m_kinds || !line.m_shapeKinds.empty() || !line.m_shapeMarks.empty();
}

/**
 * @brief Reads the time column: any, dawn, day, dusk, night, prayer.
 * @param[in]  text   the column
 * @param[out] times  Sound* bits
 * @return false if a word is wrong
 */
bool readTimes( const std::string &text, uint8_t &times )
{
    times = 0;
    for ( const std::string &word : splitLine( text, ',' ) )
    {
        if ( word == "any" )
            times |= SoundAnyTime;
        else if ( word == "dawn" )
            times |= SoundDawn;
        else if ( word == "day" )
            times |= SoundDay;
        else if ( word == "dusk" )
            times |= SoundDusk;
        else if ( word == "night" )
            times |= SoundNight;
        else if ( word == "prayer" )
            times |= SoundPrayer;
        else
            return false;
    }
    return times != 0;
}

/**
 * @brief Reads a number that fills the whole column.
 * @param[in]  text  the column
 * @param[out] v     the number
 * @return false if it is none
 */
bool number( const std::string &text, float &v )
{
    char *end = nullptr;
    v = std::strtof( text.c_str(), &end );
    return !text.empty() && *end == 0 && std::isfinite( v );
}

/**
 * @brief Reads one line: SOUND | WHERE | PLACE | TIME | PER KM | LOUDNESS | REACH.
 * @param[in]  text  the line
 * @param[out] out   what it says
 * @return false if something of it is wrong
 */
bool readLine( const std::string &text, SoundLine &out )
{
    const std::vector<std::string> f = splitLine( text, '|' );
    if ( f.size() != 7 ) return false;
    out.m_sound = soundByName( f[0] );
    return out.m_sound != SoundE::COUNT && lifeParseWhere( f[1], out.m_where ) && readPlaces( f[2], out ) &&
           readTimes( f[3], out.m_times ) && number( f[4], out.m_perKm ) && number( f[5], out.m_loud ) &&
           number( f[6], out.m_reach ) && out.m_perKm > 0.0f && out.m_perKm <= 1000.0f / SoundCell &&
           out.m_loud > 0.0f && out.m_loud <= 1.0f && out.m_reach >= 80.0f && out.m_reach <= SoundReachMost;
}

/**
 * @brief The file, read once and again after the data was reloaded.
 * @return what it says
 */
const Sounds &sounds()
{
    static DataCache<Sounds> cache;
    return cache.get(
        []
        {
            Sounds out;
            for ( const std::string &text : dataLines( dataText( "sounds.txt" ) ) )
            {
                SoundLine line;
                if ( readLine( text, line ) )
                    out.m_lines.push_back( std::move( line ) );
                else
                    ++out.m_errors;
            }
            return out;
        } );
}

}   // namespace

const char *soundName( SoundE s )
{
    return s < SoundE::COUNT ? SoundNames[static_cast<size_t>( s )] : "";
}

SoundE soundByName( const std::string &name )
{
    for ( int k = 0; k < SoundCount; ++k )
        if ( name == SoundNames[k] ) return static_cast<SoundE>( k );
    return SoundE::COUNT;
}

const std::vector<SoundLine> &soundLines()
{
    return sounds().m_lines;
}

int soundErrors()
{
    return sounds().m_errors;
}

SoundPlace soundPlaceOf( const BiomeDef &def )
{
    SoundPlace p;
    if ( !def.m_country || def.m_underwater || def.m_crossing != CrossingE::NONE ) return p;
    p.m_def = &def;
    p.m_ctx.m_country = def.m_country;
    p.m_ctx.m_region = def.m_region;
    p.m_ctx.m_place = def.m_name;
    p.m_ctx.m_fleet = countryInfo( def.m_country ).m_fleet;
    p.m_ctx.m_climate = def.m_climate;
    p.m_ctx.m_altitude = def.m_altitude;
    // A town by its streets (lamps, many lanes), a village by its houses; anything that is no town is also open country.
    bool houses = false;
    for ( const PropRule &r : def.m_props )
    {
        switch ( r.m_kind )
        {
        case PropKindE::HOUSE:
        case PropKindE::COTTAGE:
        case PropKindE::FLAT_HOUSE:
        case PropKindE::ROW_HOUSES:
        case PropKindE::HALF_TIMBER:
        case PropKindE::CHALET:
        case PropKindE::ADOBE:
        case PropKindE::HUT:
        case PropKindE::RONDAVEL:
        case PropKindE::HANOK:
        case PropKindE::GASSHO:
        case PropKindE::HUIZHOU_HOUSE:
        case PropKindE::SNOW_HOUSE:
        case PropKindE::CHURCH:
        case PropKindE::ONION_CHURCH:
        case PropKindE::MOSQUE: houses = true; break;
        default: break;
        }
        if ( r.m_variant >= 0 && r.m_kind == PropKindE::LANDMARK )
        {
            const std::string name = landmarkName( r.m_variant );
            for ( const char *word : { "HOUSE", "CASITA", "MACHIYA", "IZBA", "COTTAGE" } )
                houses = houses || name.find( word ) != std::string::npos;
        }
    }
    const bool town = def.m_lanes >= 3 || def.m_lampSpacing > 0.0f;
    p.m_kinds = town ? PlaceTown : static_cast<uint8_t>( PlaceField | ( houses ? PlaceVillage : 0 ) );
    if ( std::max( def.m_terrain.m_waterLeft, def.m_terrain.m_waterRight ) > 0.5f )
        p.m_kinds |= def.m_fresh ? PlaceLake : PlaceCoast;
    return p;
}

bool soundFits( const SoundLine &line, const SoundPlace &place )
{
    if ( !place.m_def || !lifeBelongs( line.m_where, place.m_ctx ) ) return false;
    if ( line.m_kinds & place.m_kinds ) return true;
    for ( const PropRule &r : place.m_def->m_props )
    {
        if ( std::find( line.m_shapeKinds.begin(), line.m_shapeKinds.end(), static_cast<int>( r.m_kind ) ) !=
             line.m_shapeKinds.end() )
            return true;
        if ( r.m_kind == PropKindE::LANDMARK && std::find( line.m_shapeMarks.begin(), line.m_shapeMarks.end(),
                                                           static_cast<int>( r.m_variant ) ) != line.m_shapeMarks.end() )
            return true;
    }
    return false;
}

void soundSources( uint64_t seed, double from, double to, const std::function<const SoundPlace &( double )> &placeAt,
                   std::vector<SoundSource> &out )
{
    const std::vector<SoundLine> &lines = soundLines();
    const long first = static_cast<long>( std::floor( std::max( 0.0, from ) / SoundCell ) );
    const long last = static_cast<long>( std::floor( std::max( 0.0, to ) / SoundCell ) );
    for ( long cell = first; cell <= last; ++cell )
        for ( size_t i = 0; i < lines.size(); ++i )
        {
            const SoundLine &line = lines[i];
            const uint64_t   h = hash64( hash64( seed ^ ( 0x50C4D5ull + i * 0x9E3779B9ull ) ) +
                                         static_cast<uint64_t>( cell ) );
            if ( hashFloat( h, 0 ) >= line.m_perKm * SoundCell / 1000.0f ) continue;
            const double s = ( static_cast<double>( cell ) + hashFloat( h, 1 ) ) * SoundCell;
            if ( s < from || s > to || !soundFits( line, placeAt( s ) ) ) continue;
            SoundSource src;
            src.m_id = static_cast<uint32_t>( hash64( h + 2 ) ) | 1u;
            src.m_sound = line.m_sound;
            src.m_s = s;
            src.m_side = hash64( h + 3 ) & 1 ? 1.0f : -1.0f;
            src.m_off = SoundNearest + ( SoundFarthest - SoundNearest ) * hashFloat( h, 4 );
            src.m_loud = line.m_loud;
            src.m_reach = line.m_reach;
            src.m_times = line.m_times;
            out.push_back( src );
        }
}

uint8_t soundTime( float hour, float stars, float sun )
{
    uint8_t t = 0;
    if ( hour >= 0.0f )
    {
        if ( hour >= 5.0f && hour < 8.5f )
            t = SoundDawn;
        else if ( hour >= 17.5f && hour < 21.0f )
            t = SoundDusk;
        else
            t = hour >= 8.5f && hour < 17.5f ? SoundDay : SoundNight;
        // The five times of prayer, roughly: daybreak, noon, afternoon, sunset and nightfall.
        for ( const float at : { 5.8f, 12.5f, 15.8f, 19.5f, 21.2f } )
            if ( std::abs( hour - at ) < 0.9f ) t |= SoundPrayer;
        return t;
    }
    // The place keeps its own light: a low sun may be morning or evening, and it may well be a time of prayer.
    t = stars > 0.5f ? SoundNight : sun < 14.0f ? static_cast<uint8_t>( SoundDawn | SoundDusk ) : SoundDay;
    return static_cast<uint8_t>( t | SoundPrayer );
}

SoundFeed hearSource( const SoundSource &src, const SoundEar &ear )
{
    SoundFeed f;
    // A sound of the prayer times needs one; every other any of its times of day.
    if ( !( src.m_times & ear.m_time ) ) return f;
    const float along = static_cast<float>( src.m_s - ear.m_s );
    const float across = src.m_side * ( ear.m_halfWidth + src.m_off ) - ear.m_x;
    const float r = std::sqrt( along * along + across * across );
    if ( r >= src.m_reach ) return f;
    // Fading in from the edge of its reach, a little louder the nearer it stands.
    const float near = 40.0f / ( 40.0f + std::max( 0.0f, r - 30.0f ) * 0.35f );
    float       gain = src.m_loud * near * ( 1.0f - smoothstepf( src.m_reach * 0.45f, src.m_reach, r ) );
    // The wind of speed, walls, water and rain.
    gain *= 1.0f - 0.45f * smoothstepf( 20.0f, 80.0f, ear.m_speed );
    gain *= ( 1.0f - 0.75f * ear.m_tunnel ) * ( 1.0f - 0.8f * ear.m_under ) * ( 1.0f - 0.45f * ear.m_rain );
    f.m_id = src.m_id;
    f.m_sound = src.m_sound;
    f.m_gain = gain;
    f.m_pan = 0.85f * clampf( across / std::max( 20.0f, r ), -1.0f, 1.0f );
    // A third of the true shift: enough to hear it pass, not so much that tunes go out of tune.
    f.m_pitch = 1.0f + 0.35f * ( doppler( ear.m_speed * along / std::max( 1.0f, r ) ) - 1.0f );
    f.m_muffle = std::max( ear.m_tunnel * 0.7f, ear.m_under );
    return f;
}

const SoundFeeds &SoundStage::update( const std::vector<SoundSource> &sources, const SoundEar &ear )
{
    // The loudest three, one of each sound; a source that sounds already counts for more, so they do not take turns.
    struct Heard
    {
        SoundFeed m_feed;
        float     m_score = 0.0f;
    };
    std::array<Heard, SoundSlots> best{};
    for ( const SoundSource &src : sources )
    {
        Heard h{ hearSource( src, ear ), 0.0f };
        if ( h.m_feed.m_gain <= 0.004f ) continue;
        h.m_score = h.m_feed.m_gain;
        for ( const SoundFeed &f : m_feeds )
            if ( f.m_id == h.m_feed.m_id ) h.m_score *= 1.5f;
        auto same = std::find_if( best.begin(), best.end(),
                                  [&]( const Heard &b ) { return b.m_feed.m_sound == h.m_feed.m_sound; } );
        auto at = same != best.end()
                      ? same
                      : std::min_element( best.begin(), best.end(),
                                          []( const Heard &a, const Heard &b ) { return a.m_score < b.m_score; } );
        if ( h.m_score > at->m_score ) *at = h;
    }
    SoundFeeds next{};
    bool       placed[SoundSlots] = {};
    for ( int k = 0; k < SoundSlots; ++k )
        for ( int i = 0; i < SoundSlots; ++i )
            if ( m_feeds[i].m_id && best[k].m_feed.m_id == m_feeds[i].m_id && !placed[k] )
            {
                next[i] = best[k].m_feed;
                placed[k] = true;
            }
    for ( int k = 0; k < SoundSlots; ++k )
        for ( int i = 0; i < SoundSlots && !placed[k] && best[k].m_feed.m_id; ++i )
            if ( !next[i].m_id )
            {
                next[i] = best[k].m_feed;
                placed[k] = true;
            }
    m_feeds = next;
    return m_feeds;
}

}   // namespace sunstreak
