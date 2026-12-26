/**
 * @file MeshBuilder.h
 * @brief Collects vertex-coloured triangles on the CPU and uploads them as one raylib mesh.
 *
 * Every triangle gets its own three vertices. A plain triangle has its face normal: the faceted low-poly look of the
 * land. Cars and people are smoothed instead (smoothNormals(), ball(), roundBox(), limb(), loft()). The winding of a
 * triangle is free, but a vertex's normal lies on the side its triangle's winding faces. The texture coordinates
 * carry material values instead of a texture: u = emissive (0..1, glows and pierces the fog), v = gloss (0..1).
 * The second set carries u = shade (0 in a tunnel's dark, 1 in the open) and v = sway (how far the wind moves the
 * vertex: tree tops, reeds).
 * The world shader lights both faces, so the winding of a triangle does not matter.
 *
 * @author Rene Weller
 */
#pragma once

#include "Culling.h"

#include <raylib.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

namespace sunstreak
{

/**
 * @brief Key colour one: append() replaces it by the first of its keys, scaled by k (a shade of the same paint).
 * @param[in] k  0.01..1
 * @return the marker
 */
inline Color keyA( float k = 1.0f )
{
    const auto v = static_cast<unsigned char>( k < 1.02f ? 2.0f + 248.0f * k : 254.9f );
    return Color{ v, 1, v, 255 };
}

/**
 * @brief Key colour two (see keyA()).
 * @param[in] k  0.01..1
 * @return the marker
 */
inline Color keyB( float k = 1.0f )
{
    const auto v = static_cast<unsigned char>( k < 1.02f ? 2.0f + 248.0f * k : 254.9f );
    return Color{ 1, v, v, 255 };
}

/**
 * @brief Key colour three (see keyA()), used for windows.
 * @param[in] k  0.01..1
 * @return the marker
 */
inline Color keyC( float k = 1.0f )
{
    const auto v = static_cast<unsigned char>( k < 1.02f ? 2.0f + 248.0f * k : 254.9f );
    return Color{ v, v, 1, 255 };
}

/** @brief Material values of a triangle. */
struct Mat
{
    float m_emissive = 0.0f;   ///< 0..1 self-lit
    float m_gloss = 0.0f;      ///< 0..1 shiny
};

class MeshBuilder;
struct HouseWear;

/** @brief Where the emissive values of worn walls begin (MeshBuilder::wear()); nothing glows that bright. */
constexpr float WornBase = 100.0f;

/**
 * @brief Material of a leaf surface: an emissive value between -0.5 and 0, which the world shader breaks into leaves
 *        (dapples, a ragged rim, the sun shining through). Nothing else uses that range.
 */
constexpr float LeafMat = -0.02f;

/**
 * @brief The triangles of a mesh sorted into squares of the ground, so that asking what stands over a spot looks at the
 *        few near it instead of at all of them (MeshBuilder::blocked() answers the same, far slower). The mesh must not
 *        change while this is used.
 */
class BlockGrid
{
public:
    /**
     * @brief Sorts a mesh's triangles.
     * @param[in] mesh    the mesh (must outlive this)
     * @param[in] square  the side of its squares (m): a chunk's scenery wants wide ones, a market stand small ones
     */
    explicit BlockGrid( const MeshBuilder &mesh, float square = 6.0f );

    /**
     * @brief As MeshBuilder::blocked().
     * @param[in] x,z     the spot
     * @param[in] radius  how near counts
     * @param[in] y0,y1   the heights
     * @return true if a triangle stands there
     */
    bool blocked( float x, float z, float radius, float y0, float y1 ) const;

private:
    /**
     * @brief The squares a range of the ground touches.
     * @param[in]  lo,hi  the range along one axis
     * @param[in]  from   where the grid begins on it
     * @param[in]  n      how many squares it has on it
     * @param[out] a,b    first and last square (clamped into the grid)
     */
    void span( float lo, float hi, float from, int n, int &a, int &b ) const;

