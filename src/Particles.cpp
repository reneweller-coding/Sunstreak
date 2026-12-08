/**
 * @file Particles.cpp
 * @brief The particle pool.
 * @author Rene Weller
 */
#include "Particles.h"

#include <algorithm>
#include <cstddef>

namespace sunstreak
{

namespace
{

constexpr size_t MaxParticles = 2500;   ///< pool size

}   // namespace

Particle trafficTrail( TrailE kind, Color tone, Vector3 carVel, Rng &r )
{
    const bool dust = kind == TrailE::DUST;
    Particle   p;
    p.m_vel = Vector3Add( Vector3Scale( carVel, 0.5f ),
                          Vector3{ r.range( -0.5f, 0.5f ), r.range( 0.3f, 0.9f ), r.range( -0.5f, 0.5f ) } );
    p.m_maxLife = dust ? r.range( 0.7f, 1.1f ) : r.range( 0.6f, 0.9f );
    p.m_size = 0.4f;
    p.m_grow = dust ? 1.0f : 1.2f;
    p.m_color = dust                    ? Color{ tone.r, tone.g, tone.b, 85 }
                : kind == TrailE::SLUSH ? Color{ 168, 162, 150, 90 }
                                        : Color{ 196, 202, 212, 70 };
    p.m_drag = dust ? 1.2f : 2.0f;
    p.m_gravity = dust ? 0.5f : 0.0f;
    return p;
}

void Particles::emit( const Particle &p )
{
    if ( m_items.size() >= MaxParticles ) m_items.erase( m_items.begin() );
    m_items.push_back( p );
}

void Particles::update( float dt )
{
    for ( Particle &p : m_items )
    {
        p.m_life += dt;
        p.m_vel.y -= p.m_gravity * dt;
        const float damp = std::exp( -p.m_drag * dt );
        p.m_vel = Vector3Scale( p.m_vel, damp );
        p.m_pos.m_x += static_cast<double>( p.m_vel.x * dt );
        p.m_pos.m_y += static_cast<double>( p.m_vel.y * dt );
        p.m_pos.m_z += static_cast<double>( p.m_vel.z * dt );
        p.m_size += p.m_grow * dt;
    }
    std::erase_if( m_items, []( const Particle &p ) { return p.m_life >= p.m_maxLife; } );
}

}   // namespace sunstreak
