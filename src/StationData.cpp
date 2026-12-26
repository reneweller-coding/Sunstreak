/**
 * @file StationData.cpp
 * @brief Reads data/stations/: instruments, drums and stations. A line with a mistake is noted and left out.
 * @author Rene Weller
 */
#include "StationData.h"

#include "Data.h"
#include "Music.h"

#include <raylib.h>

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <initializer_list>

namespace sunstreak
{

namespace
{

constexpr int MaxBar = 32;   ///< longest bar (the tunes' arrays hold four)

/** @brief The areas' names, by AreaE. */
const char *const AreaNames[] = { "GENRE", "EUROPE", "ASIA", "AFRICA", "AMERICA", "OCEANIA" };

/** @brief The instruments' kinds, by VoiceE. */
const char *const KindNames[] = { "PLUCKED", "REEDS", "BOWED", "BRASS", "SAXO", "FLUTE", "ORGAN", "SYNTH", "SLIDE",
                                  "TUBA", "UPRIGHT", "SUB", "SYNBASS", "PIANO", "MALLET", "DRONE", "DOUBLEREED",
                                  "MONOCHORD", "MOUTHORGAN", "GONG", "GLASS", "LUTEBASS", "HISS", "JAWHARP", "SHAWM",
                                  "BAGPIPE", "HARP", "SLIDEGUITAR", "OVERTONE", "ALPHORN", "BAMBOO", "PLANK" };

/** @brief The drums' kinds, by HitE. */
const char *const HitNames[] = { "SKIN", "CLAP", "METAL", "SCRAPE", "SHAKE", "WOOD", "GONG" };

/** @brief The orders' names, by OrderE. */
const char *const OrderNames[] = { "CLASSIC", "CLUB", "SONG", "BREAKS", "SLOW" };

/** @brief The machine drums' line names, by DrumPartE. */
const char *const MachineNames[] = { "kick", "snare", "hat", "openhat", "ride", "tom", "crash" };

/** @brief The electronic parts' line names, by SynthPartE. */
const char *const PartNames[] = { "bass", "arp", "pad", "stab", "synth" };

/** @brief The kinds of the bass drum, by KickE. */
const char *const KickNames[] = { "HOUSE", "NINE", "EIGHT", "EIGHTIES", "HARD", "BREAK", "SOFT" };
/** @brief The kinds of the snare, by SnareE. */
const char *const SnareNames[] = { "CLAP", "GATED", "SNAP", "BREAK", "RIM", "NOISE" };
/** @brief The kinds of the synth bass, by SBassE. */
const char *const BassNames[] = { "OCTAVE", "ROLL", "ACID", "REESE", "SUB", "EIGHT", "LOG", "FM", "SQUARE", "DRIVE" };
/** @brief The kinds of the arpeggio, by SArpE. */
const char *const ArpNames[] = { "PLUCK", "PULSE", "TRACKER", "GLASS", "SQUELCH" };
/** @brief The kinds of the pad, by SPadE. */
const char *const PadNames[] = { "SAW", "PWM", "CHOIR", "STRINGS", "ORGAN" };
/** @brief The kinds of the stab, by StabE. */
const char *const StabNames[] = { "RAVE", "HOUSEPIANO", "BRASS", "ORGAN", "FILTER" };
/** @brief The kinds of the synth lead, by SLeadE. */
const char *const LeadNames[] = { "SUPER", "SQUARE", "SYNC", "WHISTLE", "BRASS" };

/**
 * @brief The place of a word in a list.
 *
 * @param[in] names  the list
 *
 * @param[in] n      its length
 *
 * @param[in] word   the word
 *
 * @return its index, or -1
 */
int find( const char *const *names, size_t n, const std::string &word )
{
    for ( size_t i = 0; i < n; ++i )
        if ( word == names[i] ) return static_cast<int>( i );
    return -1;
}

/**
 * @brief Splits a line into words; what stands between quotes is one word.
 *
 * @param[in] line  the line
 *
 * @return the words
 */
std::vector<std::string> words( const std::string &line )
{
    std::vector<std::string> out;
    size_t                   i = 0;
    while ( i < line.size() )
    {
        if ( line[i] == ' ' || line[i] == '\t' )
        {
            ++i;
            continue;
        }
        const bool   quoted = line[i] == '"';
        const size_t from = quoted ? i + 1 : i;
        const size_t end = quoted ? line.find( '"', from ) : line.find_first_of( " \t", from );
        out.push_back( line.substr( from, end == std::string::npos ? std::string::npos : end - from ) );
        if ( end == std::string::npos ) break;
        i = end + 1;
    }
    return out;
}

/**
 * @brief Reads a number within bounds.
 *
 * @param[in]  word  the text
 *
 * @param[in]  lo    smallest
 *
 * @param[in]  hi    largest
 *
 * @param[out] out   the number
 *
 * @return false if it is none or out of bounds
 */
bool number( const std::string &word, float lo, float hi, float &out )
{
    char       *end = nullptr;
    const float v = std::strtof( word.c_str(), &end );
    if ( word.empty() || *end || !( v >= lo && v <= hi ) ) return false;
    out = v;
    return true;
}

/**
 * @brief The same for a whole number.
 * @param[in] w
 * @param[in] lo
 * @param[in] hi
 * @param[out] out
 * @return success
 */
bool whole( const std::string &w, int lo, int hi, int &out )
{
    float v = 0.0f;
    if ( !number( w, static_cast<float>( lo ), static_cast<float>( hi ), v ) ) return false;
    out = static_cast<int>( v );
    return true;
}

/**
 * @brief Reads one chord: a root 0..11 and a suffix (m, M7, m7, 7, s, p; nothing: major).
 *
 * @param[in]  w  the word
 *
 * @param[out] c  the chord
 *
 * @return false if it is none
 */
bool chord( const std::string &w, Chord &c )
{
    size_t digits = 0;
    while ( digits < w.size() && w[digits] >= '0' && w[digits] <= '9' ) ++digits;
    if ( digits == 0 ) return false;
    std::string root = w.substr( 0, digits ), suffix = w.substr( digits );
    // A seventh written in digits alone: "57" is the seventh chord on 5 ("7" and "10" are roots).
    if ( suffix.empty() && root.size() >= 2 && root.back() == '7' && ( root[0] == '0' || std::atoi( root.c_str() ) > 11 ) )
    {
        root.pop_back();
        suffix = "7";
    }
    if ( !whole( root, 0, 11, c.m_root ) ) return false;
    auto tones = [&]( int b, int d, int e, int count )
    {
        c.m_tone[1] = b;
        c.m_tone[2] = d;
        c.m_tone[3] = e;
        c.m_count = count;
    };
    if ( suffix.empty() ) tones( 4, 7, 12, 3 );
    else if ( suffix == "m" ) tones( 3, 7, 12, 3 );
    else if ( suffix == "M7" ) tones( 4, 7, 11, 4 );
    else if ( suffix == "m7" ) tones( 3, 7, 10, 4 );
    else if ( suffix == "7" ) tones( 4, 7, 10, 4 );
    else if ( suffix == "s" ) tones( 5, 7, 12, 3 );
    else if ( suffix == "p" ) tones( 7, 12, 19, 2 );
    else return false;
    return true;
}

/** @brief Reads the files line by line. */
struct Parser
{
    StationBank m_bank;                  ///< what has been read
    StationDef  m_s;                     ///< the station being read
    bool        m_open = false;          ///< there is one
    bool        m_skip = false;          ///< its head line was wrong: its lines go unread
    std::string m_why;                   ///< what was wrong with the line

