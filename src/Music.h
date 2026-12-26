/**
 * @file Music.h
 * @brief The generative soundtrack: fifty radio stations, each a style, each track composed from a seed.
 *
 * Eight genre stations (synthwave, house, acid techno, trance, drum and bass, chiptune, funk fusion, big beat), sixteen
 * that carry a region's colours (city pop, koto, Bollywood, desert maqam, afrobeat, samba, tango, the Andes, Caribbean
 * steel, mariachi, Celtic, Balkan brass, gamelan, the outback, the steppe, the north), Route 66 and lo-fi. A track picks
 * its tempo, key, scale or mode, chord progression, two melodies with their rhythms, one of the style's lead
 * instruments and an arrangement of 32 to 64 bars with fills, crashes and risers; the arrangement loops until the next
 * track. A request crossfades to a new track.
 *
 * The stations behind those are the regions' own and the newer ones; data/stations/ describes them and
 * MusicRegions.h plays them.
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
#include <memory>
#include <string>
#include <vector>

namespace sunstreak
{

constexpr int ClassicStations = 31;   ///< the stations of this file's kit

class RegionBand;

/** @brief The generated stations: these and those of data/stations/ (MusicRegions.cpp). @return how many */
int stationCount();

/** @name Stations with a region (the biomes' AUTO choice) */
///@{
constexpr int StationCityPop = 8;      ///< Japan, Korea: city pop
constexpr int StationKoto = 9;         ///< East Asia: koto, taiko, pentatonic
constexpr int StationBollywood = 10;   ///< South Asia: sitar, tabla, tanpura
constexpr int StationDesert = 11;      ///< North Africa, the Middle East: oud, darbuka, Hijaz
constexpr int StationAfro = 12;        ///< Africa: congas, kalimba, highlife guitar
constexpr int StationSamba = 13;       ///< Brazil: surdo, agogo, nylon guitar
constexpr int StationTango = 14;       ///< the Southern Cone: bandoneon, habanera
constexpr int StationAndes = 15;       ///< the Andes: pan flute, charango, bombo
constexpr int StationCaribbean = 16;   ///< the Caribbean: steel drums, skank organ
constexpr int StationMariachi = 17;    ///< Mexico, Central America: trumpets, accordion
constexpr int StationCeltic = 18;      ///< Ireland, Scotland, Wales, Brittany: whistle, fiddle, bodhran
constexpr int StationBalkan = 19;      ///< the Balkans: brass, clarinet, fast two-step
constexpr int StationGamelan = 20;     ///< Southeast Asia: gamelan, kendang, pelog
constexpr int StationOutback = 21;     ///< Australia: didgeridoo, clapsticks, breaks
constexpr int StationSteppe = 22;      ///< Central Asia, Mongolia: gallop, fiddle, throat drone
constexpr int StationNordic = 23;      ///< Scandinavia, the Baltic, Iceland: fiddle, frame drum, wide pads
constexpr int StationRoute66 = 24;     ///< North America on the open road: twang, harmonica, train beat
constexpr int StationLofi = 25;        ///< lo-fi beats
constexpr int StationKpop = 26;        ///< Korea: K-pop, punchy and bright
constexpr int StationFado = 27;        ///< Portugal: fado, guitars, no drums to speak of
constexpr int StationSchlager = 28;    ///< the German-speaking countries: Schlager, disco fox
constexpr int StationPolka = 29;       ///< Central Europe: polka, accordion, oom-pah
constexpr int StationAfrobeat = 30;    ///< West Africa: Afrobeat, horns, organ, a long groove
///@}

/**
 * @brief A station's name.
 * @param[in] station  0..stationCount()-1
 * @return its name
 */
const char *stationName( int station );

/**
 * @brief A track's title, made from its seed.
 * @param[in] seed  the track's seed
 * @return two words, e.g. "CHROME HORIZON"
 */
std::string trackTitle( uint64_t seed );

/** @brief A melodic voice: a synth, a plucked string, a bell, a reed, a flute, a bow (Music.cpp). */
struct Tone
{
    int                m_inst = 0;          ///< the instrument (InstE)
    float              m_f = 440.0f;        ///< current frequency
    float              m_target = 440.0f;   ///< where a slide goes
    float              m_ph[4] = {};        ///< oscillator phases
    float              m_t = 9.0f;          ///< seconds since the note began
    float              m_env = 0.0f;        ///< amplitude envelope
    float              m_vel = 1.0f;        ///< velocity
    bool               m_gate = false;      ///< key held
    std::vector<float> m_string;            ///< Karplus-Strong delay line
    size_t             m_write = 0;         ///< its write index
    float              m_last = 0.0f;       ///< loop filter state
    dsp::Svf           m_f1;                ///< the body's first filter
    dsp::Svf           m_f2;                ///< its second
    dsp::Noise         m_noise;             ///< breath, bow, pluck excitation
};