    const MeshBuilder    &m_mesh;         ///< the triangles
    float                 m_square;       ///< the side of a square (m)
    float                 m_x0 = 0.0f;    ///< the grid's least x
    float                 m_z0 = 0.0f;    ///< and z
    int                   m_nx = 0;       ///< squares along x
    int                   m_nz = 0;       ///< and along z
    std::vector<uint32_t> m_start;        ///< where each square's triangles begin in m_in (and one past the last)
    std::vector<uint32_t> m_in;           ///< triangle numbers, square by square
    std::vector<uint32_t> m_wide;         ///< triangles too wide to sort (asked every time)
};

/** @brief What a season does to the models it reaches (Season.h decides it per place). */
struct SeasonLook
{
    float m_autumn = 0.0f;   ///< 0..1 the leaves turned
    float m_winter = 0.0f;   ///< 0..1 snow lying
    float m_bare = 0.0f;     ///< 0..1 the leaves fallen
    float m_spring = 0.0f;   ///< 0..1 fresh green and blossom
};

/**
 * @brief Whether one triangle stands over a spot or reaches within a radius of it, seen from above, between two heights.
 * @param[in] p       its nine coordinates
 * @param[in] x,z     the spot
 * @param[in] radius  how near counts
 * @param[in] y0,y1   the heights
 * @return true if it does
 */
bool triangleBlocks( const float *p, float x, float z, float radius, float y0, float y1 );

/** @brief A growing list of triangles. */
class MeshBuilder
{
public:
    /**
     * @brief Adds a triangle.
     * @param[in] a    first corner
     * @param[in] b    second corner
     * @param[in] c    third corner
     * @param[in] col  its colour
     * @param[in] mat  its material
     */
    void tri( Vector3 a, Vector3 b, Vector3 c, Color col, Mat mat = {} );

    /**
     * @brief Adds a triangle with a colour per corner (soft shadows, gradients).
     * @param[in] a    first corner
     * @param[in] b    second corner
     * @param[in] c    third corner
     * @param[in] ca   colour at a
     * @param[in] cb   colour at b
     * @param[in] cc   colour at c
     * @param[in] mat  its material
     */
    void tri3( Vector3 a, Vector3 b, Vector3 c, Color ca, Color cb, Color cc, Mat mat = {} );

    /**
     * @brief Adds a quad with a colour and a material per corner (light pools on the road).
     * @param[in] p    the four corners
     * @param[in] col  their colours
     * @param[in] mat  their materials
     */
    void quadV( const Vector3 p[4], const Color col[4], const Mat mat[4] );

    /**
     * @brief quadV() for a surface whose second texture coordinates are its own (the pavements: where each corner lies
     *        along and across its street, in place of shade and sway).
     * @param[in] p    the four corners
     * @param[in] col  their colours
     * @param[in] mat  their materials
     * @param[in] uv2  their second coordinates
     */
    void quadSecond( const Vector3 p[4], const Color col[4], const Mat mat[4], const Vector2 uv2[4] );

    /**
     * @brief Adds a quad as two triangles (a-b-c and a-c-d).
     * @param[in] a    first corner
     * @param[in] b    second corner
     * @param[in] c    third corner
     * @param[in] d    fourth corner
     * @param[in] col  its colour
     * @param[in] mat  its material
     */
    void quad( Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color col, Mat mat = {} );

    /**
     * @brief A window pane, for which the world shader draws the room behind it (or by day the sky in it). Its
     *        material holds more than usual: the gloss is -(1 + 2 * room + u) and the emissive 0.85 (lit) or 0.004
     *        (dark) + (v - 0.5) * 0.008, with u and v the point on the window.
     * @param[in] a     lower left corner
     * @param[in] b     lower right corner
     * @param[in] c     upper right corner
     * @param[in] d     upper left corner
     * @param[in] col   the glass's colour
     * @param[in] lit   a light burns in the room
     * @param[in] room  which room (0..63)
     * @param[in] u0    where its left edge lies across the window (0..1)
     * @param[in] u1    where its right edge lies
     */
    void pane( Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color col, bool lit, int room, float u0 = 0.0f,
               float u1 = 1.0f );

    /**
     * @brief Adds an axis-aligned box.
     * @param[in] center  its centre
     * @param[in] half    half its size per axis
     * @param[in] col     its colour
     * @param[in] mat     its material
     */
    void box( Vector3 center, Vector3 half, Color col, Mat mat = {} );

