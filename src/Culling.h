/**
 * @file Culling.h
 * @brief Whether a box can be seen at all: by the camera (with the planet bend the world shader applies) or by the
 *        sun's orthographic view. A box that cannot is not drawn; the test only ever errs towards drawing.
 *
 * @author Rene Weller
 */
#pragma once

#include <raylib.h>
#include <raymath.h>

#include <algorithm>
#include <cmath>

namespace sunstreak
{

/** @brief An axis-aligned box. An empty one (nothing added) has m_min above m_max. */
struct Bounds
{
    Vector3 m_min{ 1.0e9f, 1.0e9f, 1.0e9f };      ///< the least corner
    Vector3 m_max{ -1.0e9f, -1.0e9f, -1.0e9f };   ///< the greatest corner

    /**
     * @brief Grows the box to hold a point.
     * @param[in] x,y,z  the point
     */
    void add( float x, float y, float z )
    {
        m_min = Vector3{ std::min( m_min.x, x ), std::min( m_min.y, y ), std::min( m_min.z, z ) };
        m_max = Vector3{ std::max( m_max.x, x ), std::max( m_max.y, y ), std::max( m_max.z, z ) };
    }

    /**
     * @brief Grows the box to hold another.
     * @param[in] o  the other (an empty one changes nothing)
     */
    void add( const Bounds &o )
    {
        if ( o.empty() ) return;
        add( o.m_min.x, o.m_min.y, o.m_min.z );
        add( o.m_max.x, o.m_max.y, o.m_max.z );
    }

    /**
     * @brief Whether nothing was added.
     * @return true if empty
     */
    bool empty() const { return m_min.x > m_max.x; }

    /**
     * @brief The box moved.
     * @param[in] by  how far
     * @return the moved box
     */
    Bounds moved( Vector3 by ) const
    {
        return Bounds{ Vector3Add( m_min, by ), Vector3Add( m_max, by ) };
    }
};

/** @brief How far the shader's wind and swell can move a vertex out of its box (m). */
constexpr float SwayMargin = 4.0f;

/** @brief The camera's view, the camera at the origin. */
struct ViewVolume
{
    Vector3 m_forward{ 0, 0, 1 };   ///< viewing direction (unit)
    Vector3 m_right{ 1, 0, 0 };     ///< right (unit)
    Vector3 m_up{ 0, 1, 0 };        ///< up, at right angles to both
    float   m_tanX = 1.0f;          ///< tangent of half the horizontal field of view
    float   m_tanY = 1.0f;          ///< tangent of half the vertical field of view
    float   m_near = 0.0f;          ///< near clip
    float   m_far = 1.0e9f;         ///< far clip
    float   m_bend = 0.0f;          ///< the ground drops by this times the squared horizontal distance

    /**
     * @brief The view of a perspective camera.
     * @param[in] forward  viewing direction
     * @param[in] up       up (need not be at right angles to forward)
     * @param[in] fovY     vertical field of view (degrees)
     * @param[in] aspect   width over height
     * @param[in] nearZ    near clip
     * @param[in] farZ     far clip
     * @param[in] bend     the shader's planet bend
     * @return the view
     */
    static ViewVolume of( Vector3 forward, Vector3 up, float fovY, float aspect, float nearZ, float farZ, float bend )
    {
        ViewVolume v;
        v.m_forward = Vector3Normalize( forward );
        v.m_right = Vector3Normalize( Vector3CrossProduct( v.m_forward, up ) );
        v.m_up = Vector3CrossProduct( v.m_right, v.m_forward );
        v.m_tanY = std::tan( fovY * 0.5f * DEG2RAD );
        v.m_tanX = v.m_tanY * aspect;
        v.m_near = nearZ;
        v.m_far = farZ;
        v.m_bend = bend;
        return v;
    }

    /**
     * @brief Whether anything in a box can be on screen.
     * @param[in] box  the box, relative to the camera, before the bend
     * @return false only if it surely cannot
     */
    bool sees( const Bounds &box ) const
    {
        if ( box.empty() ) return false;
        Bounds b = box;
        b.m_min.x -= SwayMargin;
        b.m_min.y -= SwayMargin;
        b.m_min.z -= SwayMargin;
        b.m_max.x += SwayMargin;
        b.m_max.y += SwayMargin;
        b.m_max.z += SwayMargin;
        // The bend lowers each vertex by its own distance: the box's lowest by the farthest, its highest by the nearest.
        const float farX = std::max( std::abs( b.m_min.x ), std::abs( b.m_max.x ) );
        const float farZ = std::max( std::abs( b.m_min.z ), std::abs( b.m_max.z ) );
        const float nearX = std::max( { b.m_min.x, -b.m_max.x, 0.0f } );
        const float nearZ = std::max( { b.m_min.z, -b.m_max.z, 0.0f } );
        b.m_min.y -= m_bend * ( farX * farX + farZ * farZ );
        b.m_max.y -= m_bend * ( nearX * nearX + nearZ * nearZ );
        // Outside if even the corner furthest along a plane's inward normal is behind the plane.
        auto reach = [&]( Vector3 n )
        {
            return n.x * ( n.x > 0.0f ? b.m_max.x : b.m_min.x ) + n.y * ( n.y > 0.0f ? b.m_max.y : b.m_min.y ) +
                   n.z * ( n.z > 0.0f ? b.m_max.z : b.m_min.z );
        };
        const Vector3 fx = Vector3Scale( m_forward, m_tanX ), fy = Vector3Scale( m_forward, m_tanY );
        return reach( m_forward ) >= m_near && -reach( Vector3Negate( m_forward ) ) <= m_far &&
               reach( Vector3Add( fx, m_right ) ) >= 0.0f && reach( Vector3Subtract( fx, m_right ) ) >= 0.0f &&
               reach( Vector3Add( fy, m_up ) ) >= 0.0f && reach( Vector3Subtract( fy, m_up ) ) >= 0.0f;
    }
};

/** @brief The sun's orthographic view (the shadow pass: no bend, no sway). */
struct LightVolume
{
    Vector3 m_center{};                ///< the middle of the map's square
    Vector3 m_right{ 1, 0, 0 };        ///< across the map (unit)
    Vector3 m_up{ 0, 0, 1 };           ///< up the map (unit)
    float   m_half = 80.0f;            ///< half the square's side

    /**
     * @brief Whether a box can throw anything into the map.
     * @param[in] box  the box, in the same coordinates as m_center
     * @return false only if it surely cannot
     */
    bool sees( const Bounds &box ) const
    {
        if ( box.empty() ) return false;
        const Vector3 mid = Vector3Subtract( Vector3Scale( Vector3Add( box.m_min, box.m_max ), 0.5f ), m_center );
        const Vector3 ext = Vector3Scale( Vector3Subtract( box.m_max, box.m_min ), 0.5f );
        auto          inside = [&]( Vector3 axis )
        {
            return std::abs( Vector3DotProduct( axis, mid ) ) <= m_half + std::abs( axis.x ) * ext.x +
                                                                     std::abs( axis.y ) * ext.y +
                                                                     std::abs( axis.z ) * ext.z;
        };
        return inside( m_right ) && inside( m_up );
    }
};

}   // namespace sunstreak
