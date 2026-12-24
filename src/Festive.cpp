/**
 * @file Festive.cpp
 * @brief A town dressed for its festival.
 * @author Rene Weller
 */
#include "Festive.h"

#include "Biome.h"
#include "MathUtil.h"
#include "Rng.h"

#include <raymath.h>

#include <algorithm>
#include <cmath>

namespace sunstreak
{

namespace
{

constexpr Color Wire = { 46, 46, 50, 255 };   ///< cables and arms
constexpr size_t TreeLights = 38;               ///< at most so many lights in a tree

/**
 * @brief A decoration's colour: the line's, else a warm light.
 * @param[in] paint  the colours of the line
 * @param[in] k      which
 * @return it
 */
Color shade( const std::vector<Color> &paint, size_t k )
{
    return paint.empty() ? Color{ 255, 224, 160, 255 } : paint[k % paint.size()];
}

/**
 * @brief A little light: a glowing drop, pointed above and below.
 * @param[in,out] m  the mesh
 * @param[in]     p  its middle
 * @param[in]     r  its size
 * @param[in]     c  its colour
 */
void bulb( MeshBuilder &m, Vector3 p, float r, Color c )
{
    const Vector3 top = { p.x, p.y + r, p.z }, foot = { p.x, p.y - r, p.z },
                  round[3] = { { p.x + r * 0.8f, p.y, p.z }, { p.x - r * 0.4f, p.y, p.z + r * 0.7f }, { p.x - r * 0.4f, p.y, p.z - r * 0.7f } };
    const Mat glow{ 1.0f, 0.0f };
    for ( int k = 0; k < 3; ++k )
    {
        m.tri( top, round[k], round[( k + 1 ) % 3], c, glow );
        m.tri( foot, round[( k + 1 ) % 3], round[k], c, glow );
    }
}

/** @brief A shape of a dressing: its mesh and the colours it is painted with. */
struct Piece
{
    const MeshBuilder *m_mesh = nullptr;   ///< the mesh (nullptr: no such shape)
    Color              m_keys[3] = {};     ///< its key colours
};

/**
 * @brief The shape a dressing names.
 * @param[in] models  the props
 * @param[in] name    its name
 * @param[in] paint        the colours of its line
 * @return the piece
 */
Piece pieceOf( const Models &models, const std::string &name, const std::vector<Color> &paint )
{
    Piece     out;
    const int v = landmarkByName( name );
    if ( v < 0 ) return out;
    out.m_mesh = &models.prop( PropKindE::LANDMARK, static_cast<uint64_t>( v ) );
    out.m_keys[0] = paint.empty() ? Color{ 255, 208, 80, 255 } : paint[0];
    out.m_keys[1] = paint.size() > 1 ? paint[1] : Color{ 196, 36, 36, 255 };
    out.m_keys[2] = paint.size() > 2 ? paint[2] : Color{ 255, 232, 190, 255 };
    return out;
}

}   // namespace

float rayHit( const MeshBuilder &mesh, size_t first, Vector3 from, Vector3 dir )
{
    float                     best = -1.0f;
    const std::vector<float> &p = mesh.positions();
    for ( size_t v = first; v + 2 < mesh.vertexCount(); v += 3 )
    {
        const Vector3 a = { p[v * 3], p[v * 3 + 1], p[v * 3 + 2] };
        const Vector3 e1 = Vector3Subtract( Vector3{ p[v * 3 + 3], p[v * 3 + 4], p[v * 3 + 5] }, a );
        const Vector3 e2 = Vector3Subtract( Vector3{ p[v * 3 + 6], p[v * 3 + 7], p[v * 3 + 8] }, a );
        const Vector3 h = Vector3CrossProduct( dir, e2 );
        const float   det = Vector3DotProduct( e1, h );
        if ( std::abs( det ) < 1e-7f ) continue;
        const Vector3 s = Vector3Subtract( from, a );
        const float   u = Vector3DotProduct( s, h ) / det;
        if ( u < 0.0f || u > 1.0f ) continue;
        const Vector3 q = Vector3CrossProduct( s, e1 );
        const float   w = Vector3DotProduct( dir, q ) / det;
        if ( w < 0.0f || u + w > 1.0f ) continue;
        const float t = Vector3DotProduct( e2, q ) / det;
        if ( t > 0.0f && ( best < 0.0f || t < best ) ) best = t;
    }
    return best;
}

bool festiveBuiltIn( const std::string &name )
{
    return name == "EAVES" || name == "ARCH";
}

bool FestiveBake::room( size_t used, size_t cost, size_t share, size_t uncounted ) const
{
    // uncounted: what used holds beyond the chunk's sum so far (the house being dressed).
    return used + cost <= share && triangles() + uncounted + cost <= FestiveMaxTriangles;
}

void FestiveBake::lamp( const Festival &fest, MeshBuilder &near, const MeshBuilder &lamps, size_t first, Vector3 foot,
                        float yaw )
{
    if ( fest.m_lampposts.m_shape.empty() ) return;
    const Piece piece = pieceOf( *m_models, fest.m_lampposts.m_shape, fest.m_lampposts.m_paint );
    if ( !piece.m_mesh || !room( m_lamp, piece.m_mesh->triangleCount(), FestiveLampTriangles ) ) return;
    // How high the post really is: the highest of its vertices near the foot.
    float                     top = 0.0f;
    const std::vector<float> &p = lamps.positions();
    for ( size_t v = first; v < lamps.vertexCount(); ++v )
        if ( std::hypot( p[v * 3] - foot.x, p[v * 3 + 2] - foot.z ) < 0.3f ) top = std::max( top, p[v * 3 + 1] - foot.y );
    if ( top < 2.8f ) return;
    const size_t before = near.triangleCount();
    near.append( *piece.m_mesh, Vector3{ foot.x, foot.y + clampf( top * 0.66f, 2.6f, 4.4f ), foot.z }, yaw, 1.0f, 1.0f,
                 piece.m_keys );
    m_lamp += near.triangleCount() - before;
}

void FestiveBake::tree( const Festival &fest, MeshBuilder &near, size_t first, Vector3 foot )
{
    if ( fest.m_treelights.empty() || !room( m_tree, TreeLights * 6, FestiveTreeTriangles ) ) return;
    const size_t end = near.vertexCount();
    // The lights sit on the crown's own triangles: they cannot hang in the air.
    std::vector<size_t> crown;
    for ( size_t v = first; v + 2 < end; v += 3 )
        if ( near.positions()[v * 3 + 1] - foot.y > 2.2f ) crown.push_back( v );
    if ( crown.empty() ) return;
    const size_t       lights = std::min<size_t>( TreeLights, crown.size() );
    std::vector<Vector3> at( lights );
    for ( size_t i = 0; i < lights; ++i )
    {
        const float *a = &near.positions()[crown[i * crown.size() / lights] * 3];
        at[i] = Vector3{ ( a[0] + a[3] + a[6] ) / 3.0f, ( a[1] + a[4] + a[7] ) / 3.0f, ( a[2] + a[5] + a[8] ) / 3.0f };
    }
    for ( size_t i = 0; i < lights; ++i ) bulb( near, at[i], 0.17f, shade( fest.m_treelights, i ) );
    m_tree += lights * 6;
}

bool FestiveBake::garland( const Festival &fest, MeshBuilder &near, const std::function<Vector3( float, float )> &at,
                           float half )
{
    constexpr size_t Cost = 270;
    if ( fest.m_garlands.empty() || !room( m_street, Cost, FestiveStreetTriangles ) ) return false;
    const size_t before = near.triangleCount();
    for ( float x : { -half, half } ) near.cylinder( at( x, 0.0f ), 0.07f, 0.05f, 7.5f, 3, Wire );
    // The cable sags from 7.4 to 6.6 m; the drops under it end above FestiveClearHeight.
    auto height = []( float u ) { return 7.4f - 0.8f * ( 1.0f - u * u ); };
    constexpr int n = 14;
    Vector3       last = at( -half, height( -1.0f ) );
    for ( int k = 1; k <= n; ++k )
    {
        const float u = -1.0f + 2.0f * static_cast<float>( k ) / n;
        const Vector3 p = at( u * half, height( u ) );
        near.quad( last, p, Vector3{ p.x, p.y - 0.03f, p.z }, Vector3{ last.x, last.y - 0.03f, last.z }, Wire );
        last = p;
        if ( k == n || k == n / 2 ) continue;
        const float drop = k % 2 ? 0.72f : 0.42f;
        for ( float d = 0.12f; d <= drop + 0.01f; d += 0.3f )
            bulb( near, at( u * half, height( u ) - d ), 0.12f, shade( fest.m_garlands, static_cast<size_t>( k ) ) );
    }
    // A star in the middle.
    const Color gold = shade( fest.m_garlands, 0 );
    const Mat   glow{ 1.0f, 0.0f };
    for ( int k = 0; k < 8; ++k )
    {
        auto corner = [&]( int i )
        {
            const float a = Tau * static_cast<float>( i ) / 16.0f, r = i % 2 ? 0.16f : 0.48f;
            return at( r * std::sin( a ), 6.15f + r * std::cos( a ) );
        };
        near.tri( at( 0.0f, 6.15f ), corner( k * 2 - 1 ), corner( k * 2 + 1 ), gold, glow );
    }
    m_street += near.triangleCount() - before;
    return true;
}

void FestiveBake::front( const Festival &fest, MeshBuilder &near, size_t first, const HouseFront &house,
                         const std::function<float( Vector3 )> &ground, uint64_t hash )
{
    if ( fest.m_fronts.empty() || !room( m_front, 24, FestiveFrontTriangles ) || house.m_half < 1.2f ) return;
    const size_t end = near.vertexCount();
    float        highest = -1e9f;
    for ( size_t v = first; v < end; ++v )
        highest = std::max( highest, near.positions()[v * 3 + 1] );
    const float   base = house.m_centre.y, top = highest - base;
    const Vector3 in = Vector3Negate( house.m_out );
    // The wall at a height and a place along the front: the house's own triangles only.
    auto wall = [&]( float along, float y, Vector3 &p )
    {
        const Vector3 from = Vector3Add( Vector3Add( house.m_centre, Vector3Scale( house.m_along, along ) ),
                                         Vector3Scale( house.m_out, house.m_depth + 4.0f ) );
        const Vector3 o = { from.x, base + y, from.z };
        const float best = rayHit( near, first, o, in );
        if ( best < 0.0f || best > 6.5f ) return false;
        p = Vector3Add( o, Vector3Scale( in, best - 0.02f ) );
        return true;
    };
    // The yaw that turns a shape's +x out of the wall.
    const float  yaw = std::atan2( house.m_out.z, house.m_out.x );
    const size_t before = near.triangleCount();
    auto         spent = [&] { return m_front + near.triangleCount() - before; };
    const Dressing &pick = fest.m_fronts[hash % fest.m_fronts.size()];
    const int       stations = std::clamp( static_cast<int>( house.m_half / 1.7f ), 1, 3 );
    if ( pick.m_shape == "EAVES" )
    {
        // A string of lamps along the eave: from each place the highest the wall still is, a little under it.
        const int n = std::clamp( static_cast<int>( house.m_half * 2.0f / 1.1f ), 3, 10 );
        Vector3   last{};
        bool      have = false;
        for ( int i = 0; i <= n && room( spent(), 20, FestiveFrontTriangles, spent() - m_front ); ++i )
        {
            const float along = house.m_half * 0.92f * ( -1.0f + 2.0f * static_cast<float>( i ) / n );
            Vector3     p{};
            bool        hit = false;
            for ( float y = std::min( top - 0.3f, 8.0f ); y > 2.6f && !hit; y -= 0.6f ) hit = wall( along, y, p );
            if ( !hit ) continue;
            p = Vector3Add( p, Vector3Scale( house.m_out, 0.08f ) );
            bulb( near, p, 0.09f, shade( pick.m_paint, static_cast<size_t>( i ) ) );
            if ( have && std::abs( p.y - last.y ) < 0.7f )
                bulb( near, Vector3Lerp( last, p, 0.5f ), 0.075f, shade( pick.m_paint, static_cast<size_t>( i + 1 ) ) );
            last = p;
            have = true;
        }
    }
    else
    {
        const Piece piece = pieceOf( *m_models, pick.m_shape, pick.m_paint );
        if ( !piece.m_mesh ) return;
        Vector3 a{}, b{};
        piece.m_mesh->bounds( a, b );
        const bool flat = b.y < 0.1f, standing = !flat && a.y < 0.1f;
        for ( int i = 0; i < stations && room( spent(), piece.m_mesh->triangleCount(), FestiveFrontTriangles, spent() - m_front ); ++i )
        {
            const float along = stations == 1 ? 0.0f
                                              : house.m_half * 0.65f * ( -1.0f + 2.0f * static_cast<float>( i ) / ( stations - 1 ) );
            // What hangs moves above the shops; what lies or stands needs the wall at knee height.
            const float centre = ( a.y + b.y ) * 0.5f;
            const float lift = !flat && !standing && house.m_shops && centre < 3.9f ? 3.9f - centre : 0.0f;
            const float probe = flat || standing ? 0.8f : centre + lift;
            if ( probe > top - 0.2f ) continue;
            Vector3 p{};
            if ( !wall( along, probe, p ) ) continue;
            if ( flat || standing )
            {
                if ( house.m_shops && standing ) continue;
                p = Vector3Add( p, Vector3Scale( house.m_out, flat ? -a.x + 0.15f : -a.x ) );
                p.y = ground( p ) + 0.02f;
                if ( std::abs( p.y - base ) > 0.7f ) continue;
            }
            else
                p.y = base + lift;
            near.append( *piece.m_mesh, p, yaw, 1.0f, 1.0f, piece.m_keys );
        }
    }
    m_front += near.triangleCount() - before;
}

float FestiveBake::centre( const Festival &fest, MeshBuilder &near, Vector3 foot, Vector3 outward )
{
    const Piece piece = pieceOf( *m_models, fest.m_centre.m_shape, fest.m_centre.m_paint );
    if ( !piece.m_mesh || !room( m_centre, piece.m_mesh->triangleCount(), FestiveCentreTriangles ) ) return 0.0f;
    Vector3 a{}, b{};
    piece.m_mesh->bounds( a, b );
    // Its +x to the road; what is wide along x (a wheel) keeps that much farther off.
    const float  yaw = std::atan2( -outward.z, -outward.x );
    const Vector3 p = Vector3Add( foot, Vector3Scale( outward, b.x ) );
    const size_t before = near.triangleCount();
    near.append( *piece.m_mesh, p, yaw, 1.0f, 1.0f, piece.m_keys );
    m_centre += near.triangleCount() - before;
    return clampf( std::min( b.x - a.x, b.z - a.z ) * 0.5f, 0.4f, 2.5f );
}

void FestiveBake::arch( const Festival &fest, MeshBuilder &near, const std::function<Vector3( float, float )> &at,
                        float half )
{
    if ( !room( m_centre, 400, FestiveCentreTriangles ) ) return;
    const size_t before = near.triangleCount();
    for ( float x : { -half, half } ) near.cylinder( at( x, 0.0f ), 0.16f, 0.12f, 6.4f, 5, Wire );
    // From the legs' tops at 6.4 m to 8.6 m over the middle, two rails with lights between them.
    constexpr int n = 18;
    auto          point = [&]( int k, float drop )
    {
        const float u = -1.0f + 2.0f * static_cast<float>( k ) / n;
        return at( u * half, 6.4f + 2.2f * std::sqrt( std::max( 0.0f, 1.0f - u * u ) ) - drop );
    };
    for ( int k = 0; k < n; ++k )
    {
        near.tube( point( k, 0.0f ), point( k + 1, 0.0f ), 0.05f, 3, Wire );
        near.tube( point( k, 0.55f ), point( k + 1, 0.55f ), 0.05f, 3, Wire );
    }
    for ( int k = 0; k <= n; ++k )
    {
        bulb( near, point( k, 0.0f ), 0.13f, shade( fest.m_centre.m_paint, static_cast<size_t>( k ) ) );
        bulb( near, point( k, 0.55f ), 0.1f, shade( fest.m_centre.m_paint, static_cast<size_t>( k + 1 ) ) );
    }
    m_centre += near.triangleCount() - before;
}

size_t FestiveBake::triangles() const
{
    return m_lamp + m_tree + m_street + m_front + m_centre;
}

std::string FestiveBake::shares() const
{
    return "lamps " + std::to_string( m_lamp ) + ", trees " + std::to_string( m_tree ) + ", street " +
           std::to_string( m_street ) + ", fronts " + std::to_string( m_front ) + ", centre " + std::to_string( m_centre );
}

}   // namespace sunstreak
