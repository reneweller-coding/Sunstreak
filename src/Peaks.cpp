/**
 * @file Peaks.cpp
 * @brief The mountains on the horizon (Peaks.h).
 *
 * @author Rene Weller
 */
#include "Peaks.h"

#include "MathUtil.h"
#include "Track.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace sunstreak
{

namespace
{

/**
 * @brief An outline from its points.
 * @param[in] points  left to right
 * @return them, the last one repeated to fill the array
 */
PeakKnots knots( std::initializer_list<Vector2> points )
{
    PeakKnots k{};
    k.fill( Vector2{ 1.0f, 0.0f } );
    std::copy_n( points.begin(), std::min( points.size(), k.size() ), k.begin() );
    return k;
}

}   // namespace

PeakShapeE peakShape( std::string_view name )
{
    static const std::string_view names[] = { "cone", "broad", "twin", "horn", "massif", "table", "dome", "ridge" };
    for ( size_t i = 0; i < std::size( names ); ++i )
        if ( name == names[i] ) return static_cast<PeakShapeE>( i + 1 );
    return PeakShapeE::NONE;
}

bool peakFits( const HorizonPeak &peak )
{
    return std::abs( peak.m_offset ) <= 40.0f && peak.m_halfWidth >= 4.0f && peak.m_halfWidth <= 40.0f &&
           peak.m_height >= 3.0f && peak.m_height <= 16.0f && peak.m_snowLine >= 0.0f && peak.m_snowLine <= 1.0f;
}

const PeakKnots &peakKnots( PeakShapeE shape )
{
    static const std::array<PeakKnots, static_cast<size_t>( PeakShapeE::COUNT )> table = {
        knots( {} ),
        // Cone: flanks curving in, a small flat top with a dent for the crater.
        knots( { { -1.0f, 0.0f }, { -0.76f, 0.09f }, { -0.55f, 0.22f }, { -0.37f, 0.42f }, { -0.23f, 0.66f }, { -0.11f, 0.94f },
                 { -0.07f, 1.0f }, { -0.02f, 0.96f }, { 0.04f, 0.99f }, { 0.09f, 0.97f }, { 0.13f, 0.89f }, { 0.25f, 0.64f },
                 { 0.39f, 0.42f }, { 0.57f, 0.23f }, { 0.78f, 0.09f }, { 1.0f, 0.0f } } ),
        // Broad: a wide dome-shouldered volcano with a flat top.
        knots( { { -1.0f, 0.0f }, { -0.76f, 0.18f }, { -0.55f, 0.47f }, { -0.40f, 0.78f }, { -0.29f, 0.94f }, { -0.13f, 1.0f },
                 { 0.03f, 0.96f }, { 0.19f, 0.98f }, { 0.31f, 0.91f }, { 0.44f, 0.68f }, { 0.58f, 0.42f }, { 0.77f, 0.20f },
                 { 1.0f, 0.0f } } ),
        // Twin: the large cone left of the middle, a smaller one right of it.
        knots( { { -1.0f, 0.0f }, { -0.76f, 0.20f }, { -0.55f, 0.52f }, { -0.38f, 0.86f }, { -0.29f, 1.0f }, { -0.21f, 0.99f },
                 { -0.13f, 0.90f }, { 0.04f, 0.56f }, { 0.19f, 0.37f }, { 0.31f, 0.46f }, { 0.45f, 0.67f }, { 0.51f, 0.69f },
                 { 0.58f, 0.62f }, { 0.76f, 0.28f }, { 1.0f, 0.0f } } ),
        // Horn: a leaning point over a shoulder.
        knots( { { -1.0f, 0.0f }, { -0.70f, 0.13f }, { -0.46f, 0.30f }, { -0.27f, 0.46f }, { -0.18f, 0.48f }, { -0.07f, 0.72f },
                 { 0.03f, 0.90f }, { 0.11f, 1.0f }, { 0.17f, 0.95f }, { 0.19f, 0.78f }, { 0.25f, 0.60f }, { 0.37f, 0.49f },
                 { 0.46f, 0.40f }, { 0.66f, 0.18f }, { 1.0f, 0.0f } } ),
        // Massif: several jagged tops, the middle one highest.
        knots( { { -1.0f, 0.0f }, { -0.74f, 0.22f }, { -0.55f, 0.52f }, { -0.45f, 0.44f }, { -0.32f, 0.74f }, { -0.22f, 0.63f },
                 { -0.08f, 0.89f }, { 0.01f, 1.0f }, { 0.08f, 0.82f }, { 0.17f, 0.90f }, { 0.29f, 0.60f }, { 0.43f, 0.73f },
                 { 0.54f, 0.50f }, { 0.73f, 0.25f }, { 1.0f, 0.0f } } ),
        // Table: a flat top between cliffs, scree below.
        knots( { { -1.0f, 0.0f }, { -0.80f, 0.20f }, { -0.66f, 0.42f }, { -0.59f, 0.85f }, { -0.54f, 0.98f }, { -0.30f, 1.0f },
                 { -0.02f, 0.96f }, { 0.24f, 0.99f }, { 0.50f, 0.97f }, { 0.57f, 0.84f }, { 0.66f, 0.45f }, { 0.81f, 0.23f },
                 { 1.0f, 0.0f } } ),
        // Dome: round rock rising steeply from the plain.
        knots( { { -1.0f, 0.0f }, { -0.88f, 0.30f }, { -0.72f, 0.60f }, { -0.53f, 0.82f }, { -0.30f, 0.95f }, { -0.06f, 1.0f },
                 { 0.19f, 0.96f }, { 0.41f, 0.85f }, { 0.59f, 0.68f }, { 0.73f, 0.47f }, { 0.87f, 0.21f }, { 1.0f, 0.0f } } ),
        // Ridge: a long wall with a slightly higher middle.
        knots( { { -1.0f, 0.0f }, { -0.86f, 0.40f }, { -0.71f, 0.69f }, { -0.57f, 0.64f }, { -0.41f, 0.83f }, { -0.25f, 0.77f },
                 { -0.07f, 1.0f }, { 0.09f, 0.91f }, { 0.21f, 0.96f }, { 0.37f, 0.74f }, { 0.52f, 0.83f }, { 0.68f, 0.64f },
                 { 0.85f, 0.42f }, { 1.0f, 0.0f } } ),
    };
    const size_t i = static_cast<size_t>( shape );
    return table[i < table.size() ? i : 0];
}

float peakAzimuth( float heading, float offset )
{
    // The road's forward is (-sin h, cos h), so its azimuth is -h; to the right of it the azimuth falls.
    return -heading - offset * DEG2RAD;
}

float peakShow( const Environment &env, float smog )
{
    float show = 1.0f - smoothstepf( 0.0022f, 0.0045f, env.m_fogDensity );
    // A winter's light flurries only veil it; a snowfall front hides it.
    show *= 1.0f - smoothstepf( 0.3f, 0.8f, env.m_snow );
    show *= 1.0f - 0.5f * smoothstepf( 0.2f, 0.8f, env.m_rain );
    show *= 1.0f - 0.25f * clampf( smog, 0.0f, 1.0f );
    return show * ( 1.0f - env.m_underwater );
}

void placePeak( Environment &env, Track &track, double s, float smog )
{
    // The place with the larger share is the one of the stage the distance lies in (the blend is half way at a border).
    const int      stage = track.stageAt( std::max( 0.0, s ) );
    const BiomeMix mix = track.biomeMix( s );
    const bool     entering = mix.m_t < 0.5f;   // else the place blended to is ours and the other lies behind
    const float    own = entering ? 1.0f - mix.m_t : mix.m_t;
    int            at = stage;
    HorizonPeak    peak = biomeDef( entering ? mix.m_from : mix.m_to ).m_peak;
    const HorizonPeak &other = biomeDef( entering ? mix.m_to : mix.m_from ).m_peak;
    float share = own;
    if ( peak.m_shape != PeakShapeE::NONE )
    {
        // Two mountains: the one sinks away before the other rises (nothing left at the border).
        if ( mix.m_t > 0.0f && other.m_shape != PeakShapeE::NONE ) share = std::abs( 1.0f - 2.0f * mix.m_t );
    }
    else if ( other.m_shape != PeakShapeE::NONE && mix.m_t > 0.0f )
    {
        peak = other;
        share = 1.0f - own;
        at = std::max( 0, entering ? stage + 1 : stage - 1 );
    }
    else
        return;
    env.m_peak = peak;
    // It must stand out of the place's ranges: it is higher than they are, and round about it they duck (the far one is
    // drawn up to 1.2 times their height).
    const float full = std::max( peak.m_height, std::min( 16.0f, 1.1f * env.m_mountainHeight ) );
    env.m_peak.m_height = share * full;
    env.m_peakDuck = share * ( 1.0f - std::min( 1.0f, 0.6f * full / std::max( env.m_mountainHeight, 0.01f ) ) );
    env.m_peakAzimuth = peakAzimuth( track.stageHeading( at ), peak.m_offset );
    env.m_peakShow = share > 0.0f ? peakShow( env, smog ) : 0.0f;
}

}   // namespace sunstreak
