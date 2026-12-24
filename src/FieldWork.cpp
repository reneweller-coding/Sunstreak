/**
 * @file FieldWork.cpp
 * @brief The work on the fields: the data, the paths the machines drive and their models.
 * @author Rene Weller
 */
#include "FieldWork.h"

#include "Animals.h"
#include "Data.h"
#include "FarmPlace.h"
#include "Fields.h"
#include "Life.h"
#include "MathUtil.h"
#include "Rng.h"
#include "Track.h"
#include "Verge.h"
#include "Vehicles.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <initializer_list>

namespace sunstreak
{

namespace
{

int g_workErrors = 0;   ///< wrong lines in the last read

/** @brief What a machine of the table is. */
struct MachineInfo
{
    const char *m_name;    ///< its name in data/fieldwork.txt
    float       m_speed;   ///< km/h
    float       m_width;   ///< the strip it works (m), without an implement
};

/** @brief The machines, in the order of MachineE. */
constexpr MachineInfo Machines[static_cast<int>( MachineE::COUNT )] = {
    { "tractor", 7.5f, 3.2f },      { "old_tractor", 6.0f, 2.4f }, { "walker", 3.5f, 1.6f },
    { "combine", 5.5f, 6.4f },      { "rice_combine", 4.0f, 2.2f }, { "grape", 4.5f, 2.6f },
    { "cotton", 5.0f, 4.0f },       { "cane", 4.5f, 2.4f },        { "ox_plough", 2.6f, 1.6f },
    { "buffalo", 2.2f, 1.8f },      { "donkey_cart", 4.5f, 2.6f }, { "planters", 0.5f, 3.0f },
    { "reapers", 0.6f, 3.0f },
};

/** @brief The names of the implements and the strip each works (m), in the order of ImplementE. */
constexpr std::pair<const char *, float> Implements[static_cast<int>( ImplementE::COUNT )] = {
    { "none", 0.0f },   { "plough", 2.6f }, { "harrow", 4.2f }, { "drill", 3.6f },   { "sprayer", 10.0f },
    { "mower", 3.4f },  { "tedder", 4.6f }, { "baler", 3.4f },  { "trailer", 3.2f }, { "lifter", 3.0f },
};

/**
 * @brief Reads "tractor+plough*3".
 * @param[in]     text  the field
 * @param[in,out] line  where it goes
 * @return false if a word is wrong
 */
bool readMachine( std::string text, WorkLine &line )
{
    const size_t star = text.find( '*' );
    if ( star != std::string::npos )
    {
        line.m_count = std::atoi( text.c_str() + star + 1 );
        if ( line.m_count < 1 || line.m_count > 3 ) return false;
        text.resize( star );
    }
    while ( !text.empty() && text.back() == ' ' ) text.pop_back();
    const size_t plus = text.find( '+' );
    if ( plus != std::string::npos )
    {
        const std::string tool = text.substr( plus + 1 );
        int               i = 0;
        while ( i < static_cast<int>( ImplementE::COUNT ) && tool != Implements[i].first ) ++i;
        if ( i == static_cast<int>( ImplementE::COUNT ) ) return false;
        line.m_implement = static_cast<ImplementE>( i );
        text.resize( plus );
    }
    for ( int i = 0; i < static_cast<int>( MachineE::COUNT ); ++i )
        if ( text == Machines[i].m_name )
        {
            line.m_machine = static_cast<MachineE>( i );
            // Only tractors draw implements.
            return line.m_implement == ImplementE::NONE || line.m_machine <= MachineE::WALKER;
        }
    return false;
}

/**
 * @brief Reads a colour RRGGBB.
 * @param[in]  text  the word
 * @param[out] out   the colour
 * @return false if it is none
 */
bool readColour( const std::string &text, Color &out )
{
    char               *end = nullptr;
    const unsigned long v = std::strtoul( text.c_str(), &end, 16 );
    if ( text.size() != 6 || *end != 0 ) return false;
    out = Color{ static_cast<unsigned char>( v >> 16 ), static_cast<unsigned char>( v >> 8 ),
                 static_cast<unsigned char>( v ), 255 };
    return true;
}

// ---- The models ----------------------------------------------------------------------------------------------------

constexpr Color Steel{ 64, 66, 70, 255 };     ///< dark iron
constexpr Color Silver{ 160, 164, 170, 255 }; ///< bright iron
constexpr Color Wood{ 130, 100, 66, 255 };    ///< beams and yokes
constexpr Color Earth{ 88, 62, 44, 255 };     ///< turned earth
constexpr Color Straw{ 206, 178, 96, 255 };   ///< straw and chaff
constexpr Color Glazed{ 30, 40, 56, 255 };    ///< a combine's windows

/**
 * @brief Somebody at work.
 * @param[in,out] mb    where the triangles go
 * @param[in]     act   what they do
 * @param[in]     at    where their feet are
 * @param[in]     yaw   the way they face (rad)
 * @param[in]     head  what they wear on their heads
 * @param[in]     key   who
 * @param[in]     seat  a seat's height, for one who sits
 */
void worker( MeshBuilder &mb, ActE act, Vector3 at, float yaw, HeadE head, uint64_t key, float seat = -1.0f )
{
    PersonSpec who;
    who.m_key = key;
    who.m_act = act;
    who.m_pos = at;
    who.m_yaw = yaw;
    who.m_seat = seat;
    who.m_top = TopE::SHIRT;
    who.m_head = head;
    buildPerson( mb, who, FigureDetailE::FAR );
}

/**
 * @brief A beast in harness.
 * @param[in,out] mb    where the triangles go
 * @param[in]     kind  its species
 * @param[in]     at    where it stands
 * @param[in]     far   the light one
 * @param[in]     key   which
 */
void beast( MeshBuilder &mb, const char *kind, Vector3 at, bool far, uint64_t key )
{
    AnimalSpec a;
    a.m_kind = kind;
    a.m_pose = AnimalPoseE::WALK;
    a.m_pos = at;
    a.m_key = key;
    a.m_herd = true;
    a.m_budget = far ? 70 : 240;
    buildAnimal( mb, a, far ? AnimalDetailE::FAR : AnimalDetailE::NEAR );
}

/**
 * @brief What a tractor draws, its hitch at z and the implement behind it.
 * @param[in,out] mb     where the triangles go
 * @param[in]     tool   which
 * @param[in]     z      the hitch
 * @param[in]     paint  the tractor's paint
 * @param[in]     far    the light one
 * @param[in]     small  drawn by a small or a walking tractor
 */
void implementModel( MeshBuilder &mb, ImplementE tool, float z, Color paint, bool far, bool small )
{
    const CarDetailE d = far ? CarDetailE::FAR : CarDetailE::NEAR;
    const float      k = small ? 0.7f : 1.0f;
    const Color      orange{ 214, 112, 38, 255 }, blue{ 56, 96, 150, 255 }, red{ 168, 50, 40, 255 };
    if ( tool == ImplementE::NONE ) return;
    if ( tool == ImplementE::TRAILER )
    {
        buildTrailer( mb, z, Color{ 92, 96, 102, 255 }, Straw, 0.5f, d );
        return;
    }
    mb.tube( Vector3{ 0.0f, 0.6f, z }, Vector3{ 0.0f, 0.55f, z - 0.7f }, 0.05f, 3, Steel );
    const float at = z - 0.9f;
    switch ( tool )
    {
    case ImplementE::PLOUGH:
        mb.tube( Vector3{ -0.9f * k, 0.55f, at }, Vector3{ 0.9f * k, 0.55f, at - 0.9f }, 0.07f, 4, blue );
        for ( int i = 0; i < 4; ++i )
        {
            const float x = ( -0.75f + 0.5f * i ) * k, zz = at - 0.1f - 0.23f * i;
            mb.tri( Vector3{ x, 0.5f, zz }, Vector3{ x + 0.28f, 0.02f, zz - 0.3f }, Vector3{ x - 0.05f, 0.02f, zz - 0.4f },
                    Silver );
            mb.tri( Vector3{ x, 0.5f, zz }, Vector3{ x - 0.05f, 0.02f, zz - 0.4f }, Vector3{ x + 0.28f, 0.02f, zz - 0.3f },
                    Silver );
        }
        break;
    case ImplementE::HARROW:
        for ( int i = 0; i < 2; ++i )
        {
            const float zz = at - 0.7f * i;
            mb.box( Vector3{ 0.0f, 0.4f, zz }, Vector3{ 2.0f * k, 0.05f, 0.07f }, red );
            const int n = far ? 3 : 8;
            for ( int j = 0; j < n; ++j )
            {
                const float x = ( -1.8f + 3.6f * ( j + 0.5f * i ) / n ) * k;
                mb.tube( Vector3{ x, 0.4f, zz }, Vector3{ x, 0.03f, zz - 0.14f }, 0.03f, 3, Silver );
            }
        }
        break;
    case ImplementE::DRILL:
    {
        mb.box( Vector3{ 0.0f, 0.95f, at - 0.3f }, Vector3{ 1.7f * k, 0.28f, 0.32f }, orange, Mat{ 0.0f, 0.4f } );
        for ( float side : { -1.0f, 1.0f } )
            buildWheelDisc( mb, Vector3{ side * 1.82f * k, 0.36f, at - 0.3f }, 0.36f, 0.14f, orange, true );
        const int n = 6;
        for ( int j = 0; j < n; ++j )
        {
            const float x = ( -1.55f + 3.1f * j / ( n - 1 ) ) * k;
            mb.tube( Vector3{ x, 0.68f, at - 0.45f }, Vector3{ x, 0.04f, at - 0.75f }, 0.025f, 3, Steel );
        }
        break;
    }
    case ImplementE::SPRAYER:
    {
        mb.tube( Vector3{ -0.55f, 1.15f, at - 0.4f }, Vector3{ 0.55f, 1.15f, at - 0.4f }, 0.55f * k, 7,
                 Color{ 224, 228, 226, 255 }, Mat{ 0.0f, 0.5f }, true );
        for ( float side : { -1.0f, 1.0f } )
        {
            buildWheelDisc( mb, Vector3{ side * 0.75f, 0.48f, at - 0.4f }, 0.48f, 0.2f, orange, true );
            const Vector3 root{ side * 0.6f, 1.1f, at - 1.05f }, tip{ side * 5.0f * k, 0.95f, at - 1.05f };
            mb.tube( root, tip, 0.035f, 3, paint );
            if ( far ) continue;
            mb.tube( Vector3{ side * 0.6f, 1.6f, at - 1.05f }, tip, 0.02f, 3, Steel );
            for ( int j = 1; j <= 2; ++j )
            {
                const float x = side * ( 0.6f + 2.1f * j * k );
                mb.tube( Vector3{ x, 1.05f, at - 1.05f }, Vector3{ x, 0.75f, at - 1.05f }, 0.02f, 3, Steel );
            }
        }
        break;
    }
    case ImplementE::MOWER:
        mb.tube( Vector3{ 0.0f, 0.6f, at }, Vector3{ 1.8f * k, 0.5f, at - 0.3f }, 0.08f, 4, red );
        for ( int i = 0; i < ( far ? 2 : 4 ); ++i )
            mb.cylinder( Vector3{ ( 0.7f + 0.6f * i ) * k, 0.12f, at - 0.35f }, 0.36f * k, 0.3f * k, 0.22f, far ? 5 : 8, red );
        break;
    case ImplementE::TEDDER:
        mb.box( Vector3{ 0.0f, 0.6f, at - 0.2f }, Vector3{ 2.2f * k, 0.05f, 0.05f }, red );
        for ( int i = 0; i < 4; ++i )
        {
            const float x = ( -1.65f + 1.1f * i ) * k;
            const int   n = 5;
            mb.tube( Vector3{ x, 0.6f, at - 0.2f }, Vector3{ x, 0.3f, at - 0.55f }, 0.04f, 3, Steel );
            for ( int j = 0; j < n; ++j )
            {
                const float a = 6.2832f * j / n;
                mb.tube( Vector3{ x, 0.3f, at - 0.55f },
                         Vector3{ x + 0.48f * k * std::cos( a ), 0.08f, at - 0.55f + 0.48f * k * std::sin( a ) }, 0.02f, 3,
                         Silver );
            }
        }
        break;
    case ImplementE::BALER:
        mb.box( Vector3{ 0.0f, 1.25f, at - 1.0f }, Vector3{ 0.75f * k, 0.65f * k, 0.85f * k }, red, Mat{ 0.0f, 0.4f } );
        mb.box( Vector3{ 0.0f, 0.45f, at - 0.15f }, Vector3{ 0.85f * k, 0.1f, 0.18f }, Steel );
        for ( float side : { -1.0f, 1.0f } )
            buildWheelDisc( mb, Vector3{ side * 0.95f * k, 0.45f, at - 1.0f }, 0.45f, 0.24f, Silver, true );
        // The bale coming out at the back.
        mb.tube( Vector3{ -0.55f * k, 0.62f, at - 2.55f * k }, Vector3{ 0.55f * k, 0.62f, at - 2.55f * k }, 0.6f * k,
                 far ? 6 : 10, Straw, {}, true );
        break;
    case ImplementE::LIFTER:
        mb.box( Vector3{ 0.0f, 0.85f, at - 0.9f }, Vector3{ 0.75f * k, 0.25f, 0.9f }, Color{ 80, 124, 70, 255 } );
        mb.quad( Vector3{ -0.7f * k, 0.6f, at - 1.7f }, Vector3{ -0.7f * k, 0.05f, at }, Vector3{ 0.7f * k, 0.05f, at },
                 Vector3{ 0.7f * k, 0.6f, at - 1.7f }, Steel );
        for ( float side : { -1.0f, 1.0f } )
            buildWheelDisc( mb, Vector3{ side * 0.92f * k, 0.4f, at - 1.1f }, 0.4f, 0.22f, Silver, true );
        // The lifted crop in a heap on top.
        for ( int i = 0; i < ( far ? 2 : 6 ); ++i )
            mb.box( Vector3{ ( -0.45f + 0.18f * i ) * k, 1.16f, at - 0.6f - 0.18f * ( i % 3 ) }, Vector3{ 0.11f, 0.08f, 0.13f },
                    Color{ 190, 150, 100, 255 } );
        break;
    default: break;
    }
}

/**
 * @brief A combine harvester, large or small.
 * @param[in,out] mb     where the triangles go
 * @param[in]     paint  its paint
 * @param[in]     small  the small one for rice, on tracks
 * @param[in]     far    the light one
 */
void combine( MeshBuilder &mb, Color paint, bool small, bool far )
{
    const float k = small ? 0.55f : 1.0f;
    const float half = small ? 1.1f : 3.2f;   // of the header
    const Color trim{ 232, 232, 224, 255 };
    // The body with its grain tank, the hood at the back.
    mb.box( Vector3{ 0.0f, 2.0f * k + 0.15f, -0.9f * k }, Vector3{ 1.25f * k, 0.85f * k, 2.0f * k }, paint, Mat{ 0.0f, 0.4f } );
    mb.taperedBox( Vector3{ 0.0f, 2.85f * k + 0.15f, -0.9f * k }, Vector2{ 1.0f * k, 1.2f * k },
                   Vector3{ 0.0f, 3.3f * k + 0.15f, -0.9f * k }, Vector2{ 1.25f * k, 1.45f * k }, paint );
    mb.box( Vector3{ 0.0f, 1.35f * k, -3.2f * k }, Vector3{ 0.9f * k, 0.55f * k, 0.35f * k }, trim );
    if ( small )
    {
        // Tracks, an open seat with its driver.
        for ( float side : { -1.0f, 1.0f } )
            mb.box( Vector3{ side * 0.62f, 0.24f, -0.3f }, Vector3{ 0.2f, 0.24f, 1.25f }, Color{ 36, 36, 38, 255 } );
        if ( !far ) worker( mb, ActE::SIT, Vector3{ 0.45f, 0.75f, 0.55f }, 0.0f, HeadE::CAP, 61, 0.55f );
    }
    else
    {
        for ( float side : { -1.0f, 1.0f } )
        {
            buildWheelDisc( mb, Vector3{ side * 1.5f, 0.95f, 0.45f }, 0.95f, 0.55f, trim, far );
            buildWheelDisc( mb, Vector3{ side * 1.25f, 0.55f, -2.6f }, 0.55f, 0.36f, trim, far );
        }
        // The cab in front, open to see in, the unloading pipe along the side.
        mb.box( Vector3{ 0.0f, 1.9f, 1.55f }, Vector3{ 0.75f, 0.3f, 0.55f }, paint );
        for ( float side : { -1.0f, 1.0f } )
            for ( float z : { 1.05f, 2.05f } )
                mb.tube( Vector3{ side * 0.72f, 2.2f, z }, Vector3{ side * 0.7f, 3.35f, z }, 0.04f, 3, Glazed );
        mb.box( Vector3{ 0.0f, 3.45f, 1.55f }, Vector3{ 0.85f, 0.11f, 0.65f }, trim );
        mb.tube( Vector3{ -1.4f, 2.9f, -0.2f }, Vector3{ -1.55f, 3.2f, -3.0f }, 0.17f, far ? 4 : 7, paint );
        if ( !far ) worker( mb, ActE::SIT, Vector3{ 0.0f, 1.85f, 1.4f }, 0.0f, HeadE::CAP, 62, 0.45f );
    }
    // The header: its trough, the reel with its bars, the feeder.
    const float z = small ? 1.45f : 3.0f, y = small ? 0.3f : 0.45f;
    mb.box( Vector3{ 0.0f, y, z }, Vector3{ half, 0.14f * k + 0.05f, 0.45f * k + 0.05f }, paint );
    mb.box( Vector3{ 0.0f, y + 0.3f * k, z - 0.45f * k }, Vector3{ half, 0.3f * k, 0.05f }, paint );
    mb.tube( Vector3{ 0.0f, y + 0.1f, z - 0.4f * k }, Vector3{ 0.0f, 1.5f * k, 0.9f * k }, 0.3f * k, far ? 4 : 6, Steel );
    const float reel = small ? 0.28f : 0.55f, ry = y + reel + 0.2f * k;
    const int   bars = far ? 2 : 5;
    for ( int i = 0; i < bars; ++i )
    {
        const float a = 6.2832f * i / bars + 0.4f;
        mb.box( Vector3{ 0.0f, ry + reel * std::sin( a ), z + 0.25f * k + reel * std::cos( a ) },
                Vector3{ half - 0.05f, 0.035f, 0.035f }, trim );
    }
    for ( float side : { -1.0f, 1.0f } )
        mb.tube( Vector3{ side * half, y, z - 0.3f * k }, Vector3{ side * half, ry, z + 0.25f * k }, 0.04f, 3, Steel );
    // A little chaff, low behind.
    for ( int i = 0; i < ( far ? 2 : 14 ); ++i )
    {
        const uint64_t h = hash64( 977u + static_cast<uint64_t>( i ) );
        const float    x = ( hashFloat( h, 1 ) - 0.5f ) * 1.8f * k, back = hashFloat( h, 2 ) * 2.2f,
                    up = 0.05f + hashFloat( h, 3 ) * 0.7f;
        mb.box( Vector3{ x, up * k, -3.6f * k - back }, Vector3{ 0.05f, 0.03f, 0.05f }, Straw );
    }
}

/**
 * @brief The tall harvesters of one row: grapes (straddling it), cotton and cane.
 * @param[in,out] mb       where the triangles go
 * @param[in]     machine  which
 * @param[in]     paint    its paint
 * @param[in]     far      the light one
 */
void rowHarvester( MeshBuilder &mb, MachineE machine, Color paint, bool far )
{
    const Color trim{ 232, 232, 224, 255 };
    const bool  grape = machine == MachineE::GRAPE, cotton = machine == MachineE::COTTON;
    if ( grape )
    {
        // Two legs either side of the row, the body over it.
        for ( float side : { -1.0f, 1.0f } )
        {
            for ( float z : { -1.4f, 1.3f } )
            {
                buildWheelDisc( mb, Vector3{ side * 1.05f, 0.55f, z }, 0.55f, 0.3f, trim, far );
                mb.tube( Vector3{ side * 1.02f, 0.7f, z }, Vector3{ side * 0.95f, 2.3f, z * 0.8f }, 0.1f, far ? 3 : 5, paint );
            }
            mb.box( Vector3{ side * 0.85f, 1.5f, -0.1f }, Vector3{ 0.14f, 0.55f, 1.2f }, paint );
        }
        mb.box( Vector3{ 0.0f, 2.6f, -0.3f }, Vector3{ 1.15f, 0.4f, 1.7f }, paint, Mat{ 0.0f, 0.4f } );
    }
    else
    {
        for ( float side : { -1.0f, 1.0f } )
        {
            buildWheelDisc( mb, Vector3{ side * 1.2f, 0.85f, 0.7f }, 0.85f, 0.45f, trim, far );
            buildWheelDisc( mb, Vector3{ side * 0.95f, 0.5f, -1.9f }, 0.5f, 0.3f, trim, far );
        }
        mb.box( Vector3{ 0.0f, 1.45f, -0.6f }, Vector3{ 0.85f, 0.4f, 2.0f }, paint, Mat{ 0.0f, 0.4f } );
        if ( cotton )
        {
            // The basket high at the back, white heaped in it; the picking heads in front.
            mb.taperedBox( Vector3{ 0.0f, 1.9f, -1.3f }, Vector2{ 1.0f, 1.2f }, Vector3{ 0.0f, 3.5f, -1.3f },
                           Vector2{ 1.35f, 1.5f }, paint );
            mb.taperedBox( Vector3{ 0.0f, 3.5f, -1.3f }, Vector2{ 1.25f, 1.4f }, Vector3{ 0.0f, 3.85f, -1.3f },
                           Vector2{ 0.7f, 0.8f }, Color{ 244, 244, 238, 255 } );
            for ( int i = 0; i < 4; ++i )
                mb.taperedBox( Vector3{ -1.5f + 1.0f * i, 0.2f, 2.0f }, Vector2{ 0.28f, 0.55f }, Vector3{ -1.5f + 1.0f * i, 1.2f, 1.8f },
                               Vector2{ 0.2f, 0.3f }, paint );
        }
        else
        {
            // The cutter's two crop dividers and the long arm that throws the billets aside.
            for ( float side : { -1.0f, 1.0f } )
                mb.cylinder( Vector3{ side * 0.8f, 0.1f, 2.3f }, 0.3f, 0.05f, 1.9f, far ? 4 : 8, Silver );
            mb.tube( Vector3{ 0.0f, 1.8f, -2.4f }, Vector3{ 0.3f, 3.7f, -2.6f }, 0.22f, far ? 4 : 7, paint );
            mb.tube( Vector3{ 0.3f, 3.7f, -2.6f }, Vector3{ 2.6f, 3.4f, -2.6f }, 0.2f, far ? 4 : 7, paint );
        }
    }
    // The cab on top, open to see in.
    const float base = grape ? 3.0f : 1.85f, z = grape ? 1.0f : 1.1f;
    for ( float side : { -1.0f, 1.0f } )
        for ( float dz : { -0.45f, 0.45f } )
            mb.tube( Vector3{ side * 0.55f, base, z + dz }, Vector3{ side * 0.55f, base + 1.3f, z + dz }, 0.04f, 3, Glazed );
    mb.box( Vector3{ 0.0f, base + 1.4f, z }, Vector3{ 0.68f, 0.1f, 0.6f }, trim );
    if ( !far ) worker( mb, ActE::SIT, Vector3{ 0.0f, base - 0.45f, z - 0.1f }, 0.0f, HeadE::CAP, 63, 0.45f );
}

/**
 * @brief The light model of a machine, seen from far off: a few boxes and wheels, people as three blocks.
 * @param[in,out] mb         where the triangles go
 * @param[in]     machine    which
 * @param[in]     implement  what it draws
 * @param[in]     paint      its paint
 */
void farMachine( MeshBuilder &mb, MachineE machine, ImplementE implement, Color paint )
{
    const Color dark{ 36, 36, 38, 255 };
    auto wheels = [&]( float half, float r, float width, std::initializer_list<float> axles )
    {
        for ( float z : axles )
            for ( float side : { -1.0f, 1.0f } )
                buildWheelDisc( mb, Vector3{ side * half, r, z }, r, width, dark, true );
    };
    auto figure = [&]( float x, float z, float bent )
    {
        mb.box( Vector3{ x, 0.45f, z }, Vector3{ 0.13f, 0.45f, 0.1f }, Color{ 66, 70, 96, 255 } );
        mb.box( Vector3{ x, 1.2f - bent * 0.35f, z + bent * 0.3f }, Vector3{ 0.2f, 0.3f - bent * 0.12f, 0.13f + bent * 0.2f },
                Color{ 176, 86, 70, 255 } );
        mb.box( Vector3{ x, 1.64f - bent * 0.55f, z + bent * 0.55f }, Vector3{ 0.11f, 0.11f, 0.11f }, Color{ 196, 160, 110, 255 } );
    };
    auto ox = [&]( float x, float z, Color coat )
    {
        mb.box( Vector3{ x, 0.95f, z }, Vector3{ 0.28f, 0.32f, 0.75f }, coat );
        mb.box( Vector3{ x, 1.15f, z + 0.9f }, Vector3{ 0.14f, 0.18f, 0.22f }, coat );
        for ( float dz : { -0.55f, 0.55f } ) mb.box( Vector3{ x, 0.32f, z + dz }, Vector3{ 0.22f, 0.32f, 0.08f }, coat );
    };
    switch ( machine )
    {
    case MachineE::TRACTOR:
    case MachineE::OLD_TRACTOR:
    case MachineE::WALKER:
        if ( machine == MachineE::WALKER )
        {
            wheels( 0.34f, 0.34f, 0.14f, { 0.2f } );
            mb.box( Vector3{ 0.0f, 0.55f, 0.55f }, Vector3{ 0.2f, 0.18f, 0.35f }, paint );
            figure( 0.0f, -1.1f, 0.2f );
        }
        else
        {
            wheels( machine == MachineE::TRACTOR ? 0.87f : 0.68f, machine == MachineE::TRACTOR ? 0.86f : 0.62f, 0.4f, { -0.75f } );
            wheels( 0.7f, 0.46f, 0.26f, { 1.3f } );
            mb.box( Vector3{ 0.0f, 1.15f, 0.9f }, Vector3{ 0.36f, 0.36f, 0.7f }, paint );
            mb.box( Vector3{ 0.0f, 1.3f, -0.55f }, Vector3{ 0.6f, 0.28f, 0.7f }, paint );
            if ( machine == MachineE::TRACTOR )
            {
                mb.box( Vector3{ 0.0f, 2.15f, -0.55f }, Vector3{ 0.55f, 0.55f, 0.62f }, Color{ 40, 48, 60, 255 } );
                mb.box( Vector3{ 0.0f, 2.82f, -0.55f }, Vector3{ 0.72f, 0.09f, 0.8f }, paint );
            }
            else
                figure( 0.0f, -0.8f, 0.0f );
        }
        if ( implement == ImplementE::SPRAYER )
            mb.box( Vector3{ 0.0f, 1.0f, -2.5f }, Vector3{ 5.0f, 0.04f, 0.05f }, paint );
        if ( implement != ImplementE::NONE )
        {
            const float half = std::min( 2.2f, Implements[static_cast<int>( implement )].second * 0.45f );
            mb.box( Vector3{ 0.0f, 0.55f, -2.6f }, Vector3{ std::min( half, 1.8f ), 0.3f, 0.5f },
                    implement == ImplementE::TRAILER || implement == ImplementE::BALER ? Straw : Steel );
        }
        break;
    case MachineE::COMBINE:
    case MachineE::RICE_COMBINE:
    {
        const float k = machine == MachineE::COMBINE ? 1.0f : 0.55f;
        wheels( 1.45f * k, 0.9f * k, 0.5f * k, { 0.45f * k, -2.5f * k } );
        mb.box( Vector3{ 0.0f, 2.15f * k, -0.9f * k }, Vector3{ 1.25f * k, 0.9f * k, 2.0f * k }, paint );
        mb.box( Vector3{ 0.0f, 3.25f * k, -0.9f * k }, Vector3{ 1.1f * k, 0.22f * k, 1.3f * k }, paint );
        mb.box( Vector3{ 0.0f, 2.8f * k, 1.5f * k }, Vector3{ 0.75f * k, 0.6f * k, 0.55f * k }, Glazed );
        mb.box( Vector3{ 0.0f, 0.6f * k, 3.0f * k }, Vector3{ 3.2f * k, 0.3f * k, 0.5f * k }, paint );
        break;
    }
    case MachineE::GRAPE:
    case MachineE::COTTON:
    case MachineE::CANE:
        wheels( 1.1f, 0.6f, 0.35f, { -1.4f, 1.2f } );
        mb.box( Vector3{ 0.0f, machine == MachineE::GRAPE ? 2.3f : 1.7f, -0.6f }, Vector3{ 1.1f, 0.7f, 1.8f }, paint );
        mb.box( Vector3{ 0.0f, machine == MachineE::GRAPE ? 3.7f : 2.8f, 1.0f }, Vector3{ 0.6f, 0.55f, 0.55f }, Glazed );
        if ( machine != MachineE::GRAPE )
            mb.box( Vector3{ 0.0f, 3.0f, -1.6f }, Vector3{ 1.1f, 0.6f, 1.0f },
                    machine == MachineE::COTTON ? Color{ 236, 236, 228, 255 } : paint );
        break;
    case MachineE::OX_PLOUGH:
        for ( float side : { -1.0f, 1.0f } ) ox( side * 0.55f, 0.9f, Color{ 150, 110, 76, 255 } );
        figure( 0.0f, -1.3f, 0.3f );
        break;
    case MachineE::BUFFALO:
        ox( 0.0f, 0.8f, Color{ 72, 68, 70, 255 } );
        figure( 0.0f, -1.2f, 0.3f );
        break;
    case MachineE::DONKEY_CART:
        ox( 0.0f, 1.2f, Color{ 128, 116, 104, 255 } );
        wheels( 0.88f, 0.55f, 0.1f, { -0.8f } );
        mb.box( Vector3{ 0.0f, 0.95f, -0.8f }, Vector3{ 0.78f, 0.25f, 1.0f }, Straw );
        figure( 0.0f, -0.1f, 0.0f );
        break;
    case MachineE::PLANTERS:
    case MachineE::REAPERS:
        for ( int i = 0; i < 3; ++i ) figure( ( static_cast<float>( i ) - 1.0f ) * 1.15f, ( i % 2 ) * 0.7f, 1.0f );
        break;
    default: break;
    }
}

}   // namespace

/**
 * @brief Reads months: "all", "5-8", "11-2" (round the year's end), "3,4,10".
 * @param[in]  text    the field
 * @param[out] months  the bits, January first
 * @return false if a word is wrong
 */
bool readMonths( const std::string &text, uint16_t &months )
{
    months = 0;
    for ( const std::string &w : splitLine( text, ',' ) )
    {
        if ( w == "all" )
        {
            months = 0xFFF;
            continue;
        }
        char      *end = nullptr;
        const long a = std::strtol( w.c_str(), &end, 10 );
        long       b = a;
        if ( end == w.c_str() || a < 1 || a > 12 ) return false;
        if ( *end == '-' )
        {
            const char *rest = end + 1;
            b = std::strtol( rest, &end, 10 );
            if ( end == rest || b < 1 || b > 12 ) return false;
        }
        if ( *end != 0 ) return false;
        for ( long m = a - 1;; m = ( m + 1 ) % 12 )
        {
            months = static_cast<uint16_t>( months | ( 1u << m ) );
            if ( m == b - 1 ) break;
        }
    }
    return months != 0;
}

const std::vector<WorkLine> &workLines()
{
    static DataCache<std::vector<WorkLine>> cache;
    return cache.get(
        []
        {
            g_workErrors = 0;
            std::vector<WorkLine> out;
            for ( const std::string &line : dataLines( dataText( "fieldwork.txt" ) ) )
            {
                const std::vector<std::string> f = splitLine( line, '|' );
                WorkLine                       w;
                bool                           good = f.size() == 6 && !f[0].empty();
                if ( good )
                {
                    w.m_name = f[0];
                    good = parseWhere( f[1], w.m_where, "fieldwork.txt", line ) && readMonths( f[2], w.m_months );
                    for ( const std::string &crop : splitLine( f[3], ',' ) )
                        if ( crop != "any" ) w.m_crops.push_back( crop );
                    w.m_chance = static_cast<float>( std::atof( f[4].c_str() ) );
                    std::vector<std::string> words;
                    for ( const std::string &word : splitLine( f[5], ' ' ) )
                        if ( !word.empty() ) words.push_back( word );
                    good = good && w.m_chance > 0.0f && w.m_chance <= 1.0f && !words.empty() && readMachine( words[0], w );
                    for ( size_t i = 1; good && i < words.size(); ++i )
                    {
                        Color c{};
                        good = readColour( words[i], c );
                        w.m_colours.push_back( c );
                    }
                }
                if ( !good )
                {
                    ++g_workErrors;
                    TraceLog( LOG_WARNING, "fieldwork.txt: cannot read \"%s\"", line.c_str() );
                    continue;
                }
                if ( w.m_colours.empty() ) w.m_colours.push_back( Color{ 58, 122, 60, 255 } );
                out.push_back( std::move( w ) );
            }
            return out;
        } );
}

int fieldWorkErrors()
{
    workLines();
    return g_workErrors;
}

const WorkLine *workFor( const PlaceIs &place, int month, const std::string &crop, uint64_t hash )
{
    // Of each name of work the most particular line that holds here and now.
    std::vector<std::pair<const WorkLine *, int>> fits;
    for ( const WorkLine &w : workLines() )
    {
        const int rank = whereRank( w.m_where, place );
        if ( rank == 0 || !( w.m_months & ( 1u << month ) ) ||
             ( !w.m_crops.empty() && std::find( w.m_crops.begin(), w.m_crops.end(), crop ) == w.m_crops.end() ) )
            continue;
        auto same = std::find_if( fits.begin(), fits.end(), [&]( const auto &o ) { return o.first->m_name == w.m_name; } );
        if ( same == fits.end() )
            fits.push_back( { &w, rank } );
        else if ( rank > same->second )
            *same = { &w, rank };
    }
    float total = 0.0f;
    for ( const auto &[w, rank] : fits ) total += w->m_chance;
    // Where the chances come to more than one field, they share it.
    float roll = hashFloat( hash, 31 ) * std::max( 1.0f, total );
    for ( const auto &[w, rank] : fits )
    {
        roll -= w->m_chance;
        if ( roll < 0.0f ) return w;
    }
    return nullptr;
}

float workWidth( MachineE machine, ImplementE implement )
{
    const float tool = Implements[static_cast<int>( implement )].second;
    const float own = Machines[static_cast<int>( machine )].m_width;
    if ( tool <= 0.0f ) return own;
    return machine == MachineE::TRACTOR ? tool : std::min( tool * 0.7f, 3.0f );
}

float workSpeed( MachineE machine )
{
    return Machines[static_cast<int>( machine )].m_speed / 3.6f;
}

bool workPose( const WorkArea &area, const WorkLine &line, int which, double time, WorkPose &out )
{
    const float  width = workWidth( line.m_machine, line.m_implement );
    const float  wide = width * static_cast<float>( line.m_count );   // the staggered group's strip
    const float  in = std::max( area.m_in, area.m_edge + FieldWorkClear );
    const float  depth = std::min( area.m_out - in, std::max( FieldWorkDeep, wide * 2.0f ) );
    const int    lanes = static_cast<int>( depth / wide );
    const float  radius = wide * 0.5f;
    const float  reach = radius + 4.0f;   // a machine's half length and its turn beyond the straight's ends
    const double a = area.m_s0 + reach, b = area.m_s1 - reach;
    if ( lanes < 2 || b - a < 12.0 ) return false;
    const double straight = b - a, turn = static_cast<double>( PI * radius ), leg = straight + turn;
    const int    legs = 2 * lanes - 2;
    const float  speed = workSpeed( line.m_machine );
    // Staggered: each a little behind the one inside it.
    double gone = static_cast<double>( speed ) * time +
                  static_cast<double>( hashFloat( area.m_hash, 7 ) ) * leg * legs -
                  9.0 * which;
    gone = std::fmod( gone, leg * legs );
    if ( gone < 0.0 ) gone += leg * legs;
    const int    k = std::min( legs - 1, static_cast<int>( gone / leg ) );
    const double u = gone - leg * k;
    auto lane = [&]( int i )
    {
        const int n = i % legs;
        return in + wide * ( static_cast<float>( n < lanes ? n : legs - n ) + 0.5f ) -
               radius + width * ( static_cast<float>( which ) + 0.5f );
    };
    const float ahead = k % 2 ? -1.0f : 1.0f;
    float       across = lane( k );
    float       yaw = ahead > 0.0f ? 0.0f : PI;
    out.m_straight = 0.0f;
    if ( u < straight )
    {
        out.m_s = ahead > 0.0f ? a + u : b - u;
        out.m_straight = static_cast<float>( u );
    }
    else
    {
        const float t = static_cast<float>( ( u - straight ) / turn ) * PI;
        const float to = lane( k + 1 ) - across;
        out.m_s = ( ahead > 0.0f ? b : a ) + static_cast<double>( ahead * radius * std::sin( t ) );
        const float ds = ahead * radius * std::cos( t ), dx = to * 0.5f * std::sin( t );
        across += to * 0.5f * ( 1.0f - std::cos( t ) );
        yaw = std::atan2( dx * area.m_side, ds );
    }
    out.m_x = area.m_side * across;
    out.m_yaw = yaw;
    out.m_driven = static_cast<float>( std::fmod( static_cast<double>( speed ) * time, 4096.0 ) );
    return true;
}

void buildMachine( MeshBuilder &mb, MachineE machine, ImplementE implement, Color paint, bool far )
{
    const CarDetailE d = far ? CarDetailE::FAR : CarDetailE::NEAR;
    MeshBuilder      one;
    // (From afar every machine is one of the light ones.)
    switch ( far ? MachineE::COUNT : machine )
    {
    case MachineE::TRACTOR:
    case MachineE::OLD_TRACTOR:
    case MachineE::WALKER:
    {
        const TractorE form = machine == MachineE::TRACTOR      ? TractorE::LARGE
                              : machine == MachineE::OLD_TRACTOR ? TractorE::SMALL
                                                                 : TractorE::WALKING;
        const float hitch = machine == MachineE::TRACTOR ? -1.5f : machine == MachineE::OLD_TRACTOR ? -1.25f : -0.2f;
        buildTractor( one, form, paint, d, !far || machine == MachineE::WALKER, 51 );
        implementModel( one, implement, hitch, paint, far, machine != MachineE::TRACTOR );
        break;
    }
    case MachineE::COMBINE: combine( one, paint, false, far ); break;
    case MachineE::RICE_COMBINE: combine( one, paint, true, far ); break;
    case MachineE::GRAPE:
    case MachineE::COTTON:
    case MachineE::CANE: rowHarvester( one, machine, paint, far ); break;
    case MachineE::OX_PLOUGH:
        for ( float side : { -1.0f, 1.0f } ) beast( one, "ox", Vector3{ side * 0.55f, 0.0f, 1.3f }, far, side > 0 ? 3 : 4 );
        one.tube( Vector3{ -0.9f, 1.22f, 1.85f }, Vector3{ 0.9f, 1.22f, 1.85f }, 0.06f, 4, Wood );
        one.tube( Vector3{ 0.0f, 1.2f, 1.85f }, Vector3{ 0.0f, 0.35f, -0.55f }, 0.05f, 4, Wood );
        one.tri( Vector3{ 0.0f, 0.4f, -0.5f }, Vector3{ 0.14f, 0.0f, -0.7f }, Vector3{ -0.14f, 0.0f, -0.7f }, Steel );
        one.tri( Vector3{ 0.0f, 0.4f, -0.5f }, Vector3{ -0.14f, 0.0f, -0.7f }, Vector3{ 0.14f, 0.0f, -0.7f }, Steel );
        one.tube( Vector3{ 0.0f, 0.3f, -0.6f }, Vector3{ 0.0f, 0.95f, -0.95f }, 0.035f, 3, Wood );
        worker( one, ActE::PUSH, Vector3{ 0.0f, 0.0f, -1.35f }, 0.0f, HeadE::TURBAN, 64 );
        break;
    case MachineE::BUFFALO:
        beast( one, "buffalo", Vector3{ 0.0f, 0.0f, 1.1f }, far, 5 );
        for ( float side : { -1.0f, 1.0f } )
            one.tube( Vector3{ side * 0.4f, 1.05f, 1.4f }, Vector3{ side * 0.5f, 0.2f, -0.6f }, 0.035f, 3, Wood );
        one.box( Vector3{ 0.0f, 0.18f, -0.65f }, Vector3{ 0.75f, 0.06f, 0.08f }, Wood );
        worker( one, ActE::PUSH, Vector3{ 0.0f, 0.0f, -1.2f }, 0.0f, HeadE::CONICAL, 65 );
        break;
    case MachineE::DONKEY_CART:
    {
        beast( one, "donkey", Vector3{ 0.0f, 0.0f, 1.45f }, far, 6 );
        one.box( Vector3{ 0.0f, 0.72f, -0.7f }, Vector3{ 0.75f, 0.06f, 1.0f }, Wood );
        for ( float side : { -1.0f, 1.0f } )
        {
            one.box( Vector3{ side * 0.75f, 0.95f, -0.7f }, Vector3{ 0.04f, 0.2f, 1.0f }, paint );
            one.tube( Vector3{ side * 0.4f, 0.75f, 0.2f }, Vector3{ side * 0.34f, 0.85f, 1.9f }, 0.035f, 3, Wood );
            buildWheelDisc( one, Vector3{ side * 0.88f, 0.55f, -0.8f }, 0.55f, 0.1f, Wood, far );
        }
        one.taperedBox( Vector3{ 0.0f, 0.78f, -1.0f }, Vector2{ 0.68f, 0.65f }, Vector3{ 0.0f, 1.45f, -1.0f },
                        Vector2{ 0.3f, 0.35f }, Straw );
        worker( one, ActE::SIT, Vector3{ 0.0f, 0.3f, -0.05f }, 0.0f, HeadE::STRAW, 66, 0.48f );
        break;
    }
    case MachineE::PLANTERS:
    case MachineE::REAPERS:
    {
        const bool reap = machine == MachineE::REAPERS;
        const int  n = far ? 2 : 3;
        for ( int i = 0; i < n; ++i )
        {
            const float x = ( static_cast<float>( i ) - 0.5f * ( n - 1 ) ) * ( far ? 1.6f : 1.15f ),
                        z = ( i % 2 ) * 0.7f;
            worker( one, i == 1 && reap ? ActE::STOOP : ActE::BEND, Vector3{ x, 0.0f, z }, 0.0f,
                    i % 2 ? HeadE::STRAW : HeadE::CONICAL, 70 + i + ( reap ? 10 : 0 ) );
            if ( far ) continue;
            // What lies behind them: a row of seedlings, or sheaves.
            for ( int j = 1; j <= 3; ++j )
                if ( reap )
                    one.cylinder( Vector3{ x + 0.35f, 0.0f, z - 1.3f * j }, 0.18f, 0.07f, 0.55f, 5, Straw );
                else
                    one.box( Vector3{ x, 0.09f, z - 0.55f * j }, Vector3{ 0.04f, 0.09f, 0.04f }, Color{ 110, 160, 60, 255 } );
        }
        break;
    }
    default: farMachine( one, machine, implement, paint ); break;
    }
    // Round the middle: the path is driven by it.
    Vector3 lo{}, hi{};
    if ( !one.bounds( lo, hi ) ) return;
    mb.append( one, Vector3{ 0.0f, 0.0f, -0.5f * ( lo.z + hi.z ) }, 0.0f, 1.0f );
}

float workEarthFrom( MachineE machine, ImplementE implement )
{
    if ( implement == ImplementE::PLOUGH ) return machine == MachineE::TRACTOR ? 2.6f : 1.8f;
    if ( implement == ImplementE::HARROW || implement == ImplementE::LIFTER ) return 2.6f;
    if ( machine == MachineE::OX_PLOUGH || machine == MachineE::BUFFALO ) return 1.2f;
    return 0.0f;
}

void buildTurnedEarth( MeshBuilder &mb, float width )
{
    const float h = width * 0.5f;
    // Three furrows' ridges.
    for ( int i = 0; i < 3; ++i )
    {
        const float a = -h + width * i / 3.0f, m = a + width / 7.0f, b = a + width / 3.2f;
        mb.quad( Vector3{ a, 0.02f, 0.0f }, Vector3{ m, 0.11f, 0.0f }, Vector3{ m, 0.11f, -1.0f }, Vector3{ a, 0.02f, -1.0f },
                 Earth );
        mb.quad( Vector3{ m, 0.11f, 0.0f }, Vector3{ b, 0.02f, 0.0f }, Vector3{ b, 0.02f, -1.0f }, Vector3{ m, 0.11f, -1.0f },
                 Color{ 108, 78, 54, 255 } );
    }
}

void FieldHands::update( const Track &track, const SeasonClock &seasons, double s )
{
    if ( std::abs( s - m_at ) < 40.0 ) return;
    m_at = s;
    m_jobs.clear();
    std::vector<uint64_t> seen;
    int                   machines = 0;
    const long            here = static_cast<long>( s / SegmentLength );
    const long            last = static_cast<long>( ( s + FieldWorkSight + 40.0 ) / SegmentLength );
    for ( long j = std::max( 0L, here - 8 ); j <= last && machines < FieldWorkMost; j += 6 )
        for ( int side : { -1, 1 } )
            for ( int band = FieldFirstBand; band <= 3; )
            {
                Field f;
                if ( !fieldAt( track, seasons, track.seed(), j, side, band, f ) )
                {
                    ++band;
                    continue;
                }
                band = f.m_band1 + 1;
                if ( std::find( seen.begin(), seen.end(), f.m_hash ) != seen.end() ) continue;
                seen.push_back( f.m_hash );
                if ( f.m_farm && f.m_farm->m_spot != FarmSpotE::EDGE && f.m_farm->m_spot != FarmSpotE::SCATTER ) continue;
                const BiomeDef &place = biomeDef( static_cast<BiomeE>( track.segment( j ).m_biome ) );
                const std::string crop = f.m_crop ? cropLooks()[static_cast<size_t>( f.m_crop->m_look )].m_name : "";
                const WorkLine   *line = workFor( place.m_is, f.m_month, crop, f.m_hash );
                if ( !line || machines + line->m_count > FieldWorkMost ) continue;
                // On terraces only those on foot and hoof, and the walking tractor.
                if ( f.m_layout == FieldLayoutE::TERRACES && line->m_machine < MachineE::OX_PLOUGH &&
                     line->m_machine != MachineE::WALKER )
                    continue;
                // The stretch round here where the field is whole.
                auto whole = [&]( long at )
                {
                    Field o;
                    return fieldAt( track, seasons, track.seed(), at, side, f.m_band0, o ) && o.m_hash == f.m_hash;
                };
                long from = j, to = j;
                while ( from - 4 >= f.m_first && whole( from - 4 ) ) from -= 4;
                while ( to + 4 <= f.m_last && whole( to + 4 ) ) to += 4;
                const Segment &seg = track.segment( j );
                WorkJob        job;
                job.m_line = *line;
                job.m_area.m_s0 = static_cast<double>( from ) * SegmentLength;
                job.m_area.m_s1 = static_cast<double>( to + 1 ) * SegmentLength;
                job.m_area.m_side = static_cast<float>( side );
                job.m_area.m_edge = seg.m_halfWidth + RumbleWidth + ShoulderWidth;
                job.m_area.m_in = job.m_area.m_edge + LandOffsets[f.m_band0] + 2.0f;
                job.m_area.m_out = job.m_area.m_edge + LandOffsets[f.m_band1 + 1] - 2.0f;
                job.m_area.m_hash = f.m_hash;
                WorkPose probe;
                if ( !workPose( job.m_area, job.m_line, 0, 0.0, probe ) ) continue;
                machines += line->m_count;
                m_jobs.push_back( std::move( job ) );
                if ( machines >= FieldWorkMost ) return;
            }
}

}   // namespace sunstreak