    /**
     * @brief Adds a box whose top is narrower or shifted (a frustum of four sides).
     * @param[in] bottom     centre of the bottom face
     * @param[in] halfBottom half the bottom's size (x, z)
     * @param[in] top        centre of the top face
     * @param[in] halfTop    half the top's size (x, z)
     * @param[in] col        its colour
     * @param[in] mat        its material
     * @param[in] caps       add bottom and top faces
     */
    void taperedBox( Vector3 bottom, Vector2 halfBottom, Vector3 top, Vector2 halfTop, Color col, Mat mat = {},
                     bool caps = true );

    /**
     * @brief Adds a vertical cylinder or cone (radiusTop 0) with a number of sides.
     * @param[in] base       centre of the bottom
     * @param[in] radiusBot  radius at the bottom
     * @param[in] radiusTop  radius at the top
     * @param[in] height     height
     * @param[in] sides      number of sides
     * @param[in] col        its colour
     * @param[in] mat        its material
     * @param[in] phase      rotation of the first corner (rad)
     */
    void cylinder( Vector3 base, float radiusBot, float radiusTop, float height, int sides, Color col, Mat mat = {},
                   float phase = 0.0f );

    /**
     * @brief Adds a cylinder between two arbitrary points (a trunk, a pole, a wheel).
     * @param[in] a       centre of one end
     * @param[in] b       centre of the other
     * @param[in] radius  its radius
     * @param[in] sides   number of sides
     * @param[in] col     its colour
     * @param[in] mat     its material
     * @param[in] caps    close the ends
     */
    void tube( Vector3 a, Vector3 b, float radius, int sides, Color col, Mat mat = {}, bool caps = false );

    /**
     * @brief Adds a lumpy ball: an icosahedron with its corners pushed in and out.
     * @param[in] center   its centre
     * @param[in] radius   its size (x, y, z)
     * @param[in] col      its colour
     * @param[in] seed     the shape's seed
     * @param[in] lumpy    0..1 how far corners move
     * @param[in] mat      its material
     */
    void blob( Vector3 center, Vector3 radius, Color col, unsigned seed, float lumpy, Mat mat = {} );

    /**
     * @brief Adds a triangle with a normal per corner (rounded surfaces).
     * @param[in] a    first corner
     * @param[in] b    second corner
     * @param[in] c    third corner
     * @param[in] na   the surface's normal at a (either way round)
     * @param[in] nb   at b
     * @param[in] nc   at c
     * @param[in] col  its colour
     * @param[in] mat  its material
     */
    void triN( Vector3 a, Vector3 b, Vector3 c, Vector3 na, Vector3 nb, Vector3 nc, Color col, Mat mat = {} );

    /**
     * @brief Adds a triangle with a normal and a colour per corner (the leaves of a crown).
     * @param[in] a    first corner
     * @param[in] b    second corner
     * @param[in] c    third corner
     * @param[in] na   the surface's normal at a, pointing out of it
     * @param[in] nb   at b
     * @param[in] nc   at c
     * @param[in] ca   colour at a
     * @param[in] cb   at b
     * @param[in] cc   at c
     */
    void triSmooth( Vector3 a, Vector3 b, Vector3 c, Vector3 na, Vector3 nb, Vector3 nc, Color ca, Color cb, Color cc );

    /**
     * @brief Draws everything in towards the upright axis through the origin, its height unchanged (a crown that would
     *        reach too far).
     * @param[in] k  what is left of every distance from the axis, a little below 1
     */
    void narrow( float k );

    /**
     * @brief Marks this mesh as foliage: a season takes every green of it for a leaf, however dark its shade is.
     */
    void foliage() { m_foliage = true; }

    /**
     * @brief Makes leaf surfaces of the triangles from a vertex on (LeafMat).
     * @param[in] first  the first vertex concerned
     */
    void leaves( size_t first );

    /**
     * @brief Makes leaf surfaces of what looks like leaves: key colour A or a green, and with warm also the orange, red
     *        and pink of a tree in autumn or blossom.
     * @param[in] warm  take the warm colours too
     */
    void leavesByColour( bool warm );

    /**
     * @brief Makes a palm's frond of the last triangle: the shader cuts it into leaflets across.
     * @param[in] along   per corner 0..1 from the frond's foot to its tip
     * @param[in] across  per corner 0 at the midrib, 1 at the edge
     */
    void fronded( const float ( &along )[3], const float ( &across )[3] );

