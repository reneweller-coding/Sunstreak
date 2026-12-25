/**
 * @file Pedestrians.cpp
 * @brief The people on foot: where they appear, how they walk, wait and cross, and what happens when the car comes.
 * @author Rene Weller
 */
#include "Pedestrians.h"

#include "Biome.h"
#include "Life.h"
#include "MathUtil.h"

#include <algorithm>
#include <cmath>

namespace sunstreak
{

namespace
{

constexpr float CrossingBase = 0.45f;      ///< m beyond a zebra's kerb where people wait and where a crossing ends
constexpr float CrossingRate = 4.5f;       ///< radians of stride per metre walked

/**
 * @brief Whether someone is never knocked down: a child, or one who pushes a pushchair. They get out of the way.
 * @param[in] p  the walker
 * @return true for them
 */
bool sparedWalker( const Walker &p )
{
    return p.m_look.m_child || p.m_look.m_carry == CarryE::PRAM;
}

/**
 * @brief Who comes along a walkway, besides anybody: which kind of person, by the place and the hour.
 * @param[in] fleet     the region of the world
 * @param[in] pavement  a town's pavement (else a country road's verge)
 * @param[in] busy      how busy it is (0..1)
 * @param[in] dark      how dark it is (0..1)
 * @param[in] u         0..1
 * @return the kind (ORDINARY: anybody)
 */
KindE kindAlong( FleetE fleet, bool pavement, float busy, float dark, float u )
{
    const bool western = fleet == FleetE::EUROPE || fleet == FleetE::NORTH_AMERICA || fleet == FleetE::BRITISH || fleet == FleetE::OCEANIA;
    const bool day = dark < 0.4f;
    auto       take = [&]( float share ) { return ( u -= share ) < 0.0f; };
    if ( pavement )
    {
        if ( day && take( 0.09f ) ) return KindE::SCHOOL;
        if ( take( 0.04f ) ) return KindE::WORKER;
        if ( day && take( 0.05f ) ) return KindE::TOURIST;
        if ( western && take( 0.05f ) ) return KindE::JOGGER;
        if ( take( 0.02f ) ) return KindE::NURSE;
        if ( day && take( 0.04f ) ) return KindE::MONK;
        if ( day && busy > 0.4f && take( 0.22f * busy ) ) return KindE::OFFICE;
    }
    else
    {
        if ( day && take( 0.15f ) ) return KindE::FARMER;
        if ( day && take( 0.05f ) ) return KindE::WORKER;
        if ( day && take( 0.03f ) ) return KindE::MONK;
    }
    return KindE::ORDINARY;
}

/**
 * @brief An angle brought into -pi..pi.
 * @param[in] a  the angle
 * @return the same angle
 */
float wrapPi( float a )
{
    while ( a > PI ) a -= 2.0f * PI;
    while ( a < -PI ) a += 2.0f * PI;
    return a;
}

/**
 * @brief How far across a walkway a person may jump out of a car's way: a verge is narrow, so there it goes a little
 *        beyond its outer edge.
 * @param[in] p  the walker
 * @return a share of the walkway's width
 */
float jumpLimit( const Walker &p )
{
    return p.m_kind == WalkwayE::VERGE ? 1.8f : 1.0f;
}

/**
 * @brief How far the limbs swing at a walking speed.
 * @param[in] v  m/s
 * @return the angle (rad)
 */
float strideOf( float v )
{
    return clampf( 0.1f + 0.14f * v, 0.25f, 0.7f );
}

}   // namespace

float roadWalkers( FleetE fleet )
{
    switch ( fleet )
    {
    case FleetE::AFRICA:
    case FleetE::SOUTH_ASIA: return 1.0f;
    case FleetE::SOUTHEAST_ASIA: return 0.9f;
    case FleetE::LATIN: return 0.6f;
    case FleetE::ARABIA:
    case FleetE::ISLANDS: return 0.4f;
    case FleetE::EASTERN:
    case FleetE::EAST_ASIA: return 0.15f;
    case FleetE::EUROPE: return 0.06f;
    case FleetE::BRITISH: return 0.05f;
    case FleetE::OCEANIA: return 0.04f;
    case FleetE::NORTH_AMERICA: return 0.03f;
    default: return 0.0f;
    }
}

void WalkwayMap::clear()
{
    m_ways.clear();
    m_zebras.clear();
    m_chunks.clear();
    m_synced = false;
}

void WalkwayMap::add( long index, const std::vector<Walkway> &walkways, const std::vector<Zebra> &zebras )
{
    m_chunks.insert( index );
    for ( const Walkway &w : walkways ) m_ways[w.m_seg * 2 + ( w.m_side > 0 ? 1 : 0 )] = w;
    for ( const Zebra &z : zebras ) m_zebras.push_back( z );
}

void WalkwayMap::sync( const std::deque<Chunk> &chunks )
{
    if ( !chunks.empty() && m_synced && chunks.front().m_index == m_firstIndex && chunks.back().m_index == m_lastIndex &&
         chunks.size() == m_count )
        return;
    m_synced = !chunks.empty();
    if ( m_synced )
    {
        m_firstIndex = chunks.front().m_index;
        m_lastIndex = chunks.back().m_index;
        m_count = chunks.size();
    }
    std::set<long> have;
    for ( const Chunk &c : chunks )
    {
        have.insert( c.m_index );
        if ( !m_chunks.count( c.m_index ) ) add( c.m_index, c.m_walkways, c.m_zebras );
    }
    // The chunks the world has dropped: their walkways go.
    for ( auto it = m_chunks.begin(); it != m_chunks.end(); )
    {
        if ( have.count( *it ) )
        {
            ++it;
            continue;
        }
        const long   first = *it * ChunkSegments;
        const double s0 = static_cast<double>( first ) * SegmentLength, s1 = s0 + ChunkLength;
        for ( long j = first; j < first + ChunkSegments; ++j )
        {
            m_ways.erase( j * 2 );
            m_ways.erase( j * 2 + 1 );
        }
        std::erase_if( m_zebras, [&]( const Zebra &z ) { return z.m_s >= s0 && z.m_s < s1; } );
        it = m_chunks.erase( it );
    }
}

const Walkway *WalkwayMap::find( long seg, int side ) const
{
    const auto it = m_ways.find( seg * 2 + ( side > 0 ? 1 : 0 ) );
    return it == m_ways.end() ? nullptr : &it->second;
}

const Zebra *WalkwayMap::zebraNear( double s, double range ) const
{
    const Zebra *best = nullptr;
    for ( const Zebra &z : m_zebras )
        if ( std::abs( z.m_s - s ) < range && ( !best || std::abs( z.m_s - s ) < std::abs( best->m_s - s ) ) ) best = &z;
    return best;
}

void Pedestrians::reset( uint64_t seed, double startS )
{
    m_walkers.clear();
    m_ways.clear();
    m_seed = seed;
    m_filledTo = std::floor( ( startS - PedestrianBehind ) / SegmentLength ) * SegmentLength;
    m_lastS = startS;
    m_nextId = 1;
    m_spawned = 0;
    m_rng = Rng( seed ^ 0x5EDE57A1ull );
}

bool Pedestrians::onWay( Walker &p ) const
{
    const long     j = static_cast<long>( std::floor( p.m_s / SegmentLength ) );
    const Walkway *wk = m_ways.find( j, p.m_side );
    if ( !wk ) return false;
    const float t = static_cast<float>( ( p.m_s - static_cast<double>( j ) * SegmentLength ) / SegmentLength );
    p.m_x = lerpf( wk->m_x0, wk->m_x1, t ) + static_cast<float>( p.m_side ) * p.m_frac * wk->m_width;
    p.m_lift = lerpf( wk->m_lift0, wk->m_lift1, t );
    p.m_kind = wk->m_kind;
    p.m_width = wk->m_width;
    return true;
}

bool Pedestrians::carThreat( const PlayerCar &car, double s ) const
{
    const double d = s - car.m_s;
    if ( d < -12.0 ) return false;   // it has passed
    if ( std::abs( d ) < 6.0 ) return true;
    return car.m_speed > 3.0f && d < std::max( 180.0, 4.5 * static_cast<double>( car.m_speed ) );
}

bool Pedestrians::crossBlocked( const PlayerCar &car, double s ) const
{
    const double d = s - car.m_s;
    return d > -6.0 && d < 15.0;
}

Walker *Pedestrians::add( const Track &track, double s, int side, float frac, WalkerStateE state, uint64_t seed,
                          const PedestrianWorld &world, uint8_t ride )
{
    const long     j = static_cast<long>( std::floor( s / SegmentLength ) );
    const Walkway *wk = m_ways.find( j, side );
    if ( !wk ) return nullptr;
    const Segment  &seg = track.segment( j );
    const BiomeDef &place = biomeDef( static_cast<BiomeE>( seg.m_blend < 0.5f ? seg.m_biome : seg.m_biomeTo ) );
    LookContext     ctx;
    ctx.m_country = place.m_country;
    ctx.m_region = place.m_region;
    ctx.m_place = place.m_is.m_key;
    ctx.m_fleet = countryInfo( place.m_country ).m_fleet;
    ctx.m_winter = world.m_winter > 0.4f || world.m_snow > 0.2f;
    ctx.m_rain = world.m_rain > 0.25f;
    ctx.m_rural = wk->m_kind == WalkwayE::VERGE;
    ctx.m_sunny = !ctx.m_rain && !ctx.m_winter && world.m_dark < 0.3f;
    auto       r = [&]( uint64_t k ) { return hashFloat( seed, k + 400 ); };
    const bool pavement = wk->m_kind == WalkwayE::PAVEMENT;
    // Only those who stroll or stand about are of a kind of their own; riders and those at a zebra are anybody.
    if ( ride == RideNone && state != WalkerStateE::WAIT && wk->m_kind != WalkwayE::CROSS_STREET )
        ctx.m_kind = kindAlong( ctx.m_fleet, pavement, static_cast<float>( wk->m_busy ) / 255.0f, world.m_dark, r( 8 ) );
    Walker p;
    p.m_look = pickLook( ctx, hash64( seed + 0x51ED ) );
    p.m_scaleY = ( p.m_look.m_female ? 0.94f : 1.0f ) * ( 0.95f + 0.1f * r( 1 ) );
    p.m_scaleX = 0.92f + 0.2f * r( 2 );
    if ( p.m_look.m_child )
    {
        p.m_scaleY *= 0.72f;
        p.m_scaleX *= 0.76f;
    }
    // Some push a pushchair, some walk a dog.
    if ( pavement && ride == RideNone && state == WalkerStateE::WALK && p.m_look.m_kind == KindE::ORDINARY && !p.m_look.m_old &&
         !p.m_look.m_traditional && !p.m_look.m_umbrella && !ctx.m_rain )
    {
        const bool  west = ctx.m_fleet != FleetE::AFRICA && ctx.m_fleet != FleetE::SOUTH_ASIA && ctx.m_fleet != FleetE::ARABIA;
        const float u = r( 9 );
        const float pram = west ? 0.05f : 0.015f, dog = west ? 0.07f : 0.01f;
        if ( u < pram + dog )
        {
            p.m_look.m_carry = u < pram ? CarryE::PRAM : CarryE::DOG;
            p.m_look.m_key = hash64( p.m_look.m_key + static_cast<uint64_t>( p.m_look.m_carry ) );
        }
    }
    p.m_state = state;
    p.m_s = s;
    p.m_side = static_cast<int8_t>( side );
    p.m_frac = frac;
    p.m_dir = r( 3 ) < 0.5f ? 1 : -1;
    p.m_speed = p.m_look.m_kind == KindE::JOGGER ? 2.8f + 0.8f * r( 4 ) : p.m_look.m_old ? 0.7f + 0.3f * r( 4 ) : 1.0f + 0.6f * r( 4 );
    p.m_phase = 6.28f * r( 5 );
    if ( ride != RideNone )
    {
        // On a bicycle or a rickshaw, or between the shafts of a cart: at their own pace, nothing in their hands.
        p.m_ride = ride;
        p.m_look.m_carry = CarryE::NONE;
        p.m_look.m_umbrella = false;
        p.m_speed = ride == RideBicycle ? 3.6f + 2.4f * r( 4 ) : ride == RideRickshaw ? 2.2f + 1.2f * r( 4 ) : 1.1f + 0.5f * r( 4 );
    }
    p.m_timer = 8.0f + 25.0f * r( 6 );
    p.m_id = m_nextId++;
    if ( !onWay( p ) ) return nullptr;
    p.m_yaw = p.m_yawTo = p.m_dir > 0 ? 0.0f : PI;
    if ( state == WalkerStateE::STAND )
        p.m_yaw = p.m_yawTo = ( side > 0 ? 0.5f * PI : -0.5f * PI ) + ( r( 7 ) - 0.5f ) * 1.4f;
    if ( state == WalkerStateE::WAIT )
    {
        p.m_yaw = p.m_yawTo = side > 0 ? -0.5f * PI : 0.5f * PI;
        p.m_timer = 25.0f;
    }
    m_walkers.push_back( p );
    ++m_spawned;
    return &m_walkers.back();
}

void Pedestrians::addPupils( const Track &track, double s, int side, uint64_t seed, const SchoolLine &school,
                             const PedestrianWorld &world )
{
    const int      n = hashFloat( seed, 31 ) < 0.4f ? 3 : 2;
    const Color    top = school.m_tops[seed % school.m_tops.size()];
    const float    frac = 0.2f + 0.3f * hashFloat( seed, 32 );
    const uint32_t ids = m_nextId;
    for ( int k = 0; k < n && m_walkers.size() < PedestrianMax; ++k )
    {
        const uint64_t own = hash64( seed + static_cast<uint64_t>( k ) * 977 + 5 );
        Walker        *p = add( track, s + 0.7 * k, side, frac + 0.22f * static_cast<float>( k % 2 ), WalkerStateE::WALK,
                                own, world );
        if ( !p ) continue;
        Look &look = p->m_look;
        look.m_child = true;
        look.m_old = look.m_umbrella = look.m_longHair = false;
        look.m_female = own % 2 == 0;
        look.m_full = FullE::NONE;
        look.m_extras = 0;
        look.m_style = HairE::DEFAULT;
        look.m_beard = BeardE::NONE;
        look.m_glasses = GlassesE::NONE;
        look.m_kind = KindE::ORDINARY;
        look.m_traditional = false;
        look.m_top = TopE::SHIRT;
        look.m_topColor = top;
        look.m_bottom = look.m_female ? BottomE::SKIRT : BottomE::TROUSERS;
        look.m_bottomColor = school.m_bottom;
        look.m_head = school.m_cap.a ? HeadE::CAP : HeadE::NONE;
        look.m_headColor = school.m_cap;
        look.m_carry = CarryE::BACKPACK;
        look.m_accent = Color{ 200, 60, 50, 255 };
        // (A few figures for a whole school: their meshes are shared.)
        look.m_key = hash64( 0x5C400ull + static_cast<uint64_t>( ColorToInt( top ) ) * 8 + ( look.m_female ? 4 : 0 ) +
                             ( own >> 8 ) % 3 + ( static_cast<uint64_t>( ColorToInt( school.m_bottom ) ) << 32 ) );
        p->m_scaleY = 0.66f + 0.08f * hashFloat( own, 3 );
        p->m_scaleX = 0.72f;
        // Together: one pace and one way.
        p->m_speed = 1.1f;
        p->m_dir = ids % 2 ? 1 : -1;
        p->m_yaw = p->m_yawTo = p->m_dir > 0 ? 0.0f : PI;
    }
}

double Pedestrians::spawn( const Track &track, double from, double to, const PedestrianWorld &world )
{
    if ( world.m_storm || world.m_sand ) return from;
    // A tenth are about at night, fewer in the rain.
    const float mult = ( 1.0f - 0.9f * clampf( world.m_dark, 0.0f, 1.0f ) ) * ( 1.0f - 0.45f * clampf( world.m_rain, 0.0f, 1.0f ) );
    const long  j0 = static_cast<long>( std::floor( from / SegmentLength ) ),
                j1 = static_cast<long>( std::floor( to / SegmentLength ) );
    double reached = to;
    for ( long j = j0; j < j1 && reached == to; ++j )
    {
        if ( m_walkers.size() >= PedestrianMax )
        {
            // The cap: the cells from here on have not had their people.
            reached = std::max( from, static_cast<double>( j ) * SegmentLength );
            break;
        }
        for ( int side : { -1, 1 } )
        {
            const Walkway *wk = m_ways.find( j, side );
            if ( !wk ) continue;
            const uint64_t key = hash64( m_seed * 0x9E3779B97F4A7C15ull + static_cast<uint64_t>( j ) * 2 + ( side > 0 ? 1 : 0 ) );
            const float    busy = static_cast<float>( wk->m_busy ) / 255.0f;
            const float    chance = wk->m_kind == WalkwayE::PAVEMENT ? 0.08f + 0.22f * busy
                                    : wk->m_kind == WalkwayE::VERGE  ? 0.055f * busy
                                                                     : 0.0f;
            const double   s0 = static_cast<double>( j ) * SegmentLength;
            if ( hashFloat( key, 0 ) < chance * mult )
                add( track, s0 + static_cast<double>( hashFloat( key, 1 ) ) * SegmentLength, side,
                     wk->m_kind == WalkwayE::VERGE ? hashFloat( key, 2 ) : 0.12f + 0.78f * hashFloat( key, 2 ),
                     WalkerStateE::WALK, key, world );
            if ( wk->m_kind == WalkwayE::PAVEMENT && hashFloat( key, 21 ) < 0.12f * mult && schoolTime( world.m_moment ) )
            {
                const Segment  &here = track.segment( j );
                const BiomeDef &place = biomeDef( static_cast<BiomeE>( here.m_blend < 0.5f ? here.m_biome : here.m_biomeTo ) );
                if ( const SchoolLine *school = place.m_country ? schoolAt( place.m_is ) : nullptr )
                    addPupils( track, s0 + 0.5, side, hash64( key + 22 ), *school, world );
            }
            if ( wk->m_kind == WalkwayE::VERGE && hashFloat( key, 9 ) < 0.025f * mult )
            {
                // Where people cycle or pull a cart along the verge: beyond the edge line, never on the tarmac.
                const Segment  &seg = track.segment( j );
                const BiomeDef &place = biomeDef( static_cast<BiomeE>( seg.m_blend < 0.5f ? seg.m_biome : seg.m_biomeTo ) );
                LifeContext     lc;
                lifeHere( lc, place );
                float         share = 0.0f;
                const uint8_t ride = lifeRider( lc, share );
                size_t        riders = 0;
                for ( const Walker &w : m_walkers ) riders += w.m_ride != RideNone ? 1 : 0;
                if ( ride != RideNone && hashFloat( key, 10 ) < share && riders < PedestrianRiders && m_walkers.size() < PedestrianMax )
                    add( track, s0 + static_cast<double>( hashFloat( key, 1 ) ) * SegmentLength, side, hashFloat( key, 2 ), WalkerStateE::WALK,
                         key + 17, world, ride );
            }
            if ( wk->m_kind == WalkwayE::PAVEMENT && ( wk->m_flags & WalkShop ) && hashFloat( key, 5 ) < 0.3f * mult )
            {
                // Two or three of them stand at the shop front.
                const int n = hashFloat( key, 6 ) < 0.4f ? 3 : 2;
                for ( int k = 0; k < n && m_walkers.size() < PedestrianMax; ++k )
                    add( track, s0 + 0.8 + 1.2 * k, side, 0.8f + 0.1f * hashFloat( key, 7 + static_cast<uint64_t>( k ) ),
                         WalkerStateE::STAND, key + static_cast<uint64_t>( k ) * 7919 + 1, world );
            }
        }
    }
    // Some wait at the kerb of a zebra crossing.
    for ( const Zebra &z : m_ways.zebras() )
    {
        if ( z.m_s < from || z.m_s >= reached ) continue;
        const uint64_t key = hash64( m_seed ^ static_cast<uint64_t>( std::llround( z.m_s ) ) );
        for ( int side : { -1, 1 } )
        {
            if ( hashFloat( key, static_cast<uint64_t>( side + 2 ) ) >= 0.75f * mult ) continue;
            // Only where the pavement across exists, else they could not cross.
            if ( !m_ways.find( static_cast<long>( std::floor( z.m_s / SegmentLength ) ), -side ) ) continue;
            const int n = hashFloat( key, static_cast<uint64_t>( side + 5 ) ) < 0.35f ? 2 : 1;
            for ( int k = 0; k < n && m_walkers.size() < PedestrianMax; ++k )
            {
                Walker *p = add( track, z.m_s + 0.7 * k, side, 0.1f, WalkerStateE::WAIT,
                                 key + static_cast<uint64_t>( side + 3 ) * 131 + static_cast<uint64_t>( k ), world );
                if ( p ) p->m_edge = z.m_edge;
            }
        }
    }
    return reached;
}

void Pedestrians::knock( Walker &p, const Track &track, const PlayerCar &car )
{
    const Pose  pose = roadPose( track, p.m_s, p.m_x, 0.0f );
    const float centre = 0.9f * p.m_scaleY;
    p.m_pose = pose;
    p.m_groundY = pose.m_pos.m_y + static_cast<double>( p.m_lift );
    p.m_pose.m_pos.m_x += static_cast<double>( pose.m_up.x * ( p.m_lift + centre ) );
    p.m_pose.m_pos.m_y += static_cast<double>( pose.m_up.y * ( p.m_lift + centre ) );
    p.m_pose.m_pos.m_z += static_cast<double>( pose.m_up.z * ( p.m_lift + centre ) );
    const float side = p.m_x >= car.m_x ? 1.0f : -1.0f;
    const float up = m_rng.range( 3.0f, 5.5f );
    p.m_vel = Vector3Add( Vector3Scale( pose.m_forward, car.m_speed * m_rng.range( 0.8f, 1.0f ) ),
                          Vector3Add( Vector3{ 0.0f, up, 0.0f }, Vector3Scale( pose.m_left, -side * m_rng.range( 0.5f, 3.0f ) ) ) );
    p.m_airTime = 0.0f;
    p.m_timer = ( up + std::sqrt( up * up + 2.0f * 9.81f * std::max( 0.0f, centre - 0.15f ) ) ) / 9.81f;
    p.m_angle = 0.0f;
    p.m_angleTo = ( m_rng.chance( 0.5f ) ? 1.0f : -1.0f ) * ( 0.5f * PI + ( m_rng.chance( 0.5f ) ? 2.0f * PI : 0.0f ) );
    p.m_yaw = 0.0f;
    p.m_stride = 0.0f;
    // What they pushed or led is gone from their hands.
    if ( p.m_look.m_carry == CarryE::DOG || p.m_look.m_carry == CarryE::TOOL )
    {
        p.m_look.m_carry = CarryE::NONE;
        p.m_look.m_key = hash64( p.m_look.m_key + 1 );
    }
    p.m_state = WalkerStateE::TUMBLE;
}

void Pedestrians::step( Walker &p, float dt, const Track &track, const PlayerCar &car, PedestriansE mode,
                        PedestrianEvents &ev )
{
    if ( p.m_state == WalkerStateE::TUMBLE || p.m_state == WalkerStateE::LIE )
    {
        if ( p.m_state == WalkerStateE::TUMBLE )
        {
            p.m_airTime += dt;
            p.m_vel.y -= 9.81f * dt;
            p.m_angle = p.m_angleTo * std::min( 1.0f, p.m_airTime / std::max( 0.2f, p.m_timer ) );
            const float lowest = static_cast<float>( p.m_groundY ) + 0.15f;
            if ( p.m_pose.m_pos.m_y + static_cast<double>( p.m_vel.y * dt ) <= static_cast<double>( lowest ) && p.m_vel.y < 0.0f )
            {
                p.m_pose.m_pos.m_y = static_cast<double>( lowest );
                p.m_vel.y = 0.0f;
                p.m_angle = p.m_angleTo;
                p.m_state = WalkerStateE::LIE;
            }
        }
        else
        {
            // Sliding to a stop.
            const float k = std::max( 0.0f, 1.0f - 3.5f * dt );
            p.m_vel = Vector3{ p.m_vel.x * k, 0.0f, p.m_vel.z * k };
            // It slides up to eight metres: the ground under it, not the height of the knock.
            p.m_pose.m_pos.m_y = roadPose( track, p.m_s + static_cast<double>( Vector3DotProduct( p.m_vel, p.m_pose.m_forward ) * dt ),
                                           p.m_x, 0.0f ).m_pos.m_y + static_cast<double>( p.m_lift ) + 0.15;
        }
        p.m_pose.m_pos.m_x += static_cast<double>( p.m_vel.x * dt );
        if ( p.m_state == WalkerStateE::TUMBLE ) p.m_pose.m_pos.m_y += static_cast<double>( p.m_vel.y * dt );
        p.m_pose.m_pos.m_z += static_cast<double>( p.m_vel.z * dt );
        p.m_s += static_cast<double>( Vector3DotProduct( p.m_vel, p.m_pose.m_forward ) * dt );
        return;
    }

    // The car meets them.
    const double ahead = p.m_s - car.m_s;
    const float  dx = p.m_x - car.m_x, halfW = car.m_spec.m_width * 0.5f;
    if ( mode == PedestriansE::CAN_BE_HIT && !sparedWalker( p ) )
    {
        if ( car.m_speed > 1.0f && !car.m_airborne && std::abs( ahead ) < static_cast<double>( car.m_spec.m_length ) * 0.5 + 0.3 &&
             std::abs( dx ) < halfW + 0.25f )
        {
            knock( p, track, car );
            ++ev.m_hits;
            ev.m_thud = std::max( ev.m_thud, clampf( car.m_speed / 30.0f, 0.4f, 1.0f ) );
            ev.m_hitS = p.m_s;
            return;
        }
    }
    else if ( p.m_jump <= 0.0f && p.m_state != WalkerStateE::CROSS && car.m_speed > 2.0f && ahead > -2.5 &&
              ahead < 6.0 + 0.45 * static_cast<double>( car.m_speed ) && std::abs( dx ) < halfW + 1.4f )
    {
        // A car on the pavement or the verge: they jump aside, away from it, if there is room.
        const float out = ( dx >= 0.0f ? 1.0f : -1.0f ) * static_cast<float>( p.m_side );
        if ( sparedWalker( p ) || ( out > 0.0f && p.m_frac < jumpLimit( p ) - 0.05f ) || ( out < 0.0f && p.m_frac > 0.05f ) )
        {
            p.m_jump = 0.35f;
            p.m_jumpDir = out;
            ++ev.m_jumps;
        }
    }

    float v = 0.0f;   // how fast they walk now
    switch ( p.m_state )
    {
    case WalkerStateE::WALK:
    {
        v = p.m_speed * ( p.m_jump > 0.0f ? 0.3f : 1.0f );
        const double before = p.m_s;
        p.m_s += static_cast<double>( p.m_dir ) * static_cast<double>( v * dt );
        if ( !onWay( p ) )
        {
            // The walkway ends: back.
            p.m_s = before;
            p.m_dir = static_cast<int8_t>( -p.m_dir );
            onWay( p );
        }
        else if ( p.m_kind == WalkwayE::CROSS_STREET && p.m_look.m_child )
        {
            // A child does not set foot on a street: back.
            p.m_s = before;
            p.m_dir = static_cast<int8_t>( -p.m_dir );
            onWay( p );
        }
        else if ( p.m_kind == WalkwayE::CROSS_STREET )
        {
            // A cross street: on across it if the pavement goes on, else back.
            const long j = static_cast<long>( std::floor( p.m_s / SegmentLength ) ),
                       jb = static_cast<long>( std::floor( before / SegmentLength ) );
            if ( j != jb && !m_ways.find( j + p.m_dir, p.m_side ) )
            {
                p.m_s = before;
                p.m_dir = static_cast<int8_t>( -p.m_dir );
                onWay( p );
            }
        }
        p.m_yawTo = p.m_dir > 0 ? 0.0f : PI;
        if ( p.m_kind == WalkwayE::PAVEMENT && !p.m_look.m_child )
        {
            // Some of them stop at the kerb of a zebra crossing they pass.
            const Zebra *z = m_ways.zebraNear( p.m_s, 0.8 );
            if ( z && std::llround( z->m_s ) != p.m_zebra )
            {
                p.m_zebra = std::llround( z->m_s );
                const long jz = static_cast<long>( std::floor( z->m_s / SegmentLength ) );
                if ( hashFloat( m_seed + p.m_id, 77 ) < 0.4f && m_ways.find( jz, -p.m_side ) )
                {
                    p.m_state = WalkerStateE::WAIT;
                    p.m_frac = 0.1f;
                    p.m_edge = z->m_edge;
                    p.m_timer = 25.0f;
                    p.m_s = z->m_s;
                    p.m_yawTo = p.m_side > 0 ? -0.5f * PI : 0.5f * PI;
                    onWay( p );
                    v = 0.0f;
                }
            }
        }
        break;
    }
    case WalkerStateE::STAND:
        p.m_timer -= dt;
        if ( p.m_timer <= 0.0f )
        {
            p.m_state = WalkerStateE::WALK;
            p.m_yawTo = p.m_dir > 0 ? 0.0f : PI;
        }
        break;
    case WalkerStateE::WAIT:
        p.m_timer -= dt;
        if ( p.m_timer <= 0.0f )
        {
            p.m_state = WalkerStateE::WALK;
            p.m_yawTo = p.m_dir > 0 ? 0.0f : PI;
        }
        else if ( p.m_timer < 23.5f && !carThreat( car, p.m_s ) && !crossBlocked( car, p.m_s ) )
        {
            p.m_state = WalkerStateE::CROSS;
            p.m_xTo = -static_cast<float>( p.m_side ) * ( p.m_edge + CrossingBase );
            p.m_liftKerb = p.m_lift;
            p.m_hurry = false;
        }
        break;
    case WalkerStateE::CROSS:
    {
        // The car comes up: to the nearer kerb, quickly.
        if ( !p.m_hurry && carThreat( car, p.m_s ) )
        {
            p.m_hurry = true;
            const float a = p.m_edge + CrossingBase;
            p.m_xTo = std::abs( p.m_x - a ) < std::abs( p.m_x + a ) ? a : -a;
        }
        v = p.m_speed * ( p.m_hurry ? 2.0f : 1.0f );
        const float dir = p.m_xTo > p.m_x ? 1.0f : -1.0f;
        p.m_x += dir * v * dt;
        // Who is not to be hit leaps out of the way of a car that is upon them, on to that side's kerb.
        const double gap = p.m_s - car.m_s;
        const float  beside = p.m_x - car.m_x, room = car.m_spec.m_width * 0.5f + 0.6f;
        if ( ( mode != PedestriansE::CAN_BE_HIT || sparedWalker( p ) ) && car.m_speed > 1.0f && gap > -2.5 &&
             gap < 3.0 + 0.4 * static_cast<double>( car.m_speed ) && std::abs( beside ) < room )
        {
            const float away = beside >= 0.0f ? 1.0f : -1.0f;
            p.m_x += away * 6.0f * dt;
            p.m_xTo = away * ( p.m_edge + CrossingBase );
            p.m_hurry = true;
        }
        p.m_yawTo = dir > 0.0f ? 0.5f * PI : -0.5f * PI;
        p.m_lift = std::abs( p.m_x ) < p.m_edge ? 0.0f : p.m_liftKerb;
        if ( ( dir > 0.0f && p.m_x >= p.m_xTo ) || ( dir < 0.0f && p.m_x <= p.m_xTo ) )
        {
            // On the pavement across, walking on.
            p.m_side = static_cast<int8_t>( p.m_xTo > 0.0f ? 1 : -1 );
            p.m_frac = 0.1f;
            p.m_state = WalkerStateE::WALK;
            p.m_hurry = false;
            p.m_dir = hashFloat( m_seed + p.m_id, 78 ) < 0.5f ? 1 : -1;
            if ( !onWay( p ) ) p.m_s = -1.0e18;
            p.m_yawTo = p.m_dir > 0 ? 0.0f : PI;
        }
        break;
    }
    default: break;
    }

    // A jump aside: a hop across the walkway.
    if ( p.m_jump > 0.0f && p.m_state != WalkerStateE::CROSS )
    {
        p.m_jump -= dt;
        p.m_frac = clampf( p.m_frac + p.m_jumpDir * 5.0f / std::max( 1.0f, p.m_width ) * dt, 0.0f, jumpLimit( p ) );
        onWay( p );
        p.m_lift += 0.22f * std::sin( PI * clampf( p.m_jump / 0.35f, 0.0f, 1.0f ) );
    }
    // Turning round takes a moment.
    float turn = wrapPi( p.m_yawTo - p.m_yaw );
    // A rider (and the cart behind) turns round away from the road, so that nothing sweeps over the tarmac.
    if ( p.m_ride != RideNone && std::abs( turn ) > 2.0f ) turn = static_cast<float>( p.m_side ) * std::abs( turn );
    p.m_yaw = wrapPi( p.m_yaw + clampf( turn, -7.0f * dt, 7.0f * dt ) );
    if ( v > 0.0f )
    {
        p.m_phase += v * dt * CrossingRate;
        p.m_stride = std::sin( p.m_phase ) * strideOf( v );
    }
    else
    {
        p.m_stride = 0.0f;
    }
}

void Pedestrians::update( float dt, const Track &track, const PlayerCar &car, PedestriansE mode,
                          const PedestrianWorld &world, PedestrianEvents &ev )
{
    ev = PedestrianEvents{};
    if ( mode == PedestriansE::OFF )
    {
        m_walkers.clear();
        m_filledTo = std::floor( ( car.m_s - PedestrianBehind ) / SegmentLength ) * SegmentLength;
        m_lastS = car.m_s;
        return;
    }
    // A jump (a replay, a fork, a new place): the street is made anew.
    if ( std::abs( car.m_s - m_lastS ) > 300.0 )
    {
        m_walkers.clear();
        m_filledTo = std::floor( ( car.m_s - PedestrianBehind ) / SegmentLength ) * SegmentLength;
    }
    m_lastS = car.m_s;
    const double to = std::floor( ( car.m_s + PedestrianAhead ) / SegmentLength ) * SegmentLength;
    const double from = std::max( m_filledTo, std::floor( ( car.m_s - PedestrianBehind ) / SegmentLength ) * SegmentLength );
    if ( to > from ) m_filledTo = std::max( m_filledTo, spawn( track, from, to, world ) );
    else m_filledTo = std::max( m_filledTo, to );

    for ( Walker &p : m_walkers ) step( p, dt, track, car, mode, ev );
    // Out of the storm, and out of range.
    const bool shelter = world.m_storm || world.m_sand;
    std::erase_if( m_walkers,
                   [&]( const Walker &p )
                   {
                       const double d = p.m_s - car.m_s;
                       return d < -PedestrianBehind - 10.0 || d > PedestrianAhead + 80.0 || ( shelter && std::abs( d ) > 25.0 );
                   } );
}

double Pedestrians::onRoadAhead( double s, float x, double reach ) const
{
    double best = 1.0e9;
    for ( const Walker &p : m_walkers )
    {
        if ( p.m_state != WalkerStateE::CROSS ) continue;
        const double gap = p.m_s - s;
        if ( gap < -1.0 || gap > reach || std::abs( p.m_x - x ) > 3.5f ) continue;
        best = std::min( best, gap );
    }
    return best;
}

}   // namespace sunstreak
