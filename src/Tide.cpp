/**
 * @file Tide.cpp
 * @brief The tide's course.
 * @author Rene Weller
 */
#include "Tide.h"

#include "MathUtil.h"

#include <algorithm>

namespace sunstreak
{

double tideDue( double length, float topSpeed )
{
    return length / std::max( 8.0, TideDriver * static_cast<double>( topSpeed ) ) * TideSlack;
}

float tideByClock( double time, double due )
{
    if ( time < due ) return lerpf( TideLow, TideOver, static_cast<float>( std::max( 0.0, time ) / due ) );
    return lerpf( TideOver, TideHigh, smoothstepf( 0.0f, 1.0f, static_cast<float>( ( time - due ) / TideRise ) ) );
}

float tideByDistance( double share )
{
    return lerpf( TideLow, TideStays, clampf( static_cast<float>( share ), 0.0f, 1.0f ) );
}

float tideOncoming( float level ) { return 1.0f - smoothstepf( -0.65f, -0.05f, level ); }

}   // namespace sunstreak
