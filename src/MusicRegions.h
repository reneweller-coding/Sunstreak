/**
 * @file MusicRegions.h
 * @brief The band of the regional stations: it composes a track from a station of data/stations/ and plays it - an
 *        electronic core (CoreKit.h) with a region's own instruments, scales and drums on top (BandVoices.cpp).
 *
 * MusicSynth hands those stations over to it and keeps the crossfade, the echo and the reverb. Every track is composed
 * from its seed; no tune is quoted. Runs on the audio thread; nothing here allocates after the constructor (but the
 * test's log, where one is asked for).
 *
 * @author Rene Weller
 */
#pragma once

#include "CoreKit.h"
#include "Dsp.h"
#include "Rng.h"
#include "StationData.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace sunstreak
{

/** @brief One sample of the band, before the synth's echo and reverb. */
struct BandSample
{
    float m_left = 0.0f;     ///< dry, left
    float m_right = 0.0f;    ///< dry, right
    float m_reverb = 0.0f;   ///< to the reverb
    float m_echo = 0.0f;     ///< to the echo
    bool  m_beat = false;    ///< a beat begins on this sample
};

/** @brief The parts a measurement can take alone. */
enum class StemE
{
    DRUMS,    ///< bass drum, snare, toms
    HATS,     ///< cymbals and the riser
    BASS,     ///< the bass, synth and local
    CHORDS,   ///< arpeggio, pad, stabs
    LEAD,     ///< the local lead and its second voice
    COMP,     ///< the local chord parts and the drone
    SYNTH,    ///< the synth lead
    PERC,     ///< the hand percussion
    COUNT     ///< how many
};

/**
 * @brief A station's name.
 * @param[in] index  its place in data/stations/
 * @return its name
 */
const char *regionStationName( int index );

/**
 * @brief How many stations the radio has: the classic ones and those of data/stations/.
 * @return them
 */
int stationCount();

/**
 * @brief Renders a station by itself, for the tests and the measurements (no sound device).
 *
 * @param[in]  seed     the track's seed
 *
 * @param[in]  station  0..stationCount()-1, of either kind
 *
 * @param[in]  seconds  how long
 *
 * @param[in]  stems    the parts heard, a bit per StemE (only for the band's stations)
 *
 * @param[out] log      what the band played, a line each (nullptr: not wanted)
 *
 * @param[in] drive    the speed the station hears, 0..1
 * @return interleaved stereo samples at the synth's rate
 */
std::vector<float> renderStation( uint64_t seed, int station, float seconds, unsigned stems = ~0u,
                                  std::string *log = nullptr , float drive = 0.5f);

/** @brief The band of the regional stations. */
class RegionBand
{
public:
    /** @brief Allocates the strings. */
    RegionBand();

    /**
     * @brief Composes a track.
     *
     * @param[in] seed   its seed
     *
     * @param[in] index  its station's place in data/stations/
     */
    void start( uint64_t seed, int index );

    /**
     * @brief The next sample.
     *
     * @return it
     */
    BandSample tick();

    /**
     * @brief The game's mood.
     *
     * @param[in] drive  0..1 (speed): opens the filters
     */
    void setMood( float drive ) { m_drive = drive; }

    /**
     * @brief Sets the speed without the gliding, for renders.
     * @param[in] drive  0..1
     */
    void startMood( float drive ) { m_drive = m_driveNow = drive; }

    /**
     * @brief How long the echo is.
     *
     * @return samples
     */
    int echoSamples() const;

    /**
     * @brief The tempo.
     *
     * @return beats a minute
     */
    float bpm() const { return m_bpm; }

    int          m_notes = 0;         ///< melodic notes started since the track began (for the measurements)
    int          m_notesOut = 0;      ///< and those of them outside the scale and the chord
    unsigned     m_stems = ~0u;       ///< the parts heard (tests)
    std::string *m_log = nullptr;     ///< where the tests want what is played written

private:
    /** @brief A melodic voice. */
    struct Voice
    {
        int                m_inst = 0;          ///< the instrument
        float              m_f = 220.0f;        ///< frequency now
        float              m_target = 220.0f;   ///< and where it glides to
        float              m_glide = 0.002f;    ///< how fast, per sample
        float              m_t = 99.0f;         ///< seconds since the note
        float              m_hold = 0.0f;       ///< seconds until it is let go
        float              m_env = 0.0f;        ///< amplitude envelope of a held tone
        float              m_vel = 0.0f;        ///< velocity
        float              m_again = 0.0f;      ///< seconds until a tremolo strikes again
        float              m_ph[4] = {};        ///< oscillator phases
        std::vector<float> m_string;            ///< plucked string's delay line
        size_t             m_write = 0;         ///< its write index
        float              m_last = 0.0f;       ///< loop filter
        dsp::Svf           m_f1;                ///< body filter
        dsp::Noise         m_noise;             ///< breath and pluck
        float              m_dph[2] = {};       ///< the drone strings' phases
    };

    /** @brief The rest of a roll: strokes still to come within a step. */
    struct Roll
    {
        int   m_left = 0;       ///< how many
        float m_every = 0.0f;   ///< samples between them
        float m_wait = 0.0f;    ///< samples to the next
        float m_vel = 0.0f;     ///< their velocity
    };

    /** @brief A drum or other struck thing of the hand percussion. */
    struct Hit
    {
        float    m_t = 99.0f;      ///< seconds since struck
        float    m_vel = 0.0f;     ///< velocity
        bool     m_open = false;   ///< let ring
        float    m_ph[3] = {};     ///< phases
        dsp::Svf m_f;              ///< noise band
    };

    /** @brief A part of the arrangement. */
    struct Section
    {
        const char *m_name = "";   ///< for the measurements
        int         m_bars = 0;    ///< length
        int         m_parts = 0;   ///< what plays (PartE bits)
        int         m_tune = 0;    ///< tune A, B or the hook
        float       m_open = 1.0f; ///< how wide the filters stand
    };

    /** @brief Strikes what stands on the step. */
    void onStep();

    /**
     * @brief Strikes the electronic core's step.
     * @param[in] sec  the part
     * @param[in] barIn  the bar in it
     * @param[in] s  the step
     */
    void coreStep( const Section &sec, int barIn, int s );

    /**
     * @brief Strikes the region's own parts.
     * @param[in] sec  the part
     * @param[in] barIn
     * @param[in] s
     */
    void localStep( const Section &sec, int barIn, int s );

    /**
     * @brief Plays the tune on the local and the synth lead.
     * @param[in] sec
     * @param[in] barIn
     * @param[in] s
     */
    void tuneStep( const Section &sec, int barIn, int s );

    /**
     * @brief Writes a four-bar tune as the old stations do, from their rhythms.
     *
     * @param[in,out] r     the composition's numbers
     *
     * @param[out]    out   degrees, -1 rest, -2 held
     *
     * @param[in]     high  highest degree
     */
    void composeClassic( Rng &r, int8_t *out, int high );

    /**
     * @brief Writes a four-bar tune from a motif: statement, answer, the motif moved, cadence.
     *
     * @param[in,out] r    the composition's numbers
     *
     * @param[out]    out  degrees, -1 rest, -2 held
     */
    void composeMotif( Rng &r, int8_t *out );

    /**
     * @brief Writes the hook: two bars that are easy to keep.
     *
     * @param[in,out] r    the composition's numbers
     *
     * @param[out]    out  degrees, -1 rest, -2 held
     */
    void composeHook( Rng &r, int8_t *out );

    /**
     * @brief A scale degree's pitch above the key.
     *
     * @param[in] degree  any
     *
     * @return semitones (with the quarter tones of some scales)
     */
    float semitones( int degree ) const;

    /**
     * @brief The degree nearest to the given one that the chord holds.
     *
     * @param[in] degree  a degree
     *
     * @return a degree of the chord, or the given one
     */
    int snap( int degree ) const;

    /**
     * @brief Where a line's part has its key's root.
     * @param[in] midi  the line's note
     * @return the note taken
     */
    float tonic( int midi ) const;

    /**
     * @brief Where the drone lies in the present key.
     * @return Hz
     */
    float droneHz() const;

    /**
     * @brief A chord's root against the key, folded so that the parts stay in their register.
     * @param[in] root
     * @return it
     */
    float folded( int root ) const;

    /**
     * @brief Starts a note on a local instrument.
     *
     * @param[in,out] v     the voice
     *
     * @param[in]     inst  instrument
     *
     * @param[in]     midi  pitch as a MIDI number, fractions allowed
     *
     * @param[in]     vel   velocity
     *
     * @param[in]     hold  seconds held
     *
     * @param[in]     from  semitones below (or above) from which it slides in
     */
    void note( Voice &v, int inst, float midi, float vel, float hold, float from = 0.0f );

    /**
     * @brief Renders a voice.
     *
     * @param[in,out] v  the voice
     *
     * @return its sample
     */
    float render( Voice &v );

    /**
     * @brief Renders a percussion lane.
     *
     * @param[in] lane  which
     *
     * @return its sample
     */
    float renderHit( int lane );

    /**
     * @brief Strikes a lane of hand percussion.
     * @param[in] lane
     * @param[in] vel  0..1
     * @param[in] open  let ring
     */
    void strikeLane( int lane, float vel, bool open );

    /**
     * @brief Reads a roll's letter (D two, T three, Q four strokes; small ones softer) and arms the rest of it.
     *
     * @param[in]  k     the pattern's letter
     *
     * @param[out] roll  the strokes to come
     *
     * @return the first stroke's velocity, 0 if it is no roll
     */
    float armRoll( char k, Roll &roll ) const;

    /**
     * @brief Writes a line to the tests' log.
     * @param[in] part  who
     * @param[in] midi
     * @param[in] hold  seconds
     */
    void logNote( const char *part, float midi, float hold );

    const StationBank *m_bank = nullptr;    ///< the table it plays from
    const StationDef  *m_style = nullptr;   ///< the station
    CoreKit            m_kit;               ///< the electronic core
    int                m_variant = 0;       ///< which of its two sets of patterns
    int                m_barSteps = 16;     ///< steps in a bar
    float              m_bpm = 120.0f;      ///< beats a minute
    double             m_stepLen = 6000.0;  ///< samples a step
    double             m_clock = 1e9;       ///< samples into the step
    long               m_step = -1;         ///< steps since the start
    long               m_samples = 0;       ///< samples since the start
    int                m_key = 0;           ///< transposition
    int                m_keyHome = 0;       ///< the same without the lift of the last drop
    int                m_scale = 0;         ///< which of the station's scales
    std::array<float, 7> m_scaleSteps{};    ///< its semitones
    int                m_scaleN = 1;        ///< and how many there are
    int                m_prog = 0;          ///< which of its progressions
    int                m_chord = 0;         ///< the chord that sounds
    std::array<Section, 10> m_sections{};   ///< the arrangement
    int                m_sectionCount = 0;  ///< its parts
    int                m_totalBars = 32;    ///< its length
    const Section     *m_section = nullptr; ///< the part that plays
    int                m_lastBar = 0;       ///< the last bar of a part: a fill
    int8_t             m_melody[3][128] = {};   ///< two four-bar tunes and the hook
    std::array<Voice, 12> m_voices;         ///< lead, second, two comps of four, bass, drone
    std::array<Hit, 6>    m_hits;           ///< percussion lanes
    dsp::Noise            m_n;              ///< percussion noise
    Rng                   m_human{ 1 };     ///< small differences between strokes
    std::array<Roll, 6>   m_rolls{};        ///< rolls of the hand percussion
    std::array<Roll, static_cast<size_t>( DrumPartE::COUNT )> m_drumRolls{};   ///< and of the drum machine
    float                 m_droneHz = 110.0f;   ///< the key's root, low: drone strings and natural tones
    float                 m_driveNow = 0.0f;   ///< the speed as the station has taken it up
    float                 m_drive = 0.0f;   ///< the game's speed
    float                 m_gap = 1.0f;     ///< the breath before the drop
    bool                  m_gapNow = false; ///< it is being taken
    float                 m_heldCrush[3] = {};   ///< the 8-bit colour's held samples
    dsp::Noise            m_crackle;        ///< the record's noise
    dsp::Svf              m_crackleF;       ///< and its band
    float                 m_click = 0.0f;   ///< a crackle dying
};

}   // namespace sunstreak
