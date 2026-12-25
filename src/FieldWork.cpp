/**
 * @file FieldWork.cpp
 * @brief The work on the fields: the data, the paths the machines drive and their models.
 * @author Rene Weller
 */
#include "FieldWork.h"

#include "Data.h"
#include "FarmPlace.h"
#include "Fields.h"
#include "MathUtil.h"
#include "Rng.h"
#include "Track.h"
#include "Verge.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <initializer_list>

namespace sunstreak
{

namespace
{

int g_workErrors = 0;   ///< wrong lines in the last read

/** @brief What a machine of the table is. */
struct MachineInfo
{
    const char *m_name;    ///< its name in data/fieldwork.txt
    float       m_speed;   ///< km/h
    float       m_width;   ///< the strip it works (m), without an implement
};

/** @brief The machines, in the order of MachineE. */
constexpr MachineInfo Machines[static_cast<int>( MachineE::COUNT )] = {
    { "tractor", 7.5f, 3.2f },        { "old_tractor", 6.0f, 2.4f },  { "walker", 3.5f, 1.6f },
    { "combine", 5.5f, 6.4f },        { "rice_combine", 4.0f, 2.2f }, { "grape", 4.5f, 2.6f },
    { "cotton", 5.0f, 4.0f },         { "cane", 4.5f, 2.4f },         { "straddle", 5.0f, 2.2f },
    { "lavender", 4.5f, 2.4f },       { "olive", 0.4f, 4.8f },        { "telehandler", 7.0f, 2.6f },
    { "quad", 7.0f, 4.0f },           { "rice_planter", 4.0f, 2.0f }, { "three_wheeler", 9.0f, 2.0f },
    { "reel", 0.05f, 2.4f },          { "thresher", 0.02f, 3.4f },    { "duster", 95.0f, 12.0f },
    { "drone", 16.0f, 3.0f },         { "iron_buffalo", 6.0f, 2.0f }, { "ox_plough", 2.6f, 1.8f },
    { "buffalo", 2.2f, 1.8f },        { "horse_plough", 3.2f, 1.6f }, { "horse_team", 3.5f, 3.6f },
    { "yak_plough", 2.2f, 1.8f },     { "mule", 2.8f, 1.6f },         { "camel", 3.0f, 1.8f },
    { "donkey_cart", 4.5f, 2.6f },    { "hay_wagon", 4.0f, 2.4f },    { "cane_cart", 3.0f, 2.6f },
    { "foot_plough", 0.3f, 3.2f },    { "hoeing", 0.35f, 4.8f },      { "pickers", 0.3f, 4.8f },
    { "scythers", 0.7f, 6.0f },       { "planters", 0.5f, 3.6f },     { "reapers", 0.6f, 3.6f },
};

/** @brief The names of the implements and the strip each works (m), in the order of ImplementE. */
constexpr std::pair<const char *, float> Implements[static_cast<int>( ImplementE::COUNT )] = {
    { "none", 0.0f },   { "plough", 2.6f }, { "harrow", 4.2f }, { "drill", 3.8f },  { "sprayer", 10.0f },
    { "mower", 3.6f },  { "tedder", 4.6f }, { "baler", 3.4f },  { "trailer", 3.2f }, { "lifter", 3.0f },
    { "straw", 3.4f },  { "canetrain", 3.0f }, { "tubs", 3.0f }, { "graincart", 3.6f }, { "beet", 3.0f },
};

/**
 * @brief Reads "tractor+plough*3".
 * @param[in]     text  the field
 * @param[in,out] line  where it goes
 * @return false if a word is wrong
 */
bool readMachine( std::string text, WorkLine &line )
{
    const size_t star = text.find( '*' );
    if ( star != std::string::npos )
    {
        line.m_count = std::atoi( text.c_str() + star + 1 );
        if ( line.m_count < 1 || line.m_count > 3 ) return false;
        text.resize( star );
    }
    while ( !text.empty() && text.back() == ' ' ) text.pop_back();
    const size_t plus = text.find( '+' );
    if ( plus != std::string::npos )
    {
        const std::string tool = text.substr( plus + 1 );
        int               i = 0;
        while ( i < static_cast<int>( ImplementE::COUNT ) && tool != Implements[i].first ) ++i;
        if ( i == static_cast<int>( ImplementE::COUNT ) ) return false;
        line.m_implement = static_cast<ImplementE>( i );
        text.resize( plus );
    }
    for ( int i = 0; i < static_cast<int>( MachineE::COUNT ); ++i )
        if ( text == Machines[i].m_name )
        {
            line.m_machine = static_cast<MachineE>( i );
            // Only tractors draw implements.
            return line.m_implement == ImplementE::NONE || line.m_machine <= MachineE::WALKER;
        }
    // A form of tractor by its own name.
    for ( int i = 0; i < static_cast<int>( TractorE::COUNT ); ++i )
        if ( text == tractorName( static_cast<TractorE>( i ) ) )
        {
            line.m_machine = MachineE::TRACTOR;
            line.m_form = i;
            return true;
        }
    return false;
}

/**
 * @brief Reads a colour RRGGBB.
 * @param[in]  text  the word
 * @param[out] out   the colour
 * @return false if it is none
 */
bool readColour( const std::string &text, Color &out )
{
    char               *end = nullptr;
    const unsigned long v = std::strtoul( text.c_str(), &end, 16 );
    if ( text.size() != 6 || *end != 0 ) return false;
    out = Color{ static_cast<unsigned char>( v >> 16 ), static_cast<unsigned char>( v >> 8 ),
                 static_cast<unsigned char>( v ), 255 };
    return true;
}

}   // namespace

const char *machineName( MachineE machine )
{
    return Machines[static_cast<int>( machine )].m_name;
}

/**
 * @brief Reads months: "all", "5-8", "11-2" (round the year's end), "3,4,10".
 * @param[in]  text    the field
 * @param[out] months  the bits, January first
 * @return false if a word is wrong
 */
bool readMonths( const std::string &text, uint16_t &months )
{
    months = 0;
    for ( const std::string &w : splitLine( text, ',' ) )
    {
        if ( w == "all" )
        {
            months = 0xFFF;
            continue;
        }
        char      *end = nullptr;
        const long a = std::strtol( w.c_str(), &end, 10 );
        long       b = a;
        if ( end == w.c_str() || a < 1 || a > 12 ) return false;
        if ( *end == '-' )
        {
            const char *rest = end + 1;
            b = std::strtol( rest, &end, 10 );
            if ( end == rest || b < 1 || b > 12 ) return false;
        }
        if ( *end != 0 ) return false;
        for ( long m = a - 1;; m = ( m + 1 ) % 12 )
        {
            months = static_cast<uint16_t>( months | ( 1u << m ) );
            if ( m == b - 1 ) break;
        }
    }
    return months != 0;
}

const std::vector<WorkLine> &workLines()
{
    static DataCache<std::vector<WorkLine>> cache;
    return cache.get(
        []
        {
            g_workErrors = 0;
            std::vector<WorkLine> out;
            for ( const std::string &line : dataLines( dataText( "fieldwork.txt" ) ) )
            {
                const std::vector<std::string> f = splitLine( line, '|' );
                WorkLine                       w;
                bool                           good = f.size() == 6 && !f[0].empty();
                if ( good )
                {
                    w.m_name = f[0];
                    good = parseWhere( f[1], w.m_where, "fieldwork.txt", line ) && readMonths( f[2], w.m_months );
                    for ( const std::string &crop : splitLine( f[3], ',' ) )
                        if ( crop != "any" ) w.m_crops.push_back( crop );
                    w.m_chance = static_cast<float>( std::atof( f[4].c_str() ) );
                    std::vector<std::string> words;
                    for ( const std::string &word : splitLine( f[5], ' ' ) )
                        if ( !word.empty() ) words.push_back( word );
                    good = good && w.m_chance > 0.0f && w.m_chance <= 1.0f && !words.empty() && readMachine( words[0], w );
                    for ( size_t i = 1; good && i < words.size(); ++i )
                    {
                        Color c{};
                        good = readColour( words[i], c );
                        w.m_colours.push_back( c );
                    }
                }
                if ( !good )
                {
                    ++g_workErrors;
                    TraceLog( LOG_WARNING, "fieldwork.txt: cannot read \"%s\"", line.c_str() );
                    continue;
                }
                if ( w.m_colours.empty() ) w.m_colours.push_back( Color{ 96, 122, 78, 255 } );
                out.push_back( std::move( w ) );
            }
            return out;
        } );
}

int fieldWorkErrors()
{
    workLines();
    return g_workErrors;
}

const WorkLine *workFor( const PlaceIs &place, int month, const std::string &crop, uint64_t hash )
{
    // Of each name of work the most particular line that holds here and now.
    std::vector<std::pair<const WorkLine *, int>> fits;
    for ( const WorkLine &w : workLines() )
    {
        const int rank = whereRank( w.m_where, place );
        if ( rank == 0 || !( w.m_months & ( 1u << month ) ) ||
             ( !w.m_crops.empty() && std::find( w.m_crops.begin(), w.m_crops.end(), crop ) == w.m_crops.end() ) )
            continue;
        auto same = std::find_if( fits.begin(), fits.end(), [&]( const auto &o ) { return o.first->m_name == w.m_name; } );
        if ( same == fits.end() )
            fits.push_back( { &w, rank } );
        else if ( rank > same->second )
            *same = { &w, rank };
    }
    float total = 0.0f;
    for ( const auto &[w, rank] : fits ) total += w->m_chance;
    // Where the chances come to more than one field, they share it.
    float roll = hashFloat( hash, 31 ) * std::max( 1.0f, total );
    for ( const auto &[w, rank] : fits )
    {
        roll -= w->m_chance;
        if ( roll < 0.0f ) return w;
    }
    return nullptr;
}

float workWidth( MachineE machine, ImplementE implement )
{
    const float tool = Implements[static_cast<int>( implement )].second;
    const float own = Machines[static_cast<int>( machine )].m_width;
    if ( tool <= 0.0f ) return own;
    return machine == MachineE::TRACTOR ? std::max( tool, own * 0.8f ) : std::min( tool * 0.7f, 3.0f );
}

float workSpeed( MachineE machine )
{
    return Machines[static_cast<int>( machine )].m_speed / 3.6f;
}

bool workPose( const WorkArea &area, const WorkLine &line, int which, double time, WorkPose &out )
{
    const float  width = workWidth( line.m_machine, line.m_implement );
    const float  wide = width * static_cast<float>( line.m_count );   // the staggered group's strip
    const float  in = std::max( area.m_in, area.m_edge + FieldWorkClear );
    const float  depth = std::min( area.m_out - in, std::max( FieldWorkDeep, wide * 2.0f ) );
    const int    lanes = static_cast<int>( depth / wide );
    const float  radius = wide * 0.5f;
    const float  reach = radius + 4.0f;   // a machine's half length and its turn beyond the straight's ends
    const double a = area.m_s0 + reach, b = area.m_s1 - reach;
    if ( lanes < 2 || b - a < 12.0 ) return false;
    const double straight = b - a, turn = static_cast<double>( PI * radius ), leg = straight + turn;
    const int    legs = 2 * lanes - 2;
    const float  speed = workSpeed( line.m_machine );
    // Staggered: each a little behind the one inside it.
    double gone = static_cast<double>( speed ) * time +
                  static_cast<double>( hashFloat( area.m_hash, 7 ) ) * leg * legs -
                  9.0 * which;
    gone = std::fmod( gone, leg * legs );
    if ( gone < 0.0 ) gone += leg * legs;
    const int    k = std::min( legs - 1, static_cast<int>( gone / leg ) );
    const double u = gone - leg * k;
    auto lane = [&]( int i )
    {
        const int n = i % legs;
        return in + wide * ( static_cast<float>( n < lanes ? n : legs - n ) + 0.5f ) -
               radius + width * ( static_cast<float>( which ) + 0.5f );
    };
    const float ahead = k % 2 ? -1.0f : 1.0f;
    float       across = lane( k );
    float       yaw = ahead > 0.0f ? 0.0f : PI;
    out.m_straight = 0.0f;
    if ( u < straight )
    {
        out.m_s = ahead > 0.0f ? a + u : b - u;
        out.m_straight = static_cast<float>( u );
    }
    else
    {
        const float t = static_cast<float>( ( u - straight ) / turn ) * PI;
        const float to = lane( k + 1 ) - across;
        out.m_s = ( ahead > 0.0f ? b : a ) + static_cast<double>( ahead * radius * std::sin( t ) );
        const float ds = ahead * radius * std::cos( t ), dx = to * 0.5f * std::sin( t );
        across += to * 0.5f * ( 1.0f - std::cos( t ) );
        yaw = std::atan2( dx * area.m_side, ds );
    }
    out.m_x = area.m_side * across;
    out.m_yaw = yaw;
    out.m_driven = static_cast<float>( std::fmod( static_cast<double>( speed ) * time, 4096.0 ) );
    return true;
}

void FieldHands::update( const Track &track, const SeasonClock &seasons, double s )
{
    if ( std::abs( s - m_at ) < 40.0 ) return;
    m_at = s;
    m_jobs.clear();
    std::vector<uint64_t> seen;
    int                   machines = 0;
    const long            here = static_cast<long>( s / SegmentLength );
    const long            last = static_cast<long>( ( s + FieldWorkSight + 40.0 ) / SegmentLength );
    for ( long j = std::max( 0L, here - 8 ); j <= last && machines < FieldWorkMost; j += 6 )
        for ( int side : { -1, 1 } )
            for ( int band = FieldFirstBand; band <= 3; )
            {
                Field f;
                if ( !fieldAt( track, seasons, track.seed(), j, side, band, f ) )
                {
                    ++band;
                    continue;
                }
                band = f.m_band1 + 1;
                if ( std::find( seen.begin(), seen.end(), f.m_hash ) != seen.end() ) continue;
                seen.push_back( f.m_hash );
                if ( f.m_farm && f.m_farm->m_spot != FarmSpotE::EDGE && f.m_farm->m_spot != FarmSpotE::SCATTER ) continue;
                const BiomeDef &place = biomeDef( static_cast<BiomeE>( track.segment( j ).m_biome ) );
                const std::string crop = f.m_crop ? cropLooks()[static_cast<size_t>( f.m_crop->m_look )].m_name : "";
                const WorkLine   *line = workFor( place.m_is, f.m_month, crop, f.m_hash );
                if ( !line || machines + line->m_count > FieldWorkMost ) continue;
                // Not on terraces: nothing there stands level with the land as it was.
                if ( f.m_layout == FieldLayoutE::TERRACES ) continue;
                // The stretch round here where the field is whole.
                auto whole = [&]( long at )
                {
                    Field o;
                    return fieldAt( track, seasons, track.seed(), at, side, f.m_front, o ) && o.m_hash == f.m_hash;
                };
                long from = j, to = j;
                while ( from - 4 >= f.m_first && whole( from - 4 ) ) from -= 4;
                while ( to + 4 <= f.m_last && whole( to + 4 ) ) to += 4;
                const Segment &seg = track.segment( j );
                WorkJob        job;
                job.m_line = *line;
                job.m_area.m_s0 = static_cast<double>( from ) * SegmentLength;
                job.m_area.m_s1 = static_cast<double>( to + 1 ) * SegmentLength;
                job.m_area.m_side = static_cast<float>( side );
                job.m_area.m_edge = seg.m_halfWidth + RumbleWidth + ShoulderWidth;
                job.m_area.m_in = job.m_area.m_edge + LandOffsets[f.m_front] + 2.0f;
                job.m_area.m_out = job.m_area.m_edge + LandOffsets[f.m_band1 + 1] - 2.0f;
                job.m_area.m_hash = f.m_hash;
                job.m_country = place.m_country;
                // Which tractor: the one answer the roads ask too (Tractors.h).
                if ( line->m_machine == MachineE::TRACTOR || line->m_machine == MachineE::OLD_TRACTOR )
                {
                    const TractorPick pick = tractorFor( place.m_is, line->m_machine == MachineE::OLD_TRACTOR, f.m_hash );
                    job.m_form = line->m_form >= 0 ? static_cast<TractorE>( line->m_form ) : pick.m_form;
                    job.m_line.m_colours = { pick.m_paint };
                }
                WorkPose probe;
                if ( !workPose( job.m_area, job.m_line, 0, 0.0, probe ) ) continue;
                machines += line->m_count;
                m_jobs.push_back( std::move( job ) );
                if ( machines >= FieldWorkMost ) return;
            }
}

}   // namespace sunstreak
