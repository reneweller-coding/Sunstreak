/**
 * @file Track.cpp
 * @brief The track generator.
 * @author Rene Weller
 */
#include "Track.h"

#include "Spectacle.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace sunstreak
{

namespace
{

constexpr uint64_t MotorwayInside = 55;     ///< per cent of the stages inside a country (or state) that end at a motorway
constexpr uint64_t MotorwayAtBorder = 35;   ///< and of the forks at a state's border that offer one instead of a state

constexpr float MaxHeading = 1.35f;   ///< the road never turns further than this from north (rad)

/**
 * @brief About what a pass's hairpins climb at 9 %: its legs and bends, at most as many as a stage has room for.
 * @param[in] pass  the place
 * @return metres
 */
double passRise( const BiomeDef &pass )
{
    return 0.09 * std::min( 7400.0, static_cast<double>( std::max( 4, static_cast<int>( pass.m_hairpins ) ) ) * 282.0 );
}

/**
 * @brief How high a place's road lies: its data/altitudes.txt height, a pass's at its foot below the summit by what its
 *        hairpins climb, the sea's at 0.
 * @param[in] place  the place
 * @return metres above the sea
 */
double heightOf( BiomeE place )
{
    const BiomeDef &d = biomeDef( place );
    if ( d.m_underwater || d.m_crossing != CrossingE::NONE ) return 0.0;
    if ( d.m_summitHeight > 0 ) return static_cast<double>( d.m_summitHeight ) - passRise( d );
    return d.m_altitude;
}

}   // namespace

Track::Track( uint64_t seed, const TrackParams &params, int startBiome )
    : m_seed( seed ), m_params( params ), m_rng( seed ^ 0x5EED5EEDull )
{
    for ( int i = 0; i < 3; ++i ) m_hillPhase[i] = hashFloat( seed, 101 + i ) * Tau;
    if ( m_params.m_chainSeas && !m_params.m_stages.empty() )
    {
        // A planned journey: a chain of places with the seas between them, no tour behind it.
        double at = 0.0;
        for ( uint16_t b : m_params.m_stages )
        {
            const BiomeDef &d = biomeDef( static_cast<BiomeE>( b ) );
            m_chainStart.push_back( at );
            at += d.m_underwater || d.m_crossing != CrossingE::NONE ? SeaStageLength : StageLength;
        }
        m_chainStart.push_back( at );
    }
    else if ( m_params.m_biome == SceneryWorld )
    {
        // The world tour starts somewhere on the route, or at the requested place; one off the map goes first.
        const bool wanted = startBiome >= 0 && startBiome < biomeCount();
        const int  at = wanted ? routeIndex( static_cast<BiomeE>( startBiome ) ) : -1;
        m_routeStart = at >= 0 ? at : static_cast<int>( hash64( seed * 131 + 17 ) % worldRoute().size() );
        if ( wanted && at < 0 )
        {
            m_stageBiomes.push_back( static_cast<uint16_t>( startBiome ) );
            // From a motorway beside the route it goes on at the place nearest to it.
            const auto &ways = motorways();
            const auto  way = std::find( ways.begin(), ways.end(), static_cast<BiomeE>( startBiome ) );
            if ( way != ways.end() )
                m_routeStart = routeFork( MotorwayPos + static_cast<int>( way - ways.begin() ) ).m_main;
        }
        m_tour = std::make_shared<Tour>();
        m_tour->m_pos.push_back( m_routeStart );
        m_tour->m_sea.push_back( -1 );
        m_tour->m_start.push_back( static_cast<double>( m_stageBiomes.size() ) * StageLength );
    }
    else if ( m_chainStart.empty() )
    {
        // The first bag of stages decides the start; a requested biome is swapped to the front.
        stageBiome( 0 );
    }
    if ( m_chainStart.empty() && m_params.m_biome != SceneryWorld && startBiome >= 0 && startBiome < biomeCount() )
    {
        const auto want = static_cast<uint16_t>( startBiome );
        // (With one fixed place for the whole road there is no bag to look in.)
        const auto end = m_stageBiomes.begin() + std::min( static_cast<long>( biomeCount() ),
                                                           static_cast<long>( m_stageBiomes.size() ) );
        auto       it = std::find( m_stageBiomes.begin(), end, want );
        if ( it != end ) std::iter_swap( m_stageBiomes.begin(), it );
    }
    m_genPos.m_y = heightGoal( 0.0 );   // the start already as high as its place
    generateTo( 1000.0 );
}

BiomeE Track::stageBiome( int stage ) const
{
    const int Count = biomeCount();
    if ( !m_params.m_stages.empty() )
        return static_cast<BiomeE>( m_params.m_stages[static_cast<size_t>(
            std::clamp( stage, 0, static_cast<int>( m_params.m_stages.size() ) - 1 ) )] );
    if ( m_params.m_biome >= 0 && m_params.m_biome < Count ) return static_cast<BiomeE>( m_params.m_biome );
    if ( m_params.m_biome == SceneryWorld )
    {
        const int detour = static_cast<int>( m_stageBiomes.size() );
        if ( stage < detour ) return static_cast<BiomeE>( m_stageBiomes[static_cast<size_t>( std::max( 0, stage ) )] );
        const int pos = tourPos( stage - detour );
        int       sea = -1;
        {
            std::lock_guard<std::mutex> lock( m_tour->m_mutex );
            const size_t                k = static_cast<size_t>( std::max( 0, stage - detour ) );
            if ( k < m_tour->m_sea.size() ) sea = m_tour->m_sea[k];
        }
        if ( sea >= 0 ) return static_cast<BiomeE>( sea );
        return routePlace( pos );
    }
    while ( static_cast<int>( m_stageBiomes.size() ) <= stage )
    {
        // One shuffled bag of all biomes after another, never the same biome twice in a row.
        const int             bag = static_cast<int>( m_stageBiomes.size() ) / Count;
        Rng                   r( hash64( m_seed * 31 + static_cast<uint64_t>( bag ) * 977 + 7 ) );
        std::vector<uint16_t> order( Count );
        for ( int i = 0; i < Count; ++i ) order[i] = static_cast<uint16_t>( i );
        for ( int i = Count - 1; i > 0; --i ) std::swap( order[i], order[r.rangeInt( 0, i )] );
        if ( !m_stageBiomes.empty() && order[0] == m_stageBiomes.back() ) std::swap( order[0], order[1] );
        m_stageBiomes.insert( m_stageBiomes.end(), order.begin(), order.end() );
    }
    return static_cast<BiomeE>( m_stageBiomes[stage] );
}

int Track::tourPos( int stage ) const
{
    if ( !m_tour ) return m_routeStart + stage;
    std::lock_guard<std::mutex> lock( m_tour->m_mutex );
    growTour( static_cast<size_t>( std::max( 0, stage ) ) );
    return m_tour->m_pos[static_cast<size_t>( std::max( 0, stage ) )];
}

void Track::growTour( size_t steps ) const
{
    std::vector<int>       &pos = m_tour->m_pos;
    std::vector<int>       &sea = m_tour->m_sea;
    std::vector<double>    &start = m_tour->m_start;
    std::vector<int8_t>    &choice = m_tour->m_choice;
    std::vector<RouteFork> &forks = m_tour->m_fork;
    while ( pos.size() <= steps )
    {
        // The next stage: along the route (or at random), or where the other carriageway of the last fork led; across
        // the sea a stage on the sea floor (or a ferry) comes first, a third as long.
        const size_t last = pos.size() - 1;
        start.push_back( start[last] + stepLength( last ) );
        if ( sea[last] >= 0 )
        {
            pos.push_back( pos[last] );
            sea.push_back( -1 );
            continue;
        }
        while ( forks.size() <= last ) forks.push_back( stepFork( forks.size() ) );
        const RouteFork f = forks[last];
        const int8_t    c = last < choice.size() ? choice[last] : 0;
        const bool      other = f.m_other >= 0 && c != 0 && ( c < 0 ) == f.m_otherLeft;
        const int       next = other ? f.m_other : f.m_main;
        const int       crossing = seaCrossing( routePlace( pos[last] ), routePlace( next ) );
        pos.push_back( next );
        sea.push_back( crossing );
    }
}

int Track::stageAt( double s ) const
{
    if ( !m_chainStart.empty() )
    {
        const double end = m_chainStart.back();
        if ( s >= end ) return static_cast<int>( m_chainStart.size() - 1 ) + static_cast<int>( ( s - end ) / StageLength );
        const auto at = std::upper_bound( m_chainStart.begin(), m_chainStart.end(), s );
        return std::max( 0, static_cast<int>( at - m_chainStart.begin() ) - 1 );
    }
    const double begin = m_tour ? static_cast<double>( m_stageBiomes.size() ) * StageLength : 0.0;
    if ( !m_tour || s < begin ) return static_cast<int>( s / StageLength );
    std::lock_guard<std::mutex> lock( m_tour->m_mutex );
    const std::vector<double>  &start = m_tour->m_start;
    while ( start.back() + stepLength( start.size() - 1 ) <= s ) growTour( start.size() );
    const auto at = std::upper_bound( start.begin(), start.end(), s );
    return static_cast<int>( m_stageBiomes.size() ) + static_cast<int>( at - start.begin() ) - 1;
}

double Track::stageStart( int stage ) const
{
    if ( !m_chainStart.empty() && stage > 0 )
    {
        const int last = static_cast<int>( m_chainStart.size() ) - 1;
        return stage <= last ? m_chainStart[static_cast<size_t>( stage )]
                             : m_chainStart.back() + static_cast<double>( stage - last ) * StageLength;
    }
    const int detour = m_tour ? static_cast<int>( m_stageBiomes.size() ) : 0;
    if ( !m_tour || stage <= detour ) return static_cast<double>( stage ) * StageLength;
    std::lock_guard<std::mutex> lock( m_tour->m_mutex );
    growTour( static_cast<size_t>( stage - detour ) );
    return m_tour->m_start[static_cast<size_t>( stage - detour )];
}

double Track::stageLength( int stage ) const
{
    return stageStart( stage + 1 ) - stageStart( stage );
}

long Track::stageSegment( int stage ) const
{
    return std::lround( stageStart( stage ) / SegmentLength );
}

long Track::stageSegments( int stage ) const
{
    return stageSegment( stage + 1 ) - stageSegment( stage );
}

float Track::stageHeading( int stage )
{
    for ( const auto &[known, heading] : m_headings )
        if ( known == stage ) return heading;
    const long first = stageSegment( stage );
    const long end = first + std::min( stageSegments( stage ) * 2 / 3, 2000L );
    // A stage already far behind is not generated again: what is still held has to do.
    generateTo( static_cast<double>( end ) * SegmentLength );
    float x = 0.0f, z = 0.0f;
    for ( long i = first; i < end; i += 10 )
    {
        if ( i < m_first ) continue;
        const Vector3 f = headingForward( segment( i ).m_heading );
        x += f.x;
        z += f.z;
    }
    const float heading = x == 0.0f && z == 0.0f ? segment( m_first ).m_heading : std::atan2( -x, z );
    m_headings.emplace_back( stage, heading );
    return heading;
}

double Track::placeAltitude( int stage ) const
{
    return heightOf( stageBiome( stage ) );
}

double Track::stepLength( size_t k ) const
{
    if ( m_tour->m_sea[k] >= 0 ) return SeaStageLength;
    const BiomeE here = routePlace( m_tour->m_pos[k] );
    if ( k == 0 || biomeDef( here ).m_summitHeight <= 0 ) return StageLength;
    // A pass: up (or down) from the last place, or from the sea, to its foot, before the hairpins.
    const double from =
        m_tour->m_sea[k - 1] >= 0 ? 0.0 : heightOf( routePlace( m_tour->m_pos[k - 1] ) );
    const double approach = std::min( PassApproachMax, std::abs( heightOf( here ) - from ) / PassApproach );
    return StageLength + std::round( approach / 100.0 ) * 100.0;
}

double Track::heightGoal( double s ) const
{
    const int    stage = stageAt( std::max( 0.0, s ) );
    const double here = placeAltitude( stage );
    if ( m_tour && fork( stage ).m_exists ) return here;   // which place comes next is chosen only at the fork
    const double next = placeAltitude( stage + 1 ), end = stageStart( stage + 1 );
    const double reach = std::clamp( std::abs( next - here ) / 0.06, 1500.0, 12000.0 );
    return here +
           ( next - here ) * static_cast<double>( smoothstepf( static_cast<float>( end - reach ),
                                                               static_cast<float>( end ), static_cast<float>( s ) ) );
}

RouteFork Track::stepFork( size_t k ) const
{
    const std::vector<int> &pos = m_tour->m_pos;
    if ( m_tour->m_sea[k] >= 0 ) return RouteFork{};
    if ( !m_params.m_randomTour )
    {
        // A motorway runs beside the place whose turn it was, and comes out where that one's road does.
        const bool on = pos[k] >= MotorwayPos;
        RouteFork  f = routeFork( on && k > 0 ? pos[k - 1] + 1 : pos[k] );
        offerMotorway( k, f );
        // Onto the ice and off it there is one way only: nobody passes Antarctica by for keeping to their side of the road.
        const auto ice = []( int at ) { return biomeDef( routePlace( at ) ).m_piste; };
        const bool here = ice( pos[k] );
        if ( ice( f.m_main ) != here || ( f.m_other >= 0 && f.m_other < MotorwayPos && ice( f.m_other ) != here ) )
            f.m_other = -1;
        return f;
    }
    // The random tour goes to no country twice: not to those of earlier runs, not to those of this one so far.
    std::vector<std::string> done = m_params.m_randomDone;
    for ( size_t i = 0; i <= k; ++i )
    {
        const char *c = biomeDef( routePlace( pos[i] ) ).m_country;
        if ( c && m_tour->m_sea[i] < 0 ) done.emplace_back( c );
    }
    const RouteFork f = randomFork( m_seed, static_cast<int>( k ), pos[k], done );
    return f.m_main >= 0 ? f : routeFork( pos[k] );   // every country been to: on along the route
}

void Track::offerMotorway( size_t k, RouteFork &fork ) const
{
    const std::vector<int> &pos = m_tour->m_pos;
    const BiomeE            here = routePlace( pos[k] ), next = routePlace( fork.m_main );
    if ( biomeDef( here ).m_road == RoadE::MOTORWAY || static_cast<int>( next ) == m_params.m_goal ) return;
    // At a country's border the choice stays between countries; at a state's it is a motorway now and then.
    const auto country = []( BiomeE b ) { return biomeDef( b ).m_country; };
    const auto same = [&]( BiomeE a, BiomeE b )
    { return country( a ) && country( b ) && std::strcmp( country( a ), country( b ) ) == 0; };
    if ( !same( here, next ) || ( fork.m_other >= 0 && !same( here, routePlace( fork.m_other ) ) ) ) return;
    const uint64_t h = hash64( m_seed * 131 + static_cast<uint64_t>( k ) * 2654435761u + 0x3A11u );
    if ( h % 100 >= ( fork.m_other >= 0 ? MotorwayAtBorder : MotorwayInside ) ) return;
    for ( int way : motorwaysAt( fork.m_main ) )
    {
        if ( std::find( pos.begin(), pos.begin() + static_cast<long>( k ) + 1, way ) != pos.begin() + static_cast<long>( k ) + 1 )
            continue;   // none twice on a tour
        fork.m_other = way;
        fork.m_otherLeft = ( h >> 32 ) & 1u;
        return;
    }
}

Fork Track::fork( int stage ) const
{
    Fork      f;
    const int detour = static_cast<int>( m_stageBiomes.size() );
    if ( !m_tour || stage < detour ) return f;
    tourPos( stage - detour );
    const size_t k = static_cast<size_t>( stage - detour );
    RouteFork    r;
    {
        std::lock_guard<std::mutex> lock( m_tour->m_mutex );
        if ( m_tour->m_sea[k] >= 0 ) return f;   // no forks on the sea floor
        while ( m_tour->m_fork.size() <= k ) m_tour->m_fork.push_back( stepFork( m_tour->m_fork.size() ) );
        r = m_tour->m_fork[k];
    }
    if ( r.m_other < 0 ) return f;
    const BiomeE main = routePlace( r.m_main ), other = routePlace( r.m_other );
    f.m_exists = true;
    f.m_at = stageStart( stage + 1 ) - ( StageLength - ForkAt );   // as far before the border in a long stage
    f.m_left = r.m_otherLeft ? other : main;
    f.m_right = r.m_otherLeft ? main : other;
    const int otherPos = r.m_other < MotorwayPos ? r.m_other : r.m_main;   // a motorway only passes the next place by
    f.m_leftPos = r.m_otherLeft ? otherPos : r.m_main;
    f.m_rightPos = r.m_otherLeft ? r.m_main : otherPos;
    std::lock_guard<std::mutex> lock( m_tour->m_mutex );
    f.m_chosen = k < m_tour->m_choice.size() ? m_tour->m_choice[k] : 0;
    return f;
}

Divided Track::divided( int stage ) const
{
    Divided out;
    if ( stage < 0 || m_params.m_startLine != StartLine ) return out;   // a race has the whole road to itself
    const BiomeDef &here = biomeDef( stageBiome( stage ) );
    if ( here.m_road == RoadE::PLAIN || here.m_carriage < 2 || here.m_underwater ) return out;
    auto keepsLeft = []( const BiomeDef &d ) { return countryInfo( d.m_country ).m_left; };
    // The same road goes on over a border (a drive that stays in one place); else it narrows before and after.
    auto same = [&]( const BiomeDef &d )
    { return d.m_road == here.m_road && d.m_carriage == here.m_carriage && keepsLeft( d ) == keepsLeft( here ); };
    auto sea = []( const BiomeDef &d ) { return d.m_underwater || d.m_crossing != CrossingE::NONE; };
    out.m_carriage = here.m_carriage;
    out.m_side = keepsLeft( here ) ? -1 : 1;
    out.m_median = here.m_median;
    out.m_road = here.m_road;
    out.m_half = here.m_road == RoadE::MOTORWAY ? BarrierHalf : IslandHalf;
    const double begin = stageStart( stage ), end = stageStart( stage + 1 );
    out.m_from = begin - DividedRamp;
    if ( stage > 0 )
    {
        const BiomeDef &before = biomeDef( stageBiome( stage - 1 ) );
        if ( fork( stage - 1 ).m_exists || !same( before ) ) out.m_from = begin + ( sea( before ) ? 1400.0 : 300.0 );
    }
    out.m_to = end + DividedRamp;
    if ( const Fork f = fork( stage ); f.m_exists )
        out.m_to = f.m_at - ForkWiden - 300.0;
    else if ( const BiomeDef &after = biomeDef( stageBiome( stage + 1 ) ); !same( after ) )
        out.m_to = end - ( sea( after ) ? 1400.0 : 300.0 );
    return out;
}

void Track::choose( int stage, int side )
{
    const int detour = static_cast<int>( m_stageBiomes.size() );
    if ( !m_tour || stage < detour || !fork( stage ).m_exists ) return;
    std::lock_guard<std::mutex> lock( m_tour->m_mutex );
    const size_t                k = static_cast<size_t>( stage - detour );
    if ( m_tour->m_choice.size() <= k ) m_tour->m_choice.resize( k + 1, 0 );
    if ( m_tour->m_choice[k] != 0 ) return;
    m_tour->m_choice[k] = static_cast<int8_t>( side < 0 ? -1 : 1 );
    std::erase_if( m_headings, [stage]( const auto &h ) { return h.first > stage; } );
    // The stages after this one were only guesses.
    if ( m_tour->m_pos.size() > k + 1 )
    {
        m_tour->m_pos.resize( k + 1 );
        m_tour->m_sea.resize( k + 1 );
        m_tour->m_start.resize( k + 1 );
    }
    if ( m_tour->m_fork.size() > k + 1 ) m_tour->m_fork.resize( k + 1 );
}

std::vector<int8_t> Track::tourChoices() const
{
    if ( !m_tour ) return {};
    std::lock_guard<std::mutex> lock( m_tour->m_mutex );
    return m_tour->m_choice;
}

void Track::setTourChoices( const std::vector<int8_t> &choices )
{
    if ( !m_tour ) return;
    std::lock_guard<std::mutex> lock( m_tour->m_mutex );
    m_tour->m_choice = choices;
    m_headings.clear();
    m_tour->m_pos.resize( 1 );
    m_tour->m_sea.resize( 1 );
    m_tour->m_start.resize( 1 );
    m_tour->m_fork.clear();
}

float Track::seaDip( double s, float *trench ) const
{
    if ( trench ) *trench = 0.0f;
    if ( !hasSeas() || s < 0.0 ) return 0.0f;
    auto sea = [this]( int stage )
    {
        if ( stage < 0 ) return false;
        const BiomeDef &d = biomeDef( stageBiome( stage ) );
        return d.m_underwater && d.m_crossing == CrossingE::NONE;
    };
    const int stage = stageAt( s );
    if ( sea( stage ) ) return SeaDipDepth;
    // Down the ramp to the next stage's portal, up the ramp from the last one's. The next stage is asked only on the
    // ramp: it is known for sure once the fork before it is behind.
    const double b0 = stageStart( stage ), b1 = stageStart( stage + 1 );
    float        dip = 0.0f;
    if ( s > b1 - SeaRamp && sea( stage + 1 ) )
        dip = SeaDipDepth * smoothstepf( static_cast<float>( -SeaRamp ), 0.0f, static_cast<float>( s - b1 ) );
    if ( s < b0 + SeaRamp && sea( stage - 1 ) )
        dip = std::max( dip, SeaDipDepth * ( 1.0f - smoothstepf( 0.0f, static_cast<float>( SeaRamp ),
                                                                 static_cast<float>( s - b0 ) ) ) );
    if ( trench ) *trench = dip;
    return dip;
}

Crossing Track::crossingAt( double s ) const
{
    Crossing c;
    if ( !hasSeas() || s < 0.0 ) return c;
    // The neighbours are asked only near them: the next stage is known for sure once the fork before it is behind.
    const int stage = stageAt( s );
    for ( int k : { stage, stage + 1, stage - 1 } )
    {
        const double b0 = stageStart( k ), b1 = stageStart( k + 1 );
        if ( k < 1 || s < b0 - CrossingReach || s > b1 + CrossingReach ) continue;
        const BiomeE    sea = stageBiome( k );
        const BiomeDef &d = biomeDef( sea );
        if ( d.m_crossing == CrossingE::NONE ) continue;
        c.m_type = d.m_crossing;
        c.m_sea = sea;
        c.m_board = b0 - CrossingQuay;
        c.m_land = b1 + CrossingQuay;
        c.m_length = c.m_type == CrossingE::FERRY ? 170.0 : c.m_type == CrossingE::PLANE ? 60.0 : 245.0;
        return c;
    }
    return c;
}

bool Track::nearSeaPortal( double s, double margin ) const
{
    if ( !hasSeas() ) return false;
    // The nearer boundary: the start of this stage or of the next.
    const int    stage = stageAt( s );
    const double b0 = stageStart( stage ), b1 = stageStart( stage + 1 );
    const int    k = s - b0 < b1 - s ? stage : stage + 1;
    const double boundary = k == stage ? b0 : b1;
    if ( k < 1 || std::abs( s - boundary ) > SeaRamp + margin ) return false;
    return biomeDef( stageBiome( k - 1 ) ).m_underwater != biomeDef( stageBiome( k ) ).m_underwater;
}

bool Track::noPassing( long index ) const
{
    if ( segment( index ).m_lanes >= 3 ) return true;   // a wide road: a solid line between its directions
    for ( long k = -24; k <= 24; ++k )
        if ( std::abs( segment( index + k ).m_curve ) > 0.02f ) return true;   // a bend tighter than 50 m
    // A crest: the road climbing and then falling within 40 m either side of it.
    for ( long m = index - 20; m <= index + 20; ++m )
    {
        const float before = segment( m - 8 ).m_grade, after = segment( m + 8 ).m_grade;
        if ( before > 0.0f && after < 0.02f && before - after > 0.06f ) return true;
    }
    return false;
}

bool Track::inForkZone( double s, double margin ) const
{
    if ( !m_tour ) return false;
    const int  stage = stageAt( std::max( 0.0, s ) );
    const Fork f = fork( stage );
    if ( !f.m_exists ) return false;
    // Round the gore, and where the other carriageway peels away; in between the road is free to bend and climb.
    const double u = s - f.m_at;
    return ( u > -ForkWiden - margin && u < 250.0 + margin ) ||
           ( u > ForkMedian - 150.0 - margin && u < ForkMedian + ForkPeel + 150.0 + margin );
}

float Track::difficulty( double s )
{
    return std::min( 1.0f, static_cast<float>( s / 35000.0 ) );
}

BiomeMix Track::biomeMix( double s ) const
{
    BiomeMix m;
    // Across the nearer boundary, the start of this stage or of the next.
    const int    stage = stageAt( std::max( 0.0, s ) );
    const double b0 = stageStart( stage ), b1 = stageStart( stage + 1 );
    const int    k = s - b0 < b1 - s ? stage : stage + 1;
    const double boundary = k == stage ? b0 : b1;
    if ( k >= 1 && std::abs( s - boundary ) < BlendLength * 0.5 )
    {
        m.m_from = stageBiome( k - 1 );
        m.m_to = stageBiome( k );
        m.m_t = smoothstepf( static_cast<float>( -BlendLength * 0.5 ), static_cast<float>( BlendLength * 0.5 ),
                             static_cast<float>( s - boundary ) );
    }
    else
    {
        m.m_from = m.m_to = stageBiome( stage );
        m.m_t = 0.0f;
    }
    return m;
}

void Track::styleAt( double s, float &curvy, float &sharp, float &hilly ) const
{
    const BiomeMix  m = biomeMix( s );
    const BiomeDef &a = biomeDef( m.m_from );
    const BiomeDef &b = biomeDef( m.m_to );
    const float     d = difficulty( s );
    curvy = clampf( lerpf( a.m_curviness, b.m_curviness, m.m_t ) * ( 0.75f + 0.45f * d ), 0.0f, 1.0f );
    sharp = clampf( lerpf( a.m_sharpness, b.m_sharpness, m.m_t ) * ( 0.7f + 0.5f * d ), 0.0f, 1.0f );
    hilly = clampf( lerpf( a.m_hilliness, b.m_hilliness, m.m_t ) * ( 0.8f + 0.3f * d ), 0.0f, 1.0f );
    if ( m_params.m_curvy >= 0 ) curvy = static_cast<float>( m_params.m_curvy ) / 9.0f;
    if ( m_params.m_sharp >= 0 ) sharp = static_cast<float>( m_params.m_sharp ) / 9.0f;
    if ( m_params.m_hilly >= 0 ) hilly = static_cast<float>( m_params.m_hilly ) / 9.0f;
}

float Track::hillGrade( double s, float hilliness ) const
{
    const double w = static_cast<double>( Tau );
    const double g = 0.060 * std::sin( w * s / 1100.0 + m_hillPhase[0] ) +
                     0.035 * std::sin( w * s / 420.0 + m_hillPhase[1] ) +
                     0.018 * std::sin( w * s / 170.0 + m_hillPhase[2] );
    return static_cast<float>( g ) * hilliness;
}

void Track::planFeature()
{
    const size_t from = m_pendingFlags.size();
    planShape();
    planShortTunnels( from );
    decorate( from );
}

void Track::planShortTunnels( size_t from )
{
    const long      first = endIndex() + static_cast<long>( from );
    const long      end = endIndex() + static_cast<long>( m_pendingFlags.size() );
    const double    s0 = static_cast<double>( first ) * SegmentLength;
    const BiomeMix  mix = biomeMix( s0 + 100.0 );
    const BiomeDef &here = biomeDef( mix.m_t < 0.5f ? mix.m_from : mix.m_to );
    if ( here.m_shortTunnels == 0 ) return;
    const int stage = stageAt( s0 );
    if ( stage != m_shortStage )
    {
        m_shortStage = stage;
        m_shortCount = 0;
        m_shortNext = std::max( stageStart( stage ), static_cast<double>( m_params.m_startLine ) ) + 700.0;
    }
    while ( m_shortCount < here.m_shortTunnels )
    {
        const long     at = std::max( first, static_cast<long>( std::ceil( m_shortNext / SegmentLength ) ) );
        const uint64_t h = hash64( m_seed ^ 0x570Cull ^ ( static_cast<uint64_t>( at ) * 2654435761ull ) );
        const long     length = 5 + static_cast<long>( h % 10 );   // 25..70 m
        if ( at + length + 2 >= end ) return;                      // (it will begin in a later feature)
        const double s = static_cast<double>( at ) * SegmentLength, t = s + static_cast<double>( length ) * SegmentLength;
        bool         fits = s <= stageStart( stage + 1 ) - 400.0 && !inForkZone( s, 150.0 ) && !inForkZone( t, 150.0 ) &&
                    !nearSeaPortal( s, 150.0 ) && !( m_params.m_length > 0.0 && t > m_params.m_length - 100.0 );
        for ( long j = at - 2; j < at + length + 2 && fits; ++j )
        {
            const size_t i = static_cast<size_t>( std::max( first, j ) - endIndex() );
            fits = std::abs( m_pendingCurve[i] ) < 1.0f / 90.0f &&
                   !( m_pendingFlags[i] & ( SEG_JUMP | SEG_ROADWORKS | SEG_BRIDGE | SEG_TUNNEL ) );
        }
        if ( !fits )
        {
            m_shortNext = s + 40.0;
            continue;
        }
        for ( long j = at; j < at + length; ++j ) m_pendingFlags[static_cast<size_t>( j - endIndex() )] |= SEG_TUNNEL;
        m_lastSpecial = at + length;
        ++m_shortCount;
        // 60 to 250 m of daylight between two; after some ten of them the gorge opens for a long stretch.
        m_shortNext = t + ( m_shortCount % 11 == 0 ? 1800.0 : 60.0 + static_cast<double>( ( h >> 20 ) % 190 ) );
    }
}

void Track::decorate( size_t from )
{
    const size_t n = m_pendingFlags.size() - from;
    const long   first = endIndex() + static_cast<long>( from );
    const double s = static_cast<double>( first ) * SegmentLength;
    if ( s < m_params.m_startLine + 600.0 || n < 16 || first - m_lastSpecial < 80 ) return;
    if ( inForkZone( s, 150.0 ) || inForkZone( s + static_cast<double>( n ) * SegmentLength, 150.0 ) ) return;
    if ( nearSeaPortal( s, 150.0 ) || nearSeaPortal( s + static_cast<double>( n ) * SegmentLength, 150.0 ) ) return;
    float maxCurve = 0.0f;
    for ( size_t i = from; i < from + n; ++i )
    {
        if ( m_pendingFlags[i] & ( SEG_JUMP | SEG_ROADWORKS ) ) return;
        maxCurve = std::max( maxCurve, std::abs( m_pendingCurve[i] ) );
    }
    if ( m_params.m_length > 0.0 && s + static_cast<double>( n ) * SegmentLength > m_params.m_length - 100.0 ) return;
    const BiomeMix  mix = biomeMix( s + 100.0 );
    const BiomeDef &here = biomeDef( mix.m_t < 0.5f ? mix.m_from : mix.m_to );
    const float     length = static_cast<float>( n ) * SegmentLength;
    if ( length >= 120.0f && maxCurve < 1.0f / 220.0f && m_rng.chance( here.m_tunnels ) )
    {
        const size_t last = from + std::min<size_t>( n - 1, 140 );
        if ( here.m_rockGallery )
        {
            // The tunnel as a gallery along the cliff: the same stretch and the same draws, the back wall on the higher side.
            const int8_t side = here.m_terrain.m_wallLeft >= here.m_terrain.m_wallRight ? -1 : 1;
            for ( size_t i = from + 1; i < last; ++i ) m_pendingBend[i].m_gallery = side;
        }
        else
        {
            for ( size_t i = from + 1; i < last; ++i ) m_pendingFlags[i] |= SEG_TUNNEL;
        }
        m_lastSpecial = first;
    }
    else if ( here.m_galleries > 0.0f && length >= 100.0f && maxCurve < 1.0f / 120.0f &&
              std::max( here.m_terrain.m_wallLeft, here.m_terrain.m_wallRight ) > 10.0f &&
              m_rng.chance( here.m_galleries ) )
    {
        // An avalanche gallery: its back wall against the higher mountain side, open to the valley.
        const int8_t side = here.m_terrain.m_wallLeft >= here.m_terrain.m_wallRight ? -1 : 1;
        const size_t last = from + std::min<size_t>( n - 1, 60 );
        for ( size_t i = from + 1; i < last; ++i ) m_pendingBend[i].m_gallery = side;
        m_lastSpecial = first;
    }
    else if ( here.m_bridges > 0.0f && length >= 80.0f && maxCurve < 1.0f / 700.0f )
    {
        // Long causeways over the sea, short covered bridges, the big spans not too short; one style per bridge.
        const BridgeE  style = here.m_bridge;
        const float    longest = style == BridgeE::CAUSEWAY ? 1500.0f : style == BridgeE::COVERED ? 140.0f : 450.0f;
        const float    shortest = style == BridgeE::SUSPENSION || style == BridgeE::CABLE_STAYED ? 160.0f : 80.0f;
        const size_t   count = std::min( n, static_cast<size_t>( longest / SegmentLength ) );
        const double   e = s + static_cast<double>( count ) * SegmentLength;
        const BiomeMix a = biomeMix( s - 40.0 ), b = biomeMix( e + 40.0 );
        const BiomeE   ba = a.m_t < 0.5f ? a.m_from : a.m_to, bb = b.m_t < 0.5f ? b.m_from : b.m_to;
        if ( static_cast<float>( count ) * SegmentLength >= shortest && ba == bb && m_rng.chance( here.m_bridges ) )
        {
            for ( size_t i = from + 1; i + 1 < from + count; ++i ) m_pendingFlags[i] |= SEG_BRIDGE;
            m_lastSpecial = first;
        }
    }
}

void Track::planShape()
{
    const long   startIndex = endIndex() + static_cast<long>( m_pendingFlags.size() );
    const double s = static_cast<double>( startIndex ) * SegmentLength;
    float        curvy = 0, sharp = 0, hilly = 0;
    styleAt( s, curvy, sharp, hilly );
    const float     d = difficulty( s );
    const BiomeMix  mix = biomeMix( s + 200.0 );
    const BiomeDef &here = biomeDef( mix.m_t < 0.5f ? mix.m_from : mix.m_to );
    const float     obstacles = m_params.m_obstacles >= 0 ? static_cast<float>( m_params.m_obstacles ) / 4.5f : 1.0f;
    const bool      wet = here.m_env.m_rain > 0.5f || obstacles > 1.4f;

    auto push = [&]( float curve, float grade, uint16_t flags, uint8_t blocked )
    {
        if ( wet && m_rng.chance( 0.012f * obstacles ) ) flags |= SEG_PUDDLE;
        m_pendingCurve.push_back( curve );
        m_pendingGrade.push_back( grade );
        m_pendingFlags.push_back( flags );
        m_pendingBlocked.push_back( blocked );
        m_pendingBend.emplace_back();
    };

    auto straight = [&]( float length, bool allowSpecials )
    {
        const int n = std::max( 2, static_cast<int>( length / SegmentLength ) );
        if ( inForkZone( s, 100.0 ) || inForkZone( s + static_cast<double>( n ) * SegmentLength, 100.0 ) )
            allowSpecials = false;
        if ( nearSeaPortal( s, 100.0 ) || nearSeaPortal( s + static_cast<double>( n ) * SegmentLength, 100.0 ) )
            allowSpecials = false;
        // A crest that throws the car, in hilly country, now and then.
        int jumpAt = -1;
        if ( allowSpecials && n >= 40 && hilly > 0.45f && startIndex - m_lastJump > 300 &&
             m_rng.chance( 0.25f * hilly ) )
            jumpAt = n / 2 - 8;
        // Roadworks closing the outer lane.
        int     worksFrom = -1, worksTo = -1;
        uint8_t worksSide = 0;
        if ( allowSpecials && n >= 50 && startIndex - m_lastWorks > 400 &&
             m_rng.chance( 0.22f * ( 0.5f + d ) * obstacles ) )
        {
            worksFrom = m_rng.rangeInt( 8, 14 );
            worksTo = std::min( n - 4, worksFrom + m_rng.rangeInt( 28, 50 ) );
            worksSide = m_rng.chance( 0.5f ) ? 1 : 2;
            m_lastWorks = startIndex;
        }
        if ( jumpAt >= 0 ) m_lastJump = startIndex;
        const float amp = 0.10f + 0.05f * hilly;
        for ( int j = 0; j < n; ++j )
        {
            float    grade = 0.0f;
            uint16_t flags = 0;
            uint8_t  blocked = 0;
            if ( jumpAt >= 0 && j >= jumpAt && j < jumpAt + 16 )
            {
                const float u = ( static_cast<float>( j - jumpAt ) + 0.5f ) / 16.0f;
                grade = amp * std::sin( Tau * u );
            }
            if ( jumpAt >= 0 && j == jumpAt - 14 ) flags |= SEG_JUMP;
            if ( j >= worksFrom && j < worksTo )
            {
                flags |= SEG_ROADWORKS;
                blocked = worksSide;
            }
            push( 0.0f, grade, flags, blocked );
        }
    };

    auto curveFeature = [&]( float dir, float radius, float angle )
    {
        const float        arc = angle * radius;
        const int          n = std::max( 8, static_cast<int>( arc / SegmentLength ) );
        const float        ease = 0.32f;
        std::vector<float> w( n );
        float              sum = 0.0f;
        for ( int j = 0; j < n; ++j )
        {
            const float u = ( static_cast<float>( j ) + 0.5f ) / static_cast<float>( n );
            w[j] = smoothstepf( 0.0f, 1.0f, std::min( u, 1.0f - u ) / ease );
            sum += w[j];
        }
        const bool sharpBend = radius < 330.0f;
        for ( int j = 0; j < n; ++j )
        {
            const float curve = dir * angle * w[j] / ( sum * SegmentLength );
            uint16_t    flags = 0;
            if ( sharpBend && w[j] > 0.25f ) flags |= dir > 0 ? SEG_CHEVRON_L : SEG_CHEVRON_R;
            push( curve, 0.0f, flags, 0 );
        }
    };

    // The run-up to the start and the first few hundred metres are straight.
    if ( s < m_params.m_startLine + 360.0 )
    {
        straight( static_cast<float>( m_params.m_startLine + 360.0 - s ), false );
        return;
    }
    // Round a fork the road runs straight or in long sweeps, so the carriageways part cleanly.
    if ( inForkZone( s, 250.0 ) )
    {
        if ( m_rng.chance( 0.5f ) )
            straight( m_rng.range( 150.0f, 300.0f ), false );
        else
        {
            const float dir = std::abs( m_genHeading ) > 0.6f ? ( m_genHeading > 0 ? -1.0f : 1.0f ) : m_rng.sign();
            curveFeature( dir, m_rng.range( 1600.0f, 2600.0f ), m_rng.range( 0.08f, 0.2f ) );
        }
        return;
    }

    if ( planSerpentine( s ) || planHump( s ) ) return;

    const float h = m_genHeading;
    auto        chooseDir = [&]()
    {
        const float back = h > 0 ? -1.0f : 1.0f;
        return m_rng.chance( smoothstepf( 0.25f, 1.1f, std::abs( h ) ) ) ? back : m_rng.sign();
    };
    auto chooseRadius = [&]()
    {
        const float rMin = lerpf( 420.0f, 75.0f, sharp );
        const float rMax = lerpf( 1500.0f, 380.0f, sharp );
        return lerpf( rMax, rMin, std::pow( m_rng.uniform(), 1.3f - 0.6f * sharp ) );
    };
    auto limitAngle = [&]( float dir, float angle, float heading )
    {
        // Turning further away from north is allowed only up to MaxHeading.
        angle = std::min( angle, MaxHeading - dir * heading );
        return angle;
    };

    const float pStraight = 0.55f - 0.35f * curvy;
    const float r = m_rng.uniform();
    if ( r < pStraight )
    {
        straight( m_rng.range( 80.0f, 420.0f ) * ( 1.3f - 0.6f * curvy ), true );
    }
    else if ( r < pStraight + 0.22f )
    {
        // S-bend: two bends in opposite directions.
        float       dir = chooseDir();
        const float radius = std::max( 120.0f, chooseRadius() );
        float       angle = limitAngle( dir, m_rng.range( 0.3f, 0.8f ), h );
        if ( angle < 0.15f )
        {
            dir = -dir;
            angle = limitAngle( dir, m_rng.range( 0.3f, 0.8f ), h );
        }
        curveFeature( dir, radius, angle );
        if ( m_rng.chance( 0.5f ) ) straight( m_rng.range( 10.0f, 50.0f ), false );
        const float after = h + dir * angle;
        curveFeature( -dir, radius * m_rng.range( 0.8f, 1.25f ),
                      limitAngle( -dir, angle * m_rng.range( 0.8f, 1.3f ), after ) );
    }
    else
    {
        float       dir = chooseDir();
        const float radius = chooseRadius();
        float       angle = m_rng.range( 0.35f, radius < 160.0f ? 1.9f : 1.4f );
        angle = limitAngle( dir, angle, h );
        if ( angle < 0.15f )
        {
            dir = -dir;
            angle = limitAngle( dir, m_rng.range( 0.35f, 1.2f ), h );
        }
        curveFeature( dir, radius, angle );
    }
    if ( m_rng.chance( 0.35f ) ) straight( m_rng.range( 20.0f, 90.0f ), false );
}

void Track::appendSegment()
{
    if ( m_pendingCurve.empty() ) planFeature();
    const long   index = endIndex();
    const double s = static_cast<double>( index ) * SegmentLength;

    Segment seg;
    seg.m_curve = m_pendingCurve.front();
    const float extraGrade = m_pendingGrade.front();
    seg.m_flags = m_pendingFlags.front();
    const uint8_t worksSide = m_pendingBlocked.front();
    m_pendingCurve.pop_front();
    m_pendingGrade.pop_front();
    m_pendingFlags.pop_front();
    m_pendingBlocked.pop_front();
    const Bend bend = m_pendingBend.front();
    m_pendingBend.pop_front();
    seg.m_hairpin = bend.m_hairpin;
    seg.m_reachL = bend.m_reachL;
    seg.m_reachR = bend.m_reachR;
    seg.m_gallery = bend.m_gallery;
    {
        // The land of a landing plane's runway lies flat (Spectacle.h).
        double cross = 0.0;
        float  side = 0.0f;
        if ( stageRunway( *this, stageAt( s ), cross, side ) )
            seg.m_runway = side * ( 1.0f - smoothstepf( 60.0f, 120.0f, static_cast<float>( std::abs( s - cross ) ) ) );
    }

    float curvy = 0, sharp = 0, hilly = 0;
    styleAt( s, curvy, sharp, hilly );
    // Towards the height of the place's roads, at most MaxClimb, the hills on top (and no steeper than 12 % in all).
    const float steepest = biomeDef( stageBiome( stageAt( s ) ) ).m_summitHeight > 0 ? PassClimb : MaxClimb;
    const float toward =
        clampf( static_cast<float>( ( heightGoal( s ) - m_genPos.m_y ) / 600.0 ), -steepest, steepest );
    seg.m_grade = bend.m_fixed ? extraGrade : clampf( hillGrade( s, hilly ) + toward, -0.12f, 0.12f ) + extraGrade;
    if ( s < m_params.m_startLine + 60.0 ) seg.m_grade *= static_cast<float>( s / ( m_params.m_startLine + 60.0 ) );
    if ( hasSeas() )
    {
        // Down into an undersea tunnel's portal and up out of the other one; the land beside stays where it was.
        float       trench = 0.0f;
        const float dip = seaDip( s, &trench ), next = seaDip( s + SegmentLength );
        seg.m_grade -= ( next - dip ) / SegmentLength;
        seg.m_trench = trench;
    }

    const BiomeMix  mix = biomeMix( s );
    const BiomeDef &a = biomeDef( mix.m_from );
    const BiomeDef &b = biomeDef( mix.m_to );
    seg.m_biome = static_cast<uint16_t>( mix.m_from );
    seg.m_biomeTo = static_cast<uint16_t>( mix.m_to );
    seg.m_blend = mix.m_t;
    const float lanesT = smoothstepf( 0.2f, 0.8f, mix.m_t );
    const float laneWidth = lerpf( a.m_laneWidth, b.m_laneWidth, lanesT );
    seg.m_halfWidth = lerpf( static_cast<float>( a.m_lanes ) * a.m_laneWidth,
                             static_cast<float>( b.m_lanes ) * b.m_laneWidth, lanesT ) *
                      0.5f;
    seg.m_lanes = static_cast<uint8_t>( mix.m_t < 0.5f ? a.m_lanes : b.m_lanes );
    if ( a.m_lanes != b.m_lanes && mix.m_t > 0.05f && mix.m_t < 0.95f ) seg.m_flags |= SEG_NO_DASH;
    const BiomeDef &rails = mix.m_t < 0.5f ? a : b;
    if ( rails.m_railLeft ) seg.m_flags |= SEG_RAIL_L;
    if ( rails.m_railRight ) seg.m_flags |= SEG_RAIL_R;
    if ( worksSide != 0 && seg.m_lanes >= 2 )
        seg.m_blockedLanes = static_cast<uint8_t>( worksSide == 1 ? 1u : 1u << ( seg.m_lanes - 1 ) );
    else
        seg.m_flags &= static_cast<uint16_t>( ~SEG_ROADWORKS );
    if ( index > 0 && index % static_cast<long>( CheckpointSpacing / SegmentLength ) == 0 )
        seg.m_flags |= SEG_CHECKPOINT;
    if ( index == static_cast<long>( m_params.m_startLine / SegmentLength ) ) seg.m_flags |= SEG_START;
    if ( m_params.m_length > 0.0 && index == static_cast<long>( m_params.m_length / SegmentLength ) )
        seg.m_flags |= SEG_FINISH;
    if ( m_tour )
    {
        const Fork fork = this->fork( stageAt( s ) );
        if ( fork.m_exists && s > fork.m_at - ForkWiden - 200.0 && s < fork.m_at + ForkMedian + ForkPeel + 200.0 )
        {
            // Two carriageways of the road's lanes each: widening before the barrier, narrowing after it.
            const double u = s - fork.m_at;
            const float  wide =
                smoothstepf( static_cast<float>( -ForkWiden ), -60.0f, static_cast<float>( u ) ) *
                ( 1.0f - smoothstepf( static_cast<float>( ForkMedian ),
                                      static_cast<float>( ForkMedian + ForkPeel * 0.7 ), static_cast<float>( u ) ) );
            const int lanes = std::min( 3, static_cast<int>( seg.m_lanes ) );
            seg.m_halfWidth = lerpf( seg.m_halfWidth, static_cast<float>( lanes ) * laneWidth + 0.6f, wide );
            seg.m_lanes = static_cast<uint8_t>( wide > 0.5f ? lanes * 2 : seg.m_lanes );
            if ( wide > 0.02f && wide < 0.98f ) seg.m_flags |= SEG_NO_DASH;
            seg.m_flags |= SEG_FORK;
            if ( inForkZone( s, 0.0 ) )
            {
                seg.m_flags &=
                    static_cast<uint16_t>( ~( SEG_TUNNEL | SEG_BRIDGE | SEG_JUMP | SEG_ROADWORKS | SEG_PUDDLE |
                                              SEG_RAIL_L | SEG_RAIL_R | SEG_CHEVRON_L | SEG_CHEVRON_R ) );
                seg.m_blockedLanes = 0;
            }
            seg.m_flags &= static_cast<uint16_t>( ~( SEG_ROADWORKS | SEG_PUDDLE ) );
            seg.m_blockedLanes = 0;
            if ( u >= 0.0 && u < ForkMedian ) seg.m_flags |= SEG_MEDIAN;
            // Flat land only where the other carriageway turns away into it.
            seg.m_flat =
                smoothstepf( static_cast<float>( ForkMedian - 350.0 ), static_cast<float>( ForkMedian - 150.0 ),
                             static_cast<float>( u ) ) *
                ( 1.0f - smoothstepf( static_cast<float>( ForkMedian + ForkPeel ),
                                      static_cast<float>( ForkMedian + ForkPeel + 200.0 ), static_cast<float>( u ) ) );
        }
    }
    if ( const Divided way = divided( stageAt( s ) ); s > way.m_from && s < way.m_to )
    {
        // Two carriageways: the road widens to both sides of its middle, where the barrier then begins.
        const float wide = std::min( 1.0f, std::min( static_cast<float>( ( s - way.m_from ) / DividedRamp ),
                                                     static_cast<float>( ( way.m_to - s ) / DividedRamp ) ) );
        seg.m_wide = smoothstepf( 0.0f, 1.0f, wide );
        seg.m_ownSide = static_cast<int8_t>( way.m_side );
        seg.m_road = way.m_road;
        seg.m_medianHalf = way.m_half * seg.m_wide;
        seg.m_halfWidth =
            lerpf( seg.m_halfWidth, static_cast<float>( way.m_carriage ) * laneWidth + way.m_half, seg.m_wide );
        if ( seg.divided() ) seg.m_lanes = static_cast<uint8_t>( way.m_carriage * 2 );
        if ( seg.m_wide > 0.02f && seg.m_wide < 0.98f ) seg.m_flags |= SEG_NO_DASH;
        if ( wide >= 1.0f ) seg.m_median = way.m_median;
        // Roadworks close the outer lane of either carriageway; none where the road widens or narrows.
        if ( wide < 1.0f )
        {
            seg.m_flags &= static_cast<uint16_t>( ~SEG_ROADWORKS );
            seg.m_blockedLanes = 0;
        }
        if ( seg.m_blockedLanes )
            seg.m_blockedLanes = static_cast<uint8_t>( worksSide == 1 ? 1u : 1u << ( seg.m_lanes - 1 ) );
    }
    if ( hasSeas() )
    {
        const Crossing xc = crossingAt( s );
        if ( xc.m_type != CrossingE::NONE && s > xc.m_board - 300.0 && s < xc.m_land + 300.0 )
        {
            // To the quay and aboard, and off again: straight, level, two lanes, the port flat, nothing in the way.
            const float w = smoothstepf( -300.0f, -150.0f, static_cast<float>( s - xc.m_board ) ) *
                            ( 1.0f - smoothstepf( 150.0f, 300.0f, static_cast<float>( s - xc.m_land ) ) );
            seg.m_curve *= 1.0f - w;
            seg.m_grade *= 1.0f - w;
            seg.m_halfWidth = lerpf( seg.m_halfWidth, laneWidth, w );
            if ( w > 0.5f ) seg.m_lanes = 2;
            if ( w > 0.02f && w < 0.98f ) seg.m_flags |= SEG_NO_DASH;
            seg.m_flat = std::max( seg.m_flat, w );
            seg.m_flags &= static_cast<uint16_t>( ~( SEG_TUNNEL | SEG_BRIDGE | SEG_JUMP | SEG_ROADWORKS | SEG_PUDDLE |
                                                     SEG_RAIL_L | SEG_RAIL_R | SEG_CHEVRON_L | SEG_CHEVRON_R ) );
            seg.m_blockedLanes = 0;
        }
    }
    if ( ( seg.m_flags & ( SEG_TUNNEL | SEG_BRIDGE ) ) || seg.m_gallery != 0 ) seg.m_flags |= SEG_RAIL_L | SEG_RAIL_R;
    if ( rails.m_piste )
    {
        // A track over the ice has no works, puddles, boards at its bends, tunnels or bridges.
        seg.m_flags &= static_cast<uint16_t>(
            ~( SEG_ROADWORKS | SEG_PUDDLE | SEG_CHEVRON_L | SEG_CHEVRON_R | SEG_TUNNEL | SEG_BRIDGE ) );
        seg.m_blockedLanes = 0;
    }
    seg.m_bank = clampf( seg.m_curve * 28.0f, -0.09f, 0.09f );
    seg.m_stage = stageAt( s );
    seg.m_pos = m_genPos;
    seg.m_heading = m_genHeading;
    m_segments.push_back( seg );

    // Advance along an arc: the chord follows the heading at the segment's middle.
    const Vector3 f = headingForward( m_genHeading + seg.m_curve * SegmentLength * 0.5f );
    m_genPos.m_x += static_cast<double>( f.x ) * SegmentLength;
    m_genPos.m_z += static_cast<double>( f.z ) * SegmentLength;
    m_genPos.m_y += static_cast<double>( seg.m_grade ) * SegmentLength;
    m_genHeading += seg.m_curve * SegmentLength;
    noteLevelCrossing( *this, m_levels );
}

void Track::generateTo( double s )
{
    while ( static_cast<double>( endIndex() ) * SegmentLength < s + 2.0 * SegmentLength ) appendSegment();
}

void Track::discardBefore( double s )
{
    while ( m_segments.size() > 4 && static_cast<double>( m_first + 1 ) * SegmentLength < s )
    {
        m_segments.pop_front();
        ++m_first;
    }
    while ( !m_serpentines.empty() && m_serpentines.front().m_last < m_first )
        m_serpentines.erase( m_serpentines.begin() );
}

const LevelCrossing *Track::levelNear( double s, double reach ) const
{
    for ( const LevelCrossing &c : m_levels )
        if ( std::abs( c.m_s - s ) <= reach ) return &c;
    return nullptr;
}

const Serpentine *Track::serpentineAt( long index ) const
{
    for ( const Serpentine &sp : m_serpentines )
        if ( index >= sp.m_first && index <= sp.m_last ) return &sp;
    return nullptr;
}

const Serpentine *Track::waterPassNear( long index, long reach ) const
{
    for ( const Serpentine &sp : m_serpentines )
        if ( sp.overWater() && index >= sp.m_first - reach && index <= sp.m_last + reach ) return &sp;
    return nullptr;
}

bool Track::planSerpentine( double s )
{
    const int    stage = stageAt( s );
    const double begin = stageStart( stage );
    // A pass's hairpins begin at its foot, once the approach has got there (or when the room for them runs short).
    const bool   passStage = biomeDef( stageBiome( stage ) ).m_summitHeight > 0;
    const double latest = passStage ? std::max( begin + 2600.0, stageStart( stage + 1 ) - 13500.0 ) : begin + 2600.0;
    if ( stage == m_serpentineStage || s - begin < 900.0 || s > latest ) return false;
    if ( passStage && s < latest - 200.0 && std::abs( m_genPos.m_y - placeAltitude( stage ) ) > 60.0 ) return false;
    m_serpentineStage = stage;
    const BiomeMix  mix = biomeMix( s );
    const BiomeDef &place = biomeDef( mix.m_t < 0.5f ? mix.m_from : mix.m_to );
    int             up = place.m_hairpins;
    const bool      numbered = up > 0;
    if ( !numbered && place.m_summitHeight > 0 )
        up = 4;   // a pass without numbered hairpins: a few bends up to its board all the same
    else if ( !numbered )
    {
        // High mountains climb in hairpins now and then.
        if ( !mayClimbHairpins( place ) || !m_rng.chance( 0.5f ) ) return false;
        up = m_rng.rangeInt( 6, 10 );
    }
    // Room up to where the fork's road widens, the finish, or the next place.
    const Fork fk = m_tour ? fork( stage ) : Fork{};
    double     end = fk.m_exists ? fk.m_at - ForkWiden - 400.0 : stageStart( stage + 1 ) - 700.0;
    if ( m_params.m_length > 0.0 ) end = std::min( end, m_params.m_length - 300.0 );
    if ( end - s < 2500.0 ) return false;
    for ( double t = s; t < end + 200.0; t += 200.0 )
    {
        if ( nearSeaPortal( t, 200.0 ) ) return false;
        if ( hasSeas() )
        {
            const Crossing xc = crossingAt( t );
            if ( xc.m_type != CrossingE::NONE && t > xc.m_board - 400.0 && t < xc.m_land + 400.0 ) return false;
        }
    }

    // Legs at +-Theta from north, hairpins between them; the climb takes most of the room, the descent the rest.
    constexpr float Theta = 1.2f, Radius = 26.0f, Turn = 80.0f;
    const float     room = static_cast<float>( end - s ) - 600.0f;
    const float     arc = 2.0f * Theta * Radius;
    const int       down = std::max( 3, up / 4 );
    while ( up > 4 && room * 0.62f / static_cast<float>( up ) - arc < 40.0f ) --up;
    const float legUp = clampf( room * 0.62f / static_cast<float>( up ) - arc, 40.0f, 220.0f );
    const float legDown = clampf( room * 0.34f / static_cast<float>( down ) - arc, 80.0f, 320.0f );

    std::vector<float>    curve;
    std::vector<uint16_t> flags;
    std::vector<uint8_t>  pin;
    auto                  bendBy = [&]( float dir, float radius, float angle, float ease, int number )
    {
        const int          n = std::max( 6, static_cast<int>( std::lround( angle * radius / SegmentLength ) ) );
        std::vector<float> w( static_cast<size_t>( n ) );
        float              sum = 0.0f;
        for ( int j = 0; j < n; ++j )
        {
            const float u = ( static_cast<float>( j ) + 0.5f ) / static_cast<float>( n );
            w[static_cast<size_t>( j )] = smoothstepf( 0.0f, 1.0f, std::min( u, 1.0f - u ) / ease );
            sum += w[static_cast<size_t>( j )];
        }
        for ( int j = 0; j < n; ++j )
        {
            const float k = w[static_cast<size_t>( j )];
            curve.push_back( dir * angle * k / ( sum * SegmentLength ) );
            flags.push_back( static_cast<uint16_t>(
                radius < 330.0f && k > 0.25f ? ( dir > 0 ? SEG_CHEVRON_L : SEG_CHEVRON_R ) : 0 ) );
            pin.push_back( static_cast<uint8_t>( j == 0 ? number : 0 ) );
        }
    };
    auto leg = [&]( float length )
    {
        for ( int j = std::max( 2, static_cast<int>( std::lround( length / SegmentLength ) ) ); j > 0; --j )
        {
            curve.push_back( 0.0f );
            flags.push_back( 0 );
            pin.push_back( 0 );
        }
    };
    // Which hairpins of the climb lie inside the rock ("bendtunnels"): every other one, so that they stand one above
    // the other in the same face; a lone one is the second from the foot.
    const int tunnels = std::min( static_cast<int>( place.m_bendTunnels ), up + down );
    const int apart = tunnels * 2 < up ? 2 : 1;
    const int firstTunnel = tunnels >= up ? 0 : 1;
    auto      inRock = [&]( int k )
    {
        const int from = k - firstTunnel;
        return place.m_bendTunnels == 255 || ( from >= 0 && from % apart == 0 && from / apart < tunnels );
    };
    std::vector<std::pair<size_t, size_t>> rock;   // the bends in tunnels, first and one past the last segment
    const float h0 = m_genHeading;
    float       d = h0 > 0.05f ? 1.0f : h0 < -0.05f ? -1.0f : m_rng.sign();
    if ( std::abs( d * Theta - h0 ) > 0.02f )
        bendBy( d * Theta > h0 ? 1.0f : -1.0f, Turn, std::abs( d * Theta - h0 ), 0.32f, 0 );
    const size_t climbFrom = curve.size();
    size_t       summitFrom = 0, summitTo = 0;
    for ( int k = 0; k < up + down; ++k )
    {
        if ( k == up )
        {
            summitFrom = curve.size();
            leg( std::max( 140.0f, legUp ) );
            summitTo = curve.size();
        }
        else
        {
            leg( k < up ? legUp : legDown );
        }
        const size_t bendFrom = curve.size();
        bendBy( -d, Radius, 2.0f * Theta, 0.18f, numbered && k < up ? up - k : 0 );
        if ( inRock( k ) ) rock.emplace_back( bendFrom, curve.size() );
        d = -d;
    }
    leg( legDown );
    const size_t descentTo = curve.size();
    bendBy( -d, Turn, Theta, 0.32f, 0 );
    const size_t n = curve.size();
    // A tunnel begins before its bend and ends after it, leaving daylight on the legs between two of them.
    const size_t lead = static_cast<size_t>( clampf( std::min( legUp, legDown ) / SegmentLength / 3.0f, 2.0f, 6.0f ) );
    for ( const auto &[from, to] : rock )
        for ( size_t i = from - std::min( from, lead ); i < std::min( n, to + lead ); ++i ) flags[i] |= SEG_TUNNEL;

    // The grades: into the climb, up, over the summit, down to where it began, out of it. The descent is as steep as
    // it must be to come down again (within reason; the rest the road loses afterwards).
    float gradeUp = 0.09f;
    auto  grades = [&]( float gradeDown )
    {
        std::vector<float> g( n );
        for ( size_t i = 0; i < n; ++i )
        {
            if ( i < climbFrom )
                g[i] = gradeUp *
                       smoothstepf( 0.0f, 1.0f,
                                    static_cast<float>( i ) / static_cast<float>( std::max<size_t>( 1, climbFrom ) ) );
            else if ( i < summitFrom )
                g[i] = gradeUp;
            else if ( i < summitTo )
                g[i] = lerpf(
                    gradeUp, -gradeDown,
                    smoothstepf( 0.0f, 1.0f,
                                 static_cast<float>( i - summitFrom ) / static_cast<float>( summitTo - summitFrom ) ) );
            else if ( i < descentTo )
                g[i] = -gradeDown;
            else
                g[i] =
                    -gradeDown *
                    ( 1.0f - smoothstepf( 0.0f, 1.0f,
                                          static_cast<float>( i - descentTo ) / static_cast<float>( n - descentTo ) ) );
        }
        return g;
    };
    if ( place.m_summitHeight > 0 )
    {
        // A pass climbs to its height on the sign (as steep as it must be, within reason): the rise at a grade of one,
        // scaled.
        gradeUp = 1.0f;
        const std::vector<float> g = grades( 0.0f );
        float                    unit = 0.0f;
        for ( size_t i = 0; i < ( summitFrom + summitTo ) / 2; ++i ) unit += g[i] * SegmentLength;
        gradeUp = clampf( ( static_cast<float>( place.m_summitHeight ) - static_cast<float>( m_genPos.m_y ) ) /
                              std::max( 1.0f, unit ),
                          0.05f, 0.12f );
    }
    float gradeDown = 0.08f;
    for ( int pass = 0; pass < 2; ++pass )
    {
        const std::vector<float> g = grades( gradeDown );
        float                    rise = 0.0f, fall = 0.0f;
        for ( size_t i = 0; i < n; ++i ) ( i < ( summitFrom + summitTo ) / 2 ? rise : fall ) += g[i] * SegmentLength;
        if ( fall < -1.0f ) gradeDown = clampf( gradeDown * rise / -fall, 0.04f, 0.13f );
    }
    const std::vector<float> grade = grades( gradeDown );

    // Where every segment will lie.
    std::vector<double> px( n ), pz( n ), py( n );
    std::vector<float>  hd( n );
    {
        double x = m_genPos.m_x, z = m_genPos.m_z, y = m_genPos.m_y;
        float  h = h0;
        for ( size_t i = 0; i < n; ++i )
        {
            px[i] = x;
            pz[i] = z;
            py[i] = y;
            hd[i] = h;
            const Vector3 f = headingForward( h + curve[i] * SegmentLength * 0.5f );
            x += static_cast<double>( f.x ) * SegmentLength;
            z += static_cast<double>( f.z ) * SegmentLength;
            y += static_cast<double>( grade[i] ) * SegmentLength;
            h += curve[i] * SegmentLength;
        }
    }

    // How far each segment's land reaches: as long as a point is nearer to it than to the rest of the road (the legs
    // above and below, the road before), so the land of the legs meets halfway and never overlaps.
    const size_t        tail = std::min<size_t>( m_segments.size(), 120 );
    std::vector<double> tx( tail ), tz( tail );
    for ( size_t t = 0; t < tail; ++t )
    {
        const Segment &sg = m_segments[m_segments.size() - tail + t];
        tx[t] = sg.m_pos.m_x;
        tz[t] = sg.m_pos.m_z;
    }
    // (Along a ray from the road the boundary with another road point at offset d lies at |d|^2 / 2 (n.d); the nearest
    // such boundary of the points round it is the reach, up to the land's 700 m.)
    const long window =
        6 * static_cast<long>( std::lround( ( std::max( legUp, legDown ) + arc ) / SegmentLength ) ) + 12;
    std::vector<float> reach[2] = { std::vector<float>( n, 0.0f ), std::vector<float>( n, 0.0f ) };
    for ( size_t i = 0; i < n; ++i )
        for ( int side = 0; side < 2; ++side )
        {
            const Vector3 r = headingRight( hd[i] );
            const double  nx = side ? r.x : -r.x, nz = side ? r.z : -r.z;
            double        best = 700.0;
            auto          meet = [&]( double qx, double qz )
            {
                const double dx = qx - px[i], dz = qz - pz[i], dot = dx * nx + dz * nz;
                if ( dot > 1e-6 ) best = std::min( best, ( dx * dx + dz * dz ) / ( 2.0 * dot ) );
            };
            const long lo = std::max( 0L, static_cast<long>( i ) - window ),
                       hi = std::min( static_cast<long>( n ) - 1, static_cast<long>( i ) + window );
            for ( long j = lo; j <= hi; ++j )
                if ( std::abs( j - static_cast<long>( i ) ) > 6 )
                    meet( px[static_cast<size_t>( j )], pz[static_cast<size_t>( j )] );
            for ( size_t t = 0; t < tail; ++t )
                if ( static_cast<long>( i ) + static_cast<long>( tail - t ) > 6 ) meet( tx[t], tz[t] );
            if ( best < 699.0 ) reach[side][i] = std::max( static_cast<float>( best ) - 1.0f, 9.0f );
        }

    // The mountainside: rising along the climb to the summit, falling beyond.
    const size_t top = ( summitFrom + summitTo ) / 2;
    Serpentine   sp;
    sp.m_first = endIndex();
    sp.m_last = sp.m_first + static_cast<long>( n ) - 1;
    sp.m_origin = m_genPos;
    const double ax = px[n - 1] - px[0], az = pz[n - 1] - pz[0], al = std::max( 1.0, std::sqrt( ax * ax + az * az ) );
    sp.m_axisX = static_cast<float>( ax / al );
    sp.m_axisZ = static_cast<float>( az / al );
    auto along = [&]( size_t i )
    { return static_cast<float>( ( px[i] - px[0] ) * sp.m_axisX + ( pz[i] - pz[0] ) * sp.m_axisZ ); };
    sp.m_summit = std::max( 50.0f, along( top ) );
    sp.m_top = static_cast<float>( py[top] - py[0] );
    sp.m_end = std::max( sp.m_summit + 50.0f, along( n - 1 ) );
    sp.m_up = sp.m_top / sp.m_summit;
    sp.m_down = static_cast<float>( py[top] - py[n - 1] ) / ( sp.m_end - sp.m_summit );
    if ( std::max( place.m_terrain.m_waterLeft, place.m_terrain.m_waterRight ) > 0.3f )
    {
        // The water lies flat at one height: the sea at 0, a lake a little under the foot; never up to any road of the pass.
        float low = static_cast<float>( *std::min_element( py.begin(), py.end() ) );
        for ( size_t t = 0; t < tail; ++t )
            low = std::min( low, static_cast<float>( m_segments[m_segments.size() - tail + t].m_pos.m_y ) );
        const float level = place.m_fresh ? static_cast<float>( py[0] ) - 12.0f : 0.0f;
        sp.m_sheet = std::min( level, low - 4.0f );
    }
    m_serpentines.push_back( sp );

    for ( size_t i = 0; i < n; ++i )
    {
        m_pendingCurve.push_back( curve[i] );
        m_pendingGrade.push_back( grade[i] );
        m_pendingFlags.push_back( static_cast<uint16_t>( flags[i] | ( i == top ? SEG_SUMMIT : 0 ) ) );
        m_pendingBlocked.push_back( 0 );
        m_pendingBend.push_back( Bend{ true, pin[i], reach[0][i], reach[1][i] } );
    }
    m_lastSpecial = sp.m_last;
    return true;
}

bool Track::planHump( double s )
{
    const int stage = stageAt( s );
    if ( stage != m_humpStage )
    {
        m_humpStage = stage;
        const BiomeMix mix = biomeMix( s + 200.0 );
        m_humpsLeft = biomeDef( mix.m_t < 0.5f ? mix.m_from : mix.m_to ).m_humps;
    }
    const long   startIndex = endIndex() + static_cast<long>( m_pendingFlags.size() );
    const double local = s - stageStart( stage );
    if ( m_humpsLeft <= 0 || local < 1200.0 || local > stageLength( stage ) - 3200.0 ||
         startIndex - m_lastSpecial < 120 || !m_rng.chance( 0.12f ) )
        return false;
    if ( inForkZone( s, 400.0 ) || nearSeaPortal( s, 500.0 ) ) return false;
    // A steep hump over the sea (the Storseisundet bridge seems to end in the air), turning a little at its top.
    --m_humpsLeft;
    constexpr float Length = 380.0f, Rise = 0.17f;
    const int       n = static_cast<int>( Length / SegmentLength );
    const float     dir = m_genHeading > 0.3f ? -1.0f : m_genHeading < -0.3f ? 1.0f : m_rng.sign();
    for ( int j = 0; j < n; ++j )
    {
        const float u = ( static_cast<float>( j ) + 0.5f ) / static_cast<float>( n );
        const float turn = smoothstepf( 0.3f, 0.5f, u ) * ( 1.0f - smoothstepf( 0.5f, 0.7f, u ) );
        m_pendingCurve.push_back( dir * turn * 0.45f / ( 0.2f * Length ) );
        m_pendingGrade.push_back( Rise * std::cos( Tau * 0.5f * u ) * smoothstepf( 0.0f, 0.08f, u ) *
                                  smoothstepf( 0.0f, 0.08f, 1.0f - u ) );
        m_pendingFlags.push_back( static_cast<uint16_t>( j >= 3 && j < n - 3 ? SEG_BRIDGE : 0 ) );
        m_pendingBlocked.push_back( 0 );
        m_pendingBend.emplace_back();
    }
    m_lastSpecial = startIndex + n;
    return true;
}

const Segment &Track::segment( long index ) const
{
    const long i = std::clamp( index, m_first, endIndex() - 1 );
    return m_segments[static_cast<size_t>( i - m_first )];
}

TrackFrame Track::frameAt( double s ) const
{
    long i = static_cast<long>( std::floor( s / SegmentLength ) );
    i = std::clamp( i, m_first, endIndex() - 2 );
    const float t =
        clampf( static_cast<float>( ( s - static_cast<double>( i ) * SegmentLength ) / SegmentLength ), 0.0f, 1.0f );
    const Segment &a = segment( i );
    const Segment &b = segment( i + 1 );

    TrackFrame f;
    f.m_heading = a.m_heading + a.m_curve * SegmentLength * t;
    const Vector3 chord = headingForward( a.m_heading + a.m_curve * SegmentLength * t * 0.5f );
    f.m_pos.m_x = a.m_pos.m_x + static_cast<double>( chord.x ) * SegmentLength * t;
    f.m_pos.m_z = a.m_pos.m_z + static_cast<double>( chord.z ) * SegmentLength * t;
    f.m_pos.m_y = a.m_pos.m_y + static_cast<double>( a.m_grade ) * SegmentLength * t;
    f.m_grade = lerpf( a.m_grade, b.m_grade, t );
    f.m_bank = lerpf( a.m_bank, b.m_bank, t );
    f.m_curve = a.m_curve;
    f.m_halfWidth = lerpf( a.m_halfWidth, b.m_halfWidth, t );
    f.m_forward = Vector3Normalize( Vector3Add( headingForward( f.m_heading ), Vector3{ 0.0f, f.m_grade, 0.0f } ) );
    f.m_right = headingRight( f.m_heading );
    const Vector3 tilted = Vector3Normalize( Vector3Add( f.m_right, Vector3{ 0.0f, -std::tan( f.m_bank ), 0.0f } ) );
    f.m_up = Vector3Normalize( Vector3CrossProduct( tilted, f.m_forward ) );
    return f;
}

Vec3d Track::pointAt( double s, float lateral, float height ) const
{
    const TrackFrame f = frameAt( s );
    Vec3d            p = f.m_pos;
    p.m_x += static_cast<double>( f.m_right.x * lateral + f.m_up.x * height );
    p.m_z += static_cast<double>( f.m_right.z * lateral + f.m_up.z * height );
    p.m_y += static_cast<double>( -lateral * std::tan( f.m_bank ) + f.m_up.y * height );
    return p;
}

float puddleLateral( const Track &track, long index )
{
    const Segment &seg = track.segment( index );
    const int      lane =
        static_cast<int>( hash64( track.seed() ^ ( static_cast<uint64_t>( index ) * 7717 ) ) % seg.m_lanes );
    return seg.laneX( lane ) +
           ( hashFloat( track.seed() + 3, static_cast<uint64_t>( index ) ) - 0.5f );
}

double Track::surfaceHeight( double s, float lateral ) const
{
    const TrackFrame f = frameAt( s );
    return f.m_pos.m_y - static_cast<double>( lateral * std::tan( f.m_bank ) );
}

}   // namespace sunstreak
