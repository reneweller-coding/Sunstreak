/**
 * @file BandDsp.h
 * @brief The cheap sine and envelope the regional stations' band is built of.
 * @author Rene Weller
 */
#pragma once

#include "Dsp.h"

#include <cmath>
#include <cstdint>
#include <cstring>

namespace sunstreak::band
{

constexpr float Dt = 1.0f / dsp::SampleRate;   ///< seconds a sample

/**
 * @brief The sine of a number of turns, as a parabola with one correction: within a thousandth, and cheap.
 *
 * @param[in] turns  any, not negative
 *
 * @return the sine
 */
inline float turn( float turns )
{
    const float x = 2.0f * ( turns - static_cast<float>( static_cast<int>( turns + 0.5f ) ) );
    const float y = 4.0f * x * ( 1.0f - std::abs( x ) );
    return y * ( 0.775f + 0.225f * std::abs( y ) );
}

/**
 * @brief dsp::sine() with turn().
 *
 * @param[in,out] phase  0..1
 *
 * @param[in]     f      frequency
 *
 * @return the sine
 */
inline float wave( float &phase, float f )
{
    const float y = turn( phase );
    phase += f * Dt;
    phase -= static_cast<float>( static_cast<int>( phase ) );
    return y;
}

/**
 * @brief e to a power that is not positive, from the float's own exponent: within a few hundredths, which no envelope
 *        lets hear.
 *
 * @param[in] x  the power (<= 0)
 *
 * @return the value
 */
inline float decayed( float x )
{
    if ( x < -60.0f ) return 0.0f;
    const uint32_t bits = static_cast<uint32_t>( 12102203.0f * x + 1064866805.0f );
    float          y;
    std::memcpy( &y, &bits, sizeof y );
    return y;
}

}   // namespace sunstreak::band
