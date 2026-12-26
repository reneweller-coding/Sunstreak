/**
 * @file CoreKit.h
 * @brief The electronic core of the regional stations: drum machine, synth bass, arpeggio, pad, stabs and the synth
 *        lead. RegionBand tells it what to strike; it makes the sound.
 *
 * Every instrument is set so that a level of 1 in a station's line sits where the mix wants it
 * (data/stations/README.txt); a station only says more or less.
 *
 * Runs on the audio thread; nothing here allocates.
 *
 * @author Rene Weller
 */
#pragma once

#include "Dsp.h"
#include "StationData.h"

#include <array>

namespace sunstreak
{

/** @brief A sample of one stereo part. */
struct Stereo
{
    float l = 0.0f;   ///< left
    float r = 0.0f;   ///< right
};

/** @brief The electronic instruments of one station. */
class CoreKit
{
public:
    /**
     * @brief Silences everything and takes a station's kinds.
     * @param[in] station  it
     * @param[in] seed  for the noise
     */
    void start( const StationDef &station, uint32_t seed );

    /**
     * @brief Strikes a machine drum.
     * @param[in] m  which
     * @param[in] vel  0..1
     * @param[in] pitch  a tom's (Hz)
     */
    void strike( DrumPartE m, float vel, float pitch = 0.0f );

    /**
     * @brief A noise sweep upwards.
     * @param[in] seconds  how long
     */
    void rise( float seconds );

    /**
     * @brief A note of the synth bass.
     *
     * @param[in] midi    pitch
     *
     * @param[in] hold    seconds
     *
     * @param[in] accent  louder, the filter wider
     *
     * @param[in] slide   glide into it without striking again
     */
    void bass( float midi, float hold, bool accent, bool slide );

    /**
     * @brief A note of the arpeggio.
     * @param[in] midi
     * @param[in] hold seconds
     * @param[in] vel 0..1
     */
    void arp( float midi, float hold, float vel );

    /**
     * @brief The chord the tracker arpeggio cycles.
     *
     * @param[in] midi  its tones
     *
     * @param[in] n     how many (up to 4)
     *
     * @param[in] rate  tones a second
     */
    void trackerChord( const float *midi, int n, float rate );

    /**
     * @brief The pad's chord.
     * @param[in] midi  its tones
     * @param[in] n  how many (up to 4)
     * @param[in] hold  seconds
     */
    void pad( const float *midi, int n, float hold );

    /**
     * @brief The pad's gate on this step.
     * @param[in] open  whether it sounds
     */
    void gate( bool open ) { m_gateTarget = open ? 1.0f : 0.08f; }

    /**
     * @brief A stab.
     * @param[in] midi  the chord
     * @param[in] n  tones
     * @param[in] vel  0..1
     * @param[in] hold  seconds
     */
    void stab( const float *midi, int n, float vel, float hold );

    /**
     * @brief A note of the synth lead.
     * @param[in] midi
     * @param[in] vel
     * @param[in] hold seconds
     * @param[in] glide slide into it
     */
    void lead( float midi, float vel, float hold, bool glide );

    /**
     * @brief How wide the filters stand.
     *
     * @param[in] open  0 closed .. 1 open (the arrangement and the game's speed)
     */
    void setOpen( float open ) { m_open = open; }

    /**
     * @brief Seconds since the bass drum (for the side chain).
     * @return them
     */
    float sinceKick() const { return m_drum[0].m_t; }

    /**
     * @brief The next sample of bass drum, snare and toms.
     * @return it
     */
    Stereo drums();
    /**
     * @brief The next sample of the cymbals and the riser.
     * @return it
     */
    Stereo cymbals();
    /**
     * @brief The next sample of the bass.
     * @return it
     */
    float bassTick();
    /**
     * @brief The next sample of the arpeggio.
     * @return it
     */
    Stereo arpTick();
    /**
     * @brief The next sample of pad and stabs.
     * @return them
     */
    Stereo chordTick();
    /**
     * @brief The next sample of the synth lead.
     * @return it
     */
    float leadTick();

private:
    /** @brief A struck drum. */
    struct Struck
    {
        float m_t = 99.0f;   ///< seconds since struck
        float m_vel = 0.0f;  ///< velocity
        float m_pitch = 0.0f;///< a tom's pitch
        float m_ph = 0.0f;   ///< phase
        float m_ph2 = 0.0f;  ///< a second one
    };

