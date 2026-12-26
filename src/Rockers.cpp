/**
 * @file Rockers.cpp
 * @brief The people on the choppers and the patches on their waistcoats.
 * @author Rene Weller
 */
#include "Rockers.h"

#include "Clubs.h"
#include "MathUtil.h"
#include "Rng.h"
#include "VectorFont.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

namespace sunstreak
{
namespace
{

// The figure's joints (People.cpp).
constexpr float HipY = 0.90f;        ///< the hips
constexpr float KneeY = 0.43f;       ///< the knees
constexpr float ShoulderY = 1.41f;   ///< the shoulders
constexpr float ElbowY = 1.12f;      ///< the elbows
constexpr float TrunkSquare = 0.86f; ///< how much buildFigure() flattens the trunk's front and flanks
constexpr float HeadK = 1.06f;       ///< how much larger than built the head is, about the neck

const Vector3 Neck{ 0.0f, 1.53f, 0.0f };         ///< about which the head is made larger
const Color   Boot{ 30, 28, 28, 255 };           ///< boots and gloves
const Color   Lens{ 16, 18, 24, 255 };           ///< dark glasses
const Color   Strap{ 40, 34, 30, 255 };          ///< straps and frames
const Mat     Cloth{ 0.0f, 0.05f };              ///< cloth and matt leather
const Mat     Leather{ 0.0f, 0.22f };            ///< worn leather
const Mat     Glass{ 0.0f, 0.95f };              ///< lenses
const Mat     Stitched{ 0.1f, 0.0f };            ///< a patch's thread, a little bright so that it reads in the shade

/**
 * @brief Adds a triangle that shows towards a side, whichever way round its corners come.
 * @param[out] mb   where it goes
 * @param[in]  a    a corner
 * @param[in]  b    another
 * @param[in]  c    the third
 * @param[in]  out  the side it shows to
 * @param[in]  col  its colour
 * @param[in]  mat  its material
 */
void faceTri( MeshBuilder &mb, Vector3 a, Vector3 b, Vector3 c, Vector3 out, Color col, Mat mat )
{
    const Vector3 n = Vector3CrossProduct( Vector3Subtract( b, a ), Vector3Subtract( c, a ) );
    if ( Vector3DotProduct( n, out ) < 0.0f ) std::swap( b, c );
    mb.tri( a, b, c, col, mat );
}

/**
 * @brief A surface of quads between points (column, row), showing away from the figure's upright axis, smoothed.
 * @param[out] mb    where it goes
 * @param[in]  cols  columns of quads
 * @param[in]  rows  rows of quads
 * @param[in]  at    the points
 * @param[in]  col   each quad's colour
 * @param[in]  axis  the x of the upright axis it goes round
 * @param[in]  mat   its material
 */
void sheet( MeshBuilder &mb, int cols, int rows, const std::function<Vector3( int, int )> &at,
            const std::function<Color( int, int )> &col, float axis, Mat mat )
{
    const size_t first = mb.vertexCount();
    for ( int i = 0; i < cols; ++i )
        for ( int j = 0; j < rows; ++j )
        {
            const Vector3 a = at( i, j ), b = at( i + 1, j ), c = at( i + 1, j + 1 ), d = at( i, j + 1 );
            const Vector3 out{ ( a.x + c.x ) * 0.5f - axis, 0.0f, ( a.z + c.z ) * 0.5f };
            faceTri( mb, a, b, c, out, col( i, j ), mat );
            faceTri( mb, a, c, d, out, col( i, j ), mat );
        }
    mb.smoothNormals( first, 55.0f );
}

constexpr float VestOff = 0.02f;   ///< how far a waistcoat stands off the clothes under it (m), clear of a shirt's folds

/** @brief The trunk of one figure in a garment: its size at every height, the front and the back. */
struct Trunk
{
    std::array<TrunkRing, TrunkRings> m_rings;   ///< from below

    /**
     * @brief The trunk of a look, under a garment that stands off it.
     * @param[in] look  who
     * @param[in] grow  how far the garment stands off the figure's own clothes (m)
     */
    Trunk( const Look &look, float grow )
    {
        const bool thick = look.m_top == TopE::JACKET || look.m_top == TopE::COAT || look.m_extras & ExtraVest;
        m_rings = figureTrunk( look.m_female, thick ? 0.016f : 0.0f, look.m_old );
        const float bulk = static_cast<float>( look.m_rocker.m_bulk );
        for ( TrunkRing &r : m_rings ) r.m_rx += grow + 0.012f * bulk, r.m_rz += grow + 0.008f * bulk;
    }

    /**
     * @brief The ring at a height.
     * @param[in] y  the height
     * @return it
     */
    TrunkRing at( float y ) const
    {
        size_t i = 0;
        while ( i < TrunkRings - 2 && y > m_rings[i + 1].m_y ) ++i;
        const float t = clampf( ( y - m_rings[i].m_y ) / ( m_rings[i + 1].m_y - m_rings[i].m_y ), 0.0f, 1.0f );
        return { y, lerpf( m_rings[i].m_rx, m_rings[i + 1].m_rx, t ), lerpf( m_rings[i].m_rz, m_rings[i + 1].m_rz, t ),
                 lerpf( m_rings[i].m_z, m_rings[i + 1].m_z, t ) };
    }

    /**
     * @brief The point of the back (way -1) or the front (+1) at a place across and a height.
     * @param[in] x     across
     * @param[in] y     the height
     * @param[in] way   back or front
     * @param[in] lift  how far it stands off
     * @return the point
     */
    Vector3 surface( float x, float y, float way, float lift ) const
    {
        const TrunkRing r = at( y );
        const float     c = std::pow( std::min( std::abs( x ) / r.m_rx, 0.96f ), 1.0f / TrunkSquare );
        const float     s = std::sqrt( std::max( 0.0f, 1.0f - c * c ) );
        return { x, y, r.m_z + way * ( r.m_rz * std::pow( s, TrunkSquare ) + lift ) };
    }

