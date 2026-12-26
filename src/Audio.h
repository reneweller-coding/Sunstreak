/**
 * @file Audio.h
 * @brief All sound, synthesised live: a V8 engine with turbo, tyres, wind, kerbs, gravel, effects, and a
 *        generative arcade soundtrack. Music files in a "music" folder replace the soundtrack if present.
 *
 * The game thread sets the engine's state and posts effects; the synthesis runs in raylib's audio callback, which
 * reads the state through atomics and the effects through a lock-free queue.
 *
 * @author Rene Weller
 */
#pragma once

#include <algorithm>

#include "Music.h"
#include "PlaceSounds.h"

#include <raylib.h>

#include <cstdint>
#include <string>
#include <vector>

namespace sunstreak
{

/** @brief Sound effects. */
enum class SfxE : uint8_t
{
    SHIFT,        ///< gear change clunk
    BACKFIRE,     ///< exhaust pops on lift-off
    BLOWOFF,      ///< turbo blow-off valve
    CRASH,        ///< heavy hit
    BUMP,         ///< light hit
    CONE,         ///< plastic cone
    WHOOSH,       ///< a car rushing past
    LAND,         ///< touching down after a jump
    CHECKPOINT,   ///< extended time
    NEAR_MISS,    ///< close pass
    BEEP,         ///< countdown
    GO,           ///< start
    TICK,         ///< menu move
    SELECT,       ///< menu confirm
    WARNING,      ///< little time left
    BOOST,        ///< boost kicks in
    STAGE,        ///< a new stage
    GAMEOVER,     ///< time is up
    VICTORY,      ///< a podium finish
    JINGLE,       ///< a station's ident (the strength picks its tune)
    HORN,         ///< a car's horn, a little different each time
    JET,          ///< jet engines coming over and away
    BELL,         ///< one stroke of a small bell (level crossings, opening bridges)
    COUNT         ///< number of effects
};

/**
 * @brief The Doppler shift of a sound from something on the road.
 * @param[in] closing  how fast it and the listener come together (m/s; negative: apart)
 * @return the pitch factor
 */
inline float doppler( float closing )
{
    return 343.0f / ( 343.0f - std::clamp( closing, -120.0f, 120.0f ) );
}

/** @brief What the engine and the tyres are doing. */
struct EngineState
{
    bool  m_active = false;      ///< a car is running
    float m_rpm = 0.1f;          ///< 0..1.15 of the redline
    float m_throttle = 0.0f;     ///< 0..1
    float m_speed = 0.0f;        ///< m/s
    float m_slip = 0.0f;         ///< 0..1 squeal
    float m_dull = 0.0f;         ///< 0..1 the engine muffled by the water of a ford
    float m_draft = 0.0f;        ///< 0..1 in a slipstream: the wind drops and flutters
    float m_offroad = 0.0f;      ///< 0..1 gravel
    float m_rumble = 0.0f;       ///< 0..1 kerb
    bool  m_boost = false;       ///< boosting
    bool  m_limiter = false;     ///< on the rev limiter
    bool  m_shifting = false;    ///< in a gear change (ignition cut)
    int   m_cylinders = 8;       ///< engine layout: 4, 8 (cross-plane V8) or 12
    float m_idle = 900.0f;       ///< idle rpm
    float m_redline = 7800.0f;   ///< redline rpm
    float m_bright = 1.0f;       ///< tone brightness
    bool  m_bike = false;        ///< a motorcycle's engine: 1 single, 2 V-twin, 3 even twin, 4 in line
    float m_wind = 1.0f;         ///< factor on the wind of the speed (from a motorcycle's saddle more)
    bool  m_vtwin = false;       ///< the big V-twin of a chopper: a thump and a dry bark with every firing
    float m_depth = 1.0f;        ///< its pitch of voice: below 1 deeper (the bagger)
    float m_loud = 1.0f;         ///< its loudness (the long-fork chopper's open pipes)
    bool  m_sled = false;        ///< the snowmobile: a buzzing two-stroke twin, skis that hiss and never squeal
};

/** @brief The sounds of the place around the car (set once per frame; the synthesis glides between them). */
struct Ambience
{
    float m_surf = 0.0f;         ///< 0..1 waves on a shore
    float m_surfPan = 0.0f;      ///< -1 left .. 1 right: where the water is
    float m_wind = 0.0f;         ///< 0..1 wind over open land
    float m_jungle = 0.0f;       ///< 0..1 insects and birds
    float m_city = 0.0f;         ///< 0..1 traffic hum and distant horns
    float m_rain = 0.0f;         ///< 0..1 rain on the car
    float m_tunnel = 0.0f;       ///< 0..1 inside a tunnel: the engine echoes
    float m_bridge = 0.0f;       ///< 0..1 on a bridge: the expansion joints thump
    float m_underwater = 0.0f;   ///< 0..1 in a glass tunnel under the sea: muffled, a hum, whales
    float m_cicadas = 0.0f;      ///< 0..1 cicadas in the heat of the day
    float m_crickets = 0.0f;     ///< 0..1 crickets in the warm night
    float m_cowbells = 0.0f;     ///< 0..1 cowbells on the high pastures
    float m_siren = 0.0f;        ///< 0..1 a police siren, louder as it nears
    float m_sirenPan = 0.0f;     ///< -1 left .. 1 right: where it is
    int   m_sirenKind = 0;       ///< 0 the long wail, 1 the two tones of Europe
    float m_sirenPitch = 1.0f;   ///< its Doppler shift: above 1 coming nearer, below going away
    float m_scrape = 0.0f;       ///< 0..1 metal scraping along the road (a fallen two-wheeler)
    float m_pack = 0.0f;         ///< 0..1 a motorcycle club's pack near: one low many-voiced rumble
    float m_packPan = 0.0f;      ///< -1 left .. 1 right: where it is
    float m_packPitch = 1.0f;    ///< its Doppler shift
};

/** @brief The sound system. */
class Audio
{
public:
    /**
     * @brief Opens the audio device and starts the synthesis.
     * @param[in] musicDirs  folders to look for music files in
     * @return true if sound works
     */
    bool init( const std::vector<std::string> &musicDirs );

