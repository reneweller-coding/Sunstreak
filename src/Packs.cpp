/**
 * @file Packs.cpp
 * @brief The motorcycle clubs' packs in the traffic (Clubs.h): when one comes, how it rides as one in a staggered
 *        double file, how the player stands with it, and the greetings between motorcyclists.
 * @author Rene Weller
 */
#include "Traffic.h"

#include "Clubs.h"
#include "Life.h"
#include "Local.h"
#include "Models.h"
#include "Audio.h"
#include "Riders.h"

#include <algorithm>
#include <cmath>

namespace sunstreak
{

namespace
{

constexpr double PackSpawnAhead = 1050.0;   ///< beyond the fog
constexpr double PackSpawnBehind = 130.0;   ///< or behind a player slower than they are
constexpr double PackRide = 13.5;           ///< testing: how far ahead of the player the road captain of a ridden pack is
constexpr double PackGapForRider = 9.0;     ///< testing: and the room left for the player behind the third machine

/**
 * @brief How far behind the road captain a place of the formation is.
 * @param[in] pack   the pack
 * @param[in] place  0 the captain
 * @return metres
 */
double behindCaptain( const Pack &pack, int place )
{
    return static_cast<double>( PackStagger ) * place + ( pack.m_ride && place >= 3 ? PackGapForRider : 0.0 );
}

/**
 * @brief Which side of a pack's lane the middle of the road is on: left for one that keeps right, right else.
 * @param[in] track     the road
 * @param[in] seg       the stretch
 * @param[in] onc       its oncoming lanes (Traffic::oncomingLanes())
 * @param[in] first     the first of them
 * @param[in] oncoming  the pack comes the other way
 * @return -1 left, 1 right
 */
float inwardOf( const Track &track, const Segment &seg, int onc, int first, bool oncoming )
{
    const bool low = onc > 0 ? ( first == 0 ) != oncoming
                             : !countryInfo( biomeDef( track.stageBiome( seg.m_stage ) ).m_country ).m_left;
    return low ? -1.0f : 1.0f;
}

/**
 * @brief Where across the road a place of the formation is: the two files of the staggered double file, the road
 *        captain's on the side of the middle of the road.
 * @param[in] seg     the stretch
 * @param[in] lane    the pack's lane
 * @param[in] inward  inwardOf()
 * @param[in] place   0 the captain
 * @param[in] width   the machine's
 * @return the lateral offset
 */
float fileX( const Segment &seg, int lane, float inward, int place, float width )
{
    const float off = std::min( PackFile, std::max( 0.0f, seg.laneWidth() * 0.5f - width * 0.5f - 0.1f ) );
    return seg.laneX( lane ) + inward * ( place % 2 == 0 ? off : -off );
}

/**
 * @brief Whether a pack must not set out on a stretch: forks, plazas, roadworks, crossings, jumps and the sea.
 * @param[in] track  the road
 * @param[in] from   from here
 * @param[in] to     to here
 * @return true if something is there
 */
bool noPackHere( const Track &track, double from, double to )
{
    if ( from < StartLine + 40.0 ) return true;
    for ( double s = from; s <= to; s += 8.0 )
    {
        const Segment &seg = track.segment( static_cast<long>( s / SegmentLength ) );
        if ( ( seg.m_flags & ( SEG_FORK | SEG_ROADWORKS | SEG_JUMP ) ) || seg.m_blockedLanes ) return true;
    }
    const Crossing xc = track.crossingAt( to );
    if ( xc.m_type != CrossingE::NONE && to > xc.m_board - 200.0 && from < xc.m_land + 60.0 ) return true;
    const int stage = track.stageAt( to );
    if ( biomeDef( track.stageBiome( stage ) ).m_underwater ) return true;
    double toll = 0.0;
    return stageToll( track, stage, toll ) && toll > from - 150.0 && toll < to + 150.0;
}

}   // namespace

int Traffic::packLane( const Track &track, const Segment &seg, bool oncoming, int fromKerb ) const
{
    int       first = 0, last = -1;
    const int onc = oncomingLanes( track, seg, first, last );
    int       lo = 0, hi = seg.m_lanes - 1;
    if ( onc > 0 && oncoming ) lo = first, hi = last;
    else if ( onc > 0 )
        ( first == 0 ? lo : hi ) = first == 0 ? last + 1 : first - 1;
    // The kerb is on the other side than the middle of the road.
    return inwardOf( track, seg, onc, first, oncoming ) < 0.0f ? std::max( lo, hi - fromKerb )
                                                              : std::min( hi, lo + fromKerb );
}

bool Traffic::placePack( int club, double at, bool oncoming, bool force, const Track &track, const PlayerCar &player,
                         const Models &models )
{
    const Club      &of = clubs()[static_cast<size_t>( club )];
    const BiomeE     placeId = track.stageBiome( track.stageAt( at ) );
    const BiomeDef  &place = biomeDef( placeId );
    const FleetE     fleet = place.m_country ? countryInfo( place.m_country ).m_fleet : FleetE::NORTH_AMERICA;
    Pack             pack;
    pack.m_club = club;
    pack.m_oncoming = oncoming;
    pack.m_ride = m_forced.m_on && m_forced.m_ride;
    pack.m_size = m_rngPack.rangeInt( of.m_least, of.m_most );
    const double dir = oncoming ? -1.0 : 1.0;
    const double head = at, tail = at - dir * ( behindCaptain( pack, pack.m_size - 1 ) + 3.0 );
    const double low = std::min( head, tail ), high = std::max( head, tail );
    if ( !force && noPackHere( track, low - 40.0, high + 80.0 ) ) return false;

    const Segment &seg = track.segment( static_cast<long>( at / SegmentLength ) );
    int            first = 0, last = -1;
    const int      onc = oncomingLanes( track, seg, first, last );
    if ( oncoming && onc == 0 ) return false;
    int lo = first, hi = last;
    if ( !oncoming )
    {
        lo = onc > 0 && first == 0 ? last + 1 : 0;
        hi = onc > 0 && first > 0 ? first - 1 : seg.m_lanes - 1;
    }
    // A lane of its half with room before and behind the whole of it.
    const int  lanes = hi - lo + 1;
    const int  start = m_rngPack.rangeInt( 0, std::max( 0, lanes - 1 ) );
    int        lane = -1;
    for ( int k = 0; k < lanes && lane < 0; ++k )
    {
        const int l = lo + ( start + k ) % lanes;
        const double before = oncoming ? 70.0 : 45.0;
        const bool taken = std::any_of( m_cars.begin(), m_cars.end(),
                                        [&]( const TrafficCar &c )
                                        { return c.m_lane == l && c.m_s > low - before && c.m_s < high + 70.0; } );
        const bool mine = !oncoming && std::abs( player.m_x - seg.laneX( l ) ) < 0.5f * seg.laneWidth() &&
                          player.m_s > low - 30.0 && player.m_s < high + 12.0;
        if ( force || ( !taken && !mine ) ) lane = l;
    }
    if ( lane < 0 ) return false;
    if ( pack.m_ride ) lane = std::clamp( seg.laneAt( player.m_x ), lo, hi );
    if ( force )
        std::erase_if( m_cars,
                       [&]( const TrafficCar &c )
                       { return c.m_lane == lane && c.m_s > low - 30.0 && c.m_s < high + 40.0; } );

    pack.m_fromKerb = inwardOf( track, seg, onc, first, oncoming ) < 0.0f ? hi - lane : lane - lo;
    pack.m_s = at;
    const bool motorway = seg.motorway();
    pack.m_cruise = motorway ? 30.6f : m_rngPack.range( 23.6f, 27.8f );
    pack.m_speed = pack.m_cruise;
    pack.m_id = ++m_packCount;
    for ( int i = 0; i < pack.m_size; ++i )
    {
        // The road captain first; the others each their own person and machine, round and round in a big pack.
        const int model = models.clubModel( club, fleet, i == 0 ? 0 : 1 + ( i - 1 ) % ( ClubVariants - 1 ) );
        if ( model < 0 ) return false;
        const VehicleModel &vm = models.m_traffic[static_cast<size_t>( model )];
        TrafficCar          c;
        c.m_pack = pack.m_id;
        c.m_place = i;
        c.m_model = model;
        c.m_oncoming = oncoming;
        c.m_lane = lane;
        c.m_s = at - dir * behindCaptain( pack, i );
        c.m_x = seg.laneX( lane );
        c.m_length = vm.m_length;
        c.m_width = vm.m_width;
        c.m_cruise = pack.m_cruise;
        c.m_speed = pack.m_speed;
        c.m_yaw = oncoming ? Tau * 0.5f : 0.0f;
        c.m_plate = static_cast<uint32_t>( hash64( static_cast<uint64_t>( pack.m_id ) * 97u + static_cast<uint64_t>( i ) ) );
        c.m_plateAt = placeId;
        m_cars.push_back( c );
    }
    // Its files at once where they belong.
    for ( TrafficCar &c : m_cars )
        if ( c.m_pack == pack.m_id )
        {
            const Segment &there = track.segment( static_cast<long>( c.m_s / SegmentLength ) );
            int            f = 0, l = -1;
            const int      n = oncomingLanes( track, there, f, l );
            c.m_lane = packLane( track, there, oncoming, pack.m_fromKerb );
            c.m_x = fileX( there, c.m_lane, inwardOf( track, there, n, f, oncoming ), c.m_place, c.m_width );
        }
    m_packs.push_back( pack );
    return true;
}

void Traffic::packSpawn( float dt, const Track &track, PlayerCar &player, const Models &models )
{
    const std::vector<Club> &all = clubs();
    if ( all.empty() ) return;
    if ( m_forced.m_on )
    {
        const double    at = player.m_s + ( m_forced.m_ride ? PackRide : m_forced.m_ahead );
        const BiomeDef &place = biomeDef( track.stageBiome( track.stageAt( at ) ) );
        int             club = m_forced.m_club >= 0 ? m_forced.m_club : clubAt( place, m_rngPack.next() );
        if ( club < 0 ) club = 0;
        placePack( club, at, m_forced.m_oncoming && !m_forced.m_ride, true, track, player, models );
        if ( m_forced.m_ride && !m_packs.empty() )
        {
            const Segment &here = track.segment( static_cast<long>( player.m_s / SegmentLength ) );
            player.m_x = here.laneX( packLane( track, here, false, m_packs.back().m_fromKerb ) );
            player.m_speed = m_packs.back().m_cruise;   // under way with them
        }
        m_forced.m_on = false;
        return;
    }
    if ( m_density <= 0.0f ) return;
    const BiomeE    ahead = track.stageBiome( track.stageAt( player.m_s + 1000.0 ) );
    const BiomeDef &place = biomeDef( ahead );
    const float     often = packsAt( place );
    if ( often <= 0.0f ) return;
    m_packDue -= std::max( 0.0f, player.m_speed ) * dt * often / 100000.0f;
    if ( m_packDue > 0.1f ) return;
    const FleetE fleet = place.m_country ? countryInfo( place.m_country ).m_fleet : FleetE::NORTH_AMERICA;
    if ( m_packNext < 0 )
    {
        // Drawn a while before it comes, so that its machines are built in time.
        m_packNext = clubAt( place, m_rngPack.next() );
        m_packNextOncoming = m_rngPack.chance( 0.5f );
        if ( m_packNext < 0 ) return;
    }
    bool built = true;
    for ( int v = 0; v < ClubVariants; ++v )
        if ( const int model = models.clubModel( m_packNext, fleet, v ); model >= 0 && !models.ready( model ) )
        {
            m_wanted.push_back( model );
            built = false;
        }
    if ( m_packDue > 0.0f || ( m_onlyReady && !built ) ) return;
    const int  club = m_packNext;
    const bool oncoming = m_packNextOncoming;
    m_packNext = -1;
    m_packDue = m_rngPack.range( 0.5f, 1.5f );
    if ( !m_rngPack.chance( m_packChance ) || ( oncoming && m_oncoming <= 0 ) ) return;
    // From behind where the player is too slow to ever come up to them.
    const bool   behind = !oncoming && player.m_speed < 20.0f && player.m_s > StartLine + 250.0;
    const double at = behind ? player.m_s - PackSpawnBehind : player.m_s + PackSpawnAhead;
    if ( !placePack( club, at, oncoming, false, track, player, models ) ) m_packDue = 0.15f;   // soon again
}

void Traffic::packMember( TrafficCar &c, const Pack &pack, float dt, const Track &track, const PlayerCar &player )
{
    const Segment &seg = track.segment( static_cast<long>( c.m_s / SegmentLength ) );
    const double   dir = pack.m_oncoming ? -1.0 : 1.0;
    int            first = 0, last = -1;
    const int      onc = oncomingLanes( track, seg, first, last );
    const int lane = packLane( track, seg, pack.m_oncoming, pack.m_fromKerb );
    float     target = fileX( seg, lane, inwardOf( track, seg, onc, first, pack.m_oncoming ), c.m_place, c.m_width );
    c.m_lane = lane;
    c.m_lanes = seg.m_lanes;

    const double slot = pack.m_s - dir * behindCaptain( pack, c.m_place );
    const double lag = ( slot - c.m_s ) * dir;
    float        want = clampf( pack.m_speed + static_cast<float>( lag ) * 0.6f, 0.0f, pack.m_speed + 6.0f );
    // Never into what is ahead on its own line; what lies there it goes round.
    float limit = 1e9f;
    auto  ahead = [&]( double s, float x, float width, float length, float speed )
    {
        const double gap = ( s - c.m_s ) * dir;
        if ( gap <= 0.0 || gap > 60.0 || std::abs( x - c.m_x ) > 0.5f * ( width + c.m_width ) + 0.15f ) return;
        const float free = static_cast<float>( gap ) - 0.5f * ( length + c.m_length ) - 0.8f;
        limit = std::min( limit, speed + std::max( -8.0f, free * 0.7f ) );
    };
    for ( const TrafficCar &o : m_cars )
    {
        if ( &o == &c || o.m_swim || o.m_gone || o.m_oncoming != pack.m_oncoming ) continue;
        if ( o.m_state != WreckE::DRIVES )
        {
            const double gap = ( o.m_s - c.m_s ) * dir;
            const float  clear = 0.5f * ( std::max( o.m_width, 1.0f ) + c.m_width ) + 0.4f;
            if ( gap > -2.0 && gap < 14.0 + 1.5 * c.m_speed && std::abs( o.m_x - target ) < clear )
            {
                const float side = o.m_x <= seg.laneX( lane ) ? 1.0f : -1.0f;
                target = o.m_x + side * clear;
                if ( std::abs( target - c.m_x ) > 0.6f && gap > 0.0 )
                    limit = std::min( limit, static_cast<float>( std::sqrt( 8.0 * std::max( 0.0, gap - 4.0 ) ) ) );
            }
            continue;
        }
        ahead( o.m_s, o.m_x, o.m_width, o.m_length, o.m_speed );
    }
    if ( !player.m_airborne )
        ahead( player.m_s, player.m_x, player.m_spec.m_width, player.m_spec.m_length,
               static_cast<float>( dir ) * player.m_speed );
    want = std::max( 0.0f, std::min( want, limit ) );
    target = clampf( target, -seg.m_halfWidth + c.m_width * 0.5f, seg.m_halfWidth - c.m_width * 0.5f );
    c.m_braking = want < c.m_speed - 1.5f;
    c.m_speed = approach( c.m_speed, want, want < c.m_speed ? ( limit < c.m_speed - 3.0f ? 9.0f : 4.0f ) : 2.0f, dt );
    c.m_vx = clampf( ( target - c.m_x ) * 1.5f, -2.6f, 2.6f );
    c.m_x += ( c.m_vx + c.m_shove ) * dt;
    c.m_shove -= clampf( c.m_shove, -SlideFriction * dt, SlideFriction * dt );
    c.m_s += dir * static_cast<double>( c.m_speed ) * dt;
    c.m_yaw = std::atan2( c.m_vx, static_cast<float>( dir ) * std::max( c.m_speed, 5.0f ) );
    // Leaning through the bend (seen from the other end, a right-hand bend is a left one), wobbling after a touch.
    const float lean = std::atan( c.m_speed * c.m_speed * seg.m_curve / 9.81f ) * static_cast<float>( dir );
    c.m_roll = clampf( lean, -0.55f, 0.55f ) +
               ( c.m_hitTimer > 0.0f ? std::sin( c.m_hitTimer * 14.0f ) * 0.22f * c.m_hitTimer : 0.0f );
    if ( c.m_hitTimer > 0.0f ) c.m_hitTimer -= dt;
}

void Traffic::packsStep( float dt, const Track &track, const PlayerCar &player, TrafficEvents &ev )
{
    for ( Pack &pack : m_packs )
    {
        const double dir = pack.m_oncoming ? -1.0 : 1.0;
        const Segment &seg = track.segment( static_cast<long>( pack.m_s / SegmentLength ) );
        const int lane = packLane( track, seg, pack.m_oncoming, pack.m_fromKerb );
        float     want = pack.m_cruise;
        for ( double d = 0.0; d < 200.0; d += SegmentLength )
        {
            const float k = std::abs( track.segment( static_cast<long>( ( pack.m_s + dir * d ) / SegmentLength ) ).m_curve );
            if ( k > 0.004f ) want = std::min( want, std::sqrt( 3.2f / k + 3.0f * static_cast<float>( d ) ) );
        }
        // What is ahead of them in their lane slows them all.
        auto ahead = [&]( double s, float length, float speed )
        {
            const double gap = ( s - pack.m_s ) * dir;
            if ( gap <= 0.0 || gap > 22.0 + pack.m_speed * 1.4 ) return;
            const float free = static_cast<float>( gap ) - 0.5f * length - 5.0f;
            want = std::min( want, std::max( 0.0f, speed + free * 0.25f ) );
        };
        float lag = 0.0f;   // how far one of them has been left behind
        int   riding = 0;
        for ( const TrafficCar &c : m_cars )
        {
            if ( c.m_pack == pack.m_id )
            {
                if ( c.m_state == WreckE::DRIVES )
                {
                    ++riding;
                    lag = std::max( lag, static_cast<float>( ( pack.m_s - dir * behindCaptain( pack, c.m_place ) - c.m_s ) * dir ) );
                }
                continue;
            }
            if ( c.m_swim || c.m_animal || c.m_gone || c.m_oncoming != pack.m_oncoming || c.m_lane != lane ||
                 c.m_state != WreckE::DRIVES )
                continue;
            ahead( c.m_s, c.m_length, c.m_speed );
        }
        if ( !player.m_airborne && std::abs( player.m_x - seg.laneX( lane ) ) < 0.5f * seg.laneWidth() + 0.3f )
            ahead( player.m_s, player.m_spec.m_length, static_cast<float>( dir ) * player.m_speed );
        if ( lag > 8.0f ) want = std::min( want, pack.m_cruise * 0.85f );
        // Roadworks: over to a free lane together, else they wait.
        if ( laneClosedAhead( track, pack.m_oncoming ? pack.m_s - 140.0 : pack.m_s, lane, 140.0 ) )
        {
            bool moved = false;
            for ( int d : { -1, 1 } )
            {
                const int k = pack.m_fromKerb + d;
                const int l = packLane( track, seg, false, std::max( 0, k ) );
                if ( moved || pack.m_oncoming || k < 0 || l == lane || laneClosedAhead( track, pack.m_s, l, 160.0 ) )
                    continue;
                pack.m_fromKerb = k;
                moved = true;
            }
            if ( !moved && pack.m_oncoming ) want = 0.0f;
        }
        float braking = 3.0f, rising = 0.7f;
        if ( pack.m_angry > 0.0f )
        {
            // One of theirs went down: they draw level, sound their horns, and then drop back.
            pack.m_angry -= dt;
            const double level = player.m_s + 0.5 * behindCaptain( pack, pack.m_size - 1 );
            want = std::min( want, clampf( player.m_speed + static_cast<float>( level - pack.m_s ) * 0.4f, 8.0f, 45.0f ) );
            if ( pack.m_speed < player.m_speed + 8.0f && level > pack.m_s )
                want = std::max( want, clampf( player.m_speed + static_cast<float>( level - pack.m_s ) * 0.4f, 0.0f,
                                               std::min( 45.0f, want + 8.0f ) ) );
            braking = 4.0f;
            rising = 3.0f;
            pack.m_honk -= dt;
            const double off = pack.m_s - player.m_s;
            if ( pack.m_honk <= 0.0f && std::abs( off ) < 70.0 && ev.m_horn < 0.8f )
            {
                pack.m_honk = 3.5f;
                ev.m_horn = 0.8f;
                ev.m_hornPan = clampf( ( seg.laneX( lane ) - player.m_x ) / 4.0f, -1.0f, 1.0f );
                ev.m_hornPitch = 0.8f;
            }
            if ( pack.m_angry <= 0.0f ) pack.m_cruise *= 0.75f;
        }
        pack.m_speed = approach( pack.m_speed, std::max( 0.0f, want ), want < pack.m_speed ? braking : rising, dt );
        if ( pack.m_ride )
        {
            // At its own pace: glued to the speed of a player who brakes for the machine ahead, all of it would stop.
            pack.m_s = player.m_s + PackRide;
            pack.m_speed = pack.m_cruise;
        }
        else
            pack.m_s += dir * static_cast<double>( pack.m_speed ) * dt;
        if ( riding == 0 ) pack.m_size = 0;
    }
    for ( TrafficCar &c : m_cars )
    {
        if ( c.m_pack == 0 || c.m_state != WreckE::DRIVES ) continue;
        const auto pack = std::find_if( m_packs.begin(), m_packs.end(), [&]( const Pack &p ) { return p.m_id == c.m_pack; } );
        // Left far behind (or its pack gone): it rides on as anyone does.
        if ( pack == m_packs.end() || pack->m_size == 0 ||
             std::abs( pack->m_s - c.m_s ) > behindCaptain( *pack, pack->m_size - 1 ) + 90.0 )
        {
            c.m_pack = 0;
            c.m_roll = 0.0f;
            continue;
        }
        packMember( c, *pack, dt, track, player );
    }
    std::erase_if( m_packs,
                   [&]( const Pack &p )
                   {
                       return p.m_size == 0 || std::none_of( m_cars.begin(), m_cars.end(),
                                                             [&]( const TrafficCar &c ) { return c.m_pack == p.m_id; } );
                   } );
}

float Traffic::ridePace() const
{
    for ( const Pack &pack : m_packs )
        if ( pack.m_ride ) return pack.m_cruise;
    return 0.0f;
}

void Traffic::packTouched( const TrafficCar &c, TrafficEvents &ev )
{
    if ( c.m_pack == 0 ) return;
    for ( Pack &pack : m_packs )
    {
        if ( pack.m_id != c.m_pack ) continue;
        pack.m_touched = true;
        if ( !c.m_down || pack.m_wronged ) continue;
        pack.m_wronged = true;
        pack.m_angry = PackAngry;
        pack.m_together = 0.0f;
        ev.m_packWronged = pack.m_club;
    }
}

void Traffic::meetPacks( float dt, const PlayerCar &player, TrafficEvents &ev )
{
    m_standing = false;
    const bool bike = player.m_spec.m_bike;
    for ( Pack &pack : m_packs )
    {
        if ( pack.m_oncoming ) continue;
        double rear = 1e12, front = -1e12;
        bool   near = false, matched = false;
        for ( const TrafficCar &c : m_cars )
        {
            if ( c.m_pack != pack.m_id || c.m_state != WreckE::DRIVES ) continue;
            rear = std::min( rear, c.m_s );
            front = std::max( front, c.m_s );
            const double ds = c.m_s - player.m_s;
            const float  dx = c.m_x - player.m_x;
            if ( ds * ds + dx * dx > PackNear * PackNear ) continue;
            near = true;
            matched = matched || std::abs( player.m_speed - c.m_speed ) <= PackMatch;
        }
        if ( front < rear ) continue;
        const double to = rear - player.m_s;
        if ( !pack.m_announced && to > 0.0 && to <= PackAnnounce )
        {
            pack.m_announced = true;
            ev.m_packAhead = pack.m_club;
            ev.m_packSize = pack.m_size;
        }
        if ( player.m_s < rear - 2.0 ) pack.m_behind = true;
        if ( !bike && pack.m_behind && !pack.m_touched && !pack.m_respected && player.m_s > front + 4.0 )
        {
            pack.m_respected = true;
            ev.m_packRespect = pack.m_club;
        }
        const bool with = bike && !pack.m_wronged && !player.fallen() && near && matched && player.m_speed > 5.0f;
        if ( !pack.m_joined )
        {
            pack.m_together = with ? pack.m_together + dt : std::max( 0.0f, pack.m_together - 2.0f * dt );
            if ( pack.m_together >= PackJoinTime )
            {
                pack.m_joined = true;
                ev.m_packJoined = pack.m_club;
            }
            continue;
        }
        if ( !with ) continue;
        if ( pack.m_stood < PackStandMost )
        {
            pack.m_stood += dt;
            m_standing = true;
        }
        pack.m_metres += static_cast<double>( player.m_speed ) * dt;
        if ( pack.m_metres >= 1000.0 )
        {
            pack.m_metres -= 1000.0;
            ++ev.m_packKilometres;
        }
    }
}

float Traffic::packJoining() const
{
    float out = 0.0f;
    for ( const Pack &pack : m_packs )
        out = std::max( out, pack.m_joined ? ( m_standing ? 1.0f : 0.0f ) : pack.m_together / PackJoinTime );
    return out;
}

void Traffic::packHeard( const PlayerCar &player, float &strength, float &pan, float &pitch ) const
{
    strength = 0.0f;
    pan = 0.0f;
    pitch = 1.0f;
    for ( const Pack &pack : m_packs )
    {
        // The machine of the pack nearest to the player speaks for it.
        const TrafficCar *nearest = nullptr;
        double            best = 1e9;
        int               riding = 0;
        for ( const TrafficCar &c : m_cars )
        {
            if ( c.m_pack != pack.m_id || c.m_state != WreckE::DRIVES ) continue;
            ++riding;
            if ( std::abs( c.m_s - player.m_s ) < best ) best = std::abs( c.m_s - player.m_s ), nearest = &c;
        }
        if ( !nearest ) continue;
        const float dx = nearest->m_x - player.m_x;
        const float dist = std::sqrt( static_cast<float>( best * best ) + dx * dx );
        const float heard = clampf( 1.0f - dist / 220.0f, 0.0f, 1.0f );
        const float level = heard * heard * std::min( 1.0f, 0.5f + 0.06f * static_cast<float>( riding ) );
        if ( level <= strength ) continue;
        strength = level;
        pan = clampf( dx / 6.0f, -1.0f, 1.0f );
        // Softened close by, where their sides are all round the listener.
        const float side = static_cast<float>( nearest->m_s - player.m_s ) / std::max( 6.0f, dist );
        const float closing = ( player.m_speed - nearest->along() ) * side;
        pitch = doppler( closing );
    }
}

void Traffic::greetStep( float dt, const PlayerCar &player, const Models &models, TrafficEvents &ev )
{
    const bool riding = player.m_spec.m_bike && !player.fallen();
    for ( TrafficCar &c : m_cars )
    {
        if ( c.m_greetFrom >= 0 )
        {
            c.m_greetTime -= dt;
            if ( c.m_greetTime > 0.0f && c.m_state == WreckE::DRIVES && !c.m_down ) continue;
            c.m_model = c.m_greetFrom;
            c.m_greetFrom = -1;
            continue;
        }
        // Those of a club whose member went down shake a fist when they are close by, not all at the same moment.
        const auto pack = std::find_if( m_packs.begin(), m_packs.end(),
                                        [&c]( const Pack &q ) { return c.m_pack != 0 && q.m_id == c.m_pack && q.m_angry > 0.0f; } );
        if ( pack != m_packs.end() )
        {
            const int fist = models.m_traffic[static_cast<size_t>( c.m_model )].m_fistModel;
            if ( fist < 0 || c.m_state != WreckE::DRIVES || std::abs( c.m_s - player.m_s ) > 60.0 ) continue;
            if ( !models.ready( fist ) )
                m_wanted.push_back( fist );
            else if ( std::fmod( pack->m_angry + 0.7f * static_cast<float>( c.m_model % 4 ), 2.8f ) < 1.0f )
            {
                c.m_greetFrom = c.m_model;
                c.m_model = fist;
                c.m_greetTime = 1.4f;
                ++ev.m_fists;
            }
            continue;
        }
        if ( !riding || c.m_greeted || c.m_animal || c.m_swim || c.m_state != WreckE::DRIVES ) continue;
        const int twin = models.m_traffic[static_cast<size_t>( c.m_model )].m_greetModel;
        if ( twin < 0 ) continue;   // a scooter, a car
        const double ds = c.m_s - player.m_s;
        if ( std::abs( ds ) > 250.0 || ds < -10.0 ) continue;
        if ( !models.ready( twin ) )
        {
            m_wanted.push_back( twin );
            continue;
        }
        const bool met = c.m_oncoming ? ds > 0.0 && ds < GreetWithin
                                      : ds > 0.0 && ds < 0.5 * GreetWithin && player.m_speed > c.m_speed + 0.5f;
        if ( !met ) continue;
        c.m_greeted = true;
        c.m_greetFrom = c.m_model;
        c.m_model = twin;
        c.m_greetTime = 2.5f;
        ++ev.m_greetings;
    }
}

}   // namespace sunstreak
