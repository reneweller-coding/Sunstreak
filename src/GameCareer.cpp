/**
 * @file GameCareer.cpp
 * @brief The courier career in the game: its screens (beginning, board, workshop, delivery), the drive with its
 *        clock, goods and costs, and the save.
 * @author Rene Weller
 */
#include "Game.h"

#include "Climate.h"
#include "Lang.h"
#include "Passenger.h"
#include "Rng.h"
#include "RoutePlan.h"
#include "UiCommon.h"
#include "VectorFont.h"

#include <algorithm>
#include <cmath>
#include <filesystem>

namespace sunstreak
{

using namespace ui;

namespace
{

constexpr int   CrashRepair = 40;   ///< what a crash costs
constexpr int   KnockRepair = 15;   ///< and a lesser hit
constexpr float TalkGap = 12.0f;    ///< a passenger speaks at most so often (s)

/**
 * @brief Where the career is saved.
 * @return the file
 */
std::string careerPath()
{
    return configDirectory() + "/career.txt";
}

/**
 * @brief Money on the screen.
 * @param[in] credits  how much
 * @return "1250 CR"
 */
std::string cr( int credits )
{
    return format( "%d CR", credits );
}

/**
 * @brief A place as the board writes it.
 * @param[in] key  its ID
 * @return "NAME - COUNTRY"
 */
std::string nameOf( const std::string &key )
{
    const int id = biomeId( key );
    return id < 0 ? std::string() : placeName( static_cast<BiomeE>( id ) );
}

/**
 * @brief A place's name alone.
 * @param[in] place  the place
 * @return it
 */
const char *shortName( BiomeE place )
{
    const char *name = biomeDef( place ).m_name;
    return name ? name : "";
}

/**
 * @brief Who asks, in the language shown. The job keeps it in English (the save does too), so it is worded here: a
 *        special contract's line stands in the table as a whole, a board job's is "ASKED BY name, a calling".
 * @param[in] who  as the job has it
 * @return the line to draw
 */
std::string whoAsks( const std::string &who )
{
    const std::string lead = "ASKED BY ";
    const size_t      comma = who.find( ", " );
    if ( lang::tr( who ) != who || who.rfind( lead, 0 ) != 0 || comma == std::string::npos ) return who;
    // (A name is nobody's to translate; only what they do is.)
    return format( "ASKED BY %s, %s", who.substr( lead.size(), comma - lead.size() ).c_str(),
                   lang::text( who.substr( comma + 2 ) ).c_str() );
}

/**
 * @brief The colour of a condition.
 * @param[in] condition  0..1
 * @return green, gold or red
 */
Color conditionColour( float condition )
{
    return condition > 0.75f ? Green : condition > 0.4f ? Gold : Red;
}

/**
 * @brief A line of text, smaller if it would be wider than its room.
 * @param[in] text   the text
 * @param[in] x,y    where
 * @param[in] size   at most so large
 * @param[in] room   its width
 * @param[in] color  colour
 * @param[in] align  alignment
 */
void fitText( const std::string &text, float x, float y, float size, float room, Color color,
              AlignE align = AlignE::LEFT )
{
    drawText( text, x, y, size * std::min( 1.0f, room / std::max( 1.0f, textWidth( text, size ) ) ), color, align );
}

/**
 * @brief The highlight behind a chosen row.
 * @param[in] x,y,w,h  where
 * @param[in] time     for its pulse
 */
void chosen( float x, float y, float w, float h, float time )
{
    const float pulse = 0.6f + 0.4f * std::sin( time * 6.0f );
    DrawRectangleRounded( Rectangle{ x, y, w, h }, 0.2f, 6,
                          Color{ 255, 150, 40, static_cast<unsigned char>( 50 + 40 * pulse ) } );
}

}   // namespace

void Game::openCareer()
{
    if ( !m_cp.m_loaded )
    {
        m_cp.m_loaded = true;
        m_cp.m_c.load( careerPath() );
    }
    m_state = StateE::CAREER;
    m_menuIndex = 0;
    careerRefresh();
}

void Game::careerRefresh()
{
    const Career &c = m_cp.m_c;
    m_cp.m_board.clear();
    m_cp.m_hasSpecial = false;
    if ( !c.m_active || c.m_driving ) return;
    m_cp.m_board = careerBoard( c );
    m_cp.m_hasSpecial = careerSpecial( c, m_cp.m_special );
}

void Game::careerSave() const
{
    if ( !m_cp.m_noSave ) m_cp.m_c.save( careerPath() );
}

std::vector<int> Game::careerRows() const
{
    std::vector<int> rows;
    if ( m_cp.m_c.m_driving )
        rows = { static_cast<int>( CareerRowE::CONTINUE ), static_cast<int>( CareerRowE::ABANDON ) };
    else
    {
        for ( int i = 0; i < static_cast<int>( m_cp.m_board.size() ); ++i ) rows.push_back( i );
        if ( m_cp.m_hasSpecial ) rows.push_back( static_cast<int>( CareerRowE::SPECIAL ) );
    }
    for ( CareerRowE r : { CareerRowE::WORKSHOP, CareerRowE::ANEW, CareerRowE::BACK } )
        rows.push_back( static_cast<int>( r ) );
    return rows;
}

void Game::careerBegin()
{
    Career c;
    c.m_active = true;
    c.m_seed = randomSeed();
    const auto &homes = careerHomes();
    if ( m_cp.m_home < static_cast<int>( homes.size() ) )
        c.m_at = homes[static_cast<size_t>( m_cp.m_home )];
    else
    {
        const auto &all = plannablePlaces();
        BiomeE      b = all[static_cast<size_t>( hash64( c.m_seed ) % all.size() )];
        c.m_at = biomeKey( b );
    }
    c.m_vehicle = m_cp.m_startBike ? CareerBike : CareerCar;
    c.m_owned = 1u << c.m_vehicle;
    m_cp.m_c = c;
    careerSave();
    careerRefresh();
    m_menuIndex = 0;
}

void Game::careerVehicle( int vehicle )
{
    if ( !m_cp.m_bound && vehicle < 0 ) return;
    m_cp.m_bound = vehicle >= 0;
    m_carIndex = vehicle >= 0 ? vehicle : std::clamp( m_settings.m_car, 0, DriveCount - 1 );
    m_models.buildLivery( Livery{ m_carIndex, m_paintIndex, m_settings.m_rims, m_settings.m_decal,
                                  m_settings.m_decalColor, wornPatch() } );
}

void Game::careerDrive()
{
    Career     &c = m_cp.m_c;
    TrackSetup  s;
    uint64_t    seed = c.m_seed ^ static_cast<uint64_t>( c.m_day ) * 131ull;
    for ( const std::string &key : c.m_job.m_path )
    {
        const int id = std::max( 0, biomeId( key ) );
        s.m_params.m_stages.push_back( static_cast<uint16_t>( id ) );
        seed = hash64( seed + static_cast<uint64_t>( id ) );
    }
    s.m_seed = ( seed & 0x1FFFFFFFull ) | 1ull;
    s.m_params.m_biome = SceneryWorld;
    m_cp.m_length = careerLength( c.m_job );
    m_cp.m_time = careerTime( c.m_job, c.m_vehicle );
    s.m_params.m_length = m_cp.m_length;
    m_cp.m_crashed = false;
    m_cp.m_talkIn = 8.0f;
    m_rally = -1;
    m_journey = -1;
    careerVehicle( c.m_vehicle );
    if ( c.m_s <= 0.0 )
        startTrack( s, ModeE::CAREER );
    else
    {
        m_demo = false;
        m_mode = ModeE::CAREER;
        m_setup = s;
        setupTrack( s.m_seed, c.m_s, s.m_params );
        beginCountdown();
    }
    m_code = "CAREER";
    m_ghost.load( configDirectory() + "/ghosts", m_code );   // (none is ever saved for a job)
    m_raceTime = c.m_elapsed;
    popup( c.m_job.m_goods, format( "FOR %s", lang::text( nameOf( c.m_job.m_path.back() ) ).c_str() ), Gold, 1.0f, 3.5f );
}

void Game::careerStep( float h )
{
    Career &c = m_cp.m_c;
    // The vehicle as the workshop made it, on what is under it now.
    const bool    snow = m_lastEnv.m_snow > 0.3f;
    const GroundE ground = m_car.m_unpaved ? GroundE::LOOSE
                           : snow          ? GroundE::SNOW
                           : ( m_lastEnv.m_rain > 0.2f || m_car.m_weatherGrip < 0.93f ) ? GroundE::WET
                                                                                        : GroundE::DRY;
    m_car.m_spec = careerSpec( c, c.m_job.m_kind == GoodsKindE::HEAVY, ground );
    if ( m_state != StateE::RACE || m_finishedTrack ) return;
    const int   susp = c.level( CareerPartE::SUSPENSION );
    const auto  harm = [&]( float blow ) { c.m_condition = std::max( 0.0f, c.m_condition - careerDamage( c.m_job.m_kind, blow, susp ) ); };
    if ( c.m_job.m_kind == GoodsKindE::COLD )
    {
        // Spoils: about a tenth on a mild day in the time given, faster in the heat.
        const BiomeE        here = m_track->stageBiome( m_track->stageAt( m_car.m_s ) );
        const PlaceClimate *climate = placeClimate( here );
        const float         date = m_world.m_seasons.phaseAt( m_car.m_s ) >= 0.0f ? m_world.m_seasons.dateAt( m_car.m_s ) : 0.3f;
        const float         t = climate ? climateTemperature( *climate, date ) : 15.0f;
        harm( h * 0.15f / std::max( 60.0f, m_cp.m_time ) * clampf( 0.4f + ( t - 5.0f ) / 20.0f, 0.3f, 2.2f ) );
    }
    if ( m_car.m_eventFall ) return;
    // A passenger minds what a parcel does not: squealing tyres, the verge.
    if ( c.m_job.m_kind == GoodsKindE::PASSENGER )
    {
        m_cp.m_talkIn -= h;
        const bool rough = m_car.m_slip > 0.7f || m_car.m_offroad > 0.5f;
        if ( rough ) harm( h * 0.04f );
        if ( m_cp.m_talkIn <= 0.0f )
        {
            const char *said = rough                                   ? "GENTLY, NO HURRY."
                               : m_car.m_speed > 0.8f * m_car.m_spec.m_topSpeed ? "MY, THIS IS LIVELY!"
                               : c.m_condition > 0.9f                  ? "YOU DRIVE BEAUTIFULLY."
                                                                       : "A LITTLE SMOOTHER, PLEASE.";
            popup( said, "", Pink, 0.6f, 2.4f, true );
            m_cp.m_talkIn = rough ? TalkGap : 4.0f * TalkGap;
        }
    }
}

void Game::careerEvents()
{
    Career    &c = m_cp.m_c;
    const int  susp = c.level( CareerPartE::SUSPENSION );
    const auto harm = [&]( float blow ) { c.m_condition = std::max( 0.0f, c.m_condition - careerDamage( c.m_job.m_kind, blow, susp ) ); };
    if ( m_demo || m_state != StateE::RACE || m_finishedTrack ) return;
    const bool crashed = m_car.m_crashTimer > 0.0f || m_crash > 0.3f;
    if ( crashed && !m_cp.m_crashed )
    {
        harm( 0.18f );
        c.m_repairs += CrashRepair;
        popup( "REPAIRS", "-" + cr( CrashRepair ), Red, 0.6f, 1.8f, true );
    }
    else if ( !crashed && m_ev.m_hit > 0.2f )
    {
        harm( 0.1f * m_ev.m_hit );
        if ( m_ev.m_hit > 0.45f ) c.m_repairs += KnockRepair;
    }
    m_cp.m_crashed = crashed;
    if ( m_landed && m_landImpact > 3.5f ) harm( 0.012f * ( m_landImpact - 2.0f ) );
    if ( m_bumpEvent == 2 ) harm( 0.05f );
}

void Game::careerArrive()
{
    popup( "DELIVERED", nameOf( m_cp.m_c.m_job.m_path.back() ), Gold, 1.4f, 3.5f );
}

void Game::careerDeliver()
{
    Career &c = m_cp.m_c;
    m_cp.m_done = c.m_job;
    m_cp.m_doneElapsed = m_raceTime;
    m_cp.m_doneCondition = c.m_condition;
    m_cp.m_result = careerSettle( c, c.m_job, m_raceTime, c.m_condition, c.m_repairs );
    careerSave();
    m_records.m_careerJobs = std::max( m_records.m_careerJobs, c.m_jobs );
    m_records.m_careerRank = std::max( m_records.m_careerRank, careerRank( c.m_reputation ) );
    int specials = 0;
    for ( int i = 0; i < CareerSpecials; ++i ) specials += ( c.m_specials >> i ) & 1u;
    m_records.m_careerSpecials = std::max( m_records.m_careerSpecials, specials );
    saveRecords();
    checkAchievements();
    m_state = StateE::DELIVERY;
    m_stateTime = 0.0f;
    m_menuIndex = 0;
    m_audio.playOnBeat( SfxE::VICTORY );
}

void Game::careerSaveRun()
{
    Career &c = m_cp.m_c;
    c.m_s = m_car.m_s;
    c.m_elapsed = m_raceTime;
    careerSave();
    saveRecords();
    startDemo();
    popup( "JOB SAVED", "CAREER TO GO ON", Gold, 0.8f, 3.0f );
}

void Game::careerAbandon()
{
    Career &c = m_cp.m_c;
    c.m_driving = false;
    ++c.m_day;
    careerSave();
    startDemo();
    openCareer();
}

void Game::careerMenus( const MenuInput &m )
{
    Career    &c = m_cp.m_c;
    const int  change = ( m.m_right ? 1 : 0 ) - ( m.m_left ? 1 : 0 );
    const auto move = [&]( int count )
    {
        if ( m.m_up ) m_menuIndex = ( m_menuIndex + count - 1 ) % count;
        if ( m.m_down ) m_menuIndex = ( m_menuIndex + 1 ) % count;
        if ( m.m_up || m.m_down ) m_audio.play( SfxE::TICK );
        m_menuIndex = std::clamp( m_menuIndex, 0, count - 1 );
    };
    const auto title = [&]()
    {
        m_state = StateE::TITLE;
        m_menuIndex = static_cast<int>( TitleE::CAREER );
    };
    const auto shortMoney = [&]()
    {
        popup( "NOT ENOUGH MONEY", "A FEW MORE JOBS FIRST", Red, 0.8f, 2.0f );
        m_audio.play( SfxE::WARNING );
    };

    if ( m_state == StateE::DELIVERY )
    {
        if ( m.m_accept && m_stateTime > 1.0f )
        {
            m_audio.play( SfxE::SELECT );
            startDemo();
            openCareer();
        }
        return;
    }
    if ( m_state == StateE::WORKSHOP )
    {
        constexpr int parts = static_cast<int>( CareerPartE::COUNT );
        move( parts + 3 );
        if ( change != 0 && m_menuIndex == parts )
            m_cp.m_shopTyre = ( m_cp.m_shopTyre + change + static_cast<int>( TyreE::COUNT ) ) % static_cast<int>( TyreE::COUNT );
        if ( change != 0 && m_menuIndex == parts + 1 )
            m_cp.m_shopVehicle = ( m_cp.m_shopVehicle + change + DriveCount ) % DriveCount;
        if ( change != 0 ) m_audio.play( SfxE::TICK );
        if ( m.m_back || ( m.m_accept && m_menuIndex == parts + 2 ) )
        {
            m_audio.play( SfxE::SELECT );
            openCareer();
            return;
        }
        if ( !m.m_accept ) return;
        bool done = false;
        if ( m_menuIndex < parts )
        {
            if ( c.level( static_cast<CareerPartE>( m_menuIndex ) ) >= MaxPartLevel ) return;
            done = careerBuyPart( c, static_cast<CareerPartE>( m_menuIndex ) );
        }
        else if ( m_menuIndex == parts )
            done = careerTakeTyre( c, static_cast<TyreE>( m_cp.m_shopTyre ) );
        else
            done = careerTakeVehicle( c, m_cp.m_shopVehicle );
        if ( !done )
            shortMoney();
        else
        {
            m_audio.play( SfxE::SELECT );
            careerSave();
        }
        return;
    }
    if ( !c.m_active )
    {
        const int homes = static_cast<int>( careerHomes().size() ) + 1;
        move( 4 );
        if ( change != 0 && m_menuIndex == 0 ) m_cp.m_home = ( m_cp.m_home + change + homes ) % homes;
        if ( change != 0 && m_menuIndex == 1 ) m_cp.m_startBike = !m_cp.m_startBike;
        if ( change != 0 ) m_audio.play( SfxE::TICK );
        if ( m.m_back || ( m.m_accept && m_menuIndex == 3 ) )
            title();
        else if ( m.m_accept && m_menuIndex == 2 )
        {
            m_audio.play( SfxE::SELECT );
            careerBegin();
        }
        return;
    }
    const std::vector<int> rows = careerRows();
    move( static_cast<int>( rows.size() ) );
    if ( m.m_back ) title();
    if ( m.m_back || !m.m_accept ) return;
    m_audio.play( SfxE::SELECT );
    const int  row = rows[static_cast<size_t>( m_menuIndex )];
    const auto take = [&]( const CareerJob &job )
    {
        if ( job.m_kind == GoodsKindE::HEAVY && carSpec( c.m_vehicle ).m_bike )
        {
            popup( "NEEDS A CAR", "TOO HEAVY FOR A MOTORCYCLE", Red, 0.8f, 2.4f );
            m_audio.play( SfxE::WARNING );
            return;
        }
        c.m_job = job;
        c.m_driving = true;
        c.m_s = 0.0;
        c.m_elapsed = 0.0f;
        c.m_condition = 1.0f;
        c.m_repairs = 0;
        careerSave();
        careerDrive();
    };
    if ( row < CareerOffers )
        take( m_cp.m_board[static_cast<size_t>( row )] );
    else
        switch ( static_cast<CareerRowE>( row ) )
        {
        case CareerRowE::CONTINUE: careerDrive(); break;
        case CareerRowE::ABANDON: careerAbandon(); break;
        case CareerRowE::SPECIAL: take( m_cp.m_special ); break;
        case CareerRowE::WORKSHOP:
            m_state = StateE::WORKSHOP;
            m_menuIndex = 0;
            m_cp.m_shopTyre = c.m_tyre;
            m_cp.m_shopVehicle = c.m_vehicle;
            break;
        case CareerRowE::ANEW:
            if ( m_time < m_cp.m_armedUntil )
            {
                c = Career{};
                m_cp.m_armedUntil = 0.0f;
                m_menuIndex = 0;
            }
            else
                m_cp.m_armedUntil = m_time + 4.0f;
            break;
        case CareerRowE::BACK: title(); break;
        }
}

void Game::drawCareer()
{
    const float   W = static_cast<float>( GetScreenWidth() ), H = static_cast<float>( GetScreenHeight() ), u = unit();
    const Career &c = m_cp.m_c;
    DrawRectangle( 0, 0, static_cast<int>( W ), static_cast<int>( H ), Color{ 0, 0, 0, 120 } );
    if ( !c.m_active )
    {
        const auto &homes = careerHomes();
        const std::string home = m_cp.m_home < static_cast<int>( homes.size() )
                                     ? std::string( shortName( static_cast<BiomeE>( std::max( 0, biomeId( homes[static_cast<size_t>( m_cp.m_home )] ) ) ) ) )
                                     : std::string( "SURPRISE ME" );
        drawMenu( "THE COURIER", { "HOME", "VEHICLE", "BEGIN", "BACK" },
                  { home, carSpec( m_cp.m_startBike ? CareerBike : CareerCar ).m_name, "", "" }, H * 0.3f );
        panel( W * 0.5f - 360.0f * u, H * 0.3f - 108.0f * u, 720.0f * u, 92.0f * u );
        drawText( "EARN YOUR LIVING ON THE ROAD", W * 0.5f, H * 0.3f - 94.0f * u, 20.0f * u, Accent, AlignE::CENTER );
        fitText( "CARRY WHAT EACH REGION SENDS, FROM PLACE TO PLACE ROUND THE WORLD.", W * 0.5f, H * 0.3f - 62.0f * u,
                 12.0f * u, 690.0f * u, Ink, AlignE::CENTER );
        fitText( "SPEND THE PAY IN THE WORKSHOPS. NOTHING HERE TOUCHES THE OTHER MODES.", W * 0.5f, H * 0.3f - 42.0f * u,
                 12.0f * u, 690.0f * u, Dim, AlignE::CENTER );
        return;
    }
    const float left = W * 0.5f - 550.0f * u, listW = 640.0f * u, sideX = left + listW + 16.0f * u,
                sideW = 444.0f * u;
    const int   rank = careerRank( c.m_reputation );
    panel( left, 20.0f * u, 1100.0f * u, 78.0f * u );
    fitText( format( "AT %s", lang::text( nameOf( c.m_at ) ).c_str() ), left + 20.0f * u, 34.0f * u, 24.0f * u, 640.0f * u, Accent );
    drawText( format( "DAY %d     %d %s     %s", c.m_day, c.m_jobs,
                      lang::text( c.m_jobs == 1 ? "DELIVERY" : "DELIVERIES" ).c_str(), carSpec( c.m_vehicle ).m_name ),
              left + 20.0f * u, 72.0f * u, 12.0f * u, Dim );
    drawText( cr( c.m_money ), left + 1080.0f * u, 32.0f * u, 28.0f * u, Gold, AlignE::RIGHT );
    drawText( careerRankName( rank ), left + 1080.0f * u, 68.0f * u, 13.0f * u, Ink, AlignE::RIGHT );
    if ( rank + 1 < CareerRanks )
    {
        const float have = static_cast<float>( c.m_reputation - careerRankAt( rank ) ) /
                           static_cast<float>( careerRankAt( rank + 1 ) - careerRankAt( rank ) );
        const float bw = 200.0f * u, bx = left + 1080.0f * u - bw;
        DrawRectangle( static_cast<int>( bx ), static_cast<int>( 87.0f * u ), static_cast<int>( bw ), static_cast<int>( 4.0f * u ),
                       Color{ 255, 255, 255, 40 } );
        DrawRectangle( static_cast<int>( bx ), static_cast<int>( 87.0f * u ),
                       static_cast<int>( bw * clampf( have, 0.0f, 1.0f ) ), static_cast<int>( 4.0f * u ), Cyan );
    }

    const std::vector<int> rows = careerRows();
    const int              pick = std::clamp( m_menuIndex, 0, static_cast<int>( rows.size() ) - 1 );
    const CareerJob       *shown = nullptr;
    float                  y = 112.0f * u;
    const auto             jobOf = [&]( int row ) -> const CareerJob *
    {
        if ( row == static_cast<int>( CareerRowE::SPECIAL ) ) return &m_cp.m_special;
        if ( row == static_cast<int>( CareerRowE::CONTINUE ) ) return &c.m_job;
        return row < CareerOffers ? &m_cp.m_board[static_cast<size_t>( row )] : nullptr;
    };
    float listH = 16.0f * u;
    for ( int row : rows ) listH += ( jobOf( row ) ? 58.0f : 34.0f ) * u;
    panel( left, y, listW, listH );
    y += 8.0f * u;
    for ( size_t i = 0; i < rows.size(); ++i )
    {
        const bool       sel = static_cast<int>( i ) == pick;
        const CareerJob *job = jobOf( rows[i] );
        const float      h = ( job ? 58.0f : 34.0f ) * u;
        if ( sel ) chosen( left + 8.0f * u, y + 2.0f * u, listW - 16.0f * u, h - 4.0f * u, m_time );
        if ( sel && job ) shown = job;
        if ( job )
        {
            const bool  special = job->m_special >= 0;
            const bool  heavy = job->m_kind == GoodsKindE::HEAVY && carSpec( c.m_vehicle ).m_bike;
            const bool  going = rows[i] == static_cast<int>( CareerRowE::CONTINUE );
            const Color name = heavy ? Dim : special ? Gold : Ink;
            const std::string goods = lang::text( job->m_goods );
            fitText( going     ? format( "GO ON: %s", goods.c_str() )
                     : special ? format( "SPECIAL: %s", goods.c_str() )
                               : goods,
                     left + 24.0f * u, y + 10.0f * u,
                     17.0f * u, 470.0f * u, name );
            drawText( cr( job->m_pay ), left + listW - 24.0f * u, y + 10.0f * u, 17.0f * u, heavy ? Dim : Gold,
                      AlignE::RIGHT );
            const std::string facts = format( "%d %s   %d KM   %s", job->legs(), lang::text( job->legs() == 1 ? "STAGE" : "STAGES" ).c_str(),
                                              static_cast<int>( std::lround( careerKm( *job ) ) ),
                                              lang::text( goodsKindName( job->m_kind ) ).c_str() );
            const BiomeE end = job->destination();
            fitText( format( "TO %s, %s", lang::text( shortName( end ) ).c_str(), lang::text( biomeDef( end ).m_country ).c_str() ),
                     left + 24.0f * u,
                     y + 37.0f * u, 11.0f * u, listW - 68.0f * u - textWidth( facts, 11.0f * u ), sel ? Ink : Dim );
            drawText( facts, left + listW - 24.0f * u, y + 37.0f * u, 11.0f * u, sel ? Accent : Dim, AlignE::RIGHT );
        }
        else
        {
            const CareerRowE r = static_cast<CareerRowE>( rows[i] );
            const char      *label = r == CareerRowE::WORKSHOP  ? "WORKSHOP"
                                     : r == CareerRowE::ABANDON ? "GIVE UP THE JOB"
                                     : r == CareerRowE::BACK    ? "BACK"
                                     : m_time < m_cp.m_armedUntil ? "PRESS AGAIN: FORGET THIS CAREER"
                                                                  : "START A NEW CAREER";
            drawText( label, left + listW * 0.5f, y + 9.0f * u, 15.0f * u, sel ? Ink : Dim, AlignE::CENTER );
        }
        y += h;
    }
    if ( shown )
    {
        const bool                     special = shown->m_special >= 0;
        const std::vector<std::string> story = special ? careerStory( shown->m_special ) : std::vector<std::string>{ shown->m_line };
        const float                    x = sideX + 18.0f * u, room = sideW - 36.0f * u;
        float                          ty = 126.0f * u;
        panel( sideX, 112.0f * u, sideW, ( 262.0f + 20.0f * static_cast<float>( story.size() ) ) * u );
        fitText( shown->m_goods, x, ty, 19.0f * u, room, special ? Gold : Accent );
        ty += 34.0f * u;
        for ( const std::string &line : story )
        {
            fitText( line, x, ty, 11.0f * u, room, Ink );
            ty += 20.0f * u;
        }
        fitText( whoAsks( shown->m_who ), x, ty + 4.0f * u, 10.0f * u, room, Dim );
        ty += 34.0f * u;
        fitText( goodsKindName( shown->m_kind ), x, ty, 15.0f * u, room, Cyan );
        fitText( goodsKindRule( shown->m_kind ), x, ty + 24.0f * u, 11.0f * u, room, Ink );
        ty += 56.0f * u;
        const int time = static_cast<int>( careerTime( *shown, c.m_vehicle ) );
        drawText( format( "TIME  %d:%02d", time / 60, time % 60 ), x, ty, 14.0f * u, Ink );
        drawText( careerTyreName( static_cast<TyreE>( c.m_tyre ) ), x + room, ty + 2.0f * u, 11.0f * u, Dim, AlignE::RIGHT );
        ty += 30.0f * u;
        fitText( "BY WAY OF", x, ty, 10.0f * u, room, Dim );
        std::string way;
        for ( size_t i = 1; i + 1 < shown->m_path.size(); ++i )
        {
            const int id = std::max( 0, biomeId( shown->m_path[i] ) );
            way += ( way.empty() ? "" : ", " ) + lang::text( shortName( static_cast<BiomeE>( id ) ) );
        }
        fitText( way.empty() ? std::string( "THE ROAD NEXT DOOR" ) : way, x, ty + 18.0f * u, 11.0f * u, room, Ink );
    }
    drawHint( m_input.m_gamepad ? "[A] TAKE     [B] TITLE     [DPAD] CHOOSE" : "[ENTER] TAKE     [ESC] TITLE     [ARROWS] CHOOSE",
              W * 0.5f, H - 28.0f * u, 13.0f * u, Color{ 220, 224, 235, 200 }, AlignE::CENTER );
}

void Game::drawWorkshop()
{
    const float   W = static_cast<float>( GetScreenWidth() ), H = static_cast<float>( GetScreenHeight() ), u = unit();
    const Career &c = m_cp.m_c;
    const BiomeE  here = static_cast<BiomeE>( std::max( 0, biomeId( c.m_at ) ) );
    constexpr int parts = static_cast<int>( CareerPartE::COUNT );
    DrawRectangle( 0, 0, static_cast<int>( W ), static_cast<int>( H ), Color{ 0, 0, 0, 120 } );
    const float left = W * 0.5f - 550.0f * u, listW = 640.0f * u, sideX = left + listW + 16.0f * u,
                sideW = 444.0f * u;
    panel( left, 20.0f * u, 1100.0f * u, 78.0f * u );
    fitText( format( "WORKSHOP IN %s", lang::text( shortName( here ) ).c_str() ), left + 20.0f * u, 34.0f * u, 24.0f * u, 700.0f * u, Accent );
    drawText( "PARTS AND VEHICLES FOR THE CAREER ONLY", left + 20.0f * u, 72.0f * u, 12.0f * u, Dim );
    drawText( cr( c.m_money ), left + 1080.0f * u, 40.0f * u, 28.0f * u, Gold, AlignE::RIGHT );

    // The rows: what there is, how good it is and what the next step costs.
    panel( left, 112.0f * u, listW, ( 16.0f + 64.0f * ( parts + 2 ) + 40.0f ) * u );
    float y = 120.0f * u;
    for ( int i = 0; i < parts + 3; ++i )
    {
        const bool  sel = i == m_menuIndex;
        const float h = ( i < parts + 2 ? 64.0f : 40.0f ) * u;
        if ( sel ) chosen( left + 8.0f * u, y + 2.0f * u, listW - 16.0f * u, h - 4.0f * u, m_time );
        const float x = left + 24.0f * u, right = left + listW - 24.0f * u;
        std::string name, state, price;
        if ( i < parts )
        {
            const CareerPartE part = static_cast<CareerPartE>( i );
            const int         level = c.level( part );
            name = careerPartName( part );
            static const char *does[] = { "STOPS HARDER", "PULLS HARDER, A LITTLE FASTER", "THE GOODS SUFFER LESS", "BOOST LASTS LONGER" };
            state = does[i];
            price = level >= MaxPartLevel ? std::string( "BEST THERE IS" )
                                          : cr( careerPrice( here, careerPartList( part, level + 1 ) ) );
            for ( int k = 0; k < MaxPartLevel; ++k )
                DrawRectangle( static_cast<int>( left + 300.0f * u + 34.0f * u * static_cast<float>( k ) ),
                               static_cast<int>( y + 14.0f * u ), static_cast<int>( 28.0f * u ), static_cast<int>( 12.0f * u ),
                               k < level ? Cyan : Color{ 255, 255, 255, 40 } );
        }
        else if ( i == parts )
        {
            const TyreE t = static_cast<TyreE>( m_cp.m_shopTyre );
            static const char *does[] = { "AS EVER", "BETTER IN THE WET", "BETTER ON SNOW", "BETTER ON GRAVEL AND SAND" };
            name = "< " + lang::text( careerTyreName( t ) ) + " >";
            state = does[m_cp.m_shopTyre];
            price = m_cp.m_shopTyre == c.m_tyre                 ? std::string( "FITTED" )
                    : ( c.m_tyres & ( 1u << m_cp.m_shopTyre ) ) ? std::string( "FIT" )
                                                                : cr( careerPrice( here, careerTyreList( t ) ) );
        }
        else if ( i == parts + 1 )
        {
            const int v = m_cp.m_shopVehicle;
            name = "< " + lang::text( carSpec( v ).m_name ) + " >";
            state = format( "%s, %s", lang::text( carSpec( v ).m_bike ? "MOTORCYCLE" : "CAR" ).c_str(),
                            lang::text( carSpec( v ).m_engine ).c_str() );
            price = v == c.m_vehicle              ? std::string( "YOURS NOW" )
                    : ( c.m_owned & ( 1u << v ) ) ? std::string( "TAKE IT" )
                                                  : cr( careerPrice( here, careerVehicleList( v ) ) );
        }
        if ( i == parts + 2 )
            drawText( "BACK", left + listW * 0.5f, y + 12.0f * u, 16.0f * u, sel ? Ink : Dim, AlignE::CENTER );
        else
        {
            drawText( name, x, y + 12.0f * u, 17.0f * u, sel ? Ink : Dim );
            fitText( state, x, y + 40.0f * u, 10.0f * u, 400.0f * u, Dim );
            drawText( price, right, y + 14.0f * u, 16.0f * u, sel ? Gold : Dim, AlignE::RIGHT );
        }
        y += h;
    }

    // What the row chosen would change, as bars: now, and in gold what comes on top (red: what goes).
    Career then = c;
    then.m_money = 1 << 30;
    if ( m_menuIndex < parts )
        careerBuyPart( then, static_cast<CareerPartE>( m_menuIndex ) );
    else if ( m_menuIndex == parts )
        careerTakeTyre( then, static_cast<TyreE>( m_cp.m_shopTyre ) );
    else if ( m_menuIndex == parts + 1 )
        careerTakeVehicle( then, m_cp.m_shopVehicle );
    const auto bars = []( const Career &k )
    {
        const CarSpec s = careerSpec( k, false, GroundE::DRY );
        const TyreE   t = static_cast<TyreE>( k.m_tyre );
        const float   grip = carSpec( k.m_vehicle ).m_grip;
        return std::array<float, 8>{ s.m_topSpeed / 110.0f,
                                     s.m_accel / 1.75f,
                                     s.m_brake / 1.45f,
                                     s.m_tank / 1.9f,
                                     0.4f + 0.2f * static_cast<float>( k.level( CareerPartE::SUSPENSION ) ),
                                     grip * careerTyreGrip( t, GroundE::WET ) / 1.45f,
                                     grip * careerTyreGrip( t, GroundE::SNOW ) / 1.45f,
                                     s.m_dirt * careerTyreGrip( t, GroundE::LOOSE ) / 1.65f };
    };
    static const char *labels[] = { "TOP SPEED", "ACCELERATION", "BRAKING", "BOOST", "CARE FOR GOODS", "GRIP IN THE WET",
                                    "GRIP ON SNOW", "GRIP ON GRAVEL" };
    const auto now = bars( c ), next = bars( then );
    panel( sideX, 112.0f * u, sideW, 420.0f * u );
    drawText( "NOW, AND WITH THE CHOICE", sideX + 18.0f * u, 126.0f * u, 13.0f * u, Accent );
    for ( size_t i = 0; i < now.size(); ++i )
    {
        const float by = ( 160.0f + 45.0f * static_cast<float>( i ) ) * u, bx = sideX + 18.0f * u, bw = sideW - 36.0f * u;
        const float a = clampf( now[i], 0.0f, 1.0f ), b = clampf( next[i], 0.0f, 1.0f );
        drawText( labels[i], bx, by, 11.0f * u, Ink );
        const auto bar = [&]( float from, float to, Color col )
        {
            DrawRectangle( static_cast<int>( bx + bw * from ), static_cast<int>( by + 17.0f * u ),
                           static_cast<int>( bw * ( to - from ) ), static_cast<int>( 10.0f * u ), col );
        };
        bar( 0.0f, 1.0f, Color{ 255, 255, 255, 30 } );
        bar( 0.0f, std::min( a, b ), Cyan );
        if ( b > a + 0.001f ) bar( a, b, Gold );
        if ( a > b + 0.001f ) bar( b, a, Red );
    }
    drawHint( m_input.m_gamepad ? "[A] BUY OR TAKE     [B] BOARD     [DPAD] CHOOSE" : "[ENTER] BUY OR TAKE     [ESC] BOARD     [ARROWS] CHOOSE",
              W * 0.5f, H - 28.0f * u, 13.0f * u, Color{ 220, 224, 235, 200 }, AlignE::CENTER );
}

void Game::drawDelivery()
{
    const float         W = static_cast<float>( GetScreenWidth() ), H = static_cast<float>( GetScreenHeight() ), u = unit();
    const CareerResult &r = m_cp.m_result;
    const CareerJob    &job = m_cp.m_done;
    const BiomeE        to = job.destination();
    DrawRectangle( 0, 0, static_cast<int>( W ), static_cast<int>( H ), Color{ 0, 0, 0, 100 } );
    const float w = 640.0f * u, x = W * 0.5f - w * 0.5f, mid = W * 0.5f;
    float       y = 40.0f * u;
    panel( x, y, w, 570.0f * u );
    drawTextFx( "DELIVERED", mid, y + 20.0f * u, 36.0f * u, Gold, AlignE::CENTER, 0.8f );
    fitText( job.m_goods, mid, y + 72.0f * u, 17.0f * u, w - 40.0f * u, Ink, AlignE::CENTER );
    fitText( format( "TO %s", lang::text( placeName( to ) ).c_str() ), mid, y + 98.0f * u, 12.0f * u, w - 40.0f * u, Accent, AlignE::CENTER );
    static const char *thanks[] = { "THANK YOU, WE HAVE BEEN WAITING FOR THIS.", "NOT A SCRATCH. COME AGAIN!",
                                    "YOU ARE A FRIEND OF THE HOUSE NOW.", "JUST IN TIME FOR SUPPER. SIT DOWN!" };
    const char *said = m_cp.m_doneCondition < 0.5f ? "WELL, MOST OF IT ARRIVED. THANK YOU."
                       : thanks[( job.m_path.size() + static_cast<size_t>( r.m_total ) ) % 4];
    const char *native = thanksIn( biomeDef( to ).m_country );
    fitText( std::string( native ) + "!  " + lang::text( said ), mid, y + 126.0f * u, 12.0f * u, w - 40.0f * u, Pink, AlignE::CENTER );
    float      ly = y + 164.0f * u;
    const auto line = [&]( const std::string &label, const std::string &value, Color col )
    {
        drawText( label, x + 60.0f * u, ly, 15.0f * u, Dim );
        drawText( value, x + w - 60.0f * u, ly, 15.0f * u, col, AlignE::RIGHT );
        ly += 28.0f * u;
    };
    const int took = static_cast<int>( m_cp.m_doneElapsed ), had = static_cast<int>( careerTime( job, m_cp.m_c.m_vehicle ) );
    line( "CONDITION", format( "%d %%", static_cast<int>( std::lround( m_cp.m_doneCondition * 100.0f ) ) ),
          conditionColour( m_cp.m_doneCondition ) );
    line( "TIME", format( "%d:%02d  OF  %d:%02d", took / 60, took % 60, had / 60, had % 60 ), r.m_onTime ? Green : Red );
    line( "PAY AS AGREED", cr( r.m_base ), Ink );
    if ( r.m_bonus ) line( job.m_kind == GoodsKindE::EXPRESS ? "ON TIME" : "A TIP", "+" + cr( r.m_bonus ), Green );
    if ( r.m_damage ) line( "DAMAGE", cr( r.m_damage ), Red );
    if ( r.m_late ) line( "LATE", cr( r.m_late ), Red );
    if ( r.m_repairs ) line( "REPAIRS AND FINES", cr( r.m_repairs ), Red );
    line( "PAID", cr( r.m_total ), Gold );
    line( "REPUTATION", format( "+%d", r.m_reputation ), Cyan );
    if ( r.m_rankUp >= 0 )
        drawTextFx( format( "NOW: %s", lang::text( careerRankName( r.m_rankUp ) ).c_str() ), mid, y + 466.0f * u, 18.0f * u, Gold, AlignE::CENTER, 0.6f );
    chosen( x + 120.0f * u, y + 510.0f * u, w - 240.0f * u, 40.0f * u, m_time );
    drawText( "TO THE BOARD", mid, y + 520.0f * u, 20.0f * u, Ink, AlignE::CENTER );
    drawHint( m_input.m_gamepad ? "[A] CONTINUE" : "[ENTER] CONTINUE", mid, y + 590.0f * u, 13.0f * u, Color{ 220, 224, 235, 200 },
              AlignE::CENTER );
}

void Game::drawCareerHud()
{
    const float   W = static_cast<float>( GetScreenWidth() ), u = unit();
    const Career &c = m_cp.m_c;
    const float   left = m_cp.m_time - m_raceTime;
    const int     t = static_cast<int>( std::fabs( left ) );
    drawText( left >= 0.0f ? "TIME LEFT" : "LATE", W * 0.5f, 12.0f * u, 13.0f * u, left >= 0.0f ? Dim : Red, AlignE::CENTER );
    drawTextFx( format( "%d:%02d", t / 60, t % 60 ), W * 0.5f, 32.0f * u, 42.0f * u,
                left < 0.0f ? Red : left < 30.0f ? Gold : Ink, AlignE::CENTER, 0.6f );
    const float ts = textScale(), x = 28.0f * u;
    const auto  row = [&]( float y ) { return ( 14.0f + ( y - 14.0f ) * ts ) * u; };
    fitText( c.m_job.m_goods, x, row( 14.0f ), 17.0f * u * ts, 390.0f * u, Gold );
    fitText( format( "TO %s", lang::text( nameOf( c.m_job.m_path.back() ) ).c_str() ), x, row( 40.0f ), 12.0f * u * ts, 390.0f * u, Accent );
    const float bw = 220.0f * u;
    DrawRectangle( static_cast<int>( x ), static_cast<int>( row( 62.0f ) ), static_cast<int>( bw ), static_cast<int>( 9.0f * u ),
                   Color{ 0, 0, 0, 110 } );
    DrawRectangle( static_cast<int>( x ), static_cast<int>( row( 62.0f ) ), static_cast<int>( bw * c.m_condition ),
                   static_cast<int>( 9.0f * u ), conditionColour( c.m_condition ) );
    drawText( format( "%d %%", static_cast<int>( std::lround( c.m_condition * 100.0f ) ) ), x + bw + 10.0f * u,
              row( 60.0f ), 13.0f * u * ts, conditionColour( c.m_condition ) );
    drawText( format( "%.1f KM LEFT   %s", std::max( 0.0, m_cp.m_length - m_car.m_s ) / 1000.0,
                      lang::text( goodsKindName( c.m_job.m_kind ) ).c_str() ),
              x, row( 80.0f ), 14.0f * u * ts, Ink );
    const BiomeE place = m_track->stageBiome( m_track->stageAt( m_car.m_s ) );
    drawText( placeName( place ), x, row( 104.0f ), 11.0f * u * ts, Dim );
    m_tickerTop = std::max( m_tickerTop, row( 104.0f ) + 24.0f * ts * u );
    drawText( cr( c.m_money ), W - 28.0f * u, 14.0f * u, 16.0f * u, Gold, AlignE::RIGHT );
    if ( c.m_repairs > 0 )
        drawText( format( "COSTS %s", cr( c.m_repairs ).c_str() ), W - 28.0f * u, 40.0f * u, 12.0f * u, Red, AlignE::RIGHT );
}

void Game::careerHook()
{
    // Testing (--career begin|board|workshop|delivery|drive|special): a career of its own, never saved.
    const std::string &what = m_options.m_career;
    m_cp.m_loaded = true;
    m_cp.m_noSave = true;
    Career &c = m_cp.m_c;
    c = Career{};
    if ( what != "begin" )
    {
        c.m_active = true;
        c.m_seed = m_options.m_seed ? m_options.m_seed : 7;
        c.m_at = m_options.m_startBiome >= 0 ? biomeKey( static_cast<BiomeE>( m_options.m_startBiome ) ) : "LISBON";
        c.m_money = 2600;
        c.m_reputation = 140;
        c.m_jobs = 6;
        c.m_day = 8;
        c.m_parts = { 1, 1, 0, 0 };
        if ( m_options.m_car >= 0 ) c.m_vehicle = m_options.m_car, c.m_owned |= 1u << m_options.m_car;
    }
    openCareer();
    if ( what == "workshop" )
    {
        m_state = StateE::WORKSHOP;
        m_cp.m_shopVehicle = c.m_vehicle;
        m_cp.m_shopTyre = c.m_tyre;
        m_menuIndex = 1;
    }
    else if ( what == "special" && m_cp.m_hasSpecial )
        m_menuIndex = static_cast<int>( m_cp.m_board.size() );
    else if ( ( what == "drive" || what == "delivery" ) && m_cp.m_board.size() > 2 )
    {
        c.m_job = m_cp.m_board[2];
        c.m_driving = true;
        if ( what == "drive" )
        {
            c.m_condition = 0.86f;
            careerDrive();
        }
        else
        {
            const float time = careerTime( c.m_job, c.m_vehicle );
            m_raceTime = time * 1.08f;
            c.m_condition = 0.82f;
            c.m_repairs = 40;
            careerDeliver();
        }
    }
}

}   // namespace sunstreak
