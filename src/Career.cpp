/**
 * @file Career.cpp
 * @brief The courier career's rules, economy and save.
 * @author Rene Weller
 */
#include "Career.h"

#include "Data.h"
#include "Rng.h"
#include "RoutePlan.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>

namespace sunstreak
{

namespace
{

constexpr const char *KindNames[] = { "PLAIN", "FRAGILE", "EXPRESS", "COLD", "HEAVY", "PASSENGER" };   ///< as the data writes them
constexpr double ArriveInto = 600.0;   ///< metres into the destination's stage the delivery is made

/** @brief The goods and what was wrong in their file. */
struct GoodsData
{
    std::vector<Goods> m_goods;        ///< the lines
    int                m_errors = 0;   ///< wrong ones
};

/** @return data/goods.txt, read once */
const GoodsData &goodsData()
{
    static DataCache<GoodsData> cache;
    whereReady();
    return cache.get(
        []
        {
            GoodsData         out;
            const std::string text = dataText( "goods.txt" );
            for ( std::string line : splitLine( text, '\n' ) )
            {
                line = line.substr( 0, line.find( '#' ) );
                if ( line.find_first_not_of( " \t\r" ) == std::string::npos ) continue;
                const std::vector<std::string> f = splitLine( line, '|' );
                auto                           trim = []( const std::string &s )
                {
                    const size_t a = s.find_first_not_of( " \t\r" ), b = s.find_last_not_of( " \t\r" );
                    return a == std::string::npos ? std::string() : s.substr( a, b - a + 1 );
                };
                Goods goods;
                int   kind = -1;
                if ( f.size() == 4 && trim( f[0] ).rfind( "goods ", 0 ) == 0 )
                    for ( int k = 0; k < static_cast<int>( GoodsKindE::COUNT ); ++k )
                        if ( trim( f[2] ) == KindNames[k] ) kind = k;
                if ( kind < 0 || !parseWhere( trim( f[0] ).substr( 6 ), goods.m_where, "goods.txt", line ) )
                {
                    ++out.m_errors;
                    continue;
                }
                goods.m_name = trim( f[1] );
                goods.m_kind = static_cast<GoodsKindE>( kind );
                goods.m_line = trim( f[3] );
                out.m_goods.push_back( std::move( goods ) );
            }
            return out;
        } );
}

/**
 * @brief A number from a text that does not change between builds.
 * @param[in] text  the text
 * @return the hash
 */
uint64_t textHash( const std::string &text )
{
    uint64_t h = 1469598103934665603ull;
    for ( char c : text ) h = ( h ^ static_cast<unsigned char>( c ) ) * 1099511628211ull;
    return hash64( h );
}

/**
 * @brief A name of somebody of a part of the world, invented.
 * @param[in] place  where they live
 * @param[in] r      chooses
 * @return "ASKED BY ..."
 */
std::string asker( BiomeE place, uint64_t r )
{
    // Twelve given names and twelve callings; the fleets in FleetE's order.
    static const char *names[static_cast<int>( FleetE::COUNT )][8] = {
        { "ANNA", "LUCA", "MARTA", "JONAS", "ELISE", "MATTEO", "INGRID", "PABLO" },
        { "RUTH", "MARCUS", "DARLENE", "WYATT", "JUNE", "THEO", "MARISOL", "HANK" },
        { "PHILIPPA", "ALFIE", "MORAG", "RHYS", "SIOBHAN", "GEORGE", "NIAMH", "IDRIS" },
        { "LUCIA", "MATEO", "ROSA", "THIAGO", "XIMENA", "DIEGO", "YOLANDA", "JOAQUIN" },
        { "PRIYA", "ARJUN", "FARIDA", "BIKASH", "MEERA", "IMRAN", "SUNITA", "DAWA" },
        { "LINH", "ARIF", "MALEE", "BAYU", "SOPHEA", "JOSEFA", "THIDA", "RAMON" },
        { "HARUKA", "MIN JUN", "LI NA", "KENJI", "SEO YEON", "WEI", "YUKO", "BATBAYAR" },
        { "KIRRA", "LACHLAN", "AROHA", "BRUCE", "TAHLIA", "WIREMU", "SHARON", "NGAIRE" },
        { "AMARA", "KOFI", "ZODWA", "BARAKA", "FATOU", "TENDAI", "ADA", "SEKOU" },
        { "LAYLA", "OMAR", "HANA", "YOUSEF", "SALMA", "KARIM", "NOOR", "TARIQ" },
        { "OKSANA", "BORIS", "NINO", "RUSLAN", "DARIA", "ARMEN", "GULNARA", "MILOS" },
        { "LEILANI", "KEONE", "MARIE", "SIONE", "JOSIANE", "TAVITA", "NALANI", "DEVON" } };
    static const char *callings[] = { "A BAKER", "A TEACHER", "A SHOPKEEPER", "A NURSE",   "A FARMER",  "A CURATOR",
                                      "A COOK",  "A CARPENTER", "A POSTMASTER", "A GARDENER", "A LUTHIER", "A MIDWIFE" };
    const BiomeDef &d = biomeDef( place );
    const int       fleet = d.m_country ? static_cast<int>( countryInfo( d.m_country ).m_fleet ) : 0;
    return std::string( "ASKED BY " ) + names[std::clamp( fleet, 0, static_cast<int>( FleetE::COUNT ) - 1 )][r % 8] +
           ", " + callings[( r >> 8 ) % 12];
}

/**
 * @brief Which continent a place is on, roughly.
 * @param[in] place  the place
 * @return 0 Europe, 1 the Americas, 2 Africa, 3 Asia, 4 Oceania, 5 Antarctica
 */
int continentOf( BiomeE place )
{
    GeoPoint g;
    if ( !placeLocation( place, g ) ) return 0;
    if ( g.m_lat < -60.0f ) return 5;   // Antarctica
    if ( g.m_lon < -25.0f ) return 1;
    if ( g.m_lon > 110.0f && g.m_lat < -8.0f ) return 4;
    if ( g.m_lon > 60.0f ) return 3;
    if ( g.m_lat >= 36.0f && !( g.m_lat < 42.0f && g.m_lon > 28.0f ) ) return 0;
    if ( g.m_lon > 34.0f && g.m_lat > 12.0f ) return 3;
    return 2;
}

/**
 * @brief The stages of a journey of so many legs at most.
 * @param[in] from   the start
 * @param[in] to     the destination
 * @param[in] style  what kind of way
 * @param[in] legs   at most so many
 * @return the stages' IDs (empty: there is no way that short)
 */
std::vector<std::string> pathOf( BiomeE from, BiomeE to, PlanStyleE style, int legs )
{
    for ( int k = legs + 1; k >= 2; --k )
    {
        const RoutePlan plan = planRoute( from, to, style, k );
        if ( plan.m_places.size() < 2 ) break;
        const std::vector<BiomeE> stages = planStages( plan );
        if ( static_cast<int>( stages.size() ) - 1 > legs ) continue;
        std::vector<std::string> out;
        for ( BiomeE b : stages ) out.push_back( biomeKey( b ) );
        return out;
    }
    return {};
}

/**
 * @brief A plannable place about so far away.
 * @param[in]     from   from here
 * @param[in]     lo     at least (km)
 * @param[in]     hi     at most (km)
 * @param[in,out] rng    chooses
 * @return the place, or from if there is none
 */
BiomeE placeAway( BiomeE from, double lo, double hi, Rng &rng )
{
    std::vector<BiomeE> in;
    BiomeE              nearest = from;
    double              least = 1e18;
    for ( BiomeE b : plannablePlaces() )
    {
        if ( b == from || biomeDef( b ).m_underwater || biomeDef( b ).m_piste ) continue;
        const double km = placeDistance( from, b );
        if ( km < 30.0 ) continue;
        if ( km >= lo && km <= hi ) in.push_back( b );
        if ( km < least ) least = km, nearest = b;
    }
    if ( in.empty() ) return nearest;
    return in[static_cast<size_t>( rng.rangeInt( 0, static_cast<int>( in.size() ) - 1 ) )];
}

/**
 * @brief The pay of a job.
 * @param[in] job     with path and kind
 * @param[in] rank    the rank
 * @param[in] scenic  a sightseer's way
 * @return credits
 */
int payOf( const CareerJob &job, int rank, bool scenic )
{
    static const float kinds[] = { 1.0f, 1.2f, 1.0f, 1.25f, 1.4f, 1.2f };
    double             km = 0.0;
    for ( size_t i = 1; i < job.m_path.size(); ++i )
        km += placeDistance( static_cast<BiomeE>( biomeId( job.m_path[i - 1] ) ),
                             static_cast<BiomeE>( biomeId( job.m_path[i] ) ) );
    double pay = 70.0 + 180.0 * job.legs() + std::min( km, 9000.0 ) * 0.03;
    pay *= kinds[static_cast<int>( job.m_kind )] * ( 1.0 + 0.09 * rank ) * ( scenic ? 1.1 : 1.0 );
    return static_cast<int>( std::lround( pay / 10.0 ) ) * 10;
}

/** @brief A special contract as written. */
struct Special
{
    const char *m_from;      ///< where it begins
    const char *m_to;        ///< where it ends
    GoodsKindE  m_kind;      ///< how it travels
    const char *m_goods;     ///< what
    const char *m_who;       ///< who asks
    const char *m_story[4];  ///< three or four short lines (nullptr ends)
};

/** @brief The twelve special contracts, in the order in which they are offered. */
constexpr Special Specials[CareerSpecials] = {
    { "MILAN", "VIENNA", GoodsKindE::FRAGILE, "A VIOLIN FROM CREMONA", "ASKED BY GIULIA, A LUTHIER",
      { "THE LUTHIER FINISHED IT LAST NIGHT.", "A YOUNG SOLOIST PLAYS IT FOR THE FIRST TIME",
        "AT A CONCERT IN VIENNA. NOT A SCRATCH.", nullptr } },
    { "LISBON", "TOKYO", GoodsKindE::PLAIN, "A LOST TEDDY BEAR", "ASKED BY THE HOTEL PORTER",
      { "A LITTLE GUEST LEFT IT UNDER THE BED.", "HE IS HOME IN TOKYO NOW AND CANNOT SLEEP.",
        "THE PORTER HAS PUT A RIBBON ON IT.", nullptr } },
    { "CUSCO", "SVALBARD_ARCTIC", GoodsKindE::COLD, "SEEDS FOR THE VAULT", "ASKED BY THE POTATO GROWERS",
      { "A HUNDRED VARIETIES FROM HIGH FIELDS.", "IN THE ARCTIC ROCK THEY WILL STAY FROZEN",
        "FOR WHOEVER NEEDS THEM SOME DAY.", nullptr } },
    { "THURINGIAN_FOREST", "ATACAMA", GoodsKindE::FRAGILE, "A LENS FOR A TELESCOPE", "ASKED BY THE OPTICIANS",
      { "TWO YEARS OF GRINDING AND POLISHING.", "THE ASTRONOMERS IN THE DRIEST DESERT",
        "HAVE BOOKED THEIR FIRST NIGHT.", nullptr } },
    { "EDINBURGH", "QUEBEC_CITY", GoodsKindE::PASSENGER, "A PIPER GOING TO A REUNION", "ASKED BY THE PIPER THEMSELF",
      { "FIFTY YEARS SINCE THE BAND PLAYED TOGETHER.", "THE OTHERS ARE ALREADY IN QUEBEC.",
        "THE PIPES RIDE ON THE BACK SEAT.", nullptr } },
    { "KYOTO", "NEW_ORLEANS", GoodsKindE::FRAGILE, "A PAINTED FOLDING SCREEN", "ASKED BY A MUSEUM",
      { "SIX PANELS OF CRANES AND PINES.", "IT CROSSES THE WORLD FOR ONE SUMMER.",
        "PAPER AND GOLD DO NOT LIKE BUMPS.", nullptr } },
    { "ZANZIBAR", "ISTANBUL", GoodsKindE::EXPRESS, "SPICES FOR A ROYAL KITCHEN", "ASKED BY A CHEF",
      { "THE OLD PALACE KITCHEN COOKS ONCE MORE.", "A RECIPE OF THREE HUNDRED YEARS",
        "WANTS CLOVES FROM THE ISLAND. TODAY.", nullptr } },
    { "HAVANA", "BUENOS_AIRES", GoodsKindE::PASSENGER, "AN OLD BANDLEADER", "ASKED BY THEIR GRANDDAUGHTER",
      { "ONE LAST TOUR, THE OLD ONE SAYS, AGAIN.", "THERE IS A DANCE HALL IN BUENOS AIRES",
        "THAT STILL HAS THE POSTER UP.", nullptr } },
    { "REYKJAVIK", "NAIROBI", GoodsKindE::HEAVY, "A SCHOOL TELESCOPE AND BOOKS", "ASKED BY TWO SCHOOLS",
      { "THE CHILDREN HAVE WRITTEN FOR A YEAR.", "NOW THE NORTHERN SCHOOL SENDS A PRESENT",
        "FOR THE NIGHT SKY OVER THE OTHER.", nullptr } },
    { "KATHMANDU_VALLEY", "SYDNEY", GoodsKindE::FRAGILE, "A SINGING BOWL FOR A WEDDING", "ASKED BY THE BRIDE'S AUNT",
      { "IT RANG AT EVERY WEDDING OF THE FAMILY.", "THE BRIDE LIVES BY THE HARBOUR NOW.",
        "WITHOUT IT THE DAY WILL NOT BEGIN.", nullptr } },
    { "SAMARKAND", "CAPE_TOWN", GoodsKindE::HEAVY, "A CARPET FOR A PEACE HALL", "ASKED BY THE WEAVERS",
      { "TWELVE WEAVERS, TWO WINTERS.", "EVERY COUNTRY ON THE WAY HAS ITS OWN KNOT.",
        "THE HALL OPENS WHEN IT ARRIVES.", nullptr } },
    { "OAXACA", "LONDON", GoodsKindE::EXPRESS, "THE LAST PAGE OF A STORY", "ASKED BY AN ILLUSTRATOR",
      { "THE BOOK IS AT THE PRINTERS.", "ONE DRAWING IS STILL ON THE ARTIST'S DESK.",
        "A WHOLE EDITION WAITS FOR IT.", nullptr } },
};

}   // namespace

const std::vector<Goods> &careerGoods()
{
    return goodsData().m_goods;
}

int careerGoodsErrors()
{
    return goodsData().m_errors;
}

std::vector<size_t> goodsAt( BiomeE place )
{
    std::vector<size_t> out;
    const PlaceIs       is = placeIs( place );
    for ( size_t i = 0; i < careerGoods().size(); ++i )
        if ( whereFits( careerGoods()[i].m_where, is ) ) out.push_back( i );
    return out;
}

const std::vector<std::string> &careerHomes()
{
    static const std::vector<std::string> homes = { "LISBON",      "VIENNA",    "ISTANBUL",  "MARRAKECH",
                                                    "NAIROBI",     "CAPE_TOWN", "JAIPUR",    "BANGKOK",
                                                    "KYOTO",       "SYDNEY",    "CUSCO",     "NEW_ORLEANS" };
    return homes;
}

BiomeE CareerJob::destination() const
{
    const int id = m_path.empty() ? -1 : biomeId( m_path.back() );
    return id < 0 ? BiomeE::MEADOW : static_cast<BiomeE>( id );
}

const char *goodsKindName( GoodsKindE kind )
{
    return KindNames[std::clamp( static_cast<int>( kind ), 0, static_cast<int>( GoodsKindE::COUNT ) - 1 )];
}

const char *goodsKindRule( GoodsKindE kind )
{
    static const char *rules[] = { "NOTHING SPECIAL ABOUT IT", "CRASHES, LANDINGS AND BUMPS DO IT HARM",
                                   "ON TIME IT PAYS DOUBLE", "IT SPOILS WITH TIME, FASTER IN THE HEAT",
                                   "SLOW TO PULL AWAY AND TO STOP, NEEDS A CAR", "A SMOOTH DRIVE, PLEASE" };
    return rules[std::clamp( static_cast<int>( kind ), 0, static_cast<int>( GoodsKindE::COUNT ) - 1 )];
}

int careerRankAt( int rank )
{
    static const int at[CareerRanks] = { 0, 40, 120, 250, 430, 660, 940 };
    return at[std::clamp( rank, 0, CareerRanks - 1 )];
}

int careerRank( int reputation )
{
    int rank = 0;
    while ( rank + 1 < CareerRanks && reputation >= careerRankAt( rank + 1 ) ) ++rank;
    return rank;
}

const char *careerRankName( int rank )
{
    static const char *names[CareerRanks] = { "ERRAND RUNNER", "PARCEL CARRIER", "ROAD COURIER",  "TRUSTED COURIER",
                                              "LONG HAULER",   "GLOBE TROTTER",  "WORLD COURIER" };
    return names[std::clamp( rank, 0, CareerRanks - 1 )];
}

int careerMaxLegs( int rank )
{
    return std::clamp( 2 + rank, 2, 6 );
}

std::vector<CareerJob> careerBoard( const Career &career )
{
    std::vector<CareerJob> board;
    const int              here = biomeId( career.m_at );
    if ( here < 0 ) return board;
    const BiomeE from = static_cast<BiomeE>( here );
    const int    rank = careerRank( career.m_reputation ), most = careerMaxLegs( rank );
    Rng          rng( career.m_seed ^ textHash( career.m_at ) ^ hash64( static_cast<uint64_t>( career.m_day ) * 977 ) );
    const std::vector<size_t> goods = goodsAt( from );
    if ( goods.empty() ) return board;

    // Goods of the kind asked for (any with -1), the more particular lines more often, none twice on a board.
    auto pick = [&]( int kind ) -> const Goods *
    {
        std::vector<std::pair<int, size_t>> fit;
        int                                 sum = 0;
        const PlaceIs                       is = placeIs( from );
        for ( size_t i : goods )
        {
            const Goods &g = careerGoods()[i];
            if ( kind >= 0 && static_cast<int>( g.m_kind ) != kind ) continue;
            if ( std::any_of( board.begin(), board.end(), [&]( const CareerJob &j ) { return j.m_goods == g.m_name; } ) )
                continue;
            const int rank_ = whereRank( g.m_where, is );
            sum += rank_ * rank_;
            fit.emplace_back( sum, i );
        }
        if ( fit.empty() ) return nullptr;
        const int at = rng.rangeInt( 0, sum - 1 );
        for ( const auto &[upTo, i] : fit )
            if ( at < upTo ) return &careerGoods()[i];
        return &careerGoods()[fit.back().second];
    };

    for ( int slot = 0; slot < CareerOffers; ++slot )
    {
        const bool far = slot == CareerOffers - 1 && rank >= 1;       // to another continent
        const bool scenic = slot == CareerOffers - 2;                 // a sightseer
        const Goods *g = pick( slot == 0 ? static_cast<int>( GoodsKindE::PLAIN )
                                         : scenic ? static_cast<int>( GoodsKindE::PASSENGER ) : -1 );
        if ( !g ) g = pick( -1 );
        if ( !g ) continue;
        CareerJob job;
        job.m_goods = g->m_name;
        job.m_kind = g->m_kind;
        job.m_line = g->m_line;
        const PlanStyleE style = scenic ? PlanStyleE::SCENIC : PlanStyleE::DIRECT;
        // The first is a short one; the others reach up to what the rank allows.
        for ( int go = 0; go < 24 && job.m_path.empty(); ++go )
        {
            const int legs = slot == 0 ? 1 : go > 12 ? 2 : rng.rangeInt( 1, most );
            BiomeE    to = from;
            if ( far )
            {
                std::vector<BiomeE> abroad;
                for ( BiomeE b : plannablePlaces() )
                    if ( continentOf( b ) != continentOf( from ) && !biomeDef( b ).m_underwater && !biomeDef( b ).m_piste )
                        abroad.push_back( b );
                if ( abroad.empty() ) break;
                to = abroad[static_cast<size_t>( rng.rangeInt( 0, static_cast<int>( abroad.size() ) - 1 ) )];
                job.m_path = pathOf( from, to, style, most );
            }
            else
            {
                to = slot == 0 ? placeAway( from, 30.0, 400.0 + 150.0 * go, rng )
                               : placeAway( from, 100.0 * legs, 450.0 * legs, rng );
                if ( to == from ) continue;
                // (An island's nearest neighbour is a sea crossing away: two legs.)
                job.m_path = pathOf( from, to, style, slot == 0 ? ( go > 8 ? 2 : 1 ) : legs );
            }
        }
        if ( job.m_path.size() < 2 ) continue;
        job.m_pay = payOf( job, rank, scenic );
        job.m_who = asker( from, rng.rangeInt( 0, 1 << 20 ) );
        board.push_back( std::move( job ) );
    }
    return board;
}

bool careerSpecial( const Career &career, CareerJob &job )
{
    const int rank = careerRank( career.m_reputation );
    // Two more with each rank from the second on.
    for ( int i = 0; i < std::min( CareerSpecials, 2 * rank ); ++i )
    {
        if ( career.m_specials & ( 1u << i ) ) continue;
        const Special &s = Specials[i];
        const int      from = biomeId( s.m_from ), to = biomeId( s.m_to );
        if ( from < 0 || to < 0 ) continue;
        job = CareerJob{};
        job.m_path = pathOf( static_cast<BiomeE>( from ), static_cast<BiomeE>( to ), PlanStyleE::DIRECT, careerMaxLegs( rank ) );
        if ( job.m_path.size() < 2 ) continue;
        job.m_goods = s.m_goods;
        job.m_kind = s.m_kind;
        job.m_line = s.m_story[0];
        job.m_who = s.m_who;
        job.m_special = i;
        job.m_pay = payOf( job, rank, false ) * 3 / 2 + 500;
        return true;
    }
    return false;
}

std::vector<std::string> careerStory( int special )
{
    std::vector<std::string> out;
    if ( special < 0 || special >= CareerSpecials ) return out;
    for ( const char *line : Specials[special].m_story )
        if ( line ) out.emplace_back( line );
    return out;
}

void careerSpecialPlaces( int special, std::string &from, std::string &to )
{
    const Special &s = Specials[std::clamp( special, 0, CareerSpecials - 1 )];
    from = s.m_from;
    to = s.m_to;
}

TrackParams careerRoad( const CareerJob &job )
{
    TrackParams params;
    params.m_biome = SceneryWorld;
    params.m_chainSeas = true;   // (the seas on the way are short stages, as on a planned journey)
    for ( const std::string &key : job.m_path )
        params.m_stages.push_back( static_cast<uint16_t>( std::max( 0, biomeId( key ) ) ) );
    return params;
}

double careerLength( const CareerJob &job )
{
    const Track track( 1, careerRoad( job ) );
    double      length = ArriveInto;
    for ( int i = 0; i < job.legs(); ++i ) length += track.stageLength( i );
    return length;
}

double careerKm( const CareerJob &job )
{
    return careerLength( job ) / 1000.0;
}

float careerTime( const CareerJob &job, int vehicle )
{
    const float pace = carSpec( vehicle ).m_topSpeed * ( job.m_kind == GoodsKindE::EXPRESS ? 0.62f : 0.55f );
    return static_cast<float>( careerLength( job ) ) / pace + 20.0f;
}

int careerPrice( BiomeE place, int list )
{
    const BiomeDef &d = biomeDef( place );
    const uint64_t  h = textHash( d.m_country ? d.m_country : "" );
    const double    factor = 0.85 + 0.01 * static_cast<double>( h % 31 );
    return static_cast<int>( std::lround( list * factor / 10.0 ) ) * 10;
}

int careerPartList( CareerPartE, int level )
{
    static const int prices[MaxPartLevel] = { 700, 2500, 6000 };
    return prices[std::clamp( level, 1, MaxPartLevel ) - 1];
}

int careerTyreList( TyreE tyre )
{
    return tyre == TyreE::ROAD ? 0 : 700;
}

int careerVehicleList( int vehicle )
{
    static const int prices[DriveCount] = { 14000, 4000, 22000, 16000, 2000, 7000, 6000,
                                            6500,  8000, 9000,  5000,  6000, 9500, 18000 };
    return prices[std::clamp( vehicle, 0, DriveCount - 1 )];
}

const char *careerPartName( CareerPartE part )
{
    static const char *names[] = { "BRAKES", "ENGINE", "SUSPENSION", "BOOST TANK" };
    return names[std::clamp( static_cast<int>( part ), 0, static_cast<int>( CareerPartE::COUNT ) - 1 )];
}

const char *careerTyreName( TyreE tyre )
{
    static const char *names[] = { "ROAD TYRES", "RAIN TYRES", "WINTER TYRES", "GRAVEL TYRES" };
    return names[std::clamp( static_cast<int>( tyre ), 0, static_cast<int>( TyreE::COUNT ) - 1 )];
}

bool careerBuyPart( Career &career, CareerPartE part )
{
    int      &level = career.m_parts[static_cast<size_t>( part )];
    const int here = std::max( 0, biomeId( career.m_at ) );
    if ( level >= MaxPartLevel ) return false;
    const int price = careerPrice( static_cast<BiomeE>( here ), careerPartList( part, level + 1 ) );
    if ( career.m_money < price ) return false;
    career.m_money -= price;
    ++level;
    return true;
}

bool careerTakeTyre( Career &career, TyreE tyre )
{
    const uint32_t bit = 1u << static_cast<int>( tyre );
    if ( !( career.m_tyres & bit ) )
    {
        const int price =
            careerPrice( static_cast<BiomeE>( std::max( 0, biomeId( career.m_at ) ) ), careerTyreList( tyre ) );
        if ( career.m_money < price ) return false;
        career.m_money -= price;
        career.m_tyres |= bit;
    }
    career.m_tyre = static_cast<int>( tyre );
    return true;
}

bool careerTakeVehicle( Career &career, int vehicle )
{
    if ( vehicle < 0 || vehicle >= DriveCount ) return false;
    const uint32_t bit = 1u << vehicle;
    if ( !( career.m_owned & bit ) )
    {
        const int price =
            careerPrice( static_cast<BiomeE>( std::max( 0, biomeId( career.m_at ) ) ), careerVehicleList( vehicle ) );
        if ( career.m_money < price ) return false;
        career.m_money -= price;
        career.m_owned |= bit;
    }
    career.m_vehicle = vehicle;
    return true;
}

float careerTyreGrip( TyreE tyre, GroundE ground )
{
    static const float grip[static_cast<int>( TyreE::COUNT )][static_cast<int>( GroundE::COUNT )] = {
        { 1.0f, 1.0f, 1.0f, 1.0f },
        { 0.97f, 1.12f, 1.02f, 0.97f },
        { 0.94f, 1.03f, 1.22f, 1.02f },
        { 0.95f, 0.97f, 1.06f, 1.18f } };
    return grip[static_cast<int>( tyre )][static_cast<int>( ground )];
}

CarSpec careerSpec( const Career &career, bool heavy, GroundE ground )
{
    CarSpec     spec = carSpec( career.m_vehicle );
    const float engine = static_cast<float>( career.level( CareerPartE::ENGINE ) );
    spec.m_accel *= 1.0f + 0.07f * engine;
    spec.m_topSpeed *= 1.0f + 0.03f * engine;
    spec.m_brake *= 1.0f + 0.1f * static_cast<float>( career.level( CareerPartE::BRAKES ) );
    spec.m_tank *= 1.0f + 0.25f * static_cast<float>( career.level( CareerPartE::TANK ) );
    const TyreE tyre = static_cast<TyreE>( career.m_tyre );
    // (On gravel and sand the grip goes by m_dirt, the car's own for such ground.)
    if ( ground == GroundE::LOOSE )
        spec.m_dirt *= careerTyreGrip( tyre, ground );
    else
        spec.m_grip *= careerTyreGrip( tyre, ground );
    if ( heavy )
    {
        spec.m_accel *= 0.82f;
        spec.m_brake *= 0.83f;
    }
    return spec;
}

float careerDamage( GoodsKindE kind, float blow, int suspension )
{
    static const float kinds[] = { 0.45f, 1.0f, 0.6f, 0.7f, 0.6f, 0.75f };
    return blow * kinds[static_cast<int>( kind )] * ( 1.0f - 0.18f * static_cast<float>( suspension ) );
}

CareerResult careerSettle( Career &career, const CareerJob &job, float elapsed, float condition, int repairs )
{
    CareerResult r;
    const float  time = careerTime( job, career.m_vehicle );
    const float  late = std::max( 0.0f, elapsed - time ) / time;
    condition = std::clamp( condition, 0.0f, 1.0f );
    r.m_onTime = late <= 0.0f;
    r.m_base = job.m_pay;
    r.m_damage = -static_cast<int>( std::lround( job.m_pay * ( 1.0f - condition ) * 0.6f ) );
    if ( job.m_kind == GoodsKindE::EXPRESS && r.m_onTime ) r.m_bonus = job.m_pay;
    if ( job.m_kind == GoodsKindE::PASSENGER && condition > 0.9f ) r.m_bonus = job.m_pay * 15 / 100;
    r.m_late = -static_cast<int>( std::lround( job.m_pay * std::min( 0.5f, late ) ) );
    r.m_repairs = -std::min( repairs, job.m_pay / 2 );
    r.m_total = std::max( 0, r.m_base + r.m_bonus + r.m_damage + r.m_late + r.m_repairs );
    r.m_reputation = static_cast<int>( std::lround( ( 6 + 8 * job.legs() ) * ( 0.4f + 0.6f * condition ) ) ) +
                     ( r.m_onTime ? 4 : 0 ) + ( job.m_special >= 0 ? 30 : 0 );
    const int before = careerRank( career.m_reputation );
    career.m_reputation += r.m_reputation;
    if ( careerRank( career.m_reputation ) > before ) r.m_rankUp = careerRank( career.m_reputation );
    career.m_money += r.m_total;
    ++career.m_jobs;
    ++career.m_day;
    if ( job.m_special >= 0 ) career.m_specials |= 1u << job.m_special;
    career.m_at = job.m_path.back();
    career.m_driving = false;
    return r;
}

bool Career::load( const std::string &path )
{
    std::ifstream in( path );
    if ( !in ) return false;
    std::map<std::string, std::string> v;
    std::string                        line;
    while ( std::getline( in, line ) )
    {
        const auto eq = line.find( '=' );
        if ( eq != std::string::npos ) v[line.substr( 0, eq )] = line.substr( eq + 1 );
    }
    *this = Career{};
    auto number = [&]( const char *key, long long none ) -> long long
    {
        const auto it = v.find( key );
        return it == v.end() || it->second.empty() ? none : std::strtoll( it->second.c_str(), nullptr, 10 );
    };
    m_at = v["at"];
    m_active = biomeId( m_at ) >= 0;
    m_seed = v.count( "seed" ) ? std::strtoull( v["seed"].c_str(), nullptr, 10 ) : 1;
    m_day = static_cast<int>( number( "day", 1 ) );
    m_money = static_cast<int>( std::max( 0LL, number( "money", CareerStartMoney ) ) );
    m_reputation = static_cast<int>( number( "reputation", 0 ) );
    m_jobs = static_cast<int>( number( "jobs", 0 ) );
    m_vehicle = std::clamp( static_cast<int>( number( "vehicle", CareerCar ) ), 0, DriveCount - 1 );
    m_owned = static_cast<uint32_t>( number( "owned", 0 ) ) | ( 1u << m_vehicle );
    m_tyres = static_cast<uint32_t>( number( "tyres", 1 ) ) | 1u;
    m_tyre = std::clamp( static_cast<int>( number( "tyre", 0 ) ), 0, static_cast<int>( TyreE::COUNT ) - 1 );
    for ( size_t i = 0; i < m_parts.size(); ++i )
        m_parts[i] = std::clamp( static_cast<int>( number( ( "part" + std::to_string( i ) ).c_str(), 0 ) ), 0, MaxPartLevel );
    m_specials = static_cast<uint32_t>( number( "specials", 0 ) );
    std::stringstream ss( v["path"] );
    for ( std::string key; std::getline( ss, key, ',' ); )
        if ( biomeId( key ) >= 0 ) m_job.m_path.push_back( key );
    m_driving = m_job.m_path.size() >= 2;
    m_job.m_goods = v["goods"];
    m_job.m_line = v["line"];
    m_job.m_who = v["who"];
    m_job.m_kind = static_cast<GoodsKindE>(
        std::clamp( static_cast<int>( number( "kind", 0 ) ), 0, static_cast<int>( GoodsKindE::COUNT ) - 1 ) );
    m_job.m_pay = static_cast<int>( number( "pay", 0 ) );
    m_job.m_special = std::min( static_cast<int>( number( "special", -1 ) ), CareerSpecials - 1 );
    m_s = std::atof( v["s"].c_str() );
    m_elapsed = static_cast<float>( std::atof( v["elapsed"].c_str() ) );
    m_condition = v.count( "condition" ) ? static_cast<float>( std::atof( v["condition"].c_str() ) ) : 1.0f;
    m_repairs = static_cast<int>( number( "repairs", 0 ) );
    return true;
}

void Career::save( const std::string &path ) const
{
    std::ofstream out( path );
    out << "at=" << m_at << "\nseed=" << m_seed << "\nday=" << m_day << "\nmoney=" << m_money
        << "\nreputation=" << m_reputation << "\njobs=" << m_jobs << "\nvehicle=" << m_vehicle
        << "\nowned=" << m_owned << "\ntyres=" << m_tyres << "\ntyre=" << m_tyre << "\n";
    for ( size_t i = 0; i < m_parts.size(); ++i ) out << "part" << i << "=" << m_parts[i] << "\n";
    out << "specials=" << m_specials << "\n";
    if ( !m_driving ) return;
    out << "path=";
    for ( size_t i = 0; i < m_job.m_path.size(); ++i ) out << ( i ? "," : "" ) << m_job.m_path[i];
    out << "\ngoods=" << m_job.m_goods << "\nline=" << m_job.m_line << "\nwho=" << m_job.m_who
        << "\nkind=" << static_cast<int>( m_job.m_kind ) << "\npay=" << m_job.m_pay << "\nspecial=" << m_job.m_special
        << "\ns=" << m_s << "\nelapsed=" << m_elapsed << "\ncondition=" << m_condition << "\nrepairs=" << m_repairs
        << "\n";
}

}   // namespace sunstreak
