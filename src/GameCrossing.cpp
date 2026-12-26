/**
 * @file GameCrossing.cpp
 * @brief What the game does at a level crossing (LevelCrossing.h): sounds, the clock, the traffic, what is drawn.
 * @author Rene Weller
 */
#include "Game.h"
#include "LevelCrossingBake.h"
#include "UiCommon.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace sunstreak
{

using namespace ui;

void Game::levelStep( float h )
{
    const Track &track = *m_track;
    // Testing: SUNSTREAK_CROSSING=open, passed or close decides what happens.
    static const int forced = []
    {
        const char *v = std::getenv( "SUNSTREAK_CROSSING" );
        return !v ? -1 : std::strcmp( v, "close" ) == 0 ? 2 : std::strcmp( v, "passed" ) == 0 ? 1 : 0;
    }();
    m_gateRun.m_forced = forced;
    // A train comes only where the drive is one's own: not in races, time trials, the daily challenge or the demo.
    bool live = !m_demo && !m_setup.m_race && ( m_mode == ModeE::ENDLESS || m_mode == ModeE::TRAVEL || m_mode == ModeE::CAREER ) &&
                m_state == StateE::RACE && !m_timeUp && !m_finishedTrack && m_hero.m_state == HeroStateE::NONE &&
                m_thief.m_state == HeroStateE::NONE;
    const LevelCrossing *at = m_gateRun.crossing();
    // (A club's pack rides as one and cannot be stopped: no train then.)
    for ( const Pack &p : m_traffic.m_packs ) live = live && !( at && std::abs( p.m_s - at->m_s ) < 900.0 );
    GateEvents ev;
    m_gateRun.update( h, track, m_car.m_s, m_car.m_x, m_car.m_speed, 0.5f * m_car.m_spec.m_length,
                      0.5f * m_car.m_spec.m_width, live, ev );
    const int cleared = m_traffic.m_gate.m_cleared;
    m_traffic.m_gate = m_gateRun.hold();
    m_traffic.m_gate.m_cleared = cleared;
    at = m_gateRun.crossing();
    if ( !at ) return;
    if ( const int line = at->m_line; std::abs( at->m_s - m_car.m_s ) < 700.0 ) m_models.wantTrain( line );
    // Over the deck it rumbles as over a kerb.
    if ( std::abs( m_car.m_s - at->m_s - static_cast<double>( m_car.m_x * at->m_slope ) ) < ( at->m_double ? 3.8 : 1.8 ) &&
         !m_car.m_airborne && std::abs( m_car.m_speed ) > 2.0f )
        m_car.m_rumble = std::max( m_car.m_rumble, 0.45f );
    // The police do not chase across.
    if ( m_traffic.m_gate.m_on && m_police.m_state != PoliceStateE::NONE )
    {
        const double stop = at->m_s - static_cast<double>( gateGap( *at ) ) - 3.0;
        if ( m_police.m_s > stop && m_police.m_s < at->m_s )
        {
            m_police.m_s = stop;
            m_police.m_speed = 0.0f;
        }
    }
    if ( ev.m_warn )
    {
        popup( "LEVEL CROSSING", "TRAIN COMING", Red, 0.9f, 2.4f );
        m_audio.play( SfxE::WARNING );
    }
    if ( ev.m_bell ) m_audio.play( SfxE::BELL, ev.m_near, ev.m_pan );
    if ( ev.m_horn ) m_audio.play( SfxE::HORN, 0.4f + 0.5f * ev.m_near, ev.m_pan, 0.55f );
    if ( ev.m_rush ) m_audio.play( SfxE::WHOOSH, 0.8f, ev.m_pan, 0.7f );
    if ( ev.m_broke )
    {
        // The barrier gives way: speed lost as at a board of the road works.
        m_car.m_speed *= 0.65f;
        m_crash = std::max( m_crash, 0.35f );
    }
    if ( ev.m_hit )
    {
        // The train: a heavy crash, and the car stands before the crossing again.
        m_car.crash( tuning().m_crashKeep, 0.0f );
        m_car.m_speed = 0.0f;
        m_car.m_s = at->m_s - static_cast<double>( gateGap( *at ) ) - 6.0;
        m_crash = 1.0f;
    }
    if ( ev.m_just && !m_demo )
    {
        m_score += GateJustPoints;
        popup( "JUST IN TIME", format( "+%d", GateJustPoints ), Green, 1.0f, 2.2f );
        m_audio.play( SfxE::NEAR_MISS );
    }
    if ( ev.m_credit > 0.0f && m_mode != ModeE::TRAVEL && !m_timeUp )
    {
        m_timeLeft += ev.m_credit;
        popup( format( "+%.0f SEC", ev.m_credit ), "WAITED AT THE CROSSING", Cyan, 0.7f, 2.0f );
    }
}

void Game::levelPilot( CarInput &in ) const
{
    const float most = m_gateRun.stopSpeed( m_car.m_s );
    if ( most < 0.0f || m_car.m_speed <= most ) return;
    in.m_throttle = 0.0f;
    in.m_boost = false;
    in.m_brake = m_car.m_speed > 0.6f ? 1.0f : 0.0f;
}

void Game::levelDraw( SceneInput &in )
{
    if ( !m_track ) return;
    const Track         &track = *m_track;
    const LevelCrossing *c = track.levelNear( m_car.m_s + 250.0, 450.0 );
    if ( !c || c->m_s - m_car.m_s > ViewDistance ) return;
    const GateStyle &g = gateStyles()[static_cast<size_t>( c->m_style )];
    // (A replay and the menu have the barriers up.)
    const bool  run = m_state != StateE::REPLAY && m_gateRun.crossing() && m_gateRun.m_at.m_s == c->m_s;
    const float down = run ? m_gateRun.down() : 0.0f;
    for ( const GateArm &a : gateArms( *c ) )
    {
        const float length = std::abs( a.m_tip - a.m_pivot );
        const Mesh &mesh = gateArmMesh( length, g.m_yellow, g.m_kind == GateKindE::BRITAIN );
        const bool  broken = run && m_gateRun.m_broken[a.m_end < 0 ? 0 : 1];
        const Vec3d pivot = track.pointAt( a.m_s, a.m_pivot, broken ? 0.12f : GateArmHeight );
        // (A broken one lies along the verge.)
        const Vec3d   tip = broken ? track.pointAt( a.m_s + 4.0 * a.m_end, a.m_pivot * 1.15f, 0.12f )
                                   : track.pointAt( a.m_s, a.m_tip, GateArmHeight );
        const Vector3 d = relativeTo( tip, pivot );
        in.m_pieces.push_back(
            { &mesh, pivot, std::atan2( d.x, d.z ), broken ? 0.0f : ( 1.0f - down ) * 1.45f } );
    }
    if ( !run ) return;
    if ( m_gateRun.lamps() )
    {
        const std::vector<Vec3d> lamps = gateLamps( track, *c );
        const int                beat = static_cast<int>( m_gateRun.m_t * 2.4f ) & 1;
        for ( size_t k = 0; k < lamps.size(); ++k )
            if ( static_cast<int>( k & 1 ) == beat )
                in.m_glows.push_back( { lamps[k], Color{ 255, 40, 24, 250 }, 0.95f, 2.27f } );
    }
    if ( static_cast<size_t>( c->m_line ) >= m_models.m_trains.size() ) return;
    std::vector<GateCar> cars;
    m_gateRun.cars( cars );
    if ( cars.empty() ) return;
    m_models.needTrain( c->m_line );
    const auto &parts = m_models.m_trains[static_cast<size_t>( c->m_line )];
    for ( const GateCar &car : cars )
    {
        const Mesh &mesh = parts[static_cast<size_t>( car.m_part )];
        if ( !mesh.vertexCount ) continue;
        const float reach = static_cast<float>( CoachLength ) * 0.36f / std::sqrt( 1.0f + c->m_slope * c->m_slope ) *
                            static_cast<float>( c->m_from );
        const Vec3d   rear = gatePoint( track, *c, car.m_lateral - reach, 0.0, 0.27f ),
                      front = gatePoint( track, *c, car.m_lateral + reach, 0.0, 0.27f );
        const Vector3 d = relativeTo( front, rear );
        Vec3d         mid = rear;
        mid.m_x += static_cast<double>( d.x ) * 0.5;
        mid.m_y += static_cast<double>( d.y ) * 0.5;
        mid.m_z += static_cast<double>( d.z ) * 0.5;
        const float pitch = std::atan2( d.y, std::hypot( d.x, d.z ) );
        in.m_pieces.push_back( { &mesh, mid, std::atan2( d.x, d.z ) + ( car.m_turned ? PI : 0.0f ),
                                 car.m_turned ? -pitch : pitch } );
    }
}

}   // namespace sunstreak