    // A station that started as a copy: what it has said for itself (the first such line takes the place of the copied).
    bool m_like = false;                 ///< it is a copy
    bool m_ownScale = false;             ///< its own scales
    bool m_ownChords = false;            ///< progressions
    bool m_ownMotif = false;             ///< tune rhythms
    bool m_ownHook = false;              ///< hook rhythms
    bool m_ownPerc = false;              ///< percussion lanes
    bool m_ownPattern = false;           ///< a pattern of drums, bass or arpeggio

    /**
     * @brief Notes a line left out.
     * @param[in] line  it
     */
    void bad( const std::string &line )
    {
        m_bank.m_errors.push_back( ( m_open ? m_s.m_key + ": " : std::string() ) + line +
                                   ( m_why.empty() ? std::string() : "  (" + m_why + ")" ) );
    }

    /**
     * @brief Says why a line is wrong.
     * @param[in] why  the reason
     * @return false
     */
    bool no( const std::string &why )
    {
        m_why = why;
        return false;
    }

    /**
     * @brief The instrument of a name.
     * @param[in] name  it
     * @return its number, or -1
     */
    int inst( const std::string &name ) const
    {
        for ( size_t i = 0; i < m_bank.m_insts.size(); ++i )
            if ( m_bank.m_insts[i].m_name == name ) return static_cast<int>( i );
        return -1;
    }

