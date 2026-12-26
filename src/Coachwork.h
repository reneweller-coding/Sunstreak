/**
 * @file Coachwork.h
 * @brief The bodies of the big vehicles: buses, cabs, bonnets, coaches of trains. Level by level a rounded plan is swept
 *        upwards: round corners, a front that bows, an arched roof, glass set in between pillars.
 * @author Rene Weller
 */
#pragma once

#include "CarBody.h"
#include "MeshBuilder.h"

#include <utility>
#include <vector>

namespace sunstreak
{

/** @brief One level of a body, seen from above a rectangle with rounded corners. */
struct Level
{
    float m_y;                ///< its height
    float m_z0;               ///< its rear end
    float m_z1;               ///< its front end
    float m_half;             ///< half its width
    Color m_col{};            ///< the colour of the band from here up to the next level
    Mat   m_mat{};            ///< and its material
    bool  m_glazed = false;   ///< that band is glass: the pillars stand in it
};

/** @brief A body as a stack of levels. */
struct Shell
{
    std::vector<Level>                   m_levels;           ///< from the bottom up
    float                                m_front = 0.3f;     ///< the radius of the front corners in plan
    float                                m_rear = 0.24f;     ///< and of the rear ones
    float                                m_bowFront = 0.0f;  ///< how far the front face draws back at its sides
    float                                m_bowRear = 0.0f;   ///< and the rear face
    float                                m_taper = 0.0f;     ///< how much of the width the nose loses (a bonnet)
    float                                m_crown = 0.0f;     ///< how far the top's middle stands above the last level
    std::vector<std::pair<float, float>> m_posts;            ///< along z: where the flanks' glass gives way to pillars
    Color                                m_post{};           ///< the pillars' colour
};

/**
 * @brief Sweeps the levels into a surface, closed below and on top, smooth where it bends gently.
 * @param[out] mb      where the triangles go
 * @param[in]  shell   the body
 * @param[in]  detail  how finely
 */
void buildShell( MeshBuilder &mb, const Shell &shell, CarDetailE detail );

/**
 * @brief Adds the levels of an arched roof: from the last level up to a height, its edges rounded off.
 * @param[in,out] shell  the body; its last level is where the roof starts
 * @param[in]     top    the roof's height
 * @param[in]     edge   the radius of its edges
 * @param[in]     col    its colour
 * @param[in]     mat    its material
 */
void archRoof( Shell &shell, float top, float edge, Color col, Mat mat );

/**
 * @brief Where a bowed face stands at a place across it.
 * @param[in] z     the face's middle
 * @param[in] bow   how far it draws back at its sides
 * @param[in] x     across
 * @param[in] half  half the body's width
 * @return the face's z there
 */
inline float bowed( float z, float bow, float x, float half )
{
    const float u = half > 0.0f ? x / half : 0.0f;
    return z - bow * u * u;
}

/**
 * @brief A lorry's cab: a bowed front, the windscreen raked and set in, side windows between pillars, an arched roof.
 * @param[out] mb       where the triangles go
 * @param[in]  mid      the middle of the box it fills
 * @param[in]  half     half that box's size
 * @param[in]  belt     the windows' sill
 * @param[in]  head     their top
 * @param[in]  rake     how far the windscreen's head stands behind its sill
 * @param[in]  windows  side windows per flank (0: none)
 * @param[in]  back     where the side windows begin along z
 * @param[in]  col      its colour
 * @param[in]  detail   how finely
 */
void buildCabShell( MeshBuilder &mb, Vector3 mid, Vector3 half, float belt, float head, float rake, int windows,
                    float back, Color col, CarDetailE detail );

/**
 * @brief The dark arch a wheel stands in on a flank, with a raised lip round it.
 * @param[out] mb      where the triangles go
 * @param[in]  at      on the flank at the axle's height (the sign of x says which)
 * @param[in]  r       the wheel's radius
 * @param[in]  lip     the lip's colour
 * @param[in]  detail  how finely
 */
void wheelWell( MeshBuilder &mb, Vector3 at, float r, Color lip, CarDetailE detail );

/**
 * @brief A wing mirror on its arm.
 * @param[out] mb      where the triangles go
 * @param[in]  from    where the arm leaves the body
 * @param[in]  to      the mirror's middle
 * @param[in]  detail  how finely
 */
void wingMirror( MeshBuilder &mb, Vector3 from, Vector3 to, CarDetailE detail );

/**
 * @brief A wheel of a big vehicle: twenty sides and a rim up close, fewer baked, twelve from afar.
 * @param[out] mb      where the triangles go
 * @param[in]  at      its centre
 * @param[in]  r       its radius
 * @param[in]  rims    the rim's colour
 * @param[in]  width   the tyre's width
 * @param[in]  detail  how finely
 */
void bigWheel( MeshBuilder &mb, Vector3 at, float r, Color rims, float width, CarDetailE detail );

}   // namespace sunstreak
