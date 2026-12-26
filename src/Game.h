/**
 * @file Game.h
 * @brief The game: title with an attract-mode drive, the endless run against the clock, the championship against
 *        rivals, the Track Lab, records and ghosts, pause, results, settings, the chase camera, particles, sound cues
 *        and the HUD.
 *
 * The endless run works like Lotus III's time challenge: the clock counts down, every checkpoint (2.5 km) adds
 * time, and the run ends when the clock reaches zero. Every 15 km a new stage with a new biome begins; the roads get
 * curvier, the traffic denser, the time bonus tighter. The championship is five races from the back of a grid of
 * twelve. The Track Lab builds a track from sliders and gives its code; a code typed in drives that track again.
 *
 * Game.cpp holds the flow and the simulation, GameUi.cpp the menus, the screens and the HUD.
 *
 * @author Rene Weller
 */
#pragma once

#include "Tide.h"

#include "Audio.h"
#include "Haptics.h"
#include "Car.h"
#include "Config.h"
#include "Customs.h"
#include "Data.h"
#include "Festival.h"
#include "HabitWatch.h"
#include "Local.h"
#include "WorldMap.h"
#include "Input.h"
#include "Models.h"
#include "Particles.h"
#include "League.h"
#include "Race.h"
#include "Records.h"
#include "TracesDraw.h"
#include "Renderer.h"
#include "Split.h"
#include "Track.h"
#include "Hero.h"
#include "Spectacle.h"
#include "Train.h"
#include "Passenger.h"
#include "PlannerScreen.h"
#include "Critters.h"
#include "FieldWork.h"
#include "GameCareer.h"
#include "Games.h"
#include "Guide.h"
#include "Pedestrians.h"
#include "Police.h"
#include "Traffic.h"
#include "World.h"