    /**
     * @brief Reads the patterns of the two sets; the second may be left out where the bars are as long.
     *
     * @param[in]  w      the line's words
     *
     * @param[in]  from   where the patterns begin
     *
     * @param[in]  chars  the letters allowed
     *
     * @param[out] out    the two
     *
     * @return false if one is wrong
     */
    bool patterns( const std::vector<std::string> &w, size_t from, const char *chars, std::string *out )
    {
        if ( w.size() <= from || w.size() > from + 2 ) return no( "one or two patterns wanted" );
        for ( int v = 0; v < 2; ++v )
        {
            const std::string &p = w.size() > from + static_cast<size_t>( v ) ? w[from + static_cast<size_t>( v )] : w[from];
            if ( p.empty() || p.size() % static_cast<size_t>( m_s.m_bar[v] ) ) return no( "a pattern is not a whole number of bars" );
            if ( p.find_first_not_of( chars ) != std::string::npos ) return no( "a letter the pattern does not know" );
            out[v] = p;
        }
        return true;
    }

    /** @brief The station is complete: kept if it can play. */
    void close()
    {
        if ( !m_open ) return;
        m_why.clear();
        if ( m_s.m_scales.empty() ) no( "no scale" );
        if ( m_s.m_progs.empty() ) no( "no chords" );
        if ( m_s.m_classicTune )
            for ( const auto &set : m_s.m_rhythm )
                for ( const std::string &r : set )
                    if ( r.empty() ) no( "a classic tune wants three rhythms" );
        if ( m_like && !( m_ownMotif && m_ownHook && m_ownPattern ) ) no( "a copy wants its own motif, hook and patterns" );
        if ( !fits() ) no( "a pattern does not fit the bar" );
        else if ( m_s.m_order != OrderE::CLASSIC && !findMotor() )
            no( "no motor: hat, arp or bass must sound in (nearly) every eighth of both sets" );
        if ( m_why.empty() )
            m_bank.m_stations.push_back( std::move( m_s ) );
        else
            bad( "station left out" );
        m_open = false;
        m_s = StationDef{};
    }

    /**
     * @brief Looks for the motor line.
     * @return false if there is none
     */
    bool findMotor()
    {
        const size_t slot = static_cast<size_t>( std::max( 1, m_s.m_stepsPerBeat / 2 ) );
        auto         runs = [&]( const std::string ( &p )[2], float level )
        {
            if ( level <= 0.0f ) return false;
            for ( const std::string &bars : p )
            {
                size_t slots = 0, hits = 0;
                for ( size_t i = 0; i < bars.size(); i += slot, ++slots )
                    hits += bars.substr( i, slot ).find_first_not_of( ".-~" ) != std::string::npos;
                if ( !slots || hits * 8 < slots * 7 ) return false;
            }
            return true;
        };
        const SynthDef   &arp = m_s.m_synth[static_cast<size_t>( SynthPartE::ARP )];
        const MachineDef &hat = m_s.m_machine[static_cast<size_t>( DrumPartE::HAT )];
        const SynthDef   &bass = m_s.m_synth[static_cast<size_t>( SynthPartE::BASS )];
        m_s.m_motor = runs( arp.m_pattern, arp.m_level )     ? MotorE::ARP
                      : runs( hat.m_pattern, hat.m_level )   ? MotorE::HAT
                      : runs( bass.m_pattern, bass.m_level ) ? MotorE::BASS
                                                             : MotorE::NONE;
        return m_s.m_motor != MotorE::NONE;
    }

    /**
     * @brief Whether every pattern is still a whole number of bars (a copy may change its metre).
     * @return true if so
     */
    bool fits() const
    {
        bool ok = true;
        for ( int v = 0; v < 2; ++v )
        {
            auto whole = [&]( const std::string &p ) { ok = ok && p.size() % static_cast<size_t>( m_s.m_bar[v] ) == 0; };
            for ( const MachineDef &m : m_s.m_machine ) whole( m.m_pattern[v] );
            for ( const SynthDef &p : m_s.m_synth ) whole( p.m_pattern[v] );
            for ( const Lane &l : m_s.m_lanes ) whole( l.m_pattern[v] );
            for ( const Comp &c : m_s.m_comp ) whole( c.m_pattern[v] );
            whole( m_s.m_bassPattern[v] );
        }
        for ( const auto *list : { &m_s.m_motifs, &m_s.m_hooks } )
            for ( const std::string &r : *list ) ok = ok && r.size() == static_cast<size_t>( m_s.m_bar[0] );
        return ok;
    }

