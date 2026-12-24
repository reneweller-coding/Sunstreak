/**
 * @file Flora.h
 * @brief Which trees and bushes grow where (data/flora.txt): a place names general props (PINE, BROADLEAF, BUSH), this
 *        says which species such a prop is there and what that species looks like through the year.
 * @author Rene Weller
 */
#pragma once

#include "Biome.h"
#include "MeshBuilder.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace sunstreak
{

/** @brief The forms crowns and whole plants are built in (Trees.cpp). */
enum class CrownE : uint8_t
{
    BALL,        ///< a round ball (maple)
    DOME,        ///< a broad dome (oak, mango)
    OVAL,        ///< a tall oval (lime)
    SPREAD,      ///< wide and irregular
    UMBRELLA,    ///< a high flat umbrella (rain tree)
    FLAT,        ///< a low flat layer (flame tree, umbrella thorn)
    VASE,        ///< narrow below, wide above (zelkova, jacaranda)
    OPEN,        ///< separate clumps with sky between (ash, gum)
    SLIM,        ///< slim and airy (birch)
    CLOUD,       ///< flat pads on bare limbs (black pine)
    WEEP,        ///< a dome with hanging twigs (willow)
    GNARL,       ///< short twisted trunk, low crown (olive, argan)
    BOTTLE,      ///< swollen trunk, small crown
    BANYAN,      ///< wide, with aerial roots
    SHRUB,       ///< a bush
    COLUMN,      ///< a slim column (poplar, cypress)
    FIR,         ///< a full conifer
    SPIRE,       ///< a narrow conifer
    LARCH,       ///< an airy conifer
    SCOTS,       ///< a tall bare stem, the crown high and flat
    CEDAR,       ///< flat tiers
    ARAUCARIA,   ///< a candelabra of arms
    NORFOLK,     ///< many thin even tiers
    COCONUT,     ///< a leaning palm
    ROYAL,       ///< a straight pale column with a green shaft
    FANPALM,     ///< fan-shaped leaves
    OILPALM,     ///< a thick trunk, many long fronds
    DOUM,        ///< a forked palm
    ARECA,       ///< slim stems in a clump
    SAGUARO,     ///< a cactus with arms
    OCOTILLO,    ///< thin canes from one foot
    COUNT        ///< the number of forms
};

/** @brief How a species looks. */
struct FloraSpecies
{
    std::string m_name;                           ///< as data/flora.txt names it
    CrownE      m_form = CrownE::BALL;            ///< its shape
    float       m_height = 8.0f;                  ///< metres
    float       m_width = 5.0f;                   ///< of the crown, metres
    float       m_trunk = 2.5f;                   ///< height of the bare trunk, metres
    Color       m_bark{ 98, 76, 58, 255 };        ///< its bark
    Color       m_patch{ 98, 76, 58, 255 };       ///< patches of the bark (the same: plain)
    Color       m_leaf{ 70, 120, 50, 255 };       ///< its leaves or needles
    Color       m_turn{ 0, 0, 0, 0 };             ///< their autumn colour (alpha 0: the season's usual one)
    bool        m_evergreen = false;              ///< never turns and never bares
    Color       m_bloom{ 0, 0, 0, 0 };            ///< the whole crown in blossom (alpha 0: none)
    uint16_t    m_bloomMonths = 0;                ///< when, bit 0 January (as north of the equator)
    Color       m_dots{ 0, 0, 0, 0 };             ///< spots in the crown: candles, flowers, fruit (alpha 0: none)
    uint16_t    m_dotMonths = 0;                  ///< when
    bool        m_moss = false;                   ///< the spots hang down as long strands (moss)
};

/**
 * @brief The species of data/flora.txt.
 * @return them
 */
const std::vector<FloraSpecies> &floraSpecies();

/** @brief What lies and grows under the trees, and what climbs on them ("floor" lines of data/flora.txt). */
enum class FloorE
{
    FERN,           ///< fern clumps
    BILBERRY,       ///< low bushes of the northern wood
    BAMBOO_GRASS,   ///< Japan's dwarf bamboo
    PALMETTO,       ///< fan leaves of the American South
    BROADLEAF,      ///< big leaves of the rainforest
    BRACKEN,        ///< tall pale fern
    FALLEN_LOG,     ///< a trunk lying
    LOG_STACK,      ///< cut logs piled at the road
    YOUNG_ROWS,     ///< a young plantation in rows
    HIGH_SEAT,      ///< a hunter's high seat
    STUMP,          ///< a stump
    IVY,            ///< ivy up the trunks
    KUDZU,          ///< kudzu draped over everything
    LIANA,          ///< lianas and epiphytes
    COUNT           ///< the number of kinds
};

/** @brief A place's share of each FloorE (0: none). */
struct FloraFloor
{
    float m_share[static_cast<int>( FloorE::COUNT )] = {};   ///< 0..1 by kind

    /** @brief One share. @param[in] f the kind @return 0..1 */
    float operator[]( FloorE f ) const { return m_share[static_cast<int>( f )]; }
};

/**
 * @brief What a place's woods have under and on their trees.
 * @param[in] place  the place
 * @return the shares
 */
const FloraFloor &floraFloor( const BiomeDef &place );

/** @brief A carpet of flowers on the open land ("bloom" lines of data/flora.txt). */
struct FloraCarpet
{
    Color    m_colour{};      ///< the flowers
    uint16_t m_months = 0;    ///< calendar months, bit 0 January
    float    m_cover = 0.0f;  ///< share of the ground's patches
    bool     m_trees = false; ///< only under tree crowns
};

/**
 * @brief The carpets of a place.
 * @param[in] place  the place
 * @return them (often none)
 */
const std::vector<FloraCarpet> &floraCarpets( const BiomeDef &place );

/** @brief An avenue of one species along the country road (an "avenue" line of data/flora.txt). */
struct FloraAvenue
{
    int   m_species = -1;    ///< index into floraSpecies()
    int   m_every = 3;       ///< segments from tree to tree
    float m_chance = 0.0f;   ///< share of the road's stretches that have it
};

/**
 * @brief The avenues of a place.
 * @param[in] place  the place
 * @return them (often none)
 */
const std::vector<FloraAvenue> &floraAvenues( const BiomeDef &place );

/**
 * @brief The species of a name.
 * @param[in] name  as the data file writes it
 * @return its number, or -1
 */
int floraByName( const std::string &name );

/**
 * @brief How many lines of data/flora.txt were wrong.
 * @return the count
 */
int floraErrors();

/**
 * @brief Whether a species is named by any line that puts it somewhere.
 * @param[in] species  its number
 * @return true if it is
 */
bool floraPlanted( int species );

/**
 * @brief What a prop can be at a place.
 * @param[in] place  the place
 * @param[in] prop   the prop its rules name
 * @return species and the sum of the shares up to each (empty: the prop stays what it is)
 */
const std::vector<std::pair<int, float>> &floraAt( const BiomeDef &place, PropKindE prop );

/**
 * @brief One species of a place's prop by its share.
 * @param[in] place  the place
 * @param[in] prop   the prop
 * @param[in] roll   0..1
 * @return its number, or -1
 */
int floraPick( const BiomeDef &place, PropKindE prop, float roll );

/**
 * @brief Whether a species stands in blossom.
 * @param[in] species  the species
 * @param[in] month    0..11 by the calendar
 * @param[in] place    where (south of the equator the months are shifted)
 * @return true if it does
 */
bool floraBlooms( const FloraSpecies &species, int month, const BiomeDef &place );

/**
 * @brief Whether the land of a place is white with snow (or salt) all year: nothing flowers on it.
 * @param[in] place  the place
 * @return true if so
 */
bool floraWhiteGround( const BiomeDef &place );

/**
 * @brief A month as the northern hemisphere counts the seasons: six months on for places south of the equator.
 * @param[in] month  0..11
 * @param[in] place  the place
 * @return 0..11
 */
int floraLocalMonth( int month, const BiomeDef &place );

/**
 * @brief The colours of a species at a place and time.
 * @param[in]     species  the species
 * @param[in]     month    0..11 by the calendar
 * @param[in]     place    where
 * @param[in,out] look     the season; autumn, bare and spring are taken out, they are in the colours
 * @param[in]     pick     0..1 this plant's own shade
 * @param[out]    keys     leaves, flowers or fruit, white
 */
void floraColours( const FloraSpecies &species, int month, const BiomeDef &place, SeasonLook &look, float pick, Color keys[3] );

}   // namespace sunstreak