    /** @brief Stops everything. */
    void shutdown();

    /**
     * @brief Sets the engine's state (once per frame).
     * @param[in] s  the state
     */
    void setEngine( const EngineState &s );

    /**
     * @brief Sets the second player's engine (two players): both sound a little quieter, one to each side.
     * @param[in] s  its state, or nullptr when there is no second player
     */
    void setSecondEngine( const EngineState *s );

    /**
     * @brief Sets the sounds of the place (once per frame).
     * @param[in] a  the ambience
     */
    void setAmbience( const Ambience &a );

    /**
     * @brief Sets the sources beside the road that are heard (once per frame).
     * @param[in] feeds  the slots
     */
    void setPlaceSounds( const SoundFeeds &feeds );

    /**
     * @brief Plays an effect.
     * @param[in] type      which effect
     * @param[in] strength  0..1
     * @param[in] pan       -1 left .. 1 right
     * @param[in] pitch     its Doppler shift (1: none)
     */
    void play( SfxE type, float strength = 1.0f, float pan = 0.0f, float pitch = 1.0f );

    /**
     * @brief Plays a musical cue on the soundtrack's next beat (at once if no generated music plays).
     * @param[in] type      which effect
     * @param[in] strength  0..1
     */
    void playOnBeat( SfxE type, float strength = 1.0f );

    /**
     * @brief Tells the soundtrack the game's mood.
     * @param[in] tension  0..1
     * @param[in] drive    0..1
     */
    void setMood( float tension, float drive );

    /**
     * @brief Sets the volumes.
     * @param[in] music  0..1
     * @param[in] sfx    0..1
     */
    void setVolumes( float music, float sfx );

    /**
     * @brief Starts a track: a generated one on a radio station (crossfading), or the next music file.
     * @param[in] seed     the track's seed
     * @param[in] station  0..stationCount()-1 a generated station, stationCount() the music files
     */
    void startMusic( uint64_t seed, int station );

    /** @brief Stops the soundtrack. */
    void stopMusic();

    /**
     * @brief Keeps file music streaming (once per frame).
     */
    void update();

    /**
     * @brief Whether music files replace the generated soundtrack.
     * @return true if files were found
     */
    bool hasFileMusic() const { return !m_files.empty(); }

    /**
     * @brief Renders a scripted drive (idle, full throttle through the gears, boost, lift-off, effects, music) into
     *        a WAV file without opening a device, and writes peak and RMS per second beside it -- levels are
     *        checked there, never through the speakers.
     * @param[in] path     the WAV file
     * @param[in] seconds  its length
     * @param[in] station  -1 the scripted drive with music, -2 the ambiences one after the other, else that station's music
     *                     alone
     * @return true if written
     */
    static bool renderTest( const std::string &path, float seconds, int station = -1 );

    /**
     * @brief Renders sources of places' sounds offline, at their loudest, through the whole output stage.
     * @param[in] sounds   up to three of them at once
     * @param[in] seconds  the length; the last three and a half seconds they fade out and the echo dies
     * @return interleaved stereo at 48 kHz
     */
    static std::vector<float> renderPlaces( const std::vector<SoundE> &sounds, float seconds );

    /**
     * @brief Renders the engine alone, offline, as it sounds at one steady state (its level is checked there).
     * @param[in] state    the engine and what it does
     * @param[in] seconds  the length
     * @return mono at 48 kHz, after the first second in which it starts up
     */
    static std::vector<float> renderEngineAlone( const EngineState &state, float seconds );

    /**
     * @brief Renders a pack's rumble alone, offline (its level is checked there).
     * @param[in] ambience  m_pack, m_packPan and m_packPitch of it
     * @param[in] seconds   the length
     * @return mono at 48 kHz, after the first second in which it swells
     */
    static std::vector<float> renderPackAlone( const Ambience &ambience, float seconds );

    /**
     * @brief The command line's --sound-test: writes one sound (or "mix", three at once) as a WAV file without opening a
     *        device, with its peak and the time it took beside it; "list" prints the names.
     * @param[in] name  the sound's name, "mix" or "list"
     * @param[in] path  the WAV file
     * @return true if done
     */
    static bool soundTest( const std::string &name, const std::string &path );

private:
    bool                     m_ok = false;            ///< the device is open
    AudioStream              m_stream{};              ///< the synthesis stream
    std::vector<std::string> m_files;                 ///< music files found
    size_t                   m_fileIndex = 0;         ///< the next file
    Music                    m_music{};               ///< the playing file
    bool                     m_musicLoaded = false;   ///< m_music is valid
    bool                     m_musicOn = false;       ///< the soundtrack should play
    bool                     m_fileMode = false;      ///< music files instead of the radio
    float                    m_musicVolume = 0.7f;    ///< 0..1
};

}   // namespace sunstreak
