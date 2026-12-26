/**
 * @file GameTraces.cpp
 * @brief What the game does with the traces of the journey (Traces.h): the dirt, the washes, the stickers, the
 *        souvenirs.
 * @author Rene Weller
 */
#include "Game.h"

#include "Season.h"
#include "UiCommon.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace sunstreak
{

using namespace ui;

namespace
{

/**
 * @brief Testing: a word of the environment variable SUNSTREAK_TRACES ("dirt=0.9;wash;stickers=GERMANY,FRANCE").
 * @param[in]  key    the word
 * @param[out] value  what stands after its "="
 * @return true if it is there
 */
bool tryOut( const std::string &key, std::string &value )
{
    const char *all = std::getenv( "SUNSTREAK_TRACES" );
    if ( !all ) return false;
    const std::string text = std::string( ";" ) + all + ";";
    size_t            at = text.find( ";" + key );
    if ( at == std::string::npos ) return false;
    at += key.size() + 1;
    if ( text[at] != '=' && text[at] != ';' ) return false;
    value = text[at] == '=' ? text.substr( at + 1, text.find( ';', at ) - at - 1 ) : std::string();
    return true;
}

/**
 * @brief The names of a list with commas.
 * @param[in]     text  the list
 * @param[in,out] out   they are added here
 */
void names( const std::string &text, std::vector<std::string> &out )
{
    size_t from = 0;
    while ( from < text.size() )
    {
        const size_t to = std::min( text.find( ',', from ), text.size() );
        out.push_back( text.substr( from, to - from ) );
        from = to + 1;
    }
}

}   // namespace

bool Game::washesStand() const
{
    // Only where neither a time nor a place against others is at stake.
    return !m_demo && !m_setup.m_race && m_setup.m_params.m_length <= 0.0 &&
           ( m_mode == ModeE::ENDLESS || m_mode == ModeE::TRAVEL );
}

void Game::startTraces()
{
    m_soil = Soil{};
    m_wash = Wash{};
    m_gear.m_driven.clear();
    m_shine = 0.0f;
    if ( m_mode == ModeE::TRAVEL && !m_demo ) readSoil( m_records.m_dirt, m_soil );
    if ( m_demo ) return;
    std::string v;
    if ( tryOut( "stickers", v ) )
    {
        std::vector<std::string> list;
        names( v, list );
        m_records.m_stickers.clear();
        for ( const std::string &c : list ) addSticker( m_records.m_stickers, c.c_str() );
    }
    if ( tryOut( "souvenirs", v ) )
    {
        // The first so many of the alphabet, every second one.
        const std::vector<std::string> &all = shelfCountries();
        m_records.m_souvenirs.clear();
        for ( size_t i = 0; i < all.size() && static_cast<int>( m_records.m_souvenirs.size() ) < std::atoi( v.c_str() );
              i += 2 )
            m_records.m_souvenirs.push_back( all[i] );
    }
}

void Game::soilCar( float dt, const Environment &env, const Surface &surf )
{
    SoilFrom from;
    from.m_moving = !m_car.m_airborne && m_car.m_speed > 5.0f;
    from.m_offroad = m_car.m_offroad > 0.3f;
    from.m_unpaved = m_car.m_unpaved != 0;
    from.m_flood = m_car.m_inFlood || m_car.m_habit.m_inFord;
    from.m_snow = env.m_snow;
    from.m_rain = env.m_rain;
    from.m_ground = surf.m_groundA;
    from.m_road = surf.m_road;
    from.m_place = m_track->stageBiome( m_track->stageAt( m_car.m_s ) );
    const float phase = seasonClock().phaseAt( m_car.m_s );
    from.m_winter = phase >= 0.0f ? seasonAt( from.m_place, phase ).m_winter : 0.0f;
    gatherSoil( m_soil, dt, from );
    std::string v;
    if ( !m_demo && tryOut( "dirt", v ) )
    {
        // Testing: so dirty, in the land's own colour.
        m_soil.m_film = m_soil.m_splash = static_cast<float>( std::atof( v.c_str() ) );
        Color land{};
        if ( landDirt( from.m_place, land ) )
            m_soil.m_color = land;
        else if ( from.m_winter > 0.3f )
            m_soil.m_color = Color{ 168, 170, 174, 255 };
        else
            m_soil.m_color = lerpColor( surf.m_groundA, Color{ 96, 78, 56, 255 }, 0.6f );
    }
    // The travelling car's dirt goes where the tour's place goes: into the records.
    if ( m_mode == ModeE::TRAVEL && !m_demo ) m_records.m_dirt = soilText( m_soil );
}

void Game::giveSouvenir( const char *country, uint64_t chance, bool sure )
{
    if ( !country || ( !sure && !m_records.m_souvenirs.empty() && hash64( chance ) % 2 != 0 ) ) return;
    if ( !addSouvenir( m_records.m_souvenirs, country ) ) return;
    popup( "A SOUVENIR", format( "FROM %s: ON THE SHELF IN THE PASSPORT", lang::text( souvenirCountry( country ) ).c_str() ), Gold,
           0.8f, 3.2f, true );
}

void Game::updateTraces( float h )
{
    if ( m_demo ) return;
    const BiomeE    here = m_track->stageBiome( m_track->stageAt( m_car.m_s ) );
    const BiomeDef &place = biomeDef( here );
    const bool      driving = m_state == StateE::RACE && !m_timeUp && !m_finishedTrack;
    // A country driven through for long enough leaves its sticker.
    if ( driving && place.m_country && !place.m_underwater && !m_car.fallen() )
    {
        float &far = m_gear.m_driven[place.m_country];
        const float before = far;
        far += std::max( 0.0f, m_car.m_speed ) * h;
        if ( before < StickerMetres && far >= StickerMetres && addSticker( m_records.m_stickers, place.m_country ) &&
             m_settings.m_stickers )
            popup( "NEW STICKER", stickerOf( place.m_country ), Ink, 0.8f, 2.6f, true );
    }
    std::string v;
    if ( driving && tryOut( "shelf", v ) )
    {
        // Testing: the shelf's page, for a picture from a run.
        m_state = StateE::PASSPORT;
        m_passportPage = static_cast<int>( PassportE::SOUVENIRS );
        m_passportSheet = std::atoi( v.c_str() );
        return;
    }
    if ( driving && tryOut( "wash", v ) && !m_wash.m_waiting && m_wash.m_lastStage < 0 )
    {
        // Testing: a wash right ahead.
        m_wash.m_waiting = true;
        m_wash.m_lastStage = 1000000;
        m_wash.m_s = m_car.m_s + 7.0;
        m_wash.m_side = place.m_country && countryInfo( place.m_country ).m_left ? -1.0f : 1.0f;
        const Segment &seg = m_track->segment( static_cast<long>( m_wash.m_s / SegmentLength ) );
        m_wash.m_x = m_wash.m_side * ( seg.m_halfWidth + RumbleWidth + 1.2f );
        m_wash.m_place = here;
        if ( v == "hold" ) m_car.m_x = m_wash.m_x - m_wash.m_side * 3.0f;
    }
    if ( tryOut( "wash", v ) && v == "hold" && m_wash.m_waiting ) m_car.m_speed = 0.0f;
    WashEvents ev;
    m_wash.m_keepOff = m_passenger.m_state == PassengerStateE::WAITING ? m_passenger.m_s : -1.0;
    m_wash.update( h, *m_track, m_car.m_s, m_car.m_x, m_car.fallen() ? 100.0f : m_car.m_speed,
                   washesStand() && driving, m_soil, ev );
    if ( ev.m_spotted )
    {
        popup( "CAR WASH AHEAD", m_wash.m_side < 0.0f ? "STOP BESIDE IT ON THE LEFT" : "STOP BESIDE IT ON THE RIGHT",
               Cyan, 0.85f, 3.0f );
        m_audio.play( SfxE::SELECT );
    }
    if ( ev.m_started ) m_audio.play( SfxE::SELECT );
    if ( ev.m_done )
    {
        m_score += WashBonus;
        m_shine = 1.6f;
        popup( "CLEAN AND SHINING", format( "+%d", WashBonus ), Cyan, 1.0f, 2.8f );
        m_audio.playOnBeat( SfxE::CHECKPOINT );
        giveSouvenir( biomeDef( m_wash.m_place ).m_country,
                      m_track->seed() * 7919 + static_cast<uint64_t>( m_wash.m_s ), false );
    }
    // Water and foam while it runs, glints when it is done.
    Rng       &r = m_particles.m_rng;
    const bool bike = m_car.m_spec.m_bike;
    const float half = 0.5f * m_car.m_spec.m_length;
    if ( m_wash.m_busy )
        for ( int i = 0; i < 4; ++i )
        {
            const bool foam = i < 2;
            Particle   p;
            p.m_pos = m_track->pointAt( m_car.m_s + r.range( -half, half ),
                                        m_car.m_x + r.range( -1.0f, 1.0f ) * ( bike ? 0.35f : 0.95f ),
                                        foam ? r.range( 0.4f, bike ? 1.2f : 1.4f ) : r.range( 1.7f, 2.2f ) );
            p.m_vel = foam ? Vector3{ r.range( -0.2f, 0.2f ), r.range( -0.5f, -0.1f ), r.range( -0.2f, 0.2f ) }
                           : Vector3{ r.range( -0.8f, 0.8f ), r.range( -3.0f, -1.5f ), r.range( -0.8f, 0.8f ) };
            p.m_maxLife = foam ? r.range( 0.4f, 0.8f ) : 0.5f;
            p.m_size = foam ? r.range( 0.08f, 0.17f ) : 0.03f;
            p.m_color = foam ? Color{ 244, 248, 255, 190 } : Color{ 170, 210, 250, 200 };
            p.m_streak = !foam;
            m_particles.emit( p );
        }
    if ( m_shine > 0.0f )
    {
        m_shine -= h;
        if ( r.chance( 14.0f * h ) )
        {
            Particle p;
            p.m_pos = m_track->pointAt( m_car.m_s + r.range( -half, half ),
                                        m_car.m_x + r.range( -1.0f, 1.0f ) * ( bike ? 0.3f : 0.9f ),
                                        r.range( 0.5f, 1.3f ) );
            p.m_vel = Vector3Scale( m_car.pose( *m_track ).m_forward, m_car.m_speed );
            p.m_maxLife = 0.25f;
            p.m_size = 0.06f;
            p.m_color = Color{ 255, 255, 235, 255 };
            p.m_glow = 4.0f;
            m_particles.emit( p );
        }
    }
}

void Game::traceScene( SceneInput &in )
{
    in.m_grime = m_soil.m_film;
    in.m_grimeColor = m_soil.m_color;
    in.m_splash = m_soil.m_splash;
    in.m_stickers = m_settings.m_stickers && !m_car.m_spec.m_sled
                        ? m_gear.stickers( Livery{ m_carIndex, m_paintIndex, 0, 0, 0, -1 }, m_records.m_stickers )
                        : nullptr;
    if ( !m_wash.m_waiting || !m_track || m_demo ) return;
    // The stand beside the road, the country's petrol station behind it.
    const Segment &seg = m_track->segment( static_cast<long>( m_wash.m_s / SegmentLength ) );
    const float    edge = seg.m_halfWidth + RumbleWidth;
    const auto     put = [&]( const Mesh *mesh, double s, float out )
    {
        if ( !mesh ) return;
        const Pose  p = roadPose( *m_track, s, m_wash.m_side * ( edge + out ), 0.0f );
        const float yaw = std::atan2( p.m_forward.x, p.m_forward.z ) + ( m_wash.m_side < 0.0f ? PI : 0.0f );
        in.m_pieces.push_back( { mesh, p.m_pos, yaw } );
    };
    put( m_gear.stand( washKind( m_wash.m_place ) ), m_wash.m_s + 3.0, 4.2f );
    put( m_gear.station( m_wash.m_place ), m_wash.m_s + 18.0, 15.0f );
    const float ahead = static_cast<float>( m_wash.m_s - m_car.m_s );
    if ( m_models.m_waitingMark.vertexCount && ahead > 0.0f && ahead < static_cast<float>( WashNotice ) &&
         m_wash.m_washed < WashSeconds )
    {
        const Pose p = roadPose( *m_track, m_wash.m_s, m_wash.m_x, 0.0f );
        ScenePiece mark{ &m_models.m_waitingMark, p.m_pos, std::atan2( p.m_forward.x, p.m_forward.z ) };
        mark.m_scale = std::clamp( ahead / 20.0f, 0.8f, 16.0f );
        mark.m_pos.m_y += 3.6 + static_cast<double>( mark.m_scale ) *
                                    ( 0.18 + 0.14 * std::sin( static_cast<double>( m_time ) * 5.0 ) );
        mark.m_shadow = false;
        in.m_pieces.push_back( mark );
    }
}

}   // namespace sunstreak
