/**
 * @file PlaceSynth.cpp
 * @brief The instruments and the mixing of the places' sounds. What each sound plays is PlacePhrases.cpp.
 * @author Rene Weller
 */
#include "PlaceSynth.h"

#include <algorithm>
#include <cmath>

namespace sunstreak
{
namespace
{

using namespace dsp;

/** @brief One partial of struck metal. */
struct Partial
{
    float m_ratio;   ///< of the note's pitch
    float m_amp;     ///< loudness
    float m_decay;   ///< how fast it dies (1/s)
};

/** @brief The partials of every kind of metal, in MetalE's order (amplitude 0: not there). */
constexpr Partial Metals[static_cast<size_t>( MetalE::COUNT )][6] = {
    { { 0.5f, 0.35f, 0.7f }, { 1.0f, 0.8f, 1.2f }, { 1.19f, 0.6f, 1.5f }, { 1.5f, 0.25f, 2.0f }, { 2.0f, 0.7f, 1.8f }, { 2.74f, 0.35f, 3.2f } },
    { { 1.0f, 1.0f, 0.3f }, { 1.008f, 0.6f, 0.32f }, { 2.03f, 0.5f, 0.55f }, { 2.74f, 0.35f, 0.9f }, { 3.93f, 0.2f, 1.6f }, { 5.4f, 0.1f, 3.0f } },
    { { 1.0f, 0.8f, 2.6f }, { 2.32f, 0.5f, 3.2f }, { 3.02f, 0.35f, 4.0f }, { 4.23f, 0.3f, 5.0f }, { 5.9f, 0.15f, 7.0f }, { 0.0f, 0.0f, 0.0f } },
    { { 1.0f, 1.0f, 0.9f }, { 1.004f, 0.7f, 0.9f }, { 2.0f, 0.35f, 1.6f }, { 2.42f, 0.25f, 2.2f }, { 3.01f, 0.15f, 3.0f }, { 0.0f, 0.0f, 0.0f } },
    { { 1.0f, 1.0f, 2.2f }, { 2.76f, 0.3f, 6.0f }, { 5.4f, 0.12f, 12.0f }, { 1.013f, 0.6f, 2.4f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } },
    { { 1.0f, 1.0f, 1.8f }, { 2.76f, 0.45f, 3.0f }, { 5.4f, 0.2f, 5.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } },
    { { 1.0f, 1.0f, 9.0f }, { 1.47f, 0.7f, 11.0f }, { 2.09f, 0.5f, 14.0f }, { 2.56f, 0.3f, 18.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } },
    { { 1.0f, 1.0f, 3.5f }, { 5.95f, 0.22f, 9.0f }, { 2.02f, 0.12f, 6.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } },
    { { 1.0f, 1.0f, 4.0f }, { 2.0f, 0.55f, 5.0f }, { 3.01f, 0.22f, 7.0f }, { 4.1f, 0.08f, 10.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } } };

/**
 * @brief A sine from a phase, cheaply (a parabola bent into shape: off by less than 0.1 %).
 * @param[in] phase  0..1
 * @return -1..1
 */
inline float wave( float phase )
{
    float x = phase < 0.5f ? phase : phase - 1.0f;            // -0.5..0.5
    float y = 8.0f * x - 16.0f * x * std::abs( x );
    return y + 0.225f * ( y * std::abs( y ) - y );
}

/** @brief How each sound is brought to a common level (so that the loudness of data/sounds.txt means the same). */
constexpr float Trim[SoundCount] = {   // measured with --sound-test: about -24 dBFS RMS, peaks at most -8
    1.60f, 1.52f, 1.29f, 1.27f, 0.93f, 1.47f, 1.51f,   // church_bells .. gongs_chimes
    0.50f, 1.25f, 0.85f, 1.25f, 1.06f, 1.38f, 0.57f,   // call .. mariachi
    2.46f, 1.64f, 0.58f, 3.72f, 2.51f, 1.37f, 1.54f,   // oud .. steelpan
    0.41f, 3.51f, 0.62f, 0.93f, 0.76f, 1.08f, 1.82f,   // bagpipe .. tram_bell
    0.91f, 0.69f, 0.71f, 1.90f, 1.37f, 0.39f, 0.74f,   // train_horn .. seagulls
    0.79f, 1.29f, 1.51f, 0.79f, 0.97f, 0.52f, 0.58f,   // tropical_birds .. loons
    1.58f, 1.27f, 0.94f, 0.90f, 1.55f, 1.37f, 0.80f,   // frogs .. desert_wind
    0.80f, 0.90f };   // skua, generator

/**
 * @brief How much of a sound comes back from far walls and woods.
 * @param[in] s  the sound
 * @return 0..1
 */
float echoOf( SoundE s )
{
    switch ( s )
    {
    case SoundE::CALL: return 0.55f;
    case SoundE::LOONS:
    case SoundE::WOLVES: return 0.6f;
    case SoundE::ELEPHANTS:
    case SoundE::TRAIN_HORN:
    case SoundE::TRAIN_WHISTLE:
    case SoundE::HOWLERS:
    case SoundE::SHIP_HORN:
    case SoundE::HYENAS: return 0.4f;
    case SoundE::CHURCH_BELLS:
    case SoundE::TEMPLE_BELL:
    case SoundE::BAGPIPE: return 0.2f;
    default: return 0.0f;
    }
}

}   // namespace

void PlaceSynth::set( const SoundFeeds &feeds )
{
    for ( int k = 0; k < SoundSlots; ++k )
    {
        Slot            &s = m_slots[static_cast<size_t>( k )];
        const SoundFeed &f = feeds[static_cast<size_t>( k )];
        if ( f.m_id )
        {
            s.m_sound.store( static_cast<int>( f.m_sound ), std::memory_order_relaxed );
            s.m_gain.store( f.m_gain, std::memory_order_relaxed );
            s.m_pan.store( f.m_pan, std::memory_order_relaxed );
            s.m_pitch.store( f.m_pitch, std::memory_order_relaxed );
            s.m_muffle.store( f.m_muffle, std::memory_order_relaxed );
        }
        s.m_id.store( f.m_id, std::memory_order_release );
    }
}

void PlaceSynth::start( Slot &s, const PlaceNote &n )
{
    Voice *v = nullptr;
    for ( Voice &c : s.m_voices )
        if ( !c.m_on )
        {
            v = &c;
            break;
        }
    if ( !v ) return;   // all busy: better a note left out than one cut off
    v->m_on = true;
    v->m_note = n;
    v->m_t = 0.0f;
    v->m_phase = v->m_vib = v->m_am = 0.0f;
    v->m_f1 = v->m_f2 = v->m_lp = Svf{};
    v->m_noise.m_s = s.m_dice.m_s ^ 0x5A5A5A5Au;
    if ( !v->m_noise.m_s ) v->m_noise.m_s = 1;
    if ( n.m_ins == InstrumentE::METAL )
    {
        const Partial *p = Metals[static_cast<size_t>( n.m_metal )];
        for ( size_t k = 0; k < 6; ++k )
        {
            v->m_partPhase[k] = 0.0f;
            v->m_partEnv[k] = p[k].m_amp;
            v->m_partDecay[k] = std::exp( -p[k].m_decay * n.m_bright / SampleRate );
        }
        v->m_f1.set( std::min( n.m_f0 * 4.0f, 9000.0f ), 0.8f );
    }
    else if ( n.m_ins == InstrumentE::PLUCK )
    {
        // The string is filled with a burst of noise, duller for a duller pluck, without a standing offset.
        const int len = std::clamp( static_cast<int>( SampleRate / std::max( 48.0f, n.m_f0 ) ), 4, StringSize - 4 );
        v->m_string.fill( 0.0f );
        float lp = 0.0f, mean = 0.0f;
        for ( int i = 0; i < len; ++i )
        {
            lp += ( v->m_noise.next() - lp ) * ( 0.08f + 0.5f * n.m_bright );
            v->m_string[static_cast<size_t>( i )] = lp;
            mean += lp;
        }
        for ( int i = 0; i < len; ++i ) v->m_string[static_cast<size_t>( i )] -= mean / static_cast<float>( len );
        v->m_write = len;
        v->m_last = 0.0f;
        v->m_f1.set( 1800.0f + 4200.0f * n.m_bright, 0.7f );   // the body takes the edge off the pluck
    }
    else
    {
        if ( n.m_form1 > 0.0f ) v->m_f1.set( n.m_form1, n.m_q );
        if ( n.m_form2 > 0.0f ) v->m_f2.set( n.m_form2, n.m_q );
        if ( n.m_low > 0.0f ) v->m_lp.set( n.m_low, 0.7f );
        if ( n.m_ins == InstrumentE::NOISE ) v->m_f1.set( n.m_f0, n.m_q );
    }
}

float PlaceSynth::play( Voice &v, float shift )
{
    const PlaceNote &n = v.m_note;
    const float      u = std::min( 1.0f, v.m_t / n.m_dur );
    float            env = std::min( 1.0f, v.m_t / std::max( 0.002f, n.m_attack ) ) *
                std::clamp( ( n.m_dur - v.m_t ) / std::max( 0.004f, n.m_release ), 0.0f, 1.0f );
    env = env * env * ( 3.0f - 2.0f * env );
    float freq = u < n.m_glide ? n.m_f0 + ( n.m_f1 - n.m_f0 ) * ( u / std::max( 0.001f, n.m_glide ) )
                               : n.m_f1 + ( n.m_f2 - n.m_f1 ) * ( ( u - n.m_glide ) / std::max( 0.001f, 1.0f - n.m_glide ) );
    freq *= shift;
    float am = 1.0f, swing = 0.0f;
    if ( n.m_amRate > 0.0f )
    {
        v.m_am += n.m_amRate / SampleRate;
        if ( v.m_am >= 1.0f ) v.m_am -= 1.0f;
        swing = wave( v.m_am );
        am = 1.0f - n.m_amDepth * ( 0.5f - 0.5f * swing );
    }
    if ( n.m_vibRate > 0.0f )
    {
        v.m_vib += n.m_vibRate / SampleRate;
        if ( v.m_vib >= 1.0f ) v.m_vib -= 1.0f;
        // The vibrato grows into a held note, as a singer's does.
        freq *= 1.0f + n.m_vibDepth * wave( v.m_vib ) * std::min( 1.0f, v.m_t * 2.5f );
    }
    float y = 0.0f;
    switch ( n.m_ins )
    {
    case InstrumentE::METAL:
    {
        const Partial *p = Metals[static_cast<size_t>( n.m_metal )];
        for ( size_t k = 0; k < 6; ++k )
        {
            const float f = freq * p[k].m_ratio;
            if ( v.m_partEnv[k] < 0.001f || f > 15000.0f ) continue;
            v.m_partPhase[k] += f / SampleRate;
            if ( v.m_partPhase[k] >= 1.0f ) v.m_partPhase[k] -= 1.0f;
            y += wave( v.m_partPhase[k] ) * v.m_partEnv[k];
            v.m_partEnv[k] *= v.m_partDecay[k];
        }
        y *= 0.4f;
        if ( n.m_breath > 0.0f && v.m_t < 0.03f ) y += v.m_f1.low( v.m_noise.next() ) * ( 1.0f - v.m_t / 0.03f ) * n.m_breath;
        break;
    }
    case InstrumentE::PLUCK:
    {
        float delay = SampleRate / std::max( 48.0f, freq ) - 0.5f;
        if ( n.m_buzz > 0.0f ) delay += n.m_buzz * std::abs( v.m_last ) * 6.0f;   // the string shortens against the bridge
        delay = std::clamp( delay, 2.0f, static_cast<float>( StringSize - 3 ) );
        const float at = static_cast<float>( v.m_write ) - delay + static_cast<float>( StringSize );
        const int   i = static_cast<int>( at );
        const float frac = at - static_cast<float>( i );
        const float a = v.m_string[static_cast<size_t>( i & ( StringSize - 1 ) )];
        const float b = v.m_string[static_cast<size_t>( ( i + 1 ) & ( StringSize - 1 ) )];
        const float out = a + ( b - a ) * frac;
        const float soft = 0.5f * ( out + v.m_last );
        const float keep = 0.996f - 0.004f * ( 1.0f - n.m_bright );
        v.m_string[static_cast<size_t>( v.m_write & ( StringSize - 1 ) )] =
            ( soft + ( out - soft ) * n.m_bright * 0.6f ) * keep;
        v.m_last = out;
        ++v.m_write;
        y = v.m_f1.low( out );
        break;
    }
    case InstrumentE::TONE:
    {
        float x;
        if ( n.m_wave == WaveE::SINE )
        {
            v.m_phase += freq / SampleRate;
            if ( v.m_phase >= 1.0f ) v.m_phase -= 1.0f;
            float twice = v.m_phase * 2.0f;
            if ( twice >= 1.0f ) twice -= 1.0f;
            x = wave( v.m_phase ) + 0.18f * wave( twice );
        }
        else
            x = n.m_wave == WaveE::SAW ? saw( v.m_phase, freq ) : pulse( v.m_phase, freq, 0.28f );
        if ( n.m_breath > 0.0f ) x += v.m_noise.next() * n.m_breath;
        if ( n.m_form1 > 0.0f )
        {
            if ( n.m_wah > 0.0f && ( m_ticks & 31 ) == 0 )
                v.m_f1.set( n.m_form1 * ( 1.0f + n.m_wah * swing ), n.m_q );
            float formed = v.m_f1.band( x );
            if ( n.m_form2 > 0.0f ) formed += 0.6f * v.m_f2.band( x );
            x = formed * ( 2.0f / n.m_q ) + 0.08f * x;
        }
        y = n.m_low > 0.0f ? v.m_lp.low( x ) : x;
        break;
    }
    case InstrumentE::NOISE:
    {
        if ( ( m_ticks & 31 ) == 0 ) v.m_f1.set( freq, n.m_q );
        y = v.m_f1.band( v.m_noise.next() ) * ( 2.0f / std::sqrt( n.m_q ) );
        break;
    }
    }
    v.m_t += 1.0f / SampleRate;
    if ( v.m_t >= n.m_dur ) v.m_on = false;
    return y * env * am * n.m_amp;
}

void PlaceSynth::render( float &l, float &r, float gain )
{
    ++m_ticks;
    float send = 0.0f;
    for ( Slot &s : m_slots )
    {
        const uint32_t want = s.m_id.load( std::memory_order_acquire );
        if ( want != s.m_now && s.m_level < 0.0005f )
        {
            // Silent: take over the new source and compose its first phrase.
            s.m_now = want;
            s.m_level = 0.0f;
            for ( Voice &v : s.m_voices ) v.m_on = false;
            if ( want )
            {
                s.m_playing = static_cast<SoundE>( s.m_sound.load( std::memory_order_relaxed ) );
                s.m_dice.m_s = want * 2654435761u | 1u;
                s.m_side = s.m_pan.load( std::memory_order_relaxed );
                s.m_shift = s.m_pitch.load( std::memory_order_relaxed );
                s.m_wall = s.m_muffle.load( std::memory_order_relaxed );
                s.m_wallLp = s.m_dc = Svf{};
                s.m_dc.set( 45.0f, 0.7f );
                s.m_wallLp.set( 16000.0f, 0.6f );
                composePhrase( s.m_playing, s.m_dice, s.m_phrase );
                s.m_clock = 0.0f;
                s.m_next = 0;
            }
        }
        if ( !s.m_now ) continue;
        const float target = want == s.m_now ? s.m_gain.load( std::memory_order_relaxed ) : 0.0f;
        // Fading in slowly, out a little faster.
        s.m_level += ( target - s.m_level ) * ( target > s.m_level ? 0.00012f : 0.0004f );
        if ( want == s.m_now )
        {
            s.m_side += ( s.m_pan.load( std::memory_order_relaxed ) - s.m_side ) * 0.0003f;
            s.m_shift += ( s.m_pitch.load( std::memory_order_relaxed ) - s.m_shift ) * 0.0003f;
            s.m_wall += ( s.m_muffle.load( std::memory_order_relaxed ) - s.m_wall ) * 0.0003f;
        }
        while ( s.m_next < s.m_phrase.m_count && s.m_phrase.m_notes[static_cast<size_t>( s.m_next )].m_at <= s.m_clock )
            start( s, s.m_phrase.m_notes[static_cast<size_t>( s.m_next++ )] );
        s.m_clock += 1.0f / SampleRate;
        if ( s.m_clock >= s.m_phrase.m_length && s.m_next >= s.m_phrase.m_count )
        {
            composePhrase( s.m_playing, s.m_dice, s.m_phrase );
            s.m_clock = 0.0f;
            s.m_next = 0;
        }
        float y = 0.0f;
        for ( Voice &v : s.m_voices )
            if ( v.m_on ) y += play( v, s.m_shift );
        y *= Trim[static_cast<size_t>( s.m_playing )];
        if ( s.m_wall > 0.01f )
        {
            if ( ( m_ticks & 31 ) == 0 ) s.m_wallLp.set( 16000.0f * std::pow( 700.0f / 16000.0f, s.m_wall ), 0.6f );
            y = s.m_wallLp.low( y );
        }
        // (The speck of offset keeps the filter's state from sinking into denormal numbers in the pauses.)
        y = s.m_dc.high( y + 1e-18f ) * s.m_level * gain;
        l += y * ( 1.0f - 0.75f * s.m_side );
        r += y * ( 1.0f + 0.75f * s.m_side );
        const float back = echoOf( s.m_playing );
        if ( back > 0.0f )
        {
            send += y * back;
            m_echoTail = EchoSize * 6;
        }
    }
    if ( m_echoTail <= 0 ) return;
    --m_echoTail;
    // One shared echo, duller each time round; the two sides hear it from different places.
    float &slot = m_echo[static_cast<size_t>( m_echoPos )];
    const float out = slot;
    m_echoDamp += ( out - m_echoDamp ) * 0.3f;
    slot = m_echoTail > EchoSize ? send + m_echoDamp * 0.4f : 0.0f;
    l += out * 0.8f;
    r += m_echo[static_cast<size_t>( ( m_echoPos + EchoSize * 2 / 3 ) % EchoSize )] * 0.8f;
    m_echoPos = ( m_echoPos + 1 ) % EchoSize;
}

}   // namespace sunstreak
