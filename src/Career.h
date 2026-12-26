/**
 * @file Career.h
 * @brief The courier career: what there is to carry (data/goods.txt), the board of offers at a place, the workshop's
 *        parts and vehicles, pay, reputation, the special contracts and the career's own save. No graphics.
 *
 * Everything here acts in the career only: the factors of the parts are exactly 1 for a vehicle without them, and no
 * other mode reads them.
 *
 * @author Rene Weller
 */
#pragma once

#include "Models.h"
#include "Track.h"
#include "Where.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace sunstreak
{

/** @brief What kind of goods: how they suffer and what they pay. */
enum class GoodsKindE : uint8_t
{
    PLAIN,       ///< nothing special
    FRAGILE,     ///< blows and hard landings cost much
    EXPRESS,     ///< a deadline; on time pays double
    COLD,        ///< spoils with time, faster in the heat
    HEAVY,       ///< slower to pull away and to stop; needs a car; pays better
    PASSENGER,   ///< wants a smooth drive
    COUNT        ///< number of kinds
};

/** @brief A "goods" line of data/goods.txt. */
struct Goods
{
    Where       m_where;                      ///< where it is sent from
    std::string m_name;                       ///< what it is
    GoodsKindE  m_kind = GoodsKindE::PLAIN;   ///< how it travels
    std::string m_line;                       ///< why
};

/** @brief The workshop's parts, each in levels 0..MaxPartLevel. */
enum class CareerPartE : uint8_t
{
    BRAKES,       ///< stops harder
    ENGINE,       ///< pulls harder, a little faster
    SUSPENSION,   ///< the goods suffer less
    TANK,         ///< the boost lasts longer
    COUNT         ///< number of parts
};

/** @brief The sets of tyres. */
enum class TyreE : uint8_t
{
    ROAD,     ///< as ever
    RAIN,     ///< better in the wet
    WINTER,   ///< better on snow
    GRAVEL,   ///< better on gravel and sand
    COUNT     ///< number of sets
};

/** @brief What the wheels are on, as far as tyres care. */
enum class GroundE : uint8_t
{
    DRY,     ///< dry asphalt
    WET,     ///< rain
    SNOW,    ///< snow and frost
    LOOSE,   ///< gravel and sand
    COUNT    ///< number of grounds
};

constexpr int MaxPartLevel = 3;       ///< the best a part gets
constexpr int CareerOffers = 6;       ///< offers on a board
constexpr int CareerRanks = 7;        ///< ranks of reputation
constexpr int CareerSpecials = 12;    ///< special contracts
constexpr int CareerStartMoney = 300; ///< what one begins with
constexpr int CareerCar = 1;          ///< the modest car of the beginning (carSpec())
constexpr int CareerBike = 4;         ///< and the 125

/** @brief A job: an offer of the board, or a special contract. */
struct CareerJob
{
    std::string              m_goods;                      ///< what is carried
    GoodsKindE               m_kind = GoodsKindE::PLAIN;   ///< how it travels
    std::string              m_line;                       ///< why
    std::string              m_who;                        ///< who asks
    std::vector<std::string> m_path;                       ///< the stages to drive (place IDs, seas included)
    int                      m_pay = 0;                    ///< the pay as agreed
    int                      m_special = -1;               ///< which special contract (-1: an offer)

    /** @brief Where it goes.
     * @return the place (MEADOW without a path) */
    BiomeE destination() const;

    /** @brief How many stages are driven after the one it begins in.
     * @return the legs */
    int legs() const { return m_path.empty() ? 0 : static_cast<int>( m_path.size() ) - 1; }
};

/** @brief A career, as it is saved. */
struct Career
{
    bool        m_active = false;              ///< one has been begun
    std::string m_at;                          ///< where one is (a place ID)
    uint64_t    m_seed = 1;                    ///< the career's own, so that boards differ from another's
    int         m_day = 1;                     ///< a day per job
    int         m_money = CareerStartMoney;    ///< credits
    int         m_reputation = 0;              ///< points towards the ranks
    int         m_jobs = 0;                    ///< deliveries made
    int         m_vehicle = CareerCar;         ///< the one driven (carSpec())
    uint32_t    m_owned = 1u << CareerCar;     ///< a bit per vehicle owned
    uint32_t    m_tyres = 1u;                  ///< a bit per set of tyres owned
    int         m_tyre = 0;                    ///< the set fitted (TyreE)
    std::array<int, static_cast<size_t>( CareerPartE::COUNT )> m_parts{};   ///< the parts' levels
    uint32_t    m_specials = 0;                ///< a bit per special contract done

    // The job under way, kept by SAVE AND QUIT.
    bool      m_driving = false;      ///< there is one
    CareerJob m_job;                  ///< which
    double    m_s = 0.0;              ///< how far the drive has come
    float     m_elapsed = 0.0f;       ///< seconds driven
    float     m_condition = 1.0f;     ///< the goods' condition
    int       m_repairs = 0;          ///< what the crashes so far will cost

    /** @brief The level of a part.
     * @param[in] part  which
     * @return 0..MaxPartLevel */
    int level( CareerPartE part ) const { return m_parts[static_cast<size_t>( part )]; }

    /**
     * @brief Reads the save file; missing lines mean defaults.
     * @param[in] path  the file
     * @return true if there was one
     */
    bool load( const std::string &path );

    /**
     * @brief Writes the save file.
     * @param[in] path  the file
     */
    void save( const std::string &path ) const;
};

/** @brief What a delivery paid, part by part. */
struct CareerResult
{
    int  m_base = 0;        ///< as agreed
    int  m_bonus = 0;       ///< on time (express) and tips
    int  m_damage = 0;      ///< off for damaged goods (negative or zero)
    int  m_late = 0;        ///< off for being late (negative or zero)
    int  m_repairs = 0;     ///< off for repairs (negative or zero)
    int  m_total = 0;       ///< what is paid, never below nothing
    int  m_reputation = 0;  ///< points gained
    int  m_rankUp = -1;     ///< the new rank, or -1
    bool m_onTime = true;   ///< within the time
};

/**
 * @brief The goods, read from the data (again after a reload).
 * @return them
 */
const std::vector<Goods> &careerGoods();

/**
 * @brief How many lines of data/goods.txt were wrong.
 * @return the count
 */
int careerGoodsErrors();

/**
 * @brief The goods that are sent from a place.
 * @param[in] place  the place
 * @return their numbers in careerGoods()
 */
std::vector<size_t> goodsAt( BiomeE place );

/** @brief The towns a career can begin in.
 * @return their place IDs */
const std::vector<std::string> &careerHomes();

/**
 * @brief The name of a kind of goods.
 * @param[in] kind  the kind
 * @return its name
 */
const char *goodsKindName( GoodsKindE kind );

/**
 * @brief What a kind of goods asks of the driver.
 * @param[in] kind  the kind
 * @return a short line
 */
const char *goodsKindRule( GoodsKindE kind );

/**
 * @brief The rank of a reputation.
 * @param[in] reputation  points
 * @return 0..CareerRanks-1
 */
int careerRank( int reputation );

/**
 * @brief The reputation a rank begins at.
 * @param[in] rank  0..CareerRanks-1
 * @return points
 */
int careerRankAt( int rank );

/**
 * @brief A rank's name.
 * @param[in] rank  0..CareerRanks-1
 * @return it
 */
const char *careerRankName( int rank );

/**
 * @brief The longest offers of a rank.
 * @param[in] rank  0..CareerRanks-1
 * @return legs, 2..6
 */
int careerMaxLegs( int rank );

/**
 * @brief The board at the present place: the same for the same place, day, reputation and career.
 * @param[in] career  the career
 * @return up to CareerOffers jobs, the first always a PLAIN one of one stage
 */
std::vector<CareerJob> careerBoard( const Career &career );

/**
 * @brief The special contract on offer: the first one not done that the rank allows.
 * @param[in]  career  the career
 * @param[out] job     it
 * @return false if none is open
 */
bool careerSpecial( const Career &career, CareerJob &job );

/**
 * @brief The lines a special contract is told in.
 * @param[in] special  0..CareerSpecials-1
 * @return three to five of them
 */
std::vector<std::string> careerStory( int special );

/**
 * @brief A special contract's start and destination.
 * @param[in]  special  0..CareerSpecials-1
 * @param[out] from     place ID
 * @param[out] to       place ID
 */
void careerSpecialPlaces( int special, std::string &from, std::string &to );

/**
 * @brief The kilometres of a job's drive, from the start to the arrival.
 * @param[in] job  the job
 * @return km
 */
double careerKm( const CareerJob &job );

/**
 * @brief The road of a job: its places stage by stage, the seas between them short ones.
 * @param[in] job  the job
 * @return the road's parameters, without its length
 */
TrackParams careerRoad( const CareerJob &job );

/**
 * @brief The metres driven until the arrival: the legs, and a little into the destination.
 * @param[in] job  the job
 * @return metres
 */
double careerLength( const CareerJob &job );

/**
 * @brief The time a job is to be done in.
 * @param[in] job      the job
 * @param[in] vehicle  what is driven (parts change nothing of it)
 * @return seconds
 */
float careerTime( const CareerJob &job, int vehicle );

/**
 * @brief What a workshop of a country asks, against the list price.
 * @param[in] place  where
 * @param[in] list   the list price
 * @return credits, within 15 % of it, round
 */
int careerPrice( BiomeE place, int list );

/**
 * @brief The list price of a part's next level.
 * @param[in] part   which
 * @param[in] level  the level to be bought, 1..MaxPartLevel
 * @return credits
 */
int careerPartList( CareerPartE part, int level );

/**
 * @brief The list price of a set of tyres.
 * @param[in] tyre  which
 * @return credits (the road set costs nothing: everybody has it)
 */
int careerTyreList( TyreE tyre );

/**
 * @brief The list price of a vehicle.
 * @param[in] vehicle  carSpec()
 * @return credits
 */
int careerVehicleList( int vehicle );

/**
 * @brief A part's, a set's or a vehicle's name.
 * @param[in] part  which
 * @return it
 */
const char *careerPartName( CareerPartE part );

/**
 * @brief A set of tyres' name.
 * @param[in] tyre  which
 * @return it
 */
const char *careerTyreName( TyreE tyre );

/**
 * @brief Buys a part's next level here.
 * @param[in,out] career  the career
 * @param[in]     part    which
 * @return false if it is at its best or the money is short
 */
bool careerBuyPart( Career &career, CareerPartE part );

/**
 * @brief Fits a set of tyres, buying it first if need be.
 * @param[in,out] career  the career
 * @param[in]     tyre    which
 * @return false if the money is short
 */
bool careerTakeTyre( Career &career, TyreE tyre );

/**
 * @brief Takes a vehicle, buying it first if need be.
 * @param[in,out] career   the career
 * @param[in]     vehicle  carSpec()
 * @return false if the money is short
 */
bool careerTakeVehicle( Career &career, int vehicle );

/**
 * @brief The grip a set of tyres has on a ground, against the road set.
 * @param[in] tyre    the set
 * @param[in] ground  the ground
 * @return a factor, exactly 1 for the road set
 */
float careerTyreGrip( TyreE tyre, GroundE ground );

/**
 * @brief The vehicle as the workshop has made it.
 * @param[in] career  its parts and tyres
 * @param[in] heavy   heavy goods aboard
 * @param[in] ground  what the wheels are on
 * @return carSpec() with the factors; exactly carSpec() without parts, on road tyres and with a light load
 */
CarSpec careerSpec( const Career &career, bool heavy, GroundE ground );

/**
 * @brief What a blow takes of the goods' condition.
 * @param[in] kind        the goods
 * @param[in] blow        a share of the condition a fragile thing would lose without suspension (0..1)
 * @param[in] suspension  its level
 * @return the share lost
 */
float careerDamage( GoodsKindE kind, float blow, int suspension );

/**
 * @brief Pays a delivery and moves the career on: money, reputation, the day, the place.
 * @param[in,out] career     the career
 * @param[in]     job        the job
 * @param[in]     elapsed    seconds driven
 * @param[in]     condition  0..1
 * @param[in]     repairs    what the crashes cost
 * @return the parts of the pay
 */
CareerResult careerSettle( Career &career, const CareerJob &job, float elapsed, float condition, int repairs );

}   // namespace sunstreak