/** @brief The synthesiser of the soundtrack. */
class MusicSynth
{
public:
    /** @brief Allocates the delay lines, strings and reverb. */
    MusicSynth();
    /** @brief Frees the band. */
    ~MusicSynth();

    /**
     * @brief Crossfades to a new track: the current one fades out, then the new one starts.
     * @param[in] seed     the track's seed
     * @param[in] station  its station (style)
     */
    void request( uint64_t seed, int station );

    /** @brief Fades out and stops. */
    void stop()
    {
        m_pending = false;
        m_on = false;
    }

    /**
     * @brief Sets the game's mood: tension adds a driving layer, drive opens the pads.
     * @param[in] tension  0..1 (little time left, the last kilometre of a race)
     * @param[in] drive    0..1 (speed)
     */
    void setMood( float tension, float drive )
    {
        m_tensionTarget = tension;
        m_drive = drive;
    }

    /**
     * @brief Whether a track is audible.
     * @return true while playing or fading
     */
    bool audible() const { return m_gain > 0.05f; }

    bool m_beatNow = false;   ///< set for the one sample on which a beat began

    /**
     * @brief The band of the regional stations, for the tests.
     * @return it
     */
    RegionBand &regionBand() { return *m_band; }

    /**
     * @brief Renders one stereo sample.
     * @param[out] l  left
     * @param[out] r  right
     */
    void tick( float &l, float &r );

private:
    /** @brief A part of the arrangement. */
    struct Section
    {
        int      m_bars = 4;        ///< length
        uint16_t m_layers = 0;      ///< which parts play (LayerE bits)
        int      m_melody = 0;      ///< melody A or B
        bool     m_riser = false;   ///< a noise sweep towards the next section
    };

    /**
     * @brief Composes a track at once.
     * @param[in] seed     its seed
     * @param[in] station  its station
     */
    void start( uint64_t seed, int station );

    /**
     * @brief Writes one four-bar melody.
     * @param[in,out] rng     the composition's random numbers
     * @param[out]    out     64 sixteenths: scale degree, -1 rest, -2 hold
     * @param[in]     rhythm  rhythm template
     * @param[in]     low     lowest degree
     * @param[in]     high    highest degree
     */
    void compose( Rng &rng, int8_t *out, int rhythm, int low, int high );

    /** @brief Triggers what happens on the current sixteenth. */
    void onStep();

    /**
     * @brief Renders one sample of a regional station's band, with the echo and the reverb of this synth.
     * @param[out] l  left
     * @param[out] r  right
     */
    void tickBand( float &l, float &r );

    /**
     * @brief Triggers the bass on a step.
     * @param[in] s16   the step in the bar
     * @param[in] root  the chord's root (semitones)
     * @param[in] fifth the chord's fifth above the root (semitones)
     */
    void bassStep( int s16, int root, int fifth );

    /**
     * @brief The semitones of a scale degree above the key.
     * @param[in] degree  any degree (negative: below)
     * @return semitones
     */
    int semitones( int degree ) const;

    /**
     * @brief Starts a note on a melodic voice.
     * @param[out] v      the voice
     * @param[in]  inst   the instrument
     * @param[in]  f      frequency
     * @param[in]  vel    velocity
     * @param[in]  slide  glide from the previous note instead of starting fresh
     */
    void noteOn( Tone &v, int inst, float f, float vel, bool slide = false );

    /**
     * @brief Renders a melodic voice.
     * @param[in,out] v  the voice
     * @return its sample
     */
    float render( Tone &v );

    /**
     * @brief Renders the bass.
     * @return its sample
     */
    float renderBass();

    /**
     * @brief Renders the chords (pad, stabs, skank, strums, bells).
     * @return its sample
     */
    float renderChords();

    /**
     * @brief Renders the motor line and what speed adds to it.
     * @return its sample
     */
    float renderMotor();

    /**
     * @brief Renders the synth pad and the stabs of the dance stations.
     * @return their sample
     */
    float renderSynths();

    /**
     * @brief How far the current section has risen.
     * @return 0..1
     */
    float riseAmount() const;

    /**
     * @brief Renders the drum kit.
     * @param[out] reverbSend  the snare's share for the reverb
     * @return the drums' sample
     */
    float renderDrums( float &reverbSend );

    /**
     * @brief Renders the hand percussion.
     * @return its sample
     */
    float renderPerc();

    /**
     * @brief Renders the drone.
     * @return its sample
     */
    float renderDrone();

    /**
     * @brief The small Schroeder reverb.
     * @param[in]  in  mono input
     * @param[out] l   left output
     * @param[out] r   right output
     */
    void reverb( float in, float &l, float &r );

