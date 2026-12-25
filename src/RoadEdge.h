/**
 * @file RoadEdge.h
 * @brief What stands along a road's edge and how its tunnels begin, by country: guard rails, bridge parapets and tunnel
 *        mouths (data/roads.txt: "rail", "parapet", "portal"). Looks only: a car is turned away by each alike.
 * @author Rene Weller
 */
#pragma once

#include "MeshBuilder.h"

#include <cstdint>
#include <functional>

namespace sunstreak
{

/** @brief Kinds of guard rails and parapets. */
enum class GuardE : uint8_t
{
    NONE,         ///< no line in the data: the plain steel rail
    BEAM,         ///< a steel W-beam on posts
    DOUBLE,       ///< two beams, the lower one for riders who fall
    TUBE,         ///< round pipes on posts
    CABLE,        ///< wire ropes on slim posts
    WOOD,         ///< a timber beam on timber posts
    BOXBEAM,      ///< a square tube on low posts
    CONCRETE,     ///< a low wall of concrete
    STONES,       ///< single painted boundary stones
    WALL,         ///< a low stone wall
    BOLLARDS,     ///< painted posts in rings
    ROLLER,       ///< turning rollers on a post (South Korea)
    STEEL,        ///< an open steel railing (bridges)
    BALUSTRADE,   ///< a painted concrete balustrade (bridges)
    COUNT         ///< number of kinds
};

/** @brief Kinds of tunnel mouths. */
enum class PortalE : uint8_t
{
    CONCRETE,   ///< a flat concrete face with a bar
    ARCH,       ///< a masonry arch with a keystone and wing walls
    ROCK,       ///< raw rock without a face
    COLLAR,     ///< a slanted tube standing out of the slope
    PAINTED,    ///< a coloured, tiled band and an eave above the mouth
    TIMBER,     ///< a frame of logs and planks
    COUNT       ///< number of kinds
};

/** @brief The names of the kinds of rails as data/roads.txt writes them, in the order of GuardE ("-" for NONE). */
inline constexpr const char *GuardNames[] = { "-",      "BEAM",     "DOUBLE", "TUBE",     "CABLE",  "WOOD",
                                              "BOXBEAM", "CONCRETE", "STONES", "WALL",    "BOLLARDS", "ROLLER",
                                              "STEEL",  "BALUSTRADE" };
/** @brief The names of the kinds of tunnel mouths, in the order of PortalE. */
inline constexpr const char *PortalNames[] = { "CONCRETE", "ARCH", "ROCK", "COLLAR", "PAINTED", "TIMBER" };

static_assert( sizeof( GuardNames ) / sizeof( GuardNames[0] ) == static_cast<size_t>( GuardE::COUNT ) );
static_assert( sizeof( PortalNames ) / sizeof( PortalNames[0] ) == static_cast<size_t>( PortalE::COUNT ) );

/** @brief One segment's length of a road's edge, where a rail stands. */
struct EdgeRun
{
    Vector3 m_from{};    ///< on the ground where the segment begins
    Vector3 m_to{};      ///< and where it ends
    Vector3 m_outA{};    ///< one metre away from the road at the beginning
    Vector3 m_outB{};    ///< and at the end
    long    m_index = 0;   ///< the segment (the tones of stones and planks vary with it)
};

/**
 * @brief Draws one segment of a guard rail or parapet.
 * @param[in,out] m     where to
 * @param[in]     run   where it stands
 * @param[in]     type  its kind (NONE: the plain steel rail)
 * @param[in]     main  its colour (alpha 0: the kind's own)
 * @param[in]     trim  the colour of its posts, rings or caps (alpha 0: the kind's own)
 */
void buildGuard( MeshBuilder &m, const EdgeRun &run, GuardE type, Color main = {}, Color trim = {} );

/**
 * @brief Whether a kind of rail belongs beside a motorway; the others give way to the steel beam there.
 * @param[in] type  the kind
 * @return true if it does
 */
bool guardFitsMotorway( GuardE type );

/** @brief One end of a tunnel. */
struct PortalSite
{
    std::function<Vector3( float, float )> m_at;    ///< the point at a lateral offset and a height in the mouth's plane
    Vector3 m_out{};        ///< one metre out of the tunnel
    float   m_half = 0;     ///< half the width of the tube
    float   m_edge = 0;     ///< half the width of the face
    float   m_top = 0;      ///< height of the hill over the tunnel
    Color   m_slope{};      ///< colour of the hillside
};

/**
 * @brief Draws the mouth of a tunnel. The tube inside is 5 m high at its walls and 7.2 m in the middle.
 * @param[in,out] m       where to
 * @param[in]     site    the tunnel's end
 * @param[in]     type    the kind of mouth
 * @param[in]     colour  its colour (alpha 0: the kind's own)
 */
void buildPortal( MeshBuilder &m, const PortalSite &site, PortalE type, Color colour = {} );

/**
 * @brief The colour of a tunnel mouth or gallery.
 * @param[in] type    the kind
 * @param[in] colour  the data's colour (alpha 0: none)
 * @return the colour
 */
Color portalColour( PortalE type, Color colour );

}   // namespace sunstreak
