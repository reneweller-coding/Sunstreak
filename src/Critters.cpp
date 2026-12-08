/**
 * @file Critters.cpp
 * @brief Birds that fly up and dogs that run along (see Critters.h).
 * @author Rene Weller
 */
#include "Critters.h"

#include "Biome.h"
#include "Life.h"
#include "MathUtil.h"
#include "Rng.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace sunstreak
{

namespace
{

const char *const TryOut = std::getenv( "SUNSTREAK_LIFE" );   ///< set: say where flocks sit and when they go up

/**
 * @brief A random number for a flock or a bird.
 * @param[in] key  the flock's or bird's number
 * @param[in] n    which of its numbers
 * @return 0..1
 */
float rnd( uint64_t key, uint64_t n )
{
    return hashFloat( key, n );
}

}   // namespace

BirdLook birdLook( BirdKindE kind )
{
    switch ( kind )
    {
    case BirdKindE::PIGEON: return { Color{ 118, 122, 134, 255 }, 0.22f, 0.32f, 3, 8 };
    case BirdKindE::SPARROW: return { Color{ 122, 98, 72, 255 }, 0.1f, 0.15f, 5, 8 };
    case BirdKindE::GULL: return { Color{ 238, 238, 232, 255 }, 0.45f, 0.5f, 3, 7 };
    default: return { Color{ 26, 26, 30, 255 }, 0.3f, 0.42f, 3, 6 };
    }
}

float birdTakeOffRange( float speed )
{
    return clampf( 35.0f + 0.5f * speed, 35.0f, 60.0f );
}

bool birdsTakeOff( double gap, float speed )
{
    return gap < static_cast<double>( birdTakeOffRange( speed ) );
}

BirdFlight birdFlight( uint64_t seed, float x )
{
    BirdFlight f;
    f.m_delay = 0.12f * rnd( seed, 1 );
    f.m_climb = 7.0f + 3.0f * rnd( seed, 2 );
    f.m_ceiling = 16.0f + 8.0f * rnd( seed, 3 );
    f.m_forward = 1.0f + 7.0f * rnd( seed, 4 );
    const float away = std::abs( x ) < 0.8f ? ( rnd( seed, 6 ) < 0.5f ? -1.0f : 1.0f ) : ( x < 0.0f ? -1.0f : 1.0f );
    f.m_side = away * ( 5.0f + 5.0f * rnd( seed, 5 ) );
    f.m_phase = Tau * rnd( seed, 7 );
    return f;
}

BirdPlace birdPath( const BirdFlight &f, float t )
{
    const float tp = std::max( 0.0f, t - f.m_delay );
    BirdPlace   p;
    p.m_along = static_cast<double>( f.m_forward * tp );
    p.m_across = f.m_side * tp;
    p.m_height = f.m_ceiling * ( 1.0f - std::exp( -f.m_climb * tp / f.m_ceiling ) );
    return p;
}

bool dogWakes( double along, float across, float speed )
{
    return speed > DogWakeMin && speed < DogWakeSpeed && std::hypot( along, static_cast<double>( across ) ) < static_cast<double>( DogWakeRange );
}

void dogStep( Dog &d, float dt, double carS, float carX, float speed, bool may )
{
    const float sign = d.m_spot.m_x < 0.0f ? -1.0f : 1.0f;
    d.m_timer += dt;
    switch ( d.m_state )
    {
    case DogStateE::REST:
        if ( !d.m_done && may && dogWakes( d.m_s - carS, d.m_x - carX, speed ) )
        {
            // Up and away: beyond the shoulder, the way the car goes, for three to six seconds.
            const float h = rnd( static_cast<uint64_t>( std::abs( d.m_spot.m_s ) * 8.0 ) + 11, 3 );
            if ( TryOut ) std::printf( "DOG UP at %.0f m, the car at %.1f m, %.0f km/h\n", d.m_s, carS, static_cast<double>( speed ) * 3.6 );
            d.m_state = DogStateE::RUN;
            d.m_timer = 0.0f;
            d.m_runFor = 3.0f + 3.0f * h;
            d.m_speed = 0.0f;
            d.m_stands = true;
            d.m_yaw = sign * 0.12f;
        }
        break;
    case DogStateE::RUN:
    {
        const float top = DogRunSpeed * ( 0.75f + 0.25f * rnd( static_cast<uint64_t>( std::abs( d.m_spot.m_s ) * 8.0 ) + 11, 4 ) );
        d.m_speed = std::min( top, d.m_speed + 12.0f * dt );
        d.m_s += static_cast<double>( d.m_speed * dt );
        // It drifts outwards a little, never inwards.
        if ( std::abs( d.m_x ) < std::abs( d.m_spot.m_x ) + 1.5f ) d.m_x += sign * 0.4f * dt;
        d.m_phase += dt * ( 7.0f + 0.9f * d.m_speed );
        d.m_stride = std::sin( d.m_phase ) * 0.8f * std::min( 1.0f, d.m_speed / 3.0f );
        if ( d.m_timer >= d.m_runFor )
        {
            d.m_state = DogStateE::LOOK;
            d.m_timer = 0.0f;
            d.m_speed = 0.0f;
            d.m_stride = 0.0f;
            d.m_done = true;
        }
        break;
    }
    case DogStateE::LOOK:
        // It stops and looks after the car: turned along the road, then it settles.
        d.m_yaw += ( 0.0f - d.m_yaw ) * std::min( 1.0f, 3.0f * dt );
        if ( d.m_timer > 6.0f )
        {
            d.m_state = DogStateE::REST;
            d.m_timer = 0.0f;
        }
        break;
    }
    // Never inside the shoulder's outer edge, whatever happened.
    if ( std::abs( d.m_x ) < d.m_spot.m_edge ) d.m_x = sign * d.m_spot.m_edge;
}

MeshBuilder dogPart( Color coat, int part )
{
    if ( part == 0 ) return lifeDog( coat, true );
    MeshBuilder m;
    const float y = 0.36f;
    if ( part == 1 )
    {
        // The front, its origin at the front legs: chest, head, muzzle, ears, the two front legs.
        m.box( Vector3{ 0.0f, y, -0.1f }, Vector3{ 0.13f, 0.14f, 0.16f }, coat );
        m.box( Vector3{ 0.0f, y + 0.2f, 0.14f }, Vector3{ 0.09f, 0.09f, 0.11f }, coat );
        m.box( Vector3{ 0.0f, y + 0.17f, 0.27f }, Vector3{ 0.05f, 0.04f, 0.07f }, scaleColor( coat, 0.85f ) );
        for ( float sx : { -0.07f, 0.07f } )
            m.tri( Vector3{ sx, y + 0.3f, 0.12f }, Vector3{ sx * 1.6f, y + 0.2f, 0.1f }, Vector3{ sx * 1.2f, y + 0.22f, 0.18f },
                   scaleColor( coat, 0.6f ) );
    }
    else
    {
        // The rear, its origin at the hind legs: the haunches and the tail.
        m.box( Vector3{ 0.0f, y, 0.08f }, Vector3{ 0.13f, 0.14f, 0.16f }, coat );
        m.tube( Vector3{ 0.0f, y + 0.05f, -0.06f }, Vector3{ 0.0f, y + 0.2f, -0.26f }, 0.025f, 4, coat );
    }
    for ( int side = 0; side < 2; ++side )
    {
        const float  sx = side == 0 ? -0.08f : 0.08f;
        const size_t first = m.vertexCount();
        m.tube( Vector3{ sx, 0.0f, 0.0f }, Vector3{ sx, 0.3f, 0.0f }, 0.03f, 4, scaleColor( coat, 0.85f ) );
        // Diagonal legs swing together (a trot).
        m.tagLimb( first, part == 1 ? side : 1 - side, 0.3f );
    }
    return m;
}

void Critters::reset( uint64_t seed, double startS )
{
    m_flocks.clear();
    m_dogs.clear();
    m_seen.clear();
    m_chunks.clear();
    m_seed = seed;
    m_time = 0.0;
    m_spawned = 0;
    (void)startS;
}

void Critters::add( long index, const std::vector<DogSpot> &spots )
{
    m_chunks.insert( index );
    for ( const DogSpot &spot : spots )
    {
        Dog d;
        d.m_spot = spot;
        d.m_chunk = index;
        d.m_s = spot.m_s;
        d.m_x = spot.m_x;
        d.m_yaw = spot.m_yaw;
        d.m_stands = !spot.m_lying;
        d.m_phase = Tau * rnd( static_cast<uint64_t>( std::abs( spot.m_s ) * 8.0 ), 9 );
        m_dogs.push_back( d );
    }
}

void Critters::sync( const std::deque<Chunk> &chunks )
{
    std::set<long> have;
    for ( const Chunk &c : chunks )
    {
        have.insert( c.m_index );
        if ( !m_chunks.count( c.m_index ) ) add( c.m_index, c.m_dogs );
    }
    for ( auto it = m_chunks.begin(); it != m_chunks.end(); )
    {
        if ( have.count( *it ) )
        {
            ++it;
            continue;
        }
        const long gone = *it;
        std::erase_if( m_dogs, [gone]( const Dog &d ) { return d.m_chunk == gone; } );
        it = m_chunks.erase( it );
    }
}

void Critters::spawn( const Track &track, long cell, const CritterWorld &world )
{
    const uint64_t key = hash64( m_seed * 977 + static_cast<uint64_t>( cell ) * 131 + 17 );
    if ( rnd( key, 1 ) >= 0.4f * ( 1.0f - 0.75f * clampf( world.m_rain, 0.0f, 1.0f ) ) ) return;
    const double s = ( static_cast<double>( cell ) + 0.15 + 0.7 * static_cast<double>( rnd( key, 2 ) ) ) * BirdCell;
    const long   j = static_cast<long>( std::floor( s / SegmentLength ) );
    if ( j < 8 ) return;
    const Segment &seg = track.segment( j );
    if ( ( seg.m_flags & ( SEG_TUNNEL | SEG_BRIDGE | SEG_FORK | SEG_CHECKPOINT | SEG_START | SEG_FINISH ) ) || seg.m_gallery != 0 ||
         seg.m_runway != 0.0f )
        return;
    const BiomeDef &d = biomeDef( track.stageBiome( track.stageAt( s ) ) );
    if ( d.m_underwater || d.m_climate == ClimateE::NONE || !d.m_country ) return;
    const bool      town = d.m_lampSpacing > 0.0f;
    const bool      coast = d.m_terrain.m_waterLeft > 0.5f || d.m_terrain.m_waterRight > 0.5f;
    const BirdKindE kind = town    ? BirdKindE::PIGEON
                           : coast ? BirdKindE::GULL
                                   : ( rnd( key, 3 ) < 0.35f ? BirdKindE::SPARROW : BirdKindE::CROW );
    const BirdLook  look = birdLook( kind );
    const int       count = look.m_least + static_cast<int>( hash64( key + 5 ) % static_cast<uint64_t>( look.m_most - look.m_least + 1 ) );
    int             alive = 0;
    for ( const Flock &f : m_flocks ) alive += static_cast<int>( f.m_birds.size() );
    if ( static_cast<int>( m_flocks.size() ) >= CritterFlocks || alive + count > CritterBirds ) return;

    // Where they sit: the road's outer lane edge, the shoulder or the verge (towns: only the road).
    const float hw = seg.m_halfWidth, rumble = RumbleWidth, shoulder = ShoulderWidth;
    const float zone = rnd( key, 4 );
    float       lo, hi;
    if ( town || zone < 0.25f )
    {
        lo = hw - 1.6f;
        hi = hw - 0.4f;
    }
    else if ( zone < 0.6f )
    {
        lo = hw + rumble + 0.3f;
        hi = hw + rumble + shoulder - 0.3f;
    }
    else
    {
        lo = hw + rumble + shoulder + 0.3f;
        hi = lo + 1.5f;
    }
    const float side = rnd( key, 8 ) < 0.5f ? -1.0f : 1.0f;
    Flock       flock;
    flock.m_cell = cell;
    flock.m_kind = kind;
    flock.m_s = s;
    for ( int i = 0; i < count; ++i )
    {
        const uint64_t bk = hash64( key + 100 + static_cast<uint64_t>( i ) );
        Bird           b;
        b.m_s = s + static_cast<double>( ( rnd( bk, 1 ) - 0.5f ) * 5.0f );
        b.m_x = side * clampf( 0.5f * ( lo + hi ) + ( rnd( bk, 2 ) - 0.5f ) * 1.6f, lo, hi );
        b.m_flight = birdFlight( bk, b.m_x );
        b.m_pos = track.pointAt( b.m_s, b.m_x, 0.0f );
        const TrackFrame f = track.frameAt( b.m_s );
        const float      a = Tau * rnd( bk, 3 );
        b.m_dir = Vector3Normalize( Vector3Add( Vector3Scale( f.m_forward, std::cos( a ) ), Vector3Scale( f.m_right, std::sin( a ) ) ) );
        flock.m_birds.push_back( b );
    }
    if ( TryOut ) std::printf( "BIRDS %d at %.0f m\n", count, s );
    m_flocks.push_back( std::move( flock ) );
    ++m_spawned;
}

void Critters::update( float dt, const Track &track, const PlayerCar &car, const CritterWorld &world )
{
    m_time += static_cast<double>( dt );
    const bool still = world.m_dark > 0.6f || world.m_storm || world.m_sand;
    // New flocks ahead, each stretch of road looked at once.
    if ( !still )
        for ( long cell = static_cast<long>( std::floor( ( car.m_s + 90.0 ) / BirdCell ) );
              cell <= static_cast<long>( std::floor( ( car.m_s + 440.0 ) / BirdCell ) ); ++cell )
            if ( m_seen.insert( cell ).second ) spawn( track, cell, world );
    for ( auto it = m_seen.begin(); it != m_seen.end() && *it < static_cast<long>( std::floor( ( car.m_s - 400.0 ) / BirdCell ) ); )
        it = m_seen.erase( it );

    for ( Flock &f : m_flocks )
    {
        if ( !f.m_flying && birdsTakeOff( f.m_s - car.m_s, car.m_speed ) )
        {
            f.m_flying = true;
            f.m_t = 0.0f;
            if ( TryOut ) std::printf( "BIRDS UP at %.0f m, the car at %.1f m, %.0f km/h\n", f.m_s, car.m_s, static_cast<double>( car.m_speed ) * 3.6 );
        }
        if ( !f.m_flying ) continue;
        f.m_t += dt;
        for ( Bird &b : f.m_birds )
        {
            const BirdPlace p = birdPath( b.m_flight, f.m_t );
            b.m_up = f.m_t > b.m_flight.m_delay;
            if ( !b.m_up ) continue;
            const Vec3d     before = b.m_pos;
            const double    s = b.m_s + p.m_along;
            const float     x = b.m_x + p.m_across;
            b.m_pos = track.pointAt( s, x, p.m_height );
            const Vector3 move = { static_cast<float>( b.m_pos.m_x - before.m_x ), static_cast<float>( b.m_pos.m_y - before.m_y ),
                                   static_cast<float>( b.m_pos.m_z - before.m_z ) };
            if ( Vector3LengthSqr( move ) > 1e-6f ) b.m_dir = Vector3Normalize( move );
            b.m_flap = 0.2f + 0.9f * std::sin( static_cast<float>( m_time ) * 32.0f + b.m_flight.m_phase );
        }
    }
    // Gone: the flocks that have flown a few seconds, those left behind on the ground, and by night those still sitting.
    std::erase_if( m_flocks,
                   [&]( const Flock &f )
                   {
                       return ( f.m_flying && f.m_t > 5.5f ) || ( !f.m_flying && ( f.m_s - car.m_s < -80.0 || still ) );
                   } );

    int running = 0;
    for ( const Dog &d : m_dogs ) running += d.m_state == DogStateE::RUN ? 1 : 0;
    for ( Dog &d : m_dogs )
    {
        const bool was = d.m_state == DogStateE::RUN;
        dogStep( d, dt, car.m_s, car.m_x, car.m_speed, world.m_dogs && running < CritterRunners );
        if ( !was && d.m_state == DogStateE::RUN ) ++running;
    }
}

}   // namespace sunstreak
