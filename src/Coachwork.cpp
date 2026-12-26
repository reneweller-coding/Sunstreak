/**
 * @file Coachwork.cpp
 * @brief The bodies of the big vehicles and what goes on them.
 * @author Rene Weller
 */
#include "Coachwork.h"

#include "MathUtil.h"

#include <raymath.h>

#include <algorithm>
#include <cmath>

namespace sunstreak
{

namespace
{

/** @brief What lies between a point of a level's outline and the next. */
enum class SideE
{
    BODY,     ///< a face or a corner
    FLANK,    ///< a flank: glass or pillar by where it lies
    PILLAR,   ///< the part of a corner a pillar stands in
};

/**
 * @brief A level's outline: from the right flank round the front, down the left flank and round the back.
 * @param[in]     s       the body
 * @param[in]     q       the level
 * @param[in]     cuts    along z, where the flanks are cut
 * @param[in]     seg     steps round a corner
 * @param[in]     across  steps across a face
 * @param[in,out] sides   what follows each point (filled if not null)
 * @return the points
 */
std::vector<Vector3> outline( const Shell &s, const Level &q, const std::vector<float> &cuts, int seg, int across,
                              std::vector<SideE> *sides )
{
    const float half = q.m_half, deep = std::max( 0.01f, q.m_z1 - q.m_z0 );
    const float cf = std::max( 0.001f, std::min( { s.m_front, half, deep * 0.45f } ) );
    const float cr = std::max( 0.001f, std::min( { s.m_rear, half, deep * 0.45f } ) );
    const float mid = ( q.m_z0 + q.m_z1 ) * 0.5f;
    std::vector<Vector3> ring;
    auto add = [&]( float x, float z, SideE side )
    {
        if ( z > mid )
        {
            z -= bowed( 0.0f, -s.m_bowFront, x, half );
            if ( s.m_taper > 0.0f )
                x *= 1.0f - s.m_taper * clampf( ( z - mid ) / std::max( 0.01f, q.m_z1 - mid ), 0.0f, 1.0f );
        }
        else
            z += bowed( 0.0f, -s.m_bowRear, x, half );
        ring.push_back( { x, q.m_y, z } );
        if ( sides ) sides->push_back( side );
    };
    // A corner; in the flank's third of it stands the pillar.
    auto corner = [&]( float cx, float cz, float c, int quarter, bool flankFirst )
    {
        for ( int i = 0; i <= seg; ++i )
        {
            const float a = ( static_cast<float>( quarter ) + static_cast<float>( i ) / static_cast<float>( seg ) ) *
                            PI * 0.5f;
            const bool  pillar = seg >= 3 && i == ( flankFirst ? 0 : seg - 1 );
            add( cx + std::cos( a ) * c, cz + std::sin( a ) * c, pillar ? SideE::PILLAR : SideE::BODY );
        }
    };
    auto face = [&]( float from, float z )
    {
        for ( int i = 1; i < across; ++i )
            add( lerpf( from, -from, static_cast<float>( i ) / static_cast<float>( across ) ), z, SideE::BODY );
    };
    const float lo = q.m_z0 + cr + s.m_bowRear, hi = std::max( lo, q.m_z1 - cf - s.m_bowFront );
    auto flankZ = [&]( float z ) { return clampf( z, lo, hi ); };
    corner( half - cf, q.m_z1 - cf, cf, 0, true );
    face( half - cf, q.m_z1 );
    corner( -half + cf, q.m_z1 - cf, cf, 1, false );
    if ( sides ) sides->back() = SideE::FLANK;
    // (the flanks are not bowed: their cuts stay where the posts are)
    auto flank = [&]( float x, float z )
    {
        if ( z > mid && s.m_taper > 0.0f )
            x *= 1.0f - s.m_taper * clampf( ( z - mid ) / std::max( 0.01f, q.m_z1 - mid ), 0.0f, 1.0f );
        ring.push_back( { x, q.m_y, z } );
        if ( sides ) sides->push_back( SideE::FLANK );
    };
    for ( size_t i = cuts.size(); i-- > 0; ) flank( -half, flankZ( cuts[i] ) );
    corner( -half + cr, q.m_z0 + cr, cr, 2, true );
    face( -half + cr, q.m_z0 );
    corner( half - cr, q.m_z0 + cr, cr, 3, false );
    if ( sides ) sides->back() = SideE::FLANK;
    for ( float z : cuts ) flank( half, flankZ( z ) );
    return ring;
}

}   // namespace

void buildShell( MeshBuilder &mb, const Shell &s, CarDetailE detail )
{
    if ( s.m_levels.size() < 2 ) return;
    const bool far = detail == CarDetailE::FAR, near = detail == CarDetailE::PLAYER || detail == CarDetailE::NEAR;
    const int  seg = far ? 2 : 3, across = far ? 2 : near ? 4 : 3;   // (memory: every paint has its own body)
    std::vector<float> cuts;
    for ( const auto &[a, b] : s.m_posts )
    {
        cuts.push_back( a );
        cuts.push_back( b );
    }
    std::sort( cuts.begin(), cuts.end() );
    std::vector<SideE>                sides;
    std::vector<std::vector<Vector3>> rings;
    for ( const Level &q : s.m_levels ) rings.push_back( outline( s, q, cuts, seg, across, rings.empty() ? &sides : nullptr ) );
    const size_t first = mb.vertexCount(), n = rings.front().size();
    for ( size_t r = 0; r + 1 < rings.size(); ++r )
    {
        const Level &q = s.m_levels[r];
        for ( size_t i = 0; i < n; ++i )
        {
            const size_t j = ( i + 1 ) % n;
            Color        col = q.m_col;
            Mat          mat = q.m_mat;
            if ( q.m_glazed )
            {
                bool post = sides[i] == SideE::PILLAR;
                if ( sides[i] == SideE::FLANK )
                {
                    const float z = ( rings[r][i].z + rings[r][j].z ) * 0.5f;
                    for ( const auto &[a, b] : s.m_posts ) post = post || ( z > a && z < b );
                }
                if ( post ) col = s.m_post, mat = Mat{ 0.0f, 0.5f };
            }
            mb.quad( rings[r][i], rings[r][j], rings[r + 1][j], rings[r + 1][i], col, mat );
        }
    }
    for ( int end = 0; end < 2; ++end )
    {
        const std::vector<Vector3> &ring = end ? rings.back() : rings.front();
        const Level                &q = end ? s.m_levels.back() : s.m_levels.front();
        const Level                &band = end ? s.m_levels[s.m_levels.size() - 2] : s.m_levels.front();
        const Vector3               apex{ 0.0f, q.m_y + ( end ? s.m_crown : 0.0f ), ( q.m_z0 + q.m_z1 ) * 0.5f };
        for ( size_t i = 0; i < n; ++i ) mb.tri( apex, ring[i], ring[( i + 1 ) % n], band.m_col, band.m_mat );
    }
    mb.smoothNormals( first, 47.0f );
}

void archRoof( Shell &s, float top, float edge, Color col, Mat mat )
{
    const Level from = s.m_levels.back();
    const float e = std::max( 0.01f, std::min( { edge, top - from.m_y, from.m_half * 0.6f } ) );
    s.m_levels.back().m_col = col;
    s.m_levels.back().m_mat = mat;
    s.m_levels.back().m_glazed = false;
    for ( float deg : { 0.0f, 32.0f, 60.0f, 90.0f } )
    {
        const float a = deg * DEG2RAD, in = e * ( 1.0f - std::cos( a ) );
        const float y = top - e + e * std::sin( a );
        if ( y <= from.m_y + 0.004f ) continue;
        s.m_levels.push_back( { y, from.m_z0 + in, from.m_z1 - in, from.m_half - in, col, mat } );
    }
}

void buildCabShell( MeshBuilder &mb, Vector3 mid, Vector3 half, float belt, float head, float rake, int windows,
                    float back, Color col, CarDetailE detail )
{
    const Color seal{ 34, 34, 38, 255 }, glass{ 34, 48, 66, 255 };
    const Mat   paint{ 0.0f, 0.55f }, pane{ 0.0f, 0.95f };
    const float z0 = mid.z - half.z, z1 = mid.z + half.z, yb = mid.y - half.y, top = mid.y + half.y;
    const float set = 0.022f, w = half.x;
    if ( detail == CarDetailE::FAR ) windows = std::min( windows, 1 );   // no pillars to be seen from there
    head = std::min( head, top - 0.08f );
    belt = std::clamp( belt, yb + 0.2f, head - 0.2f );
    Shell s;
    s.m_front = std::min( { 0.3f, w * 0.3f, half.z * 0.6f } ), s.m_rear = 0.1f;
    s.m_bowFront = std::min( 0.08f, w * 0.07f ), s.m_crown = 0.025f;
    s.m_levels = { { yb, z0 + 0.03f, z1 - 0.06f, w - 0.06f, col, paint },
                   { yb + std::min( 0.1f, half.y * 0.3f ), z0, z1, w, col, paint },
                   { belt, z0, z1, w, seal, paint },
                   { belt + 0.012f, z0 + set, z1 - set, w - set, glass, pane, true },
                   { head - 0.012f, z0 + set, z1 - rake - set, w - set - 0.025f, col, paint },
                   { head, z0, z1 - rake, w - 0.03f, col, paint } };
    archRoof( s, top - 0.02f, std::min( 0.24f, top - head ), col, paint );
    // Painted everywhere but in the windows.
    s.m_post = col;
    const float ahead = z1 - s.m_front - s.m_bowFront - 0.06f;
    if ( windows <= 0 )
        s.m_posts.push_back( { z0 - 1.0f, z1 + 1.0f } );
    else
    {
        const float from = std::max( z0 + 0.12f, std::min( back, ahead - 0.3f ) );
        const float step = ( ahead - from ) / static_cast<float>( windows );
        s.m_posts.push_back( { z0 - 1.0f, from } );
        for ( int i = 1; i < windows; ++i )
        {
            const float z = from + step * static_cast<float>( i );
            s.m_posts.push_back( { z - 0.05f, z + 0.05f } );
        }
        s.m_posts.push_back( { ahead, z1 + 1.0f } );
    }
    buildShell( mb, s, detail );
}

void wheelWell( MeshBuilder &mb, Vector3 at, float r, Color lip, CarDetailE detail )
{
    if ( detail == CarDetailE::FAR ) return;
    const float side = at.x < 0.0f ? -1.0f : 1.0f;
    const int   n = detail == CarDetailE::PARKED ? 8 : 12;
    const Color dark{ 22, 22, 26, 255 };
    const size_t first = mb.vertexCount();
    auto         p = [&]( int i, float rad, float out )
    {
        const float a = PI * ( -0.04f + 1.08f * static_cast<float>( i ) / static_cast<float>( n ) );
        return Vector3{ at.x + side * out, at.y + std::sin( a ) * rad, at.z + std::cos( a ) * rad };
    };
    const float in = r + 0.075f, rim = r + 0.15f;
    for ( int i = 0; i < n; ++i )
    {
        mb.tri( { at.x + side * 0.018f, at.y, at.z }, p( i, in, 0.018f ), p( i + 1, in, 0.018f ), dark );
        mb.quad( p( i, in, 0.018f ), p( i + 1, in, 0.018f ), p( i + 1, in + 0.02f, 0.06f ), p( i, in + 0.02f, 0.06f ), lip,
                 Mat{ 0.0f, 0.4f } );
        mb.quad( p( i, in + 0.02f, 0.06f ), p( i + 1, in + 0.02f, 0.06f ), p( i + 1, rim, 0.004f ), p( i, rim, 0.004f ), lip,
                 Mat{ 0.0f, 0.4f } );
    }
    mb.smoothNormals( first, 50.0f );
}

void wingMirror( MeshBuilder &mb, Vector3 from, Vector3 to, CarDetailE detail )
{
    if ( detail == CarDetailE::FAR ) return;
    const Color dark{ 34, 34, 38, 255 };
    mb.limb( from, to, 0.022f, 0.022f, 5, dark, {}, 0 );
    mb.roundBox( to, { 0.05f, 0.15f, 0.07f }, 0.04f, dark, Mat{ 0.0f, 0.5f } );
}

void bigWheel( MeshBuilder &mb, Vector3 at, float r, Color rims, float width, CarDetailE detail )
{
    if ( detail == CarDetailE::FAR )
    {   // From afar: a tread of twelve flats, its outer face and a pale square for the rim.
        const Color tyre{ 20, 20, 22, 255 };
        const float out = at.x < 0.0f ? -width * 0.5f : width * 0.5f, k = r * 0.45f;
        auto        p = [&]( float x, int i )
        {
            const float a = 2.0f * PI * static_cast<float>( i ) / 12.0f;
            return Vector3{ at.x + x, at.y + r * std::sin( a ), at.z + r * std::cos( a ) };
        };
        for ( int i = 0; i < 12; ++i )
            mb.quad( p( -width * 0.5f, i ), p( width * 0.5f, i ), p( width * 0.5f, i + 1 ), p( -width * 0.5f, i + 1 ), tyre );
        for ( int i = 1; i < 11; ++i ) mb.tri( p( out, 0 ), p( out, i ), p( out, i + 1 ), tyre );
        const float x = at.x + out * 1.06f;
        mb.quad( { x, at.y - k, at.z }, { x, at.y, at.z + k }, { x, at.y + k, at.z }, { x, at.y, at.z - k }, rims );
        return;
    }
    const bool near = detail == CarDetailE::PLAYER || detail == CarDetailE::NEAR;
    placeWheel( mb, at, r, rims, 1, width, 6, near ? 20 : 14 );
}

}   // namespace sunstreak