    /**
     * @brief The garment's surface between two heights, all round.
     * @param[out] mb   where it goes
     * @param[in]  y0   from
     * @param[in]  y1   to
     * @param[in]  col  its colour
     * @param[in]  far  from afar
     */
    void shell( MeshBuilder &mb, float y0, float y1, Color col, bool far ) const
    {
        std::vector<float> heights{ y0 };
        for ( const TrunkRing &r : m_rings )
            if ( r.m_y > y0 + 0.03f && r.m_y < y1 - 0.03f && !( far && r.m_y > 1.0f && r.m_y < 1.2f ) )
                heights.push_back( r.m_y );
        heights.push_back( y1 );
        std::vector<std::vector<Vector3>> rings;
        const int                         n = far ? 8 : 18;
        for ( float y : heights )
        {
            const TrunkRing      r = at( y );
            std::vector<Vector3> ring;
            for ( int i = 0; i < n; ++i )
            {
                const float a = Tau * ( static_cast<float>( i ) + 0.5f ) / static_cast<float>( n );
                const float c = std::cos( a ), s = std::sin( a );
                ring.push_back( { r.m_rx * std::copysign( std::pow( std::abs( c ), TrunkSquare ), c ), y,
                                  r.m_z + r.m_rz * std::copysign( std::pow( std::abs( s ), TrunkSquare ), s ) } );
            }
            rings.push_back( std::move( ring ) );
        }
        mb.loft( rings, col, Leather, 55.0f, false );
    }
};

/**
 * @brief A leather waistcoat, open down the front so that the shirt shows.
 * @param[out] mb     where it goes
 * @param[in]  look   who
 * @param[in]  color  its leather
 * @param[in]  far    from afar
 */
void waistcoat( MeshBuilder &mb, const Look &look, Color color, bool far )
{
    const Trunk trunk( look, VestOff );
    trunk.shell( mb, 0.985f, 1.45f, color, far );
    const float ys[3] = { 0.985f, 1.26f, 1.445f }, half[3] = { 0.026f, 0.045f, 0.055f };
    for ( int i = 0; i < 2; ++i )
    {
        // In strips across, so that the shirt follows the round chest.
        const int    n = far ? 1 : 4;
        const size_t first = mb.vertexCount();
        for ( int k = 0; k < n; ++k )
        {
            const float u0 = static_cast<float>( k ) / static_cast<float>( n ), u1 = static_cast<float>( k + 1 ) / static_cast<float>( n );
            auto        p = [&]( float u, int j )
            { return trunk.surface( lerpf( -half[j], half[j], u ), ys[j], 1.0f, 0.013f ); };
            faceTri( mb, p( u0, i ), p( u1, i ), p( u1, i + 1 ), { 0.0f, 0.0f, 1.0f }, look.m_topColor, Cloth );
            faceTri( mb, p( u0, i ), p( u1, i + 1 ), p( u0, i + 1 ), { 0.0f, 0.0f, 1.0f }, look.m_topColor, Cloth );
        }
        mb.smoothNormals( first, 55.0f );
    }
}

// ---- the head --------------------------------------------------------------------------------------------------------

/** @brief A round cap over the head: how wide, how high, and the line it reaches down to in front, beside and behind. */
struct Dome
{
    float m_rx;      ///< half width
    float m_rz;      ///< half depth
    float m_crown;   ///< its top
    float m_front;   ///< the line over the face
    float m_side;    ///< at the ears
    float m_back;    ///< at the nape
};

/**
 * @brief Builds such a cap (hair, a bandana, a helmet).
 * @param[out] mb   where it goes
 * @param[in]  d    its shape
 * @param[in]  col  its colour
 * @param[in]  mat  its material
 * @param[in]  far  from afar
 */
void dome( MeshBuilder &mb, const Dome &d, Color col, Mat mat, bool far )
{
    const int around = far ? 8 : 18, down = far ? 2 : 5;
    auto      at = [&]( int i, int j )
    {
        const float a = Tau * static_cast<float>( i % around ) / static_cast<float>( around );   // 0 ahead
        const float ahead = std::cos( a );
        const float low = ahead > 0.0f ? lerpf( d.m_side, d.m_front, std::pow( ahead, 0.6f ) )
                                       : lerpf( d.m_side, d.m_back, -ahead );
        const float y = lerpf( d.m_crown, low, static_cast<float>( j ) / static_cast<float>( down ) );
        const float q = clampf( ( y - 1.66f ) / ( d.m_crown - 1.66f ), 0.0f, 1.0f );
        const float w = std::sqrt( 1.0f - q * q );
        return Vector3{ std::sin( a ) * d.m_rx * w, y, -0.006f + ahead * d.m_rz * w };
    };
    sheet( mb, around, down, at, [col]( int, int ) { return col; }, 0.0f, mat );
}

/**
 * @brief A strip round the jaw or the face: between two heights, between two angles from straight ahead.
 * @param[out] mb    where it goes
 * @param[in]  y0    lower edge
 * @param[in]  y1    upper edge
 * @param[in]  r0    half width and depth at the lower edge
 * @param[in]  r1    at the upper edge
 * @param[in]  half  the angle it reaches to each side
 * @param[in]  col   its colour
 * @param[in]  mat   its material
 */
void faceBand( MeshBuilder &mb, float y0, float y1, Vector2 r0, Vector2 r1, float half, Color col, Mat mat )
{
    constexpr int n = 10;
    auto          at = [&]( int i, int j )
    {
        const float   a = -half + 2.0f * half * static_cast<float>( i ) / static_cast<float>( n );
        const Vector2 r = j ? r1 : r0;
        return Vector3{ std::sin( a ) * r.x, j ? y1 : y0, std::cos( a ) * r.y };
    };
    sheet( mb, n, 1, at, [col]( int, int ) { return col; }, 0.0f, mat );
}

/**
 * @brief Hair, beard, bandana and dark glasses.
 * @param[out] mb    where they go
 * @param[in]  look  whose
 * @param[in]  far   from afar
 */
void headOf( MeshBuilder &mb, const Look &look, bool far )
{
    const RockerStyle &r = look.m_rocker;
    const Color        hair = look.m_hair, stubble = lerpColor( look.m_skin, hair, 0.55f );
    const size_t       first = mb.vertexCount();
    // Nothing hangs below the shoulders' top: there the patch begins.
    switch ( r.m_hair )
    {
    case RockHairE::BALD: break;
    case RockHairE::SHORT: dome( mb, { 0.099f, 0.107f, 1.771f, 1.713f, 1.66f, 1.61f }, hair, Cloth, far ); break;
    case RockHairE::LONG:
        dome( mb, { 0.108f, 0.115f, 1.78f, 1.708f, 1.585f, 1.55f }, hair, Cloth, far );
        mb.ball( { 0.0f, 1.56f, -0.074f }, { 0.08f, 0.082f, 0.042f }, hair, far ? 0 : 1, Cloth );
        break;
    case RockHairE::PONYTAIL:
        dome( mb, { 0.101f, 0.109f, 1.773f, 1.715f, 1.645f, 1.59f }, hair, Cloth, far );
        mb.limb( { 0.0f, 1.65f, -0.11f }, { 0.0f, 1.565f, -0.155f }, 0.03f, 0.036f, far ? 4 : 12, hair, Cloth, 0 );
        mb.limb( { 0.0f, 1.565f, -0.155f }, { 0.0f, 1.455f, -0.148f }, 0.036f, 0.01f, far ? 4 : 12, hair, Cloth, 0 );
        if ( !far ) mb.ball( { 0.0f, 1.64f, -0.118f }, { 0.033f, 0.02f, 0.026f }, Strap, 0, Cloth );
        break;
    }
    if ( r.m_bandana )
    {
        dome( mb, { 0.108f, 0.116f, 1.784f, 1.705f, 1.668f, 1.642f }, look.m_headColor, Cloth, far );
        mb.ball( { 0.0f, 1.66f, -0.125f }, { 0.036f, 0.03f, 0.028f }, look.m_headColor, 0, Cloth );
        if ( !far )
            for ( float sx : { -1.0f, 1.0f } )
                mb.limb( { sx * 0.012f, 1.655f, -0.13f }, { sx * 0.042f, 1.575f, -0.14f }, 0.022f, 0.004f, 4,
                         look.m_headColor, Cloth, 0 );
    }
    const bool longBeard = r.m_beard == RockBeardE::LONG || r.m_beard == RockBeardE::PLAIT;
    if ( far )
    {
        if ( longBeard ) mb.box( { 0.0f, 1.49f, 0.1f }, { 0.048f, 0.07f, 0.028f }, hair, Cloth );
    }
    else if ( r.m_beard != RockBeardE::NONE )
    {
        const Color coat = r.m_beard == RockBeardE::STUBBLE || r.m_beard == RockBeardE::HANDLEBAR ? stubble : hair;
        if ( r.m_beard != RockBeardE::HANDLEBAR )   // round the jaw and up to the ears
            faceBand( mb, 1.522f, 1.567f, { 0.066f, 0.092f }, { 0.084f, 0.099f }, 1.75f, coat, Cloth );
        // The moustache, its ends hanging beside the mouth.
        for ( float sx : { -1.0f, 1.0f } )
        {
            mb.limb( { 0.0f, 1.59f, 0.103f }, { sx * 0.042f, 1.574f, 0.096f }, 0.011f, 0.009f, 5, hair, Cloth, 0 );
            if ( r.m_beard == RockBeardE::HANDLEBAR )
                mb.limb( { sx * 0.042f, 1.574f, 0.096f }, { sx * 0.058f, 1.515f, 0.088f }, 0.009f, 0.004f, 5, hair,
                         Cloth, 0 );
        }
    }
    if ( !far && r.m_beard == RockBeardE::LONG )
    {   // Down over the collar, a little away from the chest.
        const float ys[4] = { 1.385f, 1.44f, 1.505f, 1.555f }, rx[4] = { 0.012f, 0.047f, 0.066f, 0.052f };
        const float rz[4] = { 0.01f, 0.026f, 0.034f, 0.026f }, z[4] = { 0.142f, 0.132f, 0.104f, 0.076f };
        std::vector<std::vector<Vector3>> rings;
        for ( int k = 0; k < 4; ++k )
        {
            std::vector<Vector3> ring;
            for ( int i = 0; i < 14; ++i )
            {
                const float a = Tau * ( static_cast<float>( i ) + 0.5f ) / 14.0f;
                ring.push_back( { rx[k] * std::cos( a ), ys[k], z[k] + rz[k] * std::sin( a ) } );
            }
            rings.push_back( std::move( ring ) );
        }
        mb.loft( rings, hair, Cloth, 70.0f );
    }
    if ( !far && r.m_beard == RockBeardE::PLAIT )
    {
        for ( int k = 0; k < 5; ++k )
        {
            const float t = static_cast<float>( k );
            mb.ball( { k % 2 ? 0.008f : -0.008f, 1.522f - 0.036f * t, 0.092f + 0.013f * t },
                     { 0.033f - 0.004f * t, 0.025f, 0.023f - 0.002f * t }, hair, 1, Cloth );
        }
        mb.ball( { 0.0f, 1.345f, 0.154f }, { 0.017f, 0.011f, 0.015f }, Strap, 0, Cloth );
        mb.ball( { 0.0f, 1.322f, 0.156f }, { 0.016f, 0.02f, 0.012f }, hair, 0, Cloth );
    }
    if ( !far && r.m_shades == RockShadeE::ROUND )
    {
        for ( float sx : { -1.0f, 1.0f } )
        {
            const Vector3 c{ sx * 0.036f, 1.65f, 0.11f };
            for ( int i = 0; i < 8; ++i )
            {
                auto p = [&]( int k )
                {
                    const float a = Tau * static_cast<float>( k ) / 8.0f;
                    return Vector3{ c.x + std::cos( a ) * 0.024f, c.y + std::sin( a ) * 0.022f,
                                    c.z - std::cos( a ) * sx * 0.004f };
                };
                faceTri( mb, c, p( i ), p( i + 1 ), { 0.0f, 0.0f, 1.0f }, Lens, Glass );
            }
            mb.tube( { sx * 0.058f, 1.655f, 0.105f }, { sx * 0.101f, 1.65f, 0.004f }, 0.003f, 3, Strap );
        }
        mb.box( { 0.0f, 1.66f, 0.11f }, { 0.014f, 0.003f, 0.002f }, Strap, Cloth );
    }
    else if ( !far && r.m_shades == RockShadeE::WRAP )
    {
        faceBand( mb, 1.641f, 1.662f, { 0.103f, 0.113f }, { 0.104f, 0.114f }, 0.66f, Lens, Glass );
        for ( float sx : { -1.0f, 1.0f } ) mb.tube( { sx * 0.064f, 1.654f, 0.089f }, { sx * 0.101f, 1.648f, 0.0f }, 0.004f, 3, Lens );
    }
    mb.scaleSince( first, Neck, HeadK, { 0.0f, 0.0f, 0.0f } );
}

// ---- arms, legs, hands -----------------------------------------------------------------------------------------------

/**
 * @brief Arms drawn over the figure's own: thicker, and with a pattern (tattoos on bare skin, a checked shirt).
 * @param[in,out] mb    the figure
 * @param[in]     look  whose
 */
void arms( MeshBuilder &mb, const Look &look )
{
    const RockerStyle &r = look.m_rocker;
    const bool         bare = r.m_top == RockTopE::TATTOOED, checked = r.m_top == RockTopE::CHECKED;
    if ( !bare && !checked && r.m_bulk == 0 ) return;
    const float armX = look.m_female ? 0.142f : 0.163f, clear = look.m_female ? 0.016f : 0.0f;
    const float thick = ( look.m_female ? 0.9f : 1.0f ) * ( 1.0f + 0.13f * static_cast<float>( r.m_bulk ) );
    const bool  shortSleeve = r.m_top == RockTopE::TEE;
    const Color skin = look.m_skin, ink = lerpColor( skin, Color{ 26, 52, 62, 255 }, 0.45f );
    const Color shirt = look.m_topColor, dark = scaleColor( shirt, 0.45f ), pale = lerpColor( shirt, WHITE, 0.3f );
    // Rows of the arm from the wrist to the shoulder: height, out of the shoulder's axis, radius, forward.
    struct Row
    {
        float m_y, m_out, m_r, m_z;
    };
    static const Row rows[] = { { 0.85f, 0.037f, 0.027f, 0.056f }, { 0.94f, 0.033f, 0.034f, 0.040f },
                                { 1.03f, 0.027f, 0.042f, 0.020f }, { ElbowY, 0.018f, 0.038f, 0.0f },
                                { 1.20f, 0.012f, 0.045f, 0.0f },   { 1.29f, 0.006f, 0.051f, 0.0f },
                                { 1.38f, -0.004f, 0.051f, 0.0f } };
    constexpr int sides = 10, count = 7;
    for ( int side = 0; side < 2; ++side )
    {
        const float  sx = side == 0 ? -1.0f : 1.0f;
        const size_t first = mb.vertexCount();
        auto         at = [&]( int i, int j )
        {
            const Row  &q = rows[j];
            const float a = Tau * static_cast<float>( i % sides ) / static_cast<float>( sides );
            const float grow = q.m_r * thick + ( j == 0 ? 0.001f : 0.004f );
            return Vector3{ sx * ( armX + q.m_out + clear * 0.6f ) + std::sin( a ) * grow, q.m_y, q.m_z + std::cos( a ) * grow };
        };
        auto col = [&]( int i, int j )
        {
            if ( bare ) return hashFloat( static_cast<uint64_t>( i * 31 + j * 7 + side * 101 ), look.m_key ) < 0.42f ? ink : skin;
            if ( checked ) return ( i + j ) % 2 ? dark : j % 2 ? pale : shirt;
            return shortSleeve && rows[j].m_y < 1.2f ? skin : shirt;
        };
        sheet( mb, sides, count - 1, at, col, sx * ( armX + 0.02f ), checked || !bare ? Leather : Cloth );
        mb.tagLimb( first, 2 + side, ShoulderY );
    }
}

/**
 * @brief Gloves without fingers: the back of each hand in leather.
 * @param[in,out] mb    the figure
 * @param[in]     look  whose
 * @param[in]     far   from afar
 */
void gloves( MeshBuilder &mb, const Look &look, bool far )
{
    const float armX = look.m_female ? 0.142f : 0.163f, clear = look.m_female ? 0.016f : 0.0f, handX = armX + 0.04f + clear;
    for ( int side = 0; side < 2; ++side )
    {
        const float  sx = side == 0 ? -1.0f : 1.0f;
        const size_t first = mb.vertexCount();
        mb.ball( { sx * handX, 0.818f, 0.063f }, { 0.030f, 0.046f, 0.048f }, Boot, far ? 0 : 1, Cloth );
        if ( !far ) mb.limb( { sx * handX, 0.86f, 0.058f }, { sx * handX, 0.83f, 0.062f }, 0.031f, 0.031f, 12, Strap, Leather, 0 );
        mb.tagLimb( first, 2 + side, ShoulderY );
    }
}

/**
 * @brief Leather over the front and the sides of the jeans, from the hip to the boots.
 * @param[in,out] mb     the figure
 * @param[in]     color  the leather
 */
void chaps( MeshBuilder &mb, Color color )
{
    static const float ys[6] = { 0.27f, KneeY, 0.56f, 0.74f, 0.86f, 0.92f }, rs[6] = { 0.072f, 0.066f, 0.073f, 0.086f, 0.093f, 0.093f };
    constexpr int      n = 9;
    for ( int side = 0; side < 2; ++side )
    {
        const float  x = side == 0 ? -0.083f : 0.083f;
        const size_t first = mb.vertexCount();
        auto         at = [&]( int i, int j )
        {
            const float a = -2.0f + 4.0f * static_cast<float>( i ) / static_cast<float>( n );
            return Vector3{ x + std::sin( a ) * rs[j], ys[j], std::cos( a ) * rs[j] };
        };
        sheet( mb, n, 5, at, [color]( int, int ) { return color; }, x, Leather );
        mb.tagLimb( first, side, HipY );
    }
}

// ---- the patch -------------------------------------------------------------------------------------------------------

/**
 * @brief Something flat to be sewn onto the back or the chest: drawn in its own plane (u to the viewer's right, v up,
 *        in metres) and laid onto the trunk's round surface.
 */
struct Patch
{
    MeshBuilder &m_mesh;     ///< where the triangles go
    const Trunk &m_trunk;    ///< what it is sewn to
    float        m_way;      ///< -1 the back, +1 the chest
    float        m_u;        ///< where its middle lies across (the viewer's)
    float        m_y;        ///< and how high
    float        m_scale;    ///< its size

