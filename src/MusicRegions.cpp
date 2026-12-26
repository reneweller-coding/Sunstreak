/**
 * @file MusicRegions.cpp
 * @brief The band of the regional stations: it composes, arranges and mixes what data/stations/ describes.
 *
 * @author Rene Weller
 */
#include "MusicRegions.h"

#include "BandDsp.h"
#include "Music.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>

namespace sunstreak
{

namespace
{

using namespace dsp;
using band::decayed;
using band::Dt;

constexpr int StringLength = 4096;   ///< samples in a plucked string's delay line

/** @brief What a part of the arrangement holds. */
enum PartE : int
{
    P_LEAD = 1,       ///< the local lead
    P_SECOND = 2,     ///< its second voice
    P_COMP = 4,       ///< the first local chord part
    P_COMP2 = 8,      ///< the second
    P_BASS = 16,      ///< the bass
    P_PERC = 32,      ///< the hand percussion
    P_LIGHT = 64,     ///< only its first two lanes
    P_DRONE = 128,    ///< the drone
    P_KICK = 256,     ///< bass drum
    P_SNARE = 512,    ///< snare and toms
    P_HATS = 1024,    ///< cymbals
    P_ARP = 2048,     ///< arpeggio
    P_PAD = 4096,     ///< pad
    P_STAB = 8192,    ///< stabs
    P_SYNTH = 16384,  ///< the synth lead
    P_RISE = 32768,   ///< the build towards the drop
    P_DROP = 65536    ///< the drop: the leads an octave apart
};

constexpr int Groove = P_COMP | P_COMP2 | P_BASS | P_PERC | P_DRONE;   ///< the old stations' everything but the tunes
constexpr int Drums = P_KICK | P_SNARE | P_HATS;                       ///< the drum machine
constexpr int Band = Drums | P_BASS | P_ARP | P_PERC | P_DRONE;        ///< the dance stations' ground

/** @brief A part as the orders write it. */
struct Plan
{
    const char *m_name;    ///< what it is
    int         m_bars;    ///< length (0 ends the order)
    int         m_parts;   ///< what plays
    int         m_tune;    ///< tune A, B or the hook (2)
    float       m_open;    ///< how wide the filters stand
};

/** @brief The old stations' two orders. */
const Plan Classic[2][10] = {
    { { "INTRO", 4, P_COMP | P_LIGHT | P_DRONE, 0, 1 },
      { "GROOVE", 4, Groove, 0, 1 },
      { "THEME", 8, Groove | P_LEAD, 0, 1 },
      { "THEME", 8, Groove | P_LEAD | P_SECOND, 1, 1 },
      { "BREAK", 4, P_COMP2 | P_BASS | P_PERC | P_DRONE, 0, 1 },
      { "THEME", 8, Groove | P_LEAD | P_SECOND, 0, 1 },
      { "THEME", 8, Groove | P_LEAD, 1, 1 } },
    { { "INTRO", 4, P_LEAD | P_COMP | P_LIGHT | P_DRONE, 0, 1 },
      { "THEME", 8, Groove | P_LEAD, 0, 1 },
      { "THEME", 8, Groove | P_LEAD | P_SECOND, 1, 1 },
      { "BREAK", 4, P_BASS | P_PERC | P_COMP2, 0, 1 },
      { "THEME", 8, Groove | P_LEAD | P_SECOND, 0, 1 },
      { "THEME", 8, Groove | P_LEAD, 1, 1 } },
};

/** @brief The dance stations' orders, by OrderE from CLUB on. */
const Plan Orders[4][10] = {
    {   // CLUB
        { "INTRO", 8, P_KICK | P_HATS | P_BASS | P_PERC, 0, 0.35f },
        { "THEME", 8, Band | P_PAD | P_LEAD, 0, 0.75f },
        { "LIFT", 8, Band | P_PAD | P_STAB | P_COMP | P_SYNTH, 1, 0.9f },
        { "BREAKDOWN", 8, P_PAD | P_ARP | P_COMP | P_DRONE | P_LEAD, 0, 0.55f },
        { "RISE", 4, P_PAD | P_ARP | P_RISE, 0, 0.2f },
        { "DROP", 8, Band | P_PAD | P_STAB | P_COMP | P_LEAD | P_SYNTH | P_DROP, 2, 1.0f },
        { "SECOND", 8, Band | P_STAB | P_COMP2 | P_LEAD | P_SECOND, 1, 0.9f },
        { "OUTRO", 4, P_KICK | P_HATS | P_BASS | P_ARP | P_PAD, 0, 0.7f } },
    {   // SONG
        { "INTRO", 4, P_KICK | P_HATS | P_BASS | P_ARP, 0, 0.4f },
        { "THEME", 8, Band | P_PAD | P_LEAD, 0, 0.75f },
        { "CHORUS", 8, Band | P_PAD | P_STAB | P_COMP | P_SYNTH, 2, 1.0f },
        { "THEME", 8, Band | P_PAD | P_COMP2 | P_LEAD | P_SECOND, 1, 0.8f },
        { "CHORUS", 8, Band | P_PAD | P_STAB | P_COMP | P_SYNTH, 2, 1.0f },
        { "BREAKDOWN", 8, P_PAD | P_ARP | P_COMP | P_DRONE | P_LEAD, 0, 0.55f },
        { "RISE", 4, P_PAD | P_ARP | P_RISE, 0, 0.2f },
        { "DROP", 8, Band | P_PAD | P_STAB | P_COMP | P_LEAD | P_SYNTH | P_DROP, 2, 1.0f },
        { "OUTRO", 4, P_KICK | P_HATS | P_BASS | P_ARP | P_PAD, 0, 0.7f } },
    {   // BREAKS
        { "INTRO", 8, P_KICK | P_SNARE | P_HATS | P_BASS | P_PERC, 0, 0.45f },
        { "CHORUS", 8, Band | P_STAB | P_SYNTH, 2, 1.0f },
        { "THEME", 8, Band | P_PAD | P_COMP | P_LEAD, 0, 0.8f },
        { "BREAKDOWN", 8, P_PAD | P_ARP | P_COMP | P_DRONE | P_LEAD, 0, 0.55f },
        { "RISE", 4, P_PAD | P_ARP | P_RISE, 0, 0.2f },
        { "DROP", 8, Band | P_PAD | P_STAB | P_COMP | P_LEAD | P_SYNTH | P_DROP, 2, 1.0f },
        { "SECOND", 8, Band | P_STAB | P_COMP2 | P_LEAD | P_SECOND, 1, 0.9f },
        { "OUTRO", 4, P_KICK | P_HATS | P_BASS | P_ARP | P_PAD, 0, 0.7f } },
    {   // SLOW
        { "INTRO", 8, P_KICK | P_HATS | P_BASS | P_PAD, 0, 0.4f },
        { "THEME", 8, Band | P_PAD | P_COMP | P_LEAD, 0, 0.75f },
        { "CHORUS", 8, Band | P_PAD | P_STAB | P_SYNTH, 2, 0.9f },
        { "BREAKDOWN", 4, P_PAD | P_ARP | P_COMP | P_DRONE | P_LEAD, 1, 0.55f },
        { "RISE", 4, P_PAD | P_ARP | P_RISE, 0, 0.3f },
        { "DROP", 8, Band | P_PAD | P_STAB | P_COMP | P_LEAD | P_SYNTH | P_DROP, 2, 1.0f },
        { "OUTRO", 8, P_KICK | P_HATS | P_BASS | P_ARP | P_PAD, 0, 0.7f } },
};

/**
 * @brief A pattern's character on a step.
 *
 * @param[in] p     the pattern (may be empty)
 *
 * @param[in] step  steps since its start
 *
 * @return it, or '.'
 */
char at( const std::string &p, long step )
{
    return p.empty() ? '.' : p[static_cast<size_t>( step ) % p.size()];
}

/**
 * @brief A drum's digit as a velocity.
 * @param[in] k  the letter
 * @return 0..1
 */
float digit( char k )
{
    return k >= '1' && k <= '9' ? static_cast<float>( k - '0' ) / 9.0f : 0.0f;
}

/**
 * @brief A one-bar rhythm made up: three to six notes, the strong places likelier.
 *
 * @param[in,out] r       numbers
 *
 * @param[in]     bar     steps
 *
 * @param[in]     beat    steps a beat
 *
 * @param[in]     offbeat how much the places between the beats are liked (the hook's are)
 *
 * @return x and .
 */
std::string madeRhythm( Rng &r, int bar, int beat, float offbeat )
{
    std::string out( static_cast<size_t>( bar ), '.' );
    const int   want = std::min( bar / 2, r.rangeInt( 3, 6 ) );
    int         have = 0;
    if ( r.chance( 0.8f ) )
    {
        out[0] = 'x';
        ++have;
    }
    const int half = std::max( 1, beat / 2 );
    for ( int tries = 0; tries < 200 && have < want; ++tries )
    {
        const int s = r.rangeInt( 0, bar - 2 );
        const float like = s % beat == 0 ? 0.5f : s % half == 0 ? offbeat : 0.12f;
        if ( !r.chance( like ) || out[static_cast<size_t>( s )] == 'x' ) continue;
        if ( ( s > 0 && out[static_cast<size_t>( s - 1 )] == 'x' && !r.chance( 0.2f ) ) || out[static_cast<size_t>( s + 1 )] == 'x' ) continue;
        out[static_cast<size_t>( s )] = 'x';
        ++have;
    }
    if ( have == 0 ) out[0] = 'x';
    return out;
}

/**
 * @brief Writes a bar of notes into a tune: each held until the next, at most two beats.
 *
 * @param[out] out     the tune
 *
 * @param[in]  from    where the bar starts
 *
 * @param[in]  rhythm  where the notes are
 *
 * @param[in]  degree  their degrees, in order
 *
 * @param[in]  beat    steps a beat
 */
void writeBar( int8_t *out, int from, const std::string &rhythm, const std::vector<int> &degree, int beat )
{
    size_t n = 0;
    int    held = 0;
    for ( size_t s = 0; s < rhythm.size(); ++s )
    {
        int8_t &o = out[from + static_cast<int>( s )];
        if ( rhythm[s] == 'x' && n < degree.size() )
        {
            o = static_cast<int8_t>( degree[n++] );
            held = 2 * beat - 1;
        }
        else if ( held > 0 && rhythm[s] != '.' )
        {
            o = -2;
            --held;
        }
        else if ( held > 0 && n > 0 )
        {   // A dot inside a phrase still rings for a beat, then there is room.
            o = held >= beat ? int8_t{ -2 } : int8_t{ -1 };
            --held;
        }
        else
            o = -1;
    }
}

}   // namespace

const char *regionStationName( int index )
{
    const StationBank &bank = stationBankNow();
    return index >= 0 && index < static_cast<int>( bank.m_stations.size() ) ? bank.m_stations[static_cast<size_t>( index )].m_name.c_str()
                                                                            : "";
}

int stationCount()
{
    return ClassicStations + static_cast<int>( stationBank().m_stations.size() );
}

std::vector<float> renderStation( uint64_t seed, int station, float seconds, unsigned stems, std::string *log, float drive )
{
    auto synth = std::make_unique<MusicSynth>();
    synth->setMood( 0.0f, drive );
    synth->regionBand().startMood( drive );
    synth->regionBand().m_stems = stems;
    synth->regionBand().m_log = log;
    synth->request( seed, station );
    const size_t       frames = static_cast<size_t>( seconds * SampleRate );
    std::vector<float> out( frames * 2 );
    for ( size_t i = 0; i < frames; ++i ) synth->tick( out[i * 2], out[i * 2 + 1] );
    return out;
}

RegionBand::RegionBand()
{
    for ( Voice &v : m_voices ) v.m_string.assign( StringLength, 0.0f );
    m_bank = &stationBank();
    if ( !m_bank->m_stations.empty() ) m_style = &m_bank->m_stations[0];
}

float RegionBand::semitones( int degree ) const
{
    const int oct = degree >= 0 ? degree / m_scaleN : -( ( -degree + m_scaleN - 1 ) / m_scaleN );
    return m_scaleSteps[static_cast<size_t>( degree - oct * m_scaleN )] + 12.0f * static_cast<float>( oct );
}

float RegionBand::tonic( int midi ) const
{
    // The old stations keep their parts where they wrote them; the newer ones play in one key, and a line's note only
    // says in which octave.
    return static_cast<float>( m_style->m_classicTune ? midi : 12 * ( ( midi + 5 ) / 12 ) );
}

float RegionBand::armRoll( char k, Roll &roll ) const
{
    const char up = k >= 'a' && k <= 'z' ? static_cast<char>( k - 'a' + 'A' ) : k;
    const int  strokes = up == 'D' ? 2 : up == 'T' ? 3 : up == 'Q' ? 4 : 0;
    if ( !strokes ) return 0.0f;
    roll.m_left = strokes - 1;
    roll.m_every = roll.m_wait = static_cast<float>( m_stepLen ) / static_cast<float>( strokes );
    roll.m_vel = up == k ? 0.8f : 0.45f;
    return roll.m_vel;
}

void RegionBand::strikeLane( int lane, float vel, bool open )
{
    Hit &h = m_hits[static_cast<size_t>( lane )];
    h.m_t = 0.0f;
    h.m_vel = vel * ( 0.9f + 0.2f * m_human.uniform() );
    h.m_open = open;
    for ( float &ph : h.m_ph ) ph = 0.0f;
}

float RegionBand::droneHz() const
{
    return mtof( 45.0f + std::fmod( static_cast<float>( m_key ) + 3.0f + 24.0f, 12.0f ) );   // the key's root from A2 up
}

float RegionBand::folded( int root ) const
{
    const int x = ( ( m_key + root ) % 12 + 12 ) % 12;
    return static_cast<float>( x > 6 ? x - 12 : x );
}

int RegionBand::snap( int degree ) const
{
    const Chord &c = m_style->m_progs[static_cast<size_t>( m_prog )][static_cast<size_t>( m_chord )];
    const int    tones = m_style->m_classicTune ? 3 : c.m_count;
    for ( int d : { 0, -1, 1, -2, 2 } )
    {
        const float semis = semitones( degree + d ) - static_cast<float>( c.m_root );
        const float pc = std::fmod( semis + 48.0f, 12.0f );
        for ( int i = 0; i < tones; ++i )
            if ( std::abs( pc - static_cast<float>( c.m_tone[i] % 12 ) ) < 0.6f ) return degree + d;
    }
    return degree;
}

void RegionBand::composeClassic( Rng &r, int8_t *out, int high )
{
    const StationDef &st = *m_style;
    const int         bar = m_barSteps;
    const int         n = m_scaleN;
    const int         first = r.rangeInt( 0, 1 );
    const int         shift = r.chance( 0.5f ) ? 1 : -1;
    int               deg = r.rangeInt( 0, high / 2 + 1 );
    for ( int b = 0; b < 4; ++b )
    {
        const std::string &rhythm = st.m_rhythm[m_variant][b == 3 ? 2 : b == 1 ? 1 - first : first];
        for ( int s = 0; s < bar; ++s )
        {
            const int  i = b * bar + s;
            const char c = rhythm[static_cast<size_t>( s )];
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

void RegionBand::composeMotif( Rng &r, int8_t *out )
{
    const StationDef &st = *m_style;
    const int         bar = m_barSteps, beat = st.m_stepsPerBeat, n = m_scaleN;
    const int         high = n >= 7 ? n + 3 : n + 2;   // at most about an octave and a fourth
    auto              rhythm = [&]()
    {
        return st.m_motifs.empty() ? madeRhythm( r, bar, beat, 0.3f )
                                   : st.m_motifs[static_cast<size_t>( r.rangeInt( 0, static_cast<int>( st.m_motifs.size() ) - 1 ) )];
    };
    auto count = []( const std::string &s ) { return static_cast<int>( std::count( s.begin(), s.end(), 'x' ) ); };
    int  last = 0;
    auto walk = [&]( int &deg )
    {
        // Steps mostly; after a leap a step back.
        int move;
        if ( std::abs( last ) >= 3 )
            move = last > 0 ? -1 : 1;
        else
        {
            const float p = r.uniform();
            move = p < 0.55f ? 1 : p < 0.80f ? 2 : p < 0.90f ? 0 : p < 0.96f ? 3 : 4;
            if ( r.chance( 0.5f ) ) move = -move;
        }
        if ( deg + move < 0 || deg + move > high ) move = -move;
        deg = std::clamp( deg + move, 0, high );
        last = move;
        return deg;
    };
    // The motif.
    const std::string motif = rhythm();
    static const int  Starts[3] = { 0, 2, 4 };
    int               deg = std::min( high, Starts[r.rangeInt( 0, 2 )] + ( r.chance( 0.3f ) ? n - 4 : 0 ) );
    std::vector<int>  head;
    for ( int i = 0; i < count( motif ); ++i ) head.push_back( i == 0 ? deg : walk( deg ) );
    writeBar( out, 0, motif, head, beat );
    // The answer: the same beginning, another end that stays open.
    std::string other = rhythm();
    std::string answer = motif.substr( 0, static_cast<size_t>( bar / 2 ) ) + other.substr( static_cast<size_t>( bar / 2 ) );
    if ( count( answer ) == 0 ) answer = motif;
    std::vector<int> reply;
    for ( int i = 0; i < count( answer ); ++i )
        reply.push_back( i < count( motif.substr( 0, static_cast<size_t>( bar / 2 ) ) ) ? head[static_cast<size_t>( i )] : walk( deg ) );
    deg = r.chance( 0.6f ) ? std::min( high, 4 ) : 1;
    reply.back() = deg;
    writeBar( out, bar, answer, reply, beat );
    // The motif moved.
    const int        shift = r.chance( 0.6f ) ? 1 : ( r.chance( 0.5f ) ? 2 : -1 );
    std::vector<int> moved;
    for ( int d : head ) moved.push_back( std::clamp( d + shift, 0, high ) );
    writeBar( out, 2 * bar, motif, moved, beat );
    // The cadence: the motif's head, a step from above or below, home and held.
    std::string cadence( static_cast<size_t>( bar ), '-' );
    for ( int s = 0; s < bar / 2; ++s ) cadence[static_cast<size_t>( s )] = motif[static_cast<size_t>( s )] == 'x' ? 'x' : '-';
    cadence[static_cast<size_t>( bar / 2 )] = 'x';
    for ( int s = bar - std::max( 1, beat ); s < bar; ++s ) cadence[static_cast<size_t>( s )] = '.';
    std::vector<int> close;
    const int        heads = count( cadence ) - 1;
    for ( int i = 0; i < heads; ++i ) close.push_back( head[static_cast<size_t>( std::min<int>( i, static_cast<int>( head.size() ) - 1 ) )] );
    const int home = !close.empty() && close.back() > n / 2 + 1 && n <= high ? n : 0;
    if ( !close.empty() ) close.back() = home + ( home == 0 || r.chance( 0.5f ) ? 1 : -1 );
    close.push_back( home );
    writeBar( out, 3 * bar, cadence, close, beat );
    // (The last note rings to the end of the cadence, not only two beats.)
    for ( int s = bar / 2 + 1; s < bar - std::max( 1, beat ); ++s ) out[3 * bar + s] = -2;
}

void RegionBand::composeHook( Rng &r, int8_t *out )
{
    const StationDef &st = *m_style;
    const int         bar = m_barSteps, beat = st.m_stepsPerBeat, n = m_scaleN;
    std::string       rhythm = st.m_hooks.empty()
                                   ? madeRhythm( r, bar, beat, 0.6f )
                                   : st.m_hooks[static_cast<size_t>( r.rangeInt( 0, static_cast<int>( st.m_hooks.size() ) - 1 ) )];
    // Room to breathe: the last beat stays free where the rhythm was made up.
    if ( st.m_hooks.empty() )
        for ( int s = bar - beat; s < bar; ++s ) rhythm[static_cast<size_t>( s )] = '.';
    const int        count = static_cast<int>( std::count( rhythm.begin(), rhythm.end(), 'x' ) );
    static const int Starts[3] = { 4, 2, 0 };
    int              deg = std::min( n + 1, Starts[r.rangeInt( 0, 2 )] + ( r.chance( 0.35f ) ? 2 : 0 ) );
    std::vector<int> line;
    for ( int i = 0; i < count; ++i )
    {
        if ( i > 0 )
        {   // Small steps, and a note struck twice sticks.
            const float p = r.uniform();
            int         move = p < 0.25f ? 0 : p < 0.55f ? -1 : p < 0.8f ? 1 : p < 0.9f ? 2 : -2;
            if ( deg + move < 0 || deg + move > n + 1 ) move = -move;
            deg = std::clamp( deg + move, 0, n + 1 );
        }
        line.push_back( deg );
    }
    writeBar( out, 0, rhythm, line, beat );
    std::vector<int> end = line;
    if ( !end.empty() )
    {
        end.back() = 0;
        if ( end.size() > 2 ) end[end.size() - 2] = r.chance( 0.5f ) ? 1 : std::min( n + 1, end[end.size() - 2] + 2 );
    }
    writeBar( out, bar, rhythm, end, beat );
}

void RegionBand::start( uint64_t seed, int index )
{
    m_bank = &stationBankNow();
    m_step = -1;
    m_clock = 1e9;
    m_samples = 0;
    m_section = nullptr;
    m_notes = m_notesOut = 0;
    m_gap = 1.0f;
    m_gapNow = false;
    m_click = 0.0f;
    for ( float &h : m_heldCrush ) h = 0.0f;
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
    if ( m_bank->m_stations.empty() )
    {
        m_style = nullptr;
        return;
    }
    index = std::clamp( index, 0, static_cast<int>( m_bank->m_stations.size() ) - 1 );
    m_style = &m_bank->m_stations[static_cast<size_t>( index )];
    const StationDef &st = *m_style;
    Rng               r( seed * 2654435761ull + 91 + static_cast<uint64_t>( index ) );
    m_variant = r.rangeInt( 0, 1 );
    m_barSteps = st.m_bar[m_variant];
    m_bpm = std::round( r.range( st.m_bpmMin, st.m_bpmMax ) );
    m_stepLen = static_cast<double>( SampleRate ) * 60.0 / static_cast<double>( m_bpm ) / st.m_stepsPerBeat;
    m_key = m_keyHome = r.rangeInt( st.m_keyLo, st.m_keyHi );
    m_scale = r.rangeInt( 0, static_cast<int>( st.m_scales.size() ) - 1 );
    m_prog = r.rangeInt( 0, static_cast<int>( st.m_progs.size() ) - 1 );
    const std::vector<float> &scale = st.m_scales[static_cast<size_t>( m_scale )];
    m_scaleN = static_cast<int>( scale.size() );
    std::copy( scale.begin(), scale.end(), m_scaleSteps.begin() );
    m_chord = 0;
    const Plan *plan = st.m_order == OrderE::CLASSIC ? Classic[r.rangeInt( 0, 1 )]
                                                     : Orders[static_cast<int>( st.m_order ) - 1];
    m_sectionCount = 0;
    m_totalBars = 0;
    for ( int i = 0; i < 10 && plan[i].m_bars > 0; ++i )
    {
        m_sections[static_cast<size_t>( m_sectionCount++ )] = Section{ plan[i].m_name, plan[i].m_bars, plan[i].m_parts, plan[i].m_tune, plan[i].m_open };
        m_totalBars += plan[i].m_bars;
    }
    const int n = m_scaleN;
    if ( st.m_classicTune )
    {
        composeClassic( r, m_melody[0], n + 2 );
        composeClassic( r, m_melody[1], n + 4 );
    }
    else
    {
        composeMotif( r, m_melody[0] );
        composeMotif( r, m_melody[1] );
    }
    composeHook( r, m_melody[2] );
    for ( Roll &roll : m_rolls ) roll = Roll{};
    for ( Roll &roll : m_drumRolls ) roll = Roll{};
    m_droneHz = droneHz();
    m_human = Rng( seed + 7 );
    m_kit.start( st, static_cast<uint32_t>( seed * 2246822519u + 5 ) );
    for ( int i = 0; i < 6; ++i )
        m_hits[static_cast<size_t>( i )].m_f.set( std::max( 100.0f, st.m_lanes[static_cast<size_t>( i )].m_drum.m_noiseF ), 1.1f );
    m_crackleF.set( 3200.0f, 0.7f );
    if ( m_log )
    {
        char line[160];
        std::snprintf( line, sizeof line, "track bpm %.0f beat %d bar %d swing %.3f key %d\nscale", m_bpm, st.m_stepsPerBeat, m_barSteps,
                       st.m_swing, m_key );
        *m_log += line;
        for ( int i = 0; i < n; ++i )
        {
            std::snprintf( line, sizeof line, " %.2f", std::fmod( m_scaleSteps[static_cast<size_t>( i )] + m_key + 60.0f, 12.0f ) );
            *m_log += line;
        }
        *m_log += "\n";
    }
}

int RegionBand::echoSamples() const
{
    return m_style ? static_cast<int>( m_stepLen * m_style->m_echoSteps ) : 1;
}

void RegionBand::logNote( const char *part, float midi, float hold )
{
    if ( !m_log ) return;
    char line[96];
    std::snprintf( line, sizeof line, "note %.4f %.3f %s %.2f\n", static_cast<double>( m_samples ) / SampleRate, hold, part, midi );
    *m_log += line;
}

void RegionBand::coreStep( const Section &sec, int barIn, int s )
{
    const StationDef &st = *m_style;
    const int         bar = m_barSteps, beat = st.m_stepsPerBeat, v = m_variant;
    const long        p = static_cast<long>( barIn ) * bar + s;
    const float       stepSec = static_cast<float>( m_stepLen ) / SampleRate;
    const Chord      &c = st.m_progs[static_cast<size_t>( m_prog )][static_cast<size_t>( m_chord )];
    auto machine = [&]( DrumPartE m ) -> const MachineDef & { return st.m_machine[static_cast<size_t>( m )]; };
    auto part = [&]( SynthPartE m ) -> const SynthDef & { return st.m_synth[static_cast<size_t>( m )]; };
    auto strike = [&]( DrumPartE m, float vel, const char *name, float pitch = 0.0f )
    {
        if ( vel <= 0.0f || machine( m ).m_level <= 0.0f ) return;
        m_kit.strike( m, vel * machine( m ).m_level, pitch );
        if ( name ) logNote( name, 0.0f, 0.0f );
    };
    if ( sec.m_parts & P_RISE )
    {   // The roll that grows denser, and half a beat of nothing before the drop.
        const int every = barIn < 2 ? beat : barIn == 2 ? std::max( 1, beat / 2 ) : 1;
        if ( s % every == 0 )
            strike( DrumPartE::SNARE, 0.3f + 0.7f * static_cast<float>( p ) / static_cast<float>( sec.m_bars * bar ), "snare" );
        if ( p == 0 ) m_kit.rise( stepSec * static_cast<float>( sec.m_bars * bar ) );
        m_gapNow = barIn == sec.m_bars - 1 && s >= bar - std::max( 1, beat / 2 );
    }
    else
        m_gapNow = false;
    // A letter of the pattern: a stroke's strength, or a roll.
    auto stroke = [&]( DrumPartE m )
    {
        const char  k = at( machine( m ).m_pattern[v], p );
        const float roll = armRoll( k, m_drumRolls[static_cast<size_t>( m )] );
        return roll > 0.0f ? roll : digit( k );
    };
    const bool newer = st.m_order != OrderE::CLASSIC;
    if ( sec.m_parts & P_KICK ) strike( DrumPartE::KICK, stroke( DrumPartE::KICK ), "kick" );
    // The road goes on: no more than four bars pass without a kick to tap to.
    else if ( newer && s % beat == 0 && !m_gapNow && ( ( sec.m_parts & P_RISE ) || barIn >= 4 ) )
        strike( DrumPartE::KICK, 0.45f, "kick" );
    if ( sec.m_parts & P_SNARE )
    {
        strike( DrumPartE::SNARE, stroke( DrumPartE::SNARE ), "snare" );
        strike( DrumPartE::TOM, stroke( DrumPartE::TOM ), nullptr );
        // A small fill every four bars, a bigger one every eight.
        if ( barIn % 4 == 3 && s >= bar - beat )
        {
            if ( barIn % 8 == 7 )
                strike( DrumPartE::TOM, 0.7f, nullptr, 200.0f - 100.0f * static_cast<float>( s - ( bar - beat ) ) / static_cast<float>( beat ) );
            if ( s % 2 == 1 || barIn % 8 == 7 ) strike( DrumPartE::SNARE, 0.4f, "snare" );
        }
        if ( p == 0 ) strike( DrumPartE::CRASH, 1.0f, nullptr );
    }
    // Speed brings the hats forward and, from a third of it on, a second line of sixteenths between them.
    const float quick = newer ? 0.55f + 0.9f * m_driveNow : 1.0f;
    if ( sec.m_parts & P_HATS )
    {
        for ( DrumPartE m : { DrumPartE::HAT, DrumPartE::OPENHAT, DrumPartE::RIDE } )
        {
            const float vel = stroke( m ) * quick;
            strike( m, vel, m == DrumPartE::HAT ? "hat" : nullptr );
            if ( newer && m == DrumPartE::HAT && vel <= 0.0f && s % std::max( 1, beat / 4 ) == 0 )
                strike( m, 0.45f * std::clamp( ( m_driveNow - 0.35f ) * 1.8f, 0.0f, 1.0f ), "hat" );
        }
    }
    else if ( st.m_motor == MotorE::HAT && !m_gapNow )
        strike( DrumPartE::HAT, stroke( DrumPartE::HAT ) * 0.45f, "hat" );
    // Where the motor is the bass and the bass rests, quiet eighths carry on for it.
    if ( st.m_motor == MotorE::BASS && !( sec.m_parts & P_BASS ) && !m_gapNow && s % std::max( 1, beat / 2 ) == 0 )
    {
        const float level = machine( DrumPartE::HAT ).m_level > 0.0f ? machine( DrumPartE::HAT ).m_level : 0.6f;
        m_kit.strike( DrumPartE::HAT, 0.3f * level );
        logNote( "hat", 0.0f, 0.0f );
    }
    const float root = folded( c.m_root );
    if ( ( sec.m_parts & P_BASS ) && part( SynthPartE::BASS ).m_level > 0.0f )
    {
        const SynthDef    &d = part( SynthPartE::BASS );
        const std::string &pat = d.m_pattern[v];
        const char         k = at( pat, p );
        const bool         acid = d.m_type == static_cast<int>( SBassE::ACID );
        if ( k != '.' && k != '-' && k != '~' )
        {
            int length = 1;
            while ( length < bar && ( at( pat, p + length ) == '-' || at( pat, p + length ) == '~' ) ) ++length;
            const char  l = acid && k >= 'A' && k <= 'Z' ? static_cast<char>( k - 'A' + 'a' ) : k;
            float       semis = 0.0f;
            if ( l == 'o' ) semis = 12.0f;
            else if ( l == 'f' ) semis = 7.0f;
            else if ( l == 'F' ) semis = -5.0f;
            else if ( l == 't' ) semis = static_cast<float>( c.m_tone[1] );
            else if ( l == 's' ) semis = static_cast<float>( c.m_count > 3 ? c.m_tone[3] : 10 );
            // The key's root lies at the line's note; the bass stays above E1.
            float midi = tonic( d.m_midi ) + root;
            while ( midi < 28.0f ) midi += 12.0f;
            midi += semis;
            const bool  slide = p > 0 && at( pat, p - 1 ) == '~';
            const bool  tie = at( pat, p + length - 1 ) == '~';
            const float hold = stepSec * ( static_cast<float>( length ) - ( tie ? -0.3f : 0.22f ) );
            m_kit.bass( midi, hold, acid && k != l, slide );
            logNote( "bass", midi, hold );
        }
    }
    if ( part( SynthPartE::ARP ).m_level > 0.0f )
    {
        const SynthDef &d = part( SynthPartE::ARP );
        float           tone[4];
        for ( int i = 0; i < c.m_count; ++i ) tone[i] = tonic( d.m_midi ) + root + static_cast<float>( c.m_tone[i] );
        if ( d.m_type == static_cast<int>( SArpE::TRACKER ) ) m_kit.trackerChord( tone, c.m_count, 3.0f / stepSec );
        const char k = at( d.m_pattern[v], p );
        const bool  carries = st.m_motor == MotorE::ARP && !( sec.m_parts & P_ARP ) && !m_gapNow;
        if ( ( ( sec.m_parts & P_ARP ) || carries ) && k >= '0' && k <= '9' )
        {
            const int   i = k - '0';
            int         length = 1;
            while ( length < bar && at( d.m_pattern[v], p + length ) == '-' ) ++length;
            const float midi = tone[i % c.m_count] + 12.0f * static_cast<float>( i / c.m_count );
            const float hold = stepSec * ( static_cast<float>( length ) - 0.1f );
            m_kit.arp( midi, hold, ( s % beat == 0 ? 1.0f : 0.8f ) * ( carries ? 0.45f : 1.0f ) );
            logNote( "arp", midi, hold );
        }
    }
    if ( part( SynthPartE::PAD ).m_level > 0.0f )
    {
        const SynthDef &d = part( SynthPartE::PAD );
        if ( ( sec.m_parts & P_PAD ) && s == 0 )
        {
            float tone[4];
            for ( int i = 0; i < c.m_count; ++i ) tone[i] = tonic( d.m_midi ) + root + static_cast<float>( c.m_tone[i] );
            m_kit.pad( tone, c.m_count, stepSec * static_cast<float>( bar ) );
            for ( int i = 0; i < c.m_count; ++i ) logNote( "pad", tone[i], stepSec * static_cast<float>( bar ) );
        }
        m_kit.gate( d.m_pattern[v].empty() || at( d.m_pattern[v], p ) != '.' || ( sec.m_parts & P_KICK ) == 0 );
    }
    if ( ( sec.m_parts & P_STAB ) && part( SynthPartE::STAB ).m_level > 0.0f )
    {
        const SynthDef &d = part( SynthPartE::STAB );
        const char      k = at( d.m_pattern[v], p );
        if ( k == 'x' || k == 'X' )
        {
            int length = 1;
            while ( length < bar && at( d.m_pattern[v], p + length ) == '-' ) ++length;
            float tone[4];
            for ( int i = 0; i < c.m_count; ++i ) tone[i] = tonic( d.m_midi ) + root + static_cast<float>( c.m_tone[i] );
            const float hold = stepSec * ( static_cast<float>( length ) - 0.2f );
            m_kit.stab( tone, c.m_count, k == 'X' ? 1.0f : 0.8f, hold );
            for ( int i = 0; i < c.m_count; ++i ) logNote( "stab", tone[i], hold );
        }
    }
}

void RegionBand::localStep( const Section &sec, int barIn, int s )
{
    const StationDef &st = *m_style;
    const int         bar = m_barSteps;
    const float       stepSec = static_cast<float>( m_stepLen ) / SampleRate;
    const long        p = st.m_order == OrderE::CLASSIC ? m_step : static_cast<long>( barIn ) * bar + s;
    const auto       &prog = st.m_progs[static_cast<size_t>( m_prog )];
    const Chord      &c = prog[static_cast<size_t>( m_chord )];
    const Chord      &next = prog[( static_cast<size_t>( m_chord ) + 1 ) % prog.size()];

    // Percussion, with a fill at the end of a part.
    for ( int i = 0; i < 6; ++i )
    {
        const Lane &l = st.m_lanes[static_cast<size_t>( i )];
        if ( l.m_level <= 0.0f || !( sec.m_parts & ( i < 2 ? P_PERC | P_LIGHT : P_PERC ) ) ) continue;
        const char  k = at( l.m_pattern[m_variant], p );
        const float roll = armRoll( k, m_rolls[static_cast<size_t>( i )] );
        float       v = roll > 0.0f ? roll : k == 'o' ? 0.8f : digit( k );
        if ( i == 1 && m_lastBar && ( sec.m_parts & P_PERC ) && s >= bar - bar / 4 && ( s % 2 == 0 || bar <= 12 ) )
            v = std::max( v, 0.4f + 0.55f * static_cast<float>( s - ( bar - bar / 4 ) ) / static_cast<float>( bar / 4 ) );
        if ( v <= 0.0f ) continue;
        strikeLane( i, v, k == 'o' );
        logNote( "perc", 0.0f, 0.0f );
    }

    // The chord parts.
    for ( int part = 0; part < 2; ++part )
    {
        const Comp &cp = st.m_comp[part];
        if ( cp.m_inst < 0 || !( sec.m_parts & ( part == 0 ? P_COMP : P_COMP2 ) ) ) continue;
        const std::string &pat = cp.m_pattern[m_variant];
        const char         k = at( pat, p );
        if ( k == '.' || k == '-' ) continue;
        Voice      *voices = &m_voices[static_cast<size_t>( 2 + part * 4 )];
        const float root = tonic( cp.m_midi ) + folded( c.m_root );
        const bool  plucked = m_bank->m_insts[static_cast<size_t>( cp.m_inst )].m_kind == VoiceE::PLUCKED;
        // A held instrument sounds until the part's next mark; a short chop only a moment.
        int length = 1;
        while ( length < bar && at( pat, p + length ) == '.' ) ++length;
        const float hold = k == 'c' ? stepSec * 0.6f : stepSec * static_cast<float>( std::max( 1, length ) );
        const float vel = ( 0.85f + 0.15f * m_human.uniform() ) * ( k == 'd' ? 0.6f : 1.0f );
        if ( k >= '0' && k <= '6' )
        {
            const int i = k - '0';
            const int tone = i < 4 ? c.m_tone[i] : c.m_tone[i - 4] + 12;
            // A picked string rings on; its neighbour takes the next one.
            note( voices[i % 4], cp.m_inst, root + static_cast<float>( tone ), vel, plucked ? std::max( hold, 0.5f ) : hold * 0.9f );
            logNote( "comp", root + static_cast<float>( tone ), hold );
        }
        else
        {
            // A stroke: the strings one after the other, so their attacks are a little apart in pitch order.
            for ( int i = 0; i < 4; ++i )
            {
                const int   order = k == 'U' ? 3 - i : i;
                const float late = plucked ? static_cast<float>( order ) * cp.m_strum : 0.0f;
                note( voices[i], cp.m_inst, root + static_cast<float>( c.m_tone[i] ), vel * 0.8f,
                      k == 'c' ? hold : std::max( hold, 0.25f ) );
                voices[i].m_t = -late;
                voices[i].m_hold -= late;
                logNote( "comp", root + static_cast<float>( c.m_tone[i] ), hold );
            }
        }
    }

    // The local bass.
    if ( st.m_bass >= 0 && ( sec.m_parts & P_BASS ) )
    {
        const std::string &pat = st.m_bassPattern[m_variant];
        const char         k = at( pat, p );
        if ( k != '.' && k != '-' )
        {
            int length = 1;
            while ( length < bar && at( pat, p + length ) == '-' ) ++length;
            // Folded into the bass's two strings: never below E1.
            const int root = static_cast<int>( folded( c.m_root ) ), other = static_cast<int>( folded( next.m_root ) );
            const int semis = k == 'F'   ? root + 7
                              : k == 'f' ? root - 5
                              : k == 'o' ? root + 12
                              : k == 't' ? root + c.m_tone[1]
                              : k == 'n' ? other
                              : k == 'l' ? other - 1
                                         : root;
            int midi = static_cast<int>( tonic( st.m_classicTune ? 38 : 36 ) ) + semis;
            while ( midi < 31 ) midi += 12;
            const float hold = stepSec * ( length > 1 ? static_cast<float>( length ) : 1.8f );
            note( m_voices[10], st.m_bass, static_cast<float>( midi ), 1.0f, hold );
            logNote( "bass", static_cast<float>( midi ), hold );
        }
    }
    if ( st.m_droneLevel > 0.0f && m_bank->m_drone >= 0 && ( sec.m_parts & P_DRONE ) && s == 0 )
    {
        const float env = m_voices[11].m_env;
        note( m_voices[11], m_bank->m_drone, tonic( st.m_classicTune ? 50 : 48 ) + folded( 0 ), 1.0f, stepSec * static_cast<float>( bar ) * 1.1f );
        m_voices[11].m_env = env;
    }
}

void RegionBand::tuneStep( const Section &sec, int barIn, int s )
{
    const StationDef &st = *m_style;
    const int         bar = m_barSteps;
    const float       stepSec = static_cast<float>( m_stepLen ) / SampleRate;
    const bool        classic = st.m_order == OrderE::CLASSIC;
    const long        barNumber = m_step / bar;
    const SynthDef   &sd = st.m_synth[static_cast<size_t>( SynthPartE::SYNTH )];
    const bool        hasSynth = sd.m_level > 0.0f, hasLocal = st.m_lead >= 0;
    bool              local = ( sec.m_parts & P_LEAD ) != 0, synth = ( sec.m_parts & P_SYNTH ) != 0;
    // A lead kept for some parts leaves the others to the synth.
    if ( local && !st.m_leadIn.empty() && std::find( st.m_leadIn.begin(), st.m_leadIn.end(), sec.m_name ) == st.m_leadIn.end() )
    {
        local = false;
        synth = true;
    }
    // A station with only one of the two leads gives it every part with a tune.
    if ( synth && !hasSynth ) local = true;
    if ( local && !hasLocal ) synth = true;
    local = local && hasLocal;
    synth = synth && hasSynth;
    if ( !local && !synth ) return;
    const int     loop = ( sec.m_tune == 2 ? 2 : 4 ) * bar;
    const int     idx = static_cast<int>( ( classic ? barNumber : barIn ) % ( sec.m_tune == 2 ? 2 : 4 ) ) * bar + s;
    const int8_t *line = m_melody[sec.m_tune];
    const int     d = line[idx];
    if ( d < 0 ) return;
    int length = 1;
    while ( idx + length < loop && line[idx + length] == -2 ) ++length;
    // Strong steps lie on the chord; elsewhere a note a semitone from it is taken onto it too, unless it passes quickly.
    const bool strong = classic ? s == 0 || length >= st.m_stepsPerBeat : s % st.m_stepsPerBeat == 0 || length >= st.m_stepsPerBeat;
    int        degree = strong ? snap( d ) : d;
    if ( !classic && !strong && length * 2 >= st.m_stepsPerBeat )
    {
        const Chord &c = st.m_progs[static_cast<size_t>( m_prog )][static_cast<size_t>( m_chord )];
        const float  pc = std::fmod( semitones( degree ) - static_cast<float>( c.m_root ) + 48.0f, 12.0f );
        for ( int i = 0; i < c.m_count; ++i )
        {
            const float diff = std::abs( pc - static_cast<float>( c.m_tone[i] % 12 ) );
            if ( std::abs( std::min( diff, 12.0f - diff ) - 1.0f ) < 0.3f ) degree = snap( d );
        }
    }
    const bool  answers = st.m_secondMode == SecondE::ANSWER && ( sec.m_parts & P_SECOND ) && barNumber % 2 == 1;
    const bool  graced = m_human.uniform() < st.m_grace;
    const float hold = stepSec * ( static_cast<float>( length ) - 0.1f );
    const float vel = s == 0 ? 1.0f : 0.78f + 0.2f * m_human.uniform();
    const float pitch = semitones( degree );
    if ( local )
    {
        const float midi = tonic( st.m_leadMidi ) + static_cast<float>( m_key ) + pitch;
        note( m_voices[answers ? 1 : 0], answers ? st.m_second : st.m_lead, midi, vel, hold, graced ? st.m_slide : 0.0f );
        logNote( sec.m_tune == 2 ? "hook" : "lead", midi, hold );
        if ( st.m_secondMode == SecondE::THIRDS && ( sec.m_parts & P_SECOND ) )
            note( m_voices[1], st.m_second, tonic( st.m_leadMidi ) + static_cast<float>( m_key ) + semitones( degree - 2 ), vel * 0.9f, hold );
    }
    if ( synth )
    {
        // Where both play, the synth stands an octave above the local lead.
        const float own = tonic( sd.m_midi );
        const float base = local && std::abs( own - tonic( st.m_leadMidi ) ) < 7.0f ? tonic( st.m_leadMidi ) + 12.0f : own;
        const float midi = base + static_cast<float>( m_key ) + pitch;
        m_kit.lead( midi, vel, hold, graced );
        logNote( sec.m_tune == 2 ? "hooksyn" : "synth", midi, hold );
    }
    ++m_notes;
    const float pc = std::fmod( pitch + 48.0f, 12.0f );
    bool        in = false;
    for ( int i = 0; i < m_scaleN; ++i ) in = in || std::abs( pc - m_scaleSteps[static_cast<size_t>( i )] ) < 0.05f;
    m_notesOut += in ? 0 : 1;
}

void RegionBand::onStep()
{
    const StationDef &st = *m_style;
    const int         bar = m_barSteps;
    const int         s = static_cast<int>( m_step % bar );
    const long        barNumber = m_step / bar;
    int               barIn = static_cast<int>( barNumber % m_totalBars );
    int               i = 0;
    while ( barIn >= m_sections[static_cast<size_t>( i )].m_bars ) barIn -= m_sections[static_cast<size_t>( i++ )].m_bars;
    const Section &sec = m_sections[static_cast<size_t>( i )];
    m_section = &sec;
    if ( s == 0 )
    {
        const bool classic = st.m_order == OrderE::CLASSIC;
        m_lastBar = barIn == sec.m_bars - 1 ? 1 : 0;
        // The key change of the last drop; the next round comes back home.
        bool dropped = false;
        for ( int k = 0; k <= i; ++k ) dropped = dropped || std::strcmp( m_sections[static_cast<size_t>( k )].m_name, "DROP" ) == 0;
        if ( const int key = m_keyHome + ( dropped ? st.m_lift : 0 ); key != m_key )
        {
            m_key = key;
            m_droneHz = droneHz();
            if ( m_log ) *m_log += "lift " + std::to_string( key - m_keyHome ) + "\n";
        }
        const auto &prog = st.m_progs[static_cast<size_t>( m_prog )];
        m_chord = static_cast<int>( ( ( classic ? barNumber : barIn ) / st.m_barsPerChord ) % static_cast<long>( prog.size() ) );
        if ( m_log )
        {
            const Chord &c = prog[static_cast<size_t>( m_chord )];
            char         line[160];
            std::snprintf( line, sizeof line, "bar %.4f %s", static_cast<double>( m_samples ) / SampleRate, sec.m_name );
            *m_log += line;
            for ( int k = 0; k < c.m_count; ++k )
            {
                std::snprintf( line, sizeof line, " %d", ( m_key + c.m_root + c.m_tone[k] + 120 ) % 12 );
                *m_log += line;
            }
            *m_log += "\n";
        }
    }
    // Speed opens the filters; a build opens them bar by bar.
    float open = sec.m_open;
    if ( sec.m_parts & P_RISE ) open += ( 1.0f - open ) * static_cast<float>( barIn * bar + s ) / static_cast<float>( sec.m_bars * bar );
    else if ( i == 0 ) open += 0.3f * static_cast<float>( barIn ) / static_cast<float>( sec.m_bars );
    m_driveNow += ( m_drive - m_driveNow ) * std::min( 1.0f, static_cast<float>( m_stepLen ) / ( 2.0f * SampleRate ) );
    m_kit.setOpen( std::min( 1.0f, open * ( 0.66f + 0.5f * m_driveNow ) ) );
    coreStep( sec, barIn, s );
    localStep( sec, barIn, s );
    tuneStep( sec, barIn, s );
}

BandSample RegionBand::tick()
{
    BandSample out;
    if ( !m_style ) return out;
    const StationDef &st = *m_style;
    // Swing: the odd steps come late.
    const double length = m_stepLen * ( ( m_step & 1 ) ? 1.0 - st.m_swing : 1.0 + st.m_swing );
    m_clock += 1.0;
    if ( m_clock >= length )
    {
        m_clock = m_clock >= 1e8 ? 0.0 : m_clock - length;
        ++m_step;
        onStep();
        out.m_beat = m_step % st.m_stepsPerBeat == 0;
    }
    ++m_samples;
    // The strokes of a roll that are still to come.
    for ( size_t i = 0; i < m_rolls.size(); ++i )
        if ( Roll &roll = m_rolls[i]; roll.m_left > 0 && ( roll.m_wait -= 1.0f ) <= 0.0f )
        {
            roll.m_wait += roll.m_every;
            --roll.m_left;
            strikeLane( static_cast<int>( i ), roll.m_vel, false );
        }
    for ( size_t i = 0; i < m_drumRolls.size(); ++i )
        if ( Roll &roll = m_drumRolls[i]; roll.m_left > 0 && ( roll.m_wait -= 1.0f ) <= 0.0f )
        {
            roll.m_wait += roll.m_every;
            --roll.m_left;
            const MachineDef &d = st.m_machine[i];
            if ( d.m_level > 0.0f ) m_kit.strike( static_cast<DrumPartE>( i ), roll.m_vel * d.m_level );
        }
    m_gap += ( ( m_gapNow ? 0.0f : 1.0f ) - m_gap ) * 0.004f;
    float left = 0.0f, right = 0.0f, reverb = 0.0f, echo = 0.0f;
    auto  heard = [&]( StemE s ) { return ( m_stems >> static_cast<int>( s ) ) & 1u; };
    auto  add = [&]( StemE stem, float x, float pan, float send, float repeat )
    {
        if ( !heard( stem ) ) return;
        left += x * ( 1.0f - 0.6f * std::max( 0.0f, pan ) );
        right += x * ( 1.0f + 0.6f * std::min( 0.0f, pan ) );
        reverb += x * send;
        echo += x * repeat;
    };
    auto stereo = [&]( StemE stem, const Stereo &f, float level, float send, float repeat )
    {
        if ( !heard( stem ) ) return;
        left += f.l * level;
        right += f.r * level;
        reverb += ( f.l + f.r ) * 0.5f * level * send;
        echo += ( f.l + f.r ) * 0.5f * level * repeat;
    };
    auto voice = [&]( StemE stem, int i, float level, float pan, float send, float repeat )
    {
        Voice &v = m_voices[static_cast<size_t>( i )];
        if ( v.m_t < 0.0f )
        {   // A string of a stroke still to come.
            v.m_t += Dt;
            return;
        }
        add( stem, render( v ) * level, pan, send, repeat );
    };
    voice( StemE::LEAD, 0, st.m_leadLevel, -0.08f, 0.6f, 1.0f );
    voice( StemE::LEAD, 1, st.m_secondLevel, 0.3f, 0.6f, 1.0f );
    for ( int part = 0; part < 2; ++part )
        for ( int i = 0; i < 4; ++i )
            voice( StemE::COMP, 2 + part * 4 + i, st.m_comp[part].m_level, st.m_comp[part].m_pan, 0.55f, 0.4f );
    voice( StemE::BASS, 10, st.m_bassLevel, 0.0f, 0.0f, 0.0f );
    voice( StemE::COMP, 11, st.m_droneLevel, 0.0f, 0.4f, 0.0f );
    for ( int i = 0; i < 6; ++i )
        if ( st.m_lanes[static_cast<size_t>( i )].m_level > 0.0f )
            add( StemE::PERC, renderHit( i ) * st.m_lanes[static_cast<size_t>( i )].m_level, st.m_lanes[static_cast<size_t>( i )].m_pan, 0.25f, 0.0f );

    // The electronic core. The side chain: bass, arpeggio and pad step back for the bass drum.
    const float duck = 1.0f - st.m_pump * decayed( -m_kit.sinceKick() * 9.0f );
    // The 8-bit colour: held for a few samples and rounded to coarse steps, mixed in.
    auto crush = [&]( float x, int slot )
    {
        if ( st.m_crush <= 0.0f ) return x;
        if ( m_samples % 6 == 0 ) m_heldCrush[slot] = std::round( x * 24.0f ) / 24.0f;
        return x + ( m_heldCrush[slot] - x ) * st.m_crush;
    };
    stereo( StemE::DRUMS, m_kit.drums(), 1.0f, 0.04f, 0.0f );
    Stereo cym = m_kit.cymbals();
    if ( st.m_crush > 0.0f ) cym.l = cym.r = crush( ( cym.l + cym.r ) * 0.5f, 0 );
    stereo( StemE::HATS, cym, 1.0f, 0.1f, 0.0f );
    const float bass = m_kit.bassTick() * st.m_synth[static_cast<size_t>( SynthPartE::BASS )].m_level * duck;
    add( StemE::BASS, bass, 0.0f, 0.0f, 0.0f );
    Stereo arp = m_kit.arpTick();
    if ( st.m_crush > 0.0f ) arp = Stereo{ crush( arp.l, 1 ), crush( arp.r, 2 ) };
    stereo( StemE::CHORDS, arp, st.m_synth[static_cast<size_t>( SynthPartE::ARP )].m_level * duck, 0.25f, 0.9f );
    stereo( StemE::CHORDS, m_kit.chordTick(), duck, 0.4f, 0.25f );
    add( StemE::SYNTH, m_kit.leadTick() * st.m_synth[static_cast<size_t>( SynthPartE::SYNTH )].m_level, 0.08f, 0.45f, 0.9f );

    // The breath before the drop takes everything dry with it; the echoes go on.
    left *= m_gap;
    right *= m_gap;
    if ( st.m_vinyl > 0.0f )
    {
        if ( m_crackle.next() > 0.9997f ) m_click = m_crackle.next();
        m_click *= 0.93f;
        const float dust = ( m_crackleF.band( m_crackle.next() ) * 0.006f + m_click * 0.07f ) * st.m_vinyl;
        left += dust;
        right += dust;
    }
    // The newer stations are lifted to the loudness of the genre stations, so that their "trim" starts from 1.
    const float gain = st.m_trim * ( st.m_order == OrderE::CLASSIC ? 1.0f : 1.35f );
    out.m_left = left * gain;
    out.m_right = right * gain;
    if ( st.m_drive > 0.0f )
    {   // A soft ceiling: quiet passes as it is, the peaks are rounded and the body comes forward.
        const float k = st.m_drive * 1.8f;
        out.m_left = std::tanh( out.m_left * k ) / k;
        out.m_right = std::tanh( out.m_right * k ) / k;
    }
    out.m_reverb = reverb * st.m_reverb * gain;
    out.m_echo = echo * st.m_echo * gain;
    return out;
}

}   // namespace sunstreak
