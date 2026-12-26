/**
 * @file SeaRoadTests.cpp
 * @brief Tests of the tide over a causeway, the ice road and hairpins in tunnels.
 * @author Rene Weller
 */
#include "SeaRoadTests.h"

#include "Biome.h"
#include "Season.h"
#include "Tide.h"
#include "Track.h"

#include <cmath>
#include <cstdio>

using namespace sunstreak;

/**
 * @brief Counts the tunnels of a place's pass that hold a hairpin, and all of its stage's tunnels.
 * @param[in]  place  its key
 * @param[out] bends  those round a hairpin
 * @return the tunnels in all
 */
static int tunnelsOf( const char *place, int &bends )
{
    TrackParams params;
    params.m_biome = biomeId( place );
    bends = 0;
    if ( params.m_biome < 0 ) return 0;
    Track road( 11, params );
    road.generateTo( StageLength );
    int   all = 0;
    float turned = 0.0f;
    bool  inside = false;
    for ( long j = 0; j < static_cast<long>( StageLength / SegmentLength ); ++j )
    {
        const Segment &seg = road.segment( j );
        const bool     tunnel = seg.m_flags & SEG_TUNNEL;
        if ( tunnel ) turned += seg.m_curve * SegmentLength;
        if ( inside && !tunnel )
        {
            ++all;
            bends += std::abs( turned ) > 2.0f ? 1 : 0;   // (a hairpin turns 2.4 rad)
            turned = 0.0f;
        }
        inside = tunnel;
    }
    return all;
}

void seaRoadTests( void ( *check )( bool, const char * ) )
{
    {   // The water below a pass lies flat, under every road of it, and the mountainside dips into it below the foot.
        bool under = true, dips = true;
        for ( const char *place : { "SA_CALOBRA", "LYSEVEGEN", "KELOK_44" } )
        {
            TrackParams params;
            params.m_biome = biomeId( place );
            Track road( 11, params );
            road.generateTo( StageLength );
            const Serpentine *pass = nullptr;
            for ( long j = 0; j < static_cast<long>( StageLength / SegmentLength ) && !pass; ++j )
                pass = road.serpentineAt( j );
            if ( !pass || !pass->overWater() )
            {
                under = dips = false;
                continue;
            }
            for ( long j = pass->m_first; j <= pass->m_last; ++j )
                under = under && road.segment( j ).m_pos.m_y >= pass->m_sheet + 3.9;
            dips = dips && pass->height( pass->m_origin.m_x - 600.0 * pass->m_axisX,
                                         pass->m_origin.m_z - 600.0 * pass->m_axisZ ) < pass->m_sheet;
        }
        check( under, "the water of a pass lies under all its road" );
        check( dips, "below the foot of a pass the mountainside goes under its water" );
    }
    {   // The tide's course by the clock: dry at the start, on the road when a normal drive is through.
        const double due = tideDue( StageLength, 70.0f );
        bool         rising = true;
        float        last = -10.0f;
        for ( double t = 0.0; t < due + 2.0 * TideRise; t += 1.0 )
        {
            const float level = tideByClock( t, due );
            rising = rising && level >= last;
            last = level;
        }
        check( rising && tideByClock( 0.0, due ) == TideLow && tideByClock( due - 1.0, due ) < TideOver &&
                   tideByClock( due + 1.0, due ) >= TideOver && std::abs( last - TideHigh ) < 1e-4f,
               "the tide starts low, only rises and reaches the road when its time is up" );
        check( due > StageLength / ( 0.6 * 70.0 ) && due < StageLength / ( 0.5 * 70.0 ),
               "a drive at 60 percent of the top speed just beats it" );
        bool dry = true;
        for ( int i = 0; i <= 100; ++i )
            dry = dry && tideByDistance( i * 0.01 ) <= TideStays + 1e-4f && tideByDistance( i * 0.01 ) >= TideLow;
        check( dry && TideStays < TideOver && tideByDistance( 0.4 ) == tideByDistance( 0.4 ),
               "where times are compared the tide follows the distance and stays off the road" );
        check( tideOncoming( TideLow ) == 1.0f && tideOncoming( TideOver ) == 0.0f,
               "the oncoming traffic thins out to none as the water comes" );
    }
    {   // The words of the place files.
        int tide = 0, ice = 0;
        bool winter = true;
        for ( int i = 0; i < biomeCount(); ++i )
        {
            const BiomeDef &d = biomeDef( static_cast<BiomeE>( i ) );
            tide += d.m_tide ? 1 : 0;
            if ( !d.m_ice ) continue;
            ++ice;
            for ( float phase : { -1.0f, 0.0f, 0.5f } )
                winter = winter && seasonAt( static_cast<BiomeE>( i ), phase ).m_winter == 1.0f;
        }
        check( tide == 1 && ice == 1, "one tidal causeway and one ice road" );
        check( winter, "the ice road has winter all the year, with the seasons off as well" );
        check( IceGrip > 0.4f && IceGrip < 0.65f, "ice holds clearly less than snow, but the car still drives" );
    }
    {   // Hairpins in tunnels.
        int       san = 0, lyse = 0;
        const int sanAll = tunnelsOf( "SAN_BOLDO", san ), lyseAll = tunnelsOf( "LYSEVEGEN", lyse );
        std::printf( "      tunnels: San Boldo %d (%d bends), Lysevegen %d (%d bends)\n", sanAll, san, lyseAll, lyse );
        check( san == 5 && sanAll == 5 && lyse == 1 && lyseAll == 1,
               "San Boldo has five hairpins in the rock, the Lysevegen one" );
    }
}
