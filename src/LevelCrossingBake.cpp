/**
 * @file LevelCrossingBake.cpp
 * @brief The geometry of the level crossings.
 * @author Rene Weller
 */
#include "LevelCrossingBake.h"

#include "Rng.h"
#include "Track.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <tuple>

namespace sunstreak
{

namespace
{

constexpr float  MoundHigh = 8.5f;    ///< the mound the track runs into
constexpr float  MoundWide = 15.0f;   ///< and half its width along the road
constexpr float  MoundDeep = 34.0f;   ///< how far it goes on

constexpr Color White = { 232, 232, 226, 255 };      ///< paint
constexpr Color Red = { 196, 36, 30, 255 };          ///< warning red
constexpr Color Yellow = { 242, 196, 24, 255 };      ///< warning yellow
constexpr Color Black = { 30, 30, 32, 255 };         ///< paint and housings
constexpr Color Metal = { 128, 132, 136, 255 };      ///< galvanised posts
constexpr Color Ballast = { 156, 148, 138, 255 };    ///< crushed stone
constexpr Color Rail = { 188, 190, 196, 255 };       ///< a rail's running face
constexpr Color Rust = { 118, 80, 58, 255 };         ///< and its side
constexpr Color Sleeper = { 72, 56, 44, 255 };       ///< timber
constexpr Color Plank = { 128, 96, 66, 255 };        ///< a timber deck
constexpr Color Rubber = { 58, 58, 62, 255 };        ///< rubber slabs
constexpr Color Concrete = { 190, 186, 176, 255 };   ///< concrete
constexpr Color Lens = { 92, 26, 22, 255 };          ///< a dark red lamp
constexpr Color Stone = { 138, 130, 116, 255 };      ///< a tunnel mouth
constexpr Color Dark = { 18, 16, 16, 255 };          ///< the dark inside

/** @brief Places of a crossing, relative to the chunk. */
struct Frame
{
    const GateBakeSite &m_site;   ///< what is built

    /**
     * @brief A point by the road.
     * @param[in] s  along the road
     * @param[in] x  across it
     * @param[in] h  over its plane
     * @return the point
     */
    Vector3 road( double s, float x, float h ) const
    {
        const LevelCrossing &c = *m_site.m_crossing;
        return relativeTo( gatePoint( *m_site.m_track, c, x, s - c.m_s - static_cast<double>( x * c.m_slope ), h ),
                           m_site.m_origin );
    }

