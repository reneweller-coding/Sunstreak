/**
 * @file PisteThings.h
 * @brief What stands beside the tracks of Antarctica: tents, sledges, markers, ice, ridges of snow, boulders.
 * @author Rene Weller
 */
#pragma once

#include "MeshBuilder.h"

#include <cstdint>

namespace sunstreak
{

/** @brief A kind of thing beside a track. */
enum class PisteThingE : uint8_t
{
    DOME_TENT,      ///< a round tent behind a low wall of snow blocks
    PYRAMID_TENT,   ///< the four-sided research tent
    SLEDGE,         ///< a loaded sledge
    DRUMS,          ///< fuel drums
    MAST,           ///< a weather mast
    MARKER,         ///< a tall flag with two short ones
    ICE,            ///< boulders of blue ice
    PRESSURE,       ///< slabs of a pressure ridge
    SASTRUGI,       ///< a group of snow ridges cut by the wind
    CARRIER,        ///< a parked snow carrier
    GENERATOR,      ///< a small wind generator
    BOULDER,        ///< rocks hollowed by the wind (bare ground)
    GAUGE,          ///< a stream gauge (bare ground)
    COUNT           ///< how many kinds
};

/** @brief What a built thing takes up. */
struct PisteThingSize
{
    float m_high = 1.0f;    ///< how high it is (m)
    float m_solid = 1.0f;   ///< the radius one runs into (m)
};

/**
 * @brief Builds one thing in its own frame: +x away from the track, +y up, +z along the road, its foot at the origin.
 * @param[out] m        where it goes
 * @param[in]  kind     which
 * @param[in]  h        what varies
 * @param[in]  farAway  the light form for far off (a fifth of the triangles)
 * @return its height and the radius to run into
 */
PisteThingSize buildPisteThing( MeshBuilder &m, PisteThingE kind, uint64_t h, bool farAway );

/**
 * @brief Which kind stands at a slot of the road: never the same twice in a row, or none (a stretch of plain white).
 * @param[in] key    the run's seed and the place, hashed together
 * @param[in] slot   the slot along the road
 * @param[in] bare   on bare ground, without snow and ice
 * @return the kind, COUNT for none
 */
PisteThingE pisteThingAt( uint64_t key, long slot, bool bare );

}   // namespace sunstreak
