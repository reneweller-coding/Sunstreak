/**
 * @file Models.h
 * @brief Every 3D model of the game, made in code: props, road furniture, the player's cars and the traffic.
 *
 * Models are built with +x to the left, +y up and +z forward. Props stay on the CPU (MeshBuilder) and are baked
 * into the world's chunks; the vehicles, cones and shadows are uploaded once and drawn per object.
 *
 * @author Rene Weller
 */
#pragma once

#include "Local.h"
#include "Plates.h"
#include "Biome.h"
#include "Everyday.h"
#include "MeshBuilder.h"
#include "People.h"

#include <raylib.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace sunstreak
{

class Models;
struct LateBuild;
struct MemTally;

/**
 * @brief Adds what waits to be uploaded and the everyday templates to a tally.
 * @param[in,out] late  what is built where wanted (nullptr: nothing)
 * @param[in,out] t     the tally
 */
void lateMemory( LateBuild *late, MemTally &t );
struct Ride;
struct ScriptName;

/**
 * @brief The vehicle of a service that drives in a place: the one whose home is the region, else the country's, else the
 *        shape named prefix itself (POLICE_CAR, AMBULANCE, FIRE_ENGINE).
 * @param[in] models  the models (Models::m_policeModel)
 * @param[in] place   the place
 * @param[in] prefix  the shapes' name prefix
 * @return its index in Models::m_traffic (-1: none)
 */
int serviceModel( const Models &models, const BiomeDef &place, std::string_view prefix );

/**
 * @brief Which flash of Models::m_policeFlash a light bar shows.
 * @param[in] lamps  VehicleModel::m_lamps
 * @param[in] phase  0 or 1, alternating
 * @return the index: red and blue alternate, one colour flashes left and right
 */
inline int flashMesh( uint8_t lamps, int phase )
{
    if ( lamps == 2 ) return phase ? 1 : 2;
    if ( lamps == 1 ) return phase ? 3 : 0;
    return phase ? 1 : 0;
}

constexpr int CarCount = 4;      ///< cars the player can choose (and rivals and local heroes drive)
constexpr int BikeCount = 10;    ///< motorcycles the player can choose, after the cars
constexpr int DriveCount = CarCount + BikeCount;   ///< everything the player can choose
/** The snowmobile's number, behind all the others: the Antarctic places lend it (Sled.h); it is not in the garage. */
constexpr int SledIndex = DriveCount;
constexpr int PaintCount = 14;   ///< paints per car
constexpr int RimCount = 7;      ///< rim finishes
constexpr int DecalCount = 7;    ///< decals (0: none)

/** @brief How the player's car looks: the garage's choices. */
struct Livery
{
    int m_car = 0;          ///< which car
    int m_paint = 0;        ///< body paint
    int m_rims = 0;         ///< rim finish
    int m_decal = 0;        ///< decal
    int m_decalColor = 1;   ///< the decal's colour (a paint)
    int m_patch = -1;       ///< a chopper's rider wears this club's patch (its number in clubs(), -1 none)

    /**
     * @brief Compares two liveries.
     * @param[in] o  the other
     * @return true if they look the same
     */
    bool operator==( const Livery &o ) const = default;
};

/** @brief The player's motorcycle on the card: the pieces of RideParts (Riders.h), each drawn on its own. */
struct BikeMeshes
{
    Mesh    m_frame{};     ///< all that stands still against the machine
    Mesh    m_front{};     ///< what steers
    Mesh    m_wheel[2]{};  ///< front and rear wheel, each about its own middle
    Mesh    m_rider{};     ///< the rider
    Mesh    m_greeting{};  ///< and the same greeting another motorcyclist
    Mesh    m_pillion{};   ///< the passenger
    Vector3 m_axle[2]{};   ///< the wheels' middles
    Vector3 m_steerAt{};   ///< a point on the steering axis
    float   m_rake = 0;    ///< the axis leans back by this (rad)
    Vector3 m_eyes{};      ///< the rider's eyes
    bool    m_on = false;  ///< built: the player is on a motorcycle
    bool    m_sled = false;   ///< or on the snowmobile: m_wheel holds the skis, m_axle their pivots
    Mesh    m_belt[4]{};      ///< the snowmobile's lugs (SledBeltFrames)
};

/** @brief A car or a motorcycle the player can drive. */
struct CarSpec
{
    const char *m_name;        ///< shown in the menu
    float       m_topSpeed;    ///< m/s without boost
    float       m_accel;       ///< acceleration factor
    float       m_grip;        ///< steering grip factor
    float       m_length;      ///< metres
    float       m_width;       ///< metres
    int         m_cylinders;   ///< engine cylinders (sound; on a motorcycle 2 is a V-twin, 3 an even twin)
    float       m_idle;        ///< idle rpm
    float       m_redline;     ///< redline rpm
    float       m_bright;      ///< engine tone brightness (1 neutral)
    float       m_dirt;        ///< grip on gravel and sand against asphalt
    bool        m_bike = false;            ///< a motorcycle: it leans, and its rider can fall off
    TwoE        m_two = TwoE::SCOOTER;     ///< which kind (motorcycles only)
    const char *m_engine = "";             ///< the engine's name in the garage
    float       m_brake = 1.0f;            ///< braking factor (the courier career's workshop; else 1)
    float       m_tank = 1.0f;             ///< how long the boost lasts (the courier career's; else 1)
    bool        m_sled = false;            ///< the snowmobile: a motorcycle's ways (m_bike) on skis and a track
};

/**
 * @brief The specification of a car or a motorcycle.
 * @param[in] index  0..DriveCount-1 (the motorcycles from CarCount on), or SledIndex
 * @return its data
 */
const CarSpec &carSpec( int index );

/**
 * @brief The name of a paint.
 * @param[in] index  0..PaintCount-1
 * @return its name
 */
const char *paintName( int index );

/**
 * @brief The colour of a paint.
 * @param[in] index  0..PaintCount-1
 * @return its colour
 */
Color paintColor( int index );

/**
 * @brief The name of a rim finish.
 * @param[in] index  0..RimCount-1
 * @return its name
 */
const char *rimName( int index );

/**
 * @brief The name of a decal.
 * @param[in] index  0..DecalCount-1
 * @return its name
 */
const char *decalName( int index );

/** @brief Which way a prop turns. */
enum class FacingE : uint8_t
{
    FREE,    ///< any way
    ROAD,    ///< its front (+x) towards the road
    ALONG,   ///< along the road (its -z face towards the driver)
};

constexpr Vector3 TurbineHub = { 0.0f, 42.6f, -1.8f };   ///< where a wind turbine's blades turn (in its model)

/** @brief How a moving part of a shape moves. */
enum class MoveE : uint8_t
{
    TURN,    ///< steadily round its axis
    NOD,     ///< back and forth by an angle, evenly
    SWING,   ///< back and forth like a pendulum, lingering at the ends and a little different each time
};

/** @brief A part of a shape that moves about a pivot: the mesh is in the shape's own coordinates, at rest. */
struct PartModel
{
    MeshBuilder m_mesh;                         ///< its triangles, at rest
    Mesh        m_gpu{};                        ///< the same on the GPU
    MoveE       m_move = MoveE::TURN;           ///< how it moves
    Vector3     m_pivot{};                      ///< the point it moves about
    Vector3     m_axis = { 0.0f, 0.0f, 1.0f };  ///< the axis it moves about (unit)
    float       m_amount = 1.0f;                ///< TURN: radians per second; NOD, SWING: the angle either way (rad)
    float       m_period = 4.0f;                ///< NOD, SWING: seconds for a full movement there and back
    bool        m_wind = false;                 ///< the wind drives it (it turns faster in a storm)
    bool        m_keyed = false;                ///< it uses the key colours A, B, C (it is painted for each place)
};

/**
 * @brief The angle a part stands at.
 * @param[in] part   the part
 * @param[in] time   seconds (the wind's own time for a part the wind drives)
 * @param[in] phase  where in its movement it starts, 0..1 (a turn)
 * @return the angle about its axis (rad)
 */
float partAngle( const PartModel &part, float time, float phase );

/**
 * @brief The matrix that carries a part's mesh from rest to where it stands, in the shape's own coordinates.
 * @param[in] part   the part
 * @param[in] angle  partAngle()
 * @return the matrix
 */
Matrix partMatrix( const PartModel &part, float angle );

/** @brief The meshes of a data shape without moving parts. */
struct ShapeMeshes
{
    MeshBuilder m_near;               ///< up close
    MeshBuilder m_far;                ///< from afar
    float       m_footprint = 0.0f;   ///< its larger side on the ground (m)
    mutable std::atomic<uint32_t> m_used{ 0 };   ///< the stage it was last asked for in
};

/**
 * @brief The meshes of the data shapes, each built when first asked for: thousands of them, of which a drive sees only
 *        those of the places it passes. Threads may share it (the world's worker and the main thread). What nobody asked
 *        for during the last stages is taken out by nextStage(), and freed once nobody can still be reading it.
 */
class ShapeCache
{
public:
    ShapeCache() = default;
    ShapeCache( const ShapeCache & ) = delete;
    ShapeCache &operator=( const ShapeCache & ) = delete;

    /** @brief Frees what was built. */
    ~ShapeCache() { reset( 0 ); }

    /**
     * @brief Forgets what was built. Nothing may be asking meanwhile.
     * @param[in] size  how many shapes there are
     */
    void reset( size_t size );

    /** @brief A new stage begins: what nobody asked for during the last two is taken out (main thread). */
    void nextStage();

    /**
     * @brief Whether shapes were taken out and not yet freed.
     * @return true if so
     */
    bool retired() const { return !m_retired.empty(); }

    /**
     * @brief Frees shapes that were taken out. A chunk that was being baked when they were must be done.
     * @param[in] most  how many at most
     */
    void freeRetired( size_t most );

    /**
     * @brief A shape's meshes, built now if this is the first time.
     * @param[in] i  its index in dataShapes()
     * @return them
     */
    const ShapeMeshes &get( size_t i ) const;

    /**
     * @brief How much is built (tests, the memory report).
     * @param[out] bytes  what the meshes take
     * @return how many shapes
     */
    size_t built( size_t &bytes ) const;

private:
    std::unique_ptr<std::atomic<const ShapeMeshes *>[]> m_slots;      ///< per shape, null until built
    size_t                                              m_size = 0;   ///< how many slots
    std::vector<const ShapeMeshes *>                    m_retired;    ///< taken out, to be freed (main thread only)
    std::atomic<uint32_t>                               m_stage{ 1 };   ///< counts the stages
};

/** @brief A vehicle to park along a town's streets. */
struct ParkedModel
{
    std::shared_ptr<const MeshBuilder> m_full;   ///< up close (an everyday car's is shared by its paints)
    std::shared_ptr<const MeshBuilder> m_far;    ///< from afar (LOD)
    float       m_length = 4.0f;   ///< metres
    float       m_width = 1.8f;    ///< metres
    uint32_t    m_fleets = 0;      ///< the regions it belongs to (a bit per FleetE; 0: everywhere)
    Vector2     m_ends{};          ///< where its rear and its front plate sit (z)
    bool        m_keyed = false;   ///< its models are in the key colours
    Color       m_paint{};         ///< and then the paint that stands in for them

    /** @return the colours to append m_full and m_far with (nullptr: as they are) */
    std::array<Color, 3> keys() const { return { m_paint, m_paint, m_paint }; }
};

/** @brief A traffic vehicle's mesh and size. */
struct VehicleModel
{
    mutable Mesh m_mesh{};                   ///< on the GPU
    mutable Mesh m_far{};                    ///< the same from afar and in the shadow map (none: m_mesh serves)
    int          m_later = -1;               ///< the data shape whose meshes are made when first drawn (uploadLater())
    float     m_length = 4;                  ///< metres
    float     m_width = 1.8f;                ///< metres
    bool      m_truck = false;               ///< slow and long
    uint32_t  m_fleets = 0;                  ///< the regions it belongs to (a bit per FleetE; 0: everywhere)
    uint8_t   m_where = 0;                   ///< 0 anywhere, 1 in cities, 2 in the country
    float     m_pace = 1.0f;                 ///< its speed against an ordinary car
    PropKindE m_animal = PropKindE::COUNT;   ///< an animal crossing the road (COUNT: a vehicle)
    bool      m_police = false;   ///< a patrol car, an ambulance or a fire engine (never spawned as everyday traffic)
    Vector3   m_light{};          ///< the middle of its light bar
    uint8_t   m_lamps = 0;        ///< its lamps: 1 red, 2 blue, 3 both
    float     m_mass = 0.0f;      ///< kg (0: from its size, crashMass())
    bool      m_twoWheeler = false;   ///< a scooter with its rider, who come apart in a crash
    bool      m_signature = false;    ///< a data shape that drives: spawned by its "drives" share only
    bool      m_everyday = false;     ///< a region's everyday car: spawned by data/traffic.txt's mix only
    bool      m_ridden = false;       ///< an everyday two-wheeler: spawned by the mix's "two" only
    int       m_greetModel = -1;      ///< a motorcycle's twin whose rider greets (-1: none, a scooter or a car)
    int       m_fistModel = -1;       ///< a club member's twin who shakes a fist (-1: none)
    Look      m_rides[2];             ///< who sits on it (the second a passenger), for when they come off
    Mesh      m_bare{};               ///< a two-wheeler without its rider
    Mesh      m_bareFar{};   ///< the same from afar
    Vector3   m_tailLamp{};   ///< a two-wheeler's one tail and brake lamp
    Vector3   m_turnRear{};   ///< its right rear indicator (the left one mirrors it)
    Vector3   m_turnFront{};   ///< its right front indicator
    Vector3   m_headLamp{};   ///< its headlight
    Color     m_shirt{};              ///< its rider's shirt
    Color     m_helmet{};             ///< and helmet
    bool      m_pillion = false;      ///< a second rider behind, who comes off too
    Color     m_shirt2{};             ///< the pillion's shirt
    Color     m_helmet2{};            ///< and helmet
    uint8_t   m_load = 0;             ///< what is on its rack (LoadE), which tumbles off in a crash (0: nothing)
    bool      m_group = false;        ///< comes in small groups (touring motorcycles)
    bool      m_harvest = false;      ///< on the road at harvest time only (a tractor with its loaded trailer)
    int8_t    m_tractor = -1;         ///< a tractor's form (TractorE; -1: none): spawned by data/machines.txt only
    Color     m_paint{};              ///< and its paint
    int8_t    m_ice = -1;             ///< which vehicle of the ice (IceE; -1: none): spawned over a piste only
    PlateKindE m_plateKind = PlateKindE::CAR;   ///< whose plates it carries (lorries and two-wheelers by their flags)
};

/**
 * @brief Builds and sends to the card the meshes of a vehicle that has only its data shape so far (the police cars,
 *        ambulances and fire engines of every country: of over a hundred, a drive sees one or two). Main thread only.
 * @param[in] vm  the vehicle (m_later >= 0)
 */
void uploadLater( const VehicleModel &vm );

/**
 * @brief Builds a place-name sign on two posts, its face towards -z (the driver, with the road's heading as yaw).
 * @param[out] out    where the triangles go
 * @param[in]  text   the name (upper case)
 * @param[in]  style  0 white, 1 yellow, 2 white with a red border, 3 blue, 4 green (CountryInfo::m_townSign)
 * @param[in]  cap    letter height (m)
 * @param[in]  lift   height of the board's lower edge (m)
 * @param[in]  posts  stand it on posts
 * @param[in]  local  the name in the country's own script, above the Latin one (nullptr: none)
 */
void buildPlaceSign( MeshBuilder &out, std::string_view text, int style, float cap = 0.42f, float lift = 1.4f,
                     bool posts = true, const ScriptName *local = nullptr );

/**
 * @brief The gantry before a fork of the world tour: a green board over each carriageway with where it leads.
 * @param[out] out        where the triangles go (+x is the driver's left, the boards face -z)
 * @param[in]  left       where the left carriageway leads
 * @param[in]  right      where the right one leads
 * @param[in]  halfWidth  half the road's paved width
 */
void buildForkSign( MeshBuilder &out, std::string_view left, std::string_view right, float halfWidth );

/**
 * @brief Builds a speed limit sign on its post, its face towards -z: a red ring, or a white board (North America).
 * @param[out] out    where the triangles go
 * @param[in]  limit  the number
 * @param[in]  board  a white board with SPEED LIMIT over the number
 */
void buildSpeedSign( MeshBuilder &out, int limit, bool board );

struct DataShape;
struct SignatureShape;

/**
 * @brief Whether a data shape is a vehicle (it has a `vehicle`, `carbody` or `cabfront` line).
 * @param[in] shape  the shape
 * @return it is
 */
bool vehicleShape( const DataShape &shape );

/**
 * @brief Whether a data shape lies on the ground as it is (it has a `drape` line): colonies, camps, things on the snow.
 *        Every point of it is lifted by what the ground under it rises, so that nothing of it needs a floor.
 * @param[in] shape  the shape
 * @return it does
 */
bool drapedShape( const DataShape &shape );

/**
 * @brief Builds a landmark of data/landmarks from its lines (ModelsWorld.cpp; the language is described there).
 * @param[out] m        where the triangles go
 * @param[in]  shape    the shape
 * @param[out] parts    where its moving parts (part ... end) go; nullptr: they stand at rest in m
 * @param[in]  rounded  a vehicle: its boxes' edges and its wheels rounded off
 * @param[in]  driven   it is built for the traffic: lighter wheels, two-wheelers and stripes (buildDriven())
 * @return how many lines it got wrong
 */
int buildDataShape( MeshBuilder &m, const DataShape &shape, std::vector<PartModel> *parts = nullptr,
                    bool rounded = false, bool driven = false );

/** @brief A data shape made ready to drive. */
struct DrivenShape
{
    MeshBuilder m_mesh;           ///< centred, facing +z, its wheels on y = 0, not yet tagged
    float       m_length = 4.0f;  ///< metres
    float       m_width = 1.8f;   ///< metres, without what stands out high up (mirrors, a load)
    Vector3     m_shift{};        ///< what was taken off the shape's coordinates to centre it
};

/**
 * @brief Builds a data shape as it drives: rounded up close, plain from afar, its key colours painted, centred, and up
 *        close given lamps and plate boards where its body does not reach them.
 * @param[in] shape  the shape
 * @param[in] sig    how it drives
 * @param[in] paint  which of its paints
 * @param[in] far    the plain form for afar
 * @param[in] bare   without its people (a two-wheeler whose rider was thrown off)
 * @return it
 */
DrivenShape buildDriven( const DataShape &shape, const SignatureShape &sig, size_t paint, bool far, bool bare );

/** @brief Everything that drives, built at once (the memory report; the game builds it place by place). */
struct LateMeshes
{
    std::vector<DrivenShape> m_driven;     ///< every mesh of the shapes that drive
    std::vector<MeshBuilder> m_everyday;   ///< per BodyE its near and far template, in the key colours
    std::vector<MeshBuilder> m_rides;      ///< the everyday two-wheelers: near, far, and both without riders
};

/**
 * @brief Whose plates a model carries, by its name.
 * @param[in] name  the model's or the shape's name
 * @return the kind (lorries and two-wheelers are told apart by their flags)
 */
PlateKindE plateKindOf( const std::string &name );

/** @return every everyday two-wheeler the data's countries ask for: each kind and part of the world, its riders */
std::vector<Ride> allRides();

/** @return every mesh of everything that drives, built on two threads */
LateMeshes buildLate();

/**
 * @brief What the models take in memory, part by part, as text (needs no GL context: it builds what the game builds).
 * @return the report
 */
std::string modelMemoryReport();

/** @brief All models: the cars, the traffic, the props and landmarks, the signs, built once on the CPU. */
class Models
{
public:
    /** @brief Builds every model (needs a GL context for the uploads). */
    void build();

    /** @brief Builds only the props, their far copies included, without a GL context (the tests). */
    void buildScenery();

    /** @brief Frees the GPU meshes. */
    void unload();

    /**
     * @brief Gives everything that drives and is built only where it is wanted its slot in m_traffic, without a mesh:
     *        the everyday two-wheelers and cars and the data shapes that drive (needs no GL context).
     */
    void layoutTraffic();

    /**
     * @brief The slots of everything built late that the traffic of a place can pick.
     * @param[in] place  the place
     * @return them, sorted
     */
    std::vector<int> trafficSlots( BiomeE place ) const;

    /**
     * @brief Has the vehicles of a place built off the main thread; pumpLate() uploads them. Cheap when asked again.
     * @param[in] place  the place
     */
    void wantTraffic( BiomeE place );

    /**
     * @brief Waits until all vehicles of a place are there: before the first one is spawned in a race, so that a seed
     *        brings the same traffic however fast a computer builds.
     * @param[in] place  the place
     * @return how long it waited (ms; 0: all was there)
     */
    float needTraffic( BiomeE place );

    /**
     * @brief Whether a model's meshes and sizes are there.
     * @param[in] model  its index in m_traffic
     * @return true if it may be spawned
     */
    bool ready( int model ) const;

    /**
     * @brief Waits for one model (nothing to do when ready()).
     * @param[in] model  its index in m_traffic
     */
    void needModel( int model );

    /**
     * @brief Has a train built off the main thread.
     * @param[in] line  its index in trainLines() (another number: nothing)
     */
    void wantTrain( int line );

    /**
     * @brief Waits for a train: before it is drawn.
     * @param[in] line  its index in trainLines() (another number: nothing)
     */
    void needTrain( int line );

    /**
     * @brief Uploads what was built.
     * @param[in] most  how many vehicles or trains at most (a frame takes a few)
     */
    void pumpLate( size_t most );

    /**
     * @brief A new stage begins, or a new drive: the vehicles, trains and data shapes that neither the places at hand nor
     *        those of the last stage use are thrown away, a few a frame by dropOld(), so that a long tour takes no more
     *        memory than a short one. Whatever is wanted again is built again.
     */
    void nextStage();

    /**
     * @brief Throws away what nextStage() found unused.
     * @param[in] most    how many vehicles or trains at most (a frame takes a few)
     * @param[in] shapes  the data shapes taken out may be freed too: no chunk that began before is still being baked
     */
    void dropOld( size_t most, bool shapes );

    /**
     * @brief Whether data shapes wait to be freed.
     * @return true if so
     */
    bool shapesRetired() const { return m_shapeCache.retired(); }

    /** @brief Stops the building: what is queued is dropped and what is being built finished (before reloadData()). */
    void finishLate();

    /**
     * @brief The model of an everyday two-wheeler.
     * @param[in] kind     the machine
     * @param[in] fleet    whose people ride it
     * @param[in] variant  which of them (any number)
     * @return its index in m_traffic, -1 while none is built or none of the kind rides there
     */
    int rideModel( TwoE kind, FleetE fleet, int variant ) const;

    /**
     * @brief The model of a motorcycle club's member.
     * @param[in] club     its number in clubs()
     * @param[in] fleet    the part of the world it rides in
     * @param[in] variant  0..ClubVariants-1, 0 the road captain (any number)
     * @return its index in m_traffic, -1 where the club does not ride there
     */
    int clubModel( int club, FleetE fleet, int variant ) const;

    /**
     * @brief Has a model built off the main thread: it will be needed soon (nothing to do when ready()).
     * @param[in] model  its index in m_traffic
     */
    void wantModel( int model );

    /**
     * @brief A prop's triangles.
     * @param[in] kind     which prop
     * @param[in] variant  any number; picks one of the kind's variants
     * @return its model
     */
    const MeshBuilder &prop( PropKindE kind, uint64_t variant ) const;

    /**
     * @brief How big a prop is for collisions.
     * @param[in] kind  which prop
     * @return its radius at scale 1 (0: the car passes through)
     */
    float propRadius( PropKindE kind ) const { return m_radius[static_cast<size_t>( kind )]; }

    /**
     * @brief A prop as seen from afar (LOD): its small parts and dark panes left out, the lit windows kept.
     * @param[in] kind     which prop
     * @param[in] variant  the same number as for prop()
     * @return its far model (empty for props too small to see from afar)
     */
    const MeshBuilder &propFar( PropKindE kind, uint64_t variant ) const;

    /**
     * @brief A tree or bush as seen close by, round and full (Trees.h).
     * @param[in] kind     which prop
     * @param[in] variant  the same number as for prop()
     * @return its round model; prop()'s for everything else
     */
    const MeshBuilder &propRound( PropKindE kind, uint64_t variant ) const;

    /** @brief Builds the props and their far and round models only, no vehicles and no meshes (tests, model sheets). */
    void buildPropModels();
    bool m_propsBuilt = false;   ///< buildPropModels() has run (Game::prewarm()): build() leaves it

    /**
     * @brief A prop's moving parts (its prop() model has none of them; propFar() has them at rest).
     * @param[in] kind     which prop
     * @param[in] variant  the same number as for prop()
     * @return the parts (none for most props)
     */
    const std::vector<PartModel> &parts( PropKindE kind, uint64_t variant ) const;

    /**
     * @brief Which of a kind's variants a number picks.
     * @param[in] kind     which prop
     * @param[in] variant  any number
     * @return its index
     */
    size_t variantIndex( PropKindE kind, uint64_t variant ) const;

    /**
     * @brief The variant of the landmarks that is a data shape of this name.
     * @param[in] name  e.g. "PARK_VAN"
     * @return the variant, or -1
     */
    int shapeVariant( const std::string &name ) const;

    /**
     * @brief One moving part by its numbers.
     * @param[in] kind     which prop
     * @param[in] index    variantIndex()
     * @param[in] part     which of its parts
     * @return the part, nullptr if there is none (the data files were reloaded since)
     */
    const PartModel *part( PropKindE kind, size_t index, size_t part ) const;

    /**
     * @brief Adds a moving part to the prop variant that was added last (while the models are built).
     * @param[in] kind    which prop
     * @param[in] move    how it moves
     * @param[in] pivot   the point it moves about
     * @param[in] axis    the axis
     * @param[in] amount  TURN: turns per minute; NOD, SWING: degrees either way
     * @param[in] period  NOD, SWING: seconds there and back
     * @param[in] wind    the wind drives it
     * @return its mesh, to build the part into
     */
    MeshBuilder &addPart( PropKindE kind, MoveE move, Vector3 pivot, Vector3 axis, float amount, float period,
                          bool wind );

    /**
     * @brief How wide a kind's models stand on the ground (to lay out plots).
     * @param[in] kind  which prop
     * @return the widest of its variants at scale 1 (m)
     */
    float propFootprint( PropKindE kind ) const { return m_footprint[static_cast<size_t>( kind )]; }

    /**
     * @brief How wide one landmark stands on the ground (to lay out plots).
     * @param[in] variant  which LANDMARK
     * @return its larger side (m)
     */
    float landmarkFootprint( int variant ) const
    {
        const size_t v = static_cast<size_t>( variant );
        if ( const size_t shape = lazyShape( PropKindE::LANDMARK, v ); shape != NotLazy )
            return m_shapeCache.get( shape ).m_footprint;
        return v < m_landmarkFootprint.size() ? m_landmarkFootprint[v] : 0.0f;
    }

    /**
     * @brief How many data shapes are built so far (those with moving parts are not counted: they are built at once).
     * @param[out] bytes  what their meshes take
     * @return how many
     */
    size_t shapesBuilt( size_t &bytes ) const { return m_shapeCache.built( bytes ); }

    /**
     * @brief The default colours of a prop with key colours.
     * @param[in] kind  which prop
     * @return three colours, or nullptr if the kind has no key colours
     */
    const Color *keys( PropKindE kind ) const
    {
        const auto &k = m_keys[static_cast<size_t>( kind )];
        return k[0].a ? k.data() : nullptr;
    }

    /**
     * @brief Which way a prop turns.
     * @param[in] kind  which prop
     * @return its facing
     */
    FacingE facing( PropKindE kind ) const { return m_facing[static_cast<size_t>( kind )]; }

    /**
     * @brief Builds the player's car as the garage dressed it (again only when the livery changed).
     * @param[in] livery  car, paint, rims and decal
     */
    void buildLivery( const Livery &livery );

    /** @brief The player's vehicle as built by buildLivery() and buildPlayerPlate(): what a second player has of its own. */
    struct PlayerMeshes
    {
        Mesh                   m_livery{};       ///< m_livery
        Mesh                   m_liveryFar{};    ///< m_liveryFar
        Mesh                   m_liveryBody{};   ///< m_liveryBody
        Mesh                   m_liveryWheel{};  ///< m_liveryWheel
        std::array<Vector3, 2> m_wheelAt{};      ///< m_liveryWheelAt
        Livery                 m_of{};           ///< m_liveryOf
        BikeMeshes             m_bike{};         ///< m_bike
        Mesh                   m_plate{};        ///< m_playerPlate
        std::string            m_plateOf;        ///< m_playerPlateOf
    };

    /**
     * @brief Trades the player's vehicle with another one set aside.
     * @param[in,out] other  the other
     */
    void swapDress( PlayerMeshes &other );

    /**
     * @brief Frees a vehicle set aside.
     * @param[in,out] dress  it
     */
    void unloadDress( PlayerMeshes &dress );

    /**
     * @brief A motorcycle with its rider in one piece, for a ghost (built when first asked for, or another one).
     * @param[in] car    which (the motorcycles' indices, carSpec())
     * @param[in] paint  its paint
     * @return the mesh
     */
    const Mesh &ghostBike( int car, int paint );

    /**
     * @brief A rival's motorcycle with its rider in one piece (each machine and paint built once and kept).
     * @param[in] car    which (the motorcycles' indices, carSpec())
     * @param[in] paint  its paint
     * @return the mesh
     */
    const Mesh &rivalBike( int car, int paint );

    /**
     * @brief Builds the player's number plate (again if it changed).
     * @param[in] country  the home country (empty: no plate)
     * @param[in] text     what it says (empty: no plate)
     */
    void buildPlayerPlate( const std::string &country, const std::string &text );

    std::array<MeshBuilder, 96>
        m_post;   ///< delineator post by style (postStyle() in Local.h: scheme * 8 + body) and side (the traffic's own 0, the other 1): style * 2 + side
    std::array<MeshBuilder, 3>
        m_chevronRight;   ///< warning board, arrow to the driver's right (CountryInfo::m_chevrons)
    std::array<MeshBuilder, 3> m_chevronLeft;   ///< warning board, arrow to the driver's left
    std::array<MeshBuilder, 3> m_lamp;   ///< street lamp, its arm along +z, by light (LampWarm, LampSodium, LampCool)
    std::array<MeshBuilder, 3>
        m_utilityPole;   ///< pole of an overhead line, its arm across the road: wood, concrete, steel (BiomeDef::m_poleKind - 1)
    std::array<MeshBuilder, 4>
        m_jumpSign;   ///< crest warning by CountryInfo::m_warn: red triangle, on yellow, yellow diamond, black on yellow
    std::vector<MeshBuilder> m_flags;        ///< a flag on its pole per country (countryAt order), facing -z
    MeshBuilder              m_borderPost;   ///< customs booth and raised barrier, front (+x) to the road

    /**
     * @brief One of the player's cars in plain paint (rivals, ghosts), painted and sent to the card when first drawn: of
     *        the fourteen paints of each only a few are ever seen.
     * @param[in] car    which car
     * @param[in] paint  which paint
     * @param[in] far    the one from afar and in the shadow map
     * @return its mesh
     */
    const Mesh &playerCar( int car, int paint, bool far ) const;

    /**
     * @brief Adds what the models take to a tally (MemLog.h).
     * @param[in,out] t  the tally
     */
    void memory( MemTally &t ) const;
    std::array<std::array<MeshBuilder, 2>, CarCount>
        m_carShapes;   ///< the cars up close and from afar in the key colours, their wheels tagged
    mutable std::array<std::array<std::array<Mesh, 2>, PaintCount>, CarCount>
                              m_playerCars{};        ///< those painted so far (playerCar())
    Mesh                      m_livery{};            ///< the player's own car, dressed in the garage
    Livery                    m_liveryOf{};          ///< what m_livery shows
    Mesh                      m_liveryFar{};         ///< the same from afar: it casts the car's shadow
    Mesh                      m_liveryBody{};        ///< the same without its wheels (they turn and steer, drawn apart)
    Mesh                      m_liveryWheel{};       ///< one of its wheels, its axle along x, its hub on +x
    std::array<Vector3, 2>    m_liveryWheelAt{};     ///< its left front and left rear wheels' centres (+x is left)
    BikeMeshes                m_bike{};              ///< the player's motorcycle, if it is one he rides
    Mesh                      m_ghostBike{};         ///< ghostBike()
    int                       m_ghostBikeOf = -1;    ///< and whose it is (car and paint)
    std::map<int, Mesh>       m_rivalBikes;          ///< rivalBike(), by car and paint
    std::vector<VehicleModel> m_traffic;             ///< traffic, paints included
    std::vector<ParkedModel>  m_parked;   ///< what parks along a town's streets: everyday cars, and what each region drives
    std::vector<MeshBuilder> m_parkedBodies;   ///< the everyday bodies in key colours, per BodyE parked and from afar
    std::vector<Vector2>     m_parkedSizes;    ///< their width and length, per BodyE
    std::vector<Vector2>     m_parkedEnds;     ///< where their rear and front plates sit (z), per BodyE
    std::vector<std::vector<int>>
        m_signatureModel;   ///< per signatureShapes(): its traffic models, one a paint
    std::vector<int>          m_creatureModel;       ///< per data shape: its traffic model if it swims (-1: none)
    std::map<std::string, int> m_roamModel;          ///< per species of a "roam" line: its traffic model when it crosses
    std::vector<std::vector<int>> m_everydayModel;   ///< per BodyE and paint (data/traffic.txt): its model, or -1
    std::vector<std::vector<int>> m_rideModel;       ///< per TwoE and fleet: the everyday two-wheelers' models
    std::vector<std::vector<int>> m_clubModel;       ///< per club and fleet: its members' models
    size_t                        m_rideFirst = 0;   ///< the first slot built late (the everyday two-wheelers begin them)
    size_t                    m_creatureFirst = 0;   ///< the first creature in m_traffic (they come last)
    std::vector<int>
        m_policeModel;   ///< per data shape: its model if a patrol car, ambulance or fire engine (-1: none)
    std::array<Mesh, 4> m_policeFlash{};   ///< a flash of the light bar: red right, blue left, blue right, red left
    Mesh                m_puddle{};        ///< a puddle the rain left on the road, -z ahead
    Mesh                m_playerPlate{};   ///< the player's number plate, facing -z (none: no vertices)
    std::string         m_playerPlateOf;   ///< what m_playerPlate shows (style, code, text)
    std::vector<Mesh>   m_hitchhikers;     ///< the HITCHHIKER shapes, +x towards the road
    std::vector<char>   m_hitchhikerRides;   ///< of them, who can ride pillion on a motorcycle
    std::array<Mesh, 3> m_couriers{};      ///< COURIER_PARCEL, COURIER_MEDIC, COURIER_OFFICER
    Mesh                m_waitingMark{};   ///< WAITING_MARK: the arrow over whoever waits for the player
    std::vector<std::array<Mesh, 2>> m_trains;   ///< per train (trainLines()): its power car and a coach, +z ahead

    /** @brief Frees the trains' meshes. */
    void unloadTrains();
    std::vector<Mesh>                m_sky;      ///< the spectacles' SKY_ shapes (SkyModelE order)
    std::array<std::array<Mesh, WorksVariants>, WorksLines> m_worksLine{};   ///< road works: along the lane line
    std::array<std::array<Mesh, 2>, WorksSigns>             m_worksSign{};   ///< what announces them, arrow left / right
    std::array<Mesh, WorksMachines>                         m_worksMachine{};   ///< their machines
    Mesh                                                    m_worksArm{};       ///< the dummy flagman's waving arm
    Mesh                                                    m_worksFlag{};      ///< the flagman's flag
    std::array<Mesh, 7>              m_debris{};   ///< pieces off a crash: a mirror, a hubcap, a strip of bumper, the loads
    Mesh                             m_shadow{};       ///< unit blob shadow
    MeshBuilder                      m_camera;         ///< a speed camera on its post, facing -z

private:
    /**
     * @brief Uploads one item of m_late, if it is built.
     * @param[in] item  the item
     */
    void uploadLate( size_t item );

    std::shared_ptr<LateBuild> m_late;   ///< what is built where it is wanted (layoutTraffic())

    /** @brief Builds the props. */
    void buildProps();

    /** @brief Builds the vehicles. */
    void buildVehicles();

    /** @brief Builds the world tour's props (ModelsWorld.cpp). */
    void buildWorldProps();

    /** @brief Appends the landmarks of the data files to the compiled ones. */
    void buildDataLandmarks();

    static constexpr size_t NotLazy = SIZE_MAX;   ///< lazyShape(): built with the others

    /**
     * @brief Whether a variant is built on first use.
     * @param[in] kind   which prop
     * @param[in] index  variantIndex()
     * @return its index in dataShapes(), NotLazy if it is in m_props
     */
    size_t lazyShape( PropKindE kind, size_t index ) const;

    /** @brief Derives the far models and the footprints of all props that are built at the start. */
    void buildFarProps();

    /** @brief Builds the close-by models of the trees and bushes (after the far ones, which stay as they are). */
    void buildRoundProps();

    /** @brief Uploads the moving parts (frees the old ones first). */
    void uploadParts();

    /** @brief Frees the moving parts' GPU meshes. */
    void unloadParts();

public:
    /** @brief Builds the shapes of the data files and the flags again, after reloadData(). */
    void reloadDataShapes();

private:
    /** @brief Builds the traffic models of what swims (the creatures of the data files). */
    void buildCreatures();

    /** @brief Builds a flag per country of the data files. */
    void buildFlags();

    std::array<std::vector<MeshBuilder>, static_cast<size_t>( PropKindE::COUNT )> m_props;      ///< variants per kind
    std::array<std::vector<MeshBuilder>, static_cast<size_t>( PropKindE::COUNT )> m_propsFar;   ///< the same from afar
    std::array<std::vector<MeshBuilder>, static_cast<size_t>( PropKindE::COUNT )> m_propsRound;   ///< trees close by (empty: none)
    std::array<std::vector<std::vector<PartModel>>, static_cast<size_t>( PropKindE::COUNT )>
        m_parts;   ///< per kind and variant: the moving parts (shorter than the variants: none for the last ones)
    std::array<float, static_cast<size_t>( PropKindE::COUNT )>                m_footprint{};   ///< widths on the ground
    std::vector<float> m_landmarkFootprint;   ///< per LANDMARK variant built at the start, its larger side on the ground
    ShapeCache        m_shapeCache;          ///< the data shapes built on first use
    std::vector<bool> m_lazy;                ///< per data shape: built on first use (no moving parts)
    std::array<float, static_cast<size_t>( PropKindE::COUNT )>                m_radius{};      ///< collision radii
    std::array<std::array<Color, 3>, static_cast<size_t>( PropKindE::COUNT )> m_keys{};        ///< default key colours
    std::array<FacingE, static_cast<size_t>( PropKindE::COUNT )>              m_facing{};      ///< which way they turn
};

}   // namespace sunstreak