#include <deque>
#include <future>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace sunstreak
{

/** @brief The items of the settings menu, in order. */
enum class SettingE
{
    PROFILE,        ///< battery, balanced or quality in one go
    DISPLAY,        ///< window or fullscreen
    RESOLUTION,     ///< 3D resolution
    SHADOWS,        ///< sun shadows
    VSYNC,          ///< vertical sync
    FRAME_LIMIT,    ///< frame rate cap
    DIFFICULTY,     ///< easy, normal, hard
    SCENERY,        ///< endless runs: the world tour or all mixed
    TIME_OF_DAY,    ///< as the place, the tour clock, or a fixed hour
    WEATHER,        ///< weather fronts or the place's own weather
    SEASONS,        ///< as today, as the tour goes on, or none
    POLICE,         ///< patrol cars that give chase
    BUMPS,          ///< speed bumps at the ends of villages
    STEER_ASSIST,   ///< help with the steering
    BRAKE_ASSIST,   ///< help with the brakes
    DRIFT,          ///< drifting: off, only its look, or its look and feel
    ONCOMING,       ///< traffic coming the other way on roads of two directions: off, light, normal, dense
    PEDESTRIANS,    ///< people on foot: off, on, can be hit
    GUIDE,          ///< a sentence about each place on arrival: on or off
    STICKERS,       ///< the country stickers on the car
    COLOUR_BLIND,   ///< a palette for colour blindness
    TEXT_SIZE,      ///< larger text
    GEARS,          ///< automatic or manual
    UNITS,          ///< km/h or mph
    CAMERA,         ///< chase, far, bumper
    BLUR,           ///< speed blur
    VIBRATION,      ///< rumble
    MUSIC,          ///< music volume
    EFFECTS,        ///< effects volume
    RADIO,          ///< radio station
    RADIO_AREA,     ///< the radio's area: steps to the first station of the next one
    LANGUAGE,       ///< the screen's language
    RESET,          ///< every setting to its default
    ERASE,          ///< forget everything driven
    BACK,           ///< leave
    COUNT           ///< number of items
};

/** @brief The items of the title menu, in order. */
enum class TitleE
{
    ENDLESS,        ///< endless run
    TRAVEL,         ///< the world tour without a clock
    DAILY,          ///< the daily challenge
    RALLIES,        ///< long-distance routes
    CHAMPIONSHIP,   ///< five races
    CAREER,         ///< the courier career
    TWO_PLAYERS,    ///< two on a split screen
    TRACK_LAB,      ///< build or enter a track
    GARAGE,         ///< car, paint, rims, decals
    PASSPORT,       ///< world map, stamps, postcards
    RECORDS,        ///< top ten and progress
    SETTINGS,       ///< settings
    QUIT,           ///< leave the game
    COUNT           ///< number of items
};

/** @brief The items of the garage, in order. */
enum class GarageE
{
    CAR,           ///< which car
    PAINT,         ///< its paint
    RIMS,          ///< rim finish
    DECAL,         ///< stripes, roundels, chequers
    DECAL_COLOR,   ///< the decal's colour
    PATCH,         ///< a chopper rider's waistcoat: the patch of a club ridden with
    HOME,          ///< the home country (the number plate's)
    PLATE,         ///< what the plate says
    BACK,          ///< leave
    COUNT          ///< number of items
};

/** @brief The pages of the passport. */
enum class PassportE
{
    MAP,         ///< the world tour on a map
    STAMPS,      ///< a stamp per country
    REGIONS,     ///< the states and provinces of the big countries
    POSTCARDS,   ///< a picture per place
    ALBUM,       ///< a photo per landmark
    AWARDS,      ///< the achievements
    SOUVENIRS,   ///< the shelf
    COUNT        ///< number of pages
};

/** @brief The items of the Track Lab, in order. */
enum class LabE
{
    MODE,        ///< time attack or race
    SCENERY,     ///< mixed or one biome
    CURVES,      ///< how curvy
    SHARPNESS,   ///< how tight
    HILLS,       ///< how hilly
    TRAFFIC,     ///< traffic density
    OBSTACLES,   ///< roadworks and puddles
    LENGTH,      ///< endless or a finish
    SEED,        ///< the random part
    CODE,        ///< type a code in
    START,       ///< drive it
    BACK,        ///< leave
    COUNT        ///< number of items
};

/** @brief Where the game is. */
enum class StateE
{
    TITLE,         ///< title menu over a demo drive
    SETTINGS,      ///< settings menu
    COUNTDOWN,     ///< 3, 2, 1, GO
    RACE,          ///< driving
    PAUSED,        ///< pause menu
    GAMEOVER,      ///< results of a time attack
    RESULTS,       ///< results of a race, then the standings
    LAB,           ///< the Track Lab
    CODE_ENTRY,    ///< typing a track code
    INITIALS,      ///< entering a name into the top ten
    RECORDS,       ///< the records screen
    GARAGE,        ///< dressing the car
    PASSPORT,      ///< map, stamps and postcards
    RALLIES,       ///< choosing a rally
    REPLAY,        ///< the last minute again, from the roadside
    PHOTO,         ///< the game stands still, the camera roams
    VIEWER,        ///< every landmark and creature, one at a time (F6)
    CROSSING,      ///< aboard a ferry or a car train, the clock standing still
    PLATE_ENTRY,   ///< typing the number plate
    TWO_SETUP,     ///< two players: choosing vehicles and the game
    TWO_RESULTS,   ///< the duel's results
    LEAGUE,        ///< the championship screen: cars, motorcycles, short cup, trophies
    CALENDAR,      ///< a league season's eight races
    RIVALS,        ///< two rivals to watch, before a league race
    TROPHIES,      ///< the trophy shelf
    PLANNER,       ///< planning a journey of one's own
    CAREER,        ///< the courier career: its beginning and its board
    WORKSHOP,      ///< the career's workshop
    DELIVERY,      ///< a career job delivered
};

/** @brief What is being played. */
enum class ModeE
{
    ENDLESS,        ///< the endless time attack
    CHAMPIONSHIP,   ///< five races against rivals
    CUSTOM,         ///< a Track Lab track (time attack or a single race)
    DAILY,          ///< today's track, the same for everyone
    RALLY,          ///< a long-distance route against the clock
    TRAVEL,         ///< the world tour without a clock: on and on, where the last tour stopped
    LEAGUE,         ///< a race of a league season
    CAREER,         ///< a job of the courier career
};

/** @brief A moment of the drive, recorded for the replay. */
struct ReplayFrame
{
    /** @brief Another car at that moment. */
    struct Other
    {
        double m_s;             ///< distance along the road
        float  m_x;             ///< lateral offset
        float  m_yaw;           ///< drawn yaw
        int    m_model;         ///< traffic model, or the rival's driver
        float  m_lift = 0.0f;   ///< height above the road (swimmers)
        float  m_roll = 0.0f;   ///< a two-wheeler's lean or fall
        WreckE m_state = WreckE::DRIVES;   ///< what a hit has made of it
        bool   m_down = false;             ///< a two-wheeler without its rider
        bool   m_oncoming = false;         ///< comes the other way
        float  m_damage = 0.0f;            ///< how badly it was hit (its smoke)
        float    m_xOff = 0.0f;            ///< TrafficCar::m_xOff (part of its plates' number)
        uint32_t m_plate = 0;              ///< TrafficCar::m_plate
        BiomeE   m_plateAt{};              ///< TrafficCar::m_plateAt
    };
    /** @brief What a vehicle that was hit needs besides, for its marks, sparks and smoke. */
    struct Slide
    {
        size_t   m_other;   ///< which of m_traffic
        float    m_speed;   ///< its speed along its way
        float    m_vx;      ///< and across the road
        uint32_t m_trail;   ///< TrafficCar::m_trail
    };
    float              m_t = 0;              ///< race time
    double             m_s = 0;              ///< the player's distance
    float              m_x = 0;              ///< lateral offset
    double             m_y = 0;              ///< height
    float              m_yaw = 0;            ///< drawn yaw
    float              m_spin = 0;           ///< spin after a crash
    float              m_vy = 0;             ///< vertical speed
    float              m_speed = 0;          ///< m/s
    float              m_rpm = 0;            ///< engine
    float              m_throttle = 0;       ///< pedal
    bool               m_airborne = false;   ///< over a crest
    bool               m_boost = false;      ///< boosting
    float              m_lean = 0;           ///< a motorcycle's lean
    float              m_wheelie = 0;        ///< and how far its front or rear is up
    float              m_fall = 0;           ///< PlayerCar::m_fallTimer
    float              m_grace = 0;          ///< PlayerCar::m_grace
    std::vector<Other> m_traffic;            ///< the traffic around
    std::vector<Slide> m_slides;             ///< of those, the ones that do not drive
    std::vector<Other> m_rivals;             ///< the rivals
    std::vector<Rider>  m_riders;            ///< riders off their two-wheelers
    std::vector<Debris> m_debris;            ///< pieces off a crash
    std::vector<CrashEvent> m_crashes;       ///< the collisions since the frame before
};

/** @brief A weather front passing over the road. */
enum class WeatherE
{
    NONE,        ///< clear
    RAIN,        ///< a shower
    STORM,       ///< a thunderstorm
    FOG,         ///< a fog bank
    SNOW,        ///< a snow shower
    SANDSTORM,   ///< blowing sand
    MONSOON,     ///< a monsoon downpour: flooded stretches of road
    WHITEOUT,    ///< over a piste: land and sky one pale grey, only the flags lead on
    KATABATIC,   ///< over a piste: the cold wind off the ice, streamers of snow and a push sideways
};

/** @brief A message in the middle of the screen. */
struct Popup
{
    std::string m_text;            ///< the big line
    std::string m_sub;             ///< the small line
    Color       m_color{};         ///< colour of the big line
    float       m_age = 0;         ///< seconds shown
    float       m_life = 2;        ///< seconds to show
    float       m_size = 1;        ///< size factor
    bool        m_minor = false;   ///< news (stamps, postcards, unlocks): the ticker on the left, not the middle
};

/** @brief A country the world tour drives region by region: its regions and how much of each has been seen. */
struct RegionRow
{
    const char               *m_country = nullptr;   ///< the country
    std::vector<const char *> m_regions;             ///< its regions, in the order the tour meets them
    std::vector<int>          m_places;              ///< places per region
    std::vector<int>          m_seen;                ///< places seen per region (a region counts as seen with one)
};

struct Seat;

/** @brief The game. */
class Game
{
public:
    /**
     * @brief Prepares the game.
     * @param[in,out] settings  the player's settings (saved on change)
     * @param[in]     options   the command line
     */
    Game( Settings &settings, const LaunchOptions &options );

    /**
     * @brief What init() would do first and needs no window: parses the places and builds the props. Runs on a thread of
     *        its own while the window opens; nothing else may touch the game meanwhile.
     */
    void prewarm();

    /** @brief Loads models, shaders, sound and records (needs the window). */
    void init();

    /** @brief Frees everything. */
    void shutdown();

    /**
     * @brief Runs one frame: input, simulation, drawing.
     * @param[in] dt  seconds since the last frame
     */
    void frame( float dt );

    /** @brief Frees the second player's seat (here, where Seat is only named). */
    ~Game();

    /**
     * @brief Whether the player chose to quit.
     * @return true to close
     */
    bool wantsQuit() const { return m_quit; }

private:
    // ---- Flow (Game.cpp) ----------------------------------------------------------------------------------

    /**
     * @brief The track settings of an endless run (the world tour or all mixed).
     * @return them
     */
    TrackParams endlessParams() const;

    /** @brief Starts the attract-mode drive behind the title. */
    void startDemo();

    /**
     * @brief Starts a time attack or a single race on a track.
     * @param[in] setup  the track (default parameters: the endless run)
     * @param[in] mode   endless or custom
     */
    void startTrack( const TrackSetup &setup, ModeE mode );

    /** @brief Starts a new championship at round one. */
    void startChampionship();

    /**
     * @brief Starts a round of the championship.
     * @param[in] round  0..RoundCount-1
     */
    void startRound( int round );

    /** @brief What the game holds of the league while its screens or a race of it are up (GameLeague.cpp). */
    struct LeagueState
    {
        bool         m_bikes = false;                           ///< the motorcycle class
        LeagueSeason m_season;                                  ///< its season
        std::array<LeagueRound, LeagueRounds> m_calendar{};     ///< and calendar
        std::array<int, 2> m_vehicle = { -1, -1 };              ///< the player's car and motorcycle for it (-1: not chosen)
        int          m_garageCar = -1;                          ///< the garage's vehicle while the league's is driven (-1: it is)
        int          m_round = 0;                               ///< the round being driven or just driven
        bool         m_recorded = false;                        ///< its result is in the table
        int          m_sector = -2;                             ///< who was fastest over the last 2 km
        int          m_opponent = 0;                            ///< the season's opponent in this race
        int          m_endPlace = 0;                            ///< the season just ended: the player's place
        int          m_endDivision = 0;                         ///< and the division it was in
    };

    /**
     * @brief Loads a class's season from the records, starting a new one if none runs, and shows its calendar.
     * @param[in] bikes  the motorcycle class
     */
    void openSeason( bool bikes );

    /** @brief Writes the season into the records and saves them. */
    void keepSeason();

    /** @brief Starts the calendar's next race. */
    void startLeagueRace();

    /** @brief Takes the finished race into the season (crossFinish()). */
    void leagueFinish();

    /** @brief Gives the garage's vehicle back after a league race. */
    void leaveLeagueVehicle();

    /**
     * @brief The league's screens: the input.
     * @param[in] m  the menu input
     */
    void leagueMenus( const MenuInput &m );

    /** @brief The league's screens: the picture. */
    void drawLeague();

    /**
     * @brief A league race's result, table and season's end: the input.
     * @param[in] m  the menu input
     */
    void leagueResultsInput( const MenuInput &m );

    /** @brief A league race's result, table and season's end. */
    void drawLeagueResults();

    /** @brief Testing (--screen league, calendar, rivals, standings, trophies; --league N): opens it. */
    void openLeagueTest();

    /** @brief Restarts what is being played from its start. */
    void restart();

    /**
     * @brief Sets up a track and puts the car on it.
     * @param[in] seed    the seed
     * @param[in] startS  where the car starts
     * @param[in] params   the generator's parameters
     * @param[in] choices  the world tour's choices at its forks so far (nullptr: none made)
     */
    void setupTrack( uint64_t seed, double startS, const TrackParams &params,
                     const std::vector<int8_t> *choices = nullptr );

    /** @brief Resets the run's counters and starts the countdown. */
    void beginCountdown();

    /**
     * @brief Advances the world: track, chunks, car, traffic, rivals, rules, camera, particles, sound.
     * @param[in] dt         seconds
     * @param[in] autopilot  the car drives itself
     */
    void simulate( float dt, bool autopilot );

    /**
     * @brief One physics step.
     * @param[in] h   seconds
     * @param[in] in  the controls
     */
    void step( float h, const CarInput &in );

    /**
     * @brief One step of the level crossing ahead (LevelCrossing.h): its train, barriers, bell, what the player and the
     *        others do there.
     * @param[in] h  seconds
     */
    void levelStep( float h );

    /**
     * @brief The tide over a causeway (GameTide.cpp): its clock, the water round the car, what beating it brings.
     * @param[in] h  the step (s)
     */
    void tideStep( float h );

    /** @brief The line that says how long the tide still leaves. */
    void tideHud();

    /**
     * @brief The demo driver stops before a closed crossing.
     * @param[in,out] in  its controls
     */
    void levelPilot( CarInput &in ) const;

    /**
     * @brief Puts a level crossing's barrier arms, lamps and train into the scene.
     * @param[in,out] in  the scene
     */
    void levelDraw( SceneInput &in );

    /** @brief Off the motorcycle: the figures fly; back in the saddle: they are gone and the machine takes a lane. */
    void riderEvents();

    /**
     * @brief Whether the place at a distance is crossed on a snowmobile (BiomeDef::m_piste).
     * @param[in] s  distance along the road
     * @return true if it is
     */
    bool pisteAt( double s ) const;

    /**
     * @brief What the player drives there: the chosen vehicle, or the snowmobile (GameSled.cpp).
     * @param[in] s  distance along the road
     * @return 0..DriveCount-1, or SledIndex
     */
    int drivenIndex( double s ) const;

    /**
     * @brief Puts the player on the snowmobile or back into their own vehicle, as the place asks.
     * @param[in] quiet  without saying so
     */
    void sledCheck( bool quiet = false );

    /** @brief Builds the meshes of what the player drives now. */
    void dressDriven();

    /**
     * @brief The rules of a time attack in one step.
     * @param[in] h  seconds
     */
    void timeAttackRules( float h );

    /** @brief The player crossed the finish line. */
    void crossFinish();

    /** @brief A time attack ended (time up, or the finish of a fixed-length track). */
    void endTimeAttack();

    /**
     * @brief The demo driver.
     * @param[in] assist  for the assists: also brakes for animals where it would otherwise steer round them
     * @return controls that follow the road and avoid traffic and rivals
     */
    CarInput autopilot( bool assist = false ) const;

    /** @brief Turns this frame's collected events into sound, particles, popups and score. */
    void handleEvents();

    /**
     * @brief What happened with the clubs' packs and the other motorcyclists this frame (GamePacks.cpp).
     * @param[in] scoring  points count
     */
    void packEvents( bool scoring );

    /** @brief The ring of the seconds it takes to ride with a pack (GamePacks.cpp). */
    void drawPackRing() const;

    /** @brief The club whose patch the chosen machine's rider wears.
     * @return its number in clubs() (-1: none, or no chopper)
     */
    int wornPatch() const;

    /**
     * @brief Moves the camera.
     * @param[in] dt  seconds
     */
    void updateCamera( float dt );

    /**
     * @brief Emits smoke, dust, spray and flames.
     * @param[in] dt  seconds
     */
    void emitParticles( float dt );

    /**
     * @brief Whether car washes may stand by the road (not where a time or a place against others is at stake).
     * @return true in endless runs and TRAVEL
     */
    bool washesStand() const;

    /** @brief A run begins: clean, or with the travelling car's dirt. */
    void startTraces();

    /**
     * @brief The car gathers dirt.
     * @param[in] dt    seconds
     * @param[in] env   the weather
     * @param[in] surf  the ground
     */
    void soilCar( float dt, const Environment &env, const Surface &surf );

    /**
     * @brief The wash and the stickers move on.
     * @param[in] h  seconds
     */
    void updateTraces( float h );

    /**
     * @brief A souvenir of a country, now and then.
     * @param[in] country  whose (nullptr: none)
     * @param[in] chance   decides whether
     * @param[in] sure     certainly, if it is new
     */
    void giveSouvenir( const char *country, uint64_t chance, bool sure );

    /**
     * @brief Puts the dirt, the stickers and the wash into the picture.
     * @param[in,out] in  what the frame shows
     */
    void traceScene( SceneInput &in );

    /**
     * @brief Emits a burst of sparks.
     * @param[in] at     where
     * @param[in] count  how many
     * @param[in] speed  how fast
     */
    void sparks( const Vec3d &at, int count, float speed );

    /**
     * @brief Sparks where two vehicles met, and a little low dust.
     * @param[in] e  the collision
     */
    void crashEffects( const CrashEvent &e );

    /** @brief Feeds the engine sound. */
    void updateAudio();

    /** @brief Hears the sources beside the road (data/sounds.txt). */
    void updatePlaceSounds();

    /**
     * @brief Counts kilometres, discovered biomes and what they unlock.
     * @param[in] ds  metres driven this frame
     */
    void progress( double ds );

    /**
     * @brief Shows a message.
     * @param[in] text   big line
     * @param[in] sub    small line
     * @param[in] color  colour
     * @param[in] size   size factor
     * @param[in] life   seconds
     * @param[in] minor  news for the ticker on the left instead of the middle of the screen
     */
    void popup( const std::string &text, const std::string &sub, Color color, float size = 1.0f, float life = 2.2f,
                bool minor = false );

    /** @brief Switches between window and fullscreen. */
    void toggleFullscreen();

    /** @brief Saves the settings and applies volumes. */
    void settingsChanged();

    /** @brief Saves the records. */
    void saveRecords() const;

    /**
     * @brief The weather front over a point of the road: a few per hundred kilometres, of the kind the place's climate
     *        brings, rising and falling over a kilometre or two.
     * @param[in]  s     distance along the road
     * @param[out] type  the front's kind
     * @return its strength 0..1
     */
    float frontAt( double s, WeatherE &type ) const;

    /**
     * @brief The local hour the sky shows (the tour clock: the time zone of the place; or the fixed hour chosen).
     * @return 0..24, or -1 for the place's own light
     */
    float wantedHour() const;

    /**
     * @brief The air and light at a point of the road: the place, blended between stages, at the hour, in the weather.
     * @param[in] s  distance along the road
     * @return the environment
     */
    Environment sceneEnvironment( double s ) const;

    /** @brief Dresses the player's car as the garage says and keeps the choice. */
    void applyLivery();

    /**
     * @brief Adds career points.
     * @param[in] points  how many
     */
    void earn( int64_t points );

    /**
     * @brief Saves the picture just rendered as the current place's postcard (before the HUD is drawn).
     * @param[in] biome  the place
     */
    void takePostcard( BiomeE biome );

    /** @brief Frees the postcard pictures the passport loaded. */
    void unloadPostcards();

    /** @brief Starts today's track: a world tour from a seed of the date, with a twist of the day. */
    void startDaily();

    /**
     * @brief Starts a rally.
     * @param[in] index  which (rallies())
     */
    void startRally( int index );

    /**
     * @brief Plays the recorded last minute from the roadside cameras.
     * @param[in] back  the screen to return to
     */
    void startReplay( StateE back );

    /**
     * @brief Advances the replay.
     * @param[in] dt  seconds
     */
    void replayStep( float dt );

    /** @brief Ends the replay and returns to the results. */
    void endReplay();

    /**
     * @brief The replay's camera: roadside posts, a helicopter, the chase camera.
     * @return true if it placed the camera
     */
    bool replayCamera();

    /**
     * @brief The photo mode's camera and controls.
     * @param[in] dt  seconds
     */
    void photoStep( float dt );

    /** @brief Saves the picture just rendered as a photo (and the place's postcard). */
    void takePhoto();

    /**
     * @brief The choices after a time attack.
     * @return their labels
     */
    std::vector<std::string> gameOverItems() const;

    /**
     * @brief Today as YYYYMMDD.
     * @return the date
     */
    static int today();

    /**
     * @brief The station the radio should play now (the biome's in automatic mode).
     * @param[in] seed  the track about to begin (a place may have several stations)
     * @return 0..stationCount()-1, stationCount() for the music files
     */
    int wantedStation( uint64_t seed ) const;

    /**
     * @brief Starts a track and shows what plays.
     * @param[in] seed     the track's seed
     * @param[in] station  the station
     */
    void playMusic( uint64_t seed, int station );

    /** @brief Steps the radio to the next station (automatic, the eight, the music files). */
    void nextStation();

    /**
     * @brief The radio setting as text.
     * @return "AUTO", a station's name or "MY MUSIC"
     */
    std::string radioName() const;

    // ---- The courier career (GameCareer.cpp) --------------------------------------------------------------

    /** @brief The board, or the beginning (the save is read the first time). */
    void openCareer();

    /** @brief Draws up the offers of the present place. */
    void careerRefresh();

    /** @brief Writes the career's save (not while testing). */
    void careerSave() const;

    /** @brief The rows of the board.
     * @return offers by number, the rest by CareerRowE */
    std::vector<int> careerRows() const;

    /** @brief Begins a new career as chosen. */
    void careerBegin();

    /** @brief Puts the player into a vehicle of the career, or back into the garage's.
     * @param[in] vehicle  carSpec(), or -1 for the garage's */
    void careerVehicle( int vehicle );

    /** @brief Drives the career's job, from where it stands. */
    void careerDrive();

    /** @brief One step of a job: the vehicle's factors, spoiling, a passenger.
     * @param[in] h  seconds */
    void careerStep( float h );

    /** @brief What this frame's collisions and landings did to the goods and the purse. */
    void careerEvents();

    /** @brief The destination is reached. */
    void careerArrive();

    /** @brief Pays the job and shows the delivery. */
    void careerDeliver();

    /** @brief SAVE AND QUIT in the middle of a job. */
    void careerSaveRun();

    /** @brief Gives the job up: another day, another board. */
    void careerAbandon();

    /** @brief The menus of the board, the workshop and the delivery.
     * @param[in] m  menu input */
    void careerMenus( const MenuInput &m );

    /** @brief Draws the beginning or the board. */
    void drawCareer();

    /** @brief Draws the workshop. */
    void drawWorkshop();

    /** @brief Draws a delivery. */
    void drawDelivery();

    /** @brief The HUD of a job: time left, the goods, their condition. */
    void drawCareerHud();

    /** @brief Testing: opens a screen of a made-up career (--career). */
    void careerHook();

    // ---- Screens (GameUi.cpp) ------------------------------------------------------------------------------

    /**
     * @brief Handles the menu of the current state.
     * @param[in] m  menu input
     */
    void menus( const MenuInput &m );

    /**
     * @brief A settings item's label.
     * @param[in] item  the item
     * @return its label
     */
    const char *settingLabel( SettingE item ) const;

    /**
     * @brief A settings item's value as text.
     * @param[in] item  the item
     * @return the value
     */
    std::string settingValue( SettingE item ) const;

    /**
     * @brief Changes a setting.
     * @param[in] item  the item
     * @param[in] dir   -1 or +1
     */
    void changeSetting( SettingE item, int dir );

    /**
     * @brief A Track Lab item's value as text.
     * @param[in] item  the item
     * @return the value
     */
    std::string labValue( LabE item ) const;

    /**
     * @brief Changes a Track Lab value.
     * @param[in] item  the item
     * @param[in] dir   -1 or +1
     */
    void changeLab( LabE item, int dir );

    /** @brief Draws the frame. */
    void draw();

    /** @brief Draws the HUD of a run or a race. */
    void drawHud();

    /** @brief Starts the world tour without a clock, where the last tour stopped. */
    void startTravel();

    /** @brief Announces the achievements just earned, and keeps them. */
    void checkAchievements();

    /**
     * @brief The passport's page of achievements.
     * @param[in] x,y,w,h  where
     */
    void drawAchievements( float x, float y, float w, float h );

    /** @brief The interior in the cockpit view: pillars, mirror, dashboard, dials, the wheel and the country's ornament. */
    void drawCockpit();

    /**
     * @brief Draws the minimap of the road ahead.
     * @param[in] x  left
     * @param[in] y  top
     * @param[in] w  width
     * @param[in] h  height
     */
    void drawMinimap( float x, float y, float w, float h );

    /**
     * @brief Draws a menu.
     * @param[in] title  heading
     * @param[in] items  labels
     * @param[in] values value texts (empty: none)
     * @param[in] y      top of the menu
     * @param[in] rows   row height against the usual (long menus a little tighter)
     * @param[in] below  what to keep free under the menu and its key hints (pixels)
     * @param[in] aside  at the right of the screen, narrower: the garage's, beside the vehicle
     */
    void drawMenu( const char *title, const std::vector<std::string> &items, const std::vector<std::string> &values,
                   float y, float rows = 1.0f, float below = 0.0f, bool aside = false );

    /** @brief Draws the title screen. */
    void drawTitle();

    /** @brief Draws the results of a time attack. */
    void drawResults();

    /** @brief Draws a race's result, the standings, or the championship's end. */
    void drawRaceResults();

    /** @brief Draws the Track Lab. */
    void drawLab();

    /** @brief Draws the code entry. */
    void drawCodeEntry();

    /** @brief Draws the initials entry. */
    void drawInitials();

    /** @brief Draws the records screen. */
    void drawRecords();

    /** @brief Draws the garage. */
    void drawGarage();

    /** @brief Opens the planner on its first page. */
    void openPlanner();
    /** @brief Frees the planner's painted world. */
    void closePlannerMap();
    /** @brief Paints the world for the planner, if it is not there. */
    void ensurePlannerMap();
    /** @brief Plans the three proposals for what is asked and shows them. */
    void plannerProposals();
    /** @brief Draws two places by lot and shows their proposals. */
    void plannerSurprise();
    /**
     * @brief The lines of the planner's first page.
     * @return them
     */
    std::vector<std::string> plannerHomeItems() const;
    /**
     * @brief Goes to the map to pick.
     * @param[in] goal  the destination, else the start
     */
    void plannerPick( bool goal );
    /**
     * @brief A place was picked, on the map or in the lists.
     * @param[in] place  which
     */
    void plannerChosen( BiomeE place );
    /**
     * @brief One frame of the planner.
     * @param[in] m  the menu input
     */
    void plannerStep( const MenuInput &m );
    /**
     * @brief One frame of picking on the map.
     * @param[in] m  the menu input
     */
    void plannerMapStep( const MenuInput &m );
    /**
     * @brief Whether vehicle and paint are unlocked; says so if not.
     * @return true if they are
     */
    bool drivingAllowed();
    /** @brief Draws the planner. */
    void drawPlanner();
    /** @brief Draws the three proposals. */
    void drawProposals();
    /**
     * @brief Drives a planned journey.
     * @param[in] request  which
     * @param[in] places   its chain where it is kept from before (nullptr: planned now)
     */
    void startPlanned( const RouteRequest &request, const std::vector<BiomeE> *places = nullptr );
    /**
     * @brief A stage of a planned journey begins: the next place is announced.
     * @param[in] stage  the stage
     */
    void plannedStage( int stage );
    /** @brief A planned journey is finished: its best time. */
    void plannedFinished();
    /** @brief Saves the planned journey where it stands and goes to the title. */
    void savePlanned();
    /**
     * @brief Goes on with the saved journey.
     * @return false if there is none that can be driven
     */
    bool resumePlanned();
    /** @brief Draws the results of a planned journey. */
    void drawPlannedResults();
    /**
     * @brief Opens the code screen.
     * @param[in] text         what stands there at first (dashes left out)
     * @param[in] fromPlanner  it goes back to the planner
     */
    void openCodeEntry( const std::string &text, bool fromPlanner );

    /**
     * @brief The journey --plan asks for.
     * @param[out] request  it
     * @return false without a usable --plan
     */
    bool requestFromOptions( RouteRequest &request ) const;

    /** @brief Draws the rally list. */
    void drawRallies();

    /** @brief Draws the sentence about the place just arrived at, under its name. */
    void drawGuide();

    /**
     * @brief Whether something else has the middle of the screen, or the guide is not wanted now.
     * @return true if the sentence has to wait
     */
    bool guideHeld() const;

    /** @brief Draws the pause menu, the present place's sentence under it where there is room. */
    void drawPauseMenu();

    /** @brief Draws the passport. */
    void drawPassport();

    /**
     * @brief Draws the world tour on a map: the route, the places seen, the slices of the globe.
     * @param[in] x  left
     * @param[in] y  top
     * @param[in] w  width
     * @param[in] h  height
     */
    void drawWorldMap( float x, float y, float w, float h );

    /**
     * @brief Draws a page of country stamps.
     * @param[in] x  left
     * @param[in] y  top
     * @param[in] w  width
     * @param[in] h  height
     */
    void drawStamps( float x, float y, float w, float h );

    /**
     * @brief Draws a page of postcards.
     * @param[in] x  left
     * @param[in] y  top
     * @param[in] w  width
     * @param[in] h  height
     */
    void drawPostcards( float x, float y, float w, float h );

    /**
     * @brief Draws the passport's regions: the countries driven state by state and how many of their states were seen.
     * @param[in] x  left
     * @param[in] y  top
     * @param[in] w  width
     * @param[in] h  height
     */
    void drawRegions( float x, float y, float w, float h );

    /**
     * @brief The countries the tour drives region by region (at least two regions each), in the order it meets them.
     * @param[in] all  every country of the tour (the passport): one without regions counts as a region of its own
     * @return them, with what has been seen
     */
    std::vector<RegionRow> regionRows( bool all = false ) const;

    /**
     * @brief Draws one country of the passport's regions: every region, ticked where you have been.
     * @param[in] row  the country
     * @param[in] x    left
     * @param[in] y    top
     * @param[in] w    width
     * @param[in] h    height
     */
    void drawCountry( const RegionRow &row, float x, float y, float w, float h );

    /**
     * @brief Draws the passport's album: a photo of each landmark passed.
     * @param[in] x  left
     * @param[in] y  top
     * @param[in] w  width
     * @param[in] h  height
     */
    void drawAlbum( float x, float y, float w, float h );

    /** @brief Saves the frame as the album's photo of the landmark coming into view. */
    void takeAlbumPhoto();

    /**
     * @brief Starts a journey.
     * @param[in] index  into journeys()
     */
    void startJourney( int index );

    /**
     * @brief How the seasons run, as the settings say.
     * @return the clock
     */
    SeasonClock seasonClock() const;

    /**
     * @brief What the run knows about time (data/customs.txt, "on" and "from"): nothing comes at its time where times
     *        or ghosts are compared (races, rallies, the daily challenge, a track that has a ghost, Track Lab tracks).
     * @param[in] startS  where the run begins
     * @return the calendar
     */
    Calendar calendar( double startS ) const;

    /** @brief Saves the endless run where it stands and goes to the title (the pause menu's SAVE AND QUIT). */
    void saveRun();

    /**
     * @brief Continues the saved endless run where it stopped: the place on the road, the clock, the score.
     * @return true if there was one
     */
    bool resumeRun();

    /**
     * @brief The pause menu's items.
     * @return them, in order
     */
    std::vector<std::string> pauseItems() const;

    /** @brief Opens the garage in the middle of a drive (the pause menu's GARAGE). */
    void openGarage();

    /** @brief Back from the garage to the paused drive, in the vehicle chosen there. */
    void closeGarage();

    /**
     * @brief Whether the drive stands still behind the garage (and its number plate).
     * @return true if the garage was opened from the pause menu
     */
    bool garageInDrive() const
    {
        return m_garageReturn == StateE::PAUSED && ( m_state == StateE::GARAGE || m_state == StateE::PLATE_ENTRY );
    }

    /** @brief Puts every setting back to its default (the car and the best runs stay). */
    void resetSettings();

    /** @brief Forgets everything driven: the records, the postcards, photos, album and ghosts, the saved run. */
    void eraseProgress();

    /** @brief Reads the data files again (F5): places, countries, the route, the shapes; the road is built anew. */
    void reloadGameData();

    /** @brief Opens the landmark viewer (F6). */
    void openViewer();

    /** @brief Leaves the landmark viewer for where it was opened. */
    void closeViewer();

    /**
     * @brief Moves the landmark viewer on: browsing, turning, zooming.
     * @param[in] mi  the menu keys
     * @param[in] dt  seconds
     */
    void viewerStep( const MenuInput &mi, float dt );

    /** @brief Builds the viewer's model, coloured as its first place paints it, and the ground under it. */
    void buildViewerMesh();

    /**
     * @brief Turns the scene into the viewer's: the model alone on its place's ground, under its place's sky.
     * @param[in,out] in   the scene
     * @param[out]    cam  the camera round the model
     */
    void viewerScene( SceneInput &in, CameraView &cam );

    /**
     * @brief Draws the model sheet asked for on the command line in place of the game (--model-sheet).
     * @param[in,out] in    the scene
     * @param[out]    view  the camera
     */
    void sheetScene( SceneInput &in, CameraView &view );

    /** @brief Draws the viewer's labels. */
    void drawViewer();

    /**
     * @brief The car is aboard a ferry or a car train: the crossing begins (in the title's demo it is over at once).
     * @param[in] xc  the crossing
     */
    void startCrossing( const Crossing &xc );

    /** @brief The crossing is over: the car stands aboard at the far quay, the clock runs again. */
    void finishCrossing();

    /**
     * @brief Waits for the vehicles of the place at a distance (Models::needTraffic()); a bench run says so if it had to.
     * @param[in] s  the distance along the road
     */
    void needTrafficAt( double s );

    /**
     * @brief Has what drives and runs on rails in this stage and the next ones built ahead of time, and uploads what is
     *        ready.
     */
    void prepareVehicles();

    /**
     * @brief Moves the crossing on; the far side is built meanwhile.
     * @param[in] mi  the menu keys (skip)
     */
    void crossingStep( const MenuInput &mi );

    /** @brief Builds what the crossing shows: the vessel, the water and the coasts, gulls, or the tunnel. */
    void buildCrossingScene();

    /** @brief Builds the flight's scene: the sea, its ice, the mountains at both ends and the plane (GameSled.cpp). */
    void buildFlightScene();

    /**
     * @brief The flight in the crossing's time: the plane on skis over ice, floes, sea and the first mountains.
     * @param[in,out] in   the scene
     * @param[out]    cam  the camera
     */
    void flightScene( SceneInput &in, CameraView &cam );

    /** @brief Forgets the crossing's meshes. */
    void unloadCrossingScene();

    /**
     * @brief Turns the scene into the crossing's: the ship at sea under the sky between the coasts, or the train in
     *        its tunnel.
     * @param[in,out] in   the scene
     * @param[out]    cam  the camera
     */
    void crossingScene( SceneInput &in, CameraView &cam );

    /** @brief Draws the crossing's labels. */
    void drawCrossing();

    /**
     * @brief Fireworks over the land ahead, at night while a festival brings them.
     * @param[in] dt  seconds
     */
    void fireworks( float dt );

    /**
     * @brief A garage item's value as text.
     * @param[in] item  the item
     * @return the value, with (LOCKED) where it is
     */
    std::string garageValue( GarageE item ) const;

    /**
     * @brief Changes a garage item.
     * @param[in] item  the item
     * @param[in] dir   -1 or +1
     */
    void changeGarage( GarageE item, int dir );

    /** @brief Draws the messages in the middle of the screen. */
    void drawPopups();

    // ---- Two players (GameTwo.cpp) -----------------------------------------------------------------------------

    /**
     * @brief While one lasts, the second player's things stand in the game's members and the first one's in m_two
     *        (Seat.h); the other way round again afterwards.
     */
    struct SeatTurn
    {
        Game &m_game;   ///< whose members
        bool  m_on;     ///< whether it swapped

        /**
         * @brief Begins the other seat's turn.
         * @param[in,out] game  the game
         * @param[in]     on    false: nothing happens
         */
        explicit SeatTurn( Game &game, bool on = true ) : m_game( game ), m_on( on )
        {
            if ( m_on ) m_game.swapSeat();
        }

        /** @brief Ends it. */
        ~SeatTurn()
        {
            if ( m_on ) m_game.swapSeat();
        }

        SeatTurn( const SeatTurn & ) = delete;              ///< one turn, one end
        SeatTurn &operator=( const SeatTurn & ) = delete;   ///< likewise
    };

    /** @brief Trades the two seats' members. */
    void swapSeat();

    /**
     * @brief The distance of the car in front (with one player, the car's).
     * @return metres
     */
    double leadS() const;

    /**
     * @brief The distance of the car behind (with one player, the car's).
     * @return metres
     */
    double trailS() const;

    /** @brief Shows the set-up screen of two players. */
    void openTwoSetup();

    /**
     * @brief Starts what the set-up screen says.
     * @param[in] behind  the second car starts so far behind the first (testing)
     */
    void startTwo( double behind );

    /** @brief Back to one player. */
    void endTwo();

    /**
     * @brief The second seat's part at the start of a frame's simulation: events cleared, its controls read.
     * @param[in] autopilotOn  both drive themselves
     */
    void twoBeginFrame( bool autopilotOn );

    /**
     * @brief The two cars touch.
     * @param[in] h  the step
     */
    void twoContact( float h );

    /**
     * @brief The rules of a step with two: finish lines, the gap, the duel's end, the tour's road.
     * @param[in] h  the step
     */
    void twoRules( float h );

    /** @brief After a ferry or a car train: the second car beside the first. */
    void twoLanding();

    /**
     * @brief The weather on the second car's road.
     * @param[in] dt  the frame's time
     */
    void twoWeather( float dt );

    /**
     * @brief Whether the window is split now.
     * @return true while two drive
     */
    bool twoViews() const;

    /**
     * @brief Adds the other player to the scene of the seat whose turn it is.
     * @param[in,out] in  the scene
     */
    void twoScene( SceneInput &in );

    /**
     * @brief Draws the display of one half.
     * @param[in] seat  whose
     * @param[in] r     its part of the window
     */
    void drawSeatHud( int seat, const Rectangle &r );

    /**
     * @brief Draws the two halves and what lies over both, and ends the frame.
     * @param[in] lastFrame  the run's last frame (screenshots)
     * @param[in] drawStart  when the drawing began
     */
    void drawTwo( bool lastFrame, double drawStart );

    /**
     * @brief The set-up screen's controls.
     * @param[in] m  either player's menu input
     */
    void twoSetupMenu( const MenuInput &m );

    /** @brief Draws the set-up screen. */
    void drawTwoSetup();

    /**
     * @brief The duel's results' controls.
     * @param[in] m  either player's menu input
     */
    void twoResultsMenu( const MenuInput &m );

    /** @brief Draws the duel's results. */
    void drawTwoResults();

    // ---- The parts of a step and a frame that two players need apart -------------------------------------------

    /**
     * @brief The car's part of a step before the world moves.
     * @param[in] h   the step
     * @param[in] in  its controls
     */
    void carStep( float h, const CarInput &in );

    /**
     * @brief The world's part of a step: traffic, people, police, trains, rivals.
     * @param[in] h  the step
     */
    void worldStep( float h );

    /**
     * @brief The people and animals around the car, and what happens to them.
     * @param[in] h  the step
     */
    void peopleStep( float h );

    /**
     * @brief The car against what stands beside the road, after the world has moved.
     * @param[in] h  the step
     */
    void carSolids( float h );

    /**
     * @brief The step's end: the clock and the rules of the run.
     * @param[in] h  the step
     */
    void finishStep( float h );

    /**
     * @brief The frame's part of one car's controls: horn, headlights, brakes, camera, messages.
     * @param[in] dt  seconds
     */
    void seatFrame( float dt );

    /**
     * @brief What the engine of the car is doing, for the sound.
     * @return its state
     */
    EngineState engineState() const;

    /**
     * @brief Gathers what the camera of the seat whose turn it is sees.
     * @param[out] in  the scene
     */
    void buildScene( SceneInput &in );

    /**
     * @brief The end of drawing a frame: radio, statistics, screenshots.
     * @param[in] lastFrame  the run's last frame
     * @param[in] drawStart  when the drawing began
     */
    void finishDraw( bool lastFrame, double drawStart );

    /** @brief Draws the settings menu. */
    void drawSettings();

    // ---- State -------------------------------------------------------------------------------------------

    std::unique_ptr<Seat> m_two;               ///< the second player's seat, while two drive
    int                   m_seatNow = 0;       ///< whose turn it is: 0, or 1 inside a SeatTurn
    TwoSetup              m_twoSetup;          ///< what the set-up screen says
    std::vector<int>      m_twoPlaces;         ///< the places it offers a duel
    int                   m_twoCursor[2] = {}; ///< each one's row there
    bool                  m_twoReady[2] = {};  ///< and whether ready
    int                   m_twoWins[2] = {};   ///< duels won since the program started
    int                   m_twoWinner = 0;     ///< of the last duel
    int                   m_twoPads = 0;       ///< gamepads when the drive began
    std::string           m_twoNote;           ///< why it paused by itself
    CarInput              m_seatIn;            ///< the second player's controls of this frame
    float                 m_ownTime = 0.0f;    ///< time at the duel's line
    int                   m_soloCar = 0;       ///< the vehicle chosen for one player
    int                   m_soloPaint = 0;     ///< and its paint
    int                   m_soloCamera = 0;    ///< and camera
    Settings     &m_settings;     ///< the player's settings
    CareerPlay    m_cp;   ///< the courier career
    Tuning        m_tuningBase;   ///< tuning.ini before the difficulty
    LaunchOptions m_options;      ///< the command line
    Records       m_records;      ///< top ten, kilometres, unlocks
    Ghost         m_ghost;        ///< the best drive of the current track

    Models                 m_models;               ///< meshes
    Renderer               m_renderer;             ///< drawing
    World                  m_world;                ///< chunks
    std::unique_ptr<Track> m_track;                ///< the road
    PlayerCar              m_car;                  ///< the player
    Traffic                m_traffic;              ///< the others
    Pedestrians            m_pedestrians;          ///< the people on foot
    Critters               m_critters;             ///< the birds that fly up and the dogs that run along
    Roamers                m_roamers;              ///< the animals that move about in a national park
    FieldHands             m_fieldHands;           ///< the machines and people at work on the fields
    Players                m_players;              ///< the players of the games beside the villages
    PedestrianEvents       m_pedEv;                ///< what happened between the car and them this step
    std::vector<CrashEvent> m_replayCrashes;   ///< the collisions not yet in a frame of the replay
    float                  m_replayTestAt = 0.0f;   ///< testing: the race time at which the replay starts (0: none)
    float                  m_hazardPhase = 0.0f;   ///< testing: shifts the hazard lights' blinking to begin lit
    bool                   m_crashTest = false;   ///< testing a collision (--action crash_...): the autopilot stops after it
    Police                 m_police;               ///< the patrol car of the world tour
    HabitWatch             m_habits;               ///< the opening bridge and the points for speed bumps
    bool                   m_habitTest = false;    ///< --find bump|ford|drawbridge: wherever a place has them
    bool                   m_wasInFord = false;    ///< in a ford at the last step (the splash going in)
    TideRun                m_tide;                 ///< the tide of the causeway driven on (Tide.h)
    int                    m_bumpEvent = 0;        ///< this frame's speed bump: 1 rocked over, 2 hopped
    float                  m_greetBack = 0.0f;     ///< seconds the player's rider still greets
    float                  m_greetRest = 0.0f;     ///< seconds until they greet again
    Passenger              m_passenger;            ///< the hitchhiker of the moment
    LocalHero              m_hero;                 ///< the local hero of the moment
    LocalHero              m_thief;                ///< the car thief of a police officer's job
    TrainRace              m_train;                ///< the race against a fast train
    RailTraffic            m_rail;                 ///< the trains that pass on a ground line
    GateRun                m_gateRun;              ///< the level crossing ahead
    Spectacle              m_sky;                  ///< the spectacle over the road
    int                    m_delivered = 0;        ///< hitchhikers taken where they wanted to go this run
    Race                   m_race;                 ///< rivals and the championship
    LeagueState            m_lg;                   ///< the league
    Particles              m_particles;            ///< effects
    Audio                  m_audio;                ///< sound
    Input                  m_input;                ///< controls
    Haptics                m_haptics;              ///< rumble
    bool                   m_showStats = false;    ///< the F3 overlay
    float                  m_frameMsPeak = 0.0f;   ///< the slowest frame lately
    float                  m_cpuUpdateMs = 0.0f;   ///< CPU: the game's step, smoothed
    float                  m_cpuDrawMs = 0.0f;     ///< CPU: building and sending the picture, smoothed
    float                  m_cpuRenderMs = 0.0f;   ///< CPU: of that, the renderer sending the 3D picture, smoothed
    float  m_cpuOverlayMs = 0.0f;                  ///< CPU: of that, the 2D layer on top (HUD, popups, menus), smoothed
    double m_overlayStart = 0.0;                   ///< when this frame's 2D layer began (GetTime)
    float  m_cpuSwapMs = 0.0f;                     ///< CPU: waiting in the buffer swap, smoothed
    double m_frameStart = 0.0;                     ///< when this frame began (GetTime)

    /** @brief A benchmark's sums (--bench). */
    struct Bench
    {
        bool               m_on = false;        ///< measuring has begun
        std::vector<float> m_frames;            ///< every frame's milliseconds
        double             m_update = 0.0;      ///< CPU milliseconds of the updates, summed
        double             m_draw = 0.0;        ///< of the drawing
        double             m_render = 0.0;      ///< of the 3D part of it
        double             m_overlay = 0.0;     ///< of the 2D part
        double             m_swap = 0.0;        ///< of the buffer swaps
        double             m_triangles = 0.0;   ///< the chunks' triangles summed
        int                m_traffic = 0;       ///< vehicles summed
        int                m_crashes = 0;       ///< hard hits: things beside the road, traffic, rivals
        int                m_scrapes = 0;       ///< rails and barriers touched
        float              m_offroad = 0.0f;    ///< seconds off the tarmac
        float              m_drifting = 0.0f;   ///< seconds in a drift (deeper than half)
        float              m_drafting = 0.0f;   ///< seconds in a slipstream (deeper than half)
        double             m_from = -1.0;       ///< where the car was when measuring began (m)
        int                m_met = 0;           ///< oncoming vehicles that went by
        int                m_closeCalls = 0;    ///< of them missed close and fast
        int                m_headOn = 0;        ///< crashes into what came the other way
        std::vector<std::string> m_log;         ///< each crash: where, how, and the traffic around
        FrameCounter       m_slow;              ///< the slow frames and the worst one
    } m_bench;                                  ///< the benchmark's sums

    /**
     * @brief Notes a crash for the benchmark's report: where the car is and what drives around it.
     * @param[in] what  what it hit
     */
    void benchNote( const char *what );

    /** @brief Writes the benchmark's report (--bench). */
    void writeBench() const;
    bool m_audioOk = false;   ///< sound works

    StateE m_state = StateE::TITLE;            ///< where the game is
    ModeE  m_mode = ModeE::ENDLESS;            ///< what is being played
    StateE m_settingsReturn = StateE::TITLE;   ///< where the settings menu returns to
    StateE m_pauseReturn = StateE::RACE;       ///< where the pause menu returns to
    StateE m_garageReturn = StateE::TITLE;     ///< where the garage returns to: the title or the pause menu
    int    m_garageCar = 0;                    ///< the vehicle driven when it was opened from there
    int    m_returnIndex = 0;                  ///< menu item to restore after the settings
    float  m_stateTime = 0.0f;                 ///< seconds in this state
    float  m_time = 0.0f;                      ///< seconds since start
    float  m_dt = 0.0f;                        ///< this frame's time
    int    m_menuIndex = 0;                    ///< selected menu item
    int    m_carIndex = 0;                     ///< chosen car
    int    m_paintIndex = 0;                   ///< chosen paint
    bool   m_quit = false;                     ///< close the game
    bool   m_demo = true;                      ///< the run is the title's demo
    int    m_endlessStart =
        0;   ///< the title's endless run: 0 resume the saved run, 1 from where the tour stopped, 2 a new tour
    std::string               m_savedPlace;        ///< where the saved run stands (an ID; empty: none saved)
    int                       m_armed = -1;        ///< the settings item waiting for a second press (SettingE; -1 none)
    float                     m_armedAt = 0.0f;    ///< when it was pressed
    int                       m_viewerIndex = 0;   ///< the landmark viewer's model (a LANDMARK variant)
    int                       m_viewerBuilt = -1;       ///< the model its meshes show (-1: none)
    Mesh                      m_viewerMesh{};           ///< that model
    Mesh                      m_sheetMesh{};            ///< the model sheet (--model-sheet)
    Vector3                   m_sheetEye{};             ///< where it is looked at from
    Vector3                   m_sheetTarget{};          ///< and at what
    float                     m_sheetFov = 28.0f;       ///< its field of view (degrees)
    Mesh                      m_viewerGround{};         ///< the ground under it
    int                       m_viewerPlace = -1;       ///< the place whose sky and ground it shows (-1: none uses it)
    std::vector<const char *> m_viewerPlaces;           ///< the places that show it
    Vector3                   m_viewerSize{};           ///< its half sizes
    std::array<Color, 3>      m_viewerKeys{};           ///< its key colours A, B, C there (all zero: none)
    float                     m_viewerCenterY = 0.0f;   ///< the height the camera looks at
    float                     m_viewerYaw = 0.6f;       ///< the camera round it
    float                     m_viewerPitch = 0.22f;    ///< and above it
    float                     m_viewerZoom = 1.0f;      ///< and how near
    int                       m_tourShots = 0;          ///< testing (--shape-tour): pictures saved so far
    int                       m_tourFrames = 0;         ///< frames the current model has stood
    size_t                    m_tourStop = 0;           ///< testing (--place-tour): the stop being shown
    bool                      m_tourOn = false;         ///< its picture is taken: on to the next
    std::string               m_tourName;               ///< its picture's name
    float                     m_tourSeconds = 0.0f;     ///< how long each stop lasts (--quit-after)
    StateE                    m_viewerReturn = StateE::TITLE;   ///< where it goes back to
    Crossing                  m_crossing;                       ///< the ferry or car train the car is aboard
    Environment               m_crossEnvA{};                    ///< the light at the quay
    Environment               m_crossEnvB{};                    ///< and at the far one
    Mesh                      m_crossVessel{};                  ///< the ship or the train
    Mesh                      m_crossWater{};                   ///< the sea (the tunnel for a train)
    Mesh                      m_crossCoastA{};                  ///< the coast left behind
    Mesh                      m_crossCoastB{};                  ///< the coast ahead
    Mesh                      m_crossGull{};                    ///< a gull
    Mesh                      m_crossIce{};                     ///< floes and icebergs, towards Antarctica
    Mesh                      m_crossProps{};                   ///< the plane's propellers in their second position
    float                     m_fireworkIn = 0.0f;              ///< seconds to the next firework
    int m_albumWanted = -1;   ///< the landmark to photograph on the next frame (a LANDMARK variant)
    std::map<std::string, Texture2D> m_albumTex;       ///< photos loaded for the passport
    int                              m_journey = -1;   ///< the journey driven (with ModeE::RALLY), -1 none

    // The track being driven.
    TrackSetup  m_setup;      ///< its setup
    std::string m_code;       ///< its code
    uint64_t    m_seed = 1;   ///< its seed

    // A time attack.
    float  m_timeLeft = 0.0f;         ///< seconds on the clock
    bool   m_timeUp = false;          ///< the clock reached zero
    float  m_timeUpFor = 0.0f;        ///< seconds since then
    double m_score = 0.0;             ///< points
    double m_lastS = 0.0;             ///< distance at the last step (scoring)
    double m_startS = 0.0;            ///< where the run began
    double m_nextCheckpoint = 0.0;    ///< distance of the next checkpoint
    int    m_checkpoints = 0;         ///< checkpoints passed
    int    m_stage = 0;               ///< current stage
    uint64_t m_dropRound = 0;         ///< World::rounds() when the last stage's data shapes were taken out
    int    m_overtakes = 0;           ///< cars passed
    int    m_nearMisses = 0;          ///< close passes
    int    m_combo = 1;               ///< score multiplier
    float  m_comboTimer = 0.0f;       ///< seconds until the combo resets
    float  m_topSpeed = 0.0f;         ///< fastest speed of the run (m/s)
    bool   m_newBest = false;         ///< the run beat the record
    bool   m_newGhost = false;        ///< the run became the track's ghost
    int    m_rank = -1;               ///< place in the top ten (-1 none)
    bool   m_finishedTrack = false;   ///< a fixed-length time attack reached its finish
    int    m_lastWarning = 99;        ///< last second a warning beeped
    int    m_lastCount = 4;           ///< last countdown number shown

    // A race.
    float                   m_raceTime = 0.0f;      ///< seconds since the start
    bool                    m_finished = false;     ///< the player crossed the line
    float                   m_finishedFor = 0.0f;   ///< seconds since
    int                     m_place = 0;            ///< the player's final place
    std::vector<ResultLine> m_results;              ///< the race's result
    int                     m_resultPage = 0;       ///< 0 result, 1 standings, 2 championship end
    RaceEvents              m_raceEv;               ///< rival events this frame

    // Track Lab, code entry, initials.
    TrackSetup  m_lab;               ///< the lab's setup
    std::string m_codeText;          ///< the code being typed (16 places, the unused ones blank)
    std::string m_plateEdit;         ///< the plate being typed (PlateLength characters)
    int         m_plateCursor = 0;   ///< where in it

    /** @brief The plate editor. */
    void drawPlateEntry();
    int         m_codeCursor = 0;      ///< the character being edited
    std::string m_codeError;           ///< why a code was refused
    PlannerScreen m_planner;             ///< the planner, and the planned journey driven
    std::string m_initials = "AAA";    ///< the name being entered
    int         m_initialCursor = 0;   ///< the letter being edited

    // Collected during the physics steps.
    TrafficEvents                 m_ev;                    ///< traffic events this frame
    float                         m_crash = 0.0f;          ///< crash strength this frame
    bool                          m_scraping = false;      ///< touching a guard rail
    bool                          m_wasScraping = false;   ///< ... last frame
    float                         m_scrapeSide = 0.0f;     ///< which side
    bool                          m_landed = false;        ///< touched down this frame
    float                         m_landImpact = 0.0f;     ///< how hard
    bool                          m_shifted = false;       ///< changed gear this frame
    bool                          m_backfire = false;      ///< lifted off at high revs this frame
    bool                          m_wasBoosting = false;   ///< boosting last frame
    std::vector<const Collider *> m_colliders;             ///< scratch list

    // Drifts, slipstreams and the marks the tyres leave.
    float                m_driftRun = 0.0f;       ///< metres of the drift under way
    float                m_driftCalm = 0.0f;      ///< seconds the drift has been fading (it ends after a moment)
    float                m_lastDraft = -99.0f;    ///< when the car was last deep in a slipstream (a pass soon after counts)
    float                m_draftShown = -99.0f;   ///< when SLIPSTREAM was last shown
    std::deque<SkidMark> m_skids;                 ///< the tyres' marks, oldest first
    Vec3d                m_skidLast[2];           ///< where each rear tyre's mark last ended
    bool                 m_skidOn[2] = {};        ///< whether it is leaving one
    std::map<uint32_t, TrailMark> m_trails;       ///< where the marks of what slides last ended (TrafficCar::m_trail)
    uint32_t             m_trailCount = 0;        ///< the last number given to one of them
    /** @brief A sound to play a moment from now (a horn's second note, an answer, a bell's next stroke). */
    struct Pending
    {
        float m_at = 0.0f;       ///< when (game time)
        SfxE  m_sfx{};           ///< what
        float m_volume = 1.0f;   ///< how loud
        float m_pan = 0.0f;      ///< where, -1 left .. 1 right
        float m_pitch = 1.0f;    ///< how high
    };
    std::vector<Pending> m_pending;               ///< the sounds waiting for their moment
    float                m_hornCool = 0.0f;       ///< seconds until the horn may sound again
    SoundStage           m_soundStage;            ///< which sources beside the road are heard
    std::vector<SoundSource> m_soundSources;      ///< those of the road around the car
    std::map<const BiomeDef *, SoundPlace> m_soundPlaces;   ///< what the places are like to the sounds
    long                 m_soundCell = -1;        ///< the stretch they were worked out for
    uint64_t             m_soundSeed = 0;         ///< and the track
    int                  m_soundData = -1;        ///< and the data files
    float                m_brakeHeat = 0.0f;      ///< 0..1 how hot the brakes are (they glow from long hard braking)
    float                m_headFlash = 0.0f;      ///< seconds of the headlights' flash left
    float                m_flashCool = 0.0f;      ///< seconds until they may flash again
    Soil                 m_soil;                  ///< the car's dirt (the rain and the washes clean it)
    Wash                 m_wash;                  ///< the car wash by the road
    TraceGear            m_gear;                  ///< stickers' and stands' meshes, kilometres per country
    float                m_shine = 0.0f;          ///< seconds the freshly washed car still glints

    // Camera.
    CameraView m_cam;                   ///< the view
    float      m_camX = 0.0f;           ///< smoothed lateral offset
    double     m_camY = 0.0;            ///< smoothed height
    float      m_camLean = 0.0f;        ///< a motorcycle's lean as the camera takes it (none while it lies)
    bool       m_lookingBack = false;   ///< the look-back key is held: the camera faces backwards
    bool       m_cockpit = false;   ///< the camera sits in the driver's seat: the interior is drawn over the picture
    float      m_seat =
        1.0f;   ///< where the driver sits: 1 on the left, -1 on the right (the country's side; it slides over)
    float       m_swing = 0.0f;        ///< the ornament at the mirror: its angle (radians, + to the right)
    float       m_swingVel = 0.0f;     ///< and how fast it swings
    Environment m_lastEnv{};           ///< the light of the last picture (the mirror shows its sky)
    float       m_fov = 60.0f;         ///< smoothed field of view
    bool        m_camInit = false;     ///< the camera has a position
    float       m_blur = 0.0f;         ///< smoothed speed blur
    float       m_aberration = 0.0f;   ///< smoothed boost fringes

    // Time of day and weather.
    Calendar m_calendar;     ///< what comes only at its time, for this run
    double m_clockStart = 9.0;     ///< tour clock: the universal hour at the run's start
    float  m_hour = -1.0f;         ///< the local hour the sky shows (smoothed, -1: the place's own)
    long   m_frontShown = -1;      ///< the stage whose front was announced
    int    m_legendStage = -1;     ///< the legendary road being timed (its stage; -1 none)
    float  m_legendStart = 0.0f;   ///< the race time when it began

    // Weather and effects.
    float m_flash = 0.0f;          ///< lightning brightness
    float m_thunderIn = -1.0f;     ///< seconds until thunder (-1: none)
    float m_aquaShown = -100.0f;   ///< when AQUAPLANING was last shown
    float m_monsoon = 0.0f;        ///< 0..1 how hard the monsoon falls where the car is (floods from 0.4)

    std::vector<Popup> m_popups;             ///< messages
    float              m_tickerTop = 0.0f;   ///< where the news ticker starts: under the status lines of this frame

    // Daily challenge, rallies, replay, photos.
    int                     m_rally = -1;                        ///< the rally driven
    int                     m_dailyTwist = 0;                    ///< today's twist
    double                  m_finalDistance = 0.0;               ///< the run's distance when it ended
    bool                    m_newRecord = false;                 ///< a daily or rally best
    std::deque<ReplayFrame> m_replay;                            ///< the last minute
    float                   m_replayNext = 0.0f;                 ///< race time of the next recorded frame
    float                   m_replayT = 0.0f;                    ///< replay clock
    size_t                  m_replayCursor = 0;                  ///< the frame before the clock
    StateE                  m_replayReturn = StateE::GAMEOVER;   ///< where the replay returns to
    int                     m_replayIndex = 0;                   ///< the menu item to restore
    float                   m_photoYaw = 0.6f;                   ///< photo camera: around the car
    float                   m_photoPitch = 0.25f;                ///< above it
    float                   m_photoDist = 8.0f;                  ///< distance
    bool                    m_photoWanted = false;               ///< take one after this frame's render

    // Garage, passport, postcards, points.
    int64_t                  m_earned = 0;             ///< career points of this run
    int                      m_passportPage = 0;       ///< the passport's page (PassportE)
    int                      m_passportSheet = 0;      ///< which sheet of stamps or postcards
    int                      m_passportPick = 0;       ///< the country picked on the regions page
    int                      m_passportCountry = -1;   ///< the country opened on the regions page (-1: the list)
    int                      m_passportRegion = 0;     ///< the region picked in the country opened
    int                      m_passportPlace = 0;      ///< and the place picked in that region
    GuideCard                m_guideCard;              ///< the sentence about the place just arrived at
    Texture2D                m_mapTex{};               ///< the passport's map, painted (countries, provinces, borders)
    Texture2D                m_polarTex{};             ///< its round inset of Antarctica
    int                      m_mapSeen = -1;           ///< how many places had been seen when it was painted
    int                      m_mapW = 0;               ///< its width
    int                      m_mapH = 0;               ///< its height
    int                      m_postcardWanted = -1;    ///< the place whose postcard is due (-1: none)
    double                   m_postcardAt = 0.0;       ///< taken once the car passes this distance
    std::map<int, Texture2D> m_postcardTex;            ///< pictures loaded for the passport
    std::future<void>        m_postcardJob;            ///< the last postcard being written

    // The radio.
    int         m_playingStation = -1;   ///< the station that plays
    uint64_t    m_trackSeed = 0;         ///< the track that plays
    int         m_musicStage = -1;       ///< the stage the radio last looked at
    std::string m_nowPlaying;            ///< "STATION - TITLE"
    float       m_nowTimer = 99.0f;      ///< seconds since the track started (the toast fades)
};

}   // namespace sunstreak