    /**
     * @brief Starts from another station's block.
     * @param[in] key  its key
     * @return false if there is none
     */
    bool like( const std::string &key )
    {
        for ( const StationDef &o : m_bank.m_stations )
            if ( o.m_key == key )
            {
                StationDef copy = o;
                copy.m_key = m_s.m_key;
                copy.m_name = m_s.m_name;
                copy.m_area = m_s.m_area;
                m_s = std::move( copy );
                m_like = true;
                return true;
            }
        return no( "no station of that key before this one" );
    }

    /**
     * @brief A line of the instruments.
     * @param[in] w  its words
     * @return false if wrong
     */
    bool instrument( const std::vector<std::string> &w )
    {
        InstSpec in;
        if ( w.size() < 8 || w.size() % 2 ) return no( "inst NAME KIND level bright decay extra tremolo [buzz B] [drone D]" );
        for ( size_t i = 8; i < w.size(); i += 2 )
        {
            float *to = w[i] == "buzz" ? &in.m_buzz : w[i] == "drone" ? &in.m_drone : nullptr;
            if ( !to || !number( w[i + 1], 0.0f, 1.0f, *to ) ) return no( "buzz or drone 0..1" );
        }
        in.m_name = w[1];
        const int kind = find( KindNames, static_cast<size_t>( VoiceE::COUNT ), w[2] );
        if ( kind < 0 ) return no( "no such kind" );
        in.m_kind = static_cast<VoiceE>( kind );
        if ( !number( w[3], 0.0f, 4.0f, in.m_level ) || !number( w[4], 0.0f, 16000.0f, in.m_bright ) ||
             !number( w[5], 0.0f, 2000.0f, in.m_decay ) || !number( w[6], 0.0f, 24.0f, in.m_extra ) ||
             !number( w[7], 0.0f, 1.0f, in.m_tremolo ) )
            return no( "a number is wrong" );
        const bool string = in.m_kind == VoiceE::PLUCKED || in.m_kind == VoiceE::MONOCHORD || in.m_kind == VoiceE::LUTEBASS ||
                            in.m_kind == VoiceE::HARP || in.m_kind == VoiceE::SLIDEGUITAR;
        if ( string && ( in.m_bright > 1.0f || in.m_decay >= 1.0f ) )
            return no( "a string's brightness is 0..1 and its loss below 1" );
        if ( inst( in.m_name ) >= 0 ) return no( "that instrument is there already" );
        if ( in.m_name == "DRONE" ) m_bank.m_drone = static_cast<int>( m_bank.m_insts.size() );
        m_bank.m_insts.push_back( in );
        return true;
    }

    /**
     * @brief A line of the drums.
     * @param[in] w  its words
     * @return false if wrong
     */
    bool drum( const std::vector<std::string> &w )
    {
        Drum d;
        if ( w.size() != 10 ) return no( "drum NAME KIND pitch bend decay tone noiseHz noise noiseDecay" );
        d.m_name = w[1];
        const int kind = find( HitNames, static_cast<size_t>( HitE::COUNT ), w[2] );
        if ( kind < 0 ) return no( "no such kind" );
        d.m_kind = static_cast<HitE>( kind );
        if ( !number( w[3], 0.0f, 12000.0f, d.m_f ) || !number( w[4], -1.0f, 400.0f, d.m_bend ) ||
             !number( w[5], 0.0f, 400.0f, d.m_decay ) || !number( w[6], 0.0f, 4.0f, d.m_tone ) ||
             !number( w[7], 0.0f, 16000.0f, d.m_noiseF ) || !number( w[8], 0.0f, 4.0f, d.m_noise ) ||
             !number( w[9], 0.0f, 400.0f, d.m_noiseDecay ) )
            return no( "a number is wrong" );
        for ( const Drum &o : m_bank.m_drums )
            if ( o.m_name == d.m_name ) return no( "that drum is there already" );
        m_bank.m_drums.push_back( d );
        return true;
    }

    /**
     * @brief The head of a station.
     * @param[in] line  the whole line
     * @return false if wrong
     */
    bool station( const std::string &line )
    {
        close();
        m_skip = true;
        const std::vector<std::string> p = splitLine( line.substr( 8 ), '|' );
        if ( p.size() != 3 || p[0].empty() || p[1].empty() ) return no( "station KEY | NAME | AREA" );
        const int area = find( AreaNames, static_cast<size_t>( AreaE::COUNT ), p[2] );
        if ( area < 0 ) return no( "no such area" );
        for ( const StationDef &o : m_bank.m_stations )
            if ( o.m_key == p[0] ) return no( "that key is taken" );
        m_s.m_key = p[0];
        m_s.m_name = p[1];
        m_s.m_area = static_cast<AreaE>( area );
        m_open = true;
        m_skip = false;
        m_like = m_ownScale = m_ownChords = m_ownMotif = m_ownHook = m_ownPerc = m_ownPattern = false;
        return true;
    }

