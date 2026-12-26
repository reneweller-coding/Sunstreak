/**
 * @file Traffic.h
 * @brief Everything else on the road: traffic to overtake, roadworks cones to dodge.
 *
 * Traffic drives in lanes at its own pace, changes lanes around slower cars and closed lanes, and is spawned ahead
 * beyond the fog. Passing a car counts as an overtake; passing it close and fast is a near miss and fills the boost
 * tank. Cones fly when hit. Now and then an ambulance or a fire engine of the country comes along with its siren on,
 * from behind when the player is slower, else ahead: the traffic pulls over to let it through.
 *
 * With oncoming traffic on (Traffic::m_oncoming), a road of an even number of lanes is one of two directions, as its
 * markings show it: the half across the middle carries what comes the other way. Each direction keeps to its half;
 * what comes the other way makes room at its edge, flashes its lights and sounds its horn at a car in its lane.
 *
 * @author Rene Weller
 */
#pragma once

#include "SnowPlough.h"
#include "Car.h"
#include "Crash.h"
#include "Customs.h"
#include "Drives.h"
#include "LevelCrossing.h"
#include "Models.h"
#include "People.h"
#include "Rng.h"
#include "Track.h"

#include <vector>

namespace sunstreak
{

/** @brief What a vehicle that was hit is doing. */
enum class WreckE : uint8_t
{
    DRIVES,     ///< nothing is wrong: it drives
    LOOSE,      ///< it has lost its grip: it slides and spins
    RESTS,      ///< it stands where it came to rest
    RECOVERS,   ///< it turns back into its lane and gets going
};

/** @brief What a rider thrown off a two-wheeler is doing. Nobody is ever hurt for good. */
enum class RiderStateE : uint8_t
{
    FLIES,    ///< through the air, low and short
    SLIDES,   ///< along the road
    LIES,     ///< lies a moment
    RISES,    ///< gets up
    WALKS,    ///< to the nearer edge of the road
    SHAKES,   ///< shakes a fist at the player, then stands
};

/** @brief A rider off his two-wheeler. */
struct Rider
{
    Look        m_look;                            ///< what they wear
    Color       m_helmet{};                        ///< the helmet's colour
    bool        m_helmeted = false;                ///< wears one
    RiderStateE m_state = RiderStateE::FLIES;      ///< what they do
    double      m_s = 0.0;                         ///< distance along the road
    float       m_x = 0.0f;                        ///< lateral offset
    float       m_h = 0.95f;                       ///< height of the body's middle over the road
    float       m_vs = 0.0f;                       ///< speed along the road
    float       m_vx = 0.0f;                       ///< speed across it
    float       m_vh = 0.0f;                       ///< speed upwards
    float       m_air = 0.95f;            ///< the height of their flight, before the turning body is held clear
    float       m_yaw = 0.0f;                      ///< facing against the road (rad, positive right)
    float       m_angle = 0.0f;                    ///< tipped over (rad)
    float       m_lieAngle = 1.57f;                ///< how they come to lie (rad)
    float       m_timer = 0.0f;                    ///< seconds left (lying, shaking) or spent (rising)
    float       m_stride = 0.0f;                   ///< how far the limbs swing (rad)
    bool        m_player = false;                  ///< off the player's motorcycle: up at once, and stays there

