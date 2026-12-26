/**
 * @file Animals.cpp
 * @brief The animals (see Animals.h): data/animals.txt read, the skin along the spine, legs, heads, poses and coats.
 * @author Rene Weller
 */
#include "Animals.h"

#include "Data.h"
#include "MathUtil.h"
#include "Rng.h"

#include <raymath.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <iterator>
#include <map>
#include <mutex>
#include <tuple>

namespace sunstreak
{

const char *const AnimalPoseNames[static_cast<size_t>( AnimalPoseE::COUNT )] = {
    "stand", "graze", "walk", "run", "lie", "sit", "drink", "rear", "perch", "fly", "swim"
};

namespace
{

/** @brief The colours a species has. */
enum SlotE
{
    COAT,    ///< the body
    MARK,    ///< patches, stripes, spots
    BELLY,   ///< underneath
    LEGS,    ///< the legs
    FACE,    ///< the muzzle and face
    HOOF,    ///< hooves, claws
    HORN,    ///< horns, antlers, tusks
    MANE,    ///< mane, tail hair, crest
    BEAK,    ///< beak, bill, bare feet
    EYE,     ///< the eyes
    SKIN,    ///< bare skin: comb, wattle, nose
    WING,    ///< wings
    SLOTS    ///< their number
};

/** @brief Their names in data/animals.txt. */
const char *const SlotNames[SLOTS] = { "coat", "mark", "belly", "legs", "face", "hoof",
                                       "horn", "mane", "beak", "eye",  "skin", "wing" };

/** @brief A station of the spine: where the back and the belly are and how wide the body is there. */
struct Station
{
    float m_zt = 0.0f;   ///< the back's z
    float m_yt = 0.0f;   ///< the back's y
    float m_zb = 0.0f;   ///< the belly's z
    float m_yb = 0.0f;   ///< the belly's y
    float m_w = 0.1f;    ///< half the width
};

/** @brief A joint of a leg, a tail, a horn: a point and how thick it is there. */
struct Joint
{
    Vector3 m_p{};       ///< where
    float   m_r = 0.0f;  ///< radius
};

/** @brief A chain of joints: a tail, a horn, a trunk, a neck fold. */
struct Chain
{
    std::vector<Joint> m_joints;           ///< from its root
    int                m_slot = COAT;      ///< its colour
    int                m_tip = -1;         ///< the colour of its last piece (-1: the same)
    bool               m_head = false;     ///< it moves with the head
    bool               m_both = false;     ///< also mirrored
    int                m_op = 0;           ///< which kind of line said it (ChainE)
};

/** @brief The kinds of parts a block's first line of its kind replaces. */
enum ChainE : int
{
    OF_TAIL,
    OF_CHAIN,
    OF_HORN,
    OF_TRUNK,
    OF_BEAK,
    OF_FIN,
    OF_HEADFIN
};

/** @brief A fin, a wing flap, a flat ear: a triangle with a little thickness. */
struct Fin
{
    Vector3 m_a{};                 ///< one end of its root
    Vector3 m_b{};                 ///< the other end of its root
    Vector3 m_t{};                 ///< its tip
    int     m_slot = COAT;         ///< its colour
    bool    m_head = false;        ///< it moves with the head
};

/** @brief An ear or an eye on the head's skin. */
struct Spot
{
    float m_s = 0.0f;       ///< at which station (in between: between)
    float m_th = 0.0f;      ///< degrees round from the top
    float m_size = 0.0f;    ///< length or radius
    float m_wid = 0.0f;     ///< width
    float m_up = 1.0f;      ///< the way it points: up
    float m_out = 0.3f;     ///< outwards
    float m_back = 0.0f;    ///< backwards
    int   m_slot = COAT;    ///< its colour
    bool  m_round = false;  ///< a round ear
};

/** @brief A zone of another colour on the skin. */
struct Zone
{
    int   m_slot = MARK;                          ///< the colour
    float m_s0 = 0;                               ///< the first station
    float m_s1 = 99;                              ///< the last one
    float m_t0 = 0;                               ///< from so many degrees from the top
    float m_t1 = 180;                             ///< to so many
};

/** @brief What is painted over the coat. */
enum class PatternE : uint8_t
{
    NONE,      ///< nothing
    PATCHES,   ///< big irregular patches
    STRIPES,   ///< stripes round body, neck and legs
    SPOTS,     ///< round spots
    NET,       ///< patches with light lines between (giraffe)
    SPECKLES   ///< fine dots
};

/** @brief What a leg ends in. */
enum class FootE : uint8_t
{
    NONE,   ///< the leg's own end
    HOOF,   ///< a hoof, flaring to the ground
    PAW,    ///< a round pad with toes, ahead of the joint
    WEB     ///< a broad flat foot
};

/** @brief A species of data/animals.txt. */
struct Species
{
    std::string          m_name;                    ///< what the data call it
    std::vector<Station> m_body;                    ///< rump to muzzle
    int                  m_neck = 99;               ///< the first station of the neck
    int                  m_head = 99;               ///< the first station of the head
    std::vector<Joint>   m_front;                   ///< the left foreleg (mirrored for the right)
    std::vector<Joint>   m_hind;                    ///< the left hind leg
    std::vector<Chain>   m_chains;                  ///< tails, horns, trunks
    std::vector<Fin>     m_fins;                    ///< fins and flat ears
    std::vector<Spot>    m_ears;                    ///< the ears
    std::vector<Spot>    m_eyes;                    ///< the eyes
    std::vector<Zone>    m_zones;                   ///< other colours
    std::array<Color, SLOTS> m_col{};               ///< the colours (alpha 0: the coat's)
    PatternE             m_pattern = PatternE::NONE;   ///< what is painted over it
    float                m_grain = 0.4f;            ///< the pattern's size (m)
    float                m_wool = 0.0f;             ///< how rough the coat is (m)
    float                m_mane = 0.0f;             ///< how high the mane stands (m)
    float                m_manew = 0.025f;          ///< half its width
    float                m_manefall = 0.0f;         ///< degrees from the top the mane hangs down the left side (0: it stands)
    float                m_sock = 0.0f;             ///< the legs below this height are m_sockSlot
    int                  m_sockSlot = LEGS;         ///< their colour
    float                m_wingFront = 0;           ///< a bird's folded wings start at this station
    float                m_wingBack = 0;            ///< and end at this one
    float                m_wingTip = 0;             ///< how far their tips stick out behind (m)
    float                m_span = 0;                ///< each spread wing (m)
    BirdWingE            m_tips = BirdWingE::ROUND;   ///< how the spread wings end
    bool                 m_bird = false;            ///< wings instead of forelegs
    bool                 m_water = false;           ///< lives in the water: its origin is its middle
    bool                 m_small = false;           ///< few triangles
    FootE                m_foot = FootE::NONE;      ///< what its legs stand on
    bool                 m_flippers = false;        ///< its fins are a seal's: lobes and paddles, a whiskered muzzle
};

/** @brief Every species, read once from data/animals.txt. */
struct Zoo
{
    std::vector<Species>          m_list;   ///< in the file's order
    std::map<std::string, size_t> m_at;     ///< by name
    /** @brief The close and the far mesh of animals already built (standing at the origin), by what they depend on. */
    mutable std::map<std::string, std::array<MeshBuilder, 2>> m_made;
    /** @brief The level that did for a species, budget, first level, pose and coat: most need no second go. */
    mutable std::map<std::tuple<std::string, int, size_t, int, uint64_t>, size_t> m_level;
};

/**
 * @brief Guards what is built on the way (Zoo::m_made, Zoo::m_level): the world's worker, the main thread and the late
 *        vehicles all build animals.
 * @return the lock
 */
std::mutex &zooLock()
{
    static std::mutex lock;
    return lock;
}

/**
 * @brief Reads a colour RRGGBB.
 * @param[in] w  the word
 * @return the colour (alpha 0 if it is none)
 */
Color hexColor( const std::string &w )
{
    if ( w.size() != 6 || w.find_first_not_of( "0123456789abcdefABCDEF" ) != std::string::npos )
        return Color{ 0, 0, 0, 0 };
    const unsigned long v = std::strtoul( w.c_str(), nullptr, 16 );
    return Color{ static_cast<unsigned char>( v >> 16 & 255 ), static_cast<unsigned char>( v >> 8 & 255 ),
                  static_cast<unsigned char>( v & 255 ), 255 };
}

/**
 * @brief A colour slot by name.
 * @param[in] w    the word
 * @param[in] none what to give if it is none
 * @return the slot
 */
int slotOf( const std::string &w, int none )
{
    for ( int i = 0; i < SLOTS; ++i )
        if ( w == SlotNames[i] ) return i;
    return none;
}

/**
 * @brief Makes a species larger or smaller, or wider.
 * @param[in,out] s      the species
 * @param[in]     k      the factor along every axis
 * @param[in]     widen  a further factor across
 */
void resize( Species &s, float k, float widen )
{
    auto v = [&]( Vector3 &p ) { p.x *= k * widen, p.y *= k, p.z *= k; };
    auto j = [&]( std::vector<Joint> &list )
    {
        for ( Joint &q : list ) v( q.m_p ), q.m_r *= k;
    };
    for ( Station &q : s.m_body ) q.m_zt *= k, q.m_yt *= k, q.m_zb *= k, q.m_yb *= k, q.m_w *= k * widen;
    j( s.m_front );
    j( s.m_hind );
    for ( Chain &c : s.m_chains ) j( c.m_joints );
    for ( Fin &f : s.m_fins ) v( f.m_a ), v( f.m_b ), v( f.m_t );
    for ( Spot &q : s.m_ears ) q.m_size *= k, q.m_wid *= k;
    for ( Spot &q : s.m_eyes ) q.m_size *= k;
    s.m_grain *= k, s.m_wool *= k, s.m_mane *= k, s.m_manew *= k, s.m_sock *= k, s.m_wingTip *= k, s.m_span *= k;
}

/**
 * @brief Reads data/animals.txt.
 * @return the species
 */
Zoo readZoo()
{
    Zoo      zoo;
    Species *s = nullptr;
    bool     own = false;   // the species has stations of its own (else those it started from)
    unsigned fresh = 0;     // the kinds of parts it has begun to say itself (ChainE)
    int      errors = 0;
    std::array<float, 2> late = { 1.0f, 1.0f };   // "size K W all" of the block being read
    auto     finish = [&]
    {
        if ( s && ( late[0] != 1.0f || late[1] != 1.0f ) ) resize( *s, late[0], late[1] );
        late = { 1.0f, 1.0f };
    };
    for ( const std::string &line : dataLines( dataText( "animals.txt" ) ) )
    {
        const std::vector<std::string> w = splitLine( line, ' ' );
        const std::string             &op = w.front();
        auto f = [&]( size_t i ) { return i < w.size() ? std::strtof( w[i].c_str(), nullptr ) : 0.0f; };
        auto slot = [&]( size_t i, int none )
        {   // a colour slot by name; a word that is none is a broken line
            const int found = i < w.size() ? slotOf( w[i], -1 ) : -1;
            if ( found < 0 && i < w.size() ) ++errors;
            return found < 0 ? none : found;
        };
        if ( op == "species" && w.size() >= 2 )
        {
            finish();   // before the new one copies it
            Species one;
            if ( w.size() >= 4 && w[2] == "like" )
            {
                const auto found = zoo.m_at.find( w[3] );
                if ( found == zoo.m_at.end() )
                    ++errors;
                else
                    one = zoo.m_list[found->second];
            }
            one.m_name = w[1];
            zoo.m_at[one.m_name] = zoo.m_list.size();
            zoo.m_list.push_back( std::move( one ) );
            s = &zoo.m_list.back();
            own = false, fresh = 0;
            continue;
        }
        if ( !s )
        {
            ++errors;
            continue;
        }
        auto joints = [&]( size_t from )
        {
            std::vector<Joint> out;
            for ( size_t i = from; i + 3 < w.size(); i += 4 )
                out.push_back( { Vector3{ f( i ), f( i + 1 ), f( i + 2 ) }, f( i + 3 ) } );
            return out;
        };
        // The first line of a kind takes away what the block started with.
        auto first = [&]( int kind )
        {
            if ( fresh & ( 1u << kind ) ) return;
            fresh |= 1u << kind;
            if ( kind == OF_FIN || kind == OF_HEADFIN )
                std::erase_if( s->m_fins, [&]( const Fin &o ) { return o.m_head == ( kind == OF_HEADFIN ); } );
            else
                std::erase_if( s->m_chains, [&]( const Chain &o ) { return o.m_op == kind; } );
        };
        if ( op == "st" && w.size() == 6 )
        {
            if ( !own ) s->m_body.clear(), own = true;
            s->m_body.push_back( { f( 1 ), f( 2 ), f( 3 ), f( 4 ), f( 5 ) } );
        }
        else if ( op == "neck" )
            s->m_neck = static_cast<int>( f( 1 ) );
        else if ( op == "head" )
            s->m_head = static_cast<int>( f( 1 ) );
        else if ( op == "front" )
            s->m_front = joints( 1 );
        else if ( op == "hind" )
            s->m_hind = joints( 1 );
        else if ( op == "nofront" )
            s->m_front.clear();
        else if ( op == "nohind" )
            s->m_hind.clear();
        else if ( ( op == "tail" || op == "chain" || op == "horn" || op == "trunk" ) && w.size() >= 10 )
        {   // tail SLOT TIP x y z r x y z r ...
            Chain c;
            c.m_slot = slot( 1, COAT );
            c.m_tip = slotOf( w[2], -1 );
            c.m_head = op == "horn" || op == "trunk";
            c.m_joints = joints( 3 );
            for ( const Joint &q : c.m_joints ) c.m_both = c.m_both || q.m_p.x != 0.0f;
            c.m_op = c.m_slot == BEAK ? OF_BEAK : op == "tail" ? OF_TAIL : op == "chain" ? OF_CHAIN : op == "horn" ? OF_HORN : OF_TRUNK;
            first( c.m_op );
            s->m_chains.push_back( c );
        }
        else if ( op == "notail" || op == "nohorn" || op == "nochain" )
        {
            std::erase_if( s->m_chains, [&]( const Chain &c )
                           { return op == "nochain" || ( op == "nohorn" ? c.m_head && c.m_both : !c.m_head ); } );
        }
        else if ( ( op == "fin" || op == "headfin" ) && w.size() >= 11 )
        {
            first( op == "fin" ? OF_FIN : OF_HEADFIN );
            s->m_fins.push_back( { Vector3{ f( 2 ), f( 3 ), f( 4 ) }, Vector3{ f( 5 ), f( 6 ), f( 7 ) },
                                   Vector3{ f( 8 ), f( 9 ), f( 10 ) }, slot( 1, COAT ), op == "headfin" } );
        }
        else if ( op == "nofin" )
            s->m_fins.clear();
        else if ( ( op == "ear" || op == "roundear" ) && w.size() >= 9 )
        {   // ear SLOT S TH length width up out back
            Spot e{ f( 2 ), f( 3 ), f( 4 ), f( 5 ), f( 6 ), f( 7 ), f( 8 ), slot( 1, COAT ), op == "roundear" };
            s->m_ears = { e };
        }
        else if ( op == "noear" )
            s->m_ears.clear();
        else if ( op == "eye" && w.size() >= 4 )
            s->m_eyes = { Spot{ f( 1 ), f( 2 ), f( 3 ), 0, 0, 0, 0, slot( 4, EYE ), false } };
        else if ( op == "col" && w.size() >= 3 )
        {
            const int   part = slotOf( w[1], -1 );
            const Color c = hexColor( w[2] );
            if ( part < 0 || c.a == 0 )
                ++errors;
            else
                s->m_col[static_cast<size_t>( part )] = c;
        }
        else if ( op == "paint" && w.size() >= 6 )
            s->m_zones.push_back( { slot( 1, MARK ), f( 2 ), f( 3 ), f( 4 ), f( 5 ) } );
        else if ( op == "plain" )
            s->m_zones.clear(), s->m_pattern = PatternE::NONE, s->m_sock = 0.0f;
        else if ( op == "pattern" && w.size() >= 2 )
        {
            static const char *const names[] = { "none", "patches", "stripes", "spots", "net", "speckles" };
            const auto found = std::find( std::begin( names ), std::end( names ), w[1] );
            if ( found == std::end( names ) )
                ++errors;
            else
                s->m_pattern = static_cast<PatternE>( found - std::begin( names ) );
            if ( w.size() > 2 ) s->m_grain = f( 2 );
        }
        else if ( op == "flippers" )
            s->m_flippers = true;
        else if ( op == "foot" && w.size() >= 2 )
        {
            static const char *const names[] = { "none", "hoof", "paw", "web" };
            const auto found = std::find( std::begin( names ), std::end( names ), w[1] );
            if ( found == std::end( names ) )
                ++errors;
            else
                s->m_foot = static_cast<FootE>( found - std::begin( names ) );
        }
        else if ( op == "wool" )
            s->m_wool = f( 1 );
        else if ( op == "mane" )
        {
            s->m_mane = f( 1 );
            if ( w.size() > 2 ) s->m_manew = f( 2 );
            s->m_manefall = f( 3 );
        }
        else if ( op == "sock" && w.size() >= 2 )
            s->m_sock = f( 1 ), s->m_sockSlot = slot( 2, LEGS );
        else if ( op == "wings" && w.size() >= 5 )
            s->m_wingFront = f( 1 ), s->m_wingBack = f( 2 ), s->m_wingTip = f( 3 ), s->m_span = f( 4 ), s->m_bird = true;
        else if ( op == "tips" && w.size() >= 2 )
        {
            static const char *const names[] = { "round", "point", "finger" };
            const auto found = std::find( std::begin( names ), std::end( names ), w[1] );
            if ( found == std::end( names ) )
                ++errors;
            else
                s->m_tips = static_cast<BirdWingE>( found - std::begin( names ) );
        }
        else if ( op == "nowings" )
            s->m_span = 0.0f, s->m_wingTip = 0.0f, s->m_bird = false;
        else if ( op == "bird" )
            s->m_bird = true, s->m_small = true;
        else if ( op == "water" )
            s->m_water = true;
        else if ( op == "small" )
            s->m_small = true;
        else if ( op == "big" )
            s->m_small = false;
        else if ( op == "size" && ( f( 1 ) <= 0.0f || ( w.size() > 2 && f( 2 ) <= 0.0f ) ) )
            ++errors;
        else if ( op == "size" && w.size() > 3 && w[3] == "all" )
            late = { f( 1 ), f( 2 ) };   // the lines still to come are in the same measures
        else if ( op == "size" )
            resize( *s, f( 1 ), w.size() > 2 ? f( 2 ) : 1.0f );
        else
            ++errors;
    }
    finish();
    if ( errors ) TraceLog( LOG_WARNING, "SUNSTREAK: animals.txt: %d broken lines", errors );
    return zoo;
}

/**
 * @brief The species, read on first use and again after the data files changed.
 * @return them
 */
const Zoo &zoo()
{
    static DataCache<Zoo> cache;
    return cache.get( [] { return readZoo(); } );
}

/**
 * @brief A species by name.
 * @param[in] name  its name
 * @return it (nullptr: unknown)
 */
const Species *speciesOf( const std::string &name )
{
    const Zoo &z = zoo();
    const auto found = z.m_at.find( name );
    return found == z.m_at.end() || z.m_list[found->second].m_body.size() < 2 ? nullptr : &z.m_list[found->second];
}

/**
 * @brief The height of a species' back: the highest point of the trunk's top line.
 * @param[in] s  the species
 * @return metres
 */
float backOf( const Species &s )
{
    float     top = 0.0f;
    const int end = std::min( s.m_neck + 1, static_cast<int>( s.m_body.size() ) );
    for ( int i = 0; i < end; ++i ) top = std::max( top, s.m_body[static_cast<size_t>( i )].m_yt );
    return top;
}

/** @brief How finely one build goes. */
struct Level
{
    int   m_sides;     ///< points round the body
    float m_rings;     ///< rings per station of the data
    int   m_legSides;  ///< points round a leg
    int   m_legStep;   ///< every how many joints of a leg are kept
    int   m_split;     ///< > 0: the richer levels (folded wings, tails and markings in full)
    bool  m_extras;    ///< eyes, ears, small chains
    bool  m_bare;      ///< only what makes the outline, for the far mesh of small animals
};

/** @brief The levels, the richest first. */
const Level Levels[] = { { 22, 3.2f, 10, 1, 1, true, false }, { 18, 2.7f, 10, 1, 1, true, false },  { 16, 2.3f, 9, 1, 1, true, false },
                         { 14, 1.9f, 8, 1, 1, true, false },
                         { 12, 1.6f, 7, 1, 1, true, false }, { 10, 1.25f, 6, 1, 1, true, false }, { 10, 1.0f, 5, 1, 1, true, false },
                         { 8, 1.0f, 5, 1, 1, true, false },  { 8, 0.9f, 4, 1, 1, true, false },   { 7, 0.8f, 4, 1, 0, true, false },
                         { 6, 0.75f, 4, 1, 0, true, false }, { 6, 0.65f, 3, 1, 0, true, false },  { 5, 0.6f, 3, 2, 0, true, false },
                         { 5, 0.5f, 3, 2, 0, false, false }, { 4, 0.45f, 3, 2, 0, false, false }, { 4, 0.35f, 3, 3, 0, false, false },
                         { 3, 0.3f, 3, 3, 0, false, false },
                         { 3, 0.2f, 3, 8, 0, false, true } };

constexpr size_t FarFrom = 13;     ///< the first level of the far mesh
constexpr size_t LonelyFrom = 9;   ///< eight sides round: what a dog's halves and the tests' look at an animal take

/** @brief A point of the skin with what its colour depends on. */
struct Vtx
{
    Vector3 m_p{};        ///< posed
    Vector3 m_n{};        ///< its normal
    Vector3 m_rest{};     ///< in the standing animal
    float   m_s = 0.0f;   ///< the station
    float   m_th = 0.0f;  ///< degrees from the top
    float   m_run = 0.0f; ///< metres along the spine
};

/**
 * @brief A point between two.
 * @param[in] a  one
 * @param[in] b  the other
 * @param[in] t  0 at a, 1 at b
 * @return the point there
 */
Vtx between( const Vtx &a, const Vtx &b, float t )
{
    return { Vector3Lerp( a.m_p, b.m_p, t ),
             Vector3Lerp( a.m_n, b.m_n, t ),
             Vector3Lerp( a.m_rest, b.m_rest, t ),
             a.m_s + ( b.m_s - a.m_s ) * t,
             a.m_th + ( b.m_th - a.m_th ) * t,
             a.m_run + ( b.m_run - a.m_run ) * t };
}

/** @brief The pose's movements: the neck and head, then the whole body. */
struct Motion
{
    float   m_neckPitch = 0.0f;      ///< rad, positive: up
    float   m_neckYaw = 0.0f;        ///< rad, positive: to the left
    float   m_headPitch = 0.0f;      ///< rad about the poll
    Vector2 m_neckPivot{};           ///< z, y
    Vector2 m_headPivot{};           ///< z, y, in the standing animal
    float   m_bodyPitch = 0.0f;      ///< rad, positive: nose up
    Vector2 m_bodyPivot{};           ///< z, y
    float   m_lift = 0.0f;           ///< added to every height
    float   m_neck = 99.0f;          ///< the neck's first station
    float   m_head = 99.0f;          ///< the head's

