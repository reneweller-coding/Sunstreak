/**
 * @file Rocks.cpp
 * @brief The rocks, cliffs and dunes of the shape language (Rocks.h).
 *
 * @author Rene Weller
 */
#include "Rocks.h"

#include "MathUtil.h"
#include "Noise.h"
#include "Rng.h"

#include <raymath.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace sunstreak
{

namespace
{

/** @brief One point of a ring or of a cliff's column, with the place along it by which neighbours are joined. */
struct Point
{
    Vector3 m_p;    ///< where it is
    float   m_at;   ///< how far round or how high up, rising along the line
};

using Line = std::vector<Point>;   ///< a ring, or a cliff's column: its points in order

/**
 * @brief A colour made lighter or darker; a key colour keeps its marker channel at 1.
 * @param[in] col  the colour
 * @param[in] f    the factor
 * @return the shade
 */
Color shade( Color col, float f )
{
    Color c = scaleColor( col, f );
    if ( col.r == 1 || col.g == 1 || col.b == 1 )
    {
        c.r = col.r == 1 ? 1 : std::max<unsigned char>( 2, c.r );
        c.g = col.g == 1 ? 1 : std::max<unsigned char>( 2, c.g );
        c.b = col.b == 1 ? 1 : std::max<unsigned char>( 2, c.b );
    }
    return c;
}

/**
 * @brief The dice of a shape: a number of its own for every thing asked.
 * @param[in] spec  the shape
 * @param[in] what  which number
 * @return 0..1
 */
float dice( const RockSpec &spec, uint64_t what )
{
    return hashFloat( spec.m_seed, what );
}

/** @brief Puts the faces of one rock into the mesh, each with its colour. */
class Faces
{
public:
    /**
     * @brief Ready for one shape.
     * @param[in] m     where the triangles go
     * @param[in] spec  the line
     */
    Faces( MeshBuilder &m, const RockSpec &spec ) : m_mesh( m ), m_spec( spec ) {}

    /**
     * @brief How its faces differ in shade.
     * @param[in] grain   each face by chance, so much either way
     * @param[in] stains  streaks down the steep faces, so much either way
     * @param[in] wall    for a wall: how far apart its streaks are along z (m); 0: they go round a rock
     */
    void shades( float grain, float stains, float wall )
    {
        m_grain = grain;
        m_stains = stains;
        m_wall = wall;
    }

    /**
     * @brief One face, wound so that its normal points away from a point inside.
     * @param[in] a       corner, from the foot's middle
     * @param[in] b       corner
     * @param[in] c       corner
     * @param[in] inside  a point on the far side of the face
     * @param[in] col     its colour
     */
    void face( Vector3 a, Vector3 b, Vector3 c, Vector3 inside, Color col )
    {
        const Vector3 n = Vector3CrossProduct( Vector3Subtract( b, a ), Vector3Subtract( c, a ) );
        const float   len = Vector3Length( n );
        if ( len < 1e-4f ) return;
        const Vector3 mid = Vector3Scale( Vector3Add( a, Vector3Add( b, c ) ), 1.0f / 3.0f );
        const bool    in = Vector3DotProduct( n, Vector3Subtract( mid, inside ) ) < 0.0f;
        if ( in ) std::swap( b, c );
        const float up = ( in ? -n.y : n.y ) / len;
        if ( m_spec.m_top.a > 0 && up > 0.707f && mid.y > m_spec.m_size.y * 2.0f / 3.0f ) col = m_spec.m_top;
        col = shade( col, 1.0f - m_grain + 2.0f * m_grain * dice( m_spec, 9000 + static_cast<uint64_t>( m_count++ ) ) );
        if ( m_stains > 0.0f && up < 0.6f )
        {   // Dark and pale stains run down a steep face: they depend on where it is round the rock, not on how high.
            const float r = std::max( 0.01f, std::sqrt( mid.x * mid.x + mid.z * mid.z ) );
            const float u = m_wall > 0.0f ? mid.z / m_wall : mid.x / r * 5.0f;
            const float v = m_wall > 0.0f ? 4.4f : mid.z / r * 5.0f;
            col = shade( col, 1.0f + m_stains * valueNoise( u, v, m_spec.m_seed + 8 ) );
        }
        m_mesh.tri( Vector3Add( a, m_spec.m_at ), Vector3Add( b, m_spec.m_at ), Vector3Add( c, m_spec.m_at ), col,
                    m_spec.m_mat );
    }

    /**
     * @brief Joins two lines whose points rise in m_at, with whatever counts they have: the one that is behind advances.
     * @param[in] a       one line
     * @param[in] b       the other
     * @param[in] inside  a point on the far side of the strip
     * @param[in] col     the strip's colour
     */
    void strip( const Line &a, const Line &b, Vector3 inside, Color col )
    {
        size_t i = 0, j = 0;
        while ( i + 1 < a.size() || j + 1 < b.size() )
        {
            const bool first = j + 1 >= b.size() || ( i + 1 < a.size() && a[i + 1].m_at <= b[j + 1].m_at );
            if ( first )
            {
                face( a[i].m_p, a[i + 1].m_p, b[j].m_p, inside, col );
                ++i;
            }
            else
            {
                face( a[i].m_p, b[j + 1].m_p, b[j].m_p, inside, col );
                ++j;
            }
        }
    }

private:
    MeshBuilder    &m_mesh;   ///< where the triangles go
    const RockSpec &m_spec;   ///< the line
    int             m_count = 0;   ///< faces so far (each gets a shade of its own)
    float           m_grain = 0.05f;   ///< how much the faces differ by chance
    float           m_stains = 0.0f;   ///< how strong the streaks down the face are
    float           m_wall = 0.0f;     ///< a wall's streak spacing; 0: round a rock
};

/** @brief A horizontal cut through a rock: how high, and which layer it belongs to. */
struct Level
{
    float m_t;             ///< 0 foot .. 1 top
    int   m_layer;         ///< the stratum it belongs to
    int   m_border = -1;   ///< the border between two layers it cuts (the lower layer's number); -1: none
    float m_room = 0.0f;   ///< for a border: the thinner of its two layers (share of the height)
    float m_thick = 0.0f;  ///< its layer's thickness (share of the height); 0: no layers
};

/**
 * @brief The heights a layered or a plain wall is cut at. Layers are of uneven thickness; a border has two cuts close
 *        together, the step between them.
 * @param[in] spec   the line
 * @param[in] plain  how many cuts a wall without layers has
 * @param[in] least  how many cuts it has at least
 * @return the cuts from the foot up
 */
std::vector<Level> levels( const RockSpec &spec, int plain, int least )
{
    std::vector<Level> cuts;
    const int          layers = std::clamp( spec.m_strata, 0, 8 );
    if ( layers < 2 )
    {
        for ( int i = 0; i < plain; ++i )
            cuts.push_back( { static_cast<float>( i ) / static_cast<float>( plain - 1 ), 0 } );
        return cuts;
    }
    std::vector<float> thick;
    float              sum = 0.0f;
    for ( int k = 0; k < layers; ++k )
    {
        thick.push_back( 0.45f + 1.3f * dice( spec, 100 + static_cast<uint64_t>( k ) ) );
        sum += thick.back();
    }
    const int inner = std::max( 0, ( least - 2 * layers + layers - 1 ) / layers );   // cuts within a layer
    float     t = 0.0f;
    for ( int k = 0; k < layers; ++k )
    {
        const float high = thick[static_cast<size_t>( k )] / sum;
        const float below = k ? std::min( high, thick[static_cast<size_t>( k - 1 )] / sum ) : 0.0f;
        cuts.push_back( { k == 0 ? 0.0f : t + 0.012f, k, k - 1, below, high } );
        for ( int i = 1; i <= inner; ++i )
            cuts.push_back( { t + high * static_cast<float>( i ) / static_cast<float>( inner + 1 ), k, -1, 0.0f, high } );
        t += high;
        if ( k + 1 == layers )
            cuts.push_back( { 1.0f, k, -1, 0.0f, high } );
        else
            cuts.push_back( { t - 0.012f, k, k, std::min( high, thick[static_cast<size_t>( k + 1 )] / sum ), high } );
    }
    return cuts;
}

/**
 * @brief How far the borders between thick layers wander up and down at one place round a rock or along a wall, so
 *        that they do not look like stacked plates: up to a third of the thinner layer beside each.
 * @param[in] spec  the line
 * @param[in] cuts  the cuts
 * @param[in] u     where, for the noise
 * @param[in] v     where, for the noise
 * @return for every cut how far it moves (share of the height); foot and top stay
 */
std::vector<float> wander( const RockSpec &spec, const std::vector<Level> &cuts, float u, float v )
{
    std::vector<float> move( cuts.size(), 0.0f );
    for ( size_t i = 1; i + 1 < cuts.size(); ++i )
    {
        const Level &cut = cuts[i];
        if ( cut.m_border < 0 ) continue;
        const float thick = clampf( ( cut.m_room * spec.m_size.y - 1.5f ) / 2.5f, 0.0f, 1.0f );   // thin beds stay level
        const float n = clampf( 1.7f * valueNoise( u, v, spec.m_seed + 20 + static_cast<uint64_t>( cut.m_border ) ),
                                -1.0f, 1.0f );
        move[i] = n * thick * cut.m_room / 3.0f;
    }
    // The cuts within a layer go with its borders.
    for ( size_t i = 1, from = 0; i < cuts.size(); ++i )
    {
        if ( cuts[i].m_border < 0 && i + 1 < cuts.size() ) continue;
        for ( size_t k = from + 1; k < i; ++k )
            if ( cuts[k].m_border < 0 )
                move[k] = lerpf( move[from], move[i], ( cuts[k].m_t - cuts[from].m_t ) / ( cuts[i].m_t - cuts[from].m_t ) );
        from = i;
    }
    return move;
}

/**
 * @brief How much of its step a layer keeps: a thick one steps less, or it looks like a plate.
 * @param[in] spec  the line
 * @param[in] cut   one of its cuts
 * @return 0..1
 */
float stepShare( const RockSpec &spec, const Level &cut )
{
    return std::min( 1.0f, 4.0f / std::max( 0.01f, cut.m_thick * spec.m_size.y ) );
}

/**
 * @brief How far a layer's face steps back from the wall (0..1 of the deepest step): never the same step twice in a row.
 * @param[in] spec   the line
 * @param[in] layer  which
 * @return the step
 */
float stepOf( const RockSpec &spec, int layer )
{
    if ( spec.m_strata < 2 ) return 0.0f;
    const float own = 0.45f * dice( spec, 200 + static_cast<uint64_t>( layer ) );
    return layer % 2 ? 0.55f + own : own;
}

/**
 * @brief The colour of a layer: the line's and c2 in turns.
 * @param[in] spec   the line
 * @param[in] layer  which
 * @return the colour
 */
Color colourOf( const RockSpec &spec, int layer )
{
    const Color c = layer % 2 ? spec.m_second : spec.m_col;
    return spec.m_strata < 2 ? c : shade( c, 0.93f + 0.14f * dice( spec, 300 + static_cast<uint64_t>( layer ) ) );
}

/**
 * @brief The share of its half width a rock has at a height, by its form.
 * @param[in] table  -1 a mountain's peak, 0 dome, 0.5 steep with a round top, 1 table mountain with a scree foot
 * @param[in] t      0 foot .. 1 top
 * @return 0..1
 */
float profile( float table, float t )
{
    const float dome = std::sqrt( std::max( 0.0f, 1.0f - 0.93f * std::pow( t, 2.3f ) ) );
    const float over = std::max( 0.0f, ( t - 0.62f ) / 0.38f );
    const float steep = ( 1.0f - 0.16f * t ) * std::sqrt( 1.0f - 0.72f * over * over );
    const float flat = t < 0.26f ? 1.0f - 0.23f * std::pow( t / 0.26f, 0.7f ) : 0.77f - 0.07f * ( t - 0.26f );
    if ( table < 0.0f )
    {   // Flanks that steepen towards a small summit.
        const float peak = 0.05f + 0.95f * std::pow( 1.0f - t, 1.25f );
        return lerpf( dome, peak, std::min( 1.0f, -table ) );
    }
    const float u = std::min( table, 1.0f ) * 2.0f;
    return u < 1.0f ? lerpf( dome, steep, u ) : lerpf( steep, flat, u - 1.0f );
}

}   // namespace

void buildRock( MeshBuilder &m, const RockSpec &spec )
{
    const float hw = spec.m_size.x * 0.5f, hd = spec.m_size.z * 0.5f, high = spec.m_size.y;
    const float amp = clampf( spec.m_rough * 0.18f, 0.0f, 0.4f );
    const float table = clampf( spec.m_table, -1.0f, 1.0f );

    const std::vector<Level> cuts = levels( spec, 10, 8 );
    // Corners: more round a large rock, fewer where it narrows towards the top (no meridians run up a dome).
    const float large = std::max( spec.m_size.x, spec.m_size.z );
    int         round = std::clamp( 14 + static_cast<int>( ( large - 6.0f ) / 3.0f ), 14, 24 );
    std::vector<int> count( cuts.size() );
    for ( ;; --round )
    {
        int faces = 0;
        for ( size_t i = 0; i < cuts.size(); ++i )
        {
            const float narrow = profile( table, cuts[i].m_t ) / profile( table, 0.0f );
            count[i] = std::max( 7, static_cast<int>( std::lround( round * ( 0.35f + 0.65f * narrow ) ) ) );
            if ( i ) faces += count[i] + count[i - 1];
        }
        faces += count.back();
        if ( faces <= 500 || round <= 9 ) break;
    }

    const float dip = dice( spec, 1 ) * Tau;   // the way the layers tilt
    const float power = lerpf( 2.15f, 3.4f, std::max( 0.0f, table ) );
    const float stretch = clampf( large / std::max( 6.0f, high ), 1.0f, 2.2f );   // a long rock has more ribs
    std::vector<Line>  rings;
    std::vector<float> heights;
    for ( size_t i = 0; i < cuts.size(); ++i )
    {
        const Level &cut = cuts[i];
        const float  t = cut.m_t;
        const int    n = count[i];
        const float  turn = dice( spec, 400 + i ) * 0.8f;
        Line         ring;
        for ( int k = 0; k <= n; ++k )
        {
            const int   c = k % n;
            const float jitter = dice( spec, 1000 + i * 64 + static_cast<size_t>( c ) ) - 0.5f;
            const float along = ( static_cast<float>( c ) + turn + 0.45f * jitter ) / static_cast<float>( n );
            const float a = along * Tau;
            const float cs = std::cos( a ), sn = std::sin( a );
            // The rounded rectangle of the foot.
            const float x = std::copysign( std::pow( std::abs( cs ), 2.0f / power ), cs );
            const float z = std::copysign( std::pow( std::abs( sn ), 2.0f / power ), sn );
            // Two octaves of noise round the foot, slowly shifted with the height: ribs that run down the face.
            const float wide = valueNoise( cs * 1.8f * stretch + 1.1f * t, sn * 1.8f * stretch + 0.45f * t, spec.m_seed );
            const float fine = valueNoise( cs * 4.3f * stretch - 0.9f * t, sn * 4.3f * stretch + 1.4f * t,
                                           spec.m_seed + 1 );
            const float rib = clampf( 0.75f * wide + 0.45f * fine, -1.0f, 1.0f );
            const float gully = std::max( 0.0f, 1.0f - std::abs( fine - 0.15f ) * 4.0f ) * ( 1.0f - 0.6f * t );
            float       reach = profile( table, t ) * ( 1.0f - amp * ( 1.0f - rib ) - 0.55f * amp * gully );
            // A tall pinnacle swells and pinches on its way up.
            const float tall = clampf( high / large - 0.9f, 0.0f, 1.0f );
            reach *= 1.0f - 0.2f * tall * std::max( 0.0f, valueNoise( t * 5.0f, cs * 0.8f + 2.0f * sn, spec.m_seed + 7 ) );
            if ( spec.m_strata >= 2 )
            {   // The steps come and go along the wall.
                const float fade = valueNoise( cs * 2.2f + 3.1f * cut.m_layer, sn * 2.2f, spec.m_seed + 2 );
                reach *= 1.0f - 0.075f * stepOf( spec, cut.m_layer ) * stepShare( spec, cut ) *
                                    clampf( 1.0f + 1.2f * fade, 0.1f, 1.6f );
            }
            // The borders of the layers wave and tilt; foot and top stay where they are.
            const float free = std::sin( t * PI );
            const float wave = valueNoise( cs * 1.4f, sn * 1.4f, spec.m_seed + 3 ) * 0.05f + std::cos( a - dip ) * 0.025f;
            float       y = high * clampf( t + wave * free + wander( spec, cuts, cs * 1.7f, sn * 1.7f )[i], 0.0f, 1.0f );
            if ( i == 0 ) y = -RockSink;
            if ( i + 1 == cuts.size() && table < 0.75f )
                y = high * ( 0.9f + 0.07f * dice( spec, 1000 + i * 64 + static_cast<size_t>( c ) + 7 ) );
            ring.push_back( { { x * hw * reach, y, z * hd * reach },
                              k == n ? ( static_cast<float>( n ) + turn ) / static_cast<float>( n ) : along } );
        }
        rings.push_back( std::move( ring ) );
    }

    Faces faces( m, spec );
    faces.shades( 0.05f, 0.16f, 0.0f );
    for ( size_t i = 1; i < rings.size(); ++i )
        faces.strip( rings[i - 1], rings[i], { 0, high * ( cuts[i - 1].m_t + cuts[i].m_t ) * 0.4f, 0 },
                     colourOf( spec, cuts[i].m_layer ) );
    // The top: a fan to a point beside the middle.
    const Line   &last = rings.back();
    const Vector3 apex = { hw * 0.16f * ( dice( spec, 2 ) - 0.5f ), high * ( table < 0.75f ? 1.0f : 0.985f ),
                           hd * 0.16f * ( dice( spec, 3 ) - 0.5f ) };
    for ( size_t k = 0; k + 1 < last.size(); ++k )
        faces.face( last[k].m_p, last[k + 1].m_p, apex, { 0, 0, 0 }, colourOf( spec, cuts.back().m_layer ) );
}

void buildCliff( MeshBuilder &m, const RockSpec &spec )
{
    const float hw = spec.m_size.x * 0.5f, hd = spec.m_size.z * 0.5f, high = spec.m_size.y;
    const float rough = clampf( spec.m_rough, 0.0f, 2.0f );
    const float relief = std::min( spec.m_size.x * 0.34f, std::max( 0.6f, high * 0.16f ) ) * rough;
    const float spacing = std::max( 2.5f, std::min( high * 0.42f, spec.m_size.z / 5.0f ) );

    const float wide = spec.m_notchWide, at = spec.m_notchAt;
    const bool  niche = wide > 0.0f, slot = niche && spec.m_notchHigh > high * 0.8f;
    const float za = at - wide * 0.5f, zb = at + wide * 0.5f;
    const float roof = clampf( spec.m_notchHigh, 0.0f, high * 0.8f );

    std::vector<Level> cuts = levels( spec, 8, 7 );
    int cols = std::clamp( static_cast<int>( spec.m_size.z / spacing * 3.0f ), 14, 26 );
    // A column is two faces a cut; top, back and ends come to about five a column.
    const int extra = 8 + ( niche ? 3 : 0 );   // the columns at the steps of the ends and the niche's sides
    cols = std::clamp( std::min( cols, 590 / ( 2 * static_cast<int>( cuts.size() ) + 3 ) - extra ), 7, 26 );

    // Where the columns stand: unevenly, with a pair at every step of the ends and at the niche's sides.
    const float        endA = 0.70f + 0.06f * dice( spec, 4 ), endB = 0.70f + 0.06f * dice( spec, 5 );
    std::vector<float> zs;
    for ( int i = 0; i <= cols; ++i )
    {
        float u = static_cast<float>( i ) / static_cast<float>( cols );
        if ( i > 0 && i < cols ) u += ( dice( spec, 500 + static_cast<uint64_t>( i ) ) - 0.5f ) * 0.55f / cols;
        zs.push_back( ( u * 2.0f - 1.0f ) * hd );
    }
    for ( float u : { -0.86f, -endA, endB, 0.86f } )
    {
        zs.push_back( u * hd - 0.004f * hd );
        zs.push_back( u * hd + 0.004f * hd );
    }
    if ( niche )
    {
        std::erase_if( zs, [&]( float z ) { return z > za - 0.3f && z < zb + 0.3f; } );
        for ( float z : { za, lerpf( za, zb, 0.33f ), lerpf( za, zb, 0.67f ), zb } ) zs.push_back( z );
    }
    std::sort( zs.begin(), zs.end() );
    // At the niche's sides two columns stand in one place: the wall's and the niche's.
    std::vector<std::pair<float, bool>> stands;   // along the wall, and whether it is the niche's
    for ( float z : zs )
    {
        const bool left = niche && z == za, right = niche && z == zb;
        const bool inside = niche && z > za && z < zb;
        if ( left ) stands.push_back( { z, false } );
        stands.push_back( { z, inside || left || right } );
        if ( right ) stands.push_back( { z, false } );
    }

    // The upper edge: uneven, and the ends falling in steps.
    auto edge = [&]( float z )
    {
        const float u = z / hd;
        const float n = valueNoise( z / spacing * 0.7f, 0.37f, spec.m_seed + 4 );
        float       h = high * ( 1.0f - 0.15f * clampf( 0.5f + 0.9f * n, 0.0f, 1.0f ) );
        const float end = std::abs( u ), from = u < 0.0f ? endA : endB;
        if ( end > 0.86f )
            h *= 0.36f - 1.2f * std::max( 0.0f, end - 0.9f );
        else if ( end > from )
            h *= 0.68f - 0.5f * ( end - from );
        return h;
    };
    // The face: ribs, gullies, a slight batter, the layers' steps, the ends falling back.
    auto face = [&]( float z, float t, int layer, float kept )
    {
        const float u = std::abs( z / hd );
        const float a = z / spacing, b = t * high / spacing;
        const float wall = valueNoise( a * 0.9f + b * 0.22f, b * 0.18f, spec.m_seed );
        const float fine = valueNoise( a * 2.4f - b * 0.35f, b * 0.55f, spec.m_seed + 1 );
        const float rib = clampf( 0.75f * wall + 0.4f * fine, -1.0f, 1.0f );
        const float gully = std::max( 0.0f, 1.0f - std::abs( fine - 0.1f ) * 3.5f );
        float       x = hw - relief * ( 0.5f - 0.5f * rib + 0.55f * gully ) - std::min( spec.m_size.x, high ) * 0.10f * t;
        if ( spec.m_strata >= 2 )
        {
            const float fade = valueNoise( a * 1.3f, 5.3f * layer, spec.m_seed + 2 );
            x -= std::min( spec.m_size.x * 0.1f, high * 0.035f ) * stepOf( spec, layer ) * kept *
                 clampf( 1.0f + 1.2f * fade, 0.1f, 1.6f );
        }
        x -= spec.m_size.x * 0.5f * std::max( 0.0f, u - 0.66f ) / 0.34f;
        return std::max( x, -hw * 0.45f );
    };
    // How high a cut runs at z: the borders wave and dip.
    const float dip = ( dice( spec, 6 ) - 0.5f ) * 0.07f;
    auto        heightOf = [&]( size_t i, float z )
    {
        const float t = cuts[i].m_t;
        if ( i == 0 ) return -RockSink;
        const float wave = valueNoise( z / spacing * 0.55f, 2.7f, spec.m_seed + 3 ) * 0.055f + dip * z / hd;
        return high * ( t + wave * std::sin( t * PI ) + wander( spec, cuts, z / spacing * 0.6f, 6.6f )[i] );
    };

    // The niche's back: well behind the face in front of it.
    float back = hw;
    if ( niche )
    {
        for ( int i = 0; i <= 4; ++i )
            back = std::min( back, face( lerpf( za, zb, i * 0.25f ), 0.2f, 0, 1.0f ) );
        back = std::max( back - std::min( 0.75f * wide, spec.m_size.x * 0.5f ), -hw * 0.7f );
    }

    struct Column
    {
        float m_z;        ///< along the wall
        float m_crown;    ///< its top edge
        bool  m_inside;   ///< it belongs to the niche
        Line  m_line;     ///< its face from the foot up, joined by height
    };
    std::vector<Column> columns;
    for ( const auto &[z, inside] : stands )
    {
        Column col{ z, edge( z ), inside, {} };
        if ( inside && slot ) col.m_crown = std::min( col.m_crown, high * 0.9f );
        const float  from = inside && !slot ? roof : -RockSink;
        const size_t n = cuts.size();
        bool         roofed = !niche || slot;
        float        kept = 1.0f;   // how much of its step the layer keeps
        auto         push = [&]( float y, int layer )
        {
            const float x = inside && slot ? back + relief * 0.25f * valueNoise( z, y / spacing, spec.m_seed + 5 )
                                           : face( z, clampf( y / high, 0.0f, 1.0f ), layer, kept );
            col.m_line.push_back( { { x, y, z }, y } );
        };
        int layer = 0;
        for ( size_t i = 0; i < n; ++i )
        {
            const float y = std::max( heightOf( i, z ), i ? heightOf( i - 1, z ) + 0.01f : -RockSink );
            if ( y >= col.m_crown - 0.02f * high ) break;
            kept = stepShare( spec, cuts[i] );
            if ( !roofed && y >= roof )
            {
                push( roof, cuts[i].m_layer );
                roofed = true;
            }
            layer = cuts[i].m_layer;
            if ( y >= from && !( niche && !slot && std::abs( y - roof ) < 0.01f ) ) push( y, layer );
        }
        if ( !roofed ) push( std::min( roof, col.m_crown - 0.1f ), layer );
        push( col.m_crown, layer );
        columns.push_back( std::move( col ) );
    }

    Faces faces( m, spec );
    // The colour of a face goes by its height, so that the layers run on through columns of any number of points.
    auto layerAt = [&]( float y, float z )
    {
        int layer = 0;
        for ( size_t i = 1; i < cuts.size(); ++i )
            if ( y > heightOf( i, z ) ) layer = cuts[i].m_layer;
        return layer;
    };
    faces.shades( 0.045f, 0.16f, spacing * 0.4f );
    const Color dark = shade( spec.m_col, 0.62f ), side = shade( spec.m_col, 0.76f );
    for ( size_t c = 1; c < columns.size(); ++c )
    {
        const bool edgeOfNiche = columns[c - 1].m_inside != columns[c].m_inside;
        Line       a = columns[c - 1].m_line, b = columns[c].m_line;
        if ( edgeOfNiche && !slot )
            for ( Line *line : { &a, &b } )   // below the niche's roof there is nothing to join: its side follows
                std::erase_if( *line, [&]( const Point &p ) { return p.m_p.y < roof - 0.001f; } );
        const float rock = columns[c].m_inside ? -50.0f : 50.0f;   // a slot's side: the rock lies beyond its edge
        size_t      i = 0, j = 0;
        while ( i + 1 < a.size() || j + 1 < b.size() )
        {
            const bool first = j + 1 >= b.size() || ( i + 1 < a.size() && a[i + 1].m_at <= b[j + 1].m_at );
            const Vector3 p = a[i].m_p, q = first ? a[i + 1].m_p : b[j + 1].m_p, r = b[j].m_p;
            const float   y = ( p.y + q.y + r.y ) / 3.0f, z = ( p.z + q.z + r.z ) / 3.0f;
            if ( edgeOfNiche && slot )
                faces.face( p, q, r, { p.x, y, z + rock }, side );
            else
                faces.face( p, q, r, { p.x - 50.0f, y, z }, colourOf( spec, layerAt( y, z ) ) );
            first ? ++i : ++j;
        }
    }

    // The top, falling back to a plain back.
    Line frontTop, midTop, backTop, backFoot;
    for ( const Column &col : columns )
    {
        const float z = col.m_z;
        const float u = std::abs( z / hd );
        const float x = std::min( -hw * 0.55f + spec.m_size.x * 0.12f * valueNoise( z / spacing, 8.1f, spec.m_seed + 6 ),
                                  col.m_line.back().m_p.x - 0.1f );
        frontTop.push_back( { col.m_line.back().m_p, z } );
        backTop.push_back( { { x, col.m_crown * ( u < 0.6f ? 0.93f : 0.8f ), z * 0.97f }, z } );
        // One row of broken ground between the edge and the back, humps and hollows.
        const Vector3 f = frontTop.back().m_p, b = backTop.back().m_p;
        const float   hump = valueNoise( z / spacing * 1.3f, 3.9f, spec.m_seed + 9 );
        const float   part = 0.5f + 0.25f * valueNoise( z / spacing * 0.9f, 1.7f, spec.m_seed + 10 );
        const float   y = lerpf( f.y, b.y, part ) + std::min( 3.0f, high * 0.09f ) * ( 0.25f + 1.3f * hump ) *
                                                        ( u < 0.66f ? 1.0f : 0.3f );
        midTop.push_back( { { lerpf( f.x, b.x, part ), std::min( y, high ), lerpf( f.z, b.z, part ) }, z } );
    }
    for ( int i = 0; i <= 6; ++i )
    {
        const float z = ( i / 3.0f - 1.0f ) * hd;
        backFoot.push_back( { { -hw, -RockSink, z * 0.97f }, z } );
    }
    const Color last = colourOf( spec, cuts.back().m_layer );
    faces.strip( frontTop, midTop, { 0, -high, 0 }, last );
    faces.strip( midTop, backTop, { 0, -high, 0 }, shade( last, 0.94f ) );
    faces.strip( backTop, backFoot, { hw, 0, 0 }, spec.m_col );
    for ( int s = 0; s < 2; ++s )
    {   // The ends: a fan from the back's foot over the last column.
        const Column &col = s ? columns.back() : columns.front();
        const Vector3 pivot = s ? backFoot.back().m_p : backFoot.front().m_p;
        const Vector3 up = s ? backTop.back().m_p : backTop.front().m_p;
        const Vector3 inside = { 0, 0, 0 };
        for ( size_t i = 1; i < col.m_line.size(); ++i )
            faces.face( pivot, col.m_line[i - 1].m_p, col.m_line[i].m_p, inside, spec.m_col );
        faces.face( pivot, col.m_line.back().m_p, up, inside, spec.m_col );
        faces.face( col.m_line.back().m_p, ( s ? midTop.back() : midTop.front() ).m_p, up, inside, spec.m_col );
    }

    if ( !niche ) return;
    // The niche's roof and back, and the sides of a niche with a roof, in shadow.
    Line ceiling, ceilingBack;
    for ( const Column &col : columns )
    {
        if ( !col.m_inside ) continue;
        const float top = slot ? std::min( col.m_crown, high * 0.9f ) : roof;
        Vector3     front = col.m_line.front().m_p;
        ceiling.push_back( { front, col.m_z } );
        ceilingBack.push_back( { { back, top, col.m_z }, col.m_z } );
    }
    if ( ceiling.empty() ) return;
    if ( !slot )
    {
        faces.strip( ceiling, ceilingBack, { at, high * 2.0f, at }, dark );
        for ( size_t c = 0; c < columns.size(); ++c )
        {   // The wall's column beside each of the niche's two outer ones closes its side.
            const Column &col = columns[c];
            const bool    left = !col.m_inside && c + 1 < columns.size() && columns[c + 1].m_inside;
            const bool    right = !col.m_inside && c > 0 && columns[c - 1].m_inside;
            if ( !left && !right ) continue;
            Line front;
            for ( const Point &p : col.m_line )
                if ( p.m_p.y <= roof + 0.001f ) front.push_back( p );
            const Line deep = { { { back, -RockSink, col.m_z }, -RockSink }, { { back, roof, col.m_z }, roof } };
            faces.strip( front, deep, { front.front().m_p.x, roof * 0.5f, col.m_z + ( left ? -50.0f : 50.0f ) }, side );
        }
    }
    for ( size_t i = 1; i < ceilingBack.size(); ++i )
    {
        const Vector3 a = ceilingBack[i - 1].m_p, b = ceilingBack[i].m_p;
        const Vector3 c = { back, -RockSink, b.z }, d = { back, -RockSink, a.z };
        faces.face( d, c, b, { back - 50.0f, 0, at }, dark );
        faces.face( d, b, a, { back - 50.0f, 0, at }, dark );
    }
}

void buildDune( MeshBuilder &m, const RockSpec &spec )
{
    const float hw = spec.m_size.x * 0.5f, hd = spec.m_size.z * 0.5f, high = spec.m_size.y;
    constexpr int Stations = 16;
    const float   phase = ( dice( spec, 1 ) - 0.5f ) * 1.6f, lean = ( dice( spec, 2 ) - 0.5f ) * 0.5f;
    // Height and crest of every station. The lee face falls at one slope all along, so that each of its bands is a row
    // of flat faces: one smooth shade, no comb of stripes.
    float heights[Stations + 1], crests[Stations + 1];
    for ( int i = 0; i <= Stations; ++i )
    {
        const float u = static_cast<float>( i ) / Stations * 2.0f - 1.0f;
        const float tall = std::pow( std::max( 0.0f, 1.0f - u * u ), 0.85f );
        heights[i] = high * tall * ( 0.84f + 0.16f * valueNoise( u * 2.4f, 0.5f, spec.m_seed ) );
        // The crest swings from side to side, its ends trailing downwind.
        crests[i] = hw * ( -0.04f + 0.34f * u + 0.22f * std::sin( u * 3.0f + phase ) + lean * u * u * 0.4f );
    }
    constexpr float Low = 0.55f / 0.43f;   // how much farther than down the foot of the lee face goes
    float           slope = 1.5f;
    for ( int i = 0; i <= Stations; ++i )
        slope = std::min( slope, std::max( 0.0f, hw - crests[i] ) / ( heights[i] + RockSink * Low ) );
    std::vector<std::vector<Vector3>> cross;
    for ( int i = 0; i <= Stations; ++i )
    {
        const float u = static_cast<float>( i ) / Stations * 2.0f - 1.0f;
        const float h = heights[i], x = crests[i];
        const float share = h / high;
        const float lee = slope * h, wind = ( x + hw ) * std::pow( share, 0.45f );
        const float z = u * hd;
        const float foot = -RockSink;
        const float crest = i == 0 || i == Stations ? foot : h;
        auto        windward = [&]( float s, float rise )
        { return Vector3{ x - wind * ( 1.0f - s ), std::max( foot, crest * rise ), z }; };
        cross.push_back( { { x - wind, foot, z },
                           windward( 0.28f, 0.2f ),
                           windward( 0.55f, 0.54f ),
                           windward( 0.8f, 0.85f ),
                           { x, crest, z },
                           { x + lee * 0.45f, std::max( foot, crest * 0.43f ), z },
                           { x + lee + RockSink * Low * slope, foot, z } } );
    }
    Faces faces( m, spec );
    for ( size_t i = 1; i < cross.size(); ++i )
        for ( size_t j = 1; j < cross[i].size(); ++j )
        {
            const Vector3 a = cross[i - 1][j - 1], b = cross[i - 1][j], c = cross[i][j], d = cross[i][j - 1];
            const Vector3 inside = { ( a.x + b.x + c.x + d.x ) * 0.25f, -high * 4.0f, ( a.z + c.z ) * 0.5f };
            const Color   col = j == 6 ? shade( spec.m_second, 0.95f ) : j == 5 ? spec.m_second : spec.m_col;
            faces.shades( j > 4 ? 0.0f : 0.015f, 0.0f, 0.0f );
            // Cut so that the faces beside the crest keep its line.
            faces.face( a, b, c, inside, col );
            faces.face( a, c, d, inside, col );
        }
}

}   // namespace sunstreak
