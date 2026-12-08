/**
 * @file Particles.h
 * @brief Short-lived sprites: tyre smoke, dust, sparks, splashes, exhaust flames.
 * @author Rene Weller
 */
#pragma once

#include "MathUtil.h"
#include "Rng.h"

#include <vector>

namespace sunstreak
{

/** @brief One sprite. */
struct Particle
{
    Vec3d   m_pos;              ///< world position
    Vector3 m_vel{};            ///< world velocity
    float   m_life = 0;         ///< seconds lived
    float   m_maxLife = 1;      ///< seconds to live
    float   m_size = 0.5f;      ///< radius at birth
    float   m_grow = 0;         ///< radius growth per second
    Color   m_color{};          ///< colour (alpha fades)
    float   m_glow = 0;         ///< brightness multiplier above 1 for bloom
    float   m_gravity = 0;      ///< m/s^2 downwards
    float   m_drag = 0;         ///< velocity damping per second
    bool    m_streak = false;   ///< drawn stretched along its velocity
};

/** @brief What a vehicle in traffic throws up behind it. */
enum class TrailE
{
    DUST,    ///< on gravel, dirt and sand
    SPRAY,   ///< in the rain
    SLUSH    ///< in the snow
};

/** @brief How far a sprite of a traffic trail may reach from the wheel that threw it up while it still shows (m). */
constexpr float TrailReach = 1.0f;

/**
 * @brief How far a sprite reaches from where it was born while it still shows: its radius when half its life is over
 *        (after that it has faded to less than half, and its soft rim is all but gone).
 * @param[in] p  the sprite as it is emitted
 * @return metres
 */
inline float spriteReach( const Particle &p )
{
    return p.m_size + p.m_grow * 0.5f * p.m_maxLife;
}

/**
 * @brief A sprite of the trail behind a vehicle in traffic (its place is the caller's).
 *
 * The trail stays in the vehicle's lane and below its roof (spriteReach() of at most TrailReach, hardly any lift), and
 * it is thin enough to see the vehicle through it: who comes up behind a vehicle or meets it has to see on which side
 * of the road it drives. A cloud wider than the road hides that.
 * @param[in]     kind    what the vehicle throws up
 * @param[in]     tone    the dust's colour (spray and slush have their own)
 * @param[in]     carVel  the vehicle's velocity (m/s)
 * @param[in,out] r       generator
 * @return the sprite
 */
Particle trafficTrail( TrailE kind, Color tone, Vector3 carVel, Rng &r );

/** @brief The particle pool. */
class Particles
{
public:
    /**
     * @brief Adds a particle (the oldest is dropped when full).
     * @param[in] p  the particle
     */
    void emit( const Particle &p );

    /**
     * @brief Moves and ages the particles.
     * @param[in] dt  seconds
     */
    void update( float dt );

    /** @brief Drops all particles. */
    void clear() { m_items.clear(); }

    /**
     * @brief The live particles.
     * @return the particles
     */
    const std::vector<Particle> &items() const { return m_items; }

    Rng m_rng{ 4242 };   ///< for emitters' jitter

private:
    std::vector<Particle> m_items;   ///< live particles
};

}   // namespace sunstreak
