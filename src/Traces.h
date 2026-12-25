/**
 * @file Traces.h
 * @brief What the journey leaves on the player's vehicle: the dirt that stays, the washes by the road, the stickers of
 *        the countries driven through and the souvenirs for the shelf (data/traces.txt).
 * @author Rene Weller
 */
#pragma once

#include "Biome.h"
#include "Track.h"

#include <cstdint>
#include <string>
#include <vector>

namespace sunstreak
{

class MeshBuilder;

/** @brief The dirt the player's vehicle carries. */
struct Soil
{
    float m_film = 0.0f;                ///< 0..1 a film all over, thicker low down
    float m_splash = 0.0f;              ///< 0..1 splashes behind the wheels
    Color m_color{ 120, 104, 84, 255 };   ///< what it is
};

/** @brief What the road does to the vehicle at the moment. */
struct SoilFrom
{
    bool   m_moving = false;    ///< on its wheels and fast enough to throw something up
    bool   m_offroad = false;   ///< beside the road
    bool   m_unpaved = false;   ///< on gravel or sand
    bool   m_flood = false;     ///< through a flood
    float  m_snow = 0.0f;       ///< 0..1 snow
    float  m_rain = 0.0f;       ///< 0..1 rain
    float  m_winter = 0.0f;     ///< 0..1 how much winter (salt on the roads)
    Color  m_ground{};          ///< the ground beside the road
    Color  m_road{};            ///< the road itself
    BiomeE m_place{};           ///< where
};

constexpr float SoilAsphaltMost = 0.75f;   ///< a dirty asphalt road never soils more than this

/**
 * @brief The vehicle gathers what it drives through, and rain and floods wash it off again.
 * @param[in,out] soil  its dirt
 * @param[in]     dt    seconds
 * @param[in]     from  what the road does
 */
void gatherSoil( Soil &soil, float dt, const SoilFrom &from );

/**
 * @brief The colour of a land's own dirt (data/traces.txt "dirt" lines).
 * @param[in]  place  where
 * @param[out] color  the colour
 * @return false if no line says
 */
bool landDirt( BiomeE place, Color &color );

/**
 * @brief The dirt as one word for the files.
 * @param[in] soil  it
 * @return "film|splash|RRGGBB"
 */
std::string soilText( const Soil &soil );

/**
 * @brief Reads it back.
 * @param[in]  text  as soilText() writes it
 * @param[out] soil  the dirt (unchanged if the text is wrong)
 * @return true if it was read
 */
bool readSoil( const std::string &text, Soil &soil );

/** @brief How a land washes cars. */
enum class WashE : uint8_t
{
    BUCKETS,   ///< two people with buckets and sponges under a tin roof
    ROLLERS,   ///< a roller arch
    LANCE,     ///< a jet lance
    COUNT      ///< number of kinds
};

/**
 * @brief How a place washes cars (data/traces.txt "wash" lines).
 * @param[in] place  where
 * @return the kind
 */
WashE washKind( BiomeE place );

constexpr float  WashFrom = 0.6f;       ///< dirtier than this and a wash may wait
constexpr float  WashSeconds = 2.0f;    ///< so long it takes
constexpr float  WashStop = 8.0f;       ///< slower than this (m/s) beside it the washing goes on
constexpr double WashNotice = 600.0;    ///< so far ahead (m) it is announced
constexpr int    WashBonus = 1000;      ///< points

/**
 * @brief Where a stage's wash stands, if it has one (one stage in two; on a clear stretch beside the road, away from
 *        the stage's hitchhiker). It depends on its own hash of seed and stage only and takes nothing from the road's.
 * @param[in]  track  the road
 * @param[in]  stage  the stage
 * @param[out] s      the spot
 * @param[out] side   1 right of the road, -1 left
 * @return true if there is one
 */
bool stageWash( const Track &track, int stage, double &s, float &side );

/** @brief What happened at the wash this step. */
struct WashEvents
{
    bool m_spotted = false;   ///< it came into sight
    bool m_started = false;   ///< the water runs
    bool m_done = false;      ///< clean
};

/** @brief The wash of the moment. */
struct Wash
{
    bool   m_waiting = false;   ///< one stands ahead or beside
    bool   m_noticed = false;   ///< it has been announced
    bool   m_busy = false;      ///< washing right now: the clock stands
    double m_s = 0.0;           ///< where it stands
    float  m_side = 1.0f;       ///< 1 right of the road, -1 left
    float  m_x = 0.0f;          ///< where to stop beside it
    BiomeE m_place{};           ///< whose it is
    float  m_washed = 0.0f;     ///< seconds washed so far
    int    m_lastStage = -1;    ///< the last stage whose wash has stood
    double m_keepOff = -1.0;    ///< somebody waits by the road here (a hitchhiker): no wash near them, below 0 nobody

