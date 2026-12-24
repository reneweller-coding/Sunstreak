/**
 * @file FieldDraw.h
 * @brief How the fields look (Fields.h says where they are): the ground in the crop's colour and rows, the crop standing
 *        on it near the road, terraces in level steps on slopes, and what bounds a field. Everything is drawn one quad of
 *        the land at a time (one segment, one band), so that it joins from quad to quad and from chunk to chunk; none of
 *        it is solid.
 *
 * @author Rene Weller
 */
#pragma once

#include "Fields.h"
#include "MeshBuilder.h"

#include <cstdint>

namespace sunstreak
{

constexpr int FieldBodyBands = 3;   ///< the crop stands up to this band (44 m), beyond it the ground alone shows it
constexpr int FieldEdgeBands = 5;   ///< hedges, walls, ditches and the like reach this far (95 m)

/** @brief One quad of the land with a field on it. */
struct FieldQuad
{
    Vector3 m_p[2][2] = {};       ///< corners on the ground: [segment end][0 the road's side, 1 away from it]
    long    m_segment = 0;        ///< the segment
    int     m_side = 1;           ///< -1 left, 1 right
    int     m_band = 1;           ///< the band
    float   m_width = 9.0f;       ///< metres across
    float   m_snowy = 0.0f;       ///< 0..1 under snow
};

/**
 * @brief The ground of a field: its crop's colour with the rows in it, water on flooded rice, the level steps of a
 *        terrace (and, near the road, the crop on them).
 * @param[in,out] ground  the land's mesh
 * @param[in,out] near    what stands near the road
 * @param[in,out] far     and its plain shapes seen from afar
 * @param[in]     field   the field
 * @param[in]     quad    the quad
 * @param[in]     base    the land's own colour there (fields without a crop of the table blend into it)
 * @param[in]     colours the place's three field colours of its "fields" step (nullptr: it has none)
 * @param[in]     crop     false: bare, for a life scene keeps the spot
 */
void fieldGroundAppend( MeshBuilder &ground, MeshBuilder &near, MeshBuilder &far, const Field &field, const FieldQuad &quad,
                        Color base, const Color *colours, bool crop );

/**
 * @brief Whether a quad of a field is cut into terraces (and so has its crop on its steps).
 * @param[in] field  the field
 * @param[in] quad   the quad
 * @return true if so
 */
bool fieldTerraced( const Field &field, const FieldQuad &quad );

/**
 * @brief How far a terrace's step stands above the land at a point of a quad, so that what stands there is set on it.
 * @param[in] field  the field
 * @param[in] quad   the quad
 * @param[in] u      0..1 from the quad's near end to its far end
 * @param[in] f      0..1 from the road's side away
 * @return metres (0 off the steps)
 */
float fieldTerraceLift( const Field &field, const FieldQuad &quad, float u, float f );

/**
 * @brief The crop standing on a quad near the road (up to FieldBodyBands).
 * @param[in,out] near   what stands near the road
 * @param[in,out] far    and its plain shapes seen from afar
 * @param[in]     field  the field
 * @param[in]     quad   the quad
 */
void fieldCropAppend( MeshBuilder &near, MeshBuilder &far, const Field &field, const FieldQuad &quad );

/**
 * @brief What bounds a field, on the quads at its road side and at its first segment (up to FieldEdgeBands).
 * @param[in,out] near   what stands near the road
 * @param[in,out] far    and its plain shapes seen from afar
 * @param[in]     field  the field
 * @param[in]     quad   the quad
 */
void fieldEdgeAppend( MeshBuilder &near, MeshBuilder &far, const Field &field, const FieldQuad &quad );

/**
 * @brief A row of plucked tea: one continuous carpet of low cushions, flat on top and rounded at the shoulders.
 * @param[in,out] m        the mesh
 * @param[in]     a        its foot at one end
 * @param[in]     b        and at the other
 * @param[in]     half     half its width, as an offset across it
 * @param[in]     high     its height
 * @param[in]     cushions how many swells along it (0: a plain run)
 * @param[in]     top      colour above
 * @param[in]     side     colour of the flanks
 * @param[in]     key      which heights
 */
void teaRow( MeshBuilder &m, Vector3 a, Vector3 b, Vector3 half, float high, int cushions, Color top, Color side, uint64_t key );

}   // namespace sunstreak
