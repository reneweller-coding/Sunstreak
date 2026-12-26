/**
 * @file Config.h
 * @brief The player's settings and records, the command line, and where they are kept.
 *
 * Settings live in a plain key=value file: %APPDATA%/Sunstreak/settings.ini on Windows,
 * $XDG_CONFIG_HOME/sunstreak (or ~/.config/sunstreak) elsewhere. The game starts windowed on Windows and fullscreen
 * on a Steam Deck unless the file or the command line says otherwise.
 *
 * @author Rene Weller
 */
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace sunstreak
{

/** @brief How the game shows its picture. */
enum class DisplayModeE
{
    WINDOWED,     ///< a resizable window
    FULLSCREEN,   ///< borderless, the size of the monitor
};

/** @brief The unit of the speedometer. */
enum class UnitsE
{
    KMH,   ///< kilometres per hour
    MPH,   ///< miles per hour (as in the original)
};

/** @brief Everything the settings menu changes, and the records. */
struct Settings
{
    DisplayModeE m_display = DisplayModeE::WINDOWED;   ///< window or fullscreen
    int          m_windowWidth = 1600;                 ///< the window's width in windowed mode
    int          m_windowHeight = 900;                 ///< and its height
    bool         m_vsync = true;                       ///< wait for the vertical blank
    float        m_renderScale = 1.0f;                 ///< the 3D picture's resolution against the window's
    float        m_musicVolume = 0.8f;                 ///< 0..1 (the gain goes with its square)
    float        m_sfxVolume = 0.8f;                   ///< 0..1 (the gain goes with its square)
    UnitsE       m_units = UnitsE::KMH;                ///< speedometer unit
    bool         m_manualGears = false;                ///< shift by hand
    int          m_camera = 0;                         ///< 0 chase, 1 far chase, 2 bumper, 3 cockpit
    bool         m_speedBlur = true;                   ///< radial blur at speed
    int          m_station = -1;                       ///< radio: -1 automatic (by biome), else a station
    int          m_difficulty = 1;                     ///< 0 easy, 1 normal, 2 hard
    bool         m_shadows = true;                     ///< real-time sun shadows
    int          m_fpsLimit = 0;                       ///< frame rate cap (0: none beyond vsync)
    bool         m_vibration = true;                   ///< gamepad rumble
    int          m_scenery = 0;       ///< endless runs: 0 the world tour, 1 every biome mixed, 2 the random world tour
    int          m_timeOfDay = 0;     ///< 0 as the place, 1 the tour clock (time zones), 2 dawn, 3 day, 4 dusk, 5 night
    int          m_weather = 0;       ///< 0 weather fronts pass, 1 as the place
    int          m_seasons = 0;       ///< 0 as today, 1 as the tour goes on, 2 off
    bool         m_police = true;     ///< patrol cars wait at the roadside and chase the car too fast past them
    bool         m_bumps = true;      ///< speed bumps at the ends of villages
    bool         m_stickers = true;   ///< the stickers of the countries driven through show on the car
    int          m_steerAssist = 0;   ///< 0 off, 1 light, 2 strong: helps keep the road and miss the traffic
    bool         m_brakeAssist = false;    ///< brakes for bends and obstacles taken too fast
    int          m_drift = 2;              ///< 0 no drift, 1 only its look, 2 its look and its feel
    int          m_oncoming = 2;           ///< traffic the other way on roads of two directions: 0 off .. 3 dense
    int          m_pedestrians = 1;        ///< people on foot: 0 off, 1 on (never hit), 2 can be hit
    bool         m_guide = true;           ///< the travel guide's sentence on arrival and in the pause menu
    bool         m_colourBlind = false;    ///< the HUD's red and green become orange and blue
    int          m_textSize = 0;           ///< 0 100 %, 1 115 %, 2 130 %
    std::string  m_language = "auto";      ///< the screen's language: auto, en or a table of data/lang/
    int          m_profile = 0;            ///< 0 custom, 1 battery, 2 balanced, 3 quality
    int          m_car = 0;                ///< the chosen car
    int          m_paint = 0;              ///< its paint
    int          m_rims = 0;               ///< its rims
    int          m_decal = 0;              ///< its decal
    int          m_decalColor = 1;         ///< the decal's colour (a paint)
    std::string  m_patch;                  ///< the club whose patch the rider wears on a chopper (empty: none)
    std::string  m_homeCountry;            ///< the country of the car's number plate (empty: none)
    std::string  m_plateText = "SUN 26";   ///< what the plate says
    int64_t      m_bestScore = 0;          ///< the highest score of an endless run
    double       m_bestDistance = 0.0;     ///< the longest endless run in metres
};

/** @brief What the command line asked for (testing and screenshots included). */
struct LaunchOptions
{
    int      m_forceDisplay = -1;   ///< -1 as the settings say, 0 windowed, 1 fullscreen
    uint64_t m_seed = 0;            ///< 0: a new random track
    int      m_startBiome = -1;     ///< -1 as the seed says, else the first stage's biome
    int      m_scenery =
        -3;   ///< endless runs: a biome, -1 all mixed, -2 the world tour, -4 the random tour (-3: as the settings)
    bool        m_autopilot = false;   ///< drive by itself (demo and screenshots)
    bool        m_lookBack = false;    ///< look back all the time (screenshots)
    bool        m_skipMenu = false;    ///< start a run at once
    float       m_quitAfter = 0.0f;    ///< seconds of play after which the game quits (0: never)
    bool        m_showWindow = false;   ///< a test run (m_quitAfter) shows its window, which it otherwise hides
    std::string m_unknown;             ///< the first switch the game does not know (it then ends at once)
    std::string m_screenshot;          ///< save the last frame there before quitting
    int         m_car = -1;            ///< the vehicle to drive (-1: as the settings say)
    std::string m_bench;               ///< measure the frames (no vsync, no limit) and write the times there at the end
    float       m_startDistance = 0;   ///< teleport this far along the track at the start (testing)
    int         m_oncoming = -1;       ///< ONCOMING TRAFFIC for this run, 0..3 (testing; -1: as the settings say)
    int         m_pedestrians = -1;    ///< PEDESTRIANS for this run, 0..2 (testing; -1: as the settings say)
    int         m_width = 0;           ///< a window size for this run only (0: the settings')
    int         m_height = 0;          ///< its height
    bool        m_mute = false;        ///< no sound at all (test runs)
    std::string m_audioTest;           ///< render a test drive's sound to this WAV and quit
    std::string m_soundTest;           ///< render this sound of the places (or "list") and quit
    std::string m_soundTestFile;       ///< to this WAV
    int         m_find =
        0;   ///< start before the first 1 tunnel, 2 bridge, 3/4 landmark, 5 fork, 6 sea portal, 7 in it, 8 its far portal, 9 ferry (testing)
    std::string m_findName;             ///< start before the landmark of this name (m_find 20, testing)
    int         m_shelfSheet = 0;       ///< testing: the sheet of the souvenir shelf that is open (--shelf-sheet N, from 1)
    std::string m_plough;               ///< testing (--find plough[:METRES|:oncoming]): a snow plough comes at the start
    std::string m_pack;                 ///< testing (--pack CLUB[:METRES|:oncoming|:ride], --find pack): a club's pack
                                        ///< comes at the start
    float       m_findBefore = 70.0f;   ///< that many metres before it
    int  m_weather = -1;     ///< a weather front all the way (WeatherE, testing; -1: as it comes)
    int  m_timeOfDay = -1;   ///< the time of day for this start (Settings::m_timeOfDay; -1: the settings')
    int  m_rally = -1;       ///< start this rally (0-based; -1: none)
    int  m_journey = -1;     ///< start this journey (0-based; -1: none)
    std::string m_language;   ///< testing (--language CODE): the screen's language for this run (empty: the settings')
    int  m_menuRow = -1;     ///< testing (--menu-row N): the row a screen opened by --screen starts on
    std::string m_plan;   ///< testing (--plan FROM,TO[,STYLE[,STAGES]]): drive this planned journey, or show it (--screen plan-...)
    bool m_resume = false;   ///< continue the saved endless run
    bool m_daily = false;    ///< start the daily challenge
    bool m_travel = false;   ///< start travelling (the world tour without a clock)
    std::string
        m_action;   ///< testing: replay, photo, reload (the data files) or save (and quit) after m_actionAt seconds of racing
    float       m_actionAt = 0.0f;        ///< when
    int         m_camera = -1;            ///< a camera for this run only (-1: the settings')
    std::string m_code;                   ///< start this track code at once
    bool        m_championship = false;   ///< start a championship at once
    int         m_league = 0;             ///< testing: start this round (1..8) of a league season drawn by --seed (0: none)
    bool        m_leagueBikes = false;    ///< testing: the league's motorcycle class
    int         m_leagueDivision = 0;     ///< testing: its division (0..2)
    std::string m_screen;                 ///< open a menu screen at once: lab, records, code (screenshots)
    std::string m_two;                    ///< testing: two players at once (--two duel|tour[,side,rivals,close,results,bike])
    std::string m_modelSheet;             ///< testing: show a sheet of models (--model-sheet, ModelSheet.h)
    bool        m_ownTraffic = false;     ///< testing: every vehicle is one of the place's own (--own-traffic)
    std::string m_career;                 ///< testing: open a screen of a made-up courier career (--career)
    std::string m_shape;                  ///< the landmark the viewer opens on (--screen viewer)
    bool        m_stats = false;          ///< testing: start with the F3 performance overlay shown
    int         m_shapeTour =
        0;   ///< testing: the viewer saves this many models from there on, one picture each, named after them after the --screenshot prefix
    float m_season = -1.0f;   ///< testing: the time of year (0: 1 January), -1 today's
    std::vector<std::string> m_placeTour;   ///< testing (--place-tour): NAME|PLACE|METRES|FIND of each picture of one run
};

/**
 * @brief Sets the options to one stop of --place-tour.
 * @param[in,out] o      the options (start place, distance and find are set)
 * @param[in]     index  which stop
 * @return the picture's name
 */
std::string tourStop( LaunchOptions &o, size_t index );

/**
 * @brief The folder for settings and records (created on first use).
 * @return the path, ending without a separator
 */
std::string configDirectory();

/**
 * @brief Reads the settings file; missing keys keep their defaults.
 * @param[out] settings  the settings to fill
 * @return true if a file was read
 */
bool loadSettings( Settings &settings );

/**
 * @brief Writes the settings file.
 * @param[in] settings  what to write
 * @return true on success
 */
bool saveSettings( const Settings &settings );

/**
 * @brief Parses the command line.
 * @param[in] argc  the argument count
 * @param[in] argv  the arguments
 * @return the options
 */
LaunchOptions parseCommandLine( int argc, char **argv );

/**
 * @brief Whether this machine looks like a Steam Deck (or runs in its gamescope session).
 * @return true on a Deck
 */
bool runningOnSteamDeck();

}   // namespace sunstreak