    /**
     * @brief Turns a point about a level axis across the animal.
     * @param[in] p      the point
     * @param[in] pivot  z and y of the axis
     * @param[in] a      rad, positive: nose up
     * @return where it goes
     */
    static Vector3 pitch( Vector3 p, Vector2 pivot, float a )
    {
        const float c = std::cos( a ), s = std::sin( a ), z = p.z - pivot.x, y = p.y - pivot.y;
        return { p.x, pivot.y + z * s + y * c, pivot.x + z * c - y * s };
    }

    static constexpr int                JOINTS = 6;   ///< the places the neck bends at
    std::array<Vector2, JOINTS>         m_joint{};     ///< z, y of each, in the standing animal
    std::array<float, JOINTS>           m_station{};   ///< the station of each
    float                               m_step = 1.0f; ///< stations from one to the next

    /**
     * @brief The whole body's movement.
     * @param[in] p  a point
     * @return where it goes
     */
    Vector3 body( Vector3 p ) const
    {
        p = pitch( p, m_bodyPivot, m_bodyPitch );
        p.y += m_lift;
        return p;
    }

    /**
     * @brief A point of the spine or the head.
     * @param[in] p  where it is standing
     * @param[in] s  its station
     * @return where it goes
     */
    Vector3 at( Vector3 p, float s ) const
    {
        if ( s >= m_head - 0.5f ) p = pitch( p, m_headPivot, m_headPitch * clampf( s - m_head + 1.0f, 0.0f, 1.0f ) );
        // The bend is shared out evenly along the neck, from the withers on: the joints nearest the head turn first.
        if ( m_neck < 90.0f && ( m_neckPitch != 0.0f || m_neckYaw != 0.0f ) )
            for ( int i = JOINTS - 1; i >= 0; --i )
            {
                const float k = clampf( ( s - m_station[static_cast<size_t>( i )] ) / m_step + 0.5f, 0.0f, 1.0f ) / JOINTS;
                if ( k <= 0.0f ) continue;
                const Vector2 pivot = m_joint[static_cast<size_t>( i )];
                p = pitch( p, pivot, m_neckPitch * k );
                const float a = m_neckYaw * k, c = std::cos( a ), n = std::sin( a ), z = p.z - pivot.x;
                p = Vector3{ p.x * c + z * n, p.y, pivot.x + z * c - p.x * n };
            }
        return body( p );
    }
};

/**
 * @brief A station at any place along the spine, on a smooth curve through the data's stations.
 * @param[in] s  the species
 * @param[in] t  0..stations-1
 * @return the station there
 */
Station stationAt( const Species &s, float t )
{
    const int   n = static_cast<int>( s.m_body.size() );
    const int   i = std::clamp( static_cast<int>( t ), 0, n - 2 );
    const float u = clampf( t - static_cast<float>( i ), 0.0f, 1.0f );
    auto        at = [&]( int k ) -> const Station & { return s.m_body[static_cast<size_t>( std::clamp( k, 0, n - 1 ) )]; };
    auto        spline = [&]( float Station::*m )
    {
        const float a = at( i - 1 ).*m, b = at( i ).*m, c = at( i + 1 ).*m, d = at( i + 2 ).*m;
        const float v = 0.5f * ( 2.0f * b + ( c - a ) * u + ( 2.0f * a - 5.0f * b + 4.0f * c - d ) * u * u +
                                 ( 3.0f * b - a - 3.0f * c + d ) * u * u * u );
        // Never much past the two it lies between: no bulges where the data turn sharply.
        const float slack = 0.12f * std::abs( c - b );
        return clampf( v, std::min( b, c ) - slack, std::max( b, c ) + slack );
    };
    return { spline( &Station::m_zt ), spline( &Station::m_yt ), spline( &Station::m_zb ), spline( &Station::m_yb ),
             std::max( 0.004f, spline( &Station::m_w ) ) };
}

/**
 * @brief Value noise in space.
 * @param[in] p     where
 * @param[in] seed  which noise
 * @return 0..1
 */
float noise3( Vector3 p, uint64_t seed )
{
    const float  fx = std::floor( p.x ), fy = std::floor( p.y ), fz = std::floor( p.z );
    // Eased from cell to cell, so that a border drawn at one value has no kinks.
    auto         ease = []( float t ) { return t * t * ( 3.0f - 2.0f * t ); };
    const float  tx = ease( p.x - fx ), ty = ease( p.y - fy ), tz = ease( p.z - fz );
    const auto   ix = static_cast<int64_t>( fx ), iy = static_cast<int64_t>( fy ), iz = static_cast<int64_t>( fz );
    auto         corner = [&]( int dx, int dy, int dz )
    {
        return hashFloat( seed, static_cast<uint64_t>( ( ix + dx ) * 73856093 ^ ( iy + dy ) * 19349663 ^
                                                       ( iz + dz ) * 83492791 ) );
    };
    float v = 0.0f;
    for ( int dx = 0; dx < 2; ++dx )
        for ( int dy = 0; dy < 2; ++dy )
            for ( int dz = 0; dz < 2; ++dz )
                v += corner( dx, dy, dz ) * ( dx ? tx : 1 - tx ) * ( dy ? ty : 1 - ty ) * ( dz ? tz : 1 - tz );
    return v;
}

/** @brief One animal being built at one level. */
class Maker
{
public:
    /**
     * @brief Prepares a build.
     * @param[in] species  which
     * @param[in] spec     how
     * @param[in] level    how finely
     */
    Maker( const Species &species, const AnimalSpec &spec, const Level &level );

    /**
     * @brief Builds it facing +z with its origin at its feet, at scale 1.
     * @param[out] m     where the triangles go
     * @param[in]  part  0 the whole, 1 the front half, 2 the rear (running dogs)
     */
    void build( MeshBuilder &m, int part );

private:
    /**
     * @brief The mark of a slot: the colours are put in later, on the copy (paintCopy()).
     * @param[in] slot  which
     * @return a colour that stands for it
     */
    Color colour( int slot ) const;

    /** @brief A place on the built skin. */
    struct Skin
    {
        Vector3 m_p{};   ///< the point
        Vector3 m_n{};   ///< the way out
    };

    /**
     * @brief A place on the skin as it was built.
     * @param[in] s   the station (beyond the last: towards the tip of that end)
     * @param[in] th  degrees from the top, negative: the right side
     * @return it
     */
    Skin surf( float s, float th ) const;

    /**
     * @brief The triangles of one side's ear or palm as one curved plate with a round edge (horn: round tines).
     * @param[in,out] m        where it goes
     * @param[in]     corners  three for each triangle; the first one is the root
     * @param[in]     slot     its colour
     */
    void plate( MeshBuilder &m, const std::vector<Vector3> &corners, int slot ) const;

    /**
     * @brief A seal's flipper from its root a-b to its end t: a soft lobe behind, a curved paddle in front.
     * @param[in,out] m    where it goes
     * @param[in]     a    one end of the root
     * @param[in]     b    the other
     * @param[in]     t    the end
     * @param[in]     col  its colour
     */
    void flipper( MeshBuilder &m, Vector3 a, Vector3 b, Vector3 t, Color col ) const;

    /**
     * @brief Whisker pads and a nose at the end of the head.
     * @param[in,out] m  where they go
     */
    void muzzle( MeshBuilder &m ) const;

    /**
     * @brief The point of a mesh nearest to one.
     * @param[in]  m        the mesh
     * @param[in]  count    its first vertices to look at
     * @param[in]  p        the point
     * @param[out] q        the nearest
     * @param[out] outside  how far p is outside (0: inside)
     */
    static void nearest( const MeshBuilder &m, size_t count, Vector3 p, Skin &q, float &outside );

    /**
     * @brief The station at a length along the spine.
     * @param[in] run  metres from the rump
     * @return the station
     */
    float stationRun( float run ) const;

    /**
     * @brief The length along the spine at a station.
     * @param[in] s  the station
     * @return metres from the rump
     */
    float runAt( float s ) const;

    /**
     * @brief Stripes and spots: pieces of their own, a little off the skin.
     * @param[out] m  where they go
     */
    void markings( MeshBuilder &m ) const;

    /**
     * @brief A stripe across the outer side of a piece of a leg.
     * @param[out] m     where it goes
     * @param[in]  a     the joint above
     * @param[in]  b     the joint below
     * @param[in]  u     where between them
     * @param[in]  side  +1 left, -1 right
     */
    void band( MeshBuilder &m, const Joint &a, const Joint &b, float u, float side ) const;

    /**
     * @brief The slot of the painted zone a point of the skin lies in.
     * @param[in] v  the point
     * @return the slot (-1: in none)
     */
    int zoneSlot( const Vtx &v ) const;

    /**
     * @brief How far inside a patch a point of the skin is.
     * @param[in] v  the point
     * @return positive inside, negative outside
     */
    float blot( const Vtx &v ) const;

    /**
     * @brief A skin triangle: cut along the border of a patch, so that the border runs round and not along the edges.
     * @param[out] m  where it goes
     * @param[in]  a  first corner
     * @param[in]  b  second
     * @param[in]  c  third
     */
    void paint( MeshBuilder &m, const Vtx &a, const Vtx &b, const Vtx &c ) const;

    /**
     * @brief The skin along the spine.
     * @param[out] m     where it goes
     * @param[in]  from  the first station
     * @param[in]  to    the last
     */
    void body( MeshBuilder &m, float from, float to );

    /**
     * @brief A hoof, a paw or a webbed foot under a leg.
     * @param[in,out] m    the triangles
     * @param[in]     end  the leg's last joint
     */
    void foot( MeshBuilder &m, const Joint &end ) const;

    /**
     * @brief A smooth round rod through joints: a leg, a tail, a horn.
     * @param[out] m      where it goes
     * @param[in]  j      the joints, posed
     * @param[in]  sides  points round it
     * @param[in]  slot   its colour
     * @param[in]  tip    the colour of its last piece (-1: the same)
     * @param[in]  sock   below this height it is coloured sockSlot (0: nowhere)
     * @param[in]  grown  its top is lit like the skin it grows out of
     */
    void rod( MeshBuilder &m, const std::vector<Joint> &j, int sides, int slot, int tip = -1, float sock = 0.0f,
              bool grown = false ) const;

    /**
     * @brief A foreleg or a hind leg in this pose.
     * @param[in] front  which pair
     * @param[in] side   +1 left, -1 right
     * @return the joints (empty: not drawn)
     */
    std::vector<Joint> leg( bool front, float side ) const;

    /**
     * @brief Half the width of the trunk of the standing animal.
     * @param[in] z  where along it
     * @return metres (very large beyond the trunk's ends)
     */
    float halfWidthAt( float z ) const;

    /**
     * @brief A bird's spread wings: thin and arched, in two sections that bend at the wrist.
     * @param[out] m  where they go
     */
    void spreadWings( MeshBuilder &m ) const;

    /**
     * @brief A flying bird's tail: a small flat fan.
     * @param[out] m      where it goes
     * @param[in]  chain  the species' tail
     */
    void fan( MeshBuilder &m, const Chain &chain ) const;

    /**
     * @brief Ears, eyes, fins, chains, mane and wings.
     * @param[out] m     where they go
     * @param[in]  part  as build()
     */
    void extras( MeshBuilder &m, int part );

    /** @brief Works out the pose's movements. */
    void pose();

    const Species    &m_sp;       ///< the species
    const AnimalSpec &m_spec;     ///< the animal
    const Level       m_level;    ///< how finely
    Motion            m_move;     ///< the pose
    uint64_t          m_coatKey;  ///< its patches' seed

