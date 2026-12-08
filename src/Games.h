/**
 * @file Games.h
 * @brief The games beside the villages are played: where the baker (Life.cpp, World.cpp) laid a patch for football,
 *        cricket, baseball, basketball, hurling, sepak takraw or ice hockey, the players run about on it with the
 *        walking figures of the pedestrian system (legs and arms swing): they jog, sprint a few metres, stop, turn, and
 *        stay inside the patch; on ice they glide. A ball moves between the players (football, basketball, hurling, takraw,
 *        ice hockey) or flies now and then (cricket, baseball). What must stand (the goalkeepers, the batter, the
 *        bowler, the umpire, the goals, the wickets, the hoops, the net) stays baked in the chunk.
 *
 * Only the games near the car exist (about 250 m ahead to 60 m behind), at most 16 players at once over all of them,
 * none at night or in a storm (as the baked people of the scenes: lifeVisible) and none with the setting PEDESTRIANS OFF.
 * A game starts from the scene's own seed. Nothing here is solid and nobody leaves the patch, which lies beyond the
 * shoulder. The rules are pure functions (playClamp, playNextLeg, playerStep, playBallStep) that a test runs without a
 * window.
 *
 * @author Rene Weller
 */
#pragma once

#include "MathUtil.h"
#include "People.h"

#include <cstdint>
#include <deque>
#include <map>
#include <vector>

