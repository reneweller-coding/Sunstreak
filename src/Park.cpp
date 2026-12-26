/**
 * @file Park.cpp
 * @brief A park's gate and viewpoints along the track, and its roaming animals.
 * @author Rene Weller
 */
#include "Park.h"

#include "FarmPlace.h"
#include "MathUtil.h"
#include "Rng.h"

#include <algorithm>
#include <cmath>

namespace sunstreak
{

namespace
{

/**
 * @brief Whether the road of a segment is plain: nothing that a gate or a lay-by cannot stand beside.
 * @param[in] seg  the segment
 * @return true if it is
 */
bool plain( const Segment &seg )
{
    return !( seg.m_flags & ( SEG_TUNNEL | SEG_BRIDGE | SEG_FORK | SEG_CHECKPOINT | SEG_START | SEG_FINISH | SEG_MEDIAN ) ) &&
           seg.m_gallery == 0 && seg.m_runway == 0.0f && seg.m_reachL <= 0.0f && seg.m_reachR <= 0.0f;
}

/**
 * @brief Whether the land beside a stretch can take a lay-by: dry and not far off the road's height.
 * @param[in] track  the road
 * @param[in] from   its first segment
 * @param[in] side   -1 left, 1 right
 * @return true if it can
 */
bool levelEnough( const Track &track, long from, int side )
{
    for ( long j = from; j <= from + ParkViewSegs; ++j )
    {
        const Segment &seg = track.segment( j );
        const float    edge = seg.m_halfWidth + RumbleWidth + ShoulderWidth;
        for ( float d : { 4.0f, ParkViewDepth } )
            if ( std::abs( farmLift( track, j, static_cast<float>( side ) * ( edge + d ) ) ) > 1.6f ) return false;
    }
    return true;
}

}   // namespace

long parkGate( const Track &track, int stage )
{
    const BiomeDef &place = biomeDef( track.stageBiome( stage ) );
    if ( place.m_park == ParkE::NONE || place.m_piste ) return -1;   // (no gate and no lay-by beside a track)
    const long first = track.stageSegment( stage ), length = track.stageSegments( stage );
    for ( long j = first + ParkGateAt; j < first + std::min( length, ParkGateAt + 200 ); ++j )
    {
        if ( j < 8 || static_cast<double>( j ) * SegmentLength < StartLine + 40.0 ) continue;
        bool free = track.crossingAt( static_cast<double>( j ) * SegmentLength ).m_type == CrossingE::NONE;
        for ( long q = j - 4; q <= j + 4 && free; ++q ) free = plain( track.segment( q ) );
        if ( free ) return j;
    }
    return -1;
}

bool parkViewAt( const Track &track, long segment, ParkView &out )
{
    if ( segment < 0 ) return false;
    const int stage = track.stageAt( static_cast<double>( segment ) * SegmentLength );
    const BiomeDef &place = biomeDef( track.stageBiome( stage ) );
    if ( place.m_park == ParkE::NONE || place.m_piste ) return false;
    const long first = track.stageSegment( stage ), length = track.stageSegments( stage ), local = segment - first;
    constexpr long Lead = 60;   // the first behind the gate
    if ( local < Lead ) return false;
    const long     cell = ( local - Lead ) / ParkViewCell;
    const uint64_t key = hash64( track.seed() * 31 + static_cast<uint64_t>( stage ) * 4099 + static_cast<uint64_t>( cell ) );
    const long     from = first + Lead + cell * ParkViewCell + static_cast<long>( key % ParkViewJitter );
    if ( segment < from || segment >= from + ParkViewSegs || from + ParkViewSegs + 20 > first + length ) return false;
    for ( long q = from - 3; q < from + ParkViewSegs + 3; ++q )
        if ( !plain( track.segment( q ) ) ) return false;
    if ( track.crossingAt( static_cast<double>( from ) * SegmentLength ).m_type != CrossingE::NONE ) return false;
    // The view is where the water is, else where the land lies lower; where that side is too rough, the other one.
    const Segment &mid = track.segment( from + ParkViewSegs / 2 );
    const float    edge = mid.m_halfWidth + RumbleWidth + ShoulderWidth;
    const Terrain &land = biomeDef( track.stageBiome( stage ) ).m_terrain;
    const float    left = farmLift( track, from + 3, -( edge + 60.0f ) ) - 8.0f * land.m_waterLeft,
                right = farmLift( track, from + 3, edge + 60.0f ) - 8.0f * land.m_waterRight;
    int side = std::abs( left - right ) < 1.0f ? ( ( key >> 8 ) & 1u ? 1 : -1 ) : ( left < right ? -1 : 1 );
    if ( !levelEnough( track, from, side ) )
    {
        side = -side;
        if ( !levelEnough( track, from, side ) ) return false;
    }
    out = ParkView{ from, side, key };
    return true;
}

float parkRoamChance( ParkE kind )
{
    switch ( kind )
    {
    case ParkE::SAVANNA: return 0.9f;
    case ParkE::WETLAND: return 0.75f;
    case ParkE::STEPPE: return 0.65f;
    case ParkE::TUNDRA: return 0.55f;
    case ParkE::MOUNTAIN:
    case ParkE::COAST: return 0.4f;
    case ParkE::ISLAND: return 0.35f;
    case ParkE::FOREST:
    case ParkE::DESERT:
    case ParkE::CANYON: return 0.3f;
    case ParkE::JUNGLE: return 0.25f;
    default: return 0.0f;
    }
}

void Roamers::reset( uint64_t seed, double startS )
{
    m_groups.clear();
    m_seen.clear();
    m_seed = seed;
    // What lies behind the start is past.
    for ( long cell = static_cast<long>( startS / RoamCell ) - 2; cell < static_cast<long>( startS / RoamCell ); ++cell )
        m_seen.insert( cell );
}

int Roamers::count() const
{
    int n = 0;
    for ( const RoamGroup &g : m_groups ) n += static_cast<int>( g.m_animals.size() );
    return n;
}

void Roamers::spawn( const Track &track, long cell )
{
    const uint64_t key = hash64( m_seed * 769 + static_cast<uint64_t>( cell ) * 2053 + 5 );
    Rng            rng( key );
    const double   s = ( static_cast<double>( cell ) + static_cast<double>( rng.range( 0.2f, 0.8f ) ) ) * RoamCell;
    const long     j = static_cast<long>( std::floor( s / SegmentLength ) );
    if ( j < 8 ) return;
    const BiomeDef &place = biomeDef( track.stageBiome( track.stageAt( s ) ) );
    // (The penguins and seals of a track's places roam as well, without a park: never onto the track.)
    if ( ( place.m_park == ParkE::NONE && !place.m_piste ) || place.m_roam.empty() ||
         !rng.chance( place.m_piste ? 0.5f : parkRoamChance( place.m_park ) ) )
        return;
    const Segment &seg = track.segment( j );
    if ( !plain( seg ) ) return;
    float total = 0.0f;
    for ( const RoamRule &r : place.m_roam ) total += r.m_weight;
    float           pick = rng.range( 0.0f, total );
    const RoamRule *rule = &place.m_roam.back();
    for ( const RoamRule &r : place.m_roam )
    {
        if ( pick < r.m_weight )
        {
            rule = &r;
            break;
        }
        pick -= r.m_weight;
    }
    RoamGroup g;
    g.m_cell = cell;
    g.m_species = rule->m_species;
    g.m_gait = rule->m_gait;
    g.m_side = rng.chance( 0.5f ) ? 1 : -1;
    const float wet = g.m_side < 0 ? place.m_terrain.m_waterLeft : place.m_terrain.m_waterRight;
    if ( wet > 0.5f ) g.m_side = -g.m_side;
    g.m_nearest = std::max( RoamLeast, rule->m_nearest );
    g.m_farthest = std::max( g.m_nearest + 4.0f, rule->m_farthest );
    // Along the road, mostly, or at a slant away from it or towards it.
    g.m_heading = rng.range( -0.7f, 0.7f ) + ( rng.chance( 0.5f ) ? PI : 0.0f );
    const int   n = std::min( rng.rangeInt( rule->m_countMin, rule->m_countMax ), RoamAnimals - count() );
    const float edge = seg.m_halfWidth + RumbleWidth + ShoulderWidth;
    const float out = rng.range( g.m_nearest, lerpf( g.m_nearest, g.m_farthest, 0.6f ) );
    for ( int k = 0; k < n; ++k )
    {
        Roamer a;
        a.m_s = s + static_cast<double>( rng.range( -4.0f, 4.0f ) * std::sqrt( static_cast<float>( n ) ) );
        a.m_x = static_cast<float>( g.m_side ) *
                ( edge + clampf( out + rng.range( -5.0f, 9.0f ), g.m_nearest, g.m_farthest ) );
        a.m_lift = farmLift( track, std::clamp( static_cast<long>( a.m_s / SegmentLength ), track.firstIndex(), track.endIndex() - 1 ),
                             a.m_x );
        a.m_yaw = g.m_heading + rng.range( -0.3f, 0.3f );
        a.m_timer = rng.range( 0.5f, 9.0f );
        a.m_moving = g.m_gait != GaitE::GRAZE;
        a.m_phase = rng.range( 0.0f, 6.28f );
        a.m_scale = k > 0 && k % 5 == 4 ? 0.62f : rng.range( 0.9f, 1.1f );
        g.m_animals.push_back( a );
    }
    if ( !g.m_animals.empty() ) m_groups.push_back( std::move( g ) );
}

void Roamers::update( float dt, const Track &track, double carS )
{
    std::erase_if( m_groups,
                   [&]( const RoamGroup &g )
                   {
                       return std::all_of( g.m_animals.begin(), g.m_animals.end(), [&]( const Roamer &a )
                                           { return a.m_s < carS - RoamBehind || a.m_s > carS + RoamAhead + 400.0; } );
                   } );
    const long from = static_cast<long>( std::max( 0.0, carS - RoamBehind ) / RoamCell ),
               to = static_cast<long>( ( carS + RoamAhead ) / RoamCell );
    for ( long cell = from; cell <= to; ++cell )
    {
        // (A stretch that found no room is asked again when there is.)
        if ( static_cast<int>( m_groups.size() ) >= RoamGroups || count() >= RoamAnimals ) break;
        if ( m_seen.insert( cell ).second ) spawn( track, cell );
    }
    while ( !m_seen.empty() && *m_seen.begin() < from - 4 ) m_seen.erase( m_seen.begin() );

    for ( RoamGroup &g : m_groups )
    {
        const float side = static_cast<float>( g.m_side );
        for ( Roamer &a : g.m_animals )
        {
            a.m_timer -= dt;
            if ( a.m_timer <= 0.0f )
            {
                // Grazers stand long and step a little; walkers and runners pause now and then.
                const float h = hashFloat( static_cast<uint64_t>( std::abs( a.m_s ) * 16.0 ) + 3,
                                           static_cast<uint64_t>( a.m_phase * 97.0f ) );
                a.m_moving = !a.m_moving;
                a.m_timer = g.m_gait == GaitE::GRAZE ? ( a.m_moving ? 2.0f + 4.0f * h : 6.0f + 12.0f * h )
                                                     : ( a.m_moving ? 9.0f + 14.0f * h : 1.0f + 3.0f * h );
                if ( a.m_moving ) a.m_yaw = g.m_heading + ( h - 0.5f ) * 0.6f;
            }
            const float pace = g.m_gait == GaitE::RUN ? 5.5f : g.m_gait == GaitE::WALK ? 1.25f : 0.6f;
            a.m_speed = approach( a.m_speed, a.m_moving ? pace * a.m_scale : 0.0f, 3.0f, dt );
            a.m_s += static_cast<double>( std::cos( a.m_yaw ) * a.m_speed * dt );
            a.m_x += std::sin( a.m_yaw ) * a.m_speed * dt;
            const long     j = std::clamp( static_cast<long>( a.m_s / SegmentLength ), track.firstIndex(), track.endIndex() - 1 );
            const Segment &seg = track.segment( j );
            const float    edge = seg.m_halfWidth + RumbleWidth + ShoulderWidth;
            const float    lo = edge + g.m_nearest, hi = edge + g.m_farthest, off = a.m_x * side;
            // At the bounds it turns back; never towards the road, never onto it.
            if ( ( off < lo && std::sin( a.m_yaw ) * side < 0.0f ) || ( off > hi && std::sin( a.m_yaw ) * side > 0.0f ) )
                a.m_yaw = -a.m_yaw;
            a.m_x = side * clampf( off, lo, hi + 4.0f );
            a.m_phase += dt * a.m_speed * ( g.m_gait == GaitE::RUN ? 2.2f : 3.6f ) / std::max( 0.5f, a.m_scale );
            a.m_stride = a.m_speed > 0.05f ? std::sin( a.m_phase ) * ( g.m_gait == GaitE::RUN ? 0.6f : 0.32f ) : 0.0f;
            a.m_lift = farmLift( track, j, a.m_x );
        }
    }
}

}   // namespace sunstreak
