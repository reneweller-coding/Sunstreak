/**
 * @file Games.cpp
 * @brief The games beside the villages are played (see Games.h).
 * @author Rene Weller
 */
#include "Games.h"

#include "Life.h"
#include "Rng.h"
#include "World.h"

#include <algorithm>
#include <cmath>

namespace sunstreak
{

namespace
{

constexpr float HalfTurn = 3.14159265f;      ///< half a turn in radians
constexpr float EdgeMargin = 0.8f;           ///< metres a player keeps from the edge of his zone
constexpr float StrideRate = 4.5f;           ///< radians of stride per metre run (as the walkers of Pedestrians.cpp)

/** @brief How the players of a game move. */
struct GaitInfo
{
    float      m_jogLo;        ///< the slowest jog (m/s)
    float      m_jogHi;        ///< the fastest
    float      m_legLo;        ///< the shortest leg (m)
    float      m_legHi;        ///< the longest
    float      m_sprint;       ///< the chance that a leg is a sprint
    float      m_sprintLo;     ///< the slowest sprint (m/s)
    float      m_sprintHi;     ///< the fastest
    float      m_sprintLeg;    ///< how far at most a sprint goes (m)
    float      m_pauseLo;      ///< the shortest stand after a leg (s)
    float      m_pauseHi;      ///< the longest
    float      m_idle;         ///< the chance of a leg that goes nowhere
    float      m_anywhere;     ///< the chance that a leg ends anywhere in the zone
    float      m_turn;         ///< how fast he turns (rad/s)
    PlayStateE m_gait;         ///< JOG or GLIDE
};

/**
 * @brief How the players of a game move.
 * @param[in] kind  the game
 * @return the figures
 */
GaitInfo gaitOf( PlayKindE kind )
{
    switch ( kind )
    {
    case PlayKindE::FOOTBALL: return { 2.2f, 3.4f, 4.0f, 12.0f, 0.25f, 5.0f, 6.0f, 8.0f, 0.2f, 1.6f, 0.1f, 0.45f, 7.0f, PlayStateE::JOG };
    case PlayKindE::HURLING: return { 2.2f, 3.4f, 4.0f, 12.0f, 0.25f, 5.0f, 6.0f, 8.0f, 0.2f, 1.6f, 0.1f, 0.45f, 7.0f, PlayStateE::JOG };
    case PlayKindE::BASKETBALL: return { 2.4f, 3.4f, 2.0f, 6.0f, 0.25f, 4.2f, 5.4f, 4.0f, 0.2f, 1.4f, 0.1f, 0.5f, 7.0f, PlayStateE::JOG };
    case PlayKindE::TAKRAW: return { 1.5f, 2.2f, 0.8f, 2.5f, 0.15f, 3.0f, 3.8f, 2.0f, 0.4f, 1.8f, 0.2f, 0.4f, 6.0f, PlayStateE::JOG };
    case PlayKindE::CRICKET: return { 1.6f, 2.6f, 1.5f, 5.0f, 0.08f, 4.0f, 4.8f, 6.0f, 1.0f, 4.0f, 0.3f, 0.3f, 5.0f, PlayStateE::JOG };
    case PlayKindE::BASEBALL: return { 1.6f, 2.6f, 1.5f, 5.0f, 0.08f, 4.0f, 4.8f, 6.0f, 1.0f, 4.0f, 0.3f, 0.3f, 5.0f, PlayStateE::JOG };
    case PlayKindE::ICE_HOCKEY: return { 3.0f, 5.5f, 6.0f, 14.0f, 0.0f, 3.0f, 5.5f, 6.0f, 0.0f, 0.5f, 0.05f, 0.6f, 3.5f, PlayStateE::GLIDE };
    }
    return { 2.0f, 3.0f, 3.0f, 8.0f, 0.2f, 4.0f, 5.0f, 5.0f, 0.3f, 1.5f, 0.1f, 0.4f, 6.0f, PlayStateE::JOG };
}

/**
 * @brief An angle brought into -pi..pi.
 * @param[in] a  the angle
 * @return it
 */
float wrapAngle( float a )
{
    while ( a > HalfTurn ) a -= Tau;
    while ( a < -HalfTurn ) a += Tau;
    return a;
}

/**
 * @brief A random number of a player's leg.
 * @param[in] seed  the player's number
 * @param[in] step  the leg's number
 * @param[in] n     which of its numbers
 * @return 0..1
 */
float legRnd( uint64_t seed, uint32_t step, uint64_t n )
{
    return hashFloat( hash64( seed ) ^ ( static_cast<uint64_t>( step ) * 0x9E3779B97F4A7C15ull ), n );
}

/**
 * @brief How far the limbs swing at a speed.
 * @param[in] v      m/s
 * @param[in] sprint true for a sprint
 * @return the angle (rad)
 */
float strideAt( float v, bool sprint )
{
    return clampf( 0.1f + 0.14f * v, 0.25f, sprint ? 0.9f : 0.7f );
}

/**
 * @brief Where a player carries the ball: in front of his feet.
 * @param[in]  p  the player
 * @param[out] s  along the road
 * @param[out] x  across it
 */
void ballBeside( const Player &p, double &s, float &x )
{
    s = p.m_s + static_cast<double>( std::cos( p.m_yaw ) * 0.5f * p.m_scale );
    x = p.m_x + std::sin( p.m_yaw ) * 0.5f * p.m_scale;
}

}   // namespace

void playClamp( const PlayField &f, double &s, float &x, float margin )
{
    const double mid = 0.5 * ( f.m_s0 + f.m_s1 );
    const double lo = f.m_s0 + static_cast<double>( margin ), hi = f.m_s1 - static_cast<double>( margin );
    s = lo > hi ? mid : std::clamp( s, lo, hi );
    const float xl = f.m_x0 + margin, xh = f.m_x1 - margin;
    x = xl > xh ? 0.5f * ( f.m_x0 + f.m_x1 ) : clampf( x, xl, xh );
}

bool playInside( const PlayField &f, double s, float x )
{
    return s >= f.m_s0 && s <= f.m_s1 && x >= f.m_x0 && x <= f.m_x1;
}

float playLift( const PlayPatch &patch, double s, float x )
{
    const PlayField &f = patch.m_field;
    const float      u = clampf( static_cast<float>( ( s - f.m_s0 ) / std::max( 0.01, f.m_s1 - f.m_s0 ) ), 0.0f, 1.0f );
    const float      v = clampf( ( x - f.m_x0 ) / std::max( 0.01f, f.m_x1 - f.m_x0 ), 0.0f, 1.0f );
    return lerpf( lerpf( patch.m_lift[0], patch.m_lift[1], u ), lerpf( patch.m_lift[2], patch.m_lift[3], u ), v );
}

PlayLeg playNextLeg( PlayKindE kind, const PlayField &zone, uint64_t seed, uint32_t step, double s, float x )
{
    const GaitInfo g = gaitOf( kind );
    auto           r = [&]( uint64_t n ) { return legRnd( seed, step, n ); };
    PlayLeg        leg;
    leg.m_s = s;
    leg.m_x = x;
    leg.m_gait = g.m_gait;
    leg.m_pause = g.m_pauseLo + ( g.m_pauseHi - g.m_pauseLo ) * r( 1 );
    if ( r( 2 ) < g.m_idle )
    {
        // He stays where he is a while.
        leg.m_speed = 0.0f;
        leg.m_pause = std::max( leg.m_pause, 1.0f ) + 1.5f * r( 3 );
        return leg;
    }
    const bool sprint = g.m_gait == PlayStateE::JOG && r( 4 ) < g.m_sprint;
    if ( sprint )
    {
        leg.m_gait = PlayStateE::SPRINT;
        leg.m_speed = g.m_sprintLo + ( g.m_sprintHi - g.m_sprintLo ) * r( 5 );
    }
    else
    {
        leg.m_speed = g.m_jogLo + ( g.m_jogHi - g.m_jogLo ) * r( 5 );
    }
    if ( r( 6 ) < g.m_anywhere && !sprint )
    {
        // Anywhere in the zone: across it to the other end.
        leg.m_s = zone.m_s0 + ( zone.m_s1 - zone.m_s0 ) * static_cast<double>( r( 7 ) );
        leg.m_x = zone.m_x0 + ( zone.m_x1 - zone.m_x0 ) * r( 8 );
    }
    else
    {
        const float a = Tau * r( 7 );
        float       len = g.m_legLo + ( g.m_legHi - g.m_legLo ) * r( 8 );
        if ( sprint ) len = std::min( len, g.m_sprintLeg ) * ( 0.5f + 0.5f * r( 9 ) );
        leg.m_s = s + static_cast<double>( std::cos( a ) * len );
        leg.m_x = x + std::sin( a ) * len;
    }
    playClamp( zone, leg.m_s, leg.m_x, EdgeMargin );
    return leg;
}

void playerInit( Player &p, const PlayerSpec &spec, const PlayField &field, uint64_t seed )
{
    p = Player{};
    p.m_look = spec.m_look;
    p.m_scale = spec.m_scale;
    p.m_s = spec.m_s;
    p.m_x = spec.m_x;
    p.m_yaw = p.m_yawTo = spec.m_yaw;
    p.m_seed = seed;
    p.m_zone = spec.m_zoned ? spec.m_zone : field;
    playClamp( p.m_zone, p.m_s, p.m_x, EdgeMargin );
    p.m_state = PlayStateE::STAND;
    p.m_timer = 0.2f + 1.6f * legRnd( seed, 0, 20 );
    p.m_phase = Tau * legRnd( seed, 0, 21 );
}

void playerStep( Player &p, PlayKindE kind, float dt )
{
    const GaitInfo g = gaitOf( kind );
    switch ( p.m_state )
    {
    case PlayStateE::STAND:
    {
        p.m_stride *= std::max( 0.0f, 1.0f - 8.0f * dt );
        p.m_timer -= dt;
        if ( p.m_timer > 0.0f ) break;
        const PlayLeg leg = playNextLeg( kind, p.m_zone, p.m_seed, p.m_step++, p.m_s, p.m_x );
        const double  ds = leg.m_s - p.m_s;
        const float   dx = leg.m_x - p.m_x;
        if ( leg.m_speed <= 0.0f || ds * ds + static_cast<double>( dx * dx ) < 0.25 )
        {
            p.m_timer = std::max( 0.3f, leg.m_pause );
            break;
        }
        p.m_toS = leg.m_s;
        p.m_toX = leg.m_x;
        p.m_speed = leg.m_speed;
        p.m_pause = leg.m_pause;
        p.m_gait = leg.m_gait;
        p.m_yawTo = std::atan2( dx, static_cast<float>( ds ) );
        p.m_state = PlayStateE::TURN;
        break;
    }
    case PlayStateE::TURN:
    {
        p.m_stride *= std::max( 0.0f, 1.0f - 8.0f * dt );
        const float turn = wrapAngle( p.m_yawTo - p.m_yaw );
        p.m_yaw = wrapAngle( p.m_yaw + clampf( turn, -g.m_turn * dt, g.m_turn * dt ) );
        if ( std::abs( wrapAngle( p.m_yawTo - p.m_yaw ) ) < 0.2f ) p.m_state = p.m_gait;
        break;
    }
    case PlayStateE::JOG:
    case PlayStateE::SPRINT:
    case PlayStateE::GLIDE:
    {
        const double ds = p.m_toS - p.m_s;
        const float  dx = p.m_toX - p.m_x;
        const float  dist = std::sqrt( static_cast<float>( ds * ds ) + dx * dx );
        // Skaters slow down towards the end of a glide.
        const float v = p.m_state == PlayStateE::GLIDE ? std::max( 1.2f, p.m_speed * std::min( 1.0f, dist / 3.0f ) ) : p.m_speed;
        const float run = v * dt;
        if ( run >= dist )
        {
            p.m_s = p.m_toS;
            p.m_x = p.m_toX;
            p.m_state = PlayStateE::STAND;
            p.m_timer = p.m_pause;
        }
        else
        {
            p.m_s += ds / static_cast<double>( dist ) * static_cast<double>( run );
            p.m_x += dx / dist * run;
            p.m_yawTo = std::atan2( dx, static_cast<float>( ds ) );
            const float turn = wrapAngle( p.m_yawTo - p.m_yaw );
            p.m_yaw = wrapAngle( p.m_yaw + clampf( turn, -g.m_turn * dt, g.m_turn * dt ) );
        }
        playClamp( p.m_zone, p.m_s, p.m_x, 0.0f );
        p.m_phase += run * StrideRate;
        p.m_stride = p.m_state == PlayStateE::GLIDE ? 0.18f * std::sin( 0.5f * p.m_phase )
                                                    : std::sin( p.m_phase ) * strideAt( v, p.m_state == PlayStateE::SPRINT );
        break;
    }
    }
}

void playBallStep( PlayBall &b, const PlayBallSpec &spec, PlayKindE kind, const std::vector<Player> &players, uint64_t seed,
                   float dt )
{
    auto r = [&]( uint64_t n ) { return legRnd( seed + 77, b.m_step, n ); };
    if ( spec.m_mode == PlayBallE::NONE ) return;
    if ( spec.m_mode == PlayBallE::LOB )
    {
        // It flies from one point to the other now and then (a bowled ball, a pitch), out of sight in between.
        if ( !b.m_shown )
        {
            b.m_timer -= dt;
            if ( b.m_timer > 0.0f ) return;
            b.m_shown = true;
            b.m_t = 0.0f;
        }
        b.m_t += dt;
        const float u = clampf( b.m_t / std::max( 0.1f, spec.m_time ), 0.0f, 1.0f );
        b.m_s = spec.m_aS + ( spec.m_bS - spec.m_aS ) * static_cast<double>( u );
        b.m_x = lerpf( spec.m_aX, spec.m_bX, u );
        b.m_h = lerpf( spec.m_h0, spec.m_h1, u ) + spec.m_arc * 4.0f * u * ( 1.0f - u );
        if ( b.m_t >= spec.m_time + 0.5f )
        {
            b.m_shown = false;
            ++b.m_step;
            b.m_timer = 5.0f + 4.0f * r( 1 );
        }
        return;
    }
    if ( players.empty() ) return;
    // A ball that goes from one player to the next: carried at his feet a while, then passed.
    float hold = 1.2f, speed = 8.0f, arc = 0.25f;
    switch ( kind )
    {
    case PlayKindE::BASKETBALL: hold = 1.0f; speed = 9.0f; arc = 0.8f; break;
    case PlayKindE::HURLING: hold = 1.0f; speed = 11.0f; arc = 1.4f; break;
    case PlayKindE::TAKRAW: hold = 0.3f; speed = 5.0f; arc = 1.6f; break;
    case PlayKindE::ICE_HOCKEY: hold = 0.9f; speed = 11.0f; arc = 0.0f; break;
    default: break;
    }
    const int n = static_cast<int>( players.size() );
    b.m_shown = true;
    if ( b.m_holder >= n ) b.m_holder = 0;
    if ( b.m_holder >= 0 )
    {
        const Player &h = players[static_cast<size_t>( b.m_holder )];
        ballBeside( h, b.m_s, b.m_x );
        b.m_h = spec.m_radius * ( spec.m_flat ? 0.5f : 1.0f );
        if ( kind == PlayKindE::BASKETBALL ) b.m_h += 0.55f * std::abs( std::sin( b.m_timer * 7.0f ) );
        if ( kind == PlayKindE::TAKRAW ) b.m_h = 0.45f;
        b.m_timer -= dt;
        if ( b.m_timer > 0.0f ) return;
        // To another player.
        int to = static_cast<int>( r( 2 ) * static_cast<float>( n ) ) % n;
        if ( to == b.m_holder ) to = ( to + 1 ) % n;
        b.m_to = to;
        b.m_fromS = b.m_s;
        b.m_fromX = b.m_x;
        b.m_fromH = b.m_h;
        b.m_t = 0.0f;
        const Player &t = players[static_cast<size_t>( to )];
        const double  ds = t.m_s - b.m_s;
        const float   dx = t.m_x - b.m_x;
        b.m_dur = clampf( std::sqrt( static_cast<float>( ds * ds ) + dx * dx ) / speed, 0.3f, 2.5f );
        b.m_arc = arc * ( 0.6f + 0.8f * r( 3 ) );
        b.m_holder = -1;
        return;
    }
    b.m_t += dt;
    const Player &t = players[static_cast<size_t>( b.m_to )];
    double        toS = 0.0;
    float         toX = 0.0f;
    ballBeside( t, toS, toX );
    const float u = clampf( b.m_t / b.m_dur, 0.0f, 1.0f );
    b.m_s = b.m_fromS + ( toS - b.m_fromS ) * static_cast<double>( u );
    b.m_x = lerpf( b.m_fromX, toX, u );
    b.m_h = lerpf( b.m_fromH, spec.m_radius * ( spec.m_flat ? 0.5f : 1.0f ), u ) + b.m_arc * 4.0f * u * ( 1.0f - u );
    if ( u >= 1.0f )
    {
        b.m_holder = b.m_to;
        ++b.m_step;
        b.m_timer = hold * ( 0.6f + 0.9f * r( 4 ) );
    }
}

void Players::reset( uint64_t seed )
{
    m_seed = seed;
    m_known.clear();
    m_games.clear();
}

void Players::sync( const std::deque<Chunk> &chunks )
{
    std::map<long, std::vector<PlayPatch>> now;
    auto add = []( std::map<long, std::vector<PlayPatch>> &to, long index, const std::vector<PlayPatch> &patches )
    {
        std::vector<PlayPatch> &list = to[index];
        list = patches;
        for ( PlayPatch &p : list ) p.m_chunk = index;
    };
    for ( const Chunk &c : chunks )
    {
        if ( c.m_games.empty() ) continue;
        const auto found = m_known.find( c.m_index );
        if ( found != m_known.end() )
            now.emplace( c.m_index, std::move( found->second ) );
        else
            add( now, c.m_index, c.m_games );
    }
    m_known.swap( now );
}

void Players::add( long index, const std::vector<PlayPatch> &patches )
{
    std::vector<PlayPatch> &list = m_known[index];
    list = patches;
    for ( PlayPatch &p : list ) p.m_chunk = index;
}

size_t Players::count() const
{
    size_t n = 0;
    for ( const PlayGame &g : m_games ) n += g.m_players.size();
    return n;
}

void Players::update( float dt, double carS, float presence )
{
    dt = clampf( dt, 0.0f, 0.1f );
    auto mid = []( const PlayPatch &p ) { return 0.5 * ( p.m_field.m_s0 + p.m_field.m_s1 ); };
    // The games that are over: out of sight, far, or their people are indoors.
    std::erase_if( m_games,
                   [&]( const PlayGame &g )
                   {
                       const double d = mid( g.m_patch ) - carS;
                       return m_known.find( g.m_patch.m_chunk ) == m_known.end() || presence <= 0.0f ||
                              !lifeVisible( g.m_patch.m_chunk, presence ) || d > PlayKeep || d < -PlayBehind - 30.0;
                   } );
    if ( presence > 0.0f )
    {
        // The games that come near, the nearest first, while the players are not too many.
        struct Candidate
        {
            const PlayPatch *m_patch;   // the patch
            double           m_d;       // how far it lies ahead
        };
        std::vector<Candidate> near;
        for ( const auto &[chunk, patches] : m_known )
        {
            if ( !lifeVisible( chunk, presence ) ) continue;
            for ( const PlayPatch &p : patches )
            {
                const double d = mid( p ) - carS;
                if ( d < -PlayBehind || d > PlayAhead ) continue;
                bool running = false;
                for ( const PlayGame &g : m_games )
                    running = running || ( g.m_patch.m_chunk == p.m_chunk && g.m_patch.m_seed == p.m_seed );
                if ( !running ) near.push_back( { &p, d } );
            }
        }
        std::sort( near.begin(), near.end(), []( const Candidate &a, const Candidate &b ) { return std::abs( a.m_d ) < std::abs( b.m_d ); } );
        size_t total = count();
        for ( const Candidate &c : near )
        {
            const size_t n = std::min( c.m_patch->m_players.size(), PlayPerGame );
            if ( n == 0 || total + n > PlayMax ) continue;
            PlayGame g;
            g.m_patch = *c.m_patch;
            for ( size_t i = 0; i < n; ++i )
            {
                Player p;
                playerInit( p, g.m_patch.m_players[i], g.m_patch.m_field, hash64( g.m_patch.m_seed * 131 + i + 1 ) );
                g.m_players.push_back( p );
            }
            g.m_ball.m_timer = 1.0f + 3.0f * hashFloat( g.m_patch.m_seed, 91 );
            g.m_ball.m_holder = 0;
            g.m_ball.m_shown = g.m_patch.m_ball.m_mode == PlayBallE::PASS;
            total += n;
            m_games.push_back( std::move( g ) );
        }
    }
    for ( PlayGame &g : m_games )
    {
        g.m_time += dt;
        for ( Player &p : g.m_players ) playerStep( p, g.m_patch.m_kind, dt );
        playBallStep( g.m_ball, g.m_patch.m_ball, g.m_patch.m_kind, g.m_players, g.m_patch.m_seed, dt );
    }
}

}   // namespace sunstreak
