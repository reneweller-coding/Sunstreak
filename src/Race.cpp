/**
 * @file Race.cpp
 * @brief Rival drivers, the grid, contact, results and standings.
 * @author Rene Weller
 */
#include "Race.h"

#include <algorithm>

namespace sunstreak
{

namespace
{

const char *Names[] = {
    "K. VOSS",   "M. TANAKA", "L. FERRAND", "S. OKAFOR", "J. MORENO",  "A. LINDQVIST",
    "R. COSTA",  "D. KOVAC",  "T. HALE",    "N. ROSSI",  "E. MARLOWE", "P. ADEYEMI",
    "C. BRANDT", "Y. SATO",   "I. NOVAK",   "F. DUARTE", "G. MILLER",  "H. AALTO"
};                                                                                    ///< fictional drivers
constexpr int NameCount = static_cast<int>( sizeof( Names ) / sizeof( Names[0] ) );   ///< how many

}   // namespace

int pointsFor( int place )
{
    static const int points[8] = { 10, 8, 6, 5, 4, 3, 2, 1 };
    return place >= 1 && place <= 8 ? points[place - 1] : 0;
}

void Race::newChampionship( uint64_t seed )
{
    m_seed = seed;
    m_rng = Rng( seed ^ 0x9A1Bull );
    // The short championship's rules: nothing of a league race before stays.
    m_cond = RaceConditions{};
    m_playerSlot = RivalCount;
    m_equalMachines = false;
    m_solo = false;
    for ( Driver &d : m_drivers ) d = Driver{};
    int order[NameCount];
    for ( int i = 0; i < NameCount; ++i ) order[i] = i;
    for ( int i = NameCount - 1; i > 0; --i ) std::swap( order[i], order[m_rng.rangeInt( 0, i )] );
    for ( int i = 0; i < RivalCount; ++i )
    {
        Driver &d = m_drivers[i];
        d.m_name = Names[order[i]];
        d.m_car = m_rng.rangeInt( 0, CarCount - 1 );
        d.m_paint = m_rng.rangeInt( 0, PaintCount - 1 );
        d.m_skill = 0.88f + 0.12f * static_cast<float>( i ) / static_cast<float>( RivalCount - 1 ) +
                    m_rng.range( -0.01f, 0.01f );
        d.m_points = 0;
    }
    m_playerPoints = 0;
    m_round = 0;
}

uint64_t Race::roundSeed( int round ) const
{
    return ( hash64( m_seed * 131 + static_cast<uint64_t>( round ) ) & 0x1FFFFFFFull ) | 1ull;
}

TrackParams Race::roundParams( int round ) const
{
    static const double lengths[RoundCount] = { 8000.0, 9000.0, 10000.0, 11000.0, 12500.0 };
    // Five different biomes, drawn from the championship's seed.
    Rng              order( m_seed * 7 + 3 );
    std::vector<int> biomes( static_cast<size_t>( biomeCount() ) );
    for ( int i = 0; i < biomeCount(); ++i ) biomes[static_cast<size_t>( i )] = i;
    for ( int i = biomeCount() - 1; i > 0; --i )
        std::swap( biomes[static_cast<size_t>( i )], biomes[static_cast<size_t>( order.rangeInt( 0, i ) )] );
    // (No race on the ice: the championship is driven in the player's own vehicle.)
    std::erase_if( biomes, []( int b ) { return biomeDef( static_cast<BiomeE>( b ) ).m_piste; } );
    TrackParams p;
    p.m_biome = biomes[static_cast<size_t>( std::clamp( round, 0, RoundCount - 1 ) )];
    p.m_length = lengths[std::clamp( round, 0, RoundCount - 1 )];
    p.m_startLine = 100.0;
    p.m_traffic = 0;
    p.m_obstacles = 0;
    return p;
}

void Race::grid( const Track &track, PlayerCar &player, float pace )
{
    m_pace = pace;
    // Against a car the field drives flat out; a slower motorcycle gets rivals of its own speed.
    m_field = player.m_spec.m_bike ? clampf( player.m_spec.m_topSpeed / 78.0f, 0.7f, 1.0f ) : 1.0f;
    m_finishS = track.params().m_length;
    m_errRng = Rng( m_seed ^ 0x57EADull ^ static_cast<uint64_t>( m_finishS ) );
    m_playerSectorAt = -1.0f;
    m_rivals.clear();
    // The field by pace, the fastest at the front; the player last.
    int order[RivalCount];
    for ( int i = 0; i < RivalCount; ++i ) order[i] = i;
    std::sort( order, order + RivalCount, [&]( int a, int b ) { return m_drivers[a].m_skill > m_drivers[b].m_skill; } );
    const double start = track.params().m_startLine;
    auto         slot = [&]( int place, double &s, float &x )
    {
        const Segment &seg = track.segment( static_cast<long>( start / SegmentLength ) );
        s = start - 6.0 - 8.0 * static_cast<double>( place / 2 );
        x = ( place % 2 ? 0.45f : -0.45f ) * seg.m_halfWidth;
    };
    for ( int place = 0; place < RivalCount; ++place )
    {
        Rival r;
        r.m_driver = order[place];
        slot( place < m_playerSlot ? place : place + 1, r.m_s, r.m_x );
        const Segment &seg = track.segment( static_cast<long>( r.m_s / SegmentLength ) );
        r.m_lane = seg.laneAt( r.m_x );
        r.m_launch = m_rng.range( 0.1f, 0.6f );
        if ( m_drivers[r.m_driver].m_trait == TraitE::ROCKET ) r.m_launch = 0.02f;
        m_rivals.push_back( r );
    }
    double s = 0.0;
    float  x = 0.0f;
    slot( std::clamp( m_playerSlot, 0, RivalCount ), s, x );
    player.reset( player.m_spec, s, x, track );
}

float Race::cornerSpeed( const Track &track, const Rival &r, const CarSpec &spec ) const
{
    const TraitE    trait = m_drivers[r.m_driver].m_trait;
    const float     wet = ( 1.0f - m_cond.m_grip ) * ( trait == TraitE::RAIN ? 0.25f : 1.0f );
    const Segment  &seg = track.segment( static_cast<long>( r.m_s / SegmentLength ) );
    const BiomeDef &biome = biomeDef( static_cast<BiomeE>( seg.m_blend < 0.5f ? seg.m_biome : seg.m_biomeTo ) );
    float           maxK = 0.0f;
    const float     look = 40.0f + r.m_speed * ( trait == TraitE::LATE_BRAKER ? 1.9f : 2.6f );
    for ( float d = 0.0f; d < look; d += SegmentLength )
        maxK =
            std::max( maxK, std::abs( track.segment( static_cast<long>( ( r.m_s + d ) / SegmentLength ) ).m_curve ) );
    const float limit = steerLimit( std::max( r.m_speed, 25.0f ), spec.m_topSpeed ) * spec.m_grip * biome.m_grip *
                        tuning().m_grip * 0.82f * ( 1.0f - wet ) * ( trait == TraitE::LATE_BRAKER ? 1.1f : 1.0f );
    return std::sqrt( limit / ( tuning().m_centrifugal * maxK + 1e-6f ) );
}

void Race::update( float dt, float raceTime, const Track &track, PlayerCar &player, RaceEvents &ev, bool started,
                   PlayerCar *second, RaceEvents *secondEv )
{
    for ( Rival &r : m_rivals )
    {
        const Driver  &d = m_drivers[r.m_driver];
        const CarSpec &spec = m_equalMachines ? player.m_spec : carSpec( d.m_car );
        const TraitE   trait = d.m_trait;
        const Segment &seg = track.segment( static_cast<long>( r.m_s / SegmentLength ) );
        const int      lanes = seg.m_lanes;
        if ( r.m_lane >= lanes ) r.m_lane = lanes - 1;
        const float skill = d.m_skill * m_pace;
        float       target = 0.0f;
        if ( started && raceTime > r.m_launch )
        {
            target = std::min( spec.m_topSpeed * ( m_equalMachines ? 1.0f : m_field ) * std::min( skill, 1.04f ),
                               cornerSpeed( track, r, spec ) * ( 0.94f + 0.06f * skill ) );
            // The weather, and what a driver is good at.
            target *= 1.0f - ( 1.0f - m_cond.m_grip ) * ( trait == TraitE::RAIN ? 0.03f : 0.15f );
            if ( trait == TraitE::NIGHT_OWL && m_cond.m_night ) target *= 1.03f;
            if ( trait == TraitE::GOAT && ( m_cond.m_mountain || seg.m_grade > 0.03f ) ) target *= 1.035f;
            if ( trait == TraitE::HOTHEAD ) target *= 1.025f;
            if ( d.m_mistake > 0.0f && r.m_err <= 0.0f && raceTime > 6.0f && m_errRng.chance( d.m_mistake * dt ) )
            {
                r.m_err = m_errRng.range( 0.9f, 1.6f );
                ++r.m_errors;
            }
            if ( r.m_err > 0.0f ) target *= 0.8f;
            if ( r.m_finished ) target = std::min( target, spec.m_topSpeed * 0.6f );
            // A gentle rubber band keeps the field together.
            const float gap =
                m_solo ? 0.0f
                       : static_cast<float>( ( second ? std::max( player.m_s, second->m_s ) : player.m_s ) - r.m_s );
            target *= 1.0f + clampf( gap / 700.0f, -0.05f, 0.07f );
            // Slipstream and blocking: the car ahead in the lane.
            auto ahead = [&]( double s, float x, float speed )
            {
                const double g = s - r.m_s;
                const bool tows = trait == TraitE::SLIPSTREAM;
                if ( g <= 0.0 || g > ( tows ? 48.0 : 30.0 ) || std::abs( x - r.m_x ) > 1.6f ) return;
                target *= tows ? 1.055f : 1.025f;
                if ( g < ( tows ? 4.5 + r.m_speed * 0.15f : 6.0 + r.m_speed * 0.35f ) && speed < target && r.m_hold <= 0.0f )
                {
                    const int   l = r.m_lane + ( m_rng.chance( 0.5f ) ? -1 : 1 );
                    bool        free = l >= 0 && l < lanes;
                    const float lx = free ? seg.laneX( l ) : 0.0f;
                    for ( const Rival &o : m_rivals )
                        if ( free && &o != &r && std::abs( o.m_s - r.m_s ) < 14.0 && std::abs( o.m_x - lx ) < 1.6f )
                            free = false;
                    if ( free && !m_solo && std::abs( player.m_s - r.m_s ) < 14.0 && std::abs( player.m_x - lx ) < 1.6f )
                        free = false;
                    if ( free && second && std::abs( second->m_s - r.m_s ) < 14.0 && std::abs( second->m_x - lx ) < 1.6f )
                        free = false;
                    if ( free )
                        r.m_lane = l;
                    else
                        target = std::min( target, speed - 0.5f );
                }
            };
            for ( const Rival &o : m_rivals )
                if ( &o != &r ) ahead( o.m_s, o.m_x, o.m_speed );
            if ( !m_solo ) ahead( player.m_s, player.m_x, player.m_speed );
            if ( second ) ahead( second->m_s, second->m_x, second->m_speed );
            // A defender moves across once, early enough to be fair, when the player closes from behind.
            const double behind = r.m_s - player.m_s;
            if ( trait == TraitE::DEFENDER && !m_solo && !r.m_defended && behind > 9.0 && behind < 22.0 &&
                 player.m_speed > r.m_speed + 1.0f && std::abs( player.m_x - r.m_x ) > 1.6f )
            {
                const int l = seg.laneAt( player.m_x );
                if ( l >= 0 && l < lanes )
                {
                    r.m_lane = l;
                    r.m_defended = true;
                    r.m_hold = 3.0f;
                }
            }
        }
        const bool wasBraking = r.m_braking;
        r.m_braking = target < r.m_speed - 1.5f;
        if ( trait == TraitE::LATE_BRAKER && wasBraking && !r.m_braking ) r.m_slowExit = 2.0f;
        r.m_err -= std::min( r.m_err, dt );
        r.m_hold -= std::min( r.m_hold, dt );
        float push = 1.0f;
        if ( r.m_slowExit > 0.0f ) push = 0.75f;
        r.m_slowExit -= std::min( r.m_slowExit, dt );
        if ( trait == TraitE::ROCKET && r.m_s < track.params().m_startLine + 300.0 ) push = 1.5f;
        if ( r.m_speed < target )
            r.m_speed +=
                ( 10.0f * spec.m_accel * std::max( 0.15f, 1.0f - r.m_speed / ( spec.m_topSpeed * 1.05f ) ) + 0.5f ) *
                push * dt;
        else
            r.m_speed = approach( r.m_speed, std::max( 0.0f, target ), started ? 2.2f : 10.0f, dt );
        const float laneX = seg.laneX( r.m_lane );
        r.m_vx = clampf( ( laneX - r.m_x ) * 1.5f, -3.5f, 3.5f );
        r.m_x += r.m_vx * dt;
        r.m_yaw = std::atan2( r.m_vx, std::max( r.m_speed, 6.0f ) );
        r.m_s += static_cast<double>( r.m_speed ) * dt;
        if ( r.m_sectorAt < 0.0f && m_finishS > 0.0 && r.m_s >= m_finishS - FinalSector ) r.m_sectorAt = raceTime;
        if ( r.m_hitTimer > 0.0f ) r.m_hitTimer -= dt;
        if ( !r.m_finished && m_finishS > 0.0 && r.m_s >= m_finishS )
        {
            r.m_finished = true;
            r.m_finishTime = raceTime - static_cast<float>( ( r.m_s - m_finishS ) / std::max( 1.0f, r.m_speed ) );
        }
    }

    // Rivals do not drive through each other.
    for ( Rival &a : m_rivals )
        for ( Rival &b : m_rivals )
        {
            if ( &a == &b || a.m_s > b.m_s ) continue;
            const float len =
                ( carSpec( m_drivers[a.m_driver].m_car ).m_length + carSpec( m_drivers[b.m_driver].m_car ).m_length ) *
                0.5f;
            if ( b.m_s - a.m_s < len && std::abs( a.m_x - b.m_x ) < 1.7f )
            {
                a.m_s = b.m_s - len;
                a.m_speed = std::min( a.m_speed, b.m_speed );
            }
        }

    if ( m_solo ) return;
    if ( m_playerSectorAt < 0.0f && m_finishS > 0.0 && player.m_s >= m_finishS - FinalSector ) m_playerSectorAt = raceTime;

    // Contact with the player and passes: once for each car on the road.
    const auto contact = [&]( PlayerCar &who, RaceEvents &out, bool again )
    {
    const float pl = who.m_spec.m_length, pw = who.m_spec.m_width;
    for ( Rival &r : m_rivals )
    {
        const CarSpec &spec = carSpec( m_drivers[r.m_driver].m_car );
        const double   ds = who.m_s - r.m_s;
        const float    dx = who.m_x - r.m_x;
        const float    halfL = ( pl + spec.m_length ) * 0.5f;
        const float    halfW = ( pw + spec.m_width ) * 0.5f * 0.92f;
        if ( !again )
        {
            r.m_x += r.m_shove * dt;
            r.m_shove -= clampf( r.m_shove, -SlideFriction * dt, SlideFriction * dt );
        }
        CrashBody other;
        other.m_s = r.m_s;
        other.m_x = r.m_x;
        other.m_yaw = r.m_yaw;
        other.m_vs = r.m_speed;
        other.m_vx = r.m_vx + r.m_shove;
        other.m_halfLength = spec.m_length * 0.5f;
        other.m_halfWidth = spec.m_width * 0.5f * 0.92f;
        other.m_mass = PlayerMass;
        PlayerHit hit;
        if ( !who.m_airborne && std::abs( ds ) < halfL + 4.0f && std::abs( dx ) < halfW + 2.0f &&
             crashPlayer( who, other, dt, hit ) )
        {
            // The same impulse for the rival, who stays on the wheels.
            r.m_s = other.m_s;
            r.m_x = other.m_x;
            r.m_speed = std::max( 0.0f, r.m_speed + hit.m_dvs );
            r.m_shove = clampf( r.m_shove + hit.m_dvx, -5.0f, 5.0f );
            r.m_hitTimer = 1.2f;
            if ( hit.m_change > 0.4f )
            {
                out.m_hit = std::max( out.m_hit, clampf( 0.22f + hit.m_change / 18.0f, 0.0f, 1.0f ) );
                out.m_crashes.push_back( { hit.m_s, hit.m_x, hit.m_change, CrashKindE::CAR } );
                who.m_shake = std::max( who.m_shake, out.m_hit );
            }
        }
        const float rel = who.m_speed - r.m_speed;
        if ( std::abs( ds ) < 1.0 && std::abs( dx ) < 8.0f && std::abs( rel ) > 8.0f )
        {
            const float strength = clampf( std::abs( rel ) / 40.0f, 0.2f, 1.0f ) * ( 1.0f - std::abs( dx ) / 10.0f );
            if ( strength > out.m_whoosh )
            {
                out.m_whoosh = strength;
                out.m_whooshPan = clampf( -dx / 4.0f, -1.0f, 1.0f );
            }
        }
    }
    };
    contact( player, ev, false );
    if ( second && secondEv ) contact( *second, *secondEv, true );
}

int Race::position( const PlayerCar &player ) const
{
    int place = 1;
    for ( const Rival &r : m_rivals )
        if ( r.m_s >= player.m_s ) ++place;
    return place;
}

std::vector<ResultLine> Race::finish( float playerTime )
{
    std::vector<ResultLine> lines;
    lines.push_back( { -1, playerTime, 0 } );
    for ( const Rival &r : m_rivals )
    {
        const float t = r.m_finished
                            ? r.m_finishTime
                            : playerTime + static_cast<float>( ( m_finishS - r.m_s ) / std::max( 25.0f, r.m_speed ) );
        lines.push_back( { r.m_driver, t, 0 } );
    }
    std::stable_sort( lines.begin(), lines.end(),
                      []( const ResultLine &a, const ResultLine &b ) { return a.m_time < b.m_time; } );
    for ( size_t i = 0; i < lines.size(); ++i )
    {
        lines[i].m_points = pointsFor( static_cast<int>( i ) + 1 );
        if ( lines[i].m_driver < 0 )
            m_playerPoints += lines[i].m_points;
        else
            m_drivers[lines[i].m_driver].m_points += lines[i].m_points;
    }
    return lines;
}

int Race::fastestSector( const std::vector<ResultLine> &lines ) const
{
    int   best = -2;
    float time = 1e9f;
    for ( const ResultLine &l : lines )
    {
        float from = l.m_driver < 0 ? m_playerSectorAt : -1.0f;
        for ( const Rival &r : m_rivals )
            if ( r.m_driver == l.m_driver ) from = r.m_sectorAt;
        if ( from < 0.0f || l.m_time - from >= time ) continue;
        time = l.m_time - from;
        best = l.m_driver;
    }
    return best;
}

std::vector<std::pair<int, int>> Race::standings() const
{
    std::vector<std::pair<int, int>> table;
    table.emplace_back( -1, m_playerPoints );
    for ( int i = 0; i < RivalCount; ++i ) table.emplace_back( i, m_drivers[i].m_points );
    std::stable_sort( table.begin(), table.end(), []( const auto &a, const auto &b ) { return a.second > b.second; } );
    return table;
}

}   // namespace sunstreak
