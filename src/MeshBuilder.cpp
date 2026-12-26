/**
 * @file MeshBuilder.cpp
 * @brief Triangle collection and upload.
 * @author Rene Weller
 */
#include "MeshBuilder.h"

#include "Upkeep.h"

#include "MathUtil.h"
#include "StartLog.h"
#include "Rng.h"

#include <rlgl.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <unordered_map>

namespace sunstreak
{

void MeshBuilder::Out::set( size_t i, Vector3 p, Vector3 n, Color col, float u, float v, float shade ) const
{
    m_pos[i * 3] = p.x;
    m_pos[i * 3 + 1] = p.y;
    m_pos[i * 3 + 2] = p.z;
    m_nrm[i * 3] = n.x;
    m_nrm[i * 3 + 1] = n.y;
    m_nrm[i * 3 + 2] = n.z;
    m_col[i * 4] = col.r;
    m_col[i * 4 + 1] = col.g;
    m_col[i * 4 + 2] = col.b;
    m_col[i * 4 + 3] = col.a;
    m_uv[i * 2] = u;
    m_uv[i * 2 + 1] = v;
    m_uv2[i * 2] = shade;
    m_uv2[i * 2 + 1] = 0.0f;
}

MeshBuilder::Out MeshBuilder::grow( size_t n )
{
    const size_t first = vertexCount(), all = first + n;
    m_pos.resize( all * 3 );
    m_nrm.resize( all * 3 );
    m_col.resize( all * 4 );
    m_uv.resize( all * 2 );
    m_uv2.resize( all * 2 );
    return Out{ m_pos.data() + first * 3, m_nrm.data() + first * 3, m_col.data() + first * 4, m_uv.data() + first * 2,
                m_uv2.data() + first * 2 };
}

void MeshBuilder::tri( Vector3 a, Vector3 b, Vector3 c, Color col, Mat mat )
{
    Vector3     n = Vector3CrossProduct( Vector3Subtract( b, a ), Vector3Subtract( c, a ) );
    const float len = Vector3Length( n );
    if ( len < 1e-9f ) return;
    n = Vector3Scale( n, 1.0f / len );
    const Out     o = grow( 3 );
    const Vector3 p[3] = { a, b, c };
    for ( size_t i = 0; i < 3; ++i ) o.set( i, p[i], n, col, mat.m_emissive, mat.m_gloss, m_shade );
}

void MeshBuilder::tri3( Vector3 a, Vector3 b, Vector3 c, Color ca, Color cb, Color cc, Mat mat )
{
    Vector3     n = Vector3CrossProduct( Vector3Subtract( b, a ), Vector3Subtract( c, a ) );
    const float len = Vector3Length( n );
    if ( len < 1e-9f ) return;
    n = Vector3Scale( n, 1.0f / len );
    const Vector3 p[3] = { a, b, c };
    const Color   k[3] = { ca, cb, cc };
    const Out o = grow( 3 );
    for ( size_t i = 0; i < 3; ++i ) o.set( i, p[i], n, k[i], mat.m_emissive, mat.m_gloss, m_shade );
}

void MeshBuilder::triN( Vector3 a, Vector3 b, Vector3 c, Vector3 na, Vector3 nb, Vector3 nc, Color col, Mat mat )
{
    const Vector3 face = Vector3CrossProduct( Vector3Subtract( b, a ), Vector3Subtract( c, a ) );
    if ( Vector3Length( face ) < 1e-9f ) return;
    const Vector3 p[3] = { a, b, c };
    Vector3       n[3] = { na, nb, nc };
    const Out o = grow( 3 );
    for ( size_t i = 0; i < 3; ++i )
    {
        n[i] = Vector3Normalize( n[i] );
        if ( Vector3DotProduct( n[i], face ) < 0.0f ) n[i] = Vector3Negate( n[i] );
        o.set( i, p[i], n[i], col, mat.m_emissive, mat.m_gloss, m_shade );
    }
}

void MeshBuilder::triSmooth( Vector3 a, Vector3 b, Vector3 c, Vector3 na, Vector3 nb, Vector3 nc, Color ca, Color cb, Color cc )
{
    const Vector3 face = Vector3CrossProduct( Vector3Subtract( b, a ), Vector3Subtract( c, a ) );
    if ( Vector3Length( face ) < 1e-9f ) return;
    const Vector3 p[3] = { a, b, c };
    Vector3       n[3] = { na, nb, nc };
    // The shader turns the normal of a face seen from behind: a normal lies on the side the winding faces.
    if ( Vector3DotProduct( Vector3Add( Vector3Add( na, nb ), nc ), face ) < 0.0f )
        for ( Vector3 &q : n ) q = Vector3Negate( q );
    const Color k[3] = { ca, cb, cc };
    const Out o = grow( 3 );
    for ( size_t i = 0; i < 3; ++i ) o.set( i, p[i], n[i], k[i], 0.0f, 0.0f, m_shade );
}

void MeshBuilder::leaves( size_t first )
{
    for ( size_t v = first; v < m_uv.size() / 2; ++v ) m_uv[v * 2] = LeafMat, m_uv[v * 2 + 1] = 0.0f;
}

void MeshBuilder::leavesByColour( bool warm )
{
    for ( size_t v = 0; v < m_uv.size() / 2; ++v )
    {
        const unsigned char *c = &m_col[v * 4];
        const bool           keyed = c[1] == 1 && c[0] == c[2] && c[0] > 1;
        const bool           green = c[1] > c[0] + 8 && c[1] > c[2];
        const bool           bright = warm && std::max( { c[0], c[1], c[2] } ) > 150;
        if ( m_uv[v * 2] <= 0.0f && ( keyed || green || bright ) ) m_uv[v * 2] = LeafMat;
    }
}

void MeshBuilder::fronded( const float ( &along )[3], const float ( &across )[3] )
{
    const size_t n = m_uv.size() / 2;
    if ( n < 3 ) return;
    for ( size_t k = 0; k < 3; ++k )
    {
        m_uv[( n - 3 + k ) * 2] = -0.08f - 0.37f * std::clamp( along[k], 0.0f, 1.0f );
        m_uv[( n - 3 + k ) * 2 + 1] = 0.09f * std::clamp( across[k], 0.0f, 1.0f );
    }
}

void MeshBuilder::likenTo( const MeshBuilder &near )
{
    // How high and how wide a mesh is, and the colour of what lies in its crown, by area: keyed leaves by their level.
    struct Measure
    {
        float m_top = 0.0f, m_reach = 0.0f;
        float m_rgb[3] = {}, m_area = 0.0f;
        float m_level = 0.0f, m_keyed = 0.0f;
    };
    auto keyed = []( const unsigned char *c ) { return c[1] == 1 && c[0] == c[2] && c[0] > 1; };
    auto measure = [&]( const MeshBuilder &m )
    {
        Measure out;
        for ( size_t v = 0; v + 2 < m.m_pos.size(); v += 3 )
        {
            out.m_top = std::max( out.m_top, m.m_pos[v + 1] );
            out.m_reach = std::max( { out.m_reach, std::abs( m.m_pos[v] ), std::abs( m.m_pos[v + 2] ) } );
        }
        for ( size_t t = 0; t + 8 < m.m_pos.size(); t += 9 )
        {
            const float *p = &m.m_pos[t];
            if ( std::max( { p[1], p[4], p[7] } ) < out.m_top * 0.45f ) continue;
            const Vector3 a = { p[0], p[1], p[2] }, b = { p[3], p[4], p[5] }, c = { p[6], p[7], p[8] };
            const float   area = Vector3Length( Vector3CrossProduct( Vector3Subtract( b, a ), Vector3Subtract( c, a ) ) );
            for ( size_t k = 0; k < 3; ++k )
            {
                const unsigned char *col = &m.m_col[( t / 3 + k ) * 4];
                if ( keyed( col ) )
                {
                    out.m_level += area * static_cast<float>( col[0] );
                    out.m_keyed += area;
                    continue;
                }
                for ( int i = 0; i < 3; ++i ) out.m_rgb[i] += area * static_cast<float>( col[i] );
                out.m_area += area;
            }
        }
        return out;
    };
    const Measure mine = measure( *this ), like = measure( near );
    if ( mine.m_top <= 0.0f || mine.m_reach <= 0.0f ) return;
    const float tall = std::clamp( like.m_top / mine.m_top, 0.75f, 1.3f );
    // (The close crown's sprigs reach a little beyond the body of it.)
    const float wide = std::clamp( 0.96f * like.m_reach / mine.m_reach, 0.75f, 1.3f );
    for ( size_t v = 0; v + 2 < m_pos.size(); v += 3 )
    {
        m_pos[v] *= wide;
        m_pos[v + 1] *= tall;
        m_pos[v + 2] *= wide;
        const Vector3 n = Vector3Normalize( { m_nrm[v] / wide, m_nrm[v + 1] / tall, m_nrm[v + 2] / wide } );
        m_nrm[v] = n.x, m_nrm[v + 1] = n.y, m_nrm[v + 2] = n.z;
    }
    for ( size_t v = 0; v * 3 + 2 < m_pos.size(); ++v )
    {
        if ( m_pos[v * 3 + 1] < like.m_top * 0.4f ) continue;
        unsigned char *col = &m_col[v * 4];
        if ( keyed( col ) )
        {
            if ( mine.m_keyed <= 0.0f || like.m_keyed <= 0.0f ) continue;
            const float gain = ( like.m_level / like.m_keyed ) / ( mine.m_level / mine.m_keyed );
            col[0] = col[2] = static_cast<unsigned char>( clampf( static_cast<float>( col[0] ) * gain, 2.0f, 250.0f ) );
            continue;
        }
        if ( mine.m_area <= 0.0f || like.m_area <= 0.0f ) continue;
        for ( int i = 0; i < 3; ++i )
        {
            const float gain = ( like.m_rgb[i] / like.m_area ) / std::max( 1.0f, mine.m_rgb[i] / mine.m_area );
            col[i] = static_cast<unsigned char>( clampf( static_cast<float>( col[i] ) * clampf( gain, 0.7f, 1.4f ), 2.0f, 255.0f ) );
        }
    }
}

void MeshBuilder::narrow( float k )
{
    for ( size_t v = 0; v + 2 < m_pos.size(); v += 3 )
    {
        m_pos[v] *= k;
        m_pos[v + 2] *= k;
        const Vector3 n = Vector3Normalize( { m_nrm[v] / k, m_nrm[v + 1], m_nrm[v + 2] / k } );
        m_nrm[v] = n.x, m_nrm[v + 1] = n.y, m_nrm[v + 2] = n.z;
    }
}

void MeshBuilder::scaleSince( size_t first, Vector3 pivot, float k, Vector3 shift )
{
    for ( size_t v = first; v < vertexCount(); ++v )
    {
        m_pos[v * 3] = pivot.x + ( m_pos[v * 3] - pivot.x ) * k + shift.x;
        m_pos[v * 3 + 1] = pivot.y + ( m_pos[v * 3 + 1] - pivot.y ) * k + shift.y;
        m_pos[v * 3 + 2] = pivot.z + ( m_pos[v * 3 + 2] - pivot.z ) * k + shift.z;
    }
}

void MeshBuilder::repaint( size_t first, const std::function<Color( Color )> &paint )
{
    for ( size_t v = first; v < vertexCount(); ++v )
    {
        unsigned char *c = &m_col[v * 4];
        const Color    k = paint( Color{ c[0], c[1], c[2], c[3] } );
        c[0] = k.r, c[1] = k.g, c[2] = k.b, c[3] = k.a;
    }
}

void MeshBuilder::smoothNormals( size_t first, float creaseDegrees )
{
    const size_t n = m_pos.size() / 3;
    if ( first >= n ) return;
    const float limit = std::cos( creaseDegrees * DEG2RAD ) - 1e-4f;
    // Each triangle's face normal and the angle at each of its corners.
    std::vector<Vector3> face( ( n - first ) / 3 );
    std::vector<float>   angle( n - first, 0.0f );
    auto                 at = [&]( size_t v ) { return Vector3{ m_pos[v * 3], m_pos[v * 3 + 1], m_pos[v * 3 + 2] }; };
    // Corners are found again by the cell of half a millimetre they lie in.
    auto key = [&]( size_t v )
    {
        uint64_t h = 0;
        for ( int k = 0; k < 3; ++k )
            h = h * 1000003ull + static_cast<uint64_t>( static_cast<int64_t>( std::llround( m_pos[v * 3 + k] * 2000.0f ) ) );
        return h;
    };
    std::unordered_map<uint64_t, int> head;
    std::vector<int>                  next( n - first, -1 );
    head.reserve( n - first );
    for ( size_t t = 0; t + first + 2 < n; t += 3 )
    {
        const Vector3 p[3] = { at( first + t ), at( first + t + 1 ), at( first + t + 2 ) };
        face[t / 3] = Vector3Normalize( Vector3CrossProduct( Vector3Subtract( p[1], p[0] ), Vector3Subtract( p[2], p[0] ) ) );
        for ( int i = 0; i < 3; ++i )
        {
            const Vector3 u = Vector3Normalize( Vector3Subtract( p[( i + 1 ) % 3], p[i] ) );
            const Vector3 w = Vector3Normalize( Vector3Subtract( p[( i + 2 ) % 3], p[i] ) );
            angle[t + i] = std::acos( std::clamp( Vector3DotProduct( u, w ), -1.0f, 1.0f ) );
            const auto slot = head.try_emplace( key( first + t + i ), -1 ).first;
            next[t + i] = slot->second;
            slot->second = static_cast<int>( t + i );
        }
    }
    for ( size_t v = 0; v + first < n; ++v )
    {
        const Vector3 own = face[v / 3];
        Vector3       sum = { 0, 0, 0 };
        for ( int u = head[key( first + v )]; u >= 0; u = next[static_cast<size_t>( u )] )
        {
            Vector3 f = face[static_cast<size_t>( u ) / 3];
            float   d = Vector3DotProduct( own, f );
            // A neighbour wound the other way round faces the other way: turned about before it counts.
            if ( d < 0.0f ) f = Vector3Negate( f ), d = -d;
            if ( d >= limit ) sum = Vector3Add( sum, Vector3Scale( f, angle[static_cast<size_t>( u )] ) );
        }
        if ( Vector3Length( sum ) < 1e-6f ) sum = own;
        sum = Vector3Normalize( sum );
        if ( Vector3DotProduct( sum, own ) < 0.0f ) sum = Vector3Negate( sum );
        m_nrm[( first + v ) * 3] = sum.x;
        m_nrm[( first + v ) * 3 + 1] = sum.y;
        m_nrm[( first + v ) * 3 + 2] = sum.z;
    }
}

void MeshBuilder::loft( const std::vector<std::vector<Vector3>> &rings, Color col, Mat mat, float crease, bool caps )
{
    if ( rings.size() < 2 || rings[0].size() < 3 ) return;
    const size_t first = vertexCount(), n = rings[0].size();
    for ( size_t r = 0; r + 1 < rings.size(); ++r )
        for ( size_t i = 0; i < n; ++i )
            quad( rings[r][i], rings[r][( i + 1 ) % n], rings[r + 1][( i + 1 ) % n], rings[r + 1][i], col, mat );
    if ( caps )
        for ( const std::vector<Vector3> *ring : { &rings.front(), &rings.back() } )
        {
            Vector3 mid = { 0, 0, 0 };
            for ( const Vector3 &p : *ring ) mid = Vector3Add( mid, p );
            mid = Vector3Scale( mid, 1.0f / static_cast<float>( n ) );
            for ( size_t i = 0; i < n; ++i ) tri( mid, ( *ring )[i], ( *ring )[( i + 1 ) % n], col, mat );
        }
    smoothNormals( first, crease );
}

void MeshBuilder::ball( Vector3 center, Vector3 radius, Color col, int subdivisions, Mat mat )
{
    const float          t = 1.6180339887f;
    static const int     f[20][3] = { { 0, 11, 5 }, { 0, 5, 1 },  { 0, 1, 7 },   { 0, 7, 10 }, { 0, 10, 11 },
                                      { 1, 5, 9 },  { 5, 11, 4 }, { 11, 10, 2 }, { 10, 7, 6 }, { 7, 1, 8 },
                                      { 3, 9, 4 },  { 3, 4, 2 },  { 3, 2, 6 },   { 3, 6, 8 },  { 3, 8, 9 },
                                      { 4, 9, 5 },  { 2, 4, 11 }, { 6, 2, 10 },  { 8, 6, 7 },  { 9, 8, 1 } };
    const Vector3        v[12] = { { -1, t, 0 },  { 1, t, 0 },  { -1, -t, 0 }, { 1, -t, 0 }, { 0, -1, t },  { 0, 1, t },
                                   { 0, -1, -t }, { 0, 1, -t }, { t, 0, -1 },  { t, 0, 1 },  { -t, 0, -1 }, { -t, 0, 1 } };
    // A corner on the unit ball, placed on the ellipsoid with its normal there.
    auto put = [&]( Vector3 d )
    {
        return Vector3{ center.x + d.x * radius.x, center.y + d.y * radius.y, center.z + d.z * radius.z };
    };
    auto nrm = [&]( Vector3 d )
    {
        return Vector3{ d.x / std::max( 1e-4f, radius.x ), d.y / std::max( 1e-4f, radius.y ), d.z / std::max( 1e-4f, radius.z ) };
    };
    auto divide = [&]( auto &&self, Vector3 a, Vector3 b, Vector3 c, int depth ) -> void
    {
        if ( depth <= 0 )
        {
            triN( put( a ), put( b ), put( c ), nrm( a ), nrm( b ), nrm( c ), col, mat );
            return;
        }
        const Vector3 ab = Vector3Normalize( Vector3Add( a, b ) ), bc = Vector3Normalize( Vector3Add( b, c ) ),
                      ca = Vector3Normalize( Vector3Add( c, a ) );
        self( self, a, ab, ca, depth - 1 );
        self( self, ab, b, bc, depth - 1 );
        self( self, ca, bc, c, depth - 1 );
        self( self, ab, bc, ca, depth - 1 );
    };
    for ( const auto &face : f )
        divide( divide, Vector3Normalize( v[face[0]] ), Vector3Normalize( v[face[1]] ), Vector3Normalize( v[face[2]] ),
                std::clamp( subdivisions, 0, 2 ) );
}

void MeshBuilder::roundBox( Vector3 center, Vector3 half, float bevel, Color col, Mat mat, int segments )
{
    const int   seg = std::clamp( segments, 1, 3 );
    const float r = std::max( 0.001f, std::min( { bevel, half.x, half.y, half.z } ) );
    const int   points = 4 * ( seg + 1 ), levels = 2 * ( seg + 1 );
    // The levels from the top down: each a rounded rectangle, its corners growing to the sides' and shrinking again.
    auto corner = [&]( int level, int i, Vector3 &n )
    {
        const bool  lower = level > seg;
        const int   j = lower ? levels - 1 - level : level;
        const float phi = PI * 0.5f * static_cast<float>( j ) / static_cast<float>( seg );
        const int   k = i / ( seg + 1 ), s = i % ( seg + 1 );
        const float th = PI * 0.5f * ( static_cast<float>( k ) + static_cast<float>( s ) / static_cast<float>( seg ) );
        const float cx = ( k == 0 || k == 3 ? 1.0f : -1.0f ) * ( half.x - r ), cz = ( k < 2 ? 1.0f : -1.0f ) * ( half.z - r );
        const float up = lower ? -1.0f : 1.0f;
        n = Vector3{ std::sin( phi ) * std::cos( th ), up * std::cos( phi ), std::sin( phi ) * std::sin( th ) };
        return Vector3{ center.x + cx + r * n.x, center.y + up * ( half.y - r ) + r * n.y, center.z + cz + r * n.z };
    };
    for ( int level = 0; level + 1 < levels; ++level )
        for ( int i = 0; i < points; ++i )
        {
            const int j = ( i + 1 ) % points;
            Vector3   na, nb, nc, nd;
            const Vector3 a = corner( level, i, na ), b = corner( level, j, nb ), c = corner( level + 1, j, nc ),
                          d = corner( level + 1, i, nd );
            triN( a, b, c, na, nb, nc, col, mat );
            triN( a, c, d, na, nc, nd, col, mat );
        }
    for ( int level : { 0, levels - 1 } )
    {
        Vector3       n;
        const Vector3 a = corner( level, 0, n ), b = corner( level, seg + 1, n ), c = corner( level, 2 * ( seg + 1 ), n ),
                      d = corner( level, 3 * ( seg + 1 ), n );
        triN( a, b, c, n, n, n, col, mat );
        triN( a, c, d, n, n, n, col, mat );
    }
}

void MeshBuilder::limb( Vector3 a, Vector3 b, float ra, float rb, int sides, Color col, Mat mat, int capRings )
{
    const float len = Vector3Length( Vector3Subtract( b, a ) );
    if ( len < 1e-6f || sides < 3 ) return;
    const Vector3 axis = Vector3Scale( Vector3Subtract( b, a ), 1.0f / len );
    const Vector3 ref = std::abs( axis.y ) < 0.9f ? Vector3{ 0, 1, 0 } : Vector3{ 1, 0, 0 };
    const Vector3 u = Vector3Normalize( Vector3CrossProduct( axis, ref ) ), v = Vector3CrossProduct( axis, u );
    auto          radial = [&]( int i )
    {
        const float t = Tau * static_cast<float>( i % sides ) / static_cast<float>( sides );
        return Vector3Add( Vector3Scale( u, std::cos( t ) ), Vector3Scale( v, std::sin( t ) ) );
    };
    // Rings from a's tip to b's: where each lies along the axis, its radius and the lean of its normal.
    struct Ring
    {
        float m_along, m_r, m_cos, m_sin;
    };
    std::vector<Ring> rings;
    const float       lean = std::clamp( ( ra - rb ) / len, -0.9f, 0.9f );
    for ( int j = capRings + 1; j >= 1 && capRings > 0; --j )
    {
        const float psi = PI * 0.5f * static_cast<float>( j ) / static_cast<float>( capRings + 1 );
        if ( j <= capRings || j == capRings + 1 )
            rings.push_back( { -ra * std::sin( psi ), ra * std::cos( psi ), std::cos( psi ), -std::sin( psi ) } );
    }
    const float c = std::sqrt( 1.0f - lean * lean );
    rings.push_back( { 0.0f, ra, c, lean } );
    rings.push_back( { len, rb, c, lean } );
    for ( int j = 1; j <= capRings + 1 && capRings > 0; ++j )
    {
        const float psi = PI * 0.5f * static_cast<float>( j ) / static_cast<float>( capRings + 1 );
        rings.push_back( { len + rb * std::sin( psi ), rb * std::cos( psi ), std::cos( psi ), std::sin( psi ) } );
    }
    auto point = [&]( const Ring &q, int i, Vector3 &n )
    {
        const Vector3 d = radial( i );
        n = Vector3Add( Vector3Scale( d, q.m_cos ), Vector3Scale( axis, q.m_sin ) );
        return Vector3Add( a, Vector3Add( Vector3Scale( axis, q.m_along ), Vector3Scale( d, q.m_r ) ) );
    };
    for ( size_t k = 0; k + 1 < rings.size(); ++k )
        for ( int i = 0; i < sides; ++i )
        {
            Vector3       n0, n1, n2, n3;
            const Vector3 p0 = point( rings[k], i, n0 ), p1 = point( rings[k], i + 1, n1 ),
                          p2 = point( rings[k + 1], i + 1, n2 ), p3 = point( rings[k + 1], i, n3 );
            triN( p0, p1, p2, n0, n1, n2, col, mat );
            triN( p0, p2, p3, n0, n2, n3, col, mat );
        }
    if ( capRings > 0 ) return;
    for ( int i = 0; i < sides; ++i )
    {
        tri( a, Vector3Add( a, Vector3Scale( radial( i + 1 ), ra ) ), Vector3Add( a, Vector3Scale( radial( i ), ra ) ), col, mat );
        tri( b, Vector3Add( b, Vector3Scale( radial( i ), rb ) ), Vector3Add( b, Vector3Scale( radial( i + 1 ), rb ) ), col, mat );
    }
}

void MeshBuilder::quadSecond( const Vector3 p[4], const Color col[4], const Mat mat[4], const Vector2 uv2[4] )
{
    for ( const int third : { 2, 3 } )
    {
        // One triangle at a time, so that a degenerate one (which adds nothing) cannot shift the corners.
        const int    k[3] = { 0, third - 1, third };
        const size_t first = vertexCount();
        tri3( p[k[0]], p[k[1]], p[k[2]], col[k[0]], col[k[1]], col[k[2]], mat[0] );
        for ( size_t v = first; v < vertexCount(); ++v )
        {
            const int c = k[v - first];
            m_uv[v * 2] = mat[c].m_emissive;
            m_uv[v * 2 + 1] = mat[c].m_gloss;
            m_uv2[v * 2] = uv2[c].x;
            m_uv2[v * 2 + 1] = uv2[c].y;
        }
    }
}

void MeshBuilder::quadV( const Vector3 p[4], const Color col[4], const Mat mat[4] )
{
    static const int order[2][3] = { { 0, 1, 2 }, { 0, 2, 3 } };
    for ( const auto &t : order )
    {
        Vector3     n = Vector3CrossProduct( Vector3Subtract( p[t[1]], p[t[0]] ), Vector3Subtract( p[t[2]], p[t[0]] ) );
        const float len = Vector3Length( n );
        if ( len < 1e-9f ) continue;
        n = Vector3Scale( n, 1.0f / len );
        for ( int k : t )
        {
            m_pos.insert( m_pos.end(), { p[k].x, p[k].y, p[k].z } );
            m_nrm.insert( m_nrm.end(), { n.x, n.y, n.z } );
            m_col.insert( m_col.end(), { col[k].r, col[k].g, col[k].b, col[k].a } );
            m_uv.insert( m_uv.end(), { mat[k].m_emissive, mat[k].m_gloss } );
            m_uv2.insert( m_uv2.end(), { m_shade, 0.0f } );
        }
    }
}

void MeshBuilder::quad( Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color col, Mat mat )
{
    tri( a, b, c, col, mat );
    tri( a, c, d, col, mat );
}

void MeshBuilder::pane( Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color col, bool lit, int room, float u0, float u1 )
{
    const float base = ( lit ? 0.85f : 0.004f ), k = 1.0f + 2.0f * static_cast<float>( room & 63 );
    const Mat   low0{ base - 0.004f, -( k + u0 ) }, low1{ base - 0.004f, -( k + u1 ) };
    const Mat   high1{ base + 0.004f, -( k + u1 ) }, high0{ base + 0.004f, -( k + u0 ) };
    const Vector3 p[4] = { a, b, c, d };
    const Color   cols[4] = { col, col, col, col };
    const Mat     mats[4] = { low0, low1, high1, high0 };
    quadV( p, cols, mats );
}

void MeshBuilder::box( Vector3 center, Vector3 half, Color col, Mat mat )
{
    taperedBox( Vector3{ center.x, center.y - half.y, center.z }, Vector2{ half.x, half.z },
                Vector3{ center.x, center.y + half.y, center.z }, Vector2{ half.x, half.z }, col, mat, true );
}

void MeshBuilder::taperedBox( Vector3 bottom, Vector2 halfBottom, Vector3 top, Vector2 halfTop, Color col, Mat mat,
                              bool caps )
{
    const Vector3 b[4] = { { bottom.x - halfBottom.x, bottom.y, bottom.z - halfBottom.y },
                           { bottom.x + halfBottom.x, bottom.y, bottom.z - halfBottom.y },
                           { bottom.x + halfBottom.x, bottom.y, bottom.z + halfBottom.y },
                           { bottom.x - halfBottom.x, bottom.y, bottom.z + halfBottom.y } };
    const Vector3 t[4] = { { top.x - halfTop.x, top.y, top.z - halfTop.y },
                           { top.x + halfTop.x, top.y, top.z - halfTop.y },
                           { top.x + halfTop.x, top.y, top.z + halfTop.y },
                           { top.x - halfTop.x, top.y, top.z + halfTop.y } };
    for ( int i = 0; i < 4; ++i )
    {
        const int j = ( i + 1 ) % 4;
        quad( b[i], b[j], t[j], t[i], col, mat );
    }
    if ( caps )
    {
        quad( t[0], t[1], t[2], t[3], col, mat );
        quad( b[3], b[2], b[1], b[0], col, mat );
    }
}

void MeshBuilder::cylinder( Vector3 base, float radiusBot, float radiusTop, float height, int sides, Color col, Mat mat,
                            float phase )
{
    const Vector3 apex = { base.x, base.y + height, base.z };
    for ( int i = 0; i < sides; ++i )
    {
        const float   a0 = phase + Tau * static_cast<float>( i ) / static_cast<float>( sides );
        const float   a1 = phase + Tau * static_cast<float>( i + 1 ) / static_cast<float>( sides );
        const Vector3 b0 = { base.x + std::cos( a0 ) * radiusBot, base.y, base.z + std::sin( a0 ) * radiusBot };
        const Vector3 b1 = { base.x + std::cos( a1 ) * radiusBot, base.y, base.z + std::sin( a1 ) * radiusBot };
        if ( radiusTop <= 0.0f )
        {
            tri( b0, b1, apex, col, mat );
        }
        else
        {
            const Vector3 t0 = { base.x + std::cos( a0 ) * radiusTop, apex.y, base.z + std::sin( a0 ) * radiusTop };
            const Vector3 t1 = { base.x + std::cos( a1 ) * radiusTop, apex.y, base.z + std::sin( a1 ) * radiusTop };
            quad( b0, b1, t1, t0, col, mat );
            tri( apex, t0, t1, col, mat );
        }
    }
}

void MeshBuilder::tube( Vector3 a, Vector3 b, float radius, int sides, Color col, Mat mat, bool caps )
{
    const Vector3 axis = Vector3Normalize( Vector3Subtract( b, a ) );
    const Vector3 ref = std::abs( axis.y ) < 0.9f ? Vector3{ 0, 1, 0 } : Vector3{ 1, 0, 0 };
    const Vector3 u = Vector3Normalize( Vector3CrossProduct( axis, ref ) );
    const Vector3 v = Vector3CrossProduct( axis, u );
    auto          ring = [&]( Vector3 c, float ang )
    {
        return Vector3Add(
            c, Vector3Add( Vector3Scale( u, std::cos( ang ) * radius ), Vector3Scale( v, std::sin( ang ) * radius ) ) );
    };
    for ( int i = 0; i < sides; ++i )
    {
        const float a0 = Tau * static_cast<float>( i ) / static_cast<float>( sides );
        const float a1 = Tau * static_cast<float>( i + 1 ) / static_cast<float>( sides );
        quad( ring( a, a0 ), ring( a, a1 ), ring( b, a1 ), ring( b, a0 ), col, mat );
        if ( caps )
        {
            tri( a, ring( a, a1 ), ring( a, a0 ), col, mat );
            tri( b, ring( b, a0 ), ring( b, a1 ), col, mat );
        }
    }
}

void MeshBuilder::blob( Vector3 center, Vector3 radius, Color col, unsigned seed, float lumpy, Mat mat )
{
    const float      t = 1.6180339887f;
    Vector3          v[12] = { { -1, t, 0 },  { 1, t, 0 },  { -1, -t, 0 }, { 1, -t, 0 }, { 0, -1, t },  { 0, 1, t },
                               { 0, -1, -t }, { 0, 1, -t }, { t, 0, -1 },  { t, 0, 1 },  { -t, 0, -1 }, { -t, 0, 1 } };
    static const int f[20][3] = { { 0, 11, 5 }, { 0, 5, 1 },  { 0, 1, 7 },   { 0, 7, 10 }, { 0, 10, 11 },
                                  { 1, 5, 9 },  { 5, 11, 4 }, { 11, 10, 2 }, { 10, 7, 6 }, { 7, 1, 8 },
                                  { 3, 9, 4 },  { 3, 4, 2 },  { 3, 2, 6 },   { 3, 6, 8 },  { 3, 8, 9 },
                                  { 4, 9, 5 },  { 2, 4, 11 }, { 6, 2, 10 },  { 8, 6, 7 },  { 9, 8, 1 } };
    for ( int i = 0; i < 12; ++i )
    {
        const Vector3 n = Vector3Normalize( v[i] );
        const float   k = 1.0f + lumpy * ( hashFloat( seed, static_cast<uint64_t>( i ) ) - 0.5f );
        v[i] = Vector3{ center.x + n.x * radius.x * k, center.y + n.y * radius.y * k, center.z + n.z * radius.z * k };
    }
    for ( const auto &face : f )
    {
        // Small shade variations per face keep the facets readable.
        const float shade = 0.92f + 0.16f * hashFloat( seed + 77, static_cast<uint64_t>( &face - f ) );
        // A key colour keeps its marker channel at 1 and only changes its level.
        Color c = scaleColor( col, shade );
        if ( col.r == 1 || col.g == 1 || col.b == 1 )
        {
            c.r = col.r == 1 ? 1 : std::max<unsigned char>( 2, c.r );
            c.g = col.g == 1 ? 1 : std::max<unsigned char>( 2, c.g );
            c.b = col.b == 1 ? 1 : std::max<unsigned char>( 2, c.b );
        }
        tri( v[face[0]], v[face[1]], v[face[2]], c, mat );
    }
}

namespace
{

/**
 * @brief What a vertex's sway becomes when its model is scaled: a sway or a bob grows with it, a walker's limb
 *        (MeshBuilder::tagLimb) keeps its code and moves its pivot, a wheel's code (tagWheels, set at the final size) stays.
 * @param[in] sway   the second value of the second texture coordinate
 * @param[in] scale  the model's scale
 * @return the value for the scaled model
 */
float scaledSway( float sway, float scale )
{
    if ( scale == 1.0f || sway <= -99.0f ) return sway;
    if ( sway > -50.0f ) return sway * scale;
    const float v = -sway - 52.0f, limb = std::floor( v / 7.0f + 0.001f );
    return -( 52.0f + 7.0f * limb + clampf( ( v - 7.0f * limb ) * scale, 0.0f, 4.8f ) );
}

}   // namespace

void MeshBuilder::append( const MeshBuilder &src, Vector3 pos, float yaw, float scale, float bright, const Color *keys,
                          const SeasonLook *season, float pick )
{
    static const Color autumn[4] = {
        { 214, 120, 40, 255 }, { 190, 62, 40, 255 }, { 226, 182, 60, 255 }, { 150, 100, 52, 255 }
    };
    const Color   turned = autumn[static_cast<int>( pick * 4.0f ) & 3];
    const Color   blossom = pick < 0.1f ? Color{ 246, 240, 236, 255 } : Color{ 246, 186, 208, 255 };
    const Vector3 fwd = headingForward( yaw );
    const Vector3 left = Vector3Negate( headingRight( yaw ) );
    const size_t  n = src.m_pos.size() / 3;
    if ( !m_nearOnly )
        for ( const auto &r : src.m_stood ) m_stood.emplace_back( vertexCount() + r.first, vertexCount() + r.second );
    if ( src.m_afar && !m_nearOnly )
    {   // The lighter figures go where the others went.
        MeshBuilder &afar = ownAfar();
        afar.m_shade = m_shade;
        afar.append( *src.m_afar, pos, yaw, scale, bright, keys, season, pick );
    }
    const int rooms = static_cast<int>( std::fmod( std::abs( pos.x * 7.3f + pos.z * 3.1f ), 64.0f ) );
    // All five grow once and are written through plain pointers: this loop is most of what a chunk's bake does.
    const Out    o = grow( n );
    const Source in( src );
    const float  shade = m_shade;
    // In high summer nothing turns and no snow lies: not one vertex has to be asked.
    if ( season && season->m_autumn <= 0.0f && season->m_spring <= 0.0f && season->m_bare <= 0.0f && season->m_winter <= 0.0f )
        season = nullptr;
    for ( size_t i = 0; i < n; ++i )
    {
        const float x = in.m_pos[i * 3], y = in.m_pos[i * 3 + 1], z = in.m_pos[i * 3 + 2];
        o.m_pos[i * 3] = pos.x + ( left.x * x + fwd.x * z ) * scale;
        o.m_pos[i * 3 + 1] = pos.y + y * scale;
        o.m_pos[i * 3 + 2] = pos.z + ( left.z * x + fwd.z * z ) * scale;
        const float nx = in.m_nrm[i * 3], ny = in.m_nrm[i * 3 + 1], nz = in.m_nrm[i * 3 + 2];
        o.m_nrm[i * 3] = left.x * nx + fwd.x * nz;
        o.m_nrm[i * 3 + 1] = ny;
        o.m_nrm[i * 3 + 2] = left.z * nx + fwd.z * nz;
        const unsigned char *s = &in.m_col[i * 4];
        float rgb[3] = { static_cast<float>( s[0] ), static_cast<float>( s[1] ), static_cast<float>( s[2] ) };
        if ( keys )
        {
            // Key colours: one channel at 1, the other two equal; their level is the shade.
            int which = -1;
            if ( s[1] == 1 && s[0] == s[2] && s[0] > 1 )
                which = 0;
            else if ( s[0] == 1 && s[1] == s[2] && s[1] > 1 )
                which = 1;
            else if ( s[2] == 1 && s[0] == s[1] && s[0] > 1 )
                which = 2;
            if ( which >= 0 )
            {
                const float k = static_cast<float>( which == 1 ? s[1] : s[0] ) / 250.0f;
                rgb[0] = keys[which].r * k;
                rgb[1] = keys[which].g * k;
                rgb[2] = keys[which].b * k;
            }
        }
        if ( season )
        {
            // Leaves (green, but not the dark green of conifers) turn, fall or blossom; snow lies on whatever faces up.
            auto toward = [&]( Color c, float k )
            {
                rgb[0] += ( c.r - rgb[0] ) * k;
                rgb[1] += ( c.g - rgb[1] ) * k;
                rgb[2] += ( c.b - rgb[2] ) * k;
            };
            const bool leafy = rgb[1] > rgb[0] * 1.08f && rgb[1] > rgb[2] * 1.05f &&
                               ( src.m_foliage || !( rgb[1] < 112.0f && rgb[0] < 72.0f ) );
            if ( leafy )
            {
                if ( season->m_autumn > 0.0f ) toward( turned, 0.85f * season->m_autumn );
                if ( season->m_spring > 0.0f )
                    toward( pick < 0.3f ? blossom : Color{ 120, 200, 90, 255 },
                            ( pick < 0.3f ? 0.85f : 0.35f ) * season->m_spring );
                if ( season->m_bare > 0.0f ) toward( Color{ 112, 100, 88, 255 }, 0.65f * season->m_bare );
            }
            if ( season->m_winter > 0.0f && src.m_crown && src.m_uv[i * 2] < 0.5f )
            {   // A crown holds snow on all that looks up at all: white on top, blue where it turns away, none under it.
                // (A crown's faces are seen from both sides, so a normal may point inward: out is away from its axis.)
                const float away = src.m_nrm[i * 3] * x + src.m_nrm[i * 3 + 2] * z;
                const float up = away < -1e-4f ? -ny : away > 1e-4f ? ny : std::abs( ny );
                const Color lies = lerpColor( Color{ 188, 208, 236, 255 }, Color{ 242, 246, 252, 255 }, smoothstepf( 0.35f, 0.9f, up ) );
                toward( lies, 0.94f * season->m_winter * smoothstepf( 0.02f, 0.55f, up ) );
            }
            else if ( season->m_winter > 0.0f )
                toward( Color{ 236, 240, 248, 255 }, 0.9f * season->m_winter * smoothstepf( 0.45f, 0.85f, ny ) );
        }
        for ( int k = 0; k < 3; ++k )
            o.m_col[i * 4 + k] = static_cast<unsigned char>( clampf( rgb[k] * bright, 0.0f, 255.0f ) );
        o.m_col[i * 4 + 3] = s[3];
        float gloss = in.m_uv[i * 2 + 1];
        if ( gloss < -0.5f )
        {   // A window pane (pane()): each copy of a model has other rooms behind it.
            const float code = -gloss - 1.0f, room = std::floor( code * 0.5f + 0.001f );
            gloss = -( 1.0f + 2.0f * static_cast<float>( ( static_cast<int>( room ) + rooms ) & 63 ) +
                       ( code - 2.0f * room ) );
        }
        o.m_uv[i * 2] = in.m_uv[i * 2];
        o.m_uv[i * 2 + 1] = gloss;
        o.m_uv2[i * 2] = in.m_uv2[i * 2] * shade;
        o.m_uv2[i * 2 + 1] = scaledSway( in.m_uv2[i * 2 + 1], scale );
    }
}

void MeshBuilder::appendPosed( const MeshBuilder &src, const std::function<Vector3( Vector3, int, float )> &move,
                               Vector3 pos, float yaw, float scale )
{
    const Vector3 fwd = headingForward( yaw );
    const Vector3 left = Vector3Negate( headingRight( yaw ) );
    const size_t  n = src.m_pos.size() / 3;
    for ( size_t t = 0; t + 2 < n; t += 3 )
    {
        Vector3 w[3];
        for ( size_t k = 0; k < 3; ++k )
        {
            const size_t i = t + k;
            int          limb = -1;
            float        pivot = 0.0f;
            const float  code = src.m_uv2[i * 2 + 1];
            if ( code <= -52.0f && code > -99.0f )
            {
                const float v = -code - 52.0f;
                limb = static_cast<int>( std::floor( v / 7.0f + 0.001f ) );
                pivot = ( v - 7.0f * static_cast<float>( limb ) ) / 3.0f;
            }
            const Vector3 q = move( Vector3{ src.m_pos[i * 3], src.m_pos[i * 3 + 1], src.m_pos[i * 3 + 2] }, limb, pivot );
            w[k] = Vector3{ pos.x + ( left.x * q.x + fwd.x * q.z ) * scale, pos.y + q.y * scale,
                            pos.z + ( left.z * q.x + fwd.z * q.z ) * scale };
        }
        Vector3     nrm = Vector3CrossProduct( Vector3Subtract( w[1], w[0] ), Vector3Subtract( w[2], w[0] ) );
        const float len = Vector3Length( nrm );
        if ( len < 1e-9f ) continue;
        nrm = Vector3Scale( nrm, 1.0f / len );
        // Each corner's normal turns as its triangle does: its parts along the old edge, face and side are taken over
        // to the new ones.
        const float *q = &src.m_pos[t * 3];
        const Vector3 o0 = { q[0], q[1], q[2] }, o1 = { q[3], q[4], q[5] }, o2 = { q[6], q[7], q[8] };
        const Vector3 oldEdge = Vector3Normalize( Vector3Subtract( o1, o0 ) );
        const Vector3 oldFace = Vector3Normalize( Vector3CrossProduct( Vector3Subtract( o1, o0 ), Vector3Subtract( o2, o0 ) ) );
        const Vector3 oldSide = Vector3CrossProduct( oldFace, oldEdge );
        const Vector3 newEdge = Vector3Normalize( Vector3Subtract( w[1], w[0] ) );
        const Vector3 newSide = Vector3CrossProduct( nrm, newEdge );
        for ( size_t k = 0; k < 3; ++k )
        {
            const size_t  i = t + k;
            const Vector3 was = { src.m_nrm[i * 3], src.m_nrm[i * 3 + 1], src.m_nrm[i * 3 + 2] };
            const Vector3 now =
                Vector3Add( Vector3Add( Vector3Scale( newEdge, Vector3DotProduct( was, oldEdge ) ),
                                        Vector3Scale( nrm, Vector3DotProduct( was, oldFace ) ) ),
                            Vector3Scale( newSide, Vector3DotProduct( was, oldSide ) ) );
            m_pos.insert( m_pos.end(), { w[k].x, w[k].y, w[k].z } );
            m_nrm.insert( m_nrm.end(), { now.x, now.y, now.z } );
            m_col.insert( m_col.end(), src.m_col.begin() + static_cast<long>( i * 4 ),
                          src.m_col.begin() + static_cast<long>( i * 4 + 4 ) );
            m_uv.insert( m_uv.end(), { src.m_uv[i * 2], src.m_uv[i * 2 + 1] } );
            m_uv2.insert( m_uv2.end(), { src.m_uv2[i * 2] * m_shade, 0.0f } );
        }
    }
}

bool MeshBuilder::bounds( Vector3 &lo, Vector3 &hi ) const
{
    if ( m_pos.empty() ) return false;
    lo = hi = Vector3{ m_pos[0], m_pos[1], m_pos[2] };
    for ( size_t i = 3; i + 2 < m_pos.size(); i += 3 )
    {
        lo = Vector3{ std::min( lo.x, m_pos[i] ), std::min( lo.y, m_pos[i + 1] ), std::min( lo.z, m_pos[i + 2] ) };
        hi = Vector3{ std::max( hi.x, m_pos[i] ), std::max( hi.y, m_pos[i + 1] ), std::max( hi.z, m_pos[i + 2] ) };
    }
    return true;
}

void MeshBuilder::appendBasis( const MeshBuilder &src, Vector3 left, Vector3 up, Vector3 forward, Vector3 pos )
{
    const size_t n = src.m_pos.size() / 3;
    // Normals go through the basis's cofactors (right under stretching too). A mirroring basis would turn every
    // triangle's winding against them, so two corners change places then.
    const Vector3 cx = Vector3CrossProduct( up, forward ), cy = Vector3CrossProduct( forward, left ),
                  cz = Vector3CrossProduct( left, up );
    const float   sign = Vector3DotProduct( left, cx ) < 0.0f ? -1.0f : 1.0f;
    const Out    o = grow( n );
    const Source in( src );
    for ( size_t at = 0; at < n; ++at )
    {
        const size_t i = sign > 0.0f || at % 3 == 0 ? at : at % 3 == 1 ? at + 1 : at - 1;
        const float  x = in.m_pos[i * 3], y = in.m_pos[i * 3 + 1], z = in.m_pos[i * 3 + 2];
        o.m_pos[at * 3] = pos.x + left.x * x + up.x * y + forward.x * z;
        o.m_pos[at * 3 + 1] = pos.y + left.y * x + up.y * y + forward.y * z;
        o.m_pos[at * 3 + 2] = pos.z + left.z * x + up.z * y + forward.z * z;
        const float nx = in.m_nrm[i * 3], ny = in.m_nrm[i * 3 + 1], nz = in.m_nrm[i * 3 + 2];
        const Vector3 turned = Vector3Normalize(
            Vector3Scale( Vector3{ cx.x * nx + cy.x * ny + cz.x * nz, cx.y * nx + cy.y * ny + cz.y * nz,
                                   cx.z * nx + cy.z * ny + cz.z * nz }, sign ) );
        o.m_nrm[at * 3] = turned.x;
        o.m_nrm[at * 3 + 1] = turned.y;
        o.m_nrm[at * 3 + 2] = turned.z;
        std::memcpy( o.m_col + at * 4, in.m_col + i * 4, 4 );
        o.m_uv[at * 2] = in.m_uv[i * 2];
        o.m_uv[at * 2 + 1] = in.m_uv[i * 2 + 1];
        o.m_uv2[at * 2] = in.m_uv2[i * 2] * m_shade;
        o.m_uv2[at * 2 + 1] = in.m_uv2[i * 2 + 1];
    }
}

Mesh MeshBuilder::upload() const
{
    // No copy on the processor's side (raylib's UploadMesh() would want one): hundreds of megabytes with every paint of
    // everything that drives. UnloadMesh() takes empty pointers.
    if ( m_weld && m_weld->m_of == vertexCount() ) return make( true, m_weld.get() );
    const Weld share = welded();
    return make( true, &share );
}

void MeshBuilder::clear()
{
    m_pos.clear();
    m_nrm.clear();
    m_col.clear();
    m_uv.clear();
    m_uv2.clear();
    m_stood.clear();
    m_afar.reset();
    m_weld.reset();
}

namespace
{

/** @brief Where each of the vertex buffers goes: raylib's attribute places, as UploadMesh uses them. */
struct StreamLayout
{
    int  m_place;        ///< the attribute's place in the shader
    int  m_components;   ///< values per vertex
    int  m_type;         ///< RL_FLOAT, RL_UNSIGNED_BYTE or SignedByte
    bool m_normalized;   ///< bytes read as 0..1 (signed ones as -1..1)
};

/** @brief GL_BYTE, which rlgl passes on to OpenGL but does not name. */
constexpr int SignedByte = 0x1400;

/**
 * @brief The stream of the normals: kept as floats here, sent as three signed bytes and one of padding. A third of the
 *        floats' size, and half a degree off at most, which no eye sees (the shader makes them unit length again).
 */
constexpr size_t NormalStream = 2;

/** @brief The five buffers in the order of MeshBuilder::fill(). */
constexpr StreamLayout Layout[MeshBuilder::Streams - 1] = {
    { RL_DEFAULT_SHADER_ATTRIB_LOCATION_POSITION, 3, RL_FLOAT, false },
    { RL_DEFAULT_SHADER_ATTRIB_LOCATION_TEXCOORD, 2, RL_FLOAT, false },
    { RL_DEFAULT_SHADER_ATTRIB_LOCATION_NORMAL, 3, SignedByte, true },
    { RL_DEFAULT_SHADER_ATTRIB_LOCATION_COLOR, 4, RL_UNSIGNED_BYTE, true },
    { RL_DEFAULT_SHADER_ATTRIB_LOCATION_TEXCOORD2, 2, RL_FLOAT, false },
};

constexpr int VertexBufferSlots = 9;   ///< at least raylib's MAX_MESH_VERTEX_BUFFERS: UnloadMesh walks that many
constexpr size_t IndexStream = 5;      ///< the index list, behind the vertex buffers
constexpr int    IndexPlace = 6;       ///< raylib's place for it

/**
 * @brief The bytes of one vertex in one of the vertex buffers.
 * @param[in] stream  which, below IndexStream
 * @return the bytes (a normal goes up as four)
 */
size_t bytesAVertex( size_t stream )
{
    return stream == NormalStream ? 4
                                  : static_cast<size_t>( Layout[stream].m_components ) *
                                        ( Layout[stream].m_type == RL_FLOAT ? sizeof( float ) : 1 );
}

/**
 * @brief A normal as it goes to the card.
 * @param[in]  n    three floats
 * @param[out] out  three signed bytes and one of padding
 */
void packNormal( const float *n, signed char out[4] )
{
    for ( int c = 0; c < 3; ++c ) out[c] = static_cast<signed char>( std::lround( std::clamp( n[c], -1.0f, 1.0f ) * 127.0f ) );
    out[3] = 0;
}

}   // namespace

MeshBuilder::Weld MeshBuilder::welded() const
{
    Weld         out;
    const size_t n = vertexCount();
    out.m_of = n;
    if ( n < 6 ) return out;
    // A vertex as the card gets it, nine words: place, material, normal, colour, shade and sway.
    using Key = std::array<uint32_t, 9>;
    std::vector<Key> keys;
    keys.reserve( std::min<size_t>( n, 65535 ) );
    size_t slots = 64;
    while ( slots < std::min<size_t>( n, 65535 ) * 2 ) slots *= 2;
    std::vector<uint32_t> table( slots, 0 );   // 1 + the vertex's index
    out.m_index.resize( n );
    for ( size_t v = 0; v < n; ++v )
    {
        Key key;
        std::memcpy( &key[0], &m_pos[v * 3], 12 );
        std::memcpy( &key[3], &m_uv[v * 2], 8 );
        signed char nrm[4];
        packNormal( &m_nrm[v * 3], nrm );
        std::memcpy( &key[5], nrm, 4 );
        std::memcpy( &key[6], &m_col[v * 4], 4 );
        std::memcpy( &key[7], &m_uv2[v * 2], 8 );
        uint64_t h = 1469598103934665603ull;
        for ( uint32_t w : key ) h = ( h ^ w ) * 1099511628211ull;
        size_t at = static_cast<size_t>( h ^ ( h >> 29 ) ) & ( slots - 1 );
        while ( table[at] != 0 && keys[table[at] - 1] != key ) at = ( at + 1 ) & ( slots - 1 );
        if ( table[at] == 0 )
        {
            if ( keys.size() >= 65535 ) return Weld{ {}, {}, n };
            keys.push_back( key );
            out.m_from.push_back( static_cast<uint32_t>( v ) );
            table[at] = static_cast<uint32_t>( keys.size() );
        }
        out.m_index[v] = static_cast<uint16_t>( table[at] - 1 );
    }
    // (36 bytes a vertex against 2 an index: with hardly anything alike it is hardly worth it.)
    if ( keys.size() * 36 + n * 2 >= n * 34 ) return Weld{ {}, {}, n };
    return out;
}

void MeshBuilder::weld()
{
    if ( !m_weld || m_weld->m_of != vertexCount() ) m_weld = std::make_shared<const Weld>( welded() );
}

size_t MeshBuilder::streamBytes( size_t stream ) const
{
    const bool shared = m_weld && m_weld->m_of == vertexCount() && !m_weld->m_from.empty();
    if ( stream == IndexStream ) return shared ? m_weld->m_index.size() * sizeof( uint16_t ) : 0;
    return ( shared ? m_weld->m_from.size() : vertexCount() ) * bytesAVertex( stream );
}

Mesh MeshBuilder::make( bool filled, const Weld *share ) const
{
    Mesh         mesh = { 0 };
    const size_t n = vertexCount();
    if ( n == 0 ) return mesh;
    if ( share && share->m_from.empty() ) share = nullptr;
    const size_t up = share ? share->m_from.size() : n;
    mesh.vertexCount = static_cast<int>( up );
    mesh.triangleCount = static_cast<int>( n / 3 );
    mesh.vboId = static_cast<unsigned *>( MemAlloc( VertexBufferSlots * sizeof( unsigned ) ) );
    mesh.vaoId = rlLoadVertexArray();
    rlEnableVertexArray( mesh.vaoId );
    for ( size_t k = 0; k < IndexStream; ++k )
    {
        const StreamLayout &l = Layout[k];
        const size_t        bytes = up * bytesAVertex( k );
        const void         *data = filled ? streamData( k, 0, bytes, share ) : nullptr;
        mesh.vboId[l.m_place] = rlLoadVertexBuffer( data, static_cast<int>( bytes ), false );
        rlSetVertexAttribute( static_cast<unsigned>( l.m_place ), l.m_components, l.m_type, l.m_normalized,
                              k == NormalStream ? 4 : 0, 0 );
        rlEnableVertexAttribute( static_cast<unsigned>( l.m_place ) );
        g_uploadedBytes += static_cast<long long>( bytes );
    }
    if ( share )
    {
        const size_t bytes = n * sizeof( uint16_t );
        mesh.vboId[IndexPlace] =
            rlLoadVertexBufferElement( filled ? share->m_index.data() : nullptr, static_cast<int>( bytes ), false );
        // raylib draws through the list when the mesh has one here; what is in it is never read again.
        mesh.indices = static_cast<unsigned short *>( MemAlloc( sizeof( unsigned short ) ) );
        g_uploadedBytes += static_cast<long long>( bytes );
    }
    rlDisableVertexArray();
    rlDisableVertexBuffer();
    rlDisableVertexBufferElement();
    return mesh;
}

const void *MeshBuilder::streamData( size_t stream, size_t offset, size_t bytes, const Weld *share ) const
{
    if ( share && share->m_from.empty() ) share = nullptr;
    if ( stream == IndexStream ) return reinterpret_cast<const char *>( share->m_index.data() ) + offset;
    const void *data[IndexStream] = { m_pos.data(), m_uv.data(), nullptr, m_col.data(), m_uv2.data() };
    if ( !share && stream != NormalStream ) return static_cast<const char *>( data[stream] ) + offset;
    // Gathered and packed slice by slice (a slice may begin or end inside a vertex).
    static std::vector<unsigned char> packed;   // (uploads are the main thread's alone)
    packed.resize( bytes );
    const size_t size = bytesAVertex( stream );
    for ( size_t done = 0; done < bytes; )
    {
        const size_t at = offset + done, up = at / size, from = at % size;
        const size_t v = share ? share->m_from[up] : up, take = std::min( size - from, bytes - done );
        signed char          nrm[4];
        const unsigned char *src;
        if ( stream == NormalStream )
        {
            packNormal( &m_nrm[v * 3], nrm );
            src = reinterpret_cast<const unsigned char *>( nrm );
        }
        else
            src = static_cast<const unsigned char *>( data[stream] ) + v * size;
        std::memcpy( packed.data() + done, src + from, take );
        done += take;
    }
    return packed.data();
}

void MeshBuilder::fill( const Mesh &mesh, size_t stream, size_t offset, size_t bytes ) const
{
    const void *data = streamData( stream, offset, bytes, m_weld.get() );
    if ( stream == IndexStream )
    {   // (the list's binding belongs to the mesh's vertex array)
        rlEnableVertexArray( mesh.vaoId );
        rlUpdateVertexBufferElements( mesh.vboId[IndexPlace], data, static_cast<int>( bytes ), static_cast<int>( offset ) );
        rlDisableVertexArray();
        return;
    }
    rlUpdateVertexBuffer( mesh.vboId[Layout[stream].m_place], data, static_cast<int>( bytes ), static_cast<int>( offset ) );
}

Bounds MeshBuilder::bounds() const
{
    Bounds b;
    for ( size_t i = 0; i + 2 < m_pos.size(); i += 3 ) b.add( m_pos[i], m_pos[i + 1], m_pos[i + 2] );
    return b;
}

Vector3 MeshBuilder::extent() const
{
    Vector3 e = { 0, 0, 0 };
    for ( size_t i = 0; i + 2 < m_pos.size(); i += 3 )
    {
        e.x = std::max( e.x, std::abs( m_pos[i] ) );
        e.y = std::max( e.y, std::abs( m_pos[i + 1] ) );
        e.z = std::max( e.z, std::abs( m_pos[i + 2] ) );
    }
    return e;
}

bool MeshBuilder::baseBox( float below, Vector3 &lo, Vector3 &hi ) const
{
    bool any = false;
    for ( size_t i = 0; i + 2 < m_pos.size(); i += 3 )
    {
        if ( m_pos[i + 1] > below ) continue;
        const Vector3 p = { m_pos[i], 0.0f, m_pos[i + 2] };
        lo = any ? Vector3{ std::min( lo.x, p.x ), 0.0f, std::min( lo.z, p.z ) } : p;
        hi = any ? Vector3{ std::max( hi.x, p.x ), 0.0f, std::max( hi.z, p.z ) } : p;
        any = true;
    }
    return any;
}

bool triangleBlocks( const float *p, float x, float z, float radius, float y0, float y1 )
{
    if ( std::max( { p[1], p[4], p[7] } ) < y0 || std::min( { p[1], p[4], p[7] } ) > y1 ) return false;
    // The distance from the point to the triangle's shadow on the ground: inside it, or near one of its edges.
    const float px[3] = { p[0], p[3], p[6] }, pz[3] = { p[2], p[5], p[8] };
    bool        neg = false, pos = false;
    float       nearest = 1e9f;
    for ( int k = 0; k < 3; ++k )
    {
        const int   n = ( k + 1 ) % 3;
        const float ex = px[n] - px[k], ez = pz[n] - pz[k];
        const float cross = ex * ( z - pz[k] ) - ez * ( x - px[k] );
        ( cross < 0.0f ? neg : pos ) = true;
        const float len2 = ex * ex + ez * ez;
        const float u = len2 > 1e-9f ? clampf( ( ( x - px[k] ) * ex + ( z - pz[k] ) * ez ) / len2, 0.0f, 1.0f ) : 0.0f;
        const float dx = x - ( px[k] + ex * u ), dz = z - ( pz[k] + ez * u );
        nearest = std::min( nearest, dx * dx + dz * dz );
    }
    return neg != pos || nearest < radius * radius;
}

bool MeshBuilder::blocked( float x, float z, float radius, float y0, float y1 ) const
{
    for ( size_t t = 0; t < triangleCount(); ++t )
        if ( triangleBlocks( &m_pos[t * 9], x, z, radius, y0, y1 ) ) return true;
    return false;
}

namespace
{

constexpr int   GridMax = 512;       ///< squares along one axis at most
constexpr int   GridWide = 64;       ///< a triangle over more squares than this is asked every time instead

}   // namespace

void BlockGrid::span( float lo, float hi, float from, int n, int &a, int &b ) const
{
    a = std::clamp( static_cast<int>( std::floor( ( lo - from ) / m_square ) ), 0, n - 1 );
    b = std::clamp( static_cast<int>( std::floor( ( hi - from ) / m_square ) ), 0, n - 1 );
}

BlockGrid::BlockGrid( const MeshBuilder &mesh, float square ) : m_mesh( mesh ), m_square( square )
{
    const size_t count = mesh.triangleCount();
    if ( !count ) return;
    const Bounds box = mesh.bounds();
    m_x0 = box.m_min.x;
    m_z0 = box.m_min.z;
    m_nx = std::clamp( static_cast<int>( ( box.m_max.x - m_x0 ) / m_square ) + 1, 1, GridMax );
    m_nz = std::clamp( static_cast<int>( ( box.m_max.z - m_z0 ) / m_square ) + 1, 1, GridMax );
    const float *pos = mesh.positions().data();
    auto         squares = [&]( size_t t, int &ax, int &bx, int &az, int &bz )
    {
        const float *p = &pos[t * 9];
        span( std::min( { p[0], p[3], p[6] } ), std::max( { p[0], p[3], p[6] } ), m_x0, m_nx, ax, bx );
        span( std::min( { p[2], p[5], p[8] } ), std::max( { p[2], p[5], p[8] } ), m_z0, m_nz, az, bz );
        return ( bx - ax + 1 ) * ( bz - az + 1 ) <= GridWide;
    };
    // Count, then fill: one list for all squares.
    m_start.assign( static_cast<size_t>( m_nx ) * static_cast<size_t>( m_nz ) + 1, 0 );
    int ax, bx, az, bz;
    for ( size_t t = 0; t < count; ++t )
    {
        if ( !squares( t, ax, bx, az, bz ) )
        {
            m_wide.push_back( static_cast<uint32_t>( t ) );
            continue;
        }
        for ( int z = az; z <= bz; ++z )
            for ( int x = ax; x <= bx; ++x ) ++m_start[static_cast<size_t>( z * m_nx + x ) + 1];
    }
    for ( size_t i = 1; i < m_start.size(); ++i ) m_start[i] += m_start[i - 1];
    m_in.resize( m_start.back() );
    std::vector<uint32_t> at( m_start.begin(), m_start.end() - 1 );
    for ( size_t t = 0; t < count; ++t )
    {
        if ( !squares( t, ax, bx, az, bz ) ) continue;
        for ( int z = az; z <= bz; ++z )
            for ( int x = ax; x <= bx; ++x ) m_in[at[static_cast<size_t>( z * m_nx + x )]++] = static_cast<uint32_t>( t );
    }
}

bool BlockGrid::blocked( float x, float z, float radius, float y0, float y1 ) const
{
    if ( m_start.empty() ) return false;
    const float *pos = m_mesh.positions().data();
    for ( uint32_t t : m_wide )
        if ( triangleBlocks( &pos[t * 9], x, z, radius, y0, y1 ) ) return true;
    int ax, bx, az, bz;
    span( x - radius, x + radius, m_x0, m_nx, ax, bx );
    span( z - radius, z + radius, m_z0, m_nz, az, bz );
    for ( int cz = az; cz <= bz; ++cz )
        for ( int cx = ax; cx <= bx; ++cx )
        {
            const size_t cell = static_cast<size_t>( cz * m_nx + cx );
            for ( uint32_t i = m_start[cell]; i < m_start[cell + 1]; ++i )
                if ( triangleBlocks( &pos[m_in[i] * size_t{ 9 }], x, z, radius, y0, y1 ) ) return true;
        }
    return false;
}

bool MeshBuilder::centreOf( bool ( *match )( Color ), Vector3 &at ) const
{
    Vector3 sum = { 0, 0, 0 };
    float   n = 0.0f;
    for ( size_t v = 0; v * 3 + 2 < m_pos.size() && v * 4 + 3 < m_col.size(); ++v )
    {
        const Color c = { m_col[v * 4], m_col[v * 4 + 1], m_col[v * 4 + 2], m_col[v * 4 + 3] };
        if ( !match( c ) ) continue;
        sum = Vector3{ sum.x + m_pos[v * 3], sum.y + m_pos[v * 3 + 1], sum.z + m_pos[v * 3 + 2] };
        n += 1.0f;
    }
    if ( n <= 0.0f ) return false;
    at = Vector3{ sum.x / n, sum.y / n, sum.z / n };
    return true;
}

void MeshBuilder::stood( const MeshBuilder &near, const MeshBuilder &far )
{
    const size_t first = vertexCount();
    append( near, Vector3{ 0.0f, 0.0f, 0.0f }, 0.0f, 1.0f );
    m_stood.emplace_back( first, vertexCount() );
    ownAfar().append( far, Vector3{ 0.0f, 0.0f, 0.0f }, 0.0f, 1.0f );
}

MeshBuilder &MeshBuilder::ownAfar()
{
    // Shared with a copy of this builder: take one of its own first. Else it grows in place (a herd adds many).
    if ( !m_afar || m_afar.use_count() > 1 ) m_afar = std::make_shared<MeshBuilder>( m_afar ? *m_afar : MeshBuilder{} );
    return const_cast<MeshBuilder &>( *m_afar );
}

MeshBuilder MeshBuilder::simplified( float minEdge ) const
{
    MeshBuilder out;
    const float min2 = minEdge * minEdge;
    size_t      figure = 0;
    for ( size_t t = 0; t < triangleCount(); ++t )
    {
        while ( figure < m_stood.size() && t * 3 >= m_stood[figure].second ) ++figure;
        if ( figure < m_stood.size() && t * 3 >= m_stood[figure].first ) continue;   // replaced below
        const float *p = &m_pos[t * 9];
        auto         d2 = [&]( int a, int b )
        {
            const float dx = p[a * 3] - p[b * 3], dy = p[a * 3 + 1] - p[b * 3 + 1], dz = p[a * 3 + 2] - p[b * 3 + 2];
            return dx * dx + dy * dy + dz * dz;
        };
        if ( std::max( { d2( 0, 1 ), d2( 1, 2 ), d2( 2, 0 ) } ) < min2 && m_uv[t * 6] < 0.3f ) continue;
        out.m_pos.insert( out.m_pos.end(), p, p + 9 );
        out.m_nrm.insert( out.m_nrm.end(), m_nrm.begin() + static_cast<long>( t * 9 ),
                          m_nrm.begin() + static_cast<long>( t * 9 + 9 ) );
        out.m_col.insert( out.m_col.end(), m_col.begin() + static_cast<long>( t * 12 ),
                          m_col.begin() + static_cast<long>( t * 12 + 12 ) );
        out.m_uv.insert( out.m_uv.end(), m_uv.begin() + static_cast<long>( t * 6 ),
                         m_uv.begin() + static_cast<long>( t * 6 + 6 ) );
        out.m_uv2.insert( out.m_uv2.end(), m_uv2.begin() + static_cast<long>( t * 6 ),
                          m_uv2.begin() + static_cast<long>( t * 6 + 6 ) );
    }
    if ( m_afar ) out.append( *m_afar, Vector3{ 0.0f, 0.0f, 0.0f }, 0.0f, 1.0f );
    return out;
}

void MeshBuilder::shadeBelow( size_t first, float y, float k )
{
    for ( size_t v = first; v * 3 + 1 < m_pos.size() && v * 4 + 2 < m_col.size(); ++v )
    {
        if ( m_pos[v * 3 + 1] > y ) continue;
        for ( int c = 0; c < 3; ++c )
            m_col[v * 4 + c] = static_cast<unsigned char>( static_cast<float>( m_col[v * 4 + c] ) * k );
    }
}

void MeshBuilder::wear( size_t first, const MeshBuilder *src, float foot, const HouseWear &wear, bool coded )
{
    const size_t rest = vertexCount() - std::min( first, vertexCount() );
    const size_t n = src ? std::min( src->vertexCount(), rest ) : rest;
    if ( wear.fresh() || n < 3 ) return;
    // Which triangles are wall: upright, dull, neither glowing nor a pane nor swaying, and painted in the house's wall
    // colour or too large for a door or a frame.
    std::vector<size_t> walls;
    float               top = foot;
    for ( size_t t = 0; t + 2 < n; t += 3 )
    {
        const size_t v = first + t;
        if ( std::abs( m_nrm[v * 3 + 1] ) > 0.35f || m_uv[v * 2] != 0.0f || m_uv[v * 2 + 1] < 0.0f ||
             m_uv[v * 2 + 1] > 0.2f || m_uv2[v * 2 + 1] != 0.0f || m_col[v * 4 + 3] != 255 )
            continue;
        const unsigned char *s = src ? &src->m_col[t * 4] : nullptr;
        const bool           painted = s && s[1] == 1 && s[0] == s[2] && s[0] > 1;
        const float         *p = &m_pos[v * 3];
        const Vector3        a{ p[3] - p[0], p[4] - p[1], p[5] - p[2] }, b{ p[6] - p[0], p[7] - p[1], p[8] - p[2] };
        if ( !painted && 0.5f * Vector3Length( Vector3CrossProduct( a, b ) ) < 1.6f ) continue;
        walls.push_back( v );
        top = std::max( { top, p[1], p[4], p[7] } );
    }
    const float soot = 0.5f * static_cast<float>( wear.m_level[0] ), damp = 0.5f * static_cast<float>( wear.m_level[1] ),
                dust = 0.5f * static_cast<float>( wear.m_level[3] );
    const int code = wear.m_level[0] + 3 * wear.m_level[1] + 9 * wear.m_level[2] + 27 * wear.m_level[3] +
                     81 * static_cast<int>( wear.m_tone );
    static const Color dusts[] = { { 146, 90, 62, 255 }, { 188, 164, 122, 255 }, { 112, 98, 80, 255 } };
    for ( size_t tri : walls )
        for ( size_t v = tri; v < tri + 3; ++v )
        {
            const float y = m_pos[v * 3 + 1];
            if ( coded )
            {
                m_uv[v * 2] = WornBase + 32.0f * static_cast<float>( code ) + clampf( y - foot, 0.0f, 31.0f );
                m_col[v * 4 + 3] = static_cast<unsigned char>( clampf( ( top - y ) * 10.0f, 0.0f, 255.0f ) );
                continue;
            }
            Color c{ m_col[v * 4], m_col[v * 4 + 1], m_col[v * 4 + 2], 255 };
            c = lerpColor( c, Color{ 66, 64, 62, 255 }, 0.22f * soot );
            c = lerpColor( c, Color{ 52, 62, 48, 255 }, 0.14f * damp );
            c = lerpColor( c, dusts[static_cast<size_t>( wear.m_tone )], 0.24f * dust );
            m_col[v * 4] = c.r, m_col[v * 4 + 1] = c.g, m_col[v * 4 + 2] = c.b;
        }
}

void MeshBuilder::grime( size_t first, float foot, Color color, float grime )
{
    if ( grime <= 0.0f ) return;
    const unsigned char to[3] = { color.r, color.g, color.b };
    for ( size_t v = first; v < vertexCount(); ++v )
    {
        // What glows and the panes stay clean; the mix is in linear light, as the shader's.
        if ( m_uv[v * 2] > 0.0f || m_uv[v * 2 + 1] < 0.0f ) continue;
        const float low = 1.0f - smoothstepf( 0.3f, 1.3f, m_pos[v * 3 + 1] - foot );
        const float k = std::min( grime * ( 0.3f + 1.1f * low ), 0.8f );
        for ( int c = 0; c < 3; ++c )
        {
            const float was = std::pow( static_cast<float>( m_col[v * 4 + c] ) / 255.0f, 2.2f );
            const float dirt = std::pow( static_cast<float>( to[c] ) / 255.0f, 2.2f );
            m_col[v * 4 + c] = static_cast<unsigned char>( 255.0f * std::pow( lerpf( was, dirt, k ), 1.0f / 2.2f ) + 0.5f );
        }
    }
}

void MeshBuilder::vertexLook( size_t v, float &emissive, float &gloss, Color &color ) const
{
    emissive = m_uv[v * 2];
    gloss = m_uv[v * 2 + 1];
    color = Color{ m_col[v * 4], m_col[v * 4 + 1], m_col[v * 4 + 2], m_col[v * 4 + 3] };
}

void MeshBuilder::shearSince( size_t first, Vector3 origin, Vector3 dir, float slope )
{
    for ( size_t v = first; v * 3 + 2 < m_pos.size(); ++v )
    {
        const float d = ( m_pos[v * 3] - origin.x ) * dir.x + ( m_pos[v * 3 + 2] - origin.z ) * dir.z;
        m_pos[v * 3 + 1] += d * slope;
    }
}

int MeshBuilder::tagWheels()
{
    struct Wheel
    {
        float m_side, m_y0, m_y1, m_z0, m_z1, m_x0, m_x1;   // which flank, and the tyre's box
    };
    std::vector<Wheel> wheels;
    const size_t       tris = triangleCount();
    auto tyre = [&]( size_t v ) { return m_col[v * 4] == 20 && m_col[v * 4 + 1] == 20 && m_col[v * 4 + 2] == 22; };
    for ( size_t t = 0; t < tris; ++t )
    {
        if ( !tyre( t * 3 ) || !tyre( t * 3 + 1 ) || !tyre( t * 3 + 2 ) ) continue;
        Wheel w{ m_pos[t * 9] < 0.0f ? -1.0f : 1.0f, 1e9f, -1e9f, 1e9f, -1e9f, 1e9f, -1e9f };
        for ( size_t v = t * 3; v < t * 3 + 3; ++v )
        {
            w.m_x0 = std::min( w.m_x0, std::abs( m_pos[v * 3] ) );
            w.m_x1 = std::max( w.m_x1, std::abs( m_pos[v * 3] ) );
            w.m_y0 = std::min( w.m_y0, m_pos[v * 3 + 1] );
            w.m_y1 = std::max( w.m_y1, m_pos[v * 3 + 1] );
            w.m_z0 = std::min( w.m_z0, m_pos[v * 3 + 2] );
            w.m_z1 = std::max( w.m_z1, m_pos[v * 3 + 2] );
        }
        bool joined = false;
        for ( Wheel &o : wheels )
        {
            if ( o.m_side != w.m_side || w.m_z0 > o.m_z1 + 0.03f || w.m_z1 < o.m_z0 - 0.03f ) continue;
            o = Wheel{ o.m_side, std::min( o.m_y0, w.m_y0 ), std::max( o.m_y1, w.m_y1 ), std::min( o.m_z0, w.m_z0 ),
                       std::max( o.m_z1, w.m_z1 ), std::min( o.m_x0, w.m_x0 ), std::max( o.m_x1, w.m_x1 ) };
            joined = true;
            break;
        }
        if ( !joined ) wheels.push_back( w );
    }
    int found = 0;
    for ( const Wheel &w : wheels )
    {
        // What turns with it reaches this far beyond the tyre's flank: a car's hub caps stand proud; on a wheel on the
        // machine's middle line, a motorcycle's, the fork and the dampers pass close by and stand still.
        const float proud = w.m_x1 < 0.2f ? 0.02f : 0.12f;
        // Round, on the ground, of a wheel's size, and near enough to the model's middle for the shader's code.
        const float r = ( w.m_z1 - w.m_z0 ) * 0.5f, cy = ( w.m_y0 + w.m_y1 ) * 0.5f, cz = ( w.m_z0 + w.m_z1 ) * 0.5f;
        if ( r < 0.12f || r > 1.2f || std::abs( ( w.m_y1 - w.m_y0 ) - 2.0f * r ) > 0.5f * r || w.m_y0 > 0.2f ||
             std::abs( cz ) > 12.5f )
            continue;
        ++found;
        // The bar across the hub, just outside the wheel's face.
        const float x = w.m_side * ( w.m_x1 + 0.015f ), b = 0.07f * r;
        quad( Vector3{ x, cy - b, cz - 0.5f * r }, Vector3{ x, cy + b, cz - 0.5f * r }, Vector3{ x, cy + b, cz + 0.5f * r },
              Vector3{ x, cy - b, cz + 0.5f * r }, Color{ 40, 40, 44, 255 } );
        // The code the shader reads: the axle's height in steps of 5 mm, its place along the car in steps of 25 mm.
        const float code = -( 100.0f + std::round( ( cz + 12.8f ) / 0.025f ) + 1024.0f * std::round( cy / 0.005f ) );
        for ( size_t t = 0; t < triangleCount(); ++t )
        {
            bool inside = true;
            for ( size_t v = t * 3; v < t * 3 + 3 && inside; ++v )
            {
                const float dy = m_pos[v * 3 + 1] - cy, dz = m_pos[v * 3 + 2] - cz, ax = m_pos[v * 3] * w.m_side;
                inside = dy * dy + dz * dz <= ( r + 0.02f ) * ( r + 0.02f ) && ax >= w.m_x0 - 0.06f && ax <= w.m_x1 + proud;
            }
            if ( inside )
                for ( size_t v = t * 3; v < t * 3 + 3; ++v ) m_uv2[v * 2 + 1] = code;
        }
    }
    return found;
}

void MeshBuilder::tagLimb( size_t first, int limb, float pivot )
{
    // Between a boat's bob (above -50) and a wheel (at or below -100): -52 less seven a limb, less three a metre.
    const float code = -( 52.0f + 7.0f * static_cast<float>( limb ) + 3.0f * clampf( pivot, 0.0f, 1.6f ) );
    for ( size_t v = first; v < m_uv2.size() / 2; ++v ) m_uv2[v * 2 + 1] = code;
}

void MeshBuilder::applyBob( float amount )
{
    // A negative sway is the shader's sign for something afloat.
    for ( size_t v = 0; v < m_uv2.size() / 2; ++v ) m_uv2[v * 2 + 1] = -amount;
}

void MeshBuilder::swayFrom( size_t first, float y0, float y1, float amount )
{
    const float span = std::abs( y1 - y0 ) < 0.01f ? ( y1 < y0 ? -0.01f : 0.01f ) : y1 - y0;
    for ( size_t v = first; v < m_uv2.size() / 2; ++v )
    {
        const float t = clampf( ( m_pos[v * 3 + 1] - y0 ) / span, 0.0f, 1.0f );
        m_uv2[v * 2 + 1] = std::max( 0.0f, amount * t * t );
    }
}

void MeshBuilder::bobFrom( size_t first, float amount )
{
    for ( size_t v = first; v < m_uv2.size() / 2; ++v ) m_uv2[v * 2 + 1] = -std::min( 49.0f, std::max( 0.01f, amount ) );
}

void MeshBuilder::applySway( float amount )
{
    float top = 0.1f;
    for ( size_t i = 1; i < m_pos.size(); i += 3 ) top = std::max( top, m_pos[i] );
    for ( size_t v = 0; v < m_uv2.size() / 2; ++v )
    {
        const float t = clampf( m_pos[v * 3 + 1] / top, 0.0f, 1.0f );
        m_uv2[v * 2 + 1] = amount * t * t;
    }
}

}   // namespace sunstreak
