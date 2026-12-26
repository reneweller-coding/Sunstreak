/**
 * @file TrafficCustoms.cpp
 * @brief What the traffic brings only at its time: winter service and school runs (data shapes with "on", "from",
 *        "winter", "term") and the wedding convoys of data/customs.txt.
 * @author Rene Weller
 */
#include "Traffic.h"

#include "Customs.h"
#include "Data.h"
#include "Everyday.h"
#include "Season.h"

#include <algorithm>
#include <cmath>

namespace sunstreak
{

namespace
{

constexpr double ConvoyAhead = 900.0;      ///< a convoy comes into being this far ahead, beyond the fog
constexpr double ConvoyApart = 40000.0;    ///< and at least this far behind the one before (m)
constexpr float  ConvoySpeed = 11.0f;      ///< its pace (m/s)
constexpr float  CarriagePace = 5.5f;      ///< with a carriage behind horses in it
constexpr float  ConvoyGap = 4.5f;         ///< between two of its vehicles (m)

/**
 * @brief The traffic model of a data shape that drives.
 * @param[in] models  the models
 * @param[in] name    the shape
 * @param[in] paint   which of its paints (any number)
 * @return the model, or -1
 */
int shapeModel( const Models &models, const std::string &name, uint64_t paint )
{
    const auto &signatures = signatureShapes();
    for ( size_t s = 0; s < signatures.size() && s < models.m_signatureModel.size(); ++s )
    {
        const std::vector<int> &paints = models.m_signatureModel[s];
        if ( !paints.empty() && dataShapes()[static_cast<size_t>( signatures[s].m_shape )].m_name == name )
            return paints[paint % paints.size()];
    }
    return -1;
}

}   // namespace

int Traffic::timedPick( const Models &models, const Track &track, const BiomeDef &place, BiomeE id, bool wide,
                        double s ) const
{
    if ( !m_calendar.m_on || !place.m_country || place.m_piste || models.m_signatureModel.empty() ) return -1;
    Moment moment = m_calendar.at( track, s );
    moment.m_winter = moment.m_winter || m_snowNow || seasonAt( id, m_calendar.m_seasons.phaseAt( s ) ).m_winter > 0.4f;
    const std::vector<SignaturePick> picks = timedMix( drivePlace( place, id, wide ), moment );
    if ( picks.empty() ) return -1;
    // (A number of its own from the seed and the spot: the rest of the traffic stays as it is.)
    const uint64_t h = hash64( m_customSeed + static_cast<uint64_t>( std::llround( s * 4.0 ) ) );
    float          sum = 0.0f;
    for ( const SignaturePick &p : picks ) sum += p.m_share;
    float at = static_cast<float>( h % 100000 ) * 0.001f;
    if ( m_calendar.m_crowd ) at *= sum * 0.01f;
    for ( const SignaturePick &p : picks )
    {
        if ( at >= p.m_share )
        {
            at -= p.m_share;
            continue;
        }
        const std::vector<int> &paints = models.m_signatureModel[static_cast<size_t>( p.m_signature )];
        return paints.empty() ? -1 : paints[( h >> 32 ) % paints.size()];
    }
    return -1;
}

void Traffic::weddingSpawn( const Track &track, const PlayerCar &player, const Models &models )
{
    if ( !m_calendar.m_on || m_density <= 0.0f || models.m_signatureModel.empty() ) return;
    const bool forced = m_calendar.m_weddingNow && m_convoys.empty() && m_convoyCount == 0;
    if ( !forced && player.m_s + ConvoyAhead < m_nextWedding ) return;
    const double at = forced ? player.m_s + 75.0 : std::max( m_nextWedding, player.m_s + ConvoyAhead );
    const auto   later = [&] { m_nextWedding = at + 1500.0; };   // not here: a little further on
    const Moment moment = m_calendar.at( track, at );
    if ( !( WeekendDays & ( 1u << moment.m_day ) ) && !forced ) return later();
    const BiomeE       id = track.stageBiome( track.stageAt( at ) );
    const BiomeDef    &place = biomeDef( id );
    const WeddingLine *line = place.m_country && !place.m_piste ? weddingAt( drivePlace( place, id, false ).m_is ) : nullptr;
    if ( !line || place.m_park != ParkE::NONE ) return later();
    // Its slow lane, and another of its direction beside it to pass on: no motorway, no crossing, no roadworks.
    const Segment &seg = track.segment( static_cast<long>( at / SegmentLength ) );
    int            first = 0, last = -1;
    const int      own = seg.m_lanes - oncomingLanes( track, seg, first, last );
    const bool     keepLeft = countryInfo( place.m_country ).m_left;
    const int      ownFirst = own < seg.m_lanes && first == 0 ? last + 1 : 0;
    const int      lane = keepLeft ? ownFirst : ownFirst + own - 1;
    if ( own < 1 || seg.m_lanes < 2 || laneClosedAhead( track, at - 100.0, lane, 700.0 ) ) return later();
    for ( double d = -100.0; d <= 1500.0; d += 10.0 )
    {
        const Crossing xc = track.crossingAt( at + d );
        if ( track.segment( static_cast<long>( ( at + d ) / SegmentLength ) ).motorway() ||
             ( xc.m_type != CrossingE::NONE && at + d > xc.m_board - 150.0 && at + d < xc.m_land + 60.0 ) )
            return later();
    }
    // Who comes, from the seed and the spot.
    const uint64_t   h = hash64( m_customSeed * 3 + static_cast<uint64_t>( std::llround( at ) ) );
    const int        count = 3 + static_cast<int>( h % 4 );
    Rng              rng( h );
    const EverydayData &everyday = everydayData();
    const EverydayMix  *mix = models.m_everydayModel.empty() ? nullptr : everydayMix( everyday, place.m_is );
    std::vector<int>    who;
    float               speed = ConvoySpeed;
    for ( int i = 0; i < count; ++i )
    {
        const std::string &name = i == 0 ? line->m_lead : line->m_follow[static_cast<size_t>( i - 1 ) % line->m_follow.size()];
        int                model = -1;
        if ( name != "car" )
            model = shapeModel( models, name, rng.next() );
        else if ( mix )
        {
            const auto [body, paint] = pickEveryday( *mix, rng );
            model = models.m_everydayModel[static_cast<size_t>( body )][static_cast<size_t>( paint )];
        }
        if ( model < 0 || ( m_onlyReady && !models.ready( model ) ) ) continue;
        if ( name.find( "CARRIAGE" ) != std::string::npos || name.find( "BAGGI" ) != std::string::npos )
            speed = CarriagePace;
        who.push_back( model );
    }
    if ( who.size() < 3 ) return later();
    // The lane is cleared for them, far ahead where nobody sees it.
    const double length = 9.0 * static_cast<double>( who.size() );
    std::erase_if( m_cars, [&]( const TrafficCar &o )
                   { return !o.m_siren && !o.m_pack && !o.m_oncoming && o.m_lane == lane && o.m_s > at - length - 30.0 &&
                            o.m_s < at + 40.0; } );
    ++m_convoyCount;
    double s = at;
    float  before = 0.0f;
    for ( const int model : who )
    {
        const VehicleModel &vm = models.m_traffic[static_cast<size_t>( model )];
        TrafficCar          c;
        s -= static_cast<double>( 0.5f * ( before + vm.m_length ) + ( before > 0.0f ? ConvoyGap : 0.0f ) );
        before = vm.m_length;
        c.m_s = s;
        c.m_lane = lane;
        c.m_x = seg.laneX( lane );
        c.m_model = model;
        c.m_length = vm.m_length;
        c.m_width = vm.m_width;
        c.m_cruise = c.m_speed = speed;
        c.m_convoy = m_convoyCount;
        c.m_plate = static_cast<uint32_t>( hash64( static_cast<uint64_t>( s * 64.0 ) ) );
        c.m_plateAt = id;
        m_wanted.push_back( model );
        m_cars.push_back( c );
    }
    m_convoys.push_back( { m_convoyCount, static_cast<int>( who.size() ), false, 4.0f } );
    m_nextWedding = at + ConvoyApart + static_cast<double>( h % 20000 );
}

void Traffic::weddingStep( float dt, const PlayerCar &player, TrafficEvents &ev )
{
    for ( Convoy &w : m_convoys )
    {
        int    left = 0, behind = 0;
        double nearest = 1e9;
        for ( const TrafficCar &c : m_cars )
        {
            if ( c.m_convoy != w.m_id ) continue;
            ++left;
            behind += player.m_s - c.m_s > 0.5 * static_cast<double>( c.m_length + player.m_spec.m_length ) ? 1 : 0;
            w.m_touched = w.m_touched || c.m_hitTimer > 0.0f || c.m_state != WreckE::DRIVES;
            if ( std::abs( c.m_s - player.m_s ) < std::abs( nearest ) ) nearest = c.m_s - player.m_s;
        }
        // Past all of them without a touch: they wish the player well.
        if ( left == w.m_count && behind == left && !w.m_touched && !w.m_wished )
        {
            w.m_wished = true;
            ++ev.m_goodWishes;
        }
        if ( ( w.m_honk -= dt ) <= 0.0f )
        {   // Now and then a horn, for joy.
            w.m_honk = 2.5f + static_cast<float>( hash64( m_customSeed + static_cast<uint64_t>( m_clock * 10.0f ) ) % 45 ) * 0.1f;
            if ( std::abs( nearest ) < 70.0 && ev.m_horn < 0.45f )
            {
                ev.m_horn = 0.45f;
                ev.m_hornPan = 0.0f;
                ev.m_hornPitch = 1.1f;
            }
        }
    }
    std::erase_if( m_convoys, [&]( const Convoy &w )
                   { return std::none_of( m_cars.begin(), m_cars.end(),
                                          [&]( const TrafficCar &c ) { return c.m_convoy == w.m_id; } ); } );
}

}   // namespace sunstreak
