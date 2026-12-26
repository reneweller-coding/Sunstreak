/**
 * @file Life.h
 * @brief Street and village life: what people DO in each country, seen from the road. People sit at the cafe tables of
 *        a town and on the low stools of its street food, wait at a bus stop, play the country's game on a patch beside
 *        a village (football, cricket, baseball, basketball, kites, petanque, tai chi, table tennis, sepak takraw,
 *        hurling, ice hockey), fish and wash clothes and swim and push a boat out at the water, bend over paddies, tea,
 *        vines, hay, cane and cotton, mind flocks and herds, and keep chickens, dogs and storks.
 *
 * Scenes are baked into the chunks (World.cpp): what stands (tables, goals, nets, crops, animals) into the scenery, the
 * people into a mesh of their own that the renderer draws only when the street is busy (by day, not in the rain), so
 * nothing of it costs a draw while it stands still. Where each scene belongs, and how often, is data/life.txt.
 *
 * @author Rene Weller
 */
#pragma once

#include "Biome.h"
#include "Games.h"
#include "MeshBuilder.h"
#include "People.h"
#include "Where.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace sunstreak
{

class Models;

/** @brief What a scene is. */
enum class LifeKindE : uint8_t
{
    CAFE,            ///< people at the cafe tables in front of a shop
    STREET_FOOD,     ///< people on low stools round a street food cart
    TEA_HOUSE,       ///< men and women with tea glasses at a tea house
    BENCH,           ///< people sitting on a bench
    BUS_STOP,        ///< people waiting at a bus shelter
    FOOTBALL,        ///< children and youths at football between two goals
    CRICKET,         ///< a pitch with stumps, a bowler, a batter and fielders
    BASEBALL,        ///< a diamond with a batter, a catcher, a pitcher and fielders
    BASKETBALL,      ///< a court with a hoop
    KITES,           ///< children flying kites
    PETANQUE,        ///< men throwing boules
    TAI_CHI,         ///< people exercising in a row on a square
    TABLE_TENNIS,    ///< concrete tables with players
    TAKRAW,          ///< sepak takraw over a net
    HURLING,         ///< hurling or Gaelic football between goalposts
    ICE_HOCKEY,      ///< ice hockey on a frozen pond
    ANGLERS,         ///< anglers on the bank
    WASHING,         ///< people washing clothes at the water, laundry laid out to dry
    SWIMMERS,        ///< children swimming
    BOAT_LAUNCH,     ///< people pushing a boat into the water
    CATTLE_BATH,     ///< cattle or buffalo in the shallows, a herd boy on the bank
    BATHING,         ///< pilgrims bathing at the steps of a ghat: standing in the river, sitting on the steps
    PADDY,           ///< people bent in a flooded rice paddy
    TEA_PICKING,     ///< pickers with baskets between rows of tea
    GRAPE_HARVEST,   ///< pickers between rows of vines, crates of grapes
    HAY_MAKING,      ///< haymakers with pitchforks, the hay in swaths and cocks
    SHEPHERD,        ///< a shepherd or a herder with a flock or a herd
    CANE_CUTTING,    ///< cutters in a field of sugar cane
    COTTON_PICKING,  ///< pickers with long sacks in a field of cotton
    CHICKENS,        ///< hens and a rooster pecking about a yard
    DOGS,            ///< dogs resting by the road
    WASHING_LINE,    ///< laundry on a line: between poles in a yard, a hut and a pole, or balcony to balcony across a lane
    FLAG_POLE,       ///< the national flag on a pole in the garden of a house, swaying
    BUNTING,         ///< a string of pennants (option papel: cut paper) between two poles, swaying
    SELLERS,         ///< a seller behind a roadside stand (the chance that a stand has one)
    STORKS,          ///< storks' nests on roofs (the chance that a house has one)
    RIDERS,          ///< who rides along the verge, on what (option bicycle, rickshaw or cart; the share of those who ride)
    STRAYS,          ///< the share of the village dogs that roam free: they get up and run along when the car passes
    COUNT            ///< the number of kinds
};

/** @brief Where a scene stands. */
enum class LifePlaceE : uint8_t
{
    TOWN,      ///< on the pavement of a town's street
    VILLAGE,   ///< on a patch beside a village
    FIELD,     ///< in open country
    WATER,     ///< at a shore
};

constexpr uint8_t LifeSpring = 1;    ///< LifeScene::m_seasons: spring
constexpr uint8_t LifeSummer = 2;    ///< summer
constexpr uint8_t LifeAutumn = 4;    ///< autumn
constexpr uint8_t LifeWinter = 8;    ///< winter
constexpr uint8_t LifeAnyTime = 15;  ///< any season

constexpr int   LifeMaxPeople = 48;     ///< people in one chunk's scenes at most
constexpr int   LifeMaxScenes = 3;      ///< scenes in one chunk at most
constexpr int   LifeMaxCloths = 40;     ///< pieces of laundry on the lines of one chunk at most
constexpr float LifeCellLength = 60.0f; ///< metres of road a patch scene has to itself on its side

/** @brief One scene of data/life.txt: what, where it belongs, when, how often. */
struct LifeScene
{
    LifeKindE                m_kind = LifeKindE::BENCH;     ///< what it is
    LifePlaceE               m_place = LifePlaceE::TOWN;    ///< where it stands
    Where                    m_where;                       ///< where in the world it belongs
    uint8_t                  m_seasons = LifeAnyTime;       ///< the seasons it is seen in (Life*)
    uint8_t                  m_water = 0;                   ///< 0 any water, 1 fresh water only, 2 the sea only
    bool                     m_wet = false;                 ///< not where the climate is arid (option wet)
    float                    m_above = -1e9f;               ///< only above this altitude, metres (option above=N)
    float                    m_below = 1e9f;                ///< only below this altitude, metres (option below=N)
    float                    m_chance = 0.1f;               ///< the chance that a cell of the road holds it
    std::string              m_option;                      ///< a word for the kind (the animals of a herd)
};

/** @brief Where and when a scene is asked for. */
struct LifeContext
{
    FleetE      m_fleet = FleetE::EUROPE;   ///< the region of the world
    const char *m_country = nullptr;        ///< the country
    const char *m_region = nullptr;         ///< its state or province
    PlaceIs     m_is;                       ///< the numbers the words of the data ask (lifeHere())
    uint8_t     m_season = LifeSummer;      ///< the season (one Life* bit)
    bool        m_fresh = false;            ///< the water beside the road is a river or a lake
    bool        m_winter = false;           ///< snow lies
    bool        m_left = false;             ///< the country drives on the left
    ClimateE    m_climate = ClimateE::TEMPERATE;   ///< the place's climate (BiomeDef::m_climate)
    float       m_altitude = 0.0f;          ///< how high its roads lie above the sea (m)
    float       m_warmth = 18.0f;           ///< the month's mean temperature there (degrees Celsius)
};

/** @brief How much room a kind of scene needs. */
struct LifeReach
{
    float m_along = 8.0f;    ///< metres along the road, centred on the anchor
    float m_depth = 2.0f;    ///< metres away from the road, from the anchor
    float m_near = 3.0f;     ///< metres from the road's edge to the anchor
    float m_shore = 0.0f;    ///< water scenes: where the waterline lies from the anchor (0: not at the water)
    bool  m_shop = false;    ///< it stands in front of a shop
};

/** @brief What a scene is built on: the ground, the road's direction, the country. */
struct LifeSite
{
    std::function<Vector3( float, float )> m_ground;      ///< a point (u metres along the road, v metres away from it, from the anchor) on the ground
    Vector3        m_forward{ 0.0f, 0.0f, 1.0f };         ///< along the road (unit, horizontal)
    Vector3        m_outward{ 1.0f, 0.0f, 0.0f };         ///< away from the road (unit, horizontal)
    LifeContext    m_ctx;                                 ///< where and when
    uint64_t       m_seed = 1;                            ///< what varies
    float          m_waterY = -1e9f;                      ///< water scenes: the water's height (chunk coordinates)
    float          m_fromRoad = 0.0f;                     ///< how far the anchor lies beyond the road's edge (m)
    Color          m_tone{ 120, 140, 80, 255 };           ///< the ground's colour there
    const Models  *m_models = nullptr;                    ///< for the animals' models (nullptr: none)
};

/** @brief A free dog of a village, standing or lying where the scene put it (it is not built into the scenery). */
struct LifeDog
{
    float   m_u = 0.0f;       ///< metres along the road from the scene's anchor
    float   m_v = 0.0f;       ///< metres away from the road from the anchor
    float   m_theta = 0.0f;   ///< the way it faces (0 along the road, a quarter turn away from it)
    uint8_t m_coat = 0;       ///< which of its coats (0..3)
    bool    m_lying = false;  ///< lying down, not standing
};

/** @brief What a scene is built into. */
struct LifeOut
{
    MeshBuilder *m_things = nullptr;     ///< what stands (tables, goals, crops, animals)
    MeshBuilder *m_people = nullptr;     ///< the people (drawn when the street is busy)
    int          m_peopleCount = 0;         ///< how many people were built (counted against m_cap)
    int          m_cap = LifeMaxPeople;  ///< the most people there may be
    int          m_clothCount = 0;          ///< how many pieces of laundry were hung (counted against m_clothCap)
    int          m_clothCap = LifeMaxCloths;   ///< the most there may be
    /// Where the patches of the games go, in the scene's own coordinates (m_s along the road from the anchor, m_x away
    /// from it, m_yaw the way the scene faces); nullptr: the players are built in, standing.
    std::vector<PlayPatch> *m_games = nullptr;
    std::vector<LifeDog> *m_dogs = nullptr;  ///< where the free dogs of the village scenes go (nullptr: they are built in)
};

/**
 * @brief Says where scenes are asked for: a place's country, region, part of the world and numbers.
 * @param[in,out] ctx    the question; season, water and the rest stay as they are
 * @param[in]     place  the place
 */
void lifeHere( LifeContext &ctx, const BiomeDef &place );

/**
 * @brief Reads the "where" field of a data line (data/README.txt) into a scene's words.
 * @param[in]  text   the field
 * @param[out] scene  where it belongs (filled in)
 * @param[in]  file   the data file it stands in, for the log
 * @param[in]  line   and the line
 * @return false if a word is wrong
 */
bool lifeParseWhere( const std::string &text, LifeScene &scene, const char *file = nullptr, const std::string &line = {} );

/**
 * @brief Reads one option of a line of data/life.txt: fresh, sea, wet, above=N, below=N, animal=NAME, option=NAME.
 * @param[in]     word   the option
 * @param[in,out] scene  the scene it belongs to
 * @return false if it is none of these or its number is not one
 */
bool lifeParseOption( const std::string &word, LifeScene &scene );

/**
 * @brief How many lines of data/life.txt were wrong.
 * @return the number
 */
int lifeErrors();

/**
 * @brief The scenes of data/life.txt.
 * @return them, in the file's order
 */
const std::vector<LifeScene> &lifeScenes();

/**
 * @brief The name of a kind as the data file writes it.
 * @param[in] kind  the kind
 * @return its name ("football")
 */
const char *lifeKindName( LifeKindE kind );

/**
 * @brief How much room a kind needs.
 * @param[in] kind  the kind
 * @return its reach
 */
LifeReach lifeReach( LifeKindE kind );

/**
 * @brief Whether a scene belongs somewhere and then: its country, region or place, the season, the water.
 * @param[in] scene  the scene
 * @param[in] ctx    where and when
 * @return true if it may stand there
 */
bool lifeBelongs( const LifeScene &scene, const LifeContext &ctx );

/**
 * @brief How particular the words are by which a line of a data file belongs to a place.
 * @param[in] where  the line's words
 * @param[in] place  the place
 * @return 5 it names the place, 4 its region, 3 its country, 2 its part of the world, 1 it is for all places, 0 it does
 *         not belong there
 */
int lifeParticular( const LifeScene &where, const LifeContext &place );

/**
 * @brief The scene a cell of road holds, if any: the scenes of the kind of place that belong there, each by its chance.
 * @param[in] place  the kind of place
 * @param[in] ctx    where and when
 * @param[in] roll   a number 0..1
 * @return the scene, or nullptr for none
 */
const LifeScene *lifePick( LifePlaceE place, const LifeContext &ctx, float roll );

/**
 * @brief The season bit of a season's look.
 * @param[in] look  the season
 * @return Life* (winter where snow lies, autumn where the leaves turn or fall, spring, else summer)
 */
uint8_t lifeSeasonOf( const SeasonLook &look );

/** @brief What the day and the weather do to the people outside. */
struct LifeWeather
{
    float m_dark = 0.0f;    ///< 0 day .. 1 night
    float m_rain = 0.0f;    ///< 0..1 rain
    float m_snow = 0.0f;    ///< 0..1 snowfall
    bool  m_storm = false;  ///< a thunderstorm, a monsoon
    bool  m_sand = false;   ///< a sandstorm
    bool  m_off = false;    ///< the setting PEDESTRIANS is OFF
};

/**
 * @brief How many of the people of the scenes are out.
 * @param[in] w  the day and the weather
 * @return 0..1 (a day without rain: 1; a tenth at night; none in a storm)
 */
float lifePresence( const LifeWeather &w );

/**
 * @brief How many of the people are out who sit, play or rest outside for pleasure: as lifePresence(), but hardly any in
 *        the rain or in falling snow.
 * @param[in] w  the day and the weather
 * @return 0..1
 */
float lifeFairPresence( const LifeWeather &w );

/**
 * @brief Whether the people of a kind of scene go home when it rains (a cafe's guests; not those at a bus stop).
 * @param[in] kind  the kind
 * @return true if they are out in fair weather only
 */
bool lifeFairWeather( LifeKindE kind );

/**
 * @brief Whether the people of a chunk's scenes are out: each chunk by its own number against the presence.
 * @param[in] chunk     the chunk's index
 * @param[in] presence  lifePresence()
 * @return true if they are
 */
bool lifeVisible( long chunk, float presence );

/**
 * @brief Builds one scene.
 * @param[in]     scene  the scene
 * @param[in]     site   the ground, the road and the country
 * @param[in,out] out    where it goes
 * @return false if nothing was built (no room for people left)
 */
bool lifeBuild( const LifeScene &scene, const LifeSite &site, LifeOut &out );

/** @brief What a person put there by lifePerson does. */
enum class LifeDoingE : uint8_t
{
    SITS,     ///< sits as on a bench
    STANDS,   ///< stands
    ANGLES    ///< holds a rod out
};

/**
 * @brief Puts one person of the country at a site's anchor (for what has no scene of its own: a waterfront).
 * @param[in]     site   the ground under them and the country
 * @param[in,out] out    where they go (counted against its cap)
 * @param[in]     seed   what varies
 * @param[in]     theta  the way they face (0 along the road, a quarter turn away from it)
 * @param[in]     doing  what they do
 * @return false if the cap is reached
 */
bool lifePerson( const LifeSite &site, LifeOut &out, uint64_t seed, float theta, LifeDoingE doing );

/**
 * @brief A person selling at a roadside stand, standing behind it facing the road.
 * @param[in,out] out   where the person goes
 * @param[in]     ctx   where and when
 * @param[in]     seed  what varies
 * @param[in]     pos   where they stand (chunk coordinates, on the ground)
 * @param[in]     yaw   the way they face
 */
void lifeSeller( LifeOut &out, const LifeContext &ctx, uint64_t seed, Vector3 pos, float yaw );

/**
 * @brief A stork's nest on a roof with a stork standing on it.
 * @param[in,out] things  where the nest goes
 * @param[in]     seed    what varies
 * @param[in]     pos     the roof's ridge (chunk coordinates)
 * @param[in]     yaw     the way the stork faces
 */
void lifeStorkNest( MeshBuilder &things, uint64_t seed, Vector3 pos, float yaw );

/**
 * @brief The chance of a kind that is not a scene of its own: a seller at a stand, a stork's nest on a house.
 * @param[in] kind  LifeKindE::SELLERS or LifeKindE::STORKS
 * @param[in] ctx   where and when
 * @return the chance 0..1 (0 where the kind does not belong)
 */
float lifeShare( LifeKindE kind, const LifeContext &ctx );

constexpr uint8_t RideNone = 0;        ///< on foot
constexpr uint8_t RideBicycle = 1;     ///< on a bicycle
constexpr uint8_t RideRickshaw = 2;    ///< pedalling a cycle rickshaw
constexpr uint8_t RideCart = 3;        ///< pulling a hand cart

/**
 * @brief What people ride along the verge of the country roads of a place.
 * @param[in]  ctx    where and when
 * @param[out] share  how many of the people there ride: 0..1 (a country of cyclists: 1)
 * @return RideBicycle, RideRickshaw or RideCart; RideNone where nobody rides
 */
uint8_t lifeRider( const LifeContext &ctx, float &share );

/**
 * @brief Builds a person on their ride: a cyclist on a bicycle, the driver of a cycle rickshaw, a person pulling a
 *        hand cart. The figure faces +z, its wheels on y = 0.
 * @param[out] out   the triangles (appended)
 * @param[in]  look  the person's look
 * @param[in]  ride  RideBicycle, RideRickshaw or RideCart
 * @param[in]  detail  how finely the rider is built
 */
void buildRider( MeshBuilder &out, const Look &look, uint8_t ride, FigureDetailE detail = FigureDetailE::NEAR );

/** @brief How far a limp rider's back lies behind the figure's middle: the height its middle rests at on the road. */
constexpr float RiderThick = 0.13f;

/** @brief How a rider thrown off a two-wheeler is posed. */
enum class RiderPoseE : uint8_t
{
    STAND,    ///< upright, the limbs free to swing as they walk
    LIMP,     ///< loose limbs, in the air and on the road
    CROUCH,   ///< getting up: down on the haunches, a hand on the ground
    STOOP,    ///< getting up: nearly upright, the knees still bent
    SIT,      ///< on a chair (the model sheet)
    FIST,     ///< an arm raised
    SHAKE,    ///< the same with the forearm bent: the fist shaken
};

/**
 * @brief Builds the figure of a rider off their two-wheeler: it faces +z and stands on y = 0.
 * @param[out] out       the triangles (appended)
 * @param[in]  look      the person's look
 * @param[in]  pose      how they are
 * @param[in]  helmeted  with a helmet on
 * @param[in]  helmet    its colour
 * @param[in]  detail    how finely (near the camera NEAR, as buildFigure())
 */
void buildThrownRider( MeshBuilder &out, const Look &look, RiderPoseE pose, bool helmeted, Color helmet,
                       FigureDetailE detail = FigureDetailE::NEAR );

/** @brief What a person of a data shape does (the word after `person x y z YAW`). */
enum class ActE : uint8_t
{
    STAND,      ///< upright
    WATCH,      ///< upright, the arms folded in front
    WALK,       ///< a stride
    SIT,        ///< on a seat
    GROUND,     ///< on the ground, the legs out in front
    CROSS,      ///< on the ground, the legs folded
    SQUAT,      ///< squatting
    CROUCH,     ///< half down, the knees bent
    KNEEL,      ///< kneeling
    BEND,       ///< bent right over, the arms down
    STOOP,      ///< leaning forward a little
    RIDE,       ///< astride a horse, a camel or a motorbike
    ARMUP,      ///< an arm raised
    THUMB,      ///< an arm out, the thumb up
    WAVE,       ///< a raised hand
    FLUTE,      ///< both hands to the mouth
    GUITAR,     ///< a guitar across the front
    DRUM,       ///< the hands on a drum at the waist
    HOLD,       ///< both hands held out in front
    HEAD,       ///< both hands up to a load on the head
    SHOULDER,   ///< a hand up to a load on the shoulder
    THROW,      ///< the arm back, a leg forward
    KICK,       ///< a leg swung forward
    SWING,      ///< a bat, a mallet or an axe in both hands
    PUSH,       ///< leaning into a push
    SKATE,      ///< leaning forward, the knees bent
    SWIM,       ///< in the water
    COUNT       ///< the number of them
};

/** @brief The names of the acts, in the order of ActE. */
extern const char *const ActNames[static_cast<size_t>( ActE::COUNT )];

/** @brief A person as a data shape describes them. A colour with no alpha is not said. */
struct PersonSpec
{
    const char *m_country = nullptr;   ///< where the shape is at home: skin and hair come from there
    const char *m_region = nullptr;    ///< its state or province
    uint64_t    m_key = 1;             ///< what tells this person from the next
    ActE        m_act = ActE::STAND;   ///< what they do
    Vector3     m_pos{};               ///< where the feet are (the ground under a seat)
    float       m_yaw = 0.0f;          ///< rad: the way they face (headingForward())
    float       m_scale = 1.0f;        ///< their size
    float       m_seat = -1.0f;        ///< SIT and RIDE: the seat's height above m_pos (< 0: a chair's, a horse's)
    float       m_lean = 0.0f;         ///< rad added to the body's lean
    bool        m_female = false;      ///< a woman
    bool        m_child = false;       ///< a child
    bool        m_old = false;         ///< old
    bool        m_longHair = false;    ///< long hair
    bool        m_uniform = false;     ///< one of a group dressed alike (monks, a band, a team)
    int         m_copy = 0;            ///< how many dressed by the same words came before them in the shape
    Color       m_skin{ 0, 0, 0, 0 };     ///< the skin
    Color       m_hair{ 0, 0, 0, 0 };     ///< the hair
    Color       m_topColor{ 0, 0, 0, 0 };   ///< the upper body or the whole garment
    Color       m_bottomColor{ 0, 0, 0, 0 };   ///< the lower body
    Color       m_accent{ 0, 0, 0, 0 };     ///< apron, sash, vest, shawl or scarf
    Color       m_headColor{ 0, 0, 0, 0 };  ///< the headwear
    Color       m_shoe{ 0, 0, 0, 0 };       ///< the shoes
    Color       m_helmet{ 0, 0, 0, 0 };     ///< a helmet, if said
    Color       m_statue{ 0, 0, 0, 0 };     ///< all in one colour (bronze, stone)
    TopE        m_top = TopE::SHIRT;          ///< the upper body
    BottomE     m_bottom = BottomE::TROUSERS; ///< the lower body
    FullE       m_full = FullE::NONE;         ///< or a garment for both
    HeadE       m_head = HeadE::NONE;         ///< headwear
    CarryE      m_carry = CarryE::NONE;       ///< a load
    uint8_t     m_extras = 0;                 ///< Extra* bits
    std::vector<Vector3> m_hands;             ///< up to two places the hands reach for
    const Look *m_look = nullptr;             ///< a look ready made, in the place of what the words above dress
    bool        m_mug = false;                ///< a mug in the right hand
};

/**
 * @brief Where the hands of a person end up (the figure's own act and the places they reach for).
 * @param[in] spec  the person
 * @param[out] hands  the two hands, in the frame of m_pos
 */
void personHands( const PersonSpec &spec, Vector3 hands[2] );

/**
 * @brief Builds a person of a data shape: the figure of buildFigure() in the clothes said, posed and placed. Built
 *        BAKED, a lighter figure takes its place from afar (MeshBuilder::stood()).
 * @param[in,out] out     the triangles (appended)
 * @param[in]     spec    who and how
 * @param[in]     detail  how finely
 */
void buildPerson( MeshBuilder &out, const PersonSpec &spec, FigureDetailE detail );

/**
 * @brief The colour of a dog's coat.
 * @param[in] coat  which (0..3, LifeDog::m_coat)
 * @return the colour
 */
Color lifeDogCoat( int coat );

/**
 * @brief A whole dog, facing +z (the free dogs of Critters.h lie in this model).
 * @param[in] coat   the coat's colour
 * @param[in] lying  lying down, the head on its paws
 * @return the model
 */
MeshBuilder lifeDog( Color coat, bool lying );

/**
 * @brief Where a person stands who sells at a stand: behind its counter if the shape is open there, else beside it on the
 *        side away from the road. The shape's own frame is used: the road lies on its +x side.
 * @param[in]  shape  the stand's triangles
 * @param[out] x      where the seller stands (across, +x towards the road)
 * @param[out] z      and along
 * @param[out] behind true if the seller stands behind a counter that stands in the shape, false if beside it
 * @return false if the shape has no solid part that a seller could stand at
 */
bool lifeSellerSpot( const MeshBuilder &shape, float &x, float &z, bool &behind );

/**
 * @brief Whether a shape is a roadside stand or market stall with room for a seller (by its name).
 * @param[in] name  the shape's name
 * @return true for STAND_..., ..._STAND, ..._STALL, ..._MARKET
 */
bool lifeIsStand( const std::string &name );

}   // namespace sunstreak