    /**
     * @brief Marks this mesh as a tree or a bush: snow lies on all of its upper side, white with blue where it turns
     *        away, the green left under it (append()).
     */
    void snowsOver() { m_crown = true; }

    /**
     * @brief Makes a tree's far copy look like the close one: as high, as wide and its leaves as bright, so that nothing
     *        jumps where one takes the other's place.
     * @param[in] near  the close copy
     */
    void likenTo( const MeshBuilder &near );

    /**
     * @brief Rounds off the triangles from a vertex on: corners at the same place (to about half a millimetre) get the
     *        mean of their faces' normals, weighted by the corner's angle, over the faces within the crease angle. No
     *        vertex is added.
     * @param[in] first          the first vertex concerned (vertexCount() before the triangles were added)
     * @param[in] creaseDegrees  faces that differ by more keep a hard edge between them
     */
    void smoothNormals( size_t first, float creaseDegrees );

    /**
     * @brief Adds a smooth surface through rings of points, closed at both ends.
     * @param[in] rings   the rings, each closed and all with the same number of points
     * @param[in] col     its colour
     * @param[in] mat     its material
     * @param[in] crease  the angle (degrees) above which an edge stays hard
     * @param[in] caps    close the first and the last ring
     */
    void loft( const std::vector<std::vector<Vector3>> &rings, Color col, Mat mat = {}, float crease = 60.0f,
               bool caps = true );

    /**
     * @brief Adds a smooth ball or ellipsoid (an icosahedron divided).
     * @param[in] center        its centre
     * @param[in] radius        its radius along x, y and z
     * @param[in] col           its colour
     * @param[in] subdivisions  0 to 2: 20, 80 or 320 triangles
     * @param[in] mat           its material
     */
    void ball( Vector3 center, Vector3 radius, Color col, int subdivisions = 1, Mat mat = {} );

    /**
     * @brief Adds an axis-aligned box with rounded edges.
     * @param[in] center    its centre
     * @param[in] half      half its size per axis
     * @param[in] bevel     the radius of its edges (at most the smallest half)
     * @param[in] col       its colour
     * @param[in] mat       its material
     * @param[in] segments  steps round an edge, 1 or 2
     */
    void roundBox( Vector3 center, Vector3 half, float bevel, Color col, Mat mat = {}, int segments = 1 );

    /**
     * @brief Adds a tapered round rod between two points: an arm, a leg, a pole.
     * @param[in] a         one end
     * @param[in] b         the other
     * @param[in] ra        radius at a
     * @param[in] rb        radius at b
     * @param[in] sides     number of sides
     * @param[in] col       its colour
     * @param[in] mat       its material
     * @param[in] capRings  rings that round each end off (0: flat ends)
     */
    void limb( Vector3 a, Vector3 b, float ra, float rb, int sides, Color col, Mat mat = {}, int capRings = 1 );

    /**
     * @brief Appends another builder's triangles, rotated about y, scaled and moved.
     * @param[in] src     the triangles
     * @param[in] pos     where src's origin goes
     * @param[in] yaw     rotation about y (rad, the model's +z towards headingForward(yaw))
     * @param[in] scale   uniform scale
     * @param[in] bright  colour multiplier (variation)
     * @param[in] keys    three colours that replace the key colours (keyA/B/C), or nullptr
     * @param[in] season  the season to colour it for (leaves, snow on whatever faces up, blossom), or nullptr
     * @param[in] pick    0..1 which autumn colour or blossom this one takes
     */
    void append( const MeshBuilder &src, Vector3 pos, float yaw, float scale, float bright = 1.0f,
                 const Color *keys = nullptr, const SeasonLook *season = nullptr, float pick = 0.0f );

    /**
     * @brief Appends a walking figure's triangles with every vertex moved first: the body (limb -1) and each of the
     *        limbs MeshBuilder::tagLimb marked can be bent, sat down or leant over, then the figure is placed like append().
     *        The limbs' swing codes are dropped: the figure stands still.
     * @param[in] src    the figure (buildFigure())
     * @param[in] move   moves a vertex of the figure: its place, its limb (-1: body, 0..5 as tagLimb) and the limb's pivot
     *                   height; returns where it goes
     * @param[in] pos    where the figure's origin goes
     * @param[in] yaw    rotation about y (rad, the figure's +z towards headingForward(yaw))
     * @param[in] scale  uniform scale
     */
    void appendPosed( const MeshBuilder &src, const std::function<Vector3( Vector3, int, float )> &move, Vector3 pos,
                      float yaw, float scale );