namespace sunstreak
{

struct Chunk;

/** @brief The games whose players run about. */
enum class PlayKindE : uint8_t
{
    FOOTBALL,      ///< football between two goals
    CRICKET,       ///< the fielders of a cricket match
    BASEBALL,      ///< the fielders of a baseball game
    BASKETBALL,    ///< basketball on a court
    HURLING,       ///< hurling or Gaelic football
    TAKRAW,        ///< sepak takraw over a net
    ICE_HOCKEY,    ///< ice hockey on a pond (the players glide)
};

constexpr double PlayAhead = 250.0;       ///< metres ahead of the car that a game's players exist
constexpr double PlayBehind = 60.0;       ///< and behind it
constexpr double PlayKeep = 275.0;        ///< a game that exists is kept up to here ahead (it does not flicker at the edge)
constexpr size_t PlayMax = 16;            ///< players at once over all games
constexpr size_t PlayPerGame = 8;         ///< players of one game at most

/** @brief A rectangle beside the road, in the road's own coordinates. */
struct PlayField
{
    double m_s0 = 0.0;     ///< where it begins along the road
    double m_s1 = 0.0;     ///< where it ends
    float  m_x0 = 0.0f;    ///< its lesser lateral offset (signed)
    float  m_x1 = 0.0f;    ///< its greater one
};

/** @brief One player as the baker leaves him: his look and where he starts. */
struct PlayerSpec
{
    Look      m_look;             ///< the look (the kit's colours)
    float     m_scale = 1.0f;     ///< his height
    double    m_s = 0.0;          ///< where he starts along the road
    float     m_x = 0.0f;         ///< and across it
    float     m_yaw = 0.0f;       ///< the way he faces (rad, positive right of the road's direction)
    bool      m_zoned = false;    ///< he keeps to a part of the patch (takraw: his own side of the net)
    PlayField m_zone;             ///< that part
};

/** @brief How the ball of a game moves. */
enum class PlayBallE : uint8_t
{
    NONE,   ///< no ball
    PASS,   ///< it goes from player to player and is carried between
    LOB,    ///< it flies from one point to another now and then and is out of sight in between
};

/** @brief The ball of a game. */
struct PlayBallSpec
{
    PlayBallE m_mode = PlayBallE::NONE;   ///< how it moves
    Color     m_color{ 240, 240, 236, 255 };   ///< its colour
    float     m_radius = 0.1f;            ///< its radius (m)
    bool      m_flat = false;             ///< a puck: flat
    double    m_aS = 0.0;                 ///< LOB: where it starts (along the road)
    float     m_aX = 0.0f;                ///< and across
    double    m_bS = 0.0;                 ///< LOB: where it lands
    float     m_bX = 0.0f;                ///< and across
    float     m_h0 = 1.8f;                ///< LOB: its height at the start
    float     m_h1 = 0.8f;                ///< and at the end
    float     m_arc = 0.8f;               ///< LOB: how much higher than the straight line it flies in the middle
    float     m_time = 0.8f;              ///< LOB: seconds in the air
};

/** @brief A patch for a game as the baker records it in a chunk. */
struct PlayPatch
{
    long                    m_chunk = 0;                  ///< the chunk it lies in (the world sets it)
    PlayKindE               m_kind = PlayKindE::FOOTBALL;   ///< the game
    uint64_t                m_seed = 1;                   ///< what varies (the scene's own seed)
    PlayField               m_field;                      ///< where the players may be
    float                   m_edge = 0.0f;                ///< the lateral offset of the shoulder's outer edge there (unsigned)
    float                   m_lift[4] = { 0, 0, 0, 0 };   ///< the ground's height over the road's plane at (s0, x0), (s1, x0), (s0, x1), (s1, x1)
    std::vector<PlayerSpec> m_players;                    ///< the players who run about
    PlayBallSpec            m_ball;                       ///< the ball
};

/** @brief What a player is doing. */
enum class PlayStateE : uint8_t
{
    STAND,    ///< standing
    TURN,     ///< turning to where he goes next
    JOG,      ///< jogging
    SPRINT,   ///< sprinting a few metres
    GLIDE,    ///< gliding on the ice
};

/** @brief One player on the patch. */
struct Player
{
    Look       m_look;                           ///< his look
    float      m_scale = 1.0f;                   ///< his height
    double     m_s = 0.0;                        ///< along the road
    float      m_x = 0.0f;                       ///< lateral offset
    float      m_yaw = 0.0f;                     ///< the way he faces (rad, positive right)
    float      m_yawTo = 0.0f;                   ///< the way he turns to
    PlayStateE m_state = PlayStateE::STAND;      ///< what he does
    PlayStateE m_gait = PlayStateE::JOG;         ///< how he goes on his next leg
    double     m_toS = 0.0;                      ///< where the leg ends
    float      m_toX = 0.0f;                     ///< and across
    float      m_speed = 2.5f;                   ///< m/s on this leg
    float      m_pause = 0.5f;                   ///< seconds he stands after it
    float      m_timer = 0.0f;                   ///< seconds left standing
    float      m_phase = 0.0f;                   ///< the stride (rad)
    float      m_stride = 0.0f;                  ///< how far the limbs swing now (rad)
    uint32_t   m_step = 0;                       ///< legs he has run (the next one's number)
    uint64_t   m_seed = 1;                       ///< his number
    PlayField  m_zone;                           ///< where he may be (the patch, or the part he keeps to)
};

/** @brief Where a player goes next. */
struct PlayLeg
{
    double     m_s = 0.0;                      ///< to here along the road
    float      m_x = 0.0f;                     ///< and across
    float      m_speed = 2.5f;                 ///< m/s
    float      m_pause = 0.5f;                 ///< seconds he stands there
    PlayStateE m_gait = PlayStateE::JOG;       ///< JOG, SPRINT or GLIDE
};

/** @brief The ball in play. */
struct PlayBall
{
    bool     m_shown = false;      ///< in sight
    double   m_s = 0.0;            ///< where it is along the road
    float    m_x = 0.0f;           ///< and across
    float    m_h = 0.0f;           ///< its height over the ground
    int      m_holder = 0;         ///< the player who carries it (PASS; -1 while it flies)
    int      m_to = 0;             ///< the player it flies to
    float    m_t = 0.0f;           ///< seconds in the air so far
    float    m_dur = 1.0f;         ///< and the whole flight
    float    m_timer = 1.0f;       ///< seconds until the next pass (or throw)
    double   m_fromS = 0.0;        ///< where the flight started
    float    m_fromX = 0.0f;       ///< and across
    float    m_fromH = 0.0f;       ///< and its height
    float    m_arc = 0.0f;         ///< how high above the straight line the flight goes
    uint32_t m_step = 0;           ///< throws so far
};

/** @brief A game that is being played. */
struct PlayGame
{
    PlayPatch           m_patch;     ///< the patch
    std::vector<Player> m_players;   ///< who plays
    PlayBall            m_ball;      ///< the ball
    float               m_time = 0.0f;   ///< seconds since it began
};

/**
 * @brief Pulls a point into a field, inside a margin.
 * @param[in]     f       the field
 * @param[in,out] s       along the road
 * @param[in,out] x       across it
 * @param[in]     margin  metres to keep from the edge (a field smaller than two margins gives its middle)
 */
void playClamp( const PlayField &f, double &s, float &x, float margin );

/**
 * @brief Whether a point lies inside a field.
 * @param[in] f  the field
 * @param[in] s  along the road
 * @param[in] x  across it
 * @return true if it does
 */
bool playInside( const PlayField &f, double s, float x );

/**
 * @brief The ground's height over the road's plane at a point of a patch (bilinear between its four corners).
 * @param[in] patch  the patch
 * @param[in] s      along the road
 * @param[in] x      across it
 * @return the lift
 */
float playLift( const PlayPatch &patch, double s, float x );

/**
 * @brief Where a player goes next: a jog of some metres, now and then a sprint, on ice a long glide, sometimes nowhere.
 *        The same arguments give the same leg.
 * @param[in] kind  the game
 * @param[in] zone  where he may go
 * @param[in] seed  his number
 * @param[in] step  the leg's number
 * @param[in] s     where he is along the road
 * @param[in] x     and across
 * @return the leg (its end lies inside the zone)
 */
PlayLeg playNextLeg( PlayKindE kind, const PlayField &zone, uint64_t seed, uint32_t step, double s, float x );

/**
 * @brief Sets a player up from what the baker left: standing where he was, for a moment, differently from the others.
 * @param[out] p     the player
 * @param[in]  spec  what the baker left
 * @param[in]  field the patch's field
 * @param[in]  seed  his number
 */
void playerInit( Player &p, const PlayerSpec &spec, const PlayField &field, uint64_t seed );

/**
 * @brief Moves a player one step: he stands, turns, runs his leg, stops. He never leaves his zone.
 * @param[in,out] p     the player
 * @param[in]     kind  the game
 * @param[in]     dt    the step in seconds
 */
void playerStep( Player &p, PlayKindE kind, float dt );

/**
 * @brief Moves the ball one step.
 * @param[in,out] b        the ball
 * @param[in]     spec     how it moves
 * @param[in]     kind     the game
 * @param[in]     players  who plays
 * @param[in]     seed     the game's seed
 * @param[in]     dt       the step in seconds
 */
void playBallStep( PlayBall &b, const PlayBallSpec &spec, PlayKindE kind, const std::vector<Player> &players,
                   uint64_t seed, float dt );

/** @brief The games near the car. */
class Players
{
public:
    /**
     * @brief Clears everything (a new run, a crossing).
     * @param[in] seed  the run's seed
     */
    void reset( uint64_t seed );

    /**
     * @brief Takes the games of the chunks the world holds, forgets those of chunks that are gone.
     * @param[in] chunks  the world's chunks
     */
    void sync( const std::deque<Chunk> &chunks );

    /**
     * @brief Adds the patches of one chunk (a test places them by hand).
     * @param[in] index    the chunk's number
     * @param[in] patches  its patches
     */
    void add( long index, const std::vector<PlayPatch> &patches );

    /**
     * @brief Starts the games that come near, ends those that are far, moves the players and the balls.
     * @param[in] dt        the step in seconds
     * @param[in] carS      the car's distance
     * @param[in] presence  lifePresence(): 0 none (night, a storm, PEDESTRIANS OFF) .. 1
     */
    void update( float dt, double carS, float presence );

    /**
     * @brief How many players there are now.
     * @return the number
     */
    size_t count() const;

    std::vector<PlayGame> m_games;   ///< the games that are being played

private:
    std::map<long, std::vector<PlayPatch>> m_known;   ///< the patches of the chunks taken, by chunk
    uint64_t                               m_seed = 1;   ///< the run's seed
};

}   // namespace sunstreak
