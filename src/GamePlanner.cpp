/**
 * @file GamePlanner.cpp
 * @brief Journeys of one's own: the planner's screens (map, lists, the three proposals), driving what was planned,
 *        saving it on the way, and its results.
 * @author Rene Weller
 */
#include "Game.h"

#include "Lang.h"
#include "UiCommon.h"
#include "VectorFont.h"
#include "WorldMap.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>

namespace sunstreak
{

using namespace ui;

namespace
{

constexpr float LatTop = 84.0f;          ///< the painted map's upper edge
constexpr float LatBottom = -90.0f;      ///< and lower (Antarctica's places are chosen on this map)
constexpr int   MapWidth = 4096;         ///< its width in pixels
constexpr float MostZoom = 40.0f;        ///< how close one may look
constexpr size_t KeptJourneys = 8;       ///< MY JOURNEYS holds so many
constexpr const char *StyleNames[] = { "DIRECT", "SCENIC", "LEGENDARY" };   ///< the three ways' names

/**
 * @brief A style's colour on the map.
 * @param[in] style  which
 * @return it
 */
Color styleColour( int style )
{
    return style == 0 ? Cyan : style == 1 ? Green : Gold;
}

/**
 * @brief Where a planned journey under way is kept.
 * @return the file
 */
std::string journeyPath()
{
    return configDirectory() + "/journey.txt";
}

/**
 * @brief A place's name.
 * @param[in] b  the place
 * @return it
 */
const char *nameOf( BiomeE b )
{
    const char *n = biomeDef( b ).m_name;
    return n ? n : "";
}

/**
 * @brief The country a place is listed under.
 * @param[in] b  the place
 * @return its name
 */
std::string countryOf( BiomeE b )
{
    const char *c = biomeDef( b ).m_country;
    return c ? c : "ELSEWHERE";
}

/**
 * @brief A longitude brought near another, the short way round.
 * @param[in] lon   degrees
 * @param[in] near  degrees
 * @return lon plus or minus whole turns
 */
float nearLon( float lon, float near )
{
    while ( lon - near > 180.0f ) lon -= 360.0f;
    while ( lon - near < -180.0f ) lon += 360.0f;
    return lon;
}

/** @brief The part of the world shown in a box of the screen. */
struct MapView
{
    Rectangle m_box{};          ///< on the screen
    float     m_lon = 0.0f;     ///< in its middle
    float     m_lat = 0.0f;     ///< (north)
    float     m_scale = 1.0f;   ///< pixels per degree

