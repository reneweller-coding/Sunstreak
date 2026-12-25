/**
 * @file RailBake.cpp
 * @brief The geometry of a ground line beside the road.
 * @author Rene Weller
 */
#include "RailBake.h"

#include "Rng.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace sunstreak
{

namespace
{

constexpr float BedTop = 0.65f;       ///< the ballast's top over the road's plane
constexpr float BedFoot = -0.4f;      ///< and its foot, a little under the levelled land
constexpr float MoundHeight = 10.0f;  ///< the mound over a tunnel mouth
constexpr float MoundHalf = 16.0f;    ///< and half its width
constexpr float MouthHeight = 6.6f;   ///< a tunnel mouth, over the road's plane

constexpr Color Ballast = { 164, 156, 146, 255 };     ///< crushed stone
constexpr Color RustSteel = { 122, 82, 58, 255 };     ///< a rail's side
constexpr Color BrightSteel = { 206, 208, 212, 255 }; ///< its running face
constexpr Color Sleeper = { 74, 58, 46, 255 };        ///< wooden sleepers
constexpr Color Concrete = { 206, 202, 192, 255 };    ///< and those of concrete, where the line has two tracks
constexpr Color Girder = { 96, 92, 90, 255 };         ///< a small bridge's steel
constexpr Color Pier = { 150, 146, 138, 255 };        ///< and its concrete
constexpr Color Mast = { 112, 116, 118, 255 };        ///< galvanised masts
constexpr Color Wire = { 48, 48, 52, 255 };           ///< the wires
constexpr Color Stone = { 140, 132, 118, 255 };       ///< the walls of a tunnel mouth
constexpr Color Dark = { 20, 18, 18, 255 };           ///< the dark inside

/** @brief The two cross-sections of a segment and the line's middle at each. */
struct Span
{
    const RailBakeSite *m_site;   ///< what it is built with
    float               m_l0;     ///< the middle at the segment's start
    float               m_l1;     ///< and at its end

    /**
     * @brief A point of the line's cross-section.
     * @param[in] end  0 the segment's start, 1 its end
     * @param[in] off  metres right of the line's middle
     * @param[in] h    over the road's plane
     * @return the point
     */
    Vector3 at( int end, float off, float h ) const { return m_site->m_at( m_site->m_j + end, ( end ? m_l1 : m_l0 ) + off, h ); }

    /**
     * @brief A strip along the line, seen from above: between two offsets at two heights.
     * @param[in,out] m    where to
     * @param[in]     a    the left offset
     * @param[in]     ha   its height
     * @param[in]     b    the right offset
     * @param[in]     hb   its height
     * @param[in]     col  colour
     */
    void strip( MeshBuilder &m, float a, float ha, float b, float hb, Color col ) const
    {
        m.quad( at( 0, a, ha ), at( 0, b, hb ), at( 1, b, hb ), at( 1, a, ha ), col );
    }

    /**
     * @brief A strip seen from both sides.
     * @param[in,out] m    where to
     * @param[in]     a    one offset
     * @param[in]     ha   its height
     * @param[in]     b    the other
     * @param[in]     hb   its height
     * @param[in]     col  colour
     */
    void both( MeshBuilder &m, float a, float ha, float b, float hb, Color col ) const
    {
        strip( m, a, ha, b, hb, col );
        strip( m, b, hb, a, ha, col );
    }
};

/**
 * @brief A quad seen from both sides.
 * @param[in,out] m    where to
 * @param[in]     a    first corner
 * @param[in]     b    second
 * @param[in]     c    third
 * @param[in]     d    fourth
 * @param[in]     col  colour
 */
void twoFaced( MeshBuilder &m, Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color col )
{
    m.quad( a, b, c, d, col );
    m.quad( d, c, b, a, col );
}

/**
 * @brief A tunnel mouth across the line: the hill's face, a stone frame and the dark inside.
 * @param[in] span    the segment
 * @param[in] end     which cross-section it stands at
 * @param[in] out     +1: it opens along the road, -1: against it
 * @param[in] half    half the width of the hill's face
 * @param[in] height  and its height
 */
void mouth( const Span &span, int end, float out, float half, float height )
{
    const RailBakeSite &site = *span.m_site;
    MeshBuilder        &m = *site.m_props;
    const float         w = railHalfWidth( *site.m_line ) + 0.5f;
    const Vector3       fwd = Vector3Normalize( Vector3Subtract( span.at( 1, 0.0f, 0.0f ), span.at( 0, 0.0f, 0.0f ) ) );
    auto                p = [&]( float off, float h, float proud )
    { return Vector3Add( span.at( end, off, h ), Vector3Scale( fwd, out * proud ) ); };
    const Color face = lerpColor( site.m_green, Stone, 0.25f );
    // The face of the hill, rounded off above.
    const std::array<Vector2, 7> ring = { { { -half, BedFoot - 0.6f }, { -half * 0.72f, height * 0.6f },
                                            { -half * 0.4f, height * 0.9f }, { 0.0f, height }, { half * 0.4f, height * 0.9f },
                                            { half * 0.72f, height * 0.6f }, { half, BedFoot - 0.6f } } };
    for ( size_t k = 0; k + 1 < ring.size(); ++k )
        twoFaced( m, p( ring[k].x, BedFoot - 0.6f, 0.0f ), p( ring[k].x, ring[k].y, 0.0f ),
                  p( ring[k + 1].x, ring[k + 1].y, 0.0f ), p( ring[k + 1].x, BedFoot - 0.6f, 0.0f ), face );
    // The stone wall round the mouth, and the mouth itself.
    const float ww = std::min( w + 1.6f, half - 0.5f ), top = MouthHeight + 1.2f;
    twoFaced( m, p( -ww, BedFoot, 0.12f ), p( -ww, top, 0.12f ), p( ww, top, 0.12f ), p( ww, BedFoot, 0.12f ), Stone );
    twoFaced( m, p( -ww - 0.3f, top, 0.2f ), p( -ww - 0.3f, top + 0.45f, 0.2f ), p( ww + 0.3f, top + 0.45f, 0.2f ),
              p( ww + 0.3f, top, 0.2f ), scaleColor( Stone, 1.15f ) );
    twoFaced( m, p( -w, BedTop, 0.2f ), p( -w, MouthHeight - 1.6f, 0.2f ), p( w, MouthHeight - 1.6f, 0.2f ),
              p( w, BedTop, 0.2f ), Dark );
    twoFaced( m, p( -w, MouthHeight - 1.6f, 0.2f ), p( -w * 0.55f, MouthHeight, 0.2f ), p( w * 0.55f, MouthHeight, 0.2f ),
              p( w, MouthHeight - 1.6f, 0.2f ), Dark );
}

/**
 * @brief A piece of the mound over a tunnel mouth: highest at its face, sinking to nothing behind.
 * @param[in] span  the segment
 * @param[in] u0    how far behind the face the segment's start lies
 * @param[in] u1    and its end
 */
void mound( const Span &span, float u0, float u1 )
{
    const RailBakeSite &site = *span.m_site;
    MeshBuilder        &m = *site.m_props;
    static const float  Across[7] = { -1.0f, -0.72f, -0.4f, 0.0f, 0.4f, 0.72f, 1.0f };
    static const float  Up[7] = { 0.0f, 0.6f, 0.9f, 1.0f, 0.9f, 0.6f, 0.0f };
    auto                point = [&]( int end, int k )
    {
        const float u = clampf( ( end ? u1 : u0 ) / static_cast<float>( LineMound ), 0.0f, 1.0f );
        const float half = std::min( MoundHalf, std::max( 6.0f, std::abs( end ? span.m_l1 : span.m_l0 ) - 12.0f ) );
        const float off = Across[k] * half * ( 1.0f - 0.35f * u * u );
        const float foot = std::min( BedFoot, site.m_land( site.m_j + end, ( end ? span.m_l1 : span.m_l0 ) + off ) - 0.2f );
        return span.at( end, off, Up[k] > 0.0f ? MoundHeight * Up[k] * ( 1.0f - u * u ) : foot - 0.4f );
    };
    for ( int k = 0; k < 6; ++k )
    {
        const float tone = ( ( site.m_j + k ) % 3 == 0 ) ? 0.9f : k == 2 || k == 3 ? 1.06f : 0.96f;
        twoFaced( m, point( 0, k ), point( 0, k + 1 ), point( 1, k + 1 ), point( 1, k ), scaleColor( site.m_green, tone ) );
    }
}

}   // namespace

void bakeRailSegment( const RailBakeSite &site )
{
    const RailStretch &line = *site.m_line;
    const Track       &track = *site.m_track;
    const long         j = site.m_j;
    const double       s0 = static_cast<double>( j ) * SegmentLength, s1 = s0 + SegmentLength;
    if ( s1 <= line.m_from - LineMound || s0 >= line.m_to + LineMound ) return;
    const Span span{ &site, railLateral( track, line, s0 ), railLateral( track, line, s1 ) };
    const float     w = railHalfWidth( line );
    const bool      tunnel = track.segment( j ).m_flags & SEG_TUNNEL;
    // Where the road goes through a hill the line goes into it as well.
    if ( tunnel )
    {
        if ( s0 >= line.m_from && s0 < line.m_to )
        {
            if ( !( track.segment( j - 1 ).m_flags & SEG_TUNNEL ) ) mouth( span, 0, -1.0f, w + 9.0f, 15.0f );
            if ( !( track.segment( j + 1 ).m_flags & SEG_TUNNEL ) ) mouth( span, 1, 1.0f, w + 9.0f, 15.0f );
        }
        return;
    }
    // The mounds, their faces at the two ends of the line.
    const float half = std::min( MoundHalf, std::max( 6.0f, std::abs( span.m_l0 ) - 12.0f ) );
    if ( s0 < line.m_from )
    {
        mound( span, static_cast<float>( line.m_from - s0 ), static_cast<float>( line.m_from - s1 ) );
        if ( s1 >= line.m_from ) mouth( span, 1, 1.0f, half, MoundHeight );
    }
    if ( s1 > line.m_to )
    {
        mound( span, static_cast<float>( s0 - line.m_to ), static_cast<float>( s1 - line.m_to ) );
        if ( s0 <= line.m_to ) mouth( span, 0, -1.0f, half, MoundHeight );
    }
    if ( s1 <= line.m_from || s0 >= line.m_to ) return;

    const TrainLine &own = trainLines()[static_cast<size_t>( line.m_line )];
    MeshBuilder     &m = *site.m_props;
    const float      drop = BedTop - ( site.m_land( j, span.m_l0 ) );
    const bool       girder = drop > 2.2f;
    const Color      stones = scaleColor( Ballast, ( j % 2 ) ? 1.0f : 0.95f );
    span.strip( m, -w, BedTop, w, BedTop, stones );
    for ( float side : { -1.0f, 1.0f } )
    {
        if ( girder )
            span.both( m, side * w, BedTop, side * w, BedTop - 1.4f, Girder );
        else
        {
            const float knee = BedTop - 0.45f;
            span.both( m, side * w, BedTop, side * ( w + 0.45f ), knee, scaleColor( stones, 0.96f ) );
            span.both( m, side * ( w + 0.45f ), knee, side * ( w + 1.0f ), BedFoot, scaleColor( stones, 0.8f ) );
        }
    }
    if ( girder )
    {
        span.both( m, -w, BedTop - 1.4f, w, BedTop - 1.4f, scaleColor( Girder, 0.7f ) );
        if ( j % 4 == 0 )
        {
            const float foot = site.m_land( j, span.m_l0 ) - 0.5f, high = BedTop - 1.4f;
            const Vector3 mid = span.at( 0, 0.0f, ( foot + high ) * 0.5f );
            if ( high > foot ) m.box( mid, Vector3{ 0.9f, ( high - foot ) * 0.5f, 0.9f }, Pier );
        }
    }
    // The tracks: two rails each, and up close their sleepers.
    const float gauge = own.m_narrow ? 0.52f : 0.75f, gap = own.m_single ? 0.0f : LineTrackGap * 0.5f;
    for ( int track2 = 0; track2 < ( own.m_single ? 1 : 2 ); ++track2 )
    {
        const float mid = track2 ? gap : -gap;
        for ( float r : { mid - gauge, mid + gauge } )
        {
            // The worn running face reaches a little down the rail's side: that is what is seen from the road.
            span.strip( m, r - 0.06f, LineRailTop, r + 0.06f, LineRailTop, BrightSteel );
            for ( float e : { -0.06f, 0.06f } )
            {
                span.both( m, r + e, LineRailTop - 0.06f, r + e, LineRailTop, BrightSteel );
                span.both( m, r + e, BedTop, r + e, LineRailTop - 0.06f, RustSteel );
            }
        }
        for ( int k = 0; k < 4; ++k )
        {
            const float t0 = static_cast<float>( k ) * 0.25f + 0.05f, t1 = t0 + 0.07f;
            auto        p = [&]( float t, float off )
            { return Vector3Lerp( span.at( 0, off, BedTop + 0.06f ), span.at( 1, off, BedTop + 0.06f ), t ); };
            const float a = mid - gauge - 0.45f, b = mid + gauge + 0.45f;
            const Color wood = own.m_single ? Sleeper : Concrete;
            site.m_near->quad( p( t0, a ), p( t0, b ), p( t1, b ), p( t1, a ), wood );
            // The sleeper's end on the road's side, sticking out of the stones.
            const float end = line.m_side > 0.0f ? a : b;
            Vector3     e0 = p( t0, end ), e1 = p( t1, end ), f0 = e0, f1 = e1;
            f0.y -= 0.16f, f1.y -= 0.16f;
            twoFaced( *site.m_near, e0, e1, f1, f0, scaleColor( wood, 0.85f ) );
        }
    }
    const float out = line.m_side * ( w + 0.45f );
    // The overhead line: a mast every 50 m, an arm over the tracks, the wires on to the next.
    if ( own.m_wires )
    {
        for ( int track2 = 0; track2 < ( own.m_single ? 1 : 2 ); ++track2 )
        {
            const float mid = track2 ? gap : -gap;
            span.both( m, mid, 5.55f, mid, 5.62f, Wire );
            span.both( m, mid + 0.02f, 6.25f, mid + 0.02f, 6.29f, Wire );
        }
        if ( j % 10 == 5 )
        {
            m.box( span.at( 0, out, 3.35f ), Vector3{ 0.1f, 3.1f, 0.1f }, Mast );
            const float far = line.m_side * -( gap + 0.3f );
            span.m_site->m_props->quad( span.at( 0, std::min( out, far ), 6.35f ), span.at( 0, std::max( out, far ), 6.35f ),
                                        span.at( 0, std::max( out, far ), 6.2f ), span.at( 0, std::min( out, far ), 6.2f ),
                                        Mast );
            span.m_site->m_props->quad( span.at( 0, std::min( out, far ), 6.2f ), span.at( 0, std::max( out, far ), 6.2f ),
                                        span.at( 0, std::max( out, far ), 6.35f ), span.at( 0, std::min( out, far ), 6.35f ),
                                        Mast );
        }
    }
    // Now and then a signal, a relay hut, a kilometre post.
    const uint64_t h = hash64( track.seed() * 881 + static_cast<uint64_t>( j ) );
    if ( j % 120 == 40 )
    {
        const float o = line.m_side * -( w + 0.55f );
        m.box( span.at( 0, o, 2.4f ), Vector3{ 0.07f, 2.0f, 0.07f }, Mast );
        m.box( span.at( 0, o, 4.6f ), Vector3{ 0.22f, 0.5f, 0.22f }, Dark );
        m.box( span.at( 0, o, h & 1 ? 4.8f : 4.4f ), Vector3{ 0.25f, 0.12f, 0.25f },
               h & 1 ? Color{ 70, 230, 130, 255 } : Color{ 232, 58, 44, 255 }, Mat{ 1.0f, 0.0f } );
    }
    if ( j % 340 == 170 )
    {
        const float o = line.m_side * ( w + 2.6f ), foot = site.m_land( j, span.m_l0 + o ) - 0.1f;
        m.box( span.at( 0, o, foot + 1.3f ), Vector3{ 1.1f, 1.3f, 1.1f }, Color{ 196, 190, 176, 255 } );
        m.box( span.at( 0, o, foot + 2.72f ), Vector3{ 1.35f, 0.12f, 1.35f }, Color{ 108, 72, 58, 255 } );
    }
    if ( j % 200 == 0 )
        m.box( span.at( 0, line.m_side * -( w + 0.6f ), BedFoot + 0.95f ), Vector3{ 0.12f, 0.55f, 0.12f },
               Color{ 232, 230, 222, 255 } );
}

}   // namespace sunstreak
