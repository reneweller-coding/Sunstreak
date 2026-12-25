/**
 * @file Relief.h
 * @brief A canyon to drive along and rock walls beside a valley road: the place words "gorge" and "cliffs".
 *
 * The land rows beside the road (Fields.h) are too coarse for a cliff, so a relief is a mesh of its own. It begins where
 * the rows are cut off (at the gorge's rim or at the foot of the wall) and is laid along a smoothed centre line, so that
 * it does not fold over itself on the inside of bends. What it looks like at a segment depends on the seed, the segment
 * and the side only, so neighbouring chunks meet exactly.
 *
 * @author Rene Weller
 */
#pragma once

#include <raylib.h>

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace sunstreak
{

class Track;
class MeshBuilder;
struct Vec3d;

/** @brief What stands (or drops) beside the road. */
enum class ReliefE : uint8_t
{
    NONE,     ///< the ordinary land
    GORGE,    ///< a canyon: the land ends at a rim and falls in terraces
    CLIFFS,   ///< a rock wall along the valley
};

/** @brief The kind of rock of a wall. */
enum class CliffE : uint8_t
{
    GRANITE,     ///< smooth sheer faces, domes and spires, ledges with trees
    STRATA,      ///< bands of colour, terraces, alcoves
    BASALT,      ///< columns, green shelves
    LIMESTONE,   ///< grey, with scrub
    ICE,         ///< blue, broken
    JUNGLE,      ///< green, with bare streaks
};

constexpr int   ReliefColours = 4;       ///< colours of a gorge's strata at most
constexpr float ReliefFar = 700.0f;      ///< the last land row's distance beyond the shoulder (LandOffsets' last)
constexpr long  ReliefFade = 30;         ///< segments over which a relief rises and sinks (150 m)
constexpr long  ReliefAhead = 140;       ///< segments of road that must be known beyond one whose relief is laid

/** @brief The relief of one side of a place (the words "gorge" and "cliffs" of its block). */
struct ReliefSide
{
    ReliefE m_type = ReliefE::NONE;          ///< none, gorge or cliffs
    CliffE  m_style = CliffE::GRANITE;       ///< cliffs: the rock
    float   m_start = 0.0f;                  ///< metres beyond the shoulder to the rim or to the wall's foot
    float   m_height = 0.0f;                 ///< the gorge's depth or the wall's height (m)
    float   m_width = 0.0f;                  ///< gorge: from this rim to the far one (m)
    int     m_steps = 0;                     ///< gorge: terraces
    int     m_colours = 0;                   ///< how many of m_colour are set
    Color   m_colour[ReliefColours] = {};    ///< the strata, from the top
    bool    m_river = false;                 ///< gorge: water on the floor
    Color   m_water = {};                    ///< its colour
    float   m_gap = 0.0f;                    ///< cliffs: 0..1 of the way the wall is lower or open
    float   m_falls = 0.0f;                  ///< cliffs: 0..1 chance per 500 m of a waterfall
};

/** @brief The relief at one segment and side. */
struct ReliefAt
{
    const ReliefSide *m_side = nullptr;   ///< nullptr: none
    float             m_f = 0.0f;         ///< 0..1 how much of it stands there (it fades in and out)
};

/**
 * @brief Reads the words of a "gorge" or "cliffs" step: SIDE EDGE DEPTH WIDTH STEPS C1 C2 [C3 [C4]] [river RRGGBB], or
 *        SIDE FOOT HEIGHT STYLE C1 C2 [gap G] [falls F].
 * @param[in]     type   gorge or cliffs
 * @param[in]     words  the step's words
 * @param[in,out] out    the two sides of the place (left, right); only those the step names change
 * @return false for a wrong line
 */
bool parseRelief( ReliefE type, const std::vector<std::string> &words, ReliefSide ( &out )[2] );

/**
 * @brief While one lives, reliefAt() keeps what it found, on this thread. Only for a stretch of work during which the
 *        road asked about does not change: the baking of one chunk.
 */
class ReliefMemo
{
public:
    ReliefMemo();    ///< begins with nothing kept
    ~ReliefMemo();   ///< ends the keeping
    ReliefMemo( const ReliefMemo & ) = delete;
    ReliefMemo &operator=( const ReliefMemo & ) = delete;
};

/**
 * @brief The relief at a segment and side: none in a tunnel, on a bridge, at a fork, at sea, in a town or a pass's
 *        hairpins, fading out towards those and towards the next place.
 * @param[in] track  the road
 * @param[in] index  the segment
 * @param[in] s      0 left, 1 right
 * @return it
 */
ReliefAt reliefAt( const Track &track, long index, int s );

/**
 * @brief How far beyond the shoulder the ordinary land still lies where a relief stands.
 * @param[in] at  the relief there
 * @return metres (ReliefFar: all of it)
 */
float reliefClip( const ReliefAt &at );

/**
 * @brief Whether something beside the road would stand over the gorge or in the rock.
 * @param[in] track    the road
 * @param[in] index    the segment
 * @param[in] lateral  signed metres from the centre line
 * @param[in] edge     from the centre to the shoulder's outer edge
 * @param[in] radius   how far it reaches from there
 * @return true if it must stay away
 */
bool reliefTakes( const Track &track, long index, float lateral, float edge, float radius = 0.0f );

/**
 * @brief The ground's height beside the road with the relief in it.
 * @param[in] track  the road
 * @param[in] index  the segment
 * @param[in] s      0 left, 1 right
 * @param[in] a      metres beyond the shoulder
 * @param[in] plain  the height without the relief (above the road there)
 * @return the height (above the road there)
 */
float reliefHeight( const Track &track, long index, int s, float a, float plain );

/** @brief What the relief's mesh asks of the baker. */
struct ReliefLand
{
    std::function<float( long, int, float )>        m_plain;    ///< (segment, side 0/1, metres beyond the shoulder) height without relief
    std::function<Color( long, int, float, float )> m_colour;   ///< (segment, side, metres beyond, height over the origin) land colour
    std::function<Vector2( long )>                  m_trees;    ///< (segment) the place's trees: how dense, and the share of conifers
};

/**
 * @brief Where a point of the relief lies on the map (its height comes from the profile): near the start on the road's
 *        own cross-section, further out on the smoothed centre line, drawn in on the inside of bends.
 * @param[in] track   the road
 * @param[in] index   the segment
 * @param[in] s       0 left, 1 right
 * @param[in] a       metres beyond the shoulder
 * @param[in] origin  what the result is relative to
 * @return the point, its height that of the road at the segment
 */
Vector3 reliefPoint( const Track &track, long index, int s, float a, const Vec3d &origin );

/**
 * @brief Lays the relief of a chunk, both sides.
 * @param[in]     track   the road, known ReliefAhead segments beyond the chunk
 * @param[in]     first   the chunk's first segment (even)
 * @param[in]     count   its segments (even)
 * @param[in]     origin  what the meshes are relative to
 * @param[in]     land    the land round it
 * @param[in,out] ground  the rock, the floor, the river
 * @param[in,out] props   the wall at a near rim, trees on ledges, waterfalls
 */
void reliefBake( const Track &track, long first, long count, const Vec3d &origin, const ReliefLand &land,
                 MeshBuilder &ground, MeshBuilder &props );

}   // namespace sunstreak