    /**
     * @brief The box round all vertices.
     * @param[out] lo  the least x, y and z
     * @param[out] hi  the greatest
     * @return false if there are no vertices
     */
    bool bounds( Vector3 &lo, Vector3 &hi ) const;

    /**
     * @brief Appends another builder's triangles through a full basis.
     * @param[in] src      the triangles
     * @param[in] left     where src's +x goes
     * @param[in] up       where its +y goes
     * @param[in] forward  where its +z goes
     * @param[in] pos      where its origin goes
     */
    void appendBasis( const MeshBuilder &src, Vector3 left, Vector3 up, Vector3 forward, Vector3 pos );

    /**
     * @brief Uploads the triangles to the GPU.
     * @return the mesh (vertexCount 0 if empty); the caller unloads it
     */
    Mesh upload() const;

    /**
     * @brief The vertices' places.
     * @return xyz per vertex, three vertices a triangle
     */
    const std::vector<float> &positions() const { return m_pos; }

    /**
     * @brief The vertex colours.
     * @return rgba per vertex
     */
    const std::vector<unsigned char> &colors() const { return m_col; }

    /**
     * @brief The vertices' normals.
     * @return xyz per vertex
     */
    const std::vector<float> &normals() const { return m_nrm; }

    /**
     * @brief The vertices' materials.
     * @return emissive and gloss per vertex
     */
    const std::vector<float> &materials() const { return m_uv; }

    /**
     * @brief The vertices' second coordinates: shade, and sway or the code of what the shader moves (tagWheels()).
     * @return two per vertex
     */
    const std::vector<float> &seconds() const { return m_uv2; }

    /**
     * @brief Number of triangles so far.
     * @return the count
     */
    size_t triangleCount() const { return m_pos.size() / 9; }

    /**
     * @brief Number of vertices so far (to work on what is appended after it).
     * @return the count
     */
    size_t vertexCount() const { return m_pos.size() / 3; }

    /**
     * @brief Where a vertex is.
     * @param[in] i  the vertex
     * @return its position
     */
    Vector3 vertexPosition( size_t i ) const { return { m_pos[i * 3], m_pos[i * 3 + 1], m_pos[i * 3 + 2] }; }

    /**
     * @brief Mixes all vertex data into a hash (to tell whether two bakes are the same).
     * @param[in] h  the hash so far
     * @return the new hash
     */
    uint64_t contentHash( uint64_t h ) const
    {
        auto mix = [&h]( const void *data, size_t bytes )
        {
            const unsigned char *p = static_cast<const unsigned char *>( data );
            for ( size_t i = 0; i < bytes; ++i ) h = ( h ^ p[i] ) * 1099511628211ull;
        };
        mix( m_pos.data(), m_pos.size() * sizeof( float ) );
        mix( m_nrm.data(), m_nrm.size() * sizeof( float ) );
        mix( m_col.data(), m_col.size() );
        mix( m_uv.data(), m_uv.size() * sizeof( float ) );
        mix( m_uv2.data(), m_uv2.size() * sizeof( float ) );
        return h;
    }

    /**
     * @brief The box round every vertex so far.
     * @return the box (empty if there is none)
     */
    Bounds bounds() const;

    /** @brief The buffers of a mesh: position, material, normal, colour, shade and sway, and the index list. */
    static constexpr size_t Streams = 6;

    /**
     * @brief Which vertices the card gets: corners that are alike in every value as it is sent go up once and are named
     *        by an index list, so that a smooth body takes a third of the memory. The picture is the same, triangle for
     *        triangle. A mesh with more distinct vertices than an index of 16 bits names (raylib draws no other), or
     *        that would gain nothing, goes up as it is.
     */
    struct Weld
    {
        std::vector<uint32_t> m_from;       ///< per vertex that goes up, the one it is taken from (empty: as it is)
        std::vector<uint16_t> m_index;      ///< three a triangle
        size_t                m_of = 0;     ///< the vertex count it was made for
    };

    /** @brief Works the sharing out beforehand (on the thread that built a finished mesh); else upload() does. */
    void weld();

    /** @return which vertices of this mesh are alike */
    Weld welded() const;

