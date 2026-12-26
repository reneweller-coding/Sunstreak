/**
 * @file Round.cpp
 * @brief Round things (see Round.h).
 * @author Rene Weller
 */
#include "Round.h"

#include "MathUtil.h"

#include <raymath.h>

#include <algorithm>
#include <cmath>

namespace sunstreak
{

namespace
{

/**
 * @brief The angle of a point round a ring.
 * @param[in] i  which
 * @param[in] n  of how many
 * @return radians
 */
float turnAt( int i, int n )
{
    return 2.0f * PI * static_cast<float>( i % n ) / static_cast<float>( n );
}

/**
 * @brief Two triangles between four corners with their normals.
 * @param[in,out] m    where they go
 * @param[in]     p    the corners, going round
 * @param[in]     n    their normals
 * @param[in]     col  their colour
 * @param[in]     mat  their material
 */
void band( MeshBuilder &m, const Vector3 ( &p )[4], const Vector3 ( &n )[4], Color col, Mat mat )
{
    m.triN( p[0], p[1], p[2], n[0], n[1], n[2], col, mat );
    m.triN( p[0], p[2], p[3], n[0], n[2], n[3], col, mat );
}

}   // namespace

int roundSides( float radius, int written )
{
    // (from twelve on a drum shaded smooth is round enough: there are tens of thousands of them)
    if ( written <= FacetsMost || written >= 12 || radius < 0.06f ) return written;
    return std::max( written, std::clamp( static_cast<int>( std::lround( 2.0f * PI * radius / 0.2f ) ), 10, 20 ) );
}

void roundCylinder( MeshBuilder &m, Vector3 base, float rb, float rt, float h, int sides, Color col, Mat mat )
{
    if ( sides < 3 ) return;
    const float top = std::max( 0.0f, rt ), lean = std::abs( h ) > 1e-5f ? ( rb - top ) / h : 0.0f;
    for ( int i = 0; i < sides; ++i )
    {
        const float a = turnAt( i, sides ), b = turnAt( i + 1, sides );
        const Vector3 da{ std::cos( a ), 0.0f, std::sin( a ) }, db{ std::cos( b ), 0.0f, std::sin( b ) };
        const Vector3 p0{ base.x + da.x * rb, base.y, base.z + da.z * rb }, p1{ base.x + db.x * rb, base.y, base.z + db.z * rb };
        const Vector3 n0 = Vector3Normalize( { da.x, lean, da.z } ), n1 = Vector3Normalize( { db.x, lean, db.z } );
        if ( top <= 0.0f )
        {
            const Vector3 tip{ base.x, base.y + h, base.z };
            m.triN( p0, p1, tip, n0, n1, Vector3Normalize( Vector3Add( n0, n1 ) ), col, mat );
            continue;
        }
        const Vector3 t0{ base.x + da.x * top, base.y + h, base.z + da.z * top },
            t1{ base.x + db.x * top, base.y + h, base.z + db.z * top };
        band( m, { p0, p1, t1, t0 }, { n0, n1, n1, n0 }, col, mat );
        m.tri( { base.x, base.y + h, base.z }, t0, t1, col, mat );
    }
}

void roundRod( MeshBuilder &m, Vector3 a, Vector3 b, float r, int sides, Color col, Mat mat, bool caps )
{
    const Vector3 axis = Vector3Normalize( Vector3Subtract( b, a ) );
    const Vector3 ref = std::abs( axis.y ) < 0.9f ? Vector3{ 0, 1, 0 } : Vector3{ 1, 0, 0 };
    const Vector3 u = Vector3Normalize( Vector3CrossProduct( axis, ref ) ), v = Vector3CrossProduct( axis, u );
    auto          out = [&]( int i )
    { return Vector3Add( Vector3Scale( u, std::cos( turnAt( i, sides ) ) ), Vector3Scale( v, std::sin( turnAt( i, sides ) ) ) ); };
    for ( int i = 0; i < sides; ++i )
    {
        const Vector3 n0 = out( i ), n1 = out( i + 1 );
        const Vector3 a0 = Vector3Add( a, Vector3Scale( n0, r ) ), a1 = Vector3Add( a, Vector3Scale( n1, r ) ),
                      b0 = Vector3Add( b, Vector3Scale( n0, r ) ), b1 = Vector3Add( b, Vector3Scale( n1, r ) );
        band( m, { a0, a1, b1, b0 }, { n0, n1, n1, n0 }, col, mat );
        if ( !caps ) continue;
        m.tri( a, a1, a0, col, mat );
        m.tri( b, b0, b1, col, mat );
    }
}

void ringOf( MeshBuilder &m, Vector3 centre, Vector3 u, Vector3 v, float radius, float thick, int n, int k, Color col,
             Mat mat )
{
    const Vector3 w = Vector3CrossProduct( u, v );
    auto          at = [&]( int i, int j, Vector3 &normal )
    {
        const float   a = turnAt( i, n ), b = turnAt( j, k );
        const Vector3 d = Vector3Add( Vector3Scale( u, std::cos( a ) ), Vector3Scale( v, std::sin( a ) ) );
        normal = Vector3Add( Vector3Scale( d, std::cos( b ) ), Vector3Scale( w, std::sin( b ) ) );
        return Vector3Add( centre, Vector3Add( Vector3Scale( d, radius ), Vector3Scale( normal, thick ) ) );
    };
    for ( int i = 0; i < n; ++i )
        for ( int j = 0; j < k; ++j )
        {
            Vector3       q[4];
            const Vector3 p[4] = { at( i, j, q[0] ), at( i + 1, j, q[1] ), at( i + 1, j + 1, q[2] ), at( i, j + 1, q[3] ) };
            band( m, p, q, col, mat );
        }
}

void sunshade( MeshBuilder &m, Vector3 base, float r, float h, int panels, Color col, Mat mat )
{
    constexpr int Steps = 4;   // along the rim of one panel
    for ( int i = 0; i < panels; ++i )
    {
        const size_t first = m.vertexCount();
        // The panel's rim: from rib to rib, lifted and drawn in a little between them.
        auto rim = [&]( int k, float out, float up )
        {
            const float   t = static_cast<float>( k ) / Steps, sag = 4.0f * t * ( 1.0f - t );
            const float   a = turnAt( i, panels ), b = turnAt( i + 1, panels );
            const Vector2 d = { lerpf( std::cos( a ), std::cos( b ), t ), lerpf( std::sin( a ), std::sin( b ), t ) };
            // A round rim: the chord bowed out again, short of the ribs' circle.
            const float len = std::max( 1e-4f, std::sqrt( d.x * d.x + d.y * d.y ) );
            const float reach = r * out * ( lerpf( len, 1.0f, 0.55f ) ) / len;
            return Vector3{ base.x + d.x * reach, base.y + h * up + 0.09f * h * sag * ( 1.0f - up ), base.z + d.y * reach };
        };
        const Vector3 tip{ base.x, base.y + h, base.z };
        for ( int k = 0; k < Steps; ++k )
        {
            const Vector3 a = rim( k, 1.0f, 0.0f ), b = rim( k + 1, 1.0f, 0.0f ), c = rim( k + 1, 0.58f, 0.62f ),
                          d = rim( k, 0.58f, 0.62f );
            m.quad( b, a, d, c, col, mat );
            m.tri( c, d, tip, col, mat );
        }
        m.smoothNormals( first, 50.0f );   // one panel is soft, the ribs between them stay
    }
}

void hoodShell( MeshBuilder &m, Vector3 centre, float hx, float ry, float rz, Color col, Mat mat )
{
    constexpr int   Along = 8, Across = 6;
    constexpr float From = 55.0f * DEG2RAD, To = 185.0f * DEG2RAD, Thick = 0.025f;
    auto            at = [&]( int i, int j, float in )
    {
        const float t = From + ( To - From ) * static_cast<float>( i ) / Along;
        const float u = -1.0f + 2.0f * static_cast<float>( j ) / Across;
        const float drop = 1.0f - 0.22f * u * u * u * u;   // the sides come down in a curve
        return Vector3{ centre.x + hx * u, centre.y + ( ry * drop - in ) * std::sin( t ), centre.z + ( rz - in ) * std::cos( t ) };
    };
    const size_t first = m.vertexCount();
    for ( int i = 0; i < Along; ++i )
        for ( int j = 0; j < Across; ++j )
        {
            m.quad( at( i, j, 0.0f ), at( i + 1, j, 0.0f ), at( i + 1, j + 1, 0.0f ), at( i, j + 1, 0.0f ), col, mat );
            m.quad( at( i, j, Thick ), at( i, j + 1, Thick ), at( i + 1, j + 1, Thick ), at( i + 1, j, Thick ), col, mat );
        }
    m.smoothNormals( first, 60.0f );
    // The frame round its edge.
    for ( int j = 0; j < Across; ++j )
        for ( int i : { 0, Along } ) roundRod( m, at( i, j, 0.0f ), at( i, j + 1, 0.0f ), Thick, 6, col, mat, false );
    for ( int i = 0; i < Along; ++i )
        for ( int j : { 0, Across } ) roundRod( m, at( i, j, 0.0f ), at( i + 1, j, 0.0f ), Thick, 6, col, mat, false );
}

}   // namespace sunstreak
