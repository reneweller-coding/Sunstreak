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
#include <map>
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
    float                m_sock = 0.0f;             ///< the legs below this height are m_sockSlot
    int                  m_sockSlot = LEGS;         ///< their colour
    float                m_wingFront = 0;           ///< a bird's folded wings start at this station
    float                m_wingBack = 0;            ///< and end at this one
    float                m_wingTip = 0;             ///< how far their tips stick out behind (m)
    float                m_span = 0;                ///< each spread wing (m)
    bool                 m_bird = false;            ///< wings instead of forelegs
    bool                 m_water = false;           ///< lives in the water: its origin is its middle
    bool                 m_small = false;           ///< few triangles
};

/** @brief Every species, read once from data/animals.txt. */
struct Zoo
{
    std::vector<Species>          m_list;   ///< in the file's order
    std::map<std::string, size_t> m_at;     ///< by name
    /** @brief The close and the far mesh of animals already built (standing at the origin), by what they depend on. */
    mutable std::map<std::string, std::array<MeshBuilder, 2>> m_made;
};

/**
 * @brief Reads a colour RRGGBB.
 * @param[in] w  the word
 * @return the colour (alpha 0 if it is none)
 */
Color hexColor( const std::string &w )
{
    if ( w.size() != 6 ) return Color{ 0, 0, 0, 0 };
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
    bool     beak = false;  // and a beak of its own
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
            own = false, beak = false;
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
            c.m_slot = slotOf( w[1], COAT );
            c.m_tip = slotOf( w[2], -1 );
            c.m_head = op == "horn" || op == "trunk";
            c.m_joints = joints( 3 );
            for ( const Joint &q : c.m_joints ) c.m_both = c.m_both || q.m_p.x != 0.0f;
            if ( c.m_slot == BEAK && !beak )
            {   // A beak of its own takes the place of the one it started with.
                std::erase_if( s->m_chains, []( const Chain &o ) { return o.m_slot == BEAK; } );
                beak = true;
            }
            s->m_chains.push_back( c );
        }
        else if ( op == "notail" || op == "nohorn" || op == "nochain" )
        {
            std::erase_if( s->m_chains, [&]( const Chain &c )
                           { return op == "nochain" || ( op == "nohorn" ? c.m_head && c.m_both : !c.m_head ); } );
        }
        else if ( ( op == "fin" || op == "headfin" ) && w.size() >= 11 )
            s->m_fins.push_back( { Vector3{ f( 2 ), f( 3 ), f( 4 ) }, Vector3{ f( 5 ), f( 6 ), f( 7 ) },
                                   Vector3{ f( 8 ), f( 9 ), f( 10 ) }, slotOf( w[1], COAT ), op == "headfin" } );
        else if ( op == "nofin" )
            s->m_fins.clear();
        else if ( ( op == "ear" || op == "roundear" ) && w.size() >= 9 )
        {   // ear SLOT S TH length width up out back
            Spot e{ f( 2 ), f( 3 ), f( 4 ), f( 5 ), f( 6 ), f( 7 ), f( 8 ), slotOf( w[1], COAT ), op == "roundear" };
            s->m_ears = { e };
        }
        else if ( op == "noear" )
            s->m_ears.clear();
        else if ( op == "eye" && w.size() >= 4 )
            s->m_eyes = { Spot{ f( 1 ), f( 2 ), f( 3 ), 0, 0, 0, 0, EYE, false } };
        else if ( op == "col" && w.size() >= 3 )
            s->m_col[static_cast<size_t>( slotOf( w[1], COAT ) )] = hexColor( w[2] );
        else if ( op == "paint" && w.size() >= 6 )
            s->m_zones.push_back( { slotOf( w[1], MARK ), f( 2 ), f( 3 ), f( 4 ), f( 5 ) } );
        else if ( op == "plain" )
            s->m_zones.clear(), s->m_pattern = PatternE::NONE, s->m_sock = 0.0f;
        else if ( op == "pattern" && w.size() >= 2 )
        {
            static const char *const names[] = { "none", "patches", "stripes", "spots", "net", "speckles" };
            for ( size_t i = 0; i < std::size( names ); ++i )
                if ( w[1] == names[i] ) s->m_pattern = static_cast<PatternE>( i );
            if ( w.size() > 2 ) s->m_grain = f( 2 );
        }
        else if ( op == "wool" )
            s->m_wool = f( 1 );
        else if ( op == "mane" )
        {
            s->m_mane = f( 1 );
            if ( w.size() > 2 ) s->m_manew = f( 2 );
        }
        else if ( op == "sock" && w.size() >= 2 )
            s->m_sock = f( 1 ), s->m_sockSlot = w.size() > 2 ? slotOf( w[2], LEGS ) : LEGS;
        else if ( op == "wings" && w.size() >= 5 )
            s->m_wingFront = f( 1 ), s->m_wingBack = f( 2 ), s->m_wingTip = f( 3 ), s->m_span = f( 4 ), s->m_bird = true;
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
    int   m_split;     ///< how often a triangle is divided where two colours meet
    bool  m_extras;    ///< eyes, ears, small chains
    bool  m_bare;      ///< only what makes the outline, for the far mesh of small animals
};

