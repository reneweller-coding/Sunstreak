/**
 * @file Train.cpp
 * @brief The trains of data/trains.txt, their stretches and their races.
 * @author Rene Weller
 */
#include "Train.h"

#include "Architecture.h"
#include "Data.h"
#include "Rng.h"
#include "Spectacle.h"
#include "Waterfront.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <unordered_map>
#include <vector>

namespace sunstreak
{

namespace
{

int g_trainErrors = 0;   ///< wrong lines in the last read

/**
 * @brief The ground lines that fit a place best (the most particular rank of where.h).
 * @param[in]  place  the place
 * @param[out] out    their indices in trainLines()
 */
void findGroundLines( const BiomeDef &place, std::vector<int> &out )
{
    out.clear();
    if ( !place.m_country ) return;
    const bool town = townPlace( place ) && placeStyles( place ).m_any;
    const auto &lines = trainLines();
    int         best = 0;
    for ( size_t i = 0; i < lines.size(); ++i )
    {
        if ( !lines[i].m_ground ) continue;
        const int rank = whereRank( lines[i].m_where, place.m_is );
        if ( rank <= 0 || rank < best ) continue;
        if ( rank > best ) out.clear();
        best = rank;
        out.push_back( static_cast<int>( i ) );
    }
    if ( town )
        std::erase_if( out, [&]( int i ) { return !lines[static_cast<size_t>( i )].m_towns; } );
}

/**
 * @brief findGroundLines(), remembered: the fields ask for every strip of land beside the road.
 * @param[in]  place  the place
 * @param[out] out    their indices in trainLines()
 */
void groundLines( const BiomeDef &place, std::vector<int> &out )
{
    thread_local int                                       generation = -1;
    thread_local std::unordered_map<int, std::vector<int>> known;   // by the place's number
    if ( place.m_is.m_key < 0 ) return findGroundLines( place, out );
    if ( generation != dataGeneration() )
    {
        known.clear();
        generation = dataGeneration();
    }
    const auto [at, fresh] = known.try_emplace( place.m_is.m_key );
    if ( fresh ) findGroundLines( place, at->second );
    out = at->second;
}

}   // namespace

const std::vector<TrainLine> &trainLines()
{
    static DataCache<std::vector<TrainLine>> cache;
    return cache.get(
        []
        {
            g_trainErrors = 0;
            std::vector<TrainLine> out;
            for ( const std::string &line : dataLines( dataText( "trains.txt" ) ) )
            {
                const std::vector<std::string> f = splitLine( line, '|' );
                if ( f.size() < 4 || f.size() > 5 || f[0].empty() )
                {
                    ++g_trainErrors;
                    continue;
                }
                TrainLine t;
                t.m_name = f[0];
                if ( !parseWhere( f[1], t.m_where, "trains.txt", line ) ) ++g_trainErrors;
                t.m_speed = static_cast<float>( std::atof( f[2].c_str() ) ) / 3.6f;
                for ( const std::string &word : splitLine( f.size() == 5 ? f[4] : std::string(), ' ' ) )
                {
                    if ( word.empty() ) continue;
                    if ( word == "towns" ) t.m_towns = true;
                    else if ( word == "ground" ) t.m_ground = true;
                    else if ( word == "wires" ) t.m_wires = true;
                    else if ( word == "single" ) t.m_single = true;
                    else if ( word == "narrow" ) t.m_narrow = true;
                    else if ( word == "freight" ) t.m_freight = true;
                    else if ( word == "engine" ) t.m_engine = true;
                    else if ( word.rfind( "halt:", 0 ) == 0 && word.size() > 5 ) t.m_halt = word.substr( 5 );
                    else ++g_trainErrors;
                }
                // (A ground line may be a single railcar; a fast train has at least its two ends.)
                t.m_coaches = std::clamp( std::atoi( f[3].c_str() ), t.m_ground ? 0 : 1, 16 );
                if ( t.m_speed <= 0.0f || whereWords( f[1] ).empty() ) ++g_trainErrors;
                out.push_back( std::move( t ) );
            }
            return out;
        } );
}

bool trainRunsIn( const TrainLine &line, const BiomeDef &place )
{
    return place.m_country && whereFits( line.m_where, place.m_is );
}

int trainErrors()
{
    trainLines();
    return g_trainErrors;
}

bool stageTrain( const Track &track, int stage, TrainStretch &out )
{
    if ( stage < 0 ) return false;
    const BiomeDef &place = biomeDef( track.stageBiome( stage ) );
    if ( !place.m_country || place.m_underwater || place.m_crossing != CrossingE::NONE ||
         place.m_surface.m_lineGlow > 0.0f )
        return false;
    if ( place.m_altitude > 2800.0f ) return false;   // no fast train on the roof of the world
    if ( place.m_park != ParkE::NONE ) return false;   // nor through a national park
    if ( mayClimbHairpins( place ) || place.m_humps > 0 )
        return false;   // a viaduct beside would fold over the legs, or stay low beside a hump
    const auto &lines = trainLines();
    int         line = -1;
    for ( size_t i = 0; i < lines.size() && line < 0; ++i )
        if ( !lines[i].m_ground && trainRunsIn( lines[i], place ) )
            line = static_cast<int>( i );
    if ( line < 0 ) return false;
    // A viaduct takes a row of a town's houses away: only where the trains run high through the towns.
    const bool town = townPlace( place ) && placeStyles( place ).m_any;
    if ( !lines[static_cast<size_t>( line )].m_towns && town ) return false;
    const uint64_t h = hash64( track.seed() * 6151 + static_cast<uint64_t>( stage ) * 23 + 7 );
    if ( h % ( town ? 6 : 2 ) != 0 ) return false;   // one stage in two, in a town one in six: its houses are what it is
    out.m_line = line;
    out.m_from = track.stageStart( stage ) + 3000.0 + static_cast<double>( ( h >> 8 ) % 2000 );
    out.m_to = out.m_from + 4000.0;
    // Away from the traffic of the slow side: the side of the oncoming lanes there would be, the left where they keep right.
    out.m_side = countryInfo( place.m_country ).m_left ? 1.0f : -1.0f;
    return true;
}

bool viaductAt( const Track &track, double s, float &side )
{
    TrainStretch t;
    if ( !stageTrain( track, track.stageAt( s ), t ) || s < t.m_from - RailBefore || s >= t.m_to + RailAfter )
        return false;
    side = t.m_side;
    return true;
}

Vec3d railPoint( const Track &track, double s, float side )
{
    const TrackFrame f = track.frameAt( s );
    const Segment   &seg = track.segment( static_cast<long>( s / SegmentLength ) );
    const float      edge = seg.m_halfWidth + RumbleWidth + ShoulderWidth;
    const float      l = side * ( edge + RailOffset );
    const float      banked = clampf( l, -seg.m_halfWidth - RumbleWidth, seg.m_halfWidth + RumbleWidth );
    Vec3d            p = track.pointAt( s, l, 0.0f );
    p.m_y += static_cast<double>( ( l - banked ) * std::tan( f.m_bank ) + RailHeight );
    return p;
}

bool stageRail( const Track &track, int stage, RailStretch &out )
{
    if ( stage < 0 ) return false;
    const BiomeDef &place = biomeDef( track.stageBiome( stage ) );
    if ( !place.m_country || place.m_underwater || place.m_crossing != CrossingE::NONE ||
         place.m_surface.m_lineGlow > 0.0f || place.m_park != ParkE::NONE || mayClimbHairpins( place ) ||
         place.m_humps > 0 )
        return false;
    const uint64_t h = hash64( track.seed() * 7577 + static_cast<uint64_t>( stage ) * 31 + 11 );
    if ( h % 2 != 0 ) return false;   // one stage in two
    thread_local std::vector<int> fit;
    groundLines( place, fit );
    TrainStretch viaduct;
    if ( fit.empty() || stageTrain( track, stage, viaduct ) ) return false;
    // A sea stage is too short for it.
    const double length = track.stageLength( stage );
    if ( length < StageLength ) return false;
    // A side with neither water nor a canyon or rock wall nor a landing plane's runway.
    double     cross = 0.0;
    float      runway = 0.0f;
    const bool landing = stageRunway( track, stage, cross, runway );
    auto       dry = [&]( float side )
    {
        const float water = side < 0.0f ? place.m_terrain.m_waterLeft : place.m_terrain.m_waterRight;
        return water <= 0.3f && place.m_relief[side < 0.0f ? 0u : 1u].m_type == ReliefE::NONE &&
               !( landing && runway == side );
    };
    float side = ( h >> 3 ) & 1 ? 1.0f : -1.0f;
    if ( !dry( side ) ) side = -side;
    if ( !dry( side ) ) return false;
    // In the stage, clear of its beginning (and the last stage's fork) and of the fork ahead.
    const double lo = 1000.0, hi = std::min( 11400.0, length - 3600.0 );
    const double len = std::min( hi - lo, 5000.0 + static_cast<double>( ( h >> 8 ) % 4001 ) );
    const double from =
        track.stageStart( stage ) + lo + static_cast<double>( ( h >> 24 ) % ( static_cast<uint64_t>( hi - lo - len ) + 1 ) );
    for ( double s : { from - 300.0, from + len * 0.5, from + len + 300.0 } )
        if ( track.crossingAt( s ).m_type != CrossingE::NONE ) return false;
    out.m_stage = stage;
    out.m_from = from;
    out.m_to = from + len;
    out.m_side = side;
    out.m_off = 18.0f + static_cast<float>( ( h >> 40 ) % 5 );
    // The track is that of one of its everyday trains, another from stage to stage.
    const auto &lines = trainLines();
    if ( std::any_of( fit.begin(), fit.end(), [&]( int i ) { return !lines[static_cast<size_t>( i )].m_freight; } ) )
        std::erase_if( fit, [&]( int i ) { return lines[static_cast<size_t>( i )].m_freight; } );
    out.m_line = fit[( h >> 4 ) % fit.size()];
    return true;
}

float railHalfWidth( const RailStretch &line )
{
    const TrainLine &t = trainLines()[static_cast<size_t>( line.m_line )];
    return ( t.m_narrow ? 1.5f : 1.9f ) + ( t.m_single ? 0.0f : LineTrackGap * 0.5f );
}

float railLateral( const Track &track, const RailStretch &line, double s )
{
    const long    i = static_cast<long>( std::floor( s / SegmentLength ) );
    const float   t = static_cast<float>( s / SegmentLength - static_cast<double>( i ) );
    const float   hw = lerpf( track.segment( i ).m_halfWidth, track.segment( i + 1 ).m_halfWidth, t );
    const float   edge = hw + RumbleWidth + ShoulderWidth;
    const double  in = 1.0 - std::min( s - line.m_from, line.m_to - s ) / LineBendLength;
    const float   u = clampf( static_cast<float>( in ), 0.0f, 1.0f );
    float         c = line.m_off + LineBend * u * u * ( 3.0f - 2.0f * u );
    // Inside a tight bend it stays nearer the road, so that it does not fold over itself.
    float bend = 0.0f;
    for ( long k = -12; k <= 12; k += 4 )
        bend += lerpf( track.segment( i + k ).m_curve, track.segment( i + k + 1 ).m_curve, t );
    bend /= 7.0f;
    if ( line.m_side * bend > 0.0f ) c = std::min( c, std::max( 17.0f, 0.65f / std::abs( bend ) - edge ) );
    return line.m_side * ( edge + c );
}

bool railTakes( const Track &track, const RailStretch &line, double s, float lateral, float reach )
{
    if ( lateral * line.m_side <= 0.0f || s < line.m_from - LineMound - 15.0 || s > line.m_to + LineMound + 15.0 )
        return false;
    const bool  mound = s < line.m_from + 10.0 || s > line.m_to - 10.0;
    float       half = mound ? 19.0f : railHalfWidth( line ) + 4.0f;
    const float off = lateral - railLateral( track, line, s );
    // Beyond the line at its halt, the station's ground.
    if ( off * line.m_side > 0.0f && std::abs( s - ( line.m_from + line.m_to ) * 0.5 ) < 45.0 &&
         !trainLines()[static_cast<size_t>( line.m_line )].m_halt.empty() )
        half = railHalfWidth( line ) + 18.0f;
    return std::abs( off ) < half + reach;
}

float railLevel( const RailStretch &line, double s )
{
    const double out = std::max( line.m_from - s, s - line.m_to ) - LineMound;
    return 1.0f - smoothstepf( 0.0f, 120.0f, static_cast<float>( out ) );
}

Vec3d linePoint( const Track &track, const RailStretch &line, double s, float shift )
{
    const TrackFrame f = track.frameAt( s );
    const Segment   &seg = track.segment( static_cast<long>( s / SegmentLength ) );
    const float      l = railLateral( track, line, s ) + shift;
    const float      banked = clampf( l, -seg.m_halfWidth - RumbleWidth, seg.m_halfWidth + RumbleWidth );
    Vec3d            p = track.pointAt( s, l, 0.0f );
    p.m_y += static_cast<double>( ( l - banked ) * std::tan( f.m_bank ) + LineRailTop );
    return p;
}

int railTrain( const Track &track, const RailStretch &line, int nth )
{
    std::vector<int> fit;
    groundLines( biomeDef( track.stageBiome( line.m_stage ) ), fit );
    const auto      &lines = trainLines();
    const TrainLine &own = lines[static_cast<size_t>( line.m_line )];
    std::erase_if( fit,
                   [&]( int i )
                   {
                       const TrainLine &t = lines[static_cast<size_t>( i )];
                       return t.m_narrow != own.m_narrow || ( t.m_wires && !own.m_wires );
                   } );
    if ( fit.empty() ) return line.m_line;
    const uint64_t h = hash64( track.seed() * 331 + static_cast<uint64_t>( line.m_stage ) * 977 +
                               static_cast<uint64_t>( nth ) * 13 );
    std::vector<int> goods, others;
    for ( int i : fit ) ( lines[static_cast<size_t>( i )].m_freight ? goods : others ).push_back( i );
    const std::vector<int> &pool = others.empty() || ( !goods.empty() && h % 4 == 0 ) ? goods : others;
    return pool[( h >> 8 ) % pool.size()];
}

void RailTraffic::reset()
{
    *this = RailTraffic{};
}

bool RailTraffic::update( float dt, const Track &track, double s, float speed )
{
    if ( !m_on )
    {
        RailStretch line;
        // The first one comes when the car is nearly beside the line: sent out earlier it would be back in its tunnel
        // before anybody saw it.
        if ( !stageRail( track, track.stageAt( s ), line ) || s < line.m_from - RailMeet || s > line.m_to ) return false;
        m_line = line;
        m_wait -= dt;
        if ( m_wait > 0.0f ) return false;
        m_train = railTrain( track, m_line, m_count );
        const TrainLine &t = trainLines()[static_cast<size_t>( m_train )];
        const double     length = static_cast<double>( CoachLength ) * ( t.m_coaches + 1 );
        m_way = m_count % 2 == 0 ? -1 : 1;
        if ( m_way < 0 && std::min( s + 1000.0, m_line.m_to + 5.0 ) < s + 150.0 ) m_way = 1;
        if ( m_way < 0 )
            m_nose = std::min( s + 1000.0, m_line.m_to + 5.0 );   // out of its tunnel, or far ahead
        else if ( t.m_speed > speed + 4.0f )
            m_nose = std::max( s - 40.0, m_line.m_from - 5.0 );   // it comes up from behind
        else
            m_nose = std::min( s + 700.0, m_line.m_to - 20.0 );   // the car comes up behind it
        if ( m_way > 0 && m_nose - length > m_line.m_to ) return false;
        // Two tracks: each way on the side of the line the country drives on.
        const BiomeDef &place = biomeDef( track.stageBiome( m_line.m_stage ) );
        const float     right = countryInfo( place.m_country ).m_left ? -1.0f : 1.0f;
        m_shift = trainLines()[static_cast<size_t>( m_line.m_line )].m_single
                      ? 0.0f
                      : right * static_cast<float>( m_way ) * LineTrackGap * 0.5f;
        m_on = true;
        m_near = false;
        ++m_count;
        m_wait = 50.0f + static_cast<float>( hash64( track.seed() + static_cast<uint64_t>( m_count ) ) % 20 );
    }
    const TrainLine &t = trainLines()[static_cast<size_t>( m_train )];
    const double     length = static_cast<double>( CoachLength ) * ( t.m_coaches + 1 );
    m_wait -= dt;
    m_nose += static_cast<double>( static_cast<float>( m_way ) * t.m_speed * dt );
    const double tail = m_nose - static_cast<double>( m_way ) * length;
    if ( ( m_way > 0 ? tail > m_line.m_to + 20.0 : tail < m_line.m_from - 20.0 ) ||
         std::abs( ( m_nose + tail ) * 0.5 - s ) > 1800.0 )
        m_on = false;
    const bool near = m_on && s > std::min( m_nose, tail ) - 20.0 && s < std::max( m_nose, tail ) + 20.0;
    const bool heard = near && !m_near;
    if ( heard ) m_near = true;
    return heard;
}

void RailTraffic::cars( std::vector<RailCar> &out ) const
{
    out.clear();
    if ( !m_on || m_train < 0 || static_cast<size_t>( m_train ) >= trainLines().size() ) return;
    const TrainLine &t = trainLines()[static_cast<size_t>( m_train )];
    for ( int k = 0; k <= t.m_coaches; ++k )
    {
        RailCar car;
        car.m_s = m_nose - static_cast<double>( m_way ) * ( static_cast<double>( k ) + 0.5 ) * CoachLength;
        // (What is further into a tunnel mouth than half its length is inside the hill.)
        if ( car.m_s < m_line.m_from - 0.5 * CoachLength || car.m_s > m_line.m_to + 0.5 * CoachLength ) continue;
        const bool last = k > 0 && k == t.m_coaches && !t.m_engine;
        car.m_part = k == 0 || last ? 0 : 1;
        car.m_turned = last != ( m_way < 0 );
        out.push_back( car );
    }
}

void TrainRace::reset()
{
    *this = TrainRace{};
}

void TrainRace::update( float dt, const Track &track, const PlayerCar &player, bool enabled, TrainEvents &ev )
{
    ev = TrainEvents{};
    if ( !m_running && !m_after )
    {
        if ( !enabled ) return;
        // When the car comes to the viaduct, the train runs just ahead of it, as fast as the car is.
        const int stage = track.stageAt( player.m_s );
        if ( stage <= m_lastStage || !stageTrain( track, stage, m_stretch ) ) return;
        if ( player.m_s < m_stretch.m_from - 250.0 || player.m_s > m_stretch.m_from ) return;
        m_lastStage = stage;
        m_running = true;
        m_nose = player.m_s + 60.0;
        m_speed = std::max( player.m_speed, 20.0f );
        m_top = std::min( trainLines()[static_cast<size_t>( m_stretch.m_line )].m_speed,
                          player.m_spec.m_topSpeed * TrainPace );
        ev.m_start = true;
    }
    m_speed = approach( m_speed, m_top, 0.35f, dt );
    m_nose += static_cast<double>( m_speed ) * dt;
    if ( m_running )
    {
        // Whoever is first at the end of the stretch.
        const bool carFirst = player.m_s >= m_stretch.m_to && player.m_s > m_nose,
                   trainFirst = m_nose >= m_stretch.m_to && m_nose >= player.m_s;
        if ( carFirst || trainFirst )
        {
            m_running = false;
            m_after = true;
            ( carFirst ? ev.m_won : ev.m_lost ) = true;
        }
        if ( !enabled && !carFirst && !trainFirst )
        {
            m_running = false;
            m_after = true;
        }
    }
    else if ( m_after )
    {
        const double tail = m_nose - static_cast<double>( CoachLength ) *
                                         ( trainLines()[static_cast<size_t>( m_stretch.m_line )].m_coaches + 1 );
        if ( tail > m_stretch.m_to + RailAfter - 50.0 || std::abs( m_nose - player.m_s ) > 1500.0 ) m_after = false;
    }
}

}   // namespace sunstreak
