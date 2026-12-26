/**
 * @file GamePacks.cpp
 * @brief What the game makes of the motorcycle clubs' packs (Packs.cpp): the lines on the screen, the points, the
 *        patches, the greeting back and the ring of the seconds it takes to ride with them.
 * @author Rene Weller
 */
#include "Game.h"

#include "Clubs.h"
#include "Riders.h"
#include "UiCommon.h"
#include "VectorFont.h"

#include <cmath>

namespace sunstreak
{

using namespace ui;

int Game::wornPatch() const
{
    const CarSpec &spec = carSpec( m_carIndex );
    if ( !spec.m_bike || !chopperKind( spec.m_two ) ) return -1;
    const std::vector<std::string> &mine = m_records.m_patches;
    return std::find( mine.begin(), mine.end(), m_settings.m_patch ) == mine.end() ? -1
                                                                                  : clubIndex( m_settings.m_patch );
}

void Game::packEvents( bool scoring )
{
    // A greeting back, once, by itself: not while braking and not in a bend.
    if ( m_ev.m_greetings > 0 && m_greetRest <= 0.0f && !m_demo && !m_car.m_braking &&
         std::abs( m_track->segment( static_cast<long>( m_car.m_s / SegmentLength ) ).m_curve ) < 0.003f )
    {
        m_greetBack = 1.6f;
        m_greetRest = 6.0f;
    }
    if ( m_car.m_braking ) m_greetBack = 0.0f;
    if ( m_demo || m_state != StateE::RACE ) return;
    auto name = []( int club ) { return clubs()[static_cast<size_t>( club )].m_name; };
    if ( m_ev.m_packAhead >= 0 )
        popup( format( "%s AHEAD - %d MACHINES", name( m_ev.m_packAhead ).c_str(), m_ev.m_packSize ), "", Gold, 0.75f,
               3.0f );
    if ( m_ev.m_packJoined >= 0 )
    {
        if ( scoring ) m_score += 5000.0;
        popup( format( "YOU RIDE WITH THE %s", name( m_ev.m_packJoined ).c_str() ), scoring ? "+5000" : "", Gold, 0.9f, 3.5f );
        m_audio.playOnBeat( SfxE::CHECKPOINT );
        const bool bagger = m_records.carUnlocked( CarCount + 5 );
        if ( m_records.addPatch( name( m_ev.m_packJoined ) ) )
        {
            popup( "NEW PATCH", name( m_ev.m_packJoined ), Gold, 0.9f, 3.0f, true );
            if ( !bagger ) popup( "NEW VEHICLE", carSpec( CarCount + 5 ).m_name, Gold, 0.9f, 3.0f, true );
            checkAchievements();
            saveRecords();
        }
    }
    if ( m_ev.m_packKilometres > 0 && scoring )
    {
        m_score += 1000.0 * m_ev.m_packKilometres;
        popup( "RIDING TOGETHER", format( "+%d", 1000 * m_ev.m_packKilometres ), Gold, 0.7f, 1.8f, true );
    }
    if ( m_ev.m_packRespect >= 0 && scoring )
    {
        m_score += 1500.0;
        popup( "RESPECT", "+1500", Green, 0.9f, 2.4f );
        m_audio.play( SfxE::NEAR_MISS );
    }
    if ( m_ev.m_packWronged >= 0 )
        popup( format( "THE %s WILL NOT FORGET THAT", name( m_ev.m_packWronged ).c_str() ), "", Red, 0.8f, 3.5f );
}

void Game::drawPackRing() const
{
    const float full = m_traffic.packJoining();
    if ( m_demo || m_state != StateE::RACE || full <= 0.0f ) return;
    const float   W = static_cast<float>( GetScreenWidth() );
    const float   u = unit();
    const Vector2 at{ W * 0.5f, 112.0f * u };
    const bool    with = full >= 1.0f;
    DrawRing( at, 9.0f * u, 14.0f * u, 0.0f, 360.0f, 48, Color{ 0, 0, 0, 120 } );
    DrawRing( at, 9.0f * u, 14.0f * u, -90.0f, -90.0f + 360.0f * std::min( 1.0f, full ), 48, with ? Gold : Ink );
    drawTextFx( with ? "RIDING TOGETHER" : "RIDE WITH THEM", at.x, at.y + 18.0f * u, 11.0f * u, with ? Gold : Ink,
                AlignE::CENTER, 0.4f );
}

}   // namespace sunstreak
