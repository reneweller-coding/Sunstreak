/**
 * @file GameSled.cpp
 * @brief The Antarctic places lend the player a snowmobile: whoever drives in a place with the word "piste" sits on it,
 *        and has their own vehicle back at the first place without. The vehicle chosen in garage and settings is never
 *        touched: only what stands under the driver changes (PlayerCar::m_spec and the meshes).
 * @author Rene Weller
 */
#include "Game.h"
#include "Sled.h"
#include "UiCommon.h"

#include <algorithm>
#include <cmath>

namespace sunstreak
{

using namespace ui;

bool Game::pisteAt( double s ) const
{
    if ( !m_track ) return false;
    const Segment &seg = m_track->segment( static_cast<long>( std::max( 0.0, s ) / SegmentLength ) );
    return biomeDef( static_cast<BiomeE>( seg.m_blend < 0.5f ? seg.m_biome : seg.m_biomeTo ) ).m_piste;
}

int Game::drivenIndex( double s ) const
{
    return pisteAt( s ) ? SledIndex : m_carIndex;
}

void Game::sledCheck( bool quiet )
{
    // (The garage shows the chosen vehicle; it is not offered in a drive on the ice.)
    if ( !m_track || m_state == StateE::GARAGE ) return;
    const bool want = pisteAt( m_car.m_s );
    if ( want != m_car.m_spec.m_sled )
    {
        m_car.change( carSpec( drivenIndex( m_car.m_s ) ), *m_track );
        m_replay.clear();   // its frames show one vehicle all the way
        m_skidOn[0] = m_skidOn[1] = false;
        if ( want )
        {
            // Nobody rides along on the ice, and no patrol drives there.
            m_passenger.reset();
            m_police.reset();
            m_hero.reset();
        }
        if ( !quiet && !m_demo )
        {
            const CarSpec &own = carSpec( m_carIndex );
            if ( want )
                popup( "SNOWMOBILE", own.m_bike ? "THE MOTORCYCLE WAITS ABOARD" : "THE CAR WAITS ABOARD", Cyan, 1.0f, 3.2f );
            else
                popup( own.m_name, "BACK IN YOUR OWN SEAT", Cyan, 1.0f, 3.0f );
        }
    }
    // The meshes follow (after a reset too, which may have changed only one of the two).
    if ( want != ( m_models.m_bike.m_on && m_models.m_bike.m_sled ) ) dressDriven();
}

void Game::dressDriven()
{
    const int index = m_car.m_spec.m_sled ? SledIndex : m_carIndex;
    // (The second player's dress is the plain one.)
    if ( m_seatNow == 1 )
        m_models.buildLivery( Livery{ index, m_paintIndex } );
    else
        m_models.buildLivery( Livery{ index, m_paintIndex, m_settings.m_rims, m_settings.m_decal, m_settings.m_decalColor,
                                      wornPatch() } );
}

void buildIce( MeshBuilder &mb, int count, float nearest, float farthest, float from, float to )
{
    const Color white{ 238, 244, 252, 255 }, blue{ 156, 196, 226, 255 };
    for ( int i = 0; i < count; ++i )
    {
        const uint64_t h = hash64( 977 + static_cast<uint64_t>( i ) );
        const float    side = h & 1 ? 1.0f : -1.0f;
        const float    x = side * ( nearest + static_cast<float>( ( h >> 4 ) % 1000 ) * 0.001f * ( farthest - nearest ) );
        const float    z = from + static_cast<float>( ( h >> 16 ) % 1000 ) * 0.001f * ( to - from );
        const float    big = static_cast<float>( ( h >> 28 ) % 100 ) * 0.01f;
        const unsigned seed = static_cast<unsigned>( h >> 36 );
        if ( i % 6 == 0 )
        {
            // A berg: a blue foot, a flat-topped white mass and a smaller tower on it.
            const float r = 14.0f + 26.0f * big;
            mb.blob( { x, 0.0f, z }, { r * 1.15f, r * 0.20f, r }, blue, seed, 0.25f );
            mb.blob( { x, r * 0.22f, z }, { r, r * 0.42f, r * 0.8f }, white, seed + 1, 0.3f );
            mb.blob( { x + r * 0.25f, r * 0.55f, z }, { r * 0.38f, r * 0.40f, r * 0.32f }, white, seed + 2, 0.4f );
        }
        else
        {
            // A floe: hardly above the water.
            const float r = 3.0f + 11.0f * big;
            mb.blob( { x, 0.05f, z }, { r, 0.45f, r * 0.75f }, i % 3 ? white : blue, seed, 0.35f );
        }
    }
}

void Game::buildFlightScene()
{
    const BiomeDef &from = biomeDef( m_track->stageBiome( m_track->stageAt( m_crossing.m_board ) ) );
    const BiomeDef &to = biomeDef( m_track->stageBiome( m_track->stageAt( m_crossing.m_land ) ) );
    MeshBuilder     sea;
    constexpr int   n = 48;
    for ( int k = 0; k < n; ++k )
    {
        const float a0 = Tau * static_cast<float>( k ) / n, a1 = Tau * static_cast<float>( k + 1 ) / n;
        sea.tri( { 0.0f, 0.0f, 0.0f }, { std::cos( a1 ) * 6000.0f, 0.0f, std::sin( a1 ) * 6000.0f },
                 { std::cos( a0 ) * 6000.0f, 0.0f, std::sin( a0 ) * 6000.0f }, Color{ 28, 58, 92, 255 }, Mat{ 0.0f, 0.85f } );
    }
    m_crossWater = sea.upload();
    // The mountains at both ends: under snow on the ice, brown with white tops elsewhere.
    for ( int end = 0; end < 2; ++end )
    {
        const BiomeDef &land = end == 0 ? from : to;
        const bool      ice = land.m_piste;
        const Color     foot = ice ? Color{ 214, 226, 242, 255 } : land.m_surface.m_groundFar;
        const Color     rock = ice ? Color{ 92, 98, 112, 255 } : Color{ 104, 92, 80, 255 };
        MeshBuilder     m;
        for ( int k = -10; k <= 10; ++k )
        {
            const uint64_t h = hash64( 31 + static_cast<uint64_t>( k + 20 ) + static_cast<uint64_t>( end ) * 101 );
            const float    x = static_cast<float>( k ) * 150.0f, z = static_cast<float>( h % 260 ) - 130.0f;
            const float    high = 60.0f + static_cast<float>( ( h >> 12 ) % 130 );
            m.blob( { x, 0.0f, z }, { 150.0f, 22.0f, 130.0f }, foot, static_cast<unsigned>( h >> 24 ), 0.25f );
            m.cylinder( { x, 6.0f, z }, high * 0.75f, high * 0.22f, high * 0.65f, 7, rock );
            m.cylinder( { x, 6.0f + high * 0.65f, z }, high * 0.22f, 0.0f, high * 0.30f, 7, Color{ 240, 244, 252, 255 } );
        }
        ( end == 0 ? m_crossCoastA : m_crossCoastB ) = m.upload();
    }
    MeshBuilder ice;
    buildIce( ice, 260, 0.0f, 700.0f, -700.0f, 700.0f );
    m_crossIce = ice.upload();
    MeshBuilder one, two;
    buildSkiPlane( one, 0.0f );
    buildSkiPlane( two, Tau / 6.0f );
    m_crossVessel = one.upload();
    m_crossProps = two.upload();
}

void Game::flightScene( SceneInput &in, CameraView &cam )
{
    const float t = m_stateTime, k = clampf( t / CrossingTime, 0.0f, 1.0f );
    const bool  south = biomeDef( m_track->stageBiome( m_track->stageAt( m_crossing.m_land ) ) ).m_piste;
    in.m_env = blendEnvironment( m_crossEnvA, m_crossEnvB, smoothstepf( 0.35f, 0.95f, k ) );
    in.m_env.m_underwater = 0.0f;
    in.m_env.m_rain = in.m_env.m_snow = 0.0f;
    in.m_env.m_fogDensity = std::min( in.m_env.m_fogDensity, 0.0006f );
    // The world slides by under the plane: the mountains left behind, the ice (on the side of Antarctica), those ahead.
    const float z = 0.0f, gone = 110.0f * t;
    in.m_pieces.push_back( { &m_crossWater, Vec3d{ 0.0, -3.0, 0.0 }, 0.0f } );
    in.m_pieces.push_back( { &m_crossCoastA, Vec3d{ 0.0, -3.0, -350.0 - gone }, 0.0f } );
    in.m_pieces.push_back( { &m_crossIce, Vec3d{ 0.0, -3.0, south ? 1500.0 - 1.4 * gone : 100.0 - 1.4 * gone }, 0.0f } );
    in.m_pieces.push_back( { &m_crossCoastB, Vec3d{ 0.0, -3.0, 1900.0 - gone * 1.3 }, 0.0f } );
    const float high = 90.0f + 3.0f * std::sin( t * 1.3f );
    // (The propellers: two positions in turn, so that they are seen to turn.)
    in.m_pieces.push_back( { static_cast<int>( t * 30.0f ) & 1 ? &m_crossProps : &m_crossVessel, Vec3d{ 0.0, high, z }, 0.0f } );
    const Vector3 target{ 0.0f, high + 2.0f, z + 4.0f };
    // From behind and above, swinging round to the side.
    const float yaw = lerpf( 2.75f, 1.75f, smoothstepf( 0.0f, 1.0f, k ) ), pitch = lerpf( 0.30f, 0.16f, k ), dist = 30.0f;
    const Vector3 pos{ target.x + std::sin( yaw ) * std::cos( pitch ) * dist, target.y + std::sin( pitch ) * dist,
                       target.z + std::cos( yaw ) * std::cos( pitch ) * dist };
    in.m_focus = Vec3d{ target.x, target.y, target.z };
    cam.m_pos = Vec3d{ pos.x, pos.y, pos.z };
    cam.m_forward = Vector3Normalize( Vector3Subtract( target, pos ) );
    cam.m_up = Vector3{ 0.0f, 1.0f, 0.0f };
    cam.m_fovY = 50.0f;
}

}   // namespace sunstreak
