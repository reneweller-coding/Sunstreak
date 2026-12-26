/**
 * @file RoadHabits.cpp
 * @brief Reads data/surface.txt; where the bumps, the fords and the opening bridges are and what they do to vehicles.
 * @author Rene Weller
 */
#include "RoadHabits.h"

#include "Data.h"
#include "Fields.h"
#include "Local.h"
#include "MathUtil.h"
#include "Rng.h"
#include "Where.h"
#include "World.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <unordered_map>

namespace sunstreak
{

namespace
{

int g_habitErrors = 0;   ///< lines of data/surface.txt that were wrong

/** @brief One line of data/surface.txt. */
struct HabitLine
{
    Where       m_where;      ///< where it counts
    int         m_sort = 0;   ///< 0 bumps, 1 fords, 2 bridges
    PlaceHabits m_set;        ///< what it sets of that sort
};

/** @brief The words of the bump kinds, in the order of BumpE. */
constexpr const char *BumpNames[] = { "none", "tope", "lombada", "hump", "row", "cushion", "table" };

/** @brief The words of the bridge styles, in the order of DrawE. */
constexpr const char *DrawNames[] = { "none", "balance", "lift", "swing", "bascule", "steel", "palace" };

/**
 * @brief Reads one line: WHERE | sort words.
 * @param[in]  line  the line
 * @param[out] out   what it says
 * @return false if something of it is wrong
 */
bool readLine( const std::string &line, HabitLine &out )
{
    const std::vector<std::string> f = splitLine( line, '|' );
    if ( f.size() != 2 || !parseWhere( f[0], out.m_where, "surface.txt", line ) ) return false;
    const std::vector<std::string> w = splitLine( f[1], ' ' );
    if ( w.size() < 2 ) return false;
    auto find = [&]( const auto &names, const std::string &word )
    {
        for ( size_t i = 0; i < std::size( names ); ++i )
            if ( word == names[i] ) return static_cast<int>( i );
        return -1;
    };
    if ( w[0] == "bump" )
    {
        const int k = find( BumpNames, w[1] );
        out.m_sort = 0;
        out.m_set.m_bump = static_cast<BumpE>( std::max( 0, k ) );
        return k >= 0 && w.size() == 2;
    }
    if ( w[0] == "drawbridge" )
    {
        const int k = find( DrawNames, w[1] );
        out.m_sort = 2;
        out.m_set.m_draw = static_cast<DrawE>( std::max( 0, k ) );
        return k >= 0 && w.size() == 2;
    }
    if ( w[0] != "ford" ) return false;
    out.m_sort = 1;
    out.m_set.m_ford = true;
    for ( size_t i = 1; i < w.size(); ++i )
    {
        if ( w[i] == "none" )
            out.m_set.m_ford = false;
        else if ( w[i] == "brown" )
            out.m_set.m_fordWater = -1;
        else if ( w[i] == "clear" )
            out.m_set.m_fordWater = 1;
        else if ( w[i] == "posts" )
            out.m_set.m_posts = true;
        else if ( w[i] == "gauge" )
            out.m_set.m_gauge = true;
        else
            return false;
    }
    return true;
}

/**
 * @brief What every place's roads do, read once and again after the data was reloaded.
 * @return them, by biome
 */
const std::vector<PlaceHabits> &habitTable()
{
    whereReady();
    static DataCache<std::vector<PlaceHabits>> cache;
    return cache.get(
        []
        {
            g_habitErrors = 0;
            std::vector<HabitLine> lines;
            for ( const std::string &line : dataLines( dataText( "surface.txt" ) ) )
            {
                HabitLine l;
                if ( readLine( line, l ) )
                    lines.push_back( std::move( l ) );
                else
                    ++g_habitErrors;
            }
            std::vector<PlaceHabits> out( static_cast<size_t>( biomeCount() ) );
            for ( size_t b = 0; b < out.size(); ++b )
            {
                const PlaceIs is = placeIs( static_cast<BiomeE>( b ) );
                int           rank[3] = {};
                for ( const HabitLine &l : lines )
                {
                    const int got = whereRank( l.m_where, is );
                    if ( got <= 0 || got < rank[l.m_sort] ) continue;
                    rank[l.m_sort] = got;
                    PlaceHabits &p = out[b];
                    if ( l.m_sort == 0 )
                        p.m_bump = l.m_set.m_bump;
                    else if ( l.m_sort == 2 )
                        p.m_draw = l.m_set.m_draw;
                    else
                    {
                        p.m_ford = l.m_set.m_ford;
                        p.m_fordWater = l.m_set.m_fordWater;
                        p.m_posts = l.m_set.m_posts;
                        p.m_gauge = l.m_set.m_gauge;
                    }
                }
            }
            return out;
        } );
}

/**
 * @brief Whether the road from one distance to another is an open country road fit for something across it.
 * @param[in] track     the road
 * @param[in] from      from here
 * @param[in] to        to here
 * @param[in] curve     the tightest bend allowed (1/m)
 * @param[in] grade     the steepest slope allowed
 * @return true if it is
 */
bool openRoad( const Track &track, double from, double to, float curve, float grade )
{
    constexpr uint16_t away = SEG_TUNNEL | SEG_BRIDGE | SEG_FORK | SEG_JUMP | SEG_ROADWORKS | SEG_CHECKPOINT | SEG_START |
                              SEG_FINISH | SEG_MEDIAN | SEG_PUDDLE | SEG_SUMMIT;
    const long last = static_cast<long>( to / SegmentLength );
    for ( long j = std::max( track.firstIndex(), static_cast<long>( from / SegmentLength ) ); j <= last; ++j )
    {
        const Segment &seg = track.segment( j );
        if ( ( seg.m_flags & away ) || seg.m_road != RoadE::PLAIN || seg.m_wide > 0.0f || seg.m_gallery != 0 ||
             std::abs( seg.m_curve ) > curve || std::abs( seg.m_grade ) > grade )
            return false;
    }
    return track.crossingAt( from ).m_type == CrossingE::NONE && track.crossingAt( to ).m_type == CrossingE::NONE &&
           !track.inForkZone( from, 100.0 ) && !track.inForkZone( to, 100.0 );
}

/**
 * @brief Whether a speed camera or a toll plaza stands near a distance.
 * @param[in] track  the road
 * @param[in] stage  the stage
 * @param[in] s      the distance
 * @return true if one does
 */
bool furnished( const Track &track, int stage, double s )
{
    double at = 0.0;
    int    limit = 0;
    bool   mph = false;
    if ( stageCamera( track, stage, at, limit, mph ) && std::abs( at - s ) < 200.0 ) return true;
    return stageToll( track, stage, at ) && std::abs( at - s ) < 200.0;
}

/** @brief A level crossing keeps so far from a bump, a ford or a bridge (m). */
constexpr double GateApart = 150.0;
/**
 * @brief The road must be known so far ahead of a bump, a ford or a bridge before it is settled (m): a crossing is found
 *        120 m behind the road's end, and the chunk that bakes, the traffic and the car must all get the same answer.
 */
constexpr double GateKnown = 280.0;

/**
 * @brief Whether a level crossing is too near.
 * @param[in] track  the road
 * @param[in] from   from this distance along it
 * @param[in] to     to this one
 * @return true if so
 */
bool crossingNear( const Track &track, double from, double to )
{
    return track.levelNear( 0.5 * ( from + to ), 0.5 * ( to - from ) + GateApart ) != nullptr;
}

/** @brief A stage's ford and bridge, worked out once. */
struct StageHabit
{
    bool       m_done = false;    ///< worked out
    bool       m_has = false;     ///< the stage has one
    Ford       m_ford;            ///< the ford
    Drawbridge m_bridge;          ///< or the bridge
};

/**
 * @brief The place in the memo of a stage (per thread: the world's worker and the game ask).
 * @param[in] track  the road
 * @param[in] stage  the stage
 * @param[in] sort   1 ford, 2 bridge
 * @return it
 */
StageHabit &memo( const Track &track, int stage, int sort )
{
    thread_local std::unordered_map<uint64_t, StageHabit> known;
    const TrackParams &p = track.params();
    uint64_t           key = hash64( track.seed() * 31 + static_cast<uint64_t>( stage ) * 4 + static_cast<uint64_t>( sort ) );
    key = hash64( key + static_cast<uint64_t>( static_cast<int>( track.stageBiome( stage ) ) ) * 977 +
                  static_cast<uint64_t>( p.m_habits ) );
    key = hash64( key + static_cast<uint64_t>( track.stageStart( stage ) ) * 13 +
                  static_cast<uint64_t>( p.m_curvy + 2 ) * 7 + static_cast<uint64_t>( p.m_hilly + 2 ) * 101 +
                  static_cast<uint64_t>( p.m_biome + 8 ) * 1009 );
    return known[key];   // never cleared: a reference is held while another is asked for, and an entry is tiny
}

}   // namespace

const PlaceHabits &placeHabits( BiomeE place )
{
    static const PlaceHabits none;
    const auto              &all = habitTable();
    const size_t             i = static_cast<size_t>( place );
    return i < all.size() ? all[i] : none;
}

int habitErrors()
{
    habitTable();
    return g_habitErrors;
}

bool stageFord( const Track &track, int stage, Ford &ford )
{
    const int habits = track.params().m_habits;
    if ( habits <= 0 || stage < 0 ) return false;
    StageHabit &m = memo( track, stage, 1 );
    if ( !m.m_done )
    {
        const BiomeE       biome = track.stageBiome( stage );
        const BiomeDef    &def = biomeDef( biome );
        const PlaceHabits &rule = placeHabits( biome );
        const uint64_t     key = track.seed() ^ 0xF04Dull;
        const uint64_t     st = static_cast<uint64_t>( stage );
        if ( !rule.m_ford || def.m_underwater || ( habits < 2 && hashFloat( key, st ) >= 0.4f ) )
        {
            m.m_done = true;
            return false;
        }
        const double start = track.stageStart( stage ), length = track.stageLength( stage );
        const double wet = 14.0 + 24.0 * static_cast<double>( hashFloat( key + 1, st ) );
        const double base = start + 1200.0 +
                            std::max( 0.0, length - 2400.0 ) * static_cast<double>( hashFloat( key + 2, st ) );
        const int    tries = habits >= 2 ? 40 : 4;
        for ( int k = 0; k < tries && !m.m_has; ++k )
        {
            const double from = SegmentLength * std::floor( ( base + 150.0 * k ) / SegmentLength ), to = from + wet;
            if ( to + 100.0 >= start + length ) break;
            if ( static_cast<long>( ( to + GateKnown ) / SegmentLength ) >= track.endIndex() - 1 ) return false;   // ask again
            if ( !openRoad( track, from - 60.0, to + 60.0, 0.006f, 0.05f ) || furnished( track, stage, from ) ||
                 crossingNear( track, from, to ) )
                continue;
            bool village = false;
            if ( placeHasHouses( def ) && !def.m_town )
                for ( long j = static_cast<long>( from / SegmentLength ) - 4;
                      j <= static_cast<long>( to / SegmentLength ) + 4; ++j )
                    village = village || inVillage( track.seed(), j );
            if ( village ) continue;
            m.m_ford = Ford{ from, to, rule.m_fordWater, rule.m_posts, rule.m_gauge };
            m.m_has = true;
        }
        m.m_done = true;
    }
    if ( m.m_has ) ford = m.m_ford;
    return m.m_has;
}

bool stageDrawbridge( const Track &track, int stage, Drawbridge &bridge )
{
    const int habits = track.params().m_habits;
    if ( habits <= 0 || stage < 0 ) return false;
    StageHabit &m = memo( track, stage, 2 );
    if ( !m.m_done )
    {
        const BiomeE       biome = track.stageBiome( stage );
        const BiomeDef    &def = biomeDef( biome );
        const PlaceHabits &rule = placeHabits( biome );
        const uint64_t     key = track.seed() ^ 0xB41D9Eull;
        const uint64_t     st = static_cast<uint64_t>( stage );
        if ( rule.m_draw == DrawE::NONE || def.m_underwater || def.m_piste || ( habits < 2 && hashFloat( key, st ) >= 0.3f ) )
        {
            m.m_done = true;
            return false;
        }
        const double start = track.stageStart( stage ), length = track.stageLength( stage );
        const double base = start + 1500.0 +
                            std::max( 0.0, length - 3000.0 ) * static_cast<double>( hashFloat( key + 2, st ) );
        const int    tries = habits >= 2 ? 60 : 4;
        for ( int k = 0; k < tries && !m.m_has; ++k )
        {
            const double mid = SegmentLength * std::floor( ( base + 150.0 * k ) / SegmentLength ) + 2.5;
            if ( mid + 200.0 >= start + length ) break;
            if ( static_cast<long>( ( mid + GateKnown ) / SegmentLength ) >= track.endIndex() - 1 ) return false;
            if ( !openRoad( track, mid - 180.0, mid + 80.0, 0.004f, 0.035f ) || furnished( track, stage, mid ) ||
                 crossingNear( track, mid, mid ) )
                continue;
            bool village = false;
            if ( placeHasHouses( def ) && !def.m_town )
                for ( long j = static_cast<long>( mid / SegmentLength ) - 6;
                      j <= static_cast<long>( mid / SegmentLength ) + 6; ++j )
                    village = village || inVillage( track.seed(), j );
            Ford ford;
            if ( village || ( stageFord( track, stage, ford ) && std::abs( ford.m_from - mid ) < 400.0 ) ) continue;
            m.m_bridge = Drawbridge{ mid, rule.m_draw, habits < 2 && hashFloat( key + 3, st ) < 0.4f };
            m.m_has = true;
        }
        m.m_done = true;
    }
    if ( m.m_has ) bridge = m.m_bridge;
    return m.m_has;
}

bool bumpAt( const Track &track, long j, Bump &bump )
{
    if ( track.params().m_habits <= 0 || !track.params().m_bumps || j < 40 ) return false;
    // The village's ends first: that is cheap, and nearly every segment is none.
    const uint64_t seed = track.seed();
    const bool     entry = inVillage( seed, j - 2 ) && !inVillage( seed, j - 3 );
    const bool     exit = !entry && inVillage( seed, j + 2 ) && !inVillage( seed, j + 3 );
    if ( !entry && !exit ) return false;
    const double s = ( static_cast<double>( j ) + 0.5 ) * SegmentLength;
    if ( j + static_cast<long>( GateKnown / SegmentLength ) >= track.endIndex() || j < track.firstIndex() ) return false;
    const int       stage = track.stageAt( s );
    const BiomeE    biome = track.stageBiome( stage );
    const BiomeDef &def = biomeDef( biome );
    const BumpE     kind = placeHabits( biome ).m_bump;
    if ( kind == BumpE::NONE || def.m_underwater || def.m_piste || def.m_town || def.m_park != ParkE::NONE || !placeHasHouses( def ) )
        return false;
    const double into = s - track.stageStart( stage );
    if ( into < 600.0 || into > track.stageLength( stage ) - 150.0 ) return false;
    if ( !openRoad( track, s - 120.0, s + 40.0, 0.004f, 0.08f ) || furnished( track, stage, s ) || crossingNear( track, s, s ) )
        return false;
    Ford       ford;
    Drawbridge bridge;
    if ( stageFord( track, stage, ford ) && s > ford.m_from - 200.0 && s < ford.m_to + 200.0 ) return false;
    if ( stageDrawbridge( track, stage, bridge ) && std::abs( bridge.m_s - s ) < 250.0 ) return false;
    bump = Bump{ j, s, kind, exit };
    return true;
}

bool bumpBetween( const Track &track, double from, double to, Bump &bump )
{
    if ( to <= from ) return false;
    for ( long j = static_cast<long>( from / SegmentLength ); j <= static_cast<long>( to / SegmentLength ); ++j )
        if ( bumpAt( track, j, bump ) && bump.m_s > from && bump.m_s <= to ) return true;
    return false;
}

bool fordAt( const Track &track, double s, Ford *ford )
{
    Ford f;
    if ( !stageFord( track, track.stageAt( s ), f ) || s < f.m_from || s > f.m_to ) return false;
    if ( ford ) *ford = f;
    return true;
}

bool habitKeepsClear( const Track &track, long j )
{
    if ( track.params().m_habits <= 0 ) return false;
    const double a = static_cast<double>( j ) * SegmentLength, b = a + SegmentLength;
    const int    stage = track.stageAt( a );
    Ford         ford;
    Drawbridge   bridge;
    if ( stageFord( track, stage, ford ) && b > ford.m_from - 8.0 && a < ford.m_to + 8.0 ) return true;
    return stageDrawbridge( track, stage, bridge ) && b > bridge.m_s - 14.0 && a < bridge.m_s + 14.0;
}

float bridgeOpenAhead( double before )
{
    return before <= 0.0 ? 0.0f
                         : smoothstepf( static_cast<float>( BridgeShutAt ), static_cast<float>( BridgeUpAt ),
                                        static_cast<float>( before ) );
}

float habitTrafficSpeed( const Track &track, double s, double dir, float cruise, double open )
{
    float want = cruise;
    if ( track.params().m_habits <= 0 ) return want;
    // Down to a speed at the thing, braking gently from far enough.
    auto slow = [&]( double away, float there )
    { want = std::min( want, std::sqrt( there * there + 2.8f * static_cast<float>( std::max( 0.0, away ) ) ) ); };
    if ( track.params().m_bumps )
    {
        const long at = static_cast<long>( s / SegmentLength ), step = dir > 0.0 ? 1 : -1;
        Bump       bump;
        for ( long d = 0; d <= 20; ++d )
            if ( bumpAt( track, at + step * d, bump ) && ( bump.m_s - s ) * dir > -2.0 )
            {
                slow( ( bump.m_s - s ) * dir - 3.0, 9.0f );
                break;
            }
    }
    Ford ford;
    if ( stageFord( track, track.stageAt( s ), ford ) )
    {
        const double away = dir > 0.0 ? ford.m_from - s : s - ford.m_to;
        if ( away < 120.0 && away > -( ford.m_to - ford.m_from ) ) slow( away, std::max( 8.0f, cruise * 0.55f ) );
    }
    if ( open >= 0.0 )
    {
        const double away = ( open - s ) * dir - 0.5 * BridgeSpan - 5.0;
        // What is too close to stop drives on over it.
        if ( away > -1.0 && away < 250.0 ) want = std::min( want, std::sqrt( 6.0f * static_cast<float>( std::max( 0.0, away ) ) ) );
    }
    return want;
}

void habitDrive( const Track &track, double from, double to, float speed, bool airborne, float dt, HabitFeel &feel )
{
    feel.m_event = 0;
    feel.m_rock = std::max( 0.0f, feel.m_rock - dt );
    feel.m_squeak = std::max( 0.0f, feel.m_squeak - dt );
    feel.m_gripLost = std::max( 0.0f, feel.m_gripLost - dt );
    feel.m_inFord = !airborne && fordAt( track, to );
    Bump bump;
    if ( airborne || !bumpBetween( track, from, to, bump ) ) return;
    feel.m_exit = bump.m_exit;
    feel.m_segment = bump.m_segment;
    if ( speed < BumpSlow )
    {
        feel.m_rock = 0.45f;
        feel.m_event = 1;
        return;
    }
    feel.m_hop = lerpf( 0.8f, 2.1f, clampf( ( speed - BumpSlow ) / 40.0f, 0.0f, 1.0f ) );
    feel.m_squeak = 0.15f;
    feel.m_hard = speed > BumpHard;
    feel.m_event = 2;
}

float habitPoseLift( const HabitFeel &feel )
{
    float lift = feel.m_inFord ? -0.1f : 0.0f;
    if ( feel.m_rock > 0.0f ) lift += 0.09f * std::abs( std::sin( feel.m_rock * 14.0f ) ) * feel.m_rock / 0.45f;
    return lift;
}

}   // namespace sunstreak
