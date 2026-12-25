/**
 * @file Train.h
 * @brief Railways (data/trains.txt). The fast trains: in some stages of their countries a viaduct runs beside the road
 *        for a few kilometres, and the country's train races the car along it; pass its nose before the stretch ends to
 *        win. The other lines run on the ground beside the road, from a tunnel mouth to a tunnel mouth, and a train of
 *        their region passes now and then.
 * @author Rene Weller
 */
#pragma once

#include "Car.h"
#include "Track.h"
#include "Where.h"

#include <cstdint>
#include <string>
#include <vector>

namespace sunstreak
{

constexpr float  RailOffset = 14.0f;    ///< the viaduct's middle, this far beyond the road's outer edge
constexpr float  RailHeight = 5.5f;     ///< the rails this high over the road
constexpr float  CoachLength = 25.6f;   ///< a coach (and the power car)
constexpr double RailBefore = 400.0;    ///< the viaduct begins this far before the race
constexpr double RailAfter = 900.0;     ///< and ends this far after it
constexpr double PortalLength = 30.0;   ///< the stone portals at its ends
constexpr float  TrainPace = 0.93f;     ///< the train's top speed against the car's, at most
constexpr int    TrainBonus = 4000;     ///< points for beating it (and five seconds where the clock runs)

/** @brief A train of data/trains.txt. */
struct TrainLine
{
    std::string              m_name;            ///< its shapes are TRAIN_NAME and TRAIN_NAME_COACH
    Where                    m_where;           ///< where it runs
    float                    m_speed = 80.0f;   ///< top speed (m/s)
    int                      m_coaches = 8;     ///< coaches behind the power car
    bool                     m_towns = false;   ///< its viaduct or line runs through towns too
    bool                     m_ground = false;  ///< it runs on the ground beside the road: no viaduct, no race
    bool                     m_wires = false;   ///< ground: an overhead line on masts
    bool                     m_single = false;  ///< ground: one track, else two
    bool                     m_narrow = false;  ///< ground: narrow gauge
    bool                     m_freight = false; ///< ground: seldom where the place has other trains too
    bool                     m_engine = false;  ///< only the first car is TRAIN_NAME, all behind it are coaches
    std::string              m_halt;            ///< ground: the shape of a station building that stands once at the line
};

/**
 * @brief The trains, read again after a reload.
 * @return them
 */
const std::vector<TrainLine> &trainLines();

/**
 * @brief Whether a line runs where a place lies.
 * @param[in] line   the line
 * @param[in] place  the place
 * @return true if it does
 */
bool trainRunsIn( const TrainLine &line, const BiomeDef &place );

/**
 * @brief How many lines of data/trains.txt were wrong.
 * @return the count
 */
int trainErrors();

/** @brief Where a stage's train races, if it has one. */
struct TrainStretch
{
    double m_from = 0.0;    ///< the race begins (the viaduct RailBefore earlier)
    double m_to = 0.0;      ///< and ends (the viaduct RailAfter later)
    float  m_side = 1.0f;   ///< 1 right of the road, -1 left
    int    m_line = -1;     ///< which train (trainLines())
};

/**
 * @brief A stage's train race: one stage in two of a country with a train, 4 km in the middle of the stage (away from
 *        its fork), not in crossings, under the sea or in neon places.
 * @param[in]  track  the road
 * @param[in]  stage  the stage
 * @param[out] out    the stretch
 * @return true if the stage has one
 */
bool stageTrain( const Track &track, int stage, TrainStretch &out );

/**
 * @brief Whether the viaduct runs beside a point of the road.
 * @param[in]  track  the road
 * @param[in]  s      the distance
 * @param[out] side   its side (1 right, -1 left)
 * @return true if it does
 */
bool viaductAt( const Track &track, double s, float &side );

constexpr float  LineRailTop = 0.8f;       ///< a ground line's rails this high over the road's plane (its bed is ~1 m high)
constexpr float  LineBend = 45.0f;         ///< towards its ends a ground line draws this much further from the road
constexpr double LineBendLength = 400.0;   ///< over this distance
constexpr double RailMeet = 150.0;         ///< the first train of a ground line sets out when the car is this close to its beginning
constexpr double LineMound = 60.0;         ///< the grown-over mound over the tunnel mouth at either end, its length
constexpr float  LineTrackGap = 3.8f;      ///< between the middles of two tracks

/** @brief A ground line beside one stage of the road. */
struct RailStretch
{
    double m_from = 0.0;    ///< the tunnel mouth it comes out of
    double m_to = 0.0;      ///< and the one it goes into
    float  m_side = 1.0f;   ///< 1 right of the road, -1 left
    float  m_off = 20.0f;   ///< the line's middle, this far beyond the road's edge (between the bends)
    int    m_line = -1;     ///< whose track it is (trainLines(): wires, one or two tracks, gauge, halt)
    int    m_stage = -1;    ///< the stage
};

/**
 * @brief A stage's ground line: one stage in two of a place a ground line fits and no viaduct runs, 5 to 9 km of it,
 *        on a side with neither water nor cliff nor runway, clear of the stage's fork. From the seed and stage alone.
 * @param[in]  track  the road
 * @param[in]  stage  the stage
 * @param[out] out    the line
 * @return true if the stage has one
 */
bool stageRail( const Track &track, int stage, RailStretch &out );

/**
 * @brief Where a ground line's middle lies across the road.
 * @param[in] track  the road
 * @param[in] line   the line
 * @param[in] s      the distance
 * @return the lateral offset (positive right)
 */
float railLateral( const Track &track, const RailStretch &line, double s );

/**
 * @brief Half the width of a ground line's bed at its top.
 * @param[in] line  the line
 * @return metres
 */
float railHalfWidth( const RailStretch &line );

/**
 * @brief Whether something beside the road would stand on a ground line or on the mound at its end.
 * @param[in] track    the road
 * @param[in] line     the line
 * @param[in] s        the distance
 * @param[in] lateral  its middle across the road (positive right)
 * @param[in] reach    how far it reaches from there
 * @return true if it may not stand there
 */
bool railTakes( const Track &track, const RailStretch &line, double s, float lateral, float reach );

/**
 * @brief How much the land beside the road is levelled to a ground line.
 * @param[in] line  the line
 * @param[in] s     the distance
 * @return 1 along the line and its mounds, falling to 0 beyond them
 */
float railLevel( const RailStretch &line, double s );

/**
 * @brief A point on a ground line's rails.
 * @param[in] track  the road
 * @param[in] line   the line
 * @param[in] s      the distance
 * @param[in] shift  metres right of the line's middle (a track of two)
 * @return the point
 */
Vec3d linePoint( const Track &track, const RailStretch &line, double s, float shift );

/**
 * @brief The train that passes as the nth along a ground line: any of the lines that fit the place as well as the
 *        track's own and can run on it, a freight train about one in four.
 * @param[in] track  the road
 * @param[in] line   the line
 * @param[in] nth    which passing
 * @return an index into trainLines()
 */
int railTrain( const Track &track, const RailStretch &line, int nth );

/** @brief A car of a passing train. */
struct RailCar
{
    double m_s = 0.0;        ///< its middle
    int    m_part = 0;       ///< 0 TRAIN_NAME, 1 TRAIN_NAME_COACH
    bool   m_turned = false; ///< the last car of a train without an engine stands the other way round
};

/** @brief The trains that pass on a ground line: about one a minute, in turn oncoming and going the car's way. */
class RailTraffic
{
public:
    /** @brief No train. */
    void reset();

