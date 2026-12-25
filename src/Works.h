/**
 * @file Works.h
 * @brief What a road work looks like, by country: what stands along the lane line, what announces it, the machines in
 *        the closed lane. Which country has what says the "works" lines of data/roads.txt; where it stands says
 *        Traffic::scanRoadworks. All meshes face the oncoming driver (-z), +x is the driver's left.
 * @author Rene Weller
 */
#pragma once

#include "MeshBuilder.h"

#include <cstdint>
#include <string>

namespace sunstreak
{

/** @brief What stands along the lane line of a road work. */
enum class WorksLineE : uint8_t
{
    CONE,         ///< orange and white cones
    DRUM,         ///< big orange barrels with white bands
    BAKE,         ///< red and white striped upright boards with a lamp
    TUBE,         ///< slim posts
    OIL_DRUM,     ///< painted old oil drums
    STONES,       ///< whitewashed stones and a branch
    BAMBOO,       ///< a bamboo rail with a red cloth
    ANIMAL,       ///< a single pipe held by plastic animals
    WATER_WALL,   ///< red and white water-filled plastic walls
    COUNT         ///< the number of them
};

/** @brief What announces a road work and shows the way past it. */
enum class WorksSignE : uint8_t
{
    LAMP,             ///< a board of yellow lamp arrows
    BARRIER,          ///< a red and white barrier with a round blue arrow sign
    DIAMOND,          ///< a yellow diamond board
    DIAMOND_ORANGE,   ///< an orange diamond board
    DUMMY,            ///< a dummy flagman waving a light stick
    FLAGMAN,          ///< a low arrow barrier, and a person with a flag beside the road
    COUNT             ///< the number of them
};

/** @brief What works in a closed lane. */
enum class WorksMachineE : uint8_t
{
    ROLLER,       ///< a road roller
    EXCAVATOR,    ///< a small excavator
    TAR_KETTLE,   ///< a tar kettle on wheels
    COUNT         ///< the number of them
};

constexpr int WorksLines = static_cast<int>( WorksLineE::COUNT );         ///< number of line styles
constexpr int WorksSigns = static_cast<int>( WorksSignE::COUNT );         ///< number of announcements
constexpr int WorksMachines = static_cast<int>( WorksMachineE::COUNT );   ///< number of machines
constexpr int WorksVariants = 4;                                          ///< the most variants of a line style

/** @brief Half the size of the space a machine takes: across and along the road (m). */
constexpr float WorksMachineHalfW = 0.95f;
constexpr float WorksMachineHalfL = 1.9f;   ///< along the road

/**
 * @brief A line style by its name in data/roads.txt.
 * @param[in] name  CONE, DRUM ...
 * @return its number, or -1
 */
int worksLineByName( const std::string &name );

/**
 * @brief An announcement by its name in data/roads.txt.
 * @param[in] name  LAMP, BARRIER ...
 * @return its number, or -1
 */
int worksSignByName( const std::string &name );

/**
 * @brief How many different meshes a line style has: the direction for BAKE, else colours or animals in turn.
 * @param[in] line  the style
 * @return 1 .. WorksVariants
 */
int worksVariants( WorksLineE line );

/**
 * @brief One piece of what stands along the lane line.
 * @param[out] mb       where the triangles go
 * @param[in]  line     the style
 * @param[in]  variant  which of its variants; for BAKE 0 points (slopes) to the left, 1 to the right
 */
void buildWorksLine( MeshBuilder &mb, WorksLineE line, int variant );

/**
 * @brief What announces the works.
 * @param[out] mb    where the triangles go
 * @param[in]  sign  which
 * @param[in]  dir   0 the arrow shows to the left (the right lane is closed), 1 to the right
 */
void buildWorksSign( MeshBuilder &mb, WorksSignE sign, int dir );

/**
 * @brief The dummy flagman's waving arm with its light stick, hanging from the shoulder at the origin.
 * @param[out] mb  where the triangles go
 */
void buildWorksArm( MeshBuilder &mb );

/**
 * @brief A flag on its stick, the hand at the origin.
 * @param[out] mb  where the triangles go
 */
void buildWorksFlag( MeshBuilder &mb );

/**
 * @brief A machine of the works, on the ground at the origin, facing along the road.
 * @param[out] mb    where the triangles go
 * @param[in]  kind  which
 */
void buildWorksMachine( MeshBuilder &mb, WorksMachineE kind );

}   // namespace sunstreak