    /**
     * @brief Whether they are on their feet again.
     * @return true if they are
     */
    bool upright() const { return m_state == RiderStateE::WALKS || m_state == RiderStateE::SHAKES; }
};

/** @brief A piece that flew off in a collision. */
struct Debris
{
    double  m_s = 0.0;       ///< distance along the road
    float   m_x = 0.0f;      ///< lateral offset
    float   m_h = 0.5f;      ///< height over the road
    float   m_vs = 0.0f;     ///< speed along the road
    float   m_vx = 0.0f;     ///< across it
    float   m_vh = 0.0f;     ///< upwards
    float   m_angle = 0.0f;  ///< how far it has turned (rad)
    float   m_rate = 0.0f;   ///< how fast it turns (rad/s)
    float   m_life = 0.0f;   ///< seconds since it flew off
    uint8_t m_kind = 0;      ///< 0 a mirror, 1 a hubcap, 2 a strip of bumper
};

constexpr float  RiderRest = 0.13f;  ///< the height of a lying rider's middle (RiderThick of Life.h)
constexpr float  RiderPushSpeed = 6.0f;   ///< below this the car moves riders out of its way, above it they hop
constexpr float  RiderPush = 3.0f;        ///< how fast a rider is moved clear of the car (m/s)
constexpr float  RiderRise = 0.8f;   ///< seconds a rider takes to get up

constexpr size_t DebrisMax = 24;     ///< pieces on the road at once
constexpr float  DebrisLife = 5.0f;  ///< seconds until a piece is gone

/** @brief Where the marks of a sliding vehicle last ended. */
struct TrailMark
{
    double m_s = 0.0;     ///< distance along the road
    float  m_x = 0.0f;    ///< lateral offset
    float  m_yaw = 0.0f;  ///< how the vehicle was turned there
    bool   m_on = false;  ///< a mark is being left
};

constexpr float TrailPiece = 0.4f;   ///< the length of one piece of a mark (m)
constexpr float TrailBreak = 3.0f;   ///< a vehicle farther than this from its mark's end has been moved (m)

/**
 * @brief The next piece of a sliding vehicle's mark. The pieces are of one length whatever the frame rate: call it
 *        until it returns false.
 * @param[in,out] last   where the mark ends; moved on by one piece
 * @param[in]     s      where the vehicle is, along the road
 * @param[in]     x      and across it
 * @param[in]     yaw    how it is turned
 * @param[in]     piece  the length of a piece (m)
 * @param[out]    from   where the piece begins (it ends at last)
 * @return true if there is a piece to draw
 */
bool trailNext( TrailMark &last, double s, float x, float yaw, float piece, TrailMark &from );

/**
 * @brief Whether a lane is closed somewhere ahead.
 * @param[in] track     the road
 * @param[in] s         from here
 * @param[in] lane      the lane
 * @param[in] distance  how far to look
 * @return true if roadworks close it
 */
bool laneClosedAhead( const Track &track, double s, int lane, double distance );

/** @brief One traffic vehicle. */
struct TrafficCar
{
    double  m_s = 0;            ///< distance along the road
    float   m_x = 0;            ///< lateral offset
    float   m_speed = 0;        ///< m/s
    float   m_cruise = 0;       ///< the speed it likes
    int     m_lane = 0;         ///< target lane
    int     m_model = 0;        ///< index into Models::m_traffic
    float   m_vx = 0;           ///< lateral speed
    float   m_yaw = 0;          ///< drawn yaw against the road
    float   m_hitTimer = 0;     ///< seconds since a hit (wobble)
    float   m_length = 4;       ///< metres
    float   m_width = 1.8f;     ///< metres
    bool    m_passed = false;   ///< the player is ahead of it
    bool    m_passed2 = false;  ///< the second player is ahead of it (two players)
    bool    m_known2 = false;   ///< m_passed2 has been set
    bool    m_braking = false;  ///< slowing hard (its brake lights)
    int8_t  m_signal = 0;       ///< indicating: -1 to the left, 1 to the right, 0 not
    float   m_signalWait = 0;   ///< seconds it still indicates before it moves over
    int     m_laneFrom = 0;     ///< the lane it keeps to until then
    bool    m_animal = false;   ///< an animal crossing the road (m_vx carries it across)
    float   m_wait = 0.0f;      ///< seconds it stands still in the road
    bool    m_waited = false;   ///< it has stood already
    bool    m_gone = false;     ///< took the other carriageway of a fork and has left the road
    bool    m_swim = false;     ///< swims round an undersea tunnel (never touches the road)
    uint32_t m_plate = 0;       ///< the number of its number plates (Plates.h), also its own blinking phase
    BiomeE   m_plateAt{};       ///< the place its plates are from
    uint8_t m_lanes = 0;        ///< the road's lanes when it last looked (0: not yet)
    float   m_lift = 0.0f;      ///< height above the road
    float   m_orbit = 0.0f;     ///< radius of its circle over the road (0: swims straight)
    float   m_orbitA = 0.0f;    ///< where on the circle (radians)
    float   m_orbitW = 0.0f;    ///< how fast round it (radians per second, the sign its sense)
    double  m_orbitS = 0.0;     ///< the circle's centre along the road
    uint8_t m_siren =
        0;   ///< an ambulance or a fire engine on a run: 1 its siren wails, 2 the two tones of Europe (0: none)
    int   m_convoy = 0;      ///< one of a wedding convoy: its number (0: none), hazard lights on
    bool  m_swarm = false;   ///< one of a swarm of scooters (they ride side by side and never wait for each other)
    bool  m_kerb = false;    ///< one of the riders along the kerb (passing them scores no overtake)
    float m_xOff = 0.0f;     ///< where in its lane it rides (a swarm's scooters)
    bool  m_chaos = false;   ///< drives where the lines are a suggestion: weaves, changes lanes on a whim, honks
    float m_weave = 0.0f;    ///< the phase of its weaving
    float m_honk = 0.0f;     ///< seconds until it may honk again
    float m_yield = 0.0f;    ///< seconds it keeps pulling over for a siren behind
    bool  m_oncoming = false;   ///< comes the other way, on the other half of a road of two directions (m_s falls)
    float m_dodge = 0.0f;       ///< seconds it keeps to its edge of the road to leave room in the middle
    float m_flash = 0.0f;       ///< seconds its headlights still flash at the player in its lane
    int8_t m_overtake = 0;   ///< dense oncoming traffic: 1 waits for a chance to overtake, 2 out in the player's half

