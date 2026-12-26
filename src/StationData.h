/**
 * @file StationData.h
 * @brief The regional stations as data: their instruments, drums, patterns and electronic core, read from
 *        data/stations/ (data/stations/README.txt describes the format).
 *
 * The table is built on the main thread and then only read; a table once built is kept for good, so the audio thread
 * may go on playing from it while the data is read again.
 *
 * @author Rene Weller
 */
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace sunstreak
{

/** @brief Where a station is at home: the radio's groups. */
enum class AreaE
{
    GENRE,     ///< a manner of music, not a part of the world
    EUROPE,    ///< Europe
    ASIA,      ///< Asia
    AFRICA,    ///< Africa
    AMERICA,   ///< the Americas
    OCEANIA,   ///< Oceania
    COUNT      ///< how many
};

/** @brief How a melodic instrument of the band makes its sound. */
enum class VoiceE
{
    PLUCKED,      ///< a plucked string
    REEDS,        ///< two beating reeds
    BOWED,        ///< a bowed string
    BRASS,        ///< lips
    SAXO,         ///< a single reed
    FLUTE,        ///< breath
    ORGAN,        ///< drawbars
    SYNTH,        ///< two oscillators
    SLIDE,        ///< a steel guitar
    TUBA,         ///< low brass
    UPRIGHT,      ///< a double bass
    SUB,          ///< a sine
    SYNBASS,      ///< a filtered saw
    PIANO,        ///< hammers
    MALLET,       ///< bars
    DRONE,        ///< a held chord
    DOUBLEREED,   ///< soft, low and breathy (duduk)
    MONOCHORD,    ///< a string whose pitch bends far and comes back
    MOUTHORGAN,   ///< a reed chord
    GONG,         ///< struck metal with a slow beat
    GLASS,        ///< bells of ice
    LUTEBASS,     ///< a low plucked string that buzzes
    HISS,         ///< short-wave noise that breathes
    JAWHARP,      ///< a drone whose formant moves
    SHAWM,        ///< a bright conical reed: suona, mizmar, bombard
    BAGPIPE,      ///< a chanter without gaps over its drones
    HARP,         ///< plucked, rings long: kora, joropo and triple harps
    SLIDEGUITAR,  ///< a string under a bottle neck
    OVERTONE,     ///< an overtone flute: fujara
    ALPHORN,      ///< a soft horn on natural tones
    BAMBOO,       ///< a slapped tube: a thump with a pitch
    PLANK,        ///< a wooden bar with a pitch
    COUNT         ///< how many
};

/** @brief A melodic instrument. */
struct InstSpec
{
    std::string m_name;                     ///< what the stations call it
    VoiceE       m_kind = VoiceE::PLUCKED;    ///< how it sounds
    float       m_level = 1.0f;             ///< loudness
    float       m_bright = 0.5f;            ///< a pluck's noise colour 0..1, else the filter (Hz)
    float       m_decay = 0.99f;            ///< a string's loss a period, else the attack (ms)
    float       m_extra = 0.0f;             ///< a string's octave partial, else detune, formant share or bend
    float       m_tremolo = 0.0f;           ///< seconds between tremolo strokes (0: none)
    float       m_buzz = 0.0f;              ///< the rattle of an mbira's shells or a marimba's membranes 0..1
    float       m_drone = 0.0f;             ///< drone strings that sound on the key's root while it plays 0..1
};

/** @brief How a struck thing sounds. */
enum class HitE
{
    SKIN,     ///< a drum: a pitch and a slap
    CLAP,     ///< hands
    METAL,    ///< triangle, bell, cymbal
    SCRAPE,   ///< rubboard, gourd scraper
    SHAKE,    ///< shaker, brush
    WOOD,     ///< claves, rim, block
    GONG,     ///< a small gong: inharmonic, beating
    COUNT     ///< how many
};

/** @brief A percussion instrument. */
struct Drum
{
    std::string m_name;                  ///< what the stations call it
    HitE        m_kind = HitE::SKIN;     ///< what it is
    float       m_f = 100.0f;            ///< pitch (Hz)
    float       m_bend = 0.0f;           ///< a skin's pitch drop, a scraper's rasp rate (Hz)
    float       m_decay = 10.0f;         ///< the pitch's decay
    float       m_tone = 1.0f;           ///< the pitch's share
    float       m_noiseF = 1000.0f;      ///< the noise band (Hz)
    float       m_noise = 0.0f;          ///< the noise's share
    float       m_noiseDecay = 40.0f;    ///< its decay
};

/** @brief One lane of hand percussion. */
struct Lane
{
    Drum        m_drum;           ///< the instrument
    float       m_level = 0.0f;   ///< loudness (0: the lane is empty)
    float       m_pan = 0.0f;     ///< -1 left .. 1 right
    std::string m_pattern[2];     ///< the two sets
};

/** @brief A part that plays the chords on a local instrument. */
struct Comp
{
    int         m_inst = -1;        ///< instrument (-1: no part)
    int         m_midi = 55;        ///< where the key's root lies
    float       m_level = 0.0f;     ///< loudness
    float       m_strum = 0.012f;   ///< seconds between two strings of a stroke
    float       m_pan = 0.0f;       ///< where it stands
    std::string m_pattern[2];       ///< the two sets
};

/** @brief How the second melodic voice joins. */
enum class SecondE
{
    NONE,     ///< there is none
    THIRDS,   ///< a third below the lead
    ANSWER    ///< takes every other bar: call and response
};

/** @brief The machine drums. */
enum class DrumPartE
{
    KICK,      ///< bass drum
    SNARE,     ///< snare or clap
    HAT,       ///< closed hi-hat
    OPENHAT,   ///< open hi-hat
    RIDE,      ///< ride cymbal
    TOM,       ///< tom
    CRASH,     ///< crash cymbal at the start of a part
    COUNT      ///< how many
};

/** @brief The electronic pitched parts. */
enum class SynthPartE
{
    BASS,    ///< synth bass
    ARP,     ///< arpeggio
    PAD,     ///< pad
    STAB,    ///< chord stabs
    SYNTH,   ///< the electronic lead
    COUNT    ///< how many
};

// The kinds of each electronic part, in the order of their names in the data.
/** @brief The bass drums. */
enum class KickE
{
    HOUSE,   ///< house
    NINE,   ///< nine
    EIGHT,   ///< eight
    EIGHTIES,   ///< eighties
    HARD,   ///< hard
    BREAK,   ///< break
    SOFT,   ///< soft
};
/** @brief The snares. */
enum class SnareE
{
    CLAP,   ///< clap
    GATED,   ///< gated
    SNAP,   ///< snap
    BREAK,   ///< break
    RIM,   ///< rim
    NOISE,   ///< noise
};
/** @brief The synth basses. */
enum class SBassE
{
    OCTAVE,   ///< octave
    ROLL,   ///< roll
    ACID,   ///< acid
    REESE,   ///< reese
    SUB,   ///< sub
    EIGHT,   ///< eight
    LOG,   ///< log
    FM,   ///< fm
    SQUARE,   ///< square
    DRIVE,   ///< drive
};
/** @brief The arpeggios. */
enum class SArpE
{
    PLUCK,   ///< pluck
    PULSE,   ///< pulse
    TRACKER,   ///< tracker
    GLASS,   ///< glass
    SQUELCH,   ///< squelch
};
/** @brief The pads. */
enum class SPadE
{
    SAW,   ///< saw
    PWM,   ///< pwm
    CHOIR,   ///< choir
    STRINGS,   ///< strings
    ORGAN,   ///< organ
};
/** @brief The stabs. */
enum class StabE
{
    RAVE,   ///< rave
    HOUSEPIANO,   ///< housepiano
    BRASS,   ///< brass
    ORGAN,   ///< organ
    FILTER,   ///< filter
};
/** @brief The synth leads. */
enum class SLeadE
{
    SUPER,   ///< super
    SQUARE,   ///< square
    SYNC,   ///< sync
    WHISTLE,   ///< whistle
    BRASS,   ///< brass
};
/** @brief Which line keeps the car going: it has an onset in (nearly) every eighth and runs through every part. */
enum class MotorE
{
    NONE,   ///< none: only the old stations may
    ARP,    ///< the arpeggio
    HAT,    ///< the hi-hat
    BASS    ///< the sequenced bass
};

/** @brief A machine drum of a station. */
struct MachineDef
{
    int         m_type = 0;       ///< KickE or SnareE (else unused)
    float       m_level = 0.0f;   ///< loudness (0: none)
    std::string m_pattern[2];     ///< the two sets (crash: none)
};

/** @brief An electronic pitched part of a station. */
struct SynthDef
{
    int         m_type = 0;       ///< its kind
    float       m_level = 0.0f;   ///< loudness (0: none)
    int         m_midi = 60;      ///< where the key's root lies
    std::string m_pattern[2];     ///< the two sets (pad: the gate, may be empty; synth: none)
};

/** @brief The order of a station's parts. */
enum class OrderE
{
    CLASSIC,   ///< the old stations' two orders, 36 to 44 bars, with no breakdown
    CLUB,      ///< intro, theme, lift, breakdown, rise, drop, second theme, outro
    SONG,      ///< verses and choruses
    BREAKS,    ///< the drop early
    SLOW,      ///< for the slow ones
    COUNT      ///< how many
};

/** @brief A chord: its root in semitones above the key and its tones above the root. */
struct Chord
{
    int m_root = 0;                     ///< root
    int m_tone[4] = { 0, 4, 7, 12 };    ///< root, third, fifth, octave or seventh
    int m_count = 3;                    ///< tones that differ (arpeggios cycle these)
};

/** @brief A station of the band. */
struct StationDef
{
    std::string m_key;                      ///< the word of radio.txt
    std::string m_name;                     ///< on the radio
    AreaE       m_area = AreaE::GENRE;      ///< its group
    float       m_bpmMin = 100.0f;          ///< slowest
    float       m_bpmMax = 110.0f;          ///< fastest
    int         m_stepsPerBeat = 4;         ///< steps in one beat of the tempo
    int         m_bar[2] = { 16, 16 };      ///< steps a bar, for each of the two sets
    float       m_swing = 0.0f;             ///< the off steps' delay
    int         m_keyLo = -5;               ///< lowest transposition
    int         m_keyHi = 6;                ///< highest
    int         m_lift = 0;                 ///< semitones the key goes up from the last drop on
    OrderE      m_order = OrderE::CLUB;     ///< the order of its parts
    MotorE      m_motor = MotorE::NONE;     ///< the line that never stops (found when the station is read)
    bool        m_classicTune = false;      ///< tunes from rhythms as the old stations write them
    std::vector<std::vector<float>> m_scales;   ///< semitones above the key, quarter tones allowed
    std::vector<std::vector<Chord>> m_progs;    ///< progressions
    int         m_barsPerChord = 1;             ///< bars a chord lasts

    int         m_lead = -1;                ///< the local lead (-1: none)
    int         m_leadMidi = 64;            ///< where its tonic lies
    float       m_leadLevel = 0.12f;        ///< loudness
    float       m_grace = 0.0f;             ///< chance of sliding into a note
    std::vector<std::string> m_leadIn;      ///< the parts the local lead is kept for (empty: every part with a tune)
    float       m_slide = 1.0f;             ///< from how many semitones below
    int         m_second = -1;              ///< the second voice
    SecondE     m_secondMode = SecondE::NONE;   ///< and how it joins
    float       m_secondLevel = 0.07f;          ///< its loudness
    std::string m_rhythm[2][3];                 ///< classic tunes' rhythms: x a note, - held, . rest
    std::vector<std::string> m_motifs;          ///< one-bar rhythms for the tune (none: made up)
    std::vector<std::string> m_hooks;           ///< one-bar rhythms for the hook (none: made up)

    Comp        m_comp[2];                  ///< the local chord parts
    int         m_bass = -1;                ///< the local bass (-1: none)
    float       m_bassLevel = 0.3f;         ///< loudness
    std::string m_bassPattern[2];           ///< its two sets
    std::array<Lane, 6> m_lanes;            ///< the hand percussion
    float       m_droneLevel = 0.0f;        ///< the drone's loudness (0: none)

    std::array<MachineDef, static_cast<size_t>( DrumPartE::COUNT )> m_machine;   ///< the drum machine
    std::array<SynthDef, static_cast<size_t>( SynthPartE::COUNT )> m_synth;     ///< the electronic parts
    float       m_pump = 0.0f;              ///< side chain 0..1
    float       m_crush = 0.0f;             ///< 8-bit colour on arpeggio and hats 0..1
    float       m_drive = 0.0f;             ///< saturation of the sum 0..1
    float       m_vinyl = 0.0f;             ///< crackle 0..1

    float       m_reverb = 0.25f;           ///< reverb send
    float       m_echo = 0.1f;              ///< echo send
    int         m_echoSteps = 3;            ///< steps between echoes
    float       m_trim = 1.0f;              ///< overall level
};

/** @brief Everything read from data/stations/. */
struct StationBank
{
    std::vector<InstSpec>    m_insts;       ///< melodic instruments
    std::vector<Drum>        m_drums;       ///< percussion instruments
    std::vector<StationDef>  m_stations;    ///< in the order of their numbers, behind the classic ones
    std::vector<std::string> m_errors;      ///< the lines left out, and why
    int                      m_drone = -1;  ///< the instrument called DRONE
};

/**
 * @brief The table, read on first use and again after reloadData(). Main thread only.
 *
 * @return it
 */
const StationBank &stationBank();

/**
 * @brief The table as it was last read: never reads anything once there is one, for the audio thread.
 *
 * @return it
 */
const StationBank &stationBankNow();

/**
 * @brief Reads station files given as text (for the tests); nothing is kept.
 *
 * @param[in] texts  the files' contents, the instruments first
 *
 * @return what they hold
 */
StationBank parseStations( const std::vector<std::string> &texts );

/**
 * @brief An area's name, upper case English.
 * @param[in] area  it
 * @return its name
 */
const char *radioAreaName( AreaE area );

/**
 * @brief Where a station is at home.
 * @param[in] station  0..stationCount()-1
 * @return its area
 */
AreaE stationArea( int station );

/**
 * @brief The first station of the next or the last area that has one.
 *
 * @param[in] station  where to start from (-1: AUTO)
 *
 * @param[in] dir      +1 the next area, -1 the one before
 *
 * @return a station
 */
int areaJump( int station, int dir );

}   // namespace sunstreak
