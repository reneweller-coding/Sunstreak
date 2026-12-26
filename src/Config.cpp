/**
 * @file Config.cpp
 * @brief Settings file, command line and the Steam Deck check.
 * @author Rene Weller
 */
#include "Config.h"

#include "Biome.h"
#include "Festival.h"
#include "Local.h"
#include "Models.h"
#include "Music.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace sunstreak
{

namespace
{

/**
 * @brief Sets where the run starts: shortly before the first of something (the words of --find).
 * @param[in,out] o     the options
 * @param[in]     what  the word
 */
void setFind( LaunchOptions &o, std::string what )
{
    if ( what == "pack" )
    {
        o.m_pack = "any:400";   // any club of the place, 400 m ahead
        return;
    }
    if ( what.rfind( "market", 0 ) == 0 )
    {
        // market[:METRES]: that far before the first town market (else 40)
        const size_t colon = what.find( ':' );
        o.m_find = 33;
        o.m_findBefore = colon == std::string::npos ? 40.0f : static_cast<float>( std::atof( what.c_str() + colon + 1 ) );
        return;
    }
    if ( what.rfind( "plough", 0 ) == 0 )
    {
        // plough[:METRES|:oncoming]: a snow plough comes at the start, this far ahead (else 60)
        const size_t colon = what.find( ':' );
        o.m_plough = colon == std::string::npos ? "ahead" : what.substr( colon + 1 );
        return;
    }
    if ( what.rfind( "roadworks", 0 ) == 0 )
    {
        // roadworks[:METRES]: start that far before the first road work (else 130)
        const size_t colon = what.find( ':' );
        o.m_findBefore = colon == std::string::npos ? 130.0f : static_cast<float>( std::atof( what.c_str() + colon + 1 ) );
        o.m_find = 23;
        return;
    }
    if ( what.rfind( "bump", 0 ) == 0 || what.rfind( "ford", 0 ) == 0 || what.rfind( "drawbridge", 0 ) == 0 )
    {
        // bump|ford|drawbridge[:METRES]: that far before the first one (default 100, 100, 220)
        const size_t colon = what.find( ':' );
        o.m_find = what[0] == 'b' ? 30 : what[0] == 'f' ? 31 : 32;
        o.m_findBefore = colon == std::string::npos ? ( o.m_find == 32 ? 220.0f : 100.0f )
                                                    : static_cast<float>( std::atof( what.c_str() + colon + 1 ) );
        return;
    }
    if ( what.rfind( "railway", 0 ) == 0 )
    {
        // railway[:METRES] or railway-end[:METRES]: that much after the usual spot
        const size_t colon = what.find( ':' );
        o.m_findBefore = colon == std::string::npos ? 0.0f : static_cast<float>( std::atof( what.c_str() + colon + 1 ) );
        what = what.substr( 0, colon );
    }
    if ( what.rfind( "crossing", 0 ) == 0 )
    {
        // crossing[:METRES]: that far before the first level crossing
        const size_t colon = what.find( ':' );
        o.m_findBefore = colon == std::string::npos ? 330.0f : static_cast<float>( std::atof( what.c_str() + colon + 1 ) );
        what = "crossing";
    }
    if ( what.rfind( "mark:", 0 ) == 0 )
    {
        // mark:NAME or mark:NAME:METRES: that far before the landmark of this name
        o.m_findName = what.substr( 5 );
        if ( const size_t colon = o.m_findName.find( ':' ); colon != std::string::npos )
        {
            o.m_findBefore = static_cast<float>( std::atof( o.m_findName.c_str() + colon + 1 ) );
            o.m_findName.resize( colon );
        }
        what = "mark";
    }
    o.m_find = what == "tunnel"       ? 1
               : what == "bridge"     ? 2
               : what == "landmark"   ? 3
               : what == "landmark2"  ? 4
               : what == "fork"       ? 5
               : what == "sea"        ? 6
               : what == "seain"      ? 7
               : what == "seaout"     ? 8
               : what == "ferry"      ? 9
               : what == "jump"       ? 10
               : what == "hitchhiker" ? 11
               : what == "hero"       ? 12
               : what == "train"      ? 13
               : what == "sky"        ? 14
               : what == "summit"     ? 15
               : what == "hump"       ? 16
               : what == "gallery"    ? 17
               : what == "runway"     ? 18
               : what == "village"    ? 19
               : what == "mark"       ? 20
               : what == "crossing"   ? 29
               : what == "railway"    ? 21
               : what == "railway-end" ? 22
                                      : 0;
}

/**
 * @brief An environment variable or an empty string.
 * @param[in] name  the variable
 * @return its value
 */
std::string envOr( const char *name )
{
    const char *v = std::getenv( name );
    return v ? std::string( v ) : std::string();
}

/**
 * @brief The settings file's path.
 * @return configDirectory() + settings.ini
 */
std::string settingsPath()
{
    return configDirectory() + "/settings.ini";
}

}   // namespace

std::string configDirectory()
{
#ifdef _WIN32
    std::string base = envOr( "APPDATA" );
    if ( base.empty() ) base = ".";
    std::string dir = base + "/Sunstreak";
#else
    std::string base = envOr( "XDG_CONFIG_HOME" );
    if ( base.empty() )
    {
        const std::string home = envOr( "HOME" );
        base = home.empty() ? std::string( "." ) : home + "/.config";
    }
    std::string dir = base + "/sunstreak";
#endif
    std::error_code ec;
    std::filesystem::create_directories( dir, ec );
    return dir;
}

bool loadSettings( Settings &settings )
{
    settings.m_homeCountry =
        countryFromLocale();   // the first time: the computer's region (the file says otherwise later)
    std::ifstream in( settingsPath() );
    if ( !in ) return false;
    settings.m_language = "en";   // a file from before there were languages: English, as it was
    std::string line;
    int         stations = 26;   // files from before the count was saved had 26
    while ( std::getline( in, line ) )
    {
        const auto eq = line.find( '=' );
        if ( eq == std::string::npos || line[0] == '#' ) continue;
        const std::string key = line.substr( 0, eq );
        const std::string val = line.substr( eq + 1 );
        try
        {
            if ( key == "display" )
                settings.m_display = val == "fullscreen" ? DisplayModeE::FULLSCREEN : DisplayModeE::WINDOWED;
            else if ( key == "window_width" )
                settings.m_windowWidth = std::max( 640, std::stoi( val ) );
            else if ( key == "window_height" )
                settings.m_windowHeight = std::max( 360, std::stoi( val ) );
            else if ( key == "vsync" )
                settings.m_vsync = val == "1";
            else if ( key == "render_scale" )
                settings.m_renderScale = std::clamp( std::stof( val ), 0.5f, 2.0f );
            else if ( key == "music_volume" )
                settings.m_musicVolume = std::clamp( std::stof( val ), 0.0f, 1.0f );
            else if ( key == "sfx_volume" )
                settings.m_sfxVolume = std::clamp( std::stof( val ), 0.0f, 1.0f );
            else if ( key == "units" )
                settings.m_units = val == "mph" ? UnitsE::MPH : UnitsE::KMH;
            else if ( key == "manual_gears" )
                settings.m_manualGears = val == "1";
            else if ( key == "camera" )
                settings.m_camera = std::clamp( std::stoi( val ), 0, 3 );
            else if ( key == "speed_blur" )
                settings.m_speedBlur = val == "1";
            else if ( key == "radio" )
                settings.m_station = std::clamp( std::stoi( val ), -1, 100000 );
            else if ( key == "stations" )
                stations = std::stoi( val );
            else if ( key == "difficulty" )
                settings.m_difficulty = std::clamp( std::stoi( val ), 0, 2 );
            else if ( key == "shadows" )
                settings.m_shadows = val == "1";
            else if ( key == "fps_limit" )
                settings.m_fpsLimit = std::clamp( std::stoi( val ), 0, 240 );
            else if ( key == "vibration" )
                settings.m_vibration = val == "1";
            else if ( key == "scenery" )
                settings.m_scenery = std::clamp( std::stoi( val ), 0, 2 );
            else if ( key == "time_of_day" )
                settings.m_timeOfDay = std::clamp( std::stoi( val ), 0, 5 );
            else if ( key == "weather" )
                settings.m_weather = std::clamp( std::stoi( val ), 0, 1 );
            else if ( key == "seasons" )
                settings.m_seasons = std::clamp( std::stoi( val ), 0, 2 );
            else if ( key == "police" )
                settings.m_police = val == "1";
            else if ( key == "bumps" )
                settings.m_bumps = val == "1";
            else if ( key == "stickers" )
                settings.m_stickers = val == "1";
            else if ( key == "steer_assist" )
                settings.m_steerAssist = std::clamp( std::stoi( val ), 0, 2 );
            else if ( key == "brake_assist" )
                settings.m_brakeAssist = val == "1";
            else if ( key == "drift" )
                settings.m_drift = std::clamp( std::stoi( val ), 0, 2 );
            else if ( key == "oncoming_traffic" )
                settings.m_oncoming = std::clamp( std::stoi( val ), 0, 3 );
            else if ( key == "oncoming" && std::stoi( val ) > 0 )   // up to 1.4.0, off unless switched on: now it is on
                settings.m_oncoming = std::clamp( std::stoi( val ), 0, 3 );
            else if ( key == "pedestrians" )
                settings.m_pedestrians = std::clamp( std::stoi( val ), 0, 2 );
            else if ( key == "guide" )
                settings.m_guide = val == "1";
            else if ( key == "colour_blind" )
                settings.m_colourBlind = val == "1";
            else if ( key == "text_size" )
                settings.m_textSize = std::clamp( std::stoi( val ), 0, 2 );
            else if ( key == "language" )
                settings.m_language = val;
            else if ( key == "profile" )
                settings.m_profile = std::clamp( std::stoi( val ), 0, 3 );
            else if ( key == "car" )
                settings.m_car = std::max( 0, std::stoi( val ) );
            else if ( key == "paint" )
                settings.m_paint = std::max( 0, std::stoi( val ) );
            else if ( key == "rims" )
                settings.m_rims = std::max( 0, std::stoi( val ) );
            else if ( key == "decal" )
                settings.m_decal = std::max( 0, std::stoi( val ) );
            else if ( key == "decal_color" )
                settings.m_decalColor = std::max( 0, std::stoi( val ) );
            else if ( key == "home_country" )
                settings.m_homeCountry = val;
            else if ( key == "patch" )
                settings.m_patch = val;
            else if ( key == "plate_text" )
                settings.m_plateText = val.substr( 0, PlateLength );
            else if ( key == "best_score" )
                settings.m_bestScore = std::stoll( val );
            else if ( key == "best_distance" )
                settings.m_bestDistance = std::stod( val );
        }
        catch ( ... )
        {
            // A broken value keeps its default.
        }
    }
    if ( stations != stationCount() && settings.m_station >= stations )
        settings.m_station = stationCount();   // my music stays my music
    settings.m_station = std::min( settings.m_station, stationCount() );
    return true;
}

bool saveSettings( const Settings &settings )
{
    std::ofstream out( settingsPath() );
    if ( !out ) return false;
    out << "# Sunstreak settings\n";
    out << "display=" << ( settings.m_display == DisplayModeE::FULLSCREEN ? "fullscreen" : "windowed" ) << "\n";
    out << "window_width=" << settings.m_windowWidth << "\n";
    out << "window_height=" << settings.m_windowHeight << "\n";
    out << "vsync=" << ( settings.m_vsync ? 1 : 0 ) << "\n";
    out << "render_scale=" << settings.m_renderScale << "\n";
    out << "music_volume=" << settings.m_musicVolume << "\n";
    out << "sfx_volume=" << settings.m_sfxVolume << "\n";
    out << "units=" << ( settings.m_units == UnitsE::MPH ? "mph" : "kmh" ) << "\n";
    out << "manual_gears=" << ( settings.m_manualGears ? 1 : 0 ) << "\n";
    out << "camera=" << settings.m_camera << "\n";
    out << "speed_blur=" << ( settings.m_speedBlur ? 1 : 0 ) << "\n";
    out << "radio=" << settings.m_station << "\n";
    out << "stations=" << stationCount() << "\n";
    out << "difficulty=" << settings.m_difficulty << "\n";
    out << "shadows=" << ( settings.m_shadows ? 1 : 0 ) << "\n";
    out << "fps_limit=" << settings.m_fpsLimit << "\n";
    out << "vibration=" << ( settings.m_vibration ? 1 : 0 ) << "\n";
    out << "scenery=" << settings.m_scenery << "\n";
    out << "time_of_day=" << settings.m_timeOfDay << "\n";
    out << "weather=" << settings.m_weather << "\n";
    out << "seasons=" << settings.m_seasons << "\n";
    out << "police=" << ( settings.m_police ? 1 : 0 ) << "\n";
    out << "bumps=" << ( settings.m_bumps ? 1 : 0 ) << "\n";
    out << "stickers=" << ( settings.m_stickers ? 1 : 0 ) << "\n";
    out << "steer_assist=" << settings.m_steerAssist << "\n";
    out << "brake_assist=" << ( settings.m_brakeAssist ? 1 : 0 ) << "\n";
    out << "drift=" << settings.m_drift << "\n";
    out << "oncoming_traffic=" << settings.m_oncoming << "\n";
    out << "pedestrians=" << settings.m_pedestrians << "\n";
    out << "guide=" << ( settings.m_guide ? 1 : 0 ) << "\n";
    out << "colour_blind=" << ( settings.m_colourBlind ? 1 : 0 ) << "\n";
    out << "text_size=" << settings.m_textSize << "\n";
    out << "language=" << settings.m_language << "\n";
    out << "profile=" << settings.m_profile << "\n";
    out << "car=" << settings.m_car << "\n";
    out << "paint=" << settings.m_paint << "\n";
    out << "rims=" << settings.m_rims << "\n";
    out << "decal=" << settings.m_decal << "\n";
    out << "decal_color=" << settings.m_decalColor << "\n";
    out << "home_country=" << settings.m_homeCountry << "\n";
    out << "plate_text=" << settings.m_plateText << "\n";
    out << "patch=" << settings.m_patch << "\n";
    out << "best_score=" << settings.m_bestScore << "\n";
    out << "best_distance=" << settings.m_bestDistance << "\n";
    return static_cast<bool>( out );
}

LaunchOptions parseCommandLine( int argc, char **argv )
{
    LaunchOptions o;
    for ( int i = 1; i < argc; ++i )
    {
        const std::string a = argv[i];
        auto next = [&]() -> std::string { return i + 1 < argc ? std::string( argv[++i] ) : std::string(); };
        if ( a == "--fullscreen" )
            o.m_forceDisplay = 1;
        else if ( a == "--windowed" )
            o.m_forceDisplay = 0;
        else if ( a == "--seed" )
            o.m_seed = std::strtoull( next().c_str(), nullptr, 0 );
        else if ( a == "--biome" )
        {
            // A number, or a place's ID.
            const std::string v = next();
            o.m_startBiome = !v.empty() && std::isdigit( static_cast<unsigned char>( v[0] ) ) ? std::atoi( v.c_str() )
                                                                                              : biomeId( v );
        }
        else if ( a == "--scenery" )
        {
            const std::string what = next();
            // A number, or a place's ID from the data files.
            const bool number = !what.empty() && std::isdigit( static_cast<unsigned char>( what[0] ) );
            o.m_scenery = what == "world"    ? -2
                          : what == "random" ? SceneryRandomOption
                          : what == "mixed"  ? -1
                          : number           ? std::max( 0, std::atoi( what.c_str() ) )
                                             : std::max( 0, biomeId( what ) );
        }
        else if ( a == "--weather" )
        {
            static const char *kinds[] = { "clear", "rain", "storm", "fog", "snow", "sand", "monsoon", "whiteout", "wind" };
            const std::string  what = next();
            for ( int k = 0; k < static_cast<int>( std::size( kinds ) ); ++k )
                if ( what == kinds[k] ) o.m_weather = k;
            if ( what == "place" ) o.m_weather = -1;   // as it comes (after an earlier --weather)
        }
        else if ( a == "--time" )
        {
            static const char *times[] = { "place", "clock", "dawn", "day", "dusk", "night" };
            const std::string  what = next();
            for ( int k = 0; k < 6; ++k )
                if ( what == times[k] ) o.m_timeOfDay = k;
        }
        else if ( a == "--rally" )
            o.m_rally = std::atoi( next().c_str() ) - 1;
        else if ( a == "--journey" )
            o.m_journey = std::atoi( next().c_str() ) - 1;
        else if ( a == "--plan" )
            o.m_plan = next();
        else if ( a == "--resume" )
            o.m_resume = true;
        else if ( a == "--daily" )
            o.m_daily = true;
        else if ( a == "--travel" )
            o.m_travel = true;
        else if ( a == "--action" )
        {
            o.m_action = next();
            o.m_actionAt = static_cast<float>( std::atof( next().c_str() ) );
        }
        else if ( a == "--autopilot" )
            o.m_autopilot = true;
        else if ( a == "--look-back" )
            o.m_lookBack = true;
        else if ( a == "--play" )
            o.m_skipMenu = true;
        else if ( a == "--mute" )
            o.m_mute = true;
        else if ( a == "--audio-test" )
            o.m_audioTest = next();
        else if ( a == "--sound-test" )
        {
            o.m_soundTest = next();
            if ( o.m_soundTest != "list" ) o.m_soundTestFile = next();
        }
        else if ( a == "--shelf-sheet" )
            o.m_shelfSheet = std::atoi( next().c_str() );
        else if ( a == "--pack" )
            o.m_pack = next();
        else if ( a == "--find" )
            setFind( o, next() );
        else if ( a == "--place-tour" )
        {   // NAME|PLACE|METRES|FIND;...: one picture of each, all in one run of the game
            std::istringstream list( next() );
            for ( std::string one; std::getline( list, one, ';' ); )
                if ( !one.empty() ) o.m_placeTour.push_back( one );
        }
        else if ( a == "--car" )
            o.m_car = std::clamp( std::atoi( next().c_str() ), 0, DriveCount - 1 );
        else if ( a == "--camera" )
            o.m_camera = std::clamp( std::atoi( next().c_str() ), 0, 4 );
        else if ( a == "--code" )
            o.m_code = next();
        else if ( a == "--championship" )
            o.m_championship = true;
        else if ( a == "--language" )
            o.m_language = next();
        else if ( a == "--menu-row" )
            o.m_menuRow = std::max( 0, std::atoi( next().c_str() ) );
        else if ( a == "--league" )
            o.m_league = std::clamp( std::atoi( next().c_str() ), 1, 8 );
        else if ( a == "--league-bikes" )
            o.m_leagueBikes = true;
        else if ( a == "--league-division" )
            o.m_leagueDivision = std::clamp( std::atoi( next().c_str() ), 0, 2 );
        else if ( a == "--screen" )
            o.m_screen = next();
        else if ( a == "--two" )
            o.m_two = next();
        else if ( a == "--model-sheet" )
            o.m_modelSheet = next();
        else if ( a == "--own-traffic" )
            o.m_ownTraffic = true;
        else if ( a == "--career" )
            o.m_career = next();
        else if ( a == "--shape" )
            o.m_shape = next();
        else if ( a == "--stats" )
            o.m_stats = true;
        else if ( a == "--shape-tour" )
            o.m_shapeTour = std::max( 0, std::atoi( next().c_str() ) );
        else if ( a == "--date" )
            o.m_season = dateFromText( next() );
        else if ( a == "--season" )
        {
            const std::string what = next();
            o.m_season = what == "winter"   ? 0.04f
                         : what == "spring" ? 0.31f
                         : what == "summer" ? 0.55f
                         : what == "autumn" ? 0.8f
                                            : -1.0f;
        }
        else if ( a == "--quit-after" )
            o.m_quitAfter = static_cast<float>( std::atof( next().c_str() ) );
        else if ( a == "--show-window" )
            o.m_showWindow = true;
        else if ( a == "--screenshot" )
            o.m_screenshot = next();
        else if ( a == "--bench" )
            o.m_bench = next();
        else if ( a == "--oncoming" )
            o.m_oncoming = std::clamp( std::atoi( next().c_str() ), 0, 3 );
        else if ( a == "--pedestrians" )
            o.m_pedestrians = std::clamp( std::atoi( next().c_str() ), 0, 2 );
        else if ( a == "--distance" )
            o.m_startDistance = static_cast<float>( std::atof( next().c_str() ) );
        else if ( a == "--size" )
        {
            std::istringstream s( next() );
            char               x = 0;
            s >> o.m_width >> x >> o.m_height;
        }
        else if ( a.rfind( "--", 0 ) == 0 && o.m_unknown.empty() )
            o.m_unknown = a;
    }
    return o;
}

std::string tourStop( LaunchOptions &o, size_t index )
{
    std::istringstream job( o.m_placeTour[index] );
    std::string        name, place, metres, find;
    std::getline( job, name, '|' );
    std::getline( job, place, '|' );
    std::getline( job, metres, '|' );
    std::getline( job, find, '|' );
    o.m_startBiome = biomeId( place );
    o.m_startDistance = static_cast<float>( std::atof( metres.c_str() ) );
    o.m_find = 0;
    if ( !find.empty() ) setFind( o, find );
    return name;
}

bool runningOnSteamDeck()
{
#ifdef _WIN32
    return false;
#else
    if ( envOr( "SteamDeck" ) == "1" || !envOr( "GAMESCOPE_WAYLAND_DISPLAY" ).empty() ) return true;
    std::ifstream board( "/sys/devices/virtual/dmi/id/board_vendor" );
    std::string   vendor;
    std::getline( board, vendor );
    std::ifstream product( "/sys/devices/virtual/dmi/id/product_name" );
    std::string   name;
    std::getline( product, name );
    return vendor.find( "Valve" ) != std::string::npos && ( name == "Jupiter" || name == "Galileo" );
#endif
}

}   // namespace sunstreak