    WreckE m_state = WreckE::DRIVES;   ///< what a hit has made of it
    float  m_shove = 0.0f;             ///< sideways speed from a shove, which its tyres soon stop
    float  m_spin = 0.0f;              ///< loose: its yaw rate (rad/s)
    float  m_roll = 0.0f;              ///< a two-wheeler's lean or fall (rad)
    float  m_hop = 0.0f;               ///< a falling two-wheeler's height in its hop (m)
    float  m_vh = 0.0f;                ///< and how fast it rises (m/s)
    int    m_bounce = 0;               ///< the hops it has left after this one
    float  m_fallTo = 0.0f;            ///< how far over a fallen two-wheeler lies (rad)
    bool   m_down = false;             ///< a two-wheeler on its side, its rider off
    float  m_damage = 0.0f;            ///< 0..1 and more: how badly it was hit
    float  m_rest = 0.0f;              ///< seconds it still stands before it drives on
    float  m_stun = 0.0f;              ///< seconds it brakes after a knock
    bool   m_blind = false;            ///< testing: it neither sees the player nor makes way
    uint32_t m_trail = 0;              ///< the number its marks on the road go by (0: none yet)
    uint8_t  m_plough = 0;             ///< a snow plough: 0 not looked yet, 1 no, 2 yes
    uint32_t m_strip = 0;              ///< a plough's cleared lane (ClearedStrip::m_id, 0: none yet)

    int   m_pack = 0;              ///< one of a motorcycle club's pack: its number (0: none)
    int   m_place = 0;             ///< and its place in the formation, 0 the road captain
    int   m_greetFrom = -1;        ///< greeting: the model it had before (-1: it is not greeting)
    float m_greetTime = 0.0f;      ///< seconds it still greets
    bool  m_greeted = false;       ///< it has greeted the player already

    /**
     * @brief Its speed along the road.
     * @return m/s, negative for what comes the other way
     */
    float along() const { return m_oncoming ? -m_speed : m_speed; }

