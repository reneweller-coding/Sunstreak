/**
 * @file Local.h
 * @brief The customs of a country's roads (data/roads.txt): speed limits in km/h or mph on round signs or white boards,
 *        toll plazas, speed cameras; and where a stage puts its camera and its toll plaza.
 * @author Rene Weller
 */
#pragma once

#include "Climate.h"
#include "RoadEdge.h"
#include "Track.h"
#include "Works.h"

#include <cstdint>

namespace sunstreak
{

/** @brief How a country's roads are run. */
struct RoadCustoms
{
    bool    m_mph = false;             ///< speed limits in miles per hour
    bool    m_board = false;           ///< speed limits on a white board
    bool    m_tolls = false;           ///< toll plazas
    bool    m_cameras = false;         ///< speed cameras
    float   m_quality = 4.5f;          ///< 1..7 how good its roads are
    float   m_width = 3.5f;            ///< metres per lane
    bool    m_shoulders = false;       ///< a paved shoulder beyond the edge line
    bool    m_kerbs = false;           ///< its towns paint their kerbs
    Color   m_kerbA{};                 ///< in this colour
    Color   m_kerbB{};                 ///< and this one
    bool    m_studs = false;           ///< reflecting studs along the lines
    float   m_concrete = 0.0f;         ///< 0..1 of its places paved with concrete slabs
    int     m_concreteLanes = 0;       ///< only roads of so many lanes or more
    float   m_gravel = 0.0f;           ///< 0..1 of a country road on gravel or dirt
    float   m_traffic = 0.0f;          ///< Numbeo's traffic index (0: not known)
    uint8_t m_styles = 0;              ///< how its traffic drives (Style* bits)
    float   m_pollution = -1.0f;       ///< Numbeo's pollution index 0..100 (-1: not known)
    float   m_waterPollution = -1.0f;   ///< how polluted its inland water is, 0..100 (-1: not known; the air's index)
    float   m_plastic = -1.0f;          ///< how much plastic its rivers carry to the sea, 0..100 (-1: not known)
    uint8_t m_lamp = 0;                ///< the light of its street lamps (Lamp* below)
    uint8_t m_post = 0;                ///< its delineator posts (Post* below)
    RoadE   m_road = RoadE::PLAIN;           ///< a divided road, and its kind
    int     m_carriage = 0;                  ///< the lanes of each of its carriageways
    MedianE m_barrier = MedianE::STEEL;      ///< what parts the country's motorways
    MedianE m_island = MedianE::KERB;        ///< and its avenues
    SoundWallE m_soundWall = SoundWallE::NONE;   ///< its motorways' noise barriers
    float      m_soundShare = 0.0f;              ///< 0..1 of their length has one, either side for itself
    OverpassE  m_overpass = OverpassE::BEAM;     ///< the bridges over its motorways
    float      m_overpassEvery = 1800.0f;        ///< and how far apart they are (m)
    GuardE     m_rail = GuardE::NONE;            ///< its guard rails (NONE: the plain steel beam)
    Color      m_railMain{};                     ///< their colour (alpha 0: the kind's own)
    Color      m_railTrim{};                     ///< and that of posts, rings and caps
    GuardE     m_parapet = GuardE::NONE;         ///< the railing of its bridges (NONE: as the rail, the arch's stone)
    Color      m_parapetMain{};                  ///< its colour
    Color      m_parapetTrim{};                  ///< and that of its posts
    PortalE    m_portal = PortalE::CONCRETE;     ///< its tunnel mouths and galleries
    Color      m_portalColour{};                 ///< their colour
    bool       m_works = false;                  ///< some "works" line is for it
    WorksLineE m_worksLine = WorksLineE::CONE;   ///< what stands along a road work's lane line
    WorksSignE m_worksSign = WorksSignE::LAMP;   ///< and what announces it
};

// Delineator posts: a reflector scheme (the colours a post shows to the traffic of its own side and to the traffic
// across; from the German Wikipedia's article "Leitpfosten") and a body.
constexpr uint8_t PostSchemeDefault = 0;   ///< the countries the data does not know: white with an orange cap
constexpr uint8_t PostSchemeWhite = 1;     ///< white, and across two small round white ones (Germany and its group)
constexpr uint8_t PostSchemeRedWhite =
    2;   ///< red, and white across (Italy, Austria, Poland ..., Great Britain, Australia)
constexpr uint8_t PostSchemeYellowWhite = 3;   ///< yellow, and across two small round white ones (Belgium, Spain ...)
constexpr uint8_t PostSchemeWhiteYellow = 4;   ///< white, and yellow across (USA, Canada, China)
constexpr uint8_t PostSchemeSame = 5;          ///< the same on both sides (France, Monaco)
constexpr size_t  PostSchemes = 6;             ///< number of schemes
constexpr uint8_t PostBodyPlain = 0;           ///< a white post
constexpr uint8_t PostBodyBand = 1;            ///< with a black band round the reflectors (Germany, Italy)
constexpr uint8_t PostBodyFlex = 2;            ///< slim and flexible (North America)
// Painted concrete and stone posts and flat boards of the photographed countries (GeoHints): they carry no reflector
// colours of their own, so their scheme is PostSchemeSame.
constexpr uint8_t PostBodyStripesRed = 3;      ///< a round post in red and white rings (Ghana, Bangladesh ...)
constexpr uint8_t PostBodyStripesBlack = 4;    ///< in black and white rings (India, Indonesia, Thailand ...)
constexpr uint8_t PostBodyStripesYellow = 5;   ///< in yellow and black rings (the Philippines)
constexpr uint8_t PostBodyRedCap = 6;          ///< a square white post with a red top (Cambodia, Vietnam)
constexpr uint8_t PostBodyYellowFlat = 7;      ///< a flat yellow board with white reflective strips (Iceland)
constexpr size_t  PostBodies = 8;              ///< number of bodies

/**
 * @brief The number of a post style.
 * @param[in] scheme  PostScheme*
 * @param[in] body    PostBody*
 * @return its style (BiomeDef::m_postStyle)
 */
constexpr uint8_t postStyle( uint8_t scheme, uint8_t body )
{
    return static_cast<uint8_t>( scheme * PostBodies + body );
}

constexpr uint8_t LampWarm = 0;     ///< warm white LEDs
constexpr uint8_t LampSodium = 1;   ///< orange sodium vapour
constexpr uint8_t LampCool = 2;     ///< cool white LEDs and tubes

constexpr uint8_t StyleScooters = 1;     ///< two-wheelers come in swarms
constexpr uint8_t StyleChaos = 2;        ///< weaving, lanes changed on a whim, horns
constexpr uint8_t StyleTractors = 4;     ///< tractors on the country roads
constexpr uint8_t StyleRoadTrains = 8;   ///< road trains in the outback

constexpr double CameraAt = 650.0;    ///< where in its stage a speed camera stands (or the first clear spot after)
constexpr double LimitAt = 300.0;     ///< and the speed limit before it
constexpr double TollAt = 1300.0;     ///< where in its stage a toll plaza stands (or the first clear spot after)
constexpr double PoliceAt = 2500.0;   ///< a stage's patrol car waits somewhere from here on (if it has one)

/**
 * @brief How particular the line of data/roads.txt is that sets something at a place.
 * @param[in] key    the keyword of the line (quality, plastic ...)
 * @param[in] place  the place
 * @return how particular the line is (whereRank()), 0 without one
 */
int customsRank( const char *key, const PlaceIs &place );

/**
 * @brief A country's road customs.
 * @param[in] country  its name (nullptr: none)
 * @return them (the plain ones for none)
 */
const RoadCustoms &roadCustoms( const char *country );

/**
 * @brief The customs at a place: its country's, and what lines for its region or for itself say otherwise.
 * @param[in] place  the place
 * @return them
 */
RoadCustoms roadCustoms( const BiomeDef &place );

/**
 * @brief Where a puddle gathers on the road when it rains (about one segment in sixty, away from tunnels, bridges,
 *        forks, jumps, roadworks and the road's own puddles).
 * @param[in]  track  the road
 * @param[in]  index  the segment
 * @param[out] x      the puddle's lateral centre
 * @return true if one gathers there
 */
bool rainPuddleAt( const Track &track, long index, float &x );

/**
 * @brief Where the monsoon floods the road: 40 m across the whole road in one 80 m block in four (not in tunnels, on
 *        bridges, forks or crossings).
 * @param[in] track  the road
 * @param[in] index  the segment
 * @return true if flooded there
 */
bool floodAt( const Track &track, long index );

/**
 * @brief How much smog a place's air holds.
 * @param[in] place  the place
 * @return 0 (clean, an index of 30 or less) .. 1 (an index of 90 or more)
 */
float smogOf( const BiomeDef &place );

/** @brief The look of water: its colour and how much it mirrors. */
struct WaterTone
{
    Color m_color{};         ///< the colour
    float m_gloss = 0.95f;   ///< 0..1 how mirror-like it is
};

/**
 * @brief How polluted a place's inland water is: its own water pollution index, else its country's (data/roads.txt,
 *        "waters"), else the air's index.
 * @param[in] place  the place
 * @return 0 (clean, an index of 35 or less) .. 1 (an index of 85 or more); the same thresholds as the roadside litter
 */
float waterPollutionOf( const BiomeDef &place );

/**
 * @brief How much flotsam a place's inland water and its towns' harbours carry: its own plastic score, else its
 *        country's, else its water pollution.
 * @param[in] place  the place
 * @return 0 (none, a score of 35 or less) .. 1 (a score of 85 or more); the same thresholds as the roadside litter
 */
float flotsamOf( const BiomeDef &place );

/**
 * @brief The look of a place's water at a time of year.
 *
 * Open sea keeps the colour the data gives it (a little greyer at a town's harbour in a polluted country). Inland water
 * (a river, a lake, a pond) is the place's hand-set colour or, where the data has none, a default by climate and
 * height (glacial milky turquoise high up, clear green in the hills, olive-brown in the lowlands, pale in dry land, tea
 * in the cold lowlands and the bogs). Silt browns it and dulls its gloss in the place's wet months (in the months of
 * the thaw in the cold and high places) and clears it in the dry ones; pollution (the water's index) greys it green
 * and dulls it. Silt and pollution are separate: a muddy river need not be dirty, a dirty lake need not be brown. A
 * colour measured for the place (data/waters.txt) replaces all of this. Lava and the like keep their colour.
 * @param[in] place   the place
 * @param[in] inland  inland water (else the open sea)
 * @param[in] phase   the time of year (0: 1 January)
 * @return the tone
 */
WaterTone waterTone( BiomeE place, bool inland, float phase );

/**
 * @brief The same for a place's definition and climate given (without a measured colour of data/waters.txt).
 * @param[in] place   the definition
 * @param[in] climate its climate (nullptr: none known)
 * @param[in] inland  inland water (else the open sea)
 * @param[in] phase   the time of year (0: 1 January)
 * @return the tone
 */
WaterTone waterToneOf( const BiomeDef &place, const PlaceClimate *climate, bool inland, float phase );

/**
 * @brief The water tone of the water beside a place's road (its "sea" step): inland where the data says "fresh".
 * @param[in] place  the place
 * @param[in] phase  the time of year (0: 1 January)
 * @return the tone
 */
WaterTone waterBesideRoad( BiomeE place, float phase );

/**
 * @brief How much water a river under a bridge carries at a time of year: in dry land (an arid climate) it is a wadi
 *        that runs only in the wet months and lies as dry gravel in between.
 * @param[in] place  the place
 * @param[in] phase  the time of year (0: 1 January)
 * @return 0 (a dry bed) .. 1 (running)
 */
float riverFlow( BiomeE place, float phase );

/**
 * @brief Whether a place's bridges stand over a river: not over a causeway (that crosses the sea already), not in a
 *        place that lies under the sea or between two seas.
 * @param[in] place  the place
 * @return true if a bridge of the place spans a valley with a river
 */
bool bridgeHasRiver( BiomeE place );

/**
 * @brief How many lines of data/waters.txt were wrong.
 * @return the count
 */
int waterErrors();

/**
 * @brief How much smog a place's air holds at a time of year and of day: its index (smogOf) times how thick the air is
 *        then (data/smog.txt: thicker in the heating season, thinner in the monsoon, thickest at night), where the data
 *        knows the place.
 * @param[in] place  the biome
 * @param[in] phase  the time of year (0: 1 January), or below 0 for no seasonal change
 * @param[in] hour   the local hour (0..24), or below 0 for no daily change
 * @return 0 (clean) .. 1
 */
float smogAt( BiomeE place, float phase, float hour );

/**
 * @brief The air of a polluted place: a thicker haze turning brown, a paler sky, paler colours, a weaker, yellower sun.
 * @param[in] e    the air as it would be
 * @param[in] smog 0..1 (smogOf)
 * @return the smoggy air
 */
Environment withSmog( Environment e, float smog );

constexpr int PlateLength = 8;   ///< characters on the player's number plate

/**
 * @brief The country the computer's region setting names (for the home plate the first time).
 * @return its name (empty: not known)
 */
std::string countryFromLocale();

/**
 * @brief How many lines of data/roads.txt were wrong.
 * @return the count
 */
int roadErrors();

/**
 * @brief The speed limit on a road, as its signs give it.
 * @param[in] seg  the segment
 * @param[in] mph  in miles per hour
 * @return the number on the sign
 */
int speedLimit( const Segment &seg, bool mph );

/**
 * @brief The speed camera of a stage, if it has one.
 * @param[in]  track  the road
 * @param[in]  stage  the stage
 * @param[out] s      where it stands
 * @param[out] limit  the limit it checks (in the country's unit)
 * @param[out] mph    whether in miles per hour
 * @return true if the stage has one
 */
bool stageCamera( const Track &track, int stage, double &s, int &limit, bool &mph );

/**
 * @brief The toll plaza of a stage, if it has one.
 * @param[in]  track  the road
 * @param[in]  stage  the stage
 * @param[out] s      where it stands
 * @return true if the stage has one
 */
bool stageToll( const Track &track, int stage, double &s );

/**
 * @brief Where a stage's patrol car would wait, before the spot is checked (that needs the road laid there).
 * @param[in] track  the road
 * @param[in] stage  the stage
 * @return the distance, or -1 if the stage has none (one stage in three has one, in a country)
 */
double policeBase( const Track &track, int stage );

/**
 * @brief The patrol car of a stage: the first clear spot from policeBase on (no tunnel, bridge, fork, gravel).
 * @param[in]  track  the road (laid to 500 m past policeBase)
 * @param[in]  stage  the stage
 * @param[out] s      where it waits
 * @param[out] side   on which verge (1 right, -1 left: the driver's side of the road)
 * @return true if it has one
 */
bool stagePolice( const Track &track, int stage, double &s, float &side );

/**
 * @brief Gives the places the roads of their countries: the lane width, how worn, gravel stretches, concrete slabs,
 *        road studs and the edges (a paved shoulder, the verge or the painted kerbs of the towns).
 * @param[in,out] table  every biome; those without a country keep their racing kerbs
 */
void applyRoadCustoms( std::vector<BiomeDef> &table );

/** @brief What OpenStreetMap shows round a place (data/roadside.txt). */
struct PlaceRoadside
{
    uint8_t m_pole = 0;           ///< the poles of its overhead lines: 0 none known, 1 wood, 2 concrete, 3 steel
    int8_t  m_lamp = -1;          ///< its street lamps: -1 not known, 0 LEDs, 1 sodium
    float   m_unpaved = -1.0f;    ///< 0..1 the share of its main roads on gravel or dirt (-1: not known)
    float   m_concrete = -1.0f;   ///< 0..1 the share on concrete slabs (-1: not known)
    bool    m_rail = false;       ///< its guard rails are mapped thickly: it has them along its country roads
    uint8_t m_cables = 0;         ///< the conductors of its overhead lines where the sample says (3 or 6; 0: not known)
};

/**
 * @brief Gives the places what OpenStreetMap shows round them: the poles of overhead lines beside their roads, the
 *        light of their street lamps, more gravel and concrete where their roads have it. Run after applyRoadCustoms.
 * @param[in,out] table  every biome
 */
void applyRoadside( std::vector<BiomeDef> &table );

/**
 * @brief How many lines of data/roadside.txt were wrong (a line that does not parse, a place that does not exist).
 * @return the count
 */
int roadsideErrors();

/**
 * @brief How much of the road at a distance is gravel: the stretches where a poor country's asphalt ends.
 * @param[in] track  the road
 * @param[in] s      the distance
 * @return 0 asphalt .. 1 gravel (a place of gravel all along says so itself)
 */
float gravelAt( const Track &track, double s );

/**
 * @brief A pothole in a worn road.
 * @param[in]  track  the road
 * @param[in]  j      the segment
 * @param[out] x      its lateral offset
 * @param[out] r      its radius
 * @return true if the segment has one
 */
bool potholeAt( const Track &track, long j, float &x, float &r );

}   // namespace sunstreak
