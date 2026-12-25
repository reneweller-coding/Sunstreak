/**
 * @file MusicRegions.cpp
 * @brief The regional stations: their instruments, drums, patterns and the band that plays them.
 *
 * A pattern is a string with one character a step; its length is a whole number of bars and it goes round. In a part
 * of the chords: D a down stroke, U an up stroke, d a soft one, x a block chord, c a short chop, 0..3 one tone of the
 * chord, 4..6 the lower three an octave up. In the bass: r root, F the fifth above, f the fifth below, o the octave,
 * t the third, n the next chord's root, l the semitone below it, - the note held. In the drums: 1..9 how hard,
 * o a stroke left ringing.
 *
 * @author Rene Weller
 */
#include "MusicRegions.h"

#include "Music.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <memory>

namespace sunstreak
{

namespace
{

using namespace dsp;

constexpr int   StringLength = 4096;   ///< samples in a plucked string's delay line
constexpr float Dt = 1.0f / SampleRate;   ///< seconds a sample

/** @brief The band's instruments. */
enum InstE : int
{
    NYLON,
    STEEL,
    CLEAN,
    BANJO,
    TUMBI,
    MANDOLIN,
    SAZ,
    SANTUR,
    ZHENG,
    ZITHER,
    BOUZOUKI,
    TRES,
    SLACK,
    PIANO,
    BALAFON,
    ACCORDION,
    MELODICA,
    FIDDLE,
    ERHU,
    TRUMPET,
    FLUGEL,
    SAX,
    KAVAL,
    ORGAN,
    SYNTH,
    HAWAII_STEEL,
    TUBA,
    UPRIGHT,
    SUB,
    SYNBASS,
    DRONE,
    INST_COUNT
};

/** @brief How an instrument makes its sound. */
enum class KindE
{
    PLUCKED,
    REEDS,
    BOWED,
    BRASS,
    SAXO,
    FLUTE,
    ORGAN,
    SYNTH,
    SLIDE,
    TUBA,
    UPRIGHT,
    SUB,
    SYNBASS,
    PIANO,
    MALLET,
    DRONE
};

/** @brief An instrument. */
struct InstSpec
{
    KindE m_kind;      ///< how it sounds
    float m_level;     ///< loudness
    float m_bright;    ///< a pluck's noise colour 0..1, else the filter (Hz)
    float m_decay;     ///< a string's loss a period, else the attack (ms)
    float m_extra;     ///< a string's octave partial, else detune or formant share
    float m_tremolo;   ///< seconds between tremolo strokes (0: none)
};

/** @brief The instruments, by InstE. */
const InstSpec Specs[INST_COUNT] = {
    { KindE::PLUCKED, 1.00f, 0.55f, 0.9962f, 0.00f, 0.0f },     // NYLON
    { KindE::PLUCKED, 0.80f, 0.80f, 0.9970f, 0.05f, 0.0f },     // STEEL
    { KindE::PLUCKED, 0.85f, 0.65f, 0.9975f, 0.18f, 0.0f },     // CLEAN
    { KindE::PLUCKED, 0.75f, 0.95f, 0.9925f, 0.10f, 0.0f },     // BANJO
    { KindE::PLUCKED, 0.90f, 1.00f, 0.9940f, 0.30f, 0.0f },     // TUMBI
    { KindE::PLUCKED, 0.75f, 0.85f, 0.9950f, 0.20f, 0.070f },   // MANDOLIN
    { KindE::PLUCKED, 0.75f, 0.90f, 0.9965f, 0.22f, 0.085f },   // SAZ
    { KindE::PLUCKED, 0.70f, 0.75f, 0.9983f, 0.28f, 0.095f },   // SANTUR
    { KindE::PLUCKED, 0.85f, 0.85f, 0.9986f, 0.08f, 0.0f },     // ZHENG
    { KindE::PLUCKED, 0.70f, 0.90f, 0.9984f, 0.15f, 0.0f },     // ZITHER
    { KindE::PLUCKED, 0.80f, 0.88f, 0.9970f, 0.20f, 0.090f },   // BOUZOUKI
    { KindE::PLUCKED, 0.80f, 0.80f, 0.9955f, 0.35f, 0.0f },     // TRES
    { KindE::PLUCKED, 0.95f, 0.45f, 0.9988f, 0.06f, 0.0f },     // SLACK
    { KindE::PIANO, 0.55f, 4000.0f, 2.0f, 0.0f, 0.0f },         // PIANO
    { KindE::MALLET, 0.70f, 4000.0f, 2.0f, 0.0f, 0.0f },        // BALAFON
    { KindE::REEDS, 0.55f, 2600.0f, 25.0f, 0.0060f, 0.0f },     // ACCORDION
    { KindE::REEDS, 0.55f, 1900.0f, 35.0f, 0.0015f, 0.0f },     // MELODICA
    { KindE::BOWED, 0.65f, 3200.0f, 45.0f, 0.45f, 0.0f },       // FIDDLE
    { KindE::BOWED, 0.70f, 1400.0f, 70.0f, 0.90f, 0.0f },       // ERHU
    { KindE::BRASS, 0.55f, 4200.0f, 25.0f, 0.003f, 0.0f },      // TRUMPET
    { KindE::BRASS, 0.70f, 1900.0f, 45.0f, 0.002f, 0.0f },      // FLUGEL
    { KindE::SAXO, 0.65f, 2100.0f, 35.0f, 0.35f, 0.0f },        // SAX
    { KindE::FLUTE, 0.75f, 2000.0f, 60.0f, 0.0f, 0.0f },        // KAVAL
    { KindE::ORGAN, 0.45f, 3000.0f, 15.0f, 0.0f, 0.0f },        // ORGAN
    { KindE::SYNTH, 0.50f, 3300.0f, 8.0f, 0.004f, 0.0f },       // SYNTH
    { KindE::SLIDE, 0.55f, 2500.0f, 30.0f, 0.0f, 0.0f },        // HAWAII_STEEL
    { KindE::TUBA, 0.90f, 500.0f, 20.0f, 0.0f, 0.0f },          // TUBA
    { KindE::UPRIGHT, 0.95f, 700.0f, 2.0f, 0.0f, 0.0f },        // UPRIGHT
    { KindE::SUB, 0.90f, 200.0f, 4.0f, 0.0f, 0.0f },            // SUB
    { KindE::SYNBASS, 0.75f, 900.0f, 2.0f, 0.0f, 0.0f },        // SYNBASS
    { KindE::DRONE, 0.55f, 900.0f, 400.0f, 0.004f, 0.0f },      // DRONE
};

/** @brief How a struck thing sounds. */
enum class HitE
{
    SKIN,     ///< a drum: a pitch and a slap
    CLAP,     ///< hands
    METAL,    ///< triangle, bell, cymbal
    SCRAPE,   ///< rubboard, gourd scraper
    SHAKE,    ///< shaker, brush
    WOOD      ///< claves, rim, block
};

/** @brief A percussion instrument. */
struct Drum
{
    HitE  m_kind = HitE::SKIN;   ///< what it is
    float m_f = 100.0f;          ///< pitch (Hz)
    float m_bend = 0.0f;         ///< a skin's pitch drop, a scraper's rasp rate (Hz)
    float m_decay = 10.0f;       ///< the pitch's decay
    float m_tone = 1.0f;         ///< the pitch's share
    float m_noiseF = 1000.0f;    ///< the noise band (Hz)
    float m_noise = 0.0f;        ///< the noise's share
    float m_noiseDecay = 40.0f;  ///< its decay
};

/** @brief One lane of percussion. */
struct Lane
{
    Drum        m_drum;                 ///< the instrument
    float       m_level = 0.0f;         ///< loudness (0: the lane is empty)
    float       m_pan = 0.0f;           ///< -1 left .. 1 right
    const char *m_pattern[2] = {};      ///< the two sets
};

/** @brief A part that plays the chords. */
struct Comp
{
    int         m_inst = -1;           ///< instrument (-1: no part)
    int         m_midi = 55;           ///< where the key's root lies
    float       m_level = 0.0f;        ///< loudness
    float       m_strum = 0.012f;      ///< seconds between two strings of a stroke
    float       m_pan = 0.0f;          ///< where it stands
    const char *m_pattern[2] = {};     ///< the two sets
};

/** @brief How the second melodic voice joins. */
enum class SecondE
{
    NONE,
    THIRDS,   ///< a third below the lead
    ANSWER    ///< takes every other bar: call and response
};

/** @brief The parts of an arrangement. */
enum PartE : int
{
    P_LEAD = 1,
    P_SECOND = 2,
    P_COMP = 4,
    P_COMP2 = 8,
    P_BASS = 16,
    P_PERC = 32,
    P_LIGHT = 64,   ///< only the first two lanes
    P_DRONE = 128
};

/** @brief A section: its bars, its parts and which tune. */
struct SectionSpec
{
    int m_bars;     ///< length
    int m_parts;    ///< what plays
    int m_melody;   ///< tune A or B
};

constexpr int Groove = P_COMP | P_COMP2 | P_BASS | P_PERC | P_DRONE;   ///< everything but the tunes

/** @brief The two orders of the parts; a section of no bars ends one. */
const SectionSpec Orders[2][8] = {
    { { 4, P_COMP | P_LIGHT | P_DRONE, 0 },
      { 4, Groove, 0 },
      { 8, Groove | P_LEAD, 0 },
      { 8, Groove | P_LEAD | P_SECOND, 1 },
      { 4, P_COMP2 | P_BASS | P_PERC | P_DRONE, 0 },
      { 8, Groove | P_LEAD | P_SECOND, 0 },
      { 8, Groove | P_LEAD, 1 },
      { 0, 0, 0 } },
    { { 4, P_LEAD | P_COMP | P_LIGHT | P_DRONE, 0 },
      { 8, Groove | P_LEAD, 0 },
      { 8, Groove | P_LEAD | P_SECOND, 1 },
      { 4, P_BASS | P_PERC | P_COMP2, 0 },
      { 8, Groove | P_LEAD | P_SECOND, 0 },
      { 8, Groove | P_LEAD, 1 },
      { 0, 0, 0 } },
};

}   // namespace

/** @brief A station of the band. */
struct BandStyle
{
    const char *m_name = "";             ///< on the radio
    float       m_bpmMin = 100.0f;       ///< slowest
    float       m_bpmMax = 110.0f;       ///< fastest
    int         m_stepsPerBeat = 4;      ///< steps in one beat of the tempo
    int         m_bar[2] = { 16, 16 };   ///< steps a bar, for each of the two sets
    float       m_swing = 0.0f;          ///< the off steps' delay
    const char *m_scales[3] = {};        ///< semitones above the key, quarter tones allowed
    const char *m_progs[3] = {};         ///< chords: root in semitones, m minor, 7 with seventh, 5 only the fifth
    int         m_barsPerChord = 1;      ///< bars a chord lasts
    int         m_lead = NYLON;          ///< the lead
    int         m_leadMidi = 64;         ///< where its tonic lies
    float       m_leadLevel = 0.12f;     ///< loudness
    float       m_grace = 0.0f;          ///< chance of sliding into a note
    float       m_slide = 1.0f;          ///< from how many semitones below
    int         m_second = -1;           ///< the second voice
    SecondE     m_secondMode = SecondE::NONE;   ///< and how it joins
    float       m_secondLevel = 0.07f;          ///< its loudness
    const char *m_rhythm[2][3] = {};            ///< the tunes' rhythms: x a note, - held, . rest
    Comp        m_comp[2];                      ///< the chord parts
    int         m_bass = UPRIGHT;               ///< the bass
    float       m_bassLevel = 0.3f;             ///< loudness
    const char *m_bassPattern[2] = {};          ///< its two sets
    Lane        m_lanes[6];                     ///< the percussion
    float       m_droneLevel = 0.0f;            ///< the drone's loudness (0: none)
    float       m_reverb = 0.25f;               ///< reverb send
    float       m_echo = 0.1f;                  ///< echo send
    int         m_echoSteps = 3;                ///< steps between echoes
    float       m_trim = 1.0f;                  ///< overall level
};

namespace
{

// The percussion: kind, pitch, bend, decay, tone, noise band, noise, noise decay.
const Drum Cajon{ HitE::SKIN, 90, 0.6f, 14, 1.0f, 1800, 0.4f, 45 };         ///< a box drum's low stroke
const Drum CajonSlap{ HitE::SKIN, 250, 0.2f, 30, 0.4f, 2600, 1.6f, 30 };    ///< and its slap
const Drum Palmas{ HitE::CLAP, 0, 0, 0, 0, 1700, 2.2f, 55 };                ///< hands
const Drum PalmasSoft{ HitE::CLAP, 0, 0, 0, 0, 900, 1.6f, 70 };             ///< cupped hands
const Drum Dhol{ HitE::SKIN, 75, 0.9f, 9, 1.0f, 500, 0.6f, 50 };            ///< the dhol's bass head
const Drum DholStick{ HitE::SKIN, 340, 0.15f, 26, 0.5f, 3200, 1.3f, 55 };   ///< its thin stick
const Drum Kick{ HitE::SKIN, 52, 2.2f, 9, 1.0f, 3000, 0.1f, 200 };          ///< a kick drum
const Drum Snare{ HitE::SKIN, 190, 0.2f, 24, 0.5f, 1900, 1.4f, 18 };        ///< a snare
const Drum Rim{ HitE::WOOD, 820, 0, 70, 0.6f, 1800, 1.2f, 90 };             ///< a rim shot
const Drum Clave{ HitE::WOOD, 2350, 0, 55, 0.9f, 3000, 0.1f, 200 };         ///< claves
const Drum Block{ HitE::WOOD, 900, 0, 45, 0.9f, 2000, 0.2f, 150 };          ///< a wood block
const Drum Hat{ HitE::SHAKE, 0, 0, 0, 0, 8000, 0.8f, 70 };                  ///< a closed hi-hat
const Drum Shaker{ HitE::SHAKE, 0, 0, 0, 0, 5200, 0.9f, 35 };               ///< a shaker
const Drum Brush{ HitE::SHAKE, 0, 0, 0, 0, 2600, 0.9f, 18 };                ///< a brush
const Drum Rubboard{ HitE::SCRAPE, 0, 120, 0, 0, 4200, 2.2f, 26 };          ///< a washboard worn on the chest
const Drum Scraper{ HitE::SCRAPE, 0, 75, 0, 0, 3000, 2.2f, 17 };            ///< a metal or gourd scraper
const Drum Triangle{ HitE::METAL, 1760, 0, 24, 0.5f, 0, 0, 0 };             ///< a triangle
const Drum Cowbell{ HitE::METAL, 560, 0, 18, 0.6f, 0, 0, 0 };               ///< a cowbell
const Drum Jingles{ HitE::SHAKE, 0, 0, 0, 0, 7000, 1.0f, 22 };              ///< a tambourine's jingles
const Drum FrameDrum{ HitE::SKIN, 110, 0.5f, 16, 1.0f, 1200, 0.6f, 40 };    ///< a frame drum
const Drum CongaLow{ HitE::SKIN, 190, 0.25f, 16, 1.0f, 1500, 0.3f, 80 };    ///< the low conga
const Drum CongaHigh{ HitE::SKIN, 330, 0.15f, 28, 0.8f, 2400, 0.8f, 80 };   ///< the slapped one
const Drum Davul{ HitE::SKIN, 68, 0.7f, 7, 1.0f, 400, 0.7f, 30 };           ///< the big two-headed drum
const Drum Switch{ HitE::WOOD, 500, 0, 90, 0.2f, 3600, 1.8f, 60 };          ///< its thin switch
const Drum TombakLow{ HitE::SKIN, 115, 0.3f, 13, 1.0f, 700, 0.4f, 60 };     ///< tombak, the middle
const Drum TombakRim{ HitE::SKIN, 520, 0.1f, 45, 0.6f, 3000, 1.0f, 70 };    ///< tombak, the rim
const Drum Sabar{ HitE::SKIN, 260, 0.35f, 22, 0.8f, 2200, 1.5f, 45 };       ///< sabar, hand and stick
const Drum SabarLow{ HitE::SKIN, 100, 0.5f, 12, 1.0f, 900, 0.4f, 50 };      ///< the bass sabar
const Drum Talking{ HitE::SKIN, 170, -0.45f, 11, 1.0f, 1800, 0.3f, 80 };    ///< a talking drum, rising
const Drum Gourd{ HitE::SKIN, 130, 0.2f, 14, 1.0f, 500, 0.5f, 50 };         ///< a gourd struck
const Drum Zabumba{ HitE::SKIN, 80, 0.5f, 9, 1.0f, 800, 0.3f, 60 };         ///< the zabumba
const Drum ZabumbaStick{ HitE::SKIN, 300, 0.1f, 40, 0.4f, 3500, 1.4f, 70 };   ///< the switch under it

/**
 * @brief A lane.
 * @param[in] d      the instrument
 * @param[in] level  loudness
 * @param[in] pan    where
 * @param[in] a      the first pattern
 * @param[in] b      the second
 * @return it
 */
Lane lane( const Drum &d, float level, float pan, const char *a, const char *b )
{
    Lane l;
    l.m_drum = d;
    l.m_level = level;
    l.m_pan = pan;
    l.m_pattern[0] = a;
    l.m_pattern[1] = b;
    return l;
}

/**
 * @brief A chord part.
 * @param[in] inst   instrument
 * @param[in] midi   register
 * @param[in] level  loudness
 * @param[in] pan    where
 * @param[in] a      the first pattern
 * @param[in] b      the second
 * @return it
 */
Comp comp( int inst, int midi, float level, float pan, const char *a, const char *b )
{
    Comp c;
    c.m_inst = inst;
    c.m_midi = midi;
    c.m_level = level;
    c.m_pan = pan;
    c.m_pattern[0] = a;
    c.m_pattern[1] = b;
    return c;
}

/**
 * @brief Gives a station its tempo and metre.
 * @param[out] s     the station
 * @param[in]  name  on the radio
 * @param[in]  lo    slowest tempo
 * @param[in]  hi    fastest
 * @param[in]  spb   steps a beat
 * @param[in]  bar   steps a bar
 */
void metre( BandStyle &s, const char *name, float lo, float hi, int spb, int bar )
{
    s.m_name = name;
    s.m_bpmMin = lo;
    s.m_bpmMax = hi;
    s.m_stepsPerBeat = spb;
    s.m_bar[0] = s.m_bar[1] = bar;
}

/**
 * @brief Gives a station its tunes' rhythms (the same for both sets).
 * @param[out] s  the station
 * @param[in]  a  first
 * @param[in]  b  second
 * @param[in]  c  the cadence's
 */
void rhythms( BandStyle &s, const char *a, const char *b, const char *c )
{
    for ( int v = 0; v < 2; ++v )
    {
        s.m_rhythm[v][0] = a;
        s.m_rhythm[v][1] = b;
        s.m_rhythm[v][2] = c;
    }
}

/**
 * @brief Gives a station its lead.
 * @param[out] s      the station
 * @param[in]  inst   instrument
 * @param[in]  midi   register
 * @param[in]  level  loudness
 * @param[in]  grace  chance of a slide into the note
 * @param[in]  from   semitones it slides from
 */
void lead( BandStyle &s, int inst, int midi, float level, float grace = 0.0f, float from = 1.0f )
{
    s.m_lead = inst;
    s.m_leadMidi = midi;
    s.m_leadLevel = level;
    s.m_grace = grace;
    s.m_slide = from;
}

/**
 * @brief Builds the stations.
 * @return all of them, in the order of their numbers
 */
std::array<BandStyle, RegionStationCount> buildBand()
{
    std::array<BandStyle, RegionStationCount> all;
    int                                       n = 0;
    {   // Flamenco por bulerias: twelve counts (two steps each), accents on 12, 3, 6, 8 and 10; Phrygian with the
        // Andalusian cadence; two pairs of palmas, cajon, rasgueado.
        BandStyle &s = all[static_cast<size_t>( n++ )];
        metre( s, "PATIO DOCE", 196, 224, 2, 24 );
        s.m_scales[0] = "0 1 4 5 7 8 10";
        s.m_scales[1] = "0 1 3 5 7 8 10";
        s.m_progs[0] = "5m 3 1 0";
        s.m_progs[1] = "0 1 0 0";
        s.m_progs[2] = "0 1 3 1";
        lead( s, NYLON, 64, 0.17f, 0.25f, 1.0f );
        rhythms( s, "x.xxx-x.....x.x.x-x.x---", "....x.xxx.x.x-....xxx.x.", "x.x.x.x-x.x.x.x.x-------" );
        s.m_comp[0] = comp( NYLON, 52, 0.11f, -0.35f, "D.....D.UDx.D...D.U.D...", "D...U.D.U.x.D.U.D.UUD..." );
        s.m_bass = UPRIGHT;
        s.m_bassLevel = 0.22f;
        s.m_bassPattern[0] = "r.....r.....F...r...r...";
        s.m_bassPattern[1] = "r...........r.......F...";
        s.m_lanes[0] = lane( Cajon, 0.34f, 0.0f, "9.....9.........7.......", "9...........9...7...7..." );
        s.m_lanes[1] = lane( Palmas, 0.30f, -0.5f, "8.4.4.9.4.4.9.4.8.4.9.4.", "8.3.3.9.3.3.9.3.9.3.9.3." );
        s.m_lanes[2] = lane( PalmasSoft, 0.22f, 0.55f, ".5.5.5.5.5.5.5.5.5.5.5.5", ".5.55..5.55..5.5.5.5.5.5" );
        s.m_lanes[3] = lane( CajonSlap, 0.18f, 0.15f, "......6.....6...6...6...", "..3...6...3.6...6.3.6.33" );
        s.m_trim = 3.47f;
        s.m_reverb = 0.3f;
        s.m_echo = 0.08f;
    }
    {   // Bhangra: the dhol's shuffled chaal, the one-string tumbi's riff, synth bass.
        BandStyle &s = all[static_cast<size_t>( n++ )];
        metre( s, "DHOL DHAMAKA", 92, 106, 4, 16 );
        s.m_swing = 0.2f;
        s.m_scales[0] = "0 2 4 5 7 9 10";
        s.m_scales[1] = "0 1 4 5 7 8 11";
        s.m_progs[0] = "0 0 10 0";
        s.m_progs[1] = "0 0 5 0";
        lead( s, TUMBI, 72, 0.10f, 0.15f, 2.0f );
        rhythms( s, "x.xx.xx.x.xx.x..", "x..x..x.x.x.x...", "x.xx.x.xx-------" );
        s.m_second = ACCORDION;
        s.m_secondMode = SecondE::ANSWER;
        s.m_secondLevel = 0.11f;
        s.m_comp[0] = comp( ACCORDION, 57, 0.035f, 0.35f, "......x.......x.", "..x...x...x...x." );
        s.m_bass = SYNBASS;
        s.m_bassLevel = 0.24f;
        s.m_bassPattern[0] = "r.....r.r.....F.";
        s.m_bassPattern[1] = "r..r..r...o...F.";
        s.m_lanes[0] = lane( Dhol, 0.48f, 0.0f, "9......6..9.....", "9.....6...9..6.." );
        s.m_lanes[1] = lane( DholStick, 0.20f, 0.3f, "7..57.5.7..57.5.", "7.557.557.557.55" );
        s.m_lanes[2] = lane( Palmas, 0.20f, -0.3f, "....7.......7...", "....7.......7.7." );
        s.m_lanes[3] = lane( Shaker, 0.10f, 0.6f, "4.6.4.6.4.6.4.6.", "4464446444644464" );
        s.m_trim = 2.11f;
        s.m_reverb = 0.2f;
        s.m_echo = 0.15f;
    }
    {   // Zydeco and cajun: the accordion leads and pumps, the rubboard on the chest, a walking bass, a shuffle.
        BandStyle &s = all[static_cast<size_t>( n++ )];
        metre( s, "BAYOU SQUEEZEBOX", 122, 140, 4, 16 );
        s.m_swing = 0.12f;
        s.m_scales[0] = "0 2 4 5 7 9 10";
        s.m_scales[1] = "0 3 4 5 7 9 10";
        s.m_progs[0] = "0 0 0 0 5 5 0 0";
        s.m_progs[1] = "0 5 0 7";
        lead( s, ACCORDION, 67, 0.13f, 0.2f, 1.0f );
        rhythms( s, "x.xx..x.x.xx..x.", "..x.x.x-..x.x.x.", "x.x.x.x.x-------" );
        s.m_second = FIDDLE;
        s.m_secondMode = SecondE::ANSWER;
        s.m_secondLevel = 0.10f;
        s.m_comp[0] = comp( ACCORDION, 55, 0.040f, -0.3f, "..x...x...x...x.", "..x..xx...x..xx." );
        s.m_comp[1] = comp( CLEAN, 55, 0.055f, 0.4f, "....c.......c...", "..c.c.c...c.c.c." );
        s.m_bass = UPRIGHT;
        s.m_bassLevel = 0.30f;
        s.m_bassPattern[0] = "r...t...F...t...";
        s.m_bassPattern[1] = "r...F...o...F.l.";
        s.m_lanes[0] = lane( Kick, 0.34f, 0.0f, "9...8...9...8...", "9...7...9..68..." );
        s.m_lanes[1] = lane( Snare, 0.18f, 0.0f, "....8.......8...", "....8.......8.5." );
        s.m_lanes[2] = lane( Rubboard, 0.26f, -0.45f, "4494439444944494", "4.944.944.944.94" );
        s.m_trim = 1.79f;
        s.m_reverb = 0.18f;
        s.m_echo = 0.06f;
    }
    {   // Bluegrass: banjo rolls in sixteenths, the mandolin's chop off the beat, upright bass in two, fiddle and no
        // drums.
        BandStyle &s = all[static_cast<size_t>( n++ )];
        metre( s, "RIDGE PICKERS", 128, 150, 4, 16 );
        s.m_scales[0] = "0 2 4 7 9";
        s.m_scales[1] = "0 2 4 5 7 9 10";
        s.m_progs[0] = "0 0 5 0 0 0 7 0";
        s.m_progs[1] = "0 5 0 7";
        s.m_progs[2] = "0 0 10 0";
        lead( s, FIDDLE, 69, 0.11f, 0.35f, 2.0f );
        rhythms( s, "x.x.xxx.x.x.xxx.", "x---x.x.xxxxx.x.", "x.x.xxx.x-------" );
        s.m_second = MANDOLIN;
        s.m_secondMode = SecondE::ANSWER;
        s.m_secondLevel = 0.13f;
        s.m_comp[0] = comp( BANJO, 60, 0.13f, -0.35f, "0241624102416241", "2640264026406241" );
        s.m_comp[1] = comp( MANDOLIN, 62, 0.050f, 0.45f, "....c.......c...", "..c...c...c...c." );
        s.m_bass = UPRIGHT;
        s.m_bassLevel = 0.34f;
        s.m_bassPattern[0] = "r.......f.......";
        s.m_bassPattern[1] = "r.......f...F.l.";
        s.m_lanes[0] = lane( Brush, 0.12f, 0.1f, "....6.......6...", "..4.6...4...6..." );
        s.m_trim = 3.51f;
        s.m_reverb = 0.16f;
        s.m_echo = 0.05f;
    }
    {   // The Alps: a slow waltz of the Laendler kind, tuba and brass for oom-pah-pah, two flugelhorns in thirds,
        // the zither's broken chords.
        BandStyle &s = all[static_cast<size_t>( n++ )];
        metre( s, "ALM AND BRASS", 148, 168, 4, 12 );
        s.m_scales[0] = "0 2 4 5 7 9 11";
        s.m_progs[0] = "0 0 7 7 7 7 0 0";
        s.m_progs[1] = "0 5 7 0";
        lead( s, FLUGEL, 67, 0.11f );
        rhythms( s, "x--.x.x.x---", "x.x.x---x.x.", "x---x.--x---" );
        s.m_second = FLUGEL;
        s.m_secondMode = SecondE::THIRDS;
        s.m_secondLevel = 0.075f;
        s.m_comp[0] = comp( FLUGEL, 55, 0.035f, 0.3f, "....c...c...", "....c...c.c." );
        s.m_comp[1] = comp( ZITHER, 67, 0.085f, -0.45f, "0.1.2.4.2.1.", "0.2.4.5.6.4." );
        s.m_bass = TUBA;
        s.m_bassLevel = 0.30f;
        s.m_bassPattern[0] = "r--.........f--.........";
        s.m_bassPattern[1] = "r--.........F--.........";
        s.m_lanes[0] = lane( Kick, 0.22f, 0.0f, "9...........", "9..........." );
        s.m_lanes[1] = lane( Snare, 0.11f, 0.15f, "....5...5...", "....5...5.34" );
        s.m_trim = 3.31f;
        s.m_reverb = 0.3f;
        s.m_echo = 0.04f;
    }
    {   // Tarantella: six eighths to two beats, mandolins with tremolo in thirds, tambourine and castanets.
        BandStyle &s = all[static_cast<size_t>( n++ )];
        metre( s, "TARANTELLA SOLE", 132, 152, 6, 12 );
        s.m_scales[0] = "0 2 3 5 7 8 11";
        s.m_scales[1] = "0 2 4 5 7 9 11";
        s.m_progs[0] = "0m 0m 7 7 7 7 0m 0m";
        s.m_progs[1] = "0m 5m 7 0m";
        lead( s, MANDOLIN, 69, 0.13f );
        rhythms( s, "x.x.x.x.x.x.", "x---x.x---x.", "x.x.x.x-----" );
        s.m_second = MANDOLIN;
        s.m_secondMode = SecondE::THIRDS;
        s.m_secondLevel = 0.075f;
        s.m_comp[0] = comp( NYLON, 55, 0.090f, -0.35f, "..x.x...x.x.", "..D.U...D.U." );
        s.m_comp[1] = comp( ACCORDION, 57, 0.028f, 0.4f, "x.......c...", "x...c.x...c." );
        s.m_bass = UPRIGHT;
        s.m_bassLevel = 0.30f;
        s.m_bassPattern[0] = "r.....f.....";
        s.m_bassPattern[1] = "r.....f...F.";
        s.m_lanes[0] = lane( FrameDrum, 0.28f, 0.0f, "9.....8.....", "9...4.8...4." );
        s.m_lanes[1] = lane( Jingles, 0.17f, 0.3f, "9.5.6.8.5.6.", "946486946486" );
        s.m_lanes[2] = lane( Clave, 0.09f, -0.5f, "....5.....5.", "..5.5...5.55" );
        s.m_trim = 2.44f;
        s.m_reverb = 0.28f;
        s.m_echo = 0.08f;
    }
    {   // Cuban son and salsa: the son clave over two bars, the bass ahead of the beat (tumbao), piano montuno, tres,
        // conga and bell, two trumpets.
        BandStyle &s = all[static_cast<size_t>( n++ )];
        metre( s, "SON Y CLAVE", 172, 192, 4, 16 );
        s.m_scales[0] = "0 2 3 5 7 9 10";
        s.m_scales[1] = "0 2 4 5 7 9 11";
        s.m_progs[0] = "0m 5 7 5";
        s.m_progs[1] = "0m 7 7 0m";
        s.m_progs[2] = "0 5 7 5";
        lead( s, TRUMPET, 67, 0.085f, 0.15f, 1.0f );
        rhythms( s, "x..x..x...x.x...", "..x.x..x..x-....", "x.x.x..x..x-----" );
        s.m_second = TRUMPET;
        s.m_secondMode = SecondE::THIRDS;
        s.m_secondLevel = 0.055f;
        s.m_comp[0] = comp( PIANO, 64, 0.075f, -0.3f, "0.4.12.4.12.4.12.12.4.1.2.4.1.2.", "x.0.4.1.0.2.4.0..2.4.1.0.2.4.1.." );
        s.m_comp[1] = comp( TRES, 67, 0.065f, 0.4f, "2..1..0...2.1...", "0.2..1.2..0.2..." );
        s.m_bass = UPRIGHT;
        s.m_bassLevel = 0.34f;
        s.m_bassPattern[0] = "......F-----n---";
        s.m_bassPattern[1] = "r.....F-----n---";
        s.m_lanes[0] = lane( CongaLow, 0.24f, -0.15f, "..............88", "......3.......88" );
        s.m_lanes[1] = lane( CongaHigh, 0.16f, -0.25f, "3.3.833.3.3.83..", "3.3.83..3.3.83.." );
        s.m_lanes[2] = lane( Clave, 0.13f, 0.5f, "9.....9.....9.......9...9.......", "9.....9.......9.....9...9......." );
        s.m_lanes[3] = lane( Cowbell, 0.09f, 0.3f, "9...5.5.9...5.5.", "9.5.6.559.5.6.55" );
        s.m_lanes[4] = lane( Shaker, 0.09f, 0.6f, "7.557.557.557.55", "7555755575557555" );
        s.m_trim = 2.66f;
        s.m_reverb = 0.2f;
        s.m_echo = 0.05f;
    }
    {   // Reggae and dub: one drop (kick and rim on three), guitar skank off the beat, the organ's bubble, a deep
        // melodious bass, a melodica with long echoes.
        BandStyle &s = all[static_cast<size_t>( n++ )];
        metre( s, "DUB HARBOUR", 70, 80, 4, 16 );
        s.m_swing = 0.16f;
        s.m_scales[0] = "0 2 3 5 7 9 10";
        s.m_scales[1] = "0 2 4 5 7 9 11";
        s.m_progs[0] = "0m 0m 5m 5m";
        s.m_progs[1] = "0 5 0 7";
        s.m_progs[2] = "0m 10 8 10";
        lead( s, MELODICA, 67, 0.12f );
        rhythms( s, "....x.x-..x.....", "..x-x-..........", "x-..x-..x-------" );
        s.m_comp[0] = comp( CLEAN, 60, 0.080f, -0.3f, "....c.......c...", "....c.......c.c." );
        s.m_comp[1] = comp( ORGAN, 55, 0.028f, 0.35f, "..c...c...c...c.", ".cc..cc..cc..cc." );
        s.m_comp[0].m_strum = 0.006f;
        s.m_bass = SUB;
        s.m_bassLevel = 0.40f;
        s.m_bassPattern[0] = "r--.r.t-..F-....r--...t.r.F-o-..";
        s.m_bassPattern[1] = "r.r...F-t-r-....r.r...o-F-t.....";
        s.m_lanes[0] = lane( Kick, 0.42f, 0.0f, "........9.......", "........9......." );
        s.m_lanes[1] = lane( Hat, 0.11f, 0.35f, "5.7.5.7.5.7.5.7.", "5.735.7.5.735.77" );
        s.m_lanes[2] = lane( Rim, 0.20f, 0.1f, "........8.......", "........8.....4." );
        s.m_lanes[3] = lane( CongaHigh, 0.08f, -0.5f, "..........4...4.", "......3.......4." );
        s.m_trim = 1.44f;
        s.m_reverb = 0.3f;
        s.m_echo = 0.55f;
        s.m_echoSteps = 3;
    }
    {   // Cumbia: the gourd scraper's long-short-short, the drum on the off beats, accordion, bass in two.
        BandStyle &s = all[static_cast<size_t>( n++ )];
        metre( s, "CUMBIA COSTERA", 92, 104, 4, 16 );
        s.m_scales[0] = "0 2 3 5 7 8 11";
        s.m_scales[1] = "0 2 3 5 7 8 10";
        s.m_progs[0] = "0m 7 7 0m";
        s.m_progs[1] = "0m 5m 7 0m";
        lead( s, ACCORDION, 69, 0.12f, 0.1f, 1.0f );
        rhythms( s, "x..xx.x.x..xx...", "x.x.x-..x.x.x-..", "x..xx.x.x-------" );
        s.m_second = KAVAL;
        s.m_secondMode = SecondE::ANSWER;
        s.m_secondLevel = 0.09f;
        s.m_comp[0] = comp( ACCORDION, 57, 0.035f, 0.3f, "....c.......c...", "..c...c...c...c." );
        s.m_comp[1] = comp( STEEL, 62, 0.060f, -0.4f, "..0...1...2...1.", "..2.1.....2.1..." );
        s.m_bass = UPRIGHT;
        s.m_bassLevel = 0.34f;
        s.m_bassPattern[0] = "r.......f.......";
        s.m_bassPattern[1] = "r.......f...F...";
        s.m_lanes[0] = lane( Gourd, 0.28f, 0.0f, "9.......7.....6.", "9.....6.7......." );
        s.m_lanes[1] = lane( CongaHigh, 0.20f, -0.3f, "..6...89..6...89", "..6...8...6...88" );
        s.m_lanes[2] = lane( Scraper, 0.22f, 0.45f, "9...559.9...559.", "9.559.559.559.55" );
        s.m_lanes[3] = lane( CongaLow, 0.16f, 0.2f, "....7.......7...", "....7.......7.7." );
        s.m_trim = 2.93f;
        s.m_reverb = 0.22f;
        s.m_echo = 0.07f;
    }
    {   // Forro (baiao): the zabumba's syncope, the triangle without a break, accordion in the north-east's mode.
        BandStyle &s = all[static_cast<size_t>( n++ )];
        metre( s, "FORRO DO SERTAO", 104, 120, 4, 16 );
        s.m_scales[0] = "0 2 4 6 7 9 10";
        s.m_scales[1] = "0 2 4 5 7 9 10";
        s.m_progs[0] = "0 0 0 0";
        s.m_progs[1] = "0 5 0 10";
        lead( s, ACCORDION, 69, 0.14f, 0.15f, 1.0f );
        rhythms( s, "x.xxx.x.xxx.x.x.", "x..x..x-x..x..x-", "xxx.x.x.x-------" );
        s.m_comp[0] = comp( ACCORDION, 57, 0.030f, -0.3f, "...x..x....x..x.", "..x...x...x...x." );
        s.m_bass = UPRIGHT;
        s.m_bassLevel = 0.26f;
        s.m_bassPattern[0] = "r..r....f..f....";
        s.m_bassPattern[1] = "r..F....r..F....";
        s.m_lanes[0] = lane( Zabumba, 0.38f, 0.0f, "9..9....9..9....", "9..9..4.9..9..4." );
        s.m_lanes[1] = lane( ZabumbaStick, 0.14f, 0.15f, "......8.......8.", "..5...8...5...8." );
        s.m_lanes[2] = lane( Triangle, 0.10f, 0.45f, "55o455o455o455o4", "54o454o454o454o4" );
        s.m_trim = 1.85f;
        s.m_reverb = 0.22f;
        s.m_echo = 0.06f;
    }
    {   // Rai: derbouka and drum machine, a synthesiser that bends its notes over pads and a synth bass.
        BandStyle &s = all[static_cast<size_t>( n++ )];
        metre( s, "RAI CORNICHE", 96, 110, 4, 16 );
        s.m_scales[0] = "0 1 4 5 7 8 10";
        s.m_scales[1] = "0 2 3 5 7 8 10";
        s.m_progs[0] = "0 0 10m 0";
        s.m_progs[1] = "0m 10 8 10";
        lead( s, SYNTH, 67, 0.10f, 0.45f, 2.0f );
        rhythms( s, "x-xxx-..x-x.x-..", "..xxx.xxx---....", "x.x.xxx.x-------" );
        s.m_second = KAVAL;
        s.m_secondMode = SecondE::ANSWER;
        s.m_secondLevel = 0.09f;
        s.m_comp[0] = comp( ORGAN, 55, 0.024f, -0.35f, "x.....x.....x...", "..x...x...x...x." );
        s.m_comp[1] = comp( NYLON, 62, 0.070f, 0.4f, "0.2.1.2.0.2.4.2.", "0..1..2.0..1..2." );
        s.m_bass = SYNBASS;
        s.m_bassLevel = 0.26f;
        s.m_bassPattern[0] = "r..r..r.r..r..o.";
        s.m_bassPattern[1] = "r.....r.r.F...r.";
        s.m_lanes[0] = lane( Kick, 0.36f, 0.0f, "9......6..9.....", "9.....6.9......." );
        s.m_lanes[1] = lane( Palmas, 0.24f, 0.1f, "....8.......8...", "....8.......8..5" );
        s.m_lanes[2] = lane( TombakRim, 0.16f, -0.35f, "..55..5...55.555", "...5.55....5.55." );
        s.m_lanes[3] = lane( TombakLow, 0.22f, -0.2f, "9.....7.9..7....", "9..7......7....." );
        s.m_trim = 2.29f;
        s.m_reverb = 0.3f;
        s.m_echo = 0.25f;
    }
    {   // Anatolia: davul with its switch, the baglama's tremolo and drone strums, a kaval answers; the scale's
        // second and sixth sit a quarter tone low.
        BandStyle &s = all[static_cast<size_t>( n++ )];
        metre( s, "ANATOLIAN SAZ", 108, 128, 4, 16 );
        s.m_scales[0] = "0 1.6 3 5 7 8.6 10";
        s.m_scales[1] = "0 1 4 5 7 8 10";
        s.m_progs[0] = "05 05 05 05";
        s.m_progs[1] = "05 05 105 05";
        lead( s, SAZ, 64, 0.14f, 0.2f, 1.0f );
        rhythms( s, "x.xxx.x.x.xxx.x.", "x---x.x.x.x.x-..", "x.x.xxx.x-------" );
        s.m_second = KAVAL;
        s.m_secondMode = SecondE::ANSWER;
        s.m_secondLevel = 0.11f;
        s.m_comp[0] = comp( SAZ, 52, 0.050f, -0.35f, "D.D.DUD.D.D.DUDU", "D..UD.D.D..UD.DU" );
        s.m_comp[0].m_strum = 0.008f;
        s.m_bass = UPRIGHT;
        s.m_bassLevel = 0.22f;
        s.m_bassPattern[0] = "r.......r.....F.";
        s.m_bassPattern[1] = "r.....r.r.......";
        s.m_lanes[0] = lane( Davul, 0.44f, 0.0f, "9.....7...9.....", "9.......9..7...." );
        s.m_lanes[1] = lane( Switch, 0.15f, 0.3f, "..5.5.5...5.5.55", "..55..5...55.555" );
        s.m_trim = 2.07f;
        s.m_reverb = 0.28f;
        s.m_echo = 0.1f;
    }
    {   // Iran: a reng in six, the hammered santur with its rolls, tombak, a bowed fiddle answers over a drone; the
        // dastgah's neutral tones.
        BandStyle &s = all[static_cast<size_t>( n++ )];
        metre( s, "SANTUR GARDEN", 88, 108, 6, 12 );
        s.m_scales[0] = "0 1.5 3 5 7 8 10";
        s.m_scales[1] = "0 1.5 4 5 7 8.5 11";
        s.m_progs[0] = "05 05 05 05";
        s.m_progs[1] = "05 55 05 05";
        lead( s, SANTUR, 64, 0.14f, 0.0f );
        rhythms( s, "x.xxx.x.xxx.", "x---x.x---x.", "x.x.xxx-----" );
        s.m_second = FIDDLE;
        s.m_secondMode = SecondE::ANSWER;
        s.m_secondLevel = 0.10f;
        s.m_comp[0] = comp( SANTUR, 64, 0.050f, -0.4f, "0.1.2.4.2.1.", "0...2.4...2." );
        s.m_bass = UPRIGHT;
        s.m_bassLevel = 0.16f;
        s.m_bassPattern[0] = "r.....r.....";
        s.m_bassPattern[1] = "r.....F.....";
        s.m_lanes[0] = lane( TombakLow, 0.34f, 0.0f, "9.....7..7..", "9..7..7....." );
        s.m_lanes[1] = lane( TombakRim, 0.17f, 0.25f, "...5.5..5.55", ".35..5.35.55" );
        s.m_droneLevel = 0.045f;
        s.m_trim = 2.83f;
        s.m_reverb = 0.35f;
        s.m_echo = 0.12f;
    }
    {   // China: the guzheng's sweeps and bent strings, the erhu's long line, a wood block; five tones.
        BandStyle &s = all[static_cast<size_t>( n++ )];
        metre( s, "JADE ZITHER", 72, 88, 4, 16 );
        s.m_scales[0] = "0 2 4 7 9";
        s.m_scales[1] = "0 3 5 7 10";
        s.m_progs[0] = "05 05 75 05";
        s.m_progs[1] = "05 95 25 75";
        lead( s, ERHU, 67, 0.12f, 0.4f, 2.0f );
        rhythms( s, "x-----x-x---x-x-", "x---x.x.x-------", "x--x--x-x-------" );
        s.m_second = ZHENG;
        s.m_secondMode = SecondE::ANSWER;
        s.m_secondLevel = 0.14f;
        s.m_comp[0] = comp( ZHENG, 55, 0.085f, -0.35f, "0.1.2.4.5.6.....", "0...2...4.2.1..." );
        s.m_comp[1] = comp( ZHENG, 67, 0.050f, 0.45f, "........0.2.4.6.", "....2.......4.5." );
        s.m_bass = UPRIGHT;
        s.m_bassLevel = 0.22f;
        s.m_bassPattern[0] = "r.......f.......";
        s.m_bassPattern[1] = "r...........F...";
        s.m_lanes[0] = lane( Block, 0.14f, 0.25f, "........6.......", "....4.......6.5." );
        s.m_lanes[1] = lane( FrameDrum, 0.18f, 0.0f, "8...............", "8.........5....." );
        s.m_trim = 4.52f;
        s.m_reverb = 0.4f;
        s.m_echo = 0.2f;
    }
    {   // Ethiopian jazz: a swung six, an ostinato in the bass, organ, saxophone; the qenet of five tones.
        BandStyle &s = all[static_cast<size_t>( n++ )];
        metre( s, "ADDIS GROOVE", 90, 106, 6, 12 );
        s.m_swing = 0.06f;
        s.m_scales[0] = "0 2 3 7 8";     // tizita
        s.m_scales[1] = "0 4 5 7 11";    // bati
        s.m_scales[2] = "0 1 5 7 8";     // ambassel
        s.m_progs[0] = "05 05 05 05";
        s.m_progs[1] = "05 05 55 05";
        lead( s, SAX, 62, 0.13f, 0.3f, 1.0f );
        rhythms( s, "x---x-x-x---", "..x.x.x---..", "x-x-x-x-----" );
        s.m_second = TRUMPET;
        s.m_secondMode = SecondE::THIRDS;
        s.m_secondLevel = 0.045f;
        s.m_comp[0] = comp( ORGAN, 57, 0.030f, -0.35f, "x---..x--...", "..x...x...x." );
        s.m_comp[1] = comp( CLEAN, 57, 0.060f, 0.4f, "..0.2...1.2.", "0..2..1..4.." );
        s.m_bass = UPRIGHT;
        s.m_bassLevel = 0.34f;
        s.m_bassPattern[0] = "r..F..o..F..";
        s.m_bassPattern[1] = "r....rF.o.F.";
        s.m_lanes[0] = lane( Kick, 0.30f, 0.0f, "9.....6.....", "9....6......" );
        s.m_lanes[1] = lane( Rim, 0.15f, 0.1f, "...6.....6..", "...6....6..4" );
        s.m_lanes[2] = lane( Hat, 0.11f, 0.35f, "7.47.47.47.4", "749749749749" );
        s.m_trim = 2.15f;
        s.m_reverb = 0.35f;
        s.m_echo = 0.15f;
    }
    {   // Congolese rumba and soukous: two clean guitars that interlock, a bouncing bass, the kick on every beat.
        BandStyle &s = all[static_cast<size_t>( n++ )];
        metre( s, "SEBEN SOUKOUS", 126, 142, 4, 16 );
        s.m_scales[0] = "0 2 4 5 7 9 11";
        s.m_progs[0] = "0 5 7 5";
        s.m_progs[1] = "0 0 7 7 5 5 7 7";
        lead( s, CLEAN, 72, 0.10f, 0.25f, 2.0f );
        rhythms( s, "x.xx.xx.x.xx.xx.", "xx.xx.x.xx.xx.x.", "x.x.xx.xx-------" );
        s.m_second = SAX;
        s.m_secondMode = SecondE::ANSWER;
        s.m_secondLevel = 0.08f;
        s.m_comp[0] = comp( CLEAN, 60, 0.095f, -0.5f, "1.24.1.24.24.1.2", "0.42.40.42.40.42" );
        s.m_comp[1] = comp( CLEAN, 67, 0.070f, 0.5f, ".0..2..1.0..2.1.", "..2.0..2..1.0..2" );
        s.m_bass = UPRIGHT;
        s.m_bassLevel = 0.32f;
        s.m_bassPattern[0] = "r..f..o.r..f..F.";
        s.m_bassPattern[1] = "r.....F.o..F..t.";
        s.m_lanes[0] = lane( Kick, 0.32f, 0.0f, "9...9...9...9...", "9...9...9...9..." );
        s.m_lanes[1] = lane( Rim, 0.15f, 0.15f, "...7..7...7.7...", "..7..7..7..7..7." );
        s.m_lanes[2] = lane( Shaker, 0.10f, 0.4f, "7575757575757575", "7.557.557.557.55" );
        s.m_lanes[3] = lane( CongaLow, 0.13f, -0.25f, "..5...55..5...55", "......5.......55" );
        s.m_trim = 1.93f;
        s.m_reverb = 0.22f;
        s.m_echo = 0.12f;
    }
    {   // Mbalax: sabar drums crossing each other, the talking drum, a balafon-like keyboard, guitar, voice given to
        // the saxophone.
        BandStyle &s = all[static_cast<size_t>( n++ )];
        metre( s, "SABAR DAKAR", 118, 134, 4, 16 );
        s.m_scales[0] = "0 2 3 5 7 9 10";
        s.m_scales[1] = "0 2 4 5 7 9 10";
        s.m_progs[0] = "0m 10 0m 10";
        s.m_progs[1] = "0m 5 10 5";
        lead( s, SAX, 67, 0.10f, 0.35f, 2.0f );
        rhythms( s, "x.x-..xxx.x-....", "..xx.x-...xx.x-.", "x.xx.x.xx-------" );
        s.m_comp[0] = comp( BALAFON, 62, 0.075f, -0.35f, "x..x..x.x..x.x..", "0.2..1.20..2.1.." );
        s.m_comp[1] = comp( CLEAN, 57, 0.055f, 0.4f, "..1..2....1..2..", ".0..2..1.0..2..1" );
        s.m_bass = SYNBASS;
        s.m_bassLevel = 0.24f;
        s.m_bassPattern[0] = "r..r.o....F..r..";
        s.m_bassPattern[1] = "r.....r..F..t.o.";
        s.m_lanes[0] = lane( SabarLow, 0.34f, 0.0f, "9.....9..9......", "9..9.....9..6..." );
        s.m_lanes[1] = lane( Sabar, 0.22f, -0.4f, "9..6.9..6.9..6..", "96..9.6.96..9.66" );
        s.m_lanes[2] = lane( Sabar, 0.14f, 0.5f, "..58..5...85.5.8", ".5..85..5..58..5" );
        s.m_lanes[3] = lane( Talking, 0.18f, 0.25f, "....7..7......77", "..........7..7.7" );
        s.m_lanes[4] = lane( Shaker, 0.08f, 0.6f, "7555755575557555", "7555755575557555" );
        s.m_trim = 2.11f;
        s.m_reverb = 0.22f;
        s.m_echo = 0.1f;
    }
    {   // Hawaiian slack key: a thumb that alternates, fingers above, a steel guitar that slides; a gourd drum softly.
        BandStyle &s = all[static_cast<size_t>( n++ )];
        metre( s, "SLACK KEY SHORE", 78, 92, 4, 16 );
        s.m_swing = 0.14f;
        s.m_scales[0] = "0 2 4 5 7 9 11";
        s.m_progs[0] = "0 5 7 0";
        s.m_progs[1] = "0 0 5 5 7 7 0 0";
        lead( s, SLACK, 67, 0.15f, 0.3f, 2.0f );
        rhythms( s, "x..xx.x.x-..x.x.", "..x.x.x.x--.x.x-", "x.x.x--.x-------" );
        s.m_second = HAWAII_STEEL;
        s.m_secondMode = SecondE::ANSWER;
        s.m_secondLevel = 0.11f;
        s.m_comp[0] = comp( SLACK, 55, 0.11f, -0.3f, "..2...4.1.2...5.", "..1.4...2...1.4." );
        s.m_comp[1] = comp( NYLON, 62, 0.040f, 0.4f, "....D.U.....D.U.", "..D.U.DU..D.U.DU" );
        s.m_bass = UPRIGHT;
        s.m_bassLevel = 0.30f;
        s.m_bassPattern[0] = "r...f...r...f...";
        s.m_bassPattern[1] = "r...f...r...F.l.";
        s.m_lanes[0] = lane( Gourd, 0.18f, 0.0f, "9.....6.9.......", "9.......9.....6." );
        s.m_lanes[1] = lane( Brush, 0.07f, 0.2f, "....6.......6...", "....6..4....6..." );
        s.m_trim = 3.85f;
        s.m_reverb = 0.35f;
        s.m_echo = 0.18f;
    }
    {   // Greek taverna: nine eighths (2+2+2+3) or seven (3+2+2), the bouzouki's tremolo with a second one a third
        // below, guitar, bass and goblet drum.
        BandStyle &s = all[static_cast<size_t>( n++ )];
        metre( s, "TAVERNA NINE", 118, 140, 4, 18 );
        s.m_bar[1] = 14;
        s.m_scales[0] = "0 1 4 5 7 8 10";
        s.m_scales[1] = "0 2 3 5 7 8 11";
        s.m_progs[0] = "0 0 5m 0";
        s.m_progs[1] = "0m 5m 7 0m";
        lead( s, BOUZOUKI, 67, 0.13f, 0.2f, 1.0f );
        s.m_rhythm[0][0] = "x.x.x.x.x.x.x-x.x.";
        s.m_rhythm[0][1] = "x---x.x.x---x.x.x.";
        s.m_rhythm[0][2] = "x.x.x.x.x-x-x-----";
        s.m_rhythm[1][0] = "x.x.x.x.x.x.x.";
        s.m_rhythm[1][1] = "x---x.x-x.x-x.";
        s.m_rhythm[1][2] = "x.x.x.x-------";
        s.m_second = BOUZOUKI;
        s.m_secondMode = SecondE::THIRDS;
        s.m_secondLevel = 0.070f;
        s.m_comp[0] = comp( NYLON, 55, 0.080f, -0.4f, "....D...D...D.U.U.", "....D.U...D..." );
        s.m_comp[1] = comp( BOUZOUKI, 67, 0.040f, 0.45f, "..c...c...c.....c.", "..c.c...c...c." );
        s.m_bass = UPRIGHT;
        s.m_bassLevel = 0.30f;
        s.m_bassPattern[0] = "r...f...r...F.....";
        s.m_bassPattern[1] = "r.....f...F...";
        s.m_lanes[0] = lane( FrameDrum, 0.30f, 0.0f, "9...7...9...9.....", "9.....8...8..." );
        s.m_lanes[1] = lane( TombakRim, 0.15f, 0.25f, "..5...5...5...5.5.", "..5.5...5...55" );
        s.m_lanes[2] = lane( Jingles, 0.09f, 0.5f, "....6.......6...6.", "......6.....6." );
        s.m_trim = 2.87f;
        s.m_reverb = 0.28f;
        s.m_echo = 0.08f;
    }
    return all;
}

/**
 * @brief The stations.
 * @return them
 */
const std::array<BandStyle, RegionStationCount> &band()
{
    static const auto all = buildBand();
    return all;
}

/**
 * @brief Reads the semitones of a scale.
 * @param[in]  text  numbers with spaces
 * @param[out] out   up to seven
 * @return how many
 */
int readScale( const char *text, float *out )
{
    int   n = 0;
    char *end = nullptr;
    for ( const char *p = text; n < 7; p = end )
    {
        const float v = std::strtof( p, &end );
        if ( end == p ) break;
        out[n++] = v;
    }
    return n;
}

/**
 * @brief A pattern's character on a step.
 * @param[in] p     the pattern (may be nullptr)
 * @param[in] step  steps since the start
 * @return it, or '.'
 */
char at( const char *p, long step )
{
    if ( !p || !p[0] ) return '.';
    return p[step % static_cast<long>( std::strlen( p ) )];
}

/**
 * @brief Writes a pluck into a string.
 * @param[out] string  the delay line
 * @param[in]  write   its write index
 * @param[in]  f       frequency
 * @param[in]  amp     loudness
 * @param[in]  bright  0..1 how much of the noise's top end stays
 * @param[in]  noise   the noise
 */
void excite( std::vector<float> &string, size_t write, float f, float amp, float bright, Noise &noise )
{
    const int period = std::min( StringLength - 2, static_cast<int>( SampleRate / std::max( 20.0f, f ) ) + 2 );
    float     l = 0.0f, mean = 0.0f;
    for ( int k = 1; k <= period; ++k )
    {
        l += bright * ( noise.next() - l );
        const size_t i = ( write + StringLength - static_cast<size_t>( k ) ) % StringLength;
        string[i] = string[i] * 0.3f + l * amp;
        mean += string[i];
    }
    mean /= static_cast<float>( period );
    for ( int k = 1; k <= period; ++k ) string[( write + StringLength - static_cast<size_t>( k ) ) % StringLength] -= mean;
}

/**
 * @brief The sine of a number of turns, as a parabola with one correction: within a thousandth, and cheap.
 * @param[in] turns  any, not negative
 * @return the sine
 */
float turn( float turns )
{
    const float x = 2.0f * ( turns - static_cast<float>( static_cast<int>( turns + 0.5f ) ) );
    const float y = 4.0f * x * ( 1.0f - std::abs( x ) );
    return y * ( 0.775f + 0.225f * std::abs( y ) );
}

/**
 * @brief dsp::sine() with turn().
 * @param[in,out] phase  0..1
 * @param[in]     f      frequency
 * @return the sine
 */
float wave( float &phase, float f )
{
    const float y = turn( phase );
    phase += f * Dt;
    phase -= static_cast<float>( static_cast<int>( phase ) );
    return y;
}

/**
 * @brief e to a power that is not positive, from the float's own exponent: within a few hundredths, which no envelope
 *        lets hear.
 * @param[in] x  the power (<= 0)
 * @return the value
 */
float decayed( float x )
{
    if ( x < -60.0f ) return 0.0f;
    const uint32_t bits = static_cast<uint32_t>( 12102203.0f * x + 1064866805.0f );
    float          y;
    std::memcpy( &y, &bits, sizeof y );
    return y;
}

}   // namespace

const char *regionStationName( int index )
{
    return band()[static_cast<size_t>( std::clamp( index, 0, RegionStationCount - 1 ) )].m_name;
}

std::vector<float> renderStation( uint64_t seed, int station, float seconds )
{
    auto synth = std::make_unique<MusicSynth>();
    synth->request( seed, station );
    const size_t       frames = static_cast<size_t>( seconds * SampleRate );
    std::vector<float> out( frames * 2 );
    for ( size_t i = 0; i < frames; ++i ) synth->tick( out[i * 2], out[i * 2 + 1] );
    return out;
}

int regionPatternErrors()
{
    int errors = 0;
    for ( const BandStyle &s : band() )
        for ( int v = 0; v < 2; ++v )
        {
            const size_t bar = static_cast<size_t>( s.m_bar[v] );
            auto         whole = [&]( const char *p ) { errors += p && std::strlen( p ) % bar ? 1 : 0; };
            for ( const Lane &l : s.m_lanes ) whole( l.m_pattern[v] );
            for ( const Comp &c : s.m_comp ) whole( c.m_pattern[v] );
            whole( s.m_bassPattern[v] );
            for ( const char *p : s.m_rhythm[v] ) errors += !p || std::strlen( p ) != bar ? 1 : 0;
        }
    return errors;
}

RegionBand::RegionBand()
{
    for ( Voice &v : m_voices ) v.m_string.assign( StringLength, 0.0f );
    m_style = &band()[0];
}

float RegionBand::semitones( int degree ) const
{
    const int oct = degree >= 0 ? degree / m_scaleN : -( ( -degree + m_scaleN - 1 ) / m_scaleN );
    return m_scaleSteps[static_cast<size_t>( degree - oct * m_scaleN )] + 12.0f * static_cast<float>( oct );
}

int RegionBand::snap( int degree ) const
{
    const Chord &c = m_chords[static_cast<size_t>( m_chord )];
    for ( int d : { 0, -1, 1, -2, 2 } )
    {
        const float semis = semitones( degree + d ) - static_cast<float>( c.m_root );
        const float pc = std::fmod( semis + 48.0f, 12.0f );
        for ( int i = 0; i < 3; ++i )
            if ( std::abs( pc - static_cast<float>( c.m_tone[i] % 12 ) ) < 0.6f ) return degree + d;
    }
    return degree;
}

void RegionBand::compose( Rng &r, int8_t *out, int high )
{
    const BandStyle &st = *m_style;
    const int        bar = m_barSteps;
    const int        n = m_scaleN;
    const int        first = r.rangeInt( 0, 1 );
    const int        shift = r.chance( 0.5f ) ? 1 : -1;
    int              deg = r.rangeInt( 0, high / 2 + 1 );
    for ( int b = 0; b < 4; ++b )
    {
        const char *rhythm = st.m_rhythm[m_variant][b == 3 ? 2 : b == 1 ? 1 - first : first];
        for ( int s = 0; s < bar; ++s )
        {
            const int  i = b * bar + s;
            const char c = rhythm[s];
            if ( c != 'x' )
            {
                out[i] = c == '-' ? -2 : -1;
                continue;
            }
            if ( b == 2 && out[s] >= 0 )   // the third bar is the first one moved
            {
                out[i] = static_cast<int8_t>( std::clamp( out[s] + shift, 0, high ) );
                deg = out[i];
                continue;
            }
            int move = r.rangeInt( -2, 2 );
            if ( r.chance( 0.12f ) ) move = r.chance( 0.5f ) ? 4 : -3;
            if ( move == 0 && r.chance( 0.5f ) ) move = r.chance( 0.5f ) ? 1 : -1;
            if ( deg + move < 0 || deg + move > high ) move = -move;
            deg = std::clamp( deg + move, 0, high );
            out[i] = static_cast<int8_t>( deg );
        }
    }
    // The phrase comes home: its last note is the tonic.
    for ( int i = 4 * bar - 1; i >= 3 * bar; --i )
        if ( out[i] >= 0 )
        {
            out[i] = static_cast<int8_t>( out[i] > n / 2 && n <= high ? n : 0 );
            break;
        }
}

void RegionBand::start( uint64_t seed, int index )
{
    index = std::clamp( index, 0, RegionStationCount - 1 );
    m_style = &band()[static_cast<size_t>( index )];
    const BandStyle &st = *m_style;
    Rng              r( seed * 2654435761ull + 91 + static_cast<uint64_t>( index ) );
    m_variant = r.rangeInt( 0, 1 );
    m_barSteps = st.m_bar[m_variant];
    m_bpm = std::round( r.range( st.m_bpmMin, st.m_bpmMax ) );
    m_stepLen = static_cast<double>( SampleRate ) * 60.0 / static_cast<double>( m_bpm ) / st.m_stepsPerBeat;
    m_key = r.rangeInt( -5, 6 );
    int scales = 0, progs = 0;
    while ( scales < 3 && st.m_scales[scales] ) ++scales;
    while ( progs < 3 && st.m_progs[progs] ) ++progs;
    m_scale = r.rangeInt( 0, scales - 1 );
    m_prog = r.rangeInt( 0, progs - 1 );
    m_scaleN = std::max( 1, readScale( st.m_scales[m_scale], m_scaleSteps.data() ) );
    // The progression: words "root", "rootm" or "root5": a 5 behind the number leaves the third out (05 is the key's
    // own root with its fifth).
    m_chordCount = 0;
    const char *p = st.m_progs[m_prog];
    while ( *p && m_chordCount < static_cast<int>( m_chords.size() ) )
    {
        while ( *p == ' ' ) ++p;
        const char *e = p;
        while ( *e && *e != ' ' ) ++e;
        if ( e == p ) break;
        const bool  minor = e[-1] == 'm';
        const bool  bare = !minor && e - p >= 2 && e[-1] == '5';
        Chord      &c = m_chords[static_cast<size_t>( m_chordCount++ )];
        int         root = 0;
        for ( const char *q = p; q < e - ( minor || bare ? 1 : 0 ); ++q ) root = root * 10 + ( *q - '0' );
        c.m_root = root;
        c.m_tone[0] = 0;
        c.m_tone[1] = bare ? 7 : minor ? 3 : 4;
        c.m_tone[2] = bare ? 12 : 7;
        c.m_tone[3] = bare ? 19 : 12;
        p = e;
    }
    m_chord = 0;
    m_arrangement = r.rangeInt( 0, 1 );
    m_totalBars = 0;
    for ( int i = 0; Orders[m_arrangement][i].m_bars > 0; ++i ) m_totalBars += Orders[m_arrangement][i].m_bars;
    const int n = m_scaleN;
    compose( r, m_melody[0], n + 2 );
    compose( r, m_melody[1], n + 4 );
    m_human = Rng( seed + 7 );
    m_step = -1;
    m_clock = 1e9;
    m_layers = 0;
    m_notes = m_notesOut = 0;
    for ( Voice &v : m_voices )
    {
        v.m_t = 99.0f;
        v.m_hold = 0.0f;
        v.m_env = 0.0f;
        v.m_vel = 0.0f;
        std::fill( v.m_string.begin(), v.m_string.end(), 0.0f );
        v.m_last = 0.0f;
        v.m_f1 = Svf{};
    }
    for ( Hit &h : m_hits ) h.m_t = 99.0f;
    for ( int i = 0; i < 6; ++i )
        m_hits[static_cast<size_t>( i )].m_f.set( std::max( 100.0f, st.m_lanes[i].m_drum.m_noiseF ), 1.1f );
}

int RegionBand::echoSamples() const
{
    return static_cast<int>( m_stepLen * m_style->m_echoSteps );
}

void RegionBand::note( Voice &v, int inst, float midi, float vel, float hold, float from )
{
    const InstSpec &in = Specs[inst];
    const float     f = 440.0f * std::pow( 2.0f, ( midi - 69.0f ) / 12.0f );
    v.m_inst = inst;
    v.m_vel = vel;
    v.m_t = 0.0f;
    v.m_hold = hold;
    v.m_target = f;
    v.m_f = from != 0.0f ? f * std::pow( 2.0f, -from / 12.0f ) : f;
    v.m_glide = 0.0007f;
    v.m_again = in.m_tremolo;
    if ( in.m_kind == KindE::PLUCKED )
    {
        // The line is as long as the lowest pitch of the slide needs.
        excite( v.m_string, v.m_write, std::min( v.m_f, f ), 0.9f, in.m_bright, v.m_noise );
        v.m_f1.set( std::min( 16000.0f, 1500.0f + 12000.0f * in.m_bright ), 0.7f );
    }
    else if ( in.m_kind == KindE::FLUTE )
        v.m_f1.set( f * 1.8f, 1.6f );
    else
        v.m_f1.set( in.m_bright, in.m_kind == KindE::BOWED ? 1.6f : 0.8f );
}

float RegionBand::render( Voice &v )
{
    if ( v.m_t > 8.0f || v.m_t > v.m_hold + 0.4f ) return 0.0f;   // long let go: nothing left to hear
    const InstSpec &in = Specs[v.m_inst];
    const float     t = v.m_t;
    const bool      held = t < v.m_hold;
    v.m_t += Dt;
    v.m_f += ( v.m_target - v.m_f ) * v.m_glide;
    const float f = v.m_f;
    if ( in.m_kind == KindE::PLUCKED )
    {
        if ( in.m_tremolo > 0.0f && held && v.m_hold > 0.2f && ( v.m_again -= Dt ) <= 0.0f )
        {
            v.m_again = in.m_tremolo;
            excite( v.m_string, v.m_write, f, 0.55f, in.m_bright, v.m_noise );
        }
        const float period =
            std::clamp( SampleRate / std::max( 20.0f, f ) - 0.5f, 2.0f, static_cast<float>( StringLength - 2 ) );
        float rp = static_cast<float>( v.m_write ) - period;
        if ( rp < 0.0f ) rp += static_cast<float>( StringLength );
        const size_t i0 = static_cast<size_t>( rp ) % StringLength;
        const size_t i1 = ( i0 + 1 ) % StringLength;
        const float  fr = rp - std::floor( rp );
        float        y = v.m_string[i0] * ( 1.0f - fr ) + v.m_string[i1] * fr;
        v.m_string[v.m_write] = 0.5f * ( y + v.m_last ) * ( held ? in.m_decay : 0.975f );
        v.m_last = y;
        v.m_write = ( v.m_write + 1 ) % StringLength;
        if ( in.m_extra > 0.0f && t < 0.8f )
            y += wave( v.m_ph[0], 0.0f ) * in.m_extra * decayed( -t * 7.0f ) * ( held ? 1.0f : 0.3f );
        v.m_ph[0] += f * 2.003f * Dt;
        v.m_ph[0] -= std::floor( v.m_ph[0] );
        return v.m_f1.low( y ) * v.m_vel * in.m_level;
    }
    // Held tones: an envelope of attack and release.
    const bool struck = in.m_kind == KindE::PIANO || in.m_kind == KindE::MALLET || in.m_kind == KindE::UPRIGHT ||
                        in.m_kind == KindE::SUB || in.m_kind == KindE::SYNBASS;
    const float target = held ? 1.0f : 0.0f;
    const float ms = held ? ( struck ? 3.0f : in.m_decay ) : 60.0f;
    v.m_env += ( target - v.m_env ) * std::min( 1.0f, Dt * 1000.0f / ms );
    if ( !held && v.m_env < 1e-4f ) return 0.0f;
    const float vib = t > 0.22f ? 1.0f + 0.006f * turn( 5.6f * t ) : 1.0f;
    const bool  moving = ( static_cast<int>( t * SampleRate ) & 15 ) == 0;
    float       y = 0.0f;
    switch ( in.m_kind )
    {
    case KindE::REEDS:
        y = v.m_f1.low( pulse( v.m_ph[0], f, 0.4f ) + pulse( v.m_ph[1], f * ( 1.0f + in.m_extra ), 0.4f ) ) * 0.5f;
        break;
    case KindE::BOWED:
    {
        const float x = saw( v.m_ph[0], f * ( t > 0.18f ? 1.0f + 0.009f * turn( 6.0f * t ) : 1.0f ) );
        float       low = 0.0f, mid = 0.0f;
        v.m_f1.process( x + v.m_noise.next() * 0.03f, low, mid );
        y = low * ( 1.0f - 0.5f * in.m_extra ) + mid * in.m_extra * 0.8f;
        break;
    }
    case KindE::BRASS:
        if ( moving ) v.m_f1.set( 600.0f + in.m_bright * ( 1.0f - decayed( -t * 20.0f ) ) * ( 0.6f + 0.4f * decayed( -t * 3.0f ) ),
                    0.9f );
        y = v.m_f1.low( saw( v.m_ph[0], f * vib ) + saw( v.m_ph[1], f * ( 1.0f + in.m_extra ) * vib ) ) * 0.6f;
        break;
    case KindE::SAXO:
    {
        const float x = saw( v.m_ph[0], f * vib ) * 0.7f + pulse( v.m_ph[1], f * vib, 0.3f ) * 0.4f +
                        v.m_noise.next() * 0.06f;
        float low = 0.0f, mid = 0.0f;
        v.m_f1.process( x, low, mid );
        y = ( low + mid * in.m_extra ) * ( 1.0f + 0.12f * turn( 31.0f * t ) );
        break;
    }
    case KindE::FLUTE:
        y = wave( v.m_ph[0], f * vib ) + wave( v.m_ph[1], f * 2.0f * vib ) * 0.15f +
            v.m_f1.band( v.m_noise.next() ) * 0.28f;
        break;
    case KindE::ORGAN:
        y = ( wave( v.m_ph[0], f ) * 0.8f + wave( v.m_ph[1], f * 2.0f ) * 0.55f + wave( v.m_ph[2], f * 3.0f ) * 0.3f +
              wave( v.m_ph[3], f * 4.0f ) * 0.2f ) *
            ( 1.0f + 0.14f * turn( 6.4f * t ) ) * 0.6f;
        break;
    case KindE::SYNTH:
        y = v.m_f1.low( pulse( v.m_ph[0], f * vib, 0.5f ) * 0.6f + saw( v.m_ph[1], f * ( 1.0f + in.m_extra ) ) * 0.6f );
        break;
    case KindE::SLIDE:
    {
        const float w = f * ( t > 0.15f ? 1.0f + 0.008f * turn( 4.6f * t ) : 1.0f );
        y = ( wave( v.m_ph[0], w ) + wave( v.m_ph[1], w * 2.0f ) * 0.35f + wave( v.m_ph[2], w * 3.0f ) * 0.15f ) *
            decayed( -t * 0.5f );
        break;
    }
    case KindE::TUBA:
        if ( moving ) v.m_f1.set( 180.0f + in.m_bright * decayed( -t * 6.0f ), 0.9f );
        y = v.m_f1.low( saw( v.m_ph[0], f ) ) * 0.9f + wave( v.m_ph[1], f ) * 0.4f;
        break;
    case KindE::UPRIGHT:
        if ( moving ) v.m_f1.set( 180.0f + in.m_bright * decayed( -t * 22.0f ), 1.0f );
        y = ( wave( v.m_ph[0], f ) * 0.8f + v.m_f1.low( saw( v.m_ph[1], f ) ) * 0.5f ) * decayed( -t * 2.6f );
        break;
    case KindE::SUB: y = std::tanh( wave( v.m_ph[0], f ) * 1.6f ) * decayed( -t * 0.8f ); break;
    case KindE::SYNBASS:
        if ( moving ) v.m_f1.set( 160.0f + in.m_bright * 1.6f * decayed( -t * 14.0f ), 1.3f );
        y = ( v.m_f1.low( saw( v.m_ph[0], f ) ) + wave( v.m_ph[1], f ) * 0.3f ) * decayed( -t * 2.2f );
        break;
    case KindE::PIANO:
        y = ( wave( v.m_ph[0], f ) + wave( v.m_ph[1], f * 2.002f ) * 0.5f * decayed( -t * 5.0f ) +
              wave( v.m_ph[2], f * 3.006f ) * 0.3f * decayed( -t * 9.0f ) ) *
            decayed( -t * 3.0f );
        break;
    case KindE::MALLET:
        y = ( wave( v.m_ph[0], f ) + wave( v.m_ph[1], f * 3.9f ) * 0.45f * decayed( -t * 30.0f ) ) *
            decayed( -t * 8.0f );
        break;
    case KindE::DRONE:
        y = v.m_f1.low( saw( v.m_ph[0], f ) + saw( v.m_ph[1], f * 1.5f ) * 0.5f +
                        saw( v.m_ph[2], f * ( 2.0f + in.m_extra ) ) * 0.35f ) *
            0.5f;
        break;
    default: break;
    }
    return y * v.m_vel * v.m_env * in.m_level;
}

float RegionBand::renderHit( int index )
{
    Hit &h = m_hits[static_cast<size_t>( index )];
    if ( h.m_t > 1.2f ) return 0.0f;
    const Drum &d = m_style->m_lanes[index].m_drum;
    const float t = h.m_t;
    h.m_t += Dt;
    float y = 0.0f;
    switch ( d.m_kind )
    {
    case HitE::SKIN:
    case HitE::WOOD:
    {
        const float f = d.m_f * ( 1.0f + d.m_bend * decayed( -t * ( d.m_bend < 0.0f ? 14.0f : 30.0f ) ) );
        y = wave( h.m_ph[0], f ) * decayed( -t * d.m_decay ) * d.m_tone;
        if ( d.m_noise > 0.0f && t < 0.3f )
            y += h.m_f.band( m_n.next() ) * decayed( -t * d.m_noiseDecay ) * d.m_noise;
        break;
    }
    case HitE::CLAP:
        if ( t < 0.3f )
        {
            const float local = t < 0.022f ? std::fmod( t, 0.011f ) * 320.0f : ( t - 0.022f ) * d.m_noiseDecay;
            y = h.m_f.band( m_n.next() ) * decayed( -local ) * d.m_noise;
        }
        break;
    case HitE::METAL:
    {
        const float decay = decayed( -t * ( h.m_open ? d.m_decay * 0.3f : d.m_decay * 1.6f ) );
        y = ( wave( h.m_ph[0], d.m_f ) + wave( h.m_ph[1], d.m_f * 2.76f ) * 0.6f +
              wave( h.m_ph[2], d.m_f * 5.4f ) * 0.3f ) *
            decay * d.m_tone;
        break;
    }
    case HitE::SCRAPE:
        if ( t < 0.3f )
        {
            const float rasp = std::fmod( t * d.m_bend, 1.0f ) < 0.6f ? 1.0f : 0.15f;
            y = h.m_f.band( m_n.next() ) * rasp * decayed( -t * d.m_noiseDecay ) * d.m_noise;
        }
        break;
    case HitE::SHAKE:
        if ( t < 0.4f )
            y = h.m_f.high( m_n.next() ) * std::min( 1.0f, t * 250.0f ) * decayed( -t * d.m_noiseDecay ) * d.m_noise *
                0.6f;
        break;
    }
    return y * h.m_vel;
}

void RegionBand::onStep()
{
    const BandStyle &st = *m_style;
    const int        bar = m_barSteps;
    const int        s = static_cast<int>( m_step % bar );
    const long       barNumber = m_step / bar;
    const float      stepSec = static_cast<float>( m_stepLen ) / SampleRate;
    if ( s == 0 )
    {
        int b = static_cast<int>( barNumber % m_totalBars );
        int i = 0;
        while ( b >= Orders[m_arrangement][i].m_bars ) b -= Orders[m_arrangement][i++].m_bars;
        const SectionSpec &sec = Orders[m_arrangement][i];
        m_layers = sec.m_parts;
        m_melodyIndex = sec.m_melody;
        m_lastBar = b == sec.m_bars - 1 ? 1 : 0;
        m_chord = static_cast<int>( ( barNumber / st.m_barsPerChord ) % m_chordCount );
    }
    const Chord &c = m_chords[static_cast<size_t>( m_chord )];
    const Chord &next = m_chords[static_cast<size_t>( ( m_chord + 1 ) % m_chordCount )];
    // A chord's root, folded so that the parts stay in their register whatever the key.
    auto folded = [&]( int root )
    {
        int x = ( ( m_key + root ) % 12 + 12 ) % 12;
        return x > 6 ? x - 12 : x;
    };

    // Percussion, with a fill at the end of a part.
    for ( int i = 0; i < 6; ++i )
    {
        const Lane &l = st.m_lanes[i];
        if ( l.m_level <= 0.0f || !( m_layers & ( i < 2 ? P_PERC | P_LIGHT : P_PERC ) ) ) continue;
        const char k = at( l.m_pattern[m_variant], m_step );
        float      v = k >= '1' && k <= '9' ? static_cast<float>( k - '0' ) / 9.0f : k == 'o' ? 0.8f : 0.0f;
        if ( i == 1 && m_lastBar && ( m_layers & P_PERC ) && s >= bar - bar / 4 && ( s % 2 == 0 || bar <= 12 ) )
            v = std::max( v, 0.4f + 0.55f * static_cast<float>( s - ( bar - bar / 4 ) ) / static_cast<float>( bar / 4 ) );
        if ( v <= 0.0f ) continue;
        Hit &h = m_hits[static_cast<size_t>( i )];
        h.m_t = 0.0f;
        h.m_vel = v * ( 0.9f + 0.2f * m_human.uniform() );
        h.m_open = k == 'o';
        for ( float &ph : h.m_ph ) ph = 0.0f;
    }

    // The chord parts.
    for ( int part = 0; part < 2; ++part )
    {
        const Comp &cp = st.m_comp[part];
        if ( cp.m_inst < 0 || !( m_layers & ( part == 0 ? P_COMP : P_COMP2 ) ) ) continue;
        const char k = at( cp.m_pattern[m_variant], m_step );
        if ( k == '.' || k == '-' ) continue;
        Voice      *voices = &m_voices[static_cast<size_t>( 2 + part * 4 )];
        const float root = static_cast<float>( cp.m_midi + folded( c.m_root ) );
        // A held instrument sounds until the part's next mark; a short chop only a moment.
        int length = 1;
        while ( length < bar && at( cp.m_pattern[m_variant], m_step + length ) == '.' ) ++length;
        const float hold = k == 'c' ? stepSec * 0.6f : stepSec * static_cast<float>( std::max( 1, length ) );
        const float vel = ( 0.85f + 0.15f * m_human.uniform() ) * ( k == 'd' ? 0.6f : 1.0f );
        if ( k >= '0' && k <= '6' )
        {
            const int i = k - '0';
            const int tone = i < 4 ? c.m_tone[i] : c.m_tone[i - 4] + 12;
            // A picked string rings on; its neighbour takes the next one.
            const bool rings = Specs[cp.m_inst].m_kind == KindE::PLUCKED;
            note( voices[i % 4], cp.m_inst, root + static_cast<float>( tone ), vel,
                  rings ? std::max( hold, 0.5f ) : hold * 0.9f );
        }
        else
        {
            // A stroke: the strings one after the other, so their attacks are a little apart in pitch order.
            for ( int i = 0; i < 4; ++i )
            {
                const int   order = k == 'U' ? 3 - i : i;
                const float late = Specs[cp.m_inst].m_kind == KindE::PLUCKED ? static_cast<float>( order ) * cp.m_strum : 0.0f;
                note( voices[i], cp.m_inst, root + static_cast<float>( c.m_tone[i] ), vel * 0.8f,
                      k == 'c' ? hold : std::max( hold, 0.25f ) );
                voices[i].m_t = -late;
                voices[i].m_hold -= late;
            }
        }
    }

    // The bass.
    if ( m_layers & P_BASS )
    {
        const char *p = st.m_bassPattern[m_variant];
        const char  k = at( p, m_step );
        if ( k != '.' && k != '-' )
        {
            int length = 1;
            while ( length < bar && at( p, m_step + length ) == '-' ) ++length;
            // Folded into the bass's two strings: never below E1.
            const int root = folded( c.m_root ), other = folded( next.m_root );
            const int semis = k == 'F'   ? root + 7
                              : k == 'f' ? root - 5
                              : k == 'o' ? root + 12
                              : k == 't' ? root + c.m_tone[1]
                              : k == 'n' ? other
                              : k == 'l' ? other - 1
                                         : root;
            int midi = 38 + semis;
            while ( midi < 31 ) midi += 12;
            note( m_voices[10], st.m_bass, static_cast<float>( midi ), 1.0f,
                  stepSec * ( length > 1 ? static_cast<float>( length ) : 1.8f ) );
        }
    }

    // The tunes.
    if ( m_layers & P_LEAD )
    {
        const int     idx = static_cast<int>( ( barNumber % 4 ) * bar ) + s;
        const int8_t *line = m_melody[m_melodyIndex];
        const int     d = line[idx];
        if ( d >= 0 )
        {
            int length = 1;
            while ( idx + length < 4 * bar && line[idx + length] == -2 ) ++length;
            // Strong steps lie on the chord.
            const bool strong = s == 0 || length >= st.m_stepsPerBeat;
            const int  degree = strong ? snap( d ) : d;
            const bool answers = st.m_secondMode == SecondE::ANSWER && ( m_layers & P_SECOND ) && barNumber % 2 == 1;
            const bool graced = m_human.uniform() < st.m_grace;
            const float hold = stepSec * ( static_cast<float>( length ) - 0.1f );
            const float vel = s == 0 ? 1.0f : 0.78f + 0.2f * m_human.uniform();
            const float pitch = semitones( degree );
            note( m_voices[answers ? 1 : 0], answers ? st.m_second : st.m_lead,
                  static_cast<float>( st.m_leadMidi + m_key ) + pitch, vel, hold, graced ? st.m_slide : 0.0f );
            ++m_notes;
            const float pc = std::fmod( pitch + 48.0f, 12.0f );
            bool        in = false;
            for ( int i = 0; i < m_scaleN; ++i ) in = in || std::abs( pc - m_scaleSteps[static_cast<size_t>( i )] ) < 0.05f;
            m_notesOut += in ? 0 : 1;
            if ( st.m_secondMode == SecondE::THIRDS && ( m_layers & P_SECOND ) )
                note( m_voices[1], st.m_second, static_cast<float>( st.m_leadMidi + m_key ) + semitones( degree - 2 ),
                      vel * 0.9f, hold );
        }
    }
    if ( st.m_droneLevel > 0.0f && ( m_layers & P_DRONE ) && s == 0 )
    {
        const float env = m_voices[11].m_env;
        note( m_voices[11], DRONE, static_cast<float>( 50 + folded( 0 ) ), 1.0f, stepSec * static_cast<float>( bar ) * 1.1f );
        m_voices[11].m_env = env;
    }
}

BandSample RegionBand::tick()
{
    BandSample       out;
    const BandStyle &st = *m_style;
    // Swing: the odd steps come late (not in the sixes, whose own division carries it).
    const double length = m_stepLen * ( ( m_step & 1 ) ? 1.0 - st.m_swing : 1.0 + st.m_swing );
    m_clock += 1.0;
    if ( m_clock >= length )
    {
        m_clock = m_clock >= 1e8 ? 0.0 : m_clock - length;
        ++m_step;
        onStep();
        out.m_beat = m_step % st.m_stepsPerBeat == 0;
    }
    float left = 0.0f, right = 0.0f, reverb = 0.0f, echo = 0.0f;
    auto  add = [&]( float x, float pan, float send, float repeat )
    {
        left += x * ( 1.0f - 0.6f * std::max( 0.0f, pan ) );
        right += x * ( 1.0f + 0.6f * std::min( 0.0f, pan ) );
        reverb += x * send;
        echo += x * repeat;
    };
    auto voice = [&]( int i, float level, float pan, float send, float repeat )
    {
        Voice &v = m_voices[static_cast<size_t>( i )];
        if ( v.m_t < 0.0f )
        {   // A string of a stroke still to come.
            v.m_t += Dt;
            return;
        }
        add( render( v ) * level, pan, send, repeat );
    };
    voice( 0, st.m_leadLevel, -0.08f, 0.6f, 1.0f );
    voice( 1, st.m_secondLevel, 0.3f, 0.6f, 1.0f );
    for ( int part = 0; part < 2; ++part )
        for ( int i = 0; i < 4; ++i )
            voice( 2 + part * 4 + i, st.m_comp[part].m_level, st.m_comp[part].m_pan, 0.55f, 0.4f );
    voice( 10, st.m_bassLevel, 0.0f, 0.0f, 0.0f );
    voice( 11, st.m_droneLevel, 0.0f, 0.4f, 0.0f );
    for ( int i = 0; i < 6; ++i )
        if ( st.m_lanes[i].m_level > 0.0f ) add( renderHit( i ) * st.m_lanes[i].m_level, st.m_lanes[i].m_pan, 0.25f, 0.0f );
    out.m_left = left * st.m_trim;
    out.m_right = right * st.m_trim;
    out.m_reverb = reverb * st.m_reverb * st.m_trim;
    out.m_echo = echo * st.m_echo * st.m_trim;
    return out;
}

}   // namespace sunstreak