    /**
     * @brief Whether it has its hazard lights on: both indicators.
     * @return true for a vehicle that was hit hard and has not yet got going again, and in a wedding convoy
     */
    bool hazard() const { return ( m_state != WreckE::DRIVES && !m_down && !m_animal ) || m_convoy != 0; }
};

/** @brief A machine in the closed lane of a road work. */
struct Worksite
{
    double        m_s = 0;                             ///< distance along the road
    float         m_x = 0;                             ///< lateral offset
    float         m_open = 1.0f;                       ///< to which side the road is open (+1 the positive x)
    WorksMachineE m_machine = WorksMachineE::ROLLER;   ///< which machine
    bool          m_hit = false;                       ///< the player has driven into it
};

/** @brief Somebody at a road work: a worker, or the flagman. Beside the road or behind the machine. */
struct WorkPerson
{
    double m_s = 0;          ///< distance along the road
    float  m_x = 0;          ///< lateral offset
    float  m_yaw = 0;        ///< facing against the road (rad, positive right)
    bool   m_flag = false;   ///< holds a flag
    Look   m_look;           ///< their look
};

/** @brief A cone or an arrow board (in the shapes of the country: Works.h). */
struct Obstacle
{
    double  m_s = 0;             ///< distance along the road
    float   m_x = 0;             ///< lateral offset
    int     m_kind = 0;          ///< 0 cone, 1 board arrow left, 2 board arrow right
    uint8_t m_style = 0;         ///< a cone's WorksLineE, a board's WorksSignE
    uint8_t m_variant = 0;       ///< which of the line style's variants
    bool    m_knocked = false;   ///< flying
    Vec3d   m_pos;               ///< world position while flying
    Vector3 m_vel{};             ///< world velocity while flying
    Vector3 m_axis{ 1, 0, 0 };   ///< tumble axis
    float   m_angle = 0;         ///< tumble angle
    float   m_spinRate = 0;      ///< rad/s
    float   m_life = 0;          ///< seconds flying
    float   m_groundY = 0;       ///< height to bounce on, relative to m_pos at launch
};

constexpr float PackFile = 0.8f;       ///< metres left and right of the lane's middle a pack's two files ride
constexpr float PackStagger = 4.5f;    ///< and from one machine to the next, along the road (a rank is two of them)
constexpr float PackAnnounce = 300.0f; ///< a pack ahead is announced from so near
constexpr float PackNear = 25.0f;      ///< riding with them: so near to one of their machines
constexpr float PackMatch = 6.0f;      ///< and no faster or slower than it by more (m/s)
constexpr float PackJoinTime = 12.0f;  ///< for so many seconds
constexpr float PackStandMost = 90.0f; ///< the clock stands so long at most
constexpr float PackAngry = 20.0f;     ///< seconds they stay level after one of theirs was knocked down
constexpr float GreetWithin = 60.0f;   ///< another motorcyclist greets from so near

/** @brief A motorcycle club's pack on the road, and how the player stands with it. */
struct Pack
{
    int    m_id = 0;              ///< its number (TrafficCar::m_pack)
    int    m_club = 0;            ///< the club: its number in clubs()
    int    m_size = 0;            ///< how many set out
    int    m_fromKerb = 0;        ///< the lane they all ride in, counted from the kerb of their half (that stays where
                                  ///< the road gains or loses lanes, its number does not)
    bool   m_oncoming = false;    ///< it comes the other way
    double m_s = 0.0;             ///< where the road captain's place is
    float  m_speed = 0.0f;        ///< the pace of them all (m/s)
    float  m_cruise = 0.0f;       ///< and the one they like
    bool   m_announced = false;   ///< it has been announced
    bool   m_joined = false;      ///< the player has ridden with them
    bool   m_wronged = false;     ///< the player has knocked one of theirs down
    bool   m_touched = false;     ///< or only touched one
    bool   m_behind = false;      ///< the player has been behind the whole pack
    bool   m_respected = false;   ///< and has passed it cleanly
    float  m_together = 0.0f;     ///< seconds the player has kept with them
    float  m_stood = 0.0f;        ///< seconds the clock has stood for them
    double m_metres = 0.0;        ///< metres ridden with them towards the next kilometre
    float  m_angry = 0.0f;        ///< seconds they still draw level
    float  m_honk = 0.0f;         ///< seconds until the next horn while angry
    bool   m_ride = false;        ///< testing: they keep their place around the player
};

/** @brief What happened between the player and the others this step. */
struct TrafficEvents
{
    int   m_overtakes = 0;        ///< cars passed
    int   m_nearMisses = 0;       ///< cars passed close and fast
    float m_whooshPan = 0.0f;     ///< -1 left .. 1 right, the side of a car rushing past
    float m_whoosh = 0.0f;        ///< 0..1 its strength
    float m_hit = 0.0f;           ///< 0..1 a collision's strength
    int   m_cones = 0;            ///< cones hit
    int   m_animal = -1;          ///< an animal (PropKindE) about to cross ahead (-1: none)
    int   m_gaveWay = 0;          ///< a siren passed the player, who had kept out of its way
    float m_horn = 0.0f;          ///< 0..1 a horn, the loudest this step
    float m_hornPan = 0.0f;       ///< -1 left .. 1 right: where
    float m_hornPitch = 1.0f;     ///< its Doppler shift
    float m_whooshPitch = 1.0f;   ///< the rush's pitch: higher the faster the car goes past
    int   m_closeCalls = 0;       ///< oncoming cars missed close and fast
    int   m_met = 0;              ///< oncoming cars that went by
    int   m_headOn = 0;           ///< crashes into what came the other way
    float m_gust = 0.0f;          ///< 0..1 the blast of a lorry or a bus going by the other way
    std::vector<CrashEvent> m_crashes;   ///< the collisions of this step, for what one sees
    int   m_packAhead = -1;       ///< a club's pack comes into reach ahead: the club (-1: none)
    int   m_packSize = 0;         ///< and how many machines it has
    int   m_packJoined = -1;      ///< the player rides with a club now: the club (-1: none)
    int   m_packKilometres = 0;   ///< kilometres more ridden with a pack
    int   m_packRespect = -1;     ///< a car passed a whole pack cleanly: the club (-1: none)
    int   m_packWronged = -1;     ///< one of a pack was knocked down: the club (-1: none)
    int   m_greetings = 0;        ///< motorcyclists that began to greet the player
    int   m_fists = 0;            ///< club members that raised a fist at the player
    int   m_goodWishes = 0;       ///< wedding convoys passed whole without a touch
};

/** @brief Traffic and roadworks. */
class Traffic
{
public:
    /**
     * @brief Clears the road.
     * @param[in] seed     the seed of this run's traffic
     * @param[in] startS   where the player starts
     */
    void reset( uint64_t seed, double startS );

    double m_openBridge = -1.0;    ///< where a bridge stands open and what drives towards it waits (below 0: none)
    bool   m_bridgeBoth = false;   ///< both directions wait there (else only what comes the other way)

    /**
     * @brief Spawns, drives and collides.
     * @param[in]     dt      the step in seconds
     * @param[in]     track   the road
     * @param[in,out] player  the player's car (pushed on contact)
     * @param[in]     models  vehicle sizes
     * @param[out]    ev      what happened (accumulated)
     * @param[in,out] second   the second player's car (two players), or nullptr
     * @param[in,out] secondEv what happened to it
     */
    void update( float dt, const Track &track, PlayerCar &player, const Models &models, TrafficEvents &ev,
                 PlayerCar *second = nullptr, TrafficEvents *secondEv = nullptr );

    /**
     * @brief The player flashes the headlights: slower vehicles ahead in the player's lane make way to the slow side
     *        for a while (where the lines are a suggestion, only some of them do).
     * @param[in] player  the player's car
     * @return how many made way
     */
    int flash( const PlayerCar &player );

