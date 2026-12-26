/**
 * @file SplitTests.cpp
 * @brief Tests of two players on a split screen, and that one player's drive stayed exactly as it was.
 * @author Rene Weller
 */
#include "SplitTests.h"

#include "Car.h"
#include "Models.h"
#include "Track.h"
#include "Data.h"
#include "Traffic.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace
{

using namespace sunstreak;

/** @brief A running FNV-1a hash over values' bytes. */
struct Hash
{
    uint64_t m_h = 1469598103934665603ull;   ///< the hash so far

    /**
     * @brief Takes a value in.
     * @param[in] v  the value
     */
    template <typename T> void add( const T &v )
    {
        unsigned char b[sizeof( T )];
        std::memcpy( b, &v, sizeof( T ) );
        for ( unsigned char c : b ) m_h = ( m_h ^ c ) * 1099511628211ull;
    }
};

/**
 * @brief The models the traffic of these tests needs, sizes only: the data shapes (only the services drive), an everyday
 *        car and a lorry.
 * @param[out] models  them
 */
void splitModels( Models &models )
{
    const size_t shapes = dataShapes().size();
    models.m_traffic.resize( shapes + 2 );
    models.m_traffic[shapes + 1].m_truck = true;
    models.m_policeModel.assign( shapes, -1 );
    for ( size_t i = 0; i < shapes; ++i )
    {
        models.m_traffic[i].m_animal = PropKindE::LANDMARK;   // never drives
        models.m_traffic[i].m_length = 5.2f;
        models.m_traffic[i].m_width = 2.0f;
    }
}

/**
 * @brief Sixty simulated seconds of one player's drive with traffic both ways, as the game steps it.
 * @return the hash of the car's and every vehicle's state along the way
 */
uint64_t onePlayerDrive()
{
    Models models;
    splitModels( models );
    TrackParams p;
    p.m_biome = biomeId( "BLACK_FOREST" );
    Track road( 3, p );
    road.generateTo( 3000.0 );
    PlayerCar car;
    car.reset( carSpec( 0 ), StartLine + 100.0, 0.0f, road );
    Traffic traffic;
    traffic.reset( 3, car.m_s );
    traffic.m_density = 1.0f;
    traffic.m_oncoming = 2;
    Hash h;
    const float dt = 1.0f / 120.0f;
    for ( int k = 0; k < 120 * 60; ++k )
    {
        road.generateTo( car.m_s + 3000.0 );
        const Segment &seg = road.segment( static_cast<long>( car.m_s / SegmentLength ) );
        CarInput       in;
        in.m_throttle = 1.0f;
        in.m_steer = std::fmax( -1.0f, std::fmin( 1.0f, ( seg.m_halfWidth * 0.4f - car.m_x ) * 0.3f - car.m_vx * 0.05f ) );
        car.update( in, road, dt, false );
        TrafficEvents ev;
        traffic.update( dt, road, car, models, ev );
        if ( k % 12 != 0 ) continue;
        h.add( car.m_s );
        h.add( car.m_x );
        h.add( car.m_y );
        h.add( car.m_speed );
        h.add( ev.m_overtakes );
        h.add( ev.m_hit );
        for ( const TrafficCar &c : traffic.m_cars )
        {
            h.add( c.m_s );
            h.add( c.m_x );
            h.add( c.m_speed );
            h.add( c.m_model );
        }
    }
    return h.m_h;
}

}   // namespace

void splitTests( void ( *check )( bool, const char * ) )
{
    const uint64_t drive = onePlayerDrive();
    std::printf( "      one player's minute: %016llx\n", static_cast<unsigned long long>( drive ) );
#ifdef _MSC_VER
    // The value of the game before there were two players (1.6.0), with this compiler.
    check( drive == 0x400a54426bb6a986ull, "one player's car and traffic drive exactly as before two players" );
#endif
}