/** @brief The levels, the richest first. */
const Level Levels[] = { { 12, 1.6f, 7, 1, 1, true, false }, { 10, 1.25f, 6, 1, 1, true, false }, { 10, 1.0f, 5, 1, 1, true, false },
                         { 8, 1.0f, 5, 1, 1, true, false },  { 8, 0.9f, 4, 1, 1, true, false },   { 7, 0.8f, 4, 1, 0, true, false },
                         { 6, 0.75f, 4, 1, 0, true, false }, { 6, 0.65f, 3, 1, 0, true, false },  { 5, 0.6f, 3, 2, 0, true, false },
                         { 5, 0.5f, 3, 2, 0, false, false }, { 4, 0.45f, 3, 2, 0, false, false }, { 4, 0.35f, 3, 3, 0, false, false },
                         { 3, 0.3f, 3, 3, 0, false, false },
                         { 3, 0.2f, 3, 8, 0, false, true } };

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
 * @brief The point between two.
 * @param[in] a  one
 * @param[in] b  the other
 * @return the middle
 */
Vtx mid( const Vtx &a, const Vtx &b )
{
    return { Vector3Lerp( a.m_p, b.m_p, 0.5f ),
             Vector3Lerp( a.m_n, b.m_n, 0.5f ),
             Vector3Lerp( a.m_rest, b.m_rest, 0.5f ),
             0.5f * ( a.m_s + b.m_s ),
             0.5f * ( a.m_th + b.m_th ),
             0.5f * ( a.m_run + b.m_run ) };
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

    /**
     * @brief How much a station follows the neck.
     * @param[in] s  the station
     * @return 0..1
     */
    float weight( float s ) const { return clampf( ( s - m_neck + 0.6f ) / 2.2f, 0.0f, 1.0f ); }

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
        const float k = weight( s );
        if ( k > 0.0f )
        {
            p = pitch( p, m_neckPivot, m_neckPitch * k );
            const float a = m_neckYaw * k, c = std::cos( a ), n = std::sin( a ), z = p.z - m_neckPivot.x;
            p = Vector3{ p.x * c + z * n, p.y, m_neckPivot.x + z * c - p.x * n };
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
    const float  tx = p.x - fx, ty = p.y - fy, tz = p.z - fz;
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

/**
 * @brief The two nearest of a jittered grid's points.
 * @param[in]  p     where, in cells
 * @param[in]  seed  which grid
 * @param[out] d1    the distance to the nearest
 * @param[out] d2    to the next
 */
void cells( Vector3 p, uint64_t seed, float &d1, float &d2 )
{
    const float fx = std::floor( p.x ), fy = std::floor( p.y ), fz = std::floor( p.z );
    d1 = d2 = 9.0f;
    for ( int dx = -1; dx <= 1; ++dx )
        for ( int dy = -1; dy <= 1; ++dy )
            for ( int dz = -1; dz <= 1; ++dz )
            {
                const Vector3  c = { fx + static_cast<float>( dx ), fy + static_cast<float>( dy ), fz + static_cast<float>( dz ) };
                const auto     h = static_cast<uint64_t>( static_cast<int64_t>( c.x ) * 73856093 ^ static_cast<int64_t>( c.y ) * 19349663 ^
                                                          static_cast<int64_t>( c.z ) * 83492791 );
                const Vector3  q = { c.x + hashFloat( seed + 1, h ), c.y + hashFloat( seed + 2, h ), c.z + hashFloat( seed + 3, h ) };
                const float    d = Vector3Distance( p, q );
                if ( d < d1 )
                    d2 = d1, d1 = d;
                else if ( d < d2 )
                    d2 = d;
            }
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
     * @brief The colour of a slot, with the spec's words and this animal's shade.
     * @param[in] slot  which
     * @return the colour
     */
    Color colour( int slot ) const;

    /**
     * @brief The slot of a point of the skin.
     * @param[in] v  the point
     * @return the slot
     */
    int skinSlot( const Vtx &v ) const;

    /**
     * @brief A skin triangle: divided where colours meet.
     * @param[out] m      where it goes
     * @param[in]  a      first corner
     * @param[in]  b      second
     * @param[in]  c      third
     * @param[in]  depth  how often it may still be divided
     */
    void paint( MeshBuilder &m, const Vtx &a, const Vtx &b, const Vtx &c, int depth ) const;

    /**
     * @brief The skin along the spine.
     * @param[out] m     where it goes
     * @param[in]  from  the first station
     * @param[in]  to    the last
     */
    void body( MeshBuilder &m, float from, float to ) const;

    /**
     * @brief A smooth round rod through joints: a leg, a tail, a horn.
     * @param[out] m      where it goes
     * @param[in]  j      the joints, posed
     * @param[in]  sides  points round it
     * @param[in]  slot   its colour
     * @param[in]  tip    the colour of its last piece (-1: the same)
     * @param[in]  sock   below this height it is coloured sockSlot (0: nowhere)
     */
    void rod( MeshBuilder &m, const std::vector<Joint> &j, int sides, int slot, int tip = -1, float sock = 0.0f ) const;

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
     * @brief A point of the head's or neck's skin, posed, with the outward direction.
     * @param[in]  s    the station
     * @param[in]  th   degrees from the top
     * @param[out] out  the way out of the skin (posed, unit)
     * @return the point
     */
    Vector3 skinPoint( float s, float th, Vector3 &out ) const;

    /**
     * @brief Ears, eyes, fins, chains, mane and wings.
     * @param[out] m     where they go
     * @param[in]  part  as build()
     */
    void extras( MeshBuilder &m, int part ) const;

    /** @brief Works out the pose's movements. */
    void pose();

    const Species    &m_sp;       ///< the species
    const AnimalSpec &m_spec;     ///< the animal
    const Level       m_level;    ///< how finely
    Motion            m_move;     ///< the pose
    float             m_shade;    ///< this one's brightness
    uint64_t          m_coatKey;  ///< its patches' seed
};

Maker::Maker( const Species &species, const AnimalSpec &spec, const Level &level )
    : m_sp( species ), m_spec( spec ), m_level( level )
{
    m_coatKey = spec.m_herd ? spec.m_key : hash64( spec.m_key % 5 + 3 );
    m_shade = spec.m_herd && !spec.m_statue.a ? 0.9f + 0.18f * hashFloat( spec.m_key, 31 ) : 1.0f;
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
        for ( float a = 0.1f; a <= 2.6f; a += 0.08f )
        {
            m_move.m_neckPitch = -a;
            m_move.m_headPitch = std::min( 0.55f, a * 0.3f );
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
    {   // The rump down to the ground, the chest up, the head level.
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
    if ( m_spec.m_statue.a )
        return slot == EYE || slot == HOOF ? scaleColor( m_spec.m_statue, 0.7f ) : m_spec.m_statue;
    Color c = m_sp.m_col[static_cast<size_t>( slot )];
    if ( slot == HORN && m_spec.m_horn.a ) return m_spec.m_horn;
    if ( slot == COAT && m_spec.m_coat.a ) c = m_spec.m_coat;
    if ( slot == MARK && m_spec.m_coat2.a ) c = m_spec.m_coat2;
    // What has the coat's colour in the species takes the coat's new one.
    const Color own = m_sp.m_col[COAT];
    if ( slot != COAT && m_spec.m_coat.a && slot != EYE && ( !c.a || ( c.r == own.r && c.g == own.g && c.b == own.b ) ) )
        c = m_spec.m_coat;
    if ( !c.a )
    {
        const Color coat = m_spec.m_coat.a ? m_spec.m_coat : own;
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
    return slot == EYE ? c : scaleColor( c, m_shade );
}

int Maker::skinSlot( const Vtx &v ) const
{
    int slot = COAT;
    switch ( m_sp.m_pattern )
    {
    case PatternE::PATCHES:
        if ( noise3( Vector3Scale( v.m_rest, 1.0f / m_sp.m_grain ), m_coatKey ) > 0.53f ) slot = MARK;
        break;
    case PatternE::STRIPES:
    {
        const float at = ( v.m_run + 0.35f * m_sp.m_grain * std::sin( v.m_th * 0.05f ) ) / m_sp.m_grain;
        if ( at - std::floor( at ) < 0.45f ) slot = MARK;
        break;
    }
    case PatternE::SPOTS:
    case PatternE::SPECKLES:
    {
        float d1 = 0, d2 = 0;
        cells( Vector3Scale( v.m_rest, 1.0f / m_sp.m_grain ), m_coatKey, d1, d2 );
        if ( d1 < ( m_sp.m_pattern == PatternE::SPOTS ? 0.42f : 0.3f ) && v.m_th < 125.0f ) slot = MARK;
        break;
    }
    case PatternE::NET:
    {
        float d1 = 0, d2 = 0;
        cells( Vector3Scale( v.m_rest, 1.0f / m_sp.m_grain ), m_coatKey, d1, d2 );
        if ( d2 - d1 > 0.2f ) slot = MARK;
        break;
    }
    default: break;
    }
    for ( const Zone &z : m_sp.m_zones )
        if ( v.m_s >= z.m_s0 && v.m_s <= z.m_s1 && v.m_th >= z.m_t0 && v.m_th <= z.m_t1 ) slot = z.m_slot;
    return slot;
}

void Maker::paint( MeshBuilder &m, const Vtx &a, const Vtx &b, const Vtx &c, int depth ) const
{
    const Vtx middle = mid( mid( a, b ), c );
    const int slot = skinSlot( middle );
    if ( depth > 0 && ( m_sp.m_pattern != PatternE::NONE || !m_sp.m_zones.empty() ) )
    {
        bool       mixed = false;
        const Vtx  probes[6] = { mid( a, b ), mid( b, c ), mid( c, a ), mid( middle, a ), mid( middle, b ), mid( middle, c ) };
        for ( const Vtx &v : probes ) mixed = mixed || skinSlot( v ) != slot;
        if ( mixed )
        {
            const Vtx ab = probes[0], bc = probes[1], ca = probes[2];
            paint( m, a, ab, ca, depth - 1 );
            paint( m, ab, b, bc, depth - 1 );
            paint( m, ca, bc, c, depth - 1 );
            paint( m, ab, bc, ca, depth - 1 );
            return;
        }
    }
    m.triN( a.m_p, b.m_p, c.m_p, a.m_n, b.m_n, c.m_n, colour( slot ), m_spec.m_mat );
}

void Maker::body( MeshBuilder &m, float from, float to ) const
{
    const int   n = static_cast<int>( m_sp.m_body.size() );
    const int   sides = m_level.m_sides;
    const float span = to - from;
    const int   rings = std::max( m_level.m_bare ? 3 : 4, static_cast<int>( std::lround( span * m_level.m_rings ) ) + 1 );
    std::vector<std::vector<Vtx>> grid( static_cast<size_t>( rings ), std::vector<Vtx>( static_cast<size_t>( sides ) ) );
    std::vector<Vtx>              ends( 2 );
    float                         run = 0.0f;
    Vector2                       before{};
    std::vector<float> along( static_cast<size_t>( rings ) );
    for ( int r = 0; r < rings; ++r ) along[static_cast<size_t>( r )] = from + span * static_cast<float>( r ) / static_cast<float>( rings - 1 );
    // The ring nearest to the edge of a painted zone lies on it, so that the edge is crisp.
    for ( const Zone &z : m_sp.m_zones )
        for ( float edge : { z.m_s0, z.m_s1 } )
        {
            if ( edge <= from || edge >= to ) continue;
            const int r = static_cast<int>( std::lround( ( edge - from ) / span * static_cast<float>( rings - 1 ) ) );
            if ( r > 0 && r < rings - 1 ) along[static_cast<size_t>( r )] = edge;
        }
    for ( int r = 0; r < rings; ++r )
    {
        const float   t = along[static_cast<size_t>( r )];
        const Station q = stationAt( m_sp, t );
        const Vector2 c = { 0.5f * ( q.m_zt + q.m_zb ), 0.5f * ( q.m_yt + q.m_yb ) };
        if ( r ) run += Vector2Distance( before, c );
        before = c;
        for ( int i = 0; i < sides; ++i )
        {
            // Half a step off the top, so that the flanks are even and the back has a flat of its own.
            const float th = Tau * ( static_cast<float>( i ) + 0.5f ) / static_cast<float>( sides );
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
                                           ( 2.0f * hashFloat( 91, static_cast<uint64_t>( r * 37 + i ) ) - 0.7f );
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
            const Vector3 along = Vector3Subtract( at( r + 1, i ), at( r - 1, i ) );
            const Vector3 round = Vector3Subtract( at( r, i + 1 ), at( r, i - 1 ) );
            Vector3       nrm = Vector3Normalize( Vector3CrossProduct( along, round ) );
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
            paint( m, a, b, c, m_level.m_split );
        else
            paint( m, a, c, b, m_level.m_split );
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
        for ( int i = 0; i < sides; ++i )
        {
            const int r = e ? rings - 1 : 0;
            Vtx       tip = ends[static_cast<size_t>( e )];
            tip.m_th = grid[static_cast<size_t>( r )][static_cast<size_t>( i )].m_th;
            put( tip, grid[static_cast<size_t>( r )][static_cast<size_t>( i )],
                 grid[static_cast<size_t>( r )][static_cast<size_t>( ( i + 1 ) % sides )] );
        }
    (void)n;
}

void Maker::rod( MeshBuilder &m, const std::vector<Joint> &j, int sides, int slot, int tip, float sock ) const
{
    const int n = static_cast<int>( j.size() );
    if ( n < 2 ) return;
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
    auto col = [&]( int piece, float y )
    {
        if ( tip >= 0 && piece >= n - 2 ) return colour( tip );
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
    for ( int e = 0; e < 2; ++e )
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

Vector3 Maker::skinPoint( float s, float th, Vector3 &out ) const
{
    const Station q = stationAt( m_sp, s );
    const float   a = th * DEG2RAD, cs = std::cos( a ), sn = std::sin( a );
    const float   cf = std::copysign( std::pow( std::abs( cs ), 0.85f ), cs );
    const float   sf = std::copysign( std::pow( std::abs( sn ), 0.85f ), sn );
    const Vector3 c = { 0.0f, 0.5f * ( q.m_yt + q.m_yb ), 0.5f * ( q.m_zt + q.m_zb ) };
    const Vector3 p = { q.m_w * sf, c.y + ( q.m_yt - c.y ) * cf, c.z + ( q.m_zt - c.z ) * cf };
    const Vector3 world = m_move.at( p, s ), heart = m_move.at( c, s );
    out = Vector3Normalize( Vector3Subtract( world, heart ) );
    return world;
}

void Maker::extras( MeshBuilder &m, int part ) const
{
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
        tri( a, b, u, c, front ), tri( b, t, u, c, front ), tri( t, a, u, c, front );
        tri( a, b, d, c, back ), tri( b, t, d, c, back ), tri( t, a, d, c, back );
    };
    if ( part != 2 && m_level.m_extras )
    {
        for ( const Spot &e : m_sp.m_eyes )
            for ( float side : { -1.0f, 1.0f } )
            {
                Vector3       out{};
                const Vector3 p = skinPoint( e.m_s, e.m_th * side, out );
                const float   r = e.m_size;
                const Vector3 c = Vector3Add( p, Vector3Scale( out, 0.25f * r ) );
                Vector3       u = Vector3Normalize( Vector3CrossProduct( out, Vector3{ 0, 0, 1 } ) );
                if ( Vector3LengthSqr( u ) < 0.5f ) u = { 0, 1, 0 };
                const Vector3 w = Vector3CrossProduct( out, u );
                const Vector3 tip = Vector3Add( c, Vector3Scale( out, r ) );
                const Vector3 q[4] = { Vector3Add( c, Vector3Scale( u, r ) ), Vector3Add( c, Vector3Scale( w, r ) ),
                                       Vector3Subtract( c, Vector3Scale( u, r ) ), Vector3Subtract( c, Vector3Scale( w, r ) ) };
                for ( int i = 0; i < 4; ++i ) tri( q[i], q[( i + 1 ) % 4], tip, p, colour( EYE ) );
            }
        for ( const Spot &e : m_sp.m_ears )
            for ( float side : { -1.0f, 1.0f } )
            {
                Vector3       out{};
                const Vector3 p = skinPoint( e.m_s, e.m_th * side, out );
                Vector3       dir = { e.m_out * side, e.m_up, -e.m_back };
                const Vector3 base = m_move.at( Vector3{}, e.m_s );
                dir = Vector3Normalize( Vector3Subtract( m_move.at( dir, e.m_s ), base ) );
                Vector3 across = Vector3Normalize( Vector3CrossProduct( dir, Vector3Subtract( m_move.at( Vector3{ 0, 0, 1 }, e.m_s ), base ) ) );
                const Vector3 root = Vector3Subtract( p, Vector3Scale( out, 0.15f * e.m_wid ) );
                if ( e.m_round )
                {
                    m.ball( Vector3Add( root, Vector3Scale( dir, 0.6f * e.m_size ) ),
                            Vector3{ e.m_wid * 0.5f, e.m_size * 0.55f, e.m_wid * 0.22f }, colour( e.m_slot ), 0, m_spec.m_mat );
                    continue;
                }
                const Vector3 a = Vector3Add( root, Vector3Scale( across, 0.5f * e.m_wid ) );
                const Vector3 b = Vector3Subtract( root, Vector3Scale( across, 0.5f * e.m_wid ) );
                const Vector3 t = Vector3Add( root, Vector3Scale( dir, e.m_size ) );
                blade( a, b, t, 0.18f * e.m_wid, colour( e.m_slot ), colour( e.m_slot ) );
            }
    }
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
            if ( m_level.m_bare || ( m_level.m_split == 0 && m_sp.m_fins.size() > 4 ) )
            {   // Far off (and for many-pieced ears, coarsely) a fin is one triangle, seen from both sides.
                m.tri( at( f.m_a ), at( f.m_b ), at( f.m_t ), colour( f.m_slot ), m_spec.m_mat );
                m.tri( at( f.m_a ), at( f.m_t ), at( f.m_b ), colour( f.m_slot ), m_spec.m_mat );
                continue;
            }
            blade( at( f.m_a ), at( f.m_b ), at( f.m_t ), std::min( thick, 0.12f ), colour( f.m_slot ), colour( f.m_slot ) );
        }
    }
    if ( part != 2 && !m_level.m_bare && m_sp.m_mane > 0.0f && m_move.m_neck < 90.0f )
    {   // A crest of hair along the neck, from the withers to between the ears.
        const float from = m_move.m_neck - 0.4f, to = m_move.m_head + 0.25f;
        const int   steps = std::max( 2, static_cast<int>( std::lround( ( to - from ) * m_level.m_rings ) ) );
        Vector3     lastTop{}, lastL{}, lastR{};
        for ( int i = 0; i <= steps; ++i )
        {
            const float t = from + ( to - from ) * static_cast<float>( i ) / static_cast<float>( steps );
            Vector3     out{};
            const Vector3 p = skinPoint( t, 0.0f, out );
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
            lastTop = top, lastL = left, lastR = right;
        }
    }
    if ( part != 2 && m_sp.m_bird && m_sp.m_span > 0.0f )
    {
        const Color wing = colour( WING ), tip = colour( MARK );
        if ( m_spec.m_pose == AnimalPoseE::FLY )
            for ( float side : { -1.0f, 1.0f } )
            {
                const Station a = stationAt( m_sp, m_sp.m_wingFront ), b = stationAt( m_sp, m_sp.m_wingBack );
                const float   y = 0.5f * ( a.m_yb + a.m_yt ) + 0.25f * ( a.m_yt - a.m_yb ) + m_move.m_lift;
                const float   za = a.m_zt, zb = std::min( b.m_zt, za - 0.3f * m_sp.m_span );
                const float   L = m_sp.m_span;
                const Vector3 rf = { side * a.m_w * 0.6f, y, za }, rb = { side * b.m_w * 0.6f, y, zb };
                const Vector3 ef = { side * L * 0.5f, y + 0.16f * L, za + 0.06f * L }, eb = { side * L * 0.52f, y + 0.14f * L, zb + 0.02f * L };
                const Vector3 end = { side * L, y + 0.1f * L, za - 0.22f * L };
                const Vector3 thick = { 0, 0.012f * L, 0 };
                const Vector3 c1 = Vector3Scale( Vector3Add( Vector3Add( rf, rb ), Vector3Add( ef, eb ) ), 0.25f );
                auto          panel = [&]( Vector3 p, Vector3 q, Vector3 c, Color col )
                {
                    const Vector3 o = Vector3Scale( Vector3Add( p, Vector3Add( q, c ) ), 1.0f / 3.0f );
                    tri( p, q, Vector3Add( c, thick ), Vector3Subtract( o, thick ), col );
                    tri( p, q, Vector3Subtract( c, thick ), Vector3Add( o, thick ), col );
                };
                panel( rf, ef, c1, wing ), panel( ef, eb, c1, wing ), panel( eb, rb, c1, wing ), panel( rb, rf, c1, wing );
                const Vector3 c2 = Vector3Scale( Vector3Add( ef, Vector3Add( eb, end ) ), 1.0f / 3.0f );
                panel( ef, end, c2, tip ), panel( end, eb, c2, tip ), panel( eb, ef, c2, tip );
            }
        else
        {   // Folded along the flanks, the flight feathers out behind.
            const int steps = m_level.m_split > 0 ? 4 : m_level.m_bare ? 2 : 3;
            for ( float side : { -1.0f, 1.0f } )
            {
                std::vector<std::array<Vector3, 3>> rows;
                for ( int i = 0; i <= steps; ++i )
                {
                    const float   u = static_cast<float>( i ) / static_cast<float>( steps );
                    const float   t = m_sp.m_wingFront + ( m_sp.m_wingBack - m_sp.m_wingFront ) * u;
                    const Station q = stationAt( m_sp, t );
                    const float   mid = 0.5f * ( q.m_yt + q.m_yb ), h = 0.5f * ( q.m_yt - q.m_yb );
                    const float   z = 0.5f * ( q.m_zt + q.m_zb ) - ( i == steps ? m_sp.m_wingTip : 0.0f );
                    const float   k = i == 0 ? 0.3f : i == steps ? 0.15f : 1.0f;
                    const float   x = side * std::max( 0.012f, q.m_w * ( i == steps ? 0.4f : 0.97f ) );
                    rows.push_back( { m_move.at( { x * 0.75f, mid + h * ( 0.25f + 0.55f * k ), z }, t ),
                                      m_move.at( { x * 1.12f, mid + h * 0.2f, z }, t ),
                                      m_move.at( { x * 0.95f, mid + h * ( 0.2f - 0.6f * k ), z }, t ) } );
                }
                for ( int i = 0; i < steps; ++i )
                {
                    const auto   &a = rows[static_cast<size_t>( i )], &b = rows[static_cast<size_t>( i + 1 )];
                    const Color   c = i == steps - 1 ? tip : wing;
                    const Vector3 in = m_move.at( { 0, 0.5f * ( a[1].y + b[1].y ), 0.5f * ( a[1].z + b[1].z ) }, m_sp.m_wingFront );
                    const Vector3 heart = { 0.0f, in.y, 0.5f * ( a[1].z + b[1].z ) };
                    tri( a[0], b[0], b[1], heart, c ), tri( a[0], b[1], a[1], heart, c );
                    tri( a[1], b[1], b[2], heart, c ), tri( a[1], b[2], a[2], heart, c );
                }
            }
        }
    }
    for ( const Chain &c : m_sp.m_chains )
    {
        if ( ( part == 1 && !c.m_head ) || ( part == 2 && c.m_head ) ) continue;
        float thickest = 0.0f;
        for ( const Joint &q : c.m_joints ) thickest = std::max( thickest, q.m_r );
        if ( ( !m_level.m_extras && thickest < 0.03f ) || ( m_level.m_bare && thickest < 0.05f ) ) continue;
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
                    q.m_p = m_move.at( q.m_p, head );
                else if ( m_spec.m_pose == AnimalPoseE::LIE || m_spec.m_pose == AnimalPoseE::SIT )
                {   // The tail lies on the ground behind.
                    q.m_p = m_move.body( q.m_p );
                    q.m_p.y = std::max( q.m_p.y, q.m_r );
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
            const int sides = std::max( 3, std::min( m_level.m_legSides, thickest < 0.05f ? 4 : 8 ) );
            rod( m, j, sides, c.m_slot, c.m_tip );
        }
    }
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
            rod( m, j, m_level.m_legSides, LEGS, -1, m_sp.m_sock );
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
    // The level that did for the last one like it is tried first: most need no second go.
    static std::map<std::tuple<std::string, int, size_t>, size_t> last;
    // (a far mesh's budget follows its close one's, so it is not part of what is remembered)
    const std::tuple<std::string, int, size_t> key{ sp.m_name, from >= 9 ? 0 : budget, from };
    const auto                                      found = last.find( key );
    for ( size_t l = found != last.end() ? found->second : from; l < std::size( Levels ); )
    {
        out.clear();
        Maker( sp, spec, Levels[l] ).build( out, 0 );
        if ( static_cast<int>( out.triangleCount() ) <= budget )
        {
            last[key] = l;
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

int animalBudget( const AnimalSpec &spec )
{
    if ( spec.m_budget > 0 ) return spec.m_budget;
    const Species *s = speciesOf( spec.m_kind );
    if ( s && ( s->m_small || s->m_bird ) ) return spec.m_herd ? 160 : 200;
    return spec.m_herd ? 216 : 460;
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
    const int   budget = animalBudget( one );
    // The first level tried: small things and herds start lower, whales and elephants higher.
    const size_t from = one.m_herd ? 2 : sp->m_small || sp->m_bird ? 3 : 1;
    // Everything the shape of the mesh depends on; place and size do not.
    if ( one.m_herd && sp->m_pattern == PatternE::NONE ) one.m_key = 0;   // plain coats look alike
    std::string key = one.m_kind;
    auto        add = [&]( const void *p, size_t n ) { key.append( static_cast<const char *>( p ), n ); };
    const int   facts[4] = { static_cast<int>( one.m_pose ), budget, one.m_herd ? static_cast<int>( one.m_key ) : -1 - static_cast<int>( one.m_key % 5 ),
                           static_cast<int>( std::lround( one.m_turn * 100.0f ) ) };
    add( facts, sizeof( facts ) );
    add( &one.m_coat, sizeof( Color ) ), add( &one.m_coat2, sizeof( Color ) ), add( &one.m_horn, sizeof( Color ) );
    add( &one.m_statue, sizeof( Color ) ), add( &one.m_mat, sizeof( Mat ) );
    std::array<MeshBuilder, 2> &made = zoo().m_made[key];
    MeshBuilder                &near = made[0], &far = made[1];
    if ( near.triangleCount() == 0 )
    {
        within( *sp, one, from, budget, near );
        const int near45 = static_cast<int>( near.triangleCount() ) * 45 / 100;
        within( *sp, one, 9, std::max( std::min( 40, budget / 2 ), near45 ), far );
    }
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
        return placed;
    };
    if ( detail == AnimalDetailE::BAKED )
        out.stood( place( near ), place( far ) );
    else
        out.append( detail == AnimalDetailE::NEAR ? near : far, pos, one.m_yaw, scale );
    return true;
}

MeshBuilder animalHalf( const AnimalSpec &spec, bool front, float originZ )
{
    MeshBuilder    out;
    const Species *sp = speciesOf( spec.m_kind );
    if ( !sp ) return out;
    MeshBuilder half;
    Maker( *sp, spec, Levels[3] ).build( half, front ? 1 : 2 );
    out.append( half, Vector3{ 0.0f, 0.0f, -originZ }, 0.0f, spec.m_scale );
    return out;
}

void birdShape( Vector3 at, Vector3 ahead, Vector3 across, float length, float wing, float flap, bool sitting,
                float peck, Color color, const BirdQuadT &quad )
{
    const Vector3 up = Vector3Normalize( Vector3CrossProduct( across, ahead ) ).y < 0.0f
                           ? Vector3Negate( Vector3Normalize( Vector3CrossProduct( across, ahead ) ) )
                           : Vector3Normalize( Vector3CrossProduct( across, ahead ) );
    auto          p = [&]( float a, float s, float u )
    {
        return Vector3Add( at, Vector3Add( Vector3Scale( ahead, a * length ),
                                           Vector3Add( Vector3Scale( across, s * length ), Vector3Scale( up, u * length ) ) ) );
    };
    // A six-pointed spindle: tail end, widest ring, breast.
    const Color dark = scaleColor( color, 0.72f ), pale = scaleColor( color, 1.12f );
    auto        spindle = [&]( Vector3 back, Vector3 front, Vector3 c, float w, float h, Color top, Color under )
    {
        const Vector3 s = Vector3Scale( across, w * length ), u = Vector3Scale( up, h * length );
        const Vector3 r[4] = { Vector3Add( c, u ), Vector3Add( c, s ), Vector3Subtract( c, u ), Vector3Subtract( c, s ) };
        for ( int i = 0; i < 4; ++i )
        {
            const Color k = i == 0 || i == 3 ? top : under;
            quad( back, r[i], r[( i + 1 ) % 4], r[( i + 1 ) % 4], scaleColor( k, 0.9f ) );
            quad( front, r[( i + 1 ) % 4], r[i], r[i], k );
        }
    };
    spindle( p( -0.48f, 0, 0.02f ), p( 0.34f, 0, 0.06f ), p( 0.02f, 0, 0 ), 0.17f, 0.18f, color, pale );
    const float hz = sitting ? 0.34f + 0.08f * peck : 0.42f, hy = sitting ? 0.27f - 0.36f * peck : 0.08f;
    spindle( p( hz - 0.17f, 0, hy - 0.08f ), p( hz + 0.12f, 0, hy ), p( hz, 0, hy ), 0.095f, 0.1f, color, color );
    quad( p( hz + 0.1f, -0.03f, hy ), p( hz + 0.1f, 0.03f, hy ), p( hz + 0.21f, 0, hy - 0.03f ), p( hz + 0.21f, 0, hy - 0.03f ),
          Color{ 214, 160, 60, 255 } );
    quad( p( -0.4f, -0.04f, 0.03f ), p( -0.4f, 0.04f, 0.03f ), p( -0.72f, 0.13f, 0.02f ), p( -0.72f, -0.13f, 0.02f ), dark );
    if ( sitting )
    {
        for ( float w : { -1.0f, 1.0f } )
        {
            quad( p( 0.18f, w * 0.17f, 0.08f ), p( -0.1f, w * 0.19f, 0.1f ), p( -0.56f, w * 0.05f, 0.05f ),
                  p( -0.08f, w * 0.17f, -0.07f ), dark );
            quad( p( 0.02f, w * 0.05f, -0.15f ), p( 0.06f, w * 0.05f, -0.15f ), p( 0.08f, w * 0.06f, -0.45f ),
                  p( 0.05f, w * 0.06f, -0.45f ), Color{ 190, 120, 90, 255 } );
        }
        return;
    }
    for ( float w : { -1.0f, 1.0f } )
    {
        // The inner half rises with the beat, the outer one trails a little behind it.
        const float   a = flap, b = flap * 0.45f - 0.12f;
        const Vector3 side = Vector3Scale( across, w );
        const Vector3 elbow = Vector3Add( at, Vector3Add( Vector3Scale( side, 0.5f * wing * std::cos( a ) ),
                                                          Vector3Scale( up, 0.5f * wing * std::sin( a ) ) ) );
        const Vector3 tip = Vector3Add( elbow, Vector3Add( Vector3Scale( side, 0.55f * wing * std::cos( b ) ),
                                                           Vector3Scale( up, 0.55f * wing * std::sin( b ) ) ) );
        const Vector3 f = Vector3Scale( ahead, length );
        quad( Vector3Add( at, Vector3Scale( f, 0.2f ) ), Vector3Add( elbow, Vector3Scale( f, 0.22f ) ),
              Vector3Add( elbow, Vector3Scale( f, -0.22f ) ), Vector3Add( at, Vector3Scale( f, -0.26f ) ), color );
        quad( Vector3Add( elbow, Vector3Scale( f, 0.22f ) ), Vector3Add( tip, Vector3Scale( f, -0.08f ) ),
              Vector3Add( tip, Vector3Scale( f, -0.26f ) ), Vector3Add( elbow, Vector3Scale( f, -0.22f ) ), dark );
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
        quad( p( 0.4f, 0, 0 ), Vector3Add( elbow, Vector3Scale( c, 0.25f ) ), Vector3Add( elbow, Vector3Scale( c, -0.3f ) ), p( -0.45f, 0, 0 ), color );
        quad( Vector3Add( elbow, Vector3Scale( c, 0.25f ) ), tip, tip, Vector3Add( elbow, Vector3Scale( c, -0.3f ) ), color );
    }
}

}   // namespace sunstreak