    /**
     * @brief Where a point of it lies on the figure.
     * @param[in] p      the point in the patch's plane
     * @param[in] layer  0 the ground, 1 the picture, 2 what lies on the picture
     * @return the point
     */
    Vector3 place( Vector2 p, int layer ) const
    {
        // On the back the viewer's right is -x, on the chest +x.
        return m_trunk.surface( m_way * ( m_u + p.x * m_scale ), m_y + p.y * m_scale, m_way,
                                0.007f + 0.0022f * static_cast<float>( layer ) );
    }

    /**
     * @brief A triangle, cut into smaller ones while it is too large to follow the round back.
     * @param[in] a      a corner
     * @param[in] b      another
     * @param[in] c      the third
     * @param[in] col    its colour
     * @param[in] layer  as place()
     */
    void tri( Vector2 a, Vector2 b, Vector2 c, Color col, int layer ) const
    {
        const Vector2 corner[3] = { a, b, c };
        int           wide = 0;   // the side from this corner to the next reaches furthest across
        for ( int i = 1; i < 3; ++i )
            if ( std::abs( corner[i].x - corner[( i + 1 ) % 3].x ) > std::abs( corner[wide].x - corner[( wide + 1 ) % 3].x ) )
                wide = i;
        const Vector2 from = corner[wide], to = corner[( wide + 1 ) % 3], far = corner[( wide + 2 ) % 3];
        if ( std::abs( from.x - to.x ) * m_scale > 0.085f )
        {   // Halve it: each half is narrower, so this ends.
            const Vector2 mid = Vector2Lerp( from, to, 0.5f );
            tri( from, mid, far, col, layer );
            tri( mid, to, far, col, layer );
            return;
        }
        faceTri( m_mesh, place( a, layer ), place( b, layer ), place( c, layer ), { 0.0f, 0.0f, m_way }, col, Stitched );
    }