    /**
     * @brief Comes into sight, washes, goes.
     * @param[in]     dt       seconds
     * @param[in]     track    the road
     * @param[in]     s        the car's distance
     * @param[in]     x        its lateral offset
     * @param[in]     speed    its speed (m/s)
     * @param[in]     enabled  washes may stand (not in races, against the clock of a challenge or in the demo)
     * @param[in,out] soil     the vehicle's dirt: clean when the washing is done
     * @param[out]    ev       what happened
     */
    void update( float dt, const Track &track, double s, float x, float speed, bool enabled, Soil &soil,
                 WashEvents &ev );
};

constexpr float StickerMetres = 3000.0f;   ///< so far through a country earns its sticker
constexpr int   StickerMost = 10;          ///< so many at most on a tail

/**
 * @brief A country's letters on a sticker.
 * @param[in] country  its name as the places write it (nullptr: none)
 * @return the letters, or nullptr
 */
const char *stickerOf( const char *country );

/**
 * @brief Keeps a country's sticker; one per letters.
 * @param[in,out] list     the countries whose stickers are kept, oldest first
 * @param[in]     country  the country
 * @return true if it is new
 */
bool addSticker( std::vector<std::string> &list, const char *country );

/** @brief Where one sticker lies on a body. */
struct StickerSpot
{
    Vector3     m_at{};       ///< its middle
    Vector3     m_right{};    ///< one unit to the reader's right along the surface
    Vector3     m_up{};       ///< one unit up along the surface
    float       m_width = 0.0f;    ///< of the oval
    float       m_height = 0.0f;   ///< and its height
};

/**
 * @brief Free flat spots of paint on a vehicle for stickers, the most visible first: a car's tail round the plate; a
 *        motorcycle's tail, cases and tank. No glass, no lamps, not the plate's place, and none overlaps another.
 * @param[in] body  the vehicle
 * @param[in] bike  a motorcycle
 * @param[in] most  no more than so many
 * @return the spots
 */
std::vector<StickerSpot> stickerSpots( const MeshBuilder &body, bool bike, int most );

/**
 * @brief A white oval with letters.
 * @param[out] out      where the triangles go
 * @param[in]  spot     where
 * @param[in]  letters  the country's letters
 */
void buildSticker( MeshBuilder &out, const StickerSpot &spot, const std::string &letters );

/**
 * @brief The country a souvenir of a country counts for.
 * @param[in] country  as the places write it
 * @return the shelf's name for it
 */
std::string souvenirCountry( const std::string &country );

/**
 * @brief The countries with a place on the shelf, in the alphabet.
 * @return them
 */
const std::vector<std::string> &shelfCountries();

/**
 * @brief A country's souvenir.
 * @param[in] country  a shelf country
 * @return the data shape's name: SOUVENIR_..., else the shape data/traces.txt names (empty: none)
 */
std::string souvenirShape( const std::string &country );

/**
 * @brief Puts a country's souvenir on the shelf; at most one per country.
 * @param[in,out] list     the countries whose souvenirs are there, in the order received
 * @param[in]     country  the country (nullptr or unknown: nothing)
 * @return true if it is new
 */
bool addSouvenir( std::vector<std::string> &list, const char *country );

/**
 * @brief How many lines of data/traces.txt were wrong.
 * @return the number
 */
int tracesErrors();

}   // namespace sunstreak