    /**
     * @brief Where a point of the globe is drawn.
     * @param[in] lon  degrees east
     * @param[in] lat  degrees north
     * @return the pixel
     */
    Vector2 at( float lon, float lat ) const
    {
        return { m_box.x + m_box.width * 0.5f + ( nearLon( lon, m_lon ) - m_lon ) * m_scale,
                 m_box.y + m_box.height * 0.5f - ( lat - m_lat ) * m_scale };
    }
};

/**
 * @brief Draws the land of a view: the painted world, and sharp borders where one looks closely.
 * @param[in] map   the painted world
 * @param[in] view  what to show
 */
void drawLand( const Texture2D &map, const MapView &view )
{
    const Rectangle &b = view.m_box;
    DrawRectangleRec( b, Color{ 12, 30, 60, 240 } );
    BeginScissorMode( static_cast<int>( b.x ), static_cast<int>( b.y ), static_cast<int>( b.width ),
                      static_cast<int>( b.height ) );
    const float top = b.y + b.height * 0.5f - ( LatTop - view.m_lat ) * view.m_scale;
    for ( int k = -1; k <= 1; ++k )
    {
        const float left = b.x + b.width * 0.5f + ( -180.0f + 360.0f * static_cast<float>( k ) - view.m_lon ) * view.m_scale;
        DrawTexturePro( map, Rectangle{ 0, 0, static_cast<float>( map.width ), static_cast<float>( map.height ) },
                        Rectangle{ left, top, 360.0f * view.m_scale, ( LatTop - LatBottom ) * view.m_scale }, Vector2{},
                        0.0f, WHITE );
    }
    if ( view.m_scale > 14.0f )
    {
        const float halfW = b.width * 0.5f / view.m_scale, halfH = b.height * 0.5f / view.m_scale;
        for ( const MapArea &a : mapCountries() )
        {
            const float mid = a.m_box.x + a.m_box.width * 0.5f;
            if ( a.m_box.y > view.m_lat + halfH || a.m_box.y + a.m_box.height < view.m_lat - halfH ||
                 std::abs( nearLon( mid, view.m_lon ) - view.m_lon ) > halfW + a.m_box.width * 0.5f )
                continue;
            for ( const auto &ring : a.m_rings )
                for ( size_t i = 0; i < ring.size(); ++i )
                {
                    const Vector2 &p = ring[i], &q = ring[( i + 1 ) % ring.size()];
                    if ( std::abs( p.x - q.x ) >= 180.0f ) continue;
                    // (The end from the start on: an edge across the view's far side must not span the picture.)
                    const Vector2 from = view.at( p.x, p.y );
                    DrawLineV( from, { from.x + ( q.x - p.x ) * view.m_scale, view.at( q.x, q.y ).y },
                               Color{ 222, 236, 250, 200 } );
                }
        }
    }
    EndScissorMode();
}

/**
 * @brief Draws a journey's line over a view, with a dot per place.
 * @param[in] view    the view
 * @param[in] places  the places
 * @param[in] colour  the line's colour
 * @param[in] width   in pixels
 */
void drawWay( const MapView &view, const std::vector<BiomeE> &places, Color colour, float width )
{
    BeginScissorMode( static_cast<int>( view.m_box.x ), static_cast<int>( view.m_box.y ),
                      static_cast<int>( view.m_box.width ), static_cast<int>( view.m_box.height ) );
    GeoPoint prev;
    for ( size_t i = 0; i < places.size(); ++i )
    {
        GeoPoint g;
        if ( !placeLocation( places[i], g ) ) continue;
        const Vector2 p = view.at( g.m_lon, g.m_lat );
        if ( i > 0 )
        {
            // The short way round, also where it leaves one edge and comes in at the other.
            const float d = nearLon( g.m_lon, prev.m_lon ) - prev.m_lon;
            const Vector2 q = view.at( prev.m_lon, prev.m_lat );
            DrawLineEx( q, Vector2{ q.x + d * view.m_scale, p.y }, width, colour );
        }
        DrawCircleV( p, width * 0.95f, colour );
        prev = g;
    }
    for ( size_t i : { size_t{ 0 }, places.size() - 1 } )
    {
        GeoPoint g;
        if ( places.empty() || !placeLocation( places[i], g ) ) continue;
        const Vector2 p = view.at( g.m_lon, g.m_lat );
        DrawCircleV( p, width * 2.2f, i == 0 ? Ink : Accent );
        DrawCircleV( p, width * 1.0f, Color{ 8, 10, 22, 255 } );
    }
    EndScissorMode();
}

/**
 * @brief The view that shows all of some journeys.
 * @param[in] box    on the screen
 * @param[in] plans  the journeys
 * @return it
 */
MapView fitView( const Rectangle &box, const std::vector<const RoutePlan *> &plans )
{
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
    for ( const RoutePlan *p : plans )
    {
        float lon = 0.0f;
        bool  first = true;
        for ( BiomeE b : p->m_places )
        {
            GeoPoint g;
            if ( !placeLocation( b, g ) ) continue;
            // (Unwrapped from the start on, so that a way over the date line stays in one piece.)
            lon = first ? ( x0 < 1e8f ? nearLon( g.m_lon, ( x0 + x1 ) * 0.5f ) : g.m_lon ) : nearLon( g.m_lon, lon );
            first = false;
            x0 = std::min( x0, lon ), x1 = std::max( x1, lon );
            y0 = std::min( y0, g.m_lat ), y1 = std::max( y1, g.m_lat );
        }
    }
    MapView v;
    v.m_box = box;
    if ( x0 > x1 ) return v;
    v.m_lon = ( x0 + x1 ) * 0.5f;
    v.m_lat = ( y0 + y1 ) * 0.5f;
    v.m_scale = std::min( { box.width / std::max( 6.0f, ( x1 - x0 ) * 1.12f ), box.height / std::max( 4.0f, ( y1 - y0 ) * 1.2f ),
                            70.0f } );
    return v;
}

/**
 * @brief Writes a text no wider than a room.
 * @param[in] text   the text
 * @param[in] x      anchor
 * @param[in] y      top
 * @param[in] size   size wanted
 * @param[in] room   pixels
 * @param[in] c      colour
 * @param[in] align  alignment
 */
void drawFitted( const std::string &text, float x, float y, float size, float room, Color c, AlignE align )
{
    drawText( text, x, y, size * std::min( 1.0f, room / std::max( 1.0f, textWidth( text, size ) ) ), c, align );
}

/**
 * @brief What a list is ordered and jumped through by: the line as it is shown, its umlauts as their plain letters.
 * @param[in] english  the name
 * @return the key
 */
std::string listKey( const std::string &english )
{
    std::string key = lang::text( english );
    for ( const auto &[umlaut, plain] : { std::pair{ "\xC3\x84", "A" }, std::pair{ "\xC3\x96", "O" },
                                          std::pair{ "\xC3\x9C", "U" } } )
        for ( size_t at = key.find( umlaut ); at != std::string::npos; at = key.find( umlaut ) ) key.replace( at, 2, plain );
    return key;
}

/**
 * @brief The lines of the planner's lists: the countries with places to choose, or a country's places.
 * @param[in] country  the country opened (empty: the countries)
 * @return names and, for places, which (else MEADOW)
 */
std::vector<std::pair<std::string, BiomeE>> listLines( const std::string &country )
{
    std::map<std::string, BiomeE> sorted;
    for ( BiomeE b : plannablePlaces() )
    {
        if ( country.empty() )
            sorted.emplace( countryOf( b ), b );
        else if ( countryOf( b ) == country )
            sorted.emplace( nameOf( b ), b );
    }
    std::vector<std::pair<std::string, BiomeE>> lines( sorted.begin(), sorted.end() );
    std::sort( lines.begin(), lines.end(),
               []( const auto &a, const auto &b ) { return listKey( a.first ) < listKey( b.first ); } );
    return lines;
}

/**
 * @brief The first gamepad there is.
 * @return its number, or -1
 */
int firstPad()
{
    for ( int i = 0; i < 4; ++i )
        if ( IsGamepadAvailable( i ) ) return i;
    return -1;
}

/**
 * @brief Whether a gamepad button was pressed.
 * @param[in] button  which
 * @return true if it was
 */
bool padPressed( int button )
{
    const int p = firstPad();
    return p >= 0 && IsGamepadButtonPressed( p, button );
}

}   // namespace

bool Game::requestFromOptions( RouteRequest &request ) const
{
    std::stringstream        ss( m_options.m_plan );
    std::vector<std::string> part;
    for ( std::string s; std::getline( ss, s, ',' ); ) part.push_back( s );
    if ( part.size() < 2 ) return false;
    const int from = biomeId( part[0] ), to = biomeId( part[1] );
    if ( from < 0 || to < 0 ) return false;
    request = RouteRequest{ static_cast<BiomeE>( from ), static_cast<BiomeE>( to ), PlanStyleE::DIRECT, 0 };
    if ( part.size() > 2 ) request.m_style = static_cast<PlanStyleE>( std::clamp( std::atoi( part[2].c_str() ), 0, 2 ) );
    if ( part.size() > 3 ) request.m_stages = std::max( 0, std::atoi( part[3].c_str() ) );
    return true;
}

void Game::openPlanner()
{
    m_state = StateE::PLANNER;
    m_planner.m_page = PlannerPageE::HOME;
    m_planner.m_index = 0;
}

void Game::closePlannerMap()
{
    if ( m_planner.m_map.id ) UnloadTexture( m_planner.m_map );
    m_planner.m_map = Texture2D{};
}

void Game::ensurePlannerMap()
{
    if ( m_planner.m_map.id ) return;
    std::vector<GeoPoint> seen;
    for ( int i = 0; i < biomeCount(); ++i )
    {
        GeoPoint g;
        if ( m_records.m_seen.test( static_cast<size_t>( i ) ) && placeLocation( static_cast<BiomeE>( i ), g ) )
            seen.push_back( g );
    }
    const Image img =
        paintWorldMap( MapWidth, static_cast<int>( MapWidth * ( LatTop - LatBottom ) / 360.0f ), LatTop, LatBottom, seen );
    m_planner.m_map = LoadTextureFromImage( img );
    SetTextureFilter( m_planner.m_map, TEXTURE_FILTER_BILINEAR );
    UnloadImage( img );
}

void Game::plannerProposals()
{
    for ( int s = 0; s < static_cast<int>( PlanStyleE::COUNT ); ++s )
        m_planner.m_plans[static_cast<size_t>( s )] = planRoute(
            m_planner.m_request.m_from, m_planner.m_request.m_to, static_cast<PlanStyleE>( s ), m_planner.m_request.m_stages );
    m_planner.m_page = PlannerPageE::ROUTES;
}

void Game::plannerSurprise()
{
    // Two places far enough apart to be a journey, another pair every time.
    const auto &all = plannablePlaces();
    const auto  now = static_cast<uint64_t>( randomSeed() );
    for ( uint64_t i = 0; i < 200; ++i )
    {
        const BiomeE a = all[hash64( now + i * 2 ) % all.size()], b = all[hash64( now + i * 2 + 1 ) % all.size()];
        const double km = placeDistance( a, b );
        if ( km < 500.0 || ( km > 4000.0 && i < 100 ) ) continue;
        m_planner.m_request.m_from = a;
        m_planner.m_request.m_to = b;
        break;
    }
    plannerProposals();
}

std::vector<std::string> Game::plannerHomeItems() const
{
    std::vector<std::string> items;
    if ( std::ifstream( journeyPath() ) ) items.push_back( "CONTINUE" );
    items.insert( items.end(), { "NEW JOURNEY", "SURPRISE ME", "MY JOURNEYS", "ENTER A CODE", "BACK" } );
    return items;
}

void Game::plannerPick( bool goal )
{
    m_planner.m_goalNext = goal;
    m_planner.m_page = PlannerPageE::MAP;
    GeoPoint g;
    const BiomeE here = goal ? m_planner.m_request.m_from : m_planner.m_request.m_to;
    if ( placeLocation( here, g ) && ( goal || here != BiomeE::MEADOW ) )
    {
        m_planner.m_cursor = { g.m_lon, g.m_lat };
        m_planner.m_snap = here;
    }
    else
    {
        m_planner.m_cursor = { 10.0f, 50.0f };
        m_planner.m_snap = plannablePlaces().front();
    }
    m_planner.m_lon = m_planner.m_cursor.x;
    m_planner.m_lat = m_planner.m_cursor.y;
    if ( m_planner.m_zoom < 1.5f ) m_planner.m_zoom = 4.0f;
}

void Game::plannerChosen( BiomeE place )
{
    m_audio.play( SfxE::SELECT );
    if ( !m_planner.m_goalNext )
    {
        m_planner.m_request.m_from = place;
        plannerPick( true );
    }
    else if ( place != m_planner.m_request.m_from )
    {
        m_planner.m_request.m_to = place;
        plannerProposals();
    }
    else
    {
        m_audio.play( SfxE::WARNING );
        m_planner.m_page = PlannerPageE::MAP;
    }
}

void Game::plannerStep( const MenuInput &m )
{
    PlannerScreen &p = m_planner;
    auto           move = [&]( int &index, int count )
    {
        if ( count <= 0 ) return;
        if ( m.m_up ) index = ( index + count - 1 ) % count, m_audio.play( SfxE::TICK );
        if ( m.m_down ) index = ( index + 1 ) % count, m_audio.play( SfxE::TICK );
    };
    switch ( p.m_page )
    {
    case PlannerPageE::HOME:
    {
        const std::vector<std::string> items = plannerHomeItems();
        move( p.m_index, static_cast<int>( items.size() ) );
        p.m_index = std::clamp( p.m_index, 0, static_cast<int>( items.size() ) - 1 );
        const std::string item = items[static_cast<size_t>( p.m_index )];
        if ( m.m_back || ( m.m_accept && item == "BACK" ) )
        {
            m_audio.play( SfxE::SELECT );
            closePlannerMap();
            m_state = StateE::RALLIES;
            m_menuIndex = 0;
        }
        else if ( m.m_accept )
        {
            m_audio.play( SfxE::SELECT );
            if ( item == "CONTINUE" )
                resumePlanned();
            else if ( item == "NEW JOURNEY" )
            {
                p.m_request = RouteRequest{};
                plannerPick( false );
            }
            else if ( item == "SURPRISE ME" )
                plannerSurprise();
            else if ( item == "MY JOURNEYS" )
            {
                p.m_page = PlannerPageE::MINE;
                p.m_listIndex = 0;
            }
            else
                openCodeEntry( std::string(), true );
        }
        break;
    }
    case PlannerPageE::MINE:
    {
        const int count = static_cast<int>( m_records.m_planned.size() ) + 1;
        move( p.m_listIndex, count );
        if ( m.m_back || ( m.m_accept && p.m_listIndex == count - 1 ) )
        {
            m_audio.play( SfxE::SELECT );
            p.m_page = PlannerPageE::HOME;
        }
        else if ( m.m_accept )
        {
            RouteRequest r;
            if ( decodeRoute( m_records.m_planned[static_cast<size_t>( p.m_listIndex )].first, r ) == RouteCodeE::OK )
            {
                m_audio.play( SfxE::SELECT );
                p.m_request = r;
                plannerProposals();
            }
            else
                m_audio.play( SfxE::WARNING );
        }
        break;
    }
    case PlannerPageE::MAP: plannerMapStep( m ); break;
    case PlannerPageE::LIST:
    {
        const auto lines = listLines( p.m_country );
        const int  count = static_cast<int>( lines.size() );
        // (Arrows and the pad only: W and S are letters here.)
        const bool up = IsKeyPressed( KEY_UP ) || IsKeyPressedRepeat( KEY_UP ) || ( m.m_up && !IsKeyPressed( KEY_W ) );
        const bool down = IsKeyPressed( KEY_DOWN ) || IsKeyPressedRepeat( KEY_DOWN ) || ( m.m_down && !IsKeyPressed( KEY_S ) );
        if ( up ) p.m_listIndex = ( p.m_listIndex + count - 1 ) % count, m_audio.play( SfxE::TICK );
        if ( down ) p.m_listIndex = ( p.m_listIndex + 1 ) % count, m_audio.play( SfxE::TICK );
        for ( int c = GetCharPressed(); c > 0; c = GetCharPressed() )
        {
            // A typed letter goes to the next line that begins with it.
            const char ch = static_cast<char>( std::toupper( c ) );
            for ( int i = 1; i <= count; ++i )
                if ( const int at = ( p.m_listIndex + i ) % count; listKey( lines[static_cast<size_t>( at )].first )[0] == ch )
                {
                    p.m_listIndex = at;
                    break;
                }
        }
        // The shoulder buttons jump from letter to letter.
        const int jump = ( padPressed( GAMEPAD_BUTTON_RIGHT_TRIGGER_1 ) || IsKeyPressed( KEY_PAGE_DOWN ) ? 1 : 0 ) -
                         ( padPressed( GAMEPAD_BUTTON_LEFT_TRIGGER_1 ) || IsKeyPressed( KEY_PAGE_UP ) ? 1 : 0 );
        if ( jump != 0 )
        {
            const char was = listKey( lines[static_cast<size_t>( p.m_listIndex )].first )[0];
            for ( int i = 1; i < count; ++i )
                if ( const int at = ( p.m_listIndex + jump * i + count * 2 ) % count;
                     listKey( lines[static_cast<size_t>( at )].first )[0] != was )
                {
                    p.m_listIndex = at;
                    break;
                }
        }
        const bool back = m.m_back && !IsKeyPressed( KEY_SPACE );
        if ( back )
        {
            m_audio.play( SfxE::SELECT );
            if ( p.m_country.empty() )
                p.m_page = PlannerPageE::MAP;
            else
            {
                const auto countries = listLines( std::string() );
                p.m_listIndex = 0;
                for ( size_t i = 0; i < countries.size(); ++i )
                    if ( countries[i].first == p.m_country ) p.m_listIndex = static_cast<int>( i );
                p.m_country.clear();
            }
        }
        else if ( m.m_accept )
        {
            if ( p.m_country.empty() )
            {
                m_audio.play( SfxE::SELECT );
                p.m_country = lines[static_cast<size_t>( p.m_listIndex )].first;
                p.m_listIndex = 0;
            }
            else
                plannerChosen( lines[static_cast<size_t>( p.m_listIndex )].second );
        }
        break;
    }
    case PlannerPageE::ROUTES:
    {
        const int style = static_cast<int>( p.m_request.m_style );
        const int side = ( m.m_right ? 1 : 0 ) - ( m.m_left ? 1 : 0 );
        const int step = ( m.m_down ? 1 : 0 ) - ( m.m_up ? 1 : 0 );
        const int styles = static_cast<int>( PlanStyleE::COUNT );
        if ( side != 0 )
        {
            p.m_request.m_style = static_cast<PlanStyleE>( ( style + styles + side ) % styles );
            m_audio.play( SfxE::TICK );
        }
        if ( step != 0 )
        {
            int at = 0;
            for ( int i = 0; i < RouteLengthCount; ++i )
                if ( RouteLengths[i] == p.m_request.m_stages ) at = i;
            p.m_request.m_stages = RouteLengths[( at + RouteLengthCount + step ) % RouteLengthCount];
            plannerProposals();
            m_audio.play( SfxE::TICK );
        }
        if ( m.m_back )
        {
            m_audio.play( SfxE::SELECT );
            plannerPick( true );
        }
        else if ( IsKeyPressed( KEY_X ) || padPressed( GAMEPAD_BUTTON_RIGHT_FACE_LEFT ) )
            plannerSurprise();
        else if ( m.m_accept )
        {
            if ( drivingAllowed() )
            {
                m_audio.play( SfxE::SELECT );
                startPlanned( p.m_request );
            }
        }
        break;
    }
    }
}

bool Game::drivingAllowed()
{
    if ( m_records.carUnlocked( m_carIndex ) && m_records.paintUnlocked( m_paintIndex ) ) return true;
    popup( "LOCKED", "CHOOSE ANOTHER VEHICLE OR PAINT IN THE GARAGE", Red, 0.8f, 2.4f );
    m_audio.play( SfxE::WARNING );
    return false;
}

void Game::plannerMapStep( const MenuInput &m )
{
    PlannerScreen &p = m_planner;
    const float    dt = std::min( 0.05f, GetFrameTime() );
    const int      pad = firstPad();
    const float    W = static_cast<float>( GetScreenWidth() ), H = static_cast<float>( GetScreenHeight() );
    const float    scale = W / 360.0f * p.m_zoom;

    // Closer and further: the triggers, plus and minus, the wheel.
    float zoom = GetMouseWheelMove() * 0.18f;
    if ( pad >= 0 )
    {
        const float rt = GetGamepadAxisMovement( pad, GAMEPAD_AXIS_RIGHT_TRIGGER );
        const float lt = GetGamepadAxisMovement( pad, GAMEPAD_AXIS_LEFT_TRIGGER );
        zoom += ( std::max( 0.0f, rt ) - std::max( 0.0f, lt ) ) * 1.8f * dt;
    }
    for ( int c = GetCharPressed(); c > 0; c = GetCharPressed() ) zoom += c == '+' ? 0.3f : c == '-' ? -0.3f : 0.0f;
    if ( IsKeyDown( KEY_KP_ADD ) ) zoom += 1.8f * dt;
    if ( IsKeyDown( KEY_KP_SUBTRACT ) ) zoom -= 1.8f * dt;
    p.m_zoom = clampf( p.m_zoom * std::exp( zoom ), 1.0f, MostZoom );

    // The stick and the mouse move the cursor; the arrows and the d-pad go to the next place that way.
    float sx = 0.0f, sy = 0.0f;
    if ( pad >= 0 )
    {
        sx = GetGamepadAxisMovement( pad, GAMEPAD_AXIS_LEFT_X );
        sy = GetGamepadAxisMovement( pad, GAMEPAD_AXIS_LEFT_Y );
        if ( std::hypot( sx, sy ) < 0.2f ) sx = sy = 0.0f;
    }
    bool moved = false, free = false;
    if ( sx != 0.0f || sy != 0.0f )
    {
        const float speed = 620.0f * std::hypot( sx, sy ) * dt / scale;
        p.m_cursor.x += sx * speed;
        p.m_cursor.y -= sy * speed;
        free = true;
    }
    const Vector2 mouseBy = GetMouseDelta();
    const Vector2 mouse = GetMousePosition();
    if ( std::abs( mouseBy.x ) + std::abs( mouseBy.y ) > 0.5f )
    {
        p.m_cursor.x = p.m_lon + ( mouse.x - W * 0.5f ) / scale;
        p.m_cursor.y = p.m_lat - ( mouse.y - H * 0.5f ) / scale;
        free = true;
    }
    p.m_cursor.y = clampf( p.m_cursor.y, LatBottom + 2.0f, LatTop - 2.0f );
    p.m_cursor.x = nearLon( p.m_cursor.x, 0.0f );
    const auto pressed = [&]( int key, int button )
    { return IsKeyPressed( key ) || IsKeyPressedRepeat( key ) || padPressed( button ); };
    const int dx = ( pressed( KEY_RIGHT, GAMEPAD_BUTTON_LEFT_FACE_RIGHT ) ? 1 : 0 ) -
                   ( pressed( KEY_LEFT, GAMEPAD_BUTTON_LEFT_FACE_LEFT ) ? 1 : 0 );
    const int dy = ( pressed( KEY_UP, GAMEPAD_BUTTON_LEFT_FACE_UP ) ? 1 : 0 ) -
                   ( pressed( KEY_DOWN, GAMEPAD_BUTTON_LEFT_FACE_DOWN ) ? 1 : 0 );
    GeoPoint here;
    placeLocation( p.m_snap, here );
    if ( dx != 0 || dy != 0 )
    {
        // The nearest place in that direction, one further to the side counting as further off.
        float  best = 1e18f;
        BiomeE to = p.m_snap;
        for ( BiomeE b : plannablePlaces() )
        {
            GeoPoint g;
            placeLocation( b, g );
            const float x = nearLon( g.m_lon, here.m_lon ) - here.m_lon, y = g.m_lat - here.m_lat;
            const float ahead = x * static_cast<float>( dx ) + y * static_cast<float>( dy );
            const float aside = std::abs( x * static_cast<float>( dy ) - y * static_cast<float>( dx ) );
            if ( ahead <= 0.01f || aside > ahead * 1.4f ) continue;
            if ( const float d = ahead + 2.0f * aside; d < best ) best = d, to = b;
        }
        if ( to != p.m_snap )
        {
            p.m_snap = to;
            placeLocation( to, here );
            p.m_cursor = { here.m_lon, here.m_lat };
            moved = true;
            m_audio.play( SfxE::TICK );
        }
    }
    else if ( free )
    {
        float        best = 1e18f;
        const float  squeeze = std::cos( p.m_cursor.y * DEG2RAD );
        const BiomeE was = p.m_snap;
        for ( BiomeE b : plannablePlaces() )
        {
            GeoPoint g;
            placeLocation( b, g );
            const float x = ( nearLon( g.m_lon, p.m_cursor.x ) - p.m_cursor.x ) * std::max( 0.3f, squeeze ),
                        y = g.m_lat - p.m_cursor.y;
            if ( x * x + y * y < best ) best = x * x + y * y, p.m_snap = b;
        }
        if ( was != p.m_snap ) m_audio.play( SfxE::TICK );
    }
    // The view follows the cursor once it nears an edge.
    const float halfW = W * 0.5f / scale * 0.6f, halfH = H * 0.5f / scale * 0.5f;
    const float offX = nearLon( p.m_cursor.x, p.m_lon ) - p.m_lon, offY = p.m_cursor.y - p.m_lat;
    if ( sx != 0.0f || sy != 0.0f || moved )
    {
        if ( std::abs( offX ) > halfW ) p.m_lon += offX - std::copysign( halfW, offX );
        if ( std::abs( offY ) > halfH ) p.m_lat += offY - std::copysign( halfH, offY );
    }
    p.m_lon = nearLon( p.m_lon, 0.0f );
    const float tall = H * 0.5f / scale;
    p.m_lat = 2.0f * tall >= LatTop - LatBottom ? ( LatTop + LatBottom ) * 0.5f
                                                 : clampf( p.m_lat, LatBottom + tall - H * 0.12f / scale, LatTop - tall );   // (the Pole clears the hint bar)

    if ( m.m_back || IsMouseButtonPressed( MOUSE_BUTTON_RIGHT ) )
    {
        m_audio.play( SfxE::SELECT );
        if ( p.m_goalNext )
        {
            p.m_request.m_to = BiomeE::MEADOW;
            p.m_goalNext = false;
        }
        else
            p.m_page = PlannerPageE::HOME;
    }
    else if ( IsKeyPressed( KEY_TAB ) || IsKeyPressed( KEY_L ) || padPressed( GAMEPAD_BUTTON_RIGHT_FACE_UP ) )
    {
        // By country and place, opened at the country under the cursor.
        m_audio.play( SfxE::SELECT );
        p.m_page = PlannerPageE::LIST;
        p.m_country.clear();
        p.m_listIndex = 0;
        const auto countries = listLines( std::string() );
        for ( size_t i = 0; i < countries.size(); ++i )
            if ( countries[i].first == countryOf( p.m_snap ) ) p.m_listIndex = static_cast<int>( i );
        while ( GetCharPressed() > 0 ) {}
    }
    else if ( IsKeyPressed( KEY_X ) || padPressed( GAMEPAD_BUTTON_RIGHT_FACE_LEFT ) )
        plannerSurprise();
    else if ( m.m_accept || IsMouseButtonPressed( MOUSE_BUTTON_LEFT ) )
        plannerChosen( p.m_snap );
}

void Game::drawPlanner()
{
    PlannerScreen &p = m_planner;
    const float    W = static_cast<float>( GetScreenWidth() ), H = static_cast<float>( GetScreenHeight() );
    const float    u = unit();
    ensurePlannerMap();
    DrawRectangle( 0, 0, static_cast<int>( W ), static_cast<int>( H ), Color{ 0, 0, 0, 150 } );
    const bool pad = m_input.m_gamepad;
    switch ( p.m_page )
    {
    case PlannerPageE::HOME:
    {
        const std::vector<std::string> items = plannerHomeItems();
        m_menuIndex = std::clamp( p.m_index, 0, static_cast<int>( items.size() ) - 1 );
        drawMenu( "YOUR OWN JOURNEY", items, {}, H * 0.14f );
        drawText( "PICK A START AND A DESTINATION ANYWHERE IN THE WORLD AND DRIVE THE WAY THERE", W * 0.5f, H - 40.0f * u,
                  13.0f * u, Dim, AlignE::CENTER );
        break;
    }
    case PlannerPageE::MINE:
    {
        std::vector<std::string> names, values;
        for ( const auto &[code, best] : m_records.m_planned )
        {
            RouteRequest r;
            const bool   known = decodeRoute( code, r ) == RouteCodeE::OK;
            names.push_back( known ? std::string( nameOf( r.m_from ) ) + " - " + nameOf( r.m_to ) : code );
            std::string v = known ? StyleNames[static_cast<int>( r.m_style )] : "";
            if ( known && r.m_stages > 0 ) v += format( "  %d PLACES", r.m_stages );
            if ( best > 0.0 ) v += "  " + clockText( static_cast<float>( best ) );
            values.push_back( v );
        }
        names.push_back( "BACK" );
        values.push_back( "" );
        m_menuIndex = p.m_listIndex;
        drawMenu( "MY JOURNEYS", names, values, H * 0.08f );
        if ( m_records.m_planned.empty() )
            drawText( "NO JOURNEY DRIVEN YET", W * 0.5f, H - 60.0f * u, 14.0f * u, Dim, AlignE::CENTER );
        break;
    }
    case PlannerPageE::MAP:
    {
        MapView view{ Rectangle{ 0, 0, W, H }, p.m_lon, p.m_lat, W / 360.0f * p.m_zoom };
        drawLand( p.m_map, view );
        const float dot = clampf( 1.2f + p.m_zoom * 0.12f, 1.4f, 4.0f ) * u;
        for ( BiomeE b : plannablePlaces() )
        {
            GeoPoint g;
            placeLocation( b, g );
            const Vector2 at = view.at( g.m_lon, g.m_lat );
            if ( at.x < -dot || at.x > W + dot || at.y < -dot || at.y > H + dot ) continue;
            DrawRectangleRec( { at.x - dot * 0.5f, at.y - dot * 0.5f, dot, dot },
                              m_records.m_seen.test( static_cast<size_t>( b ) ) ? Accent : Color{ 235, 238, 245, 190 } );
        }
        GeoPoint g;
        if ( p.m_goalNext && placeLocation( p.m_request.m_from, g ) )
        {
            const Vector2 at = view.at( g.m_lon, g.m_lat );
            DrawCircleV( at, 9.0f * u, Ink );
            DrawCircleV( at, 4.0f * u, Color{ 8, 10, 22, 255 } );
        }
        placeLocation( p.m_snap, g );
        const Vector2 at = view.at( g.m_lon, g.m_lat );
        const float   pulse = 0.5f + 0.5f * std::sin( m_time * 5.0f );
        DrawRing( at, ( 9.0f + 3.0f * pulse ) * u, ( 12.0f + 3.0f * pulse ) * u, 0.0f, 360.0f, 32, Accent );
        DrawCircleV( at, 4.0f * u, Accent );
        // What is picked, and what for.
        const float bw = 640.0f * u;
        panel( W * 0.5f - bw * 0.5f, 14.0f * u, bw, 104.0f * u, 215 );
        drawText( p.m_goalNext ? std::string( format( "DESTINATION, FROM %s", lang::text( nameOf( p.m_request.m_from ) ).c_str() ) )
                               : std::string( "PICK THE START" ),
                  W * 0.5f, 26.0f * u, 14.0f * u, Accent, AlignE::CENTER );
        drawFitted( nameOf( p.m_snap ), W * 0.5f, 50.0f * u, 28.0f * u, bw - 40.0f * u, Ink, AlignE::CENTER );
        std::string where = countryOf( p.m_snap );
        if ( p.m_goalNext && p.m_snap != p.m_request.m_from )
            where += format( "   %d KM IN A STRAIGHT LINE",
                             static_cast<int>( placeDistance( p.m_request.m_from, p.m_snap ) ) );
        drawFitted( where, W * 0.5f, 90.0f * u, 14.0f * u, bw - 40.0f * u, Dim, AlignE::CENTER );
        panel( 0.0f, H - 44.0f * u, W, 44.0f * u, 210 );
        drawHint( pad ? "[DPAD] NEXT PLACE   [LT] [RT] ZOOM   [A] CHOOSE   [Y] LISTS   [X] SURPRISE ME   [B] BACK"
                      : "[ARROWS] NEXT PLACE   +/- ZOOM   [ENTER] CHOOSE   [TAB] LISTS   X SURPRISE ME   [ESC] BACK",
                  W * 0.5f, H - 28.0f * u, 13.0f * u, Ink, AlignE::CENTER );
        break;
    }
    case PlannerPageE::LIST:
    {
        const auto               lines = listLines( p.m_country );
        std::vector<std::string> names, values;
        for ( const auto &line : lines )
        {
            names.push_back( line.first );
            values.push_back( "" );
        }
        m_menuIndex = p.m_listIndex;
        const std::string title = p.m_country.empty() ? ( p.m_goalNext ? "DESTINATION: COUNTRY" : "START: COUNTRY" )
                                                      : p.m_country;
        drawMenu( title.c_str(), names, {}, H * 0.05f, 1.0f, 40.0f * u );
        drawHint( pad ? "[LB] [RB] NEXT LETTER" : "TYPE A FIRST LETTER TO JUMP", W * 0.5f, H - 22.0f * u, 13.0f * u, Ink,
                  AlignE::CENTER );
        break;
    }
    case PlannerPageE::ROUTES: drawProposals(); break;
    }
}

void Game::drawProposals()
{
    const PlannerScreen &p = m_planner;
    const float          W = static_cast<float>( GetScreenWidth() ), H = static_cast<float>( GetScreenHeight() );
    const float          u = unit();
    const int            styles = static_cast<int>( PlanStyleE::COUNT ), picked = static_cast<int>( p.m_request.m_style );
    const float          boxH = 236.0f * u, hintH = 34.0f * u, headH = 70.0f * u;
    const float          boxY = H - boxH - hintH;
    std::vector<const RoutePlan *> all;
    for ( const RoutePlan &plan : p.m_plans ) all.push_back( &plan );
    const MapView view = fitView( Rectangle{ 0, headH, W, boxY - headH - 8.0f * u }, all );
    drawLand( p.m_map, view );
    for ( int k = 1; k <= styles; ++k )
    {
        // The one picked last, over the others.
        const int s = ( picked + k ) % styles;
        Color     c = styleColour( s );
        if ( s != picked ) c.a = 130;
        drawWay( view, p.m_plans[static_cast<size_t>( s )].m_places, c, ( s == picked ? 3.4f : 1.8f ) * u );
    }
    panel( 0.0f, 0.0f, W, headH, 225 );
    drawFitted( std::string( nameOf( p.m_request.m_from ) ) + "  -  " + nameOf( p.m_request.m_to ), W * 0.5f, 12.0f * u,
                28.0f * u, W - 60.0f * u, Ink, AlignE::CENTER );
    drawText( p.m_request.m_stages ? format( "LENGTH  < %d STAGES >", p.m_request.m_stages ) : std::string( "LENGTH  < ALL STAGES >" ),
              W * 0.5f, 48.0f * u, 14.0f * u, Accent, AlignE::CENTER );
    const float gap = 10.0f * u, boxW = ( W - gap * 4.0f ) / 3.0f;
    for ( int s = 0; s < styles; ++s )
    {
        const RoutePlan &plan = p.m_plans[static_cast<size_t>( s )];
        const float      x = gap + ( boxW + gap ) * static_cast<float>( s ), mid = x + boxW * 0.5f, room = boxW - 24.0f * u;
        panel( x, boxY, boxW, boxH, 225 );
        if ( s == picked )
            DrawRectangleRoundedLinesEx( Rectangle{ x, boxY, boxW, boxH }, 0.08f, 8, 3.0f * u, styleColour( s ) );
        drawText( StyleNames[s], mid, boxY + 14.0f * u, 22.0f * u, styleColour( s ), AlignE::CENTER );
        drawFitted( format( "%d PLACES  %d KM", static_cast<int>( plan.m_places.size() ), static_cast<int>( plan.m_km ) ), mid,
                    boxY + 46.0f * u, 15.0f * u, room, Ink, AlignE::CENTER );
        drawFitted( format( "%d %s  %d %s", plan.m_countries,
                            lang::text( plan.m_countries == 1 ? "COUNTRY" : "COUNTRIES" ).c_str(), plan.m_seas,
                            lang::text( plan.m_seas == 1 ? "SEA" : "SEAS" ).c_str() ),
                    mid, boxY + 70.0f * u, 14.0f * u, room, Dim, AlignE::CENTER );
        // Three highlights: the most remarkable places between the ends, named in the order they come.
        std::vector<std::pair<float, size_t>> best;
        for ( size_t i = 1; i + 1 < plan.m_places.size(); ++i ) best.emplace_back( -placeRemarkable( plan.m_places[i] ), i );
        std::sort( best.begin(), best.end() );
        best.resize( std::min<size_t>( 3, best.size() ) );
        std::sort( best.begin(), best.end(), []( const auto &a, const auto &b ) { return a.second < b.second; } );
        for ( size_t i = 0; i < best.size(); ++i )
            drawFitted( nameOf( plan.m_places[best[i].second] ), mid, boxY + 102.0f * u + 26.0f * u * static_cast<float>( i ),
                        16.0f * u, room, Ink, AlignE::CENTER );
        RouteRequest r = p.m_request;
        r.m_style = static_cast<PlanStyleE>( s );
        drawText( "CODE", mid, boxY + 188.0f * u, 11.0f * u, Dim, AlignE::CENTER );
        drawFitted( encodeRoute( r ), mid, boxY + 206.0f * u, 17.0f * u, room, s == picked ? Accent : Dim, AlignE::CENTER );
    }
    drawHint( m_input.m_gamepad ? "[DPAD] KIND AND LENGTH   [A] DRIVE   [X] SURPRISE ME   [B] BACK"
                                : "[ARROWS] KIND AND LENGTH   [ENTER] DRIVE   X SURPRISE ME   [ESC] BACK",
              W * 0.5f, H - 24.0f * u, 13.0f * u, Ink, AlignE::CENTER );
}

void Game::startPlanned( const RouteRequest &request, const std::vector<BiomeE> *places )
{
    RoutePlan plan = planRoute( request.m_from, request.m_to, request.m_style, request.m_stages );
    if ( places && places->size() >= 2 ) plan.m_places = *places;   // (a saved journey keeps its own chain)
    const std::vector<BiomeE> stages = planStages( plan );
    if ( stages.size() < 2 ) return;
    closePlannerMap();
    m_rally = -1;
    m_journey = -1;
    TrackSetup s;
    const uint64_t ends = ( static_cast<uint64_t>( placeHash( request.m_from ) ) << 32 ) | placeHash( request.m_to );
    s.m_seed = ( hash64( ends ^ ( static_cast<uint64_t>( request.m_style ) << 8 ) ^ static_cast<uint64_t>( request.m_stages ) ) &
                 0x1FFFFFFFull ) |
               1ull;
    s.m_params.m_biome = SceneryWorld;
    s.m_params.m_chainSeas = true;
    for ( BiomeE b : stages ) s.m_params.m_stages.push_back( static_cast<uint16_t>( b ) );
    for ( BiomeE b : stages )
        s.m_params.m_length += biomeDef( b ).m_underwater || biomeDef( b ).m_crossing != CrossingE::NONE ? SeaStageLength
                                                                                                          : StageLength;
    startTrack( s, ModeE::RALLY );
    m_planner.m_driving = true;
    m_planner.m_driven = request;
    m_planner.m_way = plan;
    m_planner.m_code = encodeRoute( request );
    m_planner.m_passed = 1;
    m_code = "PLAN-" + m_planner.m_code;
    m_ghost.load( configDirectory() + "/ghosts", m_code );
    // Kept among the last journeys, the newest first.
    auto &mine = m_records.m_planned;
    double best = 0.0;
    for ( size_t i = 0; i < mine.size(); ++i )
        if ( mine[i].first == m_planner.m_code )
        {
            best = mine[i].second;
            mine.erase( mine.begin() + static_cast<long>( i ) );
            break;
        }
    mine.insert( mine.begin(), { m_planner.m_code, best } );
    if ( mine.size() > KeptJourneys ) mine.resize( KeptJourneys );
    m_planner.m_best = best;
    saveRecords();
    popup( std::string( nameOf( request.m_from ) ) + " - " + nameOf( request.m_to ),
           std::string( StyleNames[static_cast<int>( request.m_style )] ) +
               format( "  %d PLACES", static_cast<int>( plan.m_places.size() ) ),
           Gold, 1.0f, 3.5f );
}

void Game::plannedStage( int stage )
{
    if ( !m_planner.m_driving || m_demo ) return;
    // How far along the chain: the places among the stages up to here (the seas are no places).
    const Track                 &track = *m_track;
    const std::vector<uint16_t> &chain = track.params().m_stages;
    const std::vector<BiomeE>   &way = m_planner.m_way.m_places;
    int                          passed = 0;
    for ( int i = 0; i <= stage && i < static_cast<int>( chain.size() ); ++i )
        if ( passed < static_cast<int>( way.size() ) && static_cast<BiomeE>( chain[static_cast<size_t>( i )] ) == way[static_cast<size_t>( passed )] )
            ++passed;
    m_planner.m_passed = passed;
    if ( passed < static_cast<int>( way.size() ) )
        popup( format( "NEXT: %s", lang::text( nameOf( way[static_cast<size_t>( passed )] ) ).c_str() ),
               format( "PLACE %d OF %d", passed + 1, static_cast<int>( way.size() ) ), Accent, 0.9f, 3.4f, true );
}

void Game::plannedFinished()
{
    std::error_code ec;
    std::filesystem::remove( journeyPath(), ec );
    m_planner.m_passed = static_cast<int>( m_planner.m_way.m_places.size() );
    for ( auto &[code, best] : m_records.m_planned )
        if ( code == m_planner.m_code )
        {
            if ( best <= 0.0 || m_raceTime < best )
            {
                best = m_raceTime;
                m_newRecord = true;
            }
        }
}

void Game::savePlanned()
{
    // The journey, its own chain (the data may change meanwhile), and where the car stands with its clock.
    std::ofstream out( journeyPath() );
    out << "code=" << m_planner.m_code << "\n";
    out << "places=";
    for ( size_t i = 0; i < m_planner.m_way.m_places.size(); ++i )
        out << ( i ? "," : "" ) << biomeKey( m_planner.m_way.m_places[i] );
    out << "\n";
    out << "s=" << m_car.m_s << "\n";
    out << "score=" << m_score << "\n";
    out << "starts=" << m_startS << "\n";
    out << "racetime=" << m_raceTime << "\n";
    out << "clock=" << m_clockStart << "\n";
    out << "overtakes=" << m_overtakes << "\n";
    out << "nearmisses=" << m_nearMisses << "\n";
    out << "topspeed=" << m_topSpeed << "\n";
    out << "dirt=" << soilText( m_soil ) << "\n";
    out.close();
    saveRecords();
    saveSettings( m_settings );
    startDemo();
    popup( "JOURNEY SAVED", "CONTINUE IT UNDER YOUR OWN JOURNEY", Gold, 0.8f, 3.0f );
}

bool Game::resumePlanned()
{
    std::ifstream in( journeyPath() );
    if ( !in ) return false;
    std::map<std::string, std::string> v;
    std::string                        line;
    while ( std::getline( in, line ) )
    {
        const auto eq = line.find( '=' );
        if ( eq != std::string::npos ) v[line.substr( 0, eq )] = line.substr( eq + 1 );
    }
    in.close();
    RouteRequest request;
    if ( decodeRoute( v["code"], request ) != RouteCodeE::OK )
    {
        popup( "NOT FOUND", "THE SAVED JOURNEY HAS A PLACE THIS GAME DOES NOT KNOW", Red, 0.8f, 3.0f );
        return false;
    }
    std::vector<BiomeE> places;
    std::stringstream   list( v["places"] );
    std::string         key;
    bool                whole = true;
    while ( std::getline( list, key, ',' ) )
    {
        const int id = biomeId( key );
        whole = whole && id >= 0;
        if ( id >= 0 ) places.push_back( static_cast<BiomeE>( id ) );
    }
    if ( !drivingAllowed() ) return false;
    startPlanned( request, whole ? &places : nullptr );
    std::error_code ec;
    std::filesystem::remove( journeyPath(), ec );
    const double at = std::atof( v["s"].c_str() );
    setupTrack( m_setup.m_seed, at, m_setup.m_params );
    beginCountdown();
    m_ghost.load( configDirectory() + "/ghosts", m_code );
    m_ghost.startRecording();
    m_score = std::atof( v["score"].c_str() );
    m_startS = std::atof( v["starts"].c_str() );
    m_raceTime = static_cast<float>( std::atof( v["racetime"].c_str() ) );
    if ( !v["clock"].empty() ) m_clockStart = std::atof( v["clock"].c_str() );
    m_overtakes = std::atoi( v["overtakes"].c_str() );
    m_nearMisses = std::atoi( v["nearmisses"].c_str() );
    m_topSpeed = static_cast<float>( std::atof( v["topspeed"].c_str() ) );
    readSoil( v["dirt"], m_soil );
    plannedStage( m_stage );
    popup( "WELCOME BACK", placeName( m_track->stageBiome( m_stage ) ), Accent, 1.0f, 3.0f );
    return true;
}

void Game::drawPlannedResults()
{
    drawHud();
    const float W = static_cast<float>( GetScreenWidth() ), H = static_cast<float>( GetScreenHeight() );
    const float u = unit();
    DrawRectangle( 0, 0, static_cast<int>( W ), static_cast<int>( H ), Color{ 0, 0, 0, 160 } );
    const RoutePlan &way = m_planner.m_way;
    const float      menuW = 620.0f * u, left = 24.0f * u, width = W - menuW - 72.0f * u;
    panel( left, 16.0f * u, W - 48.0f * u, 92.0f * u, 215 );
    drawFitted( std::string( nameOf( m_planner.m_driven.m_from ) ) + "  -  " + nameOf( m_planner.m_driven.m_to ), W * 0.5f,
                30.0f * u, 30.0f * u, W - 80.0f * u, Gold, AlignE::CENTER );
    drawFitted( format( "TIME %s      %d KM ON THE MAP      %d %s", clockText( m_raceTime ).c_str(),
                        static_cast<int>( way.m_km ), way.m_countries,
                        lang::text( way.m_countries == 1 ? "COUNTRY" : "COUNTRIES" ).c_str() ) +
                    ( m_newRecord ? "      NEW JOURNEY RECORD"
                                  : m_planner.m_best > 0.0 ? "      " + std::string( format( "BEST %s", clockText( static_cast<float>( m_planner.m_best ) ).c_str() ) )
                                                           : std::string() ),
                W * 0.5f, 76.0f * u, 16.0f * u, W - 80.0f * u, Ink, AlignE::CENTER );
    const Rectangle box{ left, 120.0f * u, width, H * 0.46f };
    ensurePlannerMap();
    {
        const MapView view = fitView( box, { &way } );
        drawLand( m_planner.m_map, view );
        drawWay( view, way.m_places, styleColour( static_cast<int>( m_planner.m_driven.m_style ) ), 2.6f * u );
    }
    // The places passed, in columns; what does not fit is counted.
    const float top = box.y + box.height + 14.0f * u, rowH = 22.0f * u;
    const int   cols = 3, rows = std::max( 1, static_cast<int>( ( H - top - 24.0f * u ) / rowH ) );
    const int   n = static_cast<int>( way.m_places.size() ), room = cols * rows;
    const float colW = width / static_cast<float>( cols );
    panel( left, top - 8.0f * u, width, static_cast<float>( std::min( rows, ( n + cols - 1 ) / cols ) ) * rowH + 14.0f * u, 200 );
    for ( int i = 0; i < std::min( n, room ); ++i )
    {
        const int down = std::min( rows, ( n + cols - 1 ) / cols );
        const std::string text = i == room - 1 && n > room ? format( "AND %d MORE", n - room + 1 )
                                                           : std::string( nameOf( way.m_places[static_cast<size_t>( i )] ) );
        drawFitted( text, left + 10.0f * u + colW * static_cast<float>( i / down ), top + rowH * static_cast<float>( i % down ),
                    13.0f * u, colW - 16.0f * u, Ink, AlignE::LEFT );
    }
    drawMenu( "", gameOverItems(), {}, 120.0f * u, 1.0f, 0.0f, true );
}

}   // namespace sunstreak
