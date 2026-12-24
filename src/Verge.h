/**
 * @file Verge.h
 * @brief The roadside's plants and crops: grass tufts and wild flowers in the strip beyond the shoulder, the crop of the
 *        country and the season on the fields near the road, reeds, lilies, lotus and papyrus at fresh water, bales and
 *        haystacks on the stubble. What grows where and when is data (data/verge.txt, data/crops.txt); this file reads
 *        it, builds the small shapes and scatters them. The baker (World.cpp) bakes all of it into the chunk meshes; none
 *        of it is solid.
 *
 * @author Rene Weller
 */
#pragma once

#include "Biome.h"
#include "Life.h"
#include "MeshBuilder.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace sunstreak
{

constexpr int   VergeMaxPlants = 300;     ///< plants (tufts, flowers, reeds, single crop plants) one chunk bakes at most
constexpr int   VergeMaxGrove = 36;       ///< trees of groves (olives, oil palms, bananas) one chunk bakes at most
constexpr int   VergePerSegment = 11;     ///< plants of a full verge on one side of one 5 m segment
constexpr float VergeNear = 0.7f;         ///< metres beyond the shoulder's outer edge where the plants begin
constexpr float VergeReach = 10.0f;       ///< and where they end
constexpr float CropReach = 40.0f;        ///< fields nearer than this (beyond the shoulder) carry crops

/** @brief The families of shapes the plants are built in. */
enum class PlantShapeE : uint8_t
{
    TUFT,       ///< a fan of grass blades
    FLOWERS,    ///< a tuft with a few flower heads on stems
    SPIKE,      ///< a rosette of leaves and a tall spike of flowers (lupin, bluebonnet)
    MOUND,      ///< a low cone of colour (heather, lavender, broom, scrub)
    FERN,       ///< fronds rising and drooping
    LEAVES,     ///< a few broad leaves (rain forest)
    REEDS,      ///< tall thin blades by the water
    CATTAILS,   ///< reeds with brown heads
    PAD,        ///< water lily: flat pads, a flower
    LOTUS,      ///< big round pads and a tall pink flower
    UMBEL,      ///< papyrus: tall stems with a fan of thin rays on top
    PLUME,      ///< a tuft with tall feathery heads (pampas grass)
    PADS,       ///< round flat pads (prickly pear)
    CUSHION,    ///< a low round cushion of stiff spikes (spinifex)
    SEEDGRASS,  ///< tall pale grass with seed heads, all leaning one way
    CARPET,     ///< many small flowers close to the ground (bluebells, desert bloom)
    LITTER,     ///< fallen leaves or petals lying on the ground
    COUNT       ///< the number of shapes
};

/** @brief What a plant of the verge looks like (the built-in table; data/verge.txt names them). */
struct PlantLook
{
    const char *m_name;     ///< as the data file writes it
    PlantShapeE m_shape;    ///< the family
    Color       m_leaf;     ///< the body: blades, leaves, the mound
    Color       m_bloom;    ///< the flowers or the tips of the blades
    float       m_height;   ///< metres
    float       m_sway;     ///< how far the wind moves the top (see MeshBuilder::applySway)
};

/** @brief How a crop shows its plants along the road side of its field. */
enum class CropEdgeE : uint8_t
{
    NONE,         ///< nothing (a low crop shows itself)
    STALKS,       ///< single tall stalks with cobs or heads (maize, millet, sorghum)
    SUNFLOWERS,   ///< single sunflowers
};

/** @brief What stands in the field besides the crop itself. */
enum class CropExtraE : uint8_t
{
    NONE,          ///< nothing
    OLIVES,        ///< a grove of olive trees
    OIL_PALMS,     ///< a plantation of oil palms
    BANANAS,       ///< a plantation of bananas
    ROUND_BALES,   ///< round bales on the stubble
    SQUARE_BALES,  ///< small square bales, stacked
    HAYSTACKS,     ///< conical haystacks on poles
    STRAW_STACKS,  ///< rice straw stacks
};

/** @brief How a crop fills its field (FieldDraw.cpp draws it). */
enum class CropFormE : uint8_t
{
    BLOCK,      ///< a dense crop with a broken top (grain, rape, maize, cane)
    ROWS,       ///< rounded rows (potatoes, beet, vines)
    CUSHIONS,   ///< rows of clipped bushes (tea)
    BEDS,       ///< heads in beds (cabbages, pumpkins)
    ORCHARD,    ///< round crowns in rows over mown grass
    PALMS,      ///< palms in rows
    FLOODED,    ///< water with rows of seedlings
    SHEAVES,    ///< stubble with sheaves
    BARE,       ///< ploughed land and stubble, and the ground under the groves
    MEADOW      ///< grass with flowers
};

/** @brief What a crop on a field looks like (the built-in table; data/crops.txt names them). */
struct CropLook
{
    const char *m_name;       ///< as the data file writes it
    Color       m_top;        ///< the colour seen from above
    Color       m_side;       ///< the colour of its flank
    Color       m_alt;        ///< a second colour: the rows of tulips take turns in four, other rows take it for the gaps
    float       m_height;     ///< metres
    float       m_pitch;      ///< metres from one row to the next (0: a solid block)
    CropEdgeE   m_edge;       ///< single plants along the road side
    CropExtraE  m_extra;      ///< what else stands there
    bool        m_tulips;     ///< the rows take four colours in turn
    CropFormE   m_form = CropFormE::BLOCK;   ///< how it fills its field
    bool        m_post = false;              ///< its rows stand on posts and wires
};

/** @brief One line of data/verge.txt or data/crops.txt: what grows where, when, and how much. */
struct PlantLine
{
    std::string m_name;        ///< what the line calls it (poppies, wheat)
    LifeScene   m_where;       ///< where it belongs (the words of data/life.txt: fleet, country, region, place, wet, above, below)
    uint16_t    m_months = 0;  ///< the months it stands, bit 0 January
    uint8_t     m_climates = 0;   ///< the climates it grows in, a bit per ClimateE (0: any)
    int         m_look = -1;   ///< the look (an index into the plant or crop table)
    bool        m_crop = false;   ///< the look is a crop's (data/crops.txt), not a plant's
    float       m_share = 0.1f;   ///< how much of the plants or of the fields it makes
};

/** @brief The lines that belong to one place and month. */
struct PlantChoice
{
    std::vector<const PlantLine *> m_lines;   ///< them
    std::vector<float>             m_weights;   ///< how likely each is picked: its share, more the more particular its words
    float                          m_total = 0.0f;   ///< their shares added up
};

/**
 * @brief The plant looks.
 * @return the table
 */
const std::vector<PlantLook> &plantLooks();

/**
 * @brief The crop looks.
 * @return the table
 */
const std::vector<CropLook> &cropLooks();

/**
 * @brief The lines of data/verge.txt.
 * @return them
 */
const std::vector<PlantLine> &vergeLines();

/**
 * @brief The lines of data/crops.txt.
 * @return them
 */
const std::vector<PlantLine> &cropLines();

/**
 * @brief How many lines of data/verge.txt were wrong.
 * @return the count
 */
int vergeErrors();

/**
 * @brief How many lines of data/crops.txt were wrong.
 * @return the count
 */
int cropErrors();

/**
 * @brief The month of a date.
 * @param[in] date  0..1 of the year (0: 1 January); below 0 is taken as today
 * @return 0 (January) to 11
 */
int monthOf( float date );

/**
 * @brief Whether a plant of a line grows at a place in a month.
 * @param[in] line   the line
 * @param[in] ctx    the place (its fleet, country, region, name, climate and altitude)
 * @param[in] month  0..11
 * @return true if it does
 */
bool plantBelongs( const PlantLine &line, const LifeContext &ctx, int month );

/**
 * @brief The plants of a table that grow at a place in a month.
 * @param[in] lines  the lines
 * @param[in] ctx    the place
 * @param[in] month  0..11
 * @param[in] water  true for the plants of fresh water (reeds, lilies), false for those of dry land
 * @return them, with their shares
 */
PlantChoice plantsFor( const std::vector<PlantLine> &lines, const LifeContext &ctx, int month, bool water );

/**
 * @brief One of the lines by its share.
 * @param[in] choice  what grows
 * @param[in] roll    0..1
 * @return a line, or nullptr where the shares do not add up to one and the roll lies beyond them
 */
const PlantLine *pickPlant( const PlantChoice &choice, float roll );

/**
 * @brief Whether a look of the plant table lives in the water.
 * @param[in] look  its index
 * @return true for reeds, cattails, lilies, lotus and papyrus
 */
bool plantInWater( int look );

/**
 * @brief Appends one plant.
 * @param[in,out] out    the mesh
 * @param[in]     look   the look (an index into plantLooks())
 * @param[in]     pos    where its foot stands
 * @param[in]     yaw    turned by this
 * @param[in]     scale  larger or smaller
 * @param[in]     seed   which of its variants
 * @param[in]     soil  the ground's colour for the feet of the blades (nullptr: the plant's own)
 */
void plantAppend( MeshBuilder &out, int look, Vector3 pos, float yaw, float scale, uint64_t seed, const Color *soil = nullptr );

/**
 * @brief Appends a single plant of a crop's road side (a stalk, a sunflower).
 * @param[in,out] out    the mesh
 * @param[in]     crop   the crop look
 * @param[in]     pos    where its foot stands
 * @param[in]     yaw    turned by this
 * @param[in]     seed   which variant
 */
void cropPlantAppend( MeshBuilder &out, const CropLook &crop, Vector3 pos, float yaw, uint64_t seed );

/**
 * @brief Appends what stands on a stubble field: a round bale, a stack of square ones, a haystack, a straw stack.
 * @param[in,out] out    the mesh
 * @param[in]     extra  which of them
 * @param[in]     pos    where it stands
 * @param[in]     yaw    turned by this
 * @param[in]     seed   which variant
 */
void baleAppend( MeshBuilder &out, CropExtraE extra, Vector3 pos, float yaw, uint64_t seed );

/** @brief One side of one segment, as the verge's plants see it. */
struct VergeCell
{
    uint64_t                                   m_seed = 1;       ///< what varies
    long                                       m_segment = 0;    ///< the segment (a number to hash with)
    float                                      m_length = 5.0f;  ///< its length (m)
    float                                      m_reach = VergeReach;   ///< the plants end this far beyond the shoulder
    Color                                      m_soil{};   ///< the ground's colour, where the blades of grass start (black: none given)
    PlantChoice                                m_choice;         ///< what grows here now
    std::function<bool( float, float )>        m_free;           ///< whether a spot (u metres along, d metres beyond the shoulder) is open ground
    std::function<Vector3( float, float )>     m_ground;         ///< the point on the ground there
};

/**
 * @brief Scatters the verge's plants over one side of one segment: more near the road than far from it, none where
 *        m_free says no, none nearer than VergeNear or beyond m_reach.
 * @param[in]     cell    the cell
 * @param[in,out] out     the mesh
 * @param[in]     budget  how many plants may still be placed
 * @return how many were
 */
int vergeScatter( const VergeCell &cell, MeshBuilder &out, int budget );

}   // namespace sunstreak
