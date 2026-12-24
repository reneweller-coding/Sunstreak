/**
 * @file WallFace.h
 * @brief What the shops and the dwellings' ground floors draw with: the plane of a house front, their own dice and a
 *        shade of a colour. All of a front is laid out in its wall's own frame (u to the right of who looks at it, v up,
 *        d out of the wall), so nothing comes out mirrored on either side of the road.
 * @author Rene Weller
 */
#pragma once

#include "MeshBuilder.h"
#include "Rng.h"

#include <raylib.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace sunstreak
{

/** @brief A word as filled letters. */
struct Letters
{
    float                 m_width = 0.0f;   ///< in ems
    float                 m_low = 0.0f;     ///< its lowest point above the baseline
    float                 m_high = 0.0f;    ///< and its highest
    std::vector<Vector2>  m_points;         ///< x from the left, y up from the baseline
    std::vector<uint16_t> m_tris;           ///< three points each
};

/** @brief A front's own dice. */
struct Dice
{
    uint64_t m_state;   ///< moves on with every throw
    /**
     * @brief The next number.
     * @return 64 bits
     */
    uint64_t next() { return m_state = hash64( m_state ); }
    /**
     * @brief A number 0..1.
     * @return it
     */
    float unit() { return static_cast<float>( next() >> 40 ) * ( 1.0f / 16777216.0f ); }
    /**
     * @brief One of a list.
     * @param[in] list  not empty
     * @return an entry
     */
    template <typename T>
    const T &of( const std::vector<T> &list ) { return list[static_cast<size_t>( next() % list.size() )]; }
};

/**
 * @brief A colour made lighter or darker.
 * @param[in] c  the colour
 * @param[in] k  the factor
 * @return the new one
 */
inline Color tone( Color c, float k )
{
    auto f = [k]( unsigned char v ) { return static_cast<unsigned char>( std::clamp( static_cast<float>( v ) * k, 0.0f, 255.0f ) ); };
    return Color{ f( c.r ), f( c.g ), f( c.b ), 255 };
}

/**
 * @brief An upright plane to draw on: the wall itself or a sign that stands out from it. u runs to the right of who
 *        looks at it, v up, d towards them.
 */
struct Face
{
    MeshBuilder &m_mesh;     ///< where the triangles go
    Vector3      m_origin;   ///< u, v, d = 0
    Vector3      m_normal;   ///< towards the viewer (unit, level)

    /**
     * @brief The viewer's right.
     * @return a unit vector
     */
    Vector3 right() const { return Vector3{ m_normal.z, 0.0f, -m_normal.x }; }

    /**
     * @brief A point.
     * @param[in] u  to the right
     * @param[in] v  up
     * @param[in] d  out
     * @return it
     */
    Vector3 at( float u, float v, float d ) const
    {
        const Vector3 r = right();
        return Vector3{ m_origin.x + r.x * u + m_normal.x * d, m_origin.y + v, m_origin.z + r.z * u + m_normal.z * d };
    }

    /**
     * @brief A rectangle facing the viewer.
     * @param[in] u0   left
     * @param[in] u1   right
     * @param[in] v0   foot
     * @param[in] v1   head
     * @param[in] d    how far out
     * @param[in] col  colour
     * @param[in] mat  material
     */
    void rect( float u0, float u1, float v0, float v1, float d, Color col, Mat mat = {} ) const
    {
        m_mesh.quad( at( u0, v0, d ), at( u1, v0, d ), at( u1, v1, d ), at( u0, v1, d ), col, mat );
    }

    /**
     * @brief A box without its back (ten triangles).
     * @param[in] u0   left
     * @param[in] u1   right
     * @param[in] v0   foot
     * @param[in] v1   head
     * @param[in] d0   its back
     * @param[in] d1   its front
     * @param[in] col  colour
     * @param[in] mat  material
     */
    void box( float u0, float u1, float v0, float v1, float d0, float d1, Color col, Mat mat = {} ) const
    {
        rect( u0, u1, v0, v1, d1, col, mat );
        m_mesh.quad( at( u0, v0, d0 ), at( u0, v0, d1 ), at( u0, v1, d1 ), at( u0, v1, d0 ), tone( col, 0.85f ), mat );
        m_mesh.quad( at( u1, v0, d1 ), at( u1, v0, d0 ), at( u1, v1, d0 ), at( u1, v1, d1 ), tone( col, 0.85f ), mat );
        m_mesh.quad( at( u0, v1, d1 ), at( u1, v1, d1 ), at( u1, v1, d0 ), at( u0, v1, d0 ), tone( col, 1.08f ), mat );
        m_mesh.quad( at( u0, v0, d0 ), at( u1, v0, d0 ), at( u1, v0, d1 ), at( u0, v0, d1 ), tone( col, 0.65f ), mat );
    }

    /**
     * @brief A word, as large as fits, centred.
     * @param[in] letters  the word
     * @param[in] cu       its middle
     * @param[in] cv       its middle
     * @param[in] wide     the most it may take across
     * @param[in] high     and up
     * @param[in] d        how far out
     * @param[in] col      colour
     * @param[in] mat      material
     */
    void word( const Letters &letters, float cu, float cv, float wide, float high, float d, Color col, Mat mat ) const
    {
        const float k = std::min( wide / letters.m_width, high / ( letters.m_high - letters.m_low ) );
        const float u0 = cu - letters.m_width * k * 0.5f, v0 = cv - ( letters.m_low + letters.m_high ) * k * 0.5f;
        auto        point = [&]( uint16_t i )
        { return at( u0 + letters.m_points[i].x * k, v0 + letters.m_points[i].y * k, d ); };
        for ( size_t i = 0; i + 2 < letters.m_tris.size(); i += 3 )
            m_mesh.tri( point( letters.m_tris[i] ), point( letters.m_tris[i + 1] ), point( letters.m_tris[i + 2] ), col, mat );
    }

    /**
     * @brief A standing cylinder's side and lid.
     * @param[in] u       its axis
     * @param[in] v       its foot
     * @param[in] d       its axis
     * @param[in] r0      radius below
     * @param[in] r1      radius above
     * @param[in] height  height
     * @param[in] sides   corners
     * @param[in] col     colour
     */
    void can( float u, float v, float d, float r0, float r1, float height, int sides, Color col ) const
    {
        m_mesh.cylinder( at( u, v, d ), r0, r1, height, sides, col );
    }

    /**
     * @brief A lump.
     * @param[in] u     its middle
     * @param[in] v     its middle
     * @param[in] d     its middle
     * @param[in] size  its radius across, up and out
     * @param[in] col   colour
     * @param[in] seed  its shape
     */
    void lump( float u, float v, float d, Vector3 size, Color col, uint64_t seed ) const
    {
        const Vector3 r = right();
        const Vector3 radius = { std::abs( r.x ) * size.x + std::abs( m_normal.x ) * size.z, size.y,
                                 std::abs( r.z ) * size.x + std::abs( m_normal.z ) * size.z };
        m_mesh.blob( at( u, v, d ), radius, col, static_cast<unsigned>( seed ), 0.25f );
    }

    /**
     * @brief A thin rod.
     * @param[in] u0   one end
     * @param[in] v0   one end
     * @param[in] d0   one end
     * @param[in] u1   the other
     * @param[in] v1   the other
     * @param[in] d1   the other
     * @param[in] r    radius
     * @param[in] col  colour
     */
    void rod( float u0, float v0, float d0, float u1, float v1, float d1, float r, Color col ) const
    {
        m_mesh.tube( at( u0, v0, d0 ), at( u1, v1, d1 ), r, 4, col );
    }
};

}   // namespace sunstreak