    /**
     * @brief An electronic drum's line.
     * @param[in] m  which
     * @param[in] w  the words
     * @return false if wrong
     */
    bool machine( DrumPartE m, const std::vector<std::string> &w )
    {
        MachineDef d;
        size_t     at = 1;
        if ( m == DrumPartE::KICK || m == DrumPartE::SNARE )
        {
            const bool kick = m == DrumPartE::KICK;
            d.m_type = w.size() > 1 ? find( kick ? KickNames : SnareNames, kick ? std::size( KickNames ) : std::size( SnareNames ), w[1] ) : -1;
            if ( d.m_type < 0 ) return no( "no such kind of drum" );
            at = 2;
        }
        if ( w.size() <= at || !number( w[at], 0.0f, 4.0f, d.m_level ) ) return no( "a level is wanted" );
        if ( m == DrumPartE::CRASH )
        {
            if ( w.size() != at + 1 ) return no( "crash takes a level only" );
        }
        else if ( !patterns( w, at + 1, ".123456789DTQdtq", d.m_pattern ) )
            return false;
        m_s.m_machine[static_cast<size_t>( m )] = d;
        m_ownPattern = m_ownPattern || m != DrumPartE::CRASH;
        return true;
    }

    /**
     * @brief An electronic part's line.
     * @param[in] part  which
     * @param[in] w  the words
     * @return false if wrong
     */
    bool part( SynthPartE part, const std::vector<std::string> &w )
    {
        static const char *const *names[] = { BassNames, ArpNames, PadNames, StabNames, LeadNames };
        static const size_t       counts[] = { std::size( BassNames ), std::size( ArpNames ), std::size( PadNames ),
                                               std::size( StabNames ), std::size( LeadNames ) };
        const size_t              i = static_cast<size_t>( part );
        SynthDef                  d;
        if ( w.size() < 3 ) return no( "a kind and a level are wanted" );
        d.m_type = find( names[i], counts[i], w[1] );
        if ( d.m_type < 0 ) return no( "no such kind" );
        if ( !number( w[2], 0.0f, 4.0f, d.m_level ) ) return no( "the level is wrong" );
        if ( part == SynthPartE::PAD )
        {
            if ( w.size() < 4 || !whole( w[3], 24, 96, d.m_midi ) ) return no( "a MIDI note is wanted" );
            if ( w.size() > 4 && !patterns( w, 4, ".x-", d.m_pattern ) ) return false;
        }
        else
        {
            if ( w.size() < 4 || !whole( w[3], 24, 96, d.m_midi ) ) return no( "a MIDI note is wanted" );
            if ( part == SynthPartE::SYNTH )
            {
                if ( w.size() != 4 ) return no( "synth TYPE level midi" );
            }
            else if ( !patterns( w, 4,
                                 part == SynthPartE::BASS  ? ( d.m_type == static_cast<int>( SBassE::ACID ) ? "rofFtsROTS-.~" : "rofFts-.~" )
                                 : part == SynthPartE::ARP ? "0123456789-."
                                                           : "xX-.",
                                 d.m_pattern ) )
                return false;
        }
        m_s.m_synth[i] = d;
        m_ownPattern = m_ownPattern || part == SynthPartE::BASS || part == SynthPartE::ARP;
        return true;
    }

