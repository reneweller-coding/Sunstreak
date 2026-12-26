/**
 * @file GameTide.cpp
 * @brief What the game does on a tidal causeway (Tide.h): the clock, the water on the car, the line on the screen.
 * @author Rene Weller
 */
#include "Game.h"
#include "Tide.h"
#include "UiCommon.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace sunstreak
{

using namespace ui;

void Game::tideStep( float h )
{
    const Track &track = *m_track;
    const int    stage = track.stageAt( m_car.m_s );
    const bool   here = biomeDef( track.stageBiome( stage ) ).m_tide;
    // As the level crossings: the clock runs only where the drive is one's own (and only for one car).
    const bool live = !m_demo && !m_two && !m_setup.m_race &&
                      ( m_mode == ModeE::ENDLESS || m_mode == ModeE::TRAVEL || m_mode == ModeE::CAREER );
    m_car.m_inTide = false;
    if ( m_tide.m_stage >= 0 && stage != m_tide.m_stage )
    {
        // Off the causeway with the road still dry: beaten.
        if ( live && stage == m_tide.m_stage + 1 && !m_tide.m_over && m_state == StateE::RACE && !m_timeUp )
        {
            m_score += TidePoints;
            popup( "BEAT THE TIDE", format( "+%d", TidePoints ), Green, 1.0f, 2.6f );
            m_audio.play( SfxE::NEAR_MISS );
        }
        m_tide = TideRun{};
    }
    m_traffic.m_oncomingShare = 1.0f;
    if ( !here ) return;
    const double from = track.stageStart( stage ), length = track.stageLength( stage );
    const double share = clampf( static_cast<float>( ( m_car.m_s - from ) / length ), 0.0f, 1.0f );
    const double due = tideDue( length, m_car.m_spec.m_topSpeed );
    if ( m_tide.m_stage != stage )
    {
        m_tide = TideRun{};
        m_tide.m_stage = stage;
        // Whoever joins half way (a saved run) finds the water where a normal drive would have it.
        m_tide.m_time = share * due / TideSlack;
    }
    if ( m_state == StateE::RACE && live && !m_timeUp ) m_tide.m_time += h;
    // Testing: SUNSTREAK_TIDE=1.2 holds the clock at that share of the time the tide leaves.
    static const double forced = []
    {
        const char *v = std::getenv( "SUNSTREAK_TIDE" );
        return v ? std::atof( v ) : -1.0;
    }();
    if ( forced >= 0.0 ) m_tide.m_time = forced * due;
    m_tide.m_live = live;
    m_tide.m_level = live ? tideByClock( m_tide.m_time, due ) : tideByDistance( share );
    m_tide.m_left = std::max( 0.0, due - m_tide.m_time );
    if ( !live ) return;
    m_traffic.m_oncomingShare = tideOncoming( m_tide.m_level );
    if ( m_tide.m_level < TideOver ) return;
    if ( !m_tide.m_over && m_state == StateE::RACE )
    {
        m_tide.m_over = true;
        popup( "THE TIDE IS IN", "SLOW THROUGH THE WATER", Cyan, 0.9f, 2.6f );
        m_audio.play( SfxE::WHOOSH, 0.9f, 0.0f, 0.6f );
    }
    m_car.m_inTide = !m_car.m_airborne;
}

void Game::tideHud()
{
    if ( m_tide.m_stage < 0 || !m_tide.m_live || m_state != StateE::RACE || m_timeUp ) return;
    const int sec = static_cast<int>( std::ceil( m_tide.m_left ) );
    const std::string line = m_tide.m_over ? std::string( "THE TIDE IS OVER THE ROAD" )
                                           : format( "TIDE OVER THE ROAD IN %d:%02d", sec / 60, sec % 60 );
    drawTextFx( line, static_cast<float>( GetScreenWidth() ) * 0.5f, static_cast<float>( GetScreenHeight() ) - 44.0f * unit(), 17.0f * unit(),
                m_tide.m_over || sec < 30 ? Cyan : Ink, AlignE::CENTER, 0.3f );
}

}   // namespace sunstreak
