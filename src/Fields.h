/**
 * @file Fields.h
 * @brief The farmland beside the road: which fields lie where (data/fields.txt). A field is a block of the land's rows:
 *        some segments along the road, some bands away from it. The same answer comes from every segment of it and from
 *        every chunk, for it follows from the seed, the stage and the side alone. What grows on it is a line of
 *        data/crops.txt (Verge.h); the baker (World.cpp) draws it, and whoever puts things on the fields (machines,
 *        poles, barns) asks fieldAt() where they are.
 *
 * @author Rene Weller
 */
#pragma once

#include "Biome.h"
#include "Where.h"

#include <cstdint>
#include <vector>

namespace sunstreak
{

class Track;
struct SeasonClock;
struct PlantLine;
struct FarmLine;

/** @brief The land's rows: metres beyond the shoulder's edge, closer where the slopes bend, the last on the horizon. */
constexpr float LandOffsets[] = { 0.0f, 6.0f, 15.0f, 28.0f, 44.0f, 64.0f, 95.0f, 150.0f, 240.0f, 420.0f, 700.0f };
/** @brief Hops (the crop look "hops") stand in rows 5.5 m high that run away from the road, one in the middle of every
 *  segment of the field: the poles and wires belong along them. */
constexpr float HopRowAt = 0.5f;      ///< where along its segment a row stands (0..1)
constexpr int   FieldFirstBand = 1;   ///< band k lies between LandOffsets[k] and [k + 1]; the first is the verge's
constexpr int   FieldLastBand = 9;    ///< the last band a field may reach (its far side is LandOffsets[10])
constexpr int   FieldBehindLine = 6;  ///< the first band behind a ground line (the land's rows lie closer there: LineField)
constexpr int   FieldBehindViaduct = 3;   ///< and behind a fast train's viaduct
constexpr float LineField = 45.0f;    ///< how deep that first band behind a ground line is (m)

/** @brief How the fields of a place lie. */
enum class FieldLayoutE : uint8_t
{
    OPEN,        ///< plain blocks
    STRIPS,      ///< narrow ones running away from the road
    PATCHWORK,   ///< small plots, each its own crop
    HEDGED,      ///< blocks between hedges or walls
    POLDER,      ///< long plots between ditches
    PADDIES,     ///< flooded rice
    TERRACES,    ///< level steps on a slope
    GIANT,       ///< the very large ones of the plains
    PIVOT,       ///< watered circles
    OASIS,       ///< small watered plots under palms
    ALPINE       ///< mountain meadows
};

/** @brief What bounds a field. */
enum class FieldEdgeE : uint8_t
{
    NONE,    ///< nothing
    HEDGE,   ///< a hedge
    WALL,    ///< a dry stone wall
    DITCH,   ///< a ditch with water
    BUND,    ///< a low earth bank
    TRACK,   ///< a field track
    TREES,   ///< a row of trees
    FENCE    ///< a fence
};

/** @brief One line of data/fields.txt. */
struct FieldRule
{
    Where        m_where;                            ///< where it belongs
    FieldLayoutE m_layout = FieldLayoutE::OPEN;      ///< how they lie
    float        m_length[2] = { 100.0f, 200.0f };   ///< metres along the road, from and to
    float        m_depth[2] = { 100.0f, 200.0f };    ///< metres away from it
    float        m_share = 0.4f;                     ///< 0..1 of the land
    FieldEdgeE   m_edge = FieldEdgeE::NONE;          ///< what bounds them
};

/** @brief One field. */
struct Field
{
    long             m_first = 0;                    ///< its first segment
    long             m_last = 0;                     ///< and its last
    int              m_band0 = 1;                    ///< its first band
    int              m_band1 = 1;                    ///< and its last
    int              m_front = 1;                    ///< the band its road side lies on here (behind a railway not m_band0)
    FieldLayoutE     m_layout = FieldLayoutE::OPEN;  ///< how the fields lie here
    FieldEdgeE       m_edge = FieldEdgeE::NONE;      ///< what bounds it
    const PlantLine *m_crop = nullptr;               ///< what grows on it (nullptr: none of the table's crops)
    int              m_month = 0;                    ///< the month it is seen in, 0..11
    uint64_t         m_hash = 0;                     ///< a number of its own, for what varies
    const FieldRule *m_rule = nullptr;               ///< the line it comes from
    const FarmLine  *m_farm = nullptr;               ///< what takes it (data/farm.txt: greenhouses, a yard, hop poles)
    int              m_side = 1;                     ///< -1 left of the road, 1 right
    bool             m_wildHedge = false;            ///< its hedges grow wild and blossom (fieldWildHedges())
    bool             m_behindLine = false;           ///< it begins behind a ground line: its crop stands on FieldBehindLine
};

/**
 * @brief Whether a place's hedges grow wild with blossom in them (Ireland, Brittany) instead of being clipped.
 * @param[in] place  the place
 * @return true if so
 */
bool fieldWildHedges( const PlaceIs &place );

/**
 * @brief The field a spot belongs to.
 * @param[in]  track    the road
 * @param[in]  seasons  how the seasons run (the crop is that of the month at the field's first segment)
 * @param[in]  seed     the world's seed
 * @param[in]  segment  the segment
 * @param[in]  side     -1 left, 1 right
 * @param[in]  band     the land's band (FieldFirstBand..FieldLastBand)
 * @param[out] out      the field
 * @return false where there is none: the verge, towns, villages' plots, bridges, tunnels, galleries, forks, crossings,
 *         beside a viaduct or a runway, in the sea, above the tree line, on steep faces, in wild places, between fields
 */
bool fieldAt( const Track &track, const SeasonClock &seasons, uint64_t seed, long segment, int side, int band, Field &out );

/**
 * @brief Whether something is grown or built on a field that wild flowers would stand in: any crop but a meadow, a farm.
 * @param[in] field  the field
 * @return true if it is (false too where there is no field)
 */
bool fieldTaken( const Field &field );

/**
 * @brief The line of data/fields.txt that rules a place.
 * @param[in] place  the place
 * @return it (nullptr: none)
 */
const FieldRule *fieldRule( const PlaceIs &place );

/**
 * @brief Whether a place has no farmland (a "wild" line).
 * @param[in] place  the place
 * @return true if it is wild
 */
bool fieldWild( const PlaceIs &place );

/**
 * @brief How many lines of data/fields.txt were wrong.
 * @return the count
 */
int fieldErrors();

/**
 * @brief Whether a place builds houses on plots (World.cpp, which knows the kinds of buildings).
 * @param[in] place  the place
 * @return true if it does
 */
bool placeHasHouses( const BiomeDef &place );

/**
 * @brief How much of a place's scattered props are trees (World.cpp).
 * @param[in] place  the place
 * @return the sum of their chances
 */
float placeTreeShare( const BiomeDef &place );

/**
 * @brief How many trees a place must strew (its chances added up) to grow a wood: fewer in a park that is one.
 * @param[in] place  the place
 * @return the share
 */
float woodShare( const BiomeDef &place );

/**
 * @brief How close the wood comes to the road on a side: in the wooded places it closes in along nearly half of the
 *        way, some 400 m at a time, else it stands well back. No field, farm or loose house lies on such a stretch; near a
 *        village the land stays open.
 * @param[in] place  the place
 * @param[in] seed   the track's seed
 * @param[in] j      the segment
 * @param[in] side   -1 left, 1 right
 * @return 0 (the land is open) .. 1 (the wood stands at the roadside)
 */
float woodClose( const BiomeDef &place, uint64_t seed, long j, int side );

/**
 * @brief Where the trees end on a place's mountains (World.cpp).
 * @param[in] place  the place
 * @return metres above the sea (very high: nowhere)
 */
float placeTreeLine( BiomeE place );

/**
 * @brief Where snow lies on a place's mountains all year (World.cpp): about 4900 m in the tropics, 80 m lower for each degree of
 *        latitude beyond 20, down to the sea near the poles; in winter far lower. Where the place's own climate is
 *        known it has the last word: no snow by a road whose summers are warm (Tibet), and in winter only as much as
 *        falls and stays (the dry, mild winters of the Altiplano leave the land brown).
 * @param[in] place   the place
 * @param[in] winter  0..1 how deep in winter it is
 * @return metres above the sea (very high for the places off the map)
 */
float placeSnowLine( BiomeE place, float winter );

}   // namespace sunstreak
