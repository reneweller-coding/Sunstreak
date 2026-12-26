/**
 * @file Car.h
 * @brief The player's car: arcade physics in track space.
 *
 * Like the classic pseudo-3D racers, the car lives in road coordinates: distance along the road (s), offset from the
 * centre (x), speed. Steering moves it sideways, bends push it outwards with the square of the speed, the land
 * beside the road slows it down. Crests can throw it into the air. Gears, a rev limiter and a boost tank drive the
 * engine sound.
 *
 * @author Rene Weller
 */
#pragma once

#include "Models.h"
#include "RoadHabits.h"
#include "Track.h"

#include <string>

namespace sunstreak
{

constexpr int   GearCount = 6;            ///< forward gears
constexpr float Gravity = 9.81f * 1.7f;   ///< arcade gravity (shorter, punchier jumps)
constexpr float FallTime = 2.0f;          ///< seconds from falling off a motorcycle to being back in the saddle
constexpr float RemountGrace = 1.5f;      ///< seconds after it in which the machine blinks and cannot be thrown again
constexpr float FallenLean = 1.3f;        ///< how far over a fallen motorcycle lies (rad)

/** @brief The handling's knobs: tuning.ini sets them, the difficulty scales them. */
struct Tuning
{
    float m_steer = 15.0f;         ///< sideways speed at full lock (m/s)
    float m_centrifugal = 0.42f;   ///< outward push per curvature and speed squared
    float m_accel = 11.5f;         ///< acceleration in first gear (m/s^2)
    float m_brake = 24.0f;         ///< braking (m/s^2)
    float m_boost = 6.5f;          ///< extra acceleration while boosting (m/s^2)
    float m_grip = 1.0f;           ///< grip factor
    float m_crashKeep = 0.22f;     ///< share of the speed a crash leaves
    float m_time = 1.0f;           ///< time bonus factor (endless)
    float m_traffic = 1.0f;        ///< traffic density factor
    float m_rivals = 1.0f;         ///< rivals' pace factor (championship)
};

/** @brief Difficulty levels. */
enum class DifficultyE
{
    EASY,     ///< more time, more grip, gentler crashes, slower rivals
    NORMAL,   ///< as tuned
    HARD,     ///< less time, more traffic, faster rivals
    COUNT     ///< number of levels
};

/**
 * @brief The handling in effect (tuning.ini scaled by the difficulty).
 * @return the tuning, writable
 */
Tuning &tuning();

/**
 * @brief Scales a tuning by a difficulty.
 * @param[in] base        tuning.ini's values
 * @param[in] difficulty  0 easy, 1 normal, 2 hard
 * @return the tuning to use
 */
Tuning applyDifficulty( const Tuning &base, int difficulty );

/**
 * @brief Reads tuning.ini, writing one with the defaults and explanations if there is none.
 * @param[in] path  the file
 * @return the values (defaults where missing)
 */
Tuning loadTuning( const std::string &path );

/**
 * @brief The fastest sideways speed steering can give at a speed (before grip).
 * @param[in] speed     m/s
 * @param[in] topSpeed  the car's top speed
 * @return m/s
 */
inline float steerLimit( float speed, float topSpeed )
{
    return tuning().m_steer * smoothstepf( 0.0f, 12.0f, speed ) * ( 1.0f - 0.18f * speed / topSpeed );
}

/**
 * @brief The lean a motorcycle takes: the one that balances the sideways pull, as far as the kind goes.
 * @param[in] kind   the machine
 * @param[in] pull   the acceleration towards the inside of its way (m/s^2, positive right)
 * @param[in] speed  m/s (upright at a standstill)
 * @return radians, positive to the right
 */
float bikeLean( TwoE kind, float pull, float speed );

/**
 * @brief The most a motorcycle leans.
 * @param[in] kind  the machine
 * @return radians
 */
float bikeLeanMax( TwoE kind );

/**
 * @brief How much longer a stage's time is: the clock is set for cars of 72 to 88 m/s, a slower motorcycle gets its
 *        share more.
 * @param[in] spec  what is driven
 * @return the factor, 1 for every car
 */
inline float stageTimeFactor( const CarSpec &spec )
{
    return spec.m_bike ? clampf( 76.0f / spec.m_topSpeed, 1.0f, 1.25f ) : 1.0f;
}

/** @brief A position and an orientation in the world. */
struct Pose
{
    Vec3d   m_pos;         ///< world position
    Vector3 m_left{};      ///< model +x
    Vector3 m_up{};        ///< model +y
    Vector3 m_forward{};   ///< model +z
};

/**
 * @brief The pose of something on the road.
 * @param[in] track  the road
 * @param[in] s      distance along it
 * @param[in] x      lateral offset
 * @param[in] yaw    turned against the road (rad, positive right)
 * @return the pose on the surface
 */
Pose roadPose( const Track &track, double s, float x, float yaw );

/** @brief What the driver does. */
struct CarInput
{
    float m_throttle = 0.0f;     ///< 0..1
    float m_brake = 0.0f;        ///< 0..1
    float m_steer = 0.0f;        ///< -1 left .. 1 right
    bool  m_boost = false;       ///< boost held
    bool  m_shiftUp = false;     ///< pressed this frame (manual gears)
    bool  m_shiftDown = false;   ///< pressed this frame
};

/** @brief The player's car. */
class PlayerCar
{
public:
    /**
     * @brief Places the car at a standstill.
     * @param[in] spec   which car
     * @param[in] s      distance along the road
     * @param[in] x      lateral offset
     * @param[in] track  the track (its height there)
     */
    void reset( const CarSpec &spec, double s, float x, const Track &track );

