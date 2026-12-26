/**
 * @file SnowPlough.cpp
 * @brief Snow ploughs: the lanes they clear, and how the traffic brings them (one a snowy stage, in modes with a calendar).
 * @author Rene Weller
 */
#include "SnowPlough.h"

#include "Customs.h"
#include "Data.h"
#include "Rng.h"
#include "Season.h"
#include "Traffic.h"

#include <algorithm>
#include <cmath>

namespace sunstreak
{

namespace
{

constexpr double PloughAhead = 650.0;   ///< the stage's own plough comes into being this far ahead
constexpr float  PloughSpeed = 12.0f;   ///< and drives at this pace (m/s)

/**
 * @brief Whether a traffic model is a plough.
 * @param[in] models  the models
 * @param[in] model   the model
 * @return true if it is
 */
bool ploughModel( const Models &models, int model )
{
    const auto &signatures = signatureShapes();
    for ( size_t s = 0; s < signatures.size() && s < models.m_signatureModel.size(); ++s )
    {
        const std::vector<int> &paints = models.m_signatureModel[s];
        if ( std::find( paints.begin(), paints.end(), model ) != paints.end() )
            return ploughShape( dataShapes()[static_cast<size_t>( signatures[s].m_shape )].m_name );
    }
    return false;
}

}   // namespace

bool ploughShape( const std::string &name )
{
    return name.rfind( "CU_PLOUGH_", 0 ) == 0;
}

float clearedShare( const ClearedStrip &strip, double s )
{
    const double length = std::abs( strip.m_blade - strip.m_far );
    const double behind = strip.m_far < strip.m_blade ? strip.m_blade - s : s - strip.m_blade;
    if ( behind < 0.0 || behind > length ) return 0.0f;
    return static_cast<float>( std::min( 1.0, ( length - behind ) / ClearedFade ) );
}

float clearedAt( const std::vector<ClearedStrip> &strips, const Track &track, double s, float x )
{
    float out = 0.0f;
    if ( strips.empty() || s < 0.0 ) return out;
    const Segment &seg = track.segment( static_cast<long>( s / SegmentLength ) );
    if ( seg.m_flags & SEG_TUNNEL ) return out;
    for ( const ClearedStrip &strip : strips )
        if ( strip.m_lane < seg.m_lanes && std::abs( x - seg.laneX( strip.m_lane ) ) < 0.5f * seg.laneWidth() )
            out = std::max( out, clearedShare( strip, s ) );
    return out;
}

void drawCleared( const std::vector<ClearedStrip> &strips, const Track &track, double eyeS, float snow,
                  float light, const RoadQuad &quad )
{
    const float there = std::min( 1.0f, snow * 1.5f );
    auto        tone = [&]( int r, int g, int b, float a )
    {
        return Color{ static_cast<unsigned char>( static_cast<float>( r ) * light ),
                      static_cast<unsigned char>( static_cast<float>( g ) * light ),
                      static_cast<unsigned char>( static_cast<float>( b ) * light ),
                      static_cast<unsigned char>( std::clamp( a * there, 0.0f, 255.0f ) ) };
    };
    for ( const ClearedStrip &strip : strips )
    {
        const double lo = std::max( std::min( strip.m_blade, strip.m_far ), eyeS - 60.0 );
        const double hi = std::min( std::max( strip.m_blade, strip.m_far ), eyeS + 650.0 );
        for ( long k = static_cast<long>( std::floor( lo / SegmentLength ) );
              static_cast<double>( k ) * SegmentLength < hi; ++k )
        {
            const double a = std::max( lo, static_cast<double>( k ) * SegmentLength );
            const double b = std::min( hi, static_cast<double>( k + 1 ) * SegmentLength );
            const Segment &seg = track.segment( k );
            if ( b <= a || ( seg.m_flags & SEG_TUNNEL ) || strip.m_lane >= seg.m_lanes ) continue;
            const Segment &next = track.segment( k + 1 );
            const float    fa = clearedShare( strip, a + 0.01 ), fb = clearedShare( strip, b - 0.01 );
            const float    f = 0.5f * ( fa + fb );
            if ( f <= 0.0f ) continue;
            const float xa = seg.laneX( strip.m_lane );
            const float xb = strip.m_lane < next.m_lanes ? next.laneX( strip.m_lane ) : xa;
            const float half = 0.5f * seg.laneWidth();
            // Higher the further off, so that the road does not show through.
            const float lift = 0.025f + 0.00012f * static_cast<float>( std::max( 0.0, a - eyeS ) );
            // A quad along the road from x0 to x1 beside the lane's middle.
            auto band = [&]( float x0, float x1, float up, Color col )
            {
                quad( track.pointAt( a, xa + x0, lift + up ), track.pointAt( b, xb + x0, lift + up ),
                      track.pointAt( b, xb + x1, lift + up ), track.pointAt( a, xa + x1, lift + up ), col );
            };
            const uint64_t h = hash64( static_cast<uint64_t>( k ) * 31 + static_cast<uint64_t>( strip.m_lane ) );
            band( -half + 0.3f, half - 0.3f, 0.0f, tone( 50, 55, 68, 232.0f * f ) );
            band( -half + 0.08f, -half + 0.3f, 0.0f, tone( 96, 102, 116, 150.0f * f ) );   // slushy edges
            band( half - 0.3f, half - 0.08f, 0.0f, tone( 96, 102, 116, 150.0f * f ) );
            // The wet sheen where the wheels run.
            for ( float x : { -0.85f, 0.85f } ) band( x - 0.28f, x + 0.28f, 0.004f, tone( 104, 118, 146, 70.0f * f ) );
            // What the blade has left: a few thin white streaks, here and there.
            for ( int i = 0; i < 3; ++i )
                if ( ( h >> ( i * 9 ) ) % 5 < 2 )
                {
                    const float x = -1.2f + 1.2f * static_cast<float>( i ) +
                                    0.004f * static_cast<float>( ( h >> ( i * 7 + 3 ) ) % 100 ) - 0.2f;
                    band( x, x + 0.07f, 0.008f, tone( 214, 222, 238, 150.0f * f ) );
                }
            // The ridge at the edge: low, so that the lane shows.
            const float  edge = strip.m_throw * ( half - 0.04f );
            auto         height = [&]( long at, float share )
            { return share * ( 0.17f + 0.0012f * static_cast<float>( hash64( static_cast<uint64_t>( at ) * 977 ) % 100 ) ); };
            const float ha = height( k, fa ), hb = height( k + 1, fb );
            const float in = edge - strip.m_throw * 0.28f, out = edge + strip.m_throw * 0.34f;
            const Vec3d ia = track.pointAt( a, xa + in, lift ), ib = track.pointAt( b, xb + in, lift );
            const Vec3d oa = track.pointAt( a, xa + out, lift ), ob = track.pointAt( b, xb + out, lift );
            const Vec3d ca = track.pointAt( a, xa + edge, lift + ha ), cb = track.pointAt( b, xb + edge, lift + hb );
            quad( ia, ib, cb, ca, tone( 168, 182, 214, 255.0f ) );
            quad( ca, cb, ob, oa, tone( 238, 242, 252, 255.0f ) );
        }
    }
}

void Traffic::ploughForce( const Track &track, const PlayerCar &player, const Models &models )
{
    const bool forced = m_ploughAhead > 0.0;
    if ( !forced && ( !m_calendar.m_on || !m_snowNow || m_density <= 0.0f ) ) return;
    if ( models.m_signatureModel.empty() ) return;
    const double at = player.m_s + ( forced ? m_ploughAhead : PloughAhead );
    const long   stage = track.stageAt( at );
    if ( !forced && ( stage == m_ploughStage || at < m_ploughNext ) ) return;
    m_ploughNext = at + 150.0;   // not here: a little further on
    const BiomeE    id = track.stageBiome( stage );
    const BiomeDef &place = biomeDef( id );
    if ( !place.m_country || place.m_park != ParkE::NONE || place.m_piste ) return;
    // The place's own plough.
    Moment moment = m_calendar.at( track, at );
    moment.m_on = true;
    moment.m_winter = true;
    int            model = -1;
    const uint64_t h = hash64( m_customSeed * 7 + static_cast<uint64_t>( stage ) );
    for ( const SignaturePick &p : timedMix( drivePlace( place, id, false ), moment ) )
    {
        const auto &shape = dataShapes()[static_cast<size_t>( signatureShapes()[static_cast<size_t>( p.m_signature )].m_shape )];
        if ( !ploughShape( shape.m_name ) ) continue;
        const std::vector<int> &paints = models.m_signatureModel[static_cast<size_t>( p.m_signature )];
        if ( !paints.empty() ) model = paints[h % paints.size()];
    }
    if ( model < 0 ) return;
    m_wanted.push_back( model );
    if ( !forced && !models.ready( model ) ) return;
    const Segment &seg = track.segment( static_cast<long>( at / SegmentLength ) );
    int            first = 0, last = -1;
    const int      onc = oncomingLanes( track, seg, first, last );
    // Every other stage it comes the other way, where the road has two directions.
    const bool oncoming = onc > 0 && ( forced ? m_ploughOncoming : ( h >> 20 ) % 2 == 0 );
    const bool keepLeft = countryInfo( place.m_country ).m_left;
    int        lo = 0, hi = seg.m_lanes - 1;
    if ( oncoming )
        lo = first, hi = last;
    else if ( onc > 0 )
        ( first == 0 ? lo : hi ) = first == 0 ? last + 1 : first - 1;
    const bool innerLow = onc > 0 ? ( first == 0 ) != oncoming : !keepLeft;
    const int  lane = innerLow ? hi : lo;
    if ( hi < lo || laneClosedAhead( track, at - 100.0, lane, 300.0 ) ) return;
    std::erase_if( m_cars, [&]( const TrafficCar &o )
                   { return !o.m_siren && !o.m_pack && !o.m_convoy && o.m_lane == lane && std::abs( o.m_s - at ) < 45.0; } );
    const VehicleModel &vm = models.m_traffic[static_cast<size_t>( model )];
    TrafficCar          c;
    c.m_s = at;
    c.m_lane = lane;
    c.m_x = seg.laneX( lane );
    c.m_model = model;
    c.m_length = vm.m_length;
    c.m_width = vm.m_width;
    c.m_cruise = c.m_speed = PloughSpeed;
    c.m_oncoming = oncoming;
    if ( oncoming ) c.m_yaw = Tau * 0.5f;
    c.m_plate = static_cast<uint32_t>( hash64( static_cast<uint64_t>( at * 64.0 ) ) );
    c.m_plateAt = id;
    c.m_plough = 2;
    m_cars.push_back( c );
    m_ploughStage = stage;
    m_ploughAhead = 0.0;
}

void Traffic::ploughStep( const Track &track, const PlayerCar &player, const Models &models )
{
    ploughForce( track, player, models );
    for ( ClearedStrip &strip : m_cleared ) strip.m_live = false;
    for ( TrafficCar &c : m_cars )
    {
        if ( c.m_plough == 0 ) c.m_plough = ploughModel( models, c.m_model ) ? 2 : 1;
        if ( c.m_plough != 2 || c.m_state != WreckE::DRIVES ) continue;
        const Segment &seg = track.segment( static_cast<long>( std::max( 0.0, c.m_s ) / SegmentLength ) );
        if ( c.m_lane < 0 || c.m_lane >= seg.m_lanes ) continue;
        if ( c.m_strip == 0 )
        {
            // New and still far off: it works from its direction's edge of the road, so that the ridge lies there.
            c.m_strip = ++m_stripCount;
            int       first = 0, last = -1;
            const int onc = oncomingLanes( track, seg, first, last );
            if ( std::abs( c.m_s - player.m_s ) > 400.0 && onc > 0 && !seg.divided() )
            {
                const int edge = c.m_oncoming == ( first == 0 ) ? 0 : seg.m_lanes - 1;
                if ( laneFree( edge, c.m_s, &c ) )
                {
                    c.m_lane = edge;
                    c.m_x = seg.laneX( edge );
                }
            }
            m_ploughStage = track.stageAt( c.m_s );
            ClearedStrip fresh;
            fresh.m_id = c.m_strip;
            m_cleared.push_back( fresh );
        }
        const auto it = std::find_if( m_cleared.begin(), m_cleared.end(),
                                      [&]( const ClearedStrip &strip ) { return strip.m_id == c.m_strip; } );
        if ( it == m_cleared.end() ) continue;
        const double dir = c.m_oncoming ? -1.0 : 1.0;
        it->m_blade = c.m_s + dir * 0.5 * static_cast<double>( c.m_length );
        it->m_far = std::max( 0.0, it->m_blade - dir * ClearedLength );
        it->m_lane = c.m_lane;
        it->m_throw = seg.laneX( c.m_lane ) < 0.0f ? -1.0f : 1.0f;
        it->m_live = true;
    }
    // What a plough has left stays until the player is past it.
    std::erase_if( m_cleared, [&]( const ClearedStrip &strip )
                   { return !strip.m_live && player.m_s > std::max( strip.m_blade, strip.m_far ) + 60.0; } );
}

}   // namespace sunstreak