    // Arrangement and style.
    bool                    m_on = false;           ///< playing (or fading in)
    bool                    m_pending = false;      ///< a new track waits for the fade-out
    uint64_t                m_pendingSeed = 0;      ///< its seed
    int                     m_pendingStation = 0;   ///< its station
    float                   m_gain = 0.0f;          ///< fade
    int                     m_station = 0;          ///< current style
    float                   m_bpm = 120.0f;         ///< tempo
    float                   m_swing = 0.0f;         ///< swing of the odd sixteenths (0..0.3)
    int                     m_key = 0;              ///< transposition
    int                     m_scale = 0;            ///< ScaleE
    int                     m_prog[8] = {};         ///< chord progression in scale degrees
    int                     m_progLen = 4;          ///< chords in the progression
    int                     m_barsPerChord = 1;     ///< bars each chord lasts
    bool                    m_sevenths = false;     ///< chords with their seventh
    int                     m_leadInst = 0;         ///< the track's lead instrument
    int                     m_counterInst = 0;      ///< the counter line's instrument
    int                     m_drumKit = 0;          ///< DrumsE
    int                     m_drumVariant = 0;      ///< which of the kit's patterns
    int                     m_percVariant = 0;      ///< which of the percussion's patterns
    int                     m_variant = 0;          ///< bass and arpeggio variant
    int8_t                  m_melody[2][64] = {};   ///< two four-bar melodies in sixteenths
    int8_t                  m_counter[64] = {};     ///< the counter line
    int                     m_acid[16] = {};        ///< acid line: semitone or -1
    bool                    m_accent[16] = {};      ///< acid accents
    bool                    m_slide[16] = {};       ///< acid slides
    std::array<Section, 10> m_sections{};           ///< the arrangement
    int                     m_sectionCount = 0;     ///< sections used
    int                     m_totalBars = 32;       ///< the arrangement's length
    double                  m_clock = 0.0;          ///< samples into the current step
    int                     m_step = 0;             ///< sixteenth counter
    uint16_t                m_layers = 0;           ///< what plays in the current bar
    int                     m_root = 0;             ///< current chord root (semitones)
    int                     m_chordTones[4] = {};   ///< current chord (semitones above the key)
    int                     m_sectionBar = 0;       ///< bar within the current section
    int                     m_sectionLen = 4;       ///< current section's bars
    int                     m_melodyIndex = 0;      ///< current section's melody
    bool                    m_riser = false;        ///< the current section rises

    // Drum kit.
    float m_kickT = 9;         ///< seconds since the kick
    float m_kickPh = 0;        ///< its phase
    float m_kickVel = 1;       ///< its velocity
    float m_snareT = 9;        ///< seconds since the snare
    float m_snareVel = 1;      ///< its velocity
    float m_hatT = 9;          ///< seconds since the hi-hat
    float m_hatVel = 1;        ///< its velocity
    bool  m_hatOpen = false;   ///< it was hit open
    float m_crashT = 9;        ///< crash cymbal
    float m_riserT = 9;        ///< noise sweep
    float m_tomT = 9;          ///< seconds since a fill's tom
    float m_tomF = 120;        ///< its pitch (Hz)
    float m_tomPh = 0;         ///< its phase

    // Hand percussion: low drum, high drum, shaker, bell, click.
    float m_pT[5] = { 9, 9, 9, 9, 9 };   ///< time since each lane's hit
    float m_pVel[5] = {};                ///< their velocity
    float m_pPh[5] = {};                 ///< their phase
    float m_pAlt[5] = {};                ///< alternating pitch (agogo, tabla)

    // Bass.
    float m_bassT = 9;            ///< seconds since the bass note began
    float m_bassF = 55;           ///< its pitch, gliding (Hz)
    float m_bassTarget = 55;      ///< the pitch it glides to
    float m_bassPh[3] = {};       ///< its oscillators' phases
    float m_bassGate = 0;         ///< its gate 0..1
    bool  m_bassAccent = false;   ///< the note is accented

    // Melodic voices: lead, counter, arpeggio, four chord voices.
    Tone  m_lead;                               ///< the lead
    Tone  m_counterVoice;                       ///< the counter melody
    Tone  m_arp;                                ///< the arpeggio
    Tone  m_chordVoice[4];                      ///< the chord's four voices
    float m_padF[4] = { 220, 262, 330, 392 };   ///< the pad's four pitches (Hz)
    float m_padPh[8] = {};                      ///< its oscillators' phases (two a pitch)
    float m_padEnv = 0;                         ///< its envelope
    float m_gateEnv = 1;                        ///< the trance gate's envelope
    float m_stabT = 9;                          ///< chord stab or skank
    float m_strumDelay[4] = {};                 ///< strum offsets of the chord voices still to come (s)
    float m_chordF[4] = {};                     ///< their frequencies
    float m_chipChord[3] = {};                  ///< chip arpeggio chord (Hz)
    float m_chipPh = 0.0f;                      ///< the chip arpeggio's phase
    float m_chipT = 9.0f;                       ///< seconds since its note

