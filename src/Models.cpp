/**
 * @file Models.cpp
 * @brief The procedural models.
 * @author Rene Weller
 */
#include "Models.h"
#include "Sled.h"
#include "PisteFleet.h"
#include "StartLog.h"
#include "Animals.h"
#include "Where.h"
#include "PlateDraw.h"
#include "Crash.h"

#include "Vehicles.h"

#include "ScriptNames.h"

#include "Data.h"
#include "Drives.h"
#include "Everyday.h"
#include "Riders.h"

#include "MathUtil.h"
#include "Rng.h"
#include "Spectacle.h"
#include "Train.h"
#include "Trees.h"
#include "VectorFont.h"

#include <unordered_set>
#include <atomic>
#include <chrono>
#include <cctype>
#include <cstdlib>
#include <ctime>
#include <functional>
#include <initializer_list>
#include <string>
#include <thread>
#include <utility>

namespace sunstreak
{

namespace
{

/**
 * @brief Shorthand for an opaque colour.
 * @param[in] r  red
 * @param[in] g  green
 * @param[in] b  blue
 * @return the colour
 */
constexpr Color rgb( int r, int g, int b )
{
    return Color{ static_cast<unsigned char>( r ), static_cast<unsigned char>( g ), static_cast<unsigned char>( b ),
                  255 };
}

constexpr Mat   Glow{ 1.0f, 0.0f };      ///< fully self-lit
constexpr float CreatureScale = 1.35f;   ///< what swims round the undersea tunnels, larger than life
constexpr Mat   Paint{ 0.0f, 0.55f };    ///< car paint
constexpr Mat   Glass{ 0.0f, 0.95f };    ///< windows
constexpr Mat   Chrome{ 0.0f, 0.75f };   ///< rims, rails

/** @brief The cars' specifications, then the motorcycles'. */
const CarSpec CarSpecs[DriveCount + 1] = {
    { "ARROW GT", 80.5f, 1.0f, 1.0f, 4.5f, 1.88f, 8, 900.0f, 7800.0f, 1.0f, 0.86f, false, TwoE::SCOOTER, "V8" },
    { "SPARROW", 72.0f, 1.16f, 1.12f, 3.9f, 1.72f, 4, 1000.0f, 8600.0f, 1.35f, 0.92f, false, TwoE::SCOOTER, "INLINE 4" },
    { "VORTEX", 88.0f, 0.92f, 0.93f, 4.8f, 2.0f, 12, 1100.0f, 9200.0f, 1.15f, 0.82f, false, TwoE::SCOOTER, "V12" },
    { "KESTREL", 76.0f, 1.12f, 1.05f, 4.1f, 1.82f, 4, 950.0f, 8200.0f, 1.25f, 1.2f, false, TwoE::SCOOTER, "TURBO 4  RALLY" },
    { "WREN 125", 60.0f, 0.88f, 1.1f, 1.98f, 0.76f, 1, 1500.0f, 10500.0f, 1.3f, 0.9f, true, TwoE::LIGHT, "SINGLE  125" },
    { "SHRIKE", 77.0f, 1.24f, 1.08f, 2.1f, 0.8f, 3, 1200.0f, 10000.0f, 1.2f, 0.84f, true, TwoE::NAKED, "TWIN  NAKED" },
    { "RAVEN", 66.0f, 1.02f, 0.88f, 2.45f, 0.92f, 2, 800.0f, 5400.0f, 0.75f, 0.76f, true, TwoE::CHOPPER, "V-TWIN  CRUISER" },
    { "MAGPIE", 67.0f, 1.1f, 0.92f, 2.25f, 0.86f, 2, 850.0f, 5600.0f, 0.85f, 0.74f, true, TwoE::BOBBER, "V-TWIN  BOBBER" },
    { "VULTURE", 64.0f, 1.04f, 0.84f, 2.75f, 0.9f, 2, 750.0f, 5200.0f, 0.7f, 0.72f, true, TwoE::LONGFORK, "V-TWIN  CHOPPER" },
    { "CONDOR", 65.0f, 0.98f, 0.9f, 2.55f, 0.98f, 2, 780.0f, 5300.0f, 0.65f, 0.8f, true, TwoE::BAGGER, "BIG V-TWIN  BAGGER" },
    { "SANDPIPER", 65.0f, 1.14f, 0.98f, 2.16f, 0.82f, 1, 1400.0f, 9500.0f, 1.1f, 1.32f, true, TwoE::ENDURO, "SINGLE  ENDURO" },
    { "WAGTAIL", 68.0f, 1.26f, 1.14f, 2.1f, 0.82f, 1, 1400.0f, 9800.0f, 1.2f, 0.98f, true, TwoE::SUPERMOTO, "SINGLE  SUPERMOTO" },
    { "ALBATROSS", 74.0f, 1.12f, 1.0f, 2.24f, 0.96f, 3, 1000.0f, 8200.0f, 0.95f, 1.16f, true, TwoE::ADVENTURE, "TWIN  TOURING ENDURO" },
    { "NEEDLETAIL", 91.0f, 1.32f, 1.12f, 2.06f, 0.74f, 4, 1300.0f, 13500.0f, 1.45f, 0.72f, true, TwoE::SPORT, "INLINE 4  SUPERSPORT" },
    // (SledIndex: not in the garage.)
    { "SNOWMOBILE", 62.0f, 1.18f, 0.95f, 3.1f, 1.2f, 2, 1700.0f, 8600.0f, 1.5f, 1.0f, true, TwoE::ADVENTURE, "TWO STROKE TWIN",
      1.0f, 1.0f, true },
};

/** @brief The paints' names in the garage. */
const char *PaintNames[PaintCount] = { "RACING RED",    "ICE WHITE",      "SUN YELLOW",    "DEEP BLUE",
                                       "CHAMPION GOLD", "MIDNIGHT BLACK", "LIME GREEN",    "SUNSET ORANGE",
                                       "MIAMI PINK",    "GULF BLUE",      "BRITISH GREEN", "SILVER ARROW",
                                       "PEARL PURPLE",  "GLOBETROTTER" };
/** @brief Their colours. */
const Color PaintColors[PaintCount] = { rgb( 196, 18, 24 ),   rgb( 232, 234, 240 ), rgb( 240, 186, 16 ),
                                        rgb( 22, 56, 168 ),   rgb( 214, 168, 52 ),  rgb( 22, 22, 26 ),
                                        rgb( 120, 210, 40 ),  rgb( 240, 110, 20 ),  rgb( 236, 80, 160 ),
                                        rgb( 120, 180, 220 ), rgb( 20, 76, 46 ),    rgb( 178, 182, 190 ),
                                        rgb( 110, 60, 160 ),  rgb( 20, 130, 150 ) };

/** @brief The rims' names. */
const char *RimNames[RimCount] = { "SILVER", "BLACK", "WHITE", "GOLD", "BRONZE", "RED", "GUNMETAL" };
/** @brief Their colours. */
const Color RimColors[RimCount] = { rgb( 170, 172, 178 ), rgb( 26, 26, 28 ),  rgb( 232, 232, 234 ), rgb( 214, 170, 60 ),
                                    rgb( 150, 100, 52 ),  rgb( 190, 30, 30 ), rgb( 76, 80, 88 ) };

/** @brief The decals' names. */
const char *DecalNames[DecalCount] = {
    "NONE", "TWIN STRIPES", "SIDE STRIPE", "ROUNDEL", "TWO TONE", "CHEQUERS", "GLOBE"
};

/**
 * @brief A thick line on a board's face (signs).
 * @param[out] mb     where the triangles go
 * @param[in]  a      start (x, y)
 * @param[in]  b      end (x, y)
 * @param[in]  z      the face's depth
 * @param[in]  width  line width
 * @param[in]  col    its colour
 * @param[in]  mat    its material
 */
void boardLine( MeshBuilder &mb, Vector2 a, Vector2 b, float z, float width, Color col, Mat mat )
{
    const Vector2 d = Vector2Normalize( Vector2Subtract( b, a ) );
    const Vector2 n = { -d.y * width * 0.5f, d.x * width * 0.5f };
    mb.quad( Vector3{ a.x + n.x, a.y + n.y, z }, Vector3{ b.x + n.x, b.y + n.y, z }, Vector3{ b.x - n.x, b.y - n.y, z },
             Vector3{ a.x - n.x, a.y - n.y, z }, col, mat );
}

/**
 * @brief Windows on one face of a block.
 * @param[out] mb       where the triangles go
 * @param[in]  origin   the face's lower left corner
 * @param[in]  across   unit vector along the face
 * @param[in]  out      the face's outward normal
 * @param[in]  width    face width
 * @param[in]  height   face height
 * @param[in]  seed     which windows are lit
 * @param[in]  litRate  0..1 lit share
 */
void windows( MeshBuilder &mb, Vector3 origin, Vector3 across, Vector3 out, float width, float height, uint64_t seed,
              float litRate )
{
    const int     cols = std::max( 1, static_cast<int>( width / 3.0f ) );
    const int     rows = std::max( 1, static_cast<int>( ( height - 2.0f ) / 3.4f ) );
    const float   stepX = width / static_cast<float>( cols );
    const Vector3 lift = Vector3Scale( out, 0.06f );
    for ( int r = 0; r < rows; ++r )
    {
        for ( int c = 0; c < cols; ++c )
        {
            const bool  lit = hashFloat( seed, static_cast<uint64_t>( r * 97 + c ) ) < litRate;
            const float x0 = stepX * ( static_cast<float>( c ) + 0.25f );
            const float x1 = stepX * ( static_cast<float>( c ) + 0.75f );
            const float y0 = 2.0f + static_cast<float>( r ) * 3.4f;
            const float y1 = y0 + 1.7f;
            auto        p = [&]( float x, float y )
            {
                return Vector3Add( Vector3Add( origin, lift ),
                                   Vector3Add( Vector3Scale( across, x ), Vector3{ 0, y, 0 } ) );
            };
            const Color col =
                lit ? ( hashFloat( seed + 5, static_cast<uint64_t>( r * 31 + c ) ) < 0.3f ? rgb( 170, 220, 255 )
                                                                                          : rgb( 255, 214, 150 ) )
                    : rgb( 30, 38, 54 );
            mb.pane( p( x0, y0 ), p( x1, y0 ), p( x1, y1 ), p( x0, y1 ), col, lit,
                     static_cast<int>( hash64( seed * 131 + static_cast<uint64_t>( r * 97 + c ) ) & 63 ) );
        }
    }
}

/**
 * @brief A block with windows on all four sides.
 * @param[out] mb      where the triangles go
 * @param[in]  hx      half width (x)
 * @param[in]  hz      half depth (z)
 * @param[in]  h       height
 * @param[in]  wall    wall colour
 * @param[in]  seed    window seed
 * @param[in]  litRate lit share
 */
void block( MeshBuilder &mb, float hx, float hz, float h, Color wall, uint64_t seed, float litRate )
{
    mb.box( Vector3{ 0, h * 0.5f, 0 }, Vector3{ hx, h * 0.5f, hz }, wall );
    windows( mb, Vector3{ -hx, 0, -hz }, Vector3{ 1, 0, 0 }, Vector3{ 0, 0, -1 }, hx * 2, h, seed, litRate );
    windows( mb, Vector3{ hx, 0, hz }, Vector3{ -1, 0, 0 }, Vector3{ 0, 0, 1 }, hx * 2, h, seed + 1, litRate );
    windows( mb, Vector3{ hx, 0, -hz }, Vector3{ 0, 0, 1 }, Vector3{ 1, 0, 0 }, hz * 2, h, seed + 2, litRate );
    windows( mb, Vector3{ -hx, 0, hz }, Vector3{ 0, 0, -1 }, Vector3{ -1, 0, 0 }, hz * 2, h, seed + 3, litRate );
}

/**
 * @brief Runs jobs on as many threads as the machine has (at most eight), this one among them: the geometry of the
 *        vehicles at the start. Uploading stays with the caller.
 * @param[in] count  how many jobs
 * @param[in] job    called once for each of 0..count-1, in any order: it writes only its own results
 * @param[in] most   the most threads to use
 */
void inParallel( size_t count, const std::function<void( size_t )> &job, size_t most = 8 )
{
    std::atomic<size_t> next{ 0 };
    auto                run = [&]
    {
        for ( size_t i = next++; i < count; i = next++ ) job( i );
    };
    const size_t             threads = std::clamp<size_t>( std::thread::hardware_concurrency(), 1, most );
    std::vector<std::thread> helpers;
    for ( size_t k = 1; k < threads && k < count; ++k ) helpers.emplace_back( run );
    run();
    for ( std::thread &t : helpers ) t.join();
}

/**
 * @brief Where a parked body's surface lies at the height of its plates.
 * @param[in] mb  the body, facing +z
 * @return z of its rear and of its front there
 */
Vector2 plateEnds( const MeshBuilder &mb )
{
    const std::vector<float> &v = mb.positions();
    float                     found[2] = { 0.0f, 0.0f };
    for ( int end = 0; end < 2; ++end )
    {
        const float way = end == 0 ? -1.0f : 1.0f, y = end == 0 ? 0.52f : 0.44f;
        for ( float x : { -0.12f, 0.12f } )
        {
            const Ray ray{ { x, y, way * 30.0f }, { 0.0f, 0.0f, -way } };
            float     nearest = 30.0f;
            for ( size_t t = 0; t + 8 < v.size(); t += 9 )
            {
                const RayCollision hit =
                    GetRayCollisionTriangle( ray, { v[t], v[t + 1], v[t + 2] }, { v[t + 3], v[t + 4], v[t + 5] },
                                             { v[t + 6], v[t + 7], v[t + 8] } );
                if ( hit.hit ) nearest = std::min( nearest, hit.distance );
            }
            if ( 30.0f - nearest > std::abs( found[end] ) ) found[end] = way * ( 30.0f - nearest );
        }
    }
    return Vector2{ found[0], found[1] };
}

}   // namespace

PlateKindE plateKindOf( const std::string &name )
{
    std::string n = name;
    for ( char &c : n ) c = static_cast<char>( std::toupper( static_cast<unsigned char>( c ) ) );
    auto has = [&]( const char *word ) { return n.find( word ) != std::string::npos; };
    if ( has( "KEI " ) || has( "KEI_" ) ) return PlateKindE::KEI;
    if ( ( has( "BUS" ) && !has( "BUSH" ) ) || has( "COACH" ) || has( "JEEPNEY" ) || has( "MARSHRUTKA" ) ||
         has( "DOUBLE-DECKER" ) )
        return PlateKindE::BUS;
    if ( has( "TAXI" ) || has( " CAB" ) || has( "_CAB" ) || has( "TUK" ) || has( "RICKSHAW" ) ) return PlateKindE::TAXI;
    return PlateKindE::CAR;
}

const CarSpec &carSpec( int index )
{
    return CarSpecs[std::clamp( index, 0, SledIndex )];
}

const char *paintName( int index )
{
    return PaintNames[std::clamp( index, 0, PaintCount - 1 )];
}

Color paintColor( int index )
{
    return PaintColors[std::clamp( index, 0, PaintCount - 1 )];
}

const char *rimName( int index )
{
    return RimNames[std::clamp( index, 0, RimCount - 1 )];
}

const char *decalName( int index )
{
    return DecalNames[std::clamp( index, 0, DecalCount - 1 )];
}

void Models::buildLivery( const Livery &livery )
{
    if ( ( m_livery.vaoId || m_bike.m_on ) && livery == m_liveryOf ) return;
    for ( Mesh *m : { &m_livery, &m_liveryFar, &m_liveryBody, &m_liveryWheel, &m_bike.m_frame, &m_bike.m_front,
                      &m_bike.m_wheel[0], &m_bike.m_wheel[1], &m_bike.m_rider, &m_bike.m_pillion, &m_bike.m_greeting,
                      &m_bike.m_belt[0], &m_bike.m_belt[1], &m_bike.m_belt[2], &m_bike.m_belt[3] } )
    {
        if ( m->vaoId ) UnloadMesh( *m );
        *m = Mesh{};
    }
    m_bike.m_on = false;
    m_bike.m_sled = false;
    const CarSpec &spec = carSpec( livery.m_car );
    if ( spec.m_sled )
    {
        SledParts parts;
        buildSledParts( parts, livery.m_paint, CarDetailE::PLAYER );
        m_bike.m_frame = parts.m_body.upload();
        m_bike.m_front = parts.m_bars.upload();
        m_bike.m_rider = parts.m_rider.upload();
        for ( int i = 0; i < 2; ++i )
        {
            m_bike.m_wheel[i] = parts.m_ski[i].upload();
            m_bike.m_axle[i] = parts.m_skiAt[i];
        }
        for ( int i = 0; i < SledBeltFrames; ++i ) m_bike.m_belt[i] = parts.m_belt[i].upload();
        m_bike.m_steerAt = parts.m_barsAt;
        m_bike.m_rake = parts.m_rake;
        m_bike.m_eyes = parts.m_eyes;
        m_bike.m_on = true;
        m_bike.m_sled = true;
        m_liveryOf = livery;
        return;
    }
    if ( spec.m_bike )
    {
        // A motorcycle in its moving pieces: the decal colour is the rider's leathers, the rims colour its wheels.
        RideParts parts, greeting;
        Ride      ride = playerRide( spec.m_two, PaintColors[std::clamp( livery.m_paint, 0, PaintCount - 1 )],
                                     PaintColors[std::clamp( livery.m_decalColor, 0, PaintCount - 1 )] );
        ride.m_club = livery.m_patch;
        buildRideParts( parts, ride, CarDetailE::PLAYER );
        ride.m_greets = true;
        buildRideParts( greeting, ride, CarDetailE::PLAYER );
        m_bike.m_greeting = greeting.m_rider.upload();
        const Color rims = RimColors[std::clamp( livery.m_rims, 0, RimCount - 1 )];
        for ( MeshBuilder &wheel : parts.m_wheel )
            wheel.repaint( 0, [rims]( Color c )
                           { return c.r > 34 || c.g > 34 || c.b > 36 ? Color{ rims.r, rims.g, rims.b, c.a } : c; } );
        m_bike.m_frame = parts.m_frame.upload();
        m_bike.m_front = parts.m_front.upload();
        m_bike.m_rider = parts.m_rider.upload();
        m_bike.m_pillion = parts.m_pillion.upload();
        for ( int i = 0; i < 2; ++i )
        {
            m_bike.m_wheel[i] = parts.m_wheel[i].upload();
            m_bike.m_axle[i] = parts.m_axle[i];
        }
        m_bike.m_steerAt = parts.m_steerAt;
        m_bike.m_rake = parts.m_rake;
        m_bike.m_eyes = parts.m_eyes;
        m_bike.m_on = true;
        m_liveryOf = livery;
        return;
    }
    Dress dress;
    dress.m_rims = RimColors[std::clamp( livery.m_rims, 0, RimCount - 1 )];
    dress.m_decal = std::clamp( livery.m_decal, 0, DecalCount - 1 );
    dress.m_decalColor = PaintColors[std::clamp( livery.m_decalColor, 0, PaintCount - 1 )];
    MeshBuilder    mb, far;
    const CarShape shape = playerShape( std::clamp( livery.m_car, 0, CarCount - 1 ) );
    const Color    paint = PaintColors[std::clamp( livery.m_paint, 0, PaintCount - 1 )];
    buildCar( mb, shape, paint, CarDetailE::PLAYER, dress );
    m_livery = mb.upload();
    buildCar( far, shape, paint, CarDetailE::FAR, dress );
    m_liveryFar = far.upload();
    m_liveryOf = livery;
    // The same without its wheels, and one wheel to turn and steer apart.
    MeshBuilder body, wheel;
    buildCar( body, shape, paint, CarDetailE::PLAYER, dress, false );
    buildWheel( wheel, shape.m_wheelR, dress.m_rims, 3, 0.27f, shape.m_spokes );
    m_liveryBody = body.upload();
    m_liveryWheel = wheel.upload();
    const float x = shape.m_body[shape.m_body.size() / 2].m_hw - 0.155f;
    m_liveryWheelAt[0] = Vector3{ x, shape.m_wheelR, shape.m_wheelFront };
    m_liveryWheelAt[1] = Vector3{ x, shape.m_wheelR, shape.m_wheelRear };
}

void Models::swapDress( PlayerMeshes &other )
{
    using std::swap;
    swap( m_livery, other.m_livery );
    swap( m_liveryFar, other.m_liveryFar );
    swap( m_liveryBody, other.m_liveryBody );
    swap( m_liveryWheel, other.m_liveryWheel );
    swap( m_liveryWheelAt, other.m_wheelAt );
    swap( m_liveryOf, other.m_of );
    swap( m_bike, other.m_bike );
    swap( m_playerPlate, other.m_plate );
    swap( m_playerPlateOf, other.m_plateOf );
}

void Models::unloadDress( PlayerMeshes &dress )
{
    for ( Mesh *m : { &dress.m_livery, &dress.m_liveryFar, &dress.m_liveryBody, &dress.m_liveryWheel, &dress.m_bike.m_frame,
                      &dress.m_bike.m_front, &dress.m_bike.m_wheel[0], &dress.m_bike.m_wheel[1], &dress.m_bike.m_rider,
                      &dress.m_bike.m_pillion, &dress.m_bike.m_greeting, &dress.m_bike.m_belt[0], &dress.m_bike.m_belt[1],
                      &dress.m_bike.m_belt[2], &dress.m_bike.m_belt[3], &dress.m_plate } )
    {
        if ( m->vaoId ) UnloadMesh( *m );
        *m = Mesh{};
    }
    dress.m_bike.m_on = false;
    dress.m_plateOf.clear();
}

const Mesh &Models::ghostBike( int car, int paint )
{
    const int of = car * PaintCount + std::clamp( paint, 0, PaintCount - 1 );
    if ( of != m_ghostBikeOf )
    {
        if ( m_ghostBike.vaoId ) UnloadMesh( m_ghostBike );
        Ride ride = playerRide( carSpec( car ).m_two, paintColor( paint ), Color{ 40, 42, 48, 255 } );
        ride.m_pillion = false;
        MeshBuilder mb;
        if ( carSpec( car ).m_sled )
            buildSled( mb, paint, true, CarDetailE::NEAR );
        else
            buildRide( mb, ride, CarDetailE::NEAR, true );
        m_ghostBike = mb.upload();
        m_ghostBikeOf = of;
    }
    return m_ghostBike;
}

const Mesh &Models::rivalBike( int car, int paint )
{
    const int of = car * PaintCount + std::clamp( paint, 0, PaintCount - 1 );
    auto      at = m_rivalBikes.find( of );
    if ( at == m_rivalBikes.end() )
    {
        Ride ride = playerRide( carSpec( car ).m_two, paintColor( paint ), Color{ 40, 42, 48, 255 } );
        ride.m_pillion = false;
        MeshBuilder mb;
        buildRide( mb, ride, CarDetailE::NEAR, true );
        at = m_rivalBikes.emplace( of, mb.upload() ).first;
    }
    return at->second;
}

void Models::buildPlayerPlate( const std::string &country, const std::string &text )
{
    const std::string key = country + "|" + text + "|" + std::to_string( dataGeneration() );
    if ( key == m_playerPlateOf && ( m_playerPlate.vaoId || text.empty() || country.empty() ) ) return;
    if ( m_playerPlate.vaoId ) UnloadMesh( m_playerPlate );
    m_playerPlate = Mesh{};
    m_playerPlateOf = key;
    const int index = country.empty() ? -1 : countryIndex( country.c_str() );
    if ( text.empty() || index < 0 ) return;
    const std::time_t now = std::time( nullptr );
    const std::tm    *date = std::localtime( &now );
    MeshBuilder       m;
    buildPlate( m, playerPlate( countryInfo( country.c_str() ).m_name, text, date ? 1900 + date->tm_year : 2026 ), true );
    m_playerPlate = m.upload();
}

const MeshBuilder &Models::prop( PropKindE kind, uint64_t variant ) const
{
    static const MeshBuilder none;
    const auto              &v = m_props[static_cast<size_t>( kind )];
    if ( v.empty() ) return none;
    const size_t i = static_cast<size_t>( variant % v.size() );
    const size_t shape = lazyShape( kind, i );
    return shape != NotLazy ? m_shapeCache.get( shape ).m_near : v[i];
}

const MeshBuilder &Models::propFar( PropKindE kind, uint64_t variant ) const
{
    static const MeshBuilder none;
    const auto              &v = m_propsFar[static_cast<size_t>( kind )];
    if ( v.empty() ) return none;
    const size_t i = static_cast<size_t>( variant % v.size() );
    const size_t shape = lazyShape( kind, i );
    return shape != NotLazy ? m_shapeCache.get( shape ).m_far : v[i];
}

const MeshBuilder &Models::propRound( PropKindE kind, uint64_t variant ) const
{
    const auto &v = m_propsRound[static_cast<size_t>( kind )];
    return v.empty() ? prop( kind, variant ) : v[static_cast<size_t>( variant % v.size() )];
}

void Models::buildRoundProps()
{
    for ( size_t k = 0; k < m_props.size(); ++k )
    {
        m_propsRound[k].clear();
        for ( size_t v = 0; v < m_props[k].size(); ++v )
        {
            MeshBuilder m;
            if ( !roundTree( static_cast<PropKindE>( k ), static_cast<int>( v ), m ) ) break;
            // The older model measures how far from the road it stands: the round one reaches little further.
            auto reach = []( const MeshBuilder &mesh )
            {
                Vector3 lo{}, hi{};
                mesh.bounds( lo, hi );
                return std::max( { -lo.x, hi.x, -lo.z, hi.z } );
            };
            const float limit = reach( m_props[k][v] ) * 1.08f + 0.3f, wide = reach( m );
            if ( wide > limit ) m.narrow( limit / wide );
            m.snowsOver();
            m_props[k][v].snowsOver();
            m_propsRound[k].push_back( std::move( m ) );
            // Further out the older model stands: rounded off too, which costs no triangle, and its leaves are leaves.
            const auto kind = static_cast<PropKindE>( k );
            const bool warm = kind == PropKindE::CHERRY || kind == PropKindE::AUTUMN_TREE;
            const bool leafy = kind != PropKindE::CACTUS && kind != PropKindE::AGAVE && kind != PropKindE::PRICKLY_PEAR &&
                               kind != PropKindE::DEAD_TREE && kind != PropKindE::LUPIN && kind != PropKindE::REEDS &&
                               kind != PropKindE::GRASS_TUFT && kind != PropKindE::BAMBOO;
            m_props[k][v].smoothNormals( 0, 75.0f );
            if ( leafy )
            {
                m_props[k][v].leavesByColour( warm );
                if ( v < m_propsFar[k].size() ) m_propsFar[k][v].leavesByColour( warm );
            }
            // And the far copy takes the close one's height, width and colour.
            if ( v < m_propsFar[k].size() )
            {
                m_propsFar[k][v].snowsOver();
                m_propsFar[k][v].likenTo( m_propsRound[k].back() );
            }
        }
    }
}

void Models::buildPropModels()
{
    m_propsBuilt = true;
    buildProps();
    startMark( "  compiled props" );
    buildFarProps();
    startMark( "  far props" );
    buildRoundProps();
    // The models are kept for as long as the game runs: without the room their lists grew beyond their triangles.
    for ( size_t k = 0; k < m_props.size(); ++k )
    {
        for ( auto *list : { &m_props[k], &m_propsFar[k], &m_propsRound[k] } )
            for ( MeshBuilder &m : *list ) m.shrink();
        for ( auto &variant : m_parts[k] )
            for ( PartModel &p : variant ) p.m_mesh.shrink();
    }
}

const std::vector<PartModel> &Models::parts( PropKindE kind, uint64_t variant ) const
{
    static const std::vector<PartModel> none;
    const auto                         &v = m_parts[static_cast<size_t>( kind )];
    const size_t                        i = variantIndex( kind, variant );
    return i < v.size() ? v[i] : none;
}

int Models::shapeVariant( const std::string &name ) const
{
    // The data shapes are the last of the landmarks' models, in their order.
    const std::vector<DataShape> &all = dataShapes();
    const size_t                  n = m_props[static_cast<size_t>( PropKindE::LANDMARK )].size();
    for ( size_t i = 0; i < all.size() && n >= all.size(); ++i )
        if ( all[i].m_name == name ) return static_cast<int>( n - all.size() + i );
    return -1;
}

size_t Models::variantIndex( PropKindE kind, uint64_t variant ) const
{
    const size_t n = m_props[static_cast<size_t>( kind )].size();
    return n ? static_cast<size_t>( variant % n ) : 0;
}

const PartModel *Models::part( PropKindE kind, size_t index, size_t part ) const
{
    const auto &v = m_parts[static_cast<size_t>( kind )];
    return index < v.size() && part < v[index].size() ? &v[index][part] : nullptr;
}

MeshBuilder &Models::addPart( PropKindE kind, MoveE move, Vector3 pivot, Vector3 axis, float amount, float period,
                              bool wind )
{
    const size_t k = static_cast<size_t>( kind );
    m_parts[k].resize( m_props[k].size() );
    PartModel p;
    p.m_move = move;
    p.m_pivot = pivot;
    p.m_axis = Vector3Normalize( axis );
    p.m_amount = move == MoveE::TURN ? amount * Tau / 60.0f : amount * Tau / 360.0f;
    p.m_period = std::max( 0.2f, period );
    p.m_wind = wind;
    m_parts[k].back().push_back( std::move( p ) );
    return m_parts[k].back().back().m_mesh;
}

void Models::unloadParts()
{
    for ( auto &kind : m_parts )
        for ( auto &variant : kind )
            for ( PartModel &p : variant )
            {
                if ( p.m_gpu.vaoId ) UnloadMesh( p.m_gpu );
                p.m_gpu = Mesh{};
            }
}

void Models::uploadParts()
{
    unloadParts();
    if ( !IsWindowReady() ) return;   // the tests build the props without a window
    for ( auto &kind : m_parts )
        for ( auto &variant : kind )
            for ( PartModel &p : variant ) p.m_gpu = p.m_mesh.upload();
}

float partAngle( const PartModel &part, float time, float phase )
{
    if ( part.m_move == MoveE::TURN ) return phase * Tau + time * part.m_amount;
    const float x = Tau * ( time / part.m_period + phase );
    if ( part.m_move == MoveE::NOD ) return part.m_amount * std::sin( x );
    // A swing is pushed now and then: its height comes and goes slowly.
    return part.m_amount * std::sin( x ) * ( 0.8f + 0.2f * std::sin( x * 0.19f + phase * 17.0f ) );
}

Matrix partMatrix( const PartModel &part, float angle )
{
    const Matrix about = MatrixMultiply( MatrixTranslate( -part.m_pivot.x, -part.m_pivot.y, -part.m_pivot.z ),
                                         MatrixRotate( part.m_axis, angle ) );
    return MatrixMultiply( about, MatrixTranslate( part.m_pivot.x, part.m_pivot.y, part.m_pivot.z ) );
}

namespace
{

/**
 * @brief A prop as seen from afar.
 * @param[in] m      it up close
 * @param[in] parts  its moving parts (nullptr: none)
 * @param[in] shape  its data shape (nullptr: a compiled prop)
 * @return the far model
 */
MeshBuilder farModel( const MeshBuilder &m, const std::vector<PartModel> *parts, const DataShape *shape )
{
    // From afar the moving parts stand at rest, baked in.
    MeshBuilder whole;
    const bool  moving = parts && !parts->empty();
    if ( moving )
    {
        whole = m;
        for ( const PartModel &p : *parts ) whole.append( p.m_mesh, Vector3{ 0, 0, 0 }, 0.0f, 1.0f );
    }
    const MeshBuilder &all = moving ? whole : m;
    const Vector3      ea = all.extent();
    const float        size = std::max( { ea.x, ea.y, ea.z } );
    // Litter, tufts and posts vanish from afar; the rest loses what is smaller than a fortieth of it.
    // A vehicle of the data has its own far model: thinned out, a car body would be full of holes.
    if ( shape && vehicleShape( *shape ) )
    {
        MeshBuilder far;
        buildDataShape( far, *shape );
        return far;
    }
    return size < 1.5f ? MeshBuilder{} : all.simplified( std::clamp( size * 0.025f, 0.3f, 2.0f ) );
}

}   // namespace

void ShapeCache::reset( size_t size )
{
    for ( size_t i = 0; i < m_size; ++i ) delete m_slots[i].load();
    freeRetired( m_retired.size() );
    m_size = size;
    m_slots = std::make_unique<std::atomic<const ShapeMeshes *>[]>( size );
}

void ShapeCache::nextStage()
{
    const uint32_t now = m_stage.load( std::memory_order_relaxed ) + 1;
    m_stage.store( now, std::memory_order_relaxed );
    for ( size_t i = 0; i < m_size; ++i )
    {
        const ShapeMeshes *s = m_slots[i].load( std::memory_order_acquire );
        if ( !s || s->m_used.load( std::memory_order_relaxed ) + 2 >= now ) continue;
        // The worker may have it in its hands: out of the slot now, freed later.
        if ( const ShapeMeshes *out = m_slots[i].exchange( nullptr, std::memory_order_acq_rel ) ) m_retired.push_back( out );
    }
}

void ShapeCache::freeRetired( size_t most )
{
    for ( ; most > 0 && !m_retired.empty(); --most )
    {
        delete m_retired.back();
        m_retired.pop_back();
    }
    if ( m_retired.empty() ) m_retired.shrink_to_fit();
}

const ShapeMeshes &ShapeCache::get( size_t i ) const
{
    const uint32_t stage = m_stage.load( std::memory_order_relaxed );
    if ( const ShapeMeshes *had = m_slots[i].load( std::memory_order_acquire ) )
    {
        if ( had->m_used.load( std::memory_order_relaxed ) != stage ) had->m_used.store( stage, std::memory_order_relaxed );
        return *had;
    }
    // Built outside any lock, so that neither thread waits for the other; if both built it, the second is thrown away.
    const DataShape       &shape = dataShapes()[i];
    auto                   made = std::make_unique<ShapeMeshes>();
    std::vector<PartModel> none;
    const int              errors = buildDataShape( made->m_near, shape, &none );
    if ( errors ) TraceLog( LOG_WARNING, "SUNSTREAK: landmark %s: %d broken lines", shape.m_name.c_str(), errors );
    const Vector3 e = made->m_near.extent();
    made->m_footprint = 2.0f * std::max( e.x, e.z );
    made->m_far = farModel( made->m_near, nullptr, &shape );
    made->m_near.shrink();
    made->m_far.shrink();
    made->m_used.store( stage, std::memory_order_relaxed );
    const ShapeMeshes *first = nullptr;
    if ( m_slots[i].compare_exchange_strong( first, made.get(), std::memory_order_acq_rel, std::memory_order_acquire ) )
        return *made.release();
    return *first;
}

size_t ShapeCache::built( size_t &bytes ) const
{
    size_t n = 0;
    bytes = 0;
    for ( size_t i = 0; i < m_size; ++i )
        if ( const ShapeMeshes *s = m_slots[i].load( std::memory_order_acquire ) )
        {
            ++n;
            bytes += s->m_near.bytes() + s->m_far.bytes();
        }
    return n;
}

size_t Models::lazyShape( PropKindE kind, size_t index ) const
{
    if ( kind != PropKindE::LANDMARK ) return NotLazy;
    const size_t shape = index - static_cast<size_t>( compiledLandmarks() );   // wraps below the data's: too large then
    return shape < m_lazy.size() && m_lazy[shape] ? shape : NotLazy;
}

void Models::buildFarProps()
{
    struct Job
    {
        size_t m_kind, m_variant;   ///< whose far model
    };
    std::vector<Job> jobs;
    for ( size_t k = 0; k < m_props.size(); ++k )
    {
        m_propsFar[k].clear();
        m_propsFar[k].resize( m_props[k].size() );
        m_footprint[k] = 0.0f;
        for ( size_t v = 0; v < m_props[k].size(); ++v )
        {
            const auto kind = static_cast<PropKindE>( k );
            if ( lazyShape( kind, v ) != NotLazy ) continue;   // empty: the cache holds it once it is asked for
            const MeshBuilder &m = m_props[k][v];
            const Vector3      e = m.extent();
            m_footprint[k] = std::max( m_footprint[k], 2.0f * std::max( e.x, e.z ) );
            if ( kind == PropKindE::LANDMARK )
            {
                m_landmarkFootprint.resize( m_props[k].size() );
                m_landmarkFootprint[v] = 2.0f * std::max( e.x, e.z );
            }
            jobs.push_back( { k, v } );
        }
    }
    const std::vector<DataShape> &shapes = dataShapes();
    inParallel( jobs.size(),
                [&]( size_t i )
                {
                    const auto [k, v] = jobs[i];
                    const long shape = static_cast<long>( v ) - static_cast<long>( m_props[k].size() ) +
                                       static_cast<long>( shapes.size() );
                    m_propsFar[k][v] = farModel( m_props[k][v], v < m_parts[k].size() ? &m_parts[k][v] : nullptr,
                                                 static_cast<PropKindE>( k ) == PropKindE::LANDMARK && shape >= 0
                                                     ? &shapes[static_cast<size_t>( shape )]
                                                     : nullptr );
                } );
}

void Models::buildProps()
{
    auto add = [&]( PropKindE kind, float radius ) -> MeshBuilder &
    {
        m_radius[static_cast<size_t>( kind )] = radius;
        auto &v = m_props[static_cast<size_t>( kind )];
        v.emplace_back();
        return v.back();
    };

    for ( int v = 0; v < 3; ++v )
    {   // Pines, a little different each.
        MeshBuilder &m = add( PropKindE::PINE, 0.6f );
        m.cylinder( Vector3{ 0, 0, 0 }, 0.26f, 0.2f, 1.6f, 6, rgb( 92, 62, 40 ) );
        const Color g[3] = { rgb( 30 + v * 6, 86 + v * 6, 42 ), rgb( 36 + v * 6, 98 + v * 4, 48 ),
                             rgb( 44, 110, 54 + v * 4 ) };
        const float k = 1.0f + 0.12f * static_cast<float>( v );
        m.cylinder( Vector3{ 0, 1.0f, 0 }, 2.2f, 0.0f, 3.3f * k, 7, g[0], {}, 0.3f * v );
        m.cylinder( Vector3{ 0, 2.6f * k, 0 }, 1.7f, 0.0f, 2.9f * k, 7, g[1], {}, 0.9f );
        m.cylinder( Vector3{ 0, 4.1f * k, 0 }, 1.1f, 0.0f, 2.5f * k, 7, g[2], {}, 1.7f );
    }
    for ( int v = 0; v < 2; ++v )
    {
        MeshBuilder &m = add( PropKindE::SNOW_PINE, 0.6f );
        m.cylinder( Vector3{ 0, 0, 0 }, 0.26f, 0.2f, 1.6f, 6, rgb( 80, 60, 46 ) );
        const float k = 1.0f + 0.15f * static_cast<float>( v );
        const float base[3] = { 1.0f, 2.6f * k, 4.1f * k };
        const float rad[3] = { 2.2f, 1.7f, 1.1f };
        const float hgt[3] = { 3.3f * k, 2.9f * k, 2.5f * k };
        for ( int i = 0; i < 3; ++i )
        {
            m.cylinder( Vector3{ 0, base[i], 0 }, rad[i], 0.0f, hgt[i], 7, rgb( 34, 76, 56 ), {}, 0.5f * i );
            m.cylinder( Vector3{ 0, base[i] + hgt[i] * 0.42f, 0 }, rad[i] * 0.62f, 0.0f, hgt[i] * 0.58f + 0.05f, 7,
                        rgb( 236, 242, 250 ), {}, 0.5f * i );
        }
    }
    for ( int v = 0; v < 3; ++v )
    {
        MeshBuilder &m = add( PropKindE::OAK, 0.7f );
        m.tube( Vector3{ 0, 0, 0 }, Vector3{ 0.1f * v, 2.4f, 0 }, 0.3f, 6, rgb( 96, 70, 48 ) );
        const Color leaf = v == 2 ? rgb( 120, 150, 50 ) : rgb( 64 + v * 10, 128, 48 );
        m.blob( Vector3{ 0.1f * v, 3.8f, 0 }, Vector3{ 2.5f, 2.1f, 2.4f }, leaf, 11 + v, 0.4f );
        m.blob( Vector3{ 0.9f, 4.5f, 0.5f }, Vector3{ 1.5f, 1.3f, 1.5f }, scaleColor( leaf, 1.12f ), 21 + v, 0.4f );
    }
    for ( int v = 0; v < 2; ++v )
    {
        MeshBuilder &m = add( PropKindE::BUSH, 0.0f );
        m.blob( Vector3{ 0, 0.5f, 0 }, Vector3{ 1.1f, 0.75f, 1.0f }, v ? rgb( 74, 112, 46 ) : rgb( 58, 100, 44 ),
                31 + v, 0.5f );
    }
    for ( int v = 0; v < 3; ++v )
    {
        MeshBuilder &m = add( PropKindE::ROCK, 0.8f );
        m.blob( Vector3{ 0, 0.25f, 0 }, Vector3{ 0.95f, 0.65f, 0.8f }, rgb( 132 + v * 8, 124 + v * 4, 116 ), 41 + v,
                0.7f );
    }
    for ( int v = 0; v < 2; ++v )
    {
        MeshBuilder &m = add( PropKindE::BOULDER, 2.0f );
        m.blob( Vector3{ 0, 0.9f, 0 }, Vector3{ 2.3f, 1.7f, 2.0f }, rgb( 128, 118, 108 ), 51 + v, 0.55f );
        m.blob( Vector3{ 1.4f, 0.6f, 1.0f }, Vector3{ 1.2f, 0.9f, 1.1f }, rgb( 140, 130, 118 ), 61 + v, 0.6f );
    }
    for ( int v = 0; v < 2; ++v )
    {
        MeshBuilder &m = add( PropKindE::CACTUS, 0.5f );
        const Color  g = rgb( 68, 116 + v * 10, 60 );
        m.cylinder( Vector3{ 0, 0, 0 }, 0.36f, 0.32f, 4.0f + v * 0.8f, 8, g );
        m.cylinder( Vector3{ 0, 4.0f + v * 0.8f, 0 }, 0.32f, 0.0f, 0.35f, 8, g );
        m.tube( Vector3{ 0.3f, 1.8f, 0 }, Vector3{ 1.05f, 1.8f, 0 }, 0.22f, 6, g );
        m.cylinder( Vector3{ 1.05f, 1.6f, 0 }, 0.24f, 0.2f, 1.6f, 6, g );
        m.tube( Vector3{ -0.3f, 2.5f, 0 }, Vector3{ -0.95f, 2.5f, 0 }, 0.2f, 6, g );
        m.cylinder( Vector3{ -0.95f, 2.3f, 0 }, 0.22f, 0.18f, 1.3f, 6, g );
    }
    for ( int v = 0; v < 2; ++v )
    {
        MeshBuilder &m = add( PropKindE::MESA, 0.0f );
        const float  k = 1.0f + 0.25f * v;
        m.taperedBox( Vector3{ 0, -2, 0 }, Vector2{ 16 * k, 11 }, Vector3{ 0, 12, 0 }, Vector2{ 12 * k, 9 },
                      rgb( 168, 86, 58 ) );
        m.taperedBox( Vector3{ 0.5f, 12, 0 }, Vector2{ 11.5f * k, 8.5f }, Vector3{ 1, 21, 0 }, Vector2{ 10 * k, 7.5f },
                      rgb( 196, 112, 72 ) );
        m.taperedBox( Vector3{ 1, 21, 0 }, Vector2{ 10 * k, 7.5f }, Vector3{ 1, 24, 0 }, Vector2{ 9.4f * k, 7 },
                      rgb( 150, 76, 52 ) );
    }
    for ( int v = 0; v < 3; ++v )
    {
        MeshBuilder &m = add( PropKindE::PALM, 0.4f );
        const float  lean = 0.5f + 0.3f * v;
        Vector3      prev = { 0, 0, 0 };
        for ( int i = 1; i <= 6; ++i )
        {
            const float   u = static_cast<float>( i ) / 6.0f;
            const Vector3 p = { lean * u * u * 1.6f, 7.0f * u, 0 };
            m.tube( prev, p, 0.24f - 0.06f * u, 6, i % 2 ? rgb( 128, 96, 62 ) : rgb( 112, 84, 56 ) );
            prev = p;
        }
        for ( int i = 0; i < 7; ++i )
        {
            const float   a = Tau * ( static_cast<float>( i ) + 0.3f * v ) / 7.0f;
            const Vector3 dir = { std::cos( a ), 0, std::sin( a ) };
            const Vector3 side = { -dir.z * 0.45f, 0, dir.x * 0.45f };
            const Vector3 mid = Vector3Add( prev, Vector3Add( Vector3Scale( dir, 1.7f ), Vector3{ 0, 0.45f, 0 } ) );
            const Vector3 tip = Vector3Add( prev, Vector3Add( Vector3Scale( dir, 3.4f ), Vector3{ 0, -1.3f, 0 } ) );
            const Color   leaf = i % 2 ? rgb( 58, 132, 56 ) : rgb( 74, 150, 62 );
            m.quad( prev, Vector3Add( mid, side ), tip, Vector3Subtract( mid, side ), leaf );
        }
    }
    for ( int v = 0; v < 2; ++v )
    {
        MeshBuilder &m = add( PropKindE::DEAD_TREE, 0.4f );
        const Color  bark = rgb( 66, 60, 56 );
        m.tube( Vector3{ 0, 0, 0 }, Vector3{ 0.2f, 4.6f, 0.1f }, 0.24f, 6, bark );
        Rng r( 900 + v );
        for ( int i = 0; i < 5; ++i )
        {
            const float   y = r.range( 1.8f, 4.2f );
            const float   a = r.range( 0.0f, Tau );
            const Vector3 from = { 0.1f, y, 0.05f };
            const Vector3 to = { std::cos( a ) * r.range( 1.2f, 2.4f ), y + r.range( 0.6f, 1.6f ),
                                 std::sin( a ) * 1.6f };
            m.tube( from, to, 0.09f, 4, bark );
        }
    }
    for ( int v = 0; v < 2; ++v )
    {
        MeshBuilder &m = add( PropKindE::REEDS, 0.0f );
        Rng          r( 1000 + v );
        for ( int i = 0; i < 9; ++i )
        {
            const float   a = r.range( 0.0f, Tau );
            const Vector3 base = { std::cos( a ) * r.range( 0.0f, 0.7f ), 0, std::sin( a ) * r.range( 0.0f, 0.7f ) };
            const Vector3 tip = { base.x + r.range( -0.4f, 0.4f ), r.range( 1.1f, 1.9f ),
                                  base.z + r.range( -0.4f, 0.4f ) };
            const Vector3 w = { 0.07f, 0, 0.05f };
            m.tri( Vector3Subtract( base, w ), Vector3Add( base, w ), tip,
                   i % 3 ? rgb( 128, 136, 72 ) : rgb( 150, 140, 90 ) );
        }
    }
    for ( int v = 0; v < 4; ++v )
    {   // City blocks: four heights and colours.
        MeshBuilder &m = add( PropKindE::BUILDING, 7.0f );
        const float  h = 12.0f + 7.0f * v;
        const Color  wall[4] = { rgb( 60, 62, 76 ), rgb( 76, 70, 70 ), rgb( 50, 56, 70 ), rgb( 70, 74, 86 ) };
        block( m, 7.0f, 6.5f, h, wall[v], 200 + v, 0.42f );
        m.box( Vector3{ 0, h + 0.4f, 0 }, Vector3{ 5.0f, 0.4f, 4.5f }, scaleColor( wall[v], 0.8f ) );
    }
    for ( int v = 0; v < 3; ++v )
    {
        MeshBuilder &m = add( PropKindE::TOWER, 9.0f );
        const float  h = 45.0f + 20.0f * v;
        block( m, 9.0f, 9.0f, h, rgb( 44 + v * 8, 50, 66 ), 300 + v, 0.33f );
        m.tube( Vector3{ 0, h, 0 }, Vector3{ 0, h + 10.0f, 0 }, 0.25f, 4, rgb( 90, 90, 100 ) );
        m.box( Vector3{ 0, h + 10.2f, 0 }, Vector3{ 0.4f, 0.4f, 0.4f }, rgb( 255, 30, 30 ), Glow );
    }
    for ( int v = 0; v < 3; ++v )
    {
        MeshBuilder &m = add( PropKindE::BILLBOARD, 0.5f );
        const Color  face[3] = { rgb( 255, 40, 180 ), rgb( 40, 210, 255 ), rgb( 255, 150, 30 ) };
        for ( float x : { -3.0f, 3.0f } )
            m.tube( Vector3{ x, 0, 0 }, Vector3{ x, 6.2f, 0 }, 0.18f, 5, rgb( 70, 70, 80 ) );
        m.box( Vector3{ 0, 7.6f, 0 }, Vector3{ 4.2f, 1.7f, 0.2f }, rgb( 30, 30, 36 ) );
        m.quad( Vector3{ -3.9f, 6.2f, -0.22f }, Vector3{ 3.9f, 6.2f, -0.22f }, Vector3{ 3.9f, 9.0f, -0.22f },
                Vector3{ -3.9f, 9.0f, -0.22f }, scaleColor( face[v], 0.45f ), Mat{ 0.6f, 0.0f } );
        for ( int i = 0; i < 3; ++i )
            boardLine( m, Vector2{ -3.2f, 6.8f + 0.8f * i }, Vector2{ 1.4f + 0.6f * i, 6.8f + 0.8f * i }, -0.24f, 0.35f,
                       face[v], Glow );
    }
    {
        MeshBuilder &m = add( PropKindE::POLE, 0.3f );
        m.cylinder( Vector3{ 0, 0, 0 }, 0.16f, 0.13f, 9.0f, 6, rgb( 96, 74, 56 ) );
        m.box( Vector3{ 0, 8.4f, 0 }, Vector3{ 1.3f, 0.08f, 0.09f }, rgb( 96, 74, 56 ) );
        for ( float x : { -1.1f, -0.4f, 0.4f, 1.1f } )
            m.cylinder( Vector3{ x, 8.48f, 0 }, 0.06f, 0.04f, 0.22f, 5, rgb( 120, 160, 140 ) );
    }
    {
        MeshBuilder &m = add( PropKindE::FENCE, 0.0f );
        const Color  wood = rgb( 214, 204, 184 );
        m.box( Vector3{ 0, 0.55f, -2.5f }, Vector3{ 0.07f, 0.55f, 0.07f }, wood );
        m.box( Vector3{ 0, 0.5f, 0 }, Vector3{ 0.04f, 0.06f, 2.5f }, wood );
        m.box( Vector3{ 0, 0.92f, 0 }, Vector3{ 0.04f, 0.06f, 2.5f }, wood );
    }
    {
        MeshBuilder &m = add( PropKindE::HAYBALE, 0.0f );
        m.tube( Vector3{ -0.65f, 0.72f, 0 }, Vector3{ 0.65f, 0.72f, 0 }, 0.72f, 9, rgb( 214, 184, 96 ), Mat{}, true );
    }
    for ( int v = 0; v < 3; ++v )
    {
        MeshBuilder &m = add( PropKindE::HOUSE, 5.0f );
        const Color  wall[3] = { rgb( 236, 230, 214 ), rgb( 226, 210, 180 ), rgb( 200, 214, 226 ) };
        const Color  roof[3] = { rgb( 156, 58, 46 ), rgb( 80, 80, 92 ), rgb( 120, 70, 50 ) };
        m.box( Vector3{ 0, 2.2f, 0 }, Vector3{ 4.0f, 2.2f, 5.0f }, wall[v] );
        const Vector3 e0 = { -4.4f, 4.4f, -5.3f }, e1 = { 4.4f, 4.4f, -5.3f }, e2 = { 4.4f, 4.4f, 5.3f },
                      e3 = { -4.4f, 4.4f, 5.3f };
        const Vector3 r0 = { 0, 7.0f, -5.3f }, r1 = { 0, 7.0f, 5.3f };
        m.quad( e0, r0, r1, e3, roof[v] );
        m.quad( e1, e2, r1, r0, roof[v] );
        m.tri( Vector3{ -4.0f, 4.4f, -5.0f }, Vector3{ 4.0f, 4.4f, -5.0f }, Vector3{ 0, 6.8f, -5.0f }, wall[v] );
        m.tri( Vector3{ -4.0f, 4.4f, 5.0f }, Vector3{ 4.0f, 4.4f, 5.0f }, Vector3{ 0, 6.8f, 5.0f }, wall[v] );
        windows( m, Vector3{ -4.0f, -0.4f, -5.0f }, Vector3{ 1, 0, 0 }, Vector3{ 0, 0, -1 }, 8.0f, 4.4f, 400 + v,
                 0.5f );
        windows( m, Vector3{ 4.0f, -0.4f, -5.0f }, Vector3{ 0, 0, 1 }, Vector3{ 1, 0, 0 }, 10.0f, 4.4f, 410 + v, 0.5f );
        windows( m, Vector3{ -4.0f, -0.4f, 5.0f }, Vector3{ 0, 0, -1 }, Vector3{ -1, 0, 0 }, 10.0f, 4.4f, 420 + v,
                 0.5f );
    }
    {
        MeshBuilder &m = add( PropKindE::WINDMILL, 0.0f );
        const Color  white = rgb( 236, 238, 242 );
        m.cylinder( Vector3{ 0, 0, 0 }, 1.3f, 0.6f, 42.0f, 8, white );
        m.box( Vector3{ 0, 42.6f, 0.5f }, Vector3{ 0.9f, 0.9f, 2.2f }, white );
        // Its blades turn: they are a part of their own round the hub (TurbineHub), turning with the wind.
        MeshBuilder &blades = addPart( PropKindE::WINDMILL, MoveE::TURN, TurbineHub, Vector3{ 0, 0, 1 }, 6.0f, 0.0f, true );
        for ( int i = 0; i < 3; ++i )
        {
            const float   a = Tau * static_cast<float>( i ) / 3.0f + 0.4f;
            const Vector3 dir = { std::cos( a ), std::sin( a ), 0 };
            const Vector3 side = { -dir.y * 0.7f, dir.x * 0.7f, 0 };
            blades.tri( Vector3Add( TurbineHub, side ), Vector3Subtract( TurbineHub, side ),
                        Vector3Add( TurbineHub, Vector3Scale( dir, 19.0f ) ), white );
        }
    }
    for ( int v = 0; v < 2; ++v )
    {
        MeshBuilder &m = add( PropKindE::NEON_PILLAR, 0.6f );
        const Color  glow = v ? rgb( 255, 50, 200 ) : rgb( 40, 220, 255 );
        m.box( Vector3{ 0, 5.0f, 0 }, Vector3{ 0.45f, 5.0f, 0.45f }, rgb( 26, 16, 44 ) );
        for ( float x : { -0.47f, 0.47f } )
            for ( float z : { -0.47f, 0.47f } )
                m.box( Vector3{ x, 5.0f, z }, Vector3{ 0.06f, 5.0f, 0.06f }, glow, Glow );
        m.box( Vector3{ 0, 10.2f, 0 }, Vector3{ 0.6f, 0.2f, 0.6f }, glow, Glow );
    }
    {
        MeshBuilder  &m = add( PropKindE::PYRAMID, 0.0f );
        const Vector3 c[4] = { { -15, 0, -15 }, { 15, 0, -15 }, { 15, 0, 15 }, { -15, 0, 15 } };
        const Vector3 top = { 0, 22, 0 };
        for ( int i = 0; i < 4; ++i )
        {
            m.tri( c[i], c[( i + 1 ) % 4], top, rgb( 30, 10, 54 ) );
            m.tube( c[i], top, 0.25f, 4, rgb( 255, 60, 200 ), Glow );
            m.tube( c[i], c[( i + 1 ) % 4], 0.25f, 4, rgb( 40, 220, 255 ), Glow );
        }
    }
    for ( int v = 0; v < 2; ++v )
    {
        MeshBuilder &m = add( PropKindE::SNOWBANK, 0.0f );
        m.blob( Vector3{ 0, 0.15f, 0 }, Vector3{ 1.6f, 0.65f, 2.6f }, rgb( 240, 244, 250 ), 70 + v, 0.35f );
    }

    // A slanted pointed prism (crystals, ice): a tube with a tip.
    auto prism = []( MeshBuilder &m, Vector3 base, Vector3 dir, float len, float radius, int sides, float tip,
                     Color col, Mat mat )
    {
        dir = Vector3Normalize( dir );
        const Vector3 top = Vector3Add( base, Vector3Scale( dir, len ) );
        m.tube( base, top, radius, sides, col, mat, false );
        const Vector3 ref = std::abs( dir.y ) < 0.9f ? Vector3{ 0, 1, 0 } : Vector3{ 1, 0, 0 };
        const Vector3 u = Vector3Normalize( Vector3CrossProduct( dir, ref ) );
        const Vector3 v = Vector3CrossProduct( dir, u );
        const Vector3 apex = Vector3Add( top, Vector3Scale( dir, tip ) );
        for ( int i = 0; i < sides; ++i )
        {
            const float a0 = Tau * static_cast<float>( i ) / static_cast<float>( sides );
            const float a1 = Tau * static_cast<float>( i + 1 ) / static_cast<float>( sides );
            auto        ring = [&]( float a )
            {
                return Vector3Add( top, Vector3Add( Vector3Scale( u, std::cos( a ) * radius ),
                                                    Vector3Scale( v, std::sin( a ) * radius ) ) );
            };
            m.tri( ring( a0 ), ring( a1 ), apex, scaleColor( col, 1.1f ), mat );
        }
    };
    // A pitched roof over a box of half size hx, hz whose walls end at height y.
    auto roof = []( MeshBuilder &m, float hx, float hz, float y, float ridge, Color col )
    {
        const Vector3 e0 = { -hx - 0.4f, y, -hz - 0.3f }, e1 = { hx + 0.4f, y, -hz - 0.3f },
                      e2 = { hx + 0.4f, y, hz + 0.3f }, e3 = { -hx - 0.4f, y, hz + 0.3f };
        const Vector3 r0 = { 0, y + ridge, -hz - 0.3f }, r1 = { 0, y + ridge, hz + 0.3f };
        m.quad( e0, r0, r1, e3, col );
        m.quad( e1, e2, r1, r0, col );
    };
    auto gables = []( MeshBuilder &m, float hx, float hz, float y, float ridge, Color col )
    {
        m.tri( Vector3{ -hx, y, -hz }, Vector3{ hx, y, -hz }, Vector3{ 0, y + ridge - 0.2f, -hz }, col );
        m.tri( Vector3{ -hx, y, hz }, Vector3{ hx, y, hz }, Vector3{ 0, y + ridge - 0.2f, hz }, col );
    };

    for ( int v = 0; v < 3; ++v )
    {   // Autumn trees: orange, red, yellow.
        MeshBuilder &m = add( PropKindE::AUTUMN_TREE, 0.7f );
        const Color  leaf[3] = { rgb( 224, 120, 30 ), rgb( 200, 52, 30 ), rgb( 236, 190, 50 ) };
        m.tube( Vector3{ 0, 0, 0 }, Vector3{ 0.1f * v, 2.4f, 0 }, 0.28f, 6, rgb( 86, 62, 44 ) );
        m.blob( Vector3{ 0.1f * v, 3.9f, 0 }, Vector3{ 2.4f, 2.0f, 2.3f }, leaf[v], 111 + v, 0.45f );
        m.blob( Vector3{ -0.8f, 4.6f, 0.4f }, Vector3{ 1.5f, 1.3f, 1.4f }, scaleColor( leaf[v], 1.1f ), 121 + v,
                0.45f );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Birches.
        MeshBuilder &m = add( PropKindE::BIRCH, 0.4f );
        m.tube( Vector3{ 0, 0, 0 }, Vector3{ 0.15f * v, 5.2f, 0 }, 0.17f, 6, rgb( 228, 226, 216 ) );
        for ( int i = 0; i < 4; ++i )
            m.box( Vector3{ 0.03f * v * i, 0.8f + 1.1f * i, 0.17f }, Vector3{ 0.08f, 0.04f, 0.02f },
                   rgb( 30, 30, 30 ) );
        m.blob( Vector3{ 0.15f * v, 5.6f, 0 }, Vector3{ 1.4f, 2.4f, 1.3f },
                v ? rgb( 210, 190, 60 ) : rgb( 150, 182, 64 ), 131 + v, 0.4f );
    }
    for ( int v = 0; v < 3; ++v )
    {   // Cherry trees in blossom.
        MeshBuilder &m = add( PropKindE::CHERRY, 0.6f );
        const Color  bark = rgb( 80, 52, 42 );
        m.tube( Vector3{ 0, 0, 0 }, Vector3{ 0.3f, 2.0f, 0 }, 0.28f, 6, bark );
        m.tube( Vector3{ 0.3f, 2.0f, 0 }, Vector3{ -1.2f, 3.2f, 0.3f }, 0.14f, 5, bark );
        m.tube( Vector3{ 0.3f, 2.0f, 0 }, Vector3{ 1.5f, 3.0f, -0.4f }, 0.14f, 5, bark );
        const Color pink[3] = { rgb( 250, 182, 210 ), rgb( 240, 160, 200 ), rgb( 255, 204, 226 ) };
        m.blob( Vector3{ -1.2f, 3.6f, 0.3f }, Vector3{ 1.8f, 1.3f, 1.7f }, pink[v], 141 + v, 0.5f );
        m.blob( Vector3{ 1.4f, 3.5f, -0.3f }, Vector3{ 1.7f, 1.2f, 1.6f }, pink[( v + 1 ) % 3], 151 + v, 0.5f );
        m.blob( Vector3{ 0.2f, 4.3f, 0 }, Vector3{ 1.6f, 1.2f, 1.6f }, pink[( v + 2 ) % 3], 161 + v, 0.5f );
    }
    {   // Torii: a red shrine gate.
        MeshBuilder &m = add( PropKindE::TORII, 0.4f );
        const Color  red = rgb( 214, 44, 30 );
        for ( float x : { -2.4f, 2.4f } ) m.cylinder( Vector3{ x, 0, 0 }, 0.3f, 0.26f, 5.2f, 8, red );
        m.box( Vector3{ 0, 5.45f, 0 }, Vector3{ 3.5f, 0.24f, 0.38f }, rgb( 30, 28, 30 ) );
        m.box( Vector3{ 0, 5.1f, 0 }, Vector3{ 3.2f, 0.16f, 0.3f }, red );
        m.box( Vector3{ 0, 4.3f, 0 }, Vector3{ 2.9f, 0.16f, 0.2f }, red );
        m.box( Vector3{ 0, 4.7f, 0 }, Vector3{ 0.16f, 0.3f, 0.18f }, red );
    }
    {   // Stone lantern with a warm light.
        MeshBuilder &m = add( PropKindE::LANTERN, 0.3f );
        const Color  stone = rgb( 150, 150, 144 );
        m.box( Vector3{ 0, 0.15f, 0 }, Vector3{ 0.4f, 0.15f, 0.4f }, stone );
        m.cylinder( Vector3{ 0, 0.3f, 0 }, 0.15f, 0.15f, 0.8f, 6, stone );
        m.box( Vector3{ 0, 1.3f, 0 }, Vector3{ 0.32f, 0.22f, 0.32f }, rgb( 255, 214, 140 ), Mat{ 0.9f, 0.0f } );
        m.taperedBox( Vector3{ 0, 1.52f, 0 }, Vector2{ 0.55f, 0.55f }, Vector3{ 0, 1.85f, 0 }, Vector2{ 0.1f, 0.1f },
                      stone );
    }
    {   // Pagoda: four tiers.
        MeshBuilder &m = add( PropKindE::PAGODA, 0.0f );
        float        y = 0.0f;
        for ( int i = 0; i < 4; ++i )
        {
            const float w = 4.0f - 0.7f * static_cast<float>( i );
            m.box( Vector3{ 0, y + 1.4f, 0 }, Vector3{ w, 1.4f, w }, rgb( 160, 52, 40 ) );
            m.taperedBox( Vector3{ 0, y + 2.8f, 0 }, Vector2{ w + 1.6f, w + 1.6f }, Vector3{ 0, y + 3.6f, 0 },
                          Vector2{ w * 0.6f, w * 0.6f }, rgb( 56, 66, 64 ) );
            y += 3.6f;
        }
        m.cylinder( Vector3{ 0, y, 0 }, 0.25f, 0.05f, 4.0f, 6, rgb( 190, 160, 60 ) );
    }
    for ( int v = 0; v < 3; ++v )
    {   // Rainforest giants with buttress roots.
        MeshBuilder &m = add( PropKindE::JUNGLE_TREE, 1.0f );
        const float  h = 12.0f + 3.0f * v;
        m.tube( Vector3{ 0, 0, 0 }, Vector3{ 0.2f * v, h, 0 }, 0.45f, 7, rgb( 132, 112, 82 ) );
        for ( int i = 0; i < 3; ++i )
        {
            const float a = Tau * static_cast<float>( i ) / 3.0f + 0.4f * v;
            m.tri( Vector3{ 0, 2.2f, 0 }, Vector3{ std::cos( a ) * 1.6f, 0, std::sin( a ) * 1.6f }, Vector3{ 0, 0, 0 },
                   rgb( 120, 100, 72 ) );
        }
        m.blob( Vector3{ 0.2f * v, h, 0 }, Vector3{ 5.5f, 2.2f, 5.2f }, rgb( 40 + v * 8, 100, 36 ), 171 + v, 0.5f );
        m.blob( Vector3{ 1.5f, h + 1.2f, 1.0f }, Vector3{ 3.0f, 1.6f, 3.0f }, rgb( 56, 120, 44 ), 181 + v, 0.5f );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Ferns.
        MeshBuilder &m = add( PropKindE::FERN, 0.0f );
        for ( int i = 0; i < 8; ++i )
        {
            const float   a = Tau * ( static_cast<float>( i ) + 0.5f * v ) / 8.0f;
            const Vector3 d = { std::cos( a ), 0, std::sin( a ) };
            const Vector3 s = { -d.z * 0.16f, 0, d.x * 0.16f };
            const Vector3 mid = Vector3Add( Vector3Scale( d, 0.8f ), Vector3{ 0, 0.9f, 0 } );
            const Vector3 tip = Vector3Add( Vector3Scale( d, 1.7f ), Vector3{ 0, 0.3f, 0 } );
            m.quad( Vector3{ 0, 0.1f, 0 }, Vector3Add( mid, s ), tip, Vector3Subtract( mid, s ),
                    i % 2 ? rgb( 56, 128, 46 ) : rgb( 76, 146, 56 ) );
        }
    }
    for ( int v = 0; v < 2; ++v )
    {   // Acacias: flat tops.
        MeshBuilder &m = add( PropKindE::ACACIA, 0.5f );
        const Color  bark = rgb( 70, 56, 44 );
        m.tube( Vector3{ 0, 0, 0 }, Vector3{ 0.3f, 3.4f, 0 }, 0.25f, 6, bark );
        m.tube( Vector3{ 0.3f, 3.0f, 0 }, Vector3{ -1.8f, 4.3f, 0.5f }, 0.13f, 5, bark );
        m.tube( Vector3{ 0.3f, 3.2f, 0 }, Vector3{ 2.0f, 4.4f, -0.4f }, 0.13f, 5, bark );
        m.blob( Vector3{ 0.2f, 4.6f, 0 }, Vector3{ 4.6f, 0.75f, 4.0f }, rgb( 100 + 10 * v, 118, 48 ), 191 + v, 0.35f );
        m.blob( Vector3{ -1.6f, 4.9f, 0.6f }, Vector3{ 2.4f, 0.6f, 2.2f }, rgb( 110, 126, 54 ), 201 + v, 0.35f );
    }
    {   // Termite mound.
        MeshBuilder &m = add( PropKindE::TERMITE_MOUND, 0.7f );
        const Color  clay = rgb( 172, 112, 62 );
        m.cylinder( Vector3{ 0, 0, 0 }, 0.95f, 0.25f, 2.8f, 7, clay );
        m.cylinder( Vector3{ 0.6f, 0, 0.3f }, 0.45f, 0.1f, 1.6f, 6, scaleColor( clay, 0.9f ) );
        m.cylinder( Vector3{ -0.5f, 0, -0.4f }, 0.4f, 0.08f, 1.3f, 6, scaleColor( clay, 1.08f ) );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Dry grass.
        MeshBuilder &m = add( PropKindE::GRASS_TUFT, 0.0f );
        Rng          r( 1100 + v );
        for ( int i = 0; i < 9; ++i )
        {   // Slim blades from a tight foot.
            const float   a = r.range( 0.0f, Tau );
            const Vector3 base = { std::cos( a ) * r.range( 0.0f, 0.16f ), 0, std::sin( a ) * r.range( 0.0f, 0.16f ) };
            const Vector3 tip = { base.x * 2.4f + r.range( -0.12f, 0.12f ), r.range( 0.25f, 0.6f ),
                                  base.z * 2.4f + r.range( -0.12f, 0.12f ) };
            m.tri( Vector3Subtract( base, Vector3{ 0.03f, 0, 0.02f } ), Vector3Add( base, Vector3{ 0.03f, 0, 0.02f } ),
                   tip, i % 2 ? rgb( 210, 190, 116 ) : rgb( 182, 164, 98 ) );
        }
    }
    for ( int v = 0; v < 2; ++v )
    {   // Lava rocks: black with glowing cracks.
        MeshBuilder &m = add( PropKindE::LAVA_ROCK, 0.9f );
        m.blob( Vector3{ 0, 0.4f, 0 }, Vector3{ 1.2f, 0.9f, 1.0f }, rgb( 40, 36, 38 ), 211 + v, 0.7f );
        Rng r( 1200 + v );
        for ( int i = 0; i < 5; ++i )
        {
            const float   a = r.range( 0.0f, Tau );
            const Vector3 p = { std::cos( a ) * 1.05f, r.range( 0.1f, 0.9f ), std::sin( a ) * 0.9f };
            m.box( p,
                   Vector3{ 0.08f + 0.18f * std::abs( std::sin( a ) ), r.range( 0.15f, 0.4f ),
                            0.08f + 0.18f * std::abs( std::cos( a ) ) },
                   rgb( 255, 110, 20 ), Mat{ 1.0f, 0.0f } );
        }
    }
    for ( int v = 0; v < 2; ++v )
    {   // Ice spikes.
        MeshBuilder &m = add( PropKindE::ICE_SPIKE, 0.5f );
        Rng          r( 1300 + v );
        for ( int i = 0; i < 4 + v; ++i )
            prism( m, Vector3{ r.range( -0.8f, 0.8f ), -0.2f, r.range( -0.8f, 0.8f ) },
                   Vector3{ r.range( -0.35f, 0.35f ), 1.0f, r.range( -0.35f, 0.35f ) }, r.range( 1.5f, 4.0f ),
                   r.range( 0.2f, 0.45f ), 6, r.range( 0.6f, 1.2f ), rgb( 170, 220, 255 ), Mat{ 0.15f, 0.9f } );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Cypresses.
        MeshBuilder &m = add( PropKindE::CYPRESS, 0.4f );
        m.cylinder( Vector3{ 0, 0, 0 }, 0.2f, 0.18f, 1.2f, 5, rgb( 90, 70, 50 ) );
        m.blob( Vector3{ 0, 4.4f + v, 0 }, Vector3{ 1.0f, 3.8f + v, 1.0f }, rgb( 40, 80 + 6 * v, 42 ), 221 + v, 0.25f );
        m.cylinder( Vector3{ 0, 7.4f + 2.0f * v, 0 }, 0.6f, 0.0f, 2.0f, 6, rgb( 46, 88, 46 ) );
    }
    {   // Dutch windmill with four sails.
        MeshBuilder &m = add( PropKindE::DUTCH_MILL, 0.0f );
        m.cylinder( Vector3{ 0, 0, 0 }, 3.2f, 2.0f, 9.0f, 8, rgb( 90, 72, 54 ) );
        m.cylinder( Vector3{ 0, 9.0f, 0 }, 2.4f, 0.0f, 2.6f, 8, rgb( 50, 50, 54 ) );
        const Vector3 hub = { 0, 9.6f, -2.4f };
        MeshBuilder  &sails = addPart( PropKindE::DUTCH_MILL, MoveE::TURN, hub, Vector3{ 0, 0, 1 }, 5.0f, 0.0f, true );
        for ( int i = 0; i < 4; ++i )
        {
            const float   a = Tau * static_cast<float>( i ) / 4.0f + 0.5f;
            const Vector3 d = { std::cos( a ), std::sin( a ), 0 };
            const Vector3 s = { -d.y * 0.75f, d.x * 0.75f, 0 };
            const Vector3 p0 = Vector3Add( hub, Vector3Scale( d, 1.2f ) ),
                          p1 = Vector3Add( hub, Vector3Scale( d, 9.0f ) );
            sails.quad( p0, Vector3Add( p0, s ), Vector3Add( p1, s ), p1, rgb( 232, 222, 200 ) );
            sails.tube( hub, p1, 0.08f, 4, rgb( 70, 60, 50 ) );
        }
    }
    {   // Ruined tower.
        MeshBuilder &m = add( PropKindE::RUIN, 0.0f );
        const Color  stone = rgb( 122, 120, 112 );
        m.cylinder( Vector3{ 0, 0, 0 }, 3.2f, 2.9f, 10.0f, 8, stone );
        for ( int i = 0; i < 8; i += 2 )
        {
            const float a = Tau * static_cast<float>( i ) / 8.0f;
            m.box( Vector3{ std::cos( a ) * 2.8f, 10.6f + 0.4f * ( i % 3 ), std::sin( a ) * 2.8f },
                   Vector3{ 0.6f, 0.6f + 0.3f * ( i % 3 ), 0.6f }, stone );
        }
        m.quad( Vector3{ -0.4f, 5.0f, -3.05f }, Vector3{ 0.4f, 5.0f, -3.05f }, Vector3{ 0.4f, 6.4f, -3.05f },
                Vector3{ -0.4f, 6.4f, -3.05f }, rgb( 20, 20, 22 ) );
        m.blob( Vector3{ 4.0f, 0.3f, 1.0f }, Vector3{ 1.0f, 0.6f, 0.8f }, stone, 231, 0.5f );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Dry stone wall along the road: one closed body, its top a zigzag of stones, each length of it its own shade.
        MeshBuilder  &m = add( PropKindE::STONE_WALL, 0.0f );
        constexpr int Parts = 9;
        auto          high = [v]( int i )
        { return i == 0 || i == Parts ? 0.6f : ( i % 2 ? 0.64f : 0.55f ) + 0.02f * static_cast<float>( ( i * 5 + v ) % 3 ); };
        for ( int i = 0; i < Parts; ++i )
        {
            const float z0 = -2.75f + 5.5f * static_cast<float>( i ) / Parts, z1 = -2.75f + 5.5f * static_cast<float>( i + 1 ) / Parts;
            const int   k = i * 7 + v * 3;
            const Color c = rgb( 150 + 2 * ( k % 4 ), 142 + 2 * ( k % 3 ), 118 + 2 * ( k % 5 ) );
            for ( float s : { -1.0f, 1.0f } )
            {
                // Two courses of stones, the upper one shaded apart from the lower.
                m.quad( Vector3{ s * 0.22f, 0, z0 }, Vector3{ s * 0.22f, 0, z1 }, Vector3{ s * 0.18f, 0.3f, z1 }, Vector3{ s * 0.18f, 0.3f, z0 },
                        scaleColor( c, 0.94f ) );
                m.quad( Vector3{ s * 0.18f, 0.3f, z0 }, Vector3{ s * 0.18f, 0.3f, z1 }, Vector3{ s * 0.13f, high( i + 1 ), z1 },
                        Vector3{ s * 0.13f, high( i ), z0 }, c );
                // The joints between the stones: dark, slanting, not above one another in the two courses.
                const float a = lerpf( z0, z1, 0.2f + 0.1f * static_cast<float>( k % 3 ) ), b = lerpf( z0, z1, 0.65f + 0.1f * static_cast<float>( k % 2 ) );
                const Color joint = scaleColor( c, 0.55f );
                m.quad( Vector3{ s * 0.225f, 0, a }, Vector3{ s * 0.225f, 0, a + 0.04f }, Vector3{ s * 0.186f, 0.3f, a + 0.1f },
                        Vector3{ s * 0.186f, 0.3f, a + 0.06f }, joint );
                m.quad( Vector3{ s * 0.186f, 0.3f, b }, Vector3{ s * 0.186f, 0.3f, b + 0.04f }, Vector3{ s * 0.14f, 0.52f, b - 0.04f },
                        Vector3{ s * 0.14f, 0.52f, b - 0.08f }, joint );
                m.quad( Vector3{ s * 0.186f, 0.29f, z0 }, Vector3{ s * 0.186f, 0.29f, z1 }, Vector3{ s * 0.184f, 0.32f, z1 },
                        Vector3{ s * 0.184f, 0.32f, z0 }, joint );
            }
            m.quad( Vector3{ -0.13f, high( i ), z0 }, Vector3{ -0.13f, high( i + 1 ), z1 }, Vector3{ 0.13f, high( i + 1 ), z1 },
                    Vector3{ 0.13f, high( i ), z0 }, scaleColor( c, 1.16f ) );
        }
        for ( float z : { -2.75f, 2.75f } )
            m.quad( Vector3{ -0.22f, 0, z }, Vector3{ 0.22f, 0, z }, Vector3{ 0.13f, 0.6f, z }, Vector3{ -0.13f, 0.6f, z }, rgb( 140, 134, 114 ) );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Red cabins.
        MeshBuilder &m = add( PropKindE::CABIN, 4.0f );
        const Color  wall = v ? rgb( 176, 44, 34 ) : rgb( 150, 40, 30 );
        m.box( Vector3{ 0, 2.0f, 0 }, Vector3{ 3.0f, 2.0f, 4.0f }, wall );
        for ( float x : { -3.02f, 3.02f } )
            for ( float z : { -4.02f, 4.02f } )
                m.box( Vector3{ x, 2.0f, z }, Vector3{ 0.08f, 2.0f, 0.08f }, rgb( 240, 240, 240 ) );
        roof( m, 3.0f, 4.0f, 4.0f, 2.2f, rgb( 50, 50, 56 ) );
        gables( m, 3.0f, 4.0f, 4.0f, 2.2f, wall );
        windows( m, Vector3{ -3.0f, -0.6f, -4.0f }, Vector3{ 1, 0, 0 }, Vector3{ 0, 0, -1 }, 6.0f, 4.0f, 500 + v,
                 0.6f );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Bamboo clusters.
        MeshBuilder &m = add( PropKindE::BAMBOO, 0.0f );
        Rng          r( 1400 + v );
        for ( int i = 0; i < 9; ++i )
        {   // A dense clump of slim culms leaning out, feathery at the top (close by: src/Trees.cpp).
            const float   a = 2.39996f * static_cast<float>( i ) + r.range( 0.0f, 1.0f );
            const float   out = r.range( 0.1f, 0.6f ), lean = r.range( 0.5f, 1.7f ), h = r.range( 6.0f, 9.4f );
            const Vector3 base = { std::cos( a ) * out, 0, std::sin( a ) * out };
            const Vector3 top = { base.x + std::cos( a ) * lean, h, base.z + std::sin( a ) * lean };
            m.tube( base, top, 0.05f, 3, i % 2 ? rgb( 132, 176, 74 ) : rgb( 112, 158, 62 ) );
            for ( int k = 0; k < 4; ++k )
            {
                const Vector3 p = Vector3Lerp( base, top, 0.62f + 0.12f * static_cast<float>( k ) );
                const float   q = 2.39996f * static_cast<float>( k ) + a;
                const Vector3 d = { std::cos( q ), 0, std::sin( q ) }, side = { -d.z * 0.2f, 0, d.x * 0.2f };
                const Vector3 knee = { p.x + d.x * 0.3f, p.y + 0.3f, p.z + d.z * 0.3f };
                const Vector3 tip = { p.x + d.x * 0.95f, p.y - 0.4f, p.z + d.z * 0.95f };
                m.tri( Vector3Subtract( knee, side ), Vector3Add( knee, side ), tip, rgb( 112, 166, 66 ) );
                m.tri( Vector3Add( knee, side ), Vector3Subtract( knee, side ), p, rgb( 92, 144, 58 ) );
            }
        }
    }
    {   // Stilt hut with a thatched roof.
        MeshBuilder &m = add( PropKindE::HUT, 3.0f );
        const Color  wood = rgb( 140, 100, 62 );
        for ( float x : { -2.0f, 2.0f } )
            for ( float z : { -2.0f, 2.0f } )
                m.box( Vector3{ x, 0.8f, z }, Vector3{ 0.12f, 0.8f, 0.12f }, scaleColor( wood, 0.8f ) );
        m.box( Vector3{ 0, 1.7f, 0 }, Vector3{ 2.4f, 0.1f, 2.4f }, wood );
        m.box( Vector3{ 0, 2.8f, 0 }, Vector3{ 2.0f, 1.0f, 2.0f }, wood );
        m.taperedBox( Vector3{ 0, 3.8f, 0 }, Vector2{ 3.0f, 3.0f }, Vector3{ 0, 6.0f, 0 }, Vector2{ 0.2f, 0.2f },
                      rgb( 196, 166, 96 ) );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Buttes: slim rock towers.
        MeshBuilder &m = add( PropKindE::BUTTE, 0.0f );
        const float  k = 1.0f + 0.3f * v;
        m.taperedBox( Vector3{ 0, -2, 0 }, Vector2{ 9 * k, 6 }, Vector3{ 0, 10, 0 }, Vector2{ 6 * k, 4.5f },
                      rgb( 160, 76, 50 ) );
        m.taperedBox( Vector3{ 0, 10, 0 }, Vector2{ 5.5f * k, 4.2f }, Vector3{ 0.5f, 34, 0 }, Vector2{ 5 * k, 3.8f },
                      rgb( 186, 92, 58 ) );
        m.taperedBox( Vector3{ 0.5f, 34, 0 }, Vector2{ 5 * k, 3.8f }, Vector3{ 0.5f, 37, 0 }, Vector2{ 4.6f * k, 3.5f },
                      rgb( 140, 66, 44 ) );
    }
    for ( int v = 0; v < 3; ++v )
    {   // Mailboxes.
        MeshBuilder &m = add( PropKindE::MAILBOX, 0.0f );
        const Color  c[3] = { rgb( 40, 70, 160 ), rgb( 190, 40, 40 ), rgb( 220, 220, 220 ) };
        m.box( Vector3{ 0, 0.5f, 0 }, Vector3{ 0.05f, 0.5f, 0.05f }, rgb( 110, 90, 70 ) );
        m.box( Vector3{ 0, 1.1f, 0 }, Vector3{ 0.16f, 0.13f, 0.27f }, c[v], Mat{ 0.0f, 0.4f } );
        m.box( Vector3{ 0.18f, 1.25f, 0.1f }, Vector3{ 0.01f, 0.12f, 0.06f }, rgb( 230, 40, 30 ) );
    }
    for ( int v = 0; v < 3; ++v )
    {   // Container stacks.
        MeshBuilder &m = add( PropKindE::CONTAINERS, 6.0f );
        const Color  c[6] = { rgb( 220, 110, 30 ), rgb( 40, 90, 160 ),   rgb( 50, 130, 70 ),
                              rgb( 180, 40, 40 ),  rgb( 150, 150, 156 ), rgb( 230, 190, 50 ) };
        Rng          r( 1500 + v );
        for ( int col = 0; col < 2; ++col )
            for ( int lvl = 0; lvl < 2 + v % 2; ++lvl )
            {
                if ( lvl > 0 && r.chance( 0.25f ) ) continue;
                const Color   k = c[r.rangeInt( 0, 5 )];
                const Vector3 p = { static_cast<float>( col ) * 2.6f - 1.3f, 1.3f + 2.6f * lvl, 0 };
                m.box( p, Vector3{ 1.25f, 1.28f, 6.0f }, k );
                m.box( Vector3{ p.x, p.y, -6.01f }, Vector3{ 1.1f, 1.15f, 0.01f }, scaleColor( k, 0.75f ) );
            }
    }
    for ( int v = 0; v < 2; ++v )
    {   // Quay cranes, the boom over the water.
        MeshBuilder &m = add( PropKindE::CRANE, 0.0f );
        const Color  c = v ? rgb( 60, 110, 180 ) : rgb( 220, 70, 40 );
        for ( float x : { -5.0f, 5.0f } )
            for ( float z : { -4.0f, 4.0f } ) m.box( Vector3{ x, 12.0f, z }, Vector3{ 0.4f, 12.0f, 0.4f }, c );
        m.box( Vector3{ 0, 24.0f, 0 }, Vector3{ 5.4f, 0.6f, 4.4f }, c );
        m.box( Vector3{ 10.0f, 26.0f, 0 }, Vector3{ 18.0f, 1.0f, 1.2f }, c );
        m.box( Vector3{ -2.0f, 27.5f, 0 }, Vector3{ 2.0f, 1.5f, 1.8f }, rgb( 230, 230, 230 ) );
        m.box( Vector3{ 27.5f, 26.0f, 0 }, Vector3{ 0.4f, 0.4f, 0.4f }, rgb( 255, 40, 40 ), Mat{ 1.0f, 0.0f } );
    }
    {   // Factory chimney with a warning light.
        MeshBuilder &m = add( PropKindE::CHIMNEY, 0.0f );
        m.cylinder( Vector3{ 0, 0, 0 }, 1.7f, 1.1f, 40.0f, 10, rgb( 150, 62, 50 ) );
        m.cylinder( Vector3{ 0, 34.0f, 0 }, 1.26f, 1.2f, 2.0f, 10, rgb( 240, 240, 240 ) );
        m.cylinder( Vector3{ 0, 38.0f, 0 }, 1.16f, 1.12f, 2.0f, 10, rgb( 240, 240, 240 ) );
        m.box( Vector3{ 0, 40.3f, 0 }, Vector3{ 0.4f, 0.3f, 0.4f }, rgb( 255, 30, 30 ), Mat{ 1.0f, 0.0f } );
    }
    for ( int v = 0; v < 3; ++v )
    {   // Towers with neon strips and a sign.
        MeshBuilder &m = add( PropKindE::NEON_TOWER, 8.0f );
        const float  h = 30.0f + 15.0f * v;
        const Color  neon[3] = { rgb( 255, 40, 190 ), rgb( 40, 220, 255 ), rgb( 180, 80, 255 ) };
        block( m, 7.5f, 7.0f, h, rgb( 30, 30, 46 ), 600 + v, 0.25f );
        for ( float x : { -7.55f, 7.55f } )
            m.box( Vector3{ x, h * 0.5f, -7.05f }, Vector3{ 0.12f, h * 0.5f, 0.12f }, neon[v], Mat{ 1.0f, 0.0f } );
        m.box( Vector3{ 0, h * 0.62f, -7.3f }, Vector3{ 4.5f, 1.4f, 0.2f }, scaleColor( neon[( v + 1 ) % 3], 0.5f ),
               Mat{ 0.8f, 0.0f } );
        for ( int i = 0; i < 3; ++i )
            m.box( Vector3{ -3.0f + 2.6f * i, h * 0.62f, -7.52f }, Vector3{ 0.9f, 0.9f, 0.04f }, neon[( v + 2 ) % 3],
                   Mat{ 1.0f, 0.0f } );
        m.box( Vector3{ 0, h + 0.15f, 0 }, Vector3{ 7.6f, 0.15f, 7.1f }, neon[v], Mat{ 0.8f, 0.0f } );
    }
    {   // Crater rim.
        MeshBuilder &m = add( PropKindE::CRATER, 0.0f );
        const Color  dust = rgb( 112, 112, 110 );
        const int    n = 16;
        for ( int i = 0; i < n; ++i )
        {
            const float a0 = Tau * static_cast<float>( i ) / n, a1 = Tau * static_cast<float>( i + 1 ) / n;
            auto p = [&]( float a, float r, float y ) { return Vector3{ std::cos( a ) * r, y, std::sin( a ) * r }; };
            m.quad( p( a0, 5.5f, -0.05f ), p( a1, 5.5f, -0.05f ), p( a1, 4.2f, 0.9f ), p( a0, 4.2f, 0.9f ), dust );
            m.quad( p( a0, 4.2f, 0.9f ), p( a1, 4.2f, 0.9f ), p( a1, 3.0f, -0.4f ), p( a0, 3.0f, -0.4f ),
                    scaleColor( dust, 0.8f ) );
            m.tri( p( a0, 3.0f, -0.4f ), p( a1, 3.0f, -0.4f ), Vector3{ 0, -0.5f, 0 }, scaleColor( dust, 0.7f ) );
        }
    }
    {   // Habitat dome.
        MeshBuilder &m = add( PropKindE::DOME, 6.0f );
        const Color  white = rgb( 222, 226, 232 );
        float        prevR = 6.0f, prevY = 0.0f;
        for ( int i = 1; i <= 5; ++i )
        {
            const float a = static_cast<float>( i ) / 5.0f * 1.5708f;
            const float r = 6.0f * std::cos( a ), y = 6.0f * std::sin( a );
            m.cylinder( Vector3{ 0, prevY, 0 }, prevR, std::max( r, 0.01f ), y - prevY, 12, white, Mat{ 0.0f, 0.6f } );
            prevR = r;
            prevY = y;
        }
        m.cylinder( Vector3{ 0, 1.2f, 0 }, 6.05f, 6.0f, 0.4f, 12, rgb( 120, 200, 255 ), Mat{ 0.8f, 0.0f } );
        m.box( Vector3{ 0, 1.2f, -6.5f }, Vector3{ 1.2f, 1.2f, 1.2f }, white );
    }
    {   // Dish antenna.
        MeshBuilder &m = add( PropKindE::ANTENNA, 0.0f );
        m.tube( Vector3{ 0, 0, 0 }, Vector3{ 0, 4.5f, 0 }, 0.2f, 6, rgb( 160, 160, 166 ) );
        m.tube( Vector3{ 0, 4.6f, 0 }, Vector3{ 0, 5.3f, -0.7f }, 2.3f, 14, rgb( 230, 230, 236 ), Mat{ 0.0f, 0.5f },
                true );
        m.tube( Vector3{ 0, 5.0f, -0.4f }, Vector3{ 0, 7.0f, -2.4f }, 0.06f, 4, rgb( 120, 120, 126 ) );
        m.box( Vector3{ 0, 7.05f, -2.45f }, Vector3{ 0.15f, 0.15f, 0.15f }, rgb( 255, 60, 60 ), Mat{ 1.0f, 0.0f } );
    }
    for ( int v = 0; v < 3; ++v )
    {   // Glowing crystal clusters.
        MeshBuilder &m = add( PropKindE::CRYSTAL, 0.8f );
        const Color  c[3] = { rgb( 90, 230, 255 ), rgb( 230, 90, 255 ), rgb( 140, 120, 255 ) };
        Rng          r( 1600 + v );
        for ( int i = 0; i < 5 + v; ++i )
            prism( m, Vector3{ r.range( -1.0f, 1.0f ), -0.3f, r.range( -1.0f, 1.0f ) },
                   Vector3{ r.range( -0.5f, 0.5f ), 1.0f, r.range( -0.5f, 0.5f ) }, r.range( 1.5f, 5.5f ),
                   r.range( 0.3f, 0.8f ), 6, r.range( 0.6f, 1.4f ), c[( v + i ) % 3], Mat{ 0.55f, 0.8f } );
    }
    for ( int v = 0; v < 3; ++v )
    {   // Giant mushrooms: spotted red, glowing teal, violet.
        MeshBuilder &m = add( PropKindE::MUSHROOM, 0.6f );
        const float  h = 4.0f + 1.0f * v;
        m.cylinder( Vector3{ 0, 0, 0 }, 0.6f, 0.4f, h, 8, rgb( 230, 222, 200 ) );
        const Color cap[3] = { rgb( 210, 40, 40 ), rgb( 40, 200, 190 ), rgb( 150, 70, 200 ) };
        const Mat   capMat = v ? Mat{ 0.35f, 0.2f } : Mat{ 0.0f, 0.3f };
        m.blob( Vector3{ 0, h + 0.4f, 0 }, Vector3{ 3.0f, 1.1f, 3.0f }, cap[v], 241 + v, 0.15f, capMat );
        Rng r( 1700 + v );
        for ( int i = 0; i < 9; ++i )
        {
            const float a = r.range( 0.0f, Tau ), d = r.range( 0.4f, 2.5f );
            m.box( Vector3{ std::cos( a ) * d, h + 0.4f + 1.15f * std::sqrt( std::max( 0.0f, 1.0f - d * d / 9.0f ) ),
                            std::sin( a ) * d },
                   Vector3{ 0.22f, 0.06f, 0.22f }, v ? rgb( 220, 255, 240 ) : rgb( 250, 250, 240 ),
                   v ? Mat{ 1.0f, 0.0f } : Mat{ 0.2f, 0.0f } );
        }
    }
    for ( int v = 0; v < 2; ++v )
    {   // Small glowing mushrooms.
        MeshBuilder &m = add( PropKindE::GLOW_SHROOM, 0.0f );
        Rng          r( 1800 + v );
        const Color  c = v ? rgb( 120, 255, 200 ) : rgb( 120, 200, 255 );
        for ( int i = 0; i < 6; ++i )
        {
            const Vector3 p = { r.range( -0.6f, 0.6f ), 0, r.range( -0.6f, 0.6f ) };
            const float   h = r.range( 0.2f, 0.6f );
            m.cylinder( p, 0.05f, 0.04f, h, 4, rgb( 200, 220, 210 ) );
            m.blob( Vector3{ p.x, p.y + h, p.z }, Vector3{ 0.22f, 0.1f, 0.22f }, c, 251 + i, 0.2f, Mat{ 1.0f, 0.0f } );
        }
    }
    for ( int v = 0; v < 3; ++v )
    {   // Icebergs, partly under water.
        MeshBuilder &m = add( PropKindE::ICEBERG, 0.0f );
        m.blob( Vector3{ 0, 1.0f, 0 }, Vector3{ 7.0f, 4.0f + 1.5f * v, 6.0f }, rgb( 226, 238, 252 ), 261 + v, 0.6f,
                Mat{ 0.05f, 0.5f } );
        m.blob( Vector3{ 3.0f, 2.5f, 1.5f }, Vector3{ 3.0f, 3.0f + v, 2.6f }, rgb( 200, 226, 248 ), 271 + v, 0.6f,
                Mat{ 0.05f, 0.5f } );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Swamp cypresses with hanging moss.
        MeshBuilder &m = add( PropKindE::MOSS_TREE, 0.6f );
        const Color  bark = rgb( 76, 70, 62 );
        m.cylinder( Vector3{ 0, 0, 0 }, 1.0f, 0.35f, 2.2f, 7, bark );
        m.tube( Vector3{ 0, 2.0f, 0 }, Vector3{ 0.3f * v, 9.0f, 0 }, 0.33f, 6, bark );
        Rng r( 1900 + v );
        for ( int i = 0; i < 4; ++i )
        {
            const float   a = r.range( 0.0f, Tau );
            const float   y = r.range( 5.0f, 8.5f );
            const Vector3 end = { std::cos( a ) * r.range( 2.0f, 3.5f ), y + r.range( 0.3f, 1.2f ),
                                  std::sin( a ) * r.range( 2.0f, 3.5f ) };
            m.tube( Vector3{ 0, y, 0 }, end, 0.12f, 4, bark );
            m.blob( end, Vector3{ 1.6f, 0.7f, 1.6f }, rgb( 62, 82, 50 ), 281 + i + v * 7, 0.4f );
            for ( int k = 0; k < 3; ++k )
            {
                const Vector3 top = Vector3Lerp( Vector3{ 0, y, 0 }, end, 0.4f + 0.25f * k );
                m.quad( Vector3Add( top, Vector3{ -0.2f, 0, 0 } ), Vector3Add( top, Vector3{ 0.2f, 0, 0 } ),
                        Vector3Add( top, Vector3{ 0.05f, -r.range( 1.8f, 3.0f ), 0 } ),
                        Vector3Add( top, Vector3{ -0.05f, -r.range( 1.8f, 3.0f ), 0 } ), rgb( 132, 140, 112 ) );
            }
        }
    }
    {   // Fireflies.
        MeshBuilder &m = add( PropKindE::FIREFLIES, 0.0f );
        Rng          r( 2000 );
        for ( int i = 0; i < 16; ++i )
            m.box( Vector3{ r.range( -2.5f, 2.5f ), r.range( 0.4f, 2.6f ), r.range( -2.5f, 2.5f ) },
                   Vector3{ 0.04f, 0.04f, 0.04f }, rgb( 220, 255, 120 ), Mat{ 1.0f, 0.0f } );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Barns.
        MeshBuilder &m = add( PropKindE::BARN, 7.0f );
        const Color  red = v ? rgb( 160, 40, 34 ) : rgb( 176, 52, 40 );
        m.box( Vector3{ 0, 3.5f, 0 }, Vector3{ 6.0f, 3.5f, 8.0f }, red );
        const Vector3 a0 = { -6.4f, 7.0f, -8.3f }, a1 = { -3.6f, 9.8f, -8.3f }, a2 = { 0, 11.0f, -8.3f };
        const Vector3 b0 = { -6.4f, 7.0f, 8.3f }, b1 = { -3.6f, 9.8f, 8.3f }, b2 = { 0, 11.0f, 8.3f };
        const Color   roofCol = rgb( 70, 70, 76 );
        m.quad( a0, a1, b1, b0, roofCol );
        m.quad( a1, a2, b2, b1, roofCol );
        m.quad( Vector3{ 6.4f, 7.0f, -8.3f }, Vector3{ 6.4f, 7.0f, 8.3f }, Vector3{ 3.6f, 9.8f, 8.3f },
                Vector3{ 3.6f, 9.8f, -8.3f }, roofCol );
        m.quad( Vector3{ 3.6f, 9.8f, -8.3f }, Vector3{ 3.6f, 9.8f, 8.3f }, b2, a2, roofCol );
        for ( float z : { -8.0f, 8.0f } )
        {
            m.quad( Vector3{ -6, 7, z }, Vector3{ 6, 7, z }, Vector3{ 3.4f, 9.6f, z }, Vector3{ -3.4f, 9.6f, z }, red );
            m.tri( Vector3{ -3.4f, 9.6f, z }, Vector3{ 3.4f, 9.6f, z }, Vector3{ 0, 10.8f, z }, red );
        }
        m.box( Vector3{ 0, 2.2f, -8.05f }, Vector3{ 2.2f, 2.2f, 0.05f }, rgb( 236, 236, 230 ) );
        m.box( Vector3{ 0, 2.2f, -8.1f }, Vector3{ 2.0f, 2.0f, 0.03f }, scaleColor( red, 0.8f ) );
    }
    {   // Grain silo.
        MeshBuilder &m = add( PropKindE::SILO, 2.6f );
        m.cylinder( Vector3{ 0, 0, 0 }, 2.5f, 2.5f, 14.0f, 12, rgb( 194, 198, 204 ), Mat{ 0.0f, 0.55f } );
        m.cylinder( Vector3{ 0, 14.0f, 0 }, 2.55f, 0.3f, 2.2f, 12, rgb( 170, 174, 180 ), Mat{ 0.0f, 0.55f } );
        for ( int i = 1; i < 5; ++i )
            m.cylinder( Vector3{ 0, 2.8f * i, 0 }, 2.53f, 2.53f, 0.12f, 12, rgb( 150, 154, 160 ) );
    }
    {   // Lighthouse with a lit lantern room.
        MeshBuilder &m = add( PropKindE::LIGHTHOUSE, 2.0f );
        for ( int i = 0; i < 6; ++i )
        {
            const float r0 = 2.2f - 0.13f * i, r1 = 2.2f - 0.13f * ( i + 1 );
            m.cylinder( Vector3{ 0, 3.0f * i, 0 }, r0, r1, 3.0f, 10,
                        i % 2 ? rgb( 200, 40, 36 ) : rgb( 240, 240, 236 ) );
        }
        m.cylinder( Vector3{ 0, 18.0f, 0 }, 2.0f, 2.0f, 0.3f, 10, rgb( 50, 50, 54 ) );
        m.cylinder( Vector3{ 0, 18.3f, 0 }, 1.0f, 1.0f, 1.8f, 10, rgb( 255, 240, 180 ), Mat{ 1.0f, 0.0f } );
        m.cylinder( Vector3{ 0, 20.1f, 0 }, 1.3f, 0.0f, 1.4f, 10, rgb( 200, 40, 36 ) );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Jack-o'-lanterns, the face towards -z.
        MeshBuilder &m = add( PropKindE::PUMPKIN, 0.0f );
        m.blob( Vector3{ 0, 0.48f, 0 }, Vector3{ 0.72f, 0.5f, 0.68f }, rgb( 240, 120, 20 ), 291 + v, 0.15f,
                Mat{ 0.1f, 0.2f } );
        m.cylinder( Vector3{ 0, 0.95f, 0 }, 0.07f, 0.05f, 0.22f, 5, rgb( 70, 100, 40 ) );
        const Color glow = rgb( 255, 210, 80 );
        const float z = -0.69f;
        m.tri( Vector3{ -0.36f, 0.62f, z }, Vector3{ -0.12f, 0.62f, z }, Vector3{ -0.24f, 0.8f, z }, glow,
               Mat{ 1.0f, 0.0f } );
        m.tri( Vector3{ 0.12f, 0.62f, z }, Vector3{ 0.36f, 0.62f, z }, Vector3{ 0.24f, 0.8f, z }, glow,
               Mat{ 1.0f, 0.0f } );
        m.quad( Vector3{ -0.36f, 0.32f, z }, Vector3{ 0.36f, 0.32f, z }, Vector3{ 0.3f, 0.46f, z },
                Vector3{ -0.3f, 0.46f, z }, glow, Mat{ 1.0f, 0.0f } );
    }
    for ( int v = 0; v < 3; ++v )
    {   // Gravestones.
        MeshBuilder &m = add( PropKindE::GRAVESTONE, 0.3f );
        const Color  stone = rgb( 120 + 10 * v, 120 + 10 * v, 118 + 10 * v );
        if ( v == 2 )
        {
            m.box( Vector3{ 0, 0.7f, 0 }, Vector3{ 0.09f, 0.7f, 0.09f }, stone );
            m.box( Vector3{ 0, 1.0f, 0 }, Vector3{ 0.4f, 0.09f, 0.09f }, stone );
        }
        else
        {
            m.box( Vector3{ 0, 0.5f, 0 }, Vector3{ 0.38f, 0.5f, 0.1f }, stone );
            m.tube( Vector3{ 0, 1.0f, -0.1f }, Vector3{ 0, 1.0f, 0.1f }, 0.38f, 8, stone, Mat{}, true );
        }
    }
    for ( int v = 0; v < 2; ++v )
    {   // Pines with festive lights.
        MeshBuilder &m = add( PropKindE::LIGHT_TREE, 0.6f );
        m.cylinder( Vector3{ 0, 0, 0 }, 0.24f, 0.2f, 1.4f, 6, rgb( 80, 60, 46 ) );
        const float base[3] = { 1.0f, 2.5f, 3.9f }, rad[3] = { 2.0f, 1.55f, 1.0f }, hgt[3] = { 3.0f, 2.7f, 2.3f };
        for ( int i = 0; i < 3; ++i )
        {
            m.cylinder( Vector3{ 0, base[i], 0 }, rad[i], 0.0f, hgt[i], 7, rgb( 34, 80, 56 ), {}, 0.4f * i );
            m.cylinder( Vector3{ 0, base[i] + hgt[i] * 0.45f, 0 }, rad[i] * 0.6f, 0.0f, hgt[i] * 0.55f + 0.05f, 7,
                        rgb( 236, 242, 250 ), {}, 0.4f * i );
        }
        Rng         r( 2100 + v );
        const Color bulbs[4] = { rgb( 255, 60, 60 ), rgb( 255, 210, 60 ), rgb( 80, 160, 255 ), rgb( 90, 255, 120 ) };
        for ( int i = 0; i < 22; ++i )
        {
            const float t = r.range( 0.05f, 0.95f );
            const float y = 1.0f + t * 5.3f;
            const float rr = 2.05f * ( 1.0f - t ) + 0.1f;
            const float a = r.range( 0.0f, Tau );
            m.box( Vector3{ std::cos( a ) * rr, y, std::sin( a ) * rr }, Vector3{ 0.07f, 0.07f, 0.07f }, bulbs[i % 4],
                   Mat{ 1.0f, 0.0f } );
        }
        m.box( Vector3{ 0, 6.35f, 0 }, Vector3{ 0.18f, 0.18f, 0.18f }, rgb( 255, 230, 100 ), Mat{ 1.0f, 0.0f } );
    }
    for ( int v = 0; v < 2; ++v )
    {   // Houses with snowy roofs and warm windows.
        MeshBuilder &m = add( PropKindE::SNOW_HOUSE, 5.0f );
        const Color  wall = v ? rgb( 150, 90, 70 ) : rgb( 210, 196, 170 );
        m.box( Vector3{ 0, 2.2f, 0 }, Vector3{ 4.0f, 2.2f, 5.0f }, wall );
        roof( m, 4.0f, 5.0f, 4.4f, 2.6f, rgb( 240, 244, 252 ) );
        gables( m, 4.0f, 5.0f, 4.4f, 2.6f, wall );
        m.box( Vector3{ 2.0f, 6.0f, 1.5f }, Vector3{ 0.4f, 1.0f, 0.4f }, rgb( 120, 70, 60 ) );
        windows( m, Vector3{ -4.0f, -0.4f, -5.0f }, Vector3{ 1, 0, 0 }, Vector3{ 0, 0, -1 }, 8.0f, 4.4f, 700 + v,
                 0.85f );
        windows( m, Vector3{ 4.0f, -0.4f, -5.0f }, Vector3{ 0, 0, 1 }, Vector3{ 1, 0, 0 }, 10.0f, 4.4f, 710 + v,
                 0.85f );
        windows( m, Vector3{ -4.0f, -0.4f, 5.0f }, Vector3{ 0, 0, -1 }, Vector3{ -1, 0, 0 }, 10.0f, 4.4f, 720 + v,
                 0.85f );
    }

    // The wind moves plants: more at the top, palms and bamboo most.
    const std::pair<PropKindE, float> sway[] = {
        { PropKindE::PINE, 0.5f },        { PropKindE::SNOW_PINE, 0.4f },   { PropKindE::OAK, 0.6f },
        { PropKindE::BUSH, 0.3f },        { PropKindE::PALM, 1.0f },        { PropKindE::REEDS, 0.6f },
        { PropKindE::AUTUMN_TREE, 0.6f }, { PropKindE::BIRCH, 0.8f },       { PropKindE::CHERRY, 0.5f },
        { PropKindE::JUNGLE_TREE, 0.4f }, { PropKindE::FERN, 0.4f },        { PropKindE::ACACIA, 0.35f },
        { PropKindE::GRASS_TUFT, 0.5f },  { PropKindE::CYPRESS, 0.45f },    { PropKindE::BAMBOO, 0.9f },
        { PropKindE::MOSS_TREE, 0.35f },  { PropKindE::LIGHT_TREE, 0.25f }, { PropKindE::DEAD_TREE, 0.2f },
        { PropKindE::FIREFLIES, 0.8f }
    };
    for ( const auto &[kind, amount] : sway )
        for ( MeshBuilder &variant : m_props[static_cast<size_t>( kind )] ) variant.applySway( amount );
    buildWorldProps();

    // Road furniture.
    {   // Delineator posts by country: a body (plain, with a black band, slim and flexible) and the reflectors of a scheme
        // (see Local.h), one mesh for a post on the traffic's own side of the road and one for the post across. Every post
        // shows one colour towards the traffic that keeps to its side and the other towards the traffic coming the other way.
        const Color white = rgb( 236, 236, 236 ), black = rgb( 28, 28, 30 ), red = rgb( 205, 30, 30 ),
                    yellow = rgb( 245, 196, 20 ), bright = rgb( 250, 252, 255 );
        const Mat   shine{ 0.7f, 0.0f };
        // The reflector the post shows to the traffic of its own side, and the one it shows to the traffic across, by scheme.
        const Color nearColour[PostSchemes] = { bright, bright, red, yellow, bright, bright };
        const Color farColour[PostSchemes] = { bright, bright, bright, bright, yellow, bright };
        const bool  farRound[PostSchemes] = { false, true, false, true, false, false };   // two small round ones
        for ( size_t scheme = 0; scheme < PostSchemes; ++scheme )
            for ( size_t body = 0; body < PostBodies; ++body )
                for ( size_t far = 0; far < 2; ++far )
                {
                    MeshBuilder &m = m_post[( scheme * PostBodies + body ) * 2 + far];
                    if ( scheme == 0 && body == 0 )
                    {   // The posts of the countries the data does not know: white with an orange cap.
                        m.box( Vector3{ 0, 0.55f, 0 }, Vector3{ 0.06f, 0.55f, 0.06f }, white );
                        m.box( Vector3{ 0, 0.95f, 0 }, Vector3{ 0.07f, 0.08f, 0.07f }, rgb( 255, 150, 40 ), shine );
                        continue;
                    }
                    if ( body >= PostBodyStripesRed )
                    {   // The painted posts and boards of the photographed countries: they have no reflector scheme.
                        if ( body <= PostBodyStripesYellow )
                        {   // A round post in five rings, the top ring in the first colour.
                            const Color ring[2] = { body == PostBodyStripesYellow ? yellow : white,
                                                    body == PostBodyStripesRed ? red : black };
                            for ( int i = 0; i < 5; ++i )
                                m.cylinder( Vector3{ 0, 0.2f * static_cast<float>( i ), 0 }, 0.085f, 0.085f, 0.2f, 8,
                                            ring[i % 2] );
                        }
                        else if ( body == PostBodyRedCap )
                        {
                            m.box( Vector3{ 0, 0.4f, 0 }, Vector3{ 0.09f, 0.4f, 0.09f }, white );
                            m.box( Vector3{ 0, 0.9f, 0 }, Vector3{ 0.095f, 0.1f, 0.095f }, rgb( 150, 40, 36 ) );
                        }
                        else
                        {   // A flat yellow board with two white reflective strips on both faces.
                            m.box( Vector3{ 0, 0.55f, 0 }, Vector3{ 0.045f, 0.55f, 0.012f }, yellow );
                            for ( float yy : { 0.92f, 0.72f } )
                                for ( float z : { -0.0135f, 0.0135f } )
                                    m.box( Vector3{ 0, yy, z }, Vector3{ 0.038f, 0.05f, 0.0025f }, bright, shine );
                        }
                        continue;
                    }
                    // The body, and where the reflectors sit: height, half width and height, and the face (half depth).
                    float y = 0.8f, hx = 0.032f, hy = 0.05f, depth = 0.06f;
                    if ( body == PostBodyFlex )
                    {
                        m.box( Vector3{ 0, 0.6f, 0 }, Vector3{ 0.026f, 0.6f, 0.012f }, white );
                        y = 1.05f, hx = 0.024f, hy = 0.08f, depth = 0.012f;
                    }
                    else
                    {
                        m.box( Vector3{ 0, 0.5f, 0 }, Vector3{ 0.06f, 0.5f, 0.06f }, white );
                        if ( body == PostBodyBand )
                        {
                            m.box( Vector3{ 0, 0.83f, 0 }, Vector3{ 0.064f, 0.125f, 0.064f }, black );
                            y = 0.83f, depth = 0.064f;
                        }
                    }
                    // The face towards the traffic of the post's own side (-z, towards the car) and the one behind it (+z).
                    auto face = [&]( float z, const Color &c, bool round )
                    {
                        if ( round )
                            for ( float dy : { -0.55f, 0.55f } )
                                m.box( Vector3{ 0, y + dy * hy, z }, Vector3{ hx * 0.55f, hy * 0.42f, 0.003f }, c, shine );
                        else m.box( Vector3{ 0, y, z }, Vector3{ hx, hy, 0.003f }, c, shine );
                    };
                    const bool nearPost = far == 0;
                    face( -( depth + 0.0015f ), nearPost ? nearColour[scheme] : farColour[scheme],
                          !nearPost && farRound[scheme] );
                    face( depth + 0.0015f, nearPost ? farColour[scheme] : nearColour[scheme], nearPost && farRound[scheme] );
                }
    }
    // Chevron boards in the country's colours: red and white, black and white, yellow and black.
    const Color chevronBoard[3] = { rgb( 200, 26, 26 ), rgb( 24, 24, 26 ), rgb( 245, 196, 20 ) };
    const Color chevronArrow[3] = { rgb( 250, 250, 250 ), rgb( 250, 250, 250 ), rgb( 20, 20, 20 ) };
    for ( int style = 0; style < 3; ++style )
        for ( int dir = 0; dir < 2; ++dir )
        {
            MeshBuilder &m =
                dir ? m_chevronLeft[static_cast<size_t>( style )] : m_chevronRight[static_cast<size_t>( style )];
            m.tube( Vector3{ 0, 0, 0 }, Vector3{ 0, 1.1f, 0 }, 0.07f, 5, rgb( 120, 120, 128 ) );
            m.box( Vector3{ 0, 1.6f, 0 }, Vector3{ 0.95f, 0.55f, 0.05f }, chevronBoard[style], Mat{ 0.12f, 0.0f } );
            // The arrow points to the driver's right (-x) or left (+x), drawn on the face towards the driver (-z).
            const float s = dir ? 1.0f : -1.0f;
            for ( float off : { -0.35f, 0.35f } )
            {
                boardLine( m, Vector2{ -s * 0.2f + off, 1.95f }, Vector2{ s * 0.2f + off, 1.6f }, -0.07f, 0.17f,
                           chevronArrow[style], Mat{ 0.45f, 0.0f } );
                boardLine( m, Vector2{ s * 0.2f + off, 1.6f }, Vector2{ -s * 0.2f + off, 1.25f }, -0.07f, 0.17f,
                           chevronArrow[style], Mat{ 0.45f, 0.0f } );
            }
        }
    {   // Street lamps in the three lights of the world: warm white, orange sodium, cool white LEDs.
        const Color glow[3] = { rgb( 255, 226, 170 ), rgb( 255, 150, 50 ), rgb( 214, 230, 255 ) };
        for ( size_t tone = 0; tone < 3; ++tone )
        {
            MeshBuilder &lamp = m_lamp[tone];
            lamp.tube( Vector3{ 0, 0, 0 }, Vector3{ 0, 8.6f, 0 }, 0.14f, 6, rgb( 110, 112, 122 ) );
            lamp.tube( Vector3{ 0, 8.4f, 0 }, Vector3{ 0, 8.7f, 2.6f }, 0.09f, 5, rgb( 110, 112, 122 ) );
            lamp.box( Vector3{ 0, 8.65f, 2.9f }, Vector3{ 0.28f, 0.1f, 0.62f }, rgb( 70, 72, 80 ) );
            lamp.quad( Vector3{ -0.24f, 8.54f, 2.35f }, Vector3{ 0.24f, 8.54f, 2.35f }, Vector3{ 0.24f, 8.54f, 3.45f },
                       Vector3{ -0.24f, 8.54f, 3.45f }, glow[tone], Glow );
        }
    }
    {   // Poles of overhead lines in the three materials of the data: a wooden pole, a concrete one, a galvanised steel tube.
        const Color  wood = rgb( 96, 74, 56 ), concrete = rgb( 168, 166, 158 ), steel = rgb( 150, 156, 162 ),
                     glass = rgb( 120, 160, 140 );
        MeshBuilder &w = m_utilityPole[0];
        w.cylinder( Vector3{ 0, 0, 0 }, 0.16f, 0.13f, 9.0f, 6, wood );
        w.box( Vector3{ 0, 8.4f, 0 }, Vector3{ 1.3f, 0.08f, 0.09f }, wood );
        w.box( Vector3{ 0, 7.5f, 0 }, Vector3{ 0.9f, 0.07f, 0.08f }, wood );
        for ( float x : { -1.1f, -0.4f, 0.4f, 1.1f } )
            w.cylinder( Vector3{ x, 8.48f, 0 }, 0.06f, 0.04f, 0.22f, 5, glass );
        MeshBuilder &c = m_utilityPole[1];
        c.cylinder( Vector3{ 0, 0, 0 }, 0.22f, 0.12f, 10.0f, 8, concrete );
        c.box( Vector3{ 0, 9.3f, 0 }, Vector3{ 1.2f, 0.07f, 0.08f }, rgb( 86, 88, 94 ) );
        for ( float x : { -1.0f, 0.0f, 1.0f } ) c.cylinder( Vector3{ x, 9.37f, 0 }, 0.06f, 0.04f, 0.2f, 5, glass );
        MeshBuilder &s = m_utilityPole[2];
        s.cylinder( Vector3{ 0, 0, 0 }, 0.2f, 0.1f, 11.0f, 8, steel );
        s.box( Vector3{ 0, 10.3f, 0 }, Vector3{ 1.6f, 0.06f, 0.07f }, steel );
        for ( float x : { -1.4f, -0.7f, 0.7f, 1.4f } )
            s.cylinder( Vector3{ x, 10.36f, 0 }, 0.06f, 0.04f, 0.2f, 5, glass );
    }
    for ( size_t style : { size_t{ 0 }, size_t{ 1 }, size_t{ 3 } } )
    {   // A crest triangle: red on white, red on yellow, black on yellow.
        MeshBuilder &crest = m_jumpSign[style];
        const Color  border = style == 3 ? rgb( 20, 20, 20 ) : rgb( 210, 30, 30 ),
                     face = style == 0 ? rgb( 250, 250, 250 ) : rgb( 245, 196, 20 );
        crest.tube( Vector3{ 0, 0, 0 }, Vector3{ 0, 1.4f, 0 }, 0.07f, 5, rgb( 120, 120, 128 ) );
        crest.tri( Vector3{ -0.75f, 1.4f, -0.04f }, Vector3{ 0.75f, 1.4f, -0.04f }, Vector3{ 0, 2.7f, -0.04f }, border,
                   Mat{ 0.15f, 0.0f } );
        crest.tri( Vector3{ -0.5f, 1.55f, -0.06f }, Vector3{ 0.5f, 1.55f, -0.06f }, Vector3{ 0, 2.42f, -0.06f }, face,
                   Mat{ 0.3f, 0.0f } );
        crest.tri( Vector3{ -0.32f, 1.68f, -0.07f }, Vector3{ 0.32f, 1.68f, -0.07f }, Vector3{ 0, 1.98f, -0.07f },
                   rgb( 20, 20, 20 ) );
    }
    MeshBuilder &bump = m_jumpSign[2];
    bump.tube( Vector3{ 0, 0, 0 }, Vector3{ 0, 1.5f, 0 }, 0.07f, 5, rgb( 120, 120, 128 ) );
    bump.quad( Vector3{ 0.75f, 2.25f, -0.04f }, Vector3{ 0, 1.5f, -0.04f }, Vector3{ -0.75f, 2.25f, -0.04f },
               Vector3{ 0, 3.0f, -0.04f }, rgb( 20, 20, 20 ), Mat{ 0.15f, 0.0f } );
    bump.quad( Vector3{ 0.66f, 2.25f, -0.05f }, Vector3{ 0, 1.59f, -0.05f }, Vector3{ -0.66f, 2.25f, -0.05f },
               Vector3{ 0, 2.91f, -0.05f }, rgb( 245, 196, 20 ), Mat{ 0.3f, 0.0f } );
    bump.tri( Vector3{ 0.35f, 2.05f, -0.06f }, Vector3{ -0.35f, 2.05f, -0.06f }, Vector3{ 0, 2.4f, -0.06f },
              rgb( 20, 20, 20 ) );
}

namespace
{

/**
 * @brief A colour from "RRGGBB".
 * @param[in] hex  the digits
 * @return the colour
 */
Color hexColor( const std::string &hex )
{
    const unsigned v = static_cast<unsigned>( std::strtoul( hex.c_str(), nullptr, 16 ) );
    return rgb( static_cast<int>( v >> 16 ), static_cast<int>( ( v >> 8 ) & 255 ), static_cast<int>( v & 255 ) );
}

/**
 * @brief Builds a flag from its description (Countries.cpp) on a pole; the cloth faces -z and +z.
 * @param[out] m     where the triangles go
 * @param[in]  spec  the flag
 */
void buildFlag( MeshBuilder &m, const char *spec )
{
    const float              W = 1.5f, H = 1.0f, X0 = 0.08f, Y0 = 5.4f;   // the cloth, its hoist at the pole
    std::vector<std::string> t;
    for ( const char *p = spec; *p; )
    {
        while ( *p == ' ' ) ++p;
        const char *e = p;
        while ( *e && *e != ' ' ) ++e;
        if ( e > p ) t.emplace_back( p, static_cast<size_t>( e - p ) );
        p = e;
    }
    int layer = 0;
    // A shape in cloth coordinates (u across from the hoist, v up), on both faces; models face +x to the left, so the
    // hoist (next to the pole) is at +x and the fly towards -x.
    auto vtx = [&]( float u, float v, float side )
    { return Vector3{ X0 - u * W, Y0 + v * H, side * ( 0.012f + 0.002f * static_cast<float>( layer ) ) }; };
    auto poly = [&]( const std::vector<Vector2> &pts, Color c )
    {
        for ( size_t i = 1; i + 1 < pts.size(); ++i )
        {
            m.tri( vtx( pts[0].x, pts[0].y, -1.0f ), vtx( pts[i].x, pts[i].y, -1.0f ),
                   vtx( pts[i + 1].x, pts[i + 1].y, -1.0f ), c, Mat{ 0.15f, 0.0f } );
            m.tri( vtx( pts[0].x, pts[0].y, 1.0f ), vtx( pts[i + 1].x, pts[i + 1].y, 1.0f ),
                   vtx( pts[i].x, pts[i].y, 1.0f ), c, Mat{ 0.15f, 0.0f } );
        }
        ++layer;
    };
    auto rect = [&]( float u0, float v0, float u1, float v1, Color c )
    { poly( { { u0, v0 }, { u1, v0 }, { u1, v1 }, { u0, v1 } }, c ); };
    auto disc = [&]( float u, float v, float r, Color c, float hole = 0.0f )
    {
        std::vector<Vector2> pts;
        const int            n = 18;
        if ( hole <= 0.0f )
        {
            for ( int i = 0; i < n; ++i )
            {
                const float a = Tau * static_cast<float>( i ) / n;
                pts.push_back( Vector2{ u + std::cos( a ) * r * H / W, v + std::sin( a ) * r } );
            }
            poly( pts, c );
            return;
        }
        for ( int i = 0; i < n; ++i )
        {
            const float a0 = Tau * static_cast<float>( i ) / n, a1 = Tau * static_cast<float>( i + 1 ) / n;
            poly( { { u + std::cos( a0 ) * r * H / W, v + std::sin( a0 ) * r },
                    { u + std::cos( a1 ) * r * H / W, v + std::sin( a1 ) * r },
                    { u + std::cos( a1 ) * hole * H / W, v + std::sin( a1 ) * hole },
                    { u + std::cos( a0 ) * hole * H / W, v + std::sin( a0 ) * hole } },
                  c );
            --layer;
        }
        ++layer;
    };
    auto band = [&]( Vector2 a, Vector2 b, float thick, Color c )
    {
        // A straight band of the given thickness (in heights) from a to b, in metres so it keeps its width.
        const Vector2 d = Vector2Normalize( Vector2{ ( b.x - a.x ) * W, ( b.y - a.y ) * H } );
        const Vector2 n = { -d.y * thick * 0.5f / W, d.x * thick * 0.5f / H };
        poly(
            { { a.x + n.x, a.y + n.y }, { b.x + n.x, b.y + n.y }, { b.x - n.x, b.y - n.y }, { a.x - n.x, a.y - n.y } },
            c );
    };
    auto unionJack = [&]( float u0, float v0, float u1, float v1 )
    {
        rect( u0, v0, u1, v1, rgb( 1, 33, 105 ) );
        const float k = ( v1 - v0 );
        band( { u0, v0 }, { u1, v1 }, 0.2f * k, rgb( 255, 255, 255 ) );
        band( { u0, v1 }, { u1, v0 }, 0.2f * k, rgb( 255, 255, 255 ) );
        band( { u0, v0 }, { u1, v1 }, 0.07f * k, rgb( 200, 16, 46 ) );
        band( { u0, v1 }, { u1, v0 }, 0.07f * k, rgb( 200, 16, 46 ) );
        rect( u0, ( v0 + v1 ) * 0.5f - 0.17f * k, u1, ( v0 + v1 ) * 0.5f + 0.17f * k, rgb( 255, 255, 255 ) );
        rect( ( u0 + u1 ) * 0.5f - 0.17f * k * H / W, v0, ( u0 + u1 ) * 0.5f + 0.17f * k * H / W, v1,
              rgb( 255, 255, 255 ) );
        rect( u0, ( v0 + v1 ) * 0.5f - 0.1f * k, u1, ( v0 + v1 ) * 0.5f + 0.1f * k, rgb( 200, 16, 46 ) );
        rect( ( u0 + u1 ) * 0.5f - 0.1f * k * H / W, v0, ( u0 + u1 ) * 0.5f + 0.1f * k * H / W, v1,
              rgb( 200, 16, 46 ) );
    };
    float  cantonW = 0.45f, cantonH = 0.5f;
    size_t i = 0;
    auto   num = [&]() { return i < t.size() ? std::stof( t[i++] ) : 0.0f; };
    auto   col = [&]() { return i < t.size() ? hexColor( t[i++] ) : rgb( 255, 255, 255 ); };
    // Stripes.
    if ( !t.empty() )
    {
        const bool horizontal = t[0] == "H";
        i = 1;
        std::vector<Color> stripes;
        while ( i < t.size() && t[i][0] != '+' ) stripes.push_back( col() );
        const float n = static_cast<float>( std::max<size_t>( 1, stripes.size() ) );
        for ( size_t k = 0; k < stripes.size(); ++k )
        {
            const float a = static_cast<float>( k ) / n, b = static_cast<float>( k + 1 ) / n;
            if ( horizontal )
                rect( 0.0f, 1.0f - b, 1.0f, 1.0f - a, stripes[k] );
            else
                rect( a, 0.0f, b, 1.0f, stripes[k] );
        }
        layer = 1;
    }
    // Decorations.
    while ( i < t.size() )
    {
        const std::string op = t[i++];
        if ( op == "+D" )
        {
            const Color c = col();
            disc( 0.5f, 0.5f, num(), c );
        }
        else if ( op == "+DH" )
        {
            const Color c = col();
            disc( 0.42f, 0.5f, num(), c );
        }
        else if ( op == "+O" )
        {
            const Color c = col();
            const float r = num();
            disc( 0.5f, 0.5f, r, c, r * 0.72f );
        }
        else if ( op == "+T" )
        {
            const Color c = col();
            const float d = num();
            poly( { { 0.0f, 0.0f }, { d, 0.5f }, { 0.0f, 1.0f } }, c );
        }
        else if ( op == "+K" )
        {
            const Color c = col();
            cantonW = num();
            cantonH = num();
            rect( 0.0f, 1.0f - cantonH, cantonW, 1.0f, c );
        }
        else if ( op == "+KD" )
        {
            const Color c = col();
            disc( cantonW * 0.5f, 1.0f - cantonH * 0.5f, num(), c );
        }
        else if ( op == "+KX" )
        {
            const Color c = col();
            const float th = num();
            rect( 0.0f, 1.0f - cantonH * 0.5f - th * 0.5f, cantonW, 1.0f - cantonH * 0.5f + th * 0.5f, c );
            rect( cantonW * 0.5f - th * 0.5f * H / W, 1.0f - cantonH, cantonW * 0.5f + th * 0.5f * H / W, 1.0f, c );
        }
        else if ( op == "+N" || op == "+X" )
        {
            const Color c = col();
            const float th = num(), u = op == "+N" ? 0.36f : 0.5f;
            rect( 0.0f, 0.5f - th * 0.5f, 1.0f, 0.5f + th * 0.5f, c );
            rect( u - th * 0.5f * H / W, 0.0f, u + th * 0.5f * H / W, 1.0f, c );
        }
        else if ( op == "+S" )
        {
            const Color c = col();
            const float th = num();
            band( { 0.0f, 0.0f }, { 1.0f, 1.0f }, th, c );
            band( { 0.0f, 1.0f }, { 1.0f, 0.0f }, th, c );
        }
        else if ( op == "+HB" )
        {
            const Color c = col();
            rect( 0.0f, 0.0f, num(), 1.0f, c );
        }
        else if ( op == "+VB" )
        {
            const Color c = col();
            const float w = num();
            rect( 0.5f - w * 0.5f, 0.0f, 0.5f + w * 0.5f, 1.0f, c );
        }
        else if ( op == "+DB" )
        {
            const Color c = col();
            band( { 0.0f, 0.0f }, { 1.0f, 1.0f }, num(), c );
        }
        else if ( op == "+DIA" )
        {
            const Color c = col();
            poly( { { 0.08f, 0.5f }, { 0.5f, 0.08f }, { 0.92f, 0.5f }, { 0.5f, 0.92f } }, c );
        }
        else if ( op == "+Q" )
        {
            const Color a = col(), b = col(), c = col(), d = col();
            rect( 0.0f, 0.5f, 0.5f, 1.0f, a );
            --layer;
            rect( 0.5f, 0.5f, 1.0f, 1.0f, b );
            --layer;
            rect( 0.0f, 0.0f, 0.5f, 0.5f, c );
            --layer;
            rect( 0.5f, 0.0f, 1.0f, 0.5f, d );
        }
        else if ( op == "+R" )
        {
            const Color c = col();
            const float w = num(), h = num();
            rect( 0.5f - w * 0.5f, 0.5f - h * 0.5f, 0.5f + w * 0.5f, 0.5f + h * 0.5f, c );
        }
        else if ( op == "+UJ" )
        {
            cantonW = 0.5f;
            cantonH = 0.5f;
            unionJack( 0.0f, 0.5f, 0.5f, 1.0f );
        }
    }
    // The pole and its finial.
    m.cylinder( Vector3{ X0 + 0.05f, 0, 0 }, 0.06f, 0.045f, Y0 + H + 0.3f, 6, rgb( 225, 228, 232 ), Mat{ 0.0f, 0.5f } );
    m.blob( Vector3{ X0 + 0.05f, Y0 + H + 0.35f, 0 }, Vector3{ 0.08f, 0.08f, 0.08f }, rgb( 214, 170, 60 ), 31, 0.0f );
}

}   // namespace

void buildPlaceSign( MeshBuilder &out, std::string_view text, int style, float cap, float lift, bool posts,
                     const ScriptName *local )
{
    static const Color boards[6] = { rgb( 244, 244, 240 ), rgb( 255, 204, 0 ), rgb( 244, 244, 240 ), rgb( 0, 72, 160 ),
                                     rgb( 0, 112, 66 ),     rgb( 104, 68, 40 ) };   // the last: a park's
    static const Color inks[6] = { rgb( 20, 20, 22 ),    rgb( 20, 20, 22 ),    rgb( 20, 20, 22 ), rgb( 250, 250, 250 ),
                                   rgb( 250, 250, 250 ), rgb( 248, 232, 190 ) };
    static const Color frames[6] = { rgb( 20, 20, 22 ),    rgb( 20, 20, 22 ),    rgb( 214, 30, 36 ), rgb( 250, 250, 250 ),
                                     rgb( 250, 250, 250 ), rgb( 222, 196, 140 ) };
    const int          s = std::clamp( style, 0, 5 );
    std::vector<std::pair<Vector2, Vector2>> lines;
    const float                              w = textStrokes( text, lines ) * cap;
    // A name in the country's own script stands above the Latin one, as on its bilingual signs, its letters a little
    // taller than the Latin capitals whatever share of the em they fill.
    const float em =
        local ? std::clamp( cap * 1.15f / std::max( 0.1f, local->m_high - local->m_low ), cap * 1.1f, cap * 2.2f )
              : cap;
    const float lw = local ? local->m_width * em : 0.0f;
    const float above = local ? ( local->m_high - local->m_low ) * em + cap * 0.55f : 0.0f;
    const float hw = std::max( w, lw ) * 0.5f + cap * 0.9f, h = cap * 2.2f + above, y = lift + h * 0.5f;
    if ( posts )
        for ( float x : { -hw * 0.7f, hw * 0.7f } )
            out.box( Vector3{ x, lift * 0.5f + 0.1f, 0.04f }, Vector3{ 0.05f, lift * 0.5f + 0.1f, 0.05f },
                     rgb( 140, 142, 148 ) );
    out.box( Vector3{ 0, y, 0 }, Vector3{ hw, h * 0.5f, 0.03f }, frames[s], Mat{ 0.2f, 0.0f } );
    const float inset = s == 2 ? cap * 0.22f : cap * 0.1f;
    out.quad( Vector3{ hw - inset, y - h * 0.5f + inset, -0.035f },
              Vector3{ -hw + inset, y - h * 0.5f + inset, -0.035f },
              Vector3{ -hw + inset, y + h * 0.5f - inset, -0.035f },
              Vector3{ hw - inset, y + h * 0.5f - inset, -0.035f }, boards[s], Mat{ 0.22f, 0.0f } );
    // The letters, read left to right by the driver (whose left is +x).
    auto ink = [&]( const std::vector<std::pair<Vector2, Vector2>> &strokes, Vector3 origin, float scale, float thick )
    {
        for ( const auto &[a, b] : strokes )
        {
            const Vector3 p = { origin.x - a.x * scale, origin.y + a.y * scale, origin.z },
                          q = { origin.x - b.x * scale, origin.y + b.y * scale, origin.z };
            Vector3       d = Vector3Subtract( q, p );
            const float   len = Vector3Length( d );
            d = len > 1e-4f ? Vector3Scale( d, 1.0f / len ) : Vector3{ 1, 0, 0 };
            const Vector3 n = { -d.y * thick * 0.5f, d.x * thick * 0.5f, 0 };
            const Vector3 p0 = Vector3Subtract( Vector3Subtract( p, n ), Vector3Scale( d, thick * 0.4f ) ),
                          p1 = Vector3Add( Vector3Subtract( q, n ), Vector3Scale( d, thick * 0.4f ) );
            const Vector3 p2 = Vector3Add( Vector3Add( q, n ), Vector3Scale( d, thick * 0.4f ) ),
                          p3 = Vector3Subtract( Vector3Add( p, n ), Vector3Scale( d, thick * 0.4f ) );
            out.quad( p0, p1, p2, p3, inks[s], Mat{ 0.25f, 0.0f } );
            out.quad( p3, p2, p1, p0, inks[s], Mat{ 0.25f, 0.0f } );
        }
    };
    const float base = lift + cap * 0.6f;
    ink( lines, Vector3{ w * 0.5f, base, -0.04f }, cap, cap * 0.15f );
    if ( local )
        ink( local->m_lines, Vector3{ lw * 0.5f, base + cap * 1.55f - local->m_low * em, -0.04f }, em, em * 0.08f );
}

void buildSpeedSign( MeshBuilder &out, int limit, bool board )
{
    // Strokes of text centred at (0, y), facing -z, read by the driver (whose left is +x).
    auto write = [&]( std::string_view text, float y, float cap, Color ink )
    {
        std::vector<std::pair<Vector2, Vector2>> lines;
        const float                              w = textStrokes( text, lines ) * cap, thick = cap * 0.17f;
        const Vector3                            origin = { w * 0.5f, y - cap * 0.5f, -0.045f };
        for ( const auto &[a, b] : lines )
        {
            const Vector3 p = { origin.x - a.x * cap, origin.y + a.y * cap, origin.z },
                          q = { origin.x - b.x * cap, origin.y + b.y * cap, origin.z };
            Vector3       d = Vector3Subtract( q, p );
            const float   len = Vector3Length( d );
            d = len > 1e-4f ? Vector3Scale( d, 1.0f / len ) : Vector3{ 1, 0, 0 };
            const Vector3 n = { -d.y * thick * 0.5f, d.x * thick * 0.5f, 0 };
            const Vector3 p0 = Vector3Subtract( Vector3Subtract( p, n ), Vector3Scale( d, thick * 0.4f ) ),
                          p1 = Vector3Add( Vector3Subtract( q, n ), Vector3Scale( d, thick * 0.4f ) );
            const Vector3 p2 = Vector3Add( Vector3Add( q, n ), Vector3Scale( d, thick * 0.4f ) ),
                          p3 = Vector3Subtract( Vector3Add( p, n ), Vector3Scale( d, thick * 0.4f ) );
            out.quad( p0, p1, p2, p3, ink, Mat{ 0.2f, 0.0f } );
            out.quad( p3, p2, p1, p0, ink, Mat{ 0.2f, 0.0f } );
        }
    };
    const Color       white = rgb( 246, 246, 242 ), black = rgb( 20, 20, 22 ), red = rgb( 214, 30, 36 ),
                      grey = rgb( 140, 142, 148 );
    const std::string number = std::to_string( limit );
    if ( board )
    {
        out.box( Vector3{ 0, 1.1f, 0.03f }, Vector3{ 0.05f, 1.1f, 0.05f }, grey );
        out.box( Vector3{ 0, 2.6f, 0 }, Vector3{ 0.36f, 0.46f, 0.025f }, black, Mat{ 0.2f, 0.0f } );
        out.box( Vector3{ 0, 2.6f, -0.005f }, Vector3{ 0.33f, 0.43f, 0.025f }, white, Mat{ 0.22f, 0.0f } );
        write( "SPEED", 2.9f, 0.09f, black );
        write( "LIMIT", 2.75f, 0.09f, black );
        write( number, 2.42f, 0.26f, black );
        return;
    }
    out.box( Vector3{ 0, 1.1f, 0.03f }, Vector3{ 0.05f, 1.1f, 0.05f }, grey );
    const int   n = 20;
    const float y = 2.45f;
    for ( int k = 0; k < n; ++k )
    {
        const float a0 = Tau * static_cast<float>( k ) / static_cast<float>( n ),
                    a1 = Tau * static_cast<float>( k + 1 ) / static_cast<float>( n );
        auto at = [&]( float r, float a, float z ) { return Vector3{ std::cos( a ) * r, y + std::sin( a ) * r, z }; };
        out.quad( at( 0.42f, a0, -0.03f ), at( 0.42f, a1, -0.03f ), at( 0.33f, a1, -0.03f ), at( 0.33f, a0, -0.03f ),
                  red, Mat{ 0.2f, 0.0f } );
        out.tri( Vector3{ 0, y, -0.03f }, at( 0.33f, a0, -0.03f ), at( 0.33f, a1, -0.03f ), white, Mat{ 0.22f, 0.0f } );
        out.quad( at( 0.42f, a1, 0.0f ), at( 0.42f, a0, 0.0f ), Vector3{ 0, y, 0.0f }, Vector3{ 0, y, 0.0f }, grey );
    }
    write( number, y, number.size() > 2 ? 0.2f : 0.26f, black );
}

void buildForkSign( MeshBuilder &out, std::string_view left, std::string_view right, float halfWidth )
{
    const Color steel = rgb( 140, 142, 148 );
    const float span = halfWidth + 2.2f, top = 7.4f;
    for ( float x : { -span, span } )
        out.box( Vector3{ x, top * 0.5f, 0.3f }, Vector3{ 0.2f, top * 0.5f, 0.2f }, steel );
    out.box( Vector3{ 0, top - 0.25f, 0.3f }, Vector3{ span, 0.18f, 0.12f }, steel );
    out.box( Vector3{ 0, top - 1.6f, 0.3f }, Vector3{ span, 0.12f, 0.1f }, steel );
    for ( int k = 0; k < 2; ++k )
    {
        // Each board over its carriageway (the driver's left is +x), the arrow on the side it turns to.
        const std::string text = k == 0 ? "< " + std::string( left ) : std::string( right ) + " >";
        std::vector<std::pair<Vector2, Vector2>> lines;
        const float                              room = halfWidth - 0.6f;
        const float                              cap = std::min( 0.6f, room / ( textStrokes( text, lines ) + 1.8f ) );
        MeshBuilder                              board;
        buildPlaceSign( board, text, 4, cap, top - 0.4f - cap * 2.2f, false );
        out.append( board, Vector3{ ( k == 0 ? 1.0f : -1.0f ) * halfWidth * 0.5f, 0, 0 }, 0.0f, 1.0f );
    }
}

const Mesh &Models::playerCar( int car, int paint, bool far ) const
{
    Mesh &m = m_playerCars[static_cast<size_t>( car )][static_cast<size_t>( paint )][far ? 1 : 0];
    if ( m.vaoId == 0 )
    {
        const Color colour = PaintColors[paint], keys[3] = { colour, colour, colour };
        MeshBuilder out;
        out.append( m_carShapes[static_cast<size_t>( car )][far ? 1 : 0], Vector3{ 0, 0, 0 }, 0.0f, 1.0f, 1.0f, keys );
        m = out.upload();
    }
    return m;
}

void Models::buildVehicles()
{
    // Each car's shape is built once in a key colour and painted over for every paint: the same triangles.
    const Color key = keyA( 1.0f );
    auto        painted = []( const MeshBuilder &src, Color paint )
    {
        const Color keys[3] = { paint, paint, paint };
        MeshBuilder out;
        out.append( src, Vector3{ 0, 0, 0 }, 0.0f, 1.0f, 1.0f, keys );
        return out;
    };
    std::vector<MeshBuilder> own( static_cast<size_t>( CarCount ) * 2 );   // up close and from afar, car by car
    inParallel( own.size(),
                [&]( size_t i )
                {
                    buildCar( own[i], playerShape( static_cast<int>( i / 2 ) ), key,
                              i % 2 ? CarDetailE::FAR : CarDetailE::NEAR );
                } );
    for ( int car = 0; car < CarCount; ++car )
    {
        MeshBuilder &near = own[static_cast<size_t>( car ) * 2], &far = own[static_cast<size_t>( car ) * 2 + 1];
        near.tagWheels();
        far.tagWheels();
        m_carShapes[static_cast<size_t>( car )] = { std::move( near ), std::move( far ) };
    }

    startMark( "  player cars" );
    uploadParts();
    // Traffic: hatchback, saloon, van and lorry in everyday paints.
    const Color paints[8] = { rgb( 150, 150, 156 ), rgb( 40, 44, 52 ),  rgb( 120, 30, 34 ),  rgb( 34, 70, 120 ),
                              rgb( 220, 220, 224 ), rgb( 60, 100, 70 ), rgb( 180, 140, 60 ), rgb( 96, 60, 110 ) };
    const CarShape everyday[3] = { hatchShape(), saloonShape(), vanShape() };
    MeshBuilder    templates[3][3];   // up close, parked, from afar
    MeshBuilder    standing[3];       // from afar with wheels that stay still: baked into the world
    m_parkedBodies.assign( static_cast<size_t>( BodyE::COUNT ) * 2, {} );   // the regions' parked cars, along with these
    inParallel( 9 + m_parkedBodies.size(),
                [&]( size_t i )
                {
                    if ( i >= 9 )
                    {
                        const size_t k = i - 9;
                        buildEveryday( m_parkedBodies[k], static_cast<BodyE>( k / 2 ),
                                       k % 2 ? CarDetailE::FAR : CarDetailE::PARKED );
                        return;
                    }
                    const CarDetailE d = i % 3 == 0 ? CarDetailE::NEAR : i % 3 == 1 ? CarDetailE::PARKED : CarDetailE::FAR;
                    buildCar( templates[i / 3][i % 3], everyday[i / 3], key, d );
                } );
    m_parkedSizes.assign( static_cast<size_t>( BodyE::COUNT ), Vector2{ 0.0f, 0.0f } );
    for ( size_t b = 0; b < m_parkedSizes.size(); ++b )
    {
        float       x = 0.0f, lo = 0.0f, hi = 0.0f;
        const auto &v = m_parkedBodies[b * 2].positions();
        for ( size_t i = 0; i + 2 < v.size(); i += 3 )
        {
            if ( v[i + 1] < 0.9f ) x = std::max( x, std::abs( v[i] ) );
            lo = std::min( lo, v[i + 2] );
            hi = std::max( hi, v[i + 2] );
        }
        m_parkedSizes[b] = { 2.0f * x, hi - lo };
    }
    m_parkedEnds.clear();
    for ( size_t b = 0; b < m_parkedSizes.size(); ++b ) m_parkedEnds.push_back( plateEnds( m_parkedBodies[b * 2] ) );
    for ( int kind = 0; kind < 3; ++kind )
    {
        standing[kind] = templates[kind][2];
        templates[kind][0].tagWheels();
        templates[kind][2].tagWheels();
    }
    // The parked ones of every paint share one model in the key colours, painted as the chunk is baked.
    std::shared_ptr<const MeshBuilder> parkedShape[2], standingShape[2];
    for ( int kind = 0; kind < 2; ++kind )
    {
        templates[kind][1].shrink();
        parkedShape[kind] = std::make_shared<const MeshBuilder>( templates[kind][1] );
        standing[kind].shrink();
        standingShape[kind] = std::make_shared<const MeshBuilder>( standing[kind] );
    }
    for ( int p = 0; p < 8; ++p )
    {
        for ( int kind = 0; kind < 3; ++kind )
        {
            const Color paint = paints[( p + kind * 3 ) % 8];
            if ( kind < 2 )
                m_parked.push_back( { parkedShape[kind], standingShape[kind], kind == 0 ? 3.9f : 4.6f, 1.76f, 0, {}, true, paint } );
            VehicleModel vm;
            vm.m_mesh = painted( templates[kind][0], paint ).upload();
            vm.m_far = painted( templates[kind][2], paint ).upload();
            vm.m_length = kind == 0 ? 3.9f : kind == 1 ? 4.6f : 4.9f;
            vm.m_width = kind == 2 ? 1.9f : 1.76f;
            m_traffic.push_back( vm );
        }
    }
    const Color trailers[4] = { rgb( 230, 230, 230 ), rgb( 190, 40, 40 ), rgb( 40, 90, 160 ), rgb( 220, 170, 40 ) };
    for ( int p = 0; p < 4; ++p )
    {
        MeshBuilder mb, far;
        const Color cab = paints[( p * 3 + 1 ) % 8];
        buildSemi( mb, cab, trailers[p], CarDetailE::NEAR );
        buildSemi( far, cab, trailers[p], CarDetailE::FAR );
        VehicleModel vm;
        mb.tagWheels();
        far.tagWheels();
        vm.m_mesh = mb.upload();
        vm.m_far = far.upload();
        vm.m_length = 10.0f;
        vm.m_width = 2.5f;
        vm.m_truck = true;
        m_traffic.push_back( vm );
    }

    // ---- Regional vehicles ------------------------------------------------------------------------------------------
    auto addVehicle = [&]( MeshBuilder &mb, float length, float width, uint32_t fleets, uint8_t where, float pace,
                           bool truck, MeshBuilder *far = nullptr, const MeshBuilder *parked = nullptr )
    {
        // What a region drives parks along its streets too (not its lorries, buses and tractors, nor its scooters, whose
        // riders sit on them).
        if ( !truck && pace >= 0.5f && length <= 5.6f && width >= 1.2f && fleets != 0 )
        {
            auto kept = []( MeshBuilder m )
            {
                m.shrink();
                return std::make_shared<const MeshBuilder>( std::move( m ) );
            };
            m_parked.push_back( { kept( parked ? *parked : mb ), kept( far ? *far : mb.simplified( 0.55f ) ), length, width, fleets } );
        }
        VehicleModel vm;
        mb.tagWheels();
        vm.m_mesh = mb.upload();
        if ( far )
        {
            far->tagWheels();
            vm.m_far = far->upload();
        }
        vm.m_length = length;
        vm.m_width = width;
        vm.m_fleets = fleets;
        vm.m_where = where;
        vm.m_pace = pace;
        vm.m_truck = truck;
        m_traffic.push_back( vm );
    };
    auto addRegional = [&]( bool second )
    {
        const std::vector<VehicleSpec> specs = regionalVehicles( second );
        std::vector<MeshBuilder>       made( specs.size() * 3 );   // up close, from afar, parked
        auto                           parksAs = []( const VehicleSpec &v )
        { return !v.m_truck && v.m_pace >= 0.5f && v.m_length <= 5.6f && v.m_width >= 1.2f && v.m_fleets != 0; };
        inParallel( made.size(),
                    [&]( size_t i )
                    {
                        const VehicleSpec &v = specs[i / 3];
                        if ( i % 3 < 2 || parksAs( v ) )
                            v.m_build( made[i], i % 3 == 0   ? CarDetailE::NEAR
                                                : i % 3 == 1 ? CarDetailE::FAR
                                                             : CarDetailE::PARKED );
                    } );
        for ( size_t i = 0; i < specs.size(); ++i )
        {
            const VehicleSpec &v = specs[i];
            addVehicle( made[i * 3], v.m_length, v.m_width, v.m_fleets, v.m_where, v.m_pace, v.m_truck, &made[i * 3 + 1],
                        parksAs( v ) ? &made[i * 3 + 2] : nullptr );
            m_traffic.back().m_plateKind = plateKindOf( v.m_name );
            m_traffic.back().m_harvest = std::string_view( v.m_name ) == "harvest tractor";
            m_traffic.back().m_tractor = v.m_tractor;
            m_traffic.back().m_paint = v.m_paint;
        }
    };
    startMark( "  everyday traffic" );
    addRegional( false );
    addRegional( true );
    // What drives over the ice (PisteFleet.cpp).
    for ( const IceSpec &ice : pisteVehicles() )
    {
        const VehicleSpec &v = ice.m_spec;
        MeshBuilder        near, far;
        v.m_build( near, CarDetailE::NEAR );
        v.m_build( far, CarDetailE::FAR );
        addVehicle( near, v.m_length, v.m_width, 0u, 0, v.m_pace, v.m_truck, &far );
        m_traffic.back().m_ice = static_cast<int8_t>( ice.m_ice );
    }
    startMark( "  regional vehicles" );

    // ---- Animals that cross the road ---------------------------------------------------------------------------
    const std::pair<PropKindE, Vector2> beasts[] = {
        { PropKindE::COW, { 2.2f, 0.8f } },      { PropKindE::SHEEP, { 1.3f, 0.6f } },
        { PropKindE::HORSE, { 2.2f, 0.7f } },    { PropKindE::CAMEL, { 2.6f, 0.9f } },
        { PropKindE::ELEPHANT, { 4.5f, 2.0f } }, { PropKindE::GIRAFFE, { 3.0f, 1.2f } },
        { PropKindE::ZEBRA, { 2.2f, 0.7f } },    { PropKindE::KANGAROO, { 1.4f, 0.6f } },
        { PropKindE::LLAMA, { 1.6f, 0.6f } },    { PropKindE::BISON, { 3.0f, 1.2f } },
        { PropKindE::MOOSE, { 3.0f, 1.0f } },    { PropKindE::REINDEER, { 1.8f, 0.7f } },
        { PropKindE::YAK, { 2.4f, 1.0f } }
    };
    for ( const auto &[kind, size] : beasts )
    {
        const MeshBuilder &src = prop( kind, 0 );
        if ( src.triangleCount() == 0 ) continue;
        MeshBuilder mb;
        mb.append( src, Vector3{ 0, 0, 0 }, 0.0f, 1.0f );
        VehicleModel vm;
        mb.tagWheels();
        vm.m_mesh = mb.upload();
        vm.m_length = size.x;
        vm.m_width = size.y;
        vm.m_animal = kind;
        vm.m_fleets = ~0u;
        m_traffic.push_back( vm );
    }

    // ---- And the parks' roaming animals ("roam"), which cross like them ----------------------------------------
    m_roamModel.clear();
    std::vector<const RoamRule *> roaming;   // one of each species, in the places' order
    std::unordered_set<std::string> seen;
    for ( int b = 0; b < biomeCount(); ++b )
        for ( const RoamRule &r : biomeDef( static_cast<BiomeE>( b ) ).m_roam )
            if ( seen.insert( r.m_species ).second ) roaming.push_back( &r );
    std::vector<MeshBuilder> shapes( roaming.size() );
    std::vector<char>        sound( roaming.size(), 0 );
    inParallel( roaming.size(),
                [&]( size_t i )
                {
                    AnimalSpec spec;
                    spec.m_kind = roaming[i]->m_species;
                    spec.m_pose = AnimalPoseE::WALK;
                    sound[i] = buildAnimal( shapes[i], spec, AnimalDetailE::NEAR ) ? 1 : 0;
                } );
    for ( size_t i = 0; i < roaming.size(); ++i )
    {
        if ( !sound[i] ) continue;
        const RoamRule &r = *roaming[i];
        const Vector3   e = shapes[i].extent();
        VehicleModel    vm;
        vm.m_mesh = shapes[i].upload();
        vm.m_length = std::max( 0.5f, e.z * 2.0f );
        vm.m_width = std::max( 0.4f, e.x * 2.0f );
        vm.m_animal = PropKindE::LANDMARK;
        vm.m_fleets = ~0u;
        vm.m_pace = r.m_gait == GaitE::RUN ? 3.5f : 1.4f;
        m_roamModel.emplace( r.m_species, static_cast<int>( m_traffic.size() ) );
        m_traffic.push_back( vm );
    }

    startMark( "  animals" );
    buildCreatures();
    startMark( "  creatures" );
    for ( ParkedModel &pm : m_parked ) pm.m_ends = plateEnds( *pm.m_full );

    // ---- The speed camera --------------------------------------------------------------------------------------
    {
        // The camera: a grey box on a post, its lens and flash towards the traffic.
        MeshBuilder &m = m_camera;
        m.box( Vector3{ 0, 1.3f, 0 }, Vector3{ 0.07f, 1.3f, 0.07f }, rgb( 120, 122, 128 ) );
        m.box( Vector3{ 0, 2.9f, 0 }, Vector3{ 0.28f, 0.3f, 0.3f }, rgb( 150, 152, 156 ) );
        m.box( Vector3{ 0.08f, 2.95f, -0.31f }, Vector3{ 0.08f, 0.08f, 0.02f }, rgb( 20, 22, 26 ), Mat{ 0.0f, 0.8f } );
        m.box( Vector3{ -0.12f, 2.95f, -0.31f }, Vector3{ 0.06f, 0.1f, 0.02f }, rgb( 230, 230, 236 ),
               Mat{ 0.3f, 0.0f } );
    }

    // ---- Flags and the border post -----------------------------------------------------------------------------
    buildFlags();
    {
        MeshBuilder &m = m_borderPost;
        m.box( Vector3{ 0, 1.3f, 0 }, Vector3{ 1.2f, 1.3f, 1.4f }, rgb( 236, 236, 230 ) );
        m.box( Vector3{ 0, 2.75f, 0 }, Vector3{ 1.5f, 0.15f, 1.7f }, rgb( 40, 70, 140 ) );
        m.quad( Vector3{ 1.21f, 1.2f, -0.9f }, Vector3{ 1.21f, 1.2f, 0.9f }, Vector3{ 1.21f, 2.1f, 0.9f },
                Vector3{ 1.21f, 2.1f, -0.9f }, rgb( 30, 40, 60 ), Glass );
        // The canopy over the lane, and the barrier, raised.
        for ( float z : { -2.4f, 2.4f } )
            m.box( Vector3{ 1.6f, 2.6f, z }, Vector3{ 0.12f, 2.6f, 0.12f }, rgb( 200, 202, 206 ) );
        m.box( Vector3{ 5.0f, 5.3f, 0 }, Vector3{ 3.6f, 0.2f, 2.8f }, rgb( 236, 236, 230 ) );
        m.box( Vector3{ 5.0f, 5.05f, 0 }, Vector3{ 3.6f, 0.06f, 2.8f }, rgb( 255, 240, 200 ), Mat{ 0.8f, 0.0f } );
        m.box( Vector3{ 1.5f, 0.55f, -3.2f }, Vector3{ 0.18f, 0.55f, 0.18f }, rgb( 60, 60, 64 ) );
        for ( int k = 0; k < 6; ++k )
        {
            const float   a = 1.25f, t0 = 0.6f * k, t1 = t0 + 0.6f;
            const Vector3 p0 = { 1.5f + std::cos( a ) * t0, 1.0f + std::sin( a ) * t0, -3.2f },
                          p1 = { 1.5f + std::cos( a ) * t1, 1.0f + std::sin( a ) * t1, -3.2f };
            m.tube( p0, p1, 0.06f, 5, k % 2 ? rgb( 250, 250, 250 ) : rgb( 210, 30, 30 ) );
        }
    }

    // Road works, in every country's shapes (Works.h).
    auto made = []( auto build )
    {
        MeshBuilder mb;
        build( mb );
        return mb.upload();
    };
    for ( int k = 0; k < WorksLines; ++k )
        for ( int v = 0; v < worksVariants( static_cast<WorksLineE>( k ) ); ++v )
            m_worksLine[k][v] = made( [&]( MeshBuilder &mb ) { buildWorksLine( mb, static_cast<WorksLineE>( k ), v ); } );
    for ( int k = 0; k < WorksSigns; ++k )
        for ( int dir = 0; dir < 2; ++dir )
            m_worksSign[k][dir] =
                made( [&]( MeshBuilder &mb ) { buildWorksSign( mb, static_cast<WorksSignE>( k ), dir ); } );
    for ( int k = 0; k < WorksMachines; ++k )
        m_worksMachine[k] = made( [&]( MeshBuilder &mb ) { buildWorksMachine( mb, static_cast<WorksMachineE>( k ) ); } );
    m_worksArm = made( []( MeshBuilder &mb ) { buildWorksArm( mb ); } );
    m_worksFlag = made( []( MeshBuilder &mb ) { buildWorksFlag( mb ); } );
    {   // Soft shadow: dark centre, transparent rim.
        MeshBuilder mb;
        const Color inner = { 0, 0, 0, 150 };
        const Color outer = { 0, 0, 0, 0 };
        for ( int i = 0; i < 12; ++i )
        {
            const float   a0 = Tau * static_cast<float>( i ) / 12.0f, a1 = Tau * static_cast<float>( i + 1 ) / 12.0f;
            const Vector3 i0 = { std::cos( a0 ) * 0.38f, 0, std::sin( a0 ) * 0.42f };
            const Vector3 i1 = { std::cos( a1 ) * 0.38f, 0, std::sin( a1 ) * 0.42f };
            const Vector3 o0 = { std::cos( a0 ) * 0.62f, 0, std::sin( a0 ) * 0.58f };
            const Vector3 o1 = { std::cos( a1 ) * 0.62f, 0, std::sin( a1 ) * 0.58f };
            mb.tri3( Vector3{ 0, 0, 0 }, i0, i1, inner, inner, inner );
            mb.tri3( i0, o0, o1, inner, outer, outer );
            mb.tri3( i0, o1, i1, inner, outer, inner );
        }
        m_shadow = mb.upload();
    }
}

void Models::buildFlags()
{
    m_flags.assign( static_cast<size_t>( countryTableSize() ), {} );
    for ( int c = 0; c < countryTableSize(); ++c )
    {
        buildFlag( m_flags[static_cast<size_t>( c )], countryAt( c ).m_flag );
        m_flags[static_cast<size_t>( c )].applySway( 0.45f );   // the flag waves (its pole's top with it, a little)
    }
}

namespace
{

/**
 * @brief A person line as it is from afar: a torso and a head of two boxes (a driver is but a speck there).
 * @param[in] line  a line of a shape
 * @return the line, or for a person its boxes, as the torso's line (the head is lost behind the roof or too small)
 */
std::string personFromAfar( const std::string &line )
{
    const std::vector<std::string> w = splitLine( line, ' ' );
    if ( w.size() < 6 || w.front() != "person" ) return line;
    float       seat = w[5] == "stand" ? 0.8f : 0.45f;
    std::string top = "808080";
    for ( size_t i = 6; i + 1 < w.size(); ++i )
    {
        if ( w[i] == "seat" ) seat = std::strtof( w[i + 1].c_str(), nullptr );
        if ( w[i] == "top" && i + 2 < w.size() ) top = w[i + 2];
    }
    const float y = std::strtof( w[2].c_str(), nullptr ) + seat + 0.38f;
    return "box " + w[1] + " " + std::to_string( y ) + " " + w[3] + " 0.17 0.38 0.13 " + top;
}

}   // namespace

DrivenShape buildDriven( const DataShape &shape, const SignatureShape &sig, size_t paint, bool far, bool bare )
{
    DataShape cut = shape;
    if ( bare )
    {   // Without the people, their load and whatever is strapped on between them and the machine.
        TextLines kept;
        bool      strapped = false;
        for ( std::string_view l : shape.m_lines )
        {
            auto is = [&]( const char *word ) { return l.rfind( word, 0 ) == 0; };
            if ( is( "scooter " ) || is( "motorbike " ) || is( "bicycle " ) ) strapped = false;
            strapped = strapped || is( "person " );
            if ( is( "person " ) || is( "load " ) ) continue;
            if ( !strapped || is( "headlamps " ) || is( "taillamps " ) || is( "tyre " ) ) kept.push_back( l );
        }
        cut.m_lines = std::move( kept );
    }
    if ( far )
    {
        TextLines afar;
        for ( std::string_view l : cut.m_lines ) afar.push_back( personFromAfar( std::string( l ) ) );
        cut.m_lines = std::move( afar );
    }
    MeshBuilder built;
    buildDataShape( built, cut, nullptr, !far, true );

    // Its middle over the origin; its width without mirrors and loads, which stand out high up.
    const std::vector<float> &v = built.positions();
    Vector3                   lo{ 1e9f, 1e9f, 1e9f }, hi{ -1e9f, -1e9f, -1e9f };
    float                     left = 1e9f, right = -1e9f;   // the flanks, below the mirrors
    for ( size_t i = 0; i + 2 < v.size(); i += 3 )
    {
        lo = Vector3Min( lo, { v[i], v[i + 1], v[i + 2] } );
        hi = Vector3Max( hi, { v[i], v[i + 1], v[i + 2] } );
        if ( v[i + 1] < 1.0f ) left = std::min( left, v[i] ), right = std::max( right, v[i] );
    }
    DrivenShape out;
    const float cx = right > left ? 0.5f * ( left + right ) : 0.5f * ( lo.x + hi.x ), cz = 0.5f * ( lo.z + hi.z );
    const float half = std::max( 0.3f, 0.5f * ( right - left ) );
    const Color base = sig.m_paints.empty() ? Color{ 232, 230, 224, 255 }
                                            : sig.m_paints[std::min( paint, sig.m_paints.size() - 1 )];
    const Color keys[3] = { base, Color{ 128, 128, 132, 255 }, Color{ 30, 38, 52, 255 } };
    out.m_shift = { cx, 0.0f, cz };
    out.m_mesh.append( built, Vector3{ -cx, 0.0f, -cz }, 0.0f, 1.0f, 1.0f, keys );
    out.m_length = std::max( 1.6f, hi.z - lo.z );
    out.m_width = std::max( 0.6f, 2.0f * half );
    // A car's body brings its own lamps where its shape ends: a board at the box's corners would stick out.
    // So do a coach's and an open three-wheeler's: holders on them would be black arms in the air.
    const bool car = std::any_of( shape.m_lines.begin(), shape.m_lines.end(),
                                  []( std::string_view l )
                                  {
                                      return l.rfind( "car ", 0 ) == 0 || l.rfind( "carbody ", 0 ) == 0 ||
                                             l.rfind( "coach ", 0 ) == 0 || l.rfind( "tyre 0.001 ", 0 ) == 0;
                                  } );
    if ( !far && !sig.m_twoWheeler && !car )
        fitSignals( out.m_mesh, out.m_length, out.m_width, sig.m_truck ? 1.05f : 0.7f );
    return out;
}

namespace
{

}   // namespace

std::vector<Ride> allRides()
{
    std::vector<Ride> out;
    for ( const auto &[kind, fleet] : rideCombos( everydayData() ) )
        for ( int v = 0; v < RideVariants; ++v ) out.push_back( makeRide( kind, fleet, v ) );
    return out;
}

namespace
{

/** @brief One mesh of a shape that drives: which shape, which paint, far or near, with or without its rider. */
struct SignatureJob
{
    size_t m_sig;     ///< the signature shape
    size_t m_paint;   ///< its paint
    bool   m_far;     ///< the far mesh
    bool   m_bare;    ///< a two-wheeler's without its rider
};

/** @return every mesh of the shapes that drive: a paint's near and far one, a two-wheeler's also without its rider */
std::vector<SignatureJob> signatureJobs()
{
    const auto               &signatures = signatureShapes();
    std::vector<SignatureJob> out;
    for ( size_t s = 0; s < signatures.size(); ++s )
        for ( size_t p = 0; p < std::max<size_t>( 1, signatures[s].m_paints.size() ); ++p )
            for ( int k = 0; k < ( signatures[s].m_twoWheeler ? 4 : 2 ); ++k )
                out.push_back( { s, p, ( k & 1 ) != 0, ( k & 2 ) != 0 } );
    return out;
}

}   // namespace

LateMeshes buildLate()
{
    const std::vector<SignatureJob> wanted = signatureJobs();
    const auto                     &signatures = signatureShapes();
    const std::vector<DataShape>   &all = dataShapes();
    std::vector<DrivenShape>        made( wanted.size() );
    inParallel(
        wanted.size(),
        [&]( size_t k )
        {
            const SignatureJob   &j = wanted[k];
            const SignatureShape &sig = signatures[j.m_sig];
            made[k] = buildDriven( all[static_cast<size_t>( sig.m_shape )], sig, j.m_paint, j.m_far, j.m_bare );
            made[k].m_mesh.tagWheels();
        },
        2 );
    std::vector<MeshBuilder> bodies( static_cast<size_t>( BodyE::COUNT ) * 2 );
    inParallel(
        bodies.size(),
        [&]( size_t i )
        {
            buildEveryday( bodies[i], static_cast<BodyE>( i / 2 ), i % 2 ? CarDetailE::FAR : CarDetailE::NEAR );
            bodies[i].tagWheels();
        },
        2 );
    // The everyday two-wheelers: near, far, and both again without their riders.
    const std::vector<Ride>  rides = allRides();
    std::vector<MeshBuilder> ridden( rides.size() * 4 );
    inParallel(
        ridden.size(),
        [&]( size_t i )
        {
            buildRide( ridden[i], rides[i / 4], i & 1 ? CarDetailE::FAR : CarDetailE::NEAR, ( i & 2 ) == 0 );
            ridden[i].tagWheels();
        },
        2 );
    return { std::move( made ), std::move( bodies ), std::move( ridden ) };
}

std::string modelMemoryReport()
{
    std::string out;
    auto        line = [&]( const char *what, size_t meshes, size_t bytes )
    { out += TextFormat( "%-44s %7zu meshes %9.1f MB\n", what, meshes, static_cast<double>( bytes ) / 1048576.0 ); };
    size_t n = 0, bytes = 0;
    auto   sum = [&]( const MeshBuilder &m )
    {
        n += m.triangleCount() ? 1 : 0;
        bytes += m.bytes();
    };
    auto done = [&]( const char *what )
    {
        line( what, n, bytes );
        n = bytes = 0;
    };

    Models models;
    models.buildPropModels();
    const std::vector<DataShape> &all = dataShapes();
    for ( int which = 0; which < 3; ++which )
        for ( int data = 0; data < 2; ++data )
        {
            for ( int k = 0; k < static_cast<int>( PropKindE::COUNT ); ++k )
            {
                const auto   kind = static_cast<PropKindE>( k );
                const size_t compiled = static_cast<size_t>( compiledLandmarks() );
                for ( size_t v = 0; models.variantIndex( kind, v ) == v && models.prop( kind, v ).triangleCount() + v > 0; ++v )
                {
                    const bool ofData = kind == PropKindE::LANDMARK && v >= compiled;
                    if ( ofData != ( data == 1 ) ) continue;
                    if ( which == 0 )
                    {
                        sum( models.prop( kind, v ) );
                        for ( const PartModel &p : models.parts( kind, v ) ) sum( p.m_mesh );
                    }
                    else if ( which == 1 )
                        sum( models.propFar( kind, v ) );
                    else if ( &models.propRound( kind, v ) != &models.prop( kind, v ) )
                        sum( models.propRound( kind, v ) );
                    if ( v == 0 && models.variantIndex( kind, 1 ) == 0 ) break;
                }
            }
            static const char *const names[6] = { "compiled props near", "data shapes near (and parts)",
                                                  "compiled props far",  "data shapes far",
                                                  "trees round",         "trees round (data)" };
            done( names[which * 2 + data] );
        }

    size_t       held = 0;
    const size_t count = models.shapesBuilt( held );
    line( "data shapes built on first use (all asked for)", count, held );

    size_t text = 0, lines = 0;
    for ( const DataShape &d : all )
    {
        text += d.m_lines.bytes();
        lines += d.m_lines.size();
    }
    line( "data shapes' parsed text lines", lines, text );

    size_t rules = 0;
    for ( int i = 0; i < biomeCount(); ++i )
    {
        const BiomeDef &d = biomeDef( static_cast<BiomeE>( i ) );
        rules += sizeof( BiomeDef ) + d.m_props.capacity() * sizeof( PropRule ) + d.m_swim.capacity() * sizeof( SwimRule ) +
                 d.m_roam.capacity() * sizeof( RoamRule );
    }
    line( "places' tables (BiomeDef with its rules)", static_cast<size_t>( biomeCount() ), rules );

    // What is uploaded once at the start: raylib keeps a second copy of every uploaded mesh in memory.
    const LateMeshes late = buildLate();
    for ( const DrivenShape &d : late.m_driven ) sum( d.m_mesh );
    done( "shapes that drive, each paint near and far" );
    for ( const auto &[body, paint] : everydayCombos( everydayData() ) )
    {
        (void)paint;
        sum( late.m_everyday[static_cast<size_t>( body ) * 2] );
        sum( late.m_everyday[static_cast<size_t>( body ) * 2 + 1] );
    }
    done( "everyday cars, each paint near and far" );
    for ( const MeshBuilder &m : late.m_rides ) sum( m );
    done( "everyday two-wheelers" );
    return out;
}

int Models::rideModel( TwoE kind, FleetE fleet, int variant ) const
{
    const size_t at = static_cast<size_t>( kind ) * static_cast<size_t>( FleetE::COUNT ) + static_cast<size_t>( fleet );
    if ( at >= m_rideModel.size() || m_rideModel[at].empty() ) return -1;
    return m_rideModel[at][static_cast<size_t>( variant ) % m_rideModel[at].size()];
}

int Models::clubModel( int club, FleetE fleet, int variant ) const
{
    const size_t at = static_cast<size_t>( club ) * static_cast<size_t>( FleetE::COUNT ) + static_cast<size_t>( fleet );
    if ( club < 0 || at >= m_clubModel.size() || m_clubModel[at].empty() ) return -1;
    return m_clubModel[at][static_cast<size_t>( variant ) % m_clubModel[at].size()];
}

void uploadLater( const VehicleModel &vm )
{
    const DataShape &shape = dataShapes()[static_cast<size_t>( vm.m_later )];
    MeshBuilder      rounded, plain;
    buildDataShape( rounded, shape, nullptr, true );
    buildDataShape( plain, shape, nullptr, false );
    vm.m_mesh = rounded.upload();
    vm.m_far = plain.upload();
}

void Models::buildCreatures()
{
    // The data shapes wanted here, built at once on several threads; the police's twice, rounded and plain.
    const std::vector<DataShape> &all = dataShapes();
    std::vector<MeshBuilder>      plainOf( all.size() ), roundOf( all.size() );
    auto                          police = []( const std::string &name )
    {
        return name.rfind( "POLICE_CAR", 0 ) == 0 || name.rfind( "AMBULANCE", 0 ) == 0 ||
               name.rfind( "FIRE_ENGINE", 0 ) == 0;
    };
    std::vector<std::pair<size_t, bool>> jobs;   // a shape, and whether rounded
    for ( size_t i = 0; i < all.size(); ++i )
    {
        const std::string &n = all[i].m_name;
        if ( police( n ) ) jobs.emplace_back( i, true );
        if ( all[i].m_creature || police( n ) || n.rfind( "SKY_", 0 ) == 0 ||
             n.rfind( "COURIER_", 0 ) == 0 || n.rfind( "HITCHHIKER", 0 ) == 0 || n == "WAITING_MARK" )
            jobs.emplace_back( i, false );
    }
    inParallel( jobs.size(),
                [&]( size_t k )
                {
                    const auto &[i, rounded] = jobs[k];
                    buildDataShape( rounded ? roundOf[i] : plainOf[i], all[i], nullptr, rounded );
                } );
    auto built = [&]( const DataShape &d ) -> MeshBuilder &
    { return plainOf[static_cast<size_t>( &d - all.data() )]; };

    // ---- What swims round the undersea tunnels: the creatures of data/creatures ----------------------------------
    m_creatureFirst = m_traffic.size();
    m_creatureModel.assign( dataShapes().size(), -1 );
    for ( size_t i = 0; i < dataShapes().size(); ++i )
    {
        if ( !dataShapes()[i].m_creature ) continue;
        MeshBuilder &shape = plainOf[i], mb;
        mb.append( shape, Vector3{ 0.0f, 0.0f, 0.0f }, 0.0f,
                   CreatureScale );   // a little larger than life: seen through glass
        mb.smoothNormals( 0, 50.0f );
        const Vector3 e = mb.extent();
        VehicleModel  vm;
        vm.m_mesh = mb.upload();
        vm.m_length = std::max( 0.5f, e.z * 2.0f );
        vm.m_width = std::max( 0.5f, e.x * 2.0f );
        vm.m_animal = PropKindE::LANDMARK;   // not a vehicle, not a land animal: a swimmer
        m_creatureModel[i] = static_cast<int>( m_traffic.size() );
        m_traffic.push_back( vm );
    }

    // ---- The police, the ambulances and the fire engines: the POLICE_CAR, AMBULANCE and FIRE_ENGINE shapes, -------
    //      their light bars found by colour
    m_policeModel.assign( dataShapes().size(), -1 );
    for ( size_t i = 0; i < dataShapes().size(); ++i )
    {
        const std::string &name = dataShapes()[i].m_name;
        if ( !police( name ) ) continue;
        MeshBuilder  &shape = roundOf[i];
        const Vector3 e = shape.extent();
        VehicleModel  vm;
        vm.m_length = std::max( 1.0f, e.z * 2.0f );
        vm.m_width = std::max( 1.0f, e.x * 2.0f );
        vm.m_police = true;
        Vector3 light{}, unused{};
        auto    red = []( Color c ) { return c.r > 200 && c.g < 80 && c.b < 80; };
        auto    blue = []( Color c ) { return c.r < 80 && c.g < 120 && c.b > 200; };
        auto    lamp = []( Color c )
        { return ( c.r > 200 && c.g < 80 && c.b < 80 ) || ( c.r < 80 && c.g < 120 && c.b > 200 ); };
        vm.m_lamps = static_cast<uint8_t>( ( shape.centreOf( red, unused ) ? 1 : 0 ) |
                                           ( shape.centreOf( blue, unused ) ? 2 : 0 ) );
        vm.m_light = shape.centreOf( lamp, light ) ? Vector3{ 0.0f, light.y, light.z } : Vector3{ 0.0f, e.y, -0.2f };
        vm.m_later = static_cast<int>( i );
        m_policeModel[i] = static_cast<int>( m_traffic.size() );
        m_traffic.push_back( vm );
    }
    // ---- What is built where it is wanted: its slots in the traffic, its meshes later (LateModels.cpp) -------------
    layoutTraffic();
    // ---- The fast trains: their meshes come with the stages that have them (wantTrain()) ------------------------------
    unloadTrains();
    m_trains.assign( trainLines().size(), {} );
    // ---- The spectacles: the SKY_ shapes -------------------------------------------------------------------------------
    for ( Mesh &m : m_sky )
        if ( m.vaoId ) UnloadMesh( m );
    m_sky.assign( SKY_MODELS, Mesh{} );
    for ( int k = 0; k < SKY_MODELS; ++k )
        for ( const DataShape &d : dataShapes() )
            if ( d.m_name == skyModelName( k ) )
            {
                m_sky[static_cast<size_t>( k )] = built( d ).upload();
                break;
            }
    // ---- The couriers ----------------------------------------------------------------------------------------------
    static const char *const couriers[3] = { "COURIER_PARCEL", "COURIER_MEDIC", "COURIER_OFFICER" };
    for ( size_t k = 0; k < m_couriers.size(); ++k )
    {
        if ( m_couriers[k].vaoId ) UnloadMesh( m_couriers[k] );
        m_couriers[k] = Mesh{};
        for ( const DataShape &d : dataShapes() )
            if ( d.m_name == couriers[k] )
            {
                m_couriers[k] = built( d ).upload();
                break;
            }
    }
    if ( m_waitingMark.vaoId ) UnloadMesh( m_waitingMark );
    m_waitingMark = Mesh{};
    for ( const DataShape &d : dataShapes() )
        if ( d.m_name == "WAITING_MARK" )
        {
            m_waitingMark = built( d ).upload();
            break;
        }
    // ---- The hitchhikers: the HITCHHIKER shapes ------------------------------------------------------------------------
    for ( Mesh &m : m_hitchhikers )
        if ( m.vaoId ) UnloadMesh( m );
    m_hitchhikers.clear();
    m_hitchhikerRides.clear();
    for ( const DataShape &d : dataShapes() )
    {
        if ( d.m_name.rfind( "HITCHHIKER", 0 ) != 0 ) continue;
        m_hitchhikers.push_back( built( d ).upload() );
        // (The cyclist's broken bicycle does not go on a motorcycle.)
        m_hitchhikerRides.push_back( d.m_name != "HITCHHIKER_CYCLIST" );
    }
    {
        // A puddle the rain leaves: a dark, ragged mirror on the road.
        if ( m_puddle.vaoId ) UnloadMesh( m_puddle );
        MeshBuilder pud;
        const Color dark = { 26, 30, 40, 255 };
        for ( int q = 0; q < 12; ++q )
        {
            const float a0 = Tau * static_cast<float>( q ) / 12.0f, a1 = Tau * static_cast<float>( q + 1 ) / 12.0f;
            const float r0 = 1.0f + 0.18f * std::sin( a0 * 3.0f ), r1 = 1.0f + 0.18f * std::sin( a1 * 3.0f );
            pud.tri( Vector3{ 0, 0.035f, 0 }, Vector3{ std::cos( a0 ) * 1.3f * r0, 0.035f, std::sin( a0 ) * 2.4f * r0 },
                     Vector3{ std::cos( a1 ) * 1.3f * r1, 0.035f, std::sin( a1 ) * 2.4f * r1 }, dark,
                     Mat{ 0.0f, 1.0f } );
        }
        m_puddle = pud.upload();
    }
    for ( int k = 0; k < 4; ++k )
    {
        if ( m_policeFlash[static_cast<size_t>( k )].vaoId ) UnloadMesh( m_policeFlash[static_cast<size_t>( k )] );
        MeshBuilder flash;
        const float side = k == 0 || k == 2 ? 0.25f : -0.25f;
        const bool  isRed = k == 0 || k == 3;
        flash.box( Vector3{ side, 0.05f, 0.0f }, Vector3{ 0.26f, 0.09f, 0.16f },
                   isRed ? rgb( 255, 40, 30 ) : rgb( 40, 90, 255 ), Mat{ 1.0f, 0.4f } );
        flash.blob( Vector3{ side, 0.08f, 0.0f }, Vector3{ 0.34f, 0.17f, 0.3f },
                    isRed ? rgb( 255, 60, 40 ) : rgb( 60, 110, 255 ), 1u, 0.0f, Mat{ 0.8f, 0.0f } );
        m_policeFlash[static_cast<size_t>( k )] = flash.upload();
    }
}

int serviceModel( const Models &models, const BiomeDef &place, std::string_view prefix )
{
    // By the shapes' home lines, not the place's props: the fire engine belongs to the country even where no town is.
    const auto       &shapes = dataShapes();
    const auto &homes = shapeHomes();
    int         found = -1, generic = -1;
    for ( size_t i = 0; i < shapes.size() && i < models.m_policeModel.size(); ++i )
    {
        const int model = models.m_policeModel[i];
        if ( model < 0 || shapes[i].m_name.rfind( prefix, 0 ) != 0 ) continue;
        if ( shapes[i].m_name == prefix ) generic = model;
        for ( const Where &home : homes[i] )
        {
            const int rank = whereRank( home, place.m_is );
            if ( rank >= 4 ) return model;   // the region's before the country's (Hong Kong's before China's)
            if ( found < 0 && rank == 3 ) found = model;
        }
    }
    return found >= 0 ? found : generic;
}

void Models::buildScenery()
{
    buildProps();
    buildFarProps();
}

void Models::build()
{
    if ( !m_propsBuilt ) buildPropModels();
    startMark( "prop models" );
    const double began = GetTime();
    buildVehicles();
    startMark( "vehicle models" );
    for ( auto &two : m_carShapes )
        for ( MeshBuilder &m : two ) m.shrink();
    for ( MeshBuilder &m : m_parkedBodies ) m.shrink();
    for ( MeshBuilder &m : m_flags ) m.shrink();
    for ( MeshBuilder &m : m_post ) m.shrink();
    for ( VehicleModel &vm : m_traffic )
        if ( !vm.m_ridden )   // the two-wheelers know theirs
            vm.m_mass = vm.m_animal != PropKindE::COUNT ? animalMass( vm.m_animal )
                                                    : crashMass( vm.m_length, vm.m_width, vm.m_truck, vm.m_twoWheeler );
    // What flies off in a crash: the car's bits, then the loads of the two-wheelers.
    for ( int k = 0; k < static_cast<int>( m_debris.size() ); ++k )
    {
        MeshBuilder mb;
        if ( k >= 3 )
            buildLoad( mb, static_cast<LoadE>( k - 2 ), Vector3{ 0, -0.12f, 0 } );
        else if ( k == 0 )
            mb.box( Vector3{ 0, 0, 0 }, Vector3{ 0.11f, 0.07f, 0.05f }, Color{ 34, 34, 40, 255 } );
        else if ( k == 1 )
            mb.tube( Vector3{ 0, -0.015f, 0 }, Vector3{ 0, 0.015f, 0 }, 0.16f, 8, Color{ 188, 190, 198, 255 }, Mat{}, true );
        else
            mb.box( Vector3{ 0, 0, 0 }, Vector3{ 0.38f, 0.035f, 0.055f }, Color{ 62, 62, 68, 255 } );
        m_debris[static_cast<size_t>( k )] = mb.upload();
    }
    TraceLog( LOG_INFO, "MODELS: vehicles built in %.0f ms", ( GetTime() - began ) * 1000.0 );
}

void Models::unload()
{
    m_late.reset();   // ends the builder threads
    for ( auto &car : m_playerCars )
        for ( auto &paint : car )
            for ( Mesh &m : paint )
            {
                if ( m.vaoId ) UnloadMesh( m );
                m = Mesh{};
            }
    if ( m_liveryFar.vaoId ) UnloadMesh( m_liveryFar );
    m_liveryFar = Mesh{};
    if ( m_livery.vaoId ) UnloadMesh( m_livery );
    m_livery = Mesh{};
    if ( m_liveryBody.vaoId ) UnloadMesh( m_liveryBody );
    m_liveryBody = Mesh{};
    if ( m_liveryWheel.vaoId ) UnloadMesh( m_liveryWheel );
    m_liveryWheel = Mesh{};
    for ( Mesh *m : { &m_bike.m_frame, &m_bike.m_front, &m_bike.m_wheel[0], &m_bike.m_wheel[1], &m_bike.m_rider,
                      &m_bike.m_pillion, &m_bike.m_greeting, &m_ghostBike } )
    {
        if ( m->vaoId ) UnloadMesh( *m );
        *m = Mesh{};
    }
    m_bike.m_on = false;
    m_ghostBikeOf = -1;
    for ( auto &[of, mesh] : m_rivalBikes ) UnloadMesh( mesh );
    m_rivalBikes.clear();
    unloadParts();
    for ( auto &v : m_traffic )
    {
        UnloadMesh( v.m_mesh );
        if ( v.m_far.vaoId ) UnloadMesh( v.m_far );
        if ( v.m_bare.vaoId ) UnloadMesh( v.m_bare );
        if ( v.m_bareFar.vaoId ) UnloadMesh( v.m_bareFar );
    }
    for ( Mesh &m : m_debris )
        if ( m.vaoId ) UnloadMesh( m );
    m_debris = {};
    m_traffic.clear();
    for ( auto &line : m_worksLine )
        for ( Mesh &m : line )
            if ( m.vaoId ) UnloadMesh( m );
    for ( auto &sign : m_worksSign )
        for ( Mesh &m : sign ) UnloadMesh( m );
    for ( Mesh &m : m_worksMachine ) UnloadMesh( m );
    UnloadMesh( m_worksArm );
    UnloadMesh( m_worksFlag );
    m_worksLine = {};
    m_worksSign = {};
    m_worksMachine = {};
    UnloadMesh( m_shadow );
    for ( auto &m : m_policeFlash )
        if ( m.vaoId ) UnloadMesh( m );
    m_policeFlash = {};
    if ( m_puddle.vaoId ) UnloadMesh( m_puddle );
    m_puddle = Mesh{};
    if ( m_playerPlate.vaoId ) UnloadMesh( m_playerPlate );
    m_playerPlate = Mesh{};
    m_playerPlateOf.clear();
    for ( Mesh &m : m_hitchhikers )
        if ( m.vaoId ) UnloadMesh( m );
    m_hitchhikers.clear();
    unloadTrains();
    for ( Mesh &m : m_sky )
        if ( m.vaoId ) UnloadMesh( m );
    m_sky.clear();
    for ( Mesh &m : m_couriers )
        if ( m.vaoId ) UnloadMesh( m );
    m_couriers = {};
    if ( m_waitingMark.vaoId ) UnloadMesh( m_waitingMark );
    m_waitingMark = Mesh{};
}

void Models::unloadTrains()
{
    std::unordered_set<unsigned int> done;   // lines of the same train share its meshes
    for ( auto &t : m_trains )
        for ( Mesh &m : t )
            if ( m.vaoId && done.insert( m.vaoId ).second ) UnloadMesh( m );
    m_trains.clear();
}

}   // namespace sunstreak
