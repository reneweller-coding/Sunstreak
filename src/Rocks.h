/**
 * @file Rocks.h
 * @brief Rocks, cliffs and sand dunes that look grown: the words `rock`, `cliff` and `dune` of the shape language
 *        (ModelsWorld.cpp reads them).
 *
 * All three are flat shaded like the other props, stand with their foot sunk into the ground, stay inside the box their
 * sizes span, and come out the same for the same seed on every machine: the only chance in them is value noise over
 * integer hashes.
 *
 * @author Rene Weller
 */
#pragma once

#include "MeshBuilder.h"

#include <cstdint>

namespace sunstreak
{

/** @brief How far the foot of a rock, a cliff or a dune is sunk into the ground (m). */
inline constexpr float RockSink = 0.3f;

/** @brief What one `rock`, `cliff` or `dune` line says. */
struct RockSpec
{
    Vector3  m_at = { 0, 0, 0 };     ///< the middle of its foot
    Vector3  m_size = { 1, 1, 1 };   ///< full width along x (towards the road), height, length along z
    Color    m_col = { 150, 140, 130, 255 };   ///< its colour
    Color    m_second = { 132, 123, 114, 255 };   ///< c2: every other layer, or a dune's lee side
    Color    m_top = { 0, 0, 0, 0 };   ///< top: what faces up in the upper third; alpha 0: none
    int      m_strata = 0;           ///< how many layers it shows, 0: none
    float    m_table = 0.0f;         ///< -1 a peak, 0 a rounded dome, 0.5 steep with a round top, 1 a table mountain
    float    m_rough = 1.0f;         ///< how deep its ribs and gullies are
    uint64_t m_seed = 1;             ///< the same seed gives the same rock
    float    m_notchAt = 0.0f;       ///< a cliff's niche: where along z, from its middle
    float    m_notchWide = 0.0f;     ///< its width; 0: no niche
    float    m_notchHigh = 0.0f;     ///< how high it reaches from the foot; near the cliff's height: a slot to the top
    Mat      m_mat{};                ///< its material
};

/**
 * @brief A free-standing rock: rings over its height, more corners the larger it is, 250 to 500 triangles.
 * @param[out] m     where the triangles go
 * @param[in]  spec  the line
 */
void buildRock( MeshBuilder &m, const RockSpec &spec );

/**
 * @brief A wall of rock whose face looks towards the road (+x), running along z: uneven upper edge, ends that fall back
 *        in steps, a plain back; 300 to 700 triangles.
 * @param[out] m     where the triangles go
 * @param[in]  spec  the line
 */
void buildCliff( MeshBuilder &m, const RockSpec &spec );

/**
 * @brief A sand dune running along z: a long windward slope from -x, a curved sharp crest, a steep lee side towards the
 *        road (+x) in the second colour, both ends running out to nothing; 120 to 250 triangles.
 * @param[out] m     where the triangles go
 * @param[in]  spec  the line
 */
void buildDune( MeshBuilder &m, const RockSpec &spec );

}   // namespace sunstreak
