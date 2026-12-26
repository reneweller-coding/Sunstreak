/**
 * @file Round.h
 * @brief Round things of any size: how many sides they deserve close by, and the smooth shapes themselves (cylinders and
 *        cones, rods, rings, sunshades).
 * @author Rene Weller
 */
#pragma once

#include "MeshBuilder.h"

#include <raylib.h>

namespace sunstreak
{

constexpr int FacetsMost = 6;   ///< what is written with so few sides or fewer is meant to have corners (a square tower)

/**
 * @brief How many sides something round is drawn with close by: one for every 20 cm round it, between 10 and 20; from twelve written on as written.
 * @param[in] radius   its radius (m)
 * @param[in] written  what the data says
 * @return never fewer than written; written itself up to FacetsMost and for thin rods
 */
int roundSides( float radius, int written );

/**
 * @brief A cylinder or a cone standing upright, smooth round it, its top closed.
 * @param[in,out] m      where it goes
 * @param[in]     base   the middle of its foot
 * @param[in]     rb     radius at the foot
 * @param[in]     rt     radius at the top (0: a point)
 * @param[in]     h      its height
 * @param[in]     sides  points round it
 * @param[in]     col    its colour
 * @param[in]     mat    its material
 */
void roundCylinder( MeshBuilder &m, Vector3 base, float rb, float rt, float h, int sides, Color col, Mat mat = {} );

/**
 * @brief A rod or a drum between two points, smooth round it.
 * @param[in,out] m      where it goes
 * @param[in]     a      one end
 * @param[in]     b      the other
 * @param[in]     r      its radius
 * @param[in]     sides  points round it
 * @param[in]     col    its colour
 * @param[in]     mat    its material
 * @param[in]     caps   with its ends closed
 */
void roundRod( MeshBuilder &m, Vector3 a, Vector3 b, float r, int sides, Color col, Mat mat = {}, bool caps = true );

/**
 * @brief A ring of round section: a tyre's, a hoop, a rim.
 * @param[in,out] m       where it goes
 * @param[in]     centre  its middle
 * @param[in]     u       one direction in its plane (unit)
 * @param[in]     v       the other (unit, square to u)
 * @param[in]     radius  to the middle of the section
 * @param[in]     thick   the section's radius
 * @param[in]     n       pieces round the ring
 * @param[in]     k       points round the section
 * @param[in]     col     its colour
 * @param[in]     mat     its material
 */
void ringOf( MeshBuilder &m, Vector3 centre, Vector3 u, Vector3 v, float radius, float thick, int n, int k, Color col,
             Mat mat = {} );

/**
 * @brief A sunshade: flat panels from the tip to a rim that curves between their ribs, a little domed.
 * @param[in,out] m       where it goes
 * @param[in]     base    the middle of the plane of its rim
 * @param[in]     r       the radius at its ribs
 * @param[in]     h       the height of its tip above the rim
 * @param[in]     panels  how many
 * @param[in]     col     its colour
 * @param[in]     mat     its material
 */
void sunshade( MeshBuilder &m, Vector3 base, float r, float h, int panels, Color col, Mat mat = {} );

/**
 * @brief A folding hood: an arched cover from behind the seat (-z) up and forwards, a little lower at its sides.
 * @param[in,out] m       where it goes
 * @param[in]     centre  the middle of its arch
 * @param[in]     hx      half its width
 * @param[in]     ry      how high the arch stands over the middle
 * @param[in]     rz      how far it reaches back and forwards
 * @param[in]     col     its colour
 * @param[in]     mat     its material
 */
void hoodShell( MeshBuilder &m, Vector3 centre, float hx, float ry, float rz, Color col, Mat mat = {} );

}   // namespace sunstreak