    /**
     * @brief A four-cornered piece.
     * @param[in] a      a corner
     * @param[in] b      the next
     * @param[in] c      the third
     * @param[in] d      the last
     * @param[in] col    its colour
     * @param[in] layer  as place()
     */
    void quad( Vector2 a, Vector2 b, Vector2 c, Vector2 d, Color col, int layer ) const
    {
        tri( a, b, c, col, layer );
        tri( a, c, d, col, layer );
    }

    /**
     * @brief A stripe from one point to another, tapering.
     * @param[in] a      one end
     * @param[in] b      the other
     * @param[in] wa     its width at a
     * @param[in] wb     at b
     * @param[in] col    its colour
     * @param[in] layer  as place()
     */
    void line( Vector2 a, Vector2 b, float wa, float wb, Color col, int layer ) const
    {
        const Vector2 d = Vector2Normalize( Vector2Subtract( b, a ) ), n{ -d.y * 0.5f, d.x * 0.5f };
        const Vector2 pa = Vector2Add( a, Vector2Scale( n, wa ) ), qa = Vector2Subtract( a, Vector2Scale( n, wa ) );
        const Vector2 pb = Vector2Add( b, Vector2Scale( n, wb ) ), qb = Vector2Subtract( b, Vector2Scale( n, wb ) );
        if ( wb <= 0.0f )
            tri( pa, qa, b, col, layer );
        else
            quad( pa, qa, qb, pb, col, layer );
    }

    /**
     * @brief A ring or a part of one; with an inner radius of nothing, a disc.
     * @param[in] c      its middle
     * @param[in] r0     inner radius
     * @param[in] r1     outer radius
     * @param[in] from   first angle (radians, 0 to the right, anticlockwise)
     * @param[in] to     last angle
     * @param[in] n      pieces
     * @param[in] col    its colour
     * @param[in] layer  as place()
     */
    void ring( Vector2 c, float r0, float r1, float from, float to, int n, Color col, int layer ) const
    {
        for ( int i = 0; i < n; ++i )
        {
            const float a = lerpf( from, to, static_cast<float>( i ) / static_cast<float>( n ) );
            const float b = lerpf( from, to, static_cast<float>( i + 1 ) / static_cast<float>( n ) );
            auto        p = [&]( float t, float r ) { return Vector2{ c.x + std::cos( t ) * r, c.y + std::sin( t ) * r }; };
            if ( r0 <= 0.0f )
                tri( c, p( a, r1 ), p( b, r1 ), col, layer );
            else
                quad( p( a, r0 ), p( a, r1 ), p( b, r1 ), p( b, r0 ), col, layer );
        }
    }

