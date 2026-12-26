/**
 * @file Car.cpp
 * @brief Arcade car physics.
 * @author Rene Weller
 */
#include "Car.h"

#include "Tide.h"
#include "Crash.h"

#include "Local.h"
#include "Riders.h"
#include "Sled.h"

#include <fstream>

namespace sunstreak
{

namespace
{

constexpr float  GearShare[GearCount] = { 0.25f, 0.41f, 0.56f, 0.71f, 0.86f, 1.0f };   ///< gear top / top speed
constexpr float  GearPull[GearCount] = { 1.0f, 0.86f, 0.73f, 0.61f, 0.51f, 0.43f };    ///< drive per gear
constexpr float  BoostTopShare = 1.14f;   ///< boost lets the engine run past the top speed by this much
constexpr float  ShiftTime = 0.16f;       ///< seconds without drive per shift
constexpr float  ReverseDelay = 0.4f;     ///< the brake held this long at a standstill engages reverse
constexpr float  ReverseTop = 5.5f;       ///< the top speed backwards (m/s, about 20 km/h)
constexpr float  ReverseAccel = 4.0f;     ///< and how fast it gets there (m/s^2)
constexpr double ReverseReach = 150.0;    ///< reverse goes at most this far behind the farthest point reached
constexpr float  MaxDriftYaw = 0.26f;     ///< the most a drift turns the body into the bend (rad, 15 degrees)
constexpr float  MaxPitch = 0.045f;       ///< the most the body pitches braking or accelerating (rad)

// What a motorcycle does otherwise than a car.
constexpr float BikeSteerQuick = 1.25f;    ///< it answers the handlebar this much sooner
constexpr float BikeCarried = 1.03f;       ///< and is carried out of a bend this much more
constexpr float BikeWetLoss = 0.3f;        ///< of what the weather takes of a car's grip, so much more
constexpr float BikeYaw = 0.6f;            ///< it turns less against the road: the lean shows the way
constexpr float LiftAngle = 0.21f;         ///< a wheelie at full throttle (rad, 12 degrees)
constexpr float LiftBoost = 0.35f;         ///< and boosting (20 degrees)
constexpr float LiftLasts = 1.2f;          ///< seconds the front stays up
constexpr float DiveAngle = 0.07f;         ///< the rear lifting under hard braking (4 degrees)

/** @brief How the kinds of motorcycle differ. */
struct BikeTrait
{
    float m_lean;     ///< the most it leans (degrees)
    float m_lift;     ///< 0..1 how readily the front lifts
    float m_dive;     ///< 0..1 how readily the rear does
    float m_wobble;   ///< 0..1 how the handlebar shakes on gravel and sand
    float m_rough;    ///< share of the grip lost off the road (a car: 0.35)
    float m_shake;    ///< factor on the shaking
    float m_drift;    ///< share of a car's drift angle
};

/**
 * @brief The traits of a kind.
 * @param[in] kind  the machine
 * @return them
 */
const BikeTrait &bikeTrait( TwoE kind )
{
    static const BikeTrait naked{ 42.0f, 1.0f, 1.0f, 0.3f, 0.4f, 1.35f, 0.5f };
    static const BikeTrait light{ 42.0f, 0.0f, 1.0f, 0.3f, 0.35f, 1.35f, 0.5f };
    static const BikeTrait chopper{ 30.0f, 0.0f, 0.5f, 1.0f, 0.45f, 1.35f, 0.5f };
    static const BikeTrait longfork{ 27.0f, 0.0f, 0.4f, 1.0f, 0.5f, 1.45f, 0.45f };
    static const BikeTrait bobber{ 32.0f, 0.2f, 0.7f, 0.8f, 0.45f, 1.4f, 0.6f };
    static const BikeTrait bagger{ 31.0f, 0.0f, 0.4f, 0.7f, 0.4f, 1.0f, 0.4f };
    static const BikeTrait enduro{ 38.0f, 0.8f, 1.0f, 0.0f, 0.15f, 0.7f, 0.5f };
    static const BikeTrait adventure{ 38.0f, 0.7f, 1.0f, 0.0f, 0.15f, 0.7f, 0.5f };
    static const BikeTrait supermoto{ 48.0f, 1.0f, 1.0f, 0.3f, 0.3f, 1.2f, 1.0f };
    static const BikeTrait sport{ 48.0f, 1.0f, 1.0f, 1.0f, 0.45f, 1.35f, 0.5f };
    switch ( kind )
    {
    case TwoE::LIGHT: return light;
    case TwoE::CHOPPER: return chopper;
    case TwoE::LONGFORK: return longfork;
    case TwoE::BOBBER: return bobber;
    case TwoE::BAGGER: return bagger;
    case TwoE::ENDURO: return enduro;
    case TwoE::ADVENTURE: return adventure;
    case TwoE::SUPERMOTO: return supermoto;
    case TwoE::SPORT: return sport;
    default: return naked;
    }
}

/**
 * @brief The snowmobile's traits: it hardly leans, its nose lifts a little, deep snow hardly costs it grip, and it
 *        drifts long.
 */
constexpr BikeTrait SledTrait{ 10.0f, 0.35f, 0.6f, 0.25f, 0.06f, 0.8f, 1.6f };
constexpr float     SledSoft = 0.6f;       ///< it answers the handlebar so much more softly: long, soft slides
constexpr float     SledOffCap = 0.86f;    ///< of its top speed it keeps in the deep snow beside the track
constexpr float     SledOffDrag = 1.6f;    ///< the most the deep snow takes off it (m/s^2; a car loses 9)
constexpr float     SledSheltered = 0.6f;  ///< of what the weather takes of the grip, so much it is spared
constexpr float     SledLift = 0.35f;      ///< its nose's lift against a motorcycle's wheelie
constexpr float     SledBeltPace = 7.0f;   ///< the lugs are shown running at most this fast (m/s), or they stand still to the eye

/**
 * @brief Engine torque over the rev range.
 * @param[in] r  revs, 0..1 of the redline
 * @return 0.55..1
 */
float torque( float r )
{
    const float k = 2.0f * r - 1.15f;
    return std::max( 0.55f, 0.72f + 0.28f * ( 1.0f - k * k ) );
}

}   // namespace

float bikeLeanMax( TwoE kind )
{
    return bikeTrait( kind ).m_lean * DEG2RAD;
}

float bikeLean( TwoE kind, float pull, float speed )
{
    const float most = bikeLeanMax( kind );
    return clampf( std::atan( pull / 9.81f ), -most, most ) * smoothstepf( 0.5f, 9.0f, speed );
}

Tuning &tuning()
{
    static Tuning t;
    return t;
}

Tuning applyDifficulty( const Tuning &base, int difficulty )
{
    Tuning t = base;
    if ( difficulty == static_cast<int>( DifficultyE::EASY ) )
    {
        t.m_centrifugal *= 0.85f;
        t.m_grip *= 1.08f;
        t.m_crashKeep = std::max( t.m_crashKeep, 0.4f );
        t.m_time *= 1.25f;
        t.m_traffic *= 0.7f;
        t.m_rivals *= 0.93f;
    }
    else if ( difficulty == static_cast<int>( DifficultyE::HARD ) )
    {
        t.m_centrifugal *= 1.1f;
        t.m_grip *= 0.95f;
        t.m_crashKeep *= 0.7f;
        t.m_time *= 0.88f;
        t.m_traffic *= 1.3f;
        t.m_rivals *= 1.04f;
    }
    return t;
}

Tuning loadTuning( const std::string &path )
{
    Tuning        t;
    std::ifstream in( path );
    if ( !in )
    {
        std::ofstream out( path );
        out << "# Sunstreak handling. Change a value, save, restart the game. Delete the file to get the defaults back.\n"
            << "# The difficulty (Settings) scales some of these further.\n"
            << "steer=" << t.m_steer << "            # sideways speed at full lock (m/s); higher turns sharper\n"
            << "centrifugal=" << t.m_centrifugal << "    # how hard bends push outwards; lower is easier\n"
            << "accel=" << t.m_accel << "           # acceleration (m/s^2 in first gear)\n"
            << "brake=" << t.m_brake << "             # braking (m/s^2)\n"
            << "boost=" << t.m_boost << "            # extra acceleration while boosting\n"
            << "grip=" << t.m_grip << "               # grip factor on every surface\n"
            << "crash_keep=" << t.m_crashKeep << "      # share of the speed left after a crash\n"
            << "time=" << t.m_time << "               # time bonus factor in endless runs\n"
            << "traffic=" << t.m_traffic << "            # traffic density factor\n"
            << "rivals=" << t.m_rivals << "             # championship rivals' pace\n";
        return t;
    }
    std::string line;
    while ( std::getline( in, line ) )
    {
        const auto hash = line.find( '#' );
        if ( hash != std::string::npos ) line = line.substr( 0, hash );
        const auto eq = line.find( '=' );
        if ( eq == std::string::npos ) continue;
        const std::string key = line.substr( 0, eq );
        float             v = 0.0f;
        try
        {
            v = std::stof( line.substr( eq + 1 ) );
        }
        catch ( ... )
        {
            continue;
        }
        if ( key == "steer" )
            t.m_steer = clampf( v, 4.0f, 40.0f );
        else if ( key == "centrifugal" )
            t.m_centrifugal = clampf( v, 0.0f, 2.0f );
        else if ( key == "accel" )
            t.m_accel = clampf( v, 2.0f, 40.0f );
        else if ( key == "brake" )
            t.m_brake = clampf( v, 4.0f, 80.0f );
        else if ( key == "boost" )
            t.m_boost = clampf( v, 0.0f, 30.0f );
        else if ( key == "grip" )
            t.m_grip = clampf( v, 0.3f, 3.0f );
        else if ( key == "crash_keep" )
            t.m_crashKeep = clampf( v, 0.0f, 1.0f );
        else if ( key == "time" )
            t.m_time = clampf( v, 0.3f, 5.0f );
        else if ( key == "traffic" )
            t.m_traffic = clampf( v, 0.0f, 4.0f );
        else if ( key == "rivals" )
            t.m_rivals = clampf( v, 0.5f, 1.5f );
    }
    return t;
}

Pose roadPose( const Track &track, double s, float x, float yaw )
{
    const TrackFrame f = track.frameAt( s );
    Pose             p;
    p.m_pos = track.pointAt( s, x, 0.0f );
    const float   c = std::cos( yaw ), sn = std::sin( yaw );
    const Vector3 fwd = Vector3Add( Vector3Scale( f.m_forward, c ), Vector3Scale( f.m_right, sn ) );
    const Vector3 right = Vector3Normalize( Vector3CrossProduct( fwd, f.m_up ) );
    p.m_forward = Vector3Normalize( fwd );
    p.m_up = Vector3CrossProduct( right, p.m_forward );
    p.m_left = Vector3Negate( right );
    return p;
}

Pose PlayerCar::pose( const Track &track, bool body ) const
{
    const TrackFrame f = track.frameAt( m_s );
    Pose             p;
    p.m_pos = track.pointAt( m_s, m_x, 0.0f );
    p.m_pos.m_y = m_y + static_cast<double>( habitPoseLift( m_habit ) );
    const float yaw = m_yawVisual + m_spin;
    Vector3     fwd =
        Vector3Add( Vector3Scale( f.m_forward, std::cos( yaw ) ), Vector3Scale( f.m_right, std::sin( yaw ) ) );
    Vector3 right = Vector3Normalize( Vector3CrossProduct( fwd, f.m_up ) );
    Vector3 up = f.m_up;
    if ( m_airborne )
    {
        // Nose follows the flight path, a little.
        const float pitch =
            clampf( std::atan2( m_vy, std::max( m_speed, 10.0f ) ) - std::atan( f.m_grade ), -0.35f, 0.35f ) * 0.6f;
        const Vector3 nf = Vector3Add( Vector3Scale( fwd, std::cos( pitch ) ), Vector3Scale( up, std::sin( pitch ) ) );
        up = Vector3Subtract( Vector3Scale( up, std::cos( pitch ) ), Vector3Scale( fwd, std::sin( pitch ) ) );
        fwd = nf;
    }
    if ( body && m_spec.m_bike )
    {
        // Up over the rear wheel's contact, or the front one's, and then over about the line of the tyres.
        const float axle = ( m_wheelie >= 0.0f ? -0.34f : 0.34f ) * m_spec.m_length;
        const float c = std::cos( m_wheelie ), sn = std::sin( m_wheelie );
        const Vector3 nf = Vector3Add( Vector3Scale( fwd, c ), Vector3Scale( up, sn ) );
        const Vector3 nu = Vector3Subtract( Vector3Scale( up, c ), Vector3Scale( fwd, sn ) );
        const Vector3 moved = Vector3Scale( Vector3Subtract( fwd, nf ), axle );
        p.m_pos.m_x += static_cast<double>( moved.x );
        p.m_pos.m_y += static_cast<double>( moved.y );
        p.m_pos.m_z += static_cast<double>( moved.z );
        if ( fallen() ) p.m_pos.m_y += 0.08 * static_cast<double>( std::abs( std::sin( m_lean ) ) );
        fwd = nf;
        right = Vector3Normalize( Vector3CrossProduct( fwd, nu ) );
        up = Vector3Add( Vector3Scale( nu, std::cos( m_lean ) ), Vector3Scale( right, std::sin( m_lean ) ) );
        right = Vector3Normalize( Vector3CrossProduct( fwd, up ) );
    }
    else if ( body )
    {
        // The nose dips braking and rises accelerating.
        const Vector3 nf = Vector3Add( Vector3Scale( fwd, std::cos( m_pitch ) ), Vector3Scale( up, std::sin( m_pitch ) ) );
        up = Vector3Subtract( Vector3Scale( up, std::cos( m_pitch ) ), Vector3Scale( fwd, std::sin( m_pitch ) ) );
        fwd = nf;
        right = Vector3Normalize( Vector3CrossProduct( fwd, up ) );
        // Body roll towards the outside of the turn.
        const float roll = clampf( ( m_vx - m_drift ) * 0.01f, -0.07f, 0.07f );
        up = Vector3Normalize(
            Vector3Subtract( Vector3Scale( up, std::cos( roll ) ), Vector3Scale( right, std::sin( roll ) ) ) );
        right = Vector3Normalize( Vector3CrossProduct( fwd, up ) );
    }
    p.m_forward = Vector3Normalize( Vector3CrossProduct( up, right ) );
    p.m_up = up;
    p.m_left = Vector3Negate( right );
    return p;
}

float PlayerCar::gearTop( int gear ) const
{
    return GearShare[std::clamp( gear, 0, GearCount - 1 )] * m_spec.m_topSpeed;
}

void PlayerCar::reset( const CarSpec &spec, double s, float x, const Track &track )
{
    const CarSpec keep = spec;
    *this = PlayerCar();
    m_spec = keep;
    m_s = s;
    m_x = x;
    m_y = track.surfaceHeight( s, x );
    m_prevRoadY = m_y;
    m_farthest = s;
}

void PlayerCar::change( const CarSpec &spec, const Track &track )
{
    const PlayerCar old = *this;
    reset( spec, old.m_s, old.m_x, track );
    m_speed = std::min( old.m_speed, spec.m_topSpeed );
    m_gear = old.m_gear;
    m_rpm = old.m_rpm;
    m_boostTank = old.m_boostTank;
    m_driftMode = old.m_driftMode;
    m_wetGrip = old.m_wetGrip;
    m_weatherGrip = old.m_weatherGrip;
    m_rain = old.m_rain;
    m_monsoon = old.m_monsoon;
    m_unpaved = old.m_unpaved;
    m_lastPothole = old.m_lastPothole;
    m_frozen = old.m_frozen;
    m_reverse = old.m_reverse;
    m_farthest = old.m_farthest;
}

void PlayerCar::crash( float keep, float push )
{
    if ( m_crashTimer > 0.0f || m_grace > 0.0f ) return;   // (the grace is a motorcycle's)
    const float before = m_speed;
    m_speed *= keep;
    m_x += push;
    m_vx = 0.0f;
    m_crashTimer = 1.1f;
    m_spin = 0.0f;
    m_spinRate = 0.0f;
    m_driftAmount = 0.0f;
    m_driftYaw = 0.0f;
    m_driftYawVel = 0.0f;
    m_shake = 1.0f;
    if ( m_spec.m_bike ) fall( before, before * keep, push );
}

bool PlayerCar::impact( float along, float across, float yawRate, bool mayCrash )
{
    const float before = m_speed;
    m_speed = std::max( 0.0f, m_speed + ( m_reverse ? -along : along ) );
    m_vx += across;
    const float change = std::sqrt( along * along + across * across );
    m_shake = std::max( m_shake, clampf( change / 12.0f, 0.0f, 1.0f ) );
    if ( !mayCrash || change < CrashChange || m_crashTimer > 0.0f || m_grace > 0.0f )
    {
        // A motorcycle brushed by a mirror wobbles and loses a little speed.
        if ( m_spec.m_bike && change > 0.3f && m_crashTimer <= 0.0f )
        {
            m_wobble = std::max( m_wobble, clampf( change / 6.0f, 0.0f, 1.0f ) );
            m_speed *= 1.0f - 0.004f * std::min( change, 8.0f );
        }
        return false;
    }
    m_crashTimer = 1.1f;
    m_spin = 0.0f;
    // A hit square on turns it little, one on a corner spins it round.
    m_spinRate = clampf( yawRate * 2.0f + ( yawRate >= 0.0f ? 1.5f : -1.5f ), -7.0f, 7.0f );
    m_driftAmount = 0.0f;
    m_driftYaw = 0.0f;
    m_driftYawVel = 0.0f;
    m_shake = 1.0f;
    if ( m_spec.m_bike ) fall( before, before * tuning().m_crashKeep, across );
    return true;
}

void PlayerCar::fall( float before, float resume, float hit )
{
    // Over to the side it leaned to, or else the one it was hit to.
    m_fallSide = std::abs( m_lean ) > 0.15f ? std::copysign( 1.0f, m_lean ) : hit < 0.0f ? -1.0f : 1.0f;
    m_fallTimer = FallTime;
    m_crashTimer = FallTime;
    m_resumeSpeed = m_reverse ? 0.0f : resume;
    m_speed = std::min( std::max( m_speed, 0.5f * before ), FallenSpeed );
    m_vx = clampf( m_vx + 2.0f * m_fallSide, -6.0f, 6.0f );
    m_reverse = false;
    m_spin = 0.0f;
    m_spinRate = 0.0f;
    m_wheelie = 0.0f;
    m_wobble = 0.0f;
    m_braking = false;
    m_boosting = false;
    m_eventFall = true;
}

void PlayerCar::fallStep( const Track &track, float dt, float g )
{
    m_fallTimer = std::max( 0.0f, m_fallTimer - dt );
    m_crashTimer = m_fallTimer;
    // It slides as the traffic's two-wheelers do: catching while fast, then only scraping.
    const float speed = std::sqrt( m_speed * m_speed + m_vx * m_vx );
    const float friction = m_airborne ? 0.0f : speed > BikeFastSpeed ? BikeSlideFast : BikeSlideSlow;
    const float k = speed > 1e-3f ? std::max( 0.0f, speed - friction * dt ) / speed : 0.0f;
    m_speed *= k;
    m_vx *= k;
    m_drift = 0.0f;
    const float limit = track.frameAt( m_s ).m_halfWidth + 2.5f;
    m_x = clampf( m_x + m_vx * dt, -std::max( limit, std::abs( m_x ) ), std::max( limit, std::abs( m_x ) ) );
    m_s += static_cast<double>( m_speed * dt );
    m_farthest = std::max( m_farthest, m_s );
    m_lean = approach( m_lean, m_fallSide * FallenLean, 9.0f, dt );
    m_leanVel = 0.0f;
    m_spin = clampf( m_spin + m_fallSide * m_speed * 0.12f * dt, -1.4f, 1.4f );
    m_yawBase = approach( m_yawBase, 0.0f, 4.0f, dt );
    m_yawVisual = m_yawBase;
    m_driftYaw = 0.0f;
    m_driftAmount = 0.0f;
    m_slip = 0.0f;
    m_steer = approach( m_steer, 0.0f, 8.0f, dt );
    m_pitch = m_pitchVel = 0.0f;
    m_throttle = approach( m_throttle, 0.0f, 12.0f, dt );
    m_rpm = approach( m_rpm, 0.12f, 6.0f, dt );
    m_lastThrottle = 0.0f;
    m_offroad = 0.0f;
    m_rumble = 0.0f;
    m_shake = approach( m_shake, 0.0f, 3.0f, dt );
    follow( track, dt, g );
    if ( m_fallTimer > 0.0f ) return;
    // Back in the saddle and on the wheels, as fast as a crash leaves.
    m_speed = std::min( m_resumeSpeed, m_spec.m_topSpeed );
    m_vx = 0.0f;
    m_lean = 0.0f;
    m_spin = 0.0f;
    m_yawBase = m_yawVisual = 0.0f;
    m_steer = 0.0f;
    for ( m_gear = 0; m_gear < GearCount - 1 && m_speed > 0.97f * gearTop( m_gear ); ) ++m_gear;
    m_grace = RemountGrace;
    m_eventRemount = true;
}

void PlayerCar::update( const CarInput &rawIn, const Track &track, float dt, bool manual )
{
    m_eventShift = false;
    m_eventAquaplane = false;
    m_eventLanded = false;
    m_eventBackfire = false;
    m_eventRemount = false;
    CarInput in = rawIn;
    if ( m_crashTimer > 0.0f || m_coasting )
    {
        in.m_throttle = 0.0f;
        in.m_boost = false;
        if ( m_crashTimer > 0.0f ) in.m_steer *= 0.2f;
    }

    const TrackFrame f = track.frameAt( m_s );
    const Segment   &seg = track.segment( static_cast<long>( m_s / SegmentLength ) );
    const BiomeDef  &biome = biomeDef( static_cast<BiomeE>( seg.m_blend < 0.5f ? seg.m_biome : seg.m_biomeTo ) );
    const float      g = Gravity * biome.m_gravity;

    const bool       bike = m_spec.m_bike;
    const bool       sled = m_spec.m_sled;
    const BikeTrait &trait = sled ? SledTrait : bikeTrait( m_spec.m_two );
    if ( sled ) m_belt = std::fmod( m_belt + std::min( m_speed, SledBeltPace ) * dt / SledBeltSpacing, 1.0f );
    if ( fallen() )
    {
        fallStep( track, dt, g );
        return;
    }
    if ( m_grace > 0.0f ) m_grace = std::max( 0.0f, m_grace - dt );

    // Surface: kerb, verge, puddles.
    const float ax = std::abs( m_x );
    m_rumble = ( !sled && ax > f.m_halfWidth - 0.6f && ax < f.m_halfWidth + RumbleWidth + 0.4f && !m_airborne ) ? 1.0f : 0.0f;
    if ( biome.m_cobbles && ax < f.m_halfWidth && !m_airborne )
        m_rumble = std::max( m_rumble, 0.35f );   // cobbles shake
    m_offroad = m_airborne ? 0.0f : smoothstepf( f.m_halfWidth + RumbleWidth, f.m_halfWidth + RumbleWidth + 1.5f, ax );
    // Gravel and sand hold less, except for a car built for them.
    m_unpaved = biome.m_unpaved;
    if ( !m_unpaved && biome.m_gravel > 0.0f && gravelAt( track, m_s ) > 0.5f ) m_unpaved = 1;
    if ( sled ) m_unpaved = 0;   // packed snow or deep: the sled is built for both
    float grip =
        biome.m_grip * ( sled ? lerpf( m_weatherGrip, 1.0f, SledSheltered ) : m_weatherGrip ) * ( m_unpaved ? m_spec.m_dirt * ( m_unpaved == 2 ? 0.94f : 1.0f ) : 1.0f );
    const long segIndex = static_cast<long>( m_s / SegmentLength );
    // A pothole under a wheel: a thump, and a little of the speed.
    float holeX = 0.0f, holeR = 0.0f;
    if ( !sled && !m_airborne && segIndex != m_lastPothole && potholeAt( track, segIndex, holeX, holeR ) &&
         std::abs( m_x - holeX ) < holeR + 0.8f )
    {
        m_lastPothole = segIndex;
        m_speed *= 0.97f;
        m_rumble = 1.0f;
        m_eventLanded = true;
        m_landImpact = 2.5f;
        m_shake = std::max( m_shake, bike ? 0.35f : 0.2f );
    }
    // Puddles: the road's own, and in the rain the ones that gather. In the rain at speed the tyres float on them.
    float rainX = 0.0f;
    m_inFlood = m_monsoon && !m_airborne && floodAt( track, segIndex ) && std::abs( m_x ) < seg.m_halfWidth + 1.0f;
    if ( m_inFlood ) m_speed *= 1.0f - 0.25f * dt;   // the water holds the car back a little
    const bool puddle =
        ( ( seg.m_flags & SEG_PUDDLE ) && std::abs( m_x - puddleLateral( track, segIndex ) ) < 1.8f ) ||
        ( m_rain > 0.35f && rainPuddleAt( track, segIndex, rainX ) && std::abs( m_x - rainX ) < 1.6f ) || m_inFlood;
    if ( puddle && !m_airborne && !sled )
    {
        grip *= 0.3f;
        if ( m_rain > 0.2f && m_speed > 28.0f )
        {
            if ( m_aquaplane <= 0.0f ) m_eventAquaplane = true;
            m_aquaplane = 1.0f;
        }
    }
    if ( m_aquaplane > 0.0f )
    {
        // Afloat: hardly any grip, the car wanders, then the tyres find the road again.
        grip *= 1.0f - 0.8f * m_aquaplane;
        m_x += std::sin( static_cast<float>( m_s ) * 0.9f ) * 0.7f * m_aquaplane * dt;
        m_aquaplane = std::max( 0.0f, m_aquaplane - dt * 1.2f );
    }
    if ( bike && !sled ) grip *= 1.0f - BikeWetLoss * std::max( 0.0f, 1.0f - m_weatherGrip );
    m_wetGrip = grip;
    if ( m_habit.m_gripLost > 0.0f ) grip *= 0.55f;   // a hard landing from a speed bump
    if ( m_habit.m_inFord && m_speed > 15.0f ) m_speed *= 1.0f - 0.18f * dt;   // the ford holds the car back a little
    if ( m_inTide && m_speed > TideCrawl ) m_speed *= 1.0f - TideDrag * dt;     // and so does the tide
    if ( biome.m_ice ) grip *= IceGrip;
    grip *= m_spec.m_grip * tuning().m_grip * ( 1.0f - ( bike ? trait.m_rough : 0.35f ) * m_offroad );

    // Reverse: the brake held at a standstill engages it; then the brake drives backwards and the throttle brakes,
    // and stopped with the throttle on, the car is in first gear again.
    if ( !m_frozen && !m_airborne && m_crashTimer <= 0.0f )
    {
        if ( !m_reverse && m_speed < 0.3f && in.m_brake > 0.5f && in.m_throttle < 0.1f )
            m_reverseHold += dt;
        else
            m_reverseHold = 0.0f;
        if ( m_reverseHold > ReverseDelay || ( m_reverse && m_speed < 0.3f && in.m_throttle > 0.1f ) )
        {
            m_reverse = !m_reverse;
            m_reverseHold = 0.0f;
            m_speed = 0.0f;
            m_gear = 0;
            m_eventShift = true;
        }
    }

    // Engine and gears.
    m_throttle = approach( m_throttle, m_reverse ? in.m_brake : in.m_throttle, 12.0f, dt );
    if ( m_shiftTimer > 0.0f ) m_shiftTimer -= dt;
    if ( manual )
    {
        if ( in.m_shiftUp && m_gear < GearCount - 1 )
        {
            ++m_gear;
            m_shiftTimer = ShiftTime;
            m_eventShift = true;
        }
        if ( in.m_shiftDown && m_gear > 0 )
        {
            --m_gear;
            m_shiftTimer = ShiftTime * 0.6f;
            m_eventShift = true;
        }
    }
    else if ( !m_frozen && !m_reverse )
    {
        const float r = m_speed / gearTop( m_gear );
        if ( r > 0.97f && m_gear < GearCount - 1 && in.m_throttle > 0.1f && !m_airborne )
        {
            ++m_gear;
            m_shiftTimer = ShiftTime;
            m_eventShift = true;
        }
        else if ( m_gear > 0 && m_speed < gearTop( m_gear - 1 ) * 0.68f )
        {
            --m_gear;
            m_eventShift = true;
        }
    }
    const float topLimit = ( m_boostTank > 0.0f && in.m_boost && m_gear == GearCount - 1 ) ? BoostTopShare : 1.0f;
    const float wheelRpm = m_speed / gearTop( m_gear );
    float       targetRpm = wheelRpm;
    if ( m_frozen || m_speed < 9.0f )
        targetRpm = std::max( wheelRpm, 0.12f + 0.8f * m_throttle * ( m_frozen ? 1.0f : 1.0f - m_speed / 9.0f ) );
    targetRpm = std::max( targetRpm, 0.12f );
    if ( m_airborne ) targetRpm = std::max( targetRpm, 0.12f + 0.95f * m_throttle );
    m_rpm = approach( m_rpm, std::min( targetRpm, topLimit ), m_shiftTimer > 0.0f ? 10.0f : 22.0f, dt );
    if ( m_lastThrottle > 0.8f && in.m_throttle < 0.2f && m_rpm > 0.7f ) m_eventBackfire = true;
    m_lastThrottle = in.m_throttle;

    // Longitudinal forces.
    float accel = 0.0f;
    m_boosting = false;
    if ( !m_frozen && !m_airborne )
    {
        const bool limiter = wheelRpm >= topLimit;
        if ( m_shiftTimer <= 0.0f && !limiter )
            accel += tuning().m_accel * m_spec.m_accel * GearPull[m_gear] * torque( std::min( wheelRpm, 1.0f ) ) *
                     in.m_throttle;
        if ( in.m_boost && m_boostTank > 0.0f && in.m_throttle > 0.1f )
        {
            m_boosting = true;
            if ( !limiter ) accel += tuning().m_boost;
        }
        accel -= tuning().m_brake * m_spec.m_brake * in.m_brake * ( 0.6f + 0.4f * std::min( 1.0f, grip ) );
    }
    if ( m_boosting )
        m_boostTank = std::max( 0.0f, m_boostTank - 0.22f / m_spec.m_tank * dt );
    else
        m_boostTank = std::min( 1.0f, m_boostTank + 0.015f * dt );

    // Air drag tuned so the top gear tops out at the car's top speed; engine braking when coasting.
    const float topAccel = tuning().m_accel * m_spec.m_accel * GearPull[GearCount - 1] * torque( 1.0f );
    const float dragK = topAccel / ( m_spec.m_topSpeed * m_spec.m_topSpeed * 1.03f );
    // In a slipstream the air holds the car back less, and it pulls a little harder.
    accel -= dragK * m_speed * m_speed * ( 1.0f - 0.12f * m_draft ) + 0.25f;
    if ( !m_airborne && !m_frozen && in.m_throttle > 0.1f ) accel += 0.8f * m_draft;
    if ( in.m_throttle < 0.05f && !m_airborne ) accel -= 1.2f + 2.0f * m_rpm;
    // Rough ground holds the car back the more, the faster it goes: stopped in the verge, it can always crawl out.
    const float offDrag = sled ? SledOffDrag : 9.0f;
    accel -= m_offroad * std::min( offDrag, 0.75f * m_speed );
    const float offCap = lerpf( m_spec.m_topSpeed, ( sled ? SledOffCap : 0.42f ) * m_spec.m_topSpeed, m_offroad );
    if ( m_speed > offCap ) accel -= ( sled ? 3.0f : 14.0f ) * m_offroad;
    if ( m_crashTimer > 0.0f ) accel -= 8.0f;
    if ( !m_airborne ) accel -= f.m_grade * 9.81f * 0.5f;
    if ( m_reverse )
    {
        // Backwards: the brake drives, the throttle brakes; a hill behind the car pulls it down.
        accel = ReverseAccel * in.m_brake - tuning().m_brake * in.m_throttle - 0.25f -
                m_offroad * std::min( offDrag, 0.75f * m_speed ) + f.m_grade * 9.81f * 0.5f;
        if ( in.m_brake < 0.05f ) accel -= 2.0f;
    }
    if ( m_frozen ) accel = 0.0f;
    const float before = m_speed;
    m_speed = std::clamp( m_speed + accel * dt, 0.0f, m_reverse ? ReverseTop : 1000.0f );
    m_braking = !m_frozen && ( m_reverse ? in.m_throttle > 0.1f : in.m_brake > 0.1f ) && m_speed > 0.3f;
    // The body pitches against the change of speed, on springs.
    if ( dt > 0.0f )
    {
        const float pitchTo = m_airborne ? 0.0f
                                         : clampf( ( m_speed - before ) / dt * ( m_reverse ? -1.0f : 1.0f ) * 0.004f,
                                                   -MaxPitch, MaxPitch * 0.8f );
        m_pitchVel += ( ( pitchTo - m_pitch ) * 60.0f - m_pitchVel * 10.0f ) * dt;
        m_pitch = clampf( m_pitch + m_pitchVel * dt, -MaxPitch * 1.3f, MaxPitch * 1.3f );
    }

    // Steering against the bend.
    const float steerTarget = clampf( in.m_steer, -1.0f, 1.0f );
    const bool  returning = std::abs( steerTarget ) < std::abs( m_steer );
    m_steer = approach( m_steer, steerTarget, returning ? 14.0f : 9.0f, dt );
    // A drift: where the bend pulls on the car near what the tyres hold. With its feel on, the car answers the wheel a
    // little more and its sideways motion a little later, as when its tail is out.
    const float authority = m_airborne ? 0.3f * grip : grip;
    const float feel = m_driftMode == 2 ? m_driftAmount : 0.0f;
    const float steerMax = steerLimit( m_speed, m_spec.m_topSpeed ) * ( 1.0f + 0.1f * feel );
    m_vx = approach( m_vx, m_steer * steerMax * authority,
                     ( 3.0f + 4.0f * std::min( authority, 1.2f ) ) * ( 1.0f - 0.3f * feel ) *
                         ( sled ? SledSoft : bike ? BikeSteerQuick : 1.0f ),
                     dt );
    const float sideways = m_vx - m_drift;   // of the last step (the lean)
    m_drift = m_airborne ? m_drift
                         : f.m_curve * m_speed * m_speed * tuning().m_centrifugal * ( bike ? BikeCarried : 1.0f );
    {
        const float pull = std::abs( m_drift ) / std::max( 1.0f, steerMax * std::max( authority, 0.2f ) );
        const float want = m_driftMode == 0 || m_airborne || m_reverse || m_crashTimer > 0.0f || m_frozen
                               ? 0.0f
                               : smoothstepf( sled ? 0.3f : 0.45f, sled ? 0.8f : 0.95f, pull ) *
                                     smoothstepf( 16.0f, 26.0f, m_speed ) * ( sled ? 1.0f : 1.0f - m_offroad );
        // (On snow a slide builds and ends slowly.)
        m_driftAmount = approach( m_driftAmount, want, want > m_driftAmount ? 2.5f : sled ? 0.8f : 1.6f, dt );
        // The body turns into the bend on a spring: at the bend's end it swings back a little past straight.
        const float yawTo = ( m_drift >= 0.0f ? 1.0f : -1.0f ) * MaxDriftYaw * m_driftAmount * m_driftRoom *
                            ( bike ? trait.m_drift : 1.0f );
        m_driftYawVel += ( ( yawTo - m_driftYaw ) * ( sled ? 22.0f : 45.0f ) - m_driftYawVel * ( sled ? 6.0f : 8.0f ) ) * dt;
        m_driftYaw += m_driftYawVel * dt;
    }
    const float lateral = m_vx - m_drift;
    if ( !m_frozen ) m_x += lateral * dt;

    const float demand = std::abs( lateral ) / std::max( 1.0f, steerMax * std::max( authority, 0.2f ) );
    float       slip =
        smoothstepf( 0.6f, 1.05f, std::abs( m_drift ) / std::max( 1.0f, steerMax * std::max( authority, 0.2f ) ) );
    slip = std::max( slip, smoothstepf( 0.75f, 1.0f, std::abs( m_steer ) ) * smoothstepf( 0.6f, 1.0f, demand + 0.4f ) *
                               0.6f );
    if ( m_speed < 10.0f && in.m_throttle > 0.8f && !m_frozen ) slip = std::max( slip, 0.55f );
    if ( in.m_brake > 0.7f && m_speed > 15.0f ) slip = std::max( slip, 0.5f );
    if ( bike )
    {
        // A motorcycle leans through what would have a car's tyres crying: only beyond its hold do they.
        slip = smoothstepf( 0.9f, 1.25f, std::abs( m_drift ) / std::max( 1.0f, steerMax * std::max( authority, 0.2f ) ) );
        if ( m_speed < 10.0f && in.m_throttle > 0.8f && !m_frozen ) slip = std::max( slip, 0.55f );
        if ( in.m_brake > 0.7f && m_speed > 15.0f ) slip = std::max( slip, 0.5f );
    }
    slip = std::max( slip, 0.85f * m_driftAmount );   // a drift squeals and smokes
    m_slip = ( m_airborne || ( m_offroad > 0.5f && !sled ) ) ? 0.0f : slip * smoothstepf( 2.0f, 14.0f, m_speed );

    // The visible yaw follows the sideways motion; a crash spins the car.
    // Backwards the nose turns the other way: backing to the left, it points to the right.
    const float yawTarget =
        ( std::atan2( lateral, std::max( m_speed, 6.0f ) ) * 1.5f + m_steer * 0.06f ) * ( m_reverse ? -1.0f : 1.0f );
    m_yawBase = approach( m_yawBase, clampf( yawTarget, -0.6f, 0.6f ) * ( bike ? BikeYaw : 1.0f ), 8.0f, dt );
    m_yawVisual = m_yawBase + m_driftYaw;
    if ( m_crashTimer > 0.0f )
    {
        m_crashTimer -= dt;
        m_spin += dt * ( m_spinRate != 0.0f ? m_spinRate : Tau * 1.1f ) * std::max( 0.2f, m_crashTimer );
        if ( m_crashTimer <= 0.0f && m_spinRate == 0.0f ) m_spin = 0.0f;
    }
    else if ( m_spin != 0.0f )
    {
        // After a collision's spin the nose comes back round the short way.
        m_spin = approach( std::remainder( m_spin, Tau ), 0.0f, 6.0f, dt );
        if ( std::abs( m_spin ) < 0.01f ) m_spin = 0.0f;
    }

    // Keep the car within reach of the road.
    const float limit = f.m_halfWidth + 60.0f;
    if ( ax > limit )
    {
        m_x = std::copysign( limit, m_x );
        m_vx = 0.0f;
    }

    // Advance and follow the road's height; leave it where it falls away faster than gravity.
    const double was = m_s;
    if ( !m_frozen ) m_s += static_cast<double>( m_reverse ? -m_speed : m_speed ) * dt;
    m_farthest = std::max( m_farthest, m_s );
    if ( m_reverse && m_s < m_farthest - ReverseReach )
    {
        m_s = m_farthest - ReverseReach;   // the road behind is gone after a while
        m_speed = 0.0f;
    }
    habitDrive( track, was, m_s, m_speed, m_airborne, dt, m_habit );
    if ( m_habit.m_squeak > 0.0f ) m_slip = std::max( m_slip, 0.5f );
    if ( m_habit.m_rock > 0.0f ) m_rumble = std::max( m_rumble, 0.7f );
    follow( track, dt, g );

    float shake = 0.0f;
    if ( m_rumble > 0.0f ) shake = 0.25f * smoothstepf( 5.0f, 40.0f, m_speed );
    shake = std::max( shake, m_offroad * 0.6f * smoothstepf( 3.0f, 30.0f, m_speed ) );
    if ( bike )
    {
        if ( m_unpaved && !m_airborne ) shake = std::max( shake, 0.12f * smoothstepf( 5.0f, 30.0f, m_speed ) );
        shake *= trait.m_shake;

        // The lean balances what pulls sideways: the bend's and the steering's own.
        const float pull = f.m_curve * m_speed * m_speed + clampf( dt > 0.0f ? ( lateral - sideways ) / dt : 0.0f, -8.0f, 8.0f ) +
                           0.5f * lateral;
        // (The snowmobile leans only a little: its rider hangs in.)
        const float most = sled ? SledLean : bikeLeanMax( m_spec.m_two );
        const float leanTo = m_airborne || m_reverse || m_frozen ? 0.0f
                             : sled ? clampf( 0.35f * bikeLean( m_spec.m_two, pull, m_speed ), -most, most )
                                    : bikeLean( m_spec.m_two, pull, m_speed );
        m_leanVel += ( ( leanTo - m_lean ) * 55.0f - m_leanVel * 13.0f ) * dt;
        m_lean = clampf( m_lean + m_leanVel * dt, -most, most );

        // The front lifts for a moment under full throttle in the low gears, the rear braking hard: a look only.
        const bool  free = !m_airborne && !m_frozen && !m_reverse && m_crashTimer <= 0.0f;
        const bool  boost = m_boosting && m_speed < 0.7f * m_spec.m_topSpeed;
        const bool  pulling = free && m_speed > 3.0f && ( ( in.m_throttle > 0.9f && m_gear <= 1 ) || boost );
        m_liftTime = pulling ? m_liftTime + dt : 0.0f;
        float lift = pulling && m_liftTime < LiftLasts
                         ? trait.m_lift * ( boost ? LiftBoost : LiftAngle ) * ( sled ? SledLift : 1.0f )
                         : 0.0f;
        if ( free && in.m_brake > 0.7f && m_speed > 12.0f ) lift = -trait.m_dive * DiveAngle;
        m_wheelie = approach( m_wheelie, lift, 5.0f, dt );

        // Gravel and sand shake the handlebar of what was not built for them.
        const float rough = std::max( m_offroad, m_unpaved && !m_airborne ? 0.8f : 0.0f );
        m_wobble = approach( m_wobble, trait.m_wobble * rough * smoothstepf( 4.0f, 25.0f, m_speed ), 3.0f, dt );
    }
    m_shake = std::max( approach( m_shake, 0.0f, 3.0f, dt ), shake );
}

void PlayerCar::follow( const Track &track, float dt, float g )
{
    const double roadY = track.surfaceHeight( m_s, m_x );
    // How fast the road rises under it; over next to no time that cannot be told.
    const float vRoad = dt > 1e-4f ? static_cast<float>( ( roadY - m_prevRoadY ) / dt ) : m_vy;
    if ( !m_airborne && m_habit.m_hop > 0.0f )
    {
        // Thrown off a speed bump.
        m_airborne = true;
        m_airTime = 0.0f;
        m_vy = vRoad + m_habit.m_hop;
        m_habit.m_hop = 0.0f;
    }
    if ( !m_airborne )
    {
        if ( vRoad < m_vy - g * dt * 1.15f && m_speed > 25.0f )
        {
            m_airborne = true;
            m_airTime = 0.0f;
        }
        else
        {
            m_y = roadY;
            m_vy = vRoad;
        }
    }
    if ( m_airborne )
    {
        m_vy -= g * dt;
        m_y += static_cast<double>( m_vy ) * dt;
        m_airTime += dt;
        if ( m_y <= roadY )
        {
            m_landImpact = std::max( 0.0f, vRoad - m_vy );
            m_eventLanded = m_airTime > 0.12f;
            m_airborne = false;
            m_y = roadY;
            m_vy = vRoad;
            if ( m_landImpact > 6.0f ) m_speed *= 0.985f;
            if ( m_habit.m_hard )
            {   // Too fast over a speed bump: little grip for a moment.
                m_habit.m_hard = false;
                m_habit.m_gripLost = 0.45f;
                m_shake = std::max( m_shake, 0.6f );
            }
            m_shake = std::max( m_shake, std::min( 1.0f, m_landImpact / 14.0f ) );
        }
    }
    m_prevRoadY = roadY;
}

}   // namespace sunstreak