    /**
     * @brief The player sounds the horn: animals in the road ahead stop dawdling and get out of the way; where the lines
     *        are a suggestion, a car near by answers.
     * @param[in]  player    the player's car
     * @param[out] answered  a car near by honks back
     * @param[out] pan       where it is, -1 left .. 1 right
     * @return how many animals were startled
     */
    int honk( const PlayerCar &player, bool &answered, float &pan );

    /**
     * @brief The lanes of a stretch that belong to the traffic coming the other way: the half across the middle of a
     *        road of an even number of lanes (the left one, or the right one where they drive on the left). A fork's
     *        two carriageways both lead away, and a road of an odd number of lanes is one carriageway.
     * @param[in]  track  the road
     * @param[in]  seg    the stretch
     * @param[out] first  the first of them (0 leftmost)
     * @param[out] last   the last of them (before the first if there are none)
     * @return how many (0: a road of one direction, or oncoming traffic is off; a divided road always has it)
     */
    int oncomingLanes( const Track &track, const Segment &seg, int &first, int &last ) const;

    /**
     * @brief A club's pack comes at once (testing).
     * @param[in] club      its number in clubs() (-1: one of the place's, or the first of all)
     * @param[in] ahead     how far ahead of the player its road captain is (m)
     * @param[in] oncoming  it comes the other way
     * @param[in] ride      it keeps its place around the player, who rides in the middle of it
     */
    void packNow( int club, double ahead, bool oncoming = false, bool ride = false )
    {
        m_forced = { true, club, ahead, oncoming, ride };
    }

    /**
     * @brief How the pack nearest to the player is heard: one voice for all of it.
     * @param[in]  player    the player's car
     * @param[out] strength  0..1, swelling as it comes near
     * @param[out] pan       -1 left .. 1 right
     * @param[out] pitch     its Doppler shift
     */
    void packHeard( const PlayerCar &player, float &strength, float &pan, float &pitch ) const;
    /**
     * @brief Testing (--pack CLUB:ride): the pace the autopilot keeps to stay in the formation.
     * @return m/s, 0 without such a pack
     */
    float ridePace() const;

    /**
     * @brief The pack the player is about to ride with, or rides with.
     * @return how full the ring of the PackJoinTime seconds is (0: nothing to show, 1: riding with them)
     */
    float packJoining() const;

    /** @brief An ambulance or a fire engine comes along at once, close ahead or behind (testing). */
    void sirenNow()
    {
        m_sirenS = 0.0;
        m_sirenAhead = 200.0;
    }

    /**
     * @brief Three vehicles come the other way at once (testing; where the road has two directions). With dense
     *        oncoming traffic the last of them overtakes the others.
     * @param[in] ahead  how far ahead they appear (m)
     */
    void oncomingNow( double ahead = 190.0 )
    {
        m_oncomingDue = 0.0;
        m_oncomingAhead = ahead;
    }

    /**
     * @brief Puts something to drive into about 60 m in front of the player, slow and straight ahead in the player's
     *        lane (testing).
     * @param[in] kind    0 five scooters, 1 a saloon, 2 a lorry, 3 a saloon coming the other way, 4 a saloon that has
     *                    crashed and stands there already, 55 m ahead, 5 the lightest of the place's own vehicles with
     *                    more than two wheels, 6 its heaviest. The five two-wheelers are the place's own, where it has
     *                    any
     * @param[in] player  the player's car
     * @param[in] track   the road
     * @param[in] models  vehicle sizes
     */
    void crashNow( int kind, const PlayerCar &player, const Track &track, const Models &models );

    /**
     * @brief Throws the player's rider, or the passenger, off the motorcycle: they fly, slide and stand up again, unhurt.
     * @param[in] look    what they wear
     * @param[in] helmet  their helmet's colour
     * @param[in] s,x     where
     * @param[in] vs,vx   how fast along the road and across it
     */
    void throwRider( const Look &look, Color helmet, double s, float x, float vs, float vx );

    /** @brief The player's rider is back in the saddle: the figures are gone. */
    void removePlayerRiders() { std::erase_if( m_riders, []( const Rider &r ) { return r.m_player; } ); }

    GateHold m_gate;   ///< a closed level crossing, set by the game before update()
    bool  m_wintry = false;   ///< snow or near freezing: hardly anyone rides a two-wheeler
    Calendar m_calendar;          ///< what comes only at its time (the game sets it; off: nothing does)
    bool     m_snowNow = false;   ///< snow lies or falls round the car (winter service)
    std::vector<ClearedStrip> m_cleared;   ///< the lanes the snow ploughs have cleared

