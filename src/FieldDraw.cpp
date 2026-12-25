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
#include <cstdint>
#include <cstring>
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
constexpr int   FieldFarRows = 6;                            ///< the farthest band that shows rows and borders (150 m)
constexpr Mat   Ragged{ LeafMat, 0.0f };                     ///< leaves with a ragged rim (the sides of what grows)
constexpr Mat   Dappled{ -0.09f, 0.0f };                     ///< leaf dapples without holes (tops seen flat)
constexpr float StepSoft = 0.35f;                            ///< how far a step's tread leans with the slope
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
    // Hops climb their wires in rows that run away from the road.
    if ( field.m_crop && cropLooks()[static_cast<size_t>( field.m_crop->m_look )].m_height > 3.0f ) return true;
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
    const float r = tall * 0.42f, trunk = tall * 0.14f;
    m.tube( Vector3{ 0, 0, 0 }, Vector3{ 0, trunk + 0.3f, 0 }, 0.09f + 0.02f * tall, 4, bark );
    const Vector3 c = { 0, trunk + r * 0.72f, 0 };
    const size_t first = m.vertexCount();
    m.blob( c, Vector3{ r * 1.15f, r * 0.76f, r * 1.1f }, look.m_top, static_cast<unsigned>( 911 + variant ), 0.2f );
    m.blob( Vector3{ r * 0.9f * ( h( 5 ) - 0.5f ), c.y + r * 0.4f, r * 0.9f * ( h( 6 ) - 0.5f ) }, Vector3{ r * 0.68f, r * 0.6f, r * 0.68f },
            scaleColor( look.m_top, 1.1f ), static_cast<unsigned>( 921 + variant ), 0.25f );
    m.smoothNormals( first, 85.0f );
    m.leaves( first );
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
    case CropFormE::CUSHIONS: gap = scaleColor( look->m_side, 0.5f ); return lerpColor( look->m_top, look->m_side, 0.3f );
    case CropFormE::ROWS:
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
    if ( look && look->m_form == CropFormE::CUSHIONS && q.m_band > 2 && q.m_band <= FieldFarRows + 1 )
    {
        // A pattern of cushions on the dark of the lanes.
        const int count = std::clamp( static_cast<int>( q.m_width / 3.0f ), 3, 6 );
        strip( ground, q, 0.0f, 1.0f, lift, lift, broken( gap, key, 0.1f, q.m_snowy ), Dappled );
        for ( int i = 0; i < count; ++i )
            for ( int k = 0; k < 2; ++k )
            {
                const float u0 = 0.5f * k + ( i % 2 ? 0.15f : 0.02f ), u1 = u0 + 0.34f;
                const float f0 = ( i + 0.12f ) / count, f1 = ( i + 0.88f ) / count;
                ground.quad( point( q, u0, f0, lift + 0.12f ), point( q, u0, f1, lift + 0.12f ), point( q, u1, f1, lift + 0.12f ),
                             point( q, u1, f0, lift + 0.12f ), broken( top, key * 16 + i * 2 + k, 0.18f, q.m_snowy ), Dappled );
            }
        return;
    }
    // Meadows are mown in strips; far off the rows and mown lanes are drawn stronger, or the land looks empty.
    const bool meadow = look && look->m_form == CropFormE::MEADOW;
    const bool far = q.m_band > FieldBodyBands && q.m_band <= FieldFarRows;
    const int  n = far ? 4 : q.m_band > FieldFarRows ? 3 : meadow ? 3 : 1;
    const Color other = far ? lerpColor( gap, scaleColor( top, 0.78f ), 0.65f ) : meadow ? scaleColor( top, 0.9f ) : gap;
    for ( int i = 0; i < n; ++i )
        strip( ground, q, static_cast<float>( i ) / n, static_cast<float>( i + 1 ) / n, lift, lift,
               broken( i % 2 == 0 ? top : other, key * 5 + i, 0.09f, q.m_snowy ), mat );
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
        const Mat     m[4] = { Dappled, Dappled, Dappled, Dappled };
        near.quadV( p, c, m );
    }
    far.quad( point( q, 0, 0, up[0][0] ), point( q, 0, 1, up[0][3] ), point( q, 1, 1, up[1][3] ), point( q, 1, 0, up[1][0] ), col[0][1] );
    // (A little of the top's colour in it: a flank in the shade must not stand there as a dark wall.)
    const Color flank = broken( lerpColor( look.m_side, look.m_top, 0.3f ), corner( q, 0, 1 ), 0.16f, q.m_snowy );
    auto        both = [&]( Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color k )
    {
        near.quad( a, b, c, d, k, Ragged );
        far.quad( a, b, c, d, k, Ragged );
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
 * @brief A long body of leaves between two points with a softly rounded top: smooth across, ragged at its rim.
 * @param[in,out] m     the mesh
 * @param[in]     a     its foot at one end
 * @param[in]     b     and at the other
 * @param[in]     half  half its width, as an offset across it
 * @param[in]     foot  where its leaves begin above the ground
 * @param[in]     ha    its height at a
 * @param[in]     hb    and at b
 * @param[in]     top   crown colour
 * @param[in]     side  flank colour
 * @param[in]     capA  close its end at a
 * @param[in]     capB  and at b
 * @param[in]     slim  further out: two smooth flanks up to the crown, half the triangles
 */
void leafRow( MeshBuilder &m, Vector3 a, Vector3 b, Vector3 half, float foot, float ha, float hb, Color top, Color side, bool capA,
              bool capB, bool slim = false )
{
    static const float across[5] = { 1.0f, 0.82f, 0.0f, -0.82f, -1.0f }, up[5] = { 0.0f, 0.78f, 1.0f, 0.78f, 0.0f };
    const float        wide = std::max( 0.01f, Vector3Length( half ) );
    const Vector3      out = Vector3Scale( half, 1.0f / wide );
    auto p = [&]( Vector3 at, float h, int k )
    { return Vector3{ at.x + half.x * across[k], at.y + half.y * across[k] + foot + ( h - foot ) * up[k], at.z + half.z * across[k] }; };
    Vector3 n[5];
    Color   c[5];
    for ( int k = 0; k < 5; ++k )
    {
        n[k] = Vector3Normalize( Vector3{ out.x * across[k], 0.25f + up[k] * up[k], out.z * across[k] } );
        c[k] = lerpColor( side, top, up[k] );
    }
    auto strip4 = [&]( int k, bool whole )
    {
        m.triSmooth( p( a, ha, k ), p( b, hb, k ), p( b, hb, k + 1 ), n[k], n[k], n[k + 1], c[k], c[k], c[k + 1] );
        if ( whole ) m.fronded( { 0, 0, 0 }, { 0, 0, 0 } );
        m.triSmooth( p( a, ha, k ), p( b, hb, k + 1 ), p( a, ha, k + 1 ), n[k], n[k + 1], n[k + 1], c[k], c[k + 1], c[k + 1] );
        if ( whole ) m.fronded( { 0, 0, 0 }, { 0, 0, 0 } );
    };
    if ( slim )
    {
        const size_t whole = m.vertexCount();
        for ( int k = 0; k < 4; k += 2 )
        {
            m.triSmooth( p( a, ha, k ), p( b, hb, k ), p( b, hb, k + 2 ), n[k], n[k], n[k + 2], c[k], c[k], c[k + 2] );
            m.triSmooth( p( a, ha, k ), p( b, hb, k + 2 ), p( a, ha, k + 2 ), n[k], n[k + 2], n[k + 2], c[k], c[k + 2], c[k + 2] );
        }
        m.leaves( whole );
        return;
    }
    strip4( 0, true );
    strip4( 3, true );
    const size_t crown = m.vertexCount();
    strip4( 1, false );
    strip4( 2, false );
    if ( capA )
        for ( int k = 1; k < 4; ++k ) m.tri( p( a, ha, 0 ), p( a, ha, k ), p( a, ha, k + 1 ), side );
    if ( capB )
        for ( int k = 1; k < 4; ++k ) m.tri( p( b, hb, 0 ), p( b, hb, k ), p( b, hb, k + 1 ), side );
    m.leaves( crown );
}

/**
 * @brief A slim column of hops up its string: of even width, a little uneven, narrowing only at the tip, leaves to the ground.
 * @param[in,out] m      the mesh
 * @param[in]     at     its foot
 * @param[in]     high   its height
 * @param[in]     sides  corners round
 * @param[in]     top    colour above
 * @param[in]     side   colour below
 * @param[in]     key    what makes it uneven
 */
void hopColumn( MeshBuilder &m, Vector3 at, float high, int sides, Color top, Color side, uint64_t key )
{
    static const float level[5] = { 0.0f, 0.3f, 0.64f, 0.9f, 1.0f }, wide[5] = { 0.4f, 0.46f, 0.42f, 0.36f, 0.04f };
    const size_t       first = m.vertexCount();
    auto p = [&]( int ring, int i )
    {
        const int   j = i % sides;
        const float a = Tau * ( static_cast<float>( j ) + 0.5f * static_cast<float>( ring & 1 ) ) / static_cast<float>( sides );
        const float r = wide[ring] * ( 0.85f + 0.3f * hashFloat( key, static_cast<uint64_t>( ring * 8 + j ) ) );
        return Vector3{ at.x + std::cos( a ) * r, at.y + level[ring] * high, at.z + std::sin( a ) * r };
    };
    auto normal = [&]( int ring, int i )
    {
        const Vector3 v = p( ring, i );
        return Vector3Normalize( Vector3{ v.x - at.x, 0.15f, v.z - at.z } );
    };
    for ( int ring = 0; ring < 4; ++ring )
    {
        const Color low = lerpColor( side, top, level[ring] ), up = lerpColor( side, top, level[ring + 1] );
        for ( int i = 0; i < sides; ++i )
        {
            m.triSmooth( p( ring, i ), p( ring, i + 1 ), p( ring + 1, i + 1 ), normal( ring, i ), normal( ring, i + 1 ),
                         normal( ring + 1, i + 1 ), low, low, up );
            m.triSmooth( p( ring, i ), p( ring + 1, i + 1 ), p( ring + 1, i ), normal( ring, i ), normal( ring + 1, i + 1 ),
                         normal( ring + 1, i ), low, up, up );
        }
    }
    m.leaves( first );
}

/**
 * @brief Sunflowers: single stalks with leaves and a head tilted to the road along the field's front, behind them a surface
 *        dappled yellow and green.
 * @param[in,out] near   near
 * @param[in,out] far    far
 * @param[in]     field  the field
 * @param[in]     q      the quad
 * @param[in]     look   the crop
 */
void sunflowers( MeshBuilder &near, MeshBuilder &far, const Field &field, const FieldQuad &q, const CropLook &look )
{
    const float h = look.m_height;
    const bool  front = q.m_band == field.m_band0;
    const Color green = { 82, 130, 46, 255 }, leaf = { 96, 148, 52, 255 }, heart = { 90, 62, 34, 255 };
    const Color petal = field.m_month == 8 ? Color{ 188, 148, 46, 255 } : Color{ 250, 206, 40, 255 };
    const float from = front ? std::min( 0.5f, 2.3f / q.m_width ) : 0.0f;
    // The mass behind: every corner yellow or green by its spot, as high as the heads.
    constexpr int Across = 3;
    for ( int i = 0; i < Across; ++i )
    {
        const float f0 = from + ( 1.0f - from ) * static_cast<float>( i ) / Across,
                    f1 = from + ( 1.0f - from ) * static_cast<float>( i + 1 ) / Across;
        const Vector3 p[4] = { point( q, 0, f0, h * 0.92f ), point( q, 0, f1, h ), point( q, 1, f1, h ), point( q, 1, f0, h * 0.92f ) };
        Color         c[4];
        for ( int k = 0; k < 4; ++k )
        {
            const uint64_t key = corner( q, k / 2, i + ( k == 1 || k == 2 ? 1 : 0 ) );
            c[k] = broken( hashFloat( 0x5F1ull, key ) < 0.5f ? petal : green, key, 0.2f, q.m_snowy );
        }
        const Mat m[4] = { Dappled, Dappled, Dappled, Dappled };
        near.quadV( p, c, m );
        far.quad( p[0], p[1], p[2], p[3], lerpColor( green, petal, i % 2 ? 0.55f : 0.35f ), Dappled );
    }
    const Color wall = broken( lerpColor( leaf, petal, 0.3f ), corner( q, 0, 1 ), 0.16f, q.m_snowy );
    auto        both = [&]( Vector3 a, Vector3 b, Vector3 c, Vector3 d )
    {
        near.quad( a, b, c, d, wall, Ragged );
        far.quad( a, b, c, d, wall, Ragged );
    };
    for ( int e = 0; e < 2; ++e )
        if ( q.m_segment == ( e == 0 ? field.m_first : field.m_last ) )
            both( point( q, e, from ), point( q, e, 1 ), point( q, e, 1, h ), point( q, e, from, h * 0.92f ) );
    if ( front ) both( point( q, 0, from ), point( q, 1, from ), point( q, 1, from, h * 0.92f ), point( q, 0, from, h * 0.92f ) );
    if ( !front || q.m_band > 2 ) return;
    const Vector3 along = Vector3Normalize( Vector3Subtract( point( q, 1, 0 ), point( q, 0, 0 ) ) );
    const Vector3 toRoad = Vector3Normalize( Vector3Subtract( point( q, 0.5f, 0 ), point( q, 0.5f, 1 ) ) );
    const int     count = q.m_band == 1 ? 6 : 4;
    for ( int row = 0; row < 2; ++row )
        for ( int i = 0; i < count; ++i )
        {
            const uint64_t key = corner( q, 0, 0 ) * 32 + static_cast<uint64_t>( row * 8 + i );
            const Vector3  p = point( q, ( i + 0.25f + 0.5f * hashFloat( 0x5F2ull, key ) ) / count, ( 0.35f + 1.1f * row ) / q.m_width );
            const float    tall = h * ( 0.86f + 0.2f * hashFloat( 0x5F3ull, key ) );
            auto           at = [&]( float a, float r, float y )
            { return Vector3{ p.x + along.x * a + toRoad.x * r, p.y + y, p.z + along.z * a + toRoad.z * r }; };
            near.tri( at( -0.035f, 0, 0 ), at( 0.035f, 0, 0 ), at( 0, 0, tall ), green );
            near.tri( at( 0, 0, tall * 0.35f ), at( 0.34f, 0.08f, tall * 0.47f ), at( 0.08f, 0.02f, tall * 0.55f ), leaf );
            near.tri( at( 0, 0, tall * 0.5f ), at( -0.34f, 0.08f, tall * 0.62f ), at( -0.08f, 0.02f, tall * 0.7f ), leaf );
            // The head: petals round a dark heart, nodding towards the road.
            constexpr int Sides = 6;
            auto          rim = [&]( int k, float r, float out )
            {
                const float a = Tau * static_cast<float>( k ) / Sides, c = std::cos( a ) * r, s = std::sin( a ) * r;
                return at( c, out - s * 0.3f, tall + s * 0.95f );
            };
            for ( int k = 0; k < Sides; ++k )
                near.tri( at( 0, 0.05f, tall ), rim( k, 0.24f, 0.03f ), rim( k + 1, 0.24f, 0.03f ), petal );
            for ( int k = 0; k < Sides; k += 2 )
                near.tri( at( 0, 0.09f, tall ), rim( k, 0.11f, 0.09f ), rim( k + 2, 0.11f, 0.09f ), heart );
        }
}

/**
 * @brief Maize, sorghum, millet and cane: a ridged mass whose rows run along the road, with a ragged upper edge and heads
 *        standing out of it, and in front of it single stalks with drooping leaves in two rows.
 * @param[in,out] near   near
 * @param[in,out] far    far
 * @param[in]     field  the field
 * @param[in]     q      the quad
 * @param[in]     look   the crop
 */
void stalks( MeshBuilder &near, MeshBuilder &far, const Field &field, const FieldQuad &q, const CropLook &look )
{
    const float h = look.m_height;
    const bool  front = q.m_band == field.m_band0;
    const bool  cane = std::strcmp( look.m_name, "sugar_cane" ) == 0;
    const bool  maize = std::strncmp( look.m_name, "maize", 5 ) == 0;
    Color       top = look.m_top, side = look.m_side, head = look.m_alt;
    if ( maize && field.m_month == 8 )
    {   // (September: the maize turns)
        const Color straw = { 190, 166, 90, 255 };
        top = lerpColor( top, straw, 0.45f ), side = lerpColor( side, straw, 0.35f );
    }
    const Vector3 Up = { 0.0f, 1.0f, 0.0f };
    const float   from = front ? std::min( 0.5f, 2.5f / q.m_width ) : 0.0f;
    // The mass: a ridge per row, dark troughs between, every crest its own height.
    const int rowsIn = q.m_band <= 2 ? 3 : 2;
    for ( int i = 0; i < rowsIn; ++i )
    {
        const float f0 = from + ( 1.0f - from ) * static_cast<float>( i ) / rowsIn,
                    f1 = from + ( 1.0f - from ) * static_cast<float>( i + 1 ) / rowsIn, fm = 0.5f * ( f0 + f1 );
        const float    y0 = h * 0.62f;
        const uint64_t k0 = corner( q, 0, i ), k1 = corner( q, 1, i );
        const float    c0 = h * ( 0.76f + 0.2f * hashFloat( 0x57Aull, k0 ) ), c1 = h * ( 0.76f + 0.2f * hashFloat( 0x57Aull, k1 ) );
        const Color    low = broken( side, k0, 0.16f, q.m_snowy ), high = broken( top, k0 + 1, 0.22f, q.m_snowy );
        for ( int half = 0; half < 2; ++half )
        {
            const float   a = half ? f1 : f0;
            const Vector3 p[4] = { point( q, 0, a, y0 ), point( q, 0, fm, c0 ), point( q, 1, fm, c1 ), point( q, 1, a, y0 ) };
            const Color   c[4] = { low, high, high, low };
            const Mat     m[4] = { Dappled, Dappled, Dappled, Dappled };
            near.quadV( p, c, m );
        }
    }
    far.quad( point( q, 0, from, h * 0.8f ), point( q, 0, 1, h * 0.8f ), point( q, 1, 1, h * 0.8f ), point( q, 1, from, h * 0.8f ),
              broken( lerpColor( top, side, 0.3f ), corner( q, 0, 1 ), 0.16f, q.m_snowy ), Dappled );
    // Its flanks towards the road and at the field's ends: leaves up to a good half, single tops above.
    const Color flank = broken( lerpColor( side, top, 0.35f ), corner( q, 0, 1 ), 0.16f, q.m_snowy );
    auto        ragged = [&]( Vector3 a, Vector3 b, uint64_t key )
    {
        const Vector3 wall = { 0.0f, h * 0.5f, 0.0f };
        near.quad( a, b, Vector3Add( b, wall ), Vector3Add( a, wall ), flank, Ragged );
        far.quad( a, b, Vector3Add( b, Vector3{ 0, h * 0.8f, 0 } ), Vector3Add( a, Vector3{ 0, h * 0.8f, 0 } ), flank, Ragged );
        constexpr int Teeth = 6;
        for ( int t = 0; t < Teeth; ++t )
        {
            const Vector3 l = Vector3Add( Vector3Lerp( a, b, static_cast<float>( t ) / Teeth ), wall ),
                          r = Vector3Add( Vector3Lerp( a, b, static_cast<float>( t + 1 ) / Teeth ), wall );
            Vector3       tip = Vector3Lerp( l, r, 0.5f );
            tip.y += h * ( 0.14f + 0.32f * hashFloat( 0x57Bull, key * 8 + t ) );
            near.triSmooth( l, r, tip, Up, Up, Up, flank, flank, broken( top, key + t, 0.2f, q.m_snowy ) );
        }
    };
    if ( front ) ragged( point( q, 0, from ), point( q, 1, from ), corner( q, 0, 0 ) );
    for ( int e = 0; e < 2; ++e )
        if ( q.m_segment == ( e == 0 ? field.m_first : field.m_last ) ) ragged( point( q, e, from ), point( q, e, 1 ), corner( q, e, 2 ) );
    if ( q.m_band > 2 || q.m_snowy >= 0.4f ) return;

    const Vector3 along = Vector3Normalize( Vector3Subtract( point( q, 1, 0 ), point( q, 0, 0 ) ) );
    const Vector3 toRoad = Vector3Normalize( Vector3Subtract( point( q, 0.5f, 0 ), point( q, 0.5f, 1 ) ) );
    // What a stalk carries at its top: maize its tassel, sorghum and millet a head, cane nothing.
    auto crownOf = [&]( Vector3 p, float size )
    {
        if ( cane ) return;
        if ( maize )
        {
            for ( float lean : { -0.16f, 0.02f, 0.17f } )
                near.triSmooth( Vector3{ p.x - 0.025f, p.y, p.z }, Vector3{ p.x + 0.025f, p.y, p.z },
                                Vector3{ p.x + along.x * lean, p.y + size * ( lean == 0.02f ? 0.38f : 0.27f ), p.z + along.z * lean }, Up, Up, Up,
                                head, head, scaleColor( head, 1.1f ) );
            return;
        }
        const Vector3 tip = { p.x, p.y + size * 0.36f, p.z }, mid = { p.x, p.y + size * 0.17f, p.z };
        for ( const Vector3 &w : { along, toRoad } )
            near.quad( p, Vector3Add( mid, Vector3Scale( w, 0.09f ) ), tip, Vector3Subtract( mid, Vector3Scale( w, 0.09f ) ), head );
    };
    for ( int i = 0; i < ( q.m_band == 1 ? 6 : 4 ); ++i )
    {   // Heads standing out of the mass.
        const uint64_t key = corner( q, 0, 0 ) * 16 + static_cast<uint64_t>( i );
        const Vector3  p = point( q, ( i + hashFloat( 0x57Cull, key ) ) / 6.0f, from + ( 1.0f - from ) * 0.8f * hashFloat( 0x57Dull, key ),
                                  h * 0.8f );
        const Vector3  t = { p.x, p.y + h * 0.16f * hashFloat( 0x57Eull, key ), p.z };
        near.tri( Vector3{ p.x - 0.03f, p.y, p.z }, Vector3{ p.x + 0.03f, p.y, p.z }, t, scaleColor( top, 0.9f ) );
        crownOf( t, 1.0f );
    }
    if ( !front ) return;
    const int count = q.m_band == 1 ? 5 : 3;
    for ( int row = 0; row < 2; ++row )
        for ( int i = 0; i < count; ++i )
        {
            const uint64_t key = corner( q, 0, 0 ) * 32 + static_cast<uint64_t>( row * 8 + i );
            const Vector3  p = point( q, ( i + 0.3f + 0.3f * hashFloat( 0x57Full, key ) + 0.25f * row ) / count,
                                      std::min( 1.0f, ( 0.4f + 1.15f * row ) / q.m_width ) );
            const float    tall = h * ( 0.84f + 0.24f * hashFloat( 0x580ull, key ) );
            const Color    stem = broken( scaleColor( side, 1.1f ), key, 0.2f, q.m_snowy );
            auto           at = [&]( float a, float r, float y )
            { return Vector3{ p.x + along.x * a + toRoad.x * r, p.y + y, p.z + along.z * a + toRoad.z * r }; };
            near.triSmooth( at( -0.04f, 0, 0 ), at( 0.04f, 0, 0 ), at( 0, 0, tall ), Up, Up, Up, stem, stem, stem );
            for ( int l = 0; l < 4; ++l )
            {   // Leaves out of the stem to alternating sides, arching and hanging.
                const float a = hashFloat( 0x581ull, key ) * Tau + 2.39996f * static_cast<float>( l );
                const float c = std::cos( a ), s = std::sin( a ) * 0.6f, y = tall * ( 0.2f + 0.19f * static_cast<float>( l ) );
                const float reach = ( cane ? 0.75f : 0.55f ) * ( 0.8f + 0.4f * hashFloat( 0x582ull, key * 8 + l ) );
                const Color leaf = broken( lerpColor( top, side, 0.1f * static_cast<float>( l % 3 ) ), key * 8 + l, 0.22f, q.m_snowy );
                const Vector3 base = at( 0, 0, y ), mid = at( c * reach * 0.55f, s * reach * 0.55f, y + 0.26f ),
                              tip = at( c * reach, s * reach, y - ( cane ? 0.05f : 0.22f ) );
                near.triSmooth( base, at( 0, 0, y + 0.16f ), mid, Up, Up, Up, stem, stem, leaf );
                near.triSmooth( base, mid, tip, Up, Up, Up, stem, leaf, scaleColor( leaf, 1.12f ) );
            }
            crownOf( at( 0, 0, tall ), 1.0f );
            if ( maize && i % 2 == row )   // a cob with its husk
                near.tri( at( 0.02f, 0.05f, tall * 0.42f ), at( 0.16f, 0.08f, tall * 0.55f ), at( 0.02f, 0.05f, tall * 0.58f ), head );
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
 * @brief One row of hops: green columns up their wires, narrow at the foot and the tip, with the wire along their tops;
 *        none closer than 12 m to the shoulder.
 * @param[in,out] near   near
 * @param[in,out] far    far
 * @param[in]     q      the quad
 * @param[in]     look   the crop
 */
void hops( MeshBuilder &near, MeshBuilder &far, const FieldQuad &q, const CropLook &look )
{
    const float from = LandOffsets[q.m_band], to = LandOffsets[q.m_band + 1];
    const float f0 = clampf( ( 12.0f - from ) / std::max( 1.0f, to - from ), 0.0f, 1.0f );
    if ( f0 >= 1.0f ) return;
    const float    u = 0.5f, deep = ( 1.0f - f0 ) * q.m_width;
    const int      n = std::max( 1, static_cast<int>( deep / 2.4f + 0.5f ) );
    const uint64_t key = corner( q, 0, 1 );
    const Color    top = broken( look.m_top, key, 0.14f, q.m_snowy ), side = broken( look.m_side, key + 1, 0.14f, q.m_snowy );
    if ( q.m_band <= FieldBodyBands )
        for ( int i = 0; i < n; ++i )
        {
            const Vector3 p = point( q, u, f0 + ( 1.0f - f0 ) * ( static_cast<float>( i ) + 0.5f ) / n, -0.05f );
            const float   h = look.m_height * ( 0.93f + 0.1f * hashFloat( 0x409ull, key * 32 + i ) );
            hopColumn( near, p, h, q.m_band <= 2 ? 5 : 4, top, side, key * 32 + static_cast<uint64_t>( i ) );
            const Vector3 along = Vector3Scale( Vector3Normalize( Vector3Subtract( point( q, 1, 0 ), point( q, 0, 0 ) ) ), 0.42f );
            far.quad( Vector3Subtract( p, along ), Vector3Add( p, along ), Vector3Add( Vector3Add( p, along ), Vector3{ 0, h, 0 } ),
                      Vector3Add( Vector3Subtract( p, along ), Vector3{ 0, h, 0 } ), side, Ragged );
        }
    else
        for ( MeshBuilder *m : { &near, &far } )
            m->quad( point( q, u, f0 ), point( q, u, 1.0f ), point( q, u, 1.0f, look.m_height * 0.9f ),
                     point( q, u, f0, look.m_height * 0.9f ), side, Ragged );
    // The wire they hang from.
    if ( q.m_band <= 2 )
        near.quad( point( q, u, f0, look.m_height ), point( q, u, 1.0f, look.m_height ), point( q, u, 1.0f, look.m_height + 0.05f ),
                   point( q, u, f0, look.m_height + 0.05f ), { 120, 108, 96, 255 } );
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
    if ( look.m_height > 3.0f )
    {
        hops( near, far, q, look );
        return;
    }
    const bool  plucked = look.m_form == CropFormE::CUSHIONS;
    const bool  across = !plucked && rowsAcross( field );
    const float pitch = std::max( 0.8f, look.m_pitch );
    const bool  posts = look.m_post && look.m_height <= 3.0f && q.m_band <= 2;
    const float foot = posts ? look.m_height * 0.3f : 0.0f;
    const int   most = q.m_band == 1 ? 5 : q.m_band == 2 ? 4 : 3;
    const float span = across ? 5.0f : q.m_width;
    const int   n = std::clamp( static_cast<int>( span / ( plucked ? 1.6f : pitch ) ), plucked ? 2 : 1, plucked && q.m_band <= 2 ? 7 : most );
    // (Tea stands close: only narrow pickers' paths between the rows.)
    const float half = plucked ? 0.41f * span / n : 0.5f * std::min( look.m_pitch > 0.0f ? look.m_pitch * 0.55f : 0.8f, span / n * 0.7f );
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
        if ( plucked && q.m_band <= 2 )
            teaRow( near, a, b, side, look.m_height * 0.8f, q.m_band == 1 ? 2 : 1, t, s, key );
        else
            leafRow( near, a, b, side, foot, ha, hb, t, s, across ? q.m_band == field.m_band0 : q.m_segment == field.m_first,
                     across ? q.m_band == field.m_band1 : q.m_segment == field.m_last, q.m_band >= 2 );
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
    // A shade tree over the tea here and there: a slim trunk and a light flat crown.
    const uint64_t spot = corner( q, 0, 0 );
    if ( plucked && q.m_band == 2 && q.m_snowy < 0.3f && hashFloat( 0x5ADEull, spot ) < 0.06f )
    {
        const Vector3 p = point( q, 0.5f, 0.5f );
        const Color   leaf = { 92, 136, 58, 255 };
        near.tube( p, Vector3{ p.x, p.y + 4.2f, p.z }, 0.11f, 4, { 130, 112, 90, 255 } );
        const size_t first = near.vertexCount();
        near.blob( Vector3{ p.x, p.y + 4.7f, p.z }, Vector3{ 2.0f, 0.9f, 2.0f }, leaf, static_cast<unsigned>( spot % 7 ), 0.35f );
        near.smoothNormals( first, 85.0f );
        near.leaves( first );
        far.tube( p, Vector3{ p.x, p.y + 4.2f, p.z }, 0.11f, 3, { 130, 112, 90, 255 } );
        crown( far, Vector3{ p.x, p.y + 4.7f, p.z }, 2.0f, 0.9f, 0.7f, 5, leaf, scaleColor( leaf, 0.8f ), 0.0f );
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
            const size_t   first = near.vertexCount();
            crown( near, p, r, r * 0.8f, r * 0.3f, 5, broken( c, key, 0.14f, q.m_snowy ), scaleColor( c, 0.8f ), static_cast<float>( key % 7 ) );
            if ( look.m_pitch < 1.5f )
            {   // (cabbages and lettuce are round heads of leaves, not little tents)
                near.smoothNormals( first, 180.0f );
                near.leaves( first );
            }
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
        const float    scale = 0.75f + 0.45f * hashFloat( 0x7F0ull, key ), yaw = hashFloat( 0x7F1ull, key ) * Tau;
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
    case CropFormE::BLOCK:
        if ( std::strncmp( look->m_name, "sunflowers", 10 ) == 0 )
            sunflowers( near, far, field, q, *look );
        else if ( look->m_edge == CropEdgeE::STALKS )
            stalks( near, far, field, q, *look );
        else
            block( near, far, field, q, *look );
        break;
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

void teaRow( MeshBuilder &m, Vector3 a, Vector3 b, Vector3 half, float high, int cushions, Color top, Color side, uint64_t key )
{
    static const float across[6] = { -0.96f, -1.08f, -0.68f, 0.68f, 1.08f, 0.96f }, up[6] = { 0.0f, 0.7f, 1.0f, 1.0f, 0.7f, 0.0f };
    const float        wide = std::max( 0.01f, Vector3Length( half ) );
    const Vector3      out = Vector3Scale( half, 1.0f / wide ), run = Vector3Subtract( b, a );
    const int          pieces = std::max( 1, cushions * 2 );
    const size_t       first = m.vertexCount();
    // Where the swells meet the row is a little lower and narrower; its ends are the same for every run, so they join.
    auto size = [&]( int i )
    {
        if ( cushions == 0 ) return 1.0f;
        return i % 2 == 0 ? 0.86f : 1.0f + 0.12f * ( hashFloat( 0x7EAull, key * 16 + static_cast<uint64_t>( i ) ) - 0.5f );
    };
    auto p = [&]( int i, int k )
    {
        const float  s = size( i ), x = across[k] * ( 0.55f + 0.45f * s );
        const Vector3 at = Vector3Add( a, Vector3Scale( run, static_cast<float>( i ) / pieces ) );
        return Vector3{ at.x + half.x * x, at.y + half.y * x + high * s * up[k], at.z + half.z * x };
    };
    auto normal = [&]( int k )
    {
        const float lean = k <= 0 || k >= 5 ? 0.1f : k == 1 || k == 4 ? 0.55f : 2.5f;
        return Vector3Normalize( Vector3{ out.x * ( k < 3 ? -1.0f : 1.0f ), lean, out.z * ( k < 3 ? -1.0f : 1.0f ) } );
    };
    for ( int i = 0; i < pieces; ++i )
        for ( int k = 0; k < 5; ++k )
        {
            const Color low = k == 0 || k == 4 ? side : top, high2 = k == 1 || k == 2 || k == 3 ? top : side;
            const Color c0 = k == 0 ? side : k == 4 ? lerpColor( side, top, 0.5f ) : lerpColor( low, top, 0.5f );
            const Color c1 = k == 4 ? side : k == 0 ? lerpColor( side, top, 0.5f ) : high2;
            m.triSmooth( p( i, k ), p( i + 1, k ), p( i + 1, k + 1 ), normal( k ), normal( k ), normal( k + 1 ), c0, c0, c1 );
            m.triSmooth( p( i, k ), p( i + 1, k + 1 ), p( i, k + 1 ), normal( k ), normal( k + 1 ), normal( k + 1 ), c0, c1, c1 );
        }
    m.leaves( first );
}

bool fieldTerraced( const Field &field, const FieldQuad &q )
{
    // (Tea is not stepped: its carpet follows the slope.)
    if ( field.m_crop && cropLooks()[static_cast<size_t>( field.m_crop->m_look )].m_form == CropFormE::CUSHIONS ) return false;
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
        const bool  wall = field.m_edge == FieldEdgeE::WALL;
        // Light earth or stone with a little of the crop in it: a face in the shade must not read as black.
        const Color riser = scaleColor( lerpColor( wall ? Stone : Earth, top, 0.25f ), 1.25f );
        const bool  rising = riseNear + riseFar > 0.0f;
        const int   v = rising ? 0 : 1;   // the step's low side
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
                step.m_p[e][0] = { a.x, lerpf( level, a.y, StepSoft ), a.z };
                step.m_p[e][1] = { b.x, lerpf( level, b.y, StepSoft ), b.z };
                // The riser leans back: its top set into the step, so that it takes the light of the sky.
                const float low = step.m_p[e][v].y;
                step.m_p[e][v] = Vector3Lerp( step.m_p[e][v], step.m_p[e][1 - v], 0.22f );
                step.m_p[e][v].y = low;
            }
            step.m_width = q.m_width / n;
            const float    at = rising ? f0 : f1;
            const Vector3  l0 = Vector3Lerp( q.m_p[0][0], q.m_p[0][1], at ), l1 = Vector3Lerp( q.m_p[1][0], q.m_p[1][1], at );
            const uint64_t key = corner( q, 0, 0 ) * 8 + static_cast<uint64_t>( i );
            ground.quad( l0, l1, step.m_p[1][v], step.m_p[0][v], broken( riser, key, 0.14f, q.m_snowy * 0.6f ) );
            // Grass (on a stone wall a coping) along the riser's top.
            const float lip = rising ? 0.2f : 0.8f;
            ground.quad( step.m_p[0][v], step.m_p[1][v], Vector3Add( Vector3Lerp( step.m_p[1][0], step.m_p[1][1], lip ), { 0, 0.08f, 0 } ),
                         Vector3Add( Vector3Lerp( step.m_p[0][0], step.m_p[0][1], lip ), { 0, 0.08f, 0 } ),
                         broken( wall ? scaleColor( Stone, 1.3f ) : Color{ 116, 166, 64, 255 }, key + 1, 0.12f, q.m_snowy ) );
            // Where the field ends along the road the step's side is closed down to the land.
            for ( int e = 0; e < 2; ++e )
                if ( q.m_segment == ( e == 0 ? field.m_first : field.m_last ) )
                    ground.quad( Vector3Lerp( q.m_p[e][0], q.m_p[e][1], f0 ), Vector3Lerp( q.m_p[e][0], q.m_p[e][1], f1 ), step.m_p[e][1],
                                 step.m_p[e][0], broken( riser, key + 2 + e, 0.14f, q.m_snowy * 0.6f ) );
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
    // Where one field ends the next begins: a line of rough grass, stone or hedge along its front and its first end.
    if ( q.m_band > FieldFarRows ) return;
    const Color line = broken( field.m_edge == FieldEdgeE::HEDGE ? Color{ 62, 104, 46, 255 }
                               : field.m_edge == FieldEdgeE::WALL ? Stone : scaleColor( base, 0.7f ),
                               corner( q, 0, 0 ), 0.12f, q.m_snowy );
    if ( q.m_band == field.m_band0 ) strip( ground, q, 0.0f, std::min( 0.3f, 1.3f / q.m_width ), 0.05f, 0.05f, line );
    if ( q.m_segment == field.m_first )
        ground.quad( point( q, 0.0f, 0.0f, 0.06f ), point( q, 0.0f, 1.0f, 0.06f ), point( q, 0.22f, 1.0f, 0.06f ),
                     point( q, 0.22f, 0.0f, 0.06f ), line );
}

float fieldTerraceLift( const Field &field, const FieldQuad &q, float u, float f )
{
    if ( !fieldTerraced( field, q ) || q.m_band > FieldStepBands ) return 0.0f;
    const int   n = stepsOf( q );
    const int   i = std::clamp( static_cast<int>( f * static_cast<float>( n ) ), 0, n - 1 );
    const float part = clampf( f * static_cast<float>( n ) - static_cast<float>( i ), 0.0f, 1.0f );
    float       y[2];
    for ( int e = 0; e < 2; ++e )
    {
        const float a = lerpf( q.m_p[e][0].y, q.m_p[e][1].y, static_cast<float>( i ) / n ),
                    b = lerpf( q.m_p[e][0].y, q.m_p[e][1].y, static_cast<float>( i + 1 ) / n ), level = std::max( a, b ) + 0.05f;
        y[e] = lerpf( lerpf( level, a, StepSoft ), lerpf( level, b, StepSoft ), part );
    }
    return std::max( 0.0f, lerpf( y[0], y[1], u ) - point( q, u, f ).y );
}

void fieldCropAppend( MeshBuilder &near, MeshBuilder &far, const Field &field, const FieldQuad &q )
{
    const CropLook *look = lookOf( field );
    const bool      tall = look && look->m_form == CropFormE::ROWS && look->m_height > 3.0f;
    if ( q.m_band > ( field.m_behindLine ? FieldBehindLine : tall ? FieldEdgeBands : FieldBodyBands ) ) return;
    body( near, far, field, q );
}

void fieldEdgeAppend( MeshBuilder &near, MeshBuilder &far, const Field &field, const FieldQuad &q )
{
    if ( q.m_band > ( field.m_behindLine ? FieldBehindLine : FieldEdgeBands ) || field.m_edge == FieldEdgeE::NONE ) return;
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
            // One long body: its height comes from the spot, so that neighbours join without a step.
            const bool wall = field.m_edge == FieldEdgeE::WALL;
            const bool wild = field.m_wildHedge;
            const int  n = std::clamp( static_cast<int>( length / ( wall ? 1.1f : 2.0f ) ), 1, wall ? 8 : 6 );
            auto       high = [&]( Vector3 p )
            {
                const uint64_t spot = static_cast<uint64_t>( static_cast<int64_t>( std::lround( p.x * 2.0f ) ) * 7919 +
                                                             static_cast<int64_t>( std::lround( p.z * 2.0f ) ) );
                return ( wall ? 0.5f : wild ? 0.85f : 1.1f ) + ( wall ? 0.28f : wild ? 0.8f : 0.15f ) * hashFloat( 0xED1ull, spot );
            };
            for ( int i = 0; i < n; ++i )
            {
                const Vector3 p0 = at( static_cast<float>( i ) / n, 0, 0 ), p1 = at( static_cast<float>( i + 1 ) / n, 0, 0 );
                const Color   c = broken( wall ? Stone : Color{ 58, 100, 44, 255 }, key * 16 + i, wall ? 0.34f : 0.18f, q.m_snowy * 0.7f );
                const float   h0 = high( p0 ), h1 = high( p1 );
                if ( wall )
                    row( near, p0, p1, Vector3Scale( side, 0.18f ), 0.0f, h0, h1, scaleColor( c, 1.12f ), c );
                else
                {
                    leafRow( near, p0, p1, Vector3Scale( side, wild ? 0.7f : 0.55f ), 0.0f, h0, h1, scaleColor( c, 1.2f ), c, i == 0, i == n - 1 );
                    if ( wild && q.m_band <= 2 )
                        for ( int k = 0; k < 4; ++k )
                        {
                            const uint64_t dot = key * 64 + static_cast<uint64_t>( i * 8 + k );
                            const float    t = hashFloat( 0xED6ull, dot ), out = ( hashFloat( 0xED7ull, dot ) - 0.5f ) * 1.3f;
                            const float    y = lerpf( h0, h1, t ) * ( 1.02f - std::abs( out ) * 0.35f );
                            const Vector3  d = Vector3Add( Vector3Lerp( p0, p1, t ), Vector3Add( Vector3Scale( side, out * 0.6f ), { 0, y, 0 } ) );
                            const Color    bloom = field.m_month < 3 || field.m_month > 7 ? Color{ 170, 40, 60, 255 }
                                                   : ( dot % 3 == 0 )                    ? Color{ 236, 140, 170, 255 }
                                                                                         : Color{ 244, 244, 232, 255 };
                            near.tri( Vector3{ d.x - 0.09f, d.y, d.z }, Vector3{ d.x, d.y + 0.11f, d.z + 0.05f }, Vector3{ d.x + 0.09f, d.y, d.z }, bloom );
                        }
                }
                if ( q.m_band <= 3 )
                    far.quad( p0, p1, Vector3{ p1.x, p1.y + h1, p1.z }, Vector3{ p0.x, p0.y + h0, p0.z }, c );
                // A tree grown up in a hedge here and there.
                if ( !wall && hashFloat( 0xED5ull, key * 16 + i ) < 0.05f && q.m_band >= 2 )
                {
                    const Color leaf = broken( { 70, 112, 48, 255 }, key, 0.2f, q.m_snowy * 0.6f );
                    near.tube( p0, Vector3{ p0.x, p0.y + 2.6f, p0.z }, 0.16f, 4, { 92, 72, 54, 255 } );
                    const size_t first = near.vertexCount();
                    near.blob( Vector3{ p0.x, p0.y + 3.6f, p0.z }, Vector3{ 1.7f, 1.6f, 1.7f }, leaf, static_cast<unsigned>( i ), 0.3f );
                    near.smoothNormals( first, 85.0f );
                    near.leaves( first );
                    crown( far, Vector3{ p0.x, p0.y + 3.6f, p0.z }, 1.7f, 1.6f, 1.4f, 5, leaf, scaleColor( leaf, 0.8f ), 0.3f );
                }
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
                const size_t first = near.vertexCount();
                near.blob( Vector3{ p.x, p.y + h * 0.66f, p.z }, Vector3{ h * 0.24f, h * 0.34f, h * 0.24f }, c, static_cast<unsigned>( k % 5 ), 0.22f );
                near.smoothNormals( first, 85.0f );
                near.leaves( first );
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
