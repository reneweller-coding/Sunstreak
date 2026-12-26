/**
 * @file LevelCrossing.cpp
 * @brief Where the level crossings are and what happens at them.
 * @author Rene Weller
 */
#include "LevelCrossing.h"

#include "Architecture.h"
#include "Data.h"
#include "Fields.h"
#include "Rng.h"
#include "Spectacle.h"
#include "Track.h"
#include "Traffic.h"
#include "Train.h"
#include "Waterfront.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>

namespace sunstreak
{

namespace
{

int g_gateErrors = 0;   ///< wrong lines in the last read

constexpr long   GateBehind = 50;    ///< segments before the crossing that must run gently and flat (250 m)
constexpr long   GateAhead = 24;     ///< and beyond it (120 m)
     ///< spots of a stage that are looked at
constexpr double GateClear = 400.0;  ///< no ground line or viaduct this near

/**
 * @brief A stage's number for what it may have.
 * @param[in] track  the road
 * @param[in] stage  the stage
 * @return it
 */
uint64_t stageHash( const Track &track, int stage )
{
    return hash64( track.seed() * 9871 + static_cast<uint64_t>( stage ) * 53 + 29 );
}

/**
 * @brief Whether a line of data/trains.txt runs somewhere in a country.
 * @param[in] country  its name
 * @return true if it has a railway
 */
bool hasRailway( const char *country )
{
    static std::set<std::string> known;
    static const void           *of = nullptr;
    if ( of != trainLines().data() )
    {
        of = trainLines().data();
        known.clear();
        for ( int i = 0; i < biomeCount(); ++i )
        {
            const BiomeDef &d = biomeDef( static_cast<BiomeE>( i ) );
            if ( !d.m_country || known.count( d.m_country ) ) continue;
            for ( const TrainLine &line : trainLines() )
                if ( trainRunsIn( line, d ) )
                {
                    known.insert( d.m_country );
                    break;
                }
        }
    }
    return known.count( country ) != 0;
}

/**
 * @brief The trains that may cross the road at a place: its ground lines, else its fast ones, else those of its
 *        country.
 * @param[in] place  the place
 * @return indices into trainLines()
 */
std::vector<int> fitting( const BiomeDef &place )
{
    const auto      &lines = trainLines();
    std::vector<int> out;
    for ( bool ground : { true, false } )
    {
        int best = 0;
        for ( size_t i = 0; i < lines.size(); ++i )
        {
            if ( lines[i].m_ground != ground || !place.m_country ) continue;
            const int rank = whereRank( lines[i].m_where, place.m_is );
            if ( rank <= 0 || rank < best ) continue;
            if ( rank > best ) out.clear();
            best = rank;
            out.push_back( static_cast<int>( i ) );
        }
        if ( !out.empty() ) return out;
    }
    for ( int b = 0; b < biomeCount() && out.empty(); ++b )
    {
        const BiomeDef &d = biomeDef( static_cast<BiomeE>( b ) );
        if ( !d.m_country || std::strcmp( d.m_country, place.m_country ) != 0 ) continue;
        for ( size_t i = 0; i < lines.size(); ++i )
            if ( lines[i].m_ground && trainRunsIn( lines[i], d ) ) out.push_back( static_cast<int>( i ) );
    }
    return out;
}

/**
 * @brief Whether a place has land on both sides on which a track can lie.
 * @param[in] d  the place
 * @return true without water, canyon or rock wall beside the road
 */
bool openLand( const BiomeDef &d )
{
    return d.m_terrain.m_waterLeft <= 0.3f && d.m_terrain.m_waterRight <= 0.3f && d.m_relief[0].m_type == ReliefE::NONE &&
           d.m_relief[1].m_type == ReliefE::NONE && !d.m_underwater && !d.m_ice && !d.m_tide && d.m_crossing == CrossingE::NONE &&
           d.m_surface.m_lineGlow <= 0.0f;
}

/**
 * @brief Whether the road and its surroundings suit a crossing at a segment.
 * @param[in] track  the road
 * @param[in] j      the segment
 * @param[in] stage  its stage
 * @return true if they do
 */
bool spotSuits( const Track &track, long j, int stage )
{
    if ( j - GateBehind < track.firstIndex() || j + GateAhead >= track.endIndex() ) return false;
    constexpr uint16_t Bad = SEG_TUNNEL | SEG_BRIDGE | SEG_FORK | SEG_CHECKPOINT | SEG_ROADWORKS | SEG_JUMP | SEG_START |
                             SEG_FINISH | SEG_MEDIAN | SEG_RAIL_L | SEG_RAIL_R;
    const Segment &here = track.segment( j );
    for ( long i = j - GateBehind; i <= j + GateAhead; ++i )
    {
        const Segment &seg = track.segment( i );
        if ( ( seg.m_flags & Bad ) || seg.motorway() || seg.m_road != RoadE::PLAIN || seg.m_wide > 0.0f ||
             seg.m_gallery != 0 || seg.m_runway != 0.0f || seg.m_trench != 0.0f || seg.m_hairpin != 0 ||
             track.serpentineAt( i ) )
            return false;
        // (Nearly straight by the crossing, gentle further off: it is seen 250 m ahead.)
        const bool near = i >= j - 30 && i <= j + 14;
        if ( std::abs( seg.m_curve ) > ( near ? 0.0012f : 0.0024f ) || std::abs( seg.m_grade ) > 0.035f ||
             std::abs( seg.m_grade - here.m_grade ) > ( near ? 0.018f : 0.03f ) )
            return false;
    }
    if ( std::abs( track.segment( j - GateBehind ).m_heading - here.m_heading ) > 0.3f ) return false;
    const double s = static_cast<double>( j ) * SegmentLength;
    if ( track.crossingAt( s - 500.0 ).m_type != CrossingE::NONE || track.crossingAt( s + 500.0 ).m_type != CrossingE::NONE )
        return false;
    // Countryside or the edge of a village: never in a town's middle.
    for ( BiomeE id : { static_cast<BiomeE>( here.m_biome ), static_cast<BiomeE>( here.m_biomeTo ) } )
    {
        const BiomeDef &d = biomeDef( id );
        if ( !openLand( d ) || ( townPlace( d ) && placeStyles( d ).m_any ) ) return false;
    }
    if ( inVillage( track.seed(), j - 12 ) && inVillage( track.seed(), j + 12 ) ) return false;
    // Clear of the trains that run beside the road.
    RailStretch rail;
    if ( stageRail( track, stage, rail ) && s > rail.m_from - GateClear && s < rail.m_to + GateClear ) return false;
    TrainStretch via;
    if ( stageTrain( track, stage, via ) && s > via.m_from - RailBefore - GateClear &&
         s < via.m_to + RailAfter + GateClear )
        return false;
    return true;
}

}   // namespace

const std::vector<GateStyle> &gateStyles()
{
    static DataCache<std::vector<GateStyle>> cache;
    return cache.get(
        []
        {
            g_gateErrors = 0;
            static const char *const kinds[] = { "HALF",    "FULL",    "JAPAN",     "BRITAIN", "KEEPER", "BOX",
                                                 "BARRIER", "LIGHTS",  "CROSSBUCK", "STOP" };
            static const char *const signs[] = { "POSTS", "ROUND", "DIAMOND", "TRIANGLE" };
            static const char *const decks[] = { "PLANKS", "RUBBER", "CONCRETE" };
            std::vector<GateStyle>   out;
            for ( const std::string &line : dataLines( dataText( "crossings.txt" ) ) )
            {
                const std::vector<std::string> f = splitLine( line, '|' );
                std::vector<std::string>       words;
                if ( f.size() == 2 )
                    for ( const std::string &w : splitLine( f[0], ' ' ) )
                        if ( !w.empty() ) words.push_back( w );
                auto find = []( const char *const *list, size_t n, const std::string &word )
                {
                    for ( size_t i = 0; i < n; ++i )
                        if ( word == list[i] ) return static_cast<int>( i );
                    return -1;
                };
                const int kind = words.size() >= 3 ? find( kinds, std::size( kinds ), words[0] ) : -1;
                const int sign = words.size() >= 3 ? find( signs, std::size( signs ), words[1] ) : -1;
                const int deck = words.size() >= 3 ? find( decks, std::size( decks ), words[2] ) : -1;
                if ( kind < 0 || sign < 0 || deck < 0 || words.size() > 4 ||
                     ( words.size() == 4 && words[3] != "yellow" ) )
                {
                    ++g_gateErrors;
                    continue;
                }
                GateStyle g;
                g.m_kind = static_cast<GateKindE>( kind );
                g.m_sign = static_cast<GateSignE>( sign );
                g.m_deck = static_cast<GateDeckE>( deck );
                g.m_yellow = words.size() == 4;
                if ( !parseWhere( f[1], g.m_where, "crossings.txt", line ) ) ++g_gateErrors;
                out.push_back( std::move( g ) );
            }
            return out;
        } );
}

int gateErrors()
{
    gateStyles();
    return g_gateErrors;
}

int gateStyleOf( const BiomeDef &place )
{
    if ( !place.m_country ) return -1;
    const auto &styles = gateStyles();
    int         best = 0, out = -1;
    for ( size_t i = 0; i < styles.size(); ++i )
    {
        const int rank = whereRank( styles[i].m_where, place.m_is );
        if ( rank <= 0 || rank < best ) continue;
        best = rank;
        out = static_cast<int>( i );
    }
    return out;
}

bool gateStageWants( const Track &track, int stage )
{
    if ( stage < 0 ) return false;
    const BiomeDef &place = biomeDef( track.stageBiome( stage ) );
    if ( !place.m_country || !openLand( place ) || mayClimbHairpins( place ) || place.m_humps > 0 ) return false;
    if ( !hasRailway( place.m_country ) ) return false;
    const auto &lines = trainLines();
    const bool  runs = std::any_of( lines.begin(), lines.end(),
                                    [&]( const TrainLine &t ) { return trainRunsIn( t, place ); } );
    // Only about one stage in three has a place that suits: every stage with a line asks (nine in ten), of the others
    // every second one, which makes one in three and one in six.
    return stageHash( track, stage ) % 10 < ( runs ? 9u : 5u );
}

void noteLevelCrossing( const Track &track, std::vector<LevelCrossing> &crossings )
{
    const long j = track.endIndex() - 1 - GateAhead;
    if ( j < 120 ) return;
    const int stage = track.stageAt( static_cast<double>( j ) * SegmentLength );
    if ( !crossings.empty() && crossings.back().m_stage >= stage ) return;
    // Clear of the stage's beginning and of the fork at its end: the first place that suits from a point by the seed on.
    const long first = track.stageSegment( stage ) + 240;
    const long span = static_cast<long>( track.stageLength( stage ) / SegmentLength ) - 240 - 760;
    if ( span <= 0 || j >= first + span ) return;
    const uint64_t h = stageHash( track, stage );
    if ( j < first + static_cast<long>( h % static_cast<uint64_t>( span / 3 + 1 ) ) ) return;
    // (Asked at every segment of the window: the stage's answer is kept.)
    thread_local uint64_t askedHash = 0;
    thread_local int      askedPlace = -1;
    thread_local bool     askedWants = false;
    if ( const int where = static_cast<int>( track.stageBiome( stage ) ); h != askedHash || where != askedPlace )
    {
        askedHash = h;
        askedPlace = where;
        askedWants = gateStageWants( track, stage );
    }
    if ( !askedWants || !spotSuits( track, j, stage ) ) return;
    const Segment  &seg = track.segment( j );
    const BiomeDef &place = biomeDef( static_cast<BiomeE>( seg.m_blend < 0.5f ? seg.m_biome : seg.m_biomeTo ) );
    const int       style = gateStyleOf( place );
    std::vector<int> fit = fitting( place );
    if ( style < 0 || fit.empty() ) return;
    const auto &lines = trainLines();
    if ( std::any_of( fit.begin(), fit.end(), [&]( int i ) { return !lines[static_cast<size_t>( i )].m_freight; } ) )
        std::erase_if( fit, [&]( int i ) { return lines[static_cast<size_t>( i )].m_freight; } );
    LevelCrossing c;
    c.m_hash = hash64( h ^ 0xC405u );
    c.m_s = static_cast<double>( j ) * SegmentLength + 2.5;
    c.m_stage = stage;
    c.m_style = style;
    c.m_line = fit[c.m_hash % fit.size()];
    // 90 degrees down to about 63, mostly near a right angle.
    c.m_slope = static_cast<float>( static_cast<int>( ( c.m_hash >> 8 ) % 101 ) - 50 ) * 0.01f;
    c.m_reach = 200.0f + static_cast<float>( ( c.m_hash >> 20 ) % 80 );
    c.m_from = ( c.m_hash >> 30 ) & 1 ? 1 : -1;
    c.m_double = !lines[static_cast<size_t>( c.m_line )].m_single && ( c.m_hash >> 33 ) % 3 == 0;
    c.m_halfWidth = seg.m_halfWidth;
    c.m_left = countryInfo( place.m_country ).m_left;
    crossings.push_back( c );
}

float gateGap( const LevelCrossing &c )
{
    // Far enough that the arm, square to the road, clears the track that runs at a slant.
    return ( c.m_double ? 6.0f : 4.2f ) + ( c.m_halfWidth + RumbleWidth + 0.5f ) * std::abs( c.m_slope );
}

std::vector<GateArm> gateArms( const LevelCrossing &c )
{
    std::vector<GateArm> out;
    const GateKindE      kind = gateStyles()[static_cast<size_t>( c.m_style )].m_kind;
    if ( kind == GateKindE::LIGHTS || kind == GateKindE::CROSSBUCK || kind == GateKindE::STOP ) return out;
    const bool  half = kind == GateKindE::HALF || kind == GateKindE::BARRIER;
    const float outer = c.m_halfWidth + RumbleWidth + 0.5f;
    for ( int end : { -1, 1 } )
    {
        // The side of those who come at this end.
        const float side = ( end < 0 ) == c.m_left ? -1.0f : 1.0f;
        GateArm     a;
        a.m_end = end;
        a.m_s = c.m_s + static_cast<double>( end * gateGap( c ) );
        a.m_pivot = side * outer;
        a.m_tip = half ? side * 0.15f : -side * ( c.m_halfWidth + 0.2f );
        out.push_back( a );
    }
    return out;
}

float gateLevel( const LevelCrossing &c, double s, float near, float far )
{
    const float lo = std::min( near, far ), hi = std::max( near, far );
    if ( lo > c.m_reach + 30.0f || hi < -c.m_reach - 30.0f ) return 0.0f;
    const float a = clampf( lo, -c.m_reach, c.m_reach ) * c.m_slope, b = clampf( hi, -c.m_reach, c.m_reach ) * c.m_slope;
    const float ds = static_cast<float>( s - c.m_s );
    const float off = std::max( { 0.0f, std::min( a, b ) - ds, ds - std::max( a, b ) } );
    return 1.0f - smoothstepf( 12.0f, 40.0f, off );
}

bool gateTakes( const LevelCrossing &c, double s, float lateral, float reach )
{
    const float ds = static_cast<float>( s - c.m_s );
    if ( std::abs( ds ) > 260.0f ) return false;
    // By the road, a clear view of the track and of the barriers.
    if ( std::abs( ds ) < 32.0f && std::abs( lateral ) - reach < c.m_halfWidth + 16.0f ) return true;
    if ( std::abs( lateral ) > c.m_reach + 45.0f ) return false;
    const float off = std::abs( ds - lateral * c.m_slope ) / std::sqrt( 1.0f + c.m_slope * c.m_slope );
    // The mound at either end is wider than the track.
    const float half = std::abs( lateral ) > c.m_reach - 10.0f ? 18.0f : c.m_double ? 9.0f : 7.0f;
    return off < half + reach;
}

Vec3d gatePoint( const Track &track, const LevelCrossing &c, float lateral, double along, float h )
{
    const double     s = c.m_s + static_cast<double>( lateral * c.m_slope ) + along;
    const TrackFrame f = track.frameAt( s );
    const Segment   &seg = track.segment( static_cast<long>( s / SegmentLength ) );
    const float      wide = seg.m_halfWidth + RumbleWidth;
    const float      banked = clampf( lateral, -wide, wide );
    Vec3d            p = track.pointAt( s, lateral, 0.0f );
    p.m_y += static_cast<double>( ( lateral - banked ) * std::tan( f.m_bank ) + h );
    return p;
}

void gateQueue( const GateHold &hold, const std::vector<TrafficCar> &cars, std::vector<float> &room )
{
    room.assign( cars.size(), 1e9f );
    if ( !hold.m_on ) return;
    struct Waiting
    {
        float  m_room;   // to the stop line
        size_t m_i;
    };
    std::vector<Waiting> waiting;
    for ( size_t i = 0; i < cars.size(); ++i )
    {
        const TrafficCar &c = cars[i];
        if ( c.m_animal || c.m_swim || c.m_gone || c.m_pack != 0 || c.m_state != WreckE::DRIVES ) continue;
        const double dir = c.m_oncoming ? -1.0 : 1.0;
        const float  r = static_cast<float>( ( hold.m_s - c.m_s ) * dir ) - hold.m_gap - 0.5f * c.m_length;
        // Past the line, or too fast to stop before it: on and off the rails.
        if ( r < -1.0f || r > 300.0f || c.m_speed * c.m_speed > 16.0f * std::max( 0.0f, r ) + 4.0f ) continue;
        waiting.push_back( { r, i } );
    }
    std::sort( waiting.begin(), waiting.end(),
               []( const Waiting &a, const Waiting &b ) { return a.m_room < b.m_room; } );
    for ( size_t k = 0; k < waiting.size(); ++k )
    {
        const TrafficCar &c = cars[waiting[k].m_i];
        float             r = waiting[k].m_room;
        // Behind the last of those before it in its lane (a swarm stands side by side).
        for ( size_t p = 0; p < k; ++p )
        {
            const TrafficCar &o = cars[waiting[p].m_i];
            if ( o.m_oncoming != c.m_oncoming || o.m_lane != c.m_lane || ( o.m_swarm && c.m_swarm ) ) continue;
            const float theirs = room[waiting[p].m_i];
            const float behind = waiting[k].m_room - waiting[p].m_room + theirs - 0.5f * ( c.m_length + o.m_length ) - 1.5f;
            r = std::min( r, behind );
        }
        room[waiting[k].m_i] = std::max( 0.0f, r );
    }
}

void GateRun::reset()
{
    const int forced = m_forced;
    *this = GateRun{};
    m_forced = forced;
}

float GateRun::length() const
{
    const TrainLine &t = trainLines()[static_cast<size_t>( m_at.m_line )];
    return static_cast<float>( CoachLength ) * static_cast<float>( std::min( t.m_coaches, GateMostCoaches ) + 1 );
}

float GateRun::speedOfTrain() const
{
    return clampf( 0.7f * trainLines()[static_cast<size_t>( m_at.m_line )].m_speed, 22.0f, 34.0f );
}

float GateRun::riseAt() const
{
    if ( m_how == GateHowE::PASSED ) return 1.0f;
    return GateTrainAt + ( length() + 2.0f * halfRoad() ) / speedOfTrain() + 0.3f;
}

float GateRun::stretch() const
{
    return std::sqrt( 1.0f + m_at.m_slope * m_at.m_slope );
}

float GateRun::halfRoad() const
{
    return ( m_at.m_halfWidth + 1.5f ) * stretch();
}

float GateRun::down() const
{
    if ( !m_near || m_t < 0.0f || m_how == GateHowE::OPEN ) return 0.0f;
    const float fall = m_how == GateHowE::PASSED ? 1.0f : clampf( ( m_t - GateFallFrom ) / GateFallTime, 0.0f, 1.0f );
    return fall * ( 1.0f - clampf( ( m_t - riseAt() ) / GateRiseTime, 0.0f, 1.0f ) );
}

bool GateRun::lamps() const
{
    return m_near && m_t >= 0.0f && m_how != GateHowE::OPEN && m_t < riseAt() + GateRiseTime * 0.75f;
}

bool GateRun::closed() const
{
    return m_near && m_t >= 0.0f && m_how != GateHowE::OPEN && m_t < riseAt() + GateRiseTime * 0.5f;
}

float GateRun::nose() const
{
    const float half = halfRoad();
    if ( m_how == GateHowE::PASSED ) return half + length() + 4.0f + m_t * speedOfTrain();
    return ( m_t - GateTrainAt ) * speedOfTrain() - half;
}

void GateRun::cars( std::vector<GateCar> &out ) const
{
    out.clear();
    if ( !m_near || m_t < 0.0f || m_how == GateHowE::OPEN ) return;
    const TrainLine &t = trainLines()[static_cast<size_t>( m_at.m_line )];
    const int        coaches = std::min( t.m_coaches, GateMostCoaches );
    for ( int k = 0; k <= coaches; ++k )
    {
        const float u = nose() - ( static_cast<float>( k ) + 0.5f ) * CoachLength;
        // (Further into a mound than half its length it is inside.)
        if ( std::abs( u / stretch() ) > m_at.m_reach + 0.4f * CoachLength ) continue;
        const bool last = k > 0 && k == coaches && !t.m_engine;
        GateCar    car;
        car.m_lateral = u / stretch() * static_cast<float>( m_at.m_from );
        car.m_part = k == 0 || last ? 0 : 1;
        car.m_turned = last;
        out.push_back( car );
    }
}

GateHold GateRun::hold() const
{
    GateHold h;
    h.m_on = closed();
    if ( m_near )
    {
        h.m_s = m_at.m_s;
        h.m_gap = gateGap( m_at );
        const float road = halfRoad();
        h.m_train = h.m_on && m_how == GateHowE::CLOSE && nose() > -road && nose() - length() < road;
    }
    return h;
}

float GateRun::stopSpeed( double s ) const
{
    if ( !closed() ) return -1.0f;
    const float room = static_cast<float>( m_at.m_s - s ) - gateGap( m_at ) - 3.0f;
    if ( room < -1.0f ) return -1.0f;
    return std::sqrt( 2.0f * 7.0f * std::max( 0.0f, room - 2.0f ) );
}

void GateRun::update( float dt, const Track &track, double s, float x, float speed, float halfLen, float halfWid,
                      bool live, GateEvents &ev )
{
    ev = GateEvents{};
    const double before = m_lastS;
    m_lastS = s;
    // The next crossing, or the one just passed.
    if ( !m_near || s > m_at.m_s + 260.0 || s < m_at.m_s - 700.0 )
    {
        m_near = false;
        if ( const LevelCrossing *c = track.levelNear( s + 220.0, 480.0 ) )
        {
            m_at = *c;
            m_near = true;
            m_how = GateHowE::OPEN;
            m_t = -1.0f;
            m_broken[0] = m_broken[1] = m_struck = false;
            m_credit = 0.0f;
        }
        if ( !m_near ) return;
    }
    const float ahead = static_cast<float>( m_at.m_s - s );
    if ( m_t < 0.0f )
    {
        if ( !live || ahead > GateTrigger || ahead < GateLatest || speed <= 0.0f ) return;
        const uint64_t roll = hash64( track.seed() * 4241 + m_at.m_hash ) % 100;
        m_how = roll < 55 ? GateHowE::OPEN : roll < 80 ? GateHowE::PASSED : GateHowE::CLOSE;
        if ( m_forced >= 0 ) m_how = static_cast<GateHowE>( m_forced );
        m_t = 0.0f;
        m_bellIn = 0.0f;
        ev.m_warn = m_how == GateHowE::CLOSE;
        return;
    }
    const float was = m_t;
    m_t += dt;
    if ( m_how == GateHowE::OPEN ) return;
    const GateKindE kind = gateStyles()[static_cast<size_t>( m_at.m_style )].m_kind;
    ev.m_near = 1.0f - clampf( std::abs( ahead ) / 420.0f, 0.0f, 1.0f );
    ev.m_pan = clampf( static_cast<float>( -m_at.m_from ) * 0.6f, -1.0f, 1.0f );
    if ( lamps() && kind != GateKindE::CROSSBUCK && kind != GateKindE::STOP && ( m_bellIn -= dt ) <= 0.0f )
    {
        m_bellIn = 0.55f;
        ev.m_bell = ev.m_near > 0.0f;
    }
    if ( m_how == GateHowE::CLOSE )
    {
        ev.m_horn = was < GateFallFrom + 1.0f && m_t >= GateFallFrom + 1.0f;
        ev.m_rush = was < GateTrainAt && m_t >= GateTrainAt && ev.m_near > 0.6f;
    }
    // A barrier in the way breaks off.
    const float level = down();
    for ( const GateArm &a : gateArms( m_at ) )
    {
        bool &broken = m_broken[a.m_end < 0 ? 0 : 1];
        if ( broken || level < 0.6f || ( before < a.m_s ) == ( s < a.m_s ) || std::abs( s - before ) > 20.0 ) continue;
        if ( x + halfWid < std::min( a.m_pivot, a.m_tip ) || x - halfWid > std::max( a.m_pivot, a.m_tip ) ) continue;
        broken = true;
        ev.m_broke = true;
    }
    // The train itself.
    const float middle = m_at.m_slope * x;
    const float apart = std::abs( static_cast<float>( s - m_at.m_s ) - middle ) / stretch();
    const float u = x * stretch() * static_cast<float>( m_at.m_from ), tip = nose();
    if ( !m_struck && apart < ( m_at.m_double ? 3.4f : 1.5f ) + halfLen && u < tip + halfWid &&
         u > tip - length() - halfWid )
    {
        m_struck = true;
        ev.m_hit = true;
        m_credit = 0.0f;
    }
    // Slipped through while the barrier came down, or after it should have and before the train did.
    if ( m_how == GateHowE::CLOSE && !m_struck && !m_broken[0] && before < m_at.m_s && s >= m_at.m_s &&
         m_t >= GateFallFrom && m_t < GateTrainAt )
        ev.m_just = true;
    // Standing in front of it costs no time.
    const float room = static_cast<float>( m_at.m_s - s ) - gateGap( m_at );
    if ( closed() && !m_struck && room > -1.0f && room < 80.0f && std::abs( speed ) < 30.0f / 3.6f ) m_credit += dt;
    if ( !closed() && m_credit > 0.0f )
    {
        if ( m_credit >= 0.5f ) ev.m_credit = m_credit;
        m_credit = 0.0f;
    }
}

}   // namespace sunstreak
