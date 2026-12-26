/**
 * @file Crash.cpp
 * @brief Contact, impulse and sliding of bodies on the road.
 * @author Rene Weller
 */
#include "Crash.h"
#include "Sled.h"

#include "Riders.h"

#include <algorithm>
#include <cmath>

namespace sunstreak
{

namespace
{

/**
 * @brief Whether a point lies in a body.
 * @param[in] b   the body
 * @param[in] os  its middle along the road, from where the point is measured
 * @param[in] ox  and across
 * @param[in] s   the point along
 * @param[in] x   and across
 * @return true if it does
 */
bool inside( const CrashBody &b, float os, float ox, float s, float x )
{
    const float c = std::cos( b.m_yaw ), n = std::sin( b.m_yaw );
    const float ds = s - os, dx = x - ox;
    return std::abs( ds * c + dx * n ) <= b.m_halfLength + 1e-3f &&
           std::abs( -ds * n + dx * c ) <= b.m_halfWidth + 1e-3f;
}

}   // namespace

float CrashImpulse::changeA() const
{
    return std::sqrt( m_dvsA * m_dvsA + m_dvxA * m_dvxA );
}

float CrashImpulse::changeB() const
{
    return std::sqrt( m_dvsB * m_dvsB + m_dvxB * m_dvxB );
}

float crashMass( float length, float width, bool truck, bool twoWheeler )
{
    if ( twoWheeler ) return ScooterMass;
    if ( truck ) return std::clamp( length * width * 520.0f, 9000.0f, 14000.0f );
    // Hatchback 1050, saloon 1250, van 1700: heavier the longer and the wider.
    const float area = length * width;
    return clampf( area < 8.1f ? 1050.0f + ( area - 6.9f ) * 170.0f : 1250.0f + ( area - 8.1f ) * 370.0f, 500.0f,
                   2600.0f );
}

float animalMass( PropKindE kind )
{
    switch ( kind )
    {
    case PropKindE::SHEEP: return 70.0f;
    case PropKindE::KANGAROO: return 60.0f;
    case PropKindE::LLAMA: return 130.0f;
    case PropKindE::REINDEER: return 150.0f;
    case PropKindE::ZEBRA: return 300.0f;
    case PropKindE::YAK: return 400.0f;
    case PropKindE::MOOSE: return 450.0f;
    case PropKindE::CAMEL:
    case PropKindE::HORSE: return 500.0f;
    case PropKindE::COW: return 600.0f;
    case PropKindE::BISON: return 800.0f;
    case PropKindE::GIRAFFE: return 1000.0f;
    case PropKindE::ELEPHANT: return 4000.0f;
    default: return 300.0f;
    }
}

bool crashContact( const CrashBody &a, const CrashBody &b, CrashContact &out, float dt )
{
    const float ds = static_cast<float>( b.m_s - a.m_s ), dx = b.m_x - a.m_x;
    const float ca = std::cos( a.m_yaw ), sa = std::sin( a.m_yaw ), cb = std::cos( b.m_yaw ), sb = std::sin( b.m_yaw );
    const float axes[4][2] = { { ca, sa }, { -sa, ca }, { cb, sb }, { -sb, cb } };
    float       least = 1e9f, soonest = 1e9f, depth = 0.0f, ns = 1.0f, nx = 0.0f;
    for ( const auto &axis : axes )
    {
        const float u = axis[0], v = axis[1];
        const float ra = a.m_halfLength * std::abs( ca * u + sa * v ) + a.m_halfWidth * std::abs( -sa * u + ca * v );
        const float rb = b.m_halfLength * std::abs( cb * u + sb * v ) + b.m_halfWidth * std::abs( -sb * u + cb * v );
        const float d = ds * u + dx * v;
        const float overlap = ra + rb - std::abs( d );
        if ( !( overlap > 0.0f ) ) return false;
        const float sign = d >= 0.0f ? 1.0f : -1.0f;
        // How long ago this face was crossed: the face crossed last is where they met.
        const float closing = ( ( a.m_vs - b.m_vs ) * u + ( a.m_vx - b.m_vx ) * v ) * sign;
        const float since = closing > 0.1f ? overlap / closing : 1e9f;
        const bool  crossed = since <= dt * 1.5f;
        if ( crossed ? since < soonest : ( soonest > 1e8f && overlap < least ) )
        {
            if ( crossed )
                soonest = since;
            else
                least = overlap;
            depth = overlap;
            ns = u * sign;
            nx = v * sign;
        }
    }
    out.m_ns = ns;
    out.m_nx = nx;
    out.m_depth = depth;
    // The contact point: among the corners of each that lie in the other.
    float sumS = 0.0f, sumX = 0.0f;
    int   n = 0;
    auto  corners = [&]( const CrashBody &of, float os, float ox, const CrashBody &in, float is, float ix )
    {
        const float c = std::cos( of.m_yaw ), s = std::sin( of.m_yaw );
        for ( float l : { -1.0f, 1.0f } )
            for ( float w : { -1.0f, 1.0f } )
            {
                const float ps = os + l * of.m_halfLength * c - w * of.m_halfWidth * s;
                const float px = ox + l * of.m_halfLength * s + w * of.m_halfWidth * c;
                if ( !inside( in, is, ix, ps, px ) ) continue;
                sumS += ps;
                sumX += px;
                ++n;
            }
    };
    corners( a, 0.0f, 0.0f, b, ds, dx );
    corners( b, ds, dx, a, 0.0f, 0.0f );
    out.m_ps = n ? sumS / static_cast<float>( n ) : 0.5f * ds;
    out.m_px = n ? sumX / static_cast<float>( n ) : 0.5f * dx;
    return true;
}

CrashImpulse crashResolve( CrashBody &a, CrashBody &b, const CrashContact &c, float restitution, float push )
{
    CrashImpulse out;
    const float  ds = static_cast<float>( b.m_s - a.m_s ), dx = b.m_x - a.m_x;
    const float  ras = c.m_ps, rax = c.m_px, rbs = c.m_ps - ds, rbx = c.m_px - dx;
    const float  ma = std::max( 1.0f, a.m_mass ), mb = std::max( 1.0f, b.m_mass );
    const float  ia = ma * std::max( 0.05f, a.m_halfLength * a.m_halfLength + a.m_halfWidth * a.m_halfWidth ) / 3.0f;
    const float  ib = mb * std::max( 0.05f, b.m_halfLength * b.m_halfLength + b.m_halfWidth * b.m_halfWidth ) / 3.0f;
    // The speed of the second against the first at the contact point.
    auto relative = [&]( float &vs, float &vx )
    {
        vs = ( b.m_vs - b.m_spin * rbx ) - ( a.m_vs - a.m_spin * rax );
        vx = ( b.m_vx + b.m_spin * rbs ) - ( a.m_vx + a.m_spin * ras );
    };
    auto apply = [&]( float js, float jx )
    {
        a.m_vs -= js / ma;
        a.m_vx -= jx / ma;
        a.m_spin -= ( ras * jx - rax * js ) / ia;
        b.m_vs += js / mb;
        b.m_vx += jx / mb;
        b.m_spin += ( rbs * jx - rbx * js ) / ib;
        out.m_dvsA -= js / ma;
        out.m_dvxA -= jx / ma;
        out.m_dvsB += js / mb;
        out.m_dvxB += jx / mb;
    };
    auto effective = [&]( float ns, float nx )
    {
        const float ca = ras * nx - rax * ns, cb = rbs * nx - rbx * ns;
        return 1.0f / ma + 1.0f / mb + ca * ca / ia + cb * cb / ib;
    };
    float vs = 0.0f, vx = 0.0f;
    relative( vs, vx );
    const float vn = vs * c.m_ns + vx * c.m_nx;
    out.m_closing = std::max( 0.0f, -vn );
    const float part = std::min( 3.0f, push * c.m_depth );   // at least this fast apart
    const float want = std::max( part, -restitution * vn );
    if ( vn < want )
    {
        const float j = ( want - vn ) / effective( c.m_ns, c.m_nx );
        apply( j * c.m_ns, j * c.m_nx );
        const float ts = -c.m_nx, tx = c.m_ns;
        relative( vs, vx );
        const float jt = clampf( -( vs * ts + vx * tx ) / effective( ts, tx ), -CrashFriction * j, CrashFriction * j );
        apply( jt * ts, jt * tx );
    }
    const float shareA = mb / ( ma + mb ), shareB = ma / ( ma + mb );
    a.m_s -= static_cast<double>( c.m_ns * c.m_depth * shareA );
    a.m_x -= c.m_nx * c.m_depth * shareA;
    b.m_s += static_cast<double>( c.m_ns * c.m_depth * shareB );
    b.m_x += c.m_nx * c.m_depth * shareB;
    return out;
}

bool crashSlide( CrashBody &b, float friction, float dt )
{
    const float speed = std::sqrt( b.m_vs * b.m_vs + b.m_vx * b.m_vx );
    const float left = std::max( 0.0f, speed - friction * dt );
    const float k = speed > 1e-4f ? left / speed : 0.0f;
    b.m_s += static_cast<double>( b.m_vs * ( 1.0f + k ) * 0.5f * dt );
    b.m_x += b.m_vx * ( 1.0f + k ) * 0.5f * dt;
    b.m_vs *= k;
    b.m_vx *= k;
    b.m_yaw = std::remainder( b.m_yaw + b.m_spin * dt, Tau );
    const float turn = std::max( 0.0f, std::abs( b.m_spin ) - 2.5f * dt ) * std::exp( -0.8f * dt );
    b.m_spin = std::copysign( turn, b.m_spin );
    return left < 0.05f && turn < 0.05f;
}

CrashBody playerBody( const PlayerCar &player )
{
    CrashBody b;
    b.m_s = player.m_s;
    b.m_x = player.m_x;
    b.m_yaw = clampf( player.m_yawVisual, -0.3f, 0.3f );
    b.m_vs = player.m_reverse ? -player.m_speed : player.m_speed;
    b.m_vx = player.m_vx - player.m_drift;
    b.m_halfLength = player.m_spec.m_length * 0.5f;
    b.m_halfWidth = player.m_spec.m_width * 0.5f * 0.92f;
    // A motorcycle with its rider is the lighter one in a collision.
    b.m_mass = player.m_spec.m_sled   ? sledShape().m_mass
               : player.m_spec.m_bike ? twoShape( player.m_spec.m_two ).m_mass
                                      : PlayerMass;
    return b;
}

bool crashPlayer( PlayerCar &player, CrashBody &other, float dt, PlayerHit &hit )
{
    CrashBody    me = playerBody( player );
    CrashContact c;
    if ( !crashContact( me, other, c, dt ) ) return false;
    const bool  headOn = me.m_vs * other.m_vs < 0.0f;
    const float before = player.m_speed;
    const bool  behind = static_cast<float>( other.m_s - me.m_s ) > 0.0f;   // the player runs into it
    hit.m_s = me.m_s + static_cast<double>( c.m_ps );
    hit.m_x = me.m_x + c.m_px;
    // Running into the back of what goes the same way (or stands) spins the car only when it is fast enough.
    const bool rear = !headOn && behind && std::abs( c.m_ns ) > std::abs( c.m_nx );
    const bool mayCrash = !rear || std::abs( me.m_vs - other.m_vs ) >= CrashRearClosing;
    const CrashImpulse i = crashResolve( me, other, c, other.m_mass < 300.0f ? 0.05f : CrashRestitution, 6.0f );
    hit.m_dvs = i.m_dvsB;
    hit.m_dvx = i.m_dvxB;
    hit.m_change = i.changeA();
    player.m_s = me.m_s;
    player.m_x += clampf( me.m_x - player.m_x, -0.2f, 0.2f );
    // The yaw rate of the car from the impulse (the contact point's lever about its middle).
    const float inertia = me.m_mass * ( me.m_halfLength * me.m_halfLength + me.m_halfWidth * me.m_halfWidth ) / 3.0f;
    const float yawRate = me.m_mass * ( c.m_ps * i.m_dvxA - c.m_px * i.m_dvsA ) / inertia;
    hit.m_crash = player.impact( i.m_dvsA, i.m_dvxA, yawRate, mayCrash );
    // Never harder than a crash used to be.
    if ( !player.m_reverse && ( headOn || behind ) )
        player.m_speed = std::max( player.m_speed, before * ( headOn ? KeepHeadOn : KeepRearEnd ) );
    return true;
}

}   // namespace sunstreak