    /**
     * @brief The bytes of one of the vertex buffers.
     * @param[in] stream  which, below Streams
     * @return the bytes (after weld() or reserve(), of what goes up)
     */
    size_t streamBytes( size_t stream ) const;

    /**
     * @brief The mesh with its vertex buffers made but not filled, and no copy of the data on the processor's side.
     *        fill() brings the data over, in as many slices as wanted.
     * @return the mesh (empty if there is no triangle)
     */
    Mesh reserve()
    {
        weld();
        return make( false, m_weld.get() );
    }

    /**
     * @brief Copies a slice of one vertex buffer's data to the GPU.
     * @param[in] mesh    what reserve() returned
     * @param[in] stream  which buffer
     * @param[in] offset  the first byte
     * @param[in] bytes   how many
     */
    void fill( const Mesh &mesh, size_t stream, size_t offset, size_t bytes ) const;

    /**
     * @brief Makes the vertices from one on larger or smaller about a point, and moves them (a head on its neck).
     * @param[in] first  the first vertex concerned
     * @param[in] pivot  the point that stays before the move
     * @param[in] k      the factor, the same along every axis
     * @param[in] shift  the move afterwards
     */
    void scaleSince( size_t first, Vector3 pivot, float k, Vector3 shift );

    /**
     * @brief Darkens the vertices from one on that lie low: the foot of a wall, where the ground holds the light back.
     * @param[in] first  the first vertex concerned
     * @param[in] y      vertices at or below this height are darkened
     * @param[in] k      their colour multiplier
     */
    void shadeBelow( size_t first, float y, float k );

    /**
     * @brief Wears the walls of the house appended last (Upkeep.h): its upright, dull faces that are wall paint or
     *        large. Coded, the world shader draws the wear: the emissive value holds WornBase + 32 * the levels + the
     *        height above the foot, the colour's alpha the depth below the top of the walls (10 a metre). Else (from
     *        afar) only the colour takes the average tint. No triangle is added.
     * @param[in] first  the first vertex of the house
     * @param[in] src    the model it was appended from, vertex for vertex (nullptr: none, only large faces count)
     * @param[in] foot   the height of its foot
     * @param[in] wear   what it carries
     * @param[in] coded  draw it, not only tint
     */
    void wear( size_t first, const MeshBuilder *src, float foot, const HouseWear &wear, bool coded );

    /**
     * @brief Films the low part of a parked car in road dirt, as the world shader does with a moving one's "grime".
     * @param[in] first  the first vertex of the car
     * @param[in] foot   the height of its wheels' foot
     * @param[in] color  the dirt
     * @param[in] grime  0..1 how much
     */
    void grime( size_t first, float foot, Color color, float grime );

    /**
     * @brief A vertex as it is, for tests.
     * @param[in]  v         which
     * @param[out] emissive  its emissive value
     * @param[out] gloss     its gloss
     * @param[out] color     its colour
     */
    void vertexLook( size_t v, float &emissive, float &gloss, Color &color ) const;

    /**
     * @brief Gives the vertices from one on new colours.
     * @param[in] first  the first vertex concerned
     * @param[in] paint  turns each colour into the new one
     */
    void repaint( size_t first, const std::function<Color( Color )> &paint );

    /**
     * @brief Tilts the vertices from one on along a direction, keeping them upright (a fence following a slope).
     * @param[in] first   the first vertex concerned
     * @param[in] origin  the point that stays
     * @param[in] dir     the horizontal direction of the tilt (unit)
     * @param[in] slope   metres up per metre along dir
     */
    void shearSince( size_t first, Vector3 origin, Vector3 dir, float slope );

    /**
     * @brief Lifts every vertex since one by what a function says for its x and z: a shape laid onto the ground.
     * @param[in] first  the first vertex
     * @param[in] lift   the rise (m) at x, z
     */
    template <typename F> void drapeSince( size_t first, F &&lift )
    {
        for ( size_t v = first; v * 3 + 2 < m_pos.size(); ++v ) m_pos[v * 3 + 1] += lift( m_pos[v * 3], m_pos[v * 3 + 2] );
    }

    /** @brief Forgets all triangles. */
    void clear();

    /**
     * @brief How far the triangles reach from the origin along each axis.
     * @return the largest |x|, |y|, |z|
     */
    Vector3 extent() const;