    /**
     * @brief Advances the car by one step.
     * @param[in] in      the driver's input
     * @param[in] track   the road
     * @param[in] dt      the step in seconds
     * @param[in] manual  manual gears
     */
    void update( const CarInput &in, const Track &track, float dt, bool manual );

    /**
     * @brief Another vehicle in the same place, in the middle of a drive: it goes on where this one was and as fast, if
     *        it can go that fast.
     * @param[in] spec   which vehicle
     * @param[in] track  the road
     */
    void change( const CarSpec &spec, const Track &track );

    /**
     * @brief A heavy hit: the car spins and loses most of its speed.
     * @param[in] keep  share of the speed kept
     * @param[in] push  lateral shove (m)
     */
    void crash( float keep, float push );

    /**
     * @brief A collision changes the car's speeds (crashPlayer()); a hard one is a crash, and the car spins as the hit
     *        turned it.
     * @param[in] along    the change of speed along the road (m/s)
     * @param[in] across   and across it
     * @param[in] yawRate  the yaw rate the hit gave the body (rad/s)
     * @param[in] mayCrash  false: however great the change, no crash (a gentle enough rear-end hit)
     * @return true if it was a crash
     */
    bool impact( float along, float across, float yawRate, bool mayCrash = true );

    /**
     * @brief Whether the rider is off the motorcycle and it lies on the road.
     * @return true if it does
     */
    bool fallen() const { return m_fallTimer > 0.0f; }

    /**
     * @brief The speed in the chosen unit.
     * @param[in] mph  miles per hour instead of km/h
     * @return the speed
     */
    float displaySpeed( bool mph ) const { return m_speed * ( mph ? 2.23694f : 3.6f ); }

    /**
     * @brief The engine speed in revolutions per minute.
     * @return rpm
     */
    float rpm() const { return m_spec.m_idle + m_rpm * ( m_spec.m_redline - m_spec.m_idle ); }

    /**
     * @brief Where the car is and how it is turned, pitched and rolled.
     * @param[in] track  the road
     * @param[in] body   with the body's roll in the bends and its pitch braking and accelerating (false: the wheels')
     * @return its pose
     */
    Pose pose( const Track &track, bool body = true ) const;

