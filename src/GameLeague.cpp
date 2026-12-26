/**
 * @file GameLeague.cpp
 * @brief The league in the game: the championship screen, the calendar, the rivals to watch, a race from the grid to
 *        the table, the season's end and the trophy shelf.
 * @author Rene Weller
 */
#include "Game.h"

#include "UiCommon.h"
#include "VectorFont.h"

#include <algorithm>
#include <cmath>
#include <ctime>

namespace sunstreak
{

using namespace ui;

namespace
{

const char *Months[12] = { "JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC" };   ///< short

/**
 * @brief A vehicle of the player's kind that the league can use.
 * @param[in] bikes    motorcycles
 * @param[in] records  what is unlocked (the league lends every motorcycle; cars must be earned)
 * @param[in] from     the present one
 * @param[in] dir      -1 the one before, 1 the next
 * @return its index
 */
int nextVehicle( bool bikes, const Records &records, int from, int dir )
{
    if ( bikes ) return CarCount + ( from - CarCount + BikeCount + dir ) % BikeCount;
    for ( int i = 1; i <= CarCount; ++i )
    {
        const int c = ( from + CarCount * 2 + dir * i ) % CarCount;
        if ( records.carUnlocked( c ) ) return c;
    }
    return 0;
}

/**
 * @brief A quoted line.
 * @param[in] name  who
 * @param[in] text  what
 * @return the line
 */
std::string says( const std::string &name, const std::string &text )
{
    return name + ":  \"" + lang::text( text ) + "\"";
}

}   // namespace

void Game::openSeason( bool bikes )
{
    m_lg.m_bikes = bikes;
    m_lg.m_season = LeagueSeason{};
    m_lg.m_season.read( bikes ? m_records.m_leagueBikes : m_records.m_leagueCars );
    if ( !m_lg.m_season.running() )
    {
        m_lg.m_season.start( m_options.m_seed ? m_options.m_seed : randomSeed() );
        keepSeason();
    }
    m_lg.m_calendar = leagueCalendar( m_lg.m_season.m_seed );
    int &v = m_lg.m_vehicle[bikes ? 1 : 0];
    if ( v < 0 )
    {
        const int garage = m_carIndex;
        v = carSpec( garage ).m_bike == bikes && ( bikes || m_records.carUnlocked( garage ) ) ? garage
                                                                                           : ( bikes ? CarCount : 0 );
    }
    m_state = StateE::CALENDAR;
    m_stateTime = 0.0f;
    m_menuIndex = 0;
}

void Game::keepSeason()
{
    ( m_lg.m_bikes ? m_records.m_leagueBikes : m_records.m_leagueCars ) = m_lg.m_season.text();
    saveRecords();
}

void Game::startLeagueRace()
{
    if ( !m_lg.m_season.running() || ( m_lg.m_recorded && m_mode == ModeE::LEAGUE ) )
    {
        // Already in the table (or the season is over): back to the calendar.
        const bool bikes = m_lg.m_bikes;
        m_lg.m_recorded = false;
        startDemo();
        openSeason( bikes );
        return;
    }
    m_demo = false;
    m_mode = ModeE::LEAGUE;
    m_lg.m_round = m_lg.m_season.m_round;
    m_lg.m_recorded = false;
    m_lg.m_opponent = m_lg.m_season.opponent();
    const LeagueRound &round = m_lg.m_calendar[static_cast<size_t>( m_lg.m_round )];
    // The league's vehicle is lent for the race; the garage's comes back with the title screen.
    if ( m_lg.m_garageCar < 0 ) m_lg.m_garageCar = m_carIndex;
    m_carIndex = m_lg.m_vehicle[m_lg.m_bikes ? 1 : 0];
    m_car.m_spec = carSpec( m_carIndex );
    m_models.buildLivery( Livery{ m_carIndex, m_paintIndex, m_settings.m_rims, m_settings.m_decal, m_settings.m_decalColor,
                                  wornPatch() } );
    leagueField( m_race, m_lg.m_season, m_lg.m_bikes );
    TrackSetup setup;
    setup.m_seed = round.m_seed;
    setup.m_params = leagueTrack( round );
    setup.m_race = true;
    m_setup = setup;
    m_code = encodeTrack( setup );
    setupTrack( setup.m_seed, setup.m_params.m_startLine - 9.0, setup.m_params );
    m_race.m_cond = leagueConditions( round );
    m_race.grid( *m_track, m_car, leaguePace( m_lg.m_season.m_division, tuning().m_rivals ) );
    beginCountdown();
    popup( format( "ROUND %d OF %d", m_lg.m_round + 1, LeagueRounds ), placeName( m_track->stageBiome( 0 ) ), Accent,
           1.0f, 3.0f );
}

void Game::leagueFinish()
{
    if ( m_mode != ModeE::LEAGUE || m_lg.m_recorded || !m_lg.m_season.running() ) return;
    m_lg.m_recorded = true;
    m_lg.m_sector = m_race.fastestSector( m_results );
    m_lg.m_season.score( m_results, m_lg.m_sector );
    const std::string division = std::to_string( m_lg.m_season.m_division );
    if ( m_place == 1 &&
         std::find( m_records.m_leagueWins.begin(), m_records.m_leagueWins.end(), division ) == m_records.m_leagueWins.end() )
        m_records.m_leagueWins.push_back( division );
    if ( !m_lg.m_season.running() )
    {
        m_lg.m_endPlace = m_lg.m_season.playerPlace();
        m_lg.m_endDivision = m_lg.m_season.close();
        const std::time_t now = std::time( nullptr );
        const std::tm    *date = std::localtime( &now );
        m_records.m_trophies.push_back( format( "%c:%d:%d:%d", m_lg.m_bikes ? 'M' : 'C', m_lg.m_endDivision,
                                                m_lg.m_endPlace, date ? 1900 + date->tm_year : 2026 ) );
        if ( m_lg.m_endPlace == 1 ) ++m_records.m_titles;
        m_records.m_bestPlace =
            m_records.m_bestPlace == 0 ? m_lg.m_endPlace : std::min( m_records.m_bestPlace, m_lg.m_endPlace );
    }
    keepSeason();
    checkAchievements();
}

void Game::leaveLeagueVehicle()
{
    if ( m_lg.m_garageCar < 0 ) return;
    m_carIndex = m_lg.m_garageCar;
    m_lg.m_garageCar = -1;
    m_car.m_spec = carSpec( m_carIndex );
    applyLivery();
}

void Game::leagueMenus( const MenuInput &m )
{
    const int count = m_state == StateE::LEAGUE     ? 5
                      : m_state == StateE::CALENDAR ? 3
                      : m_state == StateE::RIVALS   ? 2
                                                    : 1;
    if ( m.m_up || m.m_down )
    {
        m_menuIndex = ( m_menuIndex + ( m.m_up ? count - 1 : 1 ) ) % count;
        m_audio.play( SfxE::TICK );
    }
    m_menuIndex = std::clamp( m_menuIndex, 0, count - 1 );
    const int change = ( m.m_right ? 1 : 0 ) - ( m.m_left ? 1 : 0 );
    if ( m.m_accept || m.m_back ) m_audio.play( SfxE::SELECT );
    auto toTitle = [&]()
    {
        m_state = StateE::TITLE;
        m_menuIndex = static_cast<int>( TitleE::CHAMPIONSHIP );
    };
    auto toLeague = [&]( int at )
    {
        m_state = StateE::LEAGUE;
        m_menuIndex = at;
    };
    switch ( m_state )
    {
    case StateE::LEAGUE:
        if ( m.m_back || ( m.m_accept && m_menuIndex == 4 ) )
            toTitle();
        else if ( m.m_accept && m_menuIndex <= 1 )
            openSeason( m_menuIndex == 1 );
        else if ( m.m_accept && m_menuIndex == 3 )
        {
            m_state = StateE::TROPHIES;
            m_menuIndex = 0;
        }
        break;
    case StateE::CALENDAR:
        if ( m.m_back || ( m.m_accept && m_menuIndex == 2 ) )
            toLeague( m_lg.m_bikes ? 1 : 0 );
        else if ( m_menuIndex == 1 && ( change != 0 || m.m_accept ) )
        {
            int &v = m_lg.m_vehicle[m_lg.m_bikes ? 1 : 0];
            v = nextVehicle( m_lg.m_bikes, m_records, v, change != 0 ? change : 1 );
            m_audio.play( SfxE::TICK );
        }
        else if ( m.m_accept )
        {
            m_lg.m_opponent = m_lg.m_season.opponent();
            m_state = StateE::RIVALS;
            m_menuIndex = 0;
        }
        break;
    case StateE::RIVALS:
        if ( m.m_back || ( m.m_accept && m_menuIndex == 1 ) )
        {
            m_state = StateE::CALENDAR;
            m_menuIndex = 0;
        }
        else if ( m.m_accept )
            startLeagueRace();
        break;
    case StateE::TROPHIES:
        if ( m.m_back || m.m_accept ) toLeague( 3 );
        break;
    default: break;
    }
}

void Game::drawLeague()
{
    const float W = static_cast<float>( GetScreenWidth() ), H = static_cast<float>( GetScreenHeight() );
    const float u = unit();
    DrawRectangle( 0, 0, static_cast<int>( W ), static_cast<int>( H ), Color{ 0, 0, 0, 110 } );
    const float mid = W * 0.5f;

    if ( m_state == StateE::LEAGUE )
    {
        drawMenu( "CHAMPIONSHIP", { "CARS", "MOTORCYCLES", "SHORT CUP", "TROPHIES", "BACK" }, {}, H * 0.16f );
        std::string line;
        if ( m_menuIndex <= 1 )
        {
            LeagueSeason s;
            s.read( m_menuIndex == 1 ? m_records.m_leagueBikes : m_records.m_leagueCars );
            line = std::string( divisionName( s.m_division ) ) +
                   ( s.running() ? format( "   -   ROUND %d OF %d, %d POINTS", s.m_round + 1, LeagueRounds, s.m_points[0] )
                                 : std::string( "   -   A NEW SEASON OF EIGHT RACES" ) );
        }
        else if ( m_menuIndex == 2 )
            line = "FIVE RACES ON DRAWN TRACKS, IN THE GARAGE'S VEHICLE";
        else if ( m_menuIndex == 3 )
            line = format( "%d SEASONS FINISHED", static_cast<int>( m_records.m_trophies.size() ) );
        drawTextFx( line, mid, H * 0.16f + 355.0f * u, 15.0f * u, Ink, AlignE::CENTER, 0.6f );
        return;
    }

    if ( m_state == StateE::CALENDAR )
    {
        const float w = 1060.0f * u, x = mid - w * 0.5f, y = H * 0.04f, row = 30.0f * u;
        panel( x, y, w, 104.0f * u + row * LeagueRounds, 190 );
        drawTextFx( std::string( divisionName( m_lg.m_season.m_division ) ) + ( m_lg.m_bikes ? "  -  MOTORCYCLES" : "  -  CARS" ),
                    mid, y + 16.0f * u, 24.0f * u, Accent, AlignE::CENTER, 0.8f );
        const float head = y + 58.0f * u;
        const float col[] = { 24.0f, 70.0f, 330.0f, 540.0f, 630.0f, 750.0f, 840.0f };
        const char *names[] = { "", "PLACE", "COUNTRY", "LENGTH", "DATE", "WEATHER", "WINNER" };
        for ( int i = 1; i < 7; ++i ) drawText( names[i], x + col[i] * u, head, 10.0f * u, Dim );
        for ( int i = 0; i < LeagueRounds; ++i )
        {
            const LeagueRound &r = m_lg.m_calendar[static_cast<size_t>( i )];
            const int          id = std::max( 0, biomeId( r.m_venue.m_place ) );
            const BiomeDef    &def = biomeDef( static_cast<BiomeE>( id ) );
            const float        ry = head + 22.0f * u + row * static_cast<float>( i );
            const bool         next = i == m_lg.m_season.m_round;
            const Color        c = next ? Accent : i < m_lg.m_season.m_round ? Dim : Ink;
            const int          winner = m_lg.m_season.m_winner[static_cast<size_t>( i )];
            drawText( format( "%d", i + 1 ), x + col[0] * u, ry, 14.0f * u, c );
            drawText( def.m_name, x + col[1] * u, ry, 13.0f * u, c );
            drawText( def.m_country ? def.m_country : "", x + col[2] * u, ry, 12.0f * u, c );
            drawText( format( "%.1f KM", r.m_length / 1000.0 ), x + col[3] * u, ry, 12.0f * u, c );
            drawText( format( "%s %02d:00", lang::text( Months[( r.m_venue.m_month - 1 ) % 12] ).c_str(), r.m_venue.m_hour ), x + col[4] * u, ry,
                      12.0f * u, c );
            drawText( skiesName( r.m_venue.m_skies ), x + col[5] * u, ry, 12.0f * u, c );
            if ( i < m_lg.m_season.m_round && winner >= -1 )
                drawText( winner < 0 ? std::string( "YOU" )
                                     : leagueRivals( m_lg.m_season.m_division )[static_cast<size_t>( winner )].m_name,
                          x + col[6] * u, ry, 12.0f * u, winner < 0 ? Gold : c );
            else
                drawText( next ? "NEXT" : venueName( r.m_venue.m_kind ), x + col[6] * u, ry, 12.0f * u, next ? Accent : Dim );
        }
        const int v = m_lg.m_vehicle[m_lg.m_bikes ? 1 : 0];
        drawMenu( "", { format( "DRIVE ROUND %d", m_lg.m_season.m_round + 1 ), "VEHICLE", "BACK" },
                  { "", carSpec( v ).m_name, "" }, y + 118.0f * u + row * LeagueRounds );
        drawText( format( "%d POINTS, PLACE %d OF %d", m_lg.m_season.m_points[0], m_lg.m_season.playerPlace(),
                          LeagueEntrants ),
                  mid, H - 24.0f * u, 12.0f * u, Dim, AlignE::CENTER );
        return;
    }

    if ( m_state == StateE::RIVALS )
    {
        const LeagueRound              &round = m_lg.m_calendar[static_cast<size_t>( m_lg.m_season.m_round % LeagueRounds )];
        const std::vector<LeagueRival> &list = leagueRivals( m_lg.m_season.m_division );
        // The second one to watch: whom this race suits, else the best placed.
        const TraitE suits = round.m_venue.m_skies == SkiesE::RAIN || round.m_venue.m_skies == SkiesE::SNOW ? TraitE::RAIN
                             : leagueConditions( round ).m_night                                            ? TraitE::NIGHT_OWL
                             : leagueConditions( round ).m_mountain                                         ? TraitE::GOAT
                                                                                                            : TraitE::NONE;
        int  other = -1;
        bool suited = false;
        for ( int i = 0; i < RivalCount; ++i )
            if ( i != m_lg.m_opponent && suits != TraitE::NONE && list[static_cast<size_t>( i )].m_trait == suits ) other = i;
        suited = other >= 0;
        if ( other < 0 )
            for ( const auto &[who, points] : m_lg.m_season.table() )
                if ( who >= 0 && who != m_lg.m_opponent )
                {
                    other = who;
                    break;
                }
        const float w = 860.0f * u, x = mid - w * 0.5f, y = H * 0.07f;
        drawTextFx( "TWO TO WATCH", mid, y, 28.0f * u, Accent, AlignE::CENTER, 0.8f );
        for ( int k = 0; k < 2; ++k )
        {
            const int          who = k == 0 ? m_lg.m_opponent : other;
            const LeagueRival &r = list[static_cast<size_t>( who )];
            const float        cy = y + ( 52.0f + 158.0f * static_cast<float>( k ) ) * u;
            panel( x, cy, w, 146.0f * u, 190 );
            DrawRectangleRounded( Rectangle{ x + 20.0f * u, cy + 20.0f * u, 14.0f * u, 106.0f * u }, 0.5f, 6,
                                  paintColor( r.m_paint ) );
            drawText( r.m_name, x + 54.0f * u, cy + 20.0f * u, 22.0f * u, Ink );
            drawText( r.m_country + "   " + carSpec( m_lg.m_bikes ? CarCount + r.m_bike : r.m_car ).m_name, x + 54.0f * u,
                      cy + 52.0f * u, 12.0f * u, Dim );
            drawText( traitName( r.m_trait ), x + w - 24.0f * u, cy + 22.0f * u, 14.0f * u, Cyan, AlignE::RIGHT );
            drawText( k == 0 ? "YOUR OPPONENT OF THE SEASON" : suited ? "SUITS THIS RACE" : "BEST OF THE FIELD", x + w - 24.0f * u, cy + 48.0f * u,
                      10.0f * u, Accent, AlignE::RIGHT );
            drawText( r.m_about, x + 54.0f * u, cy + 80.0f * u, 13.0f * u, Ink );
            drawText( k == 0 ? says( r.m_name, r.m_before ) : std::string(), x + 54.0f * u, cy + 112.0f * u, 13.0f * u,
                      Gold );
        }
        drawMenu( "", { "TO THE GRID", "BACK" }, {}, y + 374.0f * u );
        return;
    }

    // The trophy shelf.
    const float w = 760.0f * u, x = mid - w * 0.5f, y = H * 0.07f, row = 30.0f * u;
    const int   all = static_cast<int>( m_records.m_trophies.size() );
    const int   shown = std::min( all, 12 );
    panel( x, y, w, 90.0f * u + row * static_cast<float>( std::max( shown, 1 ) ), 190 );
    drawTextFx( "TROPHIES", mid, y + 18.0f * u, 28.0f * u, Accent, AlignE::CENTER, 0.8f );
    if ( all == 0 ) drawText( "THE SHELF IS EMPTY. FINISH A SEASON.", mid, y + 70.0f * u, 14.0f * u, Dim, AlignE::CENTER );
    for ( int i = 0; i < shown; ++i )
    {
        // The newest first.
        const std::vector<std::string> p = splitLine( m_records.m_trophies[static_cast<size_t>( all - 1 - i )], ':' );
        if ( p.size() < 4 ) continue;
        const int   place = std::atoi( p[2].c_str() );
        const Color c = place == 1 ? Gold : place <= 3 ? Ink : Dim;
        const float ry = y + 68.0f * u + row * static_cast<float>( i );
        // A cup: gold, silver, bronze or a plain disc.
        const Color cup = place == 1   ? Gold
                          : place == 2 ? Color{ 205, 212, 224, 255 }
                          : place == 3 ? Color{ 204, 128, 70, 255 }
                                       : Color{ 90, 96, 112, 255 };
        const float cx = x + 40.0f * u;
        DrawCircleSector( Vector2{ cx, ry + 2.0f * u }, 10.0f * u, 0.0f, 180.0f, 12, cup );
        DrawRectangleRec( Rectangle{ cx - 2.0f * u, ry + 10.0f * u, 4.0f * u, 7.0f * u }, cup );
        DrawRectangleRec( Rectangle{ cx - 7.0f * u, ry + 16.0f * u, 14.0f * u, 3.0f * u }, cup );
        drawText( format( "PLACE %d", place ), x + 76.0f * u, ry, 15.0f * u, c );
        drawText( divisionName( std::atoi( p[1].c_str() ) ), x + 220.0f * u, ry, 15.0f * u, c );
        drawText( p[0] == "M" ? "MOTORCYCLES" : "CARS", x + 520.0f * u, ry, 13.0f * u, Dim );
        drawText( p[3], x + w - 30.0f * u, ry, 13.0f * u, Dim, AlignE::RIGHT );
    }
    drawMenu( "", { "BACK" }, {}, y + 106.0f * u + row * static_cast<float>( std::max( shown, 1 ) ) );
}

void Game::leagueResultsInput( const MenuInput &m )
{
    const bool over = !m_lg.m_season.running();
    if ( m_resultPage == 0 )
    {
        if ( m.m_accept )
        {
            m_resultPage = 1;
            m_menuIndex = 0;
            m_stateTime = 0.0f;
            m_audio.play( SfxE::SELECT );
        }
        return;
    }
    if ( m_resultPage == 1 && !over && ( m.m_up || m.m_down ) )
    {
        m_menuIndex = 1 - m_menuIndex;
        m_audio.play( SfxE::TICK );
    }
    if ( !m.m_accept ) return;
    m_audio.play( SfxE::SELECT );
    if ( m_resultPage == 1 && over )
    {
        m_resultPage = 2;
        m_menuIndex = 0;
        m_stateTime = 0.0f;
        return;
    }
    const bool next = m_resultPage == 1 && m_menuIndex == 0;
    const bool bikes = m_lg.m_bikes;
    m_lg.m_recorded = false;
    startDemo();
    if ( next )
        openSeason( bikes );
    else
        m_menuIndex = static_cast<int>( TitleE::CHAMPIONSHIP );
}

void Game::drawLeagueResults()
{
    drawHud();
    const float W = static_cast<float>( GetScreenWidth() ), H = static_cast<float>( GetScreenHeight() );
    const float u = unit();
    DrawRectangle( 0, 0, static_cast<int>( W ), static_cast<int>( H ), Color{ 0, 0, 0, 150 } );
    const float w = 800.0f * u, mid = W * 0.5f;
    const float x = mid - w * 0.5f, y = H * 0.05f, row = 25.0f * u;
    const std::vector<LeagueRival> &list =
        leagueRivals( m_lg.m_season.running() ? m_lg.m_season.m_division : m_lg.m_endDivision );
    auto nameOf = [&]( int who ) { return who < 0 ? std::string( "YOU" ) : list[static_cast<size_t>( who )].m_name; };
    auto countryOf = [&]( int who )
    { return who < 0 ? m_settings.m_homeCountry : list[static_cast<size_t>( who )].m_country; };
    auto colourOf = [&]( int who )
    { return paintColor( who < 0 ? m_paintIndex : list[static_cast<size_t>( who )].m_paint ); };
    auto line = [&]( int rank, int who, const std::string &right, const std::string &extra, float ry )
    {
        const Color c = who < 0 ? Accent : ( rank == 1 ? Gold : Ink );
        drawText( format( "%2d", rank ), x + 28.0f * u, ry, 14.0f * u, c );
        DrawRectangleRec( Rectangle{ x + 65.0f * u, ry - 1.0f * u, 8.0f * u, 16.0f * u }, Color{ 255, 255, 255, 90 } );
        DrawRectangleRec( Rectangle{ x + 66.0f * u, ry, 6.0f * u, 14.0f * u }, colourOf( who ) );
        drawText( nameOf( who ), x + 84.0f * u, ry, 14.0f * u, c );
        drawText( countryOf( who ), x + 340.0f * u, ry, 12.0f * u, Dim );
        if ( who == m_lg.m_opponent ) drawText( "OPPONENT", x + 500.0f * u, ry, 10.0f * u, Cyan );
        drawText( right, x + w - 110.0f * u, ry, 14.0f * u, c, AlignE::RIGHT );
        drawText( extra, x + w - 30.0f * u, ry, 14.0f * u, c, AlignE::RIGHT );
    };
    const float h = 100.0f * u + row * LeagueEntrants;

    if ( m_resultPage == 2 )
    {
        const int  place = m_lg.m_endPlace;
        const int  now = m_lg.m_season.m_division, was = m_lg.m_endDivision;
        panel( x, y + 70.0f * u, w, 260.0f * u, 200 );
        drawTextFx( place == 1 ? "CHAMPION!" : format( "SEASON OVER  -  P%d", place ), mid, y + 104.0f * u, 46.0f * u,
                    place == 1 ? Gold : Ink, AlignE::CENTER, 1.0f );
        drawText( std::string( divisionName( was ) ) + format( "   %d POINTS", m_lg.m_season.m_points[0] ), mid,
                  y + 180.0f * u, 18.0f * u, Accent, AlignE::CENTER );
        drawText( format( now > was   ? "PROMOTED TO THE %s"
                          : now < was ? "RELEGATED TO THE %s"
                                      : "THE %s AGAIN NEXT SEASON",
                          lang::text( divisionName( now ) ).c_str() ),
                  mid, y + 224.0f * u, 16.0f * u, now > was ? Green : now < was ? Red : Ink, AlignE::CENTER );
        drawText( "THE TROPHY STANDS ON YOUR SHELF", mid, y + 268.0f * u, 12.0f * u, Dim, AlignE::CENTER );
        drawMenu( "", { "TITLE" }, {}, y + 350.0f * u );
        return;
    }
    panel( x, y, w, h, 200 );
    if ( m_resultPage == 0 )
    {
        drawTextFx( format( "ROUND %d RESULT", m_lg.m_round + 1 ), mid, y + 18.0f * u, 26.0f * u, Accent, AlignE::CENTER,
                    0.8f );
        const float winner = m_results.empty() ? 0.0f : m_results.front().m_time;
        for ( size_t i = 0; i < m_results.size(); ++i )
        {
            const ResultLine &l = m_results[i];
            const int         points = l.m_points + ( l.m_driver == m_lg.m_sector ? 1 : 0 );
            line( static_cast<int>( i ) + 1, l.m_driver, i == 0 ? clockText( l.m_time ) : format( "+%.1f", l.m_time - winner ),
                  points ? format( "+%d", points ) : std::string(), y + 62.0f * u + row * static_cast<float>( i ) );
        }
        if ( m_lg.m_sector >= -1 )
            drawText( format( "FASTEST LAST 2 KM, ONE POINT: %s", lang::text( nameOf( m_lg.m_sector ) ).c_str() ), mid, y + h - 24.0f * u, 12.0f * u, Cyan,
                      AlignE::CENTER );
        // The opponent has a word to say.
        const LeagueRival &foe = list[static_cast<size_t>( m_lg.m_opponent )];
        bool               ahead = false;
        for ( const ResultLine &l : m_results )
        {
            if ( l.m_driver == m_lg.m_opponent ) ahead = true;
            if ( l.m_driver == m_lg.m_opponent || l.m_driver < 0 ) break;
        }
        drawTextFx( says( foe.m_name, ahead ? foe.m_won : foe.m_lost ), mid, y + h + 18.0f * u, 14.0f * u, Gold,
                    AlignE::CENTER, 0.6f );
        drawText( "CONTINUE", mid, y + h + 54.0f * u, 16.0f * u, Ink, AlignE::CENTER );
        return;
    }
    drawTextFx( format( "STANDINGS AFTER ROUND %d", m_lg.m_round + 1 ), mid, y + 18.0f * u, 24.0f * u, Accent,
                AlignE::CENTER, 0.8f );
    const auto table = m_lg.m_season.table();
    for ( size_t i = 0; i < table.size(); ++i )
        line( static_cast<int>( i ) + 1, table[i].first, "", format( "%d", table[i].second ),
              y + 62.0f * u + row * static_cast<float>( i ) );
    drawText( "THE FIRST THREE RISE, THE LAST THREE FALL", mid, y + h - 24.0f * u, 12.0f * u, Dim, AlignE::CENTER );
    if ( m_lg.m_season.running() )
        drawMenu( "", { "NEXT RACE", "TITLE" }, {}, y + h + 14.0f * u );
    else
        drawMenu( "", { "SEASON RESULT" }, {}, y + h + 14.0f * u );
}

void Game::openLeagueTest()
{
    const std::string &screen = m_options.m_screen;
    if ( m_options.m_league > 0 || screen == "calendar" || screen == "rivals" || screen == "standings" )
    {
        // A season in the asked division, the rounds before the asked one driven by the rivals alone (the player
        // fifth).
        const bool bikes = m_options.m_leagueBikes;
        const int  round = m_options.m_league > 0 ? m_options.m_league - 1 : screen == "standings" ? 3 : 2;
        LeagueSeason s;
        s.m_division = m_options.m_leagueDivision;
        s.start( m_options.m_seed ? m_options.m_seed : 3 );
        for ( int i = 0; i < round; ++i )
        {
            std::vector<ResultLine> lines;
            for ( int k = 0; k < LeagueEntrants; ++k )
            {
                const int who = k == 4 ? -1 : ( ( k < 4 ? k : k - 1 ) + i * 3 ) % RivalCount;
                lines.push_back( { who, 300.0f + static_cast<float>( k ) * 1.7f, 0 } );
            }
            s.score( lines, -1 );
        }
        ( bikes ? m_records.m_leagueBikes : m_records.m_leagueCars ) = s.text();
        openSeason( bikes );
        if ( screen == "rivals" )
        {
            m_lg.m_opponent = s.opponent();
            m_state = StateE::RIVALS;
        }
        else if ( screen == "standings" )
        {
            m_lg.m_round = round - 1;
            m_lg.m_opponent = s.opponent();
            m_mode = ModeE::LEAGUE;
            m_state = StateE::RESULTS;
            m_resultPage = 1;
        }
        else if ( m_options.m_league > 0 )
            startLeagueRace();
    }
    else if ( screen == "league" )
        m_state = StateE::LEAGUE;
    else if ( screen == "trophies" )
    {
        m_records.m_trophies = { "C:0:4:2026", "C:0:2:2026", "M:0:1:2026", "C:1:3:2026", "C:2:1:2027" };
        m_state = StateE::TROPHIES;
    }
}

}   // namespace sunstreak