    /**
     * @brief The box round the vertices near the ground: a building's walls where they meet it, without what its roof
     *        or its balconies reach beyond them.
     * @param[in]  below  vertices up to this height count
     * @param[out] lo     their least x and z (y is 0)
     * @param[out] hi     their greatest
     * @return false if no vertex lies that low
     */
    bool baseBox( float below, Vector3 &lo, Vector3 &hi ) const;

    /**
     * @brief Whether any triangle between two heights comes within a radius of a point of the ground plane (seen from above).
     * @param[in] x       the point's x
     * @param[in] z       and z
     * @param[in] radius  how close counts (m)
     * @param[in] y0      the lowest height looked at
     * @param[in] y1      the highest
     * @return true if a triangle there reaches that near
     */
    bool blocked( float x, float z, float radius, float y0, float y1 ) const;

    /**
     * @brief The mean position of the vertices of some colours (to find a part of a model, such as a light bar).
     * @param[in]  match  whether a vertex's colour is wanted
     * @param[out] at     their mean position
     * @return true if any vertex matched
     */
    bool centreOf( bool ( *match )( Color ), Vector3 &at ) const;

    /**
     * @brief Sets the shade of the triangles that follow (and of appended ones).
     * @param[in] shade  1 open sky, 0 deep in a tunnel
     */
    void setShade( float shade ) { m_shade = shade; }

    /**
     * @brief Lets the wind move the vertices, more the higher they are (call on a finished prop).
     * @param[in] amount  sway at the top
     */
    void applySway( float amount );

    /**
     * @brief Finds a vehicle's wheels (its tyres by their colour, round and standing on the ground, with whatever lies
     *        wholly inside them: hubs, spokes) and marks them for the shader, which turns them as the vehicle rolls
     *        (the uniform wheelRoll). Each gets a dark bar across its hub, so that the turning shows on a plain one.
     * @return how many wheels it found
     */
    int tagWheels();

    /**
     * @brief Marks the vertices from one on as a limb of a walking figure: the shader swings them about the hip or the
     *        shoulder by the uniform pedStride (the codes -52 to -92 of the vertex's second sway value).
     * @param[in] first  the first vertex of the limb
     * @param[in] limb   0 left leg, 1 right leg, 2 left arm, 3 right arm, 4 and 5 a leg that swings less (a long skirt)
     * @param[in] pivot  the height of the hip or the shoulder (m, 0..1.6)
     */
    void tagLimb( size_t first, int limb, float pivot );

    /**
     * @brief Lets the model ride the water's swell, rising, falling and rocking a little (call on a finished boat).
     * @param[in] amount  how much, 1 for a boat on open water
     */
    void applyBob( float amount );

    /**
     * @brief Lets the wind move the vertices from one on, more the farther they lie from a first height towards a
     *        second (the string and the tail of a kite, the hem of a shirt on a line); call before the model is placed
     *        or after (the heights are those of the vertices now).
     * @param[in] first   the first vertex that moves
     * @param[in] y0      the height where the sway is nothing (the hand, the line)
     * @param[in] y1      the height where it is whole (the kite, the hem); may lie under y0
     * @param[in] amount  sway at y1
     */
    void swayFrom( size_t first, float y0, float y1, float amount );

    /**
     * @brief Lets the vertices from one on ride the water's swell (people in the water, a boat being pushed out).
     * @param[in] first   the first vertex
     * @param[in] amount  how much, 1 for a boat on open water
     */
    void bobFrom( size_t first, float amount );

    /**
     * @brief The same model as seen from afar (LOD): triangles whose longest edge is shorter than minEdge are left out,
     *        unless they glow (the lit windows of a city stay lit).
     * @param[in] minEdge  the shortest edge kept (m)
     * @return the lighter model
     */
    MeshBuilder simplified( float minEdge ) const;

    /**
     * @brief Appends a figure with a lighter one that takes its place in simplified(): a figure thinned out by edge
     *        lengths would be nothing but loose triangles.
     * @param[in] near  the figure as it is drawn (already placed)
     * @param[in] far   the same from afar
     */
    void stood( const MeshBuilder &near, const MeshBuilder &far );

    /** @brief From now on append() leaves the far figures behind: for a mesh that is only drawn, never simplified(). */
    void nearOnly() { m_nearOnly = true; }

