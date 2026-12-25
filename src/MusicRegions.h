/**
 * @file MusicRegions.h
 * @brief The stations in the musical manners of single regions: flamenco, bhangra, zydeco, bluegrass and fifteen more,
 *        each with its own metre, scale, instruments and arrangement.
 *
 * They do not fit the sixteen-step kit of the other stations (bulerias count twelve, the Greek dances nine and seven),
 * so they have a band of their own: melodic voices, strummed and picked parts written as patterns, and a set of hand
 * drums. MusicSynth hands the station over to it and keeps the crossfade, the echo and the reverb. Every track is
 * composed from its seed; no tune is quoted.
 *
 * Runs on the audio thread; nothing here allocates after the constructor.
 *
 * @author Rene Weller
 */
#pragma once

#include "Dsp.h"
#include "Rng.h"

#include <array>
#include <cstdint>
#include <vector>

namespace sunstreak
{

constexpr int RegionStationCount = 19;   ///< stations the band plays

struct BandStyle;

/** @brief One sample of the band, before the synth's echo and reverb. */
struct BandSample
{
    float m_left = 0.0f;     ///< dry, left
    float m_right = 0.0f;    ///< dry, right
    float m_reverb = 0.0f;   ///< to the reverb
    float m_echo = 0.0f;     ///< to the echo
    bool  m_beat = false;    ///< a beat begins on this sample
};

/** @brief A station's name. @param[in] index 0..RegionStationCount-1 @return its name */
const char *regionStationName( int index );

/**
 * @brief The patterns that are not a whole number of bars, and tunes' rhythms that are not one bar.
 * @return how many (0: all is well)
 */
int regionPatternErrors();

/**
 * @brief Renders a station by itself, for the tests and the measurements (no sound device).
 * @param[in] seed     the track's seed
 * @param[in] station  0..StationCount-1, of either kind
 * @param[in] seconds  how long
 * @return interleaved stereo samples at the synth's rate
 */
std::vector<float> renderStation( uint64_t seed, int station, float seconds );

/** @brief The band of the regional stations. */
class RegionBand
{
public:
    /** @brief Allocates the strings. */
    RegionBand();

    /**
     * @brief Composes a track.
     * @param[in] seed   its seed
     * @param[in] index  its station, 0..RegionStationCount-1
     */
    void start( uint64_t seed, int index );

    /**
     * @brief The next sample.
     * @return it
     */
    BandSample tick();

    /**
     * @brief How long the echo is.
     * @return samples
     */
    int echoSamples() const;

    /**
     * @brief The tempo.
     * @return beats a minute
     */
    float bpm() const { return m_bpm; }

    int m_notes = 0;       ///< melodic notes started since the track began (for the measurements)
    int m_notesOut = 0;    ///< and those of them outside the scale and the chord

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
    };

    /** @brief A drum or other struck thing. */
    struct Hit
    {
        float    m_t = 99.0f;    ///< seconds since struck
        float    m_vel = 0.0f;   ///< velocity
        bool     m_open = false;   ///< let ring
        float    m_ph[3] = {};   ///< phases
        dsp::Svf m_f;            ///< noise band
    };

    /** @brief A chord: its root in semitones above the key and its tones above the root. */
    struct Chord
    {
        int m_root = 0;          ///< root
        int m_tone[4] = {};      ///< root, third, fifth, octave or seventh
    };

    /** @brief Strikes what stands on the step. */
    void onStep();

    /**
     * @brief Writes a four-bar tune.
     * @param[in,out] r     the composition's numbers
     * @param[out]    out   degrees, -1 rest, -2 held
     * @param[in]     high  highest degree
     */
    void compose( Rng &r, int8_t *out, int high );

    /**
     * @brief A scale degree's pitch above the key.
     * @param[in] degree  any
     * @return semitones (with the quarter tones of some scales)
     */
    float semitones( int degree ) const;

    /**
     * @brief The degree nearest to the given one that the chord holds.
     * @param[in] degree  a degree
     * @return a degree of the chord, or the given one
     */
    int snap( int degree ) const;

    /**
     * @brief Starts a note.
     * @param[in,out] v     the voice
     * @param[in]     inst  instrument
     * @param[in]     midi  pitch as a MIDI number, fractions allowed
     * @param[in]     vel   velocity
     * @param[in]     hold  seconds held
     * @param[in]     from  semitones below (or above) from which it slides in
     */
    void note( Voice &v, int inst, float midi, float vel, float hold, float from = 0.0f );

    /**
     * @brief Renders a voice.
     * @param[in,out] v  the voice
     * @return its sample
     */
    float render( Voice &v );

    /**
     * @brief Renders a percussion lane.
     * @param[in] lane  which
     * @return its sample
     */
    float renderHit( int lane );

    const BandStyle *m_style = nullptr;   ///< the station
    int              m_variant = 0;       ///< which of its two sets of patterns
    int              m_barSteps = 16;     ///< steps in a bar
    float            m_bpm = 120.0f;      ///< beats a minute
    double           m_stepLen = 6000.0;  ///< samples a step
    double           m_clock = 1e9;       ///< samples into the step
    long             m_step = -1;         ///< steps since the start
    int              m_key = 0;           ///< transposition
    int              m_scale = 0;         ///< which of the station's scales
    std::array<float, 7> m_scaleSteps{};     ///< its semitones
    int              m_scaleN = 1;           ///< and how many there are
    int              m_prog = 0;          ///< which of its progressions
    std::array<Chord, 16> m_chords{};     ///< the progression read
    int              m_chordCount = 1;    ///< chords in it
    int              m_chord = 0;         ///< the one that sounds
    int              m_arrangement = 0;   ///< which order of parts
    int              m_totalBars = 32;    ///< its length
    int              m_layers = 0;        ///< what plays now
    int              m_melodyIndex = 0;   ///< tune A or B
    int              m_lastBar = 0;       ///< the last bar of a part: a fill
    int8_t           m_melody[2][128] = {};   ///< two four-bar tunes
    std::array<Voice, 12> m_voices;           ///< lead, second, two comps of four, bass, drone
    std::array<Hit, 6>    m_hits;             ///< percussion lanes
    dsp::Noise            m_n;                ///< percussion noise
    Rng                   m_human{ 1 };       ///< small differences between strokes
};

}   // namespace sunstreak