    /**
     * @brief Any line of a station.
     *
     * @param[in] w  its words
     *
     * @return false if it is wrong
     */
    bool field( const std::vector<std::string> &w )
    {
        const std::string &k = w[0];
        const size_t       n = w.size();
        auto one = [&]( float lo, float hi, float &out )
        { return n == 2 && number( w[1], lo, hi, out ) ? true : no( "one number within bounds is wanted" ); };
        if ( k == "like" ) return n == 2 ? like( w[1] ) : no( "like KEY" );
        if ( k == "tempo" )
            return n == 3 && number( w[1], 40, 260, m_s.m_bpmMin ) && number( w[2], m_s.m_bpmMin, 260, m_s.m_bpmMax )
                       ? true : no( "tempo slowest fastest" );
        if ( k == "metre" )
        {
            if ( n < 3 || n > 4 || !whole( w[1], 1, 8, m_s.m_stepsPerBeat ) || !whole( w[2], 2, MaxBar, m_s.m_bar[0] ) )
                return no( "metre stepsPerBeat barSteps [secondBarSteps]" );
            m_s.m_bar[1] = m_s.m_bar[0];
            return n == 3 || whole( w[3], 2, MaxBar, m_s.m_bar[1] ) ? true : no( "the second bar is wrong" );
        }
        if ( k == "swing" ) return one( 0.0f, 0.4f, m_s.m_swing );
        if ( k == "key" )
            return n == 3 && whole( w[1], -12, 12, m_s.m_keyLo ) && whole( w[2], m_s.m_keyLo, 12, m_s.m_keyHi )
                       ? true : no( "key lowest highest" );
        if ( k == "order" )
        {
            const int o = n == 2 ? find( OrderNames, static_cast<size_t>( OrderE::COUNT ), w[1] ) : -1;
            if ( o < 0 ) return no( "no such order" );
            m_s.m_order = static_cast<OrderE>( o );
            return true;
        }
        if ( k == "tune" )
        {
            if ( n != 2 || ( w[1] != "CLASSIC" && w[1] != "MOTIF" ) ) return no( "tune MOTIF or CLASSIC" );
            m_s.m_classicTune = w[1] == "CLASSIC";
            return true;
        }
        if ( k == "scale" )
        {
            if ( n != 2 ) return no( "scale \"0 2 3 ...\"" );
            std::vector<float> scale;
            for ( const std::string &s : words( w[1] ) )
            {
                float v = 0.0f;
                if ( !number( s, 0.0f, 11.9f, v ) || ( !scale.empty() && v <= scale.back() ) ) return no( "rising numbers below 12" );
                scale.push_back( v );
            }
            if ( scale.size() < 2 || scale.size() > 7 ) return no( "two to seven notes" );
            if ( m_like && !m_ownScale ) m_s.m_scales.clear();
            m_ownScale = true;
            m_s.m_scales.push_back( scale );
            return true;
        }
        if ( k == "chords" )
        {
            if ( n != 2 ) return no( "chords \"0m 8 3 10\"" );
            std::vector<Chord> prog;
            for ( const std::string &s : words( w[1] ) )
            {
                Chord c;
                if ( !chord( s, c ) ) return no( "no such chord: " + s );
                prog.push_back( c );
            }
            if ( prog.empty() || prog.size() > 16 ) return no( "one to sixteen chords" );
            if ( m_like && !m_ownChords ) m_s.m_progs.clear();
            m_ownChords = true;
            m_s.m_progs.push_back( prog );
            return true;
        }
        if ( k == "bars_per_chord" ) return n == 2 && whole( w[1], 1, 8, m_s.m_barsPerChord ) ? true : no( "1..8" );
        if ( k == "lead" )
        {
            if ( n != 4 && n != 6 ) return no( "lead INSTRUMENT midi level [grace semitones]" );
            m_s.m_lead = inst( w[1] );
            if ( m_s.m_lead < 0 ) return no( "no such instrument" );
            if ( !whole( w[2], 24, 96, m_s.m_leadMidi ) || !number( w[3], 0.0f, 4.0f, m_s.m_leadLevel ) ) return no( "a number is wrong" );
            return n == 4 || ( number( w[4], 0, 1, m_s.m_grace ) && number( w[5], -12, 12, m_s.m_slide ) ) ? true : no( "grace semitones" );
        }
        if ( k == "leadonly" )
        {
            if ( n < 2 ) return no( "leadonly PART [PART ...]" );
            for ( size_t i = 1; i < n; ++i )
            {
                static const char *const parts[] = { "THEME", "CHORUS", "LIFT", "BREAKDOWN", "DROP", "SECOND", "INTRO", "GROOVE", "BREAK" };
                if ( find( parts, std::size( parts ), w[i] ) < 0 ) return no( "no such part" );
                m_s.m_leadIn.push_back( w[i] );
            }
            return true;
        }
        if ( k == "second" )
        {
            if ( n != 4 ) return no( "second INSTRUMENT THIRDS|ANSWER level" );
            m_s.m_second = inst( w[1] );
            if ( m_s.m_second < 0 ) return no( "no such instrument" );
            if ( w[2] == "THIRDS" ) m_s.m_secondMode = SecondE::THIRDS;
            else if ( w[2] == "ANSWER" ) m_s.m_secondMode = SecondE::ANSWER;
            else return no( "THIRDS or ANSWER" );
            return number( w[3], 0.0f, 4.0f, m_s.m_secondLevel ) ? true : no( "the level is wrong" );
        }
        if ( k == "rhythm" || k == "rhythmB" )
        {
            if ( n != 4 ) return no( "three rhythms" );
            for ( int v = k == "rhythm" ? 0 : 1; v < 2; ++v )
                for ( int i = 0; i < 3; ++i )
                {
                    const std::string &r = w[static_cast<size_t>( i ) + 1];
                    // (The first set's rhythms stand for the second until rhythmB says otherwise.)
                    if ( v == 0 && r.size() != static_cast<size_t>( m_s.m_bar[0] ) ) return no( "a rhythm is not one bar" );
                    if ( k == "rhythmB" && r.size() != static_cast<size_t>( m_s.m_bar[1] ) ) return no( "a rhythm is not one bar" );
                    m_s.m_rhythm[v][i] = r;
                }
            return true;
        }
        if ( k == "motif" || k == "hook" )
        {
            if ( n != 2 || w[1].size() != static_cast<size_t>( m_s.m_bar[0] ) || m_s.m_bar[0] != m_s.m_bar[1] ||
                 w[1].find_first_not_of( "x-." ) != std::string::npos || w[1].find( 'x' ) == std::string::npos )
                return no( "one bar of x - . (and both bars as long)" );
            bool &own = k == "motif" ? m_ownMotif : m_ownHook;
            auto &list = k == "motif" ? m_s.m_motifs : m_s.m_hooks;
            if ( m_like && !own ) list.clear();
            own = true;
            list.push_back( w[1] );
            return true;
        }
        if ( k == "comp" || k == "comp2" )
        {
            Comp c;
            if ( n < 6 ) return no( "comp INSTRUMENT midi level pan \"A\" [\"B\"]" );
            c.m_inst = inst( w[1] );
            if ( c.m_inst < 0 ) return no( "no such instrument" );
            if ( !whole( w[2], 24, 96, c.m_midi ) || !number( w[3], 0.0f, 4.0f, c.m_level ) || !number( w[4], -1, 1, c.m_pan ) )
                return no( "a number is wrong" );
            if ( !patterns( w, 5, "DUdxc0123456.-", c.m_pattern ) ) return false;
            Comp &to = m_s.m_comp[k == "comp" ? 0 : 1];
            c.m_strum = to.m_strum;
            to = c;
            return true;
        }
        if ( k == "strum" || k == "strum2" ) return one( 0.0f, 0.1f, m_s.m_comp[k == "strum" ? 0 : 1].m_strum );
        if ( k == "acousticbass" )
        {
            if ( n < 4 ) return no( "acousticbass INSTRUMENT level \"A\" [\"B\"]" );
            m_s.m_bass = inst( w[1] );
            if ( m_s.m_bass < 0 ) return no( "no such instrument" );
            if ( !number( w[2], 0.0f, 4.0f, m_s.m_bassLevel ) ) return no( "the level is wrong" );
            return patterns( w, 3, "rFfotnl-.", m_s.m_bassPattern );
        }
        if ( k == "perc" )
        {
            Lane l;
            if ( n < 5 ) return no( "perc DRUM level pan \"A\" [\"B\"]" );
            bool known = false;
            for ( const Drum &d : m_bank.m_drums )
                if ( d.m_name == w[1] )
                {
                    l.m_drum = d;
                    known = true;
                }
            if ( !known ) return no( "no such drum" );
            if ( !number( w[2], 0.0f, 4.0f, l.m_level ) || !number( w[3], -1, 1, l.m_pan ) ) return no( "a number is wrong" );
            if ( !patterns( w, 4, ".123456789oDTQdtq", l.m_pattern ) ) return false;
            if ( m_like && !m_ownPerc ) m_s.m_lanes = {};
            m_ownPerc = m_ownPattern = true;
            for ( Lane &free : m_s.m_lanes )
                if ( free.m_level <= 0.0f )
                {
                    free = l;
                    return true;
                }
            return no( "six lanes are all there are" );
        }
        if ( k == "drone" ) return one( 0.0f, 4.0f, m_s.m_droneLevel );
        if ( k == "lift" ) return n == 2 && whole( w[1], 0, 4, m_s.m_lift ) ? true : no( "lift semitones" );
        if ( k == "pump" ) return one( 0.0f, 1.0f, m_s.m_pump );
        if ( k == "crush" ) return one( 0.0f, 1.0f, m_s.m_crush );
        if ( k == "drive" ) return one( 0.0f, 1.0f, m_s.m_drive );
        if ( k == "vinyl" ) return one( 0.0f, 1.0f, m_s.m_vinyl );
        if ( k == "reverb" ) return one( 0.0f, 1.0f, m_s.m_reverb );
        if ( k == "trim" ) return one( 0.01f, 20.0f, m_s.m_trim );
        if ( k == "echo" )
            return n == 3 && number( w[1], 0.0f, 1.0f, m_s.m_echo ) && whole( w[2], 1, 32, m_s.m_echoSteps )
                       ? true : no( "echo send steps" );
        if ( const int m = find( MachineNames, static_cast<size_t>( DrumPartE::COUNT ), k ); m >= 0 )
            return machine( static_cast<DrumPartE>( m ), w );
        if ( const int p = find( PartNames, static_cast<size_t>( SynthPartE::COUNT ), k ); p >= 0 )
            return part( static_cast<SynthPartE>( p ), w );
        return no( "a line the radio does not know" );
    }

