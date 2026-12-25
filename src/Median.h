/**
 * @file Median.h
 * @brief What stands between the two carriageways of a divided road: rails, walls, hedges, cables, islands.
 * @author Rene Weller
 */
#pragma once

#include "Biome.h"
#include "MeshBuilder.h"
#include "Models.h"
#include "Season.h"

#include <cstdint>
#include <functional>

namespace sunstreak
{

/** @brief One 5 m piece of the strip between two carriageways, as the baker sees it. */
struct MedianSite
{
    long            m_j = 0;                  ///< the segment
    uint64_t        m_seed = 0;               ///< the track's seed
    MedianE         m_kind = MedianE::NONE;   ///< what stands on it
    float           m_half = 0.0f;            ///< half the strip's width (m)
    bool            m_begins = false;         ///< it begins here: a crash cushion or a striped nose
    bool            m_ends = false;           ///< and ends here
    bool            m_open = false;           ///< a crossing leads through: nothing stands here
    bool            m_trees = true;           ///< nothing is in the way of a tree here (no gantry)
    bool            m_snow = false;           ///< snow lies on what stands there
    Color           m_kerb[2] = {};           ///< the kerb stones, by turns
    SeasonLook      m_season{};               ///< what the season does here
    int             m_month = 5;              ///< 0..11 by the calendar
    const BiomeDef *m_place = nullptr;        ///< the place (its trees)

    /** @brief A point over the road: a share t of the way to the next segment, a lateral offset, a height. */
    std::function<Vector3( float t, float lateral, float height )> m_at;
};

/**
 * @brief What stands there where the road runs on a bridge, in a tunnel or under a gallery: nothing that grows.
 * @param[in] kind      what the place has
 * @param[in] enclosed  whether the road is on such a structure here
 * @return the kind to build
 */
MedianE medianShown( MedianE kind, bool enclosed );

/**
 * @brief The ground of the strip under what stands there.
 * @param[in] kind    what stands there
 * @param[in] paved   the colour of paving
 * @param[in] grass   the colour of the land beside the road
 * @return the colour
 */
Color medianGround( MedianE kind, Color paved, Color grass );

/**
 * @brief Puts up one segment of what stands between the carriageways.
 * @param[in]     site    the segment
 * @param[in]     models  the props (palms)
 * @param[in,out] props   the mesh the barrier goes into
 * @param[in,out] near    the trees close by
 * @param[in,out] far     and from afar
 */
void bakeMedian( const MedianSite &site, const Models &models, MeshBuilder &props, MeshBuilder &near, MeshBuilder &far );

}   // namespace sunstreak
