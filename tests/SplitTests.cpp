/**
 * @file SplitTests.cpp
 * @brief Tests of two players on a split screen, and that one player's drive stayed exactly as it was.
 * @author Rene Weller
 */
#include "SplitTests.h"

#include "Car.h"
#include "Models.h"
#include "Split.h"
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

/**
 * @brief Two cars far apart on one road: the traffic comes and goes by both.
 * @param[in] check  reports one result
 */
void twoCarTraffic( void ( *check )( bool, const char * ) )
{
    Models models;
    splitModels( models );
    TrackParams p;
    p.m_biome = biomeId( "ROUTE_66" );
    Track road( 5, p );
    road.generateTo( 6000.0 );
    PlayerCar a, b;
    a.reset( carSpec( 0 ), StartLine + 900.0, 0.0f, road );
    b.reset( carSpec( 1 ), StartLine + 100.0, 0.0f, road );
    Traffic traffic;
    traffic.reset( 5, b.m_s );
    traffic.m_density = 1.0f;
    traffic.m_oncoming = 2;
    CarInput idle;
    double   lowest = 1.0e9, highest = -1.0e9;
    bool     between = false, finite = true;
    for ( int k = 0; k < 60 * 20; ++k )
    {
        a.update( idle, road, 1.0f / 60.0f, false );
        b.update( idle, road, 1.0f / 60.0f, false );
        TrafficEvents one, two;
        traffic.update( 1.0f / 60.0f, road, a, models, one, &b, &two );
        for ( const TrafficCar &c : traffic.m_cars )
        {
            lowest = std::min( lowest, c.m_s - b.m_s );
            highest = std::max( highest, c.m_s - a.m_s );
            between = between || ( c.m_s > b.m_s + 200.0 && c.m_s < a.m_s - 200.0 );
            finite = finite && std::isfinite( c.m_s ) && std::isfinite( c.m_x );
        }
    }
    check( finite && lowest > -450.0 && highest < 1750.0, "traffic lives from behind the trailing car to ahead of the leader" );
    check( between || highest > 500.0, "and is there ahead of the leader and between the two" );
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

    check( gapRule( 100.0, true ).m_accel == 0.0f && !gapRule( 100.0, true ).m_setBack, "a small gap pulls nobody" );
    check( gapRule( 400.0, true ).m_accel > 0.0f && gapRule( 700.0, true ).m_accel > gapRule( 400.0, true ).m_accel &&
               gapRule( 1100.0, true ).m_accel == CatchUpAccel,
           "the pull grows with the gap" );
    check( gapRule( 700.0, false ).m_accel == 0.0f, "no pull without CATCH-UP" );
    check( gapRule( 1201.0, true ).m_setBack && gapRule( 1201.0, false ).m_setBack && !gapRule( 1199.0, true ).m_setBack,
           "beyond 1200 m the trailing car is set back" );

    check( seatDevice( 0, 2 ) == SeatDeviceE::PAD_ONE && seatDevice( 1, 2 ) == SeatDeviceE::PAD_TWO, "two pads: one each" );
    check( seatDevice( 0, 1 ) == SeatDeviceE::PAD_ONE && seatDevice( 1, 1 ) == SeatDeviceE::KEYS_ALL,
           "one pad: it is player one's, the keyboard player two's" );
    check( seatDevice( 0, 0 ) == SeatDeviceE::KEYS_ARROWS && seatDevice( 1, 0 ) == SeatDeviceE::KEYS_WASD,
           "no pad: arrows and W A S D" );
    check( padOf( SeatDeviceE::PAD_TWO ) == 1 && padOf( SeatDeviceE::KEYS_ALL ) == -1, "a device's pad" );

    const ViewRect top = seatRect( 0, false, 1280, 801 ), bottom = seatRect( 1, false, 1280, 801 );
    const ViewRect left = seatRect( 0, true, 1281, 800 ), right = seatRect( 1, true, 1281, 800 );
    check( top.m_h == bottom.m_h && top.m_y + top.m_h <= bottom.m_y && bottom.m_y + bottom.m_h == 801 &&
               left.m_w == right.m_w && left.m_x + left.m_w <= right.m_x && right.m_x + right.m_w == 1281,
           "both halves are the same size and do not overlap" );
    twoCarTraffic( check );
}
