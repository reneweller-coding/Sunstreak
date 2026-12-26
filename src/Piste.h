/**
 * @file Piste.h
 * @brief The roads of Antarctica: a groomed track of packed snow between two rows of small flags on bamboo canes
 *        (the word "piste" of a place), and what stands beside it.
 * @author Rene Weller
 */
#pragma once

#include "Biome.h"
#include "MeshBuilder.h"

#include <functional>
#include <vector>

namespace sunstreak
{

constexpr int PisteFlagEvery = 10;   ///< segments between two pairs of flags (50 m)
constexpr int PisteItemEvery = 11;   ///< segments of road with one large thing beside it (50 to 60 m)

/**
 * @brief Tyre grip on a track (1 dry asphalt): packed snow holds a little better than snow lying on asphalt.
 * @param[in] kind  what the track lies on
 * @return the factor
 */
float pisteGrip( PisteE kind );

/**
 * @brief Clears a place of all that belongs to a road and a settled land, once its data is read.
 * @param[in,out] d  the place (nothing is done unless it has "piste")
 */
void pisteDefaults( BiomeDef &d );

/**
 * @brief Turns a place's surface into the track's: the road packed snow without markings, the verge its soft banks.
 * @param[in,out] s     the colours
 * @param[in]     kind  what the track lies on
 */
void pisteSurface( Surface &s, PisteE kind );

/**
 * @brief The colour of a patch of land beside a track: blue in the hollows of the snow, snow patches on dark ground.
 * @param[in] c     the colour the place gives it
 * @param[in] kind  what the track lies on
 * @param[in] seed  the run's seed
 * @param[in] j     the segment
 * @param[in] band  the land's band, counted from the road, negative on the left
 * @return the colour
 */
Color pisteLandTone( Color c, PisteE kind, uint64_t seed, long j, int band );

/**
 * @brief The colour of one corner of the land on the islands, where snow and stone lie in patches of 4 to 12 m.
 * @param[in] stone  the bare ground's colour
 * @param[in] seed   the run's seed
 * @param[in] x      the corner's place in the world (m), east
 * @param[in] z      and south
 * @param[in] snowy  more snow above 0 (hollows, beside the track), more stone below (ridges, slopes)
 * @return the colour
 */
Color pisteMixedTone( Color stone, uint64_t seed, double x, double z, float snowy );

/** @brief One segment of a track to be built. */
struct PisteSite
{
    long     m_j = 0;               ///< the segment
    uint64_t m_seed = 0;            ///< the run's seed
    int      m_place = 0;           ///< the place's number: each has its own order of things
    PisteE   m_kind = PisteE::SNOW; ///< what it lies on
    float    m_hwA = 4.0f;          ///< half the road's width at its start
    float    m_hwB = 4.0f;          ///< and at its end
    float    m_heading = 0.0f;      ///< the road's heading (rad), for the wind's ridges
    bool     m_tall[2] = {};        ///< a high bank left and right (where a rail keeps the car off the water)
    bool     m_land[2] = { true, true };   ///< dry land left and right: banks, ridges and things may stand there
    bool     m_flags = true;        ///< flags may stand here
    bool     m_things = true;       ///< and the small things beside the way
    std::function<Vector3( float t, float l, float h )> m_road;               ///< a point on the road's plane
    std::function<Vector3( float along, float l, float lift )> m_ground;      ///< a point on the land, along from the start
    std::function<void( float along, float l, float radius )> m_solid;        ///< something to run into
    std::function<void( float along, float l, float high )> m_seen;           ///< says that a thing stands there
    MeshBuilder *m_floor = nullptr; ///< what lies flat
    MeshBuilder *m_props = nullptr; ///< what stands
    MeshBuilder *m_near = nullptr;  ///< the large things beside the way, up close
    MeshBuilder *m_far = nullptr;   ///< and their light copies for far off
};

/**
 * @brief Builds what a segment of a track has beyond its plain surface: the groomer's ribs and the ruts, the banks,
 *        the flags, the wind's ridges in the snow and now and then something beside the way.
 * @param[in] site  the segment
 */
void bakePiste( const PisteSite &site );

}   // namespace sunstreak