    // State. Public on purpose: the game, the renderer and the audio read it every frame.
    CarSpec m_spec{};               ///< which car
    double  m_s = 0.0;              ///< distance along the road
    float   m_x = 0.0f;             ///< lateral offset (right positive)
    double  m_y = 0.0;              ///< world height of the car's base
    float   m_vy = 0.0f;            ///< vertical speed
    float   m_speed = 0.0f;         ///< m/s along the road
    float   m_vx = 0.0f;            ///< lateral speed from steering
    float   m_drift = 0.0f;         ///< lateral speed from the bend (outwards)
    float   m_steer = 0.0f;         ///< smoothed steering
    int     m_gear = 0;             ///< 0..GearCount-1
    float   m_rpm = 0.1f;           ///< 0..1.15 of the redline
    float   m_shiftTimer = 0.0f;    ///< seconds left in a shift
    float   m_boostTank = 0.6f;     ///< 0..1
    bool    m_boosting = false;     ///< boost active this step
    float   m_throttle = 0.0f;      ///< smoothed throttle (sound)
    bool    m_airborne = false;     ///< off the ground
    float   m_airTime = 0.0f;       ///< seconds in the air
    float   m_slip = 0.0f;          ///< 0..1 tyre squeal
    float   m_offroad = 0.0f;       ///< 0..1 off the tarmac
    float   m_rumble = 0.0f;        ///< 0..1 on the kerb
    float   m_yawVisual = 0.0f;     ///< drawn yaw against the road (rad): the sideways motion's and the drift's
    float   m_yawBase = 0.0f;       ///< the part of it from the sideways motion
    float   m_driftAmount = 0.0f;   ///< 0..1 how deep in a drift: the bend's pull against what the tyres can hold
    float   m_driftYaw = 0.0f;      ///< the drift's turn of the body into the bend (rad; it swings back at the bend's end)
    float   m_driftYawVel = 0.0f;   ///< how fast that turn changes
    float   m_driftRoom = 1.0f;     ///< 0..1 how far the drift may turn the body (less beside a rail or traffic; set by the game)
    int     m_driftMode = 2;        ///< 0 no drift, 1 only its look, 2 its look and its feel (the setting DRIFT)
    float   m_pitch = 0.0f;         ///< the body's pitch: the nose dips braking, rises accelerating (rad)
    float   m_pitchVel = 0.0f;      ///< how fast it changes
    bool    m_braking = false;      ///< the brake is on (the brake lights)
    float   m_draft = 0.0f;         ///< 0..1 in another vehicle's slipstream (set by the game): less drag, more pull
    float   m_spin = 0.0f;          ///< crash spin angle (rad)
    float   m_crashTimer = 0.0f;    ///< seconds of crash left
    float   m_spinRate = 0.0f;      ///< a crash from a collision: the yaw rate it spins with (0: the fixed turn)
    float   m_shake = 0.0f;         ///< camera shake 0..1
    float   m_wetGrip = 1.0f;       ///< grip of the surface under the car
    float   m_weatherGrip = 1.0f;   ///< what the weather leaves of the grip (rain, snow, sand on the road)
    float   m_rain =
        0.0f;   ///< 0..1 how hard it rains: puddles gather from 0.35, and the tyres float in them over 100 km/h
    float   m_aquaplane = 0.0f;     ///< 0..1 the tyres float on water
    bool    m_monsoon = false;      ///< a monsoon falls: the road floods in stretches (floodAt)
    bool    m_inFlood = false;      ///< driving through a flood (fountains, a drag on the speed)
    bool    m_inTide = false;       ///< on a causeway the tide has taken (spray, a drag on the speed)
    HabitFeel m_habit;              ///< what a speed bump or a ford does to it (RoadHabits.h)
    uint8_t m_unpaved = 0;          ///< the road under the car: 0 asphalt, 1 gravel, 2 sand
    long    m_lastPothole = -1;     ///< the segment of the last pothole it hit
    bool    m_frozen = false;       ///< held at the start (the engine still revs)
    bool    m_reverse = false;      ///< in reverse: m_speed is then the speed backwards
    float   m_reverseHold = 0.0f;   ///< seconds the brake has been held at a standstill (reverse after ReverseDelay)
    double  m_farthest = 0.0;       ///< the farthest the car has come (reverse goes at most ReverseReach behind it)
    bool    m_coasting = false;     ///< time is up: no throttle any more

    // A motorcycle's own (a car leaves them at zero).
    float m_lean = 0.0f;          ///< rad, positive to the right
    float m_leanVel = 0.0f;       ///< how fast that changes
    float m_wheelie = 0.0f;       ///< rad: the front lifts (positive) or, braking hard, the rear (negative)
    float m_liftTime = 0.0f;      ///< seconds the front has been up
    float m_wobble = 0.0f;        ///< 0..1 the handlebar shakes
    float m_belt = 0.0f;          ///< 0..1 where the snowmobile's lugs are in their run (of one spacing)
    float m_fallTimer = 0.0f;     ///< seconds until the fallen rider is back in the saddle
    float m_fallSide = 1.0f;      ///< which side it fell to: 1 right, -1 left
    float m_resumeSpeed = 0.0f;   ///< the speed it goes on with then
    float m_grace = 0.0f;         ///< seconds left of the blink after that
    bool  m_eventFall = false;    ///< the rider has just come off (stays until the game has seen it)
    bool  m_eventRemount = false; ///< and is back, in the last update

    // Events of the last update, for sound and particles.
    bool  m_eventShift = false;       ///< a gear change
    bool  m_eventLanded = false;      ///< touched down
    float m_landImpact = 0.0f;        ///< how hard (m/s)
    bool  m_eventBackfire = false;    ///< lifted off at high revs
    bool  m_eventAquaplane = false;   ///< the tyres began to float

private:
    /**
     * @brief The top speed of a gear.
     * @param[in] gear  the gear
     * @return m/s at the redline
     */
    float gearTop( int gear ) const;

    /**
     * @brief Follows the road's height, leaves it over a crest and lands.
     * @param[in] track  the road
     * @param[in] dt     the step
     * @param[in] g      gravity
     */
    void follow( const Track &track, float dt, float g );

    /**
     * @brief Throws the rider off.
     * @param[in] before  the speed before the blow
     * @param[in] resume  the speed left when they are back
     * @param[in] hit     which way the blow went: positive right
     */
    void fall( float before, float resume, float hit );

    /**
     * @brief A step of the fallen motorcycle: it slides and stops; after FallTime it stands on its wheels again.
     * @param[in] track  the road
     * @param[in] dt     the step
     * @param[in] g      gravity
     */
    void fallStep( const Track &track, float dt, float g );

    double m_prevRoadY = 0.0;    ///< the road's height last step
    float  m_lastThrottle = 0;   ///< raw throttle last step (backfires)
};

}   // namespace sunstreak
