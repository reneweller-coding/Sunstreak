/**
 * @file Life.cpp
 * @brief Reading data/life.txt, deciding where a scene belongs, the poses of the figures and the scenes themselves.
 * @author Rene Weller
 */
#include "Life.h"

#include "Animals.h"
#include "Data.h"
#include "FieldDraw.h"
#include "MathUtil.h"
#include "Models.h"
#include "Rng.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <unordered_map>

namespace sunstreak
{

namespace
{

int g_lifeErrors = 0;   ///< lines of data/life.txt that did not parse

/**
 * @brief Whether the environment variable SUNSTREAK_LIFE says "off" (to measure the game without any of it).
 * @return true if it does
 */
bool switchedOff()
{
    static const char *v = std::getenv( "SUNSTREAK_LIFE" );
    return v && std::strcmp( v, "off" ) == 0;
}

/** @brief A kind's name in the data file and how much room it needs. */
struct KindInfo
{
    const char *m_name;    ///< as the file writes it
    LifeReach   m_reach;   ///< its room
};

/** @brief Every kind in the order of LifeKindE: its name and its room (along, depth, near, shore, shop). */
const KindInfo Kinds[] = {
    { "cafe", { 8.0f, 1.8f, 0.0f, 0.0f, true } },
    { "street_food", { 6.0f, 2.0f, 0.0f, 0.0f, true } },
    { "tea_house", { 8.0f, 1.9f, 0.0f, 0.0f, true } },
    { "bench", { 3.0f, 1.0f, 0.0f, 0.0f, false } },
    { "bus_stop", { 6.0f, 1.9f, 0.0f, 0.0f, false } },
    { "football", { 36.0f, 22.0f, 4.0f, 0.0f, false } },
    { "cricket", { 38.0f, 26.0f, 4.0f, 0.0f, false } },
    { "baseball", { 34.0f, 28.0f, 4.0f, 0.0f, false } },
    { "basketball", { 16.0f, 12.0f, 4.0f, 0.0f, false } },
    { "kites", { 24.0f, 18.0f, 4.0f, 0.0f, false } },
    { "petanque", { 18.0f, 8.0f, 4.0f, 0.0f, false } },
    { "tai_chi", { 14.0f, 14.0f, 4.0f, 0.0f, false } },
    { "table_tennis", { 10.0f, 6.0f, 4.0f, 0.0f, false } },
    { "takraw", { 14.0f, 10.0f, 4.0f, 0.0f, false } },
    { "hurling", { 40.0f, 26.0f, 4.0f, 0.0f, false } },
    { "ice_hockey", { 28.0f, 20.0f, 4.0f, 0.0f, false } },
    { "anglers", { 12.0f, 4.0f, 3.0f, 3.0f, false } },
    { "washing", { 12.0f, 5.0f, 3.0f, 4.0f, false } },
    { "swimmers", { 12.0f, 8.0f, 3.0f, 3.0f, false } },
    { "boat_launch", { 10.0f, 8.0f, 3.0f, 4.0f, false } },
    { "cattle_bath", { 14.0f, 10.0f, 3.0f, 3.0f, false } },
    { "bathing", { 16.0f, 12.0f, 3.0f, 4.0f, false } },
    { "paddy", { 30.0f, 22.0f, 5.0f, 0.0f, false } },
    { "tea_picking", { 30.0f, 20.0f, 5.0f, 0.0f, false } },
    { "grape_harvest", { 30.0f, 20.0f, 5.0f, 0.0f, false } },
    { "hay_making", { 30.0f, 22.0f, 5.0f, 0.0f, false } },
    { "shepherd", { 24.0f, 18.0f, 5.0f, 0.0f, false } },
    { "cane_cutting", { 30.0f, 20.0f, 5.0f, 0.0f, false } },
    { "cotton_picking", { 30.0f, 20.0f, 5.0f, 0.0f, false } },
    { "chickens", { 10.0f, 8.0f, 4.0f, 0.0f, false } },
    { "dogs", { 8.0f, 5.0f, 3.0f, 0.0f, false } },
    { "washing_line", { 8.0f, 21.0f, 4.0f, 0.0f, false } },
    { "flag_pole", { 10.0f, 12.0f, 4.0f, 0.0f, false } },
    { "bunting", { 10.0f, 12.0f, 4.0f, 0.0f, false } },
    { "sellers", { 0.0f, 0.0f, 0.0f, 0.0f, false } },
    { "storks", { 0.0f, 0.0f, 0.0f, 0.0f, false } },
    { "riders", { 0.0f, 0.0f, 0.0f, 0.0f, false } },
    { "strays", { 0.0f, 0.0f, 0.0f, 0.0f, false } },
};
static_assert( std::size( Kinds ) == static_cast<size_t>( LifeKindE::COUNT ), "a name and a room for every kind" );

/**
 * @brief The data file, read once and again after the data was reloaded.
 * @return the scenes
 */
const std::vector<LifeScene> &scenes()
{
    static DataCache<std::vector<LifeScene>> cache;
    return cache.get(
        []
        {
            g_lifeErrors = 0;
            std::vector<LifeScene> out;
            for ( const std::string &line : dataLines( dataText( "life.txt" ) ) )
            {
                const std::vector<std::string> f = splitLine( line, '|' );
                LifeScene                      s;
                int                            kind = -1;
                if ( f.size() >= 5 )
                    for ( size_t k = 0; k < std::size( Kinds ); ++k )
                        if ( f[0] == Kinds[k].m_name ) kind = static_cast<int>( k );
                const bool place = f.size() >= 5 && ( f[2] == "town" || f[2] == "village" || f[2] == "field" || f[2] == "water" );
                if ( kind < 0 || !place || !parseWhere( f[1], s.m_where, "life.txt", line ) )
                {
                    ++g_lifeErrors;
                    continue;
                }
                s.m_kind = static_cast<LifeKindE>( kind );
                s.m_place = f[2] == "town"      ? LifePlaceE::TOWN
                            : f[2] == "village" ? LifePlaceE::VILLAGE
                            : f[2] == "field"   ? LifePlaceE::FIELD
                                                : LifePlaceE::WATER;
                // The seasons: any, warm, cold or a list.
                s.m_seasons = 0;
                for ( const std::string &w : splitLine( f[3], ',' ) )
                {
                    if ( w == "any" )
                        s.m_seasons |= LifeAnyTime;
                    else if ( w == "warm" )
                        s.m_seasons |= LifeSpring | LifeSummer | LifeAutumn;
                    else if ( w == "cold" || w == "winter" )
                        s.m_seasons |= LifeWinter;
                    else if ( w == "spring" )
                        s.m_seasons |= LifeSpring;
                    else if ( w == "summer" )
                        s.m_seasons |= LifeSummer;
                    else if ( w == "autumn" )
                        s.m_seasons |= LifeAutumn;
                    else
                        ++g_lifeErrors;
                }
                s.m_chance = std::strtof( f[4].c_str(), nullptr );
                if ( s.m_seasons == 0 || !( s.m_chance > 0.0f && s.m_chance <= 1.0f ) )
                {
                    ++g_lifeErrors;
                    continue;
                }
                for ( size_t k = 5; k < f.size(); ++k )
                    if ( !lifeParseOption( f[k], s ) ) ++g_lifeErrors;
                out.push_back( std::move( s ) );
            }
            return out;
        } );
}

}   // namespace

bool lifeParseWhere( const std::string &text, LifeScene &scene, const char *file, const std::string &line )
{
    return parseWhere( text, scene.m_where, file, line );
}

bool lifeParseOption( const std::string &word, LifeScene &scene )
{
    if ( word == "fresh" )
        scene.m_water = 1;
    else if ( word == "sea" )
        scene.m_water = 2;
    else if ( word == "wet" )
        scene.m_wet = true;
    else if ( word.rfind( "above=", 0 ) == 0 || word.rfind( "below=", 0 ) == 0 )
    {
        char       *end = nullptr;
        const char *num = word.c_str() + 6;
        const float v = std::strtof( num, &end );
        if ( end == num || *end != 0 || !std::isfinite( v ) ) return false;
        ( word[0] == 'a' ? scene.m_above : scene.m_below ) = v;
    }
    else if ( word.rfind( "animal=", 0 ) == 0 || word.rfind( "option=", 0 ) == 0 )
        scene.m_option = word.substr( 7 );
    else
        return false;
    return true;
}

int lifeErrors()
{
    return ( scenes(), g_lifeErrors );
}

const std::vector<LifeScene> &lifeScenes()
{
    return scenes();
}

const char *lifeKindName( LifeKindE kind )
{
    return Kinds[static_cast<size_t>( kind )].m_name;
}

LifeReach lifeReach( LifeKindE kind )
{
    return Kinds[static_cast<size_t>( kind )].m_reach;
}

bool lifeBelongs( const LifeScene &scene, const LifeContext &ctx )
{
    if ( !( scene.m_seasons & ctx.m_season ) ) return false;
    if ( scene.m_water == 1 && !ctx.m_fresh ) return false;
    if ( scene.m_water == 2 && ctx.m_fresh ) return false;
    if ( scene.m_wet && ctx.m_climate == ClimateE::ARID ) return false;
    if ( ctx.m_altitude < scene.m_above || ctx.m_altitude > scene.m_below ) return false;
    PlaceIs place = ctx.m_is;
    place.m_fleet = static_cast<int>( ctx.m_fleet );
    return whereFits( scene.m_where, place );
}

void lifeHere( LifeContext &ctx, const BiomeDef &place )
{
    ctx.m_country = place.m_country;
    ctx.m_region = place.m_region;
    ctx.m_fleet = countryInfo( place.m_country ).m_fleet;
    ctx.m_is = place.m_is;
}

int lifeParticular( const LifeScene &where, const LifeContext &place )
{
    if ( !lifeBelongs( where, place ) ) return 0;
    PlaceIs is = place.m_is;
    is.m_fleet = static_cast<int>( place.m_fleet );
    return whereRank( where.m_where, is );
}

const LifeScene *lifePick( LifePlaceE place, const LifeContext &ctx, float roll )
{
    if ( switchedOff() ) return nullptr;
    float acc = 0.0f;
    for ( const LifeScene &s : scenes() )
    {
        if ( s.m_kind >= LifeKindE::SELLERS || s.m_place != place || !lifeBelongs( s, ctx ) ) continue;
        acc += s.m_chance;
        if ( roll < acc ) return &s;
    }
    return nullptr;
}

uint8_t lifeSeasonOf( const SeasonLook &look )
{
    if ( look.m_winter > 0.4f ) return LifeWinter;
    if ( look.m_autumn > 0.3f || look.m_bare > 0.4f ) return LifeAutumn;
    return look.m_spring > 0.3f ? LifeSpring : LifeSummer;
}

float lifePresence( const LifeWeather &w )
{
    if ( w.m_off || w.m_storm || w.m_sand ) return 0.0f;
    const float p = ( 1.0f - 0.9f * w.m_dark ) * ( 1.0f - 0.65f * w.m_rain ) * ( 1.0f - 0.5f * w.m_snow );
    return clampf( p, 0.0f, 1.0f );
}

float lifeFairPresence( const LifeWeather &w )
{
    return lifePresence( w ) * ( 1.0f - smoothstepf( 0.05f, 0.35f, std::max( w.m_rain, w.m_snow ) ) );
}

bool lifeFairWeather( LifeKindE kind )
{
    switch ( kind )
    {
    case LifeKindE::CAFE:
    case LifeKindE::STREET_FOOD:
    case LifeKindE::TEA_HOUSE:
    case LifeKindE::BENCH:
    case LifeKindE::KITES:
    case LifeKindE::PETANQUE:
    case LifeKindE::TAI_CHI:
    case LifeKindE::TABLE_TENNIS:
    case LifeKindE::SWIMMERS:
    case LifeKindE::HAY_MAKING:
    case LifeKindE::GRAPE_HARVEST:
    case LifeKindE::WASHING: return true;
    default: return false;
    }
}

bool lifeVisible( long chunk, float presence )
{
    return hashFloat( 0x11FE5ull, static_cast<uint64_t>( chunk ) ) < presence;
}


namespace
{

constexpr float HipY = 0.90f;        ///< the height of a figure's hip joint (People.cpp)
constexpr float KneeY = 0.43f;       ///< and of its knee
constexpr float ShoulderY = 1.41f;   ///< its shoulder
constexpr float ElbowY = 1.12f;      ///< its elbow
constexpr float Deg = 0.0174532925f; ///< one degree in radians

/** @brief How a figure's body is bent. Angles are in radians, forward is positive; the limbs are 0 (x < 0) and 1 (x > 0). */
struct FigurePose
{
    float m_drop = 0.0f;                 ///< metres the hips are lowered
    float m_back = 0.0f;                 ///< metres the hips are moved back
    float m_lean = 0.0f;                 ///< the body leant forward about the hips
    float m_thigh[2] = { 0.0f, 0.0f };   ///< a leg raised forward at the hip
    float m_knee[2] = { 0.0f, 0.0f };    ///< a shin bent back at the knee
    float m_arm[2] = { 0.0f, 0.0f };     ///< an arm raised forward at the shoulder
    float m_elbow[2] = { 0.0f, 0.0f };   ///< a forearm bent forward at the elbow
    float m_out[2] = { 0.0f, 0.0f };     ///< an arm raised sideways
    float m_spread[2] = { 0.0f, 0.0f };  ///< a leg set out sideways
    float m_hem = 0.0f;                  ///< a skirt's or a robe's hem: above it the legs are under cloth (0 none)
};

/** @brief What a figure does. */
enum class PoseE : uint8_t
{
    STAND,          ///< upright, the arms by the sides
    WATCH,          ///< upright, the arms folded in front
    WALK,           ///< a stride
    SIT_CHAIR,      ///< on a chair, hands to the table
    SIT_BENCH,      ///< on a bench, the hands on the knees
    SIT_STOOL,      ///< on a low stool, bent over a bowl
    SIT_GROUND,     ///< on the ground, the legs out in front
    CROUCH,         ///< squatting
    KNEEL,          ///< kneeling and leaning forward (washing)
    BEND,           ///< bent over from the hips, the arms down (working a field)
    BEND_SLIGHT,    ///< leaning forward a little, the hands forward (picking)
    ARM_UP,         ///< an arm raised (a throw, a shot, a wave)
    KICK,           ///< a leg swung forward
    THROW,          ///< the arm back, one leg forward (a bowler, a pitcher)
    SWING,          ///< the arms forward, the body turned to a swing (a bat)
    PETANQUE,       ///< a half crouch, the arm swinging low
    TAICHI_A,       ///< a wide stance, the arms forward
    TAICHI_B,       ///< weight on one leg, one arm raised
    SKATE,          ///< leaning forward, the knees bent (ice hockey)
    SWIM,           ///< in the water, the arms forward
    PUSH,           ///< leaning into a push, the arms out in front
    ROD,            ///< standing, a rod held out in front
    COUNT           ///< the number of poses
};

/**
 * @brief The angles of a pose.
 * @param[in] pose  what it does
 * @param[in] k     a number 0..1 that varies it a little (people do not stand alike)
 * @return the figure's angles
 */
FigurePose poseOf( PoseE pose, float k )
{
    FigurePose p;
    const float j = ( k - 0.5f ) * 10.0f * Deg;   // +-5 degrees
    switch ( pose )
    {
    case PoseE::STAND:
        p.m_arm[0] = p.m_arm[1] = 4.0f * Deg;
        p.m_out[0] = p.m_out[1] = 2.0f * Deg;
        p.m_lean = j * 0.4f;
        break;
    case PoseE::WATCH:
        p.m_arm[0] = p.m_arm[1] = 40.0f * Deg + j;
        p.m_elbow[0] = p.m_elbow[1] = 95.0f * Deg;
        p.m_lean = j * 0.5f;
        break;
    case PoseE::WALK:
        p.m_thigh[0] = 24.0f * Deg;
        p.m_thigh[1] = -20.0f * Deg;
        p.m_knee[1] = 18.0f * Deg;
        p.m_arm[0] = -22.0f * Deg;
        p.m_arm[1] = 22.0f * Deg;
        p.m_lean = 4.0f * Deg;
        break;
    case PoseE::SIT_CHAIR:
        p.m_drop = 0.38f;
        p.m_thigh[0] = p.m_thigh[1] = 90.0f * Deg;
        p.m_knee[0] = p.m_knee[1] = 90.0f * Deg;
        p.m_lean = 6.0f * Deg + j;
        p.m_arm[0] = p.m_arm[1] = 28.0f * Deg;
        p.m_elbow[0] = p.m_elbow[1] = 70.0f * Deg;
        break;
    case PoseE::SIT_BENCH:
        p.m_drop = 0.38f;
        p.m_thigh[0] = p.m_thigh[1] = 90.0f * Deg;
        p.m_knee[0] = p.m_knee[1] = 88.0f * Deg;
        p.m_lean = 8.0f * Deg + j;
        p.m_arm[0] = p.m_arm[1] = 40.0f * Deg;
        p.m_elbow[0] = p.m_elbow[1] = 50.0f * Deg;
        break;
    case PoseE::SIT_STOOL:
        p.m_drop = 0.55f;
        p.m_thigh[0] = p.m_thigh[1] = 95.0f * Deg;
        p.m_knee[0] = p.m_knee[1] = 125.0f * Deg;
        p.m_lean = 24.0f * Deg + j;
        p.m_arm[0] = p.m_arm[1] = 40.0f * Deg;
        p.m_elbow[0] = p.m_elbow[1] = 65.0f * Deg;
        break;
    case PoseE::SIT_GROUND:
        p.m_drop = 0.80f;
        p.m_thigh[0] = p.m_thigh[1] = 88.0f * Deg;
        p.m_knee[0] = p.m_knee[1] = 6.0f * Deg;
        p.m_lean = 12.0f * Deg + j;
        p.m_arm[0] = 28.0f * Deg;
        p.m_arm[1] = 12.0f * Deg;
        p.m_elbow[0] = 40.0f * Deg;
        p.m_elbow[1] = 20.0f * Deg;
        break;
    case PoseE::CROUCH:
        p.m_drop = 0.55f;
        p.m_back = 0.06f;
        p.m_thigh[0] = p.m_thigh[1] = 100.0f * Deg;
        p.m_knee[0] = p.m_knee[1] = 130.0f * Deg;
        p.m_lean = 22.0f * Deg + j;
        p.m_arm[0] = p.m_arm[1] = 30.0f * Deg;
        p.m_elbow[0] = p.m_elbow[1] = 50.0f * Deg;
        break;
    case PoseE::KNEEL:
        p.m_drop = 0.40f;
        p.m_thigh[0] = p.m_thigh[1] = 4.0f * Deg;
        p.m_knee[0] = p.m_knee[1] = 92.0f * Deg;
        p.m_lean = 38.0f * Deg + j;
        p.m_arm[0] = p.m_arm[1] = 28.0f * Deg;
        p.m_elbow[0] = p.m_elbow[1] = 10.0f * Deg;
        break;
    case PoseE::BEND:
        p.m_drop = 0.02f;
        p.m_lean = 82.0f * Deg + j;
        p.m_thigh[0] = p.m_thigh[1] = 6.0f * Deg;
        p.m_knee[0] = p.m_knee[1] = 8.0f * Deg;
        p.m_arm[0] = p.m_arm[1] = -76.0f * Deg;
        p.m_elbow[0] = p.m_elbow[1] = 4.0f * Deg;
        break;
    case PoseE::BEND_SLIGHT:
        p.m_lean = 30.0f * Deg + j;
        p.m_thigh[0] = p.m_thigh[1] = 6.0f * Deg;
        p.m_knee[0] = p.m_knee[1] = 8.0f * Deg;
        p.m_arm[0] = 5.0f * Deg;
        p.m_arm[1] = 15.0f * Deg;
        p.m_elbow[0] = 60.0f * Deg;
        p.m_elbow[1] = 40.0f * Deg;
        break;
    case PoseE::ARM_UP:
        p.m_arm[1] = ( 150.0f + 20.0f * k ) * Deg;
        p.m_arm[0] = ( 20.0f + 60.0f * k ) * Deg;
        p.m_out[0] = 15.0f * Deg;
        p.m_lean = -6.0f * Deg;
        break;
    case PoseE::KICK:
        p.m_thigh[0] = ( 45.0f + 25.0f * k ) * Deg;
        p.m_knee[0] = 25.0f * Deg;
        p.m_thigh[1] = -6.0f * Deg;
        p.m_arm[0] = 25.0f * Deg;
        p.m_arm[1] = -30.0f * Deg;
        p.m_out[0] = p.m_out[1] = 30.0f * Deg;
        p.m_lean = -8.0f * Deg;
        break;
    case PoseE::THROW:
        p.m_arm[1] = ( 105.0f + 30.0f * k ) * Deg;
        p.m_arm[0] = -25.0f * Deg;
        p.m_out[0] = 25.0f * Deg;
        p.m_thigh[0] = 32.0f * Deg;
        p.m_knee[0] = 12.0f * Deg;
        p.m_thigh[1] = -14.0f * Deg;
        p.m_lean = 12.0f * Deg;
        break;
    case PoseE::SWING:
        p.m_arm[0] = p.m_arm[1] = 80.0f * Deg;
        p.m_elbow[0] = p.m_elbow[1] = 35.0f * Deg;
        p.m_thigh[0] = 10.0f * Deg;
        p.m_knee[0] = 18.0f * Deg;
        p.m_thigh[1] = 10.0f * Deg;
        p.m_knee[1] = 18.0f * Deg;
        p.m_drop = 0.06f;
        p.m_lean = 10.0f * Deg;
        break;
    case PoseE::PETANQUE:
        p.m_drop = 0.16f;
        p.m_thigh[0] = 30.0f * Deg;
        p.m_knee[0] = 40.0f * Deg;
        p.m_thigh[1] = 22.0f * Deg;
        p.m_knee[1] = 40.0f * Deg;
        p.m_lean = 34.0f * Deg;
        p.m_arm[1] = -28.0f * Deg;
        p.m_arm[0] = 20.0f * Deg;
        p.m_elbow[0] = 40.0f * Deg;
        break;
    case PoseE::TAICHI_A:
        p.m_drop = 0.14f;
        p.m_thigh[0] = 30.0f * Deg;
        p.m_knee[0] = 36.0f * Deg;
        p.m_thigh[1] = 12.0f * Deg;
        p.m_knee[1] = 40.0f * Deg;
        p.m_arm[0] = p.m_arm[1] = 62.0f * Deg;
        p.m_elbow[0] = p.m_elbow[1] = 30.0f * Deg;
        break;
    case PoseE::TAICHI_B:
        p.m_drop = 0.06f;
        p.m_thigh[0] = 55.0f * Deg;
        p.m_knee[0] = 70.0f * Deg;
        p.m_thigh[1] = 4.0f * Deg;
        p.m_knee[1] = 14.0f * Deg;
        p.m_arm[0] = 100.0f * Deg;
        p.m_arm[1] = 20.0f * Deg;
        p.m_elbow[0] = 20.0f * Deg;
        p.m_elbow[1] = 70.0f * Deg;
        p.m_out[0] = 25.0f * Deg;
        break;
    case PoseE::SKATE:
        p.m_drop = 0.16f;
        p.m_thigh[0] = p.m_thigh[1] = 34.0f * Deg;
        p.m_knee[0] = p.m_knee[1] = 48.0f * Deg;
        p.m_lean = 26.0f * Deg + j;
        p.m_arm[0] = 40.0f * Deg;
        p.m_arm[1] = 55.0f * Deg;
        p.m_elbow[0] = p.m_elbow[1] = 40.0f * Deg;
        break;
    case PoseE::SWIM:
        p.m_lean = 62.0f * Deg;
        p.m_arm[0] = 150.0f * Deg;
        p.m_arm[1] = -20.0f * Deg + 100.0f * Deg * k;
        p.m_out[0] = 20.0f * Deg;
        p.m_thigh[0] = p.m_thigh[1] = -20.0f * Deg;
        break;
    case PoseE::PUSH:
        p.m_lean = 34.0f * Deg;
        p.m_arm[0] = p.m_arm[1] = 84.0f * Deg;
        p.m_thigh[0] = 30.0f * Deg;
        p.m_knee[0] = 25.0f * Deg;
        p.m_thigh[1] = -26.0f * Deg;
        p.m_knee[1] = 5.0f * Deg;
        break;
    case PoseE::ROD:
        p.m_arm[0] = 36.0f * Deg;
        p.m_arm[1] = 46.0f * Deg;
        p.m_elbow[0] = 60.0f * Deg;
        p.m_elbow[1] = 66.0f * Deg;
        p.m_lean = -4.0f * Deg;
        break;
    case PoseE::COUNT: break;
    }
    // The hips sit where the lower of the two legs reaches the ground (thigh 0.47 m, shin and foot 0.43 m).
    float reach = 0.0f;
    for ( int side = 0; side < 2; ++side )
        reach = std::max( reach, 0.47f * std::cos( p.m_thigh[side] ) + 0.43f * std::cos( p.m_knee[side] - p.m_thigh[side] ) );
    p.m_drop = std::max( 0.0f, HipY - reach );
    return p;
}

/**
 * @brief Rotates a point about an axis along x through (y0, z0).
 * @param[in] p   the point
 * @param[in] y0  the axis's height
 * @param[in] z0  the axis's depth
 * @param[in] a   the angle (forward is positive when y is up from the axis)
 * @return the point turned
 */
Vector3 rotX( Vector3 p, float y0, float z0, float a )
{
    const float y = p.y - y0, z = p.z - z0, c = std::cos( a ), s = std::sin( a );
    return Vector3{ p.x, y0 + y * c - z * s, z0 + y * s + z * c };
}

/**
 * @brief Rotates a point about an axis along z through (x0, y0).
 * @param[in] p   the point
 * @param[in] x0  the axis's x
 * @param[in] y0  the axis's height
 * @param[in] a   the angle
 * @return the point turned
 */
Vector3 rotZ( Vector3 p, float x0, float y0, float a )
{
    const float x = p.x - x0, y = p.y - y0, c = std::cos( a ), s = std::sin( a );
    return Vector3{ x0 + x * c - y * s, y0 + x * s + y * c, p.z };
}

/**
 * @brief How much of a knee's or an elbow's bend a point of a limb takes: all of it below the joint, none above, a part
 *        close by, so that the limb turns in a soft curve and not in a corner.
 * @param[in] y      the point's height in the standing figure
 * @param[in] joint  the joint's
 * @return 0..1
 */
float jointShare( float y, float joint )
{
    const float t = clampf( ( joint + 0.045f - y ) / 0.09f, 0.0f, 1.0f );
    return t * t * ( 3.0f - 2.0f * t );
}

/**
 * @brief Where a pose takes one vertex of a standing figure.
 * @param[in] f      the pose
 * @param[in] p      the vertex
 * @param[in] limb   -1 body, 0 and 1 the legs, 2 and 3 the arms, 4 and 5 the legs under a long skirt
 * @return where it goes
 */
Vector3 poseVertex( const FigurePose &f, Vector3 p, int limb )
{
    const float hip = HipY - f.m_drop;
    if ( limb == 0 || limb == 1 || limb == 4 || limb == 5 )
    {
        const int side = limb < 4 ? limb : limb - 4;
        if ( f.m_hem > 0.0f &&
             ( std::min( f.m_thigh[0], f.m_thigh[1] ) > 0.6f || std::min( f.m_knee[0], f.m_knee[1] ) > 1.2f ) )
        {
            // Sitting, what is under the cloth is drawn in about the leg's axis: nothing of it comes through.
            const float thin = 1.0f - 0.45f * clampf( ( p.y - f.m_hem ) / 0.05f, 0.0f, 1.0f );
            const float axis = side ? 0.083f : -0.083f;
            p.x = axis + ( p.x - axis ) * thin;
            p.z *= thin;
        }
        const float knee = jointShare( p.y, KneeY );
        if ( knee > 0.0f ) p = rotX( p, KneeY, 0.0f, f.m_knee[side] * knee );
        p = rotX( p, HipY, 0.0f, -f.m_thigh[side] );
        if ( f.m_spread[side] != 0.0f )
        {
            const float sx = side ? 1.0f : -1.0f;
            p = rotZ( p, sx * 0.1f, HipY, sx * f.m_spread[side] );
        }
        p.y -= f.m_drop;
        p.z -= f.m_back;
        return p;
    }
    if ( limb == 2 || limb == 3 )
    {
        const int   side = limb - 2;
        const float sx = side ? 1.0f : -1.0f;
        const float elbow = jointShare( p.y, ElbowY );
        if ( elbow > 0.0f ) p = rotX( p, ElbowY, 0.0f, -f.m_elbow[side] * elbow );
        p = rotX( p, ShoulderY, 0.0f, -f.m_arm[side] );
        if ( f.m_out[side] != 0.0f ) p = rotZ( p, sx * 0.16f, ShoulderY, sx * f.m_out[side] );
        p = rotX( p, HipY, 0.0f, f.m_lean );
        p.y -= f.m_drop;
        p.z -= f.m_back;
        return p;
    }
    if ( p.y < HipY )
    {
        // A skirt or a robe hangs from the hips: squeezed where they sit low.
        const float   k = f.m_drop > 0.0f ? ( hip - 0.02f ) / ( HipY - 0.06f ) : 1.0f;
        const Vector3 hung = { p.x, hip + ( p.y - HipY ) * k, p.z - f.m_back };
        const bool    seated = std::min( f.m_thigh[0], f.m_thigh[1] ) > 0.6f || std::min( f.m_knee[0], f.m_knee[1] ) > 1.2f;
        // Cross-legged the cloth stays at the hips; a flat cloth lies over the knees (buildPerson).
        if ( !seated || ( std::min( f.m_spread[0], f.m_spread[1] ) > 0.6f && std::min( f.m_knee[0], f.m_knee[1] ) > 2.5f ) )
            return hung;
        // Sitting, squatting, kneeling or riding the cloth follows the legs: over the lap, then down in front of the
        // shins. Each vertex goes with the two legs' points at its height, the nearer one the more.
        // The cloth is drawn close round the pair of legs: a soft oval, round at the sides, with a shallow hollow
        // between the thighs, a little wider towards the hem. What lay outside the skirt (an apron) stays outside.
        const float low = clampf( ( HipY - p.y ) / 0.14f, 0.0f, 1.0f );
        const float radius = std::hypot( p.x, p.z / 0.8f );
        if ( radius > 1e-4f )
        {
            const float c = p.x / radius, s = p.z / 0.8f / radius;
            const float hemward = clampf( ( KneeY - p.y ) / KneeY, 0.0f, 1.0f ), outer = 0.12f * std::max( 0.0f, radius - 0.15f );
            const float wide = 0.184f + 0.04f * hemward + outer;
            float       deep = 0.122f + 0.022f * hemward + outer;
            const float x = std::copysign( std::pow( std::abs( c ), 0.8f ), c ) * wide;
            if ( s > 0.0f ) deep *= 1.0f - 0.16f * std::exp( -( x * x ) / ( 0.04f * 0.04f ) );
            p.x = lerpf( p.x, x, low );
            p.z = lerpf( p.z, std::copysign( std::pow( std::abs( s ), 0.8f ), s ) * deep, low );
        }
        const float   w = clampf( p.x / 0.17f + 0.5f, 0.0f, 1.0f );
        const Vector3 a = poseVertex( f, Vector3{ -0.083f, p.y, p.z }, 0 ), b = poseVertex( f, Vector3{ 0.083f, p.y, p.z }, 1 );
        Vector3       on = Vector3Lerp( a, b, w );
        on.x += p.x - lerpf( -0.083f, 0.083f, w );
        Vector3 q = Vector3Lerp( hung, on, clampf( ( HipY - p.y ) / 0.14f, 0.0f, 1.0f ) );
        q.y = std::max( q.y, 0.012f );
        return q;
    }
    p = rotX( p, HipY, 0.0f, f.m_lean );
    p.y -= f.m_drop;
    p.z -= f.m_back;
    return p;
}

/** @brief What a figure holds. */
enum class HoldE : uint8_t
{
    NONE,        ///< nothing
    CUP,         ///< a cup or a tea glass in the right hand
    BOWL,        ///< a bowl in both hands
    TRAY,        ///< a tray in both hands
    ROD,         ///< a fishing rod, the line in the water
    BAT_UP,      ///< a baseball bat raised behind the shoulder
    BAT_DOWN,    ///< a cricket bat, its blade down in front
    BALL,        ///< a ball in the right hand
    STAFF,       ///< a staff in the right hand, its foot on the ground
    TOOL,        ///< a pitchfork, a hoe or a rake in both hands
    CLOTH,       ///< wet cloth in both hands
    BASKET,      ///< a basket on the back
    HURLEY,      ///< a hurley or a hockey stick in both hands, its blade on the ground
    BOULE,       ///< a boule in the right hand
    KNIFE,       ///< a knife or clippers in the right hand
    SACK,        ///< a long sack over the shoulder, trailing
    PADDLE,      ///< a table tennis bat in the right hand
    MACHETE,     ///< a machete in the right hand
};

/**
 * @brief Where the hands are.
 * @param[in] f     the pose
 * @param[in] side  0 or 1
 * @return the hand's place in the figure's own coordinates
 */
Vector3 handOf( const FigurePose &f, int side )
{
    const float sx = side ? 1.0f : -1.0f;
    return poseVertex( f, Vector3{ sx * 0.205f, 0.80f, 0.064f }, 2 + side );
}

/**
 * @brief The hold's geometry, in the figure's own coordinates.
 * @param[in,out] m       where it goes
 * @param[in]     hold    what is held
 * @param[in]     f       the pose
 * @param[in]     accent  a colour for it
 */
void buildHold( MeshBuilder &m, HoldE hold, const FigurePose &f, Color accent )
{
    if ( hold == HoldE::NONE ) return;
    const Vector3 L = handOf( f, 0 ), R = handOf( f, 1 );
    const Vector3 mid = Vector3Lerp( L, R, 0.5f );
    const Color   wood = { 120, 88, 56, 255 }, steel = { 150, 154, 160, 255 }, white = { 238, 236, 228, 255 };
    auto          up = [&]( Vector3 p, float dx, float dy, float dz ) { return Vector3{ p.x + dx, p.y + dy, p.z + dz }; };
    switch ( hold )
    {
    case HoldE::CUP: m.cylinder( up( R, 0.0f, -0.04f, 0.02f ), 0.035f, 0.04f, 0.08f, 6, white ); break;
    case HoldE::BOWL:
        m.cylinder( up( mid, 0.0f, -0.05f, 0.04f ), 0.05f, 0.1f, 0.07f, 8, accent );
        m.tube( up( R, 0.0f, 0.0f, 0.05f ), up( R, 0.01f, 0.1f, 0.2f ), 0.006f, 3, wood );
        break;
    case HoldE::TRAY:
        m.box( up( mid, 0.0f, -0.02f, 0.05f ), Vector3{ 0.22f, 0.012f, 0.16f }, steel );
        m.cylinder( up( mid, 0.0f, -0.01f, 0.05f ), 0.04f, 0.05f, 0.1f, 6, accent );
        break;
    case HoldE::ROD:
    {
        const Vector3 tip = up( R, 0.0f, 1.45f, 2.3f );
        m.tube( up( R, 0.0f, -0.1f, -0.25f ), tip, 0.011f, 4, Color{ 70, 60, 46, 255 } );
        m.tube( tip, up( tip, 0.0f, -2.2f, 0.3f ), 0.003f, 3, Color{ 214, 214, 206, 255 } );
        m.blob( up( tip, 0.0f, -2.1f, 0.3f ), Vector3{ 0.03f, 0.03f, 0.03f }, Color{ 220, 50, 40, 255 }, 3, 0.0f );
        break;
    }
    case HoldE::BAT_UP: m.tube( up( R, 0.0f, -0.05f, -0.05f ), up( R, -0.1f, 0.78f, -0.3f ), 0.04f, 5, wood ); break;
    case HoldE::BAT_DOWN:
        m.tube( up( R, 0.0f, 0.04f, 0.0f ), up( R, 0.0f, -0.3f, 0.12f ), 0.022f, 4, wood );
        m.box( up( R, 0.0f, -0.55f, 0.16f ), Vector3{ 0.055f, 0.26f, 0.025f }, Color{ 214, 190, 140, 255 } );
        break;
    case HoldE::BALL: m.blob( up( R, 0.0f, 0.02f, 0.06f ), Vector3{ 0.06f, 0.06f, 0.06f }, accent, 2, 0.0f ); break;
    case HoldE::STAFF: m.tube( Vector3{ R.x + 0.04f, 0.0f, R.z + 0.12f }, up( R, 0.0f, 0.5f, 0.0f ), 0.02f, 4, wood ); break;
    case HoldE::TOOL:
        m.tube( Vector3{ mid.x, 0.02f, mid.z + 0.75f }, up( mid, 0.0f, 0.35f, -0.2f ), 0.02f, 4, wood );
        m.box( Vector3{ mid.x, 0.04f, mid.z + 0.78f }, Vector3{ 0.12f, 0.03f, 0.05f }, steel );
        break;
    case HoldE::CLOTH:
        m.blob( up( mid, 0.0f, -0.02f, 0.1f ), Vector3{ 0.16f, 0.06f, 0.12f }, accent, 5, 0.1f );
        break;
    case HoldE::BASKET:
        m.cylinder( Vector3{ 0.0f, 1.0f, -0.3f }, 0.12f, 0.2f, 0.34f, 8, Color{ 170, 128, 70, 255 } );
        m.blob( Vector3{ 0.0f, 1.36f, -0.3f }, Vector3{ 0.19f, 0.08f, 0.19f }, Color{ 90, 150, 60, 255 }, 4, 0.2f );
        m.tube( Vector3{ -0.12f, 1.4f, 0.0f }, Vector3{ -0.08f, 1.1f, -0.22f }, 0.012f, 3, wood );
        m.tube( Vector3{ 0.12f, 1.4f, 0.0f }, Vector3{ 0.08f, 1.1f, -0.22f }, 0.012f, 3, wood );
        break;
    case HoldE::HURLEY:
        m.tube( up( R, 0.0f, 0.05f, 0.0f ), Vector3{ R.x, 0.04f, R.z + 0.45f }, 0.016f, 4, wood );
        m.box( Vector3{ R.x, 0.04f, R.z + 0.5f }, Vector3{ 0.04f, 0.015f, 0.09f }, Color{ 200, 170, 120, 255 } );
        break;
    case HoldE::BOULE: m.blob( up( R, 0.0f, -0.02f, 0.05f ), Vector3{ 0.04f, 0.04f, 0.04f }, steel, 6, 0.0f ); break;
    case HoldE::KNIFE: m.box( up( R, 0.0f, 0.0f, 0.08f ), Vector3{ 0.015f, 0.015f, 0.07f }, steel ); break;
    case HoldE::SACK:
        m.tube( Vector3{ 0.2f, 1.3f, -0.08f }, Vector3{ 0.22f, 0.12f, -0.9f }, 0.09f, 5, Color{ 220, 214, 196, 255 } );
        m.blob( Vector3{ 0.22f, 0.12f, -0.9f }, Vector3{ 0.1f, 0.09f, 0.1f }, Color{ 242, 242, 236, 255 }, 7, 0.3f );
        break;
    case HoldE::PADDLE:
        m.box( up( R, 0.0f, 0.1f, 0.08f ), Vector3{ 0.085f, 0.085f, 0.008f }, Color{ 190, 40, 40, 255 } );
        m.tube( R, up( R, 0.0f, 0.1f, 0.08f ), 0.012f, 3, wood );
        break;
    case HoldE::MACHETE:
        m.box( up( R, 0.0f, -0.2f, 0.1f ), Vector3{ 0.012f, 0.28f, 0.02f }, steel );
        break;
    case HoldE::NONE: break;
    }
}

/** @brief What a person in a scene is like. */
struct Who
{
    PoseE  m_pose = PoseE::STAND;    ///< what they do
    HoldE  m_hold = HoldE::NONE;     ///< what they hold
    int    m_age = 0;                ///< 0 an adult, 1 a youth, 2 a child
    bool   m_kit = false;            ///< in sports clothes (m_top, m_bottom, m_shorts, m_head)
    Color  m_top{ 230, 230, 230, 255 };    ///< the kit's shirt
    Color  m_bottom{ 40, 50, 90, 255 };    ///< the kit's trousers or shorts
    bool   m_shorts = true;          ///< shorts rather than trousers
    HeadE  m_head = HeadE::NONE;     ///< the kit's headwear (HeadE::COUNT is not used: NONE is bare)
    bool   m_keepHead = false;       ///< keep the head of the person's own dress
    Color  m_accent{ 200, 60, 50, 255 };   ///< the colour of what is held
    float  m_lift = 0.0f;            ///< metres up from the ground (a leap, the water)
    bool   m_male = false;           ///< only a man
    bool   m_female = false;         ///< only a woman
    bool   m_old = false;            ///< grey hair
    float  m_wade = 0.0f;            ///< in the water: how far under the water's surface their feet are (m; 0: on the ground)
    bool   m_setHead = false;        ///< wear m_head (with m_accent) over their own dress
};

/**
 * @brief A key for a look (a cache of figures).
 * @param[in] l  the look
 * @return the key
 */
uint64_t lookKey( const Look &l )
{
    uint64_t k = hash64( static_cast<uint64_t>( l.m_top ) | static_cast<uint64_t>( l.m_bottom ) << 4 |
                         static_cast<uint64_t>( l.m_full ) << 8 | static_cast<uint64_t>( l.m_extras ) << 12 |
                         static_cast<uint64_t>( l.m_head ) << 20 | static_cast<uint64_t>( l.m_female ) << 31 |
                         static_cast<uint64_t>( l.m_longHair ) << 32 | static_cast<uint64_t>( l.m_child ) << 33 |
                         static_cast<uint64_t>( l.m_old ) << 34 | ( ( l.m_key >> 9 ) % 3 ) << 35 |
                         static_cast<uint64_t>( l.m_style ) << 37 | static_cast<uint64_t>( l.m_beard ) << 41 |
                         static_cast<uint64_t>( l.m_glasses ) << 44 | static_cast<uint64_t>( l.m_carry ) << 46 |
                         static_cast<uint64_t>( l.m_umbrella ) << 51 );
    for ( const Color &c : { l.m_skin, l.m_hair, l.m_topColor, l.m_bottomColor, l.m_accent, l.m_headColor, l.m_shoe } )
        k = hash64( k ^ ( static_cast<uint64_t>( c.r ) << 16 | static_cast<uint64_t>( c.g ) << 8 | c.b ) );
    return k;
}

/**
 * @brief The figure of a look, built once per thread.
 * @param[in] look    the look
 * @param[in] detail  how finely
 * @return its triangles (standing)
 */
const MeshBuilder &figureOf( const Look &look, FigureDetailE detail = FigureDetailE::BAKED )
{
    thread_local std::unordered_map<uint64_t, MeshBuilder> cache;
    const uint64_t                                         key = hash64( lookKey( look ) + static_cast<uint64_t>( detail ) );
    const auto                                             found = cache.find( key );
    if ( found != cache.end() ) return found->second;
    if ( cache.size() > 48 ) cache.clear();   // (round figures are not small)
    MeshBuilder mb;
    buildFigure( look, mb, detail );
    return cache.emplace( key, std::move( mb ) ).first->second;
}

/** @brief The place a scene is built in: the ground under a site, the people and the things it adds to. */
struct Stage
{
    const LifeSite &m_site;    ///< the ground and the country
    LifeOut        &m_out;     ///< where the scene goes
    uint64_t        m_seed;    ///< what varies
    uint64_t        m_n = 0;   ///< how many random numbers were taken
    PlayPatch       m_game;    ///< the game being laid out (its players run about at run time: Games.h)
    bool            m_playing = false;   ///< a game is being laid out: its players are recorded, not built into the mesh

