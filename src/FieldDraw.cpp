/**
 * @file FieldDraw.cpp
 * @brief The looks of the fields: bodies, rows, beds, orchards, paddies, meadows, terraces and edges.
 * @author Rene Weller
 */
#include "FieldDraw.h"

#include "MathUtil.h"
#include "Rng.h"
#include "Verge.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace sunstreak
{

namespace
{

constexpr float FlowerSway = 0.35f;                         ///< how far the wind moves the tips on a crop
constexpr Color FieldSnow = { 236, 240, 246, 255 };         ///< snow over the fields in winter
constexpr Color FieldWater = { 120, 150, 172, 255 };        ///< the sky in a flooded paddy
constexpr Color Earth = { 156, 118, 78, 255 };             ///< banks and risers of earth
constexpr int   FieldStepBands = 4;                          ///< the farthest band whose terraces are real steps
constexpr Color Stone = { 150, 142, 128, 255 };             ///< dry stone

/**
 * @brief A point of a quad.
 * @param[in] q   the quad
 * @param[in] u   0..1 from its near end to its far end
 * @param[in] f   0..1 from the road's side away
 * @param[in] up  metres above the ground
 * @return the point
 */
Vector3 point( const FieldQuad &q, float u, float f, float up = 0.0f )
{
    Vector3 p = Vector3Lerp( Vector3Lerp( q.m_p[0][0], q.m_p[0][1], f ), Vector3Lerp( q.m_p[1][0], q.m_p[1][1], f ), u );
    p.y += up;
    return p;
}

/**
 * @brief A colour with a little of the hash in it, under snow in winter.
 * @param[in] c      the colour
 * @param[in] key    which spot
 * @param[in] broad  how far the shade varies
 * @param[in] snowy  0..1 under snow
 * @return it
 */
Color broken( Color c, uint64_t key, float broad, float snowy )
{
    return lerpColor( scaleColor( c, 1.0f + broad * ( hashFloat( 0xC07ull, key ) - 0.5f ) ), FieldSnow, snowy );
}

/**
 * @brief A number for a corner of the lattice: the same for the two quads that share it.
 * @param[in] q        the quad
 * @param[in] end      0 its near end, 1 its far end
 * @param[in] across   the line across the band, 0..3 (3 is the next band's 0)
 * @return the number
 */
uint64_t corner( const FieldQuad &q, int end, int across )
{
    return static_cast<uint64_t>( q.m_segment + end ) * 128 + static_cast<uint64_t>( q.m_band * 3 + across ) * 2 +
           ( q.m_side > 0 ? 1 : 0 );
}

/**
 * @brief A strip of a quad between two shares across it, lifted.
 * @param[in,out] m    the mesh
 * @param[in]     q    the quad
 * @param[in]     f0   from
 * @param[in]     f1   to
 * @param[in]     up0  metres above the ground at f0
 * @param[in]     up1  and at f1
 * @param[in]     col  the colour
 * @param[in]     mat  the material
 */
void strip( MeshBuilder &m, const FieldQuad &q, float f0, float f1, float up0, float up1, Color col, Mat mat = {} )
{
    m.quad( point( q, 0.0f, f0, up0 ), point( q, 0.0f, f1, up1 ), point( q, 1.0f, f1, up1 ), point( q, 1.0f, f0, up0 ), col, mat );
}

/**
 * @brief The crop look of a field.
 * @param[in] field  it
 * @return the look (nullptr: none)
 */
const CropLook *lookOf( const Field &field )
{
    return field.m_crop ? &cropLooks()[static_cast<size_t>( field.m_crop->m_look )] : nullptr;
}

/**
 * @brief Whether the rows of a field run across the road (up a slope), else along it.
 * @param[in] field  it
 * @return true if across
 */
bool rowsAcross( const Field &field )
{
    if ( field.m_layout == FieldLayoutE::TERRACES ) return false;
    if ( field.m_layout == FieldLayoutE::STRIPS ) return true;
    return hashFloat( field.m_hash, 7 ) < 0.45f;
}

/** @brief The shapes that stand on the crops, built once: per look a tuft of its heads or flowers, and orchard trees. */
struct FieldShapes
{
    std::vector<MeshBuilder> m_heads;   ///< one per look
    std::vector<MeshBuilder> m_trees;   ///< two per look (empty for what is no orchard)
    std::vector<MeshBuilder> m_far;     ///< the trees from afar
};

/**
 * @brief Adds a double pyramid: a crown or a fruit.
 * @param[in,out] m       the mesh
 * @param[in]     c       its middle
 * @param[in]     rx      half its width
 * @param[in]     up      its height above the middle
 * @param[in]     down    and below
 * @param[in]     sides   corners round
 * @param[in]     top     colour above
 * @param[in]     under   colour below
 * @param[in]     turn    the first corner's angle
 */
void crown( MeshBuilder &m, Vector3 c, float rx, float up, float down, int sides, Color top, Color under, float turn )
{
    for ( int i = 0; i < sides; ++i )
    {
        const float   a0 = turn + Tau * static_cast<float>( i ) / static_cast<float>( sides ),
                    a1 = turn + Tau * static_cast<float>( i + 1 ) / static_cast<float>( sides );
        const Vector3 p0 = { c.x + std::cos( a0 ) * rx, c.y, c.z + std::sin( a0 ) * rx },
                      p1 = { c.x + std::cos( a1 ) * rx, c.y, c.z + std::sin( a1 ) * rx };
        m.tri3( p0, p1, Vector3{ c.x, c.y + up, c.z }, top, top, scaleColor( top, 1.15f ) );
        m.tri3( p1, p0, Vector3{ c.x, c.y - down, c.z }, under, under, scaleColor( under, 0.85f ) );
    }
}

/**
 * @brief Builds an orchard's tree.
 * @param[in,out] m       the mesh
 * @param[in,out] far     the plain one
 * @param[in]     look    the crop
 * @param[in]     variant which
 */
void buildTree( MeshBuilder &m, MeshBuilder &far, const CropLook &look, uint64_t variant )
{
    auto        h = [&]( uint64_t i ) { return hashFloat( variant * 131 + 7, i ); };
    const Color bark = { 96, 74, 54, 255 };
    const float tall = look.m_height;
    if ( look.m_form == CropFormE::PALMS )
    {
        const Vector3 top = { 0.3f * ( h( 1 ) - 0.5f ), tall, 0.3f * ( h( 2 ) - 0.5f ) };
        m.tube( Vector3{ 0, 0, 0 }, top, 0.18f, 4, { 128, 104, 78, 255 } );
        for ( int i = 0; i < 7; ++i )
        {
            const float   a = Tau * ( static_cast<float>( i ) + 0.5f * h( 3 + i ) ) / 7.0f;
            const Vector3 out = { std::cos( a ), 0, std::sin( a ) }, side = { -out.z * 0.35f, 0, out.x * 0.35f };
            const Vector3 mid = { top.x + out.x * 1.2f, top.y + 0.45f, top.z + out.z * 1.2f };
            const Vector3 tip = { top.x + out.x * 2.6f, top.y - 0.5f, top.z + out.z * 2.6f };
            m.tri( top, Vector3Add( mid, side ), Vector3Subtract( mid, side ), look.m_top );
            m.tri( Vector3Add( mid, side ), tip, Vector3Subtract( mid, side ), scaleColor( look.m_top, 0.85f ) );
        }
        for ( int i = 0; i < 3; ++i )
            crown( m, Vector3{ top.x + std::cos( 2.1f * i ) * 0.3f, top.y - 0.3f, top.z + std::sin( 2.1f * i ) * 0.3f }, 0.18f, 0.18f, 0.24f, 4,
                   look.m_alt, look.m_alt, 0.0f );
        far.tube( Vector3{ 0, 0, 0 }, top, 0.18f, 3, { 128, 104, 78, 255 } );
        crown( far, top, 2.0f, 0.6f, 0.4f, 5, look.m_top, look.m_top, h( 9 ) );
        return;
    }
    const float r = tall * 0.42f, trunk = tall * 0.3f;
    m.tube( Vector3{ 0, 0, 0 }, Vector3{ 0, trunk + 0.3f, 0 }, 0.09f + 0.02f * tall, 4, bark );
    const Vector3 c = { 0, trunk + r * 0.8f, 0 };
    m.blob( c, Vector3{ r, r * 0.86f, r }, look.m_top, static_cast<unsigned>( 911 + variant ), 0.2f );
    m.blob( Vector3{ r * 0.35f * ( h( 5 ) - 0.5f ), c.y + r * 0.45f, r * 0.35f * ( h( 6 ) - 0.5f ) }, Vector3{ r * 0.68f, r * 0.6f, r * 0.68f },
            scaleColor( look.m_top, 1.1f ), static_cast<unsigned>( 921 + variant ), 0.25f );
    // Blossom or fruit: little points all over the crown (a look whose second colour is its crown's has none).
    if ( look.m_alt.r != look.m_top.r || look.m_alt.g != look.m_top.g )
        for ( int i = 0; i < 9; ++i )
        {
            const float   a = Tau * ( static_cast<float>( i ) / 9.0f + 0.05f * h( 20 + i ) ), up = -0.25f + 0.9f * h( 40 + i );
            const float   out = r * ( 0.98f - 0.55f * std::max( 0.0f, up ) );
            const Vector3 p = { std::cos( a ) * out, c.y + r * up, std::sin( a ) * out };
            m.tri( Vector3{ p.x, p.y + 0.16f, p.z }, Vector3{ p.x - std::sin( a ) * 0.14f, p.y - 0.08f, p.z + std::cos( a ) * 0.14f },
                   Vector3{ p.x + std::sin( a ) * 0.14f, p.y - 0.08f, p.z - std::cos( a ) * 0.14f }, look.m_alt );
        }
    far.tube( Vector3{ 0, 0, 0 }, Vector3{ 0, trunk, 0 }, 0.12f, 3, bark );
    crown( far, c, r, r, r * 0.8f, 5, lerpColor( look.m_top, look.m_alt, 0.25f ), look.m_side, h( 4 ) * Tau );
}

/**
 * @brief The shapes.
 * @return them
 */
const FieldShapes &shapes()
{
    static const FieldShapes built = []
    {
        const std::vector<CropLook> &looks = cropLooks();
        FieldShapes                  s;
        s.m_heads.resize( looks.size() );
        s.m_trees.resize( looks.size() * 2 );
        s.m_far.resize( looks.size() * 2 );
        for ( size_t l = 0; l < looks.size(); ++l )
        {
            const CropLook &k = looks[l];
            MeshBuilder    &m = s.m_heads[l];
            for ( int i = 0; i < 5; ++i )
            {
                const float a = Tau * static_cast<float>( i ) / 5.0f + static_cast<float>( l ), d = 0.1f + 0.22f * hashFloat( l, i );
                const float tall = 0.12f + 0.22f * hashFloat( l + 1, i ), w = 0.07f;
                const Vector3 p = { std::cos( a ) * d, 0, std::sin( a ) * d };
                // A slim three-sided ear: its faces look up and out, so that it takes the light from every side.
                for ( int c = 0; c < 3; ++c )
                {
                    const float a0 = Tau * static_cast<float>( c ) / 3.0f, a1 = Tau * static_cast<float>( c + 1 ) / 3.0f;
                    m.tri3( Vector3{ p.x + std::cos( a1 ) * w, 0, p.z + std::sin( a1 ) * w },
                            Vector3{ p.x + std::cos( a0 ) * w, 0, p.z + std::sin( a0 ) * w }, Vector3{ p.x, tall, p.z }, k.m_top, k.m_top, k.m_alt );
                }
            }
            m.applySway( FlowerSway );
            if ( k.m_form == CropFormE::ORCHARD || k.m_form == CropFormE::PALMS )
                for ( uint64_t v = 0; v < 2; ++v )
                {
                    buildTree( s.m_trees[l * 2 + v], s.m_far[l * 2 + v], k, v + 1 );
                    s.m_trees[l * 2 + v].applySway( 0.12f );
                }
        }
        return s;
    }();
    return built;
}

/**
 * @brief The colour the ground of a field has between its rows, and the colour of its rows (the two alike: no rows).
 * @param[in]  field    the field
 * @param[in]  base     the land's own colour
 * @param[in]  colours  the place's field colours (nullptr: none)
 * @param[out] gap      between
 * @return the rows'
 */
Color groundColour( const Field &field, Color base, const Color *colours, Color &gap )
{
    const CropLook *look = lookOf( field );
    if ( !look )
    {
        Color c = lerpColor( base, Color{ 140, 150, 80, 255 }, 0.35f );
        if ( colours )
        {
            const float pick = hashFloat( field.m_hash, 3 );
            c = colours[pick < 0.4f ? 0 : pick < 0.75f ? 1 : 2];
        }
        gap = scaleColor( c, 0.86f );
        return c;
    }
    switch ( look->m_form )
    {
    case CropFormE::ROWS:
    case CropFormE::CUSHIONS:
    case CropFormE::BEDS: gap = look->m_alt; return lerpColor( look->m_top, look->m_side, 0.3f );
    case CropFormE::BARE: gap = scaleColor( look->m_top, 0.82f ); return look->m_top;
    case CropFormE::ORCHARD:
    case CropFormE::PALMS: gap = Color{ 104, 146, 62, 255 }; return Color{ 118, 158, 68, 255 };
    case CropFormE::MEADOW: gap = look->m_side; return look->m_top;
    case CropFormE::SHEAVES: gap = look->m_side; return look->m_top;
    case CropFormE::FLOODED: gap = FieldWater; return lerpColor( FieldWater, look->m_top, 0.25f );
    default: gap = lerpColor( look->m_top, look->m_side, 0.45f ); return lerpColor( look->m_top, look->m_side, 0.2f );
    }
}

/**
 * @brief The flat surface of a field on a quad: in two or three strips so that rows show far away.
 * @param[in,out] ground  the mesh
 * @param[in]     field   the field
 * @param[in]     q       the quad
 * @param[in]     top     the rows' colour
 * @param[in]     gap     and between them
 * @param[in]     lift    above the ground
 */
void surface( MeshBuilder &ground, const Field &field, const FieldQuad &q, Color top, Color gap, float lift )
{
    const CropLook *look = lookOf( field );
    const bool      water = look && look->m_form == CropFormE::FLOODED;
    const Mat       mat = water ? Mat{ 0.0f, 0.9f } : Mat{ -1.0f, 0.0f };
    const uint64_t  key = field.m_hash + static_cast<uint64_t>( q.m_segment ) * 16 + static_cast<uint64_t>( q.m_band );
    const bool      across = rowsAcross( field );
    if ( water )
    {
        strip( ground, q, 0.0f, 1.0f, lift, lift, broken( top, key, 0.05f, q.m_snowy ), mat );
        return;
    }
    if ( across )
    {
        // Rows up the field: a stripe per segment half.
        for ( int i = 0; i < 2; ++i )
            ground.quad( point( q, 0.5f * i, 0.0f, lift ), point( q, 0.5f * i, 1.0f, lift ), point( q, 0.5f * ( i + 1 ), 1.0f, lift ),
                         point( q, 0.5f * ( i + 1 ), 0.0f, lift ), broken( i ? gap : top, key + i, 0.1f, q.m_snowy ), mat );
        return;
    }
    const int n = q.m_band <= FieldBodyBands ? 1 : q.m_band <= 6 ? 4 : 3;
    for ( int i = 0; i < n; ++i )
        strip( ground, q, static_cast<float>( i ) / n, static_cast<float>( i + 1 ) / n, lift, lift,
               broken( n == 1 || i % 2 == 0 ? top : gap, key * 5 + i, 0.09f, q.m_snowy ), mat );
}

/**
 * @brief A dense crop (grain, rape, maize, cane): a flank with a rounded shoulder where the field ends towards the road,
 *        a top that rises and falls a little, ears or flowers standing out of it near the road, faces at the field's ends.
 * @param[in,out] near   near
 * @param[in,out] far    far
 * @param[in]     field  the field
 * @param[in]     q      the quad
 * @param[in]     look   the crop
 */
void block( MeshBuilder &near, MeshBuilder &far, const Field &field, const FieldQuad &q, const CropLook &look )
{
    const float h = look.m_height;
    const bool  front = q.m_band == field.m_band0;
    const float shoulder = front ? std::min( 0.3f, 1.2f / q.m_width ) : 0.33f;
    const float at[4] = { 0.0f, shoulder, front ? 0.62f : 0.66f, 1.0f };
    float       up[2][4];
    Color       col[2][4];
    for ( int e = 0; e < 2; ++e )
        for ( int i = 0; i < 4; ++i )
        {
            const uint64_t key = corner( q, e, i );
            up[e][i] = h * ( 0.9f + 0.2f * hashFloat( 0x70Full, key ) ) * ( front && i == 0 ? 0.68f : 1.0f );
            col[e][i] = broken( look.m_top, key, 0.2f, q.m_snowy );
        }
    for ( int i = 0; i < 3; ++i )
    {
        const Vector3 p[4] = { point( q, 0, at[i], up[0][i] ), point( q, 0, at[i + 1], up[0][i + 1] ),
                               point( q, 1, at[i + 1], up[1][i + 1] ), point( q, 1, at[i], up[1][i] ) };
        const Color   c[4] = { col[0][i], col[0][i + 1], col[1][i + 1], col[1][i] };
        const Mat     m[4] = {};
        near.quadV( p, c, m );
    }
    far.quad( point( q, 0, 0, up[0][0] ), point( q, 0, 1, up[0][3] ), point( q, 1, 1, up[1][3] ), point( q, 1, 0, up[1][0] ), col[0][1] );
    const Color flank = broken( look.m_side, corner( q, 0, 1 ), 0.16f, q.m_snowy );
    auto        both = [&]( Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color k )
    {
        near.quad( a, b, c, d, k );
        far.quad( a, b, c, d, k );
    };
    if ( front ) both( point( q, 0, 0 ), point( q, 1, 0 ), point( q, 1, 0, up[1][0] ), point( q, 0, 0, up[0][0] ), flank );
    for ( int e = 0; e < 2; ++e )
        if ( q.m_segment == ( e == 0 ? field.m_first : field.m_last ) )
            both( point( q, e, 0 ), point( q, e, 1 ), point( q, e, 1, up[e][3] ), point( q, e, 0, up[e][0] ), scaleColor( flank, 0.92f ) );
    if ( q.m_band == 1 && q.m_snowy < 0.4f )
    {
        const MeshBuilder &head = shapes().m_heads[static_cast<size_t>( field.m_crop->m_look )];
        const int          n = front ? 9 : 4;
        for ( int i = 0; i < n; ++i )
        {
            const uint64_t key = corner( q, 0, 0 ) * 32 + static_cast<uint64_t>( i );
            const float    u = ( static_cast<float>( i ) + hashFloat( 0x1Aull, key ) ) / n;
            const float    f = 0.02f + ( i % 2 ? shoulder * 0.9f : shoulder * 2.0f * hashFloat( 0x1Bull, key ) );
            const float    y = f < shoulder ? lerpf( up[0][0], up[0][1], f / shoulder ) : up[0][1];
            near.append( head, point( q, u, f, y - 0.06f ), hashFloat( 0x1Cull, key ) * Tau, 0.8f + 0.5f * hashFloat( 0x1Dull, key ) );
        }
    }
}

/**
 * @brief One rounded row between two points: two flanks and a crown.
 * @param[in,out] m      the mesh
 * @param[in]     a      its foot at one end
 * @param[in]     b      and at the other
 * @param[in]     half   half its width, as an offset across it
 * @param[in]     foot   where its leaves begin above the ground
 * @param[in]     ha     its height at a
 * @param[in]     hb     and at b
 * @param[in]     top    crown colour
 * @param[in]     side   flank colour
 */
void row( MeshBuilder &m, Vector3 a, Vector3 b, Vector3 half, float foot, float ha, float hb, Color top, Color side )
{
    auto p = [&]( Vector3 at, float across, float up )
    { return Vector3{ at.x + half.x * across, at.y + half.y * across + up, at.z + half.z * across }; };
    const float shoulder = 0.78f;
    for ( float s : { -1.0f, 1.0f } )
    {
        m.quad( p( a, s, foot ), p( b, s, foot ), p( b, s * 0.8f, hb * shoulder ), p( a, s * 0.8f, ha * shoulder ), side );
        m.quad( p( a, s * 0.8f, ha * shoulder ), p( b, s * 0.8f, hb * shoulder ), p( b, 0, hb ), p( a, 0, ha ), top );
    }
    // Its ends closed.
    for ( const auto &[at, h] : { std::pair{ a, ha }, std::pair{ b, hb } } )
    {
        m.tri( p( at, -1, foot ), p( at, -0.8f, h * shoulder ), p( at, 0.8f, h * shoulder ), side );
        m.tri( p( at, -1, foot ), p( at, 0.8f, h * shoulder ), p( at, 1, foot ), side );
        m.tri( p( at, -0.8f, h * shoulder ), p( at, 0, h ), p( at, 0.8f, h * shoulder ), top );
    }
}

/**
 * @brief Rows of a crop (potatoes, beet, vines, tea, lavender...): along the road or up the field; vines on posts and wires.
 * @param[in,out] near   near
 * @param[in,out] far    far
 * @param[in]     field  the field
 * @param[in]     q      the quad
 * @param[in]     look   the crop
 */
void rows( MeshBuilder &near, MeshBuilder &far, const Field &field, const FieldQuad &q, const CropLook &look )
{
    const bool  across = rowsAcross( field ) || look.m_height > 3.0f;
    const float pitch = std::max( 0.8f, look.m_pitch );
    const bool  posts = look.m_post && look.m_height <= 3.0f && q.m_band <= 2;
    const float foot = posts ? look.m_height * 0.3f : 0.0f;
    const int   most = q.m_band == 1 ? 5 : q.m_band == 2 ? 4 : 3;
    const float span = across ? 5.0f : q.m_width;
    const int   n = std::clamp( static_cast<int>( span / pitch ), 1, most );
    const float half = 0.5f * std::min( look.m_pitch > 0.0f ? look.m_pitch * 0.55f : 0.8f, span / n * 0.7f );
    const Color wood = { 122, 102, 82, 255 };
    for ( int r = 0; r < n; ++r )
    {
        const float at = ( static_cast<float>( r ) + 0.5f ) / n;
        Vector3     a, b, side;
        float       ha, hb;
        if ( across )
        {
            a = point( q, at, 0.0f ), b = point( q, at, 1.0f );
            side = Vector3Scale( Vector3Normalize( Vector3Subtract( point( q, 1, 0 ), point( q, 0, 0 ) ) ), half );
            ha = look.m_height * ( 0.92f + 0.16f * hashFloat( field.m_hash, static_cast<uint64_t>( q.m_segment * 8 + r ) ) );
            hb = ha;
        }
        else
        {
            a = point( q, 0.0f, at ), b = point( q, 1.0f, at );
            side = Vector3Scale( Vector3Normalize( Vector3Subtract( point( q, 0, 1 ), point( q, 0, 0 ) ) ), half );
            ha = look.m_height * ( 0.9f + 0.2f * hashFloat( field.m_hash + r, static_cast<uint64_t>( q.m_segment * 8 + q.m_band ) ) );
            hb = look.m_height * ( 0.9f + 0.2f * hashFloat( field.m_hash + r, static_cast<uint64_t>( ( q.m_segment + 1 ) * 8 + q.m_band ) ) );
        }
        Color top = look.m_top;
        if ( look.m_tulips )
        {
            static const Color tulip[4] = { { 214, 40, 52, 255 }, { 246, 214, 44, 255 }, { 236, 120, 170, 255 }, { 242, 238, 228, 255 } };
            top = tulip[( static_cast<uint64_t>( across ? q.m_segment + r : r + q.m_band ) + field.m_hash ) % 4];
        }
        const uint64_t key = corner( q, 0, 1 ) * 8 + static_cast<uint64_t>( r );
        const Color    t = broken( top, key, 0.18f, q.m_snowy ), s = broken( look.m_side, key + 3, 0.14f, q.m_snowy );
        if ( look.m_form == CropFormE::CUSHIONS )
        {
            const Vector3 mid = Vector3Lerp( a, b, 0.5f );
            const float   hm = ( ha + hb ) * 0.55f;
            row( near, a, mid, side, foot, ha * 0.8f, hm, t, s );
            row( near, mid, b, side, foot, hm, hb * 0.8f, scaleColor( t, 1.07f ), s );
        }
        else
            row( near, a, b, side, foot, ha, hb, t, s );
        far.quad( Vector3Add( Vector3Subtract( a, side ), Vector3{ 0, ha, 0 } ), Vector3Add( Vector3Add( a, side ), Vector3{ 0, ha, 0 } ),
                  Vector3Add( Vector3Add( b, side ), Vector3{ 0, hb, 0 } ), Vector3Add( Vector3Subtract( b, side ), Vector3{ 0, hb, 0 } ), t );
        if ( posts )
        {
            const float tall = look.m_height + 0.15f;
            near.box( Vector3Add( a, Vector3{ 0, tall * 0.5f, 0 } ), Vector3{ 0.05f, tall * 0.5f, 0.05f }, wood );
            for ( float y : { foot + 0.05f, tall - 0.1f } )
                near.quad( Vector3Add( a, Vector3{ 0, y, 0 } ), Vector3Add( b, Vector3{ 0, y, 0 } ), Vector3Add( b, Vector3{ 0, y + 0.025f, 0 } ),
                           Vector3Add( a, Vector3{ 0, y + 0.025f, 0 } ), Color{ 150, 150, 150, 255 } );
        }
    }
}

/**
 * @brief Heads in beds (cabbages, lettuce, pumpkins, melons): low domes in a grid.
 * @param[in,out] near   near
 * @param[in]     field  the field
 * @param[in]     q      the quad
 * @param[in]     look   the crop
 */
void beds( MeshBuilder &near, const Field &field, const FieldQuad &q, const CropLook &look )
{
    if ( q.m_band > 2 ) return;
    const int na = q.m_band == 1 ? 4 : 3, nf = std::clamp( static_cast<int>( q.m_width / std::max( 1.0f, look.m_pitch ) ), 2, 6 );
    for ( int a = 0; a < na; ++a )
        for ( int f = 0; f < nf; ++f )
        {
            const uint64_t key = corner( q, 0, 0 ) * 64 + static_cast<uint64_t>( a * 8 + f );
            const Color    c = ( f + static_cast<int>( field.m_hash % 3 ) ) % 3 == 0 ? look.m_side : look.m_top;
            const float    r = look.m_height * ( 0.8f + 0.5f * hashFloat( 0xBEDull, key ) );
            const Vector3  p = point( q, ( a + 0.3f + 0.4f * hashFloat( 0xBEEull, key ) ) / na, ( f + 0.5f ) / nf, r * 0.3f );
            crown( near, p, r, r * 0.8f, r * 0.3f, 5, broken( c, key, 0.14f, q.m_snowy ), scaleColor( c, 0.8f ), static_cast<float>( key % 7 ) );
        }
}

/**
 * @brief The trees of an orchard or a palm garden in their grid.
 * @param[in,out] near   near
 * @param[in,out] far    far
 * @param[in]     field  the field
 * @param[in]     q      the quad
 */
void trees( MeshBuilder &near, MeshBuilder &far, const Field &field, const FieldQuad &q )
{
    const size_t look = static_cast<size_t>( field.m_crop->m_look );
    const int    n = std::clamp( static_cast<int>( q.m_width / 6.5f + 0.5f ), 1, 3 );
    for ( int i = 0; i < n; ++i )
    {
        const uint64_t key = corner( q, 0, 0 ) * 8 + static_cast<uint64_t>( i );
        const size_t   v = look * 2 + ( hash64( key ) & 1u );
        const Vector3  p = point( q, 0.45f + 0.1f * hashFloat( 0x7EEull, key ), ( i + 0.45f + 0.1f * hashFloat( 0x7EFull, key ) ) / n, -0.05f );
        const float    scale = 0.88f + 0.24f * hashFloat( 0x7F0ull, key ), yaw = hashFloat( 0x7F1ull, key ) * Tau;
        near.append( shapes().m_trees[v], p, yaw, scale );
        far.append( shapes().m_far[v], p, yaw, scale );
    }
}

/**
 * @brief Seedlings in the water, sheaves on the stubble, tufts and flowers of a meadow with a hay rack here and there.
 * @param[in,out] near   near
 * @param[in]     field  the field
 * @param[in]     q      the quad
 * @param[in]     look   the crop
 */
void strewn( MeshBuilder &near, const Field &field, const FieldQuad &q, const CropLook &look )
{
    if ( look.m_form == CropFormE::FLOODED )
    {
        if ( q.m_band > 2 ) return;
        const int nf = std::clamp( static_cast<int>( q.m_width / 1.6f ), 3, 8 );
        for ( int a = 0; a < 5; ++a )
            for ( int f = 0; f < nf; ++f )
            {
                const Vector3 p = point( q, ( a + 0.5f ) / 5.0f, ( f + 0.5f ) / nf, 0.02f );
                for ( float d : { -0.09f, 0.09f } )
                    near.tri( Vector3{ p.x - 0.04f, p.y, p.z }, Vector3{ p.x + 0.04f, p.y, p.z }, Vector3{ p.x + d, p.y + look.m_height, p.z + d * 0.5f },
                              look.m_top );
            }
        return;
    }
    const int n = look.m_form == CropFormE::SHEAVES ? 3 : q.m_band == 1 ? 6 : q.m_band == 2 ? 3 : 0;
    for ( int i = 0; i < n; ++i )
    {
        const uint64_t key = corner( q, 0, 0 ) * 16 + static_cast<uint64_t>( i );
        const Vector3  p = point( q, ( i + hashFloat( 0x5E1ull, key ) ) / n, 0.05f + 0.9f * hashFloat( 0x5E2ull, key ) );
        if ( look.m_form == CropFormE::SHEAVES )
            crown( near, Vector3{ p.x, p.y + 0.25f, p.z }, 0.28f, look.m_height, 0.28f, 5, look.m_alt, scaleColor( look.m_alt, 0.8f ), static_cast<float>( i ) );
        else if ( q.m_snowy < 0.4f )
            near.append( shapes().m_heads[static_cast<size_t>( field.m_crop->m_look )], p, hashFloat( 0x5E3ull, key ) * Tau, 1.0f );
    }
    // A hay rack: three posts with hay hung over rails.
    if ( field.m_layout == FieldLayoutE::ALPINE && q.m_band == 2 && q.m_segment % 7 == static_cast<long>( field.m_hash % 7 ) &&
         q.m_snowy < 0.3f && hashFloat( field.m_hash, 11 ) < 0.6f )
    {
        const Color wood = { 112, 88, 62, 255 }, hay = { 190, 168, 96, 255 };
        const float f = 0.3f + 0.4f * hashFloat( field.m_hash, 12 );
        for ( float u : { 0.1f, 0.5f, 0.9f } )
            near.box( point( q, u, f, 0.8f ), Vector3{ 0.06f, 0.8f, 0.06f }, wood );
        for ( float y : { 0.5f, 0.95f, 1.4f } )
            row( near, point( q, 0.08f, f, y ), point( q, 0.92f, f, y ),
                 Vector3Scale( Vector3Normalize( Vector3Subtract( point( q, 0, 1 ), point( q, 0, 0 ) ) ), 0.2f ), -0.12f, 0.22f, 0.22f, hay,
                 scaleColor( hay, 0.82f ) );
    }
}

/**
 * @brief A field's crop on a quad, by its form.
 * @param[in,out] near   near
 * @param[in,out] far    far
 * @param[in]     field  the field
 * @param[in]     q      the quad
 */
void body( MeshBuilder &near, MeshBuilder &far, const Field &field, const FieldQuad &q )
{
    const CropLook *look = lookOf( field );
    if ( !look ) return;
    switch ( look->m_form )
    {
    case CropFormE::BLOCK: block( near, far, field, q, *look ); break;
    case CropFormE::ROWS:
    case CropFormE::CUSHIONS: rows( near, far, field, q, *look ); break;
    case CropFormE::BEDS: beds( near, field, q, *look ); break;
    case CropFormE::ORCHARD:
    case CropFormE::PALMS: trees( near, far, field, q ); break;
    case CropFormE::FLOODED:
    case CropFormE::SHEAVES:
    case CropFormE::MEADOW: strewn( near, field, q, *look ); break;
    default: break;   // bare ground; groves and bales are the baker's
    }
}

/**
 * @brief How many level steps a band of a terraced field is cut into: fixed by its width, so that the steps run on.
 * @param[in] q  the quad
 * @return 2..6
 */
int stepsOf( const FieldQuad &q )
{
    return std::clamp( static_cast<int>( q.m_width / 5.5f + 0.5f ), 2, 6 );
}

}   // namespace

bool fieldTerraced( const Field &field, const FieldQuad &q )
{
    return field.m_layout == FieldLayoutE::TERRACES &&
           std::max( std::abs( q.m_p[0][1].y - q.m_p[0][0].y ), std::abs( q.m_p[1][1].y - q.m_p[1][0].y ) ) > 0.7f;
}

void fieldGroundAppend( MeshBuilder &ground, MeshBuilder &near, MeshBuilder &far, const Field &field, const FieldQuad &q,
                        Color base, const Color *colours, bool crop )
{
    Color       gap;
    const Color top = groundColour( field, base, colours, gap );
    const float riseNear = q.m_p[0][1].y - q.m_p[0][0].y, riseFar = q.m_p[1][1].y - q.m_p[1][0].y;
    if ( fieldTerraced( field, q ) && q.m_band > FieldStepBands )
    {
        // Far off the steps are only stripes along the slope: real risers would stand there as dark walls.
        constexpr int Stripes = 6;
        for ( int i = 0; i < Stripes; ++i )
        {
            const float f0 = static_cast<float>( i ) / Stripes, f1 = static_cast<float>( i + 1 ) / Stripes;
            FieldQuad   strip = q;
            for ( int e = 0; e < 2; ++e )
            {
                strip.m_p[e][0] = Vector3Lerp( q.m_p[e][0], q.m_p[e][1], f0 );
                strip.m_p[e][1] = Vector3Lerp( q.m_p[e][0], q.m_p[e][1], f1 );
            }
            strip.m_width = q.m_width / Stripes;
            const Color c = i % 2 ? top : lerpColor( top, field.m_edge == FieldEdgeE::WALL ? Stone : Earth, 0.4f );
            surface( ground, field, strip, c, c, 0.0f );
        }
        return;
    }
    if ( fieldTerraced( field, q ) )
    {
        const int   n = stepsOf( q );
        const Color riser = lerpColor( field.m_edge == FieldEdgeE::WALL ? Stone : Earth, top, 0.3f );
        // The land under the steps, so that nothing gapes.
        surface( ground, field, q, top, gap, 0.0f );
        for ( int i = 0; i < n; ++i )
        {
            const float f0 = static_cast<float>( i ) / n, f1 = static_cast<float>( i + 1 ) / n;
            FieldQuad   step = q;
            for ( int e = 0; e < 2; ++e )
            {
                const Vector3 a = Vector3Lerp( q.m_p[e][0], q.m_p[e][1], f0 ), b = Vector3Lerp( q.m_p[e][0], q.m_p[e][1], f1 );
                const float   level = std::max( a.y, b.y ) + 0.05f;
                step.m_p[e][0] = { a.x, level, a.z };
                step.m_p[e][1] = { b.x, level, b.z };
            }
            step.m_width = q.m_width / n;
            // The riser on the low side of the step.
            const bool  rising = riseNear + riseFar > 0.0f;
            const float at = rising ? f0 : f1;
            const int   v = rising ? 0 : 1;
            Vector3     l0 = Vector3Lerp( q.m_p[0][0], q.m_p[0][1], at ), l1 = Vector3Lerp( q.m_p[1][0], q.m_p[1][1], at );
            l0.y -= 0.1f;
            l1.y -= 0.1f;
            const uint64_t key = corner( q, 0, 0 ) * 8 + static_cast<uint64_t>( i );
            ground.quad( l0, l1, step.m_p[1][v], step.m_p[0][v], broken( riser, key, 0.2f, q.m_snowy * 0.6f ) );
            // A lip of grass or stone along the riser's top.
            const float lip = rising ? 0.12f : 0.88f;
            ground.quad( step.m_p[0][v], step.m_p[1][v], Vector3Add( Vector3Lerp( step.m_p[1][0], step.m_p[1][1], lip ), { 0, 0.14f, 0 } ),
                         Vector3Add( Vector3Lerp( step.m_p[0][0], step.m_p[0][1], lip ), { 0, 0.14f, 0 } ),
                         broken( field.m_edge == FieldEdgeE::WALL ? Stone : Color{ 96, 140, 58, 255 }, key + 1, 0.14f, q.m_snowy ) );
            surface( ground, field, step, i % 2 ? scaleColor( top, 0.93f ) : top, gap, 0.02f );
            if ( q.m_band <= FieldBodyBands && crop )
            {
                Field one = field;   // (a step's crop has no shoulder and no end faces of its own)
                one.m_band0 = 0;
                one.m_first = -1, one.m_last = -1;
                const CropLook *look = lookOf( field );
                if ( look && look->m_height <= 1.6f ) body( near, far, one, step );
            }
        }
        return;
    }
    if ( field.m_layout == FieldLayoutE::PIVOT )
    {
        // A watered circle in a dry square.
        const float du = 2.0f * ( static_cast<float>( q.m_segment - field.m_first ) + 0.5f ) /
                             static_cast<float>( field.m_last - field.m_first + 1 ) - 1.0f;
        const float near0 = LandOffsets[field.m_band0], far1 = LandOffsets[field.m_band1 + 1];
        const float dv = 2.0f * ( 0.5f * ( LandOffsets[q.m_band] + LandOffsets[q.m_band + 1] ) - near0 ) / ( far1 - near0 ) - 1.0f;
        if ( du * du + dv * dv > 1.0f )
        {
            const Color dry = lerpColor( base, Color{ 186, 160, 110, 255 }, 0.6f );
            surface( ground, field, q, dry, dry, 0.0f );
            return;
        }
    }
    surface( ground, field, q, top, gap, 0.0f );
}

void fieldCropAppend( MeshBuilder &near, MeshBuilder &far, const Field &field, const FieldQuad &q )
{
    if ( q.m_band > FieldBodyBands ) return;
    body( near, far, field, q );
}

void fieldEdgeAppend( MeshBuilder &near, MeshBuilder &far, const Field &field, const FieldQuad &q )
{
    if ( q.m_band > FieldEdgeBands || field.m_edge == FieldEdgeE::NONE ) return;
    const bool along = q.m_band == field.m_band0, acrossIt = q.m_segment == field.m_first;
    if ( !along && !acrossIt ) return;
    // The two lines it may run along: the field's road side and its first segment's end.
    for ( int line = 0; line < 2; ++line )
    {
        if ( !( line == 0 ? along : acrossIt ) ) continue;
        const Vector3  a = q.m_p[0][0], b = line == 0 ? q.m_p[1][0] : q.m_p[0][1];
        const Vector3  way = Vector3Subtract( b, a ), flat = Vector3Normalize( Vector3{ way.x, 0, way.z } );
        const Vector3  side = { -flat.z, 0, flat.x };
        const uint64_t key = corner( q, 0, 0 ) * 4 + static_cast<uint64_t>( line );
        auto           at = [&]( float t, float out, float up )
        {
            Vector3 p = Vector3Lerp( a, b, t );
            return Vector3{ p.x + side.x * out, p.y + up, p.z + side.z * out };
        };
        auto both = [&]( Vector3 p0, Vector3 p1, Vector3 p2, Vector3 p3, Color c, Mat mat )
        {
            near.quad( p0, p1, p2, p3, c, mat );
            if ( q.m_band <= 3 ) far.quad( p0, p1, p2, p3, c, mat );
        };
        const float length = Vector3Length( way );
        switch ( field.m_edge )
        {
        case FieldEdgeE::HEDGE:
        case FieldEdgeE::WALL:
        {
            const bool wall = field.m_edge == FieldEdgeE::WALL;
            const int  n = std::clamp( static_cast<int>( length / 2.5f ), 1, 8 );
            for ( int i = 0; i < n; ++i )
            {
                const float t0 = static_cast<float>( i ) / n, t1 = static_cast<float>( i + 1 ) / n;
                const float h = wall ? 0.6f + 0.2f * hashFloat( 0xED1ull, key * 16 + i ) : 0.85f + 0.55f * hashFloat( 0xED1ull, key * 16 + i );
                const Color c = broken( wall ? Stone : Color{ 58, 100, 44, 255 }, key * 16 + i, wall ? 0.3f : 0.24f, q.m_snowy * 0.7f );
                row( near, at( t0, 0, 0 ), at( t1, 0, 0 ), Vector3Scale( side, wall ? 0.28f : 0.6f ), 0.0f, h, h, scaleColor( c, 1.12f ), c );
                if ( q.m_band <= 3 )
                    far.quad( at( t0, 0, 0 ), at( t1, 0, 0 ), at( t1, 0, h ), at( t0, 0, h ), c );
            }
            break;
        }
        case FieldEdgeE::DITCH:
            both( at( 0, -0.7f, 0.04f ), at( 0, 0.7f, 0.04f ), at( 1, 0.7f, 0.04f ), at( 1, -0.7f, 0.04f ), { 74, 106, 128, 255 }, { 0.0f, 0.85f } );
            for ( float s : { -1.0f, 1.0f } )
                near.quad( at( 0, s * 0.7f, 0.04f ), at( 1, s * 0.7f, 0.04f ), at( 1, s * 1.0f, 0.22f ), at( 0, s * 1.0f, 0.22f ),
                           broken( { 100, 146, 60, 255 }, key + static_cast<uint64_t>( s + 2 ), 0.1f, q.m_snowy ) );
            break;
        case FieldEdgeE::BUND:
            for ( float s : { -1.0f, 1.0f } )
                both( at( 0, s * 0.45f, 0.0f ), at( 1, s * 0.45f, 0.0f ), at( 1, 0, 0.3f ), at( 0, 0, 0.3f ),
                      broken( s < 0 ? Earth : Color{ 112, 136, 62, 255 }, key, 0.14f, q.m_snowy ), {} );
            break;
        case FieldEdgeE::TRACK:
        {
            const Color c = broken( { 160, 134, 96, 255 }, key, 0.1f, q.m_snowy );
            both( at( 0, -1.3f, 0.05f ), at( 0, 1.3f, 0.05f ), at( 1, 1.3f, 0.05f ), at( 1, -1.3f, 0.05f ), c, {} );
            near.quad( at( 0, -0.25f, 0.07f ), at( 0, 0.25f, 0.07f ), at( 1, 0.25f, 0.07f ), at( 1, -0.25f, 0.07f ),
                       broken( { 110, 138, 66, 255 }, key + 1, 0.1f, q.m_snowy ) );
            break;
        }
        case FieldEdgeE::TREES:
        {
            const int n = std::max( 1, static_cast<int>( length / 8.0f ) );
            for ( int i = 0; i < n; ++i )
            {
                const uint64_t k = key * 8 + static_cast<uint64_t>( i );
                if ( hashFloat( 0xED3ull, k ) < 0.25f || ( line == 0 && q.m_segment % 2 ) ) continue;
                const float   h = 4.5f + 3.0f * hashFloat( 0xED4ull, k );
                const Vector3 p = at( ( i + 0.5f ) / n, 0, 0 );
                const Color   c = broken( { 74, 118, 52, 255 }, k, 0.24f, q.m_snowy * 0.6f );
                near.tube( p, Vector3{ p.x, p.y + h * 0.45f, p.z }, 0.18f, 4, { 92, 72, 54, 255 } );
                near.blob( Vector3{ p.x, p.y + h * 0.66f, p.z }, Vector3{ h * 0.24f, h * 0.34f, h * 0.24f }, c, static_cast<unsigned>( k % 5 ), 0.22f );
                far.tube( p, Vector3{ p.x, p.y + h * 0.45f, p.z }, 0.18f, 3, { 92, 72, 54, 255 } );
                crown( far, Vector3{ p.x, p.y + h * 0.66f, p.z }, h * 0.24f, h * 0.34f, h * 0.3f, 5, c, scaleColor( c, 0.8f ),
                       static_cast<float>( k % 6 ) );
            }
            break;
        }
        case FieldEdgeE::FENCE:
        {
            const Color wood = broken( { 120, 98, 74, 255 }, key, 0.1f, q.m_snowy * 0.4f );
            const int   n = std::clamp( static_cast<int>( length / 5.0f ), 1, 8 );
            for ( int i = 0; i < n; ++i ) near.box( at( static_cast<float>( i ) / n, 0, 0.55f ), { 0.06f, 0.55f, 0.06f }, wood );
            for ( float y : { 0.55f, 0.95f } ) both( at( 0, 0, y ), at( 1, 0, y ), at( 1, 0, y + 0.07f ), at( 0, 0, y + 0.07f ), wood, {} );
            break;
        }
        default: break;
        }
    }
}

}   // namespace sunstreak
