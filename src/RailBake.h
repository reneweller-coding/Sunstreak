/**
 * @file RailBake.h
 * @brief A ground line beside the road (Train.h) as the world's chunks build it: the ballast bed with its sleepers and
 *        rails, the girder where the land falls away, the masts and wires, signals, huts and kilometre posts, the tunnel
 *        mouths and the grown-over mounds it comes out of and goes into.
 * @author Rene Weller
 */
#pragma once

#include "MeshBuilder.h"
#include "Train.h"

#include <functional>

namespace sunstreak
{

/** @brief What a segment's piece of a ground line is built with. */
struct RailBakeSite
{
    const Track       *m_track = nullptr;   ///< the road
    const RailStretch *m_line = nullptr;    ///< the line
    long               m_j = 0;             ///< the segment
    /** A point of the cross-section of segment j at a lateral offset, h over the road's plane there. */
    std::function<Vector3( long, float, float )> m_at;
    /** The land's height (as drawn) there, over the road's plane. */
    std::function<float( long, float )> m_land;
    Color        m_green = {};          ///< the land's colour, for the mounds
    MeshBuilder *m_props = nullptr;     ///< what is seen from far
    MeshBuilder *m_near = nullptr;      ///< what only up close (sleepers)
};

/**
 * @brief Adds a segment's piece of a ground line (nothing for a segment it does not reach).
 * @param[in] site  the segment and where to
 */
void bakeRailSegment( const RailBakeSite &site );

}   // namespace sunstreak
