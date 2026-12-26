/**
 * @file PlacePhrases.cpp
 * @brief What every sound of the places plays: short phrases composed anew each time, so no tune is ever one anybody
 *        knows. All is made up here: the scales are those of the regions, the melodies are dice.
 * @author Rene Weller
 */
#include "PlaceSynth.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace sunstreak
{
namespace
{

/** @brief Writes the notes of a phrase. */
struct Score
{
    dsp::Noise &m_dice;     ///< what varies
    Phrase     &m_phrase;   ///< where the notes go

    /**
     * @brief A number between two.
     * @param[in] a  the least
     * @param[in] b  the most
     * @return one of them or between
     */
    float any( float a, float b ) { return a + ( b - a ) * m_dice.unit(); }

    /**
     * @brief A whole number.
     * @param[in] n  how many there are
     * @return 0..n-1
     */
    int of( int n ) { return std::min( n - 1, static_cast<int>( m_dice.unit() * static_cast<float>( n ) ) ); }

    /**
     * @brief A held tone of one pitch.
     * @param[in] wave  its wave
     * @param[in] at    when
     * @param[in] dur   how long
     * @param[in] f     Hz
     * @param[in] amp   how loud
     * @return the note, to be shaped further
     */
    PlaceNote tone( WaveE wave, float at, float dur, float f, float amp )
    {
        PlaceNote n;
        n.m_wave = wave;
        n.m_at = at;
        n.m_dur = dur;
        n.m_f0 = n.m_f1 = n.m_f2 = f;
        n.m_amp = amp;
        return n;
    }

    /**
     * @brief Struck metal.
     * @param[in] metal  which partials
     * @param[in] at     when
     * @param[in] f      Hz
     * @param[in] amp    how loud
     * @param[in] dur    how long it is let ring
     * @param[in] fast   how fast it dies (1 as its set)
     */
    void bell( MetalE metal, float at, float f, float amp, float dur, float fast = 1.0f )
    {
        PlaceNote n = tone( WaveE::SINE, at, dur, f, amp );
        n.m_ins = InstrumentE::METAL;
        n.m_metal = metal;
        n.m_attack = 0.003f;
        n.m_release = std::min( 0.6f, dur * 0.4f );
        n.m_bright = fast;
        n.m_breath = 0.18f;
        m_phrase.add( n );
    }

    /**
     * @brief A plucked string.
     * @param[in] at      when
     * @param[in] f       Hz
     * @param[in] amp     how loud
     * @param[in] dur     how long it rings
     * @param[in] bright  0..1
     * @return the note (not yet added)
     */
    PlaceNote string( float at, float f, float amp, float dur, float bright )
    {
        PlaceNote n = tone( WaveE::SINE, at, dur, f, amp );
        n.m_ins = InstrumentE::PLUCK;
        n.m_attack = 0.002f;
        n.m_release = 0.15f;
        n.m_bright = bright;
        return n;
    }

    /**
     * @brief A band of noise gliding from one centre to another.
     * @param[in] at       when
     * @param[in] dur      how long
     * @param[in] f0       Hz at the start
     * @param[in] f2       Hz at the end
     * @param[in] q        quality
     * @param[in] amp      how loud
     * @param[in] attack   fade in
     * @param[in] release  fade out
     * @return the note (not yet added)
     */
    PlaceNote noise( float at, float dur, float f0, float f2, float q, float amp, float attack, float release )
    {
        PlaceNote n = tone( WaveE::SINE, at, dur, f0, amp );
        n.m_ins = InstrumentE::NOISE;
        n.m_f1 = ( f0 + f2 ) * 0.5f;
        n.m_f2 = f2;
        n.m_glide = 0.5f;
        n.m_q = q;
        n.m_attack = attack;
        n.m_release = release;
        return n;
    }

    /**
     * @brief A voice: a buzzing source through two formants.
     * @param[in] at    when
     * @param[in] dur   how long
     * @param[in] f     its pitch
     * @param[in] a     first formant
     * @param[in] b     second formant
     * @param[in] amp   how loud
     * @return the note (not yet added)
     */
    PlaceNote voice( float at, float dur, float f, float a, float b, float amp )
    {
        PlaceNote n = tone( WaveE::SAW, at, dur, f, amp );
        n.m_form1 = a;
        n.m_form2 = b;
        n.m_q = 5.0f;
        n.m_low = 3800.0f;
        n.m_attack = 0.03f;
        n.m_release = std::min( 0.15f, dur * 0.4f );
        return n;
    }

    /**
     * @brief A degree of a scale as a pitch.
     * @param[in] scale   semitones within the octave
     * @param[in] degree  steps from the root (any octave)
     * @param[in] root    Hz
     * @return Hz
     */
    static float pitch( std::initializer_list<int> scale, int degree, float root )
    {
        const int n = static_cast<int>( scale.size() );
        const int octave = degree >= 0 ? degree / n : -( ( -degree + n - 1 ) / n );
        const int semi = *( scale.begin() + ( degree - octave * n ) ) + 12 * octave;
        return root * std::exp2( static_cast<float>( semi ) / 12.0f );
    }

    /**
     * @brief A made-up melody: steps and small leaps about the scale, ending long on the root.
     * @param[in] scale  semitones within the octave
     * @param[in] root   Hz of degree 0
     * @param[in] beat   seconds of a beat
     * @param[in] len    seconds, about
     * @param[in] play   gets (at, Hz, Hz before, seconds, degree) for every note
     * @return the seconds it took
     */
    template <typename PlayT>
    float melody( std::initializer_list<int> scale, float root, float beat, float len, PlayT play )
    {
        const int top = static_cast<int>( scale.size() ) + 3;
        int       degree = of( 3 ) * 2;
        float     at = 0.0f, before = pitch( scale, degree, root );
        while ( at < len - 2.0f * beat )
        {
            const float roll = m_dice.unit();
            const float dur = beat * ( roll < 0.45f ? 0.5f : roll < 0.85f ? 1.0f : 2.0f );
            const float f = pitch( scale, degree, root );
            play( at, f, before, dur, degree );
            before = f;
            at += dur;
            const int step = m_dice.unit() < 0.75f ? 1 : 2 + of( 2 );
            degree += m_dice.unit() < ( degree > top / 2 ? 0.65f : 0.35f ) ? -step : step;
            degree = std::clamp( degree, -1, top );
        }
        const float f = pitch( scale, 0, root );
        play( at, f, before, beat * 3.0f, 0 );
        return at + beat * 3.0f;
    }
};

/**
 * @brief Bells and gongs and the call.
 * @param[in]     sound  which
 * @param[in,out] s      the score
 * @return false if it is not one of these
 */
bool bellsAndCalls( SoundE sound, Score &s )
{
    Phrase &p = s.m_phrase;
    switch ( sound )
    {
    case SoundE::CHURCH_BELLS:
    {
        // Four bells swinging, each at its own pace: the peal tumbles over itself.
        p.m_length = 6.0f;
        static const float tones[4] = { 330.0f, 392.0f, 440.0f, 523.0f };
        for ( int b = 0; b < 4; ++b )
        {
            const float swing = 1.15f + 0.13f * static_cast<float>( b );
            for ( float at = 0.27f * static_cast<float>( b ) + s.any( 0.0f, 0.08f ); at < p.m_length; at += 6.0f / std::floor( 6.0f / swing ) )
                s.bell( MetalE::CHURCH, at, tones[b], s.any( 0.3f, 0.45f ), 2.4f );
        }
        return true;
    }
    case SoundE::MISSION_BELL:
    {
        // One bell pulled by its rope: two quick clangs, a wait, again.
        p.m_length = 5.5f;
        for ( const float at : { 0.0f, 0.42f, 1.6f, 2.02f, 3.2f, 3.62f } )
            s.bell( MetalE::CHURCH, at + s.any( 0.0f, 0.04f ), 587.0f, s.any( 0.55f, 0.75f ), 1.8f, 1.4f );
        return true;
    }
    case SoundE::ORTHODOX_BELLS:
    {
        // The great bell slow underneath, small ones chattering over it in a figure that repeats.
        p.m_length = 6.4f;
        for ( float at = 0.0f; at < 6.0f; at += 1.6f ) s.bell( MetalE::CHURCH, at, 147.0f, 0.8f, 2.8f, 0.8f );
        static const float small[3] = { 784.0f, 932.0f, 1175.0f };
        const int          shift = s.of( 3 );
        for ( int k = 0; k < 32; ++k )
        {
            const int step = k % 8;
            if ( step == 3 || step == 6 ) continue;
            s.bell( MetalE::BRASS, 0.2f * static_cast<float>( k ) + 0.1f, small[( step + shift ) % 3], step % 4 ? 0.2f : 0.32f, 0.7f );
        }
        return true;
    }
    case SoundE::TEMPLE_BELL:
    {
        // A log swung against a great bell: the knock, then a long beating hum.
        p.m_length = s.any( 7.5f, 9.0f );
        PlaceNote knock = s.noise( 0.0f, 0.12f, 260.0f, 160.0f, 1.5f, 0.6f, 0.004f, 0.09f );
        p.add( knock );
        s.bell( MetalE::TEMPLE, 0.01f, s.any( 108.0f, 118.0f ), 1.0f, 7.4f );
        return true;
    }
    case SoundE::BRASS_BELLS:
    {
        // A hand bell rung without pause, and a conch blown over it.
        p.m_length = 7.0f;
        for ( float at = 0.0f; at < 6.8f; at += 0.19f )
            s.bell( MetalE::BRASS, at + s.any( 0.0f, 0.02f ), s.of( 2 ) ? 940.0f : 1270.0f, s.any( 0.1f, 0.22f ), 0.8f );
        PlaceNote conch = s.voice( 1.0f, 3.2f, 262.0f, 560.0f, 1100.0f, 0.75f );
        conch.m_f0 = 236.0f;
        conch.m_f1 = 294.0f;
        conch.m_f2 = 300.0f;
        conch.m_glide = 0.2f;
        conch.m_attack = 0.45f;
        conch.m_release = 0.5f;
        conch.m_low = 1800.0f;
        conch.m_breath = 0.15f;
        p.add( conch );
        return true;
    }
    case SoundE::GAMELAN:
    {
        // A slow gong under two metallophones whose parts fit into each other, in a five-tone tuning.
        p.m_length = 6.4f;
        static const float slendro[6] = { 1.0f, 1.149f, 1.320f, 1.516f, 1.741f, 2.0f };
        s.bell( MetalE::GONG, 0.0f, 98.0f, 0.9f, 4.5f );
        s.bell( MetalE::GONG, 3.2f, 147.0f, 0.45f, 3.0f );
        int degree = s.of( 5 );
        for ( int k = 0; k < 32; ++k )
        {
            const float at = 0.2f * static_cast<float>( k );
            degree = std::clamp( degree + s.of( 3 ) - 1, 0, 5 );
            const float f = 392.0f * slendro[degree];
            if ( k % 2 == 0 ) s.bell( MetalE::BAR, at, f, 0.38f, 1.2f );
            if ( k % 4 != 0 ) s.bell( MetalE::BAR, at + 0.1f, 2.0f * 392.0f * slendro[( degree + 2 ) % 5], 0.18f, 0.6f, 2.0f );
        }
        return true;
    }
    case SoundE::GONGS_CHIMES:
    {
        // Gongs struck one after the other down the row, the little bells of the eaves in the wind.
        p.m_length = 7.0f;
        static const float gongs[3] = { 196.0f, 165.0f, 131.0f };
        for ( int k = 0; k < 3; ++k ) s.bell( MetalE::GONG, 1.1f * static_cast<float>( k ), gongs[k], 0.7f, 3.5f );
        for ( int k = 0; k < 16; ++k )
            s.bell( MetalE::CHIME, s.any( 0.0f, 6.8f ), Score::pitch( { 0, 2, 4, 7, 9 }, s.of( 9 ), 1570.0f ), s.any( 0.06f, 0.18f ), 0.9f );
        return true;
    }
    case SoundE::CALL:
    {
        // One voice, without words, far off: long notes that open out from the root and come home, in a maqam of the
        // Hijaz kind, each sliding into the next, with a slow ornament on the held ones. Dignified and unhurried.
        constexpr float     Root = 262.0f;
        static const int    shapes[4][6] = { { 0, 1, 2, 2, 1, 2 }, { 3, 4, 4, 3, 2, 3 }, { 4, 5, 4, 3, 4, 4 }, { 3, 2, 1, 2, 1, 0 } };
        const int           which = s.of( 4 );
        float               at = 0.2f;
        float               before = Score::pitch( { 0, 1, 4, 5, 7, 8, 10 }, std::max( 0, shapes[which][0] - 1 ), Root );
        for ( int k = 0; k < 6; ++k )
        {
            const bool  held = k == 2 || k == 5;
            const float dur = held ? s.any( 1.6f, 2.2f ) : s.any( 0.45f, 0.8f );
            const float f = Score::pitch( { 0, 1, 4, 5, 7, 8, 10 }, shapes[which][k], Root );
            PlaceNote   n = s.voice( at, dur + 0.14f, f, which % 2 ? 560.0f : 700.0f, which % 2 ? 920.0f : 1150.0f, 0.8f );
            n.m_f0 = before;
            n.m_glide = std::min( 0.5f, 0.14f / dur );
            n.m_attack = k == 0 ? 0.35f : 0.14f;
            n.m_release = k == 5 ? 0.8f : 0.16f;
            n.m_vibRate = held ? 5.4f : 4.6f;
            n.m_vibDepth = held ? 0.022f : 0.008f;
            n.m_low = 2600.0f;
            n.m_breath = 0.04f;
            p.add( n );
            before = f;
            at += dur;
        }
        p.m_length = at + s.any( 3.0f, 4.5f );
        return true;
    }
    default: return false;
    }
}

/**
 * @brief The instruments of the street musicians.
 * @param[in]     sound  which
 * @param[in,out] s      the score
 * @return false if it is not one of these
 */
bool musicians( SoundE sound, Score &s )
{
    Phrase &p = s.m_phrase;
    float   took = 0.0f;
    // A squeezed reed: two tongues a little apart.
    const auto reed = [&]( float at, float f, float dur, float amp, float detune, float low )
    {
        for ( int k = 0; k < 2; ++k )
        {
            PlaceNote n = s.tone( k ? WaveE::PULSE : WaveE::SAW, at, dur, f * ( k ? detune : 1.0f ), amp * 0.5f );
            n.m_low = low;
            n.m_attack = 0.035f;
            n.m_release = 0.06f;
            p.add( n );
        }
    };
    const auto pluck = [&]( float at, float f, float amp, float dur, float bright ) { p.add( s.string( at, f, amp, dur, bright ) ); };
    switch ( sound )
    {
    case SoundE::ACCORDION:
    {
        // A waltz: the right hand sings, the left goes bass, chord, chord.
        const float beat = 0.34f;
        took = s.melody( { 0, 2, 4, 5, 7, 9, 11 }, 523.0f, beat, 6.0f,
                         [&]( float at, float f, float, float dur, int ) { reed( at, f, dur * 0.95f, 0.42f, 1.008f, 3200.0f ); } );
        for ( float at = 0.0f; at < took - 0.3f; at += beat * 3.0f )
        {
            reed( at, 131.0f, beat * 0.8f, 0.34f, 2.0f, 900.0f );
            for ( int k = 1; k < 3; ++k )
                for ( const float f : { 330.0f, 392.0f } )
                    reed( at + beat * static_cast<float>( k ), f, beat * 0.5f, 0.14f, 1.005f, 1800.0f );
        }
        break;
    }
    case SoundE::BANDONEON:
    {
        // Minor, clipped and pushed: melody in octaves over the marked four of a tango.
        const float beat = 0.3f;
        took = s.melody( { 0, 2, 3, 5, 7, 8, 11 }, 440.0f, beat, 6.0f, [&]( float at, float f, float, float dur, int )
                         { reed( at, f, dur > beat ? dur * 0.95f : dur * 0.6f, 0.42f, 0.5f, 2600.0f ); } );
        for ( float at = 0.0f; at < took - 0.2f; at += beat * 2.0f )
        {
            reed( at, 110.0f, beat * 0.55f, 0.4f, 1.5f, 800.0f );
            reed( at + beat, 165.0f, beat * 0.4f, 0.25f, 1.003f, 1200.0f );
            if ( s.of( 4 ) == 0 ) reed( at + beat * 1.5f, 165.0f, beat * 0.3f, 0.25f, 1.003f, 1200.0f );
        }
        break;
    }
    case SoundE::MARIACHI:
    {
        // Two trumpets a third apart over strummed strings.
        const float beat = 0.3f;
        const auto  trumpet = [&]( float at, float f, float dur, float amp )
        {
            PlaceNote n = s.voice( at, dur * 0.92f, f, 1250.0f, 2300.0f, amp );
            n.m_q = 2.0f;
            n.m_low = 4200.0f;
            n.m_attack = 0.025f;
            n.m_release = 0.05f;
            n.m_vibRate = 5.8f;
            n.m_vibDepth = dur > 0.4f ? 0.014f : 0.0f;
            p.add( n );
        };
        took = s.melody( { 0, 2, 4, 5, 7, 9, 11 }, 392.0f, beat, 5.5f, [&]( float at, float f, float, float dur, int degree )
                         {
                             trumpet( at, f, dur, 0.5f );
                             trumpet( at, Score::pitch( { 0, 2, 4, 5, 7, 9, 11 }, degree + 2, 392.0f ), dur, 0.34f );
                         } );
        for ( float at = 0.0f; at < took - 0.2f; at += beat )
        {
            const bool down = static_cast<int>( at / beat + 0.5f ) % 3 == 0;
            if ( down )
                pluck( at, 98.0f, 0.55f, 0.5f, 0.4f );
            else
                for ( int k = 0; k < 3; ++k )
                    pluck( at + 0.012f * static_cast<float>( k ), Score::pitch( { 0, 4, 7 }, k, 196.0f ), 0.22f, 0.3f, 0.7f );
        }
        break;
    }
    case SoundE::OUD:
    {
        // Low and woody, the long notes shivering under a quick plectrum.
        took = s.melody( { 0, 1, 4, 5, 7, 8, 10 }, 147.0f, 0.32f, 6.5f, [&]( float at, float f, float, float dur, int )
                         {
                             if ( dur > 0.5f )
                                 for ( float t = 0.0f; t < dur - 0.08f; t += 0.085f ) pluck( at + t, f, t == 0.0f ? 0.7f : 0.34f, 0.35f, 0.4f );
                             else
                                 pluck( at, f, 0.7f, 0.9f, 0.45f );
                         } );
        break;
    }
    case SoundE::SITAR:
    {
        // Notes bent into each other on a buzzing string, the drone strings struck in between.
        took = s.melody( { 0, 1, 4, 5, 7, 8, 11 }, 277.0f, 0.36f, 6.5f, [&]( float at, float f, float before, float dur, int )
                         {
                             PlaceNote n = s.string( at, f, 0.65f, std::max( 0.6f, dur * 1.6f ), 0.85f );
                             n.m_f0 = before;
                             n.m_glide = 0.12f;
                             n.m_buzz = 0.7f;
                             p.add( n );
                         } );
        for ( float at = 0.18f; at < took; at += 0.72f )
        {
            pluck( at, 277.0f, 0.2f, 1.2f, 0.9f );
            pluck( at + 0.36f, 415.0f, 0.14f, 1.2f, 0.9f );
        }
        break;
    }
    case SoundE::ERHU:
    {
        // A bowed string that slides and sings.
        took = s.melody( { 0, 2, 4, 7, 9 }, 392.0f, 0.42f, 6.5f, [&]( float at, float f, float before, float dur, int )
                         {
                             PlaceNote n = s.voice( at, dur + 0.05f, f, 950.0f, 2100.0f, 0.65f );
                             n.m_q = 3.0f;
                             n.m_f0 = before;
                             n.m_glide = std::min( 0.5f, 0.1f / dur );
                             n.m_attack = 0.07f;
                             n.m_release = 0.08f;
                             n.m_vibRate = 6.2f;
                             n.m_vibDepth = 0.024f;
                             n.m_breath = 0.05f;
                             p.add( n );
                         } );
        break;
    }
    case SoundE::KOTO:
    {
        took = s.melody( { 0, 1, 5, 7, 8 }, 294.0f, 0.34f, 6.5f, [&]( float at, float f, float, float dur, int )
                         {
                             pluck( at, f, 0.65f, 1.4f, 0.75f );
                             if ( dur > 0.6f ) pluck( at + 0.06f, f * 2.0f, 0.3f, 1.0f, 0.8f );
                         } );
        break;
    }
    case SoundE::KORA:
    {
        // A rolling figure in the upper strings over a walking thumb.
        const float step = 0.13f;
        int         shape[8];
        for ( int &d : shape ) d = 2 + s.of( 7 );
        for ( int k = 0; k < 48; ++k )
        {
            const float at = step * static_cast<float>( k );
            pluck( at, Score::pitch( { 0, 2, 4, 5, 7, 9, 11 }, shape[k % 8] + ( k >= 24 && k < 32 ? 1 : 0 ), 262.0f ),
                   k % 4 ? 0.34f : 0.5f, 0.8f, 0.65f );
            if ( k % 6 == 0 ) pluck( at, Score::pitch( { 0, 4, 7, 9 }, ( k / 6 ) % 4, 131.0f ), 0.55f, 1.4f, 0.4f );
        }
        took = step * 48.0f;
        break;
    }
    case SoundE::MBIRA:
    {
        // Two thumbs, two patterns that lock.
        const float step = 0.16f;
        int         up[6], down[4];
        for ( int &d : up ) d = 3 + s.of( 5 );
        for ( int &d : down ) d = s.of( 3 );
        for ( int k = 0; k < 40; ++k )
        {
            const float at = step * static_cast<float>( k );
            s.bell( MetalE::TINE, at, Score::pitch( { 0, 2, 4, 7, 9 }, up[k % 6], 262.0f ), 0.45f, 0.8f );
            if ( k % 2 == 0 ) s.bell( MetalE::TINE, at + step * 0.5f, Score::pitch( { 0, 2, 4, 7, 9 }, down[( k / 2 ) % 4], 131.0f ), 0.55f, 1.0f );
        }
        took = step * 40.0f;
        break;
    }
    case SoundE::STEELPAN:
    {
        // Bright, off the beat, the long notes rolled.
        took = s.melody( { 0, 2, 4, 5, 7, 9, 11 }, 523.0f, 0.3f, 6.0f, [&]( float at, float f, float, float dur, int )
                         {
                             if ( dur > 0.4f )
                                 for ( float t = 0.0f; t < dur - 0.05f; t += 0.075f ) s.bell( MetalE::PAN, at + t, f, 0.32f, 0.3f );
                             else
                                 s.bell( MetalE::PAN, at, f, 0.6f, 0.7f );
                         } );
        for ( float at = 0.45f; at < took - 0.3f; at += 0.6f ) s.bell( MetalE::PAN, at, 196.0f, 0.4f, 0.6f, 1.4f );
        break;
    }
    case SoundE::BAGPIPE:
    {
        // Two drones that never stop and a chanter with its little grace notes.
        took = s.melody( { 0, 2, 4, 5, 7, 9, 10 }, 466.0f, 0.34f, 6.5f, [&]( float at, float f, float, float dur, int )
                         {
                             PlaceNote g = s.tone( WaveE::PULSE, at, 0.05f, f * 1.5f, 0.25f );
                             g.m_form1 = 1400.0f;
                             g.m_q = 1.5f;
                             g.m_attack = g.m_release = 0.008f;
                             p.add( g );
                             PlaceNote n = s.tone( WaveE::PULSE, at + 0.045f, dur - 0.04f, f, 0.5f );
                             n.m_form1 = 1400.0f;
                             n.m_form2 = 2900.0f;
                             n.m_q = 1.8f;
                             n.m_attack = n.m_release = 0.01f;
                             p.add( n );
                         } );
        for ( const float f : { 116.5f, 117.0f, 233.0f } )
        {
            PlaceNote d = s.tone( WaveE::SAW, 0.0f, took + 0.15f, f, 0.13f );
            d.m_low = 1100.0f;
            d.m_attack = d.m_release = 0.15f;
            p.add( d );
        }
        p.m_length = took;   // the bag never empties
        return true;
    }
    case SoundE::BALALAIKA:
    {
        took = s.melody( { 0, 2, 3, 5, 7, 8, 11 }, 440.0f, 0.34f, 6.0f, [&]( float at, float f, float, float dur, int )
                         {
                             for ( float t = 0.0f; t < dur - 0.05f; t += 0.072f )
                             {
                                 pluck( at + t, f, 0.45f, 0.2f, 0.75f );
                                 if ( t == 0.0f ) pluck( at, f * 0.5f, 0.35f, 0.5f, 0.5f );
                             }
                         } );
        break;
    }
    case SoundE::ANDEAN_FLUTE:
    {
        took = s.melody( { 0, 3, 5, 7, 10 }, 587.0f, 0.38f, 6.0f, [&]( float at, float f, float before, float dur, int )
                         {
                             PlaceNote n = s.tone( WaveE::SINE, at, dur, f, 0.55f );
                             n.m_f0 = dur > 0.5f ? before : f * 0.97f;
                             n.m_glide = 0.08f;
                             n.m_attack = 0.05f;
                             n.m_release = 0.07f;
                             n.m_vibRate = 5.0f;
                             n.m_vibDepth = 0.015f;
                             p.add( n );
                             PlaceNote air = s.noise( at, dur, f * 2.0f, f * 2.0f, 6.0f, 0.12f, 0.02f, 0.07f );
                             p.add( air );
                         } );
        break;
    }
    case SoundE::DIDGERIDOO:
    {
        // One long drone, the mouth changing its colour in a rhythm, now and then a bark on top.
        PlaceNote d = s.tone( WaveE::SAW, 0.0f, 6.6f, 73.0f, 0.8f );
        d.m_form1 = 420.0f;
        d.m_form2 = 1250.0f;
        d.m_q = 3.5f;
        d.m_low = 2200.0f;
        d.m_attack = d.m_release = 0.3f;
        d.m_amRate = s.any( 2.2f, 2.8f );
        d.m_amDepth = 0.35f;
        d.m_wah = 0.55f;
        d.m_breath = 0.08f;
        p.add( d );
        for ( int k = 0; k < 3; ++k )
        {
            PlaceNote b = s.voice( s.any( 0.6f, 5.8f ), 0.18f, 146.0f, 700.0f, 1500.0f, 0.6f );
            b.m_f0 = 220.0f;
            b.m_glide = 0.4f;
            p.add( b );
        }
        p.m_length = 6.5f;
        return true;
    }
    default: return false;
    }
    p.m_length = took + s.any( 1.2f, 2.5f );
    return true;
}

/**
 * @brief People, vehicles and signals.
 * @param[in]     sound  which
 * @param[in,out] s      the score
 * @return false if it is not one of these
 */
bool streets( SoundE sound, Score &s )
{
    Phrase &p = s.m_phrase;
    static const float vowels[4][2] = { { 750.0f, 1200.0f }, { 500.0f, 950.0f }, { 420.0f, 2000.0f }, { 620.0f, 1700.0f } };
    const auto         shout = [&]( float at, float dur, float f0, float f1, float amp )
    {
        const float *v = vowels[s.of( 4 )];
        PlaceNote    n = s.voice( at, dur, f0, v[0], v[1], amp );
        n.m_f1 = f1;
        n.m_f2 = ( f0 + f1 ) * 0.5f;
        n.m_glide = 0.4f;
        p.add( n );
    };
    const auto horn = [&]( float at, float dur, float f, float amp, float low )
    {
        PlaceNote n = s.tone( WaveE::PULSE, at, dur, f, amp );
        n.m_low = low;
        n.m_attack = 0.02f;
        n.m_release = 0.04f;
        p.add( n );
    };
    switch ( sound )
    {
    case SoundE::MARKET:
    {
        // A babble of voices too far to be understood, and now and then a seller's call that rises.
        p.m_length = 5.0f;
        for ( int k = 0; k < 2; ++k )
            p.add( s.noise( 0.0f, 5.6f, k ? 1100.0f : 480.0f, k ? 950.0f : 560.0f, 2.0f, k ? 0.1f : 0.16f, 0.6f, 0.6f ) );
        for ( int k = 0; k < 44; ++k )
        {
            const float f = s.any( 110.0f, 290.0f );
            shout( s.any( 0.0f, 4.8f ), s.any( 0.09f, 0.24f ), f, f * s.any( 0.85f, 1.2f ), s.any( 0.08f, 0.2f ) );
        }
        for ( int k = 0; k < 2; ++k )
        {
            const float at = s.any( 0.2f, 3.5f ), f = s.any( 220.0f, 360.0f );
            shout( at, 0.28f, f, f * 1.2f, 0.45f );
            shout( at + 0.3f, 0.6f, f * 1.33f, f * 1.12f, 0.5f );
        }
        return true;
    }
    case SoundE::PLAYGROUND:
    {
        p.m_length = 5.5f;
        for ( int k = 0; k < 16; ++k )
        {
            const float f = s.any( 320.0f, 560.0f );
            shout( s.any( 0.0f, 5.0f ), s.any( 0.12f, 0.4f ), f, f * s.any( 0.8f, 1.4f ), s.any( 0.25f, 0.55f ) );
        }
        shout( s.any( 0.5f, 4.0f ), 0.6f, 620.0f, 880.0f, 0.4f );
        for ( int k = 0; k < 4; ++k ) p.add( s.noise( s.any( 0.0f, 5.0f ), 0.09f, 180.0f, 110.0f, 2.0f, 0.7f, 0.004f, 0.06f ) );
        return true;
    }
    case SoundE::FOOTBALL:
    {
        // Claps in time, a swell of the crowd, a great "aaah".
        p.m_length = 8.0f;
        for ( int k = 0; k < 8; ++k )
        {
            static const float beats[8] = { 0.0f, 0.5f, 1.0f, 1.25f, 1.5f, 2.0f, 2.25f, 2.5f };
            for ( int j = 0; j < 3; ++j )
                p.add( s.noise( beats[k] + s.any( 0.0f, 0.025f ), 0.07f, 1700.0f, 1400.0f, 1.2f, 0.28f, 0.002f, 0.06f ) );
        }
        p.add( s.noise( 3.0f, 4.2f, 750.0f, 1000.0f, 1.0f, 0.55f, 1.1f, 2.0f ) );
        for ( int k = 0; k < 16; ++k )
        {
            const float f = s.any( 150.0f, 340.0f ), at = 3.0f + s.any( 0.0f, 0.9f );
            PlaceNote   n = s.voice( at, s.any( 1.8f, 3.2f ), f, 700.0f, 1150.0f, 0.14f );
            n.m_f1 = f * 1.25f;
            n.m_f2 = f * 0.9f;
            n.m_glide = 0.35f;
            n.m_attack = 0.3f;
            n.m_release = 0.9f;
            n.m_vibRate = s.any( 3.0f, 6.0f );
            n.m_vibDepth = 0.02f;
            p.add( n );
        }
        return true;
    }
    case SoundE::TUKTUKS:
    {
        // Small two-strokes popping past, a squeaky horn.
        p.m_length = 4.0f;
        for ( int k = 0; k < 3; ++k )
        {
            const float f = s.any( 190.0f, 300.0f );
            PlaceNote   n = s.tone( WaveE::PULSE, s.any( 0.0f, 1.4f ), s.any( 2.0f, 3.0f ), f, 0.4f );
            n.m_f1 = f * s.any( 1.15f, 1.4f );
            n.m_f2 = f * 0.9f;
            n.m_glide = 0.6f;
            n.m_low = 1400.0f;
            n.m_amRate = s.any( 17.0f, 26.0f );
            n.m_amDepth = 0.9f;
            n.m_breath = 0.25f;
            n.m_attack = n.m_release = 0.4f;
            p.add( n );
        }
        const float at = s.any( 0.5f, 3.0f );
        for ( int k = 0; k < 2; ++k ) horn( at + 0.18f * static_cast<float>( k ), 0.12f, 690.0f, 0.3f, 3000.0f );
        return true;
    }
    case SoundE::SCOOTERS:
    {
        // A swarm: many little engines, each revving its own way, beeps among them.
        p.m_length = 4.5f;
        for ( int k = 0; k < 7; ++k )
        {
            const float f = s.any( 75.0f, 150.0f );
            PlaceNote   n = s.tone( WaveE::SAW, s.any( 0.0f, 2.4f ), s.any( 1.6f, 2.8f ), f, 0.22f );
            n.m_f1 = f * s.any( 1.3f, 1.9f );
            n.m_f2 = f * s.any( 1.0f, 1.5f );
            n.m_glide = 0.55f;
            n.m_form1 = s.any( 500.0f, 1100.0f );
            n.m_q = 1.5f;
            n.m_low = 2500.0f;
            n.m_attack = n.m_release = 0.5f;
            p.add( n );
        }
        for ( int k = 0; k < 3; ++k ) horn( s.any( 0.0f, 4.0f ), s.any( 0.08f, 0.2f ), s.any( 420.0f, 640.0f ), 0.22f, 2500.0f );
        return true;
    }
    case SoundE::TRAM_BELL:
    {
        // The driver's foot bell, twice.
        p.m_length = 3.4f;
        for ( const float at : { 0.0f, 0.3f } )
        {
            s.bell( MetalE::BRASS, at, 620.0f, 0.75f, 1.4f, 1.2f );
            s.bell( MetalE::CLAPPER, at, 890.0f, 0.3f, 0.5f );
        }
        return true;
    }
    case SoundE::TRAIN_HORN:
    {
        // A chord of horns: long, long, short, long.
        p.m_length = 11.0f;
        static const float when[4][2] = { { 0.0f, 1.6f }, { 2.0f, 1.6f }, { 4.0f, 0.5f }, { 4.8f, 2.4f } };
        for ( const auto &w : when )
            for ( const float f : { 277.0f, 330.0f, 415.0f } )
            {
                PlaceNote n = s.tone( WaveE::SAW, w[0], w[1], f, 0.3f );
                n.m_low = 1100.0f;
                n.m_attack = 0.12f;
                n.m_release = 0.3f;
                p.add( n );
            }
        return true;
    }
    case SoundE::TRAIN_WHISTLE:
    {
        p.m_length = 9.0f;
        for ( int k = 0; k < 2; ++k )
            for ( const float f : { k ? 311.0f : 370.0f, k ? 313.5f : 373.0f } )
            {
                PlaceNote n = s.tone( WaveE::PULSE, 0.95f * static_cast<float>( k ), k ? 1.8f : 0.9f, f, 0.35f );
                n.m_low = 1300.0f;
                n.m_attack = 0.1f;
                n.m_release = 0.25f;
                p.add( n );
            }
        return true;
    }
    case SoundE::SHIP_HORN:
    {
        // Deep, slow to speak, twice.
        p.m_length = s.any( 10.0f, 13.0f );
        for ( int k = 0; k < 2; ++k )
            for ( const float f : { 92.0f, 93.2f, 138.0f } )
            {
                PlaceNote n = s.tone( WaveE::SAW, 3.4f * static_cast<float>( k ), k ? 3.0f : 2.4f, f, 0.34f );
                n.m_low = 600.0f;
                n.m_attack = 0.35f;
                n.m_release = 0.6f;
                p.add( n );
            }
        return true;
    }
    case SoundE::ICE_CREAM:
    {
        // A tinny music box with a tune of its own.
        static const int tune[14] = { 7, 4, 7, 9, 7, 2, 4, 5, 9, 7, 4, 2, 4, 0 };
        float            at = 0.0f;
        for ( int k = 0; k < 14; ++k )
        {
            const float dur = k == 5 || k == 13 ? 0.52f : 0.26f;
            s.bell( MetalE::TINE, at, 1047.0f * std::exp2( static_cast<float>( tune[k] ) / 12.0f ), 0.6f, dur + 0.4f );
            at += dur;
        }
        p.m_length = at + 1.8f;
        return true;
    }
    case SoundE::JP_CROSSING:
    {
        // The level crossing's bell: kan, kan, kan.
        p.m_length = 5.0f;
        for ( int k = 0; k < 10; ++k )
        {
            s.bell( MetalE::CLAPPER, 0.5f * static_cast<float>( k ), 700.0f, 0.7f, 0.45f, 0.6f );
            s.bell( MetalE::CLAPPER, 0.5f * static_cast<float>( k ), 750.0f, 0.55f, 0.45f, 0.6f );
        }
        return true;
    }
    case SoundE::PED_SIGNAL:
    {
        // The crossing's tick, then its quick chirps while it is green.
        p.m_length = 5.0f;
        const auto blip = [&]( float at, float f0, float f1, float dur, float amp )
        {
            PlaceNote n = s.tone( WaveE::SINE, at, dur, f0, amp );
            n.m_f1 = f1;
            n.m_f2 = f1;
            n.m_glide = 1.0f;
            n.m_attack = n.m_release = 0.006f;
            p.add( n );
        };
        for ( float at = 0.0f; at < 2.0f; at += 0.5f ) blip( at, 990.0f, 990.0f, 0.04f, 0.45f );
        for ( float at = 2.0f; at < 4.8f; at += 0.4f )
        {
            blip( at, 2400.0f, 1700.0f, 0.09f, 0.4f );
            blip( at + 0.13f, 2400.0f, 1700.0f, 0.09f, 0.3f );
        }
        return true;
    }
    default: return false;
    }
}

/**
 * @brief Animals and nature.
 * @param[in]     sound  which
 * @param[in,out] s      the score
 */
void nature( SoundE sound, Score &s )
{
    Phrase &p = s.m_phrase;
    // A whistled or chirped note: a sine that glides.
    const auto chirp = [&]( float at, float dur, float f0, float f1, float f2, float amp )
    {
        PlaceNote n = s.tone( WaveE::SINE, at, dur, f0, amp );
        n.m_f1 = f1;
        n.m_f2 = f2;
        n.m_glide = 0.45f;
        n.m_attack = std::min( 0.02f, dur * 0.3f );
        n.m_release = std::min( 0.04f, dur * 0.4f );
        p.add( n );
    };
    // A creature's voice with three pitches.
    const auto cry = [&]( float at, float dur, float f0, float f1, float f2, float a, float b, float amp )
    {
        PlaceNote n = s.voice( at, dur, f0, a, b, amp );
        n.m_f1 = f1;
        n.m_f2 = f2;
        n.m_glide = 0.3f;
        n.m_attack = std::min( 0.08f, dur * 0.3f );
        n.m_release = std::min( 0.2f, dur * 0.4f );
        return n;
    };
    switch ( sound )
    {
    case SoundE::SEAGULLS:
    {
        p.m_length = s.any( 3.5f, 5.0f );
        for ( int bird = 0; bird < 2; ++bird )
        {
            float       at = s.any( 0.0f, 1.5f );
            const float f = s.any( 850.0f, 1150.0f );
            for ( int k = 3 + s.of( 4 ); k > 0; --k )
            {
                const float dur = s.any( 0.22f, 0.42f );
                PlaceNote   n = cry( at, dur, f, f * 1.45f, f * 0.85f, 1600.0f, 3100.0f, bird ? 0.35f : 0.6f );
                n.m_q = 3.0f;
                n.m_low = 6000.0f;
                p.add( n );
                at += dur + s.any( 0.03f, 0.12f );
            }
        }
        break;
    }
    case SoundE::TROPICAL_BIRDS:
    {
        p.m_length = 5.0f;
        // A whistler, a trill and a two-note caller.
        const float w = s.any( 1500.0f, 2400.0f );
        float       at = s.any( 0.0f, 0.8f );
        for ( int k = 0; k < 3; ++k, at += 0.45f ) chirp( at, 0.32f, w, w * 1.5f, w * 1.15f, 0.5f );
        PlaceNote trill = s.tone( WaveE::SINE, s.any( 1.6f, 2.8f ), 0.9f, s.any( 3200.0f, 4200.0f ), 0.28f );
        trill.m_amRate = 19.0f;
        trill.m_amDepth = 1.0f;
        trill.m_f2 = trill.m_f0 * 0.85f;
        p.add( trill );
        const float c = s.any( 900.0f, 1300.0f );
        for ( int k = 0; k < 2; ++k )
        {
            chirp( 3.2f + 0.8f * static_cast<float>( k ), 0.14f, c * 1.3f, c * 1.35f, c * 1.3f, 0.45f );
            chirp( 3.4f + 0.8f * static_cast<float>( k ), 0.22f, c, c * 0.98f, c * 0.9f, 0.45f );
        }
        break;
    }
    case SoundE::PARROTS:
    {
        p.m_length = s.any( 3.0f, 4.5f );
        float at = 0.0f;
        for ( int k = 4 + s.of( 4 ); k > 0; --k )
        {
            const float f = s.any( 550.0f, 850.0f ), dur = s.any( 0.12f, 0.3f );
            PlaceNote   n = cry( at, dur, f, f * 1.35f, f * 0.9f, 2300.0f, 3600.0f, s.any( 0.4f, 0.7f ) );
            n.m_amRate = s.any( 55.0f, 85.0f );
            n.m_amDepth = 0.7f;
            n.m_breath = 0.4f;
            n.m_low = 7000.0f;
            n.m_q = 3.0f;
            p.add( n );
            at += dur + s.any( 0.05f, 0.4f );
        }
        break;
    }
    case SoundE::HOWLERS:
    {
        // A chorus of roaring barks that swells and dies.
        p.m_length = 7.0f;
        for ( int who = 0; who < 3; ++who )
        {
            float at = 0.4f * static_cast<float>( who ) + s.any( 0.0f, 0.3f );
            while ( at < 5.2f )
            {
                const float f = s.any( 92.0f, 135.0f ), dur = s.any( 0.6f, 1.4f );
                PlaceNote   n = cry( at, dur, f, f * 1.2f, f * 0.85f, 430.0f, 880.0f, 0.34f + 0.1f * static_cast<float>( who == 0 ) );
                n.m_breath = 0.7f;
                n.m_amRate = s.any( 14.0f, 24.0f );
                n.m_amDepth = 0.45f;
                n.m_attack = 0.18f;
                p.add( n );
                at += dur + s.any( 0.08f, 0.35f );
            }
        }
        break;
    }
    case SoundE::ELEPHANTS:
    {
        // A trumpeting far off, and the rumble they talk in.
        p.m_length = s.any( 6.0f, 9.0f );
        const float f = s.any( 330.0f, 400.0f );
        PlaceNote   t = cry( 0.2f, 1.6f, f, f * 1.9f, f * 1.35f, 1100.0f, 2300.0f, 0.8f );
        t.m_q = 2.5f;
        t.m_breath = 0.3f;
        t.m_vibRate = 11.0f;
        t.m_vibDepth = 0.035f;
        t.m_low = 2400.0f;
        p.add( t );
        PlaceNote r = cry( 2.4f, 2.2f, 46.0f, 58.0f, 40.0f, 200.0f, 420.0f, 0.45f );
        r.m_q = 2.0f;
        r.m_amRate = 13.0f;
        r.m_amDepth = 0.3f;
        r.m_attack = 0.5f;
        r.m_release = 0.7f;
        p.add( r );
        break;
    }
    case SoundE::HYENAS:
    {
        // The rising whoop, then sometimes the laughing chatter.
        p.m_length = s.any( 6.0f, 8.0f );
        float at = 0.2f;
        for ( int k = 0; k < 3; ++k, at += 1.15f )
        {
            const float f = s.any( 300.0f, 360.0f );
            p.add( cry( at, 0.85f, f, f * 1.15f, f * 2.5f, 750.0f, 1700.0f, 0.6f ) );
        }
        if ( s.of( 2 ) )
        {
            at += 0.3f;
            for ( int k = 0; k < 9; ++k, at += 0.13f )
            {
                const float f = 900.0f - 35.0f * static_cast<float>( k ) + s.any( -40.0f, 40.0f );
                p.add( cry( at, 0.1f, f, f * 1.12f, f * 0.9f, 1000.0f, 2400.0f, 0.4f ) );
            }
        }
        break;
    }
    case SoundE::WOLVES:
    {
        // One howls, a second answers higher.
        p.m_length = s.any( 8.0f, 11.0f );
        for ( int who = 0; who < 2; ++who )
        {
            const float f = who ? s.any( 440.0f, 500.0f ) : s.any( 330.0f, 380.0f );
            PlaceNote   n = cry( who ? 1.6f : 0.0f, who ? 3.0f : 3.8f, f * 0.75f, f * 1.25f, f * 0.95f, 520.0f, 1050.0f,
                                 who ? 0.45f : 0.65f );
            n.m_glide = 0.22f;
            n.m_q = 3.5f;
            n.m_attack = 0.35f;
            n.m_release = 0.9f;
            n.m_vibRate = 4.5f;
            n.m_vibDepth = 0.014f;
            n.m_low = 1700.0f;
            p.add( n );
        }
        break;
    }
    case SoundE::LOONS:
    {
        // The wail that jumps up and holds, or the laughing tremolo.
        p.m_length = s.any( 6.0f, 8.0f );
        if ( s.of( 3 ) )
        {
            chirp( 0.0f, 0.9f, 660.0f, 690.0f, 700.0f, 0.55f );
            chirp( 0.85f, 1.5f, 700.0f, 1050.0f, 1040.0f, 0.7f );
            chirp( 2.3f, 0.8f, 1040.0f, 900.0f, 720.0f, 0.5f );
        }
        else
        {
            PlaceNote n = s.tone( WaveE::SINE, 0.0f, 1.6f, 900.0f, 0.65f );
            n.m_f1 = 1180.0f;
            n.m_f2 = 1100.0f;
            n.m_amRate = 8.5f;
            n.m_amDepth = 0.85f;
            n.m_vibRate = 8.5f;
            n.m_vibDepth = 0.05f;
            n.m_attack = 0.08f;
            n.m_release = 0.3f;
            p.add( n );
        }
        break;
    }
    case SoundE::FROGS:
    {
        // A pond full: deep croakers and little peepers over them.
        p.m_length = 4.0f;
        for ( int who = 0; who < 4; ++who )
        {
            const float f = s.any( 90.0f, 210.0f ), every = s.any( 0.45f, 0.9f );
            for ( float at = s.any( 0.0f, every ); at < 3.9f; at += every )
            {
                PlaceNote n = cry( at, s.any( 0.12f, 0.24f ), f, f * 1.15f, f, 700.0f + 250.0f * static_cast<float>( who ), 1900.0f, 0.3f );
                n.m_wave = WaveE::PULSE;
                n.m_amRate = 38.0f;
                n.m_amDepth = 0.8f;
                p.add( n );
            }
        }
        for ( int k = 0; k < 16; ++k )
        {
            const float f = s.of( 2 ) ? 2750.0f : 3100.0f;
            chirp( s.any( 0.0f, 3.8f ), 0.08f, f, f * 1.1f, f * 1.12f, s.any( 0.08f, 0.16f ) );
        }
        break;
    }
    case SoundE::SHEEP_BELLS:
    {
        p.m_length = 5.0f;
        static const float herd[4] = { 520.0f, 660.0f, 790.0f, 940.0f };
        for ( int k = 0; k < 22; ++k )
            s.bell( MetalE::CLAPPER, s.any( 0.0f, 4.8f ), herd[s.of( 4 )] * s.any( 0.99f, 1.01f ), s.any( 0.2f, 0.45f ), 0.5f );
        for ( int k = 0; k < 2; ++k )
        {
            const float f = s.any( 260.0f, 420.0f );
            PlaceNote   n = cry( s.any( 0.2f, 4.0f ), s.any( 0.5f, 0.9f ), f, f * 1.08f, f * 0.9f, 800.0f, 1600.0f, 0.5f );
            n.m_amRate = 9.0f;
            n.m_amDepth = 0.6f;
            n.m_vibRate = 9.0f;
            n.m_vibDepth = 0.03f;
            p.add( n );
        }
        break;
    }
    case SoundE::ROOSTER:
    {
        // Four syllables, the third the longest and highest.
        p.m_length = s.any( 4.5f, 7.0f );
        const float f = s.any( 0.9f, 1.1f );
        static const float when[4][5] = { { 0.0f, 0.16f, 440.0f, 520.0f, 500.0f }, { 0.2f, 0.18f, 560.0f, 680.0f, 640.0f },
                                          { 0.44f, 0.24f, 700.0f, 760.0f, 740.0f }, { 0.72f, 0.95f, 850.0f, 880.0f, 520.0f } };
        for ( const auto &w : when )
        {
            PlaceNote n = cry( w[0], w[1], w[2] * f, w[3] * f, w[4] * f, 1300.0f, 2600.0f, 0.65f );
            n.m_q = 3.5f;
            n.m_amRate = 30.0f;
            n.m_amDepth = 0.25f;
            n.m_low = 5500.0f;
            p.add( n );
        }
        break;
    }
    case SoundE::DOGS:
    {
        p.m_length = s.any( 3.0f, 5.5f );
        const float f = s.any( 260.0f, 430.0f );
        float       at = 0.0f;
        for ( int k = 2 + s.of( 4 ); k > 0; --k )
        {
            PlaceNote n = cry( at, s.any( 0.11f, 0.18f ), f, f * 1.45f, f * 0.7f, 750.0f, 1500.0f, 0.65f );
            n.m_breath = 0.45f;
            n.m_attack = 0.012f;
            n.m_release = 0.06f;
            p.add( n );
            at += s.any( 0.22f, 0.5f );
        }
        break;
    }
    case SoundE::WIND_CHIMES:
    {
        p.m_length = 4.0f;
        float at = s.any( 0.0f, 0.5f );
        while ( at < 3.8f )
        {
            s.bell( MetalE::CHIME, at, Score::pitch( { 0, 2, 4, 7, 9 }, s.of( 7 ), 1319.0f ), s.any( 0.15f, 0.4f ), 1.8f );
            at += s.of( 3 ) ? s.any( 0.07f, 0.2f ) : s.any( 0.5f, 1.1f );
        }
        break;
    }
    case SoundE::WOODPECKER:
    {
        // A drum roll on a hollow trunk, slowing a little.
        p.m_length = s.any( 2.5f, 5.0f );
        float at = 0.0f, gap = 0.047f;
        for ( int k = 0; k < 16; ++k )
        {
            const float a = 0.9f - 0.035f * static_cast<float>( k );
            p.add( s.noise( at, 0.03f, 1250.0f, 900.0f, 4.0f, a, 0.002f, 0.022f ) );
            p.add( s.noise( at, 0.04f, 480.0f, 420.0f, 9.0f, a * 0.8f, 0.002f, 0.03f ) );
            at += gap;
            gap *= 1.02f;
        }
        break;
    }
    case SoundE::SKUA:
    {
        // Short harsh calls, lower than a gull's.
        p.m_length = s.any( 2.5f, 3.5f );
        float       at = s.any( 0.0f, 0.6f );
        const float f = s.any( 520.0f, 680.0f );
        for ( int k = 4 + s.of( 4 ); k > 0; --k )
        {
            const float dur = s.any( 0.1f, 0.18f );
            PlaceNote   n = cry( at, dur, f, f * 1.15f, f * 0.8f, 1200.0f, 2600.0f, 0.6f );
            n.m_q = 2.0f;
            n.m_low = 4500.0f;
            p.add( n );
            at += dur + s.any( 0.05f, 0.14f );
        }
        break;
    }
    case SoundE::GENERATOR:
    {
        // Slow even thumps of a diesel, far off.
        p.m_length = 5.0f;
        for ( int k = 0; k < 40; ++k )
        {
            const float at = 0.12f * static_cast<float>( k );
            p.add( s.noise( at, 0.09f, 95.0f, 80.0f, 6.0f, k % 2 ? 0.6f : 0.9f, 0.008f, 0.06f ) );
        }
        break;
    }
    case SoundE::DESERT_WIND:
    {
        // A moan that rises and falls, with sand hissing.
        p.m_length = 5.0f;
        const float a = s.any( 260.0f, 420.0f ), b = s.any( 420.0f, 720.0f );
        PlaceNote   moan = s.noise( 0.0f, 6.0f, a, a * 0.8f, 14.0f, 0.8f, 1.6f, 1.6f );
        moan.m_f1 = b;
        p.add( moan );
        p.add( s.noise( 0.0f, 6.0f, a * 1.5f, a * 1.3f, 9.0f, 0.3f, 2.0f, 2.0f ) );
        p.add( s.noise( 0.5f, 5.0f, 3200.0f, 4200.0f, 0.8f, 0.07f, 1.8f, 1.8f ) );
        break;
    }
    default: break;
    }
}

}   // namespace

void composePhrase( SoundE sound, dsp::Noise &dice, Phrase &phrase )
{
    phrase.m_count = 0;
    phrase.m_length = 4.0f;
    Score s{ dice, phrase };
    if ( !bellsAndCalls( sound, s ) && !musicians( sound, s ) && !streets( sound, s ) ) nature( sound, s );
    std::sort( phrase.m_notes.begin(), phrase.m_notes.begin() + phrase.m_count,
               []( const PlaceNote &a, const PlaceNote &b ) { return a.m_at < b.m_at; } );
}

}   // namespace sunstreak
