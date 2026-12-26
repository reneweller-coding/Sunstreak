/**
 * @file PlaceSounds.h
 * @brief The sounds of the places: sources beside the road that are heard in passing (data/sounds.txt). Which sound stands
 *        where depends only on the seed and the distance along the road; this part chooses, the synthesis is PlaceSynth.h.
 *
 * @author Rene Weller
 */
#pragma once

#include "Biome.h"
#include "Life.h"

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace sunstreak
{

/** @brief Every synthesised sound of the places (names as in data/sounds.txt, in soundName()). */
enum class SoundE : uint8_t
{
    CHURCH_BELLS,     ///< church bells ringing full
    MISSION_BELL,     ///< a single mission bell
    ORTHODOX_BELLS,   ///< small quick bells over a large one
    TEMPLE_BELL,      ///< a great temple bell struck low and long
    BRASS_BELLS,      ///< brass bells and a conch at a temple
    GAMELAN,          ///< a gamelan phrase
    GONGS_CHIMES,     ///< temple gongs and chimes in the wind
    CALL,             ///< a distant wordless call from a minaret
    MARKET,           ///< a market's murmur with calls
    PLAYGROUND,       ///< children at play
    FOOTBALL,         ///< a football crowd cheering
    ACCORDION,        ///< accordion
    BANDONEON,        ///< bandoneon
    MARIACHI,         ///< mariachi trumpets
    OUD,              ///< oud
    SITAR,            ///< sitar
    ERHU,             ///< erhu
    KOTO,             ///< koto
    KORA,             ///< kora
    MBIRA,            ///< mbira
    STEELPAN,         ///< steel pan
    BAGPIPE,          ///< bagpipe
    BALALAIKA,        ///< balalaika
    ANDEAN_FLUTE,     ///< an Andean flute
    DIDGERIDOO,       ///< didgeridoo
    TUKTUKS,          ///< tuk-tuks chattering by
    SCOOTERS,         ///< a swarm of scooters
    TRAM_BELL,        ///< a tram's bell
    TRAIN_HORN,       ///< a train's horn far away (North America)
    TRAIN_WHISTLE,    ///< a train's two-note horn far away (elsewhere)
    SHIP_HORN,        ///< a ship's horn in a port
    ICE_CREAM,        ///< an ice cream van's tune (our own)
    JP_CROSSING,      ///< the bell of a level crossing in Japan
    PED_SIGNAL,       ///< a pedestrian crossing's signal
    SEAGULLS,         ///< seagulls
    TROPICAL_BIRDS,   ///< birds of the tropics
    PARROTS,          ///< parrots
    HOWLERS,          ///< howler monkeys
    ELEPHANTS,        ///< elephants far away
    HYENAS,           ///< hyenas at night
    WOLVES,           ///< wolves howling
    LOONS,            ///< loons on a lake
    FROGS,            ///< frogs at night
    SHEEP_BELLS,      ///< bells of sheep and goats
    ROOSTER,          ///< roosters at dawn
    DOGS,             ///< dogs barking
    WIND_CHIMES,      ///< wind chimes
    WOODPECKER,       ///< a woodpecker
    DESERT_WIND,      ///< wind moaning over an empty desert
    SKUA,             ///< a skua's harsh calls
    GENERATOR,        ///< a station's generator thumping
    COUNT             ///< number of sounds
};

constexpr int SoundCount = static_cast<int>( SoundE::COUNT );   ///< how many sounds there are
constexpr int SoundSlots = 3;                                   ///< sources heard at once at most

/**
 * @brief A sound's name in data/sounds.txt and on the command line.
 * @param[in] s  the sound
 * @return e.g. "church_bells"
 */
const char *soundName( SoundE s );

/**
 * @brief A sound by its name.
 * @param[in] name  as soundName() gives it
 * @return the sound, or SoundE::COUNT
 */
SoundE soundByName( const std::string &name );

constexpr uint8_t SoundDawn = 1;    ///< a time of day: dawn
constexpr uint8_t SoundDay = 2;     ///< day
constexpr uint8_t SoundDusk = 4;    ///< dusk
constexpr uint8_t SoundNight = 8;   ///< night
constexpr uint8_t SoundPrayer = 16; ///< near one of the five times of prayer
constexpr uint8_t SoundAnyTime = 15;   ///< any time

constexpr uint8_t PlaceTown = 1;      ///< streets with lamps or many lanes
constexpr uint8_t PlaceVillage = 2;   ///< houses, but no town
constexpr uint8_t PlaceField = 4;     ///< open country (no town)
constexpr uint8_t PlaceCoast = 8;     ///< the sea beside the road
constexpr uint8_t PlaceLake = 16;     ///< a river or a lake beside the road
constexpr uint8_t PlaceAny = 31;      ///< everywhere

/** @brief What a place is like, as far as the sounds care. */
struct SoundPlace
{
    LifeContext     m_ctx;               ///< country, region, name
    const BiomeDef *m_def = nullptr;     ///< its biome (nullptr: nothing sounds)
    uint8_t         m_kinds = 0;         ///< Place* bits
};

/**
 * @brief What a biome is like.
 * @param[in] def  the biome
 * @return its place (no kinds where nothing can sound: under water, off the map)
 */
SoundPlace soundPlaceOf( const BiomeDef &def );

/** @brief A line of data/sounds.txt. */
struct SoundLine
{
    SoundE           m_sound = SoundE::COUNT;   ///< what sounds
    LifeScene        m_where;                   ///< where in the world
    uint8_t          m_kinds = 0;               ///< Place* bits one of which the place needs
    std::vector<int> m_shapeKinds;              ///< or a prop kind among its scatter rules
    std::vector<int> m_shapeMarks;              ///< or a landmark among them
    uint8_t          m_times = SoundAnyTime;    ///< Sound* time bits
    float            m_perKm = 0.0f;            ///< sources per km on an average stretch
    float            m_loud = 0.0f;             ///< 0..1
    float            m_reach = 0.0f;            ///< metres within which it is heard
};

/**
 * @brief The lines of data/sounds.txt.
 * @return them, in the file's order
 */
const std::vector<SoundLine> &soundLines();

/**
 * @brief How many lines of data/sounds.txt were wrong.
 * @return the number
 */
int soundErrors();

/**
 * @brief Whether a line's sound may stand in a place (the time of day aside).
 * @param[in] line   the line
 * @param[in] place  the place
 * @return true if it may
 */
bool soundFits( const SoundLine &line, const SoundPlace &place );

/** @brief A source beside the road. */
struct SoundSource
{
    uint32_t m_id = 0;                    ///< the same for the same source (never 0)
    SoundE   m_sound = SoundE::COUNT;     ///< what
    double   m_s = 0.0;                   ///< distance along the road
    float    m_side = 1.0f;               ///< -1 left, +1 right
    float    m_off = 20.0f;               ///< metres beyond the road's edge (12..60)
    float    m_loud = 0.5f;               ///< 0..1
    float    m_reach = 300.0f;            ///< metres
    uint8_t  m_times = SoundAnyTime;      ///< Sound* time bits
};

constexpr float SoundCell = 200.0f;      ///< metres of road each line has its own dice for
constexpr float SoundReachMost = 900.0f; ///< the farthest any source is heard
constexpr float SoundNearest = 12.0f;    ///< sources stand at least this far from the road
constexpr float SoundFarthest = 60.0f;   ///< and at most this far

/**
 * @brief The sources of a stretch of road: they depend only on the seed, the distance and the places.
 * @param[in]  seed     the track's seed
 * @param[in]  from     the stretch's start (m)
 * @param[in]  to       and its end
 * @param[in]  placeAt  what the road is like at a distance
 * @param[out] out      the sources (added to)
 */
void soundSources( uint64_t seed, double from, double to, const std::function<const SoundPlace &( double )> &placeAt,
                   std::vector<SoundSource> &out );

/** @brief What the synthesis is told of one slot, once a frame. */
struct SoundFeed
{
    uint32_t m_id = 0;                 ///< the source (0: none, fade out)
    SoundE   m_sound = SoundE::COUNT;  ///< what
    float    m_gain = 0.0f;            ///< 0..1
    float    m_pan = 0.0f;             ///< -1 left .. 1 right
    float    m_pitch = 1.0f;           ///< Doppler shift
    float    m_muffle = 0.0f;          ///< 0..1 behind walls or water
};

using SoundFeeds = std::array<SoundFeed, SoundSlots>;   ///< what all slots are told

/** @brief Where and how the listener is. */
struct SoundEar
{
    double  m_s = 0.0;           ///< distance along the road
    float   m_x = 0.0f;          ///< metres right of the centre line
    float   m_speed = 0.0f;      ///< m/s
    float   m_halfWidth = 6.0f;  ///< half the road's width
    uint8_t m_time = SoundDay;   ///< Sound* time bits now
    float   m_tunnel = 0.0f;     ///< 0..1
    float   m_under = 0.0f;      ///< 0..1 under water
    float   m_rain = 0.0f;       ///< 0..1
};

/**
 * @brief The time of day in the sounds' words.
 * @param[in] hour   the hour of the clock, negative: the place keeps its own light
 * @param[in] stars  0..1 how starry the sky is
 * @param[in] sun    the sun's height (degrees)
 * @return Sound* time bits
 */
uint8_t soundTime( float hour, float stars, float sun );

/**
 * @brief How loud, where and how shifted a source is heard.
 * @param[in] src  the source
 * @param[in] ear  the listener
 * @return its feed (gain 0 when not heard)
 */
SoundFeed hearSource( const SoundSource &src, const SoundEar &ear );

/** @brief Chooses the sources heard: at most three, each keeping its slot while it is among them. */
class SoundStage
{
public:
    /**
     * @brief The slots' feeds for this frame.
     * @param[in] sources  the sources near by
     * @param[in] ear      the listener
     * @return them
     */
    const SoundFeeds &update( const std::vector<SoundSource> &sources, const SoundEar &ear );

    /** @brief Silences all slots. */
    void clear() { m_feeds = SoundFeeds{}; }

private:
    SoundFeeds m_feeds{};   ///< the slots
};

}   // namespace sunstreak
