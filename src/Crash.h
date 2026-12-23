/**
 * @file Crash.h
 * @brief Collisions with mass: a small rigid-body module in road coordinates.
 *
 * A body lives in the plane of the road: distance along it (s), offset across it (x) and a yaw from along towards
 * across. Two bodies that overlap get one impulse at the contact point, with a little restitution and some friction,
 * which changes both their velocities and yaw rates; they are moved apart in proportion to the other one's mass. A body
 * that has lost its grip slides until it rests. Pure functions: no GPU, no random numbers.
 *
 * @author Rene Weller
 */
#pragma once

#include "Car.h"

#include <cstdint>

namespace sunstreak
{

constexpr float CrashRestitution = 0.15f;   ///< how much of the closing speed comes back
constexpr float CrashFriction = 0.4f;       ///< friction between two bodies that touch
constexpr float SlideFriction = 9.0f;       ///< a sliding vehicle's deceleration on its tyres, dry asphalt (m/s^2)
constexpr float BikeSlideFast = 14.0f;      ///< a fallen two-wheeler's while it is fast: it catches and tumbles
constexpr float BikeSlideSlow = 9.0f;       ///< and while it only scrapes along
constexpr float BikeFastSpeed = 9.0f;       ///< the speed between the two (m/s)
constexpr float FallenSpeed = 17.0f;        ///< the most a two-wheeler keeps of a blow: the rest went into bent metal
constexpr float TakenSpeed = 23.0f;         ///< and the most a car that was hit hard keeps (m/s)
constexpr float RiderSlide = 10.0f;         ///< a thrown rider's deceleration on the road (m/s^2)
constexpr float RiderSpeed = 7.5f;          ///< the most a rider is thrown with (m/s)
constexpr float PlayerMass = 1250.0f;       ///< the player's car (kg)
constexpr float ScooterMass = 180.0f;       ///< a scooter with its rider (kg)
constexpr float CrashChange = 11.0f;        ///< a change of the player's speed from which on it is a crash (m/s)
constexpr float CrashRearClosing = 18.0f;   ///< running into what goes the same way is a crash only from this closing speed
constexpr float LooseChange = 3.0f;         ///< a change from which on a vehicle loses its grip (m/s)
constexpr float KeepHeadOn = 0.2f;          ///< the least share of his speed the player keeps head-on
constexpr float KeepRearEnd = 0.4f;         ///< and running into what goes his way

/** @brief A box with a mass on the road. */
struct CrashBody
{
    double m_s = 0.0;          ///< distance along the road
    float  m_x = 0.0f;         ///< lateral offset
    float  m_yaw = 0.0f;       ///< turned from along the road towards the right (rad)
    float  m_vs = 0.0f;        ///< speed along the road (m/s)
    float  m_vx = 0.0f;        ///< speed across it (m/s)
    float  m_spin = 0.0f;      ///< yaw rate (rad/s)
    float  m_halfLength = 2;   ///< half its length (m)
    float  m_halfWidth = 1;    ///< half its width (m)
    float  m_mass = 1000.0f;   ///< kg
};

/** @brief Where two bodies overlap. */
struct CrashContact
{
    float m_ns = 1.0f;   ///< the normal from the first to the second, along the road
    float m_nx = 0.0f;   ///< and across it
    float m_depth = 0;   ///< how deep they overlap (m)
    float m_ps = 0.0f;   ///< the contact point, along the road from the first body's middle
    float m_px = 0.0f;   ///< and across
};

/** @brief How a resolved contact changed the two bodies. */
struct CrashImpulse
{
    float m_dvsA = 0.0f;   ///< the first one's change of speed along the road
    float m_dvxA = 0.0f;   ///< and across
    float m_dvsB = 0.0f;   ///< the second one's along
    float m_dvxB = 0.0f;   ///< and across
    float m_closing = 0;   ///< how fast they came together at the contact point (m/s; 0: they did not)

