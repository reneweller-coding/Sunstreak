/**
 * @file GameTwo.cpp
 * @brief Two players on a split screen: the set-up, the second player's seat, what happens between the two, the split
 *        picture with its heads-up displays, and the duel's results.
 * @author Rene Weller
 */
#include "Game.h"
#include "Sled.h"

#include "Crash.h"
#include "Seat.h"
#include "UiCommon.h"
#include "VectorFont.h"

#include <cmath>

namespace sunstreak
{

using namespace ui;

namespace
{

constexpr int    DuelKm[3] = { 5, 10, 20 };          ///< the duel's lengths
constexpr int    DuelTraffic[4] = { 0, 2, 5, 8 };    ///< its traffic densities (TrackParams::m_traffic)
constexpr float  DuelWait = 30.0f;                   ///< how long the winner waits for the other at the line (s)
constexpr int    SetupRows = 10;                     ///< vehicle, paint, ready, and the seven shared ones
constexpr int    ReadyRow = 2;                       ///< the row READY

/**
 * @brief A player's colour on the screens.
 * @param[in] seat  0 or 1
 * @return the colour
 */
Color seatColor( int seat )
{
    return seat == 0 ? Accent : Cyan;
}

/**
 * @brief How a player's controls are written on the set-up screen.
 * @param[in] d  the device
 * @return two lines: driving, and the rest
 */
std::pair<const char *, const char *> deviceHint( SeatDeviceE d )
{
    switch ( d )
    {
    case SeatDeviceE::PAD_ONE:
        return { "GAMEPAD 1:  STICK, TRIGGERS, B BOOST", "Y CAMERA, R3 LOOK BACK, DPAD UP HORN" };
    case SeatDeviceE::PAD_TWO:
        return { "GAMEPAD 2:  STICK, TRIGGERS, B BOOST", "Y CAMERA, R3 LOOK BACK, DPAD UP HORN" };
    case SeatDeviceE::KEYS_ALL:
        return { "KEYBOARD:  ARROWS OR W A S D, SHIFT BOOST", "C CAMERA, X LOOK BACK, F HORN" };
    case SeatDeviceE::KEYS_ARROWS:
        return { "ARROWS,  RIGHT SHIFT BOOST,  ENTER HORN", "BACKSPACE CAMERA, RIGHT CTRL LOOK BACK" };
    case SeatDeviceE::KEYS_WASD:
        return { "W A S D,  LEFT SHIFT OR SPACE BOOST", "C CAMERA, X LOOK BACK, F HORN" };
    }
    return { "", "" };
}

}   // namespace

Game::~Game() = default;

void Game::swapSeat()
{
    Seat &o = *m_two;
    using std::swap;
    swap( m_car, o.m_car );
    swap( m_carIndex, o.m_carIndex );
    swap( m_paintIndex, o.m_paintIndex );
    swap( m_ev, o.m_ev );
    swap( m_raceEv, o.m_raceEv );
    swap( m_crash, o.m_crash );
    swap( m_scraping, o.m_scraping );
    swap( m_wasScraping, o.m_wasScraping );
    swap( m_scrapeSide, o.m_scrapeSide );
    swap( m_landed, o.m_landed );
    swap( m_landImpact, o.m_landImpact );
    swap( m_bumpEvent, o.m_bumpEvent );
    swap( m_shifted, o.m_shifted );
    swap( m_backfire, o.m_backfire );
    swap( m_wasBoosting, o.m_wasBoosting );
    swap( m_wasInFord, o.m_wasInFord );
    swap( m_greetBack, o.m_greetBack );
    swap( m_greetRest, o.m_greetRest );
    swap( m_driftRun, o.m_driftRun );
    swap( m_driftCalm, o.m_driftCalm );
    swap( m_lastDraft, o.m_lastDraft );
    swap( m_draftShown, o.m_draftShown );
    swap( m_aquaShown, o.m_aquaShown );
    swap( m_brakeHeat, o.m_brakeHeat );
    swap( m_headFlash, o.m_headFlash );
    swap( m_flashCool, o.m_flashCool );
    swap( m_hornCool, o.m_hornCool );
    swap( m_skidOn, o.m_skidOn );
    swap( m_skidLast, o.m_skidLast );
    swap( m_monsoon, o.m_monsoon );
    swap( m_lastEnv, o.m_lastEnv );
    swap( m_cam, o.m_cam );
    swap( m_camX, o.m_camX );
    swap( m_camY, o.m_camY );
    swap( m_camLean, o.m_camLean );
    swap( m_lookingBack, o.m_lookingBack );
    swap( m_cockpit, o.m_cockpit );
    swap( m_seat, o.m_seat );
    swap( m_swing, o.m_swing );
    swap( m_swingVel, o.m_swingVel );
    swap( m_fov, o.m_fov );
    swap( m_camInit, o.m_camInit );
    swap( m_blur, o.m_blur );
    swap( m_aberration, o.m_aberration );
    swap( m_finished, o.m_finished );
    swap( m_finishedFor, o.m_finishedFor );
    swap( m_place, o.m_place );
    swap( m_ownTime, o.m_ownTime );
    swap( m_score, o.m_score );
    swap( m_lastS, o.m_lastS );
    swap( m_overtakes, o.m_overtakes );
    swap( m_nearMisses, o.m_nearMisses );
    swap( m_combo, o.m_combo );
    swap( m_comboTimer, o.m_comboTimer );
    swap( m_topSpeed, o.m_topSpeed );
    swap( m_popups, o.m_popups );
    swap( m_pedestrians, o.m_pedestrians );
    swap( m_critters, o.m_critters );
    swap( m_roamers, o.m_roamers );
    swap( m_fieldHands, o.m_fieldHands );
    swap( m_players, o.m_players );
    swap( m_pedEv, o.m_pedEv );
    swap( m_settings.m_camera, o.m_camera );
    swap( m_input.m_lookBack, o.m_lookBack );
    m_haptics.swapWith( o.m_haptics );
    m_models.swapDress( o.m_dress );
    m_seatNow ^= 1;
}

double Game::leadS() const
{
    return m_two ? std::max( m_car.m_s, m_two->m_car.m_s ) : m_car.m_s;
}

double Game::trailS() const
{
    return m_two ? std::min( m_car.m_s, m_two->m_car.m_s ) : m_car.m_s;
}

void Game::openTwoSetup()
{
    // Places to duel at: the eight classic ones and every place driven through.
    m_twoPlaces = duelPlaces( [this]( int b ) { return m_records.m_seen.test( static_cast<size_t>( b ) ); } );
    m_twoSetup.m_place = std::clamp( m_twoSetup.m_place, 0, static_cast<int>( m_twoPlaces.size() ) );
    m_twoCursor[0] = m_twoCursor[1] = ReadyRow;
    m_twoReady[0] = m_twoReady[1] = false;
    m_input.m_twoSeats = true;
    m_state = StateE::TWO_SETUP;
    m_stateTime = 0.0f;
}

void Game::endTwo()
{
    if ( !m_two ) return;
    m_audio.setSecondEngine( nullptr );
    m_models.unloadDress( m_two->m_dress );
    m_two.reset();
    m_input.m_twoSeats = false;
    m_carIndex = m_soloCar;
    m_paintIndex = m_soloPaint;
    m_settings.m_camera = m_soloCamera;
    applyLivery();
}

void Game::startTwo( double behind )
{
    endTwo();
    const TwoSetup w = m_twoSetup;
    m_soloCar = m_carIndex;
    m_soloPaint = m_paintIndex;
    m_soloCamera = m_settings.m_camera;
    m_carIndex = w.m_car[0];
    m_paintIndex = w.m_paint[0];
    m_settings.m_camera %= 3;   // (the cockpit's drawing needs the whole window)
    applyLivery();
    if ( w.m_tour )
        startTravel();
    else
    {
        int place = m_options.m_startBiome;
        if ( w.m_place > 0 && w.m_place <= static_cast<int>( m_twoPlaces.size() ) )
            place = m_twoPlaces[static_cast<size_t>( w.m_place - 1 )];
        else if ( place < 0 )
            place = m_twoPlaces.empty() ? 0 : m_twoPlaces[randomSeed() % m_twoPlaces.size()];
        TrackSetup s;
        s.m_seed = m_options.m_seed ? ( ( m_options.m_seed & 0x1FFFFFFFull ) | 1ull ) : randomSeed();
        s.m_params.m_biome = place;
        s.m_params.m_length = 1000.0 * DuelKm[w.m_length];
        s.m_params.m_traffic = DuelTraffic[w.m_traffic];
        s.m_race = true;
        startTrack( s, ModeE::CUSTOM );
        if ( !w.m_rivals ) m_race.m_rivals.clear();
        m_ghost = {};
    }
    // The second player beside the first (or so far behind), in the other lane.
    const Segment &seg = m_track->segment( static_cast<long>( m_car.m_s / SegmentLength ) );
    const double   s = m_car.m_s - behind;
    float          x = -m_car.m_x;
    if ( std::abs( x - m_car.m_x ) < 2.4f ) x = m_car.m_x + ( m_car.m_x > 0.0f ? -3.2f : 3.2f );
    x = clampf( x, -seg.m_halfWidth + 1.2f, seg.m_halfWidth - 1.2f );

    auto two = std::make_unique<Seat>();
    two->m_carIndex = w.m_car[1];
    two->m_paintIndex = w.m_paint[1];
    two->m_camera = m_settings.m_camera;
    two->m_popups = m_popups;
    two->m_car = m_car;
    two->m_lastS = s;
    two->m_haptics.init( 1 );
    m_two = std::move( two );
    {
        SeatTurn turn( *this );
        m_car.reset( carSpec( m_carIndex ), s, x, *m_track );
        m_car.m_frozen = true;
        m_models.buildLivery( Livery{ m_carIndex, m_paintIndex } );
        sledCheck( true );
        m_pedestrians.reset( m_seed, s );
        m_critters.reset( m_seed, s );
        m_roamers.reset( m_seed, s );
        m_fieldHands.reset();
        m_players.reset( m_seed );
        m_camInit = false;
        updateCamera( 0.016f );
    }
    m_input.m_twoSeats = true;
    m_twoPads = m_input.m_pads;
    m_world.update( *m_track, trailS(), leadS(), 1000 );
    updateCamera( 0.016f );
}

void Game::twoBeginFrame( bool autopilotOn )
{
    SeatTurn turn( *this );
    m_ev = TrafficEvents{};
    m_raceEv = RaceEvents{};
    m_crash = 0.0f;
    m_scraping = false;
    m_landed = false;
    m_landImpact = 0.0f;
    m_bumpEvent = 0;
    m_shifted = false;
    m_backfire = false;
    m_seatIn = autopilotOn || m_finished ? autopilot() : m_input.car( 1 );
}

void Game::twoContact( float h )
{
    PlayerCar &a = m_car;
    PlayerCar &b = m_two->m_car;
    if ( a.m_airborne || b.m_airborne || a.m_grace > 0.0f || b.m_grace > 0.0f || a.fallen() || b.fallen() ) return;
    if ( std::abs( a.m_s - b.m_s ) > 0.5 * static_cast<double>( a.m_spec.m_length + b.m_spec.m_length ) + 4.0 ) return;
    CrashBody other = playerBody( b );
    PlayerHit hit;
    if ( !crashPlayer( a, other, h, hit ) ) return;
    // The same impulse for the other car.
    b.m_s = other.m_s;
    b.m_x += clampf( other.m_x - b.m_x, -0.2f, 0.2f );
    b.impact( hit.m_dvs, hit.m_dvx, 0.0f, hit.m_crash );
    if ( hit.m_change <= 0.4f ) return;
    const float strength = clampf( 0.22f + hit.m_change / 18.0f, 0.0f, 1.0f );
    a.m_shake = std::max( a.m_shake, strength );
    b.m_shake = std::max( b.m_shake, strength );
    m_ev.m_hit = std::max( m_ev.m_hit, strength );
    m_ev.m_crashes.push_back( { hit.m_s, hit.m_x, hit.m_change, CrashKindE::CAR } );
    m_two->m_ev.m_hit = std::max( m_two->m_ev.m_hit, strength );
}

void Game::twoRules( float h )
{
    const bool duel = !m_twoSetup.m_tour;
    m_raceTime += h;
    for ( int seat = 0; seat < 2; ++seat )
    {
        SeatTurn turn( *this, seat == 1 );
        m_topSpeed = std::max( m_topSpeed, m_car.m_speed );
        if ( !duel || m_race.m_finishS <= 0.0 ) continue;
        if ( !m_finished && m_car.m_s >= m_race.m_finishS )
        {
            m_finished = true;
            m_ownTime = m_raceTime - static_cast<float>( ( m_car.m_s - m_race.m_finishS ) / std::max( 1.0f, m_car.m_speed ) );
            m_place = 1;
            for ( const Rival &r : m_race.m_rivals )
                if ( r.m_finished && r.m_finishTime < m_ownTime ) ++m_place;
            const bool first = !m_two->m_finished;   // (during a turn m_two holds the other one)
            if ( !first ) ++m_place;
            popup( first ? "FIRST OVER THE LINE" : "FINISH", clockText( m_ownTime ), first ? Gold : Ink, 1.2f, 3.5f );
            m_audio.playOnBeat( first ? SfxE::VICTORY : SfxE::STAGE );
        }
        if ( m_finished ) m_finishedFor += h;
    }

    // The gap: the road is only there around the two, so it is limited.
    const bool firstLeads = m_car.m_s >= m_two->m_car.m_s;
    const double lead = leadS(), gap = lead - trailS();
    {
        SeatTurn turn( *this, firstLeads );   // now m_car is the one behind
        const GapRule rule = gapRule( gap, m_twoSetup.m_catchUp );
        if ( !m_finished && !m_two->m_finished )
        {
            if ( rule.m_accel > 0.0f && m_car.m_throttle > 0.3f && !m_car.m_airborne && m_car.m_crashTimer <= 0.0f &&
                 m_car.m_speed < m_car.m_spec.m_topSpeed * 1.1f )
                m_car.m_speed += rule.m_accel * h;
            if ( rule.m_setBack )
            {
                const double   s = lead - GapBack;
                const Segment &seg = m_track->segment( static_cast<long>( s / SegmentLength ) );
                const float    x = clampf( m_car.m_x, -seg.m_halfWidth + 1.2f, seg.m_halfWidth - 1.2f );
                const float    speed = std::max( m_car.m_speed, 0.8f * m_two->m_car.m_speed );
                const float    tank = m_car.m_boostTank;
                m_car.reset( carSpec( m_carIndex ), s, x, *m_track );
                sledCheck( true );
                m_car.m_speed = speed;
                m_car.m_boostTank = tank;
                m_car.m_grace = CaughtUpGrace;
                m_lastS = s;
                m_camInit = false;
                m_skidOn[0] = m_skidOn[1] = false;
                popup( "CAUGHT UP", "", Cyan, 1.0f, 2.4f );
            }
        }
    }

    if ( duel )
    {
        const bool one = m_finished, other = m_two->m_finished;
        const float waited = std::max( one ? m_finishedFor : 0.0f, other ? m_two->m_finishedFor : 0.0f );
        if ( ( one && other && std::min( m_finishedFor, m_two->m_finishedFor ) > 2.0f ) || waited > DuelWait )
        {
            const int winner = !other ? 0 : !one ? 1 : m_ownTime <= m_two->m_ownTime ? 0 : 1;
            ++m_twoWins[winner];
            m_twoWinner = winner;
            m_state = StateE::TWO_RESULTS;
            m_stateTime = 0.0f;
            m_menuIndex = 0;
        }
        return;
    }
    // Together on the tour: the one in front drives the road's rules (places, forks, ferries).
    {
        SeatTurn     turn( *this, m_two->m_car.m_s > m_car.m_s );
        const size_t had = m_popups.size();
        timeAttackRules( h );
        // What is news of the road shows on both halves.
        for ( size_t i = had; i < m_popups.size(); ++i ) m_two->m_popups.push_back( m_popups[i] );
    }
}

void Game::twoLanding()
{
    // Off a ferry or a car train: the second car beside the first.
    const Segment &seg = m_track->segment( static_cast<long>( m_car.m_s / SegmentLength ) );
    const double   s = m_car.m_s;
    float          x = m_car.m_x + ( m_car.m_x > 0.0f ? -3.2f : 3.2f );
    x = clampf( x, -seg.m_halfWidth + 1.2f, seg.m_halfWidth - 1.2f );
    SeatTurn turn( *this );
    m_car.reset( carSpec( m_carIndex ), s, x, *m_track );
    sledCheck( true );
    m_skidOn[0] = m_skidOn[1] = false;
    m_pedestrians.reset( m_seed ^ static_cast<uint64_t>( s ), s );
    m_critters.reset( m_seed ^ static_cast<uint64_t>( s ), s );
    m_roamers.reset( m_seed ^ static_cast<uint64_t>( s ), s );
    m_fieldHands.reset();
    m_players.reset( m_seed ^ static_cast<uint64_t>( s ) );
    m_lastS = s;
    m_camInit = false;
}

void Game::twoWeather( float dt )
{
    SeatTurn    turn( *this );
    WeatherE    here = WeatherE::NONE;
    const float wet = frontAt( m_car.m_s, here );
    const float lose = here == WeatherE::SNOW                            ? 0.22f
                       : here == WeatherE::SANDSTORM                     ? 0.08f
                       : here == WeatherE::MONSOON                       ? 0.16f
                       : here == WeatherE::FOG || here == WeatherE::NONE || here == WeatherE::WHITEOUT || here == WeatherE::KATABATIC ? 0.0f
                                                                         : 0.12f;
    m_monsoon = here == WeatherE::MONSOON ? wet : 0.0f;
    if ( here == WeatherE::KATABATIC && m_car.m_speed > 3.0f )
        m_car.m_x += dt * wet * ( 0.8f + 0.55f * std::sin( static_cast<float>( m_car.m_s ) * 0.03f ) ) *
                     std::min( 1.0f, m_car.m_speed / 25.0f );
    m_car.m_monsoon = m_monsoon > 0.4f;
    m_car.m_weatherGrip = 1.0f - lose * wet;
    const Environment env = sceneEnvironment( m_car.m_s + 30.0 );
    m_car.m_rain = env.m_rain;
    m_car.m_weatherGrip *= 1.0f - 0.12f * smoothstepf( 0.05f, 0.4f, env.m_snow );
}

bool Game::twoViews() const
{
    return m_two && ( m_state == StateE::RACE || m_state == StateE::COUNTDOWN || m_state == StateE::PAUSED ||
                      m_state == StateE::TWO_RESULTS ||
                      ( m_state == StateE::SETTINGS && m_settingsReturn == StateE::PAUSED ) );
}

void Game::twoScene( SceneInput &in )
{
    in.m_split = true;
    // The other player's vehicle, dressed as it is, with its lamps. (During a turn m_two holds the other one.)
    const Seat &o = *m_two;
    in.m_other = &o.m_car;
    in.m_otherCar = o.m_carIndex;
    in.m_otherPaint = o.m_paintIndex;
    in.m_otherDress = &o.m_dress;
    if ( o.m_car.m_braking )
    {
        const Pose  p = o.m_car.pose( *m_track );
        const float back = -o.m_car.m_spec.m_length * 0.5f - 0.02f;
        for ( float side : { -1.0f, 1.0f } )
        {
            const float left = o.m_car.m_spec.m_bike ? 0.0f : side * o.m_car.m_spec.m_width * 0.32f;
            Vec3d       at = p.m_pos;
            at.m_x += static_cast<double>( p.m_left.x * left + p.m_up.x * 0.6f + p.m_forward.x * back );
            at.m_y += static_cast<double>( p.m_left.y * left + p.m_up.y * 0.6f + p.m_forward.y * back );
            at.m_z += static_cast<double>( p.m_left.z * left + p.m_up.z * 0.6f + p.m_forward.z * back );
            in.m_glows.push_back( { at, Color{ 255, 36, 22, 200 }, 0.22f, 0.6f } );
        }
    }
}

void Game::drawSeatHud( int seat, const Rectangle &r )
{
    const float u = std::min( r.height / 420.0f, r.width / 760.0f );
    const float l = r.x, t = r.y, w = r.width, h = r.height;
    const bool  duel = !m_twoSetup.m_tour;
    const bool  mph = m_settings.m_units == UnitsE::MPH;

    // Speed, gear and boost bottom right.
    const float bx = l + w - 22.0f * u, by = t + h - 22.0f * u;
    drawTextFx( format( "%d", static_cast<int>( m_car.m_speed * ( mph ? 2.23694f : 3.6f ) ) ), bx - 48.0f * u,
                by - 62.0f * u, 40.0f * u, Ink, AlignE::RIGHT, 0.3f );
    drawText( mph ? "MPH" : "KM/H", bx, by - 36.0f * u, 11.0f * u, Dim, AlignE::RIGHT );
    drawTextFx( m_car.m_reverse ? std::string( "R" ) : format( "%d", m_car.m_gear ), bx, by - 62.0f * u, 22.0f * u,
                Accent, AlignE::RIGHT, 0.3f );
    DrawRectangle( static_cast<int>( bx - 130.0f * u ), static_cast<int>( by - 12.0f * u ), static_cast<int>( 130.0f * u ),
                   static_cast<int>( 8.0f * u ), Color{ 0, 0, 0, 120 } );
    DrawRectangle( static_cast<int>( bx - 130.0f * u ), static_cast<int>( by - 12.0f * u ),
                   static_cast<int>( 130.0f * u * clampf( m_car.m_boostTank, 0.0f, 1.0f ) ), static_cast<int>( 8.0f * u ),
                   Cyan );

    drawMinimap( l + 14.0f * u, t + h - 114.0f * u, 140.0f * u, 100.0f * u );

    // Where one stands, top left. (During a turn m_two holds the other one.)
    const double gap = m_car.m_s - m_two->m_car.m_s;
    const std::string gapText = format( "%+d M", static_cast<int>( std::lround( gap ) ) );
    const float x = l + 18.0f * u, y = t + 14.0f * u;
    drawText( format( "PLAYER %d", seat + 1 ), x, y, 12.0f * u, seatColor( seat ) );
    if ( duel && !m_race.m_rivals.empty() )
    {
        const int place = m_finished ? m_place : m_race.position( m_car ) + ( gap < 0.0 ? 1 : 0 );
        drawTextFx( format( "P %d/%d", place, static_cast<int>( m_race.m_rivals.size() ) + 2 ), x, y + 23.0f * u,
                    30.0f * u, Ink, AlignE::LEFT, 0.3f );
        drawText( gapText, x, y + 59.0f * u, 14.0f * u, gap >= 0.0 ? Green : Red );
    }
    else
        drawTextFx( gapText, x, y + 23.0f * u, 30.0f * u, gap >= 0.0 ? Green : Red, AlignE::LEFT, 0.3f );
    // Time and the way to go, top right.
    if ( duel )
    {
        drawTextFx( clockText( m_finished ? m_ownTime : m_raceTime ), l + w - 18.0f * u, y, 22.0f * u, Ink,
                    AlignE::RIGHT, 0.3f );
        const double left = std::max( 0.0, m_race.m_finishS - m_car.m_s );
        drawText( format( "%.1f %s TO GO", left / ( mph ? 1609.344 : 1000.0 ), mph ? "MI" : "KM" ), l + w - 18.0f * u,
                  y + 28.0f * u, 12.0f * u, Accent, AlignE::RIGHT );
    }
    else
        drawText( placeName( m_track->biomeMix( m_car.m_s ).m_from ), l + w - 18.0f * u, y, 13.0f * u, Accent,
                  AlignE::RIGHT );

    // Messages of this half.
    float py = t + h * 0.2f;
    for ( const Popup &p : m_popups )
    {
        const float k = std::min( 1.0f, p.m_age * 6.0f ) * std::max( 0.0f, std::min( 1.0f, ( p.m_life - p.m_age ) * 3.0f ) );
        if ( p.m_minor ) continue;
        Color c = p.m_color;
        c.a = static_cast<unsigned char>( 230.0f * k );
        Color s = Ink;
        s.a = c.a;
        const float size = 22.0f * u * std::min( 1.2f, p.m_size );
        drawTextFx( p.m_text, l + w * 0.5f, py, size, c, AlignE::CENTER, 0.6f * k );
        py += size * 1.25f;
        if ( !p.m_sub.empty() )
        {
            drawText( p.m_sub, l + w * 0.5f, py, size * 0.55f, s, AlignE::CENTER );
            py += size * 0.9f;
        }
    }
}

void Game::twoSetupMenu( const MenuInput &m )
{
    int &tr = m_twoSetup.m_traffic;
    for ( int seat = 0; seat < 2; ++seat )
    {
        const MenuInput k = m_input.menu( seat );
        int            &row = m_twoCursor[seat];
        if ( k.m_up ) row = ( row + SetupRows - 1 ) % SetupRows;
        if ( k.m_down ) row = ( row + 1 ) % SetupRows;
        const int d = ( k.m_right ? 1 : 0 ) - ( k.m_left ? 1 : 0 );
        if ( k.m_up || k.m_down || d != 0 ) m_audio.play( SfxE::TICK );
        const auto turn = [d]( int v, int n ) { return ( v + d + n ) % n; };
        if ( d != 0 )
        {
            int &car = m_twoSetup.m_car[seat];
            int &paint = m_twoSetup.m_paint[seat];
            switch ( row )
            {
            case 0:
                do car = turn( car, DriveCount );
                while ( !m_records.carUnlocked( car ) );
                break;
            case 1:
                do paint = turn( paint, PaintCount );
                while ( !m_records.paintUnlocked( paint ) );
                break;
            case 3: m_twoSetup.m_tour = !m_twoSetup.m_tour; break;
            case 4: m_twoSetup.m_place = turn( m_twoSetup.m_place, static_cast<int>( m_twoPlaces.size() ) + 1 ); break;
            case 5: m_twoSetup.m_length = turn( m_twoSetup.m_length, 3 ); break;
            case 6: m_twoSetup.m_rivals = !m_twoSetup.m_rivals; break;
            case 7: tr = turn( tr, 4 ); break;
            case 8: m_twoSetup.m_side = !m_twoSetup.m_side; break;
            case 9: m_twoSetup.m_catchUp = !m_twoSetup.m_catchUp; break;
            default: break;
            }
        }
        if ( k.m_accept )
        {
            if ( row == ReadyRow )
                m_twoReady[seat] = !m_twoReady[seat];
            else
                row = ReadyRow;
            m_audio.play( SfxE::SELECT );
        }
        if ( k.m_back && m_twoReady[seat] )
        {
            m_twoReady[seat] = false;
            return;
        }
    }
    if ( m.m_back )
    {
        m_input.m_twoSeats = false;
        m_state = StateE::TITLE;
        m_menuIndex = static_cast<int>( TitleE::TWO_PLAYERS );
        return;
    }
    if ( m_twoReady[0] && m_twoReady[1] ) startTwo( 0.0 );
}

void Game::drawTwoSetup()
{
    const float W = static_cast<float>( GetScreenWidth() ), H = static_cast<float>( GetScreenHeight() );
    const float u = unit();
    drawTextFx( "TWO PLAYERS", W * 0.5f, 26.0f * u, 34.0f * u, Accent, AlignE::CENTER, 0.8f );
    // Each player's own column.
    const float cw = 500.0f * u, gap = 24.0f * u, top = 84.0f * u, ch = 196.0f * u;
    for ( int seat = 0; seat < 2; ++seat )
    {
        const float x = W * 0.5f + ( seat == 0 ? -cw - gap * 0.5f : gap * 0.5f ), mid = x + cw * 0.5f;
        panel( x, top, cw, ch );
        drawText( format( "PLAYER %d", seat + 1 ), mid, top + 12.0f * u, 18.0f * u, seatColor( seat ), AlignE::CENTER );
        const std::string values[3] = { carSpec( m_twoSetup.m_car[seat] ).m_name, paintName( m_twoSetup.m_paint[seat] ),
                                        m_twoReady[seat] ? "READY!" : "PRESS WHEN READY" };
        for ( int row = 0; row < 3; ++row )
        {
            const float ry = top + ( 46.0f + 32.0f * static_cast<float>( row ) ) * u;
            const bool  sel = m_twoCursor[seat] == row;
            if ( sel )
                DrawRectangleRounded( Rectangle{ x + 14.0f * u, ry - 6.0f * u, cw - 28.0f * u, 28.0f * u }, 0.3f, 6,
                                      Fade( seatColor( seat ), 0.28f ) );
            const Color c = row == 2 && m_twoReady[seat] ? Green : sel ? Ink : Dim;
            drawText( sel && row < 2 ? "< " + lang::text( values[row] ) + " >" : values[row], mid, ry, 16.0f * u, c, AlignE::CENTER );
        }
        DrawRectangle( static_cast<int>( x + cw - 40.0f * u ), static_cast<int>( top + 74.0f * u ), static_cast<int>( 18.0f * u ),
                       static_cast<int>( 18.0f * u ), paintColor( m_twoSetup.m_paint[seat] ) );
        const auto hint = deviceHint( seatDevice( seat, m_input.m_pads ) );
        drawText( hint.first, mid, top + 148.0f * u, 10.0f * u, Dim, AlignE::CENTER );
        drawText( hint.second, mid, top + 168.0f * u, 10.0f * u, Dim, AlignE::CENTER );
    }
    // What both share.
    static const char *const traffic[4] = { "OFF", "LIGHT", "NORMAL", "DENSE" };
    const bool               tour = m_twoSetup.m_tour;
    const std::string        place = tour ? "THE WORLD TOUR"
                                     : m_twoSetup.m_place == 0
                                         ? "RANDOM"
                                         : placeName( static_cast<BiomeE>(
                                               m_twoPlaces[static_cast<size_t>( m_twoSetup.m_place - 1 )] ) );
    const std::string labels[7] = { "MODE", "PLACE", "LENGTH", "RIVALS", "TRAFFIC", "SPLIT", "CATCH-UP" };
    const std::string values[7] = { tour ? "TOUR TOGETHER" : "DUEL",
                                    place,
                                    tour ? "NO END" : format( "%d KM", DuelKm[m_twoSetup.m_length] ),
                                    tour ? "-" : m_twoSetup.m_rivals ? "TEN" : "NONE",
                                    tour ? "AS SET" : traffic[m_twoSetup.m_traffic],
                                    m_twoSetup.m_side ? "SIDE BY SIDE" : "TOP AND BOTTOM",
                                    m_twoSetup.m_catchUp ? "ON" : "OFF" };
    const float sw = 640.0f * u, sx = W * 0.5f - sw * 0.5f, sy = top + ch + 16.0f * u;
    panel( sx, sy, sw, 7.0f * 32.0f * u + 20.0f * u );
    for ( int i = 0; i < 7; ++i )
    {
        const float ry = sy + ( 16.0f + 32.0f * static_cast<float>( i ) ) * u;
        for ( int seat = 0; seat < 2; ++seat )
            if ( m_twoCursor[seat] == 3 + i )
                DrawRectangleRounded( Rectangle{ sx + ( 14.0f + 306.0f * static_cast<float>( seat ) ) * u, ry - 6.0f * u,
                                                 306.0f * u, 28.0f * u },
                                      0.3f, 6, Fade( seatColor( seat ), 0.28f ) );
        drawText( labels[i], sx + 30.0f * u, ry, 16.0f * u, Dim, AlignE::LEFT );
        drawText( values[i], sx + sw - 30.0f * u, ry, 16.0f * u, Ink, AlignE::RIGHT );
    }
    drawHint( m_input.m_gamepad ? "[A] READY     [B] BACK     [DPAD] CHOOSE" : "[ENTER] [SPACE] READY     [ESC] BACK",
              W * 0.5f, H - 28.0f * u, 12.0f * u, Color{ 220, 224, 235, 200 }, AlignE::CENTER );
}

void Game::twoResultsMenu( const MenuInput &m )
{
    if ( m_stateTime < 1.0f ) return;   // (a key held over the line must not skip the results)
    if ( m.m_up ) m_menuIndex = ( m_menuIndex + 2 ) % 3;
    if ( m.m_down ) m_menuIndex = ( m_menuIndex + 1 ) % 3;
    if ( m.m_up || m.m_down ) m_audio.play( SfxE::TICK );
    if ( m.m_back ) m_menuIndex = 2;
    if ( !m.m_accept && !m.m_back ) return;
    m_audio.play( SfxE::SELECT );
    if ( m_menuIndex == 0 )
        startTwo( 0.0 );
    else if ( m_menuIndex == 1 )
    {
        endTwo();
        startDemo();
        openTwoSetup();
    }
    else
    {
        endTwo();
        startDemo();
        m_state = StateE::TITLE;
        m_menuIndex = static_cast<int>( TitleE::TWO_PLAYERS );
    }
}

void Game::drawTwoResults()
{
    const float W = static_cast<float>( GetScreenWidth() ), H = static_cast<float>( GetScreenHeight() );
    const float u = unit();
    const float w = 760.0f * u, x = W * 0.5f - w * 0.5f, y = H * 0.5f - 260.0f * u;
    DrawRectangle( 0, 0, static_cast<int>( W ), static_cast<int>( H ), Color{ 0, 0, 0, 110 } );
    panel( x, y, w, 520.0f * u, 215 );
    drawTextFx( format( "PLAYER %d WINS", m_twoWinner + 1 ), W * 0.5f, y + 24.0f * u, 36.0f * u, seatColor( m_twoWinner ),
                AlignE::CENTER, 0.8f );
    const bool mph = m_settings.m_units == UnitsE::MPH;
    for ( int seat = 0; seat < 2; ++seat )
    {
        SeatTurn    turn( *this, seat == 1 );
        const float cx = x + w * ( seat == 0 ? 0.27f : 0.73f );
        drawText( format( "PLAYER %d", seat + 1 ), cx, y + 92.0f * u, 18.0f * u, seatColor( seat ), AlignE::CENTER );
        drawText( carSpec( m_carIndex ).m_name, cx, y + 120.0f * u, 13.0f * u, Dim, AlignE::CENTER );
        drawTextFx( m_finished ? clockText( m_ownTime ) : std::string( "NOT HOME" ), cx, y + 150.0f * u, 30.0f * u, Ink,
                    AlignE::CENTER, 0.3f );
        if ( !m_race.m_rivals.empty() )
            drawText( m_finished ? format( "PLACE %d", m_place ) : std::string( "-" ), cx, y + 196.0f * u, 18.0f * u, Ink,
                      AlignE::CENTER );
        drawText( format( "TOP %d %s", static_cast<int>( m_topSpeed * ( mph ? 2.23694f : 3.6f ) ), mph ? "MPH" : "KM/H" ),
                  cx, y + 228.0f * u, 16.0f * u, Ink, AlignE::CENTER );
    }
    drawText( format( "DUELS WON TONIGHT   %d : %d", m_twoWins[0], m_twoWins[1] ), W * 0.5f, y + 284.0f * u, 18.0f * u,
              Accent, AlignE::CENTER );
    static const char *const items[3] = { "REMATCH", "NEW PLACE", "TITLE" };
    for ( int i = 0; i < 3; ++i )
    {
        const float ry = y + ( 340.0f + 46.0f * static_cast<float>( i ) ) * u;
        if ( i == m_menuIndex )
            DrawRectangleRounded( Rectangle{ W * 0.5f - 180.0f * u, ry - 8.0f * u, 360.0f * u, 36.0f * u }, 0.3f, 6,
                                  Color{ 255, 150, 40, 80 } );
        drawText( items[i], W * 0.5f, ry, 20.0f * u, i == m_menuIndex ? Ink : Dim, AlignE::CENTER );
    }
}

void Game::drawTwo( bool lastFrame, double drawStart )
{
    const int  width = GetScreenWidth(), height = GetScreenHeight();
    const bool side = m_twoSetup.m_side;
    double     renderMs = 0.0;
    for ( int seat = 0; seat < 2; ++seat )
    {
        SeatTurn        turn( *this, seat == 1 );
        const ViewRect  v = seatRect( seat, side, width, height );
        const Rectangle r{ static_cast<float>( v.m_x ), static_cast<float>( v.m_y ), static_cast<float>( v.m_w ),
                           static_cast<float>( v.m_h ) };
        SceneInput      in;
        buildScene( in );
        twoScene( in );
        const double start = GetTime();
        m_renderer.render( in, m_cam, m_settings.m_renderScale, &r, seat );
        renderMs += ( GetTime() - start ) * 1000.0;
        if ( m_state != StateE::TWO_RESULTS ) drawSeatHud( seat, r );
    }
    m_cpuRenderMs += ( static_cast<float>( renderMs ) - m_cpuRenderMs ) * 0.05f;
    m_overlayStart = GetTime();

    const float W = static_cast<float>( width ), H = static_cast<float>( height );
    const float u = unit();
    if ( side )
        DrawRectangle( width / 2 - 2, 0, 4, height, Color{ 10, 10, 14, 255 } );
    else
        DrawRectangle( 0, height / 2 - 2, width, 4, Color{ 10, 10, 14, 255 } );
    if ( m_state == StateE::COUNTDOWN )
    {
        const int n = 3 - static_cast<int>( m_stateTime );
        if ( n >= 1 && n <= 3 )
        {
            const float k = 1.0f - std::fmod( m_stateTime, 1.0f );
            drawTextFx( std::to_string( n ), W * 0.5f, H * 0.5f - 60.0f * u - 30.0f * u * k, ( 120.0f + 60.0f * k ) * u,
                        Accent, AlignE::CENTER, 1.0f );
        }
    }
    else if ( m_state == StateE::PAUSED )
    {
        DrawRectangle( 0, 0, width, height, Color{ 0, 0, 0, 120 } );
        if ( !m_twoNote.empty() ) drawTextFx( m_twoNote, W * 0.5f, H * 0.1f, 24.0f * u, Red, AlignE::CENTER, 0.6f );
        drawPauseMenu();
    }
    else if ( m_state == StateE::SETTINGS )
        drawSettings();
    else if ( m_state == StateE::TWO_RESULTS )
        drawTwoResults();
    finishDraw( lastFrame, drawStart );
}

}   // namespace sunstreak