    /**
     * @brief Sends and moves the trains.
     * @param[in] dt     the step in seconds
     * @param[in] track  the road
     * @param[in] s      where the car is
     * @param[in] speed  and how fast
     * @return true when a train has just come close by
     */
    bool update( float dt, const Track &track, double s, float speed );

    /**
     * @brief The cars to draw: those of the passing train that are not inside a tunnel mouth.
     * @param[out] out  them
     */
    void cars( std::vector<RailCar> &out ) const;

    /**
     * @brief How far the passing train's track lies from the line's middle.
     * @return metres, positive right
     */
    float shift() const { return m_shift; }

    bool        m_on = false;      ///< a train is under way
    int         m_way = 1;         ///< 1 as the car goes, -1 oncoming
    int         m_train = -1;      ///< which (trainLines())
    double      m_nose = 0.0;      ///< its front
    float       m_shift = 0.0f;    ///< its track
    float       m_wait = 3.0f;     ///< seconds until the next one
    int         m_count = 0;       ///< trains sent
    bool        m_near = false;    ///< it has been heard
    RailStretch m_line;            ///< where
};

/**
 * @brief Where a point of the rails lies (as the world's chunks build the viaduct: the road's bank only across the road).
 * @param[in] track  the road
 * @param[in] s      the distance
 * @param[in] side   the viaduct's side
 * @return the point on the rails
 */
Vec3d railPoint( const Track &track, double s, float side );

/** @brief What happened this update. */
struct TrainEvents
{
    bool m_start = false;   ///< the race began
    bool m_won = false;     ///< the car passed the nose in time
    bool m_lost = false;    ///< the train got to the end first
};

/** @brief The race against the train. */
class TrainRace
{
public:
    /** @brief No train. */
    void reset();

    /**
     * @brief Starts, runs and ends the race.
     * @param[in]  dt       the step in seconds
     * @param[in]  track    the road
     * @param[in]  player   the car
     * @param[in]  enabled  a race may begin (not in races, the demo, or once time is up)
     * @param[out] ev       what happened
     */
    void update( float dt, const Track &track, const PlayerCar &player, bool enabled, TrainEvents &ev );

    /**
     * @brief Whether there is a train to draw.
     * @return true while the race is on or the train still in sight
     */
    bool active() const { return m_running || m_after; }

    bool         m_running = false;   ///< the race is on
    bool         m_after = false;     ///< decided, the train runs on
    double       m_nose = 0.0;        ///< the power car's front
    float        m_speed = 0.0f;      ///< m/s
    float        m_top = 0.0f;        ///< its top speed in this race
    TrainStretch m_stretch;           ///< where
    int          m_lastStage = -1;    ///< the last stage whose train ran
};

}   // namespace sunstreak
