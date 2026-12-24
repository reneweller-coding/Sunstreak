/**
 * @file FarmPlace.h
 * @brief What stands on the farmland (data/farm.txt): greenhouses, hop poles, farmsteads and the small things of the
 *        fields, placed by the field (Fields.h) and baked into the world's chunks.
 * @author Rene Weller
 */
#pragma once

#include "Fields.h"
#include "Season.h"

#include <cstdint>
#include <string>
#include <vector>

namespace sunstreak
{

class Models;
class Track;
struct BakedChunk;

/** @brief How a shape lies on its field. */
enum class FarmSpotE : uint8_t
{
    COVER,     ///< the field is this: tiled over it, no crop beneath
    YARD,      ///< a farmstead: once, the field's crop gone
    ROWS,      ///< tiled along the field's front, over its crop (hop poles)
    EDGE,      ///< once at the field's near edge
    SCATTER    ///< once inside the field
};

/** @brief One line of data/farm.txt. */
struct FarmLine
{
    std::string              m_shape;                        ///< the data shape
    Where                    m_where;                        ///< where it stands
    uint16_t                 m_months = 0;                   ///< bits, January first
    std::vector<std::string> m_crops;                        ///< the field's crop looks it goes with (none: any)
    float                    m_chance = 0.0f;                ///< the share of such fields that have it
    FarmSpotE                m_spot = FarmSpotE::EDGE;       ///< how it lies
};

/**
 * @brief The lines of data/farm.txt, read again after a reload.
 * @return them
 */
const std::vector<FarmLine> &farmLines();

/**
 * @brief How many lines of data/farm.txt were wrong.
 * @return the count
 */
int farmErrors();

/**
 * @brief Of a field's lines of one kind, the one that gets it by chance, or none.
 * @param[in] place  the place
 * @param[in] field  the field
 * @param[in] big    true: COVER, YARD and ROWS (one at most takes the field), false: the small things
 * @return the line, or nullptr
 */
const FarmLine *farmFor( const PlaceIs &place, const Field &field, bool big );

/**
 * @brief How high the land lies at a lateral offset, as its rows are drawn, relative to the road's middle there.
 * @param[in] track    the road
 * @param[in] segment  the segment
 * @param[in] lateral  signed metres from the centre line
 * @return metres above the segment's position
 */
float farmLift( const Track &track, long segment, float lateral );

/**
 * @brief Bakes what stands on the fields of a chunk into its scenery.
 * @param[in]     track    the road
 * @param[in]     seasons  how the seasons run
 * @param[in]     models   the landmarks' models
 * @param[in,out] c        the chunk
 */
void placeFarm( const Track &track, const SeasonClock &seasons, const Models &models, BakedChunk &c );

}   // namespace sunstreak
