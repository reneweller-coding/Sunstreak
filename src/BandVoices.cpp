/**
 * @file BandVoices.cpp
 * @brief The region's own instruments of the band: plucked and bowed strings, reeds, breath, struck things, and the
 *        hand percussion. (The electronic core is CoreKit.cpp.)
 * @author Rene Weller
 */
#include "MusicRegions.h"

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

constexpr int StringLength = 4096;   ///< samples in a plucked string's delay line

/**
 * @brief Writes a pluck into a string.
 *
 * @param[out] string  the delay line
 *
 * @param[in]  write   its write index
 *
 * @param[in]  f       frequency
 *
 * @param[in]  amp     loudness
 *
 * @param[in]  bright  0..1 how much of the noise's top end stays
 *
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

}   // namespace

void RegionBand::note( Voice &v, int inst, float midi, float vel, float hold, float from )
{
    const InstSpec &in = m_bank->m_insts[static_cast<size_t>( inst )];
    const float     f = 440.0f * std::pow( 2.0f, ( midi - 69.0f ) / 12.0f );
    v.m_inst = inst;
    v.m_vel = vel;
    v.m_t = 0.0f;
    v.m_hold = hold;
    v.m_target = f;
    v.m_f = from != 0.0f ? f * std::pow( 2.0f, -from / 12.0f ) : f;
    v.m_glide = 0.0007f;
    v.m_again = in.m_tremolo;
    // An alphorn knows only the natural tones of its own length.
    if ( in.m_kind == VoiceE::ALPHORN )
    {
        const float low = m_droneHz * 0.25f;
        const float natural = low * std::round( f / low );
        if ( std::abs( natural / f - 1.0f ) < 0.055f ) v.m_f = v.m_target = natural;
    }
    if ( in.m_kind == VoiceE::SLIDEGUITAR ) v.m_glide = 0.00025f;
    if ( in.m_kind == VoiceE::PLUCKED || in.m_kind == VoiceE::MONOCHORD || in.m_kind == VoiceE::LUTEBASS ||
         in.m_kind == VoiceE::HARP || in.m_kind == VoiceE::SLIDEGUITAR )
    {
        // The line is as long as the lowest pitch of the slide needs.
        excite( v.m_string, v.m_write, std::min( v.m_f, f ), 0.9f, in.m_bright, v.m_noise );
        v.m_f1.set( std::min( 16000.0f, 1500.0f + 12000.0f * in.m_bright ), 0.7f );
    }
    else if ( in.m_kind == VoiceE::FLUTE )
        v.m_f1.set( f * 1.8f, 1.6f );
    else if ( in.m_kind == VoiceE::SHAWM )
        v.m_f1.set( in.m_bright, 2.2f );
    else if ( in.m_kind == VoiceE::HISS )
        v.m_f1.set( in.m_bright, 2.0f );
    else
        v.m_f1.set( in.m_bright, in.m_kind == VoiceE::BOWED ? 1.6f : 0.8f );
}

float RegionBand::render( Voice &v )
{
    const InstSpec &in = m_bank->m_insts[static_cast<size_t>( v.m_inst )];
    const bool      rings = in.m_kind == VoiceE::HARP || in.m_kind == VoiceE::SLIDEGUITAR;
    if ( v.m_t > 8.0f || v.m_t > v.m_hold + ( rings ? 2.0f : 0.4f ) ) return 0.0f;   // long let go: nothing left to hear
    const float     t = v.m_t;
    const bool      held = t < v.m_hold;
    v.m_t += Dt;
    v.m_f += ( v.m_target - v.m_f ) * v.m_glide;
    float f = v.m_f;
    // A monochord's rod bends the pitch far up and lets it fall back.
    if ( in.m_kind == VoiceE::MONOCHORD && t > 0.07f && t < 0.77f )
        f *= std::pow( 2.0f, in.m_extra * turn( ( t - 0.07f ) / 1.4f ) / 12.0f );
    // Drone strings sound with the note; the bagpipe's drones are its extra.
    const float droneLevel = in.m_kind == VoiceE::BAGPIPE ? in.m_extra : in.m_drone;
    float       drone = 0.0f;
    if ( droneLevel > 0.0f )
        drone = ( saw( v.m_dph[0], m_droneHz ) + saw( v.m_dph[1], m_droneHz * 1.503f ) * 0.6f ) * 0.28f * droneLevel *
                std::min( 1.0f, t * 20.0f ) * ( held ? 1.0f : decayed( -( t - v.m_hold ) * 8.0f ) );
    // The loose shells and membranes: a rattle on top of the tone.
    auto buzzed = [&]( float y )
    { return in.m_buzz > 0.0f ? y + in.m_buzz * 0.4f * std::tanh( y * 7.0f ) * ( 0.5f + 0.5f * turn( 173.0f * t ) ) : y; };
    if ( in.m_kind == VoiceE::SLIDEGUITAR && t > 0.15f ) f *= 1.0f + 0.009f * turn( 4.8f * t );
    if ( in.m_kind == VoiceE::PLUCKED || in.m_kind == VoiceE::MONOCHORD || in.m_kind == VoiceE::LUTEBASS ||
         in.m_kind == VoiceE::HARP || in.m_kind == VoiceE::SLIDEGUITAR )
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
        v.m_string[v.m_write] = 0.5f * ( y + v.m_last ) * ( held ? in.m_decay : rings ? in.m_decay * 0.998f : 0.975f );
        v.m_last = y;
        v.m_write = ( v.m_write + 1 ) % StringLength;
        if ( in.m_kind == VoiceE::LUTEBASS ) y = std::tanh( y * 3.0f ) * 0.6f;
        if ( in.m_kind == VoiceE::PLUCKED && in.m_extra > 0.0f && t < 0.8f )
            y += wave( v.m_ph[0], 0.0f ) * in.m_extra * decayed( -t * 7.0f ) * ( held ? 1.0f : 0.3f );
        v.m_ph[0] += f * 2.003f * Dt;
        v.m_ph[0] -= std::floor( v.m_ph[0] );
        return ( buzzed( v.m_f1.low( y ) ) + drone ) * v.m_vel * in.m_level;
    }
    // Held tones: an envelope of attack and release.
    const bool struck = in.m_kind == VoiceE::PIANO || in.m_kind == VoiceE::MALLET || in.m_kind == VoiceE::UPRIGHT ||
                        in.m_kind == VoiceE::SUB || in.m_kind == VoiceE::SYNBASS || in.m_kind == VoiceE::GONG ||
                        in.m_kind == VoiceE::GLASS || in.m_kind == VoiceE::JAWHARP || in.m_kind == VoiceE::BAMBOO ||
                        in.m_kind == VoiceE::PLANK;
    const float target = held ? 1.0f : 0.0f;
    const float ms = held ? ( struck ? 3.0f : in.m_decay ) : 60.0f;
    v.m_env += ( target - v.m_env ) * std::min( 1.0f, Dt * 1000.0f / ms );
    if ( !held && v.m_env < 1e-4f ) return 0.0f;
    const float vib = t > 0.22f ? 1.0f + 0.006f * turn( 5.6f * t ) : 1.0f;
    const bool  moving = ( static_cast<int>( t * SampleRate ) & 15 ) == 0;
    float       y = 0.0f;
    switch ( in.m_kind )
    {
    case VoiceE::REEDS:
        y = v.m_f1.low( pulse( v.m_ph[0], f, 0.4f ) + pulse( v.m_ph[1], f * ( 1.0f + in.m_extra ), 0.4f ) ) * 0.5f;
        break;
    case VoiceE::BOWED:
    {
        const float x = saw( v.m_ph[0], f * ( t > 0.18f ? 1.0f + 0.009f * turn( 6.0f * t ) : 1.0f ) );
        float       low = 0.0f, mid = 0.0f;
        v.m_f1.process( x + v.m_noise.next() * 0.03f, low, mid );
        y = low * ( 1.0f - 0.5f * in.m_extra ) + mid * in.m_extra * 0.8f;
        break;
    }
    case VoiceE::BRASS:
        if ( moving ) v.m_f1.set( 600.0f + in.m_bright * ( 1.0f - decayed( -t * 20.0f ) ) * ( 0.6f + 0.4f * decayed( -t * 3.0f ) ),
                    0.9f );
        y = v.m_f1.low( saw( v.m_ph[0], f * vib ) + saw( v.m_ph[1], f * ( 1.0f + in.m_extra ) * vib ) ) * 0.6f;
        break;
    case VoiceE::SAXO:
    {
        const float x = saw( v.m_ph[0], f * vib ) * 0.7f + pulse( v.m_ph[1], f * vib, 0.3f ) * 0.4f +
                        v.m_noise.next() * 0.06f;
        float low = 0.0f, mid = 0.0f;
        v.m_f1.process( x, low, mid );
        y = ( low + mid * in.m_extra ) * ( 1.0f + 0.12f * turn( 31.0f * t ) );
        break;
    }
    case VoiceE::FLUTE:
        y = wave( v.m_ph[0], f * vib ) + wave( v.m_ph[1], f * 2.0f * vib ) * 0.15f +
            v.m_f1.band( v.m_noise.next() ) * 0.28f;
        break;
    case VoiceE::ORGAN:
        y = ( wave( v.m_ph[0], f ) * 0.8f + wave( v.m_ph[1], f * 2.0f ) * 0.55f + wave( v.m_ph[2], f * 3.0f ) * 0.3f +
              wave( v.m_ph[3], f * 4.0f ) * 0.2f ) *
            ( 1.0f + 0.14f * turn( 6.4f * t ) ) * 0.6f;
        break;
    case VoiceE::SYNTH:
        y = v.m_f1.low( pulse( v.m_ph[0], f * vib, 0.5f ) * 0.6f + saw( v.m_ph[1], f * ( 1.0f + in.m_extra ) ) * 0.6f );
        break;
    case VoiceE::SLIDE:
    {
        const float w = f * ( t > 0.15f ? 1.0f + 0.008f * turn( 4.6f * t ) : 1.0f );
        y = ( wave( v.m_ph[0], w ) + wave( v.m_ph[1], w * 2.0f ) * 0.35f + wave( v.m_ph[2], w * 3.0f ) * 0.15f ) *
            decayed( -t * 0.5f );
        break;
    }
    case VoiceE::TUBA:
        if ( moving ) v.m_f1.set( 180.0f + in.m_bright * decayed( -t * 6.0f ), 0.9f );
        y = v.m_f1.low( saw( v.m_ph[0], f ) ) * 0.9f + wave( v.m_ph[1], f ) * 0.4f;
        break;
    case VoiceE::UPRIGHT:
        if ( moving ) v.m_f1.set( 180.0f + in.m_bright * decayed( -t * 22.0f ), 1.0f );
        y = ( wave( v.m_ph[0], f ) * 0.8f + v.m_f1.low( saw( v.m_ph[1], f ) ) * 0.5f ) * decayed( -t * 2.6f );
        break;
    case VoiceE::SUB: y = std::tanh( wave( v.m_ph[0], f ) * 1.6f ) * decayed( -t * 0.8f ); break;
    case VoiceE::SYNBASS:
        if ( moving ) v.m_f1.set( 160.0f + in.m_bright * 1.6f * decayed( -t * 14.0f ), 1.3f );
        y = ( v.m_f1.low( saw( v.m_ph[0], f ) ) + wave( v.m_ph[1], f ) * 0.3f ) * decayed( -t * 2.2f );
        break;
    case VoiceE::PIANO:
        y = ( wave( v.m_ph[0], f ) + wave( v.m_ph[1], f * 2.002f ) * 0.5f * decayed( -t * 5.0f ) +
              wave( v.m_ph[2], f * 3.006f ) * 0.3f * decayed( -t * 9.0f ) ) *
            decayed( -t * 3.0f );
        break;
    case VoiceE::MALLET:
        y = ( wave( v.m_ph[0], f ) + wave( v.m_ph[1], f * 3.9f ) * 0.45f * decayed( -t * 30.0f ) ) *
            decayed( -t * 8.0f );
        break;
    case VoiceE::DRONE:
        y = v.m_f1.low( saw( v.m_ph[0], f ) + saw( v.m_ph[1], f * 1.5f ) * 0.5f +
                        saw( v.m_ph[2], f * ( 2.0f + in.m_extra ) ) * 0.35f ) *
            0.5f;
        break;
    case VoiceE::DOUBLEREED:
    {   // Soft, low and breathy: a narrow pulse through a dark body, the breath beside it.
        const float slow = t > 0.35f ? 1.0f + 0.009f * turn( 4.8f * t ) : 1.0f;
        const float x = pulse( v.m_ph[0], f * slow, 0.22f ) * 0.6f + saw( v.m_ph[1], f * slow ) * 0.5f;
        float       low = 0.0f, mid = 0.0f;
        v.m_f1.process( x, low, mid );
        y = low * 0.9f + mid * 0.5f + v.m_noise.next() * 0.05f * ( 0.4f + decayed( -t * 7.0f ) );
        break;
    }
    case VoiceE::MOUTHORGAN:
        y = v.m_f1.low( pulse( v.m_ph[0], f, 0.3f ) + pulse( v.m_ph[1], f * 1.5f * ( 1.0f + in.m_extra ), 0.3f ) * 0.7f +
                        pulse( v.m_ph[2], f * 2.0f * ( 1.0f - in.m_extra ), 0.3f ) * 0.5f ) * 0.45f;
        break;
    case VoiceE::GONG:
        y = ( ( wave( v.m_ph[0], f ) + wave( v.m_ph[1], f * 1.008f ) ) * 0.55f + wave( v.m_ph[2], f * 2.32f ) * 0.5f * decayed( -t * 5.0f ) +
              wave( v.m_ph[3], f * 4.18f ) * 0.3f * decayed( -t * 12.0f ) ) * decayed( -t * 3.0f );
        break;
    case VoiceE::GLASS:
        y = ( wave( v.m_ph[0], f ) + wave( v.m_ph[1], f * 2.76f ) * 0.5f * decayed( -t * 4.0f ) +
              wave( v.m_ph[2], f * 5.40f ) * 0.25f * decayed( -t * 9.0f ) ) * decayed( -t * 2.2f );
        break;
    case VoiceE::HISS:
        y = v.m_f1.band( v.m_noise.next() ) * ( 0.55f + 0.45f * turn( 0.31f * t ) ) * ( 0.8f + 0.2f * turn( 2.9f * t ) );
        break;
    case VoiceE::JAWHARP:
    {   // A buzzing reed at one pitch; the mouth sweeps a formant over its partials.
        if ( moving )
            v.m_f1.set( in.m_bright * ( 0.45f + 1.3f * decayed( -t * 7.0f ) + 0.3f * ( 1.0f + turn( 3.1f * t ) ) ), 7.0f );
        y = v.m_f1.band( pulse( v.m_ph[0], f, 0.1f ) ) * decayed( -t * 2.0f ) * 1.6f;
        break;
    }
    case VoiceE::SHAWM:
    {
        const float x = saw( v.m_ph[0], f * vib ) * 0.6f + pulse( v.m_ph[1], f * vib, 0.14f ) * 0.6f;
        float       low = 0.0f, mid = 0.0f;
        v.m_f1.process( x, low, mid );
        y = low * 0.45f + mid * 1.1f;
        break;
    }
    case VoiceE::BAGPIPE: y = v.m_f1.low( pulse( v.m_ph[0], f, 0.33f ) * 0.7f + saw( v.m_ph[1], f * 1.003f ) * 0.3f ); break;
    case VoiceE::OVERTONE:
    {   // Blown over: it speaks on a high partial and settles, with much breath round it.
        const float high = t < 0.11f ? 3.0f : 2.0f;
        y = wave( v.m_ph[0], f * vib ) * ( t < 0.11f ? 0.4f : 1.0f ) +
            wave( v.m_ph[1], f * high * vib ) * ( 0.25f + 0.5f * decayed( -t * 6.0f ) ) + v.m_f1.band( v.m_noise.next() ) * 0.45f;
        break;
    }
    case VoiceE::ALPHORN:
        if ( moving ) v.m_f1.set( 250.0f + in.m_bright * ( 1.0f - decayed( -t * 8.0f ) ), 0.9f );
        y = v.m_f1.low( saw( v.m_ph[0], f ) + saw( v.m_ph[1], f * ( 1.0f + in.m_extra ) ) ) * 0.55f + wave( v.m_ph[2], f ) * 0.3f;
        break;
    case VoiceE::BAMBOO:
        y = wave( v.m_ph[0], f * ( 1.0f + 0.6f * decayed( -t * 60.0f ) ) ) * decayed( -t * 9.0f ) +
            ( t < 0.06f ? v.m_noise.next() * decayed( -t * 110.0f ) * 0.6f : 0.0f );
        break;
    case VoiceE::PLANK:
        y = wave( v.m_ph[0], f ) * decayed( -t * 13.0f ) + wave( v.m_ph[1], f * 2.71f ) * 0.5f * decayed( -t * 28.0f ) +
            ( t < 0.02f ? v.m_noise.next() * decayed( -t * 250.0f ) * 0.5f : 0.0f );
        break;
    default: break;
    }
    return ( buzzed( y * v.m_env ) + drone ) * v.m_vel * in.m_level;
}

float RegionBand::renderHit( int index )
{
    Hit &h = m_hits[static_cast<size_t>( index )];
    if ( h.m_t > 1.2f ) return 0.0f;
    const Drum &d = m_style->m_lanes[static_cast<size_t>( index )].m_drum;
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
    case HitE::GONG:
    {
        const float decay = decayed( -t * ( h.m_open ? d.m_decay * 0.4f : d.m_decay ) );
        const float f = d.m_f * ( 1.0f + d.m_bend * decayed( -t * 9.0f ) );
        y = ( wave( h.m_ph[0], f ) + wave( h.m_ph[1], f * 1.012f ) + wave( h.m_ph[2], f * 2.37f ) * 0.5f * decayed( -t * 5.0f ) ) *
            0.55f * decay * d.m_tone;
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
    case HitE::COUNT: break;
    }
    return y * h.m_vel;
}

}   // namespace sunstreak
