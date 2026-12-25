/**
 * @file Motorway.h
 * @brief What stands beside and over a motorway: noise barriers, cuttings and banks, the bridges that carry other roads
 *        over it, exits, emergency telephones and distance markers. Where each stands follows from the track alone, so
 *        that every chunk (and the tests) sees the same.
 * @author Rene Weller
 */
#pragma once

#include "Biome.h"
#include "MeshBuilder.h"
#include "Models.h"
#include "Track.h"

#include <cstdint>
#include <functional>
#include <vector>

namespace sunstreak
{

constexpr float  OverpassClearance = 5.4f;   ///< at least this much air under a bridge over the road (m)
constexpr float  WallBeyond = 1.6f;          ///< a noise barrier stands this far outside the kerb, behind the rail
constexpr float  WallCollider = 0.85f;       ///< and stops a car this far outside the kerb, as a guard rail does
constexpr double ExitLength = 200.0;         ///< a slip road runs this long from where it begins to open (m)

/** @brief The noise barrier beside one segment, on one side. */
struct WallSpot
{
    SoundWallE m_kind = SoundWallE::NONE;   ///< what it is made of (NONE: no barrier here)
    float      m_height = 0.0f;             ///< how high it stands here (stepped down at its ends)
    bool       m_begins = false;            ///< it begins with this segment
    bool       m_ends = false;              ///< it ends with it
    bool       m_inward = false;            ///< its top bends over the road (East Asia)
    bool       m_painted = false;           ///< a town has painted this stretch
    bool       m_ivy = false;               ///< ivy grows on it
    bool       m_bridge = false;            ///< it stands on a bridge's edge: low and of glass
    uint64_t   m_run = 0;                   ///< what varies from stretch to stretch
};

/** @brief A bridge that carries another road (or the deer) over a motorway. */
struct Overpass
{
    long      m_at = 0;                    ///< the segment whose middle it crosses over
    OverpassE m_kind = OverpassE::NONE;    ///< how it is built
    bool      m_wild = false;              ///< a green one for wildlife
    float     m_width = 9.0f;              ///< its deck's width along the motorway (m)
    double    m_under = 0.0;               ///< the height of its underside (world)
    uint64_t  m_seed = 0;                  ///< what varies
};

/** @brief One 5 m piece of a motorway's surroundings, as the baker sees it. */
struct MotorwaySite
{
    const Track  *m_track = nullptr;       ///< the road
    long          m_j = 0;                 ///< the segment
    bool          m_green = false;         ///< the country's signs are green
    bool          m_snow = false;          ///< snow lies
    const Models *m_models = nullptr;      ///< the parked vehicles for the bridges (nullptr: none)

    /** @brief A point by the road: a share t of the way to the next segment, a lateral offset, a height. */
    std::function<Vector3( float t, float lateral, float height )> m_at;

    /** @brief The land's height (chunk coordinates) at a lateral offset, so many metres further along than t. */
    std::function<float( float t, float lateral, float along )> m_ground;

    MeshBuilder *m_road = nullptr;         ///< the mesh of road and land
    MeshBuilder *m_props = nullptr;        ///< what is built
    MeshBuilder *m_glass = nullptr;        ///< what is seen through
    MeshBuilder *m_decals = nullptr;       ///< the soft shade under a bridge

    /** @brief Something solid: its distance along the road, lateral offset and radius. */
    std::function<void( double s, float lateral, float radius )> m_solid;
};

/**
 * @brief Every how many segments a sign gantry stands at a segment; a motorway has them even where its place names none.
 * @param[in] track  the road
 * @param[in] j      the segment
 * @return the count (0: none)
 */
long gantryEvery( const Track &track, long j );

/**
 * @brief The segment of a stage whose speed limit sign stands there (a motorway's: after the road has widened).
 * @param[in] track  the road
 * @param[in] stage  the stage
 * @return the segment, counted from the stage's first
 */
long limitSignSegment( const Track &track, int stage );

/**
 * @brief The noise barrier at a segment's side: stretches of 150 to 700 m, their share the place's.
 * @param[in] track  the road
 * @param[in] j      the segment
 * @param[in] side   -1 left, 1 right
 * @return the barrier (m_kind NONE where none stands)
 */
WallSpot motorwayWall( const Track &track, long j, float side );

/**
 * @brief The bridge over the road at a segment.
 * @param[in]  track  the road
 * @param[in]  j      the segment
 * @param[out] out    the bridge
 * @return true if one crosses over this segment's middle
 */
bool motorwayOverpass( const Track &track, long j, Overpass &out );

/**
 * @brief How many segments before or after j a bridge over the road crosses.
 * @param[in] track  the road
 * @param[in] j      the segment
 * @param[in] reach  how far to look
 * @return the distance in segments (-1: none within reach)
 */
long overpassDistance( const Track &track, long j, long reach );

/**
 * @brief Where an exit's slip road begins: every 3 to 5 km, to the car's own side.
 * @param[in] track  the road
 * @param[in] j      the segment
 * @return true if one begins here
 */
bool motorwayExit( const Track &track, long j );

/**
 * @brief The exit whose slip road or signs reach to a segment.
 * @param[in] track   the road
 * @param[in] j       the segment
 * @param[in] before  how many segments before its beginning count
 * @param[in] after   and how many after
 * @return its first segment (-1: none)
 */
long exitNear( const Track &track, long j, long before, long after );

/**
 * @brief How the land beside a motorway lies now and then: above the road (a cutting) or below it (a bank).
 * @param[in] track  the road
 * @param[in] j      the segment
 * @return metres, positive the land above the road, 0 level
 */
float motorwayLand( const Track &track, long j );

/**
 * @brief Whether a motorway's own things take a spot beside the road, so that nothing is scattered there.
 * @param[in] track  the road
 * @param[in] j      the segment
 * @param[in] side   -1 left, 1 right
 * @param[in] dist   metres beyond the shoulder's outer edge
 * @return true if so
 */
bool motorwayTakes( const Track &track, long j, float side, float dist );

/**
 * @brief Puts up one segment of a noise barrier.
 * @param[in] site  the segment
 * @param[in] side  -1 left, 1 right
 * @param[in] wall  what stands there
 */
void bakeSoundWall( const MotorwaySite &site, float side, const WallSpot &wall );

/**
 * @brief Puts up a bridge over the road.
 * @param[in] site    the segment it crosses over
 * @param[in] bridge  the bridge
 */
void bakeOverpass( const MotorwaySite &site, const Overpass &bridge );

/**
 * @brief Puts up everything of a motorway that belongs to one segment.
 * @param[in] site  the segment
 */
void bakeMotorway( const MotorwaySite &site );

}   // namespace sunstreak