    /**
     * @brief Reads one file.
     * @param[in] text  its contents
     */
    void file( const std::string &text )
    {
        for ( const std::string &line : dataLines( text ) )
        {
            m_why.clear();
            const std::vector<std::string> w = words( line );
            if ( w.empty() ) continue;
            bool ok = true;
            if ( w[0] == "inst" ) ok = instrument( w );
            else if ( w[0] == "drum" ) ok = drum( w );
            else if ( w[0] == "station" ) ok = station( line );
            else if ( m_open ) ok = field( w );
            else if ( !m_skip ) ok = no( "no station yet" );
            if ( !ok ) bad( line );
        }
        close();
        m_skip = false;
    }
};

/** @brief The areas of the classic stations (Music.cpp), by their numbers. */
const AreaE ClassicAreas[ClassicStations] = {
    AreaE::GENRE,   AreaE::GENRE,   AreaE::GENRE,   AreaE::GENRE,   AreaE::GENRE,   AreaE::GENRE,   AreaE::GENRE,
    AreaE::GENRE,   AreaE::ASIA,    AreaE::ASIA,    AreaE::ASIA,    AreaE::ASIA,    AreaE::AFRICA,  AreaE::AMERICA,
    AreaE::AMERICA, AreaE::AMERICA, AreaE::AMERICA, AreaE::AMERICA, AreaE::EUROPE,  AreaE::EUROPE,  AreaE::ASIA,
    AreaE::OCEANIA, AreaE::ASIA,    AreaE::EUROPE,  AreaE::AMERICA, AreaE::GENRE,   AreaE::ASIA,    AreaE::EUROPE,
    AreaE::EUROPE,  AreaE::EUROPE,  AreaE::AFRICA,
};

std::atomic<const StationBank *> g_bank{ nullptr };   ///< the table as last read

}   // namespace

StationBank parseStations( const std::vector<std::string> &texts )
{
    Parser p;
    for ( const std::string &t : texts ) p.file( t );
    return std::move( p.m_bank );
}

const StationBank &stationBank()
{
    static DataCache<const StationBank *> cache;
    return *cache.get(
        []
        {
            // Tables once built stay: the band may still play from an older one.
            static std::deque<StationBank> kept;
            std::vector<std::string>       texts;
            for ( const std::string &name : dataNames( "stations/" ) )
                if ( name != "stations/README.txt" ) texts.push_back( dataText( name ) );
            kept.push_back( parseStations( texts ) );
            for ( const std::string &e : kept.back().m_errors ) TraceLog( LOG_WARNING, "stations: %s", e.c_str() );
            g_bank.store( &kept.back(), std::memory_order_release );
            return &kept.back();
        } );
}

const StationBank &stationBankNow()
{
    const StationBank *bank = g_bank.load( std::memory_order_acquire );
    return bank ? *bank : stationBank();
}

const char *radioAreaName( AreaE area )
{
    return AreaNames[std::clamp( static_cast<int>( area ), 0, static_cast<int>( AreaE::COUNT ) - 1 )];
}

AreaE stationArea( int station )
{
    if ( station >= 0 && station < ClassicStations ) return ClassicAreas[station];
    const StationBank &bank = stationBank();
    const size_t       i = static_cast<size_t>( std::max( 0, station - ClassicStations ) );
    return i < bank.m_stations.size() ? bank.m_stations[i].m_area : AreaE::GENRE;
}

int areaJump( int station, int dir )
{
    const int areas = static_cast<int>( AreaE::COUNT );
    // AUTO and MY MUSIC stand before the first area and behind the last.
    int area = station >= 0 && station < stationCount() ? static_cast<int>( stationArea( station ) ) : dir > 0 ? -1 : areas;
    for ( int k = 0; k < areas; ++k )
    {
        area = ( area + ( dir > 0 ? 1 : -1 ) + areas ) % areas;
        for ( int s = 0; s < stationCount(); ++s )
            if ( static_cast<int>( stationArea( s ) ) == area ) return s;
    }
    return 0;
}

}   // namespace sunstreak