    std::vector<std::vector<Vtx>> m_grid;     ///< the skin's rings as built
    std::vector<float>            m_along;    ///< the station of each ring
    std::vector<float>            m_runs;     ///< the length along the spine at each
    std::vector<float>            m_angles;   ///< degrees from the top of each point round a ring
    std::array<Vtx, 2>            m_ends{};   ///< the tips that close the two ends
    size_t                        m_skin = 0; ///< the vertices of the skin: the first of the mesh
    float                         m_loose = 0.0f; ///< the worst of the roots of ears, eyes, fins and horns

public:
    /**
     * @brief How far off the body the loosest root of an ear, eye, fin or horn stands.
     * @return as a part of the body's length (0: all on it or in it)
     */
    float loosest() const { return m_loose; }
};

Maker::Maker( const Species &species, const AnimalSpec &spec, const Level &level )
    : m_sp( species ), m_spec( spec ), m_level( level )
{
    m_coatKey = spec.m_herd ? spec.m_key : hash64( spec.m_key % 5 + 3 );
    pose();
}

void Maker::pose()
{
    const int   n = static_cast<int>( m_sp.m_body.size() );
    const int   neck = std::min( m_sp.m_neck, n - 1 ), head = std::min( m_sp.m_head, n - 1 );
    const auto &b = m_sp.m_body;
    const Station &sn = b[static_cast<size_t>( neck )], &sh = b[static_cast<size_t>( head )];
    m_move.m_neck = static_cast<float>( neck );
    m_move.m_head = static_cast<float>( head );
    m_move.m_neckPivot = { 0.5f * ( sn.m_zt + sn.m_zb ), 0.5f * ( sn.m_yt + sn.m_yb ) };
    m_move.m_headPivot = { 0.5f * ( sh.m_zt + sh.m_zb ), 0.5f * ( sh.m_yt + sh.m_yb ) };
    m_move.m_neckYaw = m_spec.m_turn;
    if ( neck >= n - 1 ) m_move.m_neck = 99.0f, m_move.m_neckYaw = 0.0f;
    // The neck's joints, from the withers to the head.
    const float withers = static_cast<float>( neck ) - 0.6f;
    m_move.m_step = std::max( 0.1f, static_cast<float>( head ) - 0.2f - withers ) / Motion::JOINTS;
    for ( int i = 0; i < Motion::JOINTS; ++i )
    {
        const float   t = withers + ( static_cast<float>( i ) + 0.5f ) * m_move.m_step;
        const Station q = stationAt( m_sp, t );
        m_move.m_station[static_cast<size_t>( i )] = t;
        m_move.m_joint[static_cast<size_t>( i )] = { 0.5f * ( q.m_zt + q.m_zb ), 0.5f * ( q.m_yt + q.m_yb ) };
    }

    const float shoulderY = m_sp.m_front.empty() ? 0.0f : m_sp.m_front.front().m_p.y;
    const float shoulderZ = m_sp.m_front.empty() ? 0.3f : m_sp.m_front.front().m_p.z;
    const float hipY = m_sp.m_hind.empty() ? shoulderY : m_sp.m_hind.front().m_p.y;
    const float hipZ = m_sp.m_hind.empty() ? -0.3f : m_sp.m_hind.front().m_p.z;
    float       low = 1e9f, high = 0.0f;   // the trunk's lowest belly and highest back
    for ( int i = 1; i < std::max( 2, neck ); ++i )
        low = std::min( low, b[static_cast<size_t>( i )].m_yb ), high = std::max( high, b[static_cast<size_t>( i )].m_yt );

    switch ( m_spec.m_pose )
    {
    case AnimalPoseE::GRAZE:
    case AnimalPoseE::DRINK:
    {   // The neck goes down until the muzzle is at the ground.
        if ( m_move.m_neck > 90.0f ) break;
        for ( float a = 0.1f; a <= 3.1f; a += 0.08f )
        {
            m_move.m_neckPitch = -a;
            // The head turns back up as far as the neck went past what it needs, so that the muzzle points down.
            m_move.m_headPitch = std::max( std::min( 0.3f, a * 0.3f ), a - 0.9f );
            float least = 1e9f;
            for ( int i = head; i < n; ++i )
            {
                const Station &q = b[static_cast<size_t>( i )];
                least = std::min( { least, m_move.at( { 0, q.m_yb, q.m_zb }, static_cast<float>( i ) ).y,
                                    m_move.at( { 0, q.m_yt, q.m_zt }, static_cast<float>( i ) ).y } );
            }
            if ( least < 0.06f ) break;
        }
        break;
    }
    case AnimalPoseE::LIE:
    {
        m_move.m_lift = -low + 0.02f;
        break;
    }
    case AnimalPoseE::SIT:
    {   // The rump down to the ground, the chest up, the head level. An upright body sits as it stands.
        const Station &front = b[static_cast<size_t>( neck )];
        if ( front.m_yt - b.front().m_yt > std::abs( front.m_zt - b.front().m_zt ) ) break;
        const float reach = std::max( 0.15f, shoulderZ - hipZ );
        m_move.m_bodyPivot = { shoulderZ, shoulderY };
        m_move.m_bodyPitch = std::asin( clampf( ( shoulderY - ( hipY - low ) - 0.02f ) / reach, 0.0f, 0.82f ) );
        m_move.m_neckPitch = -0.6f * m_move.m_bodyPitch;
        m_move.m_headPitch = -0.3f * m_move.m_bodyPitch;
        break;
    }
    case AnimalPoseE::REAR:
        m_move.m_bodyPivot = { hipZ, hipY };
        m_move.m_bodyPitch = 0.85f;
        m_move.m_neckPitch = -0.3f;
        break;
    case AnimalPoseE::RUN:
        m_move.m_neckPitch = m_sp.m_bird ? -0.2f : -0.25f;
        m_move.m_lift = 0.04f * high;
        break;
    case AnimalPoseE::FLY:
        m_move.m_lift = -0.5f * ( low + high );
        if ( m_move.m_neck < 90.0f )
        {   // The long neck goes out ahead.
            const Station &last = b.back();
            const float    a = std::atan2( last.m_yt - m_move.m_neckPivot.y, std::max( 0.05f, last.m_zt - m_move.m_neckPivot.x ) );
            m_move.m_neckPitch = -0.75f * std::max( 0.0f, a );
            m_move.m_headPitch = 0.3f * std::max( 0.0f, a );
        }
        break;
    case AnimalPoseE::SWIM:
        if ( !m_sp.m_water ) m_move.m_lift = -( low + 0.42f * ( high - low ) );
        break;
    default: break;
    }
}

Color Maker::colour( int slot ) const
{
    // From afar a striped or spotted coat is one colour between the two.
    int mixed = 0;
    if ( slot == COAT && !m_level.m_extras && m_sp.m_pattern != PatternE::NONE && m_sp.m_pattern != PatternE::PATCHES )
        mixed = static_cast<int>( m_sp.m_pattern );
    return Color{ static_cast<unsigned char>( slot ), static_cast<unsigned char>( mixed ), 77, 255 };
}

/**
 * @brief The colour a slot has for one animal.
 * @param[in] sp     its species
 * @param[in] spec   the animal, with its words
 * @param[in] shade  its brightness
 * @param[in] slot   which
 * @return the colour
 */
Color slotColour( const Species &sp, const AnimalSpec &spec, float shade, int slot )
{
    if ( spec.m_statue.a )
        return slot == EYE || slot == HOOF ? scaleColor( spec.m_statue, 0.7f ) : spec.m_statue;
    Color c = sp.m_col[static_cast<size_t>( slot )];
    if ( slot == HORN && spec.m_horn.a ) return spec.m_horn;
    if ( slot == COAT && spec.m_coat.a ) c = spec.m_coat;
    if ( slot == MARK && spec.m_coat2.a ) c = spec.m_coat2;
    // What has the coat's colour in the species takes the coat's new one.
    const Color own = sp.m_col[COAT];
    if ( slot != COAT && spec.m_coat.a && slot != EYE && ( !c.a || ( c.r == own.r && c.g == own.g && c.b == own.b ) ) )
        c = spec.m_coat;
    if ( !c.a )
    {
        const Color coat = spec.m_coat.a ? spec.m_coat : own;
        switch ( slot )
        {
        case EYE: c = { 20, 16, 14, 255 }; break;
        case HOOF: c = { 46, 40, 36, 255 }; break;
        case HORN: c = { 222, 212, 188, 255 }; break;
        case BEAK: c = { 232, 170, 50, 255 }; break;
        case SKIN: c = { 200, 130, 120, 255 }; break;
        case MANE: c = scaleColor( coat, 0.6f ); break;
        default: c = coat; break;
        }
    }
    return slot == EYE ? c : scaleColor( c, shade );
}

/**
 * @brief Puts the colours into a copy of a built animal.
 * @param[in,out] m      the triangles
 * @param[in]     first  the first vertex of the copy
 * @param[in]     sp     the species
 * @param[in]     spec   the animal
 * @param[in]     key    its key before the herd's coats were counted down
 */
void paintCopy( MeshBuilder &m, size_t first, const Species &sp, const AnimalSpec &spec, uint64_t key )
{
    const float shade = spec.m_herd && !spec.m_statue.a ? 0.9f + 0.18f * hashFloat( key, 31 ) : 1.0f;
    // How much of the second colour a coat seen from afar has, by pattern.
    static const float part[] = { 0.0f, 0.0f, 0.34f, 0.22f, 0.55f, 0.14f };
    std::array<Color, SLOTS> made{};
    for ( int i = 0; i < SLOTS; ++i ) made[static_cast<size_t>( i )] = slotColour( sp, spec, shade, i );
    m.repaint( first,
               [&]( Color c )
               {
                   if ( c.b != 77 || c.r >= SLOTS ) return c;
                   const Color own = made[c.r];
                   if ( !c.g || c.g >= std::size( part ) ) return own;
                   const Color other = made[MARK];
                   const float k = part[c.g];
                   auto        mix = [&]( unsigned char a, unsigned char b )
                   { return static_cast<unsigned char>( static_cast<float>( a ) * ( 1.0f - k ) + static_cast<float>( b ) * k ); };
                   return Color{ mix( own.r, other.r ), mix( own.g, other.g ), mix( own.b, other.b ), own.a };
               } );
}

int Maker::zoneSlot( const Vtx &v ) const
{
    int slot = -1;
    for ( const Zone &z : m_sp.m_zones )
        if ( v.m_s >= z.m_s0 && v.m_s <= z.m_s1 && v.m_th >= z.m_t0 && v.m_th <= z.m_t1 ) slot = z.m_slot;
    return slot;
}

float Maker::blot( const Vtx &v ) const
{
    return noise3( Vector3Scale( v.m_rest, 1.0f / m_sp.m_grain ), m_coatKey ) - 0.53f;
}

void Maker::paint( MeshBuilder &m, const Vtx &a, const Vtx &b, const Vtx &c ) const
{
    auto put = [&]( const Vtx &p, const Vtx &q, const Vtx &r, int slot )
    { m.triN( p.m_p, q.m_p, r.m_p, p.m_n, q.m_n, r.m_n, colour( slot ), m_spec.m_mat ); };
    const Vtx middle = between( between( a, b, 0.5f ), c, 1.0f / 3.0f );
    const int zone = zoneSlot( middle );
    // Patches are painted into the skin; stripes and spots lie on it as pieces of their own (markings()).
    if ( zone >= 0 || m_sp.m_pattern != PatternE::PATCHES )
    {
        put( a, b, c, zone >= 0 ? zone : COAT );
        return;
    }
    const std::array<const Vtx *, 3> v = { &a, &b, &c };
    const std::array<float, 3>       f = { blot( a ), blot( b ), blot( c ) };
    const std::array<bool, 3>        in = { f[0] > 0.0f, f[1] > 0.0f, f[2] > 0.0f };
    // From afar the triangles stay whole.
    if ( !m_level.m_extras || ( in[0] == in[1] && in[1] == in[2] ) )
    {
        put( a, b, c, blot( middle ) > 0.0f ? MARK : COAT );
        return;
    }
    // The corner that is alone on its side of the border, and the two points where the border crosses its edges.
    const size_t lone = in[1] == in[2] ? 0 : in[0] == in[2] ? 1 : 2, next = ( lone + 1 ) % 3, last = ( lone + 2 ) % 3;
    const Vtx    p = between( *v[lone], *v[next], f[lone] / ( f[lone] - f[next] ) );
    const Vtx    q = between( *v[lone], *v[last], f[lone] / ( f[lone] - f[last] ) );
    put( *v[lone], p, q, in[lone] ? MARK : COAT );
    put( p, *v[next], *v[last], in[lone] ? COAT : MARK );
    put( p, *v[last], q, in[lone] ? COAT : MARK );
}

void Maker::body( MeshBuilder &m, float from, float to )
{
    const int   sides = m_level.m_sides;
    const float span = to - from;
    int         rings = std::max( m_level.m_bare ? 3 : 4, static_cast<int>( std::lround( span * m_level.m_rings ) ) + 1 );
    const float        step = span / static_cast<float>( rings - 1 );
    std::vector<float> along( static_cast<size_t>( rings ) );
    for ( int r = 0; r < rings; ++r ) along[static_cast<size_t>( r )] = from + step * static_cast<float>( r );
    // A ring lies on every edge of a painted zone, so that the edge runs along it.
    std::vector<float> edges;
    for ( const Zone &z : m_sp.m_zones )
        for ( float edge : { z.m_s0, z.m_s1 } )
            if ( edge > from + 0.05f && edge < to - 0.05f ) edges.push_back( edge );
    std::sort( edges.begin(), edges.end() );
    edges.erase( std::unique( edges.begin(), edges.end() ), edges.end() );
    std::vector<bool> held( along.size(), false );
    for ( float edge : edges )
    {
        size_t best = 0;
        for ( size_t r = 1; r < along.size(); ++r )
            if ( std::abs( along[r] - edge ) < std::abs( along[best] - edge ) ) best = r;
        if ( std::abs( along[best] - edge ) < 0.05f ) continue;
        if ( best > 0 && best + 1 < along.size() && !held[best] && std::abs( along[best] - edge ) < 0.4f * step )
            along[best] = edge, held[best] = true;
        else
        {
            const auto at = std::upper_bound( along.begin(), along.end(), edge ) - along.begin();
            along.insert( along.begin() + at, edge );
            held.insert( held.begin() + at, true );
        }
    }
    rings = static_cast<int>( along.size() );
    // Round the body likewise: the nearest line of points is turned onto a zone's edge (both sides alike).
    // Half a step off the top, so that the flanks are even and the back has a flat of its own.
    std::vector<float> angles( static_cast<size_t>( sides ) );
    for ( int i = 0; i < sides; ++i ) angles[static_cast<size_t>( i )] = 360.0f * ( static_cast<float>( i ) + 0.5f ) / static_cast<float>( sides );
    std::vector<bool> turned( angles.size(), false );
    for ( const Zone &z : m_sp.m_zones )
        for ( float edge : { z.m_t0, z.m_t1 } )
        {
            if ( edge <= 4.0f || edge >= 172.0f ) continue;
            int best = 0;
            for ( int i = 1; i < sides / 2; ++i )
                if ( std::abs( angles[static_cast<size_t>( i )] - edge ) < std::abs( angles[static_cast<size_t>( best )] - edge ) ) best = i;
            const size_t b = static_cast<size_t>( best );
            const float  low = best ? angles[b - 1] + 8.0f : 6.0f, high = angles[b + 1] - 8.0f;
            if ( turned[b] || edge < low || edge > high || std::abs( angles[b] - edge ) > 270.0f / static_cast<float>( sides ) )
                continue;
            angles[b] = edge, turned[b] = true;
            angles[static_cast<size_t>( sides - 1 - best )] = 360.0f - edge;
        }
    std::vector<std::vector<Vtx>> grid( static_cast<size_t>( rings ), std::vector<Vtx>( static_cast<size_t>( sides ) ) );
    std::vector<Vtx>              ends( 2 );
    std::vector<float>            runs( static_cast<size_t>( rings ) );
    float                         run = 0.0f;
    Vector2                       before{};
    for ( int r = 0; r < rings; ++r )
    {
        const float   t = along[static_cast<size_t>( r )];
        const Station q = stationAt( m_sp, t );
        const Vector2 c = { 0.5f * ( q.m_zt + q.m_zb ), 0.5f * ( q.m_yt + q.m_yb ) };
        if ( r ) run += Vector2Distance( before, c );
        before = c;
        runs[static_cast<size_t>( r )] = run;
        for ( int i = 0; i < sides; ++i )
        {
            const float th = angles[static_cast<size_t>( i )] * DEG2RAD;
            const float cs = std::cos( th ), sn = std::sin( th );
            // A little fuller than an ellipse.
            const float cf = std::copysign( std::pow( std::abs( cs ), 0.85f ), cs );
            const float sf = std::copysign( std::pow( std::abs( sn ), 0.85f ), sn );
            Vtx        &v = grid[static_cast<size_t>( r )][static_cast<size_t>( i )];
            v.m_rest = { q.m_w * sf, c.y + ( q.m_yt - c.y ) * cf, c.x + ( q.m_zt - c.x ) * cf };
            v.m_s = t;
            v.m_th = std::abs( th * RAD2DEG > 180.0f ? 360.0f - th * RAD2DEG : th * RAD2DEG );
            v.m_run = run;
            Vector3 p = v.m_rest;
            if ( m_sp.m_wool > 0.0f && t < m_move.m_head - 0.5f && r > 0 && r < rings - 1 )
            {
                const float k = 1.0f + m_sp.m_wool / std::max( 0.08f, q.m_w ) *
                                           ( ( sides < 14 ? 2.0f * hashFloat( 91, static_cast<uint64_t>( r * 37 + i ) ) - 0.7f
                                                       // Close by in soft locks a hand's breadth across, not a crumple.
                                                       : 3.2f * noise3( Vector3Scale( v.m_rest, 9.0f ), 91 ) - 1.3f ) );
                p = { p.x * k, c.y + ( p.y - c.y ) * k, c.x + ( p.z - c.x ) * k };
            }
            v.m_p = m_move.at( p, t );
        }
    }
    // The ends close over a point a little beyond the last ring.
    auto centre = [&]( int r )
    {
        Vector3 sum{};
        for ( const Vtx &v : grid[static_cast<size_t>( r )] ) sum = Vector3Add( sum, v.m_p );
        return Vector3Scale( sum, 1.0f / static_cast<float>( sides ) );
    };
    for ( int e = 0; e < 2; ++e )
    {
        const int     r = e ? rings - 1 : 0, next = e ? rings - 2 : 1;
        const Vector3 c = centre( r ), away = Vector3Normalize( Vector3Subtract( c, centre( next ) ) );
        const float   reach = 0.45f * stationAt( m_sp, e ? to : from ).m_w;
        Vtx           v = grid[static_cast<size_t>( r )][0];
        v.m_p = Vector3Add( c, Vector3Scale( away, reach ) );
        v.m_n = away;
        v.m_rest = { 0, v.m_rest.y, v.m_rest.z };
        v.m_th = 90.0f;
        ends[static_cast<size_t>( e )] = v;
    }
    // Smooth normals on the grid.
    for ( int r = 0; r < rings; ++r )
        for ( int i = 0; i < sides; ++i )
        {
            auto at = [&]( int rr, int ii ) -> Vector3
            {
                if ( rr < 0 ) return ends[0].m_p;
                if ( rr >= rings ) return ends[1].m_p;
                return grid[static_cast<size_t>( rr )][static_cast<size_t>( ( ii + sides ) % sides )].m_p;
            };
            const Vector3 up = Vector3Subtract( at( r + 1, i ), at( r - 1, i ) );
            const Vector3 round = Vector3Subtract( at( r, i + 1 ), at( r, i - 1 ) );
            Vector3       nrm = Vector3Normalize( Vector3CrossProduct( up, round ) );
            const Vector3 out = Vector3Subtract( at( r, i ), centre( r ) );
            if ( Vector3DotProduct( nrm, out ) < 0.0f ) nrm = Vector3Negate( nrm );
            if ( Vector3LengthSqr( nrm ) < 0.5f ) nrm = Vector3Normalize( out );
            grid[static_cast<size_t>( r )][static_cast<size_t>( i )].m_n = nrm;
        }
    // Triangles, each wound so that its face looks the way its normals do.
    auto put = [&]( const Vtx &a, const Vtx &b, const Vtx &c )
    {
        const Vector3 face = Vector3CrossProduct( Vector3Subtract( b.m_p, a.m_p ), Vector3Subtract( c.m_p, a.m_p ) );
        const Vector3 nrm = Vector3Add( a.m_n, Vector3Add( b.m_n, c.m_n ) );
        if ( Vector3DotProduct( face, nrm ) >= 0.0f )
            paint( m, a, b, c );
        else
            paint( m, a, c, b );
    };
    for ( int r = 0; r + 1 < rings; ++r )
        for ( int i = 0; i < sides; ++i )
        {
            const Vtx &a = grid[static_cast<size_t>( r )][static_cast<size_t>( i )];
            const Vtx &b = grid[static_cast<size_t>( r )][static_cast<size_t>( ( i + 1 ) % sides )];
            const Vtx &c = grid[static_cast<size_t>( r + 1 )][static_cast<size_t>( ( i + 1 ) % sides )];
            const Vtx &d = grid[static_cast<size_t>( r + 1 )][static_cast<size_t>( i )];
            put( a, b, c );
            put( a, c, d );
        }
    for ( int e = 0; e < 2; ++e )
    {
        const int     r = e ? rings - 1 : 0;
        const Vtx    &tip = ends[static_cast<size_t>( e )];
        const Vector3 c = centre( r ), out = Vector3Subtract( tip.m_p, c );
        // Close by the end is a dome, not a point: a muzzle, a rump.
        std::vector<Vtx> mid;
        if ( sides >= 14 )
            for ( const Vtx &v : grid[static_cast<size_t>( r )] )
            {
                Vtx q = v;
                q.m_p = Vector3Add( Vector3Lerp( v.m_p, c, 0.3f ), Vector3Scale( out, 0.72f ) );
                q.m_n = Vector3Normalize( Vector3Lerp( v.m_n, tip.m_n, 0.55f ) );
                mid.push_back( q );
            }
        for ( int i = 0; i < sides; ++i )
        {
            const size_t u = static_cast<size_t>( i ), w = static_cast<size_t>( ( i + 1 ) % sides );
            const Vtx   &a = grid[static_cast<size_t>( r )][u], &b = grid[static_cast<size_t>( r )][w];
            Vtx          point = tip;
            point.m_th = a.m_th;
            if ( mid.empty() )
                put( point, a, b );
            else
            {
                put( a, b, mid[w] );
                put( a, mid[w], mid[u] );
                put( point, mid[u], mid[w] );
            }
        }
    }
    m_grid = std::move( grid );
    m_along = std::move( along );
    m_runs = std::move( runs );
    m_angles = std::move( angles );
    m_ends = { ends[0], ends[1] };
}

void Maker::rod( MeshBuilder &m, const std::vector<Joint> &given, int sides, int slot, int tip, float sock, bool grown ) const
{
    // Close by a joint more lies between every two, on a curve through them: knees, necks of horns and tails bend
    // softly instead of at a kink.
    const bool         soft = sides >= 8 && given.size() > 2;
    std::vector<Joint> more;
    if ( soft )
    {
        const int last = static_cast<int>( given.size() ) - 1;
        for ( int k = 0; k < last; ++k )
        {
            const Joint &a = given[static_cast<size_t>( std::max( 0, k - 1 ) )], &b = given[static_cast<size_t>( k )],
                        &c = given[static_cast<size_t>( k + 1 )], &d = given[static_cast<size_t>( std::min( last, k + 2 ) )];
            auto mid = []( float p, float q, float r, float t ) { return ( 9.0f * ( q + r ) - p - t ) / 16.0f; };
            more.push_back( b );
            Vector3 at = { mid( a.m_p.x, b.m_p.x, c.m_p.x, d.m_p.x ), mid( a.m_p.y, b.m_p.y, c.m_p.y, d.m_p.y ),
                           mid( a.m_p.z, b.m_p.z, c.m_p.z, d.m_p.z ) };
            at.y = std::max( at.y, std::min( b.m_p.y, c.m_p.y ) );   // nothing through the ground
            more.push_back( { at, std::max( 0.6f * std::min( b.m_r, c.m_r ), mid( a.m_r, b.m_r, c.m_r, d.m_r ) ) } );
        }
        more.push_back( given.back() );
    }
    const std::vector<Joint> &j = soft ? more : given;
    const int                 n = static_cast<int>( j.size() );
    if ( n < 2 ) return;
    const int tipFrom = n - ( soft ? 3 : 2 );   // the first piece of the last one the data gave
    std::vector<std::vector<Vector3>> ring( static_cast<size_t>( n ) ), nrm( static_cast<size_t>( n ) );
    Vector3                           side = { 1.0f, 0.0f, 0.0f };
    for ( int k = 0; k < n; ++k )
    {
        const Vector3 dir = Vector3Normalize( Vector3Subtract( j[static_cast<size_t>( std::min( n - 1, k + 1 ) )].m_p,
                                                               j[static_cast<size_t>( std::max( 0, k - 1 ) )].m_p ) );
        // The side axis stays near the last ring's, square to the way the rod goes.
        side = Vector3Subtract( side, Vector3Scale( dir, Vector3DotProduct( side, dir ) ) );
        if ( Vector3Length( side ) < 0.1f ) side = Vector3CrossProduct( dir, Vector3{ 0.0f, 0.0f, 1.0f } );
        side = Vector3Normalize( side );
        const Vector3 other = Vector3CrossProduct( dir, side );
        for ( int i = 0; i < sides; ++i )
        {
            const float   a = Tau * ( static_cast<float>( i ) + 0.5f ) / static_cast<float>( sides );
            const Vector3 d = Vector3Add( Vector3Scale( side, std::cos( a ) ), Vector3Scale( other, std::sin( a ) ) );
            Vector3       p = Vector3Add( j[static_cast<size_t>( k )].m_p, Vector3Scale( d, j[static_cast<size_t>( k )].m_r ) );
            if ( p.y < 0.0f && j[static_cast<size_t>( k )].m_p.y >= 0.0f && j[static_cast<size_t>( k )].m_p.y < 0.01f ) p.y = 0.0f;
            ring[static_cast<size_t>( k )].push_back( p );
            nrm[static_cast<size_t>( k )].push_back( d );
        }
    }
    if ( grown && !m_level.m_bare )
        for ( int k = 0; k < std::min( soft ? 3 : 2, n - 1 ); ++k )
            for ( size_t i = 0; i < static_cast<size_t>( sides ); ++i )
            {
                // (The nearest point of the grid does: it is only the light.)
                const Vector3 p = ring[static_cast<size_t>( k )][i];
                const Vtx    *best = &m_grid[0][0];
                for ( const std::vector<Vtx> &row : m_grid )
                    for ( const Vtx &v : row )
                        if ( Vector3DistanceSqr( v.m_p, p ) < Vector3DistanceSqr( best->m_p, p ) ) best = &v;
                Vector3 &own = nrm[static_cast<size_t>( k )][i];
                own = Vector3Normalize( Vector3Lerp( own, best->m_n, k == 0 ? 0.75f : soft && k == 1 ? 0.5f : 0.3f ) );
            }
    auto col = [&]( int piece, float y )
    {
        if ( tip >= 0 && piece >= tipFrom ) return colour( tip );
        return colour( y < sock ? m_sp.m_sockSlot : slot );
    };
    auto put = [&]( Vector3 a, Vector3 b, Vector3 c, Vector3 na, Vector3 nb, Vector3 nc, Color k )
    {
        const Vector3 face = Vector3CrossProduct( Vector3Subtract( b, a ), Vector3Subtract( c, a ) );
        if ( Vector3DotProduct( face, Vector3Add( na, Vector3Add( nb, nc ) ) ) >= 0.0f )
            m.triN( a, b, c, na, nb, nc, k, m_spec.m_mat );
        else
            m.triN( a, c, b, na, nc, nb, k, m_spec.m_mat );
    };
    for ( int k = 0; k + 1 < n; ++k )
        for ( int i = 0; i < sides; ++i )
        {
            const size_t a = static_cast<size_t>( k ), b = a + 1, u = static_cast<size_t>( i ),
                         v = static_cast<size_t>( ( i + 1 ) % sides );
            const Color  c = col( k, 0.5f * ( j[a].m_p.y + j[b].m_p.y ) );
            put( ring[a][u], ring[a][v], ring[b][v], nrm[a][u], nrm[a][v], nrm[b][v], c );
            put( ring[a][u], ring[b][v], ring[b][u], nrm[a][u], nrm[b][v], nrm[b][u], c );
        }
    if ( m_level.m_bare ) return;   // from afar the open ends do not show
    for ( int e = grown ? 1 : 0; e < 2; ++e )
    {
        const size_t k = e ? static_cast<size_t>( n - 1 ) : 0, next = e ? static_cast<size_t>( n - 2 ) : 1;
        if ( j[k].m_r < 0.004f ) continue;
        const Vector3 out = Vector3Normalize( Vector3Subtract( j[k].m_p, j[next].m_p ) );
        Vector3       c = Vector3Add( j[k].m_p, Vector3Scale( out, 0.35f * j[k].m_r ) );
        const bool    ground = j[k].m_p.y < 0.01f && out.y < -0.5f;
        if ( ground ) c = j[k].m_p;
        for ( int i = 0; i < sides; ++i )
        {
            const size_t u = static_cast<size_t>( i ), v = static_cast<size_t>( ( i + 1 ) % sides );
            put( c, ring[k][u], ring[k][v], out, ground ? out : nrm[k][u], ground ? out : nrm[k][v],
                 col( e ? n - 2 : 0, j[k].m_p.y ) );
        }
    }
}

float Maker::halfWidthAt( float z ) const
{
    const int end = std::min( m_sp.m_neck, static_cast<int>( m_sp.m_body.size() ) - 1 );
    for ( int i = 0; i < end; ++i )
    {
        const Station &a = m_sp.m_body[static_cast<size_t>( i )], &b = m_sp.m_body[static_cast<size_t>( i + 1 )];
        const float    za = 0.5f * ( a.m_zt + a.m_zb ), zb = 0.5f * ( b.m_zt + b.m_zb );
        if ( z >= za && z <= zb && zb > za ) return a.m_w + ( b.m_w - a.m_w ) * ( z - za ) / ( zb - za );
    }
    return 1e3f;   // beyond the trunk (an upright body): left as it is
}

std::vector<Joint> Maker::leg( bool front, float side ) const
{
    const std::vector<Joint> &src = front ? m_sp.m_front : m_sp.m_hind;
    if ( src.size() < 2 ) return {};
    const AnimalPoseE p = m_spec.m_pose;
    if ( p == AnimalPoseE::SWIM && !m_sp.m_water && m_sp.m_bird ) return {};
    std::vector<Joint> j = src;
    // The top of the thigh is drawn in under the skin, so that the leg grows out of the body.
    j.front().m_p.x = std::min( j.front().m_p.x, std::max( 0.0f, halfWidthAt( j.front().m_p.z ) - 0.95f * j.front().m_r ) );
    for ( Joint &q : j ) q.m_p.x *= side;
    const size_t n = j.size();
    const Joint  top = j.front();
    const float  ground = j.back().m_p.y;   // 0 for a leg that stands, higher for an arm that hangs
    // Turns the leg about its top and stretches it so that its foot is where it was before, plus lift.
    auto swing = [&]( float a, float foot )
    {
        for ( size_t k = 1; k < n; ++k ) j[k].m_p = Motion::pitch( j[k].m_p, { top.m_p.z, top.m_p.y }, a );
        const float have = top.m_p.y - j.back().m_p.y, want = top.m_p.y - foot;
        if ( have > 0.01f )
            for ( size_t k = 1; k < n; ++k ) j[k].m_p.y = top.m_p.y + ( j[k].m_p.y - top.m_p.y ) * want / have;
    };
    const float r = j.back().m_r;
    switch ( p )
    {
    case AnimalPoseE::WALK:
    {
        const bool fore = ( side > 0.0f ) == front;   // diagonal pairs
        swing( fore ? 0.28f : -0.24f, ground + ( front && side > 0.0f ? 0.12f * ( top.m_p.y - ground ) : 0.0f ) );
        if ( front && side > 0.0f )
            for ( size_t k = n / 2 + 1; k < n; ++k ) j[k].m_p.z -= 0.16f * ( top.m_p.y - ground );
        break;
    }
    case AnimalPoseE::RUN:
        swing( front ? ( side > 0 ? 0.85f : 0.55f ) : ( side > 0 ? -0.75f : -0.5f ),
               ground + ( top.m_p.y - ground ) * ( side > 0 ? 0.28f : 0.1f ) );
        for ( Joint &q : j ) q.m_p = m_move.body( q.m_p );
        break;
    case AnimalPoseE::FLY:
        if ( !m_sp.m_bird ) break;
        for ( size_t k = 0; k < n; ++k )
        {   // Trailing out behind.
            if ( k ) j[k].m_p = Motion::pitch( j[k].m_p, { top.m_p.z, top.m_p.y }, -1.35f );
            j[k].m_p.y += m_move.m_lift;
        }
        break;
    case AnimalPoseE::PERCH: break;
    case AnimalPoseE::LIE:
    {
        if ( m_sp.m_bird ) return {};
        const float y = j.front().m_p.y + m_move.m_lift;
        const float len = top.m_p.y - ground;
        const float x = j.front().m_p.x, out = side * ( front ? 0.0f : 0.35f * std::abs( x ) );
        const float z = top.m_p.z;
        j.front().m_p = { x, std::max( y, top.m_r * 0.7f ), z };
        const float rm = src[n / 2].m_r;
        if ( front )
            j = { { j.front().m_p, top.m_r }, { { x + out, rm, z - 0.12f * len }, rm * 1.3f },
                  { { x + out, rm * 0.9f, z + 0.3f * len }, rm }, { { x + out, r * 0.7f, z + 0.52f * len }, r * 0.9f } };
        else
            j = { { j.front().m_p, top.m_r }, { { x + out * 2.0f, rm * 1.4f, z + 0.3f * len }, rm * 1.6f },
                  { { x + out * 2.0f, rm, z - 0.12f * len }, rm }, { { x + out * 2.6f, r * 0.7f, z + 0.22f * len }, r * 0.9f } };
        break;
    }
    case AnimalPoseE::SIT:
    {
        const Vector3 t = m_move.body( top.m_p );
        if ( front )
        {   // Straight down from the lifted shoulder.
            j.front().m_p = t;
            break;
        }
        const float x = top.m_p.x, len = top.m_p.y, z = t.z;
        const float rm = src[n / 2].m_r;
        j = { { t, top.m_r }, { { x * 1.25f, std::max( rm * 1.5f, t.y + 0.1f * len ), z + 0.42f * len }, rm * 1.5f },
              { { x * 1.2f, rm, z - 0.02f * len }, rm }, { { x * 1.2f, r * 0.8f, z + 0.3f * len }, r },
              { { x * 1.2f, r * 0.6f, z + 0.42f * len }, r * 0.8f } };
        break;
    }
    case AnimalPoseE::REAR:
        if ( front )
        {
            const float len = top.m_p.y - ground;
            j.front().m_p = m_move.body( top.m_p );
            const Vector3 t = j.front().m_p;
            const float   rm = src[n / 2].m_r;
            j = { { t, top.m_r }, { { t.x, t.y - 0.25f * len, t.z + 0.3f * len }, rm * 1.3f },
                  { { t.x, t.y - 0.28f * len, t.z + 0.55f * len + ( side > 0 ? 0.08f * len : 0.0f ) }, rm },
                  { { t.x, t.y - 0.6f * len, t.z + 0.45f * len }, r } };
        }
        break;
    case AnimalPoseE::DRINK:
        if ( front )
        {
            swing( side > 0 ? 0.1f : -0.1f, ground );
        }
        break;
    default: break;
    }
    if ( p == AnimalPoseE::SWIM )
        for ( Joint &q : j ) q.m_p.y += m_move.m_lift;
    return j;
}

Maker::Skin Maker::surf( float s, float th ) const
{
    const float  deg = std::fmod( th + 720.0f, 360.0f );
    const size_t sides = m_angles.size(), rings = m_along.size();
    size_t       j = 0;
    while ( j < sides && m_angles[j] <= deg ) ++j;
    const size_t i = j == 0 ? sides - 1 : j - 1;
    j %= sides;
    const float a0 = m_angles[i], a1 = m_angles[j];
    const float wide = std::fmod( a1 - a0 + 360.0f, 360.0f );
    const float v = wide > 0.0f ? std::fmod( deg - a0 + 360.0f, 360.0f ) / wide : 0.0f;
    size_t      r = 0;
    while ( r + 2 < rings && m_along[r + 1] <= s ) ++r;
    const float u = clampf( ( s - m_along[r] ) / std::max( 1e-3f, m_along[r + 1] - m_along[r] ), 0.0f, 1.0f );
    auto        on = [&]( size_t rr, Vector3 Vtx::*what ) { return Vector3Lerp( m_grid[rr][i].*what, m_grid[rr][j].*what, v ); };
    Skin        out{ Vector3Lerp( on( r, &Vtx::m_p ), on( r + 1, &Vtx::m_p ), u ),
              Vector3Lerp( on( r, &Vtx::m_n ), on( r + 1, &Vtx::m_n ), u ) };
    // Beyond the last ring: on the cap that closes that end.
    if ( s > m_along.back() )
    {
        const float k = clampf( s - m_along.back(), 0.0f, 1.0f );
        out = { Vector3Lerp( on( rings - 1, &Vtx::m_p ), m_ends[1].m_p, k ),
                Vector3Lerp( on( rings - 1, &Vtx::m_n ), m_ends[1].m_n, k ) };
    }
    out.m_n = Vector3Normalize( out.m_n );
    return out;
}

void Maker::nearest( const MeshBuilder &m, size_t count, Vector3 p, Skin &q, float &outside )
{
    const float *pos = m.positions().data(), *nrm = m.normals().data();
    float        best = 1e18f;
    for ( size_t t = 0; t + 2 < count; t += 3 )
    {
        const Vector3 a = { pos[t * 3], pos[t * 3 + 1], pos[t * 3 + 2] }, b = { pos[t * 3 + 3], pos[t * 3 + 4], pos[t * 3 + 5] },
                      c = { pos[t * 3 + 6], pos[t * 3 + 7], pos[t * 3 + 8] };
        // The closest point of a triangle: in its face, on an edge or at a corner.
        const Vector3 ab = Vector3Subtract( b, a ), ac = Vector3Subtract( c, a ), ap = Vector3Subtract( p, a );
        const float   d1 = Vector3DotProduct( ab, ap ), d2 = Vector3DotProduct( ac, ap );
        const float   d00 = Vector3DotProduct( ab, ab ), d01 = Vector3DotProduct( ab, ac ), d11 = Vector3DotProduct( ac, ac );
        const float   det = d00 * d11 - d01 * d01;
        float         v = det > 1e-20f ? ( d11 * d1 - d01 * d2 ) / det : -1.0f;
        float         w = det > 1e-20f ? ( d00 * d2 - d01 * d1 ) / det : -1.0f;
        Vector3       at{};
        if ( v >= 0.0f && w >= 0.0f && v + w <= 1.0f )
            at = Vector3Add( a, Vector3Add( Vector3Scale( ab, v ), Vector3Scale( ac, w ) ) );
        else
        {
            auto on = [&]( Vector3 from, Vector3 to )
            {
                const Vector3 e = Vector3Subtract( to, from );
                const float   l = Vector3LengthSqr( e );
                const float   k = l > 1e-20f ? clampf( Vector3DotProduct( Vector3Subtract( p, from ), e ) / l, 0.0f, 1.0f ) : 0.0f;
                return Vector3Add( from, Vector3Scale( e, k ) );
            };
            at = on( a, b );
            for ( const Vector3 &other : { on( b, c ), on( c, a ) } )
                if ( Vector3DistanceSqr( other, p ) < Vector3DistanceSqr( at, p ) ) at = other;
        }
        const float d = Vector3DistanceSqr( at, p );
        if ( d >= best ) continue;
        best = d;
        q.m_p = at;
        q.m_n = Vector3Normalize( { nrm[t * 3] + nrm[t * 3 + 3] + nrm[t * 3 + 6], nrm[t * 3 + 1] + nrm[t * 3 + 4] + nrm[t * 3 + 7],
                                    nrm[t * 3 + 2] + nrm[t * 3 + 5] + nrm[t * 3 + 8] } );
    }
    outside = Vector3DotProduct( Vector3Subtract( p, q.m_p ), q.m_n ) > 0.0f ? std::sqrt( best ) : 0.0f;
}

float Maker::runAt( float s ) const
{
    size_t r = 0;
    while ( r + 2 < m_along.size() && m_along[r + 1] <= s ) ++r;
    const float u = clampf( ( s - m_along[r] ) / std::max( 1e-3f, m_along[r + 1] - m_along[r] ), 0.0f, 1.0f );
    return m_runs[r] + ( m_runs[r + 1] - m_runs[r] ) * u;
}

float Maker::stationRun( float run ) const
{
    size_t r = 0;
    while ( r + 2 < m_runs.size() && m_runs[r + 1] <= run ) ++r;
    const float u = clampf( ( run - m_runs[r] ) / std::max( 1e-5f, m_runs[r + 1] - m_runs[r] ), 0.0f, 1.0f );
    return m_along[r] + ( m_along[r + 1] - m_along[r] ) * u;
}

void Maker::markings( MeshBuilder &m ) const
{
    const PatternE pattern = m_sp.m_pattern;
    if ( !m_level.m_extras || pattern == PatternE::NONE || pattern == PatternE::PATCHES ) return;
    const bool  few = m_level.m_split == 0;   // a herd's, a lighter one
    const float off = clampf( 0.012f * backOf( m_sp ), 0.002f, 0.012f );
    const float last = static_cast<float>( m_sp.m_body.size() - 1 );
    const float head = std::min( m_move.m_head, last );
    // Over the trunk and the neck (a shell's plates over the trunk alone).
    const float first = runAt( 0.45f );
    const float end = runAt( pattern == PatternE::NET && m_sp.m_front.size() < 4 ? std::min( m_move.m_neck, last ) : head + 0.2f );
    const float span = std::max( 0.01f, end - first );
    auto        put = [&]( const Skin &a, const Skin &b, const Skin &c, float lift )
    {
        const Vector3 p = Vector3Add( a.m_p, Vector3Scale( a.m_n, lift ) ), q = Vector3Add( b.m_p, Vector3Scale( b.m_n, lift ) ),
                      r = Vector3Add( c.m_p, Vector3Scale( c.m_n, lift ) );
        const Vector3 face = Vector3CrossProduct( Vector3Subtract( q, p ), Vector3Subtract( r, p ) );
        if ( Vector3DotProduct( face, Vector3Add( a.m_n, Vector3Add( b.m_n, c.m_n ) ) ) >= 0.0f )
            m.triN( p, q, r, a.m_n, b.m_n, c.m_n, colour( MARK ), m_spec.m_mat );
        else
            m.triN( p, r, q, a.m_n, c.m_n, b.m_n, colour( MARK ), m_spec.m_mat );
    };
    if ( pattern == PatternE::STRIPES )
    {
        const int count = std::clamp( static_cast<int>( std::lround( span / std::max( 0.01f, m_sp.m_grain ) ) ), few ? 6 : 8,
                                      few ? 8 : 12 );
        const float gap = span / static_cast<float>( count );
        for ( int k = 0; k < count; ++k )
            for ( float side : { -1.0f, 1.0f } )
            {
                const auto  seed = static_cast<uint64_t>( k * 2 + ( side > 0.0f ? 1 : 0 ) );
                const float at = first + gap * ( static_cast<float>( k ) + 0.5f );
                const float low = 112.0f + 36.0f * hashFloat( m_coatKey + 5, seed );
                // Its points lie on the body's own edges, so that no stretch of it cuts into the flank.
                std::vector<float> th = { 0.0f };
                for ( float a : m_angles )
                    if ( a > 6.0f && a < low - 10.0f ) th.push_back( a );
                th.push_back( low );
                std::array<Skin, 2> prev{};
                for ( size_t i = 0; i < th.size(); ++i )
                {
                    const float t = th[i];
                    const float wob = 0.22f * gap * std::sin( t * 0.055f + 6.0f * hashFloat( 41, static_cast<uint64_t>( k ) ) ) *
                                      clampf( t / 40.0f, 0.0f, 1.0f );
                    const float half = i + 1 == th.size() ? 0.0f
                                                          : 0.21f * gap * ( 0.8f + 0.4f * hashFloat( 43, seed ) ) *
                                                                ( 1.0f - 0.55f * clampf( ( t - 50.0f ) / ( low - 50.0f ), 0.0f, 1.0f ) );
                    const std::array<Skin, 2> now = { surf( stationRun( at + wob - half ), t * side ),
                                                      surf( stationRun( at + wob + half ), t * side ) };
                    if ( i )
                    {
                        put( prev[0], prev[1], now[1], off );
                        if ( half > 0.0f ) put( prev[0], now[1], now[0], off );
                    }
                    prev = now;
                }
            }
        return;
    }
    const bool  net = pattern == PatternE::NET;
    const int   count = few ? 14 : net ? 24 : 19;
    const float size = m_sp.m_grain * ( net ? 0.56f : pattern == PatternE::SPOTS ? 0.36f : 0.24f );
    for ( int k = 0; k < count; ++k )
        for ( float side : { -1.0f, 1.0f } )
        {
            const auto  seed = static_cast<uint64_t>( k * 2 + ( side > 0.0f ? 1 : 0 ) );
            const float u = ( static_cast<float>( k ) + 0.5f + 0.7f * ( hashFloat( m_coatKey + 1, seed ) - 0.5f ) ) /
                            static_cast<float>( count );
            const float turn = static_cast<float>( k ) * 0.618034f + 0.3f * hashFloat( m_coatKey + 2, seed ) +
                               ( side > 0.0f ? 0.0f : 0.37f );
            const float th = 10.0f + 108.0f * ( turn - std::floor( turn ) );
            const float at = first + span * u;
            const float r = size * ( net ? 0.85f + 0.3f * hashFloat( m_coatKey + 3, seed )
                                         : 0.6f + 0.8f * hashFloat( m_coatKey + 3, seed ) );
            const float per = std::max( 1e-4f, Vector3Distance( surf( stationRun( at ), th - 6.0f ).m_p,
                                                                surf( stationRun( at ), th + 6.0f ).m_p ) / 12.0f );
            const float rot = 6.3f * hashFloat( m_coatKey + 4, seed );
            const int   corners = r > 0.03f ? 6 : 5;
            std::array<Skin, 6> rim{};
            for ( int i = 0; i < corners; ++i )
            {
                const float a = rot + Tau * static_cast<float>( i ) / static_cast<float>( corners );
                const float t = clampf( th + r * std::sin( a ) / per, 0.0f, 150.0f );
                rim[static_cast<size_t>( i )] = surf( stationRun( at + r * std::cos( a ) ), t * side );
            }
            const float lift = off + 0.05f * std::max( 0.0f, r - 0.03f );
            if ( r > 0.07f )
            {   // A large one is bent about its middle.
                const Skin mid = surf( stationRun( at ), th * side );
                for ( int i = 0; i < corners; ++i )
                    put( mid, rim[static_cast<size_t>( i )], rim[static_cast<size_t>( ( i + 1 ) % corners )], lift );
            }
            else
                for ( int i = 1; i + 1 < corners; ++i )
                    put( rim[0], rim[static_cast<size_t>( i )], rim[static_cast<size_t>( i + 1 )], lift );
        }
}

void Maker::band( MeshBuilder &m, const Joint &a, const Joint &b, float u, float side ) const
{
    const Vector3 along = Vector3Subtract( b.m_p, a.m_p );
    const float   length = Vector3Length( along );
    if ( length < 0.01f ) return;
    const Vector3 dir = Vector3Scale( along, 1.0f / length );
    Vector3       out = { side, 0.0f, 0.0f };
    out = Vector3Normalize( Vector3Subtract( out, Vector3Scale( dir, Vector3DotProduct( out, dir ) ) ) );
    const Vector3 other = Vector3CrossProduct( dir, out );
    const float   half = std::min( 0.3f * length, 0.16f * m_sp.m_grain );
    std::array<Vector3, 2> prev{}, before{};
    for ( int i = 0; i <= 4; ++i )
    {
        const float                  th = ( -100.0f + 50.0f * static_cast<float>( i ) ) * DEG2RAD;
        const Vector3                n = Vector3Add( Vector3Scale( out, std::cos( th ) ), Vector3Scale( other, std::sin( th ) ) );
        const float                  thin = i == 0 || i == 4 ? 0.2f : 1.0f;
        const std::array<float, 2>   where = { u - thin * half / length, u + thin * half / length };
        std::array<Vector3, 2>       now{}, nn{ n, n };
        for ( size_t e = 0; e < 2; ++e )
        {
            const float r = a.m_r + ( b.m_r - a.m_r ) * where[e];
            now[e] = Vector3Add( Vector3Add( a.m_p, Vector3Scale( along, where[e] ) ), Vector3Scale( n, r * 1.04f + 0.006f ) );
        }
        if ( i )
        {
            const bool flip = Vector3DotProduct( Vector3CrossProduct( Vector3Subtract( prev[1], prev[0] ),
                                                                      Vector3Subtract( now[1], prev[0] ) ), n ) < 0.0f;
            const Color k = colour( MARK );
            if ( flip )
            {
                m.triN( prev[0], now[1], prev[1], before[0], nn[1], before[1], k, m_spec.m_mat );
                m.triN( prev[0], now[0], now[1], before[0], nn[0], nn[1], k, m_spec.m_mat );
            }
            else
            {
                m.triN( prev[0], prev[1], now[1], before[0], before[1], nn[1], k, m_spec.m_mat );
                m.triN( prev[0], now[1], now[0], before[0], nn[1], nn[0], k, m_spec.m_mat );
            }
        }
        prev = now, before = nn;
    }
}

void Maker::spreadWings( MeshBuilder &m ) const
{
    const Station a = stationAt( m_sp, m_sp.m_wingFront ), b = stationAt( m_sp, m_sp.m_wingBack );
    const float   y = 0.5f * ( a.m_yb + a.m_yt ) + 0.25f * ( a.m_yt - a.m_yb ) + m_move.m_lift;
    const float   L = m_sp.m_span;
    const bool    point = m_sp.m_tips == BirdWingE::POINTED, finger = m_sp.m_tips == BirdWingE::FINGERED;
    const float   chord = clampf( a.m_zt - b.m_zt, 0.27f * L, 0.36f * L ) * ( point ? 0.75f : 1.0f );
    /** @brief A cross section of the wing. */
    struct Rib
    {
        float m_out;     ///< along the span
        float m_lead;    ///< how far the front edge is ahead of the root's, of the span
        float m_chord;   ///< how broad, of the root's
        float m_up;      ///< how high, of the span
    };
    // Shoulder, arm, wrist, hand, tip.
    const std::array<Rib, 5> ribs = { { { 0.0f, 0.0f, 1.0f, 0.0f },
                                        { 0.23f, 0.08f, 0.94f, 0.07f },
                                        { 0.46f, 0.14f, 0.80f, 0.11f },
                                        { 0.73f, 0.04f, 0.60f, 0.09f },
                                        { finger ? 0.84f : 1.0f, point ? -0.24f : -0.07f,
                                          point ? 0.03f : finger ? 0.52f : 0.30f, 0.07f } } };
    const Color  wing = colour( WING ), tip = colour( MARK );
    const size_t first = m.vertexCount();
    const size_t step = m_level.m_split > 0 ? 1 : 2;
    for ( float side : { -1.0f, 1.0f } )
    {
        // Front edge, the crown of the arch and the back edge of a rib.
        auto section = [&]( size_t k )
        {
            const Rib  &r = ribs[k];
            const float x = side * ( a.m_w * 0.6f + ( L - a.m_w * 0.6f ) * r.m_out ), h = y + r.m_up * L;
            const float z = a.m_zt + r.m_lead * L, c = r.m_chord * chord;
            return std::array<Vector3, 3>{ Vector3{ x, h, z }, Vector3{ x, h + 0.11f * c, z - 0.35f * c },
                                           Vector3{ x, h - 0.03f * c, z - c } };
        };
        auto flat = [&]( Vector3 p, Vector3 q, Vector3 r, Color col )
        {   // seen from both sides
            m.tri( p, q, r, col, m_spec.m_mat );
            m.tri( p, r, q, col, m_spec.m_mat );
        };
        for ( size_t k = 0; k + step < ribs.size(); k += step )
        {
            const auto  p = section( k ), q = section( k + step );
            const Color col = k >= 2 ? tip : wing;
            if ( m_level.m_bare )
            {
                flat( p[0], q[0], q[2], col );
                flat( p[0], q[2], p[2], col );
                continue;
            }
            // The upper side arched over its crown, the lower one flat.
            const std::array<std::array<Vector3, 3>, 6> skin = { { { p[0], q[0], q[1] }, { p[0], q[1], p[1] },
                                                                   { p[1], q[1], q[2] }, { p[1], q[2], p[2] },
                                                                   { p[0], q[2], q[0] }, { p[0], p[2], q[2] } } };
            for ( size_t i = 0; i < skin.size(); ++i )
            {
                Vector3       u = skin[i][0], v = skin[i][1], w = skin[i][2];
                const Vector3 n = Vector3CrossProduct( Vector3Subtract( v, u ), Vector3Subtract( w, u ) );
                if ( ( n.y > 0.0f ) != ( i < 4 ) ) std::swap( v, w );
                m.tri( u, v, w, col, m_spec.m_mat );
            }
        }
        const auto end = section( ribs.size() - 1 );
        if ( finger && !m_level.m_bare )
        {   // The long feathers spread, each on its own.
            const int count = m_level.m_split > 0 ? 4 : 3;
            for ( int i = 0; i < count; ++i )
            {
                const float   u = static_cast<float>( i ) / static_cast<float>( count );
                const float   w = u + 0.75f / static_cast<float>( count ), mid = 0.5f * ( u + w );
                const Vector3 p = Vector3Lerp( end[0], end[2], u ), q = Vector3Lerp( end[0], end[2], w );
                const Vector3 t = Vector3Add( Vector3Lerp( p, q, 0.5f ),
                                              Vector3{ side * L * ( 0.22f - 0.08f * mid ), 0.03f * L * ( 1.0f - mid ),
                                                       L * ( 0.01f - 0.12f * mid ) } );
                flat( p, t, q, tip );
            }
        }
        else if ( !point && !m_level.m_bare )
        {   // A rounded end.
            const Vector3 t = Vector3Add( Vector3Lerp( end[0], end[2], 0.55f ), Vector3{ side * 0.07f * L, -0.01f * L, 0 } );
            flat( end[0], t, end[1], tip );
            flat( end[1], t, end[2], tip );
        }
    }
    if ( !m_level.m_bare ) m.smoothNormals( first, 55.0f );
}

void Maker::fan( MeshBuilder &m, const Chain &chain ) const
{
    const Joint  &from = chain.m_joints.front(), &to = chain.m_joints.back();
    const Vector3 root = m_move.body( from.m_p ), along = Vector3Subtract( m_move.body( to.m_p ), root );
    const float   wide = std::max( 1.5f * from.m_r, 0.38f * Vector3Length( along ) ), thick = 0.25f * from.m_r;
    const Color   col = colour( chain.m_slot ), tip = colour( chain.m_tip >= 0 ? chain.m_tip : chain.m_slot );
    auto          at = [&]( float u, float x, float y )
    { return Vector3Add( root, Vector3Add( Vector3Scale( along, u ), Vector3{ x, y, 0.0f } ) ); };
    const std::array<Vector3, 5> rim = { at( 0.0f, -0.8f * from.m_r, 0.0f ), at( 0.88f, -wide, 0.0f ),
                                         at( 1.08f, 0.0f, 0.0f ), at( 0.88f, wide, 0.0f ),
                                         at( 0.0f, 0.8f * from.m_r, 0.0f ) };
    for ( float face : { 1.0f, -1.0f } )
    {
        const Vector3 crown = at( 0.4f, 0.0f, face * thick );
        for ( size_t i = 0; i < rim.size(); ++i )
        {
            Vector3       u = rim[i], v = rim[( i + 1 ) % rim.size()];
            const Vector3 n = Vector3CrossProduct( Vector3Subtract( v, u ), Vector3Subtract( crown, u ) );
            if ( ( n.y > 0.0f ) != ( face > 0.0f ) ) std::swap( u, v );
            m.tri( u, v, crown, i == 1 || i == 2 ? tip : col, m_spec.m_mat );
        }
    }
}

void Maker::extras( MeshBuilder &m, int part )
{
    const float length = std::max( 0.05f, m_runs.back() );
    const float sink = std::min( 0.01f, 0.006f * length );
    // A root is put on what is built already when it stands off it, sunk a little; how far off it stays is kept.
    auto        rooted = [&]( Vector3 p, size_t count, float near, float touch )
    {
        Skin  q{};
        float outside = 0.0f;
        nearest( m, count, p, q, outside );
        if ( outside > touch && outside < near * length )
        {
            p = Vector3Subtract( q.m_p, Vector3Scale( q.m_n, sink ) );
            nearest( m, count, p, q, outside );
        }
        return std::pair<Vector3, float>{ p, outside };
    };
    const float head = std::min( m_move.m_head, static_cast<float>( m_sp.m_body.size() - 1 ) );
    auto        tri = [&]( Vector3 a, Vector3 b, Vector3 c, Vector3 inside, Color k )
    {
        Vector3 n = Vector3Normalize( Vector3CrossProduct( Vector3Subtract( b, a ), Vector3Subtract( c, a ) ) );
        const Vector3 mid = Vector3Scale( Vector3Add( a, Vector3Add( b, c ) ), 1.0f / 3.0f );
        if ( Vector3DotProduct( n, Vector3Subtract( mid, inside ) ) < 0.0f )
            m.triN( a, c, b, Vector3Negate( n ), Vector3Negate( n ), Vector3Negate( n ), k, m_spec.m_mat );
        else
            m.triN( a, b, c, n, n, n, k, m_spec.m_mat );
    };
    // A thin lens between a root and a tip.
    auto blade = [&]( Vector3 a, Vector3 b, Vector3 t, float thick, Color front, Color back )
    {
        const Vector3 n = Vector3Scale( Vector3Normalize( Vector3CrossProduct( Vector3Subtract( b, a ), Vector3Subtract( t, a ) ) ), thick );
        const Vector3 c = Vector3Scale( Vector3Add( a, Vector3Add( b, t ) ), 1.0f / 3.0f );
        const Vector3 u = Vector3Add( c, n ), d = Vector3Subtract( c, n );
        if ( m_level.m_sides < 12 )
        {
            tri( a, b, u, c, front ), tri( b, t, u, c, front ), tri( t, a, u, c, front );
            tri( a, b, d, c, back ), tri( b, t, d, c, back ), tri( t, a, d, c, back );
            return;
        }
        // Close by the edges are bowed and the point is rounded: an ear, a flipper, not a cut-out.
        auto bowed = [&]( Vector3 from, float k )
        {
            const Vector3 on = Vector3Lerp( from, t, k );
            return Vector3Add( on, Vector3Scale( Vector3Subtract( on, Vector3Lerp( c, t, k * 0.9f ) ), 0.5f ) );
        };
        const std::array<Vector3, 7> rim = { a, bowed( a, 0.45f ), bowed( a, 0.82f ), Vector3Lerp( c, t, 0.97f ),
                                             bowed( b, 0.82f ), bowed( b, 0.45f ), b };
        for ( size_t i = 0; i < rim.size(); ++i )
        {
            const Vector3 p = rim[i], q = rim[( i + 1 ) % rim.size()];
            tri( p, q, u, c, front );
            tri( p, q, d, c, back );
        }
    };
    if ( part != 2 && m_level.m_extras )
    {
        for ( const Spot &e : m_sp.m_eyes )
            for ( float side : { -1.0f, 1.0f } )
            {
                const Skin    at = surf( e.m_s, e.m_th * side );
                const Vector3 out = at.m_n;
                const float   r = e.m_size;
                Vector3       u = Vector3Normalize( Vector3CrossProduct( out, Vector3{ 0, 0, 1 } ) );
                if ( Vector3LengthSqr( u ) < 0.5f ) u = { 0, 1, 0 };
                const Vector3 w = Vector3CrossProduct( out, u );
                // A low dome seated in the skin; an eye with a ring has its pupil on top.
                auto dome = [&]( float radius, float rise, int slot )
                {
                    const Vector3 c = Vector3Add( at.m_p, Vector3Scale( out, rise - 0.3f * radius ) );
                    const Vector3 tip = Vector3Add( c, Vector3Scale( out, 0.8f * radius ) );
                    const int sides = m_level.m_sides >= 14 ? 8 : 4;
                    auto      rim = [&]( int i )
                    {
                        const float a = Tau * static_cast<float>( i ) / static_cast<float>( sides );
                        return Vector3Add( c, Vector3Add( Vector3Scale( u, radius * std::cos( a ) ),
                                                          Vector3Scale( w, radius * std::sin( a ) ) ) );
                    };
                    for ( int i = 0; i < sides; ++i ) tri( rim( i ), rim( i + 1 ), tip, at.m_p, colour( slot ) );
                };
                if ( m_level.m_sides >= 14 && e.m_slot == EYE )
                {   // Close by an eye is a bead.
                    m.ball( Vector3Add( at.m_p, Vector3Scale( out, 0.25f * r ) ), { r, r, r }, colour( e.m_slot ), 0 );
                    continue;
                }
                dome( r, 0.0f, e.m_slot );
                if ( e.m_slot != EYE ) dome( 0.5f * r, 0.6f * r, EYE );
            }
        for ( const Spot &e : m_sp.m_ears )
            for ( float side : { -1.0f, 1.0f } )
            {
                const Skin    at = surf( e.m_s, e.m_th * side );
                const Vector3 p = at.m_p;
                Vector3       dir = { e.m_out * side, e.m_up, -e.m_back };
                const Vector3 base = m_move.at( Vector3{}, e.m_s );
                dir = Vector3Normalize( Vector3Subtract( m_move.at( dir, e.m_s ), base ) );
                Vector3 across = Vector3Normalize( Vector3CrossProduct( dir, Vector3Subtract( m_move.at( Vector3{ 0, 0, 1 }, e.m_s ), base ) ) );
                const Vector3 root = Vector3Subtract( p, Vector3Scale( at.m_n, sink ) );
                if ( e.m_round )
                {
                    m.ball( Vector3Add( root, Vector3Scale( dir, 0.38f * e.m_size ) ),
                            Vector3{ e.m_wid * 0.5f, e.m_size * 0.55f, e.m_wid * 0.22f }, colour( e.m_slot ), m_level.m_sides >= 14 ? 1 : 0, m_spec.m_mat );
                    continue;
                }
                // Both corners of the ear's foot sit on the head, however it curves.
                auto foot = [&]( float k ) { return rooted( Vector3Add( root, Vector3Scale( across, k * e.m_wid ) ), m_skin, 0.2f, 0.0f ).first; };
                const Vector3 a = foot( 0.45f ), b = foot( -0.45f );
                const Vector3 t = Vector3Add( root, Vector3Scale( dir, e.m_size ) );
                blade( a, b, t, 0.18f * e.m_wid, colour( e.m_slot ), colour( e.m_slot ) );
            }
    }
    // An ear or an antler's palm of several pieces keeps its shape: it holds on where one of its corners meets the head.
    const bool compound = std::count_if( m_sp.m_fins.begin(), m_sp.m_fins.end(), []( const Fin &f ) { return f.m_head; } ) >= 3;
    float      held = 1e9f;   // how far off the head the nearest corner of such a one is
    const size_t sheets = m.vertexCount();
    // Close by, an elephant's ear or a moose's palm is one curved plate with a soft edge, a seal's fin a flipper.
    const bool                          plated = m_level.m_sides >= 12 && !m_level.m_bare;
    std::array<std::vector<Vector3>, 2> plates;   // the corners of each side's triangles
    int                                 plateSlot = COAT;
    for ( const Fin &f : m_sp.m_fins )
    {
        if ( part == 2 || ( !f.m_head && part != 0 ) ) continue;
        for ( float side : { 1.0f, -1.0f } )
        {
            if ( side < 0.0f && f.m_a.x == 0.0f && f.m_t.x == 0.0f ) break;
            auto at = [&]( Vector3 v )
            {
                v.x *= side;
                return f.m_head ? m_move.at( v, head ) : m_move.body( v );
            };
            const float thick = std::max( 0.006f, 0.08f * Vector3Distance( f.m_a, f.m_b ) );
            // The root is on the body, and so is the other end of a fin's foot.
            Vector3       a = at( f.m_a ), b = at( f.m_b );
            const Vector3 t = at( f.m_t );
            if ( compound && f.m_head )
            {
                for ( const Vector3 &corner : { a, b, t } ) held = std::min( held, rooted( corner, m_skin, 0.0f, 0.0f ).second );
            }
            else
            {
                const auto [on, loose] = rooted( a, m_skin, 0.15f, 0.0f );
                a = on;
                b = rooted( b, m_skin, 0.06f, 0.0f ).first;
                m_loose = std::max( m_loose, loose / length );
            }
            if ( compound && f.m_head && plated )
            {
                std::vector<Vector3> &of = plates[side > 0.0f ? 0 : 1];
                of.insert( of.end(), { a, b, t } );
                plateSlot = f.m_slot;
                continue;
            }
            if ( m_sp.m_flippers && !f.m_head && plated )
            {
                flipper( m, a, b, t, colour( f.m_slot ) );
                continue;
            }
            if ( m_level.m_bare || ( compound && f.m_head ) )
            {   // Far off a fin is one triangle, seen from both sides; the pieces of an ear or a palm make one smooth sheet.
                m.tri( a, b, t, colour( f.m_slot ), m_spec.m_mat );
                m.tri( a, t, b, colour( f.m_slot ), m_spec.m_mat );
                continue;
            }
            blade( a, b, t, std::min( thick, 0.12f ), colour( f.m_slot ), colour( f.m_slot ) );
        }
    }
    if ( compound && !m_level.m_bare && !plated ) m.smoothNormals( sheets, 70.0f );
    for ( const std::vector<Vector3> &of : plates )
        if ( !of.empty() ) plate( m, of, plateSlot );
    if ( m_sp.m_flippers && plated && part != 2 ) muzzle( m );
    if ( held < 1e8f ) m_loose = std::max( m_loose, held / length );
    if ( part != 2 && !m_level.m_bare && m_sp.m_mane > 0.0f && m_move.m_neck < 90.0f )
    {   // A crest of hair along the neck, from the withers to between the ears.
        const float from = m_move.m_neck - 0.4f, to = m_move.m_head + 0.25f;
        const int   steps = std::max( 2, static_cast<int>( std::lround( ( to - from ) * m_level.m_rings ) ) );
        Vector3     lastTop{}, lastL{}, lastR{};
        Skin        lastHalf{}, lastEnd{};
        for ( int i = 0; i <= steps; ++i )
        {
            const float t = from + ( to - from ) * static_cast<float>( i ) / static_cast<float>( steps );
            const Skin    at = surf( t, 0.0f );
            const Vector3 p = at.m_p, out = at.m_n;
            const float   k = i == 0 || i == steps ? 0.45f : 1.0f;
            const Vector3 top = Vector3Add( p, Vector3Scale( out, m_sp.m_mane * k ) );
            const Vector3 root = Vector3Subtract( p, Vector3Scale( out, 0.3f * m_sp.m_manew ) );
            const Vector3 left = Vector3Add( root, Vector3{ m_sp.m_manew, 0, 0 } ), right = Vector3Add( root, Vector3{ -m_sp.m_manew, 0, 0 } );
            const Color   c = colour( MANE );
            if ( i )
            {
                const Vector3 in = Vector3Scale( Vector3Add( lastL, right ), 0.5f );
                tri( lastL, left, top, in, c ), tri( lastL, top, lastTop, in, c );
                tri( right, lastR, lastTop, in, c ), tri( right, lastTop, top, in, c );
            }
            if ( m_sp.m_manefall > 0.0f )
            {   // The long hair lies over the left side of the neck, ragged at its ends.
                // Short at the withers, long further up, the ends ragged.
                const float fall = m_sp.m_manefall * std::min( 1.0f, 0.25f + 2.5f * static_cast<float>( i ) / static_cast<float>( steps ) ) *
                                   ( i == steps ? 0.4f : i % 2 ? 1.0f : 0.75f );
                Skin        half = surf( t, 0.55f * fall ), end = surf( t, fall );
                half.m_p = Vector3Add( half.m_p, Vector3Scale( half.m_n, 0.9f * m_sp.m_mane ) );
                end.m_p = Vector3Add( end.m_p, Vector3Scale( end.m_n, 0.55f * m_sp.m_mane ) );
                if ( i )
                {
                    auto lie = [&]( Vector3 u, Vector3 v, Vector3 w )
                    { tri( u, v, w, Vector3Subtract( u, Vector3Scale( at.m_n, 0.5f ) ), c ); };
                    lie( lastTop, top, half.m_p ), lie( lastTop, half.m_p, lastHalf.m_p );
                    lie( lastHalf.m_p, half.m_p, end.m_p ), lie( lastHalf.m_p, end.m_p, lastEnd.m_p );
                }
                lastHalf = half, lastEnd = end;
            }
            lastTop = top, lastL = left, lastR = right;
        }
    }
    if ( part != 2 && m_sp.m_bird && m_sp.m_span > 0.0f )
    {
        const Color wing = colour( WING ), tip = colour( MARK );
        if ( m_spec.m_pose == AnimalPoseE::FLY )
            spreadWings( m );
        else
        {   // Folded along the flanks, lying on the skin, the flight feathers out behind.
            const int steps = m_level.m_sides >= 14 ? 7 : m_level.m_split > 0 ? 4 : m_level.m_bare ? 2 : 3;
            for ( float side : { -1.0f, 1.0f } )
            {
                std::vector<std::array<Skin, 4>> rows;
                for ( int i = 0; i <= steps; ++i )
                {
                    const float   u = static_cast<float>( i ) / static_cast<float>( steps );
                    const float   t = m_sp.m_wingFront + ( m_sp.m_wingBack - m_sp.m_wingFront ) * u;
                    const float   w = stationAt( m_sp, t ).m_w;
                    // Broad in the middle, drawn in at both ends; close by along a curve.
                    const float   wide = i == 0 ? 8.0f : i == steps ? 16.0f
                                         : steps > 4 ? 14.0f + 30.0f * std::sin( PI * ( 0.12f + 0.76f * u ) ) : 42.0f;
                    const float   lift = i == 0 ? 0.003f : 0.006f + 0.09f * w;
                    std::array<Skin, 4> row{};
                    for ( int k = 0; k < 4; ++k )
                    {
                        Skin q = surf( t, side * ( 82.0f - 12.0f * u + ( static_cast<float>( k ) - 1.5f ) * 0.67f * wide ) );
                        q.m_p = Vector3Add( q.m_p, Vector3Scale( q.m_n, k == 1 || k == 2 ? lift : 0.7f * lift ) );
                        row[static_cast<size_t>( k )] = q;
                    }
                    rows.push_back( row );
                }
                auto lie = [&]( const Skin &a, const Skin &b, const Skin &c, Color k )
                {
                    const Vector3 face = Vector3CrossProduct( Vector3Subtract( b.m_p, a.m_p ), Vector3Subtract( c.m_p, a.m_p ) );
                    if ( Vector3DotProduct( face, Vector3Add( a.m_n, Vector3Add( b.m_n, c.m_n ) ) ) >= 0.0f )
                        m.triN( a.m_p, b.m_p, c.m_p, a.m_n, b.m_n, c.m_n, k, m_spec.m_mat );
                    else
                        m.triN( a.m_p, c.m_p, b.m_p, a.m_n, c.m_n, b.m_n, k, m_spec.m_mat );
                };
                for ( int i = 0; i < steps; ++i )
                {
                    const auto &a = rows[static_cast<size_t>( i )], &b = rows[static_cast<size_t>( i + 1 )];
                    const Color c = i == steps - 1 ? tip : wing;
                    for ( size_t k = 0; k < 3; ++k ) lie( a[k], b[k], b[k + 1], c ), lie( a[k], b[k + 1], a[k + 1], c );
                }
                // The long feathers' point, over the tail.
                const auto   &end = rows.back();
                const Vector3 base = m_move.at( Vector3{}, m_sp.m_wingBack );
                const Vector3 behind = Vector3Subtract( m_move.at( Vector3{ 0, 0, -1 }, m_sp.m_wingBack ), base );
                Skin          point = end[1];
                point.m_p = Vector3Scale( Vector3Add( end[1].m_p, end[2].m_p ), 0.5f );
                point.m_p = Vector3Add( point.m_p, Vector3Scale( behind, m_sp.m_wingTip ) );
                for ( size_t k = 0; k < 3; ++k ) lie( end[k], point, end[k + 1], tip );
            }
        }
    }
    for ( const Chain &c : m_sp.m_chains )
    {
        if ( ( part == 1 && !c.m_head ) || ( part == 2 && c.m_head ) ) continue;
        float thickest = 0.0f;
        for ( const Joint &q : c.m_joints ) thickest = std::max( thickest, q.m_r );
        if ( m_spec.m_pose == AnimalPoseE::FLY && m_sp.m_bird && c.m_op == OF_TAIL && !c.m_joints.empty() )
        {
            fan( m, c );
            continue;
        }
        if ( ( !m_level.m_extras && thickest < 0.03f ) || ( m_level.m_bare && thickest < 0.05f ) ) continue;
        // A part of the head moves with the head; one that sits further down (a ridge on the back, a throat pouch)
        // moves with what is under it.
        float under = head;
        if ( c.m_head && !c.m_joints.empty() )
        {
            float least = 1e9f;
            for ( size_t i = 0; i < m_sp.m_body.size(); ++i )
            {
                const Station &q = m_sp.m_body[i];
                const Vector3  centre = { 0.0f, 0.5f * ( q.m_yt + q.m_yb ), 0.5f * ( q.m_zt + q.m_zb ) };
                const float    d = Vector3Distance( c.m_joints.front().m_p, centre );
                if ( d < least ) least = d, under = static_cast<float>( i );
            }
            if ( under >= head - 1.5f ) under = head;
        }
        for ( float side : { 1.0f, -1.0f } )
        {
            if ( side < 0.0f && !c.m_both ) break;
            std::vector<Joint> j;
            if ( !c.m_head && !c.m_both )
            {   // A tail starts inside the body, so that it never hangs in the air behind it.
                const Station &q = m_sp.m_body[std::min<size_t>( 1, m_sp.m_body.size() - 1 )];
                const Vector3  heart = { 0.0f, 0.5f * ( q.m_yt + q.m_yb ), 0.5f * ( q.m_zt + q.m_zb ) };
                const Joint   &root = c.m_joints.front();
                Joint          in{ Vector3Lerp( root.m_p, heart, 0.7f ), root.m_r };
                in.m_p = m_move.body( in.m_p );
                in.m_p.y = std::max( in.m_p.y, in.m_r );
                j.push_back( in );
            }
            const size_t       step = m_level.m_split > 0 || c.m_joints.size() < 4 ? 1 : 2;
            for ( size_t k = 0; k < c.m_joints.size(); ++k )
            {
                if ( ( k % step || ( m_level.m_bare && k ) ) && k + 1 != c.m_joints.size() ) continue;
                Joint q = c.m_joints[k];
                q.m_p.x *= side;
                if ( c.m_head )
                    q.m_p = m_move.at( q.m_p, under );
                else if ( m_spec.m_pose == AnimalPoseE::LIE || m_spec.m_pose == AnimalPoseE::SIT )
                {   // The tail lies on the ground behind: each joint further down than the last.
                    q.m_p = m_move.body( q.m_p );
                    const float left = 1.0f - static_cast<float>( k ) / static_cast<float>( c.m_joints.size() - 1 );
                    q.m_p.y = std::max( q.m_r, std::min( q.m_p.y, m_move.body( c.m_joints[0].m_p ).y * left * left ) );
                }
                else
                {
                    q.m_p = m_move.body( q.m_p );
                    if ( m_spec.m_pose == AnimalPoseE::RUN && k && c.m_slot != COAT )
                        q.m_p.y = std::max( q.m_p.y, 0.6f * m_move.body( c.m_joints[0].m_p ).y + 0.4f * q.m_p.y );
                    q.m_p.y = std::max( q.m_p.y, q.m_r * 0.5f );
                }
                j.push_back( q );
            }
            if ( c.m_head && !j.empty() )
            {   // It starts on the head, or on another part of it.
                const auto [p, loose] = rooted( j.front().m_p, m.vertexCount(), 0.1f, 0.6f * j.front().m_r );
                j.front().m_p = p;
                if ( c.m_op != OF_BEAK ) m_loose = std::max( m_loose, std::max( 0.0f, loose - j.front().m_r ) / length );
            }
            else if ( c.m_op == OF_TAIL && m_level.m_extras && j.size() >= 4 )
            {   // A tail bends in a smooth line: a joint between each two, on a curve through them.
                std::vector<Joint> fine = { j[0], j[1] };
                for ( size_t k = 1; k + 1 < j.size(); ++k )
                {
                    const Vector3 a = j[k > 1 ? k - 1 : k].m_p, b = j[k].m_p, c2 = j[k + 1].m_p,
                                  d = j[std::min( j.size() - 1, k + 2 )].m_p;
                    Vector3 half = Vector3Scale( Vector3Add( b, c2 ), 9.0f / 16.0f );
                    half = Vector3Subtract( half, Vector3Scale( Vector3Add( a, d ), 1.0f / 16.0f ) );
                    fine.push_back( { half, 0.52f * ( j[k].m_r + j[k + 1].m_r ) } );
                    fine.push_back( j[k + 1] );
                }
                j = fine;
            }
            // (an antler close by is a round tube however thin)
            const int sides = c.m_slot == HORN && m_level.m_sides >= 12 ? 8
                                                                        : std::max( 3, std::min( m_level.m_legSides, thickest < 0.05f ? 4 : 8 ) );
            rod( m, j, sides, c.m_slot, c.m_tip );
        }
    }
}

void Maker::plate( MeshBuilder &m, const std::vector<Vector3> &corners, int slot ) const
{
    std::vector<Vector3>            v;
    std::vector<std::array<int, 3>> tris;
    auto                            index = [&]( Vector3 p )
    {
        for ( size_t i = 0; i < v.size(); ++i )
            if ( Vector3DistanceSqr( v[i], p ) < 1e-5f ) return static_cast<int>( i );
        v.push_back( p );
        return static_cast<int>( v.size() ) - 1;
    };
    // All turned the same way: up and forwards.
    Vector3 n{ 0.0f, 0.0f, 0.0f };
    for ( size_t i = 0; i + 2 < corners.size(); i += 3 )
    {
        std::array<int, 3> t = { index( corners[i] ), index( corners[i + 1] ), index( corners[i + 2] ) };
        Vector3 face = Vector3CrossProduct( Vector3Subtract( corners[i + 1], corners[i] ), Vector3Subtract( corners[i + 2], corners[i] ) );
        if ( face.y + face.z < 0.0f ) std::swap( t[1], t[2] ), face = Vector3Negate( face );
        n = Vector3Add( n, face );
        tris.push_back( t );
    }
    n = Vector3Normalize( n );
    std::map<std::pair<int, int>, int> uses;
    auto                               key = []( int a, int b ) { return std::pair<int, int>{ std::min( a, b ), std::max( a, b ) }; };
    for ( const auto &t : tris )
        for ( int i = 0; i < 3; ++i ) ++uses[key( t[i], t[( i + 1 ) % 3] )];
    std::map<int, std::vector<int>> edge;   // the neighbours of a corner along the outline
    for ( const auto &[e, times] : uses )
        if ( times == 1 ) edge[e.first].push_back( e.second ), edge[e.second].push_back( e.first );
    // Four for one, the new corners of the outline on a curve through the old ones.
    std::map<std::pair<int, int>, int> mids;
    auto                               mid = [&]( int a, int b )
    {
        const auto found = mids.find( key( a, b ) );
        if ( found != mids.end() ) return found->second;
        Vector3 p = Vector3Scale( Vector3Add( v[a], v[b] ), 0.5f );
        if ( uses[key( a, b )] == 1 && edge[a].size() == 2 && edge[b].size() == 2 )
        {
            const int before = edge[a][0] == b ? edge[a][1] : edge[a][0], after = edge[b][0] == a ? edge[b][1] : edge[b][0];
            p = Vector3Subtract( Vector3Scale( p, 9.0f / 8.0f ), Vector3Scale( Vector3Add( v[before], v[after] ), 1.0f / 16.0f ) );
        }
        v.push_back( p );
        return mids[key( a, b )] = static_cast<int>( v.size() ) - 1;
    };
    std::vector<std::array<int, 3>>  fine;
    std::vector<std::pair<int, int>> rim;
    for ( const auto &t : tris )
    {
        const int ab = mid( t[0], t[1] ), bc = mid( t[1], t[2] ), ca = mid( t[2], t[0] );
        fine.insert( fine.end(), { { t[0], ab, ca }, { ab, t[1], bc }, { ca, bc, t[2] }, { ab, bc, ca } } );
        for ( int i = 0; i < 3; ++i )
        {
            const int a = t[i], b = t[( i + 1 ) % 3], h = mid( a, b );
            if ( uses[key( a, b )] == 1 ) rim.push_back( { a, h } ), rim.push_back( { h, b } );
        }
    }
    // Hollow like a bowl round the root of the first triangle.
    const Vector3 root = corners.front();
    float         reach = 0.01f;
    for ( const Vector3 &p : v ) reach = std::max( reach, Vector3Distance( p, root ) );
    for ( Vector3 &p : v )
    {
        const float d = Vector3Distance( p, root ) / reach;
        p = Vector3Add( p, Vector3Scale( n, 0.2f * reach * ( d * d - 0.3f ) ) );
    }
    const float   thick = clampf( 0.045f * reach, 0.012f, 0.05f );
    const Vector3 half = Vector3Scale( n, 0.5f * thick );
    const Color   c = colour( slot );
    const size_t  first = m.vertexCount();
    for ( const auto &t : fine )
    {
        m.tri( Vector3Add( v[t[0]], half ), Vector3Add( v[t[1]], half ), Vector3Add( v[t[2]], half ), c, m_spec.m_mat );
        m.tri( Vector3Subtract( v[t[0]], half ), Vector3Subtract( v[t[2]], half ), Vector3Subtract( v[t[1]], half ), c, m_spec.m_mat );
    }
    // The edge is rounded: from the front face over a middle line outside to the back face.
    std::map<int, Vector3> out;
    for ( const auto &[a, b] : rim )
    {
        const Vector3 o = Vector3Normalize( Vector3CrossProduct( Vector3Subtract( v[b], v[a] ), n ) );
        for ( int k : { a, b } ) out[k] = Vector3Add( out.count( k ) ? out[k] : Vector3{ 0.0f, 0.0f, 0.0f }, o );
    }
    for ( const auto &[a, b] : rim )
    {
        const Vector3 oa = Vector3Add( v[a], Vector3Scale( Vector3Normalize( out[a] ), 0.6f * thick ) ),
                      ob = Vector3Add( v[b], Vector3Scale( Vector3Normalize( out[b] ), 0.6f * thick ) );
        m.quad( Vector3Add( v[a], half ), oa, ob, Vector3Add( v[b], half ), c, m_spec.m_mat );
        m.quad( oa, Vector3Subtract( v[a], half ), Vector3Subtract( v[b], half ), ob, c, m_spec.m_mat );
    }
    m.smoothNormals( first, 75.0f );
    if ( slot != HORN ) return;
    // A palm's points run out in round tines.
    Vector3 centre{ 0.0f, 0.0f, 0.0f };
    for ( const Vector3 &p : v ) centre = Vector3Add( centre, Vector3Scale( p, 1.0f / static_cast<float>( v.size() ) ) );
    for ( const auto &[k, next] : edge )
    {
        if ( next.size() != 2 ) continue;
        const float d = Vector3Distance( v[k], centre );
        if ( d <= Vector3Distance( v[next[0]], centre ) || d <= Vector3Distance( v[next[1]], centre ) || d < 0.5f * reach ) continue;
        rod( m, { Joint{ Vector3Lerp( centre, v[k], 0.6f ), 1.1f * thick }, Joint{ v[k], 0.8f * thick },
                  Joint{ Vector3Lerp( centre, v[k], 1.1f ), 0.35f * thick } },
             6, slot );
    }
}

void Maker::flipper( MeshBuilder &m, Vector3 a, Vector3 b, Vector3 t, Color col ) const
{
    const Vector3 foot = Vector3Scale( Vector3Add( a, b ), 0.5f );
    const float   len = Vector3Distance( foot, t ), root = 0.5f * Vector3Distance( a, b );
    if ( len < 0.02f ) return;
    const Vector3 along = Vector3Scale( Vector3Subtract( t, foot ), 1.0f / len );
    Vector3       n = Vector3Normalize( Vector3CrossProduct( Vector3Subtract( b, a ), along ) );
    if ( n.y < 0.0f ) n = Vector3Negate( n );
    Vector3 across = Vector3Normalize( Vector3CrossProduct( n, along ) );
    if ( across.z > 0.0f ) across = Vector3Negate( across );   // towards the tail
    // A hind flipper (it runs back from the rump) is a soft lobe, a front one a curved paddle.
    const bool  hind = along.z < -0.7f;
    const float wide = ( hind ? 0.24f : 0.2f ) * len, sweep = hind ? 0.0f : 0.22f * len;
    const float thick = std::max( 0.012f, 0.06f * len );
    constexpr int Steps = 7, Round = 8;
    std::vector<std::vector<Vector3>> rings;
    for ( int k = 0; k <= Steps; ++k )
    {
        const float u = static_cast<float>( k ) / Steps;
        // Narrow at the wrist, broad past the middle, round at the end.
        const float w = ( root * ( 1.0f - u ) * ( 1.0f - u ) + wide * std::sqrt( std::max( 0.0f, std::sin( PI * ( 0.08f + 0.88f * u ) ) ) ) ) *
                        ( k == Steps ? 0.5f : 1.0f );
        const float   h = thick * ( 1.0f - 0.7f * u ) * ( k == Steps ? 0.4f : 1.0f );
        const Vector3 at = Vector3Add( Vector3Lerp( foot, t, u ), Vector3Scale( across, sweep * u * u ) );
        std::vector<Vector3> ring;
        for ( int i = 0; i < Round; ++i )
        {
            const float turn = Tau * static_cast<float>( i ) / Round;
            ring.push_back( Vector3Add( at, Vector3Add( Vector3Scale( across, w * std::cos( turn ) ), Vector3Scale( n, h * std::sin( turn ) ) ) ) );
        }
        rings.push_back( std::move( ring ) );
    }
    m.loft( rings, col, m_spec.m_mat, 70.0f );
}

void Maker::muzzle( MeshBuilder &m ) const
{
    const float last = static_cast<float>( m_sp.m_body.size() - 1 );
    const float r = 0.6f * m_sp.m_body.back().m_w;
    for ( float side : { -1.0f, 1.0f } )
    {   // Two whisker pads under the nose.
        const Skin    at = surf( last - 0.3f, 100.0f * side );
        const Vector3 c = Vector3Subtract( at.m_p, Vector3Scale( at.m_n, 0.35f * r ) );
        m.ball( c, { 0.75f * r, 0.65f * r, 0.8f * r }, colour( BELLY ), 1 );
    }
    const Skin top = surf( last - 0.05f, 0.0f );
    m.ball( Vector3Add( top.m_p, Vector3{ 0.0f, -0.15f * r, 0.2f * r } ), { 0.5f * r, 0.38f * r, 0.4f * r }, colour( EYE ), 1 );
}

void Maker::foot( MeshBuilder &m, const Joint &end ) const
{
    // (a paw close by has points enough for its toes)
    const int   sides = m_sp.m_foot == FootE::PAW && m_level.m_sides >= 12 ? 16 : std::max( 6, m_level.m_legSides );
    const float r = end.m_r, x = end.m_p.x, z = end.m_p.z, y = std::max( 0.0f, end.m_p.y );
    // Rings from the sole up: half width, half length, how far ahead of the joint, height.
    struct Ring { float w, l, ahead, up; };
    const bool hoof = m_sp.m_foot == FootE::HOOF, paw = m_sp.m_foot == FootE::PAW;
    const std::array<Ring, 4> shape =
        hoof  ? std::array<Ring, 4>{ Ring{ 1.12f, 1.22f, 0.20f, 0.0f }, Ring{ 1.08f, 1.16f, 0.16f, 0.45f },
                                     Ring{ 0.90f, 0.94f, 0.04f, 1.15f }, Ring{ 0.55f, 0.55f, 0.0f, 1.40f } }
        : paw ? std::array<Ring, 4>{ Ring{ 1.30f, 1.60f, 0.45f, 0.0f }, Ring{ 1.45f, 1.80f, 0.48f, 0.55f },
                                     Ring{ 1.20f, 1.40f, 0.28f, 1.15f }, Ring{ 0.92f, 0.95f, 0.0f, 1.85f } }
              : std::array<Ring, 4>{ Ring{ 2.10f, 2.60f, 1.30f, 0.0f }, Ring{ 2.20f, 2.70f, 1.30f, 0.30f },
                                     Ring{ 1.50f, 1.80f, 0.80f, 0.70f }, Ring{ 0.60f, 0.70f, 0.10f, 1.00f } };
    const Color c = colour( hoof ? HOOF : y < m_sp.m_sock || paw ? ( y < m_sp.m_sock ? m_sp.m_sockSlot : LEGS ) : BEAK );
    std::vector<std::vector<Vector3>> rings;
    for ( const Ring &q : shape )
    {
        std::vector<Vector3> ring;
        for ( int i = 0; i < sides; ++i )
        {
            const float a = Tau * static_cast<float>( i ) / static_cast<float>( sides );
            // Three toes hinted at: the front of a paw's two lower rings is scalloped.
            const float toe = paw && sides == 16 && rings.size() < 2 && std::cos( a ) > 0.3f ? ( i % 2 ? 0.86f : 1.06f ) : 1.0f;
            ring.push_back( { x + toe * q.w * r * std::sin( a ), y + q.up * r, z + q.ahead * r + toe * q.l * r * std::cos( a ) } );
        }
        rings.push_back( std::move( ring ) );
    }
    m.loft( rings, c, m_spec.m_mat, hoof ? 55.0f : 70.0f );
}

void Maker::build( MeshBuilder &m, int part )
{
    const int   n = static_cast<int>( m_sp.m_body.size() );
    const float last = static_cast<float>( n - 1 );
    const float waist = 0.5f * std::min( static_cast<float>( m_sp.m_neck ), last ) * 0.9f;
    if ( part == 0 )
        body( m, 0.0f, last );
    else if ( part == 1 )
        body( m, waist - 0.25f, last );
    else
        body( m, 0.0f, waist + 0.45f );
    m_skin = m.vertexCount();
    markings( m );
    for ( int front = 0; front < 2; ++front )
    {
        if ( ( part == 1 && !front ) || ( part == 2 && front ) ) continue;
        for ( float side : { 1.0f, -1.0f } )
        {
            std::vector<Joint> j = leg( front == 1, side );
            if ( j.size() < 2 ) continue;
            if ( m_level.m_legStep > 1 )
            {   // Fewer joints from afar: the top, every other one, the foot.
                std::vector<Joint> few;
                const size_t       step = static_cast<size_t>( m_level.m_legStep );
                for ( size_t k = 0; k + 1 < j.size(); k += step ) few.push_back( j[k] );
                few.push_back( j.back() );
                j = few;
            }
            const size_t first = m.vertexCount();
            const float  top = j.front().m_p.y;
            rod( m, j, m_level.m_legSides, LEGS, -1, m_sp.m_sock, true );
            if ( m_sp.m_pattern == PatternE::STRIPES && m_level.m_extras && m_level.m_split > 0 && j.size() > 2 )
            {
                band( m, j[0], j[1], 0.62f, side );
                band( m, j[0], j[1], 0.95f, side );
                band( m, j[1], j[2], 0.4f, side );
            }
            // What it stands on (a folded or a hanging leg keeps its own end).
            if ( m_sp.m_foot != FootE::NONE && m_level.m_extras && j.back().m_p.y < 0.03f ) foot( m, j.back() );
            // Diagonal legs swing together.
            if ( part ) m.tagLimb( first, part == 1 ? ( side > 0 ? 0 : 1 ) : ( side > 0 ? 1 : 0 ), top );
        }
    }
    extras( m, part );
}

/**
 * @brief The levels' highest index that keeps a build under a number of triangles.
 * @param[in]  sp      the species
 * @param[in]  spec    the animal
 * @param[in]  from    the first level to try
 * @param[in]  budget  the triangles allowed
 * @param[out] out     the animal, facing +z at scale 1
 */
void within( const Species &sp, const AnimalSpec &spec, size_t from, int budget, MeshBuilder &out )
{
    // (a far mesh's budget follows its close one's, so it is not part of what is remembered)
    const std::tuple<std::string, int, size_t, int, uint64_t> key{ sp.m_name, from >= FarFrom ? 0 : budget, from,
                                                                  static_cast<int>( spec.m_pose ),
                                                                  static_cast<uint64_t>( spec.m_key ) };
    const Zoo &z = zoo();
    size_t     start = from;
    {
        const std::lock_guard<std::mutex> hold( zooLock() );
        if ( const auto found = z.m_level.find( key ); found != z.m_level.end() ) start = found->second;
    }
    for ( size_t l = start; l < std::size( Levels ); )
    {
        out.clear();
        Maker( sp, spec, Levels[l] ).build( out, 0 );
        if ( static_cast<int>( out.triangleCount() ) <= budget )
        {
            const std::lock_guard<std::mutex> hold( zooLock() );
            z.m_level[key] = l;
            return;
        }
        // On to the level that should do, judged by how finely each one goes round and along the body.
        auto         fine = [&]( size_t k ) { return static_cast<float>( Levels[k].m_sides ) * ( Levels[k].m_rings + 0.4f ); };
        const float  want = fine( l ) * static_cast<float>( budget ) / static_cast<float>( out.triangleCount() );
        const size_t here = l++;
        while ( l + 1 < std::size( Levels ) && fine( l ) > want * 1.15f && l < here + 5 ) ++l;
    }
}

}   // namespace

std::vector<std::string> animalKinds()
{
    std::vector<std::string> out;
    for ( const Species &s : zoo().m_list )
        if ( s.m_body.size() >= 2 ) out.push_back( s.m_name );
    return out;
}

bool animalKnown( const std::string &kind )
{
    return speciesOf( kind ) != nullptr;
}

float animalBack( const std::string &kind )
{
    const Species *s = speciesOf( kind );
    return s ? backOf( *s ) : 0.0f;
}

float animalLegZ( const std::string &kind, bool front )
{
    const Species *s = speciesOf( kind );
    if ( !s ) return 0.0f;
    const std::vector<Joint> &leg = front ? s->m_front : s->m_hind;
    return leg.empty() ? 0.0f : leg.front().m_p.z;
}

int animalBudget( const AnimalSpec &spec, AnimalDetailE detail )
{
    if ( spec.m_budget > 0 ) return spec.m_budget;
    const Species *s = speciesOf( spec.m_kind );
    // Baked into the road's side the outline must be round; a model of its own that walks or pulls has more again.
    // A herd stays lighter: there are many of it, and mostly further out.
    const bool small = s && ( s->m_small || s->m_bird );
    const int  baked = spec.m_herd ? ( small ? 240 : 440 ) : small ? 450 : 900;
    return detail == AnimalDetailE::NEAR && !spec.m_herd ? ( small ? 1100 : 2200 ) : baked;
}

bool animalWords( const std::vector<std::string> &w, size_t from, AnimalSpec &s,
                  const std::function<bool( const std::string &, Color & )> &col )
{
    bool good = true;
    for ( size_t i = from; i < w.size(); ++i )
    {
        const std::string &word = w[i];
        auto               number = [&]() { return i + 1 < w.size() ? std::strtof( w[++i].c_str(), nullptr ) : ( good = false, 0.0f ); };
        auto               colour = [&]( Color &c )
        {
            if ( i + 1 >= w.size() || !col( w[++i], c ) ) good = false;
        };
        if ( word == "tris" )
            s.m_budget = static_cast<int>( number() );
        else if ( word == "scale" )
            s.m_scale *= number();
        else if ( word == "back" )
            s.m_backHeight = number();
        else if ( word == "turn" )
            s.m_turn = number() * DEG2RAD;
        else if ( word == "coat" )
        {
            colour( s.m_coat );
            Color second{};
            if ( i + 1 < w.size() && col( w[i + 1], second ) ) s.m_coat2 = second, ++i;
        }
        else if ( word == "horns" )
            colour( s.m_horn );
        else if ( word == "statue" )
            colour( s.m_statue );
        else
            good = false;
    }
    return good;
}

bool buildAnimal( MeshBuilder &out, const AnimalSpec &spec, AnimalDetailE detail )
{
    const Species *sp = speciesOf( spec.m_kind );
    if ( !sp ) return false;
    AnimalSpec one = spec;
    if ( one.m_herd )
    {   // Each of a herd a little different.
        one.m_scale *= 0.9f + 0.18f * hashFloat( one.m_key, 7 );
        one.m_key %= 2;   // two coats to a herd: the rest is pose, head and size, and most are built only once
        const AnimalPoseE p = one.m_pose;
        if ( one.m_turn == 0.0f && ( p == AnimalPoseE::STAND || p == AnimalPoseE::WALK || p == AnimalPoseE::LIE ||
                                     p == AnimalPoseE::SIT || p == AnimalPoseE::PERCH || p == AnimalPoseE::SWIM ) )
            one.m_turn = hashFloat( one.m_key, 9 ) < 0.5f ? -0.35f : 0.35f;
    }
    float scale = one.m_scale;
    if ( one.m_backHeight > 0.0f ) scale = one.m_backHeight / std::max( 0.05f, backOf( *sp ) );
    const int   budget = animalBudget( one, detail );
    // The first level tried: small things and herds start lower, whales and elephants higher.
    const size_t from = one.m_herd ? 2 : 0;
    // Everything the shape of the mesh depends on; place, size and colours do not (paintCopy()). Only a patterned
    // coat has variants.
    if ( sp->m_pattern == PatternE::NONE )
        one.m_key = 0;
    else
        one.m_key %= 2;
    std::string key = one.m_kind;
    auto        add = [&]( const void *p, size_t n ) { key.append( static_cast<const char *>( p ), n ); };
    const int   facts[5] = { static_cast<int>( one.m_pose ), budget, one.m_herd ? 1 : 0, static_cast<int>( one.m_key ),
                           static_cast<int>( std::lround( one.m_turn * 10.0f ) ) };
    add( facts, sizeof( facts ) );
    add( &one.m_mat, sizeof( Mat ) );
    const Zoo                        &z = zoo();
    const std::array<MeshBuilder, 2> *made = nullptr;   // once in the map it stays as it is
    {
        const std::lock_guard<std::mutex> hold( zooLock() );
        if ( const auto found = z.m_made.find( key ); found != z.m_made.end() ) made = &found->second;
    }
    if ( !made )
    {   // Built without the lock: two threads may both build it, the first one's stays.
        std::array<MeshBuilder, 2> fresh;
        MeshBuilder               &near = fresh[0], &far = fresh[1];
        within( *sp, one, from, budget, near );
        const int near45 = static_cast<int>( near.triangleCount() ) * 45 / 100;
        // The far mesh does not grow with the close one: it has a ceiling of its own.
        const bool small = sp->m_small || sp->m_bird;
        const int  most = one.m_budget > 0 ? 162 : small ? ( one.m_herd ? 72 : 90 ) : one.m_herd ? 97 : 207;
        within( *sp, one, FarFrom, std::max( std::min( 40, budget / 2 ), std::min( near45, most ) ), far );
        const std::lock_guard<std::mutex> hold( zooLock() );
        made = &z.m_made.try_emplace( key, std::move( fresh ) ).first->second;
    }
    const MeshBuilder &near = ( *made )[0], &far = ( *made )[1];
    // Feet that reach a little below the ground stand on it.
    float   lift = 0.0f;
    Vector3 lo{}, hi{};
    if ( !sp->m_water && one.m_pose != AnimalPoseE::FLY && one.m_pose != AnimalPoseE::SWIM && one.m_pose != AnimalPoseE::PERCH &&
         near.bounds( lo, hi ) && lo.y < 0.0f && lo.y > -0.08f )
        lift = -lo.y * scale;
    const Vector3 pos = { one.m_pos.x, one.m_pos.y + lift, one.m_pos.z };
    auto place = [&]( const MeshBuilder &src )
    {
        MeshBuilder placed;
        placed.append( src, pos, one.m_yaw, scale );
        paintCopy( placed, 0, *sp, spec, spec.m_key );
        return placed;
    };
    if ( detail == AnimalDetailE::BAKED )
        out.stood( place( near ), place( far ) );
    else
    {
        const size_t first = out.vertexCount();
        out.append( detail == AnimalDetailE::NEAR ? near : far, pos, one.m_yaw, scale );
        paintCopy( out, first, *sp, spec, spec.m_key );
    }
    return true;
}

int animalTails( const std::string &kind )
{
    const Species *s = speciesOf( kind );
    if ( !s ) return 0;
    return static_cast<int>( std::count_if( s->m_chains.begin(), s->m_chains.end(), []( const Chain &c ) { return c.m_op == OF_TAIL; } ) );
}

bool animalSwims( const std::string &kind )
{
    const Species *s = speciesOf( kind );
    return s && s->m_water;
}

float animalLoosest( const AnimalSpec &spec )
{
    const Species *sp = speciesOf( spec.m_kind );
    if ( !sp ) return 0.0f;
    MeshBuilder out;
    Maker       maker( *sp, spec, Levels[LonelyFrom] );
    maker.build( out, 0 );
    return maker.loosest();
}

MeshBuilder animalHalf( const AnimalSpec &spec, bool front, float originZ )
{
    MeshBuilder    out;
    const Species *sp = speciesOf( spec.m_kind );
    if ( !sp ) return out;
    MeshBuilder half;
    Maker( *sp, spec, Levels[2] ).build( half, front ? 1 : 2 );
    out.append( half, Vector3{ 0.0f, 0.0f, -originZ }, 0.0f, spec.m_scale );
    paintCopy( out, 0, *sp, spec, spec.m_key );
    return out;
}

void birdShape( Vector3 at, Vector3 ahead, Vector3 across, float length, float wing, float flap, bool sitting,
                float peck, Color color, const BirdQuadT &quad, BirdWingE tips )
{
    const Vector3 up = Vector3Normalize( Vector3CrossProduct( across, ahead ) ).y < 0.0f
                           ? Vector3Negate( Vector3Normalize( Vector3CrossProduct( across, ahead ) ) )
                           : Vector3Normalize( Vector3CrossProduct( across, ahead ) );
    auto          p = [&]( float a, float s, float u )
    {
        return Vector3Add( at, Vector3Add( Vector3Scale( ahead, a * length ),
                                           Vector3Add( Vector3Scale( across, s * length ), Vector3Scale( up, u * length ) ) ) );
    };
    const Color dark = scaleColor( color, 0.72f ), pale = scaleColor( color, 1.12f ), back = scaleColor( color, 0.9f );
    const float hz = sitting ? 0.32f + 0.08f * peck : 0.38f, hy = sitting ? 0.27f - 0.36f * peck : 0.07f;
    // The body in one line: tail root, hips, breast, head, face; six points round each.
    auto ring = [&]( float a, float u, float w, float h )
    {
        return std::array<Vector3, 6>{ p( a, 0, u + h ),  p( a, 0.87f * w, u + 0.5f * h ),  p( a, 0.87f * w, u - 0.5f * h ),
                                       p( a, 0, u - h ), p( a, -0.87f * w, u - 0.5f * h ), p( a, -0.87f * w, u + 0.5f * h ) };
    };
    const std::array<std::array<Vector3, 6>, 5> body = { ring( -0.5f, 0.02f, 0.02f, 0.02f ), ring( -0.22f, 0.01f, 0.12f, 0.12f ),
                                                         ring( 0.12f, 0.0f, 0.16f, 0.17f ), ring( hz, hy, 0.095f, 0.1f ),
                                                         ring( hz + 0.13f, hy - 0.01f, 0.02f, 0.02f ) };
    for ( size_t k = 0; k + 1 < body.size(); ++k )
        for ( size_t i = 0; i < 6; ++i )
        {
            const Color c = i == 0 || i == 5 ? ( k == 1 ? back : color ) : i == 2 || i == 3 ? pale : color;
            quad( body[k][i], body[k + 1][i], body[k + 1][( i + 1 ) % 6], body[k][( i + 1 ) % 6], c );
        }
    quad( p( hz + 0.12f, -0.03f, hy ), p( hz + 0.12f, 0.03f, hy ), p( hz + 0.23f, 0, hy - 0.03f ), p( hz + 0.23f, 0, hy - 0.03f ),
          Color{ 214, 160, 60, 255 } );
    // The tail: a small fan.
    const float fan = tips == BirdWingE::POINTED ? 0.11f : 0.17f;
    for ( float w : { -1.0f, 1.0f } )
        quad( p( -0.4f, 0, 0.03f ), p( -0.4f, w * 0.05f, 0.03f ), p( -0.68f, w * fan, 0.02f ), p( -0.78f, 0, 0.02f ), dark );
    if ( sitting )
    {
        for ( float w : { -1.0f, 1.0f } )
        {
            quad( p( 0.18f, w * 0.16f, 0.08f ), p( -0.1f, w * 0.18f, 0.1f ), p( -0.56f, w * 0.05f, 0.05f ),
                  p( -0.08f, w * 0.16f, -0.07f ), dark );
            quad( p( 0.02f, w * 0.05f, -0.15f ), p( 0.06f, w * 0.05f, -0.15f ), p( 0.08f, w * 0.06f, -0.45f ),
                  p( 0.05f, w * 0.06f, -0.45f ), Color{ 190, 120, 90, 255 } );
        }
        return;
    }
    const float narrow = tips == BirdWingE::POINTED ? 0.72f : 1.0f;
    for ( float w : { -1.0f, 1.0f } )
    {
        // Arm and hand: the hand beats less than the arm, so the wing bends at the wrist.
        const float   a = flap, b = flap * 0.45f - 0.14f;
        const Vector3 side = Vector3Scale( across, w );
        auto          reach = [&]( float angle, float far )
        {
            return Vector3Add( Vector3Scale( side, far * wing * std::cos( angle ) ),
                               Vector3Scale( up, far * wing * std::sin( angle ) ) );
        };
        const Vector3 root = Vector3Add( at, Vector3Scale( side, 0.08f * length ) );
        const Vector3 wrist = Vector3Add( at, reach( a, 0.46f ) );
        const Vector3 hand = Vector3Add( wrist, reach( b, 0.36f ) ), tip = Vector3Add( wrist, reach( b, 0.62f ) );
        auto          v = [&]( Vector3 o, float fore, float high = 0.0f )
        {
            return Vector3Add( o, Vector3Add( Vector3Scale( ahead, fore * narrow * length ), Vector3Scale( up, high * length ) ) );
        };
        const Vector3 rootCrown = v( root, 0.02f, 0.07f ), wristCrown = v( wrist, 0.11f, 0.05f );
        const Vector3 handCrown = v( hand, 0.0f, 0.02f );
        // The arm's edges are bowed: forwards in front, full behind.
        const Vector3 half = Vector3Add( at, reach( a, 0.27f ) ), halfCrown = v( half, 0.08f, 0.08f );
        quad( v( root, 0.2f ), v( half, 0.29f, 0.02f ), halfCrown, rootCrown, color );
        quad( v( half, 0.29f, 0.02f ), v( wrist, 0.26f ), wristCrown, halfCrown, color );
        quad( rootCrown, halfCrown, v( half, -0.27f ), v( root, -0.28f ), back );
        quad( halfCrown, wristCrown, v( wrist, -0.18f ), v( half, -0.27f ), back );
        quad( v( wrist, 0.26f ), v( hand, 0.14f ), handCrown, wristCrown, back );
        quad( wristCrown, handCrown, v( hand, -0.21f ), v( wrist, -0.18f ), dark );
        if ( tips == BirdWingE::POINTED )
            quad( v( hand, 0.14f ), v( tip, -0.24f ), v( tip, -0.24f ), v( hand, -0.21f ), dark );
        else if ( tips == BirdWingE::FINGERED )
        {
            quad( v( hand, 0.14f ), v( tip, 0.06f ), v( tip, -0.02f ), handCrown, dark );
            quad( handCrown, v( tip, -0.14f ), v( tip, -0.24f ), v( hand, -0.21f ), dark );
        }
        else
        {   // A round end.
            const Vector3 last = Vector3Add( wrist, reach( b, 0.53f ) );
            quad( v( hand, 0.14f ), v( last, 0.09f ), v( last, -0.2f ), v( hand, -0.21f ), dark );
            quad( v( last, 0.09f ), v( tip, 0.0f ), v( tip, -0.11f ), v( last, -0.2f ), dark );
        }
    }
}

void skyBird( Vector3 at, Vector3 ahead, Vector3 out, float chord, float wing, float rise, Color color,
              const BirdQuadT &quad )
{
    auto p = [&]( float a, float s, float u )
    { return Vector3Add( at, Vector3Add( Vector3Scale( ahead, a * chord ), Vector3Add( Vector3Scale( out, s ), Vector3{ 0, u, 0 } ) ) ); };
    // The body, level and upright, so that it shows from below and from the side.
    quad( p( -1.05f, 0, 0 ), p( 0, 0.2f * chord, 0 ), p( 0.85f, 0, 0 ), p( 0, -0.2f * chord, 0 ), color );
    quad( p( -0.9f, 0, 0 ), p( 0, 0, 0.18f * chord ), p( 0.85f, 0, 0.02f * chord ), p( 0, 0, -0.18f * chord ), color );
    for ( float w : { -1.0f, 1.0f } )
    {
        const Vector3 elbow = p( 0.12f, w * wing * 0.52f, rise * 0.75f ), tip = p( -0.25f, w * wing, rise );
        const Vector3 c = Vector3Scale( ahead, chord );
        // Three pieces to a wing, its edges bowed and its end round.
        const Vector3 inner = p( 0.14f, w * wing * 0.27f, rise * 0.42f ), outer = p( -0.04f, w * wing * 0.8f, rise * 0.93f );
        auto          at2 = [&]( Vector3 o, float fore ) { return Vector3Add( o, Vector3Scale( c, fore ) ); };
        quad( p( 0.4f, 0, 0 ), at2( inner, 0.3f ), at2( inner, -0.36f ), p( -0.45f, 0, 0 ), color );
        quad( at2( inner, 0.3f ), at2( elbow, 0.25f ), at2( elbow, -0.3f ), at2( inner, -0.36f ), color );
        quad( at2( elbow, 0.25f ), at2( outer, 0.17f ), at2( outer, -0.2f ), at2( elbow, -0.3f ), color );
        quad( at2( outer, 0.17f ), tip, at2( tip, -0.1f ), at2( outer, -0.2f ), color );
    }
}

}   // namespace sunstreak
