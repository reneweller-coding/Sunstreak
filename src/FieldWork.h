/**
 * @file FieldWork.h
 * @brief The work on the fields: tractors with their implements, harvesters, ox ploughs, water buffaloes, donkey carts
 *        and people planting and reaping (data/fieldwork.txt). A machine drives slowly up and down its field along the
 *        road, turning at the ends; where it is depends on the run's time and its field alone, it keeps at least
 *        FieldWorkClear metres beyond the shoulder and is never solid.
 * @author Rene Weller
 */
#pragma once

#include "MeshBuilder.h"
#include "Season.h"
#include "Tractors.h"
#include "Where.h"

#include <cstdint>
#include <string>
#include <vector>

namespace sunstreak
{

class Track;

constexpr float  FieldWorkClear = 12.0f;   ///< metres a machine keeps beyond the shoulder, at least
constexpr float  FieldWorkDeep = 40.0f;    ///< metres of a field's depth a machine works (so that it stays to be seen)
constexpr double FieldWorkSight = 250.0;   ///< metres ahead a machine is drawn
constexpr int    FieldWorkMost = 4;        ///< machines in sight at once
constexpr int    MachineNearBudget = 1400;  ///< the most triangles of a machine close by
constexpr int    MachineFarBudget = 200;   ///< and from afar

/** @brief What works on a field: the machines first, then the beasts and the people (from OX_PLOUGH on). */
enum class MachineE : uint8_t
{
    TRACTOR,         ///< a tractor of the place's working kind, or of the form the line names
    OLD_TRACTOR,     ///< one of the place's old and small ones
    WALKER,          ///< a two-wheel walking tractor
    COMBINE,         ///< a large combine harvester
    RICE_COMBINE,    ///< a small one on tracks, for rice
    GRAPE,           ///< a grape harvester straddling its row
    COTTON,          ///< a cotton picker
    CANE,            ///< a cane harvester
    STRADDLE,        ///< a vineyard tractor on stilts
    LAVENDER,        ///< a lavender harvester
    OLIVE,           ///< a shaker with its upturned umbrella round an olive tree
    TELEHANDLER,     ///< a loader with a long arm and a bale
    QUAD,            ///< a quad bike with its dog, the sheep before it
    RICE_PLANTER,    ///< a small rice planter with its rider
    THREE_WHEELER,   ///< a farm three-wheeler with its load
    REEL,            ///< an irrigation reel with its long jet
    THRESHER,        ///< a standing thresher with its chaff heap
    DUSTER,          ///< a crop duster low over the field
    DRONE,           ///< a spray drone over the paddy
    IRON_BUFFALO,    ///< long steering bars and a flat cart
    OX_PLOUGH,       ///< a pair of oxen before a plough
    BUFFALO,         ///< a water buffalo drawing a harrow through the paddy
    HORSE_PLOUGH,    ///< one horse before a plough
    HORSE_TEAM,      ///< four horses abreast
    YAK_PLOUGH,      ///< a pair of yaks
    MULE,            ///< a mule before a plough
    CAMEL,           ///< a camel before a plough
    DONKEY_CART,     ///< a donkey cart
    HAY_WAGON,       ///< a wooden hay wagon behind a horse
    CANE_CART,       ///< an ox cart of sugar cane
    FOOT_PLOUGH,     ///< a row of people with foot ploughs
    HOEING,          ///< a row of people hoeing
    PICKERS,         ///< people picking into baskets
    SCYTHERS,        ///< scythes and a hand rake on a steep meadow
    PLANTERS,        ///< people planting by hand
    REAPERS,         ///< people reaping by hand
    COUNT            ///< the number of them
};

/** @brief What a tractor draws. */
enum class ImplementE : uint8_t
{
    NONE,         ///< nothing
    PLOUGH,       ///< a plough, turned earth behind it
    HARROW,       ///< a harrow, gulls after it
    DRILL,        ///< a seed drill
    SPRAYER,      ///< a sprayer with wide booms
    MOWER,        ///< a mower
    TEDDER,       ///< a tedder
    BALER,        ///< a round baler
    TRAILER,      ///< a trailer
    LIFTER,       ///< a potato or beet lifter
    STRAW,        ///< a trolley of straw far over its sides
    CANE_TRAIN,   ///< two trailers of cane
    TUBS,         ///< grape tubs on a trailer
    GRAIN,        ///< a grain cart beside the combine
    BEET,         ///< a trailer of beet
    COUNT         ///< the number of them
};

/**
 * @brief Reads months: "all", "5-8", "11-2" (round the year's end), "3,4,10".
 * @param[in]  text    the field
 * @param[out] months  the bits, January first
 * @return false if a word is wrong
 */
bool readMonths( const std::string &text, uint16_t &months );

/** @brief One line of data/fieldwork.txt. */
struct WorkLine
{
    std::string              m_name;                          ///< what the work is (a traveller's words)
    Where                    m_where;                         ///< where it is done
    uint16_t                 m_months = 0;                    ///< bits, January first
    std::vector<std::string> m_crops;                         ///< the crop looks it is done in (none: any)
    float                    m_chance = 0.0f;                 ///< the share of such fields where it is under way
    MachineE                 m_machine = MachineE::TRACTOR;   ///< who does it
    ImplementE               m_implement = ImplementE::NONE;  ///< with what
    int                      m_count = 1;                     ///< how many side by side, staggered
    int                      m_form = -1;                     ///< a tractor's form the line names (TractorE; -1: the place's)
    std::vector<Color>       m_colours;                       ///< the machines' paints
};

/**
 * @brief The work of data/fieldwork.txt, read again after a reload.
 * @return the lines
 */
const std::vector<WorkLine> &workLines();

/**
 * @brief How many lines of data/fieldwork.txt were wrong.
 * @return the count
 */
int fieldWorkErrors();

/**
 * @brief The work under way on a field: of each name the most particular line that fits, one of them by chance, or none.
 * @param[in] place  the place
 * @param[in] month  0..11
 * @param[in] crop   the look of the field's crop (data/crops.txt)
 * @param[in] hash   the field's own number
 * @return the line, or nullptr
 */
const WorkLine *workFor( const PlaceIs &place, int month, const std::string &crop, uint64_t hash );

/** @brief The part of a field a machine may work: a strip along the road, on one side. */
struct WorkArea
{
    double   m_s0 = 0.0;      ///< its start along the road
    double   m_s1 = 0.0;      ///< its end
    float    m_side = 1.0f;   ///< 1 right of the road, -1 left
    float    m_in = 0.0f;     ///< its edge nearer the road, metres from the centre line
    float    m_out = 0.0f;    ///< its far edge
    float    m_edge = 0.0f;   ///< the shoulder's outer edge, metres from the centre line
    uint64_t m_hash = 0;      ///< the field's own number
};

/** @brief Where a machine is. */
struct WorkPose
{
    double m_s = 0.0;          ///< along the road
    float  m_x = 0.0f;         ///< lateral offset (signed)
    float  m_yaw = 0.0f;       ///< against the road's direction (rad, positive right)
    float  m_driven = 0.0f;    ///< metres driven (the wheels turn by it)
    float  m_straight = 0.0f;  ///< metres done of the straight it is on (0 while it turns)
};

/**
 * @brief The width of the strip a machine works in one pass.
 * @param[in] machine    the machine
 * @param[in] implement  what it draws
 * @return metres
 */
float workWidth( MachineE machine, ImplementE implement );

/**
 * @brief A machine's pace.
 * @param[in] machine  the machine
 * @return m/s
 */
float workSpeed( MachineE machine );

/**
 * @brief Where a machine is at a time: strip by strip across its part of the field and back, turning at the ends. Never
 *        outside the area nor nearer the shoulder than FieldWorkClear.
 * @param[in]  area   the field
 * @param[in]  line   the work
 * @param[in]  which  which of line.m_count
 * @param[in]  time   seconds of the run
 * @param[out] out    the pose
 * @return false if the field is too small for it
 */
bool workPose( const WorkArea &area, const WorkLine &line, int which, double time, WorkPose &out );

/**
 * @brief Builds a machine with its implement and its people, facing +z, its wheels or feet on y = 0, round the middle.
 * @param[out] mb         where the triangles go
 * @param[in]  machine    the machine
 * @param[in]  implement  what it draws (tractors only)
 * @param[in]  paint      its paint
 * @param[in]  far        the light model seen from afar
 * @param[in]  form       a tractor's form
 * @param[in]  country    whose people drive and work (nullptr: anybody)
 * @param[in]  reel       a combine with its reel (false where the reel is drawn turning)
 */
void buildMachine( MeshBuilder &mb, MachineE machine, ImplementE implement, Color paint, bool far,
                   TractorE form = TractorE::LARGE, const char *country = nullptr, bool reel = true );

/** @brief Where a combine's reel turns. */
struct WorkReel
{
    Vector3 m_at{};            ///< its axle's middle in the machine's frame
    float   m_radius = 0.0f;   ///< its radius (0: the machine has none)
    float   m_half = 0.0f;     ///< half its width
};

/**
 * @brief A machine's reel.
 * @param[in] machine  the machine
 * @return it, or one of radius 0
 */
WorkReel workReel( MachineE machine );

/**
 * @brief A reel round the x axis through the origin.
 * @param[out] mb      where the triangles go
 * @param[in]  radius  its radius
 * @param[in]  half    half its width
 * @param[in]  far     the light one
 */
void buildReel( MeshBuilder &mb, float radius, float half, bool far );

/**
 * @brief A machine's name as data/fieldwork.txt writes it.
 * @param[in] machine  the machine
 * @return the name
 */
const char *machineName( MachineE machine );

/**
 * @brief How high over the ground a machine goes: the duster and the drone fly.
 * @param[in] machine  the machine
 * @return metres
 */
inline float workLift( MachineE machine )
{
    return machine == MachineE::DUSTER ? 6.5f : machine == MachineE::DRONE ? 2.6f : 0.0f;
}

/**
 * @brief How far behind a machine's middle its work shows (turned earth begins there).
 * @param[in] machine    the machine
 * @param[in] implement  what it draws
 * @return metres, 0 for no turned earth
 */
float workEarthFrom( MachineE machine, ImplementE implement );

/**
 * @brief The strip of turned earth behind a plough, one metre long from z = 0 towards -z.
 * @param[out] mb     where the triangles go
 * @param[in]  width  how wide
 */
void buildTurnedEarth( MeshBuilder &mb, float width );

/** @brief Work under way on a field near the car. */
struct WorkJob
{
    WorkArea m_area;   ///< where on it
    WorkLine m_line;   ///< what (a copy: the table may be read again)
    TractorE    m_form = TractorE::LARGE;   ///< a tractor's form
    const char *m_country = nullptr;        ///< whose people
};

/** @brief The work on the fields round the car. */
class FieldHands
{
public:
    /** @brief Forgets all (a new run). */
    void reset() { m_jobs.clear(), m_at = -1e9; }

    /**
     * @brief Looks for the fields with work ahead, when the car has moved far enough.
     * @param[in] track    the road
     * @param[in] seasons  how the seasons run
     * @param[in] s        the car's distance along the road
     */
    void update( const Track &track, const SeasonClock &seasons, double s );

    /**
     * @brief The jobs found, nearest first: at most FieldWorkMost machines together.
     * @return them
     */
    const std::vector<WorkJob> &jobs() const { return m_jobs; }

private:
    std::vector<WorkJob> m_jobs;         ///< them
    double               m_at = -1e9;    ///< where the car was when they were looked for
};

}   // namespace sunstreak