    /** @brief Gives back the room the lists grew beyond their triangles: for a model that is kept. */
    void shrink()
    {
        m_pos.shrink_to_fit();
        m_nrm.shrink_to_fit();
        m_col.shrink_to_fit();
        m_uv.shrink_to_fit();
        m_uv2.shrink_to_fit();
        m_stood.shrink_to_fit();
    }

    /**
     * @brief The memory its triangles take.
     * @return bytes, the figures' far forms included
     */
    size_t bytes() const
    {
        return ( m_pos.capacity() + m_nrm.capacity() + m_uv.capacity() + m_uv2.capacity() ) * sizeof( float ) +
               m_col.capacity() + m_stood.capacity() * sizeof( m_stood[0] ) + ( m_afar ? m_afar->bytes() : 0 );
    }

private:
    /**
     * @brief Makes a mesh's vertex buffers.
     * @param[in] filled  with their data; else empty, for fill()
     * @param[in] share   which vertices go up (nullptr: all)
     * @return the mesh (empty if there is no triangle)
     */
    Mesh make( bool filled, const Weld *share ) const;

    /**
     * @brief A slice of one stream's data as the card wants it.
     * @param[in] stream  which buffer
     * @param[in] offset  the first byte
     * @param[in] bytes   how many
     * @param[in] share   which vertices go up (nullptr: all)
     * @return them (packed into a buffer that the next call overwrites; main thread only)
     */
    const void *streamData( size_t stream, size_t offset, size_t bytes, const Weld *share ) const;

    std::vector<float>         m_pos;            ///< xyz per vertex
    std::vector<float>         m_nrm;            ///< normal per vertex
    std::vector<unsigned char> m_col;            ///< rgba per vertex
    std::vector<float>         m_uv;             ///< emissive, gloss per vertex
    std::vector<float>         m_uv2;            ///< shade, sway per vertex
    std::shared_ptr<const Weld> m_weld;          ///< weld()
    float                      m_shade = 1.0f;   ///< shade for new vertices
    bool                       m_nearOnly = false;   ///< append() takes no far figures along
    bool                       m_foliage = false;    ///< leaves, dark ones too (see foliage())
    bool                       m_crown = false;      ///< a tree or a bush (see snowsOver())
    /**
     * @brief The far figures' builder, this one's alone, to add to.
     * @return it
     */
    MeshBuilder &ownAfar();

    /** @brief Where new vertices are written. */
    struct Out
    {
        float         *__restrict m_pos;   ///< xyz
        float         *__restrict m_nrm;   ///< normals
        unsigned char *__restrict m_col;   ///< rgba
        float         *__restrict m_uv;    ///< emissive, gloss
        float         *__restrict m_uv2;   ///< shade, sway

        /**
         * @brief Writes one vertex without sway.
         * @param[in] i      which of the new ones
         * @param[in] p      its place
         * @param[in] n      its normal
         * @param[in] col    its colour
         * @param[in] u      its first material value
         * @param[in] v      its second
         * @param[in] shade  its shade
         */
        void set( size_t i, Vector3 p, Vector3 n, Color col, float u, float v, float shade ) const;
    };

    /** @brief The arrays of a builder that is read while another one is written. */
    struct Source
    {
        const float         *__restrict m_pos;   ///< xyz
        const float         *__restrict m_nrm;   ///< normals
        const unsigned char *__restrict m_col;   ///< rgba
        const float         *__restrict m_uv;    ///< emissive, gloss
        const float         *__restrict m_uv2;   ///< shade, sway

        /**
         * @brief Looks at a builder's arrays.
         * @param[in] b  which (not the one written to)
         */
        explicit Source( const MeshBuilder &b )
            : m_pos( b.m_pos.data() ), m_nrm( b.m_nrm.data() ), m_col( b.m_col.data() ), m_uv( b.m_uv.data() ),
              m_uv2( b.m_uv2.data() )
        {
        }
    };

    /**
     * @brief Makes room for more vertices at the end.
     * @param[in] n  how many
     * @return where they go
     */
    Out grow( size_t n );

    std::vector<std::pair<size_t, size_t>> m_stood;   ///< vertex ranges (first, end) of the figures of stood()
    std::shared_ptr<const MeshBuilder>     m_afar;    ///< what takes their places from afar
};

}   // namespace sunstreak