    /**
     * @brief A snow plough comes at once (testing).
     * @param[in] ahead     how far ahead of the player (m)
     * @param[in] oncoming  it comes the other way, where the road has two directions
     */
    void ploughNow( double ahead, bool oncoming )
    {
        m_ploughAhead = ahead;
        m_ploughOncoming = oncoming;
    }
    bool  m_harvest = false;  ///< harvest time where the car is: loaded trailers on the country roads
    float m_slideGrip = 1.0f;   ///< what slides goes farther below 1: 0.75 on a wet road, 0.5 on snow and ice
    std::vector<Rider>      m_riders;           ///< riders off their two-wheelers
    std::vector<Debris>     m_debris;           ///< pieces that flew off
    std::vector<TrafficCar> m_cars;             ///< the vehicles
    std::vector<Obstacle>   m_obstacles;        ///< cones and boards
    std::vector<Worksite>   m_sites;            ///< the machines of road works
    std::vector<WorkPerson> m_workers;          ///< the people of road works
    float                   m_density = 1.0f;   ///< the track's traffic factor (0: none)
    bool                    m_ownOnly = false;  ///< testing: every vehicle is one of the place's own, where it has any
    bool                    m_onlyReady = false;   ///< the menu's drive: take only vehicles that are built already (Models::ready())
    std::vector<Pack>       m_packs;            ///< the clubs' packs on the road
    float                   m_packChance = 1.0f;  ///< how likely a due pack comes: less at night, 0 in snow and heavy rain
    bool                    m_standing = false;   ///< riding with a pack: the clock stands
    std::vector<int>        m_wanted;           ///< models soon needed (Models::wantModel(), then emptied by the game)
    float                   m_oncomingShare = 1.0f;   ///< how much of it still sets out (the tide over a causeway)
    int                     m_oncoming = 0;   ///< traffic the other way on roads of two directions: 0 off, 1 light,
                                              ///< 2 normal, 3 dense (the setting)

private:
    /**
     * @brief A vehicle as a body of the collisions.
     * @param[in] c       the vehicle
     * @param[in] models  vehicle sizes and masses
     * @return the body
     */
    CrashBody body( const TrafficCar &c, const Models &models ) const;

    /**
     * @brief What a collision makes of a vehicle: a shove, a fall, a slide or an animal that runs off.
     * @param[in,out] c       the vehicle
     * @param[in]     after   its body after the collision
     * @param[in]     dvs     its change of speed along the road
     * @param[in]     dvx     and across
     * @param[in]     track   the road
     * @param[in]     models  vehicle sizes
     */
    void struck( TrafficCar &c, const CrashBody &after, float dvs, float dvx, const Track &track,
                 const Models &models );

    /**
     * @brief A two-wheeler falls on its side and its rider comes off.
     * @param[in,out] c       the two-wheeler
     * @param[in]     after   its body after the collision
     * @param[in]     dvs     its change of speed along the road
     * @param[in]     dvx     and across
     * @param[in]     track   the road
     * @param[in]     models  what its rider wears
     */
    void fall( TrafficCar &c, const CrashBody &after, float dvs, float dvx, const Track &track, const Models &models );

    /**
     * @brief Drives a vehicle that was hit: it slides, stands, and gets going again if it can.
     * @param[in,out] c      the vehicle
     * @param[in]     dt     the step
     * @param[in]     track  the road
     */
    void wreckStep( TrafficCar &c, float dt, const Track &track );

    /**
     * @brief Collisions between the vehicles, only where at least one of the two was hit.
     * @param[in]     dt      the step
     * @param[in]     track   the road
     * @param[in]     models  vehicle sizes
     * @param[in,out] ev      what happened
     */
    void collide( float dt, const Track &track, const Models &models, TrafficEvents &ev );

    /**
     * @brief Moves the thrown riders and the pieces.
     * @param[in] dt      the step
     * @param[in] track   the road
     * @param[in] player  the player's car
     * @param[in] second  the second player's car, or nullptr
     */
    void ridersStep( float dt, const Track &track, const PlayerCar &player, const PlayerCar *second = nullptr );

    /**
     * @brief Notes a collision for what one sees, and lets pieces fly off a hard one.
     * @param[in]     e   the collision
     * @param[in]     vs  the speed along the road of what was hit
     * @param[in,out] ev  what happened
     */
    void note( const CrashEvent &e, float vs, TrafficEvents &ev );

    /**
     * @brief Places cones for roadworks segments not seen yet.
     * @param[in] track  the road
     * @param[in] upTo   scan until this distance
     */
    void scanRoadworks( const Track &track, double upTo );

    /**
     * @brief Puts a machine and two workers into a road work.
     * @param[in] track  the road
     * @param[in] index  the segment
     */
    void addWorksite( const Track &track, long index );

    /**
     * @brief Somebody of the place at a road work.
     * @param[in] track  the road
     * @param[in] s      where
     * @param[in] x      lateral offset
     * @param[in] yaw    facing
     * @param[in] flag   with a flag
     */
    void addWorker( const Track &track, double s, float x, float yaw, bool flag );

