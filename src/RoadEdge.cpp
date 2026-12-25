/**
 * @file RoadEdge.cpp
 * @brief The geometry of guard rails, parapets and tunnel mouths.
 * @author Rene Weller
 */
#include "RoadEdge.h"

#include "Rng.h"

#include <algorithm>
#include <cmath>

namespace sunstreak
{

namespace
{

/**
 * @brief A colour made lighter or darker.
 * @param[in] c  the colour
 * @param[in] k  the factor
 * @return the result
 */
Color toned( Color c, float k )
{
    auto f = [k]( unsigned char v ) { return static_cast<unsigned char>( std::min( 255.0f, static_cast<float>( v ) * k ) ); };
    return Color{ f( c.r ), f( c.g ), f( c.b ), c.a };
}

/**
 * @brief A point of a rail's segment.
 * @param[in] r  the segment
 * @param[in] t  0..1 along it
 * @param[in] o  metres away from the road
 * @param[in] h  height
 * @return the point
 */
Vector3 spot( const EdgeRun &r, float t, float o, float h )
{
    return Vector3{ r.m_from.x + ( r.m_to.x - r.m_from.x ) * t + ( r.m_outA.x + ( r.m_outB.x - r.m_outA.x ) * t ) * o,
                    r.m_from.y + ( r.m_to.y - r.m_from.y ) * t + h,
                    r.m_from.z + ( r.m_to.z - r.m_from.z ) * t + ( r.m_outA.z + ( r.m_outB.z - r.m_outA.z ) * t ) * o };
}

/**
 * @brief A strip along the whole segment between two points of the rail's cross section.
 * @param[in,out] m       where to
 * @param[in]     r       the segment
 * @param[in]     o0      first point: away from the road
 * @param[in]     h0      and its height
 * @param[in]     o1      second point
 * @param[in]     h1      and its height
 * @param[in]     col     colour
 * @param[in]     gloss   0..1 how shiny
 */
void strip( MeshBuilder &m, const EdgeRun &r, float o0, float h0, float o1, float h1, Color col, float gloss = 0.0f )
{
    m.quad( spot( r, 0.0f, o0, h0 ), spot( r, 1.0f, o0, h0 ), spot( r, 1.0f, o1, h1 ), spot( r, 0.0f, o1, h1 ), col,
            Mat{ 0.0f, gloss } );
}

/**
 * @brief The road's face, the near end and the top of a post or stone, between two heights.
 * @param[in,out] m     where to
 * @param[in]     r     the segment
 * @param[in]     t     0..1 where its middle stands
 * @param[in]     len   half its length along the road, as a share of the segment
 * @param[in]     o     its face towards the road
 * @param[in]     deep  its depth
 * @param[in]     low   from this height
 * @param[in]     high  to this one
 * @param[in]     col   colour
 * @param[in]     cap   draw its top too
 */
void block( MeshBuilder &m, const EdgeRun &r, float t, float len, float o, float deep, float low, float high, Color col,
            bool cap )
{
    const float a = t - len, b = t + len;
    m.quad( spot( r, a, o, low ), spot( r, b, o, low ), spot( r, b, o, high ), spot( r, a, o, high ), col );
    m.quad( spot( r, a, o + deep, low ), spot( r, a, o, low ), spot( r, a, o, high ), spot( r, a, o + deep, high ),
            toned( col, 0.85f ) );
    if ( cap )
        m.quad( spot( r, a, o, high ), spot( r, b, o, high ), spot( r, b, o + deep, high ), spot( r, a, o + deep, high ),
                toned( col, 1.08f ) );
}

/**
 * @brief An upright square post as a box.
 * @param[in,out] m     where to
 * @param[in]     r     the segment
 * @param[in]     t     0..1 where
 * @param[in]     o     away from the road
 * @param[in]     half  half its width
 * @param[in]     high  its height
 * @param[in]     col   colour
 */
void post( MeshBuilder &m, const EdgeRun &r, float t, float o, float half, float high, Color col )
{
    const Vector3 base = spot( r, t, o, 0.0f );
    m.box( Vector3{ base.x, base.y + high * 0.5f, base.z }, Vector3{ half, high * 0.5f, half }, col );
}

/**
 * @brief The data's colour, or the kind's own.
 * @param[in] given  the data's
 * @param[in] own    the kind's
 * @return the colour
 */
Color pick( Color given, Color own )
{
    return given.a ? given : own;
}

}   // namespace

bool guardFitsMotorway( GuardE type )
{
    return type == GuardE::NONE || type == GuardE::BEAM || type == GuardE::DOUBLE || type == GuardE::TUBE ||
           type == GuardE::CABLE || type == GuardE::BOXBEAM || type == GuardE::CONCRETE;
}

void buildGuard( MeshBuilder &m, const EdgeRun &r, GuardE type, Color main, Color trim )
{
    switch ( type )
    {
    case GuardE::DOUBLE:
    {
        const Color steel = pick( main, { 176, 180, 190, 255 } );
        strip( m, r, 0.0f, 0.62f, 0.0f, 0.98f, steel, 0.6f );
        strip( m, r, 0.12f, 0.98f, 0.0f, 0.98f, toned( steel, 0.8f ) );
        strip( m, r, 0.0f, 0.12f, 0.0f, 0.44f, toned( steel, 0.85f ), 0.6f );
        strip( m, r, 0.12f, 0.44f, 0.0f, 0.44f, toned( steel, 0.7f ) );
        post( m, r, 0.0f, 0.15f, 0.07f, 0.96f, pick( trim, { 120, 124, 132, 255 } ) );
        break;
    }
    case GuardE::TUBE:
    {
        const Color pipe = pick( main, { 232, 234, 232, 255 } );
        for ( float h : { 0.38f, 0.66f, 0.94f } )
            m.tube( spot( r, 0.0f, 0.0f, h ), spot( r, 1.0f, 0.0f, h ), 0.065f, 4, pipe );
        post( m, r, 0.0f, 0.1f, 0.07f, 1.02f, pick( trim, pipe ) );
        break;
    }
    case GuardE::CABLE:
    {
        const Color wire = pick( main, { 190, 196, 204, 255 } ), stake = pick( trim, { 214, 216, 214, 255 } );
        for ( float h : { 0.45f, 0.62f, 0.79f, 0.96f } ) strip( m, r, 0.0f, h, 0.0f, h + 0.045f, wire, 0.7f );
        for ( float t : { 0.0f, 0.5f } ) post( m, r, t, 0.05f, 0.045f, 1.08f, stake );
        break;
    }
    case GuardE::WOOD:
    {
        const Color timber = pick( main, { 138, 98, 62, 255 } );
        const Color beam = toned( timber, r.m_index % 2 == 0 ? 1.0f : 0.9f );
        strip( m, r, 0.0f, 0.42f, 0.0f, 0.82f, beam );
        strip( m, r, 0.0f, 0.82f, 0.2f, 0.82f, toned( beam, 1.15f ) );
        strip( m, r, 0.2f, 0.82f, 0.2f, 0.42f, toned( beam, 0.75f ) );
        post( m, r, 0.0f, 0.3f, 0.12f, 0.92f, pick( trim, toned( timber, 0.7f ) ) );
        break;
    }
    case GuardE::BOXBEAM:
    {
        const Color steel = pick( main, { 132, 112, 100, 255 } );
        strip( m, r, 0.0f, 0.55f, 0.0f, 0.78f, steel, 0.5f );
        strip( m, r, 0.0f, 0.78f, 0.2f, 0.78f, toned( steel, 1.15f ) );
        strip( m, r, 0.2f, 0.78f, 0.2f, 0.55f, toned( steel, 0.75f ) );
        strip( m, r, 0.0f, 0.55f, 0.2f, 0.55f, toned( steel, 0.6f ) );
        post( m, r, 0.0f, 0.14f, 0.05f, 0.56f, pick( trim, toned( steel, 0.7f ) ) );
        break;
    }
    case GuardE::CONCRETE:
    {
        const Color concrete = pick( main, { 196, 194, 186, 255 } );
        strip( m, r, -0.18f, 0.0f, -0.12f, 0.25f, toned( concrete, 0.85f ) );
        strip( m, r, -0.12f, 0.25f, 0.06f, 0.8f, concrete );
        strip( m, r, 0.06f, 0.8f, 0.24f, 0.8f, toned( concrete, 1.1f ) );
        strip( m, r, 0.24f, 0.8f, 0.42f, 0.0f, toned( concrete, 0.75f ) );
        if ( trim.a ) strip( m, r, -0.01f, 0.56f, 0.04f, 0.72f, trim );   // a painted band
        break;
    }
    case GuardE::STONES:
    {
        const Color stone = pick( main, { 236, 234, 226, 255 } ), cap = pick( trim, stone );
        for ( float t : { 0.12f, 0.62f } )
        {
            block( m, r, t, 0.07f, 0.0f, 0.4f, 0.0f, 0.42f, stone, false );
            block( m, r, t, 0.07f, 0.0f, 0.4f, 0.42f, 0.68f, cap, true );
        }
        break;
    }
    case GuardE::BOLLARDS:
    {
        const Color paint = pick( main, { 206, 52, 46, 255 } ), ground = pick( trim, { 236, 234, 228, 255 } );
        for ( float t : { 0.1f, 0.6f } )
        {
            block( m, r, t, 0.028f, 0.0f, 0.28f, 0.0f, 0.34f, paint, false );
            block( m, r, t, 0.028f, 0.0f, 0.28f, 0.34f, 0.68f, ground, false );
            block( m, r, t, 0.028f, 0.0f, 0.28f, 0.68f, 1.02f, paint, true );
        }
        break;
    }
    case GuardE::WALL:
    {
        const Color    stone = pick( main, { 150, 140, 124, 255 } ), top = pick( trim, toned( stone, 1.15f ) );
        const uint64_t h = hash64( static_cast<uint64_t>( r.m_index ) * 0x9E3779B97F4A7C15ull + 5 );
        float          t = 0.0f;
        for ( int k = 0; k < 3; ++k )
        {   // three stones of the face, each of its own tone
            const float next = k == 2 ? 1.0f : t + 0.26f + 0.01f * static_cast<float>( ( h >> ( 8 * k ) ) % 15 );
            const Color tone = toned( stone, 0.82f + 0.02f * static_cast<float>( ( h >> ( 8 * k + 4 ) ) % 15 ) );
            m.quad( spot( r, t, 0.0f, 0.0f ), spot( r, next, 0.0f, 0.0f ), spot( r, next, 0.0f, 0.7f ),
                    spot( r, t, 0.0f, 0.7f ), tone );
            t = next;
        }
        strip( m, r, -0.04f, 0.7f, -0.04f, 0.84f, toned( top, 0.95f ) );
        strip( m, r, -0.04f, 0.84f, 0.4f, 0.84f, top );
        strip( m, r, 0.4f, 0.84f, 0.4f, 0.0f, toned( stone, 0.7f ) );
        block( m, r, 0.3f, 0.09f, 0.0f, 0.36f, 0.84f, 1.02f, toned( top, 0.9f ), true );
        break;
    }
    case GuardE::ROLLER:
    {
        const Color roller = pick( main, { 244, 176, 26, 255 } ), steel = pick( trim, { 150, 156, 166, 255 } );
        strip( m, r, 0.1f, 0.34f, 0.1f, 0.44f, steel, 0.5f );
        strip( m, r, 0.1f, 0.92f, 0.1f, 1.02f, steel, 0.5f );
        for ( float t : { 0.17f, 0.5f, 0.83f } )
        {
            const Vector3 base = spot( r, t, 0.05f, 0.45f );
            m.box( Vector3{ base.x, base.y + 0.23f, base.z }, Vector3{ 0.17f, 0.23f, 0.17f }, roller );
        }
        break;
    }
    case GuardE::STEEL:
    {
        const Color paint = pick( main, { 70, 110, 100, 255 } );
        strip( m, r, 0.0f, 0.98f, 0.0f, 1.14f, paint, 0.5f );
        strip( m, r, 0.0f, 1.14f, 0.12f, 1.14f, toned( paint, 1.15f ) );
        strip( m, r, 0.02f, 0.56f, 0.02f, 0.64f, paint );
        strip( m, r, 0.02f, 0.14f, 0.02f, 0.22f, paint );
        for ( float t : { 0.0f, 0.5f } ) post( m, r, t, 0.08f, 0.06f, 1.1f, pick( trim, paint ) );
        break;
    }
    case GuardE::BALUSTRADE:
    {
        const Color stone = pick( main, { 228, 224, 214, 255 } ), pier = pick( trim, stone );
        strip( m, r, 0.0f, 0.0f, 0.0f, 0.22f, toned( stone, 0.9f ) );
        strip( m, r, 0.0f, 0.86f, 0.0f, 1.08f, stone );
        strip( m, r, 0.0f, 1.08f, 0.3f, 1.08f, toned( stone, 1.1f ) );
        for ( float t : { 0.28f, 0.45f, 0.62f, 0.79f, 0.96f } )
            m.quad( spot( r, t - 0.035f, 0.06f, 0.22f ), spot( r, t + 0.035f, 0.06f, 0.22f ),
                    spot( r, t + 0.035f, 0.06f, 0.86f ), spot( r, t - 0.035f, 0.06f, 0.86f ), toned( stone, 0.95f ) );
        post( m, r, 0.07f, 0.12f, 0.17f, 1.24f, pier );
        break;
    }
    default:
    {   // the steel beam
        const Color steel = pick( main, { 176, 180, 190, 255 } );
        strip( m, r, 0.0f, 0.45f, 0.0f, 0.82f, steel, 0.6f );
        strip( m, r, 0.12f, 0.82f, 0.0f, 0.82f, toned( steel, 0.8f ) );
        const Vector3 base = spot( r, 0.0f, 0.15f, 0.0f );
        m.box( Vector3{ base.x, base.y + 0.4f, base.z }, Vector3{ 0.07f, 0.4f, 0.07f },
               pick( trim, { 120, 124, 132, 255 } ) );
        break;
    }
    }
}

Color portalColour( PortalE type, Color colour )
{
    static const Color own[] = { { 172, 170, 162, 255 }, { 182, 164, 136, 255 }, { 112, 104, 98, 255 },
                                 { 204, 204, 198, 255 }, { 196, 54, 42, 255 },   { 128, 90, 56, 255 } };
    static_assert( sizeof( own ) / sizeof( own[0] ) == static_cast<size_t>( PortalE::COUNT ) );
    return pick( colour, own[static_cast<size_t>( type )] );
}

void buildPortal( MeshBuilder &m, const PortalSite &s, PortalE type, Color colour )
{
    const float wx = s.m_half, ex = s.m_edge, top = s.m_top;
    const Color own = portalColour( type, colour );
    auto        p = [&]( float l, float h, float out )
    {
        const Vector3 v = s.m_at( l, h );
        return Vector3{ v.x + s.m_out.x * out, v.y, v.z + s.m_out.z * out };
    };
    auto rect = [&]( float l0, float l1, float h0, float h1, float out, Color col )
    { m.quad( p( l0, h0, out ), p( l1, h0, out ), p( l1, h1, out ), p( l0, h1, out ), col ); };
    // The wall round the mouth up to a height, out to a width, in one colour; the hillside takes the rest.
    auto face = [&]( float wide, float high, Color col, Color rest )
    {
        for ( float side : { -1.0f, 1.0f } )
        {
            rect( side * wx, side * wide, 0.0f, high, 0.0f, col );
            if ( wide < ex ) rect( side * wide, side * ex, 0.0f, high, 0.0f, rest );
            m.tri( p( side * wx, 5.0f, 0.0f ), p( side * wx * 0.55f, 7.2f, 0.0f ), p( side * wx, 7.2f, 0.0f ), col );
        }
        rect( -wx, wx, 7.2f, high, 0.0f, col );
        if ( high < top ) rect( -ex, ex, high, top, 0.0f, rest );
    };
    switch ( type )
    {
    case PortalE::ARCH:
    {
        const Color hill = toned( s.m_slope, 0.8f );
        const float wide = std::min( ex, wx + 3.6f );
        face( wide, 10.4f, own, hill );
        for ( float side : { -1.0f, 1.0f } )
        {
            for ( float h : { 2.0f, 4.0f, 6.0f, 8.6f } )   // the courses of the stones
                rect( side * ( wx + ( h < 7.0f ? 1.2f : 0.0f ) ), side * wide, h, h + 0.12f, 0.03f, toned( own, 0.72f ) );
            rect( side * wx, side * ( wx + 1.2f ), 0.0f, 3.6f, 0.3f, toned( own, 1.2f ) );
            // The wing wall, coming down towards the road.
            m.quad( p( side * wide, 0.0f, 0.0f ), p( side * ( wide + 0.8f ), 0.0f, 7.0f ),
                    p( side * ( wide + 0.8f ), 1.2f, 7.0f ), p( side * wide, 6.6f, 0.0f ), toned( own, 0.9f ) );
            m.quad( p( side * wide, 6.6f, 0.0f ), p( side * ( wide + 0.8f ), 1.2f, 7.0f ),
                    p( side * ( wide + 1.4f ), 1.2f, 7.0f ), p( side * ( wide + 0.6f ), 6.6f, 0.0f ), toned( own, 1.25f ) );
        }
        constexpr int Stones = 11;
        for ( int k = 0; k < Stones; ++k )
        {
            const float a = 3.14159f * static_cast<float>( k ) / Stones, b = 3.14159f * static_cast<float>( k + 1 ) / Stones;
            auto        arc = [&]( float th, float grow )
            { return p( -std::cos( th ) * ( wx + grow ), 3.6f + std::sin( th ) * ( 4.1f + grow ), 0.3f ); };
            m.quad( arc( a, 0.0f ), arc( b, 0.0f ), arc( b, 1.2f ), arc( a, 1.2f ), toned( own, k % 2 == 0 ? 1.22f : 0.95f ) );
        }
        rect( -0.55f, 0.55f, 7.5f, 9.4f, 0.45f, toned( own, 1.35f ) );   // the keystone
        rect( -wide, wide, 10.4f, 11.0f, 0.35f, toned( own, 1.15f ) );   // and the coping
        break;
    }
    case PortalE::ROCK:
    {
        const float xs[] = { -ex, -wx - 2.5f, -wx, -wx * 0.55f, 0.0f, wx * 0.55f, wx, wx + 2.5f, ex };
        const float ys[] = { 0.0f, 3.0f, 5.0f, 7.2f, 10.5f, top };
        auto        rough = [&]( int i, int k )
        {
            const Vector3  v = s.m_at( 0.0f, 0.0f );
            const uint64_t h = hash64( static_cast<uint64_t>( i * 31 + k * 977 ) +
                                       static_cast<uint64_t>( std::llround( std::abs( v.x + v.z ) ) ) * 7919 );
            const bool     mouth = std::abs( xs[i] ) <= wx && ys[k] <= 7.2f;
            const float    out = mouth ? 0.0f : static_cast<float>( h % 100 ) * 0.026f;
            // Away from the mouth the corners wander; at its rim they stay, so that the tube keeps its size.
            const float dx = std::abs( xs[i] ) > wx && i > 0 && i < 8 ? static_cast<float>( ( h >> 8 ) % 100 ) * 0.02f - 1.0f
                                                                      : 0.0f;
            const float dy = ys[k] > 7.2f && ys[k] < top ? static_cast<float>( ( h >> 16 ) % 100 ) * 0.025f - 1.0f : 0.0f;
            return p( xs[i] + dx, ys[k] + dy, out );
        };
        auto tone = [&]( int i, int k )
        {
            const float t = 0.72f + 0.06f * static_cast<float>( hash64( static_cast<uint64_t>( i * 13 + k * 57 + 3 ) ) % 9 );
            const bool  far = i == 0 || i == 7 || k == 4;
            return toned( far ? s.m_slope : own, far ? std::min( t, 0.95f ) : t );
        };
        for ( int i = 0; i < 8; ++i )
            for ( int k = 0; k < 5; ++k )
            {
                if ( i >= 2 && i < 6 && k < 3 ) continue;   // the mouth
                m.tri( rough( i, k ), rough( i + 1, k ), rough( i + 1, k + 1 ), tone( i, k ) );
                m.tri( rough( i, k ), rough( i + 1, k + 1 ), rough( i, k + 1 ), toned( tone( i, k ), 0.85f ) );
            }
        for ( float side : { -1.0f, 1.0f } )
            m.tri( p( side * wx, 5.0f, 0.0f ), p( side * wx * 0.55f, 7.2f, 0.0f ), p( side * wx, 7.2f, 0.0f ),
                   toned( own, 0.8f ) );
        break;
    }
    case PortalE::COLLAR:
    {
        const Color hill = toned( s.m_slope, 0.85f );
        face( ex, top, hill, hill );
        const float in[6][2] = { { -wx, 0.0f },       { -wx, 5.0f }, { -wx * 0.55f, 7.2f },
                                 { wx * 0.55f, 7.2f }, { wx, 5.0f },  { wx, 0.0f } };
        const float around[6][2] = { { -wx - 0.9f, 0.0f },     { -wx - 0.9f, 5.4f }, { -wx * 0.55f - 0.4f, 8.3f },
                                     { wx * 0.55f + 0.4f, 8.3f }, { wx + 0.9f, 5.4f },  { wx + 0.9f, 0.0f } };
        auto reach = []( float h ) { return 1.5f + 6.5f * std::max( 0.0f, 1.0f - h / 9.0f ); };   // cut aslant
        for ( int k = 0; k < 5; ++k )
        {
            const float *a = in[k], *b = in[k + 1], *c = around[k], *d = around[k + 1];
            m.quad( p( a[0], a[1], 0.0f ), p( b[0], b[1], 0.0f ), p( b[0], b[1], reach( b[1] ) ),
                    p( a[0], a[1], reach( a[1] ) ), toned( own, 0.62f ) );
            m.quad( p( c[0], c[1], 0.0f ), p( d[0], d[1], 0.0f ), p( d[0], d[1], reach( d[1] ) ),
                    p( c[0], c[1], reach( c[1] ) ), toned( own, k == 2 ? 1.05f : 0.9f ) );
            m.quad( p( a[0], a[1], reach( a[1] ) ), p( b[0], b[1], reach( b[1] ) ), p( d[0], d[1], reach( d[1] ) ),
                    p( c[0], c[1], reach( c[1] ) ), toned( own, 1.15f ) );
        }
        break;
    }
    case PortalE::PAINTED:
    {
        const Color plaster = { 214, 208, 196, 255 }, hill = toned( s.m_slope, 0.8f );
        const float wide = std::min( ex, wx + 3.0f );
        face( wide, 12.0f, plaster, hill );
        for ( float side : { -1.0f, 1.0f } ) rect( side * wx, side * ( wx + 1.3f ), 0.0f, 7.4f, 0.25f, own );
        rect( -wide, wide, 7.4f, 10.4f, 0.2f, own );
        const int tiles = 9;
        for ( int k = 0; k < tiles; ++k )
        {
            const float x = -wide + ( static_cast<float>( k ) + 0.5f ) * 2.0f * wide / tiles;
            rect( x - 0.45f, x + 0.45f, 8.4f, 9.4f, 0.24f, k % 2 == 0 ? plaster : Color{ 232, 180, 60, 255 } );
        }
        // A tiled eave over the band.
        m.quad( p( -wide - 0.6f, 11.6f, 0.1f ), p( wide + 0.6f, 11.6f, 0.1f ), p( wide + 0.6f, 10.4f, 1.8f ),
                p( -wide - 0.6f, 10.4f, 1.8f ), toned( own, 0.7f ) );
        rect( -wide - 0.6f, wide + 0.6f, 10.2f, 10.5f, 1.8f, Color{ 232, 180, 60, 255 } );
        break;
    }
    case PortalE::TIMBER:
    {
        const Color hill = toned( s.m_slope, 0.8f );
        face( ex, top, hill, hill );
        for ( float side : { -1.0f, 1.0f } )
            for ( float off : { 0.45f, 2.4f } ) rect( side * ( wx + off - 0.45f ), side * ( wx + off + 0.45f ), 0.0f, 8.4f, 0.5f, own );
        for ( int k = 0; k < 3; ++k )   // the logs over the mouth
            rect( -wx - 3.2f, wx + 3.2f, 7.3f + 0.75f * static_cast<float>( k ), 7.95f + 0.75f * static_cast<float>( k ),
                  0.7f - 0.1f * static_cast<float>( k ), toned( own, k == 1 ? 0.8f : 1.1f ) );
        for ( int k = 0; k < 14; ++k )   // planks above, their ends uneven
        {
            const float w = ( 2.0f * wx + 5.0f ) / 14.0f, x = -wx - 2.5f + w * static_cast<float>( k );
            rect( x, x + w * 0.88f, 9.5f, 11.0f + 0.25f * static_cast<float>( k % 3 ), 0.35f,
                  toned( own, k % 2 == 0 ? 0.92f : 0.72f ) );
        }
        break;
    }
    default:
    {   // the concrete face with its bar
        face( ex, top, own, own );
        rect( -wx - 0.6f, wx + 0.6f, 7.2f, 8.2f, 0.0f, toned( own, 0.7f ) );
        break;
    }
    }
}

}   // namespace sunstreak