    /**
     * @brief A random number 0..1 (the n-th of the scene).
     * @return it
     */
    float rnd() { return hashFloat( m_seed, ++m_n ); }

    /**
     * @brief A random number in a range.
     * @param[in] a  the least
     * @param[in] b  the greatest
     * @return it
     */
    float range( float a, float b ) { return a + ( b - a ) * rnd(); }

    /**
     * @brief A point on the ground of the scene, lifted.
     * @param[in] u  metres along the road from the anchor
     * @param[in] v  metres away from it
     * @param[in] h  lift
     * @return the point (chunk coordinates)
     */
    Vector3 pt( float u, float v, float h = 0.0f ) const
    {
        Vector3 p = m_site.m_ground( u, v );
        p.y += h;
        return p;
    }

    /**
     * @brief A point in the water: at a depth under its surface.
     * @param[in] u     along the road
     * @param[in] v     away from it
     * @param[in] drop  metres under the surface
     * @return the point (without water: on the ground)
     */
    Vector3 ptWater( float u, float v, float drop ) const
    {
        Vector3 p = m_site.m_ground( u, v );
        if ( m_site.m_waterY > -1e8f ) p.y = m_site.m_waterY - drop;
        return p;
    }

    /**
     * @brief The yaw that makes a model face a direction of the scene.
     * @param[in] theta  0 along the road, a quarter turn away from the road
     * @return the yaw
     */
    float yaw( float theta ) const
    {
        const Vector3 d = Vector3Add( Vector3Scale( m_site.m_forward, std::cos( theta ) ),
                                      Vector3Scale( m_site.m_outward, std::sin( theta ) ) );
        return std::atan2( -d.x, d.z );
    }

    /**
     * @brief Sets a model of the things on the ground.
     * @param[in] proto  the model (its +z is where it faces)
     * @param[in] u      along the road
     * @param[in] v      away from it
     * @param[in] theta  the way it faces (yaw())
     * @param[in] scale  its size
     * @param[in] lift   metres up
     */
    void put( const MeshBuilder &proto, float u, float v, float theta, float scale = 1.0f, float lift = 0.0f )
    {
        m_out.m_things->append( proto, pt( u, v, lift ), yaw( theta ), scale );
    }

    /**
     * @brief Sets a model of the people's mesh (what a person holds, a ball).
     * @param[in] proto  the model
     * @param[in] u      along the road
     * @param[in] v      away from it
     * @param[in] theta  the way it faces
     * @param[in] scale  its size
     * @param[in] lift   metres up
     */
    void putPeople( const MeshBuilder &proto, float u, float v, float theta, float scale = 1.0f, float lift = 0.0f )
    {
        m_out.m_people->append( proto, pt( u, v, lift ), yaw( theta ), scale );
    }

    /**
     * @brief A flat patch of ground colour (a pitch, a court, a paddy): quads every few metres that follow the ground.
     * @param[in] u0    the first corner's u
     * @param[in] v0    its v
     * @param[in] u1    the opposite corner's u
     * @param[in] v1    its v
     * @param[in] col   the colour
     * @param[in] lift  metres over the ground
     * @param[in] mat   its material
     */
    void patch( float u0, float v0, float u1, float v1, Color col, float lift, Mat mat = {} )
    {
        const int nu = std::max( 1, static_cast<int>( std::ceil( std::abs( u1 - u0 ) / 4.0f ) ) );
        const int nv = std::max( 1, static_cast<int>( std::ceil( std::abs( v1 - v0 ) / 4.0f ) ) );
        for ( int i = 0; i < nu; ++i )
            for ( int k = 0; k < nv; ++k )
            {
                const float a0 = lerpf( u0, u1, static_cast<float>( i ) / static_cast<float>( nu ) ),
                            a1 = lerpf( u0, u1, static_cast<float>( i + 1 ) / static_cast<float>( nu ) ),
                            b0 = lerpf( v0, v1, static_cast<float>( k ) / static_cast<float>( nv ) ),
                            b1 = lerpf( v0, v1, static_cast<float>( k + 1 ) / static_cast<float>( nv ) );
                m_out.m_things->quad( pt( a0, b0, lift ), pt( a1, b0, lift ), pt( a1, b1, lift ), pt( a0, b1, lift ), col, mat );
            }
    }

    /**
     * @brief A thin line on the ground (a boundary, a bund), following it.
     * @param[in] u0     where it starts
     * @param[in] v0     its v
     * @param[in] u1     where it ends
     * @param[in] v1     its v
     * @param[in] width  metres
     * @param[in] col    the colour
     * @param[in] lift   metres over the ground
     */
    void line( float u0, float v0, float u1, float v1, float width, Color col, float lift )
    {
        const float len = std::max( 0.01f, std::sqrt( ( u1 - u0 ) * ( u1 - u0 ) + ( v1 - v0 ) * ( v1 - v0 ) ) );
        const float du = ( u1 - u0 ) / len, dv = ( v1 - v0 ) / len;   // along the line
        const int   n = std::max( 1, static_cast<int>( std::ceil( len / 3.0f ) ) );
        for ( int i = 0; i < n; ++i )
        {
            const float a = len * static_cast<float>( i ) / static_cast<float>( n ),
                        b = len * static_cast<float>( i + 1 ) / static_cast<float>( n );
            const float hw = width * 0.5f;
            m_out.m_things->quad( pt( u0 + du * a - dv * hw, v0 + dv * a + du * hw, lift ),
                                  pt( u0 + du * b - dv * hw, v0 + dv * b + du * hw, lift ),
                                  pt( u0 + du * b + dv * hw, v0 + dv * b - du * hw, lift ),
                                  pt( u0 + du * a + dv * hw, v0 + dv * a - du * hw, lift ), col );
        }
    }

    /**
     * @brief Puts a person in the scene.
     * @param[in] u      along the road
     * @param[in] v      away from it
     * @param[in] theta  the way they face
     * @param[in] w      what they are like and do
     * @param[in] play   he is one who runs about at run time (a game's player): only his look and where he starts are kept,
     *                   if the scene lays out a game's patch
     * @return false if the chunk has all the people it may have
     */
    bool person( float u, float v, float theta, const Who &w, bool play = false );