    /**
     * @brief Whether a lane is free around a distance.
     * @param[in] lane  the lane
     * @param[in] s     the distance
     * @param[in] self  the car asking (ignored)
     * @return true if no car is within 18 m behind or 28 m ahead
     */
    bool laneFree( int lane, double s, const TrafficCar *self ) const;

    /**
     * @brief Whether a stretch is a road of two directions all the way, the same half the oncoming one, with no ferry
     *        or tunnel train on it and no roadworks at its far end: only then something comes the other way along it.
     * @param[in] track  the road
     * @param[in] from   from here
     * @param[in] to     to here
     * @return true if it is
     */
    bool twoWay( const Track &track, double from, double to ) const;

    /** @brief A pack that is to come at once (packNow()). */
    struct ForcedPack
    {
        bool   m_on = false;         ///< one is asked for
        int    m_club = -1;          ///< packNow()'s club
        double m_ahead = 0.0;        ///< and how far ahead
        bool   m_oncoming = false;   ///< the other way
        bool   m_ride = false;       ///< around the player
    };

    /**
     * @brief Brings the next pack when its way is due (packsAt()), and has its models built beforehand.
     * @param[in]     dt      the step
     * @param[in]     track   the road
     * @param[in,out] player  the player's car (moved into the pack's lane only for the test that rides in it)
     * @param[in]     models  the clubs' machines
     */
    void packSpawn( float dt, const Track &track, PlayerCar &player, const Models &models );

    /**
     * @brief Puts a pack on the road, if there is room for all of it.
     * @param[in] club      which
     * @param[in] at        where its road captain is
     * @param[in] oncoming  it comes the other way
     * @param[in] force     testing: whatever is in its way goes
     * @param[in] track     the road
     * @param[in] player    the player's car
     * @param[in] models    the clubs' machines
     * @return true if it is there
     */
    bool placePack( int club, double at, bool oncoming, bool force, const Track &track, const PlayerCar &player,
                    const Models &models );

    /**
     * @brief The lane a pack rides in on a stretch.
     * @param[in] track     the road
     * @param[in] seg       the stretch
     * @param[in] oncoming  it comes the other way
     * @param[in] fromKerb  Pack::m_fromKerb
     * @return the lane's number there, within its half
     */
    int packLane( const Track &track, const Segment &seg, bool oncoming, int fromKerb ) const;

    /**
     * @brief Drives the packs: each as one, its machines in their places.
     * @param[in]     dt      the step
     * @param[in]     track   the road
     * @param[in]     player  the player's car
     * @param[in,out] ev      what happened
     */
    void packsStep( float dt, const Track &track, const PlayerCar &player, TrafficEvents &ev );

    /**
     * @brief Drives one machine of a pack towards its place.
     * @param[in,out] c       the machine
     * @param[in]     pack    its pack
     * @param[in]     dt      the step
     * @param[in]     track   the road
     * @param[in]     player  the player's car
     */
    void packMember( TrafficCar &c, const Pack &pack, float dt, const Track &track, const PlayerCar &player );

    /**
     * @brief The player and the packs: announced, ridden with, passed with respect.
     * @param[in]     dt      the step
     * @param[in]     player  the player's car
     * @param[in,out] ev      what happened
     */
    void meetPacks( float dt, const PlayerCar &player, TrafficEvents &ev );

    /**
     * @brief The player touched one of a pack; knocked down, the whole pack will not forget it.
     * @param[in]     c   whom
     * @param[in,out] ev  what happened
     */
    void packTouched( const TrafficCar &c, TrafficEvents &ev );

    /**
     * @brief Other motorcyclists greet a player on a motorcycle who meets or passes them.
     * @param[in]     dt      the step
     * @param[in]     player  the player's car
     * @param[in]     models  their greeting models
     * @param[in,out] ev      what happened
     */
    void greetStep( float dt, const PlayerCar &player, const Models &models, TrafficEvents &ev );

    /**
     * @brief Draws whether what comes only at its time (timedMix()) takes the place of the next vehicle.
     * @param[in] models  the models
     * @param[in] track   the road
     * @param[in] place   the place there
     * @param[in] id      its number
     * @param[in] wide    the road has three lanes or more
     * @param[in] s       where it appears
     * @return its traffic model, or -1: the vehicle stays
     */
    int timedPick( const Models &models, const Track &track, const BiomeDef &place, BiomeE id, bool wide,
                   double s ) const;

    /**
     * @brief The ploughs' cleared lanes follow them (SnowPlough.cpp).
     * @param[in] track   the road
     * @param[in] player  the player's car
     * @param[in] models  the vehicles
     */
    void ploughStep( const Track &track, const PlayerCar &player, const Models &models );

    /**
     * @brief In snow, a stage without a plough gets one of its place's, where the calendar runs.
     * @param[in] track   the road
     * @param[in] player  the player's car
     * @param[in] models  the vehicles
     */
    void ploughForce( const Track &track, const PlayerCar &player, const Models &models );

