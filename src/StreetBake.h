/**
 * @file StreetBake.h
 * @brief Bakes what data/streetscape.txt says into a chunk: the street lamp of a place, and along its pavements the
 *        street trees, the overhead cables and the furniture.
 * @author Rene Weller
 */
#pragma once

#include "Biome.h"
#include "Festive.h"
#include "MeshBuilder.h"
#include "Models.h"
#include "Streetscape.h"
#include "World.h"

#include <cstdint>
#include <functional>
#include <vector>

namespace sunstreak
{

/** @brief One side of one segment of road, as the baker sees it. */
struct StreetSite
{
    long            m_j = 0;            ///< the segment
    float           m_side = 1.0f;      ///< -1 left, 1 right
    uint64_t        m_seed = 0;         ///< the track's seed
    float           m_hw = 0.0f;        ///< half the paved width of the road
    float           m_edge = 0.0f;      ///< centre to the shoulder's outer edge: where a pavement begins
    float           m_heading = 0.0f;   ///< the road's heading
    float           m_pave = 0.0f;      ///< the pavement's width here (0: none)
    bool            m_street = false;   ///< a town's street (also where a cross street meets it)
    bool            m_reserved = false;   ///< a scene of street life has the pavement
    bool            m_median = false;   ///< the road runs in two carriageways with something between them
    const BiomeDef *m_rule = nullptr;   ///< the place of this side
    SeasonLook      m_season{};         ///< what the season does here
    int             m_month = 5;        ///< 0..11, for the species of data/flora.txt that blossom or bear
    const Festival *m_festival = nullptr;   ///< the festival whose lights the trees wear (with m_festive)
    FestiveBake    *m_festive = nullptr;    ///< who puts them up

    /** @brief A point on the ground: a share t of the way to the next segment, at a lateral offset, lifted. */
    std::function<Vector3( float t, float lateral, float lift )> m_ground;
    std::function<bool( long )> m_lampAt;       ///< a lamp stands at that segment of this side
    std::function<bool( long )> m_streetAt;     ///< that segment of this side is a town's street
    std::function<bool( long )> m_crossingAt;   ///< a cross street meets the road there on this side
};

/**
 * @brief The colour of a street tree's leaves at a place and month, blossom included.
 * @param[in]     species  the tree
 * @param[in,out] look     the season; what the colour already says is taken out of it
 * @param[in]     hash     the tree's number
 * @param[in]     month    0..11 by the calendar
 * @param[in]     place    where
 * @return the colour
 */
Color streetLeaf( TreeE species, SeasonLook &look, uint64_t hash, int month, const BiomeDef &place );

/**
 * @brief Puts up the street lamp of a segment's side as the place builds it.
 * @param[in]     site      the side (its m_ground, heading, half width and place are used)
 * @param[in]     models    the props
 * @param[in]     tone      the light: LampWarm, LampSodium or LampCool
 * @param[in,out] props     the mesh it goes into
 * @param[in,out] colliders its posts
 */
void bakeStreetLamp( const StreetSite &site, const Models &models, uint8_t tone, MeshBuilder &props,
                     std::vector<Collider> &colliders );

/**
 * @brief Puts the trees, cables and furniture of a town's street on one side of a segment.
 * @param[in]     site      the side
 * @param[in]     models    the props
 * @param[in,out] near      what is drawn close by
 * @param[in,out] far       what stands for it from afar (the trees only)
 * @param[in,out] colliders what is solid
 */
void bakeStreet( const StreetSite &site, const Models &models, MeshBuilder &near, MeshBuilder &far,
                 std::vector<Collider> &colliders );

/**
 * @brief Plants a street tree as the month and the place have it: in leaf, in blossom or bare.
 * @param[in,out] near    what is drawn close by
 * @param[in,out] far     what stands for it from afar
 * @param[in]     species which tree (not PALM)
 * @param[in]     h       its hash (shape and shade)
 * @param[in]     month   0..11
 * @param[in]     place   where
 * @param[in]     look    what the season does here
 * @param[in]     foot    where it stands
 * @param[in]     yaw     its turn
 * @param[in]     scale   its size
 * @param[in]     bright  its brightness
 */
void appendStreetTree( MeshBuilder &near, MeshBuilder &far, TreeE species, uint64_t h, int month, const BiomeDef &place,
                       SeasonLook look, Vector3 foot, float yaw, float scale, float bright );

/**
 * @brief A street tree's mesh, standing on the origin; its leaves in key colour A, fruit in key colour B.
 * @param[in] species  which tree (not PALM, which is the scattered props' one)
 * @param[in] variant  0 to 2
 * @param[in] far      the light copy
 * @return the mesh
 */
const MeshBuilder &streetTree( TreeE species, int variant, bool far );

}   // namespace sunstreak