    /**
     * @brief Begins a game's patch: from now on the people put in with play = true are recorded for the run time
     *        (where the chunk's baker gives no room for games, they stand as statues as before).
     * @param[in] kind  the game
     * @param[in] u0    the patch's first corner along the road
     * @param[in] v0    and away from it
     * @param[in] u1    the opposite corner
     * @param[in] v1    and away from the road
     */
    void beginGame( PlayKindE kind, float u0, float v0, float u1, float v1 )
    {
        m_playing = m_out.m_games != nullptr;
        m_game = PlayPatch{};
        m_game.m_kind = kind;
        m_game.m_seed = m_seed;
        m_game.m_field = PlayField{ static_cast<double>( u0 ), static_cast<double>( u1 ), v0, v1 };
    }

    /**
     * @brief Keeps the last recorded player to a part of the patch (takraw: his side of the net).
     * @param[in] u0  the part's first corner along the road
     * @param[in] v0  and away from it
     * @param[in] u1  the opposite corner
     * @param[in] v1  and away from the road
     */
    void zoneLast( float u0, float v0, float u1, float v1 )
    {
        if ( !m_playing || m_game.m_players.empty() ) return;
        PlayerSpec &p = m_game.m_players.back();
        p.m_zoned = true;
        p.m_zone = PlayField{ static_cast<double>( u0 ), static_cast<double>( u1 ), v0, v1 };
    }