    /**
     * @brief A point by the track.
     * @param[in] l   across the road
     * @param[in] da  along the road from the track's middle
     * @param[in] h   over the road's plane
     * @return the point
     */
    Vector3 line( float l, float da, float h ) const
    {
        return relativeTo( gatePoint( *m_site.m_track, *m_site.m_crossing, l, da, h ), m_site.m_origin );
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
 * @brief A flat shape on a board that faces along the road.
 * @param[in,out] m    where to
 * @param[in]     f    the places
 * @param[in]     s    where the board stands
 * @param[in]     x    its middle across the road
 * @param[in]     p    four corners (metres right of the middle, over the ground)
 * @param[in]     col  colour
 */
void onBoard( MeshBuilder &m, const Frame &f, double s, float x, const std::array<Vector2, 4> &p, Color col )
{
    twoFaced( m, f.road( s, x + p[0].x, p[0].y ), f.road( s, x + p[1].x, p[1].y ), f.road( s, x + p[2].x, p[2].y ),
              f.road( s, x + p[3].x, p[3].y ), col );
}

/**
 * @brief The track across the road, to the mounds at both ends.
 * @param[in] f     the places
 * @param[in] deck  what the road is made of between the rails
 */
void track( const Frame &f, GateDeckE deck )
{
    const LevelCrossing &c = *f.m_site.m_crossing;
    MeshBuilder         &m = *f.m_site.m_props;
    const float          wide = c.m_halfWidth + RumbleWidth + ShoulderWidth;
    const std::array<float, 2> mids = { c.m_double ? -2.0f : 0.0f, 2.0f };
    const size_t               tracks = c.m_double ? 2 : 1;
    const float                bed = c.m_double ? 3.7f : 1.7f;
    // Ballast and rails beside the road, in pieces: short near it, long far out.
    for ( float side : { -1.0f, 1.0f } )
    {
        float a = wide;
        while ( a < c.m_reach )
        {
            const float b = std::min( c.m_reach, a + ( a < 60.0f ? 12.0f : 34.0f ) );
            const float l0 = side * a, l1 = side * b;
            auto        strip = [&]( float d0, float h0, float d1, float h1, Color col )
            { twoFaced( m, f.line( l0, d0, h0 ), f.line( l0, d1, h1 ), f.line( l1, d1, h1 ), f.line( l1, d0, h0 ), col ); };
            strip( -bed, 0.11f, bed, 0.11f, Ballast );
            strip( -bed - 0.6f, -0.06f, -bed, 0.11f, scaleColor( Ballast, 0.82f ) );
            strip( bed, 0.11f, bed + 0.6f, -0.06f, scaleColor( Ballast, 0.82f ) );
            for ( size_t t = 0; t < tracks; ++t )
                for ( float r : { -0.72f, 0.72f } )
                {
                    const float d = mids[t] + r;
                    strip( d - 0.045f, 0.27f, d + 0.045f, 0.27f, Rail );
                    strip( d, 0.11f, d, 0.27f, Rust );
                }
            a = b;
        }
        // Sleepers, only close by.
        for ( size_t t = 0; t < tracks; ++t )
            for ( float a2 = wide + 0.4f; a2 < std::min( c.m_reach, 55.0f ); a2 += 0.9f )
            {
                const float l = side * a2, d = mids[t];
                f.m_site.m_near->quad( f.line( l - 0.13f, d - 1.25f, 0.14f ), f.line( l - 0.13f, d + 1.25f, 0.14f ),
                                       f.line( l + 0.13f, d + 1.25f, 0.14f ), f.line( l + 0.13f, d - 1.25f, 0.14f ),
                                       Sleeper );
                f.m_site.m_near->quad( f.line( l + 0.13f, d - 1.25f, 0.14f ), f.line( l + 0.13f, d + 1.25f, 0.14f ),
                                       f.line( l - 0.13f, d + 1.25f, 0.14f ), f.line( l - 0.13f, d - 1.25f, 0.14f ),
                                       Sleeper );
            }
    }
    // The deck: the road made up to the rails.
    const Color col = deck == GateDeckE::PLANKS ? Plank : deck == GateDeckE::RUBBER ? Rubber : Concrete;
    const int   slabs = 8;
    for ( int k = 0; k < slabs; ++k )
    {
        const float l0 = -wide + 2.0f * wide * static_cast<float>( k ) / slabs,
                    l1 = -wide + 2.0f * wide * static_cast<float>( k + 1 ) / slabs - 0.06f;
        for ( size_t t = 0; t < tracks; ++t )
        {
            const float d = mids[t];
            twoFaced( m, f.line( l0, d - 1.45f, 0.045f ), f.line( l0, d + 1.45f, 0.045f ),
                      f.line( l1, d + 1.45f, 0.045f ), f.line( l1, d - 1.45f, 0.045f ),
                      scaleColor( col, k % 2 ? 1.0f : 0.9f ) );
        }
    }
    for ( size_t t = 0; t < tracks; ++t )
        for ( float r : { -0.72f, 0.72f } )
        {
            const float d = mids[t] + r;
            twoFaced( m, f.line( -wide, d - 0.07f, 0.065f ), f.line( -wide, d + 0.07f, 0.065f ),
                      f.line( wide, d + 0.07f, 0.065f ), f.line( wide, d - 0.07f, 0.065f ), Rail );
        }
}

/**
 * @brief The grown-over mound at one end of the track, with the tunnel mouth the trains come out of.
 * @param[in] f     the places
 * @param[in] side  -1 left, 1 right
 */
void mound( const Frame &f, float side )
{
    const LevelCrossing &c = *f.m_site.m_crossing;
    MeshBuilder         &m = *f.m_site.m_props;
    const Color          grass = f.m_site.m_green, face = lerpColor( grass, Stone, 0.25f );
    static const float   Across[7] = { -1.0f, -0.72f, -0.4f, 0.0f, 0.4f, 0.72f, 1.0f };
    static const float   Up[7] = { -0.05f, 0.6f, 0.9f, 1.0f, 0.9f, 0.6f, -0.05f };
    const float          at = side * c.m_reach, back = side * ( c.m_reach + MoundDeep );
    for ( int k = 0; k < 6; ++k )
    {
        const float d0 = Across[k] * MoundWide, d1 = Across[k + 1] * MoundWide;
        const float h0 = Up[k] * MoundHigh, h1 = Up[k + 1] * MoundHigh;
        twoFaced( m, f.line( at, d0, h0 ), f.line( back, d0 * 0.6f, -0.1f ), f.line( back, d1 * 0.6f, -0.1f ),
                  f.line( at, d1, h1 ), scaleColor( grass, 0.9f + 0.05f * static_cast<float>( k % 3 ) ) );
        twoFaced( m, f.line( at, d0, -0.1f ), f.line( at, d0, h0 ), f.line( at, d1, h1 ), f.line( at, d1, -0.1f ), face );
    }
    const float w = c.m_double ? 4.4f : 2.5f, in = at - side * 0.15f;
    twoFaced( m, f.line( in, -w - 1.2f, 0.0f ), f.line( in, -w - 1.2f, 6.6f ), f.line( in, w + 1.2f, 6.6f ),
              f.line( in, w + 1.2f, 0.0f ), Stone );
    const float in2 = at - side * 0.3f;
    twoFaced( m, f.line( in2, -w, 0.1f ), f.line( in2, -w, 4.4f ), f.line( in2, w, 4.4f ), f.line( in2, w, 0.1f ), Dark );
    twoFaced( m, f.line( in2, -w, 4.4f ), f.line( in2, -w * 0.55f, 5.5f ), f.line( in2, w * 0.55f, 5.5f ),
              f.line( in2, w, 4.4f ), Dark );
}

/**
 * @brief What stands at one end of the track: the barrier's post, the lamps and crosses, the keeper's hut.
 * @param[in] f     the places
 * @param[in] g     the style
 * @param[in] end   -1 before the track, 1 beyond it
 */
void furniture( const Frame &f, const GateStyle &g, int end )
{
    const LevelCrossing &c = *f.m_site.m_crossing;
    MeshBuilder         &m = *f.m_site.m_props;
    const float          side = ( end < 0 ) == c.m_left ? -1.0f : 1.0f;
    const float          gap = gateGap( c );
    const float          x = side * ( c.m_halfWidth + RumbleWidth + 0.5f );
    const double         s = c.m_s + static_cast<double>( end * gap ), mast = s + end * 0.7;
    const GateKindE      kind = g.m_kind;
    const Color          stripe = g.m_yellow ? Yellow : Red, other = g.m_yellow ? Black : White;
    auto                 pole = [&]( double at, float px, float h, float r, Color a, Color b, int bands )
    {
        for ( int k = 0; k < bands; ++k )
            m.tube( f.road( at, px, h * static_cast<float>( k ) / static_cast<float>( bands ) ),
                    f.road( at, px, h * static_cast<float>( k + 1 ) / static_cast<float>( bands ) ), r, 6,
                    k % 2 ? b : a );
    };
    auto solid = [&]( double at, float px, float r )
    { f.m_site.m_colliders->push_back( Collider{ at, px, r, false, false } ); };
    const bool arms = !gateArms( c ).empty();
    if ( arms )
    {
        // The post the arm turns in, with its counterweight behind.
        pole( s, x, GateArmHeight + 0.15f, 0.17f, kind == GateKindE::KEEPER ? Yellow : Metal,
              kind == GateKindE::KEEPER ? Black : Metal, 3 );
        onBoard( m, f, s, x + side * 0.55f, { { { -0.4f, 0.75f }, { -0.4f, 1.2f }, { 0.4f, 1.2f }, { 0.4f, 0.75f } } },
                 kind == GateKindE::KEEPER ? Metal : Black );
        solid( s, x, 0.25f );
    }
    const float mx = x + side * 0.75f;
    const bool  cross = kind != GateKindE::BRITAIN && kind != GateKindE::KEEPER && kind != GateKindE::BOX;
    const bool  lamps = kind != GateKindE::CROSSBUCK && kind != GateKindE::STOP && kind != GateKindE::KEEPER &&
                       kind != GateKindE::BOX;
    if ( cross || lamps )
    {
        const bool japan = kind == GateKindE::JAPAN;
        pole( mast, mx, 3.3f, 0.09f, japan ? Yellow : Metal, japan ? Black : Metal, japan ? 8 : 1 );
        solid( mast, mx, 0.2f );
    }
    if ( cross )
    {
        // The crossbuck: two boards in a cross, red edged (yellow and black in Japan).
        // (Black edged in the Americas and Oceania, whose crosses are white with lettering.)
        const bool  japan = kind == GateKindE::JAPAN;
        const bool  plain = g.m_sign == GateSignE::ROUND || g.m_sign == GateSignE::DIAMOND;
        const Color edge = japan || plain ? Black : Red, face = japan ? Yellow : White;
        for ( float t : { -1.0f, 1.0f } )
        {
            onBoard( m, f, mast - end * 0.11, mx,
                     { { { -1.12f, 3.3f - t * 0.75f }, { -0.92f, 3.3f - t * 0.75f + 0.36f },
                         { 1.12f, 3.3f + t * 0.75f }, { 0.92f, 3.3f + t * 0.75f - 0.36f } } },
                     edge );
            onBoard( m, f, mast - end * 0.13, mx,
                     { { { -0.98f, 3.3f - t * 0.66f }, { -0.87f, 3.3f - t * 0.66f + 0.22f },
                         { 0.98f, 3.3f + t * 0.66f }, { 0.87f, 3.3f + t * 0.66f - 0.22f } } },
                     face );
        }
        if ( japan ) m.cylinder( f.road( mast, mx, 3.95f ), 0.22f, 0.12f, 0.3f, 8, Black );   // the gong
    }
    if ( lamps )
    {
        onBoard( m, f, mast - end * 0.1, mx, { { { -0.62f, 2.0f }, { -0.62f, 2.55f }, { 0.62f, 2.55f }, { 0.62f, 2.0f } } },
                 Black );
        for ( float t : { -0.34f, 0.34f } )
            onBoard( m, f, mast - end * 0.13, mx + t,
                     { { { -0.18f, 2.27f }, { 0.0f, 2.45f }, { 0.18f, 2.27f }, { 0.0f, 2.09f } } }, Lens );
        if ( kind == GateKindE::BRITAIN )   // the hood over them
            twoFaced( m, f.road( mast - end * 0.1, mx - 0.65f, 2.55f ), f.road( mast - end * 0.4, mx - 0.65f, 2.55f ),
                      f.road( mast - end * 0.4, mx + 0.65f, 2.55f ), f.road( mast - end * 0.1, mx + 0.65f, 2.55f ),
                      White );
    }
    if ( kind == GateKindE::STOP )
    {
        // A red eight-cornered board under the cross.
        const float h = 2.0f, a = 0.42f, b = 0.18f;
        onBoard( m, f, mast - end * 0.12, mx, { { { -b, h - a }, { -a, h - b }, { -a, h + b }, { -b, h + a } } }, Red );
        onBoard( m, f, mast - end * 0.12, mx, { { { -b, h - a }, { -b, h + a }, { b, h + a }, { b, h - a } } }, Red );
        onBoard( m, f, mast - end * 0.12, mx, { { { b, h - a }, { b, h + a }, { a, h + b }, { a, h - b } } }, Red );
        onBoard( m, f, mast - end * 0.14, mx,
                 { { { -0.3f, h - 0.07f }, { -0.3f, h + 0.07f }, { 0.3f, h + 0.07f }, { 0.3f, h - 0.07f } } }, White );
    }
    // The keeper's hut or box, on the driver's side before the track.
    if ( end < 0 && ( kind == GateKindE::KEEPER || kind == GateKindE::BOX ) )
    {
        const bool   box = kind == GateKindE::BOX;
        const float  hx = side * ( c.m_halfWidth + RumbleWidth + 4.6f );
        const double hs = s - 2.0;
        const Color  wall = box ? Color{ 226, 218, 190, 255 } : Color{ 214, 190, 148, 255 };
        const Color  roof = box ? Color{ 90, 120, 96, 255 } : Color{ 166, 74, 52, 255 };
        auto         face = [&]( double s0, float x0, double s1, float x1, float h0, float h1, Color col )
        { twoFaced( m, f.road( s0, x0, h0 ), f.road( s0, x0, h1 ), f.road( s1, x1, h1 ), f.road( s1, x1, h0 ), col ); };
        for ( double ds : { -1.3, 1.3 } ) face( hs + ds, hx - 1.3f, hs + ds, hx + 1.3f, 0.0f, 2.6f, wall );
        for ( float dx : { -1.3f, 1.3f } ) face( hs - 1.3, hx + dx, hs + 1.3, hx + dx, 0.0f, 2.6f, wall );
        // Door and window towards the road, and the window towards the car.
        face( hs - 0.9, hx - side * 1.33f, hs - 0.1, hx - side * 1.33f, 0.0f, 2.0f, Color{ 96, 70, 52, 255 } );
        face( hs + 0.2, hx - side * 1.33f, hs + 1.0, hx - side * 1.33f, 1.1f, 2.0f, Color{ 70, 96, 120, 255 } );
        face( hs - 1.33, hx - 0.7f, hs - 1.33, hx + 0.7f, 1.1f, 2.0f, Color{ 70, 96, 120, 255 } );
        if ( box )
            for ( float t : { -0.9f, -0.3f, 0.3f, 0.9f } )
                face( hs - 1.35, hx + t - 0.18f, hs - 1.35, hx + t + 0.18f, 0.0f, 0.7f,
                      t > 0.0f ? Red : White );
        for ( double ds : { -1.7, 1.7 } )
            twoFaced( m, f.road( hs + ds, hx - 1.7f, 2.55f ), f.road( hs + ds, hx + 1.7f, 2.55f ),
                      f.road( hs, hx + 1.7f, 3.45f ), f.road( hs, hx - 1.7f, 3.45f ), roof );
        solid( hs, hx, 1.5f );
    }
    // Stripes on the post's foot where the arm is the only thing.
    if ( arms && !cross && !lamps ) pole( mast, x + side * 0.1f, 1.4f, 0.07f, stripe, other, 4 );
}

/**
 * @brief A little black locomotive on a board.
 * @param[in,out] m  where to
 * @param[in]     f  the places
 * @param[in]     s  the board's place
 * @param[in]     x  and its middle
 * @param[in]     h  height of the middle
 */
void locomotive( MeshBuilder &m, const Frame &f, double s, float x, float h )
{
    auto box = [&]( float a, float b, float c, float d )
    { onBoard( m, f, s, x, { { { a, h + b }, { a, h + d }, { c, h + d }, { c, h + b } } }, Black ); };
    box( -0.3f, -0.1f, 0.3f, 0.1f );
    box( 0.05f, 0.1f, 0.28f, 0.26f );
    box( -0.24f, 0.1f, -0.14f, 0.24f );
    for ( float w : { -0.2f, 0.03f, 0.22f } ) box( w - 0.07f, -0.22f, w + 0.07f, -0.12f );
}

/**
 * @brief The signs that announce the crossing, for those who come at one end.
 * @param[in] f    the places
 * @param[in] g    the style
 * @param[in] end  -1 before the track, 1 beyond it
 */
void advance( const Frame &f, const GateStyle &g, int end )
{
    const LevelCrossing &c = *f.m_site.m_crossing;
    MeshBuilder         &m = *f.m_site.m_props;
    const float          side = ( end < 0 ) == c.m_left ? -1.0f : 1.0f;
    const float          x = side * ( c.m_halfWidth + RumbleWidth + 1.5f );
    const double         stop = c.m_s + static_cast<double>( end * gateGap( c ) );
    // (A board's face towards the driver, its parts a little nearer still.)
    auto at = [&]( double d ) { return stop + end * d; };
    auto post = [&]( double s, float h )
    { m.tube( f.road( s, x, 0.0f ), f.road( s, x, h ), 0.06f, 4, g.m_sign == GateSignE::POSTS ? White : Metal ); };
    switch ( g.m_sign )
    {
    case GateSignE::POSTS:
        for ( int stripes = 3; stripes >= 1; --stripes )
        {
            const double s = at( 80.0 * stripes );
            post( s, 0.6f );
            onBoard( m, f, s, x, { { { -0.35f, 0.5f }, { -0.35f, 2.3f }, { 0.35f, 2.3f }, { 0.35f, 0.5f } } }, White );
            for ( int k = 0; k < stripes; ++k )
            {
                const float h = 0.65f + 0.52f * static_cast<float>( k );
                onBoard( m, f, s + end * 0.04, x,
                         { { { -0.35f, h }, { -0.35f, h + 0.27f }, { 0.35f, h + 0.57f }, { 0.35f, h + 0.3f } } }, Red );
            }
        }
        break;
    case GateSignE::ROUND:
        for ( double d : { 220.0, 100.0 } )
        {
            const double s = at( d );
            post( s, 1.6f );
            const float h = 2.1f, r = 0.68f;
            for ( int k = 0; k < 10; ++k )
            {
                const float a = Tau * static_cast<float>( k ) / 10.0f, b = Tau * static_cast<float>( k + 1 ) / 10.0f;
                onBoard( m, f, s, x,
                         { { { 0.0f, h }, { r * std::cos( a ), h + r * std::sin( a ) },
                             { r * std::cos( b ), h + r * std::sin( b ) }, { 0.0f, h } } },
                         Yellow );
            }
            for ( float t : { -1.0f, 1.0f } )
                onBoard( m, f, s + end * 0.04, x,
                         { { { -0.48f, h - t * 0.38f }, { -0.38f, h - t * 0.48f }, { 0.48f, h + t * 0.38f },
                             { 0.38f, h + t * 0.48f } } },
                         Black );
        }
        break;
    case GateSignE::DIAMOND:
        for ( double d : { 200.0, 90.0 } )
        {
            const double s = at( d );
            post( s, 1.5f );
            const float h = 2.1f, r = 0.75f;
            onBoard( m, f, s, x, { { { -r, h }, { 0.0f, h + r }, { r, h }, { 0.0f, h - r } } }, Black );
            onBoard( m, f, s + end * 0.03, x,
                     { { { -r + 0.07f, h }, { 0.0f, h + r - 0.07f }, { r - 0.07f, h }, { 0.0f, h - r + 0.07f } } },
                     Yellow );
            locomotive( m, f, s + end * 0.06, x, h );
        }
        break;
    case GateSignE::TRIANGLE:
        for ( double d : { 200.0, 90.0 } )
        {
            const double s = at( d );
            post( s, 1.6f );
            const float h = 1.6f;
            onBoard( m, f, s, x, { { { -0.75f, h }, { 0.0f, h + 1.3f }, { 0.75f, h }, { 0.0f, h } } }, Red );
            onBoard( m, f, s + end * 0.03, x,
                     { { { -0.54f, h + 0.12f }, { 0.0f, h + 1.05f }, { 0.54f, h + 0.12f }, { 0.0f, h + 0.12f } } },
                     White );
            locomotive( m, f, s + end * 0.06, x, h + 0.43f );
        }
        break;
    }
}

}   // namespace

void bakeLevelCrossing( const GateBakeSite &site )
{
    const LevelCrossing &c = *site.m_crossing;
    const GateStyle     &g = gateStyles()[static_cast<size_t>( c.m_style )];
    const Frame          f{ site };
    track( f, g.m_deck );
    mound( f, -1.0f );
    mound( f, 1.0f );
    for ( int end : { -1, 1 } )
    {
        furniture( f, g, end );
        advance( f, g, end );
    }
}

std::vector<Vec3d> gateLamps( const Track &track, const LevelCrossing &c )
{
    std::vector<Vec3d> out;
    const GateKindE    kind = gateStyles()[static_cast<size_t>( c.m_style )].m_kind;
    if ( kind == GateKindE::CROSSBUCK || kind == GateKindE::STOP || kind == GateKindE::KEEPER || kind == GateKindE::BOX )
        return out;
    for ( int end : { -1, 1 } )
    {
        const float  side = ( end < 0 ) == c.m_left ? -1.0f : 1.0f;
        const float  mx = side * ( c.m_halfWidth + RumbleWidth + 1.25f );
        const double s = c.m_s + static_cast<double>( end * gateGap( c ) ) + end * 0.5;
        for ( float t : { -0.34f, 0.34f } ) out.push_back( track.pointAt( s, mx + t, 2.27f ) );
    }
    return out;
}

const Mesh &gateArmMesh( float length, bool yellow, bool skirted )
{
    // (Kept for the run of the program: a handful of small meshes.)
    static std::map<std::tuple<int, bool, bool>, Mesh> built;
    const int  whole = std::max( 1, static_cast<int>( std::lround( length * 2.0f ) ) );
    const auto key = std::make_tuple( whole, yellow, skirted );
    if ( const auto found = built.find( key ); found != built.end() ) return found->second;
    MeshBuilder m;
    const float len = static_cast<float>( whole ) * 0.5f;
    const int   bands = std::max( 4, static_cast<int>( len / 0.8f ) );
    const float piece = len / static_cast<float>( bands );
    for ( int k = 0; k < bands; ++k )
        m.box( Vector3{ 0.0f, 0.0f, ( static_cast<float>( k ) + 0.5f ) * piece }, Vector3{ 0.11f, 0.15f, piece * 0.5f },
               k % 2 == 0 ? ( yellow ? Yellow : Red ) : ( yellow ? Black : White ) );
    if ( skirted )
    {
        for ( float z = 0.8f; z < len; z += 0.45f )
            m.box( Vector3{ 0.0f, -0.45f, z }, Vector3{ 0.02f, 0.34f, 0.02f }, White );
        m.box( Vector3{ 0.0f, -0.8f, len * 0.5f + 0.35f }, Vector3{ 0.025f, 0.025f, len * 0.5f - 0.35f }, Red );
    }
    return built.emplace( key, m.upload() ).first->second;
}

}   // namespace sunstreak
