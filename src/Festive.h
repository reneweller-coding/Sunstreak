/**
 * @file Festive.h
 * @brief A town dressed for its festival: decorations on the street lamps, little lights in the street trees, curtains of
 *        lights over the street, decorations on the house fronts and one large piece (data/festivals.txt).
 * @author Rene Weller
 */
#pragma once

#include "Festival.h"
#include "MeshBuilder.h"
#include "Models.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace sunstreak
{

/** @brief The most triangles each kind of decoration may add to one chunk; all together at most FestiveMaxTriangles. */
constexpr size_t FestiveLampTriangles = 750;
constexpr size_t FestiveTreeTriangles = 1400;   ///< little lights in the trees
constexpr size_t FestiveStreetTriangles = 1100; ///< curtains of lights over the street
constexpr size_t FestiveFrontTriangles = 800;   ///< on the houses
constexpr size_t FestiveCentreTriangles = 800;  ///< the large piece
constexpr size_t FestiveMaxTriangles = 4500;    ///< all of a chunk's decorations

constexpr float FestiveClearHeight = 5.5f;   ///< nothing hangs lower than this over the road (m)

/** @brief A house's side towards the road. */
struct HouseFront
{
    Vector3 m_centre{};           ///< the middle of the house at its foot
    Vector3 m_out{};              ///< unit: out of the front, towards the road
    Vector3 m_along{};            ///< unit: along the front
    float   m_depth = 0.0f;       ///< from the middle to the front (m)
    float   m_half = 0.0f;        ///< half the front's width (m)
    bool    m_shops = false;      ///< a city's first row: the ground floor belongs to the shops
};

/**
 * @brief Puts up one chunk's decorations, each kind within its own share of triangles.
 *
 * Everything hangs on something that is there: a lamp post, a tree's own leaves, two poles, a wall found by a ray.
 */
class FestiveBake
{
public:
    /**
     * @brief Starts a chunk.
     * @param[in] models  the props the decorations are taken from
     */
    explicit FestiveBake( const Models &models ) : m_models( &models ) {}

    /**
     * @brief Decorates the street lamp just put up.
     * @param[in]     fest   the festival
     * @param[in,out] near   what is drawn close by
     * @param[in]     lamps  the mesh the lamp went into
     * @param[in]     first  its first vertex there
     * @param[in]     foot   where the post stands
     * @param[in]     yaw    the lamp's yaw (+x to the road)
     */
    void lamp( const Festival &fest, MeshBuilder &near, const MeshBuilder &lamps, size_t first, Vector3 foot, float yaw );

    /**
     * @brief Winds little lights round a tree just put up.
     * @param[in]     fest   the festival
     * @param[in,out] near   the mesh the tree is in
     * @param[in]     first  the tree's first vertex
     * @param[in]     foot   where it stands
     */
    void tree( const Festival &fest, MeshBuilder &near, size_t first, Vector3 foot );

    /**
     * @brief A curtain of lights and a star over the street, between two thin poles.
     * @param[in]     fest  the festival
     * @param[in,out] near  what is drawn close by
     * @param[in]     at    a point from a lateral offset and a height above the road
     * @param[in]     half  the poles' distance from the middle
     * @return true if it was put up
     */
    bool garland( const Festival &fest, MeshBuilder &near, const std::function<Vector3( float, float )> &at, float half );

    /**
     * @brief Decorates a house's front, on the walls its triangles really have.
     * @param[in]     fest    the festival
     * @param[in,out] near    the mesh the house is in
     * @param[in]     first   the house's first vertex
     * @param[in]     house   its front
     * @param[in]     ground  the height of the ground (or pavement) at a point
     * @param[in]     hash    which of the decorations it takes
     */
    void front( const Festival &fest, MeshBuilder &near, size_t first, const HouseFront &house,
                const std::function<float( Vector3 )> &ground, uint64_t hash );

    /**
     * @brief The large piece of a town beside the road.
     * @param[in]     fest     the festival (its centre not ARCH)
     * @param[in,out] near     what is drawn close by
     * @param[in]     foot     the point beside the road where its road side would be
     * @param[in]     outward  unit: away from the road
     * @return the radius of its foot, 0 if nothing was put up
     */
    float centre( const Festival &fest, MeshBuilder &near, Vector3 foot, Vector3 outward );

    /**
     * @brief The large piece that spans the road: an arch of lights.
     * @param[in]     fest  the festival
     * @param[in,out] near  what is drawn close by
     * @param[in]     at    a point from a lateral offset and a height above the road
     * @param[in]     half  the legs' distance from the middle
     */
    void arch( const Festival &fest, MeshBuilder &near, const std::function<Vector3( float, float )> &at, float half );

    /**
     * @brief How many triangles have been added.
     * @return the count
     */
    size_t triangles() const;

    /**
     * @brief What each kind has added, for the log.
     * @return "lamps N, trees N, street N, fronts N, centre N"
     */
    std::string shares() const;

private:
    /**
     * @brief Whether a decoration still fits, into its kind's share and into the chunk's sum.
     * @param[in] used       what its kind has so far
     * @param[in] cost       its triangles
     * @param[in] share      its kind's share
     * @param[in] uncounted  what has been added but is not in the chunk's sum yet
     * @return true if it fits
     */
    bool room( size_t used, size_t cost, size_t share, size_t uncounted = 0 ) const;

    const Models *m_models;    ///< the shapes
    size_t m_lamp = 0;     ///< triangles on lamps so far
    size_t m_tree = 0;     ///< in trees
    size_t m_street = 0;   ///< over the street
    size_t m_front = 0;    ///< on houses
    size_t m_centre = 0;   ///< of the large piece
};

/**
 * @brief The first triangle of a range that a ray hits.
 * @param[in] mesh   the triangles
 * @param[in] first  the first vertex looked at
 * @param[in] from   where the ray starts
 * @param[in] dir    its direction (unit)
 * @return the distance, or -1
 */
float rayHit( const MeshBuilder &mesh, size_t first, Vector3 from, Vector3 dir );

/**
 * @brief Whether a name of a "fronts" or "centre" line is built in code and no shape.
 * @param[in] name  the name
 * @return true for EAVES and ARCH
 */
bool festiveBuiltIn( const std::string &name );

}   // namespace sunstreak
