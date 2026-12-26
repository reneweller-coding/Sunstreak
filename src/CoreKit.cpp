/**
 * @file CoreKit.cpp
 * @brief The sounds of the electronic core.
 * @author Rene Weller
 */
#include "CoreKit.h"

#include "BandDsp.h"

#include <algorithm>
#include <cmath>

namespace sunstreak
{

namespace
{

using namespace dsp;
using band::decayed;
using band::Dt;
using band::turn;
using band::wave;

/**
 * @brief The gains that put a level of 1 where the mix wants it, by part and kind (measured with tools/radio; a new
 *        sound is set here once, the stations then only say more or less).
 */
namespace gain
{
constexpr float Kick[] = { 0.43f, 0.43f, 0.37f, 0.43f, 0.37f, 0.46f, 0.46f };   ///< by KickE
constexpr float Snare[] = { 0.37f, 0.26f, 0.43f, 0.31f, 0.40f, 0.31f };         ///< by SnareE
constexpr float Hat = 0.37f;                                                    ///< closed and open
constexpr float Ride = 0.24f;                                                   ///< ride
constexpr float Tom = 0.45f;                                                    ///< toms
constexpr float Crash = 0.24f;                                                  ///< crash
constexpr float Riser = 0.20f;                                                  ///< the sweep
constexpr float Bass[] = { 0.35f, 0.54f, 0.54f, 0.26f, 0.31f, 0.31f, 0.31f, 0.56f, 0.32f, 0.29f };   ///< by SBassE
constexpr float Arp[] = { 0.28f, 0.22f, 0.14f, 0.24f, 0.22f };                  ///< by SArpE
constexpr float Pad[] = { 0.070f, 0.080f, 0.16f, 0.085f, 0.085f };              ///< by SPadE
constexpr float Stab[] = { 0.09f, 0.18f, 0.18f, 0.13f, 0.09f };               ///< by StabE
constexpr float Lead[] = { 0.12f, 0.13f, 0.18f, 0.21f, 0.14f };                 ///< by SLeadE
}   // namespace gain

}   // namespace

void CoreKit::start( const StationDef &station, uint32_t seed )
{
    *this = CoreKit{};
    m_station = &station;
    m_noise.m_s = seed | 1u;
    m_noise2.m_s = ( seed * 2654435761u ) | 1u;
    const int snare = station.m_machine[static_cast<size_t>( DrumPartE::SNARE )].m_type;
    static const float snareF[] = { 1300, 2400, 2800, 3600, 1900, 3000 };
    m_snareF.set( snareF[std::clamp( snare, 0, 5 )], snare == static_cast<int>( SnareE::CLAP ) ? 1.6f : 0.8f );
    m_snareF2 = m_snareF;
    m_hatF.set( 8200.0f, 0.7f );
    m_rideF.set( 5200.0f, 0.8f );
    m_crashF.set( 5000.0f, 0.6f );
    m_crashF2 = m_crashF;
    m_kickF.set( 3200.0f, 0.7f );
}

void CoreKit::strike( DrumPartE m, float vel, float pitch )
{
    Struck &s = m_drum[static_cast<size_t>( m )];
    s.m_t = 0.0f;
    s.m_vel = vel;
    s.m_pitch = pitch;
    s.m_ph = s.m_ph2 = 0.0f;
    // A closed hat stops the open one.
    if ( m == DrumPartE::HAT ) m_drum[static_cast<size_t>( DrumPartE::OPENHAT )].m_t = 99.0f;
}

void CoreKit::rise( float seconds )
{
    m_riseT = 0.0f;
    m_riseLen = seconds;
}

Stereo CoreKit::drums()
{
    ++m_tick;
    Stereo   out;
    Struck &k = m_drum[static_cast<size_t>( DrumPartE::KICK )];
    if ( k.m_t < 1.0f )
    {
        // Start and resting pitch, how fast it falls, how fast it dies, the click.
        struct Shape
        {
            float m_base, m_drop, m_fall, m_die, m_click, m_drive;
        };
        static const Shape shapes[] = {
            { 50, 110, 28, 8.5f, 0.25f, 1.6f },  { 52, 170, 42, 10.0f, 0.55f, 2.2f }, { 44, 60, 16, 3.2f, 0.10f, 1.3f },
            { 58, 95, 24, 11.0f, 0.45f, 1.4f },  { 55, 260, 18, 5.0f, 0.35f, 6.0f },  { 62, 90, 32, 15.0f, 0.40f, 1.8f },
            { 48, 55, 22, 9.0f, 0.0f, 1.2f },
        };
        const int    type = std::clamp( m_station->m_machine[0].m_type, 0, 6 );
        const Shape &sh = shapes[type];
        const float  f = sh.m_base + sh.m_drop * decayed( -k.m_t * sh.m_fall );
        const float  body = wave( k.m_ph, f ) * decayed( -k.m_t * sh.m_die ) * std::min( 1.0f, k.m_t * 2000.0f );
        float        y = std::tanh( body * sh.m_drive ) / std::tanh( sh.m_drive );
        if ( k.m_t < 0.02f ) y += m_kickF.band( m_noise.next() ) * decayed( -k.m_t * 500.0f ) * sh.m_click;
        y *= k.m_vel * gain::Kick[type];
        out.l += y;
        out.r += y;
        k.m_t += Dt;
    }
    Struck &s = m_drum[static_cast<size_t>( DrumPartE::SNARE )];
    if ( s.m_t < 0.6f )
    {
        const int   type = std::clamp( m_station->m_machine[1].m_type, 0, 5 );
        const float t = s.m_t;
        float       l = 0.0f, r = 0.0f;
        switch ( static_cast<SnareE>( type ) )
        {
        case SnareE::CLAP:
        {   // Three hands a hair apart, then the room.
            const float env = t < 0.027f ? decayed( -std::fmod( t, 0.009f ) * 380.0f ) : decayed( -( t - 0.027f ) * 22.0f ) * 0.8f;
            l = m_snareF.band( m_noise.next() ) * env * 2.0f;
            r = m_snareF2.band( m_noise2.next() ) * env * 2.0f;
            break;
        }
        case SnareE::GATED:
        {   // The big room of the eighties, shut off after a fifth of a second.
            const float body = wave( s.m_ph, 185.0f ) * decayed( -t * 22.0f );
            const float room = t < 0.2f ? 0.75f - t * 1.2f : decayed( -( t - 0.2f ) * 90.0f ) * 0.51f;
            l = body + m_snareF.band( m_noise.next() ) * ( decayed( -t * 30.0f ) + room );
            r = body + m_snareF2.band( m_noise2.next() ) * ( decayed( -t * 30.0f ) + room );
            break;
        }
        case SnareE::SNAP: l = r = m_snareF.band( m_noise.next() ) * decayed( -t * 55.0f ) * 2.2f; break;
        case SnareE::BREAK:
            l = r = wave( s.m_ph, 205.0f ) * decayed( -t * 26.0f ) + m_snareF.band( m_noise.next() ) * decayed( -t * 20.0f ) * 1.4f;
            break;
        case SnareE::RIM:
            l = r = wave( s.m_ph, 820.0f ) * decayed( -t * 80.0f ) + m_snareF.band( m_noise.next() ) * decayed( -t * 110.0f ) * 1.5f;
            break;
        case SnareE::NOISE: l = r = m_snareF.band( m_noise.next() ) * decayed( -t * 17.0f ) * 1.6f; break;
        }
        const float a = s.m_vel * gain::Snare[type];
        out.l += l * a;
        out.r += r * a;
        s.m_t += Dt;
    }
    Struck &tom = m_drum[static_cast<size_t>( DrumPartE::TOM )];
    if ( tom.m_t < 0.5f )
    {
        const float f = ( tom.m_pitch > 0.0f ? tom.m_pitch : 110.0f ) * ( 1.0f + 0.6f * decayed( -tom.m_t * 30.0f ) );
        const float y = wave( tom.m_ph, f ) * decayed( -tom.m_t * 9.0f ) * tom.m_vel * gain::Tom;
        out.l += y;
        out.r += y;
        tom.m_t += Dt;
    }
    return out;
}

Stereo CoreKit::cymbals()
{
    Stereo        out;
    const float  n = m_noise.next();
    const size_t hat = static_cast<size_t>( DrumPartE::HAT ), open = static_cast<size_t>( DrumPartE::OPENHAT );
    Struck      &h = m_drum[hat];
    Struck      &o = m_drum[open];
    if ( h.m_t < 0.2f || o.m_t < 0.5f )
    {
        const float x = m_hatF.high( n );
        float       y = 0.0f;
        if ( h.m_t < 0.2f )
        {
            y += x * decayed( -h.m_t * 65.0f ) * h.m_vel;
            h.m_t += Dt;
        }
        if ( o.m_t < 0.5f )
        {
            y += x * decayed( -o.m_t * 11.0f ) * o.m_vel * 0.8f;
            o.m_t += Dt;
        }
        y *= gain::Hat;
        out.l += y * 0.85f;
        out.r += y * 1.15f;
    }
    Struck &ride = m_drum[static_cast<size_t>( DrumPartE::RIDE )];
    if ( ride.m_t < 1.2f )
    {
        const float t = ride.m_t;
        ride.m_t += Dt;
        const float metal = turn( 3200.0f * t ) * turn( 4730.0f * t ) + turn( 6100.0f * t + turn( 2413.0f * t ) );
        const float y = ( metal * 0.35f + m_rideF.high( m_noise2.next() ) * 0.5f ) * decayed( -t * 4.5f ) * ride.m_vel *
                        gain::Ride;
        out.l += y * 1.1f;
        out.r += y * 0.9f;
    }
    Struck &crash = m_drum[static_cast<size_t>( DrumPartE::CRASH )];
    if ( crash.m_t < 2.0f )
    {
        const float a = decayed( -crash.m_t * 2.6f ) * crash.m_vel * gain::Crash;
        out.l += m_crashF.high( n ) * a;
        out.r += m_crashF2.high( m_noise2.next() ) * a;
        crash.m_t += Dt;
    }
    if ( m_riseT < m_riseLen )
    {
        const float p = m_riseT / m_riseLen;
        if ( ( m_tick & 31 ) == 0 ) m_riserF.set( 300.0f + 7500.0f * p * p, 2.0f );
        const float y = m_riserF.band( m_noise2.next() ) * p * p * gain::Riser;
        out.l += y;
        out.r += y;
        m_riseT += Dt;
    }
    return out;
}

void CoreKit::bass( float midi, float hold, bool accent, bool slide )
{
    m_bassTarget = mtof( midi );
    const bool sounding = m_bassT < m_bassHold + 0.02f;
    m_bassHold = hold;
    m_bassAccent = accent ? 1.35f : 1.0f;
    if ( slide && sounding )
    {
        m_bassHold += m_bassT;
        return;
    }
    m_bassF = m_bassTarget;
    m_bassT = 0.0f;
}

float CoreKit::bassTick()
{
    if ( m_station == nullptr || m_bassT > m_bassHold + 0.3f ) return 0.0f;
    const SynthDef &d = m_station->m_synth[static_cast<size_t>( SynthPartE::BASS )];
    const SBassE    type = static_cast<SBassE>( d.m_type );
    const float     t = m_bassT;
    const bool      held = t < m_bassHold;
    m_bassT += Dt;
    m_bassEnv += ( ( held ? 1.0f : 0.0f ) - m_bassEnv ) * ( held ? 0.02f : 0.006f );
    m_bassF += ( m_bassTarget - m_bassF ) * ( type == SBassE::ACID || type == SBassE::EIGHT ? 0.0012f : 0.01f );
    const float f = m_bassF;
    const bool  moving = ( m_tick & 15 ) == 0;
    const float wide = 0.45f + 0.55f * m_openNow;
    auto        filter = [&]( float base, float sweep, float fall, float q )
    {
        if ( moving ) m_bassFilter.set( ( base + sweep * m_bassAccent * decayed( -t * fall ) ) * wide, q );
    };
    float y = 0.0f;
    switch ( type )
    {
    case SBassE::OCTAVE:
        filter( 260, 1900, 16, 1.4f );
        y = m_bassFilter.low( saw( m_bassPh[0], f * 0.996f ) + saw( m_bassPh[1], f * 1.004f ) ) * 0.6f +
            wave( m_bassPh[2], f * 0.5f ) * 0.35f;
        y *= 0.55f + 0.45f * decayed( -t * 7.0f );
        break;
    case SBassE::ROLL:
        filter( 140, 1500, 40, 1.8f );
        y = m_bassFilter.low( saw( m_bassPh[0], f ) ) + wave( m_bassPh[1], f ) * 0.5f;
        y *= 0.5f + 0.5f * decayed( -t * 14.0f );
        break;
    case SBassE::ACID:
        filter( 190, 2400, m_bassAccent > 1.0f ? 9.0f : 16.0f, 4.5f );
        y = std::tanh( m_bassFilter.low( saw( m_bassPh[0], f ) ) * 1.4f ) * 0.8f + wave( m_bassPh[1], f ) * 0.3f;
        y *= m_bassAccent;
        break;
    case SBassE::REESE:
        if ( moving ) m_bassFilter.set( ( 380.0f + 260.0f * turn( 0.23f * t + 0.3f ) + 260.0f ) * wide, 1.2f );
        y = m_bassFilter.low( saw( m_bassPh[0], f * 0.987f ) + saw( m_bassPh[1], f * 1.013f ) ) * 0.55f +
            wave( m_bassPh[2], f ) * 0.5f;
        break;
    case SBassE::SUB: y = std::tanh( wave( m_bassPh[0], f ) * 1.8f ) * 0.9f + wave( m_bassPh[1], f * 2.0f ) * 0.12f; break;
    case SBassE::EIGHT:
        y = std::tanh( wave( m_bassPh[0], f * ( 1.0f + 0.9f * decayed( -t * 55.0f ) ) ) * 2.2f ) * decayed( -t * 1.4f );
        break;
    case SBassE::LOG:
    {   // The log drum: a knock that falls in pitch into its note.
        const float w = f * ( 1.0f + 0.55f * decayed( -t * 28.0f ) );
        y = std::tanh( ( wave( m_bassPh[0], w ) + wave( m_bassPh[1], w * 2.0f ) * 0.45f * decayed( -t * 18.0f ) ) * 2.4f ) *
            ( 0.25f + 0.75f * decayed( -t * 6.0f ) );
        break;
    }
    case SBassE::FM:
    {
        const float mod = wave( m_bassPh[1], f ) * ( 0.28f * decayed( -t * 9.0f ) * m_bassAccent + 0.06f );
        y = turn( m_bassPh[0] + mod + 1.0f ) * ( 0.45f + 0.55f * decayed( -t * 5.0f ) );
        m_bassPh[0] += f * Dt;
        m_bassPh[0] -= std::floor( m_bassPh[0] );
        break;
    }
    case SBassE::SQUARE:
        filter( 500, 1400, 18, 1.0f );
        y = m_bassFilter.low( pulse( m_bassPh[0], f ) ) * 0.7f + wave( m_bassPh[1], f ) * 0.3f;
        break;
    case SBassE::DRIVE:
        filter( 500, 2200, 9, 2.0f );
        y = m_bassFilter.low( std::tanh( ( saw( m_bassPh[0], f ) + pulse( m_bassPh[1], f * 1.006f, 0.35f ) ) * 4.0f ) ) * 0.6f +
            wave( m_bassPh[2], f ) * 0.3f;
        break;
    }
    return y * m_bassEnv * gain::Bass[std::clamp( d.m_type, 0, 9 )];
}

void CoreKit::arp( float midi, float hold, float vel )
{
    Osc &o = m_arp[static_cast<size_t>( m_arpNext )];
    m_arpNext = ( m_arpNext + 1 ) % static_cast<int>( m_arp.size() );
    o.m_t = 0.0f;
    o.m_hold = hold;
    o.m_vel = vel;
    o.m_f = mtof( midi );
}

void CoreKit::trackerChord( const float *midi, int n, float rate )
{
    m_trackN = std::min( 4, n );
    for ( int i = 0; i < m_trackN; ++i ) m_trackF[i] = mtof( midi[i] );
    m_trackRate = rate;
}

Stereo CoreKit::arpTick()
{
    Stereo           out;
    const SynthDef &d = m_station->m_synth[static_cast<size_t>( SynthPartE::ARP )];
    const SArpE     type = static_cast<SArpE>( d.m_type );
    const bool      moving = ( m_tick & 15 ) == 0;
    const float     wide = 0.35f + 0.65f * m_openNow;
    if ( moving ) m_openNow += ( m_open - m_openNow ) * 0.01f;
    m_trackT += Dt;
    for ( int i = 0; i < static_cast<int>( m_arp.size() ); ++i )
    {
        Osc &o = m_arp[static_cast<size_t>( i )];
        if ( o.m_t > o.m_hold + 0.25f ) continue;
        const float t = o.m_t;
        o.m_t += Dt;
        const float env = std::min( 1.0f, t * 900.0f ) * ( t < o.m_hold ? 1.0f : decayed( -( t - o.m_hold ) * 22.0f ) );
        float       y = 0.0f;
        switch ( type )
        {
        case SArpE::PLUCK:
            if ( moving ) o.m_filter.set( ( 500.0f + 5200.0f * decayed( -t * 14.0f ) ) * wide, 1.3f );
            y = o.m_filter.low( saw( o.m_ph[0], o.m_f ) + pulse( o.m_ph[1], o.m_f * 1.003f, 0.3f ) ) * 0.6f * decayed( -t * 5.0f );
            break;
        case SArpE::PULSE:
            if ( moving ) o.m_filter.set( 7000.0f * wide, 0.8f );
            y = o.m_filter.low( pulse( o.m_ph[0], o.m_f, 0.16f ) ) * decayed( -t * 6.5f );
            break;
        case SArpE::TRACKER:
        {
            // The chord goes round within the step, above the step's tone.
            const int   k = m_trackN ? static_cast<int>( m_trackT * m_trackRate ) % m_trackN : 0;
            const float f = m_trackN && i == ( m_arpNext + 3 ) % 4 ? m_trackF[k] * ( o.m_f > m_trackF[0] * 1.9f ? 2.0f : 1.0f ) : o.m_f;
            y = pulse( o.m_ph[0], f, 0.5f ) * decayed( -t * 4.0f ) * 0.8f;
            break;
        }
        case SArpE::GLASS:
        {
            const float mod = wave( o.m_ph[1], o.m_f * 3.5f ) * 0.22f * decayed( -t * 9.0f );
            y = turn( o.m_ph[0] + mod + 1.0f ) * decayed( -t * 4.5f );
            o.m_ph[0] += o.m_f * Dt;
            o.m_ph[0] -= std::floor( o.m_ph[0] );
            break;
        }
        case SArpE::SQUELCH:
            // A resonant filter whose depth wanders over some bars: the line changes its face as it goes.
            if ( moving )
                o.m_filter.set( ( 280.0f + ( 2800.0f + 2400.0f * turn( 0.071f * m_trackT ) ) * decayed( -t * 18.0f ) ) * wide,
                                4.0f + 2.0f * turn( 0.113f * m_trackT + 0.25f ) );
            y = o.m_filter.low( saw( o.m_ph[0], o.m_f ) ) * 0.75f * decayed( -t * 3.0f );
            break;
        }
        y *= env * o.m_vel;
        // Ping and pong: tracker voices stand hard left and right as on an Amiga, the others lean.
        const float pan = type == SArpE::TRACKER ? ( i & 1 ? 0.75f : -0.75f ) : ( i & 1 ? 0.35f : -0.35f );
        out.l += y * ( 1.0f - pan );
        out.r += y * ( 1.0f + pan );
    }
    const float g = gain::Arp[std::clamp( d.m_type, 0, 4 )];
    out.l *= g;
    out.r *= g;
    return out;
}

void CoreKit::pad( const float *midi, int n, float hold )
{
    m_padN = std::min( 4, n );
    for ( int i = 0; i < m_padN; ++i ) m_padF[i] = mtof( midi[i] );
    m_padHold = hold;
}

void CoreKit::stab( const float *midi, int n, float vel, float hold )
{
    for ( int i = 0; i < 4; ++i )
    {
        Osc &o = m_stab[static_cast<size_t>( i )];
        if ( i >= n )
        {
            o.m_t = 99.0f;
            continue;
        }
        o.m_t = 0.0f;
        o.m_hold = hold;
        o.m_vel = vel;
        o.m_f = mtof( midi[i] );
    }
}

Stereo CoreKit::chordTick()
{
    Stereo           out;
    const bool      moving = ( m_tick & 31 ) == 0;
    const float     wide = 0.3f + 0.7f * m_openNow;
    const SynthDef &pd = m_station->m_synth[static_cast<size_t>( SynthPartE::PAD )];
    const bool      on = m_padHold > 0.0f;
    m_padHold -= Dt;
    m_lfo += 0.19f * Dt;
    if ( m_lfo >= 16.0f ) m_lfo -= 16.0f;
    const SPadE pad = static_cast<SPadE>( pd.m_type );
    const float attack = pad == SPadE::STRINGS ? 0.00006f : 0.00025f;
    m_padEnv += ( ( on ? 1.0f : 0.0f ) - m_padEnv ) * ( on ? attack : 0.0001f );
    m_gate += ( m_gateTarget - m_gate ) * 0.008f;
    if ( m_padN > 0 && m_padEnv > 1e-4f && pd.m_level > 0.0f )
    {
        float l = 0.0f, r = 0.0f;
        for ( int i = 0; i < m_padN; ++i )
        {
            const float f = m_padF[i];
            float      *ph = &m_padPh[i * 3];
            switch ( pad )
            {
            case SPadE::SAW:
            case SPadE::STRINGS:
            case SPadE::CHOIR:
            {
                const float a = saw( ph[0], f * 0.993f ), b = saw( ph[1], f * 1.0075f ), c = saw( ph[2], f * 1.001f );
                l += a + c * 0.5f;
                r += b + c * 0.5f;
                break;
            }
            case SPadE::PWM:
            {
                const float duty = 0.5f + 0.32f * turn( m_lfo * 2.0f + 0.21f * static_cast<float>( i ) );
                const float a = pulse( ph[0], f * 0.996f, duty ), b = pulse( ph[1], f * 1.005f, 1.0f - duty );
                l += a + b * 0.3f;
                r += b + a * 0.3f;
                break;
            }
            case SPadE::ORGAN:
            {
                const float a = wave( ph[0], f ) + wave( ph[1], f * 2.003f ) * 0.6f + wave( ph[2], f * 3.0f ) * 0.35f;
                l += a;
                r += a;
                break;
            }
            }
        }
        if ( pad == SPadE::CHOIR )
        {   // Two formants of an open vowel.
            if ( moving )
            {
                m_padL.set( 650.0f + 90.0f * turn( m_lfo ), 5.0f );
                m_padL2.set( 1150.0f, 6.0f );
                m_padR = m_padL.m_ic1 == 0.0f ? m_padL : m_padR;
                m_padR.set( 700.0f + 90.0f * turn( m_lfo + 0.5f ), 5.0f );
                m_padR2.set( 1100.0f, 6.0f );
            }
            l = m_padL.band( l ) + m_padL2.band( l ) * 0.6f;
            r = m_padR.band( r ) + m_padR2.band( r ) * 0.6f;
        }
        else
        {
            if ( moving )
            {
                const float cut = ( pad == SPadE::STRINGS ? 3200.0f : pad == SPadE::ORGAN ? 5000.0f : 2400.0f ) * wide *
                                  ( 1.0f + 0.25f * turn( m_lfo ) );
                m_padL.set( cut, 0.9f );
                m_padR.set( cut * 1.07f, 0.9f );
            }
            l = m_padL.low( l );
            r = m_padR.low( r );
        }
        const float g = m_padEnv * m_gate * gain::Pad[std::clamp( pd.m_type, 0, 4 )] * pd.m_level;
        out.l += l * g;
        out.r += r * g;
    }

    const SynthDef &sd = m_station->m_synth[static_cast<size_t>( SynthPartE::STAB )];
    if ( sd.m_level <= 0.0f ) return out;
    const StabE stab = static_cast<StabE>( sd.m_type );
    float       l = 0.0f, r = 0.0f;
    // The filtered loop of French house opens and shuts over about two bars.
    m_stabLoop += 0.26f * Dt;
    m_stabLoop -= std::floor( m_stabLoop );
    for ( int i = 0; i < 4; ++i )
    {
        Osc &o = m_stab[static_cast<size_t>( i )];
        if ( o.m_t > o.m_hold + 0.2f ) continue;
        const float t = o.m_t;
        o.m_t += Dt;
        const float env = std::min( 1.0f, t * 600.0f ) * ( t < o.m_hold ? 1.0f : decayed( -( t - o.m_hold ) * 30.0f ) );
        float       y = 0.0f;
        switch ( stab )
        {
        case StabE::RAVE:
            y = ( saw( o.m_ph[0], o.m_f * 0.99f ) + saw( o.m_ph[1], o.m_f * 1.011f ) + pulse( o.m_ph[2], o.m_f * 2.0f, 0.4f ) * 0.5f ) *
                decayed( -t * 3.5f );
            break;
        case StabE::HOUSEPIANO:
            y = ( wave( o.m_ph[0], o.m_f ) + wave( o.m_ph[1], o.m_f * 2.003f ) * 0.55f * decayed( -t * 4.0f ) +
                  wave( o.m_ph[2], o.m_f * 3.008f ) * 0.4f * decayed( -t * 8.0f ) ) *
                decayed( -t * 3.2f );
            break;
        case StabE::BRASS:
            if ( moving ) o.m_filter.set( ( 500.0f + 3600.0f * ( 1.0f - decayed( -t * 28.0f ) ) * ( 0.4f + 0.6f * decayed( -t * 5.0f ) ) ) * wide, 1.0f );
            y = o.m_filter.low( saw( o.m_ph[0], o.m_f * 0.995f ) + saw( o.m_ph[1], o.m_f * 1.006f ) ) * 1.2f;
            break;
        case StabE::ORGAN:
            y = ( wave( o.m_ph[0], o.m_f ) + wave( o.m_ph[1], o.m_f * 2.0f ) * 0.6f + wave( o.m_ph[2], o.m_f * 3.0f ) * 0.4f ) *
                ( 0.6f + 0.6f * decayed( -t * 40.0f ) );
            break;
        case StabE::FILTER:
            if ( moving ) o.m_filter.set( ( 320.0f + 2600.0f * ( 0.5f - 0.5f * turn( m_stabLoop + 0.25f ) ) ) * ( 0.5f + 0.5f * wide ), 2.6f );
            y = o.m_filter.low( saw( o.m_ph[0], o.m_f * 0.996f ) + saw( o.m_ph[1], o.m_f * 1.005f ) );
            break;
        }
        y *= env * o.m_vel;
        const float pan = i & 1 ? 0.3f : -0.3f;
        l += y * ( 1.0f - pan );
        r += y * ( 1.0f + pan );
    }
    const float g = gain::Stab[std::clamp( sd.m_type, 0, 4 )] * sd.m_level;
    out.l += l * g;
    out.r += r * g;
    return out;
}

void CoreKit::lead( float midi, float vel, float hold, bool glide )
{
    m_leadTarget = mtof( midi );
    const bool sounding = m_leadT < m_leadHold + 0.03f;
    m_leadVel = vel;
    m_leadHold = hold;
    if ( !( glide && sounding ) )
    {
        m_leadF = m_leadTarget;
        m_leadT = 0.0f;
    }
    else
        m_leadHold += m_leadT;
}

float CoreKit::leadTick()
{
    const SynthDef &d = m_station->m_synth[static_cast<size_t>( SynthPartE::SYNTH )];
    if ( m_leadT > m_leadHold + 0.4f ) return 0.0f;
    const SLeadE type = static_cast<SLeadE>( d.m_type );
    const float  t = m_leadT;
    const bool   held = t < m_leadHold;
    m_leadT += Dt;
    m_leadEnv += ( ( held ? 1.0f : 0.0f ) - m_leadEnv ) * ( held ? 0.006f : 0.0009f );
    m_leadF += ( m_leadTarget - m_leadF ) * ( type == SLeadE::SQUARE ? 0.0016f : 0.006f );
    const float vib = t > 0.18f ? 1.0f + 0.006f * turn( 5.5f * t ) : 1.0f;
    const float f = m_leadF * vib;
    const bool  moving = ( m_tick & 15 ) == 0;
    const float wide = 0.55f + 0.45f * m_openNow;
    float       y = 0.0f;
    switch ( type )
    {
    case SLeadE::SUPER:
        if ( moving ) m_leadFilter.set( 6200.0f * wide, 0.8f );
        y = m_leadFilter.low( saw( m_leadPh[0], f * 0.988f ) + saw( m_leadPh[1], f * 0.9945f ) + saw( m_leadPh[2], f ) +
                              saw( m_leadPh[3], f * 1.0057f ) + saw( m_leadPh[4], f * 1.0121f ) ) * 0.34f;
        break;
    case SLeadE::SQUARE:
        if ( moving ) m_leadFilter.set( 4200.0f * wide, 0.9f );
        y = m_leadFilter.low( pulse( m_leadPh[0], f, 0.5f ) * 0.7f + pulse( m_leadPh[1], f * 1.004f, 0.25f ) * 0.45f );
        break;
    case SLeadE::SYNC:
    {   // A second saw cut off by the first, its pitch falling: the tearing edge of sync.
        const float before = m_leadPh[0];
        const float m = saw( m_leadPh[0], f );
        if ( m_leadPh[0] < before ) m_leadPh[1] = 0.0f;
        if ( moving ) m_leadFilter.set( 5200.0f * wide, 0.8f );
        y = m_leadFilter.low( saw( m_leadPh[1], f * ( 1.6f + 1.4f * decayed( -t * 5.0f ) ) ) * 0.7f + m * 0.3f );
        break;
    }
    case SLeadE::WHISTLE:
        if ( moving ) m_leadFilter.set( std::min( 9000.0f, m_leadTarget * 2.0f ), 3.0f );
        y = wave( m_leadPh[0], f ) + wave( m_leadPh[1], f * 2.0f ) * 0.1f + m_leadFilter.band( m_noise2.next() ) * 0.12f;
        break;
    case SLeadE::BRASS:
        if ( moving ) m_leadFilter.set( ( 700.0f + 3600.0f * ( 1.0f - decayed( -t * 22.0f ) ) * ( 0.5f + 0.5f * decayed( -t * 3.0f ) ) ) * wide, 1.1f );
        y = m_leadFilter.low( saw( m_leadPh[0], f * 0.996f ) + saw( m_leadPh[1], f * 1.004f ) ) * 0.65f;
        break;
    }
    return y * m_leadEnv * m_leadVel * gain::Lead[std::clamp( d.m_type, 0, 4 )];
}

}   // namespace sunstreak