    /**
     * @brief Ends the game's patch: it goes to the chunk's list of games.
     */
    void endGame()
    {
        if ( m_playing && !m_game.m_players.empty() ) m_out.m_games->push_back( m_game );
        m_playing = false;
    }
};

bool Stage::person( float u, float v, float theta, const Who &w, bool play )
{
    if ( m_out.m_peopleCount >= m_out.m_cap ) return false;
    const uint64_t id = hash64( m_seed * 31 + ++m_n );
    LookContext    lc;
    lc.m_fleet = m_site.m_ctx.m_fleet;
    lc.m_country = m_site.m_ctx.m_country;
    lc.m_region = m_site.m_ctx.m_region;
    lc.m_place = m_site.m_ctx.m_is.m_key;
    lc.m_winter = m_site.m_ctx.m_winter;
    lc.m_rural = true;
    Look look = pickLook( lc, id );
    for ( int tries = 0; tries < 4 && ( ( w.m_male && look.m_female ) || ( w.m_female && !look.m_female ) ); ++tries )
        look = pickLook( lc, hash64( id + static_cast<uint64_t>( tries ) + 1 ) );
    look.m_carry = CarryE::NONE;
    look.m_umbrella = false;
    if ( w.m_kit )
    {
        look.m_full = FullE::NONE;
        look.m_top = m_site.m_ctx.m_winter ? TopE::JACKET : TopE::TSHIRT;
        look.m_bottom = w.m_shorts && !m_site.m_ctx.m_winter ? BottomE::SHORTS : BottomE::TROUSERS;
        look.m_extras = 0;
        look.m_topColor = w.m_top;
        look.m_bottomColor = w.m_bottom;
        look.m_head = w.m_head;
        look.m_headColor = w.m_accent;
        look.m_traditional = false;
    }
    if ( w.m_setHead )
    {
        look.m_head = w.m_head;
        look.m_headColor = w.m_accent;
    }
    if ( w.m_old )
    {
        look.m_hair = Color{ 188, 188, 190, 255 };
        look.m_old = true;
    }
    look.m_child = w.m_age == 2;
    // Looser, longer clothes do not sit on a stool or bend in a field as a bare figure does: nothing to do, the pose
    // squeezes a skirt or a robe where the hips sit low.
    const float k = rnd();
    const float scale = w.m_age == 2 ? range( 0.66f, 0.8f ) : w.m_age == 1 ? range( 0.88f, 0.96f ) : range( 0.95f, 1.04f );
    if ( play && m_playing && m_game.m_players.size() < PlayPerGame )
    {
        // He will run about: only his look and where he starts are kept.
        PlayerSpec spec;
        spec.m_look = look;
        spec.m_look.m_key = lookKey( look );
        spec.m_scale = scale;
        spec.m_s = static_cast<double>( u );
        spec.m_x = v;
        spec.m_yaw = theta;
        m_game.m_players.push_back( spec );
        ++m_out.m_peopleCount;
        return true;
    }
    const FigurePose fp = poseOf( w.m_pose, k );
    auto             move = [&fp]( Vector3 p, int limb, float ) { return poseVertex( fp, p, limb ); };
    Vector3          at = pt( u, v, w.m_lift );
    if ( w.m_wade > 0.0f && m_site.m_waterY > -1e8f ) at.y = m_site.m_waterY - w.m_wade;
    // Beside the road people are seen as close as what drives; farther out a lighter figure does.
    const FigureDetailE seen = m_site.m_fromRoad + v > 9.0f ? FigureDetailE::MIDDLE : FigureDetailE::BAKED;
    m_out.m_people->appendPosed( figureOf( look, seen ), move, at, yaw( theta ), scale );
    if ( w.m_hold != HoldE::NONE )
    {
        MeshBuilder holds;
        buildHold( holds, w.m_hold, fp, w.m_accent );
        m_out.m_people->append( holds, at, yaw( theta ), scale );
    }
    ++m_out.m_peopleCount;
    return true;
}

/**
 * @brief A colour.
 * @param[in] r  red
 * @param[in] g  green
 * @param[in] b  blue
 * @return it
 */
Color rgb( int r, int g, int b )
{
    return Color{ static_cast<unsigned char>( r ), static_cast<unsigned char>( g ), static_cast<unsigned char>( b ), 255 };
}

/**
 * @brief A colour from a short list by a number.
 * @param[in] list  the colours
 * @param[in] n     the number
 * @return one of them
 */
template <size_t N>
Color pick( const Color ( &list )[N], uint64_t n )
{
    return list[n % N];
}

const Color Paints[] = { { 200, 60, 50, 255 },  { 50, 90, 170, 255 },  { 230, 190, 50, 255 }, { 60, 140, 80, 255 },
                         { 230, 120, 40, 255 }, { 120, 70, 150, 255 }, { 40, 150, 170, 255 }, { 220, 220, 214, 255 } };   ///< bright paints

/**
 * @brief A chair facing +z, its seat 0.45 m up, the sitter's hips over its middle.
 * @param[in] c  its colour
 * @return the model
 */
MeshBuilder chairProto( Color c )
{
    MeshBuilder m;
    m.box( Vector3{ 0.0f, 0.375f, 0.02f }, Vector3{ 0.21f, 0.022f, 0.22f }, c );
    m.box( Vector3{ 0.0f, 0.65f, -0.2f }, Vector3{ 0.2f, 0.26f, 0.018f }, scaleColor( c, 0.9f ) );
    for ( float sx : { -1.0f, 1.0f } )
        for ( float sz : { -1.0f, 1.0f } )
            m.tube( Vector3{ sx * 0.18f, 0.0f, 0.02f + sz * 0.19f }, Vector3{ sx * 0.18f, 0.37f, 0.02f + sz * 0.19f }, 0.014f, 4,
                    scaleColor( c, 0.7f ) );
    return m;
}

/**
 * @brief A round cafe table with a cup or two on it.
 * @param[in] top    the top's colour
 * @param[in] cups   cups on it
 * @param[in] shade  a parasol over it, in this colour (alpha 0: none)
 * @return the model
 */
MeshBuilder tableProto( Color top, int cups, Color shade )
{
    MeshBuilder m;
    m.cylinder( Vector3{ 0.0f, 0.66f, 0.0f }, 0.4f, 0.4f, 0.03f, 10, top );
    m.tube( Vector3{ 0.0f, 0.0f, 0.0f }, Vector3{ 0.0f, 0.66f, 0.0f }, 0.025f, 4, Color{ 60, 60, 64, 255 } );
    m.cylinder( Vector3{ 0.0f, 0.0f, 0.0f }, 0.2f, 0.18f, 0.025f, 8, Color{ 60, 60, 64, 255 } );
    for ( int i = 0; i < cups; ++i )
    {
        const float a = Tau * static_cast<float>( i ) / static_cast<float>( std::max( 1, cups ) ) + 0.7f;
        m.cylinder( Vector3{ std::cos( a ) * 0.22f, 0.69f, std::sin( a ) * 0.22f }, 0.035f, 0.04f, 0.07f, 6, rgb( 236, 234, 226 ) );
    }
    if ( shade.a )
    {
        m.tube( Vector3{ 0.0f, 0.0f, -0.5f }, Vector3{ 0.0f, 2.3f, -0.5f }, 0.025f, 4, Color{ 70, 60, 50, 255 } );
        m.cylinder( Vector3{ 0.0f, 2.05f, -0.5f }, 0.8f, 0.05f, 0.3f, 8, shade );
    }
    return m;
}

/**
 * @brief A low plastic stool.
 * @param[in] c  its colour
 * @return the model (the seat 0.3 m up)
 */
MeshBuilder stoolProto( Color c )
{
    MeshBuilder m;
    m.cylinder( Vector3{ 0.0f, 0.0f, 0.0f }, 0.17f, 0.15f, 0.29f, 8, c );
    m.cylinder( Vector3{ 0.0f, 0.28f, 0.0f }, 0.18f, 0.18f, 0.03f, 8, scaleColor( c, 1.1f ) );
    return m;
}

/**
 * @brief A low round table with bowls.
 * @param[in] c      its colour
 * @param[in] bowls  bowls on it
 * @return the model
 */
MeshBuilder lowTableProto( Color c, int bowls )
{
    MeshBuilder m;
    m.cylinder( Vector3{ 0.0f, 0.4f, 0.0f }, 0.34f, 0.34f, 0.03f, 8, c );
    for ( int i = 0; i < 3; ++i )
    {
        const float a = Tau * static_cast<float>( i ) / 3.0f;
        m.tube( Vector3{ std::cos( a ) * 0.25f, 0.0f, std::sin( a ) * 0.25f }, Vector3{ std::cos( a ) * 0.22f, 0.4f, std::sin( a ) * 0.22f },
                0.015f, 4, scaleColor( c, 0.7f ) );
    }
    for ( int i = 0; i < bowls; ++i )
    {
        const float a = Tau * static_cast<float>( i ) / static_cast<float>( std::max( 1, bowls ) ) + 0.4f;
        m.cylinder( Vector3{ std::cos( a ) * 0.17f, 0.43f, std::sin( a ) * 0.17f }, 0.05f, 0.075f, 0.05f, 6, rgb( 240, 238, 230 ) );
    }
    return m;
}

/**
 * @brief A park bench facing +z, 1.6 m long, the seat 0.45 m up.
 * @param[in] c  its colour
 * @return the model
 */
MeshBuilder benchProto( Color c )
{
    MeshBuilder m;
    m.box( Vector3{ 0.0f, 0.375f, 0.0f }, Vector3{ 0.82f, 0.025f, 0.2f }, c );
    m.box( Vector3{ 0.0f, 0.68f, -0.19f }, Vector3{ 0.82f, 0.16f, 0.02f }, c );
    for ( float sx : { -0.7f, 0.7f } )
    {
        m.box( Vector3{ sx, 0.18f, 0.0f }, Vector3{ 0.04f, 0.18f, 0.17f }, Color{ 56, 56, 60, 255 } );
        m.box( Vector3{ sx, 0.52f, -0.19f }, Vector3{ 0.04f, 0.3f, 0.02f }, Color{ 56, 56, 60, 255 } );
    }
    return m;
}

/**
 * @brief A bus shelter, open to +z: posts, a roof, a glass back, a bench and a stop sign on a pole beside it.
 * @param[in] sign  the sign's colour
 * @return the model (3 m wide, 1.6 m deep)
 */
MeshBuilder shelterProto( Color sign )
{
    MeshBuilder m;
    const Color steel = { 80, 84, 90, 255 };
    for ( float sx : { -1.45f, 1.45f } )
        for ( float sz : { -0.7f, 0.7f } ) m.tube( Vector3{ sx, 0.0f, sz }, Vector3{ sx, 2.45f, sz }, 0.035f, 4, steel );
    m.box( Vector3{ 0.0f, 2.5f, 0.0f }, Vector3{ 1.6f, 0.05f, 0.9f }, rgb( 150, 154, 160 ) );
    m.box( Vector3{ 0.0f, 1.3f, -0.7f }, Vector3{ 1.45f, 1.1f, 0.012f }, Color{ 170, 200, 210, 255 }, Mat{ 0.0f, 0.5f } );
    for ( float sx : { -1.45f, 1.45f } )
        m.box( Vector3{ sx, 1.3f, 0.0f }, Vector3{ 0.012f, 1.1f, 0.7f }, Color{ 170, 200, 210, 255 }, Mat{ 0.0f, 0.5f } );
    m.box( Vector3{ 0.0f, 0.375f, -0.5f }, Vector3{ 1.0f, 0.025f, 0.17f }, rgb( 120, 100, 70 ) );
    m.tube( Vector3{ 1.9f, 0.0f, 0.0f }, Vector3{ 1.9f, 2.9f, 0.0f }, 0.04f, 4, steel );
    m.cylinder( Vector3{ 1.9f, 2.5f, 0.05f }, 0.28f, 0.28f, 0.03f, 10, sign );
    return m;
}

/**
 * @brief A football goal, its mouth towards +z: 5 m wide, 2.1 m high.
 * @return the model
 */
MeshBuilder goalProto()
{
    MeshBuilder m;
    const Color white = { 240, 240, 236, 255 };
    for ( float sx : { -2.4f, 2.4f } )
    {
        m.tube( Vector3{ sx, 0.0f, 0.0f }, Vector3{ sx, 2.1f, 0.0f }, 0.06f, 5, white );
        m.tube( Vector3{ sx, 2.1f, 0.0f }, Vector3{ sx, 1.2f, -1.2f }, 0.03f, 4, white );
        m.tube( Vector3{ sx, 0.0f, 0.0f }, Vector3{ sx, 0.0f, -1.2f }, 0.025f, 4, white );
    }
    m.tube( Vector3{ -2.4f, 2.1f, 0.0f }, Vector3{ 2.4f, 2.1f, 0.0f }, 0.06f, 5, white );
    m.tube( Vector3{ -2.4f, 1.2f, -1.2f }, Vector3{ 2.4f, 1.2f, -1.2f }, 0.025f, 4, white );
    return m;
}

/**
 * @brief A set of cricket stumps with their bails, facing +z.
 * @return the model
 */
MeshBuilder stumpsProto()
{
    MeshBuilder m;
    for ( float sx : { -0.1f, 0.0f, 0.1f } ) m.tube( Vector3{ sx, 0.0f, 0.0f }, Vector3{ sx, 0.71f, 0.0f }, 0.018f, 4, Color{ 220, 200, 150, 255 } );
    m.box( Vector3{ -0.05f, 0.725f, 0.0f }, Vector3{ 0.05f, 0.012f, 0.012f }, Color{ 240, 230, 200, 255 } );
    m.box( Vector3{ 0.05f, 0.725f, 0.0f }, Vector3{ 0.05f, 0.012f, 0.012f }, Color{ 240, 230, 200, 255 } );
    return m;
}

/**
 * @brief A basketball hoop on its pole, the hoop towards +z.
 * @return the model
 */
MeshBuilder hoopProto()
{
    MeshBuilder m;
    m.tube( Vector3{ 0.0f, 0.0f, -0.9f }, Vector3{ 0.0f, 3.5f, -0.9f }, 0.07f, 6, Color{ 90, 94, 100, 255 } );
    m.tube( Vector3{ 0.0f, 3.4f, -0.9f }, Vector3{ 0.0f, 3.3f, 0.0f }, 0.04f, 4, Color{ 90, 94, 100, 255 } );
    m.box( Vector3{ 0.0f, 3.55f, 0.0f }, Vector3{ 0.9f, 0.55f, 0.02f }, Color{ 240, 240, 240, 255 } );
    for ( int i = 0; i < 8; ++i )
    {
        const float a0 = Tau * static_cast<float>( i ) / 8.0f, a1 = Tau * static_cast<float>( i + 1 ) / 8.0f;
        m.tube( Vector3{ std::cos( a0 ) * 0.23f, 3.05f, 0.25f + std::sin( a0 ) * 0.23f },
                Vector3{ std::cos( a1 ) * 0.23f, 3.05f, 0.25f + std::sin( a1 ) * 0.23f }, 0.012f, 3, Color{ 220, 90, 30, 255 } );
    }
    return m;
}

/**
 * @brief A net on two posts across a court, its length along x.
 * @param[in] width  its length (m)
 * @param[in] height the top's height (m)
 * @return the model
 */
MeshBuilder netProto( float width, float height )
{
    MeshBuilder m;
    for ( float sx : { -0.5f, 0.5f } ) m.tube( Vector3{ sx * width, 0.0f, 0.0f }, Vector3{ sx * width, height + 0.1f, 0.0f }, 0.04f, 4, Color{ 90, 94, 100, 255 } );
    m.box( Vector3{ 0.0f, height - 0.03f, 0.0f }, Vector3{ width * 0.5f, 0.03f, 0.01f }, Color{ 240, 240, 240, 255 } );
    m.box( Vector3{ 0.0f, height - 0.35f, 0.0f }, Vector3{ width * 0.5f, 0.3f, 0.004f }, Color{ 56, 58, 62, 255 } );
    return m;
}

/**
 * @brief A kite standing in a vertical plane, its face towards +z, with a tail.
 * @param[in] c  its colour
 * @param[in] d  its second colour
 * @return the model
 */
MeshBuilder kiteProto( Color c, Color d )
{
    MeshBuilder m;
    const Vector3 top{ 0.0f, 0.6f, 0.0f }, bot{ 0.0f, -0.6f, 0.0f }, l{ -0.42f, 0.0f, 0.0f }, r{ 0.42f, 0.0f, 0.0f };
    m.tri( top, l, r, c );
    m.tri( bot, r, l, d );
    for ( int i = 0; i < 6; ++i )
        m.box( Vector3{ 0.08f * std::sin( static_cast<float>( i ) * 1.3f ), -0.75f - 0.28f * static_cast<float>( i ), 0.0f },
               Vector3{ 0.07f, 0.05f, 0.006f }, i % 2 ? c : d );
    return m;
}

/**
 * @brief A concrete table tennis table, its length along z.
 * @return the model
 */
MeshBuilder pingProto()
{
    MeshBuilder m;
    const Color slab = { 150, 152, 150, 255 };
    m.box( Vector3{ 0.0f, 0.74f, 0.0f }, Vector3{ 0.76f, 0.04f, 1.37f }, slab );
    for ( float sz : { -1.1f, 1.1f } ) m.box( Vector3{ 0.0f, 0.36f, sz }, Vector3{ 0.5f, 0.36f, 0.05f }, slab );
    m.box( Vector3{ 0.0f, 0.82f, 0.0f }, Vector3{ 0.78f, 0.075f, 0.008f }, Color{ 70, 70, 74, 255 } );
    return m;
}

/**
 * @brief The posts of a hurling or Gaelic football pitch, two uprights with a bar low between them, facing +z.
 * @return the model
 */
MeshBuilder postsProto()
{
    MeshBuilder m;
    const Color white = { 242, 242, 238, 255 };
    for ( float sx : { -3.5f, 3.5f } ) m.tube( Vector3{ sx, 0.0f, 0.0f }, Vector3{ sx, 7.0f, 0.0f }, 0.07f, 5, white );
    m.tube( Vector3{ -3.5f, 2.5f, 0.0f }, Vector3{ 3.5f, 2.5f, 0.0f }, 0.06f, 5, white );
    return m;
}

/**
 * @brief A small ice hockey goal, its mouth towards +z.
 * @return the model
 */
MeshBuilder rinkGoalProto()
{
    MeshBuilder m;
    const Color red = { 200, 40, 36, 255 };
    for ( float sx : { -0.95f, 0.95f } )
    {
        m.tube( Vector3{ sx, 0.0f, 0.0f }, Vector3{ sx, 1.2f, 0.0f }, 0.03f, 4, red );
        m.tube( Vector3{ sx, 1.2f, 0.0f }, Vector3{ sx, 0.2f, -0.7f }, 0.02f, 4, red );
    }
    m.tube( Vector3{ -0.95f, 1.2f, 0.0f }, Vector3{ 0.95f, 1.2f, 0.0f }, 0.03f, 4, red );
    m.box( Vector3{ 0.0f, 0.6f, -0.35f }, Vector3{ 0.9f, 0.55f, 0.01f }, Color{ 60, 62, 68, 255 } );
    return m;
}

/**
 * @brief A small boat on the shore, its bow towards +z.
 * @param[in] hull  the hull's colour
 * @return the model (4.2 m long)
 */
MeshBuilder boatProto( Color hull )
{
    MeshBuilder m;
    m.taperedBox( Vector3{ 0.0f, 0.12f, -0.2f }, Vector2{ 0.55f, 1.7f }, Vector3{ 0.0f, 0.7f, -0.2f }, Vector2{ 0.7f, 1.9f }, hull );
    m.tri( Vector3{ -0.55f, 0.12f, 1.5f }, Vector3{ 0.55f, 0.12f, 1.5f }, Vector3{ 0.0f, 0.12f, 2.2f }, scaleColor( hull, 0.8f ) );
    m.tri( Vector3{ -0.7f, 0.7f, 1.7f }, Vector3{ 0.7f, 0.7f, 1.7f }, Vector3{ 0.0f, 0.8f, 2.3f }, hull );
    m.quad( Vector3{ -0.7f, 0.7f, 1.7f }, Vector3{ 0.7f, 0.7f, 1.7f }, Vector3{ 0.55f, 0.12f, 1.5f }, Vector3{ -0.55f, 0.12f, 1.5f }, scaleColor( hull, 0.9f ) );
    m.box( Vector3{ 0.0f, 0.72f, 0.3f }, Vector3{ 0.55f, 0.02f, 0.12f }, rgb( 150, 116, 74 ) );
    m.tube( Vector3{ -0.5f, 0.9f, -0.2f }, Vector3{ -1.3f, 0.5f, 0.6f }, 0.02f, 4, rgb( 140, 106, 70 ) );
    return m;
}

/**
 * @brief A hen, facing +z.
 * @param[in] c     her colour
 * @param[in] peck  head down
 * @return the model
 */
MeshBuilder henProto( Color c, bool peck )
{
    AnimalSpec hen;
    hen.m_kind = "hen";
    hen.m_pose = peck ? AnimalPoseE::GRAZE : AnimalPoseE::STAND;
    hen.m_coat = c;
    MeshBuilder m;
    buildAnimal( m, hen );
    return m;
}

/**
 * @brief A dog, facing +z.
 * @param[in] c      its coat
 * @param[in] lying  lying down, the head on its paws
 * @return the model
 */
MeshBuilder dogProto( Color c, bool lying )
{
    AnimalSpec dog;
    dog.m_kind = "dog";
    dog.m_pose = lying ? AnimalPoseE::LIE : AnimalPoseE::STAND;
    dog.m_coat = c;
    dog.m_scale = 0.9f;
    dog.m_budget = 380;   // one of them is led by a person, whose triangles are counted
    MeshBuilder m;
    buildAnimal( m, dog );
    return m;
}

/**
 * @brief A stork's nest on a roof's ridge with a stork standing on it.
 * @param[in] seed  what varies
 * @return the model (the ridge at the origin)
 */
MeshBuilder nestProto( uint64_t seed )
{
    MeshBuilder m;
    m.cylinder( Vector3{ 0.0f, -0.05f, 0.0f }, 0.75f, 0.6f, 0.45f, 8, rgb( 112, 84, 56 ) );
    m.cylinder( Vector3{ 0.0f, 0.38f, 0.0f }, 0.62f, 0.5f, 0.1f, 8, rgb( 138, 108, 70 ) );
    AnimalSpec stork;
    stork.m_kind = "stork";
    stork.m_pos = Vector3{ 0.0f, 0.43f, 0.0f };
    stork.m_key = seed;
    buildAnimal( m, stork );
    return m;
}

/**
 * @brief A big parasol on a pole, standing on the ground.
 * @param[in] c  the cloth
 * @return the model
 */
MeshBuilder parasolProto( Color c )
{
    MeshBuilder m;
    m.tube( Vector3{ 0.0f, 0.0f, 0.0f }, Vector3{ 0.0f, 2.2f, 0.0f }, 0.025f, 4, rgb( 80, 70, 60 ) );
    m.cylinder( Vector3{ 0.0f, 1.9f, 0.0f }, 1.3f, 0.05f, 0.32f, 8, c );
    return m;
}

/**
 * @brief A street food cart facing +z.
 * @param[in] c  its colour
 * @return the model
 */
MeshBuilder cartProto( Color c )
{
    MeshBuilder m;
    m.box( Vector3{ 0.0f, 0.8f, 0.0f }, Vector3{ 0.6f, 0.35f, 0.42f }, c );
    m.box( Vector3{ 0.0f, 1.17f, 0.0f }, Vector3{ 0.64f, 0.025f, 0.46f }, rgb( 190, 192, 196 ) );
    m.cylinder( Vector3{ -0.2f, 1.2f, 0.0f }, 0.2f, 0.18f, 0.2f, 8, rgb( 180, 182, 188 ) );
    for ( float sx : { -0.5f, 0.5f } ) m.tube( Vector3{ sx, 0.0f, 0.0f }, Vector3{ sx, 0.45f, 0.0f }, 0.05f, 6, rgb( 40, 40, 44 ) );
    m.tube( Vector3{ 0.45f, 1.17f, -0.3f }, Vector3{ 0.45f, 2.3f, -0.3f }, 0.02f, 4, rgb( 70, 70, 74 ) );
    m.cylinder( Vector3{ 0.45f, 2.05f, -0.3f }, 1.0f, 0.05f, 0.25f, 8, scaleColor( c, 1.2f ) );
    return m;
}

/**
 * @brief A cut of a row of crop, its length along z.
 * @param[in] len     its length (m)
 * @param[in] half    half its width (m)
 * @param[in] height  its height (m)
 * @param[in] side    the colour of its sides
 * @param[in] top     the colour of its top
 * @return the model
 */
MeshBuilder rowProto( float len, float half, float height, Color side, Color top )
{
    MeshBuilder m;
    m.taperedBox( Vector3{ 0.0f, 0.0f, 0.0f }, Vector2{ half, len * 0.5f }, Vector3{ 0.0f, height, 0.0f },
                  Vector2{ half * 0.78f, len * 0.5f }, side, Mat{}, false );
    m.quad( Vector3{ -half * 0.78f, height, -len * 0.5f }, Vector3{ half * 0.78f, height, -len * 0.5f },
            Vector3{ half * 0.78f, height, len * 0.5f }, Vector3{ -half * 0.78f, height, len * 0.5f }, top );
    return m;
}

/**
 * @brief A cut of a row of vines on posts and wire, its length along z.
 * @param[in] len   its length (m)
 * @param[in] leaf  the leaves' colour
 * @return the model
 */
MeshBuilder vineProto( float len, Color leaf )
{
    MeshBuilder m;
    const Color wood = { 100, 80, 58, 255 };
    for ( float sz : { -0.5f, 0.5f } ) m.tube( Vector3{ 0.0f, 0.0f, sz * len }, Vector3{ 0.0f, 1.9f, sz * len }, 0.04f, 4, wood );
    m.tube( Vector3{ 0.0f, 1.6f, -len * 0.5f }, Vector3{ 0.0f, 1.6f, len * 0.5f }, 0.008f, 3, rgb( 150, 150, 150 ) );
    m.taperedBox( Vector3{ 0.0f, 0.45f, 0.0f }, Vector2{ 0.32f, len * 0.5f }, Vector3{ 0.0f, 1.85f, 0.0f }, Vector2{ 0.22f, len * 0.5f },
                  leaf, Mat{}, true );
    return m;
}

/**
 * @brief A crate of grapes.
 * @param[in] grapes  the grapes' colour
 * @return the model
 */
MeshBuilder crateProto( Color grapes )
{
    MeshBuilder m;
    m.box( Vector3{ 0.0f, 0.12f, 0.0f }, Vector3{ 0.3f, 0.12f, 0.2f }, rgb( 170, 130, 80 ) );
    m.blob( Vector3{ 0.0f, 0.26f, 0.0f }, Vector3{ 0.27f, 0.08f, 0.17f }, grapes, 8, 0.3f );
    return m;
}

/**
 * @brief A haycock: a cone of hay.
 * @return the model
 */
MeshBuilder cockProto()
{
    MeshBuilder m;
    m.cylinder( Vector3{ 0.0f, 0.0f, 0.0f }, 1.0f, 0.12f, 1.6f, 8, rgb( 206, 184, 104 ) );
    return m;
}

/**
 * @brief A stack of cut cane lying in bundles.
 * @return the model
 */
MeshBuilder caneStackProto()
{
    MeshBuilder m;
    for ( int i = 0; i < 6; ++i )
        m.tube( Vector3{ -0.9f + 0.18f * static_cast<float>( i % 3 ), 0.1f + 0.14f * static_cast<float>( i / 3 ), -1.2f },
                Vector3{ -0.9f + 0.18f * static_cast<float>( i % 3 ), 0.1f + 0.14f * static_cast<float>( i / 3 ), 1.2f }, 0.07f, 5,
                rgb( 160, 150, 70 ) );
    return m;
}

/**
 * @brief A block of cotton plants with open bolls, its length along z.
 * @param[in] len  its length
 * @return the model
 */
MeshBuilder cottonProto( float len )
{
    MeshBuilder m;
    m.taperedBox( Vector3{ 0.0f, 0.0f, 0.0f }, Vector2{ 0.4f, len * 0.5f }, Vector3{ 0.0f, 0.95f, 0.0f }, Vector2{ 0.34f, len * 0.5f },
                  rgb( 70, 100, 50 ), Mat{}, true );
    for ( int i = 0; i < 9; ++i )
    {
        const float z = ( static_cast<float>( i ) / 8.0f - 0.5f ) * len * 0.9f;
        m.blob( Vector3{ ( i % 2 ? 0.2f : -0.2f ), 0.9f, z }, Vector3{ 0.1f, 0.07f, 0.1f }, rgb( 246, 246, 240 ), static_cast<unsigned>( i ), 0.3f );
    }
    return m;
}

/**
 * @brief A cotton module, a big loaf of cotton under a cover.
 * @return the model
 */
MeshBuilder moduleProto()
{
    MeshBuilder m;
    m.box( Vector3{ 0.0f, 1.3f, 0.0f }, Vector3{ 1.2f, 1.3f, 4.5f }, rgb( 226, 214, 170 ) );
    m.box( Vector3{ 0.0f, 2.7f, 0.0f }, Vector3{ 1.1f, 0.12f, 4.4f }, rgb( 236, 232, 214 ) );
    return m;
}

/**
 * @brief A cow, a sheep or another animal of the models.
 * @param[in] models   the models
 * @param[in] kind     the prop
 * @param[in] variant  any number
 * @return the animal's triangles (nullptr: there are no models)
 */
const MeshBuilder *animalOf( const Models *models, PropKindE kind, uint64_t variant )
{
    return models ? &models->prop( kind, variant ) : nullptr;
}

/**
 * @brief A landmark shape of the data files by name.
 * @param[in] models  the models
 * @param[in] name    the shape's name
 * @return its triangles (nullptr: there are none)
 */
const MeshBuilder *shapeOf( const Models *models, const char *name )
{
    if ( !models ) return nullptr;
    const std::vector<DataShape> &shapes = dataShapes();
    for ( size_t i = 0; i < shapes.size(); ++i )
        if ( shapes[i].m_name == name )
            return &models->prop( PropKindE::LANDMARK, static_cast<uint64_t>( compiledLandmarks() ) + i );
    return nullptr;
}

constexpr float Pi = 3.14159265f;   ///< half a turn

/**
 * @brief A person who sits: used by the cafe and the tea house.
 * @param[in] pose  the pose
 * @param[in] hold  what is held
 * @return the person
 */
Who sitter( PoseE pose, HoldE hold )
{
    Who w;
    w.m_pose = pose;
    w.m_hold = hold;
    return w;
}

/**
 * @brief A ball for the players to play with (when the game's players run about) or a ball that lies there (when not).
 * @param[in] s       the stage
 * @param[in] mode    how it moves at run time
 * @param[in] color   its colour
 * @param[in] radius  its radius (m)
 * @param[in] flat    a puck
 * @param[in] u       where it lies, if the players do not run about
 * @param[in] v       and away from the road
 * @param[in] lift    metres over the ground there
 * @return the ball's spec in the game's patch (a LOB ball's ends to be set by the caller), or nullptr if it lies
 */
PlayBallSpec *gameBall( Stage &s, PlayBallE mode, Color color, float radius, bool flat, float u, float v, float lift )
{
    if ( !s.m_playing )
    {
        MeshBuilder m;
        if ( flat )
            m.cylinder( Vector3{ 0.0f, 0.0f, 0.0f }, radius, radius, 0.025f, 6, color );
        else
            m.blob( Vector3{ 0.0f, radius, 0.0f }, Vector3{ radius, radius, radius }, color, 1, 0.0f );
        s.putPeople( m, u, v, 0.0f, 1.0f, lift );
        return nullptr;
    }
    PlayBallSpec &b = s.m_game.m_ball;
    b.m_mode = mode;
    b.m_color = color;
    b.m_radius = radius;
    b.m_flat = flat;
    return &b;
}

/**
 * @brief The team colours of a game: two paints that differ.
 * @param[in]  s  the stage
 * @param[out] a  the first team's shirt
 * @param[out] b  the second's
 */
void teams( Stage &s, Color &a, Color &b )
{
    const uint64_t i = static_cast<uint64_t>( s.rnd() * 8.0f );
    a = Paints[i % 8];
    b = Paints[( i + 3 ) % 8];
}

/**
 * @brief A random paint.
 * @param[in] s  the stage
 * @return it
 */
Color paintOf( Stage &s )
{
    return Paints[static_cast<uint64_t>( s.rnd() * 8.0f ) % 8];
}

/**
 * @brief A white ball.
 * @param[in] c  its colour
 * @param[in] r  its radius
 * @return the model
 */
MeshBuilder ballProto( Color c, float r )
{
    MeshBuilder m;
    m.blob( Vector3{ 0.0f, r, 0.0f }, Vector3{ r, r, r }, c, 1, 0.0f );
    return m;
}

/**
 * @brief A cafe: round tables with two chairs each at the shop's front, people with cups.
 * @param[in] s  the stage
 */
void cafe( Stage &s )
{
    const bool  winter = s.m_site.m_ctx.m_winter;
    // Below ten degrees the seats empty, near freezing hardly anyone sits outside.
    const float seats = 0.7f * smoothstepf( 1.0f, 12.0f, s.m_site.m_ctx.m_warmth );
    const int   n = 2 + ( s.rnd() > 0.45f ? 1 : 0 );
    const Color top = paintOf( s );
    const Color chair = lerpColor( rgb( 60, 60, 64 ), top, 0.35f );
    const bool  shade = !winter && s.rnd() < 0.55f;
    for ( int i = 0; i < n; ++i )
    {
        const float u = ( static_cast<float>( i ) - 0.5f * static_cast<float>( n - 1 ) ) * 2.7f;
        const float v = 0.95f;
        s.put( tableProto( rgb( 236, 232, 222 ), 2, shade && i % 2 == 0 ? top : Color{ 0, 0, 0, 0 } ), u, v, 0.0f );
        for ( int k = 0; k < 2; ++k )
        {
            const float cu = u + ( k ? 0.7f : -0.7f ), theta = k ? Pi : 0.0f;
            s.put( chairProto( chair ), cu, v, theta );
            if ( s.rnd() < seats ) s.person( cu, v, theta, sitter( PoseE::SIT_CHAIR, HoldE::CUP ) );
        }
    }
}

/**
 * @brief Street food: a cart with its seller, people on low stools round low tables with bowls.
 * @param[in] s  the stage
 */
void streetFood( Stage &s )
{
    s.put( cartProto( paintOf( s ) ), 0.0f, 1.4f, -Pi * 0.5f );
    Who seller;
    seller.m_pose = PoseE::WATCH;
    s.person( 0.1f, 1.85f, -Pi * 0.5f, seller );
    const int groups = 1 + ( s.rnd() > 0.4f ? 1 : 0 );
    for ( int g = 0; g < groups; ++g )
    {
        const float tu = g == 0 ? -1.9f : 1.7f, tv = 0.6f;
        s.put( lowTableProto( rgb( 120, 150, 190 ), 2 ), tu, tv, 0.0f );
        for ( int k = 0; k < 2; ++k )
        {
            const float su = tu + ( k ? 0.62f : -0.62f ), theta = k ? Pi : 0.0f;
            s.put( stoolProto( paintOf( s ) ), su, tv, theta );
            if ( s.rnd() < 0.8f ) s.person( su, tv, theta, sitter( PoseE::SIT_STOOL, HoldE::BOWL ) );
        }
    }
}

/**
 * @brief A tea house: small tables and chairs, men and women with tea glasses.
 * @param[in] s  the stage
 */
void teaHouse( Stage &s )
{
    const int n = 2 + ( s.rnd() > 0.5f ? 1 : 0 );
    for ( int i = 0; i < n; ++i )
    {
        const float u = ( static_cast<float>( i ) - 0.5f * static_cast<float>( n - 1 ) ) * 2.9f;
        s.put( tableProto( rgb( 176, 120, 70 ), 2, Color{ 0, 0, 0, 0 } ), u, 1.0f, 0.0f );
        for ( int k = 0; k < 2; ++k )
        {
            const float cu = u + ( k ? 0.72f : -0.72f ), theta = k ? Pi : 0.0f;
            s.put( chairProto( rgb( 150, 100, 60 ) ), cu, 1.0f, theta );
            if ( s.rnd() < 0.8f )
            {
                Who w = sitter( PoseE::SIT_CHAIR, HoldE::CUP );
                w.m_male = s.rnd() < 0.75f;
                w.m_old = s.rnd() < 0.35f;
                s.person( cu, 1.0f, theta, w );
            }
        }
    }
}

/**
 * @brief A bench with one to three people on it, watching the road.
 * @param[in] s  the stage
 */
void bench( Stage &s )
{
    s.put( benchProto( rgb( 130, 96, 62 ) ), 0.0f, 0.85f, -Pi * 0.5f );
    const int n = 1 + static_cast<int>( s.rnd() * 2.0f + 0.5f );
    for ( int i = 0; i < n; ++i )
    {
        Who w = sitter( PoseE::SIT_BENCH, HoldE::NONE );
        w.m_old = s.rnd() < 0.5f;
        s.person( ( static_cast<float>( i ) - 0.5f * static_cast<float>( n - 1 ) ) * 0.7f, 0.85f, -Pi * 0.5f, w );
    }
}

/**
 * @brief A bus stop: a shelter and its sign, people waiting facing the road, one on the bench.
 * @param[in] s  the stage
 */
void busStop( Stage &s )
{
    s.put( shelterProto( paintOf( s ) ), 0.0f, 0.95f, -Pi * 0.5f );
    s.person( 0.2f, 1.45f, -Pi * 0.5f, sitter( PoseE::SIT_BENCH, HoldE::NONE ) );
    const int n = 1 + static_cast<int>( s.rnd() * 3.0f );
    for ( int i = 0; i < n; ++i )
    {
        Who w;
        w.m_pose = i % 2 ? PoseE::WATCH : PoseE::STAND;
        s.person( -1.0f + 0.9f * static_cast<float>( i ), 0.4f, -Pi * 0.5f + ( s.rnd() - 0.5f ) * 0.5f, w );
    }
}

/**
 * @brief Football: a pitch with two goals, children and youths in two kits, one kicking, some watching.
 * @param[in] s  the stage
 */
void football( Stage &s )
{
    const Color tone = s.m_site.m_tone;
    const bool  green = tone.g > tone.r + 8;
    const Color turf = green ? scaleColor( tone, 1.1f ) : lerpColor( tone, rgb( 204, 186, 140 ), 0.4f );
    s.patch( -16.0f, 2.0f, 16.0f, 20.0f, turf, 0.05f );
    const Color white = { 240, 240, 236, 255 };
    s.line( -16, 2, 16, 2, 0.12f, white, 0.07f );
    s.line( -16, 20, 16, 20, 0.12f, white, 0.07f );
    s.line( -16, 2, -16, 20, 0.12f, white, 0.07f );
    s.line( 16, 2, 16, 20, 0.12f, white, 0.07f );
    s.line( 0, 2, 0, 20, 0.12f, white, 0.07f );
    s.put( goalProto(), -16.0f, 11.0f, 0.0f );
    s.put( goalProto(), 16.0f, 11.0f, Pi );
    Color a, b;
    teams( s, a, b );
    s.beginGame( PlayKindE::FOOTBALL, -15.0f, 3.5f, 15.0f, 19.0f );
    // The keepers stand in their goals; the rest run about.
    for ( int g = 0; g < 2; ++g )
    {
        Who k;
        k.m_kit = true;
        k.m_top = g ? rgb( 236, 190, 40 ) : rgb( 60, 160, 70 );
        k.m_bottom = rgb( 30, 30, 40 );
        k.m_age = 1;
        k.m_pose = PoseE::STAND;
        s.person( g ? 15.3f : -15.3f, 11.0f, g ? Pi : 0.0f, k );
    }
    const int   n = 6 + static_cast<int>( s.rnd() * 3.0f );
    const float bu = s.range( -6.0f, 6.0f ), bv = s.range( 8.0f, 14.0f );
    for ( int i = 0; i < n; ++i )
    {
        Who w;
        w.m_kit = true;
        w.m_top = i % 2 ? a : b;
        w.m_bottom = i % 2 ? rgb( 240, 240, 240 ) : rgb( 30, 30, 40 );
        w.m_age = s.rnd() < 0.55f ? 2 : 1;
        const float u = i == 0 ? bu - 0.7f : s.range( -14.0f, 14.0f ), v = i == 0 ? bv - 0.3f : s.range( 4.0f, 18.0f );
        const float face = std::atan2( bv - v, bu - u );
        const float r = s.rnd();
        w.m_pose = i == 0 ? PoseE::KICK : r < 0.5f ? PoseE::WALK : r < 0.8f ? PoseE::STAND : PoseE::ARM_UP;
        s.person( u, v, face, w, true );
    }
    gameBall( s, PlayBallE::PASS, rgb( 240, 240, 236 ), 0.11f, false, bu, bv, 0.0f );
    // Some who watch from the side nearest the road.
    for ( int i = 0; i < 3; ++i )
    {
        Who w;
        w.m_pose = i == 2 ? PoseE::WATCH : PoseE::SIT_GROUND;
        w.m_age = i == 2 ? 0 : 2;
        s.person( -4.0f + 3.5f * static_cast<float>( i ), 1.0f, Pi * 0.5f, w );
    }
    s.endGame();
}

/**
 * @brief Cricket: a pitch strip with stumps, a batter, a keeper, a bowler running in, fielders, an umpire, in whites.
 * @param[in] s  the stage
 */
void cricket( Stage &s )
{
    const Color tone = s.m_site.m_tone;
    s.patch( -11.0f, 10.0f, 11.0f, 13.0f, lerpColor( tone, rgb( 196, 176, 128 ), 0.7f ), 0.05f );
    s.put( stumpsProto(), -10.0f, 11.5f, 0.0f );
    s.put( stumpsProto(), 10.0f, 11.5f, Pi );
    s.beginGame( PlayKindE::CRICKET, -14.5f, 3.5f, 14.5f, 24.0f );
    Who white;
    white.m_kit = true;
    white.m_top = rgb( 238, 238, 232 );
    white.m_bottom = rgb( 236, 236, 230 );
    white.m_shorts = false;
    white.m_age = s.rnd() < 0.5f ? 1 : 0;
    Who bat = white;
    bat.m_pose = PoseE::SWING;
    bat.m_hold = HoldE::BAT_DOWN;
    bat.m_male = true;
    s.person( -9.2f, 11.3f, 0.0f, bat );
    Who keeper = white;
    keeper.m_pose = PoseE::CROUCH;
    s.person( -11.6f, 11.5f, 0.0f, keeper );
    Who bowl = white;
    bowl.m_pose = PoseE::THROW;
    s.person( 4.5f, 11.5f, Pi, bowl );
    Who umpire = white;
    umpire.m_pose = PoseE::STAND;
    umpire.m_head = HeadE::HAT;
    umpire.m_accent = rgb( 236, 236, 230 );
    s.person( 10.8f, 13.5f, Pi, umpire );
    for ( int i = 0; i < 6; ++i )
    {
        Who f = white;
        f.m_pose = i % 3 == 0 ? PoseE::WATCH : i % 3 == 1 ? PoseE::STAND : PoseE::CROUCH;
        f.m_top = i % 2 ? rgb( 238, 238, 232 ) : rgb( 120, 150, 210 );
        const float a = Tau * ( static_cast<float>( i ) + s.rnd() * 0.5f ) / 6.0f;
        const float u = std::cos( a ) * s.range( 8.0f, 14.0f ), v = 11.5f + std::sin( a ) * s.range( 6.0f, 10.0f );
        s.person( u, clampf( v, 3.5f, 24.0f ), std::atan2( 11.5f - v, -u ), f, true );
    }
    if ( PlayBallSpec *ball = gameBall( s, PlayBallE::LOB, rgb( 190, 40, 40 ), 0.035f, false, 3.0f, 11.5f, 0.9f ) )
    {
        // The bowler's ball: from his hand to the batter's end, now and then.
        ball->m_aS = 4.0;
        ball->m_aX = 11.5f;
        ball->m_bS = -9.0;
        ball->m_bX = 11.4f;
        ball->m_h0 = 2.0f;
        ball->m_h1 = 0.5f;
        ball->m_arc = 0.45f;
        ball->m_time = 0.9f;
    }
    for ( int i = 0; i < 2; ++i )
    {
        Who w;
        w.m_pose = PoseE::SIT_GROUND;
        w.m_age = 2;
        s.person( 2.0f * static_cast<float>( i ) - 1.0f, 3.0f, Pi * 0.5f, w );
    }
    s.endGame();
}

/**
 * @brief Baseball: a diamond with bases, a batter, a catcher and an umpire, a pitcher, fielders, a backstop.
 * @param[in] s  the stage
 */
void baseball( Stage &s )
{
    const Color dirt = lerpColor( s.m_site.m_tone, rgb( 178, 130, 88 ), 0.75f ), white = { 244, 244, 240, 255 };
    s.patch( -10.5f, 8.0f, -5.5f, 16.0f, dirt, 0.05f );
    s.patch( -2.0f, 10.0f, 2.0f, 14.0f, dirt, 0.05f );
    const float cx[4] = { -8.0f, 0.0f, 8.0f, 0.0f }, cv[4] = { 12.0f, 20.0f, 12.0f, 4.0f };
    for ( int i = 0; i < 4; ++i )
    {
        s.line( cx[i], cv[i], cx[( i + 1 ) % 4], cv[( i + 1 ) % 4], 0.14f, white, 0.07f );
        MeshBuilder base;
        base.box( Vector3{ 0.0f, 0.04f, 0.0f }, Vector3{ 0.2f, 0.04f, 0.2f }, white );
        s.put( base, cx[i], cv[i], 0.0f );
    }
    // The backstop: a tall wire fence behind the plate.
    MeshBuilder fence;
    for ( float z : { -3.0f, -1.0f, 1.0f, 3.0f } ) fence.tube( Vector3{ 0.0f, 0.0f, z }, Vector3{ 0.0f, 3.2f, z }, 0.05f, 4, rgb( 70, 74, 80 ) );
    fence.box( Vector3{ 0.0f, 1.6f, 0.0f }, Vector3{ 0.02f, 1.6f, 3.0f }, rgb( 90, 94, 100 ) );
    s.put( fence, -13.0f, 12.0f, 0.0f );
    Color a, b;
    teams( s, a, b );
    s.beginGame( PlayKindE::BASEBALL, -3.0f, 3.5f, 13.5f, 21.0f );
    Who batter;
    batter.m_kit = true;
    batter.m_top = a;
    batter.m_bottom = rgb( 236, 236, 230 );
    batter.m_shorts = false;
    batter.m_head = HeadE::CAP;
    batter.m_accent = a;
    batter.m_age = 1;
    Who bat = batter;
    bat.m_pose = PoseE::SWING;
    bat.m_hold = HoldE::BAT_UP;
    s.person( -8.8f, 10.8f, 0.0f, bat );
    Who catcher = batter;
    catcher.m_top = b;
    catcher.m_accent = b;
    catcher.m_pose = PoseE::CROUCH;
    s.person( -10.3f, 12.0f, 0.0f, catcher );
    Who umpire;
    umpire.m_kit = true;
    umpire.m_top = rgb( 40, 44, 56 );
    umpire.m_bottom = rgb( 90, 90, 96 );
    umpire.m_shorts = false;
    umpire.m_head = HeadE::CAP;
    umpire.m_accent = rgb( 40, 44, 56 );
    umpire.m_pose = PoseE::STAND;
    s.person( -11.8f, 12.0f, 0.0f, umpire );
    Who pitcher = catcher;
    pitcher.m_pose = PoseE::THROW;
    s.person( -1.5f, 12.0f, Pi, pitcher );
    const float fu[4] = { 0.6f, 6.5f, 12.0f, 10.0f }, fv[4] = { 18.6f, 14.0f, 8.0f, 17.0f };
    for ( int i = 0; i < 4; ++i )
    {
        Who f = catcher;
        f.m_pose = i % 2 ? PoseE::WATCH : PoseE::STAND;
        s.person( fu[i], fv[i], std::atan2( 12.0f - fv[i], -8.0f - fu[i] ), f, true );
    }
    if ( PlayBallSpec *ball = gameBall( s, PlayBallE::LOB, white, 0.05f, false, -4.0f, 12.0f, 1.3f ) )
    {
        // The pitch: from the pitcher's hand to the catcher's glove, now and then.
        ball->m_aS = -1.8;
        ball->m_aX = 12.0f;
        ball->m_bS = -9.9;
        ball->m_bX = 11.9f;
        ball->m_h0 = 1.6f;
        ball->m_h1 = 0.8f;
        ball->m_arc = 0.25f;
        ball->m_time = 0.6f;
    }
    s.endGame();
}

/**
 * @brief Basketball: a paved court with a hoop at each end, players, one leaping, a ball.
 * @param[in] s  the stage
 */
void basketball( Stage &s )
{
    s.patch( -7.0f, 2.0f, 7.0f, 11.0f, rgb( 112, 114, 120 ), 0.05f );
    s.line( -7, 2, 7, 2, 0.1f, rgb( 236, 236, 230 ), 0.07f );
    s.line( -7, 11, 7, 11, 0.1f, rgb( 236, 236, 230 ), 0.07f );
    s.line( -7, 2, -7, 11, 0.1f, rgb( 236, 236, 230 ), 0.07f );
    s.line( 7, 2, 7, 11, 0.1f, rgb( 236, 236, 230 ), 0.07f );
    s.put( hoopProto(), 6.2f, 6.5f, Pi );
    s.put( hoopProto(), -6.2f, 6.5f, 0.0f );
    Color a, b;
    teams( s, a, b );
    s.beginGame( PlayKindE::BASKETBALL, -6.2f, 2.8f, 6.2f, 10.2f );
    for ( int i = 0; i < 6; ++i )
    {
        Who w;
        w.m_kit = true;
        w.m_top = i % 2 ? a : b;
        w.m_bottom = scaleColor( i % 2 ? a : b, 0.7f );
        w.m_age = s.rnd() < 0.5f ? 1 : 0;
        w.m_pose = i == 0 ? PoseE::ARM_UP : i % 3 == 1 ? PoseE::WALK : PoseE::STAND;
        w.m_lift = i == 0 && !s.m_playing ? 0.35f : 0.0f;
        const float u = i == 0 ? 5.0f : s.range( -5.5f, 5.5f ), v = i == 0 ? 6.0f : s.range( 3.5f, 9.5f );
        s.person( u, v, i == 0 ? Pi : std::atan2( 6.5f - v, 6.2f - u ), w, true );
    }
    gameBall( s, PlayBallE::PASS, rgb( 214, 100, 36 ), 0.12f, false, 4.6f, 6.0f, 2.5f );
    s.endGame();
}

/**
 * @brief Kites: children running and standing with a kite each high over the field, the lines taut.
 * @param[in] s  the stage
 */
void kites( Stage &s )
{
    const int n = 4 + static_cast<int>( s.rnd() * 3.0f );
    for ( int i = 0; i < n; ++i )
    {
        const float u = ( static_cast<float>( i ) - 0.5f * static_cast<float>( n - 1 ) ) * 3.6f + s.range( -0.8f, 0.8f ),
                    v = s.range( 3.0f, 9.0f );
        Who w;
        w.m_age = s.rnd() < 0.6f ? 2 : 1;
        w.m_pose = i % 2 ? PoseE::ARM_UP : PoseE::STAND;
        if ( !s.person( u, v, Pi * 0.5f, w ) ) return;
        const float   ku = u + s.range( -3.0f, 3.0f ), kv = v + s.range( 5.0f, 8.0f ), kh = s.range( 9.0f, 17.0f );
        const Vector3 hand = s.pt( u, v, 1.6f ), kite = s.pt( ku, kv, kh );
        const size_t  first = s.m_out.m_people->vertexCount();
        s.m_out.m_people->tube( hand, kite, 0.006f, 3, rgb( 230, 230, 224 ) );
        s.putPeople( kiteProto( paintOf( s ), paintOf( s ) ), ku, kv, std::atan2( v - kv, u - ku ), 1.0f, kh );
        // The kite sways on its string in the wind, the more the higher the string.
        s.m_out.m_people->swayFrom( first, hand.y, kite.y + 0.7f, 1.6f );
    }
}

/**
 * @brief Petanque: a gravel strip, men bent over a throw or watching, boules on the ground.
 * @param[in] s  the stage
 */
void petanque( Stage &s )
{
    s.patch( -9.0f, 2.0f, 9.0f, 6.0f, rgb( 196, 184, 158 ), 0.05f );
    Who t;
    t.m_pose = PoseE::PETANQUE;
    t.m_hold = HoldE::BOULE;
    t.m_male = true;
    s.person( -6.0f, 3.6f, 0.0f, t );
    for ( int i = 0; i < 4; ++i )
    {
        Who w;
        w.m_pose = i % 2 ? PoseE::WATCH : PoseE::STAND;
        w.m_old = s.rnd() < 0.5f;
        s.person( -5.0f + 1.4f * static_cast<float>( i ), 2.8f + 1.5f * static_cast<float>( i % 2 ), s.range( -0.4f, 0.4f ), w );
    }
    for ( int i = 0; i < 5; ++i )
        s.putPeople( ballProto( rgb( 160, 164, 170 ), 0.04f ), s.range( -2.0f, 6.0f ), s.range( 2.8f, 5.2f ), 0.0f );
    s.putPeople( ballProto( rgb( 230, 190, 40 ), 0.015f ), 6.5f, 4.0f, 0.0f );
}

/**
 * @brief Tai chi: a square of tiles, people in rows in slow poses, all facing the same way.
 * @param[in] s  the stage
 */
void taiChi( Stage &s )
{
    s.patch( -6.0f, 3.0f, 6.0f, 13.0f, rgb( 196, 192, 182 ), 0.05f );
    const float face = s.rnd() < 0.5f ? -Pi * 0.5f : Pi * 0.5f;
    for ( int r = 0; r < 2; ++r )
        for ( int i = 0; i < 4; ++i )
        {
            if ( s.rnd() < 0.15f ) continue;
            Who w;
            w.m_pose = ( i + r ) % 3 == 0 ? PoseE::TAICHI_B : PoseE::TAICHI_A;
            w.m_old = s.rnd() < 0.6f;
            s.person( -4.5f + 3.0f * static_cast<float>( i ), 6.0f + 3.2f * static_cast<float>( r ), face, w );
        }
}

/**
 * @brief Table tennis: two concrete tables, players at their ends, an onlooker.
 * @param[in] s  the stage
 */
void tableTennis( Stage &s )
{
    for ( int t = 0; t < 2; ++t )
    {
        const float u = t ? 2.6f : -2.6f;
        s.put( pingProto(), u, 3.0f, Pi * 0.5f );
        for ( int k = 0; k < 2; ++k )
        {
            Who w;
            w.m_pose = PoseE::SWING;
            w.m_hold = HoldE::PADDLE;
            w.m_old = s.rnd() < 0.3f;
            s.person( u, 3.0f + ( k ? 2.0f : -2.0f ), k ? -Pi * 0.5f : Pi * 0.5f, w );
        }
    }
    Who w;
    w.m_pose = PoseE::WATCH;
    s.person( 0.0f, 1.5f, Pi * 0.5f, w );
}

/**
 * @brief Sepak takraw: a sandy court, a net, players each side, one in the air kicking.
 * @param[in] s  the stage
 */
void takraw( Stage &s )
{
    s.patch( -6.0f, 2.0f, 6.0f, 9.0f, lerpColor( s.m_site.m_tone, rgb( 214, 196, 150 ), 0.7f ), 0.05f );
    s.put( netProto( 6.5f, 1.5f ), 0.0f, 5.5f, 0.0f );
    s.beginGame( PlayKindE::TAKRAW, -5.6f, 2.5f, 5.6f, 8.5f );
    for ( int side = 0; side < 2; ++side )
        for ( int i = 0; i < 3; ++i )
        {
            Who w;
            w.m_kit = true;
            w.m_top = side ? rgb( 200, 50, 50 ) : rgb( 50, 90, 170 );
            w.m_bottom = rgb( 240, 240, 240 );
            w.m_age = 1;
            const bool air = side == 0 && i == 1;
            w.m_pose = air ? PoseE::KICK : i == 0 ? PoseE::WATCH : PoseE::STAND;
            w.m_lift = air && !s.m_playing ? 0.7f : 0.0f;
            s.person( side ? 3.6f : -3.6f, 3.6f + 1.9f * static_cast<float>( i ), side ? Pi : 0.0f, w, true );
            // Each side keeps to its own half, the net between.
            if ( side )
                s.zoneLast( 0.9f, 2.5f, 5.6f, 8.5f );
            else
                s.zoneLast( -5.6f, 2.5f, -0.9f, 8.5f );
        }
    gameBall( s, PlayBallE::PASS, rgb( 214, 160, 70 ), 0.07f, false, -3.0f, 5.5f, 1.1f );
    s.endGame();
}

/**
 * @brief Hurling or Gaelic football: a mown pitch with tall goalposts at each end, players with hurleys in two jerseys.
 * @param[in] s  the stage
 */
void hurling( Stage &s )
{
    s.patch( -18.0f, 2.0f, 18.0f, 24.0f, scaleColor( s.m_site.m_tone, 1.12f ), 0.05f );
    const Color white = { 240, 240, 236, 255 };
    s.line( -18, 2, 18, 2, 0.12f, white, 0.07f );
    s.line( -18, 24, 18, 24, 0.12f, white, 0.07f );
    s.line( -18, 2, -18, 24, 0.12f, white, 0.07f );
    s.line( 18, 2, 18, 24, 0.12f, white, 0.07f );
    s.put( postsProto(), -18.0f, 13.0f, 0.0f );
    s.put( postsProto(), 18.0f, 13.0f, Pi );
    static const Color jerseysA[] = { { 236, 190, 40, 255 }, { 200, 40, 40, 255 }, { 40, 120, 70, 255 }, { 120, 30, 50, 255 } };
    static const Color jerseysB[] = { { 40, 70, 160, 255 }, { 240, 240, 240, 255 }, { 240, 240, 240, 255 }, { 240, 240, 240, 255 } };
    const uint64_t     k = static_cast<uint64_t>( s.rnd() * 4.0f );
    const float        bu = s.range( -8.0f, 8.0f ), bv = s.range( 9.0f, 17.0f );
    s.beginGame( PlayKindE::HURLING, -17.0f, 3.5f, 17.0f, 22.5f );
    // A goalkeeper at each post; the others run about.
    for ( int g = 0; g < 2; ++g )
    {
        Who w;
        w.m_kit = true;
        w.m_top = g ? jerseysA[k % 4] : jerseysB[k % 4];
        w.m_bottom = g ? rgb( 30, 30, 40 ) : rgb( 236, 236, 230 );
        w.m_hold = HoldE::HURLEY;
        w.m_pose = PoseE::STAND;
        s.person( g ? 17.3f : -17.3f, 13.0f, g ? Pi : 0.0f, w );
    }
    for ( int i = 0; i < 8; ++i )
    {
        Who w;
        w.m_kit = true;
        w.m_top = i % 2 ? jerseysA[k % 4] : jerseysB[k % 4];
        w.m_bottom = i % 2 ? rgb( 30, 30, 40 ) : rgb( 236, 236, 230 );
        w.m_age = s.rnd() < 0.3f ? 1 : 0;
        w.m_hold = HoldE::HURLEY;
        const float u = i == 0 ? bu - 0.9f : s.range( -16.0f, 16.0f ), v = i == 0 ? bv : s.range( 4.0f, 22.0f );
        const float r = s.rnd();
        w.m_pose = i == 0 ? PoseE::KICK : r < 0.5f ? PoseE::WALK : r < 0.8f ? PoseE::STAND : PoseE::THROW;
        s.person( u, v, std::atan2( bv - v, bu - u ), w, true );
    }
    gameBall( s, PlayBallE::PASS, rgb( 238, 236, 226 ), 0.04f, false, bu, bv, 0.0f );
    s.endGame();
}

/**
 * @brief Ice hockey on a frozen pond: an ice sheet with low boards, two goals, skaters with sticks, a puck.
 * @param[in] s  the stage
 */
void iceHockey( Stage &s )
{
    s.patch( -12.0f, 3.0f, 12.0f, 17.0f, rgb( 214, 230, 240 ), 0.06f, Mat{ 0.0f, 0.8f } );
    MeshBuilder board;
    board.box( Vector3{ 0.0f, 0.25f, 0.0f }, Vector3{ 1.5f, 0.25f, 0.06f }, rgb( 236, 236, 240 ) );
    for ( float u = -12.0f; u < 12.0f; u += 3.0f )
    {
        s.put( board, u + 1.5f, 3.0f, 0.0f );
        s.put( board, u + 1.5f, 17.0f, 0.0f );
    }
    s.put( rinkGoalProto(), -11.0f, 10.0f, 0.0f );
    s.put( rinkGoalProto(), 11.0f, 10.0f, Pi );
    Color a, b;
    teams( s, a, b );
    const float pu = s.range( -4.0f, 4.0f ), pv = s.range( 7.0f, 13.0f );
    s.beginGame( PlayKindE::ICE_HOCKEY, -10.3f, 4.2f, 10.3f, 15.8f );
    for ( int i = 0; i < 6; ++i )
    {
        Who w;
        w.m_kit = true;
        w.m_top = i % 2 ? a : b;
        w.m_bottom = scaleColor( i % 2 ? a : b, 0.6f );
        w.m_shorts = false;
        w.m_head = HeadE::CAP;
        w.m_accent = i % 2 ? a : b;
        w.m_age = s.rnd() < 0.4f ? 2 : 1;
        w.m_pose = PoseE::SKATE;
        w.m_hold = HoldE::HURLEY;
        const float u = i == 0 ? pu - 0.8f : s.range( -9.0f, 9.0f ), v = i == 0 ? pv : s.range( 5.0f, 15.0f );
        s.person( u, v, std::atan2( pv - v, pu - u ), w, true );
    }
    gameBall( s, PlayBallE::PASS, rgb( 20, 20, 24 ), 0.05f, true, pu, pv, 0.06f );
    for ( int i = 0; i < 2; ++i )
    {
        Who w;
        w.m_pose = PoseE::WATCH;
        s.person( -3.0f + 5.0f * static_cast<float>( i ), 1.4f, Pi * 0.5f, w );
    }
    s.endGame();
}

/**
 * @brief Anglers on the bank, some on a stool, rods out over the water, a bucket.
 * @param[in] s  the stage
 */
void anglers( Stage &s )
{
    const int n = 1 + static_cast<int>( s.rnd() * 2.5f );
    for ( int i = 0; i < n; ++i )
    {
        const float u = ( static_cast<float>( i ) - 0.5f * static_cast<float>( n - 1 ) ) * 4.4f + s.range( -0.5f, 0.5f ), v = 1.9f;
        Who w;
        w.m_hold = HoldE::ROD;
        w.m_male = s.rnd() < 0.8f;
        const float r = s.rnd();
        w.m_pose = r < 0.4f ? PoseE::SIT_STOOL : r < 0.7f ? PoseE::SIT_GROUND : PoseE::ROD;
        if ( w.m_pose == PoseE::SIT_STOOL ) s.put( stoolProto( rgb( 70, 90, 120 ) ), u, v, Pi * 0.5f );
        s.person( u, v, Pi * 0.5f, w );
        MeshBuilder bucket;
        bucket.cylinder( Vector3{ 0.0f, 0.0f, 0.0f }, 0.12f, 0.15f, 0.26f, 8, rgb( 200, 70, 50 ) );
        s.put( bucket, u + 0.8f, v - 0.2f, 0.0f );
    }
    if ( s.rnd() < 0.4f ) s.put( parasolProto( paintOf( s ) ), -0.2f, 0.6f, 0.0f );
}

/**
 * @brief Washing at the water: people kneeling at the edge with wet cloth, laundry laid out on the bank to dry.
 * @param[in] s  the stage
 */
void washing( Stage &s )
{
    const int n = 2 + static_cast<int>( s.rnd() * 2.5f );
    for ( int i = 0; i < n; ++i )
    {
        Who w;
        w.m_pose = PoseE::KNEEL;
        w.m_hold = HoldE::CLOTH;
        w.m_female = s.rnd() < 0.8f;
        w.m_accent = paintOf( s );
        s.person( -4.0f + 2.4f * static_cast<float>( i ), 3.3f, Pi * 0.5f, w );
    }
    const int cloths = 4 + static_cast<int>( s.rnd() * 3.0f );
    for ( int i = 0; i < cloths; ++i )
    {
        const float u = s.range( -5.5f, 5.5f ), v = s.range( 0.4f, 2.0f );
        s.patch( u - 0.55f, v - 0.4f, u + 0.55f, v + 0.4f, paintOf( s ), 0.06f );
    }
    MeshBuilder basket;
    basket.cylinder( Vector3{ 0.0f, 0.0f, 0.0f }, 0.22f, 0.3f, 0.28f, 8, rgb( 180, 130, 70 ) );
    basket.blob( Vector3{ 0.0f, 0.3f, 0.0f }, Vector3{ 0.26f, 0.1f, 0.26f }, rgb( 230, 220, 200 ), 3, 0.2f );
    s.put( basket, 3.0f, 1.8f, 0.0f );
}

/**
 * @brief Children swimming in the shallows, their clothes in a heap on the bank.
 * @param[in] s  the stage
 */
void swimmers( Stage &s )
{
    const int    n = 3 + static_cast<int>( s.rnd() * 3.0f );
    const size_t first = s.m_out.m_people->vertexCount();
    for ( int i = 0; i < n; ++i )
    {
        Who w;
        w.m_age = s.rnd() < 0.7f ? 2 : 1;
        w.m_pose = i % 3 == 0 ? PoseE::SWIM : PoseE::ARM_UP;
        w.m_wade = w.m_pose == PoseE::SWIM ? 1.15f : 0.85f;
        s.person( s.range( -5.0f, 5.0f ), 3.8f + s.range( 0.8f, 3.5f ), s.range( -Pi, Pi ), w );
    }
    // They rise and fall with the swell.
    s.m_out.m_people->bobFrom( first, 0.5f );
    MeshBuilder heap;
    heap.blob( Vector3{ 0.0f, 0.1f, 0.0f }, Vector3{ 0.3f, 0.12f, 0.25f }, rgb( 200, 90, 60 ), 2, 0.3f );
    heap.blob( Vector3{ 0.15f, 0.2f, 0.05f }, Vector3{ 0.2f, 0.1f, 0.2f }, rgb( 60, 100, 170 ), 3, 0.3f );
    s.put( heap, -5.5f, 2.2f, 0.0f );
}

/**
 * @brief A boat being pushed into the water, bow first, three people at its stern and one beside it.
 * @param[in] s  the stage
 */
void boatLaunch( Stage &s )
{
    const size_t boatFirst = s.m_out.m_things->vertexCount();
    s.put( boatProto( paintOf( s ) ), 0.0f, 3.9f, Pi * 0.5f );
    s.m_out.m_things->bobFrom( boatFirst, 0.6f );   // the boat rides the swell as it floats free
    const size_t pushers = s.m_out.m_people->vertexCount();
    for ( int i = 0; i < 3; ++i )
    {
        Who w;
        w.m_pose = PoseE::PUSH;
        w.m_male = true;
        s.person( -0.9f + 0.9f * static_cast<float>( i ), 1.3f, Pi * 0.5f, w );
    }
    s.m_out.m_people->bobFrom( pushers, 0.3f );
    Who w;
    w.m_pose = PoseE::WATCH;
    s.person( 1.9f, 4.4f, Pi * 0.5f, w );
}

/**
 * @brief Cattle or buffalo wading in the shallows, a herd boy with a staff on the bank.
 * @param[in] s   the stage
 * @param[in] sc  the scene
 */
void cattleBath( Stage &s, const LifeScene &sc )
{
    const MeshBuilder *buffalo = sc.m_option == "buffalo" ? shapeOf( s.m_site.m_models, "WATER_BUFFALO" ) : nullptr;
    const int          n = 3 + static_cast<int>( s.rnd() * 3.0f );
    for ( int i = 0; i < n; ++i )
    {
        const MeshBuilder *a = buffalo ? buffalo : animalOf( s.m_site.m_models, PropKindE::COW, static_cast<uint64_t>( s.rnd() * 1000.0f ) );
        if ( !a ) break;
        const float u = s.range( -5.5f, 5.5f ), v = 3.6f + s.range( 0.6f, 4.5f ), face = s.range( -Pi, Pi ), size = s.range( 0.9f, 1.05f );
        const size_t first = s.m_out.m_things->vertexCount();
        s.m_out.m_things->append( *a, s.ptWater( u, v, 0.5f ), s.yaw( face ), size );
        s.m_out.m_things->bobFrom( first, 0.3f );   // the beast sways a little in the water
    }
    Who boy;
    boy.m_age = 1;
    boy.m_pose = PoseE::STAND;
    boy.m_hold = HoldE::STAFF;
    s.person( 5.0f, 2.2f, Pi * 0.5f, boy );
}

/**
 * @brief Pilgrims bathing at a ghat: a low flight of stone steps down to the river, people sitting on the steps, others
 *        standing in the water to their waist with their hands raised, marigolds and small lamps floating by.
 * @param[in] s  the stage
 */
void bathing( Stage &s )
{
    const float tops[4] = { 0.5f, 0.38f, 0.26f, 0.14f };   // how far each step stands over the ground under it
    const float edges[4] = { 0.7f, 1.6f, 2.5f, 3.4f };     // where each step begins, away from the road
    for ( int k = 0; k < 4; ++k )
    {
        MeshBuilder slab;
        slab.box( Vector3{ 0.0f, ( tops[k] - 0.6f ) * 0.5f, 0.45f }, Vector3{ 7.0f, ( tops[k] + 0.6f ) * 0.5f, 0.45f },
                  k % 2 ? rgb( 192, 176, 152 ) : rgb( 202, 186, 162 ) );
        s.put( slab, 0.0f, edges[k], Pi * 0.5f );
    }
    // On the steps: some sit facing the river.
    const int sitting = 2 + static_cast<int>( s.rnd() * 3.0f );
    for ( int i = 0; i < sitting; ++i )
    {
        const int k = static_cast<int>( s.rnd() * 3.0f );
        Who       w;
        w.m_pose = PoseE::SIT_GROUND;
        w.m_age = s.rnd() < 0.15f ? 2 : 0;
        w.m_lift = tops[k];
        const float u = -6.0f + 12.0f * ( static_cast<float>( i ) + s.rnd() * 0.8f ) / static_cast<float>( sitting );
        s.person( u, edges[k] + 0.45f, Pi * 0.5f + s.range( -0.3f, 0.3f ), w );
    }
    // In the river: up to the waist, hands raised to the sun or still.
    const int bathers = 3 + static_cast<int>( s.rnd() * 3.0f );
    const size_t first = s.m_out.m_people->vertexCount();
    for ( int i = 0; i < bathers; ++i )
    {
        Who w;
        w.m_pose = s.rnd() < 0.5f ? PoseE::ARM_UP : PoseE::STAND;
        w.m_wade = 0.7f;
        s.person( -5.5f + 11.0f * ( static_cast<float>( i ) + s.rnd() * 0.7f ) / static_cast<float>( bathers ),
                  4.7f + s.range( 0.0f, 2.6f ), Pi * 0.5f + s.range( -0.8f, 0.8f ), w );
    }
    s.m_out.m_people->bobFrom( first, 0.25f );   // they stand in the swell
    // Offerings on the water: a leaf cup with marigolds and a small lamp that burns from dusk on.
    MeshBuilder cup;
    cup.cylinder( Vector3{ 0.0f, 0.0f, 0.0f }, 0.09f, 0.11f, 0.05f, 6, rgb( 110, 150, 70 ) );
    cup.blob( Vector3{ 0.0f, 0.06f, 0.0f }, Vector3{ 0.08f, 0.04f, 0.08f }, rgb( 240, 150, 30 ), 3, 0.3f );
    cup.blob( Vector3{ 0.0f, 0.1f, 0.0f }, Vector3{ 0.035f, 0.03f, 0.035f }, rgb( 255, 190, 90 ), 5, 0.0f,
              Mat{ 0.85f, 0.0f } );
    const int    cups = 3 + static_cast<int>( s.rnd() * 4.0f );
    const size_t cupFirst = s.m_out.m_things->vertexCount();
    for ( int i = 0; i < cups; ++i )
    {
        const float u = s.range( -6.0f, 6.0f ), v = 4.4f + s.range( 0.0f, 3.5f );
        s.m_out.m_things->append( cup, s.ptWater( u, v, 0.0f ), s.yaw( 0.0f ), 1.0f );
    }
    s.m_out.m_things->bobFrom( cupFirst, 0.12f );
    // The clothes on the top step, and sometimes the big parasol of a priest.
    MeshBuilder heap;
    heap.blob( Vector3{ 0.0f, 0.1f, 0.0f }, Vector3{ 0.3f, 0.12f, 0.25f }, rgb( 236, 226, 208 ), 2, 0.3f );
    heap.blob( Vector3{ 0.15f, 0.2f, 0.05f }, Vector3{ 0.2f, 0.1f, 0.2f }, rgb( 230, 130, 40 ), 3, 0.3f );
    s.put( heap, s.range( -5.5f, 5.5f ), edges[0] + 0.45f, 0.0f, 1.0f, tops[0] );
    if ( s.rnd() < 0.6f ) s.put( parasolProto( rgb( 214, 176, 108 ) ), s.range( -6.0f, 6.0f ), 0.1f, 0.0f );
}

/**
 * @brief A piece of cloth hanging in a vertical plane, seen from both sides.
 * @param[in,out] m   where it goes
 * @param[in]     tl  the top left corner
 * @param[in]     tr  the top right
 * @param[in]     br  the bottom right
 * @param[in]     bl  the bottom left
 * @param[in]     c   the colour
 */
void clothQuad( MeshBuilder &m, Vector3 tl, Vector3 tr, Vector3 br, Vector3 bl, Color c )
{
    m.quad( tl, tr, br, bl, c );
    m.quad( bl, br, tr, tl, c );
}

/** @brief What is hung on a line. */
enum class ClothE : uint8_t
{
    SHIRT,      ///< a shirt with sleeves
    TROUSERS,   ///< trousers, two legs
    SHEET,      ///< a sheet or a towel
    SARI,       ///< a long sari with a border
    SARONG,     ///< a sarong or a wrap in two tones
};

/**
 * @brief Hangs one piece of laundry on a line, the wind moving its hem.
 * @param[in,out] s     the stage
 * @param[in]     kind  what it is
 * @param[in]     at    where it hangs from the line (the line's height there)
 * @param[in]     dir   the line's direction (unit, horizontal)
 * @param[in]     c     its colour
 * @param[in]     d     its second colour
 * @param[in]     size  how large (about 1)
 * @return how wide it is (m)
 */
float hangCloth( Stage &s, ClothE kind, Vector3 at, Vector3 dir, Color c, Color d, float size )
{
    MeshBuilder &m = *s.m_out.m_people;
    const size_t first = m.vertexCount();
    // A point on the cloth: x along the line from its middle, y down from the line.
    auto p = [&]( float x, float y ) { return Vector3{ at.x + dir.x * x * size, at.y - y * size, at.z + dir.z * x * size }; };
    float width = 0.5f, height = 0.6f;
    switch ( kind )
    {
    case ClothE::SHIRT:
        width = 0.96f;
        height = 0.62f;
        clothQuad( m, p( -0.22f, 0.0f ), p( 0.22f, 0.0f ), p( 0.22f, 0.6f ), p( -0.22f, 0.6f ), c );
        clothQuad( m, p( -0.22f, 0.0f ), p( -0.48f, 0.14f ), p( -0.42f, 0.3f ), p( -0.22f, 0.2f ), c );
        clothQuad( m, p( 0.22f, 0.0f ), p( 0.48f, 0.14f ), p( 0.42f, 0.3f ), p( 0.22f, 0.2f ), c );
        break;
    case ClothE::TROUSERS:
        width = 0.45f;
        height = 0.9f;
        clothQuad( m, p( -0.22f, 0.0f ), p( 0.22f, 0.0f ), p( 0.22f, 0.16f ), p( -0.22f, 0.16f ), c );
        clothQuad( m, p( -0.22f, 0.16f ), p( -0.02f, 0.16f ), p( -0.03f, 0.9f ), p( -0.2f, 0.9f ), c );
        clothQuad( m, p( 0.02f, 0.16f ), p( 0.22f, 0.16f ), p( 0.2f, 0.9f ), p( 0.03f, 0.9f ), c );
        break;
    case ClothE::SHEET:
        width = 1.5f;
        height = 1.1f;
        clothQuad( m, p( -0.75f, 0.0f ), p( 0.75f, 0.0f ), p( 0.75f, 1.0f ), p( -0.75f, 1.0f ), c );
        clothQuad( m, p( -0.75f, 1.0f ), p( 0.75f, 1.0f ), p( 0.75f, 1.12f ), p( -0.75f, 1.12f ), d );
        break;
    case ClothE::SARI:
        width = 1.15f;
        height = 1.8f;
        clothQuad( m, p( -0.57f, 0.0f ), p( 0.57f, 0.0f ), p( 0.57f, 1.62f ), p( -0.57f, 1.62f ), c );
        clothQuad( m, p( -0.57f, 1.62f ), p( 0.57f, 1.62f ), p( 0.57f, 1.8f ), p( -0.57f, 1.8f ), d );
        break;
    case ClothE::SARONG:
        width = 0.9f;
        height = 1.1f;
        clothQuad( m, p( -0.45f, 0.0f ), p( 0.45f, 0.0f ), p( 0.45f, 0.5f ), p( -0.45f, 0.5f ), c );
        clothQuad( m, p( -0.45f, 0.5f ), p( 0.45f, 0.5f ), p( 0.45f, 1.1f ), p( -0.45f, 1.1f ), d );
        break;
    }
    // The wind moves the hem most; the top hangs from the line.
    m.swayFrom( first, at.y, at.y - height * size, 0.9f );
    ++s.m_out.m_clothCount;
    return width * size;
}

/**
 * @brief A line between two points, sagging, with a thin rope's tubes.
 * @param[in,out] m    where it goes
 * @param[in]     a    one end
 * @param[in]     b    the other
 * @param[in]     sag  how far the middle hangs below the ends (m)
 */
void ropeLine( MeshBuilder &m, Vector3 a, Vector3 b, float sag )
{
    Vector3 prev = a;
    for ( int i = 1; i <= 6; ++i )
    {
        const float t = static_cast<float>( i ) / 6.0f;
        Vector3     q = Vector3Lerp( a, b, t );
        q.y -= sag * 4.0f * t * ( 1.0f - t );
        m.tube( prev, q, 0.007f, 3, rgb( 206, 202, 190 ) );
        prev = q;
    }
}

/**
 * @brief Hangs a country's laundry along a line: shirts, trousers, sheets, and where it is the dress, saris or sarongs, in
 *        the colours the people there wear.
 * @param[in,out] s     the stage
 * @param[in]     a     one end of the line
 * @param[in]     b     the other end
 * @param[in]     sag   how far the line sags in the middle
 * @param[in]     most  the most pieces
 */
void hangLine( Stage &s, Vector3 a, Vector3 b, float sag, int most )
{
    ropeLine( *s.m_out.m_things, a, b, sag );
    const Vector3 along = Vector3Subtract( b, a );
    const float   len = std::sqrt( along.x * along.x + along.z * along.z );
    if ( len < 1.0f ) return;
    const Vector3 dir{ along.x / len, 0.0f, along.z / len };
    const FleetE  fleet = s.m_site.m_ctx.m_fleet;
    const bool    saris = fleet == FleetE::SOUTH_ASIA;
    const bool    wraps = fleet == FleetE::SOUTHEAST_ASIA || fleet == FleetE::ISLANDS || fleet == FleetE::AFRICA ||
                       fleet == FleetE::OCEANIA;
    LookContext lc;
    lc.m_fleet = fleet;
    lc.m_country = s.m_site.m_ctx.m_country;
    lc.m_region = s.m_site.m_ctx.m_region;
    lc.m_place = s.m_site.m_ctx.m_is.m_key;
    lc.m_rural = true;
    float x = 0.15f + 0.25f * s.rnd();
    for ( int i = 0; i < most && s.m_out.m_clothCount < s.m_out.m_clothCap; ++i )
    {
        const float r = s.rnd();
        ClothE      kind = r < 0.34f ? ClothE::SHIRT : r < 0.58f ? ClothE::TROUSERS : ClothE::SHEET;
        if ( saris && r > 0.62f && r < 0.9f ) kind = ClothE::SARI;
        if ( wraps && r > 0.62f && r < 0.9f ) kind = ClothE::SARONG;
        // The colours people wear there: a woman's dress for the long cloths, anyone's shirt and trousers for the rest.
        Look look = pickLook( lc, hash64( s.m_seed * 53 + ++s.m_n ) );
        if ( ( kind == ClothE::SARI || kind == ClothE::SARONG ) && !look.m_female )
            look = pickLook( lc, hash64( s.m_seed * 59 + ++s.m_n ) );
        Color c = look.m_topColor, d = look.m_accent;
        if ( kind == ClothE::TROUSERS ) c = look.m_bottomColor;
        if ( kind == ClothE::SHEET )
        {
            c = lerpColor( look.m_topColor, rgb( 240, 238, 230 ), 0.65f );
            d = look.m_topColor;
        }
        if ( kind == ClothE::SARONG ) d = scaleColor( c, 0.55f );
        const float size = s.range( 0.9f, 1.08f );
        float       width = 0.0f;
        switch ( kind )
        {
        case ClothE::SHIRT: width = 0.96f; break;
        case ClothE::TROUSERS: width = 0.45f; break;
        case ClothE::SHEET: width = 1.5f; break;
        case ClothE::SARI: width = 1.15f; break;
        case ClothE::SARONG: width = 0.9f; break;
        }
        if ( x + width * size > len - 0.1f )
        {
            // No room for this one: a narrow one if there is room for that.
            kind = ClothE::TROUSERS;
            c = look.m_bottomColor;
            width = 0.45f;
            if ( x + width * size > len - 0.1f ) break;
        }
        const float  t = ( x + 0.5f * width * size ) / len;
        Vector3      at = Vector3Lerp( a, b, t );
        at.y -= sag * 4.0f * t * ( 1.0f - t );
        hangCloth( s, kind, at, dir, c, d, size );
        x += width * size + s.range( 0.08f, 0.35f );
    }
}

/**
 * @brief A house of the lanes round the Mediterranean: plastered walls under a low tiled roof, on the face towards +z
 *        two balconies, on the others windows with shutters, and on the back (towards -z) the front door.
 * @param[in] wall      the wall's colour
 * @param[in] half      half its width across (x)
 * @param[in] halfLong  half its length (z)
 * @param[in] height    the wall's height
 * @return the model, its middle on the ground
 */
MeshBuilder lineHouseProto( Color wall, float half, float halfLong, float height )
{
    MeshBuilder m;
    m.box( Vector3{ 0.0f, height * 0.5f, 0.0f }, Vector3{ half, height * 0.5f, halfLong }, wall );
    const Color tiles = rgb( 172, 92, 58 ), glass = rgb( 60, 72, 86 ), shutter = rgb( 74, 104, 92 );
    m.box( Vector3{ 0.0f, height + 0.06f, 0.0f }, Vector3{ half + 0.3f, 0.06f, halfLong + 0.3f }, scaleColor( tiles, 0.7f ) );
    m.taperedBox( Vector3{ 0.0f, height + 0.12f, 0.0f }, Vector2{ half + 0.3f, halfLong + 0.3f },
                  Vector3{ 0.0f, height + 1.2f, 0.0f }, Vector2{ 0.04f, std::max( 0.1f, halfLong - half ) }, tiles );
    // The faces a car sees: a window with its shutters, across the wall at a, its sill at y, on the back or on an end.
    auto window = [&]( float a, float y, float out, bool end )
    {
        auto part = [&]( float at, float w, float h, float deep, Color col )
        {
            const Vector3 c = end ? Vector3{ out * ( half + deep ), y + 0.55f, at } : Vector3{ at, y + 0.55f, out * ( halfLong + deep ) };
            m.box( c, end ? Vector3{ deep, h, w } : Vector3{ w, h, deep }, col );
        };
        part( a, 0.36f, 0.55f, 0.02f, glass );
        part( a - 0.56f, 0.18f, 0.58f, 0.04f, shutter );
        part( a + 0.56f, 0.18f, 0.58f, 0.04f, shutter );
    };
    for ( float x : { -0.5f * half, 0.5f * half } ) window( x, 2.75f, -1.0f, false );
    window( 0.5f * half, 0.95f, -1.0f, false );
    m.box( Vector3{ -0.5f * half, 1.05f, -halfLong - 0.03f }, Vector3{ 0.45f, 1.05f, 0.03f }, rgb( 104, 70, 46 ) );
    m.box( Vector3{ -0.5f * half, 0.08f, -halfLong - 0.25f }, Vector3{ 0.6f, 0.08f, 0.25f }, rgb( 176, 168, 154 ) );
    for ( float out : { -1.0f, 1.0f } )
        for ( float z : { -0.5f * halfLong, 0.5f * halfLong } ) window( z, 2.75f, out, true );
    for ( float x : { -0.55f * half, 0.55f * half } )
    {
        // A window and, over each, a balcony with its rail on the face towards +z.
        m.box( Vector3{ x, 1.5f, halfLong + 0.01f }, Vector3{ 0.38f, 0.5f, 0.02f }, rgb( 60, 72, 86 ) );
        m.box( Vector3{ x, 2.9f, halfLong + 0.01f }, Vector3{ 0.38f, 0.5f, 0.02f }, rgb( 60, 72, 86 ) );
        m.box( Vector3{ x, 2.35f, halfLong + 0.4f }, Vector3{ 0.7f, 0.05f, 0.4f }, scaleColor( wall, 0.8f ) );
        const Color iron = rgb( 50, 54, 58 );
        for ( float dx : { -0.65f, 0.65f } )
            m.tube( Vector3{ x + dx, 2.4f, halfLong + 0.75f }, Vector3{ x + dx, 3.3f, halfLong + 0.75f }, 0.025f, 4, iron );
        m.tube( Vector3{ x - 0.65f, 3.3f, halfLong + 0.75f }, Vector3{ x + 0.65f, 3.3f, halfLong + 0.75f }, 0.025f, 4, iron );
    }
    return m;
}

/**
 * @brief Laundry on a line: between two poles in a yard beside the village's own houses; round the Mediterranean also
 *        across a lane, from balcony to balcony between two houses.
 * @param[in] s  the stage
 */
void washingLine( Stage &s )
{
    static const Color walls[] = { { 236, 230, 214, 255 }, { 214, 176, 120, 255 }, { 196, 128, 96, 255 },
                                   { 150, 176, 196, 255 }, { 220, 170, 160, 255 } };
    const Color wall = pick( walls, static_cast<uint64_t>( s.rnd() * 5.0f ) );
    const char *country = s.m_site.m_ctx.m_country;
    bool        lanes = false;   // whether the towns hang it across their lanes
    for ( const char *c : { "ITALY", "PORTUGAL", "SPAIN", "GREECE", "MALTA", "CROATIA" } )
        lanes = lanes || ( country && std::string( country ) == c );
    const bool  lane = s.rnd() < 0.5f && lanes;
    const Color wood = rgb( 120, 92, 64 );
    auto        pole = [&]( float u, float v, float height )
    {
        s.m_out.m_things->tube( s.pt( u, v, 0.0f ), s.pt( u, v, height ), 0.045f, 5, wood );
        return s.pt( u, v, height - 0.05f );
    };
    // The lines run slanted or across the road, so that the cloth shows its face to a car coming along it.
    if ( !lane )
    {
        // A yard: two poles, a line, and often a second.
        const float   span = s.range( 5.0f, 6.5f ), u0 = s.range( -3.0f, -1.0f ), v0 = s.range( 4.0f, 5.0f );
        const float   du = span * 0.55f, dv = span * 0.83f;
        const Vector3 a = pole( u0, v0, 2.35f ), b = pole( u0 + du, v0 + dv, 2.35f );
        hangLine( s, a, b, 0.22f, 6 );
        if ( s.rnd() < 0.6f )
        {
            const Vector3 c = pole( u0 + 2.0f, v0, 2.35f ), d = pole( u0 + 2.0f + du, v0 + dv, 2.35f );
            hangLine( s, c, d, 0.2f, 6 );
        }
    }
    else
    {
        // A lane between two houses that stand close, running along the road: lines across it from balcony to balcony.
        const float gap = s.range( 4.4f, 5.4f ), hl = 3.0f, hv = 6.0f, height = 5.0f;
        s.put( lineHouseProto( wall, 2.2f, hl, height ), 0.0f, hv, Pi * 0.5f );
        const Color other = pick( walls, static_cast<uint64_t>( s.rnd() * 5.0f ) );
        s.put( lineHouseProto( other, 2.2f, hl, height ), 0.0f, hv + 2.0f * hl + gap, -Pi * 0.5f );
        // Each house has two balconies, 0.75 m out of its wall, at 0.55 of its half width either side of its middle.
        for ( float du : { -1.21f, 1.21f } )
            hangLine( s, s.pt( du, hv + hl + 0.75f, 3.3f ), s.pt( du, hv + hl + gap - 0.75f, 3.3f ), 0.25f, 5 );
    }
}

/**
 * @brief A pole of wood standing on the ground.
 * @param[in] s       the stage
 * @param[in] u       along the road
 * @param[in] v       away from it
 * @param[in] height  its height (m)
 * @return the top
 */
Vector3 stagePole( Stage &s, float u, float v, float height )
{
    s.m_out.m_things->tube( s.pt( u, v, 0.0f ), s.pt( u, v, height ), 0.05f, 5, rgb( 120, 92, 64 ) );
    return s.pt( u, v, height - 0.05f );
}

/**
 * @brief The national flag on a pole in a garden beside the village's houses, the cloth waving in the wind (the flags of the border
 *        posts, Models.h).
 * @param[in] s  the stage
 */
void flagPole( Stage &s )
{
    const Models *models = s.m_site.m_models;
    const int     flag = s.m_site.m_ctx.m_country ? countryIndex( s.m_site.m_ctx.m_country ) : -1;
    if ( !models || flag < 0 || static_cast<size_t>( flag ) >= models->m_flags.size() ) return;
    // The village's own houses stand round it; the cloth shows its face to the road.
    s.put( models->m_flags[static_cast<size_t>( flag )], s.range( -2.0f, 0.0f ), s.range( 3.0f, 4.0f ), Pi * 0.5f,
           0.8f );
    s.line( -3.0f, 2.0f, 5.0f, 2.0f, 0.1f, rgb( 160, 150, 130 ), 0.05f );
}

/**
 * @brief Bunting: pennants (in Mexico cut paper) on a string between two poles, the string slanted to the road, the
 *        pennants waving in the wind.
 * @param[in] s   the stage
 * @param[in] sc  the scene (its option papel: cut paper)
 */
void bunting( Stage &s, const LifeScene &sc )
{
    const bool        papel = sc.m_option == "papel";
    const std::string country = s.m_site.m_ctx.m_country ? s.m_site.m_ctx.m_country : "";
    const bool        french = country == "FRANCE", british = s.m_site.m_ctx.m_fleet == FleetE::BRITISH;
    const float       span = s.range( 7.0f, 9.0f ), u0 = s.range( -4.0f, -2.5f ), v0 = s.range( 3.5f, 4.5f );
    const Vector3     a = stagePole( s, u0, v0, 3.8f ), b = stagePole( s, u0 + span * 0.6f, v0 + span * 0.8f, 3.8f );
    const float       sag = 0.4f;
    ropeLine( *s.m_out.m_things, a, b, sag );
    const Vector3 along = Vector3Subtract( b, a );
    const float   len = std::sqrt( along.x * along.x + along.z * along.z );
    const Vector3 dir{ along.x / len, 0.0f, along.z / len };
    static const Color flagTri[] = { { 0, 85, 164, 255 }, { 245, 245, 245, 255 }, { 239, 65, 53, 255 } };
    static const Color flagUnion[] = { { 200, 16, 46, 255 }, { 245, 245, 245, 255 }, { 1, 33, 105, 255 } };
    static const Color papelPaints[] = { { 236, 40, 130, 255 }, { 255, 140, 20, 255 }, { 20, 180, 190, 255 },
                                         { 70, 190, 70, 255 },  { 250, 220, 40, 255 }, { 150, 70, 200, 255 } };
    MeshBuilder &m = *s.m_out.m_things;
    const int    n = static_cast<int>( len / 0.5f );
    for ( int i = 0; i < n; ++i )
    {
        const float t = ( static_cast<float>( i ) + 0.5f ) / static_cast<float>( n );
        Vector3     at = Vector3Lerp( a, b, t );
        at.y -= sag * 4.0f * t * ( 1.0f - t );
        const Color c =
            papel ? papelPaints[i % 6] : french ? flagTri[i % 3] : british ? flagUnion[i % 3] : Paints[( i * 3 ) % 8];
        const float hw = papel ? 0.16f : 0.17f, h = papel ? 0.3f : 0.4f;
        auto        p = [&]( float x, float y ) { return Vector3{ at.x + dir.x * x, at.y - y, at.z + dir.z * x }; };
        const size_t first = m.vertexCount();
        if ( papel )
        {
            clothQuad( m, p( -hw, 0.0f ), p( hw, 0.0f ), p( hw, h ), p( -hw, h ), c );
            // The cut-out in the middle: a small diamond of the sky shows through (the paper's other tone).
            clothQuad( m, p( 0.0f, 0.08f ), p( 0.07f, 0.15f ), p( 0.0f, 0.22f ), p( -0.07f, 0.15f ), scaleColor( c, 1.35f ) );
        }
        else
        {
            m.tri( p( -hw, 0.0f ), p( hw, 0.0f ), p( 0.0f, h ), c );
            m.tri( p( 0.0f, h ), p( hw, 0.0f ), p( -hw, 0.0f ), c );
        }
        m.swayFrom( first, at.y, at.y - h, 1.0f );
    }
}

/**
 * @brief A row of a crop laid along the road: cuts of a model every few metres.
 * @param[in] s      the stage
 * @param[in] proto  one cut, 3 m long, its length along z
 * @param[in] u0     where the row starts
 * @param[in] u1     where it ends
 * @param[in] v      its distance from the road
 */
void cropRow( Stage &s, const MeshBuilder &proto, float u0, float u1, float v )
{
    for ( float u = u0 + 1.5f; u < u1; u += 3.0f ) s.put( proto, u, v, 0.0f );
}

/**
 * @brief A flooded paddy: water between bunds, rows of seedlings, people bent over in conical hats.
 * @param[in] s   the stage
 * @param[in] sc  the scene
 */
void paddy( Stage &s, const LifeScene &sc )
{
    const Color mud = { 118, 112, 84, 255 };
    s.patch( -14.0f, 3.0f, 14.0f, 21.0f, mud, 0.06f );
    s.patch( -13.4f, 3.6f, 13.4f, 20.4f, rgb( 112, 146, 148 ), 0.1f, Mat{ 0.0f, 0.7f } );
    for ( int r = 0; r < 6; ++r ) s.line( -13.0f, 5.0f + 2.6f * static_cast<float>( r ), 13.0f, 5.0f + 2.6f * static_cast<float>( r ), 0.5f, rgb( 96, 156, 70 ), 0.14f );
    const int n = 4 + static_cast<int>( s.rnd() * 3.0f );
    for ( int i = 0; i < n; ++i )
    {
        Who w;
        w.m_pose = PoseE::BEND;
        w.m_lift = -0.1f;
        if ( sc.m_option == "conical" )
        {
            w.m_setHead = true;
            w.m_head = HeadE::CONICAL;
            w.m_accent = rgb( 214, 192, 120 );
        }
        s.person( s.range( -11.0f, 11.0f ), 6.2f + 2.6f * static_cast<float>( i % 5 ) + s.range( -0.4f, 0.4f ), s.rnd() < 0.5f ? 0.0f : Pi, w );
    }
}

/**
 * @brief Tea picking: rows of tea bushes with pickers between them, baskets on their backs.
 * @param[in] s  the stage
 */
void teaPicking( Stage &s )
{
    MeshBuilder bush;
    teaRow( bush, { 0.0f, 0.0f, -1.5f }, { 0.0f, 0.0f, 1.5f }, { 0.6f, 0.0f, 0.0f }, 0.66f, 2, rgb( 82, 140, 60 ), rgb( 54, 104, 46 ), 5 );
    for ( int r = 0; r < 7; ++r ) cropRow( s, bush, -14.0f, 14.0f, 5.0f + 1.5f * static_cast<float>( r ) );
    const int n = 4 + static_cast<int>( s.rnd() * 3.0f );
    for ( int i = 0; i < n; ++i )
    {
        Who w;
        w.m_pose = PoseE::BEND_SLIGHT;
        w.m_hold = HoldE::BASKET;
        w.m_female = s.rnd() < 0.8f;
        const int lane = i % 4;
        s.person( s.range( -12.0f, 12.0f ), 5.75f + 1.5f * static_cast<float>( lane ), lane % 2 ? Pi * 0.5f : -Pi * 0.5f + 0.0f, w );
    }
}

/**
 * @brief The grape harvest: rows of vines in their autumn colours, pickers between them, crates of grapes.
 * @param[in] s  the stage
 */
void grapeHarvest( Stage &s )
{
    for ( int r = 0; r < 4; ++r )
    {
        const Color leaf = r % 2 ? rgb( 184, 150, 54 ) : rgb( 150, 120, 50 );
        const MeshBuilder vine = vineProto( 3.2f, lerpColor( leaf, rgb( 150, 60, 44 ), 0.25f * static_cast<float>( r % 3 ) ) );
        cropRow( s, vine, -14.0f, 14.0f, 4.0f + 3.0f * static_cast<float>( r ) );
    }
    const Color grapes = s.rnd() < 0.6f ? rgb( 70, 36, 78 ) : rgb( 190, 200, 110 );
    for ( int i = 0; i < 4; ++i ) s.put( crateProto( grapes ), -13.0f + 0.7f * static_cast<float>( i % 2 ), 2.6f, 0.0f, 1.0f, 0.24f * static_cast<float>( i / 2 ) );
    const int n = 4 + static_cast<int>( s.rnd() * 3.0f );
    for ( int i = 0; i < n; ++i )
    {
        Who w;
        w.m_pose = i % 3 == 0 ? PoseE::CROUCH : PoseE::BEND_SLIGHT;
        w.m_hold = HoldE::KNIFE;
        s.person( s.range( -12.0f, 12.0f ), 5.5f + 3.0f * static_cast<float>( i % 3 ), i % 2 ? Pi * 0.5f : -Pi * 0.5f, w );
    }
    Who carrier;
    carrier.m_pose = PoseE::WALK;
    carrier.m_hold = HoldE::BASKET;
    s.person( -9.0f, 2.2f, 0.0f, carrier );
}

/**
 * @brief Hay making: a mown meadow with swaths and cocks, people with pitchforks and rakes.
 * @param[in] s  the stage
 */
void hayMaking( Stage &s )
{
    s.patch( -14.0f, 3.0f, 14.0f, 21.0f, lerpColor( s.m_site.m_tone, rgb( 196, 184, 104 ), 0.55f ), 0.05f );
    for ( int r = 0; r < 5; ++r ) s.line( -13.0f, 5.0f + 3.2f * static_cast<float>( r ), 13.0f, 5.0f + 3.2f * static_cast<float>( r ), 1.0f, rgb( 208, 190, 112 ), 0.08f );
    for ( int i = 0; i < 4; ++i ) s.put( cockProto(), s.range( -12.0f, 12.0f ), s.range( 5.0f, 19.0f ), 0.0f );
    const int n = 3 + static_cast<int>( s.rnd() * 3.0f );
    for ( int i = 0; i < n; ++i )
    {
        Who w;
        w.m_pose = i % 3 == 2 ? PoseE::BEND_SLIGHT : PoseE::STAND;
        w.m_hold = HoldE::TOOL;
        w.m_pose = i % 2 ? PoseE::BEND_SLIGHT : PoseE::WALK;
        s.person( s.range( -11.0f, 11.0f ), s.range( 4.5f, 18.0f ), s.range( -Pi, Pi ), w );
    }
}

/**
 * @brief A shepherd or herder with a flock or a herd and a dog lying near.
 * @param[in] s   the stage
 * @param[in] sc  the scene
 */
void shepherd( Stage &s, const LifeScene &sc )
{
    PropKindE kind = PropKindE::SHEEP;
    int       count = 10;
    float     size = 1.0f;
    if ( sc.m_option == "cow" )
        kind = PropKindE::COW, count = 6;
    else if ( sc.m_option == "camel" )
        kind = PropKindE::CAMEL, count = 4;
    else if ( sc.m_option == "llama" )
        kind = PropKindE::LLAMA, count = 6;
    else if ( sc.m_option == "yak" )
        kind = PropKindE::YAK, count = 5;
    else if ( sc.m_option == "horse" )
        kind = PropKindE::HORSE, count = 4;
    else if ( sc.m_option == "goat" )
        count = 9;
    MeshBuilder goats[3];   // goats are no prop: standing, grazing and walking ones of their own
    if ( sc.m_option == "goat" )
        for ( int k = 0; k < 3; ++k )
        {
            AnimalSpec goat;
            goat.m_kind = "goat";
            goat.m_pose = k == 0 ? AnimalPoseE::STAND : k == 1 ? AnimalPoseE::GRAZE : AnimalPoseE::WALK;
            goat.m_herd = true;
            goat.m_key = static_cast<uint64_t>( k + 1 );
            buildAnimal( goats[k], goat );
        }
    for ( int i = 0; i < count; ++i )
    {
        const MeshBuilder *a = sc.m_option == "goat" ? &goats[i % 3]
                                                     : animalOf( s.m_site.m_models, kind, static_cast<uint64_t>( s.rnd() * 1000.0f ) );
        if ( !a ) break;
        const float ang = s.range( 0.0f, Tau ), r = s.range( 0.5f, 6.5f );
        const float u = std::cos( ang ) * r, v = 10.0f + std::sin( ang ) * r * 0.8f, face = s.range( -Pi, Pi ), sz = size * s.range( 0.9f, 1.08f );
        s.m_out.m_things->append( *a, s.pt( u, v ), s.yaw( face ), sz );
    }
    Who w;
    w.m_pose = PoseE::STAND;
    w.m_hold = HoldE::STAFF;
    s.person( 7.5f, 7.0f, std::atan2( 3.0f, -7.0f ), w );
    s.put( dogProto( rgb( 60, 52, 44 ), true ), 6.2f, 6.2f, s.range( -Pi, Pi ) );
}

/**
 * @brief Sugar cane: a tall standing block with a cleared strip in front, cutters with machetes, stacks of cut cane.
 * @param[in] s  the stage
 */
void caneCutting( Stage &s )
{
    const MeshBuilder cane = rowProto( 3.2f, 0.9f, 2.7f, rgb( 120, 150, 60 ), rgb( 150, 172, 70 ) );
    for ( int r = 0; r < 3; ++r ) cropRow( s, cane, -14.0f, 14.0f, 11.0f + 1.9f * static_cast<float>( r ) );
    s.patch( -14.0f, 3.0f, 14.0f, 9.8f, lerpColor( s.m_site.m_tone, rgb( 170, 150, 100 ), 0.5f ), 0.05f );
    for ( int i = 0; i < 3; ++i ) s.put( caneStackProto(), s.range( -10.0f, 10.0f ), s.range( 4.0f, 6.0f ), Pi * 0.5f );
    const int n = 3 + static_cast<int>( s.rnd() * 3.0f );
    for ( int i = 0; i < n; ++i )
    {
        Who w;
        w.m_pose = PoseE::BEND;
        w.m_hold = HoldE::MACHETE;
        w.m_male = s.rnd() < 0.85f;
        s.person( s.range( -11.0f, 11.0f ), s.range( 7.2f, 9.2f ), Pi * 0.5f, w );
    }
}

/**
 * @brief Cotton: rows of plants with open bolls, pickers bent between them with long sacks, a cotton module.
 * @param[in] s  the stage
 */
void cottonPicking( Stage &s )
{
    const MeshBuilder plants = cottonProto( 3.2f );
    for ( int r = 0; r < 4; ++r ) cropRow( s, plants, -14.0f, 14.0f, 5.0f + 1.7f * static_cast<float>( r ) );
    s.put( moduleProto(), 12.0f, 14.0f, 0.0f );
    const int n = 3 + static_cast<int>( s.rnd() * 3.0f );
    for ( int i = 0; i < n; ++i )
    {
        Who w;
        w.m_pose = i % 2 ? PoseE::BEND : PoseE::BEND_SLIGHT;
        w.m_hold = HoldE::SACK;
        s.person( s.range( -11.0f, 9.0f ), 5.85f + 1.7f * static_cast<float>( i % 3 ), Pi * 0.5f, w );
    }
}

/**
 * @brief A yard with hens and a rooster pecking about.
 * @param[in] s  the stage
 */
void chickens( Stage &s )
{
    static const Color coats[] = { { 150, 90, 50, 255 }, { 232, 226, 210, 255 }, { 70, 56, 48, 255 }, { 190, 130, 70, 255 } };
    const int          n = 4 + static_cast<int>( s.rnd() * 3.0f );
    for ( int i = 0; i < n; ++i )
        s.put( henProto( pick( coats, static_cast<uint64_t>( s.rnd() * 4.0f ) ), s.rnd() < 0.5f ), s.range( -3.5f, 3.5f ), s.range( 1.0f, 6.0f ),
               s.range( -Pi, Pi ), i == 0 ? 1.25f : 1.0f );
}

/**
 * @brief Dogs by the road, lying in the shade or standing about.
 * @param[in] s  the stage
 */
void dogs( Stage &s )
{
    const int n = 1 + ( s.rnd() > 0.55f ? 1 : 0 );
    // Where the dogs roam free, the scene only says where they lie: the runtime dogs (Critters.h) are drawn there.
    const bool free = s.m_out.m_dogs && s.rnd() < lifeShare( LifeKindE::STRAYS, s.m_site.m_ctx );
    for ( int i = 0; i < n; ++i )
    {
        const uint8_t coat = static_cast<uint8_t>( s.rnd() * 4.0f ) & 3;
        const bool    lying = s.rnd() < 0.7f;
        const float   u = s.range( -2.0f, 2.0f ) + 2.5f * static_cast<float>( i ), v = s.range( 0.8f, 3.5f ),
                      theta = s.range( -Pi, Pi );
        if ( free )
            s.m_out.m_dogs->push_back( { u, v, theta, coat, lying } );
        else
            s.put( dogProto( lifeDogCoat( coat ), lying ), u, v, theta );
    }
}

}   // namespace

bool lifePerson( const LifeSite &site, LifeOut &out, uint64_t seed, float theta, LifeDoingE doing )
{
    if ( !out.m_people || !site.m_ground ) return false;
    Stage s{ site, out, seed };
    Who   w;
    w.m_pose = doing == LifeDoingE::SITS ? PoseE::SIT_BENCH : doing == LifeDoingE::ANGLES ? PoseE::ROD : PoseE::STAND;
    w.m_hold = doing == LifeDoingE::ANGLES ? HoldE::ROD : HoldE::NONE;
    return s.person( 0.0f, 0.0f, theta, w );
}

bool lifeBuild( const LifeScene &scene, const LifeSite &site, LifeOut &out )
{
    if ( !out.m_things || !out.m_people || !site.m_ground ) return false;
    Stage s{ site, out, hash64( site.m_seed + static_cast<uint64_t>( scene.m_kind ) * 977 ) };
    const int    before = out.m_peopleCount, clothBefore = out.m_clothCount;
    const size_t thingsBefore = out.m_things->triangleCount();
    switch ( scene.m_kind )
    {
    case LifeKindE::CAFE: cafe( s ); break;
    case LifeKindE::STREET_FOOD: streetFood( s ); break;
    case LifeKindE::TEA_HOUSE: teaHouse( s ); break;
    case LifeKindE::BENCH: bench( s ); break;
    case LifeKindE::BUS_STOP: busStop( s ); break;
    case LifeKindE::FOOTBALL: football( s ); break;
    case LifeKindE::CRICKET: cricket( s ); break;
    case LifeKindE::BASEBALL: baseball( s ); break;
    case LifeKindE::BASKETBALL: basketball( s ); break;
    case LifeKindE::KITES: kites( s ); break;
    case LifeKindE::PETANQUE: petanque( s ); break;
    case LifeKindE::TAI_CHI: taiChi( s ); break;
    case LifeKindE::TABLE_TENNIS: tableTennis( s ); break;
    case LifeKindE::TAKRAW: takraw( s ); break;
    case LifeKindE::HURLING: hurling( s ); break;
    case LifeKindE::ICE_HOCKEY: iceHockey( s ); break;
    case LifeKindE::ANGLERS: anglers( s ); break;
    case LifeKindE::WASHING: washing( s ); break;
    case LifeKindE::SWIMMERS: swimmers( s ); break;
    case LifeKindE::BOAT_LAUNCH: boatLaunch( s ); break;
    case LifeKindE::CATTLE_BATH: cattleBath( s, scene ); break;
    case LifeKindE::BATHING: bathing( s ); break;
    case LifeKindE::PADDY: paddy( s, scene ); break;
    case LifeKindE::TEA_PICKING: teaPicking( s ); break;
    case LifeKindE::GRAPE_HARVEST: grapeHarvest( s ); break;
    case LifeKindE::HAY_MAKING: hayMaking( s ); break;
    case LifeKindE::SHEPHERD: shepherd( s, scene ); break;
    case LifeKindE::CANE_CUTTING: caneCutting( s ); break;
    case LifeKindE::COTTON_PICKING: cottonPicking( s ); break;
    case LifeKindE::CHICKENS: chickens( s ); break;
    case LifeKindE::DOGS: dogs( s ); break;
    case LifeKindE::WASHING_LINE: washingLine( s ); break;
    case LifeKindE::FLAG_POLE: flagPole( s ); break;
    case LifeKindE::BUNTING: bunting( s, scene ); break;
    case LifeKindE::SELLERS:
    case LifeKindE::STORKS:
    case LifeKindE::RIDERS:
    case LifeKindE::STRAYS:   // (a share of DOGS)
    case LifeKindE::COUNT: return false;
    }
    return out.m_peopleCount > before || out.m_things->triangleCount() > thingsBefore || out.m_clothCount > clothBefore;
}

void lifeSeller( LifeOut &out, const LifeContext &ctx, uint64_t seed, Vector3 pos, float yaw )
{
    if ( !out.m_people || out.m_peopleCount >= out.m_cap ) return;
    LookContext lc;
    lc.m_fleet = ctx.m_fleet;
    lc.m_country = ctx.m_country;
    lc.m_region = ctx.m_region;
    lc.m_place = ctx.m_is.m_key;
    lc.m_winter = ctx.m_winter;
    lc.m_rural = true;
    Look look = pickLook( lc, hash64( seed ) );
    look.m_carry = CarryE::NONE;
    look.m_umbrella = false;
    look.m_extras = static_cast<uint8_t>( look.m_extras | ExtraApron );
    FigurePose fp = poseOf( PoseE::STAND, hashFloat( seed, 3 ) );
    fp.m_arm[0] = fp.m_arm[1] = 28.0f * Deg;
    fp.m_elbow[0] = fp.m_elbow[1] = 55.0f * Deg;
    auto move = [&fp]( Vector3 p, int limb, float ) { return poseVertex( fp, p, limb ); };
    out.m_people->appendPosed( figureOf( look ), move, pos, yaw, 0.98f + 0.06f * hashFloat( seed, 4 ) );
    ++out.m_peopleCount;
}

void lifeStorkNest( MeshBuilder &things, uint64_t seed, Vector3 pos, float yaw )
{
    things.append( nestProto( seed ), pos, yaw, 1.0f );
}

float lifeShare( LifeKindE kind, const LifeContext &ctx )
{
    if ( switchedOff() ) return 0.0f;
    for ( const LifeScene &s : scenes() )
        if ( s.m_kind == kind && lifeBelongs( s, ctx ) ) return s.m_chance;
    return 0.0f;
}

bool lifeIsStand( const std::string &name )
{
    auto ends = [&]( const char *tail )
    {
        const size_t n = std::strlen( tail );
        return name.size() > n && name.compare( name.size() - n, n, tail ) == 0;
    };
    return name.rfind( "STAND_", 0 ) == 0 || ends( "_STAND" ) || ends( "_STALL" ) || ends( "_MARKET" );
}

MeshBuilder lifeDog( Color coat, bool lying )
{
    return dogProto( coat, lying );
}

Color lifeDogCoat( int coat )
{
    static const Color coats[] = { { 176, 140, 94, 255 }, { 60, 52, 46, 255 }, { 226, 220, 208, 255 }, { 120, 84, 56, 255 } };
    return coats[coat & 3];
}

bool lifeSellerSpot( const MeshBuilder &shape, float &x, float &z, bool &behind )
{
    constexpr float Body = 0.25f;                       // a person's radius (m)
    constexpr float FeetY = 0.15f, HeadY = 1.6f;        // what is solid between the feet and the head is in the way
    constexpr float CounterLo = 0.7f, CounterHi = 1.3f; // a counter's height
    Vector3         lo{}, hi{};
    if ( !shape.bounds( lo, hi ) ) return false;
    const BlockGrid solid( shape, 0.5f );   // (thousands of spots are asked)
    // The counter: the solid at table height, and where along the shape it reaches.
    float zLo = 1e9f, zHi = -1e9f;
    for ( float u = lo.x; u <= hi.x; u += 0.1f )
        for ( float w = lo.z; w <= hi.z; w += 0.1f )
            if ( solid.blocked( u, w, 0.05f, CounterLo, CounterHi ) )
            {
                zLo = std::min( zLo, w );
                zHi = std::max( zHi, w );
            }
    const bool  counter = zHi >= zLo;
    const float zc = counter ? 0.5f * ( zLo + zHi ) : 0.5f * ( lo.z + hi.z );
    auto        free = [&]( float u, float w ) { return !solid.blocked( u, w, Body, FeetY, HeadY ); };
    if ( counter )
    {
        // Behind the counter: the nearest free spot to its middle that has a broad counter right in front of it (a post
        // is not one), found from the road side backwards.
        const float reach = std::max( 0.0f, 0.5f * ( zHi - zLo ) );
        for ( float dz = 0.0f; dz <= reach + 0.001f; dz += 0.15f )
            for ( float sign : { 1.0f, -1.0f } )
            {
                if ( dz == 0.0f && sign < 0.0f ) continue;
                const float w = zc + sign * dz;
                for ( float u = hi.x + 0.3f; u >= lo.x - 1.0f; u -= 0.05f )
                {
                    if ( !free( u, w ) ) continue;
                    bool ahead = false;
                    for ( float d = 0.25f; d <= 1.0f && !ahead; d += 0.15f )
                        ahead = solid.blocked( u + d, w - 0.3f, 0.05f, CounterLo, CounterHi ) &&
                                solid.blocked( u + d, w, 0.05f, CounterLo, CounterHi ) &&
                                solid.blocked( u + d, w + 0.3f, 0.05f, CounterLo, CounterHi );
                    if ( !ahead ) continue;
                    x = u;
                    z = w;
                    behind = u >= lo.x - 0.05f;
                    return true;
                }
            }
    }
    // Beside it, away from the road: behind the back of the shape.
    x = lo.x - 0.55f;
    z = zc;
    for ( int k = 0; k < 4 && !free( x, z ); ++k ) x -= 0.3f;
    behind = false;
    return true;
}

uint8_t lifeRider( const LifeContext &ctx, float &share )
{
    share = 0.0f;
    if ( switchedOff() ) return RideNone;
    for ( const LifeScene &s : scenes() )
        if ( s.m_kind == LifeKindE::RIDERS && lifeBelongs( s, ctx ) )
        {
            share = s.m_chance;
            return s.m_option == "rickshaw" ? RideRickshaw : s.m_option == "cart" ? RideCart : RideBicycle;
        }
    return RideNone;
}

namespace
{

/**
 * @brief A wheel standing in the plane x = const: a rim of rods and spokes.
 * @param[in,out] m       where it goes
 * @param[in]     centre  its hub
 * @param[in]     radius  its radius
 * @param[in]     tyre    the tyre's colour
 */
void wheelOf( MeshBuilder &m, Vector3 centre, float radius, Color tyre )
{
    for ( int i = 0; i < 20; ++i )   // round, as the wheels of the cars are
    {
        const float a0 = Tau * static_cast<float>( i ) / 20.0f, a1 = Tau * static_cast<float>( i + 1 ) / 20.0f;
        m.tube( Vector3{ centre.x, centre.y + std::cos( a0 ) * radius, centre.z + std::sin( a0 ) * radius },
                Vector3{ centre.x, centre.y + std::cos( a1 ) * radius, centre.z + std::sin( a1 ) * radius }, 0.022f, 4, tyre );
    }
    m.tube( Vector3{ centre.x, centre.y - radius, centre.z }, Vector3{ centre.x, centre.y + radius, centre.z }, 0.006f, 3, rgb( 190, 190, 196 ) );
    m.tube( Vector3{ centre.x, centre.y, centre.z - radius }, Vector3{ centre.x, centre.y, centre.z + radius }, 0.006f, 3, rgb( 190, 190, 196 ) );
}

/**
 * @brief A bicycle without its rider, its wheels on y = 0, its front towards +z.
 * @param[in,out] m      where it goes
 * @param[in]     frame  the frame's colour
 * @param[in]     rack   a carrier behind the saddle with a load on it
 */
void bicycleOf( MeshBuilder &m, Color frame, bool rack )
{
    const Color tyre = rgb( 34, 34, 38 ), dark = scaleColor( frame, 0.7f );
    wheelOf( m, Vector3{ 0.0f, 0.34f, 0.55f }, 0.34f, tyre );
    wheelOf( m, Vector3{ 0.0f, 0.34f, -0.55f }, 0.34f, tyre );
    m.tube( Vector3{ 0.0f, 0.34f, -0.55f }, Vector3{ 0.0f, 0.3f, 0.0f }, 0.02f, 4, frame );
    m.tube( Vector3{ 0.0f, 0.3f, 0.0f }, Vector3{ 0.0f, 0.34f, 0.55f }, 0.02f, 4, frame );
    m.tube( Vector3{ 0.0f, 0.3f, 0.0f }, Vector3{ 0.0f, 0.88f, 0.42f }, 0.024f, 4, frame );
    m.tube( Vector3{ 0.0f, 0.3f, -0.0f }, Vector3{ 0.0f, 0.78f, -0.18f }, 0.022f, 4, dark );
    m.tube( Vector3{ 0.0f, 0.78f, -0.18f }, Vector3{ 0.0f, 0.34f, -0.55f }, 0.018f, 4, dark );
    m.tube( Vector3{ 0.0f, 0.88f, 0.42f }, Vector3{ 0.0f, 0.34f, 0.55f }, 0.02f, 4, dark );
    m.tube( Vector3{ 0.0f, 0.86f, 0.42f }, Vector3{ 0.0f, 1.0f, 0.4f }, 0.02f, 4, dark );
    m.tube( Vector3{ -0.27f, 1.02f, 0.4f }, Vector3{ 0.27f, 1.02f, 0.4f }, 0.017f, 4, rgb( 60, 60, 64 ) );
    m.box( Vector3{ 0.0f, 0.82f, -0.2f }, Vector3{ 0.055f, 0.02f, 0.11f }, rgb( 40, 36, 34 ) );
    if ( rack )
    {
        m.box( Vector3{ 0.0f, 0.62f, -0.62f }, Vector3{ 0.13f, 0.015f, 0.2f }, dark );
        m.box( Vector3{ 0.0f, 0.78f, -0.62f }, Vector3{ 0.16f, 0.14f, 0.2f }, rgb( 168, 130, 84 ) );
    }
}

}   // namespace

const char *const ActNames[static_cast<size_t>( ActE::COUNT )] = {
    "stand", "watch",  "walk",     "sit",   "ground", "cross", "squat",  "crouch", "kneel",
    "bend",  "stoop",  "ride",     "armup", "thumb",  "wave",  "flute",  "guitar", "drum",
    "hold",  "head",   "shoulder", "throw", "kick",   "swing", "push",   "skate",  "swim",
};

namespace
{

/**
 * @brief The pose of a person of a data shape, without the places their hands reach for.
 * @param[in] spec  the person
 * @return the angles
 */
FigurePose actPose( const PersonSpec &spec )
{
    const float k = hashFloat( spec.m_key, 11 );
    FigurePose  p;
    auto        arms = [&]( float a0, float a1, float e0, float e1 )
    {
        p.m_arm[0] = a0 * Deg, p.m_arm[1] = a1 * Deg;
        p.m_elbow[0] = e0 * Deg, p.m_elbow[1] = e1 * Deg;
    };
    // The legs for hips at a height: the thigh level or as steep as it must be, the foot on the ground.
    auto legs = [&]( float hip )
    {
        const float thigh = std::acos( clampf( ( hip - 0.43f ) / 0.47f, -0.45f, 1.0f ) );
        const float shin = std::acos( clampf( ( hip - 0.47f * std::cos( thigh ) ) / 0.43f, -1.0f, 1.0f ) );
        p.m_thigh[0] = p.m_thigh[1] = thigh;
        p.m_knee[0] = p.m_knee[1] = thigh + shin;
        p.m_drop = HipY - hip;
    };
    switch ( spec.m_act )
    {
    case ActE::STAND: return poseOf( PoseE::STAND, k );
    case ActE::WATCH: return poseOf( PoseE::WATCH, k );
    case ActE::WALK: return poseOf( PoseE::WALK, k );
    case ActE::SIT:
        legs( ( spec.m_seat < 0.0f ? 0.45f : spec.m_seat / spec.m_scale ) + 0.08f );
        p.m_lean = ( 4.0f + 6.0f * k ) * Deg;
        arms( 30, 30, 55, 55 );
        return p;
    case ActE::RIDE:
        p.m_drop = HipY - ( ( spec.m_seat < 0.0f ? 1.3f : spec.m_seat / spec.m_scale ) + 0.08f );
        p.m_thigh[0] = p.m_thigh[1] = 62.0f * Deg;
        p.m_knee[0] = p.m_knee[1] = 68.0f * Deg;
        p.m_spread[0] = p.m_spread[1] = 24.0f * Deg;
        p.m_lean = 8.0f * Deg;
        arms( 38, 38, 45, 45 );
        return p;
    case ActE::GROUND: return poseOf( PoseE::SIT_GROUND, k );
    case ActE::CROSS:
        p = poseOf( PoseE::SIT_GROUND, k );
        p.m_thigh[0] = p.m_thigh[1] = 92.0f * Deg;
        p.m_knee[0] = p.m_knee[1] = 182.0f * Deg;
        p.m_spread[0] = p.m_spread[1] = 46.0f * Deg;
        p.m_drop = 0.76f;
        p.m_lean = 8.0f * Deg;
        arms( 22, 22, 50, 50 );
        return p;
    case ActE::SQUAT: return poseOf( PoseE::CROUCH, k );
    case ActE::CROUCH: return poseOf( PoseE::PETANQUE, k );
    case ActE::KNEEL:
        p = poseOf( PoseE::KNEEL, k );
        p.m_knee[0] = p.m_knee[1] = 112.0f * Deg;   // (the shins up a little, or the toes are under the ground)
        return p;
    case ActE::BEND: return poseOf( PoseE::BEND, k );
    case ActE::STOOP: return poseOf( PoseE::BEND_SLIGHT, k );
    case ActE::ARMUP: return poseOf( PoseE::ARM_UP, k );
    case ActE::THROW: return poseOf( PoseE::THROW, k );
    case ActE::KICK: return poseOf( PoseE::KICK, k );
    case ActE::SWING: return poseOf( PoseE::SWING, k );
    case ActE::PUSH: return poseOf( PoseE::PUSH, k );
    case ActE::SKATE: return poseOf( PoseE::SKATE, k );
    case ActE::SWIM: return poseOf( PoseE::SWIM, k );
    default: break;
    }
    p = poseOf( PoseE::STAND, k );
    switch ( spec.m_act )
    {
    case ActE::THUMB:
        p.m_out[0] = 74.0f * Deg;
        p.m_arm[0] = 18.0f * Deg;
        p.m_elbow[0] = 14.0f * Deg;
        break;
    case ActE::WAVE:
        p.m_out[0] = 96.0f * Deg;
        p.m_arm[0] = 40.0f * Deg;
        p.m_elbow[0] = 100.0f * Deg;
        break;
    case ActE::FLUTE: arms( 62, 62, 116, 116 ); break;
    case ActE::GUITAR:
        arms( 18, 34, 92, 74 );
        p.m_out[0] = 24.0f * Deg;
        break;
    case ActE::DRUM: arms( 22, 22, 74, 74 ); break;
    case ActE::HOLD: arms( 34, 34, 62, 62 ); break;
    case ActE::HEAD:
        arms( 148, 148, 34, 34 );
        p.m_out[0] = p.m_out[1] = 14.0f * Deg;
        break;
    case ActE::SHOULDER:
        p.m_arm[0] = 56.0f * Deg;
        p.m_elbow[0] = 128.0f * Deg;
        break;
    default: break;
    }
    return p;
}

/**
 * @brief A place of the data shape in the person's own coordinates.
 * @param[in] spec  the person
 * @param[in] at    the place
 * @return it as the figure sees it
 */
Vector3 ownFrame( const PersonSpec &spec, Vector3 at )
{
    const Vector3 d = Vector3Scale( Vector3Subtract( at, spec.m_pos ), 1.0f / spec.m_scale );
    const Vector3 fwd = headingForward( spec.m_yaw ), left = Vector3Negate( headingRight( spec.m_yaw ) );
    return Vector3{ d.x * left.x + d.z * left.z, d.y, d.x * fwd.x + d.z * fwd.z };
}

/**
 * @brief Turns the arms of a pose until the hands are as near as they get to the places they reach for.
 * @param[in]     spec  the person
 * @param[in,out] p     the pose
 */
void reach( const PersonSpec &spec, FigurePose &p )
{
    if ( spec.m_hands.empty() ) return;
    Vector3 aim[2] = { ownFrame( spec, spec.m_hands.front() ), ownFrame( spec, spec.m_hands.back() ) };
    int     first = 0, last = 1;
    if ( spec.m_hands.size() == 1 )
        first = last = aim[0].x > 0.02f ? 1 : 0;
    else if ( aim[0].x > aim[1].x )
        std::swap( aim[0], aim[1] );
    for ( int side = first; side <= last; ++side )
    {
        const Vector3 to = aim[side];
        auto          off = [&]( float arm, float elbow, float out )
        {
            p.m_arm[side] = arm * Deg, p.m_elbow[side] = elbow * Deg, p.m_out[side] = out * Deg;
            return Vector3Distance( handOf( p, side ), to ) + 0.0004f * std::abs( out ) + 0.0001f * std::abs( arm );
        };
        float best = 1e9f, at[3] = { 0, 0, 0 };
        for ( float a = -50.0f; a <= 170.0f; a += 20.0f )
            for ( float e = 0.0f; e <= 140.0f; e += 20.0f )
                for ( float o = -20.0f; o <= 80.0f; o += 20.0f )
                    if ( const float d = off( a, e, o ); d < best ) best = d, at[0] = a, at[1] = e, at[2] = o;
        for ( float step = 8.0f; step >= 2.0f; step *= 0.5f )
            for ( int axis = 0; axis < 3; ++axis )
                for ( float way : { -1.0f, 1.0f } )
                {
                    float t[3] = { at[0], at[1], at[2] };
                    t[axis] += way * step;
                    if ( t[1] < 0.0f || t[1] > 150.0f ) continue;
                    if ( const float d = off( t[0], t[1], t[2] ); d < best ) best = d, at[axis] = t[axis];
                }
        off( at[0], at[1], at[2] );
    }
}

/**
 * @brief A colour for the next of a group: the hue turned on (a different one for every copy), about as dark; white,
 *        black and grey only a shade and a tint apart.
 * @param[in] c     the colour the line names
 * @param[in] copy  which one of the group (1 the second)
 * @param[in] seed  the person's number
 * @return the colour
 */
Color otherColor( Color c, int copy, uint64_t seed )
{
    Vector3     hsv = ColorToHSV( c );
    const float u = hashFloat( seed, 1 ), v = hashFloat( seed, 2 );
    if ( hsv.y < 0.18f )
    {
        hsv.x = 360.0f * u;
        hsv.y = hsv.y + 0.16f * v;
        hsv.z = clampf( hsv.z * ( 0.8f + 0.28f * hashFloat( seed, 3 ) ), 0.08f, 0.96f );
    }
    else
    {
        hsv.x = std::fmod( hsv.x + 137.5f * static_cast<float>( copy ) + 24.0f * u, 360.0f );
        hsv.z = clampf( hsv.z * ( 0.8f + 0.3f * v ), 0.1f, 0.95f );
    }
    Color out = ColorFromHSV( hsv.x, hsv.y, hsv.z );
    out.a = c.a;
    return out;
}

/**
 * @brief The look of a person of a data shape: skin and hair as the country's people have them, the rest as said.
 * @param[in] spec  the person
 * @return the look
 */
Look lookOf( const PersonSpec &spec )
{
    LookContext ctx;
    ctx.m_country = spec.m_country;
    ctx.m_region = spec.m_region;
    if ( spec.m_country && countryIndex( spec.m_country ) >= 0 ) ctx.m_fleet = countryInfo( spec.m_country ).m_fleet;
    Look       l = pickLook( ctx, spec.m_key );
    const auto say = []( Color said, Color else_ ) { return said.a ? said : else_; };
    l.m_female = spec.m_female;
    l.m_child = spec.m_child;
    l.m_old = spec.m_old;
    l.m_longHair = spec.m_longHair || ( spec.m_female && hashFloat( spec.m_key, 3 ) < 0.6f );
    l.m_skin = say( spec.m_skin, l.m_skin );
    l.m_hair = say( spec.m_hair, spec.m_old ? Color{ 176, 176, 178, 255 } : l.m_hair );
    l.m_top = spec.m_full == FullE::NONE ? spec.m_top : TopE::NONE;
    l.m_bottom = spec.m_full == FullE::NONE ? spec.m_bottom : BottomE::NONE;
    l.m_full = spec.m_full;
    l.m_extras = spec.m_extras;
    l.m_head = spec.m_head;
    l.m_carry = spec.m_carry;
    l.m_umbrella = false;
    l.m_key = hash64( spec.m_key + 0x5EEDull );
    l.m_topColor = say( spec.m_topColor, l.m_topColor );
    l.m_bottomColor = say( spec.m_bottomColor, l.m_bottomColor );
    l.m_accent = say( spec.m_accent, scaleColor( l.m_topColor, 0.72f ) );
    l.m_headColor = say( spec.m_headColor, scaleColor( l.m_topColor, 0.8f ) );
    l.m_shoe = say( spec.m_shoe, Color{ 46, 38, 32, 255 } );
    l.m_outfit = -1;
    l.m_traditional = false;
    if ( l.m_full == FullE::MONK && l.m_head == HeadE::NONE ) l.m_head = HeadE::SHAVED;
    pickStyle( ctx, hash64( spec.m_key + 0x57ull ), l );
    // Nobody is a copy: the others of a group are a shade apart in skin and hair, and, unless they wear a uniform, in
    // other colours than the one the line names.
    if ( spec.m_copy > 0 )
    {
        l.m_skin = scaleColor( l.m_skin, 0.9f + 0.17f * hashFloat( spec.m_key, 21 ) );
        l.m_hair = scaleColor( l.m_hair, 0.82f + 0.4f * hashFloat( spec.m_key, 22 ) );
        if ( !spec.m_uniform )
        {
            l.m_topColor = otherColor( l.m_topColor, spec.m_copy, hash64( spec.m_key + 23 ) );
            l.m_bottomColor = otherColor( l.m_bottomColor, spec.m_copy, hash64( spec.m_key + 24 ) );
            l.m_accent = scaleColor( l.m_accent, 0.85f + 0.3f * hashFloat( spec.m_key, 25 ) );
        }
    }
    if ( spec.m_statue.a )
        l.m_skin = l.m_hair = l.m_topColor = l.m_bottomColor = l.m_accent = l.m_headColor = l.m_shoe = spec.m_statue;
    return l;
}

/**
 * @brief A smooth helmet with a dark visor, round a standing head (whose hair is HairE::HELMET).
 * @param[out] m       where it goes
 * @param[in]  c       its colour
 * @param[in]  detail  how finely
 * @param[in]  chin    with a guard before the chin
 */
void putHelmet( MeshBuilder &m, Color c, FigureDetailE detail, bool chin )
{
    const int fine = detail == FigureDetailE::NEAR ? 2 : detail == FigureDetailE::BAKED ? 1 : 0;
    m.ball( Vector3{ 0.0f, 1.670f, -0.008f }, Vector3{ 0.136f, 0.128f, 0.146f }, c, fine );
    if ( detail != FigureDetailE::FAR )
        m.ball( Vector3{ 0.0f, 1.648f, 0.096f }, Vector3{ 0.106f, 0.050f, 0.05f }, Color{ 36, 44, 56, 255 }, fine,
                Mat{ 0.0f, 0.8f } );
    if ( chin ) m.ball( Vector3{ 0.0f, 1.570f, 0.058f }, Vector3{ 0.098f, 0.032f, 0.078f }, scaleColor( c, 0.82f ), fine );
}

}   // namespace

void personHands( const PersonSpec &spec, Vector3 hands[2] )
{
    FigurePose p = actPose( spec );
    reach( spec, p );
    const Vector3 fwd = headingForward( spec.m_yaw ), left = Vector3Negate( headingRight( spec.m_yaw ) );
    for ( int side = 0; side < 2; ++side )
    {
        const Vector3 h = Vector3Scale( handOf( p, side ), spec.m_scale );
        hands[side] = Vector3{ spec.m_pos.x + left.x * h.x + fwd.x * h.z, spec.m_pos.y + h.y,
                               spec.m_pos.z + left.z * h.x + fwd.z * h.z };
    }
}

void buildPerson( MeshBuilder &out, const PersonSpec &said, FigureDetailE detail )
{
    // Every one has a height and a build of their own.
    PersonSpec spec = said;
    const float build = spec.m_statue.a ? 1.0f : 0.92f + 0.16f * hashFloat( spec.m_key, 31 );
    if ( !spec.m_statue.a ) spec.m_scale *= 0.94f + 0.11f * hashFloat( spec.m_key, 32 );
    Look look = spec.m_look ? *spec.m_look : lookOf( spec );
    if ( spec.m_helmet.a ) look.m_style = HairE::HELMET;
    FigurePose f = actPose( spec );
    f.m_lean += spec.m_lean;
    reach( spec, f );
    f.m_hem = figureHem( look );
    auto posed = [&]( FigureDetailE how )
    {
        auto move = [&]( Vector3 v, int limb, float )
        {
            v.x *= build;
            Vector3 q = poseVertex( f, v, limb );
            if ( look.m_old && limb < 0 && v.y > ShoulderY ) q.z += 0.02f;
            return q;
        };
        MeshBuilder body;
        body.appendPosed( figureOf( look, how ), move, spec.m_pos, spec.m_yaw, spec.m_scale );
        // What the figure has none of: a helmet round the head, a thumb held up.
        MeshBuilder more;
        if ( spec.m_helmet.a ) putHelmet( more, spec.m_helmet, how, false );
        if ( more.triangleCount() )
            body.appendPosed( more, [&]( Vector3 v, int, float ) { return poseVertex( f, v, -1 ); }, spec.m_pos,
                              spec.m_yaw, spec.m_scale );
        // Cross-legged in a skirt or a robe: the lap cloth, from the waist out over both knees.
        const bool skirted = look.m_full != FullE::NONE || look.m_bottom == BottomE::SKIRT || look.m_bottom == BottomE::MIDISKIRT ||
                             look.m_bottom == BottomE::LONGSKIRT || look.m_bottom == BottomE::WRAP || look.m_bottom == BottomE::KILT;
        if ( spec.m_act == ActE::CROSS && skirted )
        {
            const bool    own = look.m_full == FullE::NONE || look.m_full == FullE::HANBOK || look.m_full == FullE::DIRNDL ||
                             look.m_full == FullE::SARI;
            const Color   c = own ? look.m_bottomColor : look.m_topColor;
            const bool    longOne = look.m_full == FullE::NONE
                                        ? look.m_bottom == BottomE::LONGSKIRT || look.m_bottom == BottomE::WRAP
                                        : look.m_full != FullE::DRESS && look.m_full != FullE::SHUKA && look.m_full != FullE::DIRNDL;
            const Vector3 l = poseVertex( f, Vector3{ -0.083f * build, KneeY, 0.0f }, 0 ),
                          r = poseVertex( f, Vector3{ 0.083f * build, KneeY, 0.0f }, 1 );
            const float   waist = HipY - f.m_drop + 0.11f, front = std::max( l.z, r.z ) + 0.09f, up = 0.105f;
            // An oval from the waist out over both knees, lofted: a shallow hollow in the middle, rounded over the
            // knees, falling in a curve to a little above the ground, or onto it where the garment is long.
            const float   back = -f.m_back + 0.06f, knees = std::max( l.y, r.y ) + up;
            const float   halfX = std::max( std::abs( l.x ), std::abs( r.x ) ) + 0.09f, halfZ = 0.5f * ( front - back );
            const float   hang = longOne ? 0.012f : std::max( 0.012f, knees - up - 0.08f );
            const int     sides = how == FigureDetailE::NEAR ? 28 : how == FigureDetailE::BAKED ? 14 : 8;
            struct Step { float m_of, m_y; };
            const Step    steps[] = { { 1.04f, hang },          { 1.02f, lerpf( hang, knees, 0.45f ) },
                                      { 0.96f, knees - 0.045f }, { 0.84f, knees - 0.008f }, { 0.62f, knees },
                                      { 0.32f, knees - 0.018f }, { 0.04f, knees - 0.028f } };
            std::vector<std::vector<Vector3>> rings;
            for ( const Step &step : steps )
            {
                std::vector<Vector3> round;
                for ( int i = 0; i < sides; ++i )
                {
                    const float a = Tau * static_cast<float>( i ) / static_cast<float>( sides );
                    const float sn = std::sin( a ), cs = std::cos( a );
                    // Over the lap behind, the cloth rises to the waist.
                    const float rise = cs < 0.0f ? ( waist - step.m_y ) * cs * cs * ( 1.0f - 0.4f * step.m_of ) : 0.0f;
                    round.push_back( Vector3{ sn * halfX * step.m_of, step.m_y + std::max( 0.0f, rise ),
                                              back + halfZ + cs * halfZ * step.m_of } );
                }
                rings.push_back( std::move( round ) );
            }
            MeshBuilder lap;
            lap.loft( rings, c, {}, 75.0f, false );
            body.appendPosed( lap, []( Vector3 v, int, float ) { return v; }, spec.m_pos, spec.m_yaw, spec.m_scale );
        }
        if ( spec.m_act == ActE::THUMB && how != FigureDetailE::FAR )   // a round thumb, held up
        {
            MeshBuilder thumb;
            Vector3 at = handOf( f, 0 );
            at.x *= build;
            thumb.limb( Vector3Add( at, Vector3{ 0.0f, 0.030f, 0.0f } ), Vector3Add( at, Vector3{ 0.0f, 0.090f, 0.0f } ), 0.015f,
                        0.012f, how == FigureDetailE::NEAR ? 8 : 5, look.m_skin );
            body.appendPosed( thumb, []( Vector3 v, int, float ) { return v; }, spec.m_pos, spec.m_yaw, spec.m_scale );
        }
        if ( spec.m_mug )
        {   // Held upright by its side: the glass, what is in it and the froth on top.
            MeshBuilder   mug;
            const int     sides = how == FigureDetailE::FAR ? 5 : how == FigureDetailE::NEAR ? 14 : 8;
            Vector3       at = handOf( f, 1 );
            at.x = at.x * build;
            at.z += 0.05f;
            mug.cylinder( Vector3Add( at, Vector3{ 0.0f, -0.05f, 0.0f } ), 0.042f, 0.046f, 0.12f, sides,
                          Color{ 214, 150, 40, 255 } );
            mug.cylinder( Vector3Add( at, Vector3{ 0.0f, 0.07f, 0.0f } ), 0.048f, 0.04f, 0.035f, sides,
                          Color{ 242, 238, 226, 255 } );
            body.appendPosed( mug, []( Vector3 v, int, float ) { return v; }, spec.m_pos, spec.m_yaw, spec.m_scale );
        }
        return body;
    };
    if ( detail == FigureDetailE::BAKED || detail == FigureDetailE::MIDDLE )
        out.stood( posed( detail ), posed( FigureDetailE::FAR ) );
    else
        out.append( posed( detail ), Vector3{ 0.0f, 0.0f, 0.0f }, 0.0f, 1.0f );
}

void buildThrownRider( MeshBuilder &out, const Look &said, RiderPoseE pose, bool helmeted, Color helmet,
                       FigureDetailE detail )
{
    Look        look = said;
    MeshBuilder hat;
    if ( helmeted )
    {
        look.m_style = HairE::HELMET;
        putHelmet( hat, helmet, detail, true );
    }
    if ( pose == RiderPoseE::STAND )
    {
        buildFigure( look, out, detail );   // (append() would drop the codes that swing the limbs)
        out.append( hat, Vector3{ 0.0f, 0.0f, 0.0f }, 0.0f, 1.0f );
        return;
    }
    FigurePose f;
    if ( pose == RiderPoseE::LIMP )
    {
        // Nearly in one line with the body: the legs a little apart, one knee slightly bent, one arm out to the side
        // and the other beside the head.
        f.m_spread[0] = 9.0f * Deg;
        f.m_spread[1] = 15.0f * Deg;
        f.m_thigh[1] = 10.0f * Deg;
        f.m_knee[1] = 20.0f * Deg;
        f.m_out[0] = 62.0f * Deg;
        f.m_out[1] = 135.0f * Deg;
        f.m_elbow[0] = 8.0f * Deg;
    }
    else if ( pose == RiderPoseE::CROUCH )
    {
        f = poseOf( PoseE::CROUCH, 0.5f );
        f.m_lean = 42.0f * Deg;
        f.m_arm[1] = 46.0f * Deg;   // the right hand on the ground
        f.m_elbow[1] = -8.0f * Deg;
    }
    else if ( pose == RiderPoseE::STOOP )
    {
        f = poseOf( PoseE::SKATE, 0.5f );
        f.m_arm[0] = f.m_arm[1] = 24.0f * Deg;
    }
    else if ( pose == RiderPoseE::SIT )
        f = poseOf( PoseE::SIT_CHAIR, 0.5f );
    else
    {
        f = poseOf( PoseE::ARM_UP, 0.5f );
        f.m_arm[1] = 140.0f * Deg;
        f.m_elbow[1] = ( pose == RiderPoseE::SHAKE ? 70.0f : 25.0f ) * Deg;
    }
    auto        move = [&f]( Vector3 p, int limb, float ) { return poseVertex( f, p, limb ); };
    MeshBuilder body;
    body.appendPosed( figureOf( look, detail ), move, Vector3{ 0.0f, 0.0f, 0.0f }, 0.0f, 1.0f );
    // Limp, the back lies RiderThick behind the figure's middle: on the road it rests on it, not in it or over it.
    Vector3 lo{}, hi{};
    float   back = 0.0f;
    if ( pose == RiderPoseE::LIMP && body.bounds( lo, hi ) ) back = -RiderThick - lo.z;
    body.appendPosed( hat, move, Vector3{ 0.0f, 0.0f, 0.0f }, 0.0f, 1.0f );
    out.append( body, Vector3{ 0.0f, 0.0f, back }, 0.0f, 1.0f );
}

void buildRider( MeshBuilder &out, const Look &look, uint8_t ride, FigureDetailE detail )
{
    Look l = look;
    l.m_carry = CarryE::NONE;
    l.m_umbrella = false;
    const uint64_t h = look.m_key;
    const Color    frame = Paints[h % 8];
    FigurePose     f;
    if ( ride == RideCart )
    {
        // On foot, between the shafts of a two-wheeled cart, the arms back and down.
        f = poseOf( PoseE::WALK, 0.5f );
        f.m_arm[0] = f.m_arm[1] = -20.0f * Deg;
        f.m_lean = 14.0f * Deg;
        auto move = [&f]( Vector3 p, int limb, float ) { return poseVertex( f, p, limb ); };
        out.appendPosed( figureOf( l, detail ), move, Vector3{ 0.0f, 0.0f, 0.0f }, 0.0f, 1.0f );
        const Color wood = { 134, 100, 64, 255 };
        out.tube( Vector3{ -0.3f, 0.75f, 0.1f }, Vector3{ -0.45f, 0.62f, -1.5f }, 0.025f, 4, wood );
        out.tube( Vector3{ 0.3f, 0.75f, 0.1f }, Vector3{ 0.45f, 0.62f, -1.5f }, 0.025f, 4, wood );
        out.roundBox( Vector3{ 0.0f, 0.7f, -1.9f }, Vector3{ 0.5f, 0.07f, 0.8f }, 0.04f, wood );
        for ( float sx : { -1.0f, 1.0f } )
            out.roundBox( Vector3{ sx * 0.5f, 0.95f, -1.9f }, Vector3{ 0.03f, 0.2f, 0.8f }, 0.025f, scaleColor( wood, 0.85f ) );
        out.roundBox( Vector3{ 0.0f, 1.0f, -1.9f }, Vector3{ 0.4f, 0.28f, 0.6f }, 0.24f, h & 8 ? rgb( 214, 196, 150 ) : rgb( 120, 150, 70 ),
                      {}, 2 );
        for ( float sx : { -0.62f, 0.62f } ) wheelOf( out, Vector3{ sx, 0.4f, -1.9f }, 0.4f, rgb( 44, 40, 36 ) );
        return;
    }
    // Astride the saddle, leant forward, the hands on the bars, one foot down on its pedal.
    f.m_drop = -0.06f;
    f.m_lean = 26.0f * Deg;
    f.m_thigh[0] = 62.0f * Deg;
    f.m_knee[0] = 78.0f * Deg;
    f.m_thigh[1] = 22.0f * Deg;
    f.m_knee[1] = 22.0f * Deg;
    f.m_arm[0] = f.m_arm[1] = 62.0f * Deg;
    f.m_elbow[0] = f.m_elbow[1] = 8.0f * Deg;
    auto move = [&f]( Vector3 p, int limb, float ) { return poseVertex( f, p, limb ); };
    Vector3 shift{ 0.0f, 0.0f, -0.12f };
    MeshBuilder rider;
    rider.appendPosed( figureOf( l, detail ), move, shift, 0.0f, 1.0f );
    out.append( rider, Vector3{ 0.0f, 0.0f, 0.0f }, 0.0f, 1.0f );
    bicycleOf( out, frame, ride == RideRickshaw ? false : ( h >> 5 ) % 3 == 0 );
    if ( ride == RideRickshaw )
    {
        // The passengers' carriage behind: a seat under a hood on two wheels.
        const Color body = Paints[( h >> 8 ) % 8], wood = { 120, 90, 60, 255 };
        out.box( Vector3{ 0.0f, 0.55f, -1.6f }, Vector3{ 0.55f, 0.05f, 0.7f }, body );
        out.box( Vector3{ 0.0f, 0.85f, -2.2f }, Vector3{ 0.55f, 0.3f, 0.04f }, body );
        out.box( Vector3{ 0.0f, 0.78f, -1.7f }, Vector3{ 0.5f, 0.08f, 0.35f }, rgb( 90, 60, 56 ) );
        out.taperedBox( Vector3{ 0.0f, 1.55f, -1.2f }, Vector2{ 0.6f, 0.0f }, Vector3{ 0.0f, 1.55f, -2.3f }, Vector2{ 0.6f, 0.0f }, body, Mat{}, false );
        out.box( Vector3{ 0.0f, 1.6f, -1.75f }, Vector3{ 0.62f, 0.04f, 0.6f }, scaleColor( body, 1.1f ) );
        for ( float sx : { -0.5f, 0.5f } ) out.tube( Vector3{ sx, 0.55f, -1.2f }, Vector3{ sx, 1.6f, -1.3f }, 0.02f, 4, wood );
        out.tube( Vector3{ 0.0f, 0.34f, -0.55f }, Vector3{ 0.0f, 0.55f, -1.0f }, 0.025f, 4, wood );
        for ( float sx : { -0.6f, 0.6f } ) wheelOf( out, Vector3{ sx, 0.34f, -1.7f }, 0.34f, rgb( 34, 34, 38 ) );
    }
}

}   // namespace sunstreak