    /**
     * @brief The first body's change of speed.
     * @return m/s
     */
    float changeA() const;

    /**
     * @brief The second body's change of speed.
     * @return m/s
     */
    float changeB() const;
};

/** @brief What crashed, for sparks, pieces and dust. */
enum class CrashKindE : uint8_t
{
    CAR,       ///< a car or a van
    LORRY,     ///< a lorry or a bus
    SCOOTER,   ///< a two-wheeler
    ANIMAL,    ///< an animal
};

/** @brief One collision, for what one sees. */
struct CrashEvent
{
    double     m_s = 0.0;                  ///< where along the road
    float      m_x = 0.0f;                 ///< and across
    float      m_strength = 0.0f;          ///< the change of speed (m/s)
    CrashKindE m_kind = CrashKindE::CAR;   ///< with what
};

/** @brief What a contact did to the player's car and to what it met. */
struct PlayerHit
{
    float  m_change = 0.0f;   ///< the player's change of speed (m/s)
    bool   m_crash = false;   ///< a crash: the car spins
    float  m_dvs = 0.0f;      ///< the other one's change of speed along the road
    float  m_dvx = 0.0f;      ///< and across
    double m_s = 0.0;         ///< the contact point along the road
    float  m_x = 0.0f;        ///< and across
};

/**
 * @brief The mass of a vehicle from its size and what it is.
 * @param[in] length      metres
 * @param[in] width       metres
 * @param[in] truck       a lorry or a bus
 * @param[in] twoWheeler  a scooter with its rider
 * @return kg
 */
float crashMass( float length, float width, bool truck, bool twoWheeler );

/**
 * @brief The mass of an animal.
 * @param[in] kind  which
 * @return kg
 */
float animalMass( PropKindE kind );

/**
 * @brief Whether two bodies overlap, and how.
 * @param[in]  a    the first
 * @param[in]  b    the second
 * @param[out] out  the normal (from a to b), the depth and the contact point
 * @param[in]  dt   the step: of the faces overlapped, the one crossed within it is taken
 * @return true if they overlap
 */
bool crashContact( const CrashBody &a, const CrashBody &b, CrashContact &out, float dt = 1.0f / 60.0f );

/**
 * @brief Gives two overlapping bodies one impulse at the contact point and moves them apart, the light one the further.
 *        Momentum along both axes is kept exactly.
 * @param[in,out] a            the first
 * @param[in,out] b            the second
 * @param[in]     c            where they overlap (crashContact())
 * @param[in]     restitution  how much of the closing speed comes back
 * @param[in]     push         bodies pressed into each other part at least this fast per metre of overlap (1/s; 0: not)
 * @return how their speeds changed
 */
CrashImpulse crashResolve( CrashBody &a, CrashBody &b, const CrashContact &c, float restitution = CrashRestitution,
                           float push = 0.0f );

/**
 * @brief A body that has lost its grip slides on, slowed by friction, and turns less and less, until it rests.
 * @param[in,out] b         the body
 * @param[in]     friction  its deceleration (m/s^2)
 * @param[in]     dt        the step
 * @return true once it rests
 */
bool crashSlide( CrashBody &b, float friction, float dt );

/**
 * @brief The player's car as a body.
 * @param[in] player  the car
 * @return the body
 */
CrashBody playerBody( const PlayerCar &player );

/**
 * @brief The player's car meets another body: both get the impulse, the car's position never jumps sideways (at most
 *        0.2 m a step), and however hard it was, the car keeps a share of its speed.
 * @param[in,out] player  the player's car
 * @param[in,out] other   what it meets (its speeds, spin and place are changed)
 * @param[in]     dt      the step
 * @param[out]    hit     what happened
 * @return true if they overlap
 */
bool crashPlayer( PlayerCar &player, CrashBody &other, float dt, PlayerHit &hit );

}   // namespace sunstreak
