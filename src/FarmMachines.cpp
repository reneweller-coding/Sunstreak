/**
 * @file FarmMachines.cpp
 * @brief The models of everything that works on the fields (FieldWork.h): the tractors with what they draw, the
 *        harvesters, the small machines, the beasts and the people.
 * @author Rene Weller
 */
#include "FieldWork.h"

#include "Animals.h"
#include "Life.h"
#include "MathUtil.h"
#include "People.h"
#include "Rng.h"
#include "Tractors.h"

#include <algorithm>
#include <cmath>

namespace sunstreak
{

namespace
{

constexpr Color Steel{ 64, 66, 70, 255 };       ///< dark iron
constexpr Color Silver{ 160, 164, 170, 255 };   ///< bright iron
constexpr Color Wood{ 130, 100, 66, 255 };      ///< beams and yokes
constexpr Color Earth{ 88, 62, 44, 255 };       ///< turned earth
constexpr Color Straw{ 206, 178, 96, 255 };     ///< straw and chaff
constexpr Color Glazed{ 44, 58, 74, 255 };      ///< windows
constexpr Color Trim{ 228, 228, 220, 255 };     ///< pale parts
constexpr Color Black{ 34, 34, 36, 255 };       ///< tracks and hoses
constexpr Color Leaf{ 92, 128, 66, 255 };       ///< green cuttings
constexpr Color Cane{ 150, 152, 92, 255 };      ///< cut cane

/** @brief What one build needs to know. */
struct Job
{
    MeshBuilder &m_mb;                  ///< where the triangles go
    Color        m_paint;               ///< the machine's paint
    bool         m_far = false;         ///< the light model
    const char  *m_country = nullptr;   ///< whose people
};

/**
 * @brief Somebody at work, dressed as the country's people are (data/people.txt); from afar three blocks.
 * @param[in,out] job    the build
 * @param[in]     act    what they do
 * @param[in]     at     where their feet are
 * @param[in]     key    who
 * @param[in]     seat   a seat's height, for one who sits
 * @param[in]     yaw    the way they face (rad)
 */
void worker( Job &job, ActE act, Vector3 at, uint64_t key, float seat = -1.0f, float yaw = 0.0f )
{
    LookContext ctx;
    ctx.m_country = job.m_country;
    ctx.m_rural = true;
    if ( job.m_country && countryIndex( job.m_country ) >= 0 ) ctx.m_fleet = countryInfo( job.m_country ).m_fleet;
    const Look look = pickLook( ctx, key );
    if ( job.m_far )
    {
        const bool  bent = act == ActE::BEND || act == ActE::STOOP, sits = act == ActE::SIT;
        const float low = sits ? std::max( 0.0f, seat ) - 0.45f : 0.0f;
        const Color top = look.m_topColor;
        if ( !sits )
            job.m_mb.box( Vector3{ at.x, 0.45f, at.z }, Vector3{ 0.13f, 0.45f, 0.1f }, look.m_bottomColor );
        else
            job.m_mb.box( Vector3{ at.x, at.y + low + 0.6f, at.z }, Vector3{ 0.15f, 0.2f, 0.18f }, look.m_bottomColor );
        job.m_mb.box( Vector3{ at.x, at.y + low + ( bent ? 0.95f : 1.18f ), at.z + ( bent ? 0.3f : 0.0f ) },
                      Vector3{ 0.2f, bent ? 0.16f : 0.3f, bent ? 0.3f : 0.13f }, top );
        const Vector3 head{ at.x, at.y + low + ( bent ? 1.05f : 1.62f ), at.z + ( bent ? 0.68f : 0.0f ) };
        job.m_mb.quad( Vector3{ head.x - 0.12f, head.y - 0.12f, head.z }, Vector3{ head.x + 0.12f, head.y - 0.12f, head.z },
                       Vector3{ head.x + 0.12f, head.y + 0.12f, head.z }, Vector3{ head.x - 0.12f, head.y + 0.12f, head.z },
                       look.m_skin );
        return;
    }
    PersonSpec who;
    who.m_country = job.m_country;
    who.m_key = key;
    who.m_act = act;
    who.m_pos = at;
    who.m_yaw = yaw;
    who.m_seat = seat;
    who.m_female = look.m_female;
    who.m_top = look.m_top;
    who.m_bottom = look.m_bottom;
    who.m_full = look.m_full;
    who.m_extras = look.m_extras;
    who.m_head = look.m_head;
    who.m_topColor = look.m_topColor;
    who.m_bottomColor = look.m_bottomColor;
    who.m_accent = look.m_accent;
    who.m_headColor = look.m_headColor;
    buildPerson( job.m_mb, who, FigureDetailE::MIDDLE );
}

/**
 * @brief A beast in harness; from afar a body, a head and its legs in three blocks.
 * @param[in,out] job   the build
 * @param[in]     kind  its species
 * @param[in]     at    where it stands
 * @param[in]     coat  its colour from afar
 * @param[in]     key   which
 * @param[in]     budget  its triangles up close
 */
void beast( Job &job, const char *kind, Vector3 at, Color coat, uint64_t key, int budget = 230 )
{
    if ( job.m_far )
    {
        const float k = kind[0] == 'd' || kind[0] == 's' ? 0.7f : 1.0f;
        job.m_mb.box( Vector3{ at.x, 1.05f * k, at.z }, Vector3{ 0.27f * k, 0.32f * k, 0.75f * k }, coat );
        job.m_mb.box( Vector3{ at.x, 1.35f * k, at.z + 0.95f * k }, Vector3{ 0.13f * k, 0.24f * k, 0.22f * k }, coat );
        if ( k >= 1.0f ) job.m_mb.box( Vector3{ at.x, 0.37f * k, at.z }, Vector3{ 0.2f * k, 0.37f * k, 0.55f * k }, coat );
        return;
    }
    AnimalSpec a;
    a.m_kind = kind;
    a.m_pose = AnimalPoseE::WALK;
    a.m_pos = at;
    a.m_key = key;
    a.m_herd = true;
    a.m_budget = budget;
    buildAnimal( job.m_mb, a, AnimalDetailE::NEAR );
}

/**
 * @brief A pair of wheels.
 * @param[in,out] job    the build
 * @param[in]     x      from the middle
 * @param[in]     r      radius
 * @param[in]     z      the axle
 * @param[in]     width  the tyres'
 * @param[in]     rim    the rims
 */
void axle( Job &job, float x, float r, float z, float width, Color rim )
{
    for ( float side : { -1.0f, 1.0f } )
        buildWheelDisc( job.m_mb, Vector3{ side * x, r, z }, r, width, rim, job.m_far );
}

/**
 * @brief What a tractor draws, its hitch at z and the implement behind it.
 * @param[in,out] job    the build
 * @param[in]     tool   which
 * @param[in]     z      the hitch
 * @param[in]     small  drawn by a small or a walking tractor
 */
void implementModel( Job &job, ImplementE tool, float z, bool small )
{
    MeshBuilder     &mb = job.m_mb;
    const bool       far = job.m_far;
    const CarDetailE d = far ? CarDetailE::FAR : CarDetailE::NEAR;
    const float      k = small ? 0.7f : 1.0f, at = z - 0.9f;
    const Color      orange{ 196, 112, 52, 255 }, blue{ 70, 100, 138, 255 }, red{ 158, 62, 52, 255 };
    const Color      board{ 100, 106, 112, 255 }, pale = rimOf( job.m_paint );
    if ( far && tool != ImplementE::NONE )
    {   // From afar a block or two in the implement's colour and shape.
        auto block = [&]( float back, float y, Vector3 half, Color col )
        { mb.box( Vector3{ 0.0f, y, z - back }, half, col ); };
        switch ( tool )
        {
        case ImplementE::PLOUGH: block( 1.4f, 0.4f, Vector3{ 0.9f * k, 0.25f, 0.5f }, blue ); break;
        case ImplementE::HARROW: block( 1.2f, 0.35f, Vector3{ 2.0f * k, 0.1f, 0.45f }, red ); break;
        case ImplementE::DRILL: block( 1.2f, 0.9f, Vector3{ 1.7f * k, 0.3f, 0.32f }, orange ); break;
        case ImplementE::SPRAYER:
            block( 1.3f, 1.15f, Vector3{ 0.55f, 0.5f * k, 0.55f }, Trim );
            block( 1.95f, 1.0f, Vector3{ 5.0f * k, 0.04f, 0.04f }, job.m_paint );
            break;
        case ImplementE::MOWER: block( 1.25f, 0.2f, Vector3{ 1.4f * k, 0.15f, 0.35f }, red ); break;
        case ImplementE::TEDDER: block( 1.4f, 0.3f, Vector3{ 2.2f * k, 0.15f, 0.45f }, red ); break;
        case ImplementE::BALER:
            block( 1.9f, 1.2f, Vector3{ 0.75f * k, 0.65f, 0.85f * k }, job.m_paint );
            block( 3.2f * k + 0.2f, 0.6f * k, Vector3{ 0.55f * k, 0.55f * k, 0.55f * k }, Straw );
            break;
        case ImplementE::LIFTER: block( 1.9f, 0.85f, Vector3{ 0.75f * k, 0.3f, 0.75f }, job.m_paint ); break;
        case ImplementE::STRAW: block( 2.4f, 1.9f, Vector3{ 1.5f, 1.15f, 1.9f }, Straw ); break;
        case ImplementE::CANE_TRAIN:   // two trailers read as one long load
            block( 4.2f, 1.2f, Vector3{ 1.02f, 0.42f, 3.5f }, job.m_paint );
            block( 4.2f, 2.0f, Vector3{ 0.85f, 0.42f, 3.3f }, Cane );
            for ( float back : { 4.6f } )
                for ( float side : { -1.0f, 1.0f } )
                    buildWheelDisc( mb, Vector3{ side * 1.05f, 0.45f, z - back }, 0.45f, 0.26f, job.m_paint, true );
            break;
        case ImplementE::TUBS: block( 2.3f, 1.3f, Vector3{ 0.6f, 0.55f, 1.5f }, Wood ); break;
        case ImplementE::GRAIN: block( 2.4f, 1.7f, Vector3{ 1.15f, 0.85f, 1.4f }, job.m_paint ); break;
        case ImplementE::BEET: buildTrailer( mb, z, job.m_paint, Color{ 178, 152, 118, 255 }, 0.55f, d ); break;
        default: buildTrailer( mb, z, board, Straw, 0.5f, d ); break;
        }
        return;
    }
    switch ( tool )
    {
    case ImplementE::NONE: return;
    case ImplementE::TRAILER: buildTrailer( mb, z, board, Straw, 0.5f, d ); return;
    case ImplementE::BEET: buildTrailer( mb, z, job.m_paint, Color{ 178, 152, 118, 255 }, 0.55f, d ); return;
    case ImplementE::STRAW:
        // Heaped far over the boards and bulging out at the sides.
        buildTrailer( mb, z, job.m_paint, Color{ 0, 0, 0, 0 }, 0.0f, d );
        buildRounded( mb, z - 4.3f, z - 0.5f, 1.4f, 3.1f, 3.1f, 1.55f, 1.55f, Straw, far );
        return;
    case ImplementE::CANE_TRAIN:
        buildTrailer( mb, z, job.m_paint, Cane, 0.9f, d );
        buildTrailer( mb, z - 3.9f, job.m_paint, Cane, 0.9f, CarDetailE::FAR );
        return;
    case ImplementE::TUBS:
        buildTrailer( mb, z, Wood, Color{ 0, 0, 0, 0 }, 0.0f, d );
        for ( int i = 0; i < 3; ++i )
        {
            const Vector3 foot{ 0.0f, 0.95f, z - 1.2f - 1.05f * i };
            mb.cylinder( foot, 0.46f, 0.56f, 0.9f, far ? 6 : 10, i % 2 ? Color{ 214, 214, 206, 255 } : Wood );
            mb.cylinder( Vector3{ 0.0f, 1.82f, foot.z }, 0.48f, 0.1f, 0.18f, far ? 4 : 8, Color{ 86, 46, 92, 255 } );
        }
        return;
    case ImplementE::GRAIN:
        // A grain cart: a deep rounded hopper on one fat axle, its auger folded at the side.
        mb.tube( Vector3{ 0.0f, 0.75f, z }, Vector3{ 0.0f, 0.95f, z - 0.9f }, 0.07f, 3, Steel );
        mb.taperedBox( Vector3{ 0.0f, 0.95f, z - 2.4f }, Vector2{ 0.55f, 0.8f }, Vector3{ 0.0f, 2.45f, z - 2.4f },
                       Vector2{ 1.35f, 1.6f }, job.m_paint, Mat{ 0.0f, 0.4f } );
        buildRounded( mb, z - 3.8f, z - 1.0f, 2.45f, 2.8f, 2.8f, 1.1f, 1.1f, Straw, far );
        axle( job, 1.25f, 0.72f, z - 2.5f, 0.5f, pale );
        mb.tube( Vector3{ 1.3f, 1.6f, z - 1.5f }, Vector3{ 1.75f, 3.1f, z - 0.9f }, 0.14f, far ? 4 : 7, job.m_paint );
        return;
    default: break;
    }
    mb.tube( Vector3{ 0.0f, 0.6f, z }, Vector3{ 0.0f, 0.55f, z - 0.7f }, 0.05f, 3, Steel );
    switch ( tool )
    {
    case ImplementE::PLOUGH:
        mb.tube( Vector3{ -0.9f * k, 0.55f, at }, Vector3{ 0.9f * k, 0.55f, at - 0.9f }, 0.07f, far ? 3 : 4, blue );
        for ( int i = 0; i < ( far ? 3 : 4 ); ++i )
        {
            const float x = ( -0.75f + 0.5f * i ) * k, zz = at - 0.1f - 0.23f * i;
            mb.tri( Vector3{ x, 0.5f, zz }, Vector3{ x + 0.28f, 0.02f, zz - 0.3f }, Vector3{ x - 0.05f, 0.02f, zz - 0.4f },
                    Silver );
        }
        break;
    case ImplementE::HARROW:
        for ( int i = 0; i < 2; ++i )
        {
            const float zz = at - 0.7f * i;
            mb.box( Vector3{ 0.0f, 0.4f, zz }, Vector3{ 2.0f * k, 0.05f, 0.07f }, red );
            if ( far ) continue;
            for ( int j = 0; j < 7; ++j )
            {
                const float x = ( -1.8f + 3.6f * ( j + 0.5f * i ) / 7 ) * k;
                mb.tube( Vector3{ x, 0.4f, zz }, Vector3{ x, 0.03f, zz - 0.14f }, 0.03f, 3, Silver );
            }
        }
        break;
    case ImplementE::DRILL:
        buildRounded( mb, at - 0.62f, at + 0.02f, 0.68f, 1.22f, 1.22f, 1.7f * k, 1.7f * k, orange, far );
        axle( job, 1.82f * k, 0.36f, at - 0.3f, 0.14f, pale );
        for ( int j = 0; !far && j < 5; ++j )
        {
            const float x = ( -1.5f + 0.75f * j ) * k;
            mb.tube( Vector3{ x, 0.68f, at - 0.45f }, Vector3{ x, 0.04f, at - 0.75f }, 0.025f, 3, Steel );
        }
        break;
    case ImplementE::SPRAYER:
        mb.tube( Vector3{ -0.55f, 1.15f, at - 0.4f }, Vector3{ 0.55f, 1.15f, at - 0.4f }, 0.55f * k, far ? 6 : 9, Trim,
                 Mat{ 0.0f, 0.5f }, true );
        axle( job, 0.75f, 0.48f, at - 0.4f, 0.2f, pale );
        for ( float side : { -1.0f, 1.0f } )
        {
            const Vector3 root{ side * 0.6f, 1.1f, at - 1.05f }, tip{ side * 5.0f * k, 0.95f, at - 1.05f };
            mb.tube( root, tip, 0.035f, 3, job.m_paint );
            if ( far ) continue;
            mb.tube( Vector3{ side * 0.6f, 1.6f, at - 1.05f }, tip, 0.02f, 3, Steel );
            for ( int j = 1; j <= 2; ++j )
            {
                const float x = side * ( 0.6f + 2.1f * j * k );
                mb.tube( Vector3{ x, 1.05f, at - 1.05f }, Vector3{ x, 0.75f, at - 1.05f }, 0.02f, 3, Steel );
            }
        }
        break;
    case ImplementE::MOWER:
        mb.tube( Vector3{ 0.0f, 0.6f, at }, Vector3{ 1.8f * k, 0.5f, at - 0.3f }, 0.08f, far ? 3 : 4, red );
        for ( int i = 0; i < ( far ? 2 : 4 ); ++i )
            mb.cylinder( Vector3{ ( 0.7f + 0.6f * i ) * k, 0.12f, at - 0.35f }, 0.36f * k, 0.3f * k, 0.22f, far ? 6 : 8, red );
        break;
    case ImplementE::TEDDER:
        mb.box( Vector3{ 0.0f, 0.6f, at - 0.2f }, Vector3{ 2.2f * k, 0.05f, 0.05f }, red );
        for ( int i = 0; i < 4; ++i )
        {
            const float x = ( -1.65f + 1.1f * i ) * k;
            if ( !far ) mb.tube( Vector3{ x, 0.6f, at - 0.2f }, Vector3{ x, 0.3f, at - 0.55f }, 0.04f, 3, Steel );
            for ( int j = 0; j < ( far ? 2 : 5 ); ++j )
            {
                const float a = Tau * j / ( far ? 2 : 5 );
                mb.tube( Vector3{ x, 0.3f, at - 0.55f },
                         Vector3{ x + 0.48f * k * std::cos( a ), 0.08f, at - 0.55f + 0.48f * k * std::sin( a ) }, 0.02f, 3,
                         Silver );
            }
        }
        break;
    case ImplementE::BALER:
        buildRounded( mb, at - 1.85f * k, at - 0.2f, 0.6f, 1.75f, 1.95f, 0.75f * k, 0.75f * k, job.m_paint, far );
        mb.box( Vector3{ 0.0f, 0.45f, at - 0.15f }, Vector3{ 0.85f * k, 0.1f, 0.18f }, Steel );
        axle( job, 0.95f * k, 0.45f, at - 1.0f, 0.24f, pale );
        // The bale coming out at the back.
        mb.tube( Vector3{ -0.55f * k, 0.62f, at - 2.55f * k }, Vector3{ 0.55f * k, 0.62f, at - 2.55f * k }, 0.6f * k,
                 far ? 8 : 12, Straw, {}, true );
        break;
    case ImplementE::LIFTER:
        buildRounded( mb, at - 1.8f, at - 0.4f, 0.6f, 1.12f, 1.05f, 0.75f * k, 0.75f * k, job.m_paint, far );
        mb.quad( Vector3{ -0.7f * k, 0.6f, at - 1.7f }, Vector3{ -0.7f * k, 0.05f, at }, Vector3{ 0.7f * k, 0.05f, at },
                 Vector3{ 0.7f * k, 0.6f, at - 1.7f }, Steel );
        axle( job, 0.92f * k, 0.4f, at - 1.1f, 0.22f, pale );
        for ( int i = 0; i < ( far ? 1 : 6 ); ++i )
            mb.box( Vector3{ ( -0.45f + 0.18f * i ) * k, 1.16f, at - 0.6f - 0.18f * ( i % 3 ) }, Vector3{ 0.11f, 0.08f, 0.13f },
                    Color{ 190, 150, 100, 255 } );
        break;
    default: break;
    }
}

/**
 * @brief A combine harvester, large or for rice. Its reel is left out where it is drawn turning (workReel()).
 * @param[in,out] job    the build
 * @param[in]     small  the small one on tracks
 * @param[in]     reel   with its reel
 */
void combine( Job &job, bool small, bool reel )
{
    MeshBuilder &mb = job.m_mb;
    const bool   far = job.m_far;
    const float  k = small ? 0.55f : 1.0f;
    const float  half = small ? 1.1f : 3.2f;   // of the header
    // The body with its rounded back, the grain tank flaring over it.
    buildRounded( mb, -3.4f * k, 0.9f * k, 1.15f * k + 0.1f, 2.5f * k + 0.15f, 3.0f * k + 0.15f, 1.0f * k, 1.25f * k,
                  job.m_paint, far );
    mb.taperedBox( Vector3{ 0.0f, 2.85f * k + 0.15f, -0.8f * k }, Vector2{ 0.95f * k, 0.95f * k },
                   Vector3{ 0.0f, 3.4f * k + 0.15f, -0.8f * k }, Vector2{ 1.3f * k, 1.35f * k }, job.m_paint );
    if ( !far )
        buildRounded( mb, -1.9f * k, 0.3f * k, 3.4f * k + 0.15f, 3.62f * k + 0.15f, 3.62f * k + 0.15f, 1.15f * k, 1.15f * k,
                      Straw, far );
    if ( small )
    {
        for ( float side : { -1.0f, 1.0f } )
            buildRounded( mb, -1.5f, 0.95f, 0.02f, 0.46f, 0.46f, 0.0f, 0.0f, Black, far ),
                mb.box( Vector3{ side * 0.62f, 0.24f, -0.3f }, Vector3{ 0.2f, 0.23f, 1.25f }, Black );
        if ( !far ) worker( job, ActE::SIT, Vector3{ 0.45f, 0.75f, 0.55f }, 61, 0.55f );
    }
    else
    {
        axle( job, 1.5f, 0.95f, 0.45f, 0.55f, Trim );
        axle( job, 1.2f, 0.58f, -2.6f, 0.36f, Trim );
        if ( !far )
            for ( float side : { -1.0f, 1.0f } )
                buildArch( mb, Vector3{ side * 1.5f, 0.95f, 0.45f }, 1.08f, 0.3f, job.m_paint, far );
        mb.tube( Vector3{ -1.3f, 2.9f, -0.2f }, Vector3{ -1.55f, 3.35f, -3.1f }, 0.17f, far ? 4 : 8, job.m_paint );
    }
    // The glazed cab, its panes leaning out towards the top.
    const float cz = small ? 0.6f : 1.55f, cy = small ? 1.45f : 1.75f, ch = small ? 0.0f : 1.4f;
    if ( !small ) buildCab( mb, cy, cz, Vector2{ 0.78f, 0.62f }, ch, Trim, far );
    // The header: its curved trough, the back wall, the pointed dividers, the feeder.
    const float z = small ? 1.45f : 3.0f, y = small ? 0.3f : 0.45f;
    mb.box( Vector3{ 0.0f, y, z }, Vector3{ half, 0.1f * k + 0.04f, 0.45f * k + 0.05f }, job.m_paint );
    mb.quad( Vector3{ -half, y, z - 0.5f * k }, Vector3{ half, y, z - 0.5f * k }, Vector3{ half, y + 0.65f * k, z - 0.35f * k },
             Vector3{ -half, y + 0.65f * k, z - 0.35f * k }, job.m_paint );
    for ( float side : { -1.0f, 1.0f } )
        if ( !far )
            mb.tube( Vector3{ side * half, y, z - 0.3f * k }, Vector3{ side * half, y - 0.1f, z + 0.85f * k }, 0.09f * k, 5,
                     job.m_paint );
    if ( !far ) mb.tube( Vector3{ 0.0f, y + 0.1f, z - 0.4f * k }, Vector3{ 0.0f, 1.5f * k, 0.9f * k }, 0.3f * k, 7, Steel );
    if ( reel )
    {
        WorkReel r = workReel( small ? MachineE::RICE_COMBINE : MachineE::COMBINE );
        MeshBuilder one;
        buildReel( one, r.m_radius, r.m_half, far );
        mb.append( one, r.m_at, 0.0f, 1.0f );
    }
    // A little chaff, low behind.
    for ( int i = 0; !far && i < 10; ++i )
    {
        const uint64_t h = hash64( 977u + static_cast<uint64_t>( i ) );
        const float    x = ( hashFloat( h, 1 ) - 0.5f ) * 1.8f * k, back = hashFloat( h, 2 ) * 2.2f,
                    up = 0.05f + hashFloat( h, 3 ) * 0.7f;
        mb.box( Vector3{ x, up * k, -3.6f * k - back }, Vector3{ 0.05f, 0.03f, 0.05f }, Straw );
    }
}

/**
 * @brief The tall harvesters of one row: grapes (straddling it), cotton and cane.
 * @param[in,out] job      the build
 * @param[in]     machine  which
 */
void rowHarvester( Job &job, MachineE machine )
{
    MeshBuilder &mb = job.m_mb;
    const bool   far = job.m_far, grape = machine == MachineE::GRAPE, cotton = machine == MachineE::COTTON;
    if ( grape )
    {
        for ( float side : { -1.0f, 1.0f } )
        {
            for ( float z : { -1.4f, 1.3f } )
            {
                buildWheelDisc( mb, Vector3{ side * 1.05f, 0.55f, z }, 0.55f, 0.3f, Trim, far );
                mb.tube( Vector3{ side * 1.02f, 0.7f, z }, Vector3{ side * 0.95f, 2.3f, z * 0.8f }, 0.1f, far ? 3 : 6,
                         job.m_paint );
            }
            if ( !far ) mb.box( Vector3{ side * 0.85f, 1.5f, -0.1f }, Vector3{ 0.14f, 0.55f, 1.2f }, job.m_paint );
        }
        buildRounded( mb, -2.0f, 1.4f, 2.2f, 2.9f, 3.05f, 1.15f, 1.0f, job.m_paint, far );
    }
    else
    {
        axle( job, 1.2f, 0.85f, 0.7f, 0.45f, Trim );
        axle( job, 0.95f, 0.5f, -1.9f, 0.3f, Trim );
        for ( float side : { -1.0f, 1.0f } ) buildArch( mb, Vector3{ side * 1.2f, 0.85f, 0.7f }, 0.96f, 0.25f, job.m_paint, far );
        buildRounded( mb, -2.6f, 1.6f, 1.05f, 1.85f, 1.75f, 0.85f, 0.7f, job.m_paint, far );
        if ( cotton )
        {
            mb.taperedBox( Vector3{ 0.0f, 1.9f, -1.3f }, Vector2{ 0.85f, 1.0f }, Vector3{ 0.0f, 3.4f, -1.3f },
                           Vector2{ 1.35f, 1.5f }, job.m_paint );
            buildRounded( mb, -2.7f, 0.1f, 3.4f, 3.85f, 3.85f, 1.2f, 1.2f, Color{ 244, 244, 238, 255 }, far );
            if ( far ) mb.box( Vector3{ 0.0f, 0.7f, 2.0f }, Vector3{ 1.8f, 0.55f, 0.3f }, job.m_paint );
            for ( int i = 0; !far && i < 4; ++i )
                mb.cylinder( Vector3{ -1.5f + 1.0f * i, 0.15f, 2.0f }, 0.3f, 0.12f, 1.15f, 8, job.m_paint );
        }
        else
        {
            if ( far ) mb.box( Vector3{ 0.0f, 0.95f, 2.3f }, Vector3{ 0.95f, 0.85f, 0.12f }, Silver );
            for ( float side : { -1.0f, 1.0f } )
                if ( !far ) mb.cylinder( Vector3{ side * 0.8f, 0.1f, 2.3f }, 0.3f, 0.05f, 1.9f, 8, Silver );
            mb.tube( Vector3{ 0.0f, 1.8f, -2.4f }, Vector3{ 0.3f, 3.7f, -2.6f }, 0.22f, far ? 4 : 8, job.m_paint );
            mb.tube( Vector3{ 0.3f, 3.7f, -2.6f }, Vector3{ 2.6f, 3.4f, -2.6f }, 0.2f, far ? 4 : 8, job.m_paint );
        }
    }
    buildCab( mb, grape ? 2.95f : 1.85f, grape ? 0.85f : 1.05f, Vector2{ 0.6f, 0.55f }, 1.15f, Trim, far );
}

/**
 * @brief The small and special machines.
 * @param[in,out] job      the build
 * @param[in]     machine  which
 */
void special( Job &job, MachineE machine )
{
    MeshBuilder &mb = job.m_mb;
    const bool   far = job.m_far;
    const Color  paint = job.m_paint, pale = rimOf( paint );
    switch ( machine )
    {
    case MachineE::STRADDLE:
        // On stilts over the vines: four thin legs, a narrow deck, the driver under a little roof.
        for ( float side : { -1.0f, 1.0f } )
        {
            for ( float z : { -1.0f, 1.0f } )
            {
                buildWheelDisc( mb, Vector3{ side * 0.95f, 0.45f, z }, 0.45f, 0.22f, pale, far );
                mb.tube( Vector3{ side * 0.93f, 0.55f, z }, Vector3{ side * 0.75f, 2.15f, z * 0.75f }, 0.075f, far ? 3 : 6, paint );
            }
            if ( !far ) mb.box( Vector3{ side * 0.74f, 2.2f, 0.0f }, Vector3{ 0.12f, 0.12f, 1.05f }, paint );
        }
        buildRounded( mb, -0.9f, 0.1f, 2.3f, 2.85f, 2.85f, 0.55f, 0.55f, paint, far );
        for ( float x : { -0.42f, 0.42f } )
            mb.tube( Vector3{ x, 2.3f, 0.95f }, Vector3{ x, 3.6f, 0.9f }, 0.03f, 3, Steel );
        buildRounded( mb, 0.25f, 1.15f, 3.55f, 3.68f, 3.66f, 0.55f, 0.55f, Trim, far );
        worker( job, ActE::SIT, Vector3{ 0.0f, 1.95f, 0.6f }, 81, 0.5f );
        break;
    case MachineE::LAVENDER:
        axle( job, 0.95f, 0.62f, -0.9f, 0.34f, pale );
        axle( job, 0.85f, 0.4f, 1.0f, 0.24f, pale );
        buildRounded( mb, -1.8f, 1.2f, 0.85f, 1.85f, 1.45f, 0.7f, 0.55f, paint, far );
        for ( float x : { -0.55f, 0.55f } )   // the two mouths that take the rows
            mb.tube( Vector3{ x, 0.7f, 1.0f }, Vector3{ x, 0.35f, 2.1f }, 0.34f, far ? 5 : 9, paint, {}, false );
        buildRounded( mb, -1.75f, -0.2f, 1.85f, 2.3f, 2.3f, 0.6f, 0.6f, Color{ 128, 104, 178, 255 }, far );
        buildCab( mb, 1.6f, 0.45f, Vector2{ 0.48f, 0.45f }, 0.95f, Trim, far );
        break;
    case MachineE::OLIVE:
    {
        // A shaker: a small tractor-like body, an arm to the trunk, a great upturned umbrella round the tree, nets.
        axle( job, 0.85f, 0.7f, -1.4f, 0.36f, pale );
        axle( job, 0.75f, 0.45f, 0.3f, 0.26f, pale );
        buildRounded( mb, -2.1f, 0.6f, 0.75f, 1.55f, 1.35f, 0.52f, 0.45f, paint, far );
        buildCab( mb, 1.5f, -1.35f, Vector2{ 0.5f, 0.5f }, 0.95f, paint, far );
        mb.tube( Vector3{ 0.0f, 1.0f, 0.5f }, Vector3{ 0.0f, 1.05f, 2.2f }, 0.12f, far ? 4 : 7, Steel );
        const int   n = far ? 7 : 14;
        const Color net{ 214, 206, 168, 255 };
        for ( int i = 1; i < n; ++i )   // open where the arm comes in
        {
            const float a = Tau * i / n - PI * 0.5f, b = Tau * ( i + 1 ) / n - PI * 0.5f;
            const Vector3 c{ 0.0f, 1.1f, 2.7f };
            mb.quad( Vector3{ c.x + 0.45f * std::cos( a ), c.y, c.z + 0.45f * std::sin( a ) },
                     Vector3{ c.x + 0.45f * std::cos( b ), c.y, c.z + 0.45f * std::sin( b ) },
                     Vector3{ c.x + 2.3f * std::cos( b ), 2.1f, c.z + 2.3f * std::sin( b ) },
                     Vector3{ c.x + 2.3f * std::cos( a ), 2.1f, c.z + 2.3f * std::sin( a ) }, net );
        }
        mb.quad( Vector3{ -2.2f, 0.04f, 0.9f }, Vector3{ 2.2f, 0.04f, 0.9f }, Vector3{ 2.2f, 0.04f, 4.6f },
                 Vector3{ -2.2f, 0.04f, 4.6f }, Color{ 120, 128, 110, 255 } );
        worker( job, ActE::SWING, Vector3{ -2.4f, 0.0f, 3.0f }, 82, -1.0f, PI * 0.5f );
        break;
    }
    case MachineE::TELEHANDLER:
        axle( job, 1.0f, 0.62f, -1.1f, 0.4f, pale );
        axle( job, 1.0f, 0.62f, 1.1f, 0.4f, pale );
        buildRounded( mb, -2.0f, 1.6f, 0.75f, 1.55f, 1.35f, 0.72f, 0.72f, paint, far );
        buildCab( mb, 1.4f, -0.1f, Vector2{ 0.42f, 0.55f }, 1.0f, Trim, far );
        // The long arm from the back up over the front, a bale on its fork.
        mb.tube( Vector3{ 0.56f, 1.6f, -1.8f }, Vector3{ 0.5f, 2.95f, 2.6f }, 0.16f, far ? 4 : 6, paint );
        mb.tube( Vector3{ -0.55f, 2.6f, 2.7f }, Vector3{ 0.55f, 2.6f, 2.7f }, 0.08f, 3, Steel );
        mb.tube( Vector3{ -0.65f, 3.15f, 2.75f }, Vector3{ 0.65f, 3.15f, 2.75f }, 0.6f, far ? 8 : 12, Straw, {}, true );
        break;
    case MachineE::QUAD:
        // A quad bike with its dog on the rack, the sheep going before it.
        axle( job, 0.46f, 0.3f, -0.55f, 0.26f, pale );
        axle( job, 0.46f, 0.3f, 0.6f, 0.26f, pale );
        buildRounded( mb, -0.75f, 0.85f, 0.4f, 0.8f, 0.86f, 0.3f, 0.26f, paint, far );
        if ( !far ) mb.tube( Vector3{ -0.3f, 1.1f, 0.4f }, Vector3{ 0.3f, 1.1f, 0.4f }, 0.025f, 3, Steel );
        worker( job, ActE::SIT, Vector3{ 0.0f, 0.4f, 0.0f }, 83, 0.45f );
        beast( job, "dog", Vector3{ 0.0f, 0.85f, -0.75f }, Color{ 40, 36, 34, 255 }, 3, 140 );
        for ( int i = 0; i < 2; ++i )
            beast( job, "sheep", Vector3{ -0.9f + 1.6f * i, 0.0f, 3.3f + 0.9f * ( i % 2 ) }, Color{ 224, 218, 204, 255 }, 11u + i, 170 );
        break;
    case MachineE::RICE_PLANTER:
    {
        axle( job, 0.55f, 0.42f, -0.3f, 0.08f, pale );
        axle( job, 0.5f, 0.36f, 0.85f, 0.08f, pale );
        buildRounded( mb, -0.5f, 1.05f, 0.55f, 0.95f, 0.85f, 0.3f, 0.26f, paint, far );
        worker( job, ActE::SIT, Vector3{ 0.0f, 0.45f, -0.25f }, 84, 0.55f );
        // The sloping trays of seedlings behind, and the green rows left.
        mb.quad( Vector3{ -0.95f, 1.15f, -0.75f }, Vector3{ 0.95f, 1.15f, -0.75f }, Vector3{ 0.95f, 0.45f, -1.35f },
                 Vector3{ -0.95f, 0.45f, -1.35f }, Color{ 96, 154, 62, 255 } );
        mb.box( Vector3{ 0.0f, 0.4f, -1.4f }, Vector3{ 1.0f, 0.06f, 0.08f }, Steel );
        for ( int i = 0; !far && i < 6; ++i )
            for ( int j = 0; j < 3; ++j )
                mb.box( Vector3{ -0.75f + 0.3f * i, 0.08f, -1.8f - 0.5f * j }, Vector3{ 0.035f, 0.08f, 0.035f }, Leaf );
        break;
    }
    case MachineE::THREE_WHEELER:
        buildWheelDisc( mb, Vector3{ 0.001f, 0.34f, 1.6f }, 0.34f, 0.16f, pale, far );
        axle( job, 0.72f, 0.4f, -0.9f, 0.22f, pale );
        buildRounded( mb, 0.45f, 1.55f, 0.65f, 1.95f, 1.55f, 0.6f, 0.42f, paint, far );
        mb.box( Vector3{ 0.0f, 1.45f, 1.45f }, Vector3{ 0.36f, 0.24f, 0.06f }, Glazed );
        mb.box( Vector3{ 0.0f, 0.75f, -0.8f }, Vector3{ 0.82f, 0.07f, 1.15f }, Steel );
        for ( float side : { -1.0f, 1.0f } ) mb.box( Vector3{ side * 0.82f, 1.0f, -0.8f }, Vector3{ 0.04f, 0.22f, 1.15f }, paint );
        buildRounded( mb, -1.85f, 0.25f, 0.85f, 1.5f, 1.5f, 0.76f, 0.76f, Straw, far );
        break;
    case MachineE::REEL:
        // A great hose drum on two wheels, and out along the row the gun throwing its long jet.
        axle( job, 0.95f, 0.45f, -2.2f, 0.2f, pale );
        mb.tube( Vector3{ -0.55f, 1.45f, -2.2f }, Vector3{ 0.55f, 1.45f, -2.2f }, 1.25f, far ? 8 : 14, Black, {}, true );
        mb.tube( Vector3{ -0.62f, 1.45f, -2.2f }, Vector3{ 0.62f, 1.45f, -2.2f }, 0.3f, far ? 5 : 8, paint, {}, true );
        mb.tube( Vector3{ 0.0f, 0.25f, -1.3f }, Vector3{ 0.0f, 0.12f, 2.4f }, 0.07f, 3, Black );
        mb.tube( Vector3{ 0.0f, 0.1f, 2.6f }, Vector3{ 0.0f, 1.5f, 2.6f }, 0.07f, far ? 3 : 5, Silver );
        for ( int i = 1; i <= ( far ? 5 : 12 ); ++i )
        {
            const float t = static_cast<float>( i ) / ( far ? 5 : 12 );
            mb.box( Vector3{ 0.0f, 1.6f + 5.2f * t * ( 1.0f - t ) - 1.2f * t * t, 2.7f + 7.0f * t },
                    Vector3{ 0.03f + 0.14f * t, 0.03f + 0.08f * t, 0.22f }, Color{ 226, 240, 246, 255 }, Mat{ 0.25f, 0.6f } );
        }
        break;
    case MachineE::THRESHER:
        // Standing still: the drum in its box with the hopper and the chute, a heap of chaff, people feeding it.
        axle( job, 0.8f, 0.34f, -0.6f, 0.16f, pale );
        buildRounded( mb, -1.3f, 0.7f, 0.55f, 1.75f, 1.55f, 0.6f, 0.6f, paint, far );
        mb.taperedBox( Vector3{ 0.0f, 1.65f, 0.2f }, Vector2{ 0.25f, 0.3f }, Vector3{ 0.0f, 2.25f, 0.45f },
                       Vector2{ 0.6f, 0.55f }, paint );
        mb.tube( Vector3{ 0.0f, 1.6f, -1.2f }, Vector3{ 0.0f, 2.5f, -2.6f }, 0.24f, far ? 4 : 8, Silver );
        mb.cylinder( Vector3{ 0.0f, 0.0f, -3.9f }, 1.5f, 0.1f, 1.4f, far ? 8 : 12, Straw );
        worker( job, ActE::HOLD, Vector3{ 0.0f, 0.0f, 1.3f }, 85, -1.0f, PI );
        worker( job, ActE::BEND, Vector3{ 1.4f, 0.0f, 0.3f }, 86, -1.0f, -PI * 0.5f );
        break;
    case MachineE::DUSTER:
        // A yellow monoplane, low over the crop.
        buildRounded( mb, -3.2f, 2.2f, 1.0f, 1.45f, 1.95f, 0.2f, 0.55f, Color{ 236, 196, 48, 255 }, far );
        mb.box( Vector3{ 0.0f, 1.25f, 0.7f }, Vector3{ 5.6f, 0.06f, 0.75f }, Color{ 236, 196, 48, 255 } );
        mb.box( Vector3{ 0.0f, 1.42f, -2.9f }, Vector3{ 1.8f, 0.04f, 0.4f }, Color{ 236, 196, 48, 255 } );
        mb.taperedBox( Vector3{ 0.0f, 1.45f, -2.9f }, Vector2{ 0.04f, 0.45f }, Vector3{ 0.0f, 2.45f, -3.1f },
                       Vector2{ 0.04f, 0.2f }, Trim );
        mb.taperedBox( Vector3{ 0.0f, 1.9f, 0.5f }, Vector2{ 0.35f, 0.6f }, Vector3{ 0.0f, 2.3f, 0.4f }, Vector2{ 0.25f, 0.35f },
                       Glazed );
        mb.box( Vector3{ 0.0f, 1.55f, 2.3f }, Vector3{ 0.07f, 1.0f, 0.03f }, Steel );
        for ( float side : { -1.0f, 1.0f } )
            mb.tube( Vector3{ side * 0.45f, 1.05f, 0.9f }, Vector3{ side * 0.95f, 0.3f, 1.0f }, 0.05f, 3, Steel );
        axle( job, 0.98f, 0.28f, 1.0f, 0.14f, Trim );
        break;
    case MachineE::DRONE:
        buildRounded( mb, -0.45f, 0.45f, 0.35f, 0.75f, 0.7f, 0.32f, 0.3f, paint, far );
        for ( float x : { -1.0f, 1.0f } )
            for ( float z : { -1.0f, 1.0f } )
            {
                mb.tube( Vector3{ 0.0f, 0.65f, 0.0f }, Vector3{ x, 0.75f, z }, 0.04f, 3, Black );
                mb.cylinder( Vector3{ x, 0.76f, z }, 0.55f, 0.55f, 0.015f, far ? 8 : 12, Color{ 120, 128, 136, 255 } );
            }
        mb.tube( Vector3{ -0.45f, 0.05f, 0.0f }, Vector3{ 0.45f, 0.05f, 0.0f }, 0.03f, 3, Black );
        break;
    case MachineE::IRON_BUFFALO:
        // The two driving wheels far in front, long steering bars back to the driver on a flat cart.
        axle( job, 0.42f, 0.4f, 1.6f, 0.16f, pale );
        buildRounded( mb, 1.55f, 2.25f, 0.5f, 0.98f, 0.84f, 0.22f, 0.18f, paint, far );
        for ( float side : { -1.0f, 1.0f } )
            mb.tube( Vector3{ side * 0.12f, 0.75f, 1.55f }, Vector3{ side * 0.45f, 1.25f, 0.05f }, 0.03f, far ? 3 : 4, Steel );
        axle( job, 0.85f, 0.42f, -1.2f, 0.16f, pale );
        mb.tube( Vector3{ 0.0f, 0.55f, 1.5f }, Vector3{ 0.0f, 0.75f, -0.1f }, 0.06f, 3, Steel );
        mb.box( Vector3{ 0.0f, 0.78f, -1.1f }, Vector3{ 0.75f, 0.07f, 1.15f }, Wood );
        for ( float side : { -1.0f, 1.0f } ) mb.box( Vector3{ side * 0.74f, 1.02f, -1.1f }, Vector3{ 0.04f, 0.2f, 1.15f }, paint );
        buildRounded( mb, -2.1f, -0.6f, 0.85f, 1.4f, 1.4f, 0.65f, 0.65f, Color{ 214, 208, 186, 255 }, far );
        worker( job, ActE::SIT, Vector3{ 0.0f, 0.65f, -0.15f }, 87, 0.3f );
        break;
    default: break;
    }
}

/**
 * @brief A plough behind a beast, its handle in somebody's hands.
 * @param[in,out] job    the build
 * @param[in]     yoke   where the beam meets the harness
 * @param[in]     wheel  a plough on two little wheels
 */
void plough( Job &job, Vector3 yoke, bool wheel )
{
    MeshBuilder &mb = job.m_mb;
    mb.tube( yoke, Vector3{ 0.0f, 0.35f, -0.55f }, 0.05f, job.m_far ? 3 : 4, Wood );
    mb.tri( Vector3{ 0.0f, 0.4f, -0.5f }, Vector3{ 0.14f, 0.0f, -0.7f }, Vector3{ -0.14f, 0.0f, -0.7f }, Steel );
    mb.tube( Vector3{ 0.0f, 0.3f, -0.6f }, Vector3{ 0.0f, 0.95f, -0.95f }, 0.035f, 3, Wood );
    if ( wheel && !job.m_far ) axle( job, 0.34f, 0.28f, -0.1f, 0.06f, Silver );
    worker( job, ActE::PUSH, Vector3{ 0.0f, 0.0f, -1.35f }, 64 );
}

/**
 * @brief The beasts and the people.
 * @param[in,out] job      the build
 * @param[in]     machine  which
 */
void onFoot( Job &job, MachineE machine )
{
    MeshBuilder &mb = job.m_mb;
    const bool   far = job.m_far;
    const Color  brown{ 150, 110, 76, 255 }, dark{ 72, 68, 70, 255 }, grey{ 128, 116, 104, 255 };
    auto         pair = [&]( const char *kind, Color coat )
    {
        for ( float side : { -1.0f, 1.0f } ) beast( job, kind, Vector3{ side * 0.55f, 0.0f, 1.3f }, coat, side > 0 ? 3 : 4 );
        mb.tube( Vector3{ -0.9f, 1.22f, 1.85f }, Vector3{ 0.9f, 1.22f, 1.85f }, 0.06f, far ? 3 : 4, Wood );
    };
    // A cart behind a beast: its bed, sides, two tall wheels and what it carries.
    auto cart = [&]( float z, Color sides, Color load, float heap, float wide )
    {
        mb.box( Vector3{ 0.0f, 0.78f, z }, Vector3{ wide, 0.06f, 1.05f }, Wood );
        for ( float side : { -1.0f, 1.0f } )
        {
            mb.box( Vector3{ side * wide, 1.0f, z }, Vector3{ 0.04f, 0.2f, 1.05f }, sides );
            mb.tube( Vector3{ side * 0.4f, 0.8f, z + 0.9f }, Vector3{ side * 0.34f, 0.9f, z + 2.6f }, 0.035f, 3, Wood );
        }
        axle( job, wide + 0.14f, 0.6f, z - 0.1f, 0.1f, Wood );
        buildRounded( mb, z - 1.3f, z + 0.9f, 0.85f, 0.85f + heap, 0.85f + heap, wide + 0.06f, wide * 0.8f, load, far );
        worker( job, ActE::SIT, Vector3{ 0.0f, 0.35f + ( heap > 0.9f ? heap - 0.9f : 0.0f ), z + 0.75f }, 66, 0.48f );
    };
    // People in a row, a little out of line, each with a tool.
    auto row = [&]( int n, ActE act, uint64_t key, float apart, auto &&tool )
    {
        for ( int i = 0; i < n; ++i )
        {
            const float x = ( static_cast<float>( i ) - 0.5f * ( n - 1 ) ) * apart, z = ( i % 2 ) * 0.7f;
            worker( job, act, Vector3{ x, 0.0f, z }, key + static_cast<uint64_t>( i ) );
            tool( x, z, i );
        }
    };
    switch ( machine )
    {
    case MachineE::OX_PLOUGH:
        pair( "ox", brown );
        plough( job, Vector3{ 0.0f, 1.2f, 1.85f }, false );
        break;
    case MachineE::YAK_PLOUGH:
        pair( "yak", Color{ 46, 40, 38, 255 } );
        plough( job, Vector3{ 0.0f, 1.2f, 1.85f }, false );
        break;
    case MachineE::BUFFALO:
        beast( job, "buffalo", Vector3{ 0.0f, 0.0f, 1.1f }, dark, 5 );
        for ( float side : { -1.0f, 1.0f } )
            mb.tube( Vector3{ side * 0.4f, 1.05f, 1.4f }, Vector3{ side * 0.5f, 0.2f, -0.6f }, 0.035f, 3, Wood );
        mb.box( Vector3{ 0.0f, 0.18f, -0.65f }, Vector3{ 0.75f, 0.06f, 0.08f }, Wood );
        worker( job, ActE::PUSH, Vector3{ 0.0f, 0.0f, -1.2f }, 65 );
        break;
    case MachineE::HORSE_PLOUGH:
        beast( job, "horse", Vector3{ 0.0f, 0.0f, 1.3f }, Color{ 110, 70, 44, 255 }, 7 );
        plough( job, Vector3{ 0.0f, 1.1f, 1.0f }, false );
        break;
    case MachineE::HORSE_TEAM:
        for ( int i = 0; i < 4; ++i )
            beast( job, "horse", Vector3{ -1.35f + 0.9f * i, 0.0f, 1.6f }, i % 2 ? Color{ 110, 70, 44, 255 } : dark, 20u + i );
        mb.tube( Vector3{ -1.6f, 0.9f, 0.45f }, Vector3{ 1.6f, 0.9f, 0.45f }, 0.04f, 3, Wood );
        plough( job, Vector3{ 0.0f, 0.9f, 0.45f }, true );
        break;
    case MachineE::MULE:
        beast( job, "mule", Vector3{ 0.0f, 0.0f, 1.3f }, grey, 8 );
        plough( job, Vector3{ 0.0f, 1.0f, 1.0f }, false );
        break;
    case MachineE::CAMEL:
        beast( job, "camel", Vector3{ 0.0f, 0.0f, 1.6f }, Color{ 190, 150, 100, 255 }, 9 );
        plough( job, Vector3{ 0.0f, 1.45f, 1.3f }, false );
        break;
    case MachineE::DONKEY_CART:
        beast( job, "donkey", Vector3{ 0.0f, 0.0f, 1.45f }, grey, 6 );
        cart( -0.7f, job.m_paint, Straw, 0.6f, 0.75f );
        break;
    case MachineE::HAY_WAGON:
        beast( job, "horse", Vector3{ 0.0f, 0.0f, 2.3f }, Color{ 110, 70, 44, 255 }, 12 );
        cart( 0.0f, Wood, Color{ 190, 176, 100, 255 }, 1.6f, 0.85f );
        axle( job, 0.9f, 0.42f, -1.0f, 0.1f, Wood );
        break;
    case MachineE::CANE_CART:
        pair( "ox", Color{ 200, 196, 186, 255 } );
        cart( -0.6f, job.m_paint, Cane, 1.25f, 0.9f );
        break;
    case MachineE::FOOT_PLOUGH:
        row( 3, ActE::PUSH, 90, 1.0f,
             [&]( float x, float z, int )
             {
                 mb.tube( Vector3{ x, 0.02f, z + 0.75f }, Vector3{ x, 1.35f, z + 0.3f }, 0.03f, 3, Wood );
                 mb.box( Vector3{ x, 0.3f, z + 0.66f }, Vector3{ 0.14f, 0.025f, 0.04f }, Wood );
                 mb.box( Vector3{ x, 0.05f, z + 1.0f }, Vector3{ 0.3f, 0.05f, 0.18f }, Earth );
             } );
        break;
    case MachineE::HOEING:
        row( 4, ActE::STOOP, 95, 1.2f,
             [&]( float x, float z, int i )
             {
                 const float up = i % 2 ? 0.55f : 0.05f;
                 mb.tube( Vector3{ x, 1.0f, z + 0.3f }, Vector3{ x, up, z + 0.95f }, 0.025f, 3, Wood );
                 mb.box( Vector3{ x, up, z + 0.98f }, Vector3{ 0.11f, 0.03f, 0.08f }, Steel );
             } );
        break;
    case MachineE::PICKERS:
        row( 3, ActE::HOLD, 100, 1.7f,
             [&]( float x, float z, int )
             {
                 mb.cylinder( Vector3{ x + 0.55f, 0.0f, z + 0.2f }, 0.22f, 0.3f, 0.45f, far ? 5 : 8,
                              Color{ 176, 134, 82, 255 } );
                 mb.cylinder( Vector3{ x + 0.55f, 0.45f, z + 0.2f }, 0.27f, 0.06f, 0.14f, far ? 4 : 7, job.m_paint );
                 if ( far ) return;
                 mb.blob( Vector3{ x, 0.65f, z + 0.85f }, Vector3{ 0.36f, 0.62f, 0.36f }, Leaf, static_cast<unsigned>( x * 7 ) + 5u,
                          0.3f );
             } );
        break;
    case MachineE::SCYTHERS:
        row( 3, ActE::SWING, 110, 2.2f,
             [&]( float x, float z, int i )
             {
                 if ( i == 2 )
                 {   // The third rakes by hand.
                     mb.tube( Vector3{ x, 1.0f, z + 0.3f }, Vector3{ x, 0.1f, z + 1.3f }, 0.022f, 3, Wood );
                     mb.box( Vector3{ x, 0.1f, z + 1.3f }, Vector3{ 0.32f, 0.03f, 0.03f }, Wood );
                     return;
                 }
                 mb.tube( Vector3{ x, 1.15f, z + 0.25f }, Vector3{ x + 0.35f, 0.15f, z + 0.85f }, 0.025f, 3, Wood );
                 mb.tri( Vector3{ x + 0.35f, 0.18f, z + 0.85f }, Vector3{ x - 0.45f, 0.08f, z + 1.15f },
                         Vector3{ x + 0.3f, 0.1f, z + 0.98f }, Silver );
                 mb.box( Vector3{ x - 0.7f, 0.08f, z + 0.3f }, Vector3{ 0.18f, 0.08f, 0.6f }, Color{ 150, 160, 80, 255 } );
             } );
        break;
    case MachineE::PLANTERS:
    case MachineE::REAPERS:
    {
        const bool reap = machine == MachineE::REAPERS;
        row( far ? 2 : 3, ActE::BEND, reap ? 80 : 70, far ? 1.6f : 1.15f,
             [&]( float x, float z, int )
             {
                 for ( int j = 1; !far && j <= 3; ++j )
                     if ( reap )
                         mb.cylinder( Vector3{ x + 0.35f, 0.0f, z - 1.3f * j }, 0.18f, 0.07f, 0.55f, 5, Straw );
                     else
                         mb.box( Vector3{ x, 0.09f, z - 0.55f * j }, Vector3{ 0.04f, 0.09f, 0.04f }, Leaf );
             } );
        break;
    }
    default: break;
    }
}

}   // namespace

WorkReel workReel( MachineE machine )
{
    if ( machine == MachineE::RICE_COMBINE ) return { Vector3{ 0.0f, 0.7f, 1.6f }, 0.28f, 1.05f };
    if ( machine == MachineE::COMBINE ) return { Vector3{ 0.0f, 1.2f, 3.25f }, 0.55f, 3.12f };
    return {};
}

void buildReel( MeshBuilder &mb, float radius, float half, bool far )
{
    const int bars = far ? 2 : 6;
    for ( int i = 0; i < bars; ++i )
    {
        const float a = Tau * i / bars + 0.4f;
        mb.box( Vector3{ 0.0f, radius * std::sin( a ), radius * std::cos( a ) }, Vector3{ half, 0.035f, 0.035f }, Trim );
    }
    // Its two ends: stars of spokes.
    for ( float side : { -1.0f, 1.0f } )
        for ( int i = 0; i < ( far ? 0 : 6 ); ++i )
        {
            const float a = Tau * i / 6 + 0.4f;
            mb.tube( Vector3{ side * half, 0.0f, 0.0f }, Vector3{ side * half, radius * std::sin( a ), radius * std::cos( a ) },
                     0.03f, 3, Steel );
        }
}

void buildMachine( MeshBuilder &mb, MachineE machine, ImplementE implement, Color paint, bool far, TractorE form,
                   const char *country, bool reel )
{
    MeshBuilder one;
    Job         job{ one, paint, far, country };
    bool        round = true;   // put round its middle: the path is driven by it
    switch ( machine )
    {
    case MachineE::TRACTOR:
    case MachineE::OLD_TRACTOR:
    case MachineE::WALKER:
    {
        if ( machine == MachineE::WALKER ) form = TractorE::WALKING;
        const bool small = form != TractorE::LARGE && form != TractorE::PRAIRIE && form != TractorE::BOXY &&
                           form != TractorE::CRAWLER;
        buildTractor( one, form, paint, far ? CarDetailE::FAR : CarDetailE::NEAR, true, 51 );
        implementModel( job, implement, tractorHitch( form ), small );
        break;
    }
    case MachineE::COMBINE:
    case MachineE::RICE_COMBINE:
        combine( job, machine == MachineE::RICE_COMBINE, reel );
        round = false;   // its reel is drawn by the same points
        break;
    case MachineE::GRAPE:
    case MachineE::COTTON:
    case MachineE::CANE: rowHarvester( job, machine ); break;
    default:
        if ( machine >= MachineE::OX_PLOUGH )
            onFoot( job, machine );
        else
            special( job, machine );
        break;
    }
    Vector3 lo{}, hi{};
    if ( !one.bounds( lo, hi ) ) return;
    mb.append( one, Vector3{ 0.0f, 0.0f, round ? -0.5f * ( lo.z + hi.z ) : 0.0f }, 0.0f, 1.0f );
}

float workEarthFrom( MachineE machine, ImplementE implement )
{
    if ( implement == ImplementE::PLOUGH ) return machine == MachineE::TRACTOR ? 2.6f : 1.8f;
    if ( implement == ImplementE::HARROW || implement == ImplementE::LIFTER ) return 2.6f;
    if ( machine >= MachineE::OX_PLOUGH && machine <= MachineE::CAMEL && machine != MachineE::DONKEY_CART ) return 1.2f;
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

}   // namespace sunstreak