    // The dance heart: synth lead and hook, pad, stabs.
    Tone     m_synthVoice;            ///< the synth lead
    int8_t   m_hook[32] = {};         ///< the hook: two bars of chord tones, -1 rest, -2 hold
    float    m_synPh[8] = {};         ///< the pad's oscillators
    float    m_synEnv = 0.0f;         ///< its envelope
    float    m_synGate = 1.0f;        ///< its gate
    float    m_stabPh[6] = {};        ///< the stabs' oscillators
    float    m_synStabT = 9.0f;       ///< seconds since a stab
    float    m_hush = 1.0f;           ///< the silence before a drop
    float    m_hushTarget = 1.0f;     ///< where it goes
    dsp::Svf m_synF;                  ///< the pad's low-pass
    dsp::Svf m_synLow;                ///< what the pad leaves to the bass
    dsp::Svf m_synCut;                ///< the stabs' low-pass
    dsp::Svf m_droneLow;              ///< what the drone leaves to the bass
    unsigned m_mute = 0;              ///< parts left out, for measuring stems (0 in the game)

    // The motor that keeps every station driving.
    float    m_drv = 0.0f;            ///< the game's speed, smoothed
    float    m_motT = 9.0f;           ///< seconds since the motor's note
    float    m_motF = 220.0f;         ///< its pitch
    float    m_motVel = 1.0f;         ///< its velocity
    float    m_motPh[3] = {};         ///< its oscillators (the third: the upper line)
    float    m_mot2T = 9.0f;          ///< seconds since the upper line's note
    float    m_mot2F = 440.0f;        ///< its pitch
    float    m_dHatT = 9.0f;          ///< seconds since a hat of speed
    float    m_arpLp = 0.0f;          ///< the arpeggio's low-pass that speed lifts
    int      m_drumless = 0;          ///< bars without the kit so far
    dsp::Svf m_motCut;                ///< the motor's low-pass

    // Drone.
    float m_droneT = 0.0f;     ///< seconds the drone has sounded
    float m_dronePh[4] = {};   ///< its oscillators' phases
    Tone  m_tanpura;           ///< the tanpura's string

    // Mood.
    float m_tension = 0.0f;         ///< smoothed tension
    float m_tensionTarget = 0.0f;   ///< the game's tension
    float m_drive = 0.0f;           ///< the game's speed
    float m_tHatT = 9.0f;           ///< tension hat
    float m_tBlipT = 9.0f;          ///< seconds since the tension's alarm blip
    float m_tBlipF = 880.0f;        ///< its pitch (Hz)
    float m_tBlipPh = 0.0f;         ///< its phase

    dsp::Svf   m_snareF;      ///< the snare's noise band
    dsp::Svf   m_hatF;        ///< the hi-hat's high-pass
    dsp::Svf   m_bassF1;      ///< the bass's low-pass
    dsp::Svf   m_padF1;       ///< the pad's low-pass
    dsp::Svf   m_kickClick;   ///< the kick's click
    dsp::Svf   m_crashF;      ///< the crash's band
    dsp::Svf   m_riserF;      ///< the riser's sweeping band
    dsp::Svf   m_droneF1;     ///< the drone's first formant
    dsp::Svf   m_droneF2;     ///< its second
    dsp::Svf   m_pF[5];       ///< percussion filters
    dsp::Noise m_n;           ///< noise
    dsp::Svf   m_tHatF;       ///< the tension hats' filter
    dsp::Noise m_tN;          ///< their own noise, so the groove stays as it was

    float                       m_dcIn[2] = {};    ///< the band's DC blocker: the last inputs
    float                       m_dcOut[2] = {};   ///< and outputs
    std::unique_ptr<RegionBand> m_band;    ///< plays the stations from ClassicStations on
    std::vector<float> m_delayL;           ///< the ping-pong echo, left
    std::vector<float> m_delayR;           ///< and right
    size_t             m_di = 0;           ///< echo write index
    std::vector<float> m_comb[8];          ///< reverb combs (4 per side)
    size_t             m_combI[8] = {};    ///< their indices
    float              m_combLp[8] = {};   ///< their damping states
    std::vector<float> m_ap[4];            ///< reverb all-passes (2 per side)
    size_t             m_apI[4] = {};      ///< their indices
};

}   // namespace sunstreak
