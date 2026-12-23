/**
 * @file PlaceSynth.h
 * @brief Synthesises the sounds of the places (PlaceSounds.h): every sound composes short phrases of notes, and four simple
 *        instruments play them (struck metal, plucked string, blown or sung tone, filtered noise). Up to three sources at a
 *        time, each with its own level, place in the stereo field, Doppler shift and muffling.
 *
 * The game thread only writes atomics; the audio thread neither locks nor allocates.
 *
 * @author Rene Weller
 */
#pragma once

#include "Dsp.h"
#include "PlaceSounds.h"

#include <array>
#include <atomic>
#include <cstdint>

namespace sunstreak
{

/** @brief The instruments. */
enum class InstrumentE : uint8_t
{
    METAL,   ///< struck metal: a few partials, each dying away at its own pace (bells, gongs, chimes, tines)
    PLUCK,   ///< a plucked string (Karplus-Strong)
    TONE,    ///< a held tone: sine, sawtooth or pulse through formants and a low-pass (voices, reeds, horns, birds)
    NOISE,   ///< noise through a band (surf of voices, clapping, wind, knocks)
};

/** @brief The partials of struck metal. */
enum class MetalE : uint8_t
{
    CHURCH,    ///< a tower bell with its minor third
    TEMPLE,    ///< a great temple bell, beating slowly
    BRASS,     ///< a small brass hand bell
    GONG,      ///< a knobbed gong
    BAR,       ///< a metallophone's bar
    CHIME,     ///< a thin chime
    CLAPPER,   ///< a dull sheep's bell
    TINE,      ///< a thumb piano's tine
    PAN,       ///< a steel pan's note
    COUNT      ///< number of sets
};

/** @brief The waves of a held tone. */
enum class WaveE : uint8_t
{
    SINE,    ///< pure (with a little second harmonic)
    SAW,     ///< sawtooth: bright, voices and reeds
    PULSE,   ///< narrow pulse: nasal reeds, engines
};

/** @brief One note of a phrase. Times in seconds from the phrase's start. */
struct PlaceNote
{
    InstrumentE m_ins = InstrumentE::TONE;   ///< what plays it
    WaveE       m_wave = WaveE::SINE;        ///< TONE: its wave
    MetalE      m_metal = MetalE::CHURCH;    ///< METAL: its partials
    float       m_at = 0.0f;                 ///< when it starts
    float       m_dur = 0.5f;                ///< how long it lasts
    float       m_f0 = 440.0f;               ///< pitch at the start (Hz); NOISE: the band's centre
    float       m_f1 = 440.0f;               ///< pitch after the glide
    float       m_f2 = 440.0f;               ///< pitch at the end
    float       m_glide = 0.15f;             ///< 0..1 of the note at which f1 is reached
    float       m_amp = 0.5f;                ///< loudness
    float       m_attack = 0.01f;            ///< fade in
    float       m_release = 0.08f;           ///< fade out at the end
    float       m_form1 = 0.0f;              ///< TONE: first formant (Hz, 0: none)
    float       m_form2 = 0.0f;              ///< second formant
    float       m_q = 4.0f;                  ///< the formants' and the noise band's quality
    float       m_low = 0.0f;                ///< TONE: low-pass cutoff (Hz, 0: none)
    float       m_vibRate = 0.0f;            ///< vibrato (Hz)
    float       m_vibDepth = 0.0f;           ///< its depth, a share of the pitch
    float       m_amRate = 0.0f;             ///< tremolo (Hz)
    float       m_amDepth = 0.0f;            ///< 0..1
    float       m_wah = 0.0f;                ///< 0..1 the first formant swings with the tremolo
    float       m_breath = 0.0f;             ///< noise mixed in (METAL: the strike)
    float       m_bright = 0.6f;             ///< PLUCK: 0..1 how bright; METAL: how fast it dies (1: as its set)
    float       m_buzz = 0.0f;               ///< PLUCK: the string slapping its bridge (sitar)
};

constexpr int PhraseNotes = 192;   ///< notes of one phrase at most

/** @brief A short piece of one sound, repeated anew as long as the source is heard. */
struct Phrase
{
    std::array<PlaceNote, PhraseNotes> m_notes;            ///< the notes, sorted by their start
    int                                m_count = 0;        ///< how many
    float                              m_length = 4.0f;    ///< seconds until the next phrase