    /**
     * @brief A filled shape as a fan about a point inside it.
     * @param[in] c      that point
     * @param[in] rim    the shape's outline
     * @param[in] col    its colour
     * @param[in] layer  as place()
     */
    void fan( Vector2 c, std::initializer_list<Vector2> rim, Color col, int layer ) const
    {
        const Vector2 *p = rim.begin();
        for ( size_t i = 0; i < rim.size(); ++i ) tri( c, p[i], p[( i + 1 ) % rim.size()], col, layer );
    }
};

/**
 * @brief The picture of a patch, drawn about its middle in a space of -1..1 up and down (wings reach a little further).
 * @param[in] p       where, its m_scale the picture's half height
 * @param[in] which   the picture
 * @param[in] ink     its colour
 * @param[in] ground  what is cut out of it
 */
void emblem( const Patch &p, EmblemE which, Color ink, Color ground )
{
    const Color dim = lerpColor( ink, ground, 0.38f );
    switch ( which )
    {
    case EmblemE::WINGS:
        for ( float s : { -1.0f, 1.0f } )
        {
            p.fan( { s * 0.62f, 0.14f }, { { s * 0.3f, 0.34f }, { s * 1.5f, 0.78f }, { s * 1.1f, 0.3f }, { s * 0.3f, 0.1f } },
                   ink, 1 );
            p.tri( { s * 0.3f, 0.08f }, { s * 1.34f, 0.2f }, { s * 0.34f, -0.18f }, ink, 1 );
            p.tri( { s * 0.34f, -0.2f }, { s * 1.04f, -0.24f }, { s * 0.3f, -0.42f }, ink, 1 );
        }
        p.ring( { 0.0f, 0.0f }, 0.36f, 0.56f, 0.0f, Tau, 12, ink, 1 );
        p.ring( { 0.0f, 0.0f }, 0.0f, 0.16f, 0.0f, Tau, 6, ink, 1 );
        for ( int k = 0; k < 3; ++k )
        {
            const float a = PI * static_cast<float>( k ) / 3.0f + 0.5f;
            const Vector2 d{ std::cos( a ) * 0.38f, std::sin( a ) * 0.38f };
            p.line( Vector2Negate( d ), d, 0.07f, 0.07f, dim, 1 );
        }
        break;
    case EmblemE::SKULL:
        p.ring( { 0.0f, 0.22f }, 0.0f, 0.72f, 0.0f, Tau, 14, ink, 1 );
        p.fan( { 0.0f, -0.52f }, { { -0.46f, -0.2f }, { 0.46f, -0.2f }, { 0.34f, -0.86f }, { -0.34f, -0.86f } }, ink, 1 );
        for ( float s : { -1.0f, 1.0f } )
        {
            p.ring( { s * 0.29f, 0.1f }, 0.0f, 0.21f, 0.0f, Tau, 8, ground, 2 );
            p.line( { s * 0.12f, -0.58f }, { s * 0.12f, -0.86f }, 0.06f, 0.06f, ground, 2 );
        }
        p.line( { 0.0f, -0.58f }, { 0.0f, -0.86f }, 0.06f, 0.06f, ground, 2 );
        p.tri( { -0.1f, -0.34f }, { 0.1f, -0.34f }, { 0.0f, -0.1f }, ground, 2 );
        break;
    case EmblemE::COMPASS:
        p.ring( { 0.0f, 0.0f }, 0.58f, 0.7f, 0.0f, Tau, 16, dim, 1 );
        for ( int k = 0; k < 8; ++k )
        {
            const float   a = PI * 0.25f * static_cast<float>( k );
            const float   len = k % 2 ? 0.66f : 1.1f, wide = k % 2 ? 0.1f : 0.2f;
            const Vector2 d{ std::cos( a ), std::sin( a ) }, n{ -d.y * wide, d.x * wide };
            const Vector2 tip = Vector2Scale( d, len );
            p.tri( { 0.0f, 0.0f }, n, tip, ink, k % 2 ? 1 : 2 );
            p.tri( { 0.0f, 0.0f }, tip, Vector2Negate( n ), k % 2 ? ink : dim, k % 2 ? 1 : 2 );
        }
        break;
    case EmblemE::ANCHOR:
        p.ring( { 0.0f, 0.74f }, 0.11f, 0.27f, 0.0f, Tau, 10, ink, 1 );
        p.line( { 0.0f, 0.55f }, { 0.0f, -0.82f }, 0.19f, 0.19f, ink, 1 );
        p.line( { -0.5f, 0.34f }, { 0.5f, 0.34f }, 0.17f, 0.17f, ink, 1 );
        p.ring( { 0.0f, -0.16f }, 0.6f, 0.8f, PI * 1.08f, PI * 1.92f, 10, ink, 1 );
        for ( float s : { -1.0f, 1.0f } )
            p.tri( { s * 0.92f, 0.0f }, { s * 0.86f, -0.48f }, { s * 0.44f, -0.34f }, ink, 1 );
        break;
    case EmblemE::BOLT:
        p.ring( { 0.0f, 0.0f }, 0.78f, 0.92f, 0.0f, Tau, 18, dim, 1 );
        p.tri( { 0.12f, 1.12f }, { 0.52f, 1.02f }, { -0.46f, -0.08f }, ink, 2 );
        p.tri( { 0.12f, 1.12f }, { -0.46f, -0.08f }, { 0.04f, 0.16f }, ink, 2 );
        p.tri( { -0.04f, -0.16f }, { 0.46f, 0.08f }, { -0.14f, -1.12f }, ink, 2 );
        p.tri( { -0.46f, -0.08f }, { 0.46f, 0.08f }, { -0.04f, -0.16f }, ink, 2 );
        p.tri( { -0.46f, -0.08f }, { 0.04f, 0.16f }, { 0.46f, 0.08f }, ink, 2 );
        break;
    case EmblemE::BIRD:
        p.ring( { 0.0f, 0.22f }, 0.0f, 0.56f, 0.0f, Tau, 12, dim, 1 );
        for ( float s : { -1.0f, 1.0f } )
        {
            p.fan( { s * 0.56f, 0.16f }, { { s * 0.1f, 0.24f }, { s * 0.72f, 0.56f }, { s * 1.5f, 0.86f }, { s * 1.12f, 0.24f },
                                           { s * 0.12f, -0.18f } },
                   ink, 2 );
            p.tri( { s * 0.2f, -0.02f }, { s * 1.24f, 0.2f }, { s * 0.9f, -0.14f }, ink, 2 );
            p.tri( { s * 0.16f, -0.1f }, { s * 0.92f, -0.12f }, { s * 0.54f, -0.38f }, ink, 2 );
        }
        p.fan( { 0.0f, -0.05f }, { { 0.0f, 0.42f }, { 0.2f, 0.16f }, { 0.13f, -0.46f }, { -0.13f, -0.46f }, { -0.2f, 0.16f } }, ink, 2 );
        p.ring( { 0.0f, 0.52f }, 0.0f, 0.18f, 0.0f, Tau, 7, ink, 2 );
        p.tri( { 0.1f, 0.66f }, { 0.56f, 0.5f }, { 0.12f, 0.42f }, ink, 2 );
        p.fan( { 0.0f, -0.6f }, { { -0.12f, -0.44f }, { 0.12f, -0.44f }, { 0.38f, -0.96f }, { 0.0f, -0.76f }, { -0.38f, -0.96f } }, ink, 2 );
        break;
    case EmblemE::WOLF:
        p.fan( { 0.0f, 0.0f }, { { -0.4f, 0.52f }, { 0.0f, 0.34f }, { 0.4f, 0.52f }, { 0.7f, 0.06f }, { 0.98f, -0.3f },
                                 { 0.52f, -0.34f }, { 0.2f, -0.94f }, { -0.2f, -0.94f }, { -0.52f, -0.34f },
                                 { -0.98f, -0.3f }, { -0.7f, 0.06f } },
               ink, 1 );
        for ( float s : { -1.0f, 1.0f } )
        {
            p.tri( { s * 0.34f, 0.46f }, { s * 0.84f, 1.12f }, { s * 0.66f, 0.1f }, ink, 1 );
            p.tri( { s * 0.48f, 0.44f }, { s * 0.76f, 0.88f }, { s * 0.62f, 0.3f }, dim, 2 );
            p.tri( { s * 0.14f, -0.06f }, { s * 0.52f, 0.18f }, { s * 0.42f, -0.1f }, ground, 2 );
            p.tri( { s * 0.07f, 0.12f }, { s * 0.19f, -0.5f }, { s * 0.04f, -0.56f }, dim, 2 );
        }
        p.tri( { -0.2f, -0.64f }, { 0.2f, -0.64f }, { 0.0f, -0.86f }, ground, 2 );
        break;
    case EmblemE::PISTONS:
        for ( float s : { -1.0f, 1.0f } )
        {
            const Vector2 d = Vector2Normalize( { s * 0.8f, 1.0f } );
            auto          along = [&]( float t ) { return Vector2Scale( d, t ); };
            const int     layer = s > 0.0f ? 2 : 1;
            p.line( along( -0.82f ), along( 0.5f ), 0.17f, 0.17f, ink, layer );
            p.line( along( 0.46f ), along( 1.14f ), 0.6f, 0.6f, ink, layer );
            for ( float t : { 0.78f, 0.92f } ) p.line( along( t ), along( t + 0.055f ), 0.6f, 0.6f, ground, 3 );
            p.ring( along( -0.92f ), 0.11f, 0.29f, 0.0f, Tau, 8, ink, layer );
        }
        break;
    case EmblemE::CROWN:
        p.fan( { 0.0f, -0.42f }, { { -0.88f, -0.24f }, { 0.88f, -0.24f }, { 0.84f, -0.62f }, { -0.84f, -0.62f } }, ink, 1 );
        for ( int k = -2; k <= 2; ++k )
        {
            const float x = 0.42f * static_cast<float>( k ), high = k == 0 ? 0.72f : std::abs( k ) == 1 ? 0.42f : 0.56f;
            p.tri( { x - 0.25f, -0.26f }, { x + 0.25f, -0.26f }, { x * 1.12f, high }, ink, 1 );
            p.ring( { x * 1.12f, high + 0.06f }, 0.0f, 0.13f, 0.0f, Tau, 6, ink, 1 );
        }
        for ( float x : { -0.46f, 0.0f, 0.46f } ) p.ring( { x, -0.43f }, 0.0f, 0.1f, 0.0f, Tau, 4, ground, 2 );
        break;
    case EmblemE::FLAME:
        p.fan( { 0.0f, -0.4f }, { { 0.16f, 1.12f }, { 0.3f, 0.34f }, { 0.66f, 0.62f }, { 0.56f, 0.02f }, { 0.76f, -0.46f },
                                  { 0.48f, -0.92f }, { 0.0f, -1.08f }, { -0.5f, -0.9f }, { -0.74f, -0.42f },
                                  { -0.54f, 0.04f }, { -0.66f, 0.56f }, { -0.24f, 0.22f } },
               ink, 1 );
        p.fan( { 0.0f, -0.56f }, { { -0.04f, 0.42f }, { 0.34f, -0.3f }, { 0.34f, -0.72f }, { 0.0f, -0.96f }, { -0.34f, -0.74f },
                                   { -0.3f, -0.26f } },
               ground, 2 );
        p.fan( { 0.02f, -0.68f }, { { 0.06f, -0.1f }, { 0.19f, -0.68f }, { 0.01f, -0.9f }, { -0.17f, -0.7f } }, ink, 3 );
        break;
    case EmblemE::HORNS:
        p.fan( { 0.0f, -0.2f }, { { -0.42f, 0.34f }, { 0.0f, 0.46f }, { 0.42f, 0.34f }, { 0.36f, -0.1f }, { 0.18f, -0.96f },
                                  { -0.18f, -0.96f }, { -0.36f, -0.1f } },
               ink, 1 );
        for ( float s : { -1.0f, 1.0f } )
        {
            const Vector2 horn[4] = { { s * 0.34f, 0.24f }, { s * 0.94f, 0.2f }, { s * 1.36f, 0.42f }, { s * 1.46f, 0.96f } };
            for ( int i = 0; i < 3; ++i )
            {
                const float w = 0.28f - 0.085f * static_cast<float>( i );
                p.line( horn[i], horn[i + 1], w, i == 2 ? 0.0f : w - 0.085f, ink, 1 );
            }
            p.tri( { s * 0.12f, -0.02f }, { s * 0.32f, 0.18f }, { s * 0.26f, -0.2f }, ground, 2 );
            p.tri( { s * 0.05f, -0.64f }, { s * 0.14f, -0.66f }, { s * 0.08f, -0.86f }, ground, 2 );
        }
        break;
    case EmblemE::SUN:
    case EmblemE::COUNT:
        p.ring( { 0.0f, -0.08f }, 0.0f, 0.56f, 0.0f, PI, 10, ink, 1 );
        for ( int k = 0; k < 7; ++k )
        {
            const float a = PI * ( 0.04f + 0.92f * static_cast<float>( k ) / 6.0f );
            auto        at = [&]( float t, float r ) { return Vector2{ std::cos( t ) * r, -0.08f + std::sin( t ) * r }; };
            p.tri( at( a - 0.11f, 0.66f ), at( a, 1.14f ), at( a + 0.11f, 0.66f ), ink, 1 );
        }
        p.quad( { -1.2f, -0.16f }, { 1.2f, -0.16f }, { 1.2f, -0.24f }, { -1.2f, -0.24f }, ink, 1 );
        p.quad( { -0.16f, -0.24f }, { 0.16f, -0.24f }, { 0.78f, -0.98f }, { -0.78f, -0.98f }, dim, 1 );
        p.line( { 0.0f, -0.36f }, { 0.0f, -0.56f }, 0.05f, 0.08f, ink, 2 );
        p.line( { 0.0f, -0.68f }, { 0.0f, -0.94f }, 0.1f, 0.13f, ink, 2 );
        break;
    }
}

/**
 * @brief A bar of the patch with a rim, straight or bent to an arc, and its words.
 * @param[in] p      the patch (scale 1)
 * @param[in] v      the height of its middle line at the ends of an arc (of the whole bar if straight)
 * @param[in] rise   how much higher its middle lies
 * @param[in] half   half its width
 * @param[in] cap    the letters' height
 * @param[in] words  what it says
 * @param[in] club   the colours
 * @param[in] near   up close: rim and letters (else the block of colour)
 */
void rocker( const Patch &p, float v, float rise, float half, float cap, const std::string &words, const Club &club, bool near )
{
    const float tall = cap * 0.5f + 0.009f;
    auto        mid = [&]( float u ) { return v + rise * ( 1.0f - ( u / half ) * ( u / half ) ); };
    const int   n = near ? 8 : 2;
    const Color ground = near ? club.m_ground : lerpColor( club.m_ground, club.m_ink, 0.6f );   // from afar: it shows
    for ( int i = 0; i < n; ++i )
    {
        const float a = lerpf( -half, half, static_cast<float>( i ) / static_cast<float>( n ) );
        const float b = lerpf( -half, half, static_cast<float>( i + 1 ) / static_cast<float>( n ) );
        p.quad( { a, mid( a ) - tall }, { b, mid( b ) - tall }, { b, mid( b ) + tall }, { a, mid( a ) + tall }, ground, 0 );
        if ( !near ) continue;
        for ( float side : { -1.0f, 1.0f } )
            p.line( { a, mid( a ) + side * tall }, { b, mid( b ) + side * tall }, 0.0045f, 0.0045f, club.m_ink, 1 );
    }
    if ( !near ) return;
    std::vector<std::pair<Vector2, Vector2>> strokes;
    const float wide = textStrokes( words, strokes );
    if ( wide <= 0.0f ) return;
    const float sx = std::min( ( 2.0f * half - 0.02f ) / wide, cap * 0.9f );   // long names stand narrow and tall
    auto        at = [&]( Vector2 s )
    {
        const float u = ( s.x - wide * 0.5f ) * sx;
        return Vector2{ u, mid( u ) + ( s.y - 0.5f ) * cap };
    };
    const float thick = std::min( cap * 0.16f, sx * 0.24f );
    for ( const auto &[a, b] : strokes )
    {
        const Vector2 from = at( a ), to = at( b );
        const Vector2 d = Vector2Scale( Vector2Normalize( Vector2Subtract( to, from ) ), thick * 0.45f );
        p.line( Vector2Subtract( from, d ), Vector2Add( to, d ), thick, thick, club.m_ink, 2 );
    }
}

/**
 * @brief The whole patch on the back and the badge on the chest.
 * @param[in,out] mb    the figure
 * @param[in]     look  whose
 * @param[in]     club  the club
 * @param[in]     near  up close
 */
void patches( MeshBuilder &mb, const Look &look, const Club &club, bool near )
{
    const Trunk trunk( look, VestOff );
    const float k = look.m_female ? 0.88f : 1.0f;
    const Patch bars{ mb, trunk, -1.0f, 0.0f, 0.0f, 1.0f };
    rocker( bars, 1.352f, 0.036f, 0.152f * k, 0.056f, club.m_name, club, near );
    rocker( bars, 1.072f, 0.0f, 0.132f * k, 0.038f, club.m_from, club, near );
    const Patch picture{ mb, trunk, -1.0f, 0.0f, 1.228f, 0.096f * k };
    if ( !near )
    {
        picture.ring( { 0.0f, 0.0f }, 0.0f, 0.85f, 0.0f, Tau, 7, club.m_ink, 1 );
        return;
    }
    emblem( picture, club.m_emblem, club.m_ink, club.m_ground.r == club.m_vest.r && club.m_ground.g == club.m_vest.g &&
                                                        club.m_ground.b == club.m_vest.b
                                                    ? club.m_vest
                                                    : club.m_ground );
    if ( club.m_ground.r != club.m_vest.r || club.m_ground.g != club.m_vest.g || club.m_ground.b != club.m_vest.b )
    {   // The ground under the picture, and its rim.
        const Patch round{ mb, trunk, -1.0f, 0.0f, 1.228f, 0.105f * k };
        round.ring( { 0.0f, 0.0f }, 0.0f, 1.0f, 0.0f, Tau, 14, club.m_ground, 0 );
        round.ring( { 0.0f, 0.0f }, 0.95f, 1.05f, 0.0f, Tau, 14, club.m_ink, 0 );
    }
    // The badge over the heart: the wearer's left breast, the viewer's right.
    const Patch badge{ mb, trunk, 1.0f, 0.082f * k, 1.29f, 0.031f };
    badge.ring( { 0.0f, 0.0f }, 0.0f, 1.25f, 0.0f, Tau, 8, club.m_ground, 0 );
    badge.ring( { 0.0f, 0.0f }, 1.18f, 1.32f, 0.0f, Tau, 8, club.m_ink, 0 );
    emblem( { mb, trunk, 1.0f, 0.082f * k, 1.29f, 0.022f }, club.m_emblem, club.m_ink, club.m_ground );
}

/**
 * @brief One of a few colours by a draw.
 * @param[in] list  the colours
 * @param[in] draw  0..1
 * @return the colour
 */
Color oneOf( std::initializer_list<Color> list, float draw )
{
    const auto i = static_cast<size_t>( draw * static_cast<float>( list.size() ) );
    return list.begin()[std::min( i, list.size() - 1 )];
}

}   // namespace

void buildBoots( MeshBuilder &figure, Color color, bool far )
{
    for ( int side = 0; side < 2; ++side )
    {
        const float  x = side == 0 ? -0.083f : 0.083f;
        const size_t first = figure.vertexCount();
        figure.limb( { x, 0.29f, -0.008f }, { x, 0.06f, 0.008f }, 0.068f, 0.058f, far ? 5 : 10, color, Mat{ 0.0f, 0.55f }, 0 );
        if ( !far ) figure.ball( { x, 0.048f, 0.04f }, { 0.062f, 0.054f, 0.13f }, color, 1, Mat{ 0.0f, 0.55f } );
        figure.tagLimb( first, side, HipY );
    }
}

void rockerRekey( Look &look )
{
    const RockerStyle &r = look.m_rocker;
    uint64_t           h = 0x40C4E5u;
    auto               mix = [&h]( uint64_t v ) { h = hash64( h * 31 + v ); };
    for ( int v : { static_cast<int>( r.m_hair ), static_cast<int>( r.m_beard ), static_cast<int>( r.m_shades ),
                    static_cast<int>( r.m_top ), static_cast<int>( r.m_bandana ), static_cast<int>( r.m_goggles ),
                    static_cast<int>( r.m_vest ), static_cast<int>( r.m_chaps ), static_cast<int>( r.m_bulk ),
                    static_cast<int>( look.m_female ) } )
        mix( static_cast<uint64_t>( v ) );
    for ( Color c : { look.m_skin, look.m_hair, look.m_topColor, look.m_bottomColor, look.m_accent, look.m_headColor } )
        mix( static_cast<uint64_t>( c.r ) << 16 | static_cast<uint64_t>( c.g ) << 8 | c.b );
    look.m_key = h;
}

Look rockerPerson( FleetE fleet, uint64_t seed, bool female )
{
    Rng         rng( hash64( seed ^ 0x40C4E5u ) );
    LookContext ctx;
    ctx.m_fleet = fleet;
    // Skin and hair as the people of that part of the world have them.
    const Look from = pickLook( ctx, hash64( seed ) );
    Look       look;
    look.m_female = female;
    look.m_skin = from.m_skin;
    look.m_hair = from.m_hair;
    const bool  pale = static_cast<int>( from.m_skin.r ) + from.m_skin.g + from.m_skin.b > 450;
    const float shade = rng.uniform();
    if ( shade < ( female ? 0.15f : 0.45f ) )
        look.m_hair = oneOf( { { 150, 146, 140, 255 }, { 196, 192, 186, 255 }, { 116, 112, 108, 255 } }, rng.uniform() );
    else if ( pale && shade < ( female ? 0.4f : 0.62f ) )
        look.m_hair = oneOf( { { 150, 70, 32, 255 }, { 124, 82, 44, 255 }, { 178, 100, 46, 255 } }, rng.uniform() );
    look.m_bottom = BottomE::TROUSERS;
    look.m_style = HairE::HELMET;   // the figure draws no hair of its own: the rocker's is added
    look.m_shoe = Boot;

    RockerStyle &r = look.m_rocker;
    r.m_on = true;
    r.m_top = static_cast<RockTopE>( rng.rangeInt( 0, 3 ) );
    r.m_hair = female ? ( rng.chance( 0.55f ) ? RockHairE::LONG : RockHairE::PONYTAIL )
                      : static_cast<RockHairE>( rng.rangeInt( 0, 3 ) );
    const float beard = rng.uniform();
    r.m_beard = female          ? RockBeardE::NONE
                : beard < 0.36f ? RockBeardE::LONG
                : beard < 0.54f ? RockBeardE::PLAIT
                : beard < 0.74f ? RockBeardE::HANDLEBAR
                : beard < 0.92f ? RockBeardE::STUBBLE
                                : RockBeardE::NONE;
    const float glasses = rng.uniform();
    r.m_shades = glasses < 0.3f ? RockShadeE::ROUND : glasses < 0.65f ? RockShadeE::WRAP : RockShadeE::NONE;
    r.m_bandana = rng.chance( 0.55f );
    r.m_goggles = rng.chance( 0.45f );
    r.m_vest = r.m_top != RockTopE::LEATHER || rng.chance( 0.6f );
    r.m_chaps = rng.chance( 0.35f );
    r.m_bulk = static_cast<uint8_t>( female ? rng.rangeInt( 0, 1 ) : rng.rangeInt( 0, 2 ) );

    switch ( r.m_top )
    {
    case RockTopE::TEE:
        look.m_top = TopE::TSHIRT;
        look.m_topColor = oneOf( { { 28, 28, 30, 255 }, { 196, 192, 184, 255 }, { 116, 36, 34, 255 }, { 70, 76, 82, 255 } },
                                 rng.uniform() );
        break;
    case RockTopE::CHECKED:
        look.m_top = TopE::SHIRT;
        look.m_topColor = oneOf( { { 158, 44, 38, 255 }, { 46, 74, 118, 255 }, { 70, 96, 60, 255 } }, rng.uniform() );
        break;
    case RockTopE::TATTOOED:
        look.m_top = TopE::SLEEVELESS;
        look.m_topColor = oneOf( { { 28, 28, 30, 255 }, { 182, 178, 170, 255 }, { 74, 66, 58, 255 } }, rng.uniform() );
        break;
    case RockTopE::LEATHER:
        look.m_top = TopE::JACKET;
        look.m_topColor = oneOf( { { 30, 28, 30, 255 }, { 78, 50, 34, 255 }, { 44, 36, 32, 255 } }, rng.uniform() );
        break;
    }
    look.m_bottomColor = oneOf( { { 62, 82, 118, 255 }, { 96, 116, 144, 255 }, { 44, 52, 74, 255 }, { 34, 32, 34, 255 } },
                                rng.uniform() );
    look.m_accent = oneOf( { { 30, 27, 27, 255 }, { 62, 42, 30, 255 }, { 24, 24, 26, 255 } }, rng.uniform() );
    look.m_headColor = oneOf( { { 30, 28, 30, 255 }, { 150, 34, 34, 255 }, { 40, 62, 120, 255 }, { 200, 196, 188, 255 } },
                              rng.uniform() );
    rockerRekey( look );
    return look;
}

void buildRockerExtras( const Look &look, MeshBuilder &mesh, FigureDetailE detail )
{
    const RockerStyle &r = look.m_rocker;
    const bool         far = detail == FigureDetailE::FAR || detail == FigureDetailE::MIDDLE;
    buildBoots( mesh, Boot, far );
    gloves( mesh, look, far );
    if ( !far )
    {
        arms( mesh, look );
        if ( r.m_chaps ) chaps( mesh, { 40, 32, 28, 255 } );
    }
    // The broad and the heavy fill out their clothes.
    if ( r.m_bulk > 0 )
    {
        Trunk( look, 0.0f ).shell( mesh, 0.96f, 1.445f, look.m_topColor, far );
        if ( r.m_bulk > 1 && !far )
            mesh.ball( { 0.0f, 1.06f, 0.055f }, { 0.125f, 0.11f, 0.085f }, r.m_vest ? look.m_topColor : look.m_accent, 1, Cloth );
    }
    if ( r.m_vest ) waistcoat( mesh, look, look.m_accent, far );
    headOf( mesh, look, far );
}

void buildClubMember( const Look &look, int club, MeshBuilder &mesh, FigureDetailE detail )
{
    const std::vector<Club> &all = clubs();
    if ( club < 0 || club >= static_cast<int>( all.size() ) )
    {
        buildFigure( look, mesh, detail );
        return;
    }
    const Club &c = all[static_cast<size_t>( club )];
    Look        plain = look;
    plain.m_rocker.m_vest = false;   // the club's own instead
    buildFigure( plain, mesh, detail );
    const bool far = detail == FigureDetailE::FAR || detail == FigureDetailE::MIDDLE;
    waistcoat( mesh, look, c.m_vest, far );
    patches( mesh, look, c, !far );
}

void buildRockerHelmet( const Look &look, Color color, MeshBuilder &figure, FigureDetailE detail )
{
    const bool   far = detail == FigureDetailE::FAR || detail == FigureDetailE::MIDDLE, open = look.m_rocker.m_goggles;
    const Mat    matt{ 0.0f, 0.18f };
    const size_t first = figure.vertexCount();
    if ( open )
        dome( figure, { 0.12f, 0.13f, 1.805f, 1.705f, 1.585f, 1.565f }, color, matt, far );
    else
        dome( figure, { 0.115f, 0.125f, 1.8f, 1.702f, 1.668f, 1.645f }, color, matt, far );
    if ( !far )
    {
        if ( open )
        {   // Goggles pushed up onto the shell, their strap round it.
            faceBand( figure, 1.718f, 1.734f, { 0.124f, 0.133f }, { 0.123f, 0.132f }, 2.6f, Strap, Cloth );
            for ( float sx : { -1.0f, 1.0f } )
                figure.ball( { sx * 0.038f, 1.731f, 0.118f }, { 0.033f, 0.022f, 0.016f }, Color{ 120, 140, 160, 255 }, 1, Glass );
        }
        else
            for ( float sx : { -1.0f, 1.0f } )
                figure.tube( { sx * 0.1f, 1.665f, -0.01f }, { 0.0f, 1.525f, 0.075f }, 0.005f, 3, Strap );
    }
    figure.scaleSince( first, Neck, HeadK, { 0.0f, 0.0f, 0.0f } );
}

}   // namespace sunstreak
