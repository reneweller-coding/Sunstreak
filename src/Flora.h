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
 * @brief The colours of a species in a month and season: key A its leaves (turned, bare or in blossom), key B its spots.
 *        What is taken into the colour is taken out of the look, so that MeshBuilder::append() does not do it again.
 * @param[in]     species  which
 * @param[in]     month    0..11, the calendar's
 * @param[in]     place    where (south of the equator the months are half a year round)
 * @param[in,out] look     the season; its autumn, bare and spring are zeroed, its snow stays
 * @param[in]     pick     0..1 this one tree's own shade
 * @param[out]    keys     three key colours
 */
void floraColours( const FloraSpecies &species, int month, const BiomeDef &place, SeasonLook &look, float pick, Color keys[3] );

}   // namespace sunstreak