    double   m_ploughAhead = 0.0;       ///< testing: one is to come this far ahead (0: none)
    bool     m_ploughOncoming = false;  ///< testing: the other way
    long     m_ploughStage = -1;        ///< the stage that has had its plough
    double   m_ploughNext = 0.0;        ///< no new try for one before this distance
    uint32_t m_stripCount = 0;          ///< strips so far

    /**
     * @brief Brings a wedding convoy when one is due: on a Saturday or Sunday, in the slow lane, beyond the fog.
     * @param[in] track   the road
     * @param[in] player  the player's car
     * @param[in] models  the vehicles
     */
    void weddingSpawn( const Track &track, const PlayerCar &player, const Models &models );

    /**
     * @brief The convoys' horns, and the good wishes for a player who passed one whole without a touch.
     * @param[in]     dt      the step
     * @param[in]     player  the player's car
     * @param[in,out] ev      what happened
     */
    void weddingStep( float dt, const PlayerCar &player, TrafficEvents &ev );

    /** @brief A wedding convoy on the road. */
    struct Convoy
    {
        int   m_id = 0;              ///< TrafficCar::m_convoy
        int   m_count = 0;           ///< how many set out
        bool  m_touched = false;     ///< the player has touched one of them
        float m_honk = 0.0f;         ///< seconds until the next horn
        bool  m_wished = false;      ///< passed, and the wishes given
    };

    std::vector<Convoy> m_convoys;          ///< those on the road
    int                 m_convoyCount = 0;  ///< so far (their numbers)
    double              m_nextWedding = 0.0;   ///< where the next may come
    uint64_t            m_customSeed = 1;      ///< for what comes at its time (apart from the other streams)

    float      m_packDue = 1.0f;    ///< the way until the next pack, as a share of the mean way between two
    int        m_packNext = -1;     ///< its club, once drawn (-1: not yet)
    bool       m_packNextOncoming = false;   ///< and whether it comes the other way
    int        m_packCount = 0;     ///< packs so far (their numbers)
    ForcedPack m_forced;            ///< testing
    Rng        m_rngPack;           ///< the packs (their own, so the rest of the traffic stays as it is)

    Rng    m_rng;                  ///< spawning
    double m_spawnS = 0.0;         ///< the next spawn point
    double m_kerbS = 0.0;          ///< and of the riders along the kerb
    double m_animalS = 0.0;        ///< where the next animals may cross
    double m_swimS = 0.0;          ///< where the next creatures swim by
    long   m_scanned = 0;          ///< segments checked for roadworks
    long   m_siteAt = -1;          ///< the segment where the present road work gets its machine (-1: it gets none)
    uint64_t m_worksSeed = 0;      ///< which road works have a machine and workers
    double m_sirenS = 0.0;         ///< where the next ambulance or fire engine comes along
    double m_sirenAhead = 900.0;   ///< how far ahead it appears when the player is faster
    float  m_clock = 0.0f;         ///< seconds driven (the weaving)
    Rng    m_rngOncoming;          ///< spawning what comes the other way (its own, so the rest stays as it is)
    double m_oncomingDue = 0.0;    ///< metres of the oncoming stream until its next vehicle
    double m_oncomingAhead = 1050.0;   ///< how far ahead it appears (beyond the fog; closer only for testing)
    float  m_spawnThin = 1.0f;     ///< how much further apart to spawn where only half the lanes go the player's way
    Rng    m_rngCrash;             ///< what happens in a collision (its own, so a run without one stays as it is)
};

/**
 * @brief What decides which data shapes drive at a place.
 * @param[in] place  the place
 * @param[in] id     its number
 * @param[in] wide   the road has three lanes or more
 * @return the place for signatureMix()
 */
DrivePlace drivePlace( const BiomeDef &place, BiomeE id, bool wide );

/**
 * @brief Draws whether one of the place's own vehicles (the data shapes that drive) comes next, and which.
 * @param[in]     models  the models (Models::m_signatureModel)
 * @param[in]     place   the place
 * @param[in,out] rng     the draw
 * @param[in]     always  one of them in any case (testing)
 * @return its traffic model, or -1 for everyday traffic
 */
int signaturePick( const Models &models, const DrivePlace &place, Rng &rng, bool always = false );

/**
 * @brief Draws which of the place's own lorries (lorryMix()) comes, when the traffic brings a lorry.
 * @param[in]     models  the models (Models::m_signatureModel)
 * @param[in]     place   the place
 * @param[in,out] rng     the draw
 * @return its traffic model, or -1 where the place has none
 */
int lorryPick( const Models &models, const DrivePlace &place, Rng &rng );

/** @brief How far an ambulance's or a fire engine's siren carries (metres). */
constexpr double SirenRange = 600.0;

}   // namespace sunstreak