    /** @brief One oscillator voice of arpeggio or stab. */
    struct Osc
    {
        float    m_t = 99.0f;   ///< seconds since struck
        float    m_hold = 0.0f; ///< seconds held
        float    m_vel = 0.0f;  ///< velocity
        float    m_f = 220.0f;  ///< pitch (Hz)
        float    m_ph[3] = {};  ///< phases
        dsp::Svf m_filter;      ///< its filter
    };

    const StationDef     *m_station = nullptr;   ///< whose kinds
    std::array<Struck, static_cast<size_t>( DrumPartE::COUNT )> m_drum;   ///< the drum machine
    dsp::Noise            m_noise;               ///< its noise
    dsp::Noise            m_noise2;              ///< the right ear's
    dsp::Svf m_snareF;   ///< filters: snareF
    dsp::Svf m_snareF2;   ///< filters: snareF2
    dsp::Svf m_hatF;   ///< filters: hatF
    dsp::Svf m_rideF;   ///< filters: rideF
    dsp::Svf m_crashF;   ///< filters: crashF
    dsp::Svf m_crashF2;   ///< filters: crashF2
    dsp::Svf m_riserF;   ///< filters: riserF
    dsp::Svf m_kickF;   ///< filters: kickF
    float m_riseT = 0.0f;   ///< the sweep: riseT
    float m_riseLen = 0.0f;   ///< the sweep: riseLen
    int                   m_tick = 0;            ///< samples, for what need not move on every one
    float                 m_open = 1.0f;         ///< the filters' width asked
    float                 m_openNow = 1.0f;      ///< and as it is

    // Bass.
    float m_bassF = 55.0f;   ///< pitch now and aimed at: bassF
    float m_bassTarget = 55.0f;   ///< pitch now and aimed at: bassTarget
    float m_bassT = 99.0f;   ///< since struck, and held: bassT
    float m_bassHold = 0.0f;   ///< since struck, and held: bassHold
    float    m_bassEnv = 0.0f;                        ///< gate
    float    m_bassAccent = 1.0f;                     ///< accent
    float    m_bassPh[4] = {};                        ///< phases
    dsp::Svf m_bassFilter;                            ///< its low-pass

    std::array<Osc, 4>  m_arp;            ///< arpeggio voices in turn
    int                 m_arpNext = 0;    ///< the next
    float               m_trackF[4] = {}; ///< the tracker's chord (Hz)
    int                 m_trackN = 0;     ///< its tones
    float               m_trackRate = 24; ///< tones a second
    float               m_trackT = 0.0f;  ///< seconds into the cycle

    float    m_padF[4] = {};                   ///< the pad's tones (Hz)
    int      m_padN = 0;                       ///< how many
    float    m_padHold = 0.0f;                 ///< seconds left
    float    m_padEnv = 0.0f;                  ///< envelope
    float m_gateTarget = 1.0f;   ///< the gate: gateTarget
    float m_gate = 1.0f;   ///< the gate: gate
    float    m_padPh[12] = {};                 ///< oscillators
    float    m_lfo = 0.0f;                     ///< slow movement
    dsp::Svf m_padL;   ///< filters (left and right, a second formant): padL
    dsp::Svf m_padR;   ///< filters (left and right, a second formant): padR
    dsp::Svf m_padL2;   ///< filters (left and right, a second formant): padL2
    dsp::Svf m_padR2;   ///< filters (left and right, a second formant): padR2

    std::array<Osc, 4> m_stab;          ///< a stab's tones
    float              m_stabLoop = 0;  ///< the filtered stab's sweep

    float m_leadF = 440.0f;   ///< synth lead pitch: leadF
    float m_leadTarget = 440.0f;   ///< synth lead pitch: leadTarget
    float m_leadT = 99.0f;   ///< since struck, held: leadT
    float m_leadHold = 0.0f;   ///< since struck, held: leadHold
    float m_leadEnv = 0.0f;   ///< gate and velocity: leadEnv
    float m_leadVel = 0.0f;   ///< gate and velocity: leadVel
    float    m_leadPh[6] = {};                          ///< phases
    dsp::Svf m_leadFilter;                              ///< its filter
};

}   // namespace sunstreak