    /**
     * @brief Adds a note (dropped if the phrase is full).
     * @param[in] n  the note
     */
    void add( const PlaceNote &n )
    {
        if ( m_count < PhraseNotes ) m_notes[static_cast<size_t>( m_count++ )] = n;
    }
};

/**
 * @brief Composes a phrase of a sound: new every time, from the dice given (no allocation).
 * @param[in]     sound   which
 * @param[in,out] dice    what varies
 * @param[out]    phrase  the notes and the length
 */
void composePhrase( SoundE sound, dsp::Noise &dice, Phrase &phrase );

/** @brief The synthesis of the sources' sounds. */
class PlaceSynth
{
public:
    /**
     * @brief Tells the slots what sounds (game thread, once a frame).
     * @param[in] feeds  the slots
     */
    void set( const SoundFeeds &feeds );

    /**
     * @brief Adds one sample of all sources (audio thread).
     * @param[in,out] l     left
     * @param[in,out] r     right
     * @param[in]     gain  the effects volume, lowered for horns and sirens
     */
    void render( float &l, float &r, float gain );

private:
    static constexpr int NoteVoices = 28;      ///< notes sounding at once per source
    static constexpr int StringSize = 1024;    ///< a plucked string's delay line (down to 47 Hz)
    static constexpr int EchoSize = 24000;     ///< half a second of echo

    /** @brief A note sounding. */
    struct Voice
    {
        bool                          m_on = false;   ///< sounding
        PlaceNote                     m_note;         ///< what
        float                         m_t = 0.0f;     ///< seconds since it started
        float                         m_phase = 0.0f;       ///< the wave's phase
        float                         m_vib = 0.0f;         ///< the vibrato's
        float                         m_am = 0.0f;          ///< the tremolo's
        std::array<float, 6>          m_partPhase{};        ///< METAL: phases
        std::array<float, 6>          m_partEnv{};          ///< METAL: envelopes
        std::array<float, 6>          m_partDecay{};        ///< METAL: their decay per sample
        dsp::Svf                      m_f1;                 ///< formant or band
        dsp::Svf                      m_f2;                 ///< second formant
        dsp::Svf                      m_lp;                 ///< low-pass
        dsp::Noise                    m_noise;              ///< noise
        std::array<float, StringSize> m_string{};           ///< PLUCK: the delay line
        int                           m_write = 0;          ///< PLUCK: where it is written
        float                         m_last = 0.0f;        ///< PLUCK: the loop's low-pass
    };

    /** @brief A source sounding. */
    struct Slot
    {
        // Written by the game thread.
        std::atomic<uint32_t> m_id{ 0 };          ///< the source
        std::atomic<int>      m_sound{ 0 };       ///< SoundE
        std::atomic<float>    m_gain{ 0.0f };     ///< 0..1
        std::atomic<float>    m_pan{ 0.0f };      ///< -1..1
        std::atomic<float>    m_pitch{ 1.0f };    ///< Doppler shift
        std::atomic<float>    m_muffle{ 0.0f };   ///< 0..1

        // The audio thread's.
        uint32_t                      m_now = 0;            ///< the source playing
        SoundE                        m_playing{};          ///< its sound
        float                         m_level = 0.0f;       ///< its gain, smoothed (0: idle)
        float                         m_side = 0.0f;        ///< pan, smoothed
        float                         m_shift = 1.0f;       ///< pitch, smoothed
        float                         m_wall = 0.0f;        ///< muffling, smoothed
        float                         m_clock = 0.0f;       ///< seconds into the phrase
        int                           m_next = 0;           ///< the next note of it
        dsp::Noise                    m_dice;               ///< what composes
        dsp::Svf                      m_wallLp;             ///< the muffling
        dsp::Svf                      m_dc;                 ///< takes out what no speaker should get
        Phrase                        m_phrase;             ///< the notes
        std::array<Voice, NoteVoices> m_voices;             ///< the notes sounding
    };

    /**
     * @brief Starts a note.
     * @param[in,out] s  the source
     * @param[in]     n  the note
     */
    void start( Slot &s, const PlaceNote &n );

    /**
     * @brief One sample of a note.
     * @param[in,out] v      the voice
     * @param[in]     shift  the Doppler shift
     * @return the sample
     */
    float play( Voice &v, float shift );

    std::array<Slot, SoundSlots> m_slots;            ///< the sources
    std::array<float, EchoSize>  m_echo{};           ///< the echo's delay line
    int                          m_echoPos = 0;      ///< where it is
    float                        m_echoDamp = 0.0f;  ///< its low-pass
    int                          m_echoTail = 0;     ///< samples the echo still has to ring
    uint32_t                     m_ticks = 0;        ///< samples rendered
};

}   // namespace sunstreak
