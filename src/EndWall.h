/**
 * @file EndWall.h
 * @brief The end walls of the town houses in a closed row, where one shows: at a cross street, at a gap, at the row's end.
 *        They get windows and a ground floor, a painting (a faded advertisement, tiles, flowers, ivy and more, by the
 *        "wall" lines of data/walls.txt) or pipes and patches. Where a face really is wall is worked out from the house's
 *        own mesh, and everything lies wholly on it.
 * @author Rene Weller
 */
#pragma once

#include "Biome.h"
#include "MeshBuilder.h"

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace sunstreak
{

constexpr size_t EndNearBudget = 260;   ///< the most triangles of one end wall seen close by
constexpr size_t EndFarBudget = 12;     ///< and of its copy seen from afar
constexpr float  EndCell = 0.25f;       ///< the grid a face is looked at with (m)
constexpr float  EndTallest = 34.0f;    ///< a higher house with windows on an end keeps that end as it is (m)

/** @brief What an end wall is given. */
enum class EndKindE
{
    WINDOWS, PLAIN, GHOST, FIREWALL, ADVERT, TILES, FLOWERS, STAIRS, FIGURES, BOARD, WAVES, IVY, GARDEN, COUNT
};

/** @brief A rectangle of a face in the house's own coordinates: x towards its front, y up. */
struct EndRect
{
    float m_x0 = 0.0f;   ///< towards the back
    float m_x1 = 0.0f;   ///< towards the front
    float m_y0 = 0.0f;   ///< foot
    float m_y1 = 0.0f;   ///< head

    /**
     * @brief Its width.
     * @return metres
     */
    float width() const { return m_x1 - m_x0; }
    /**
     * @brief Its height.
     * @return metres
     */
    float height() const { return m_y1 - m_y0; }
};

/** @brief One end of a house, z = m_side * m_plane. */
struct EndFace
{
    float                m_side = 1.0f;     ///< -1 or 1 along the house's z
    float                m_plane = 0.0f;    ///< how far from its middle the face lies (0: it has no such face)
    Color                m_wall{};          ///< the wall's colour as the model has it (perhaps a key colour)
    float                m_left = 0.0f;     ///< x of the grid's first column
    int                  m_columns = 0;     ///< cells across
    int                  m_rows = 0;        ///< cells up
    std::vector<uint8_t> m_cells;           ///< EndWallCell, EndPaneCell
    bool                 m_paned = false;   ///< it has windows already

    /**
     * @brief Whether a rectangle lies wholly on the wall.
     * @param[in] r      the rectangle
     * @param[in] panes  whether it may cover windows that are there
     * @return true if it does
     */
    bool free( const EndRect &r, bool panes ) const;

    /**
     * @brief The largest rectangle of wall above a height (windows there count as wall: paint goes over them).
     * @param[in] from  the lowest its foot may be (m)
     * @return it (of no size if there is none)
     */
    EndRect largest( float from ) const;
};

/** @brief What the two ends of a house's shape are. */
struct HouseEnds
{
    EndFace                              m_end[2];       ///< towards -z and +z
    std::vector<std::pair<float, float>> m_storeys;      ///< the sill and head of the front's upper windows
    float                                m_top = 0.0f;   ///< the house's height
    float                                m_front = 0.0f; ///< x of the frontmost wall of the ends
};

/**
 * @brief Looks at a house's mesh and finds where its end faces are wall.
 * @param[in] house  the shape as the model has it (front +x, its row along z)
 * @return the two ends
 */
HouseEnds endsOf( const MeshBuilder &house );

/** @brief One end wall that shows. */
struct EndSite
{
    Vector3         m_origin{};                 ///< the world position of x = 0, y = 0 on the face
    Vector3         m_out{ 0, 0, 1 };           ///< its outward normal (unit, level)
    Vector3         m_front{ 1, 0, 0 };         ///< unit vector of growing x
    const BiomeDef *m_place = nullptr;          ///< whose ways it follows
    uint64_t        m_seed = 0;                 ///< its own dice
    bool            m_shops = false;            ///< the house has shops in its front
    Color           m_wall{ 200, 190, 170, 255 };   ///< the wall's colour as drawn
    float           m_autumn = 0.0f;            ///< how far the leaves have turned
};

/**
 * @brief Builds an end wall, within EndNearBudget and EndFarBudget, nothing further than 0.35 m out of the face.
 * @param[in]     house  the shape's ends
 * @param[in]     end    which: 0 towards -z, 1 towards +z
 * @param[in]     site   where and whose
 * @param[in,out] near   the triangles seen close by
 * @param[in,out] far    those seen from afar
 * @return what the wall was given (COUNT: left as it is)
 */
EndKindE buildEndWall( const HouseEnds &house, int end, const EndSite &site, MeshBuilder &near, MeshBuilder &far );

/**
 * @brief The share of each kind of end wall of a place (all 0 where no line holds).
 * @param[in] place  the place
 * @return one weight per EndKindE
 */
std::vector<int> endKinds( const BiomeDef &place );

/**
 * @brief The colour a model's colour becomes on a house with these paints.
 * @param[in] c       the model's colour, perhaps a key colour
 * @param[in] keys    the house's three paints
 * @param[in] bright  its brightness
 * @return the colour drawn
 */
Color endWallColour( Color c, const Color *keys, float bright );

/**
 * @brief How particular the line of data/walls.txt is that a place has.
 * @param[in] place  the place (a reference into the table of biomeDef())
 * @return how particular the line is (whereRank()), 0 without one
 */
int wallRank( const BiomeDef &place );

/**
 * @brief The lines of data/walls.txt that could not be read.
 * @return their number
 */
int endWallErrors();

}   // namespace sunstreak
