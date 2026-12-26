/**
 * @file CareerTests.cpp
 * @brief The courier career: goods for every place, boards that stay, factors that are exactly one without parts, the
 *        special contracts, the save, and sixty jobs of an average driver.
 * @author Rene Weller
 */
#include "CareerTests.h"

#include "Career.h"
#include "RoutePlan.h"

#include <cstdio>
#include <filesystem>

using namespace sunstreak;

namespace
{

/**
 * @brief What an average driver buys: the cheapest part that still has a level, then a better vehicle.
 * @param[in,out] c  the career
 * @return true if something was bought
 */
bool shop( Career &c )
{
    int cheapest = -1;
    for ( int p = 0; p < static_cast<int>( CareerPartE::COUNT ); ++p )
        if ( c.m_parts[static_cast<size_t>( p )] < MaxPartLevel &&
             ( cheapest < 0 || c.m_parts[static_cast<size_t>( p )] < c.m_parts[static_cast<size_t>( cheapest )] ) )
            cheapest = p;
    if ( cheapest >= 0 ) return careerBuyPart( c, static_cast<CareerPartE>( cheapest ) );
    if ( c.m_owned == ( 1u << CareerCar ) ) return careerTakeVehicle( c, 3 );
    return false;
}

}   // namespace

void careerTests( void ( *check )( bool, const char * ) )
{
    check( careerGoodsErrors() == 0 && careerGoods().size() >= 240, "data/goods.txt reads, about 250 lines" );
    {
        size_t least = 1000;
        bool   plain = true;
        for ( BiomeE b : plannablePlaces() )
        {
            const auto at = goodsAt( b );
            least = std::min( least, at.size() );
            bool some = false;
            for ( size_t i : at ) some = some || careerGoods()[i].m_kind == GoodsKindE::PLAIN;
            plain = plain && some;
        }
        check( least >= 3 && plain, "every place has three goods or more, one of them plain" );
    }
    {
        bool there = careerHomes().size() == 12;
        for ( const std::string &h : careerHomes() ) there = there && biomeId( h ) >= 0;
        for ( int i = 0; i < CareerSpecials; ++i )
        {
            std::string from, to;
            careerSpecialPlaces( i, from, to );
            there = there && biomeId( from ) >= 0 && biomeId( to ) >= 0 && careerStory( i ).size() >= 3 &&
                    careerStory( i ).size() <= 5;
        }
        check( there, "the homes and the special contracts' places are in the game" );
    }
    {
        Career c;
        c.m_vehicle = CareerCar;
        const CarSpec s = careerSpec( c, false, GroundE::WET ), &base = carSpec( CareerCar );
        check( s.m_accel == base.m_accel && s.m_topSpeed == base.m_topSpeed && s.m_grip == base.m_grip &&
                   s.m_dirt == base.m_dirt && s.m_brake == 1.0f && s.m_tank == 1.0f && base.m_brake == 1.0f &&
                   base.m_tank == 1.0f,
               "without parts the career's vehicle is exactly the game's" );
    }
    {
        bool good = true, specials = true, arrives = true;
        for ( const std::string &home : careerHomes() )
        {
            for ( int reputation : { 0, 300, 1000 } )
            {
                Career c;
                c.m_active = true;
                c.m_at = home;
                c.m_reputation = reputation;
                c.m_seed = 99;
                const auto a = careerBoard( c ), b = careerBoard( c );
                good = good && a.size() >= 5 && a.size() == b.size() && a[0].m_kind == GoodsKindE::PLAIN &&
                       a[0].legs() <= 2;
                for ( size_t i = 0; i < a.size() && good; ++i )
                    good = a[i].m_path == b[i].m_path && a[i].m_goods == b[i].m_goods && a[i].m_pay > 0 &&
                           a[i].m_path.front() == home && a[i].legs() >= 1 &&
                           a[i].legs() <= std::max( 2, careerMaxLegs( careerRank( reputation ) ) ) &&
                           careerKm( a[i] ) > 1.0;
                for ( size_t i = 0; i < a.size(); ++i )
                {   // The board's length is the road's, whatever the seed of the drive.
                    const Track road( 4711 + i, careerRoad( a[i] ) );
                    arrives = arrives && road.stageAt( careerLength( a[i] ) ) == a[i].legs() &&
                              road.stageAt( careerLength( a[i] ) - 700.0 ) == a[i].legs() - 1;
                }
                CareerJob special;
                specials = specials && careerSpecial( c, special ) == ( reputation > 0 );
            }
        }
        check( good, "a board is the same twice, begins with a short plain job and keeps to the rank" );
        check( arrives, "a job ends a little into its destination, whatever the drive's seed" );
        check( specials, "special contracts wait for the second rank" );
        Career c;
        c.m_reputation = 2000;
        bool all = true;
        for ( int i = 0; i < CareerSpecials; ++i )
        {
            c.m_at = "LISBON";
            CareerJob job;
            all = all && careerSpecial( c, job ) && job.m_special == i && job.legs() <= 6;
            c.m_specials |= 1u << i;
        }
        CareerJob none;
        check( all && !careerSpecial( c, none ), "all twelve special contracts can be driven, one after another" );
    }
    {
        Career c;
        c.m_active = true;
        c.m_at = "VIENNA";
        c.m_money = 1234;
        c.m_day = 7;
        c.m_parts = { 1, 2, 3, 0 };
        c.m_driving = true;
        c.m_job = careerBoard( c ).front();
        c.m_s = 5432.0;
        c.m_condition = 0.5f;
        const std::string file = ( std::filesystem::temp_directory_path() / "sunstreak_career_test.txt" ).string();
        c.save( file );
        Career d;
        const bool read = d.load( file );
        std::filesystem::remove( file );
        check( read && d.m_at == c.m_at && d.m_money == 1234 && d.m_day == 7 && d.m_parts == c.m_parts && d.m_driving &&
                   d.m_job.m_path == c.m_job.m_path && d.m_job.m_pay == c.m_job.m_pay && d.m_s == c.m_s &&
                   d.m_condition == c.m_condition,
               "a career is saved and read back, the job under way with it" );
    }
    {
        // Sixty jobs of an average driver: one in five late, goods at 85 %, now and then a repair.
        Career c;
        c.m_active = true;
        c.m_at = "LISBON";
        c.m_seed = 4711;
        int  first = 0, everything = 0, rankTop = 0;
        bool never = true;
        for ( int n = 1; n <= 60; ++n )
        {
            const auto board = careerBoard( c );
            if ( board.empty() || board[0].m_kind != GoodsKindE::PLAIN )
            {
                never = false;
                break;
            }
            CareerJob job = board[static_cast<size_t>( n * 7 % static_cast<int>( board.size() ) )];
            if ( CareerJob special; n % 6 == 0 && careerSpecial( c, special ) ) job = special;
            const float time = careerTime( job, c.m_vehicle );
            careerSettle( c, job, time * ( n % 5 == 0 ? 1.15f : 0.95f ), 0.85f, n % 4 == 0 ? 80 : 0 );
            never = never && c.m_money >= 0;
            while ( shop( c ) )
                if ( first == 0 ) first = n;
            bool full = c.m_owned != ( 1u << CareerCar );
            for ( int level : c.m_parts ) full = full && level == MaxPartLevel;
            if ( full && everything == 0 ) everything = n;
            if ( careerRank( c.m_reputation ) == CareerRanks - 1 && rankTop == 0 ) rankTop = n;
        }
        std::printf( "career: first part after %d jobs, everything after %d, top rank after %d, %d CR left\n", first,
                     everything, rankTop, c.m_money );
        check( never, "the career is never without a way out" );
        check( first >= 1 && first <= 3, "the first part is affordable after two or three jobs" );
        check( everything >= 30 && everything <= 52, "all levels and a better vehicle after about forty jobs" );
        check( rankTop >= 20 && rankTop <= 55, "the top rank is a long aim" );
    }
}
