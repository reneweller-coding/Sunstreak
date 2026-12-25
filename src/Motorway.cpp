/**
 * @file Motorway.cpp
 * @brief What stands beside and over a motorway. It runs along whole stages: few triangles.
 * @author Rene Weller
 */
#include "Motorway.h"

#include "Everyday.h"
#include "Local.h"
#include "MathUtil.h"
#include "Rng.h"
#include "Spectacle.h"
#include "Train.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>

namespace sunstreak
{

namespace
{

constexpr float  MotorwayGantries = 900.0f;   ///< m between a motorway's sign gantries, where its place names none
constexpr int    WallShortest = 30;           ///< segments of the shortest stretch of barrier (150 m)
constexpr int    WallLongest = 140;           ///< and of the longest (700 m)
constexpr long   ExitCell = 800;              ///< one exit in every so many segments (4 km)
constexpr long   ExitSign = 60;               ///< segments before an exit its first sign stands (300 m)
constexpr long   CutCell = 160;               ///< a cutting or a bank at most once in so many segments
constexpr long   MarkerEvery = 100;           ///< segments between distance markers (500 m)
constexpr long   PhoneEvery = 400;            ///< and between emergency telephones (2 km)
constexpr float  SlipWidth = 3.5f;            ///< a slip road's lane

constexpr Color Concrete = { 186, 183, 174, 255 };   ///< slabs, abutments and pillars
constexpr Color Steel = { 150, 154, 162, 255 };   ///< rails and posts
constexpr Color White = { 236, 240, 246, 255 };   ///< lines, and snow lying
constexpr Color Timber = { 148, 106, 70, 255 };   ///< boards
constexpr Color Brick = { 164, 92, 70, 255 };   ///< a brick barrier
constexpr Color Earth = { 104, 126, 62, 255 };   ///< the grass of banks and ramps
constexpr Color Leaf = { 62, 108, 50, 255 };   ///< bushes and ivy
constexpr Color Asphalt = { 82, 82, 86, 255 };   ///< a slip road and a road over a bridge

/**
 * @brief The place a segment's motorway takes its furniture from.
 * @param[in] seg  the segment
 * @return it
 */
const BiomeDef &placeOf( const Segment &seg )
{
    return biomeDef( static_cast<BiomeE>( seg.m_blend < 0.5f ? seg.m_biome : seg.m_biomeTo ) );
}

/**
 * @brief Whether a country is one of a list.
 * @param[in] country  its name (may be nullptr)
 * @param[in] list     the names, ended by nullptr
 * @return true if so
 */
bool isOneOf( const char *country, const char *const *list )
{
    for ( ; country && *list; ++list )
        if ( std::strcmp( country, *list ) == 0 ) return true;
    return false;
}

/**
 * @brief Whether a motorway runs here in two whole carriageways on open ground (no tunnel, bridge or fork).
 * @param[in] seg  the segment
 * @return true if so
 */
bool openMotorway( const Segment &seg )
{
    return seg.motorway() && seg.m_wide >= 0.999f && !( seg.m_flags & ( SEG_TUNNEL | SEG_BRIDGE | SEG_FORK ) ) &&
           seg.m_gallery == 0 && seg.m_runway == 0.0f;
}

/**
 * @brief Whether a sign, a camera or a toll plaza by the road takes a segment's sides.
 * @param[in] track  the road
 * @param[in] j      the segment
 * @param[in] reach  segments to either side of it that count
 * @return true if so
 */
bool roadsideTaken( const Track &track, long j, long reach )
{
    const double s = static_cast<double>( j ) * SegmentLength;
    const int    stage = track.stageAt( s );
    if ( std::abs( j - track.stageSegment( stage ) - limitSignSegment( track, stage ) ) <= reach ) return true;
    double cs = 0.0;
    int    limit = 0;
    bool   mph = false;
    if ( stageCamera( track, stage, cs, limit, mph ) &&
         ( std::abs( j - static_cast<long>( cs / SegmentLength ) ) <= reach ||
           std::abs( j - static_cast<long>( ( cs - LimitAt ) / SegmentLength ) ) <= reach ) )
        return true;
    // (A plaza stands within the first 2 km of its stage; asking for one further on would look back for nothing.)
    double ts = 0.0;
    return s - track.stageStart( stage ) < TollAt + 900.0 && stageToll( track, stage, ts ) &&
           std::abs( j - static_cast<long>( ts / SegmentLength ) ) <= reach + 8;
}

/**
 * @brief Whether a railway or a viaduct runs beside a point of the road on a side.
 * @param[in] track  the road
 * @param[in] s      the distance
 * @param[in] side   -1 left, 1 right (0: either)
 * @return true if so
 */
bool railwayBeside( const Track &track, double s, float side )
{
    const int    stage = track.stageAt( s );
    TrainStretch train;
    if ( stageTrain( track, stage, train ) && ( side == 0.0f || train.m_side == side ) && s > train.m_from - 400.0 &&
         s < train.m_to + 400.0 )
        return true;
    RailStretch line;
    return stageRail( track, stage, line ) && ( side == 0.0f || line.m_side == side ) && s > line.m_from - 100.0 &&
           s < line.m_to + 100.0;
}

/**
 * @brief Whether a sign gantry stands at a segment.
 * @param[in] track  the road
 * @param[in] j      the segment
 * @return true if so
 */
bool gantryAt( const Track &track, long j )
{
    const long k = gantryEvery( track, j );
    return k > 0 && j % k == k / 3;
}

/**
 * @brief Whether a noise barrier could stand at a segment's side, leaving the stretches aside.
 * @param[in] track  the road
 * @param[in] j      the segment
 * @param[in] side   -1 left, 1 right
 * @return true if nothing is in its way
 */
bool wallRoom( const Track &track, long j, float side )
{
    const Segment &seg = track.segment( j );
    if ( !seg.motorway() || seg.m_wide < 0.999f || ( seg.m_flags & ( SEG_TUNNEL | SEG_FORK ) ) || seg.m_gallery != 0 ||
         seg.m_runway != 0.0f || placeOf( seg ).m_walls )
        return false;
    for ( long q = j - 6; q <= j + 6; ++q )
        if ( track.segment( q ).m_flags & ( SEG_CHECKPOINT | SEG_START | SEG_FINISH ) ) return false;
    if ( gantryAt( track, j - 1 ) || gantryAt( track, j ) || gantryAt( track, j + 1 ) ) return false;
    if ( roadsideTaken( track, j, 2 ) || railwayBeside( track, static_cast<double>( j ) * SegmentLength, side ) )
        return false;
    if ( static_cast<float>( seg.m_ownSide ) == side )
    {   // Not along a slip road, nor before an exit's first sign.
        const long exit = exitNear( track, j, ExitSign + 2, 46 );
        if ( exit >= 0 && ( j >= exit - 2 || std::abs( j - ( exit - ExitSign ) ) <= 2 ) ) return false;
    }
    return overpassDistance( track, j, 2 ) < 0;
}

/**
 * @brief Whether a barrier stands at a segment's side: its stretch reaches it and nothing is in the way.
 * @param[in]  track  the road
 * @param[in]  j      the segment
 * @param[in]  side   -1 left, 1 right
 * @param[out] run    what varies from stretch to stretch
 * @return true if so
 */
bool wallAt( const Track &track, long j, float side, uint64_t &run )
{
    const Segment  &seg = track.segment( j );
    const BiomeDef &place = placeOf( seg );
    if ( place.m_soundWall == SoundWallE::NONE || place.m_soundShare <= 0.0f ) return false;
    // The road is cut into cells, each with one stretch somewhere in it: its mean length over the cell's is the share.
    const float share = std::min( 0.9f, place.m_soundShare );
    const float longest = lerpf( 70.0f, static_cast<float>( WallLongest ), std::min( 1.0f, share * 2.5f ) );
    const long  cell = std::max( 30L, std::lround( ( WallShortest + longest ) * 0.5f / share ) );
    const long  c = std::max( 0L, j ) / cell;
    const uint64_t h = hash64( track.seed() * 2654435761ull + static_cast<uint64_t>( c ) * 2 + ( side > 0.0f ? 1 : 0 ) );
    const long  length = std::min( cell, WallShortest + static_cast<long>( h % static_cast<uint64_t>(
                                             static_cast<long>( longest ) - WallShortest + 1 ) ) );
    const long  from = c * cell + static_cast<long>( ( h >> 16 ) % static_cast<uint64_t>( cell - length + 1 ) );
    run = hash64( h + 17 );
    return j >= from && j < from + length && wallRoom( track, j, side );
}

/**
 * @brief Whether a bridge over the road could cross at a segment.
 * @param[in] track  the road
 * @param[in] j      the segment
 * @return true if nothing is in its way
 */
bool overpassRoom( const Track &track, long j )
{
    for ( long q = j - 12; q <= j + 12; ++q )
    {
        const Segment &seg = track.segment( q );
        if ( !openMotorway( seg ) || ( seg.m_flags & ( SEG_CHECKPOINT | SEG_START | SEG_FINISH | SEG_JUMP ) ) || gantryAt( track, q ) )
            return false;
    }
    return !roadsideTaken( track, j, 12 ) && !railwayBeside( track, static_cast<double>( j ) * SegmentLength, 0.0f ) &&
           exitNear( track, j, ExitSign + 4, 50 ) < 0;
}

/**
 * @brief A quad between two points of the cross-section at the segment's two ends.
 * @param[in]     site  the segment
 * @param[in,out] m     the mesh
 * @param[in]     t0    from this share of the segment
 * @param[in]     t1    to this one
 * @param[in]     l0    the first point's lateral offset
 * @param[in]     h0    and height
 * @param[in]     l1    the second point's lateral offset
 * @param[in]     h1    and height
 * @param[in]     col   its colour
 * @param[in]     mat   its material
 */
void band( const MotorwaySite &site, MeshBuilder &m, float t0, float t1, float l0, float h0, float l1, float h1,
           Color col, Mat mat = {} )
{
    m.quad( site.m_at( t0, l0, h0 ), site.m_at( t1, l0, h0 ), site.m_at( t1, l1, h1 ), site.m_at( t0, l1, h1 ), col, mat );
}

/**
 * @brief A square post.
 * @param[in]     site  the segment
 * @param[in,out] m     the mesh
 * @param[in]     t     where along the segment
 * @param[in]     l     its lateral offset
 * @param[in]     half  half its thickness
 * @param[in]     top   its height
 * @param[in]     col   its colour
 */
void post( const MotorwaySite &site, MeshBuilder &m, float t, float l, float half, float top, Color col )
{
    const Vector3 c = site.m_at( t, l, top * 0.5f );
    m.box( c, Vector3{ half, top * 0.5f, half }, col );
}

/**
 * @brief An earth bank with bushes on its top, its outer foot on the land.
 * @param[in] site  the segment
 * @param[in] side  -1 left, 1 right
 * @param[in] l     its inner foot's lateral offset
 * @param[in] wall  what stands there
 */
void earthBank( const MotorwaySite &site, float side, float l, const WallSpot &wall )
{
    MeshBuilder &m = *site.m_props;
    const float  h = wall.m_height * 0.85f, t1 = 1.0f;
    const Color  grass = site.m_snow ? White : Earth;
    const float  top0 = l + side * 2.0f, top1 = l + side * 2.7f, out = l + side * 4.8f;
    band( site, m, 0.0f, t1, l, 0.0f, top0, h, scaleColor( grass, site.m_j % 2 ? 0.93f : 1.0f ) );
    band( site, m, 0.0f, t1, top0, h, top1, h, grass );
    const float g0 = site.m_ground( 0.0f, out, 0.0f ) - site.m_at( 0.0f, out, 0.0f ).y;
    const float g1 = site.m_ground( 1.0f, out, 0.0f ) - site.m_at( 1.0f, out, 0.0f ).y;
    m.quad( site.m_at( 0.0f, top1, h ), site.m_at( 1.0f, top1, h ), site.m_at( 1.0f, out, g1 - 0.2f ),
            site.m_at( 0.0f, out, g0 - 0.2f ), scaleColor( grass, 0.85f ) );
    for ( int end = 0; end < 2; ++end )
    {
        if ( !( end == 0 ? wall.m_begins : wall.m_ends ) ) continue;
        const float t = static_cast<float>( end );
        m.quad( site.m_at( t, l, 0.0f ), site.m_at( t, top0, h ), site.m_at( t, top1, h ), site.m_at( t, out, -0.2f ),
                scaleColor( grass, 0.9f ) );
    }
    const uint64_t k = hash64( wall.m_run + static_cast<uint64_t>( site.m_j ) );
    const float    size = 0.5f + 0.01f * static_cast<float>( k % 50 );
    m.blob( site.m_at( 0.3f + 0.004f * static_cast<float>( ( k >> 8 ) % 100 ), l + side * 2.35f, h + size * 0.45f ),
            Vector3{ size, size, size }, site.m_snow ? Color{ 200, 210, 214, 255 } : scaleColor( Leaf, 0.85f + 0.3f * static_cast<float>( ( k >> 16 ) % 2 ) ),
            static_cast<unsigned>( k >> 24 ), 0.3f, Mat{ LeafMat, 0.0f } );
}

/**
 * @brief The distance a slip road's lane lies out from the road's edge.
 * @param[in] u  metres from where it begins
 * @return metres
 */
float slipOut( double u )
{
    const float f = clampf( static_cast<float>( u - 70.0 ) / static_cast<float>( ExitLength - 70.0 ), 0.0f, 1.0f );
    return 17.0f * f * f;
}

/**
 * @brief One segment of an exit's slip road: the lane that opens beside the road and peels away, its lines, the rail and
 *        the cushion where it has left, and the bushes it vanishes behind.
 * @param[in] site  the segment
 * @param[in] from  the exit's first segment
 */
void slipRoad( const MotorwaySite &site, long from )
{
    const Segment &seg = site.m_track->segment( site.m_j );
    const Segment &next = site.m_track->segment( site.m_j + 1 );
    const float    side = static_cast<float>( seg.m_ownSide );
    const double   u0 = static_cast<double>( site.m_j - from ) * SegmentLength;
    if ( u0 < 0.0 || u0 >= ExitLength ) return;
    MeshBuilder &road = *site.m_road;
    // A point of the lane a share t of the way, so far (0..1) across it, lifted over what lies there.
    auto at = [&]( float t, float across, float lift )
    {
        const double u = u0 + static_cast<double>( t ) * SegmentLength;
        const float  width = SlipWidth * clampf( static_cast<float>( u ) / 60.0f, 0.0f, 1.0f );
        const float  l = side * ( lerpf( seg.m_halfWidth, next.m_halfWidth, t ) + slipOut( u ) + across * width );
        Vector3      p = site.m_at( t, l, 0.0f );
        p.y = site.m_ground( t, l, 0.0f ) + lift;
        return p;
    };
    auto strip = [&]( float t0, float t1, float a0, float a1, float lift, Color col )
    { road.quad( at( t0, a0, lift ), at( t0, a1, lift ), at( t1, a1, lift ), at( t1, a0, lift ), col ); };
    const Color lane = site.m_snow ? Color{ 150, 152, 158, 255 } : Asphalt;
    for ( int half = 0; half < 2; ++half )
    {
        const float t0 = 0.5f * static_cast<float>( half ), t1 = t0 + 0.5f;
        const float a = static_cast<float>( half );
        strip( t0, t1, 0.0f, 0.5f, 0.05f, lane );
        strip( t0, t1, 0.5f, 1.0f, 0.05f, lane );
        strip( t0, t1, 0.94f, 0.99f, 0.07f, White );
        // Between the road and the lane: a broad broken line, further out a solid one.
        if ( u0 + 5.0 * static_cast<double>( a ) < 85.0 )
        {
            if ( half == 0 ) strip( 0.0f, 0.6f, -0.05f, 0.05f, 0.07f, White );
        }
        else
            strip( t0, t1, 0.01f, 0.06f, 0.07f, White );
    }
    // Once it has left the shoulder, a guard rail along its inner side: nobody drives across.
    if ( slipOut( u0 ) > 1.6f )
    {
        const float l0 = side * ( seg.m_halfWidth + slipOut( u0 ) - 0.6f ),
                    l1 = side * ( next.m_halfWidth + slipOut( u0 + SegmentLength ) - 0.6f );
        site.m_props->quad( site.m_at( 0.0f, l0, 0.45f ), site.m_at( 1.0f, l1, 0.45f ), site.m_at( 1.0f, l1, 0.8f ),
                            site.m_at( 0.0f, l0, 0.8f ), Steel, Mat{ 0.0f, 0.6f } );
        post( site, *site.m_props, 0.0f, l0, 0.07f, 0.75f, Color{ 118, 122, 130, 255 } );
        if ( slipOut( u0 - SegmentLength ) <= 1.6f )
        {   // The cushion at the nose.
            const Vector3 c = site.m_at( 0.0f, l0, 0.55f );
            site.m_props->box( c, Vector3{ 0.5f, 0.55f, 0.5f }, Color{ 250, 200, 30, 255 } );
            site.m_props->box( c, Vector3{ 0.52f, 0.12f, 0.52f }, Color{ 24, 24, 26, 255 } );
            site.m_solid( static_cast<double>( site.m_j ) * SegmentLength, l0, 0.7f );
        }
    }
    // Its end lies behind a thicket.
    if ( u0 >= ExitLength - 20.0 )
        for ( int k = 0; k < 7; ++k )
        {
            const uint64_t h = hash64( static_cast<uint64_t>( site.m_j * 16 + k ) );
            const float    size = 1.0f + 0.01f * static_cast<float>( h % 90 );
            const float    l = side * ( seg.m_halfWidth + slipOut( u0 ) - 1.0f + static_cast<float>( k ) );
            Vector3        p = site.m_at( 0.5f, l, 0.0f );
            p.y = site.m_ground( 0.5f, l, 0.0f ) + size * 0.7f;
            site.m_props->blob( p, Vector3{ size, size, size }, site.m_snow ? Color{ 196, 206, 210, 255 } : Leaf,
                                static_cast<unsigned>( h >> 8 ), 0.3f, Mat{ LeafMat, 0.0f } );
        }
}

/**
 * @brief A sign at the roadside, its face to whoever comes along.
 * @param[in] site   the segment
 * @param[in] l      its lateral offset
 * @param[in] text   what it says
 * @param[in] style  buildPlaceSign()'s
 * @param[in] cap    height of the letters
 * @param[in] lift   height of its lower edge
 * @param[in] back   true for the other carriageway's drivers
 */
void board( const MotorwaySite &site, float l, const std::string &text, int style, float cap, float lift, bool back = false )
{
    MeshBuilder m;
    buildPlaceSign( m, text, style, cap, lift );
    const Vector3 foot = site.m_at( 0.0f, l, 0.0f ), ahead = site.m_at( 1.0f, l, 0.0f );
    const float   yaw = std::atan2( ahead.x - foot.x, ahead.z - foot.z ) + ( back ? Tau * 0.5f : 0.0f );
    site.m_props->append( m, Vector3{ foot.x, site.m_ground( 0.0f, l, 0.0f ), foot.z }, yaw, 1.0f );
}

/**
 * @brief An exit's number and, in the countries whose names are made up here, its town's.
 * @param[in] country  the country
 * @param[in] h        what varies
 * @return the words
 */
std::string exitName( const char *country, uint64_t h )
{
    static const char *const german[] = { "GERMANY", "AUSTRIA", "SWITZERLAND", nullptr };
    static const char *const english[] = { "USA", "CANADA", "ENGLAND", "SCOTLAND", "WALES", "AUSTRALIA", "NEW ZEALAND",
                                           "IRELAND", nullptr };
    std::string text = "EXIT " + std::to_string( 2 + h % 180 );
    const size_t a = ( h >> 8 ) % 6, b = ( h >> 16 ) % 5;
    if ( isOneOf( country, german ) )
    {
        static const char *const first[] = { "ALTEN", "NEUEN", "OBER", "UNTER", "WALD", "LINDEN" };
        static const char *const last[] = { "HAUSEN", "DORF", "BRUNN", "FELD", "BACH" };
        text += std::string( "  " ) + first[a] + last[b];
    }
    else if ( isOneOf( country, english ) )
    {
        static const char *const first[] = { "OAK", "PINE", "CLEAR", "RED", "ELM", "STONE" };
        static const char *const last[] = { " CREEK", "VILLE", " HILLS", "FIELD", " SPRINGS" };
        text += std::string( "  " ) + first[a] + last[b];
    }
    return text;
}

/**
 * @brief The signs of an exit: one 300 m before it, one where it begins, each with an arrow to its side.
 * @param[in] site  the segment
 */
void exitSigns( const MotorwaySite &site )
{
    const bool early = motorwayExit( *site.m_track, site.m_j + ExitSign ), here = motorwayExit( *site.m_track, site.m_j - 2 );
    if ( !early && !here ) return;
    const Segment &seg = site.m_track->segment( site.m_j );
    const float    side = static_cast<float>( seg.m_ownSide );
    const long     from = early ? site.m_j + ExitSign : site.m_j - 2;
    const uint64_t h = hash64( site.m_track->seed() * 131 + static_cast<uint64_t>( from ) );
    // (Beside where the slip road has not yet gone.)
    const float l = side * ( seg.m_halfWidth + RumbleWidth + ShoulderWidth + ( here ? 4.2f : 2.6f ) );
    const int   style = site.m_green ? 4 : 3;
    board( site, l, exitName( placeOf( seg ).m_country, h ), style, 0.4f, 2.6f );
    // The arrow on a small board below, pointing off the road.
    MeshBuilder &m = *site.m_props;
    const Color  face = site.m_green ? Color{ 0, 112, 66, 255 } : Color{ 0, 72, 160, 255 };
    const Mat    paint = { 0.35f, 0.0f };
    auto         p = [&]( float x, float y, float z )
    {
        Vector3 v = site.m_at( z / SegmentLength, l + side * x, 0.0f );
        v.y = site.m_ground( 0.0f, l, 0.0f ) + y;
        return v;
    };
    m.quad( p( -0.8f, 1.5f, -0.08f ), p( 0.8f, 1.5f, -0.08f ), p( 0.8f, 2.5f, -0.08f ), p( -0.8f, 2.5f, -0.08f ), face );
    m.quad( p( -0.5f, 1.68f, -0.12f ), p( -0.34f, 1.56f, -0.12f ), p( 0.38f, 2.18f, -0.12f ), p( 0.22f, 2.3f, -0.12f ),
            White, paint );
    m.tri( p( 0.55f, 2.42f, -0.12f ), p( 0.02f, 2.34f, -0.12f ), p( 0.48f, 1.94f, -0.12f ), White, paint );
}

/**
 * @brief Emergency telephones and distance markers.
 * @param[in] site  the segment
 */
void furniture( const MotorwaySite &site )
{
    const Track   &track = *site.m_track;
    const Segment &seg = track.segment( site.m_j );
    const BiomeDef &place = placeOf( seg );
    const float     edge = seg.m_halfWidth + RumbleWidth;
    const bool      marker = site.m_j % MarkerEvery == 50, phone = site.m_j % PhoneEvery == 210;
    if ( !( marker || phone ) || !place.m_country || ( seg.m_flags & ( SEG_TUNNEL | SEG_FORK ) ) ) return;
    static const char *const blue[] = { "GERMANY", "AUSTRIA",        "SWITZERLAND", "NETHERLANDS", "BELGIUM", "FRANCE",
                                        "DENMARK", "LUXEMBOURG",     "POLAND",      "CZECHIA",     nullptr };
    static const char *const noPhones[] = { "USA", "CANADA", nullptr };
    for ( float side : { -1.0f, 1.0f } )
    {
        if ( static_cast<float>( seg.m_ownSide ) == side && exitNear( track, site.m_j, ExitSign + 3, 46 ) >= 0 ) continue;
        if ( marker )
        {
            // Kilometres from somewhere, the same on both sides.
            const long halves = 2 + ( site.m_j / MarkerEvery + static_cast<long>( track.seed() % 397 ) ) % 1600;
            const std::string text = std::to_string( halves / 2 ) + ( halves % 2 ? ".5" : ".0" );
            const int style = isOneOf( place.m_country, blue ) || !site.m_green ? 3 : 4;
            board( site, side * ( edge + 1.15f ), text, style, 0.2f, 0.75f, side != static_cast<float>( seg.m_ownSide ) );
        }
        if ( phone && !isOneOf( place.m_country, noPhones ) )
        {
            const float l = side * ( edge + 1.2f );
            post( site, *site.m_props, 0.5f, l, 0.09f, 0.8f, Color{ 120, 124, 132, 255 } );
            const Vector3 c = site.m_at( 0.5f, l, 1.15f );
            site.m_props->box( c, Vector3{ 0.22f, 0.36f, 0.22f }, Color{ 242, 120, 24, 255 }, Mat{ 0.15f, 0.0f } );
            site.m_props->box( Vector3{ c.x, c.y + 0.4f, c.z }, Vector3{ 0.25f, 0.05f, 0.25f }, White );
        }
    }
}

}   // namespace

long gantryEvery( const Track &track, long j )
{
    const Segment  &s = track.segment( j );
    const BiomeDef &d = biomeDef( static_cast<BiomeE>( 0.5f < s.m_blend ? s.m_biomeTo : s.m_biome ) );
    float           spacing = d.m_gantrySpacing;
    if ( spacing <= 0.0f && s.m_median != MedianE::NONE && d.m_road == RoadE::MOTORWAY ) spacing = MotorwayGantries;
    return spacing > 0.0f ? std::max( 4L, static_cast<long>( spacing / SegmentLength + 0.5f ) ) : 0;
}

long limitSignSegment( const Track &track, int stage )
{
    const Divided way = track.divided( stage );
    long          at = 40;
    if ( way.m_road == RoadE::MOTORWAY && way.m_to > way.m_from )
        at = std::max( at, static_cast<long>( ( way.m_from + DividedRamp ) / SegmentLength ) - track.stageSegment( stage ) + 8 );
    return at;
}

WallSpot motorwayWall( const Track &track, long j, float side )
{
    WallSpot       wall;
    uint64_t       run = 0;
    const Segment &seg = track.segment( j );
    if ( !wallAt( track, j, side, run ) ) return wall;
    const BiomeDef &place = placeOf( seg );
    static const char *const eastAsia[] = { "JAPAN", "SOUTH KOREA", "CHINA", "TAIWAN", nullptr };
    wall.m_run = run;
    wall.m_kind = place.m_soundWall;
    wall.m_height = 2.5f + 0.01f * static_cast<float>( run % 201 );
    wall.m_inward = isOneOf( place.m_country, eastAsia ) && wall.m_kind != SoundWallE::BANK;
    wall.m_painted = place.m_town && ( run >> 12 ) % 3 == 0;
    wall.m_ivy = !wall.m_painted && ( run >> 20 ) % 4 == 0;
    if ( seg.m_flags & SEG_BRIDGE )
    {
        if ( place.m_bridge == BridgeE::COVERED ) return WallSpot{};
        wall.m_bridge = true;
        wall.m_kind = SoundWallE::GLASS;
        wall.m_height = 2.0f;
        wall.m_inward = false;
    }
    // Stepped down over the last two elements at either end.
    uint64_t   other = 0;
    const bool before = wallAt( track, j - 1, side, other ), after = wallAt( track, j + 1, side, other );
    wall.m_begins = !before;
    wall.m_ends = !after;
    if ( !wall.m_bridge )
    {
        if ( !before || !after )
            wall.m_height *= 0.6f;
        else if ( !wallAt( track, j - 2, side, other ) || !wallAt( track, j + 2, side, other ) )
            wall.m_height *= 0.8f;
    }
    return wall;
}

bool motorwayOverpass( const Track &track, long j, Overpass &out )
{
    const Segment  &seg = track.segment( j );
    const BiomeDef &place = placeOf( seg );
    if ( !seg.motorway() || place.m_overpass == OverpassE::NONE || place.m_overpassEvery <= 0.0f ) return false;
    // One in every cell, somewhere in its middle half; where that does not do, a little further on.
    const long cell = std::max( 40L, static_cast<long>( place.m_overpassEvery / SegmentLength ) );
    const long c = j / cell;
    const uint64_t h = hash64( track.seed() * 977 + 3 + static_cast<uint64_t>( c ) );
    const long first = c * cell + cell / 4 + static_cast<long>( h % static_cast<uint64_t>( cell / 2 ) );
    if ( j < first || j > first + 48 || ( j - first ) % 16 != 0 || !overpassRoom( track, j ) ) return false;
    for ( long q = first; q < j; q += 16 )
        if ( overpassRoom( track, q ) ) return false;
    static const char *const deer[] = { "GERMANY", "NETHERLANDS", "CANADA", "FRANCE", "AUSTRIA", "SWEDEN", "SWITZERLAND",
                                        nullptr };
    out.m_at = j;
    out.m_seed = hash64( h + 29 );
    out.m_wild = isOneOf( place.m_country, deer ) && out.m_seed % 10 == 0;
    out.m_kind = place.m_overpass;
    out.m_width = out.m_wild ? 18.0f : 7.0f + 0.1f * static_cast<float>( ( out.m_seed >> 8 ) % 41 );
    // High enough over every point of the road below it, however it climbs or leans.
    const float  edge = seg.m_halfWidth + RumbleWidth + ShoulderWidth;
    const double mid = ( static_cast<double>( j ) + 0.5 ) * SegmentLength, reach = out.m_width * 0.5 + 1.0;
    double       top = -1e12;
    for ( int k = 0; k <= 8; ++k )
    {
        const double s = mid - reach + reach * 0.25 * static_cast<double>( k );
        for ( float l : { -edge, 0.0f, edge } ) top = std::max( top, track.surfaceHeight( s, l ) );
    }
    // (An arch needs more air: its ribs come down towards the sides.)
    out.m_under = top + OverpassClearance + ( out.m_kind == OverpassE::ARCH ? 0.9f : 0.0f );
    return true;
}

long overpassDistance( const Track &track, long j, long reach )
{
    Overpass o;
    for ( long d = 0; d <= reach; ++d )
        if ( motorwayOverpass( track, j + d, o ) || ( d > 0 && motorwayOverpass( track, j - d, o ) ) ) return d;
    return -1;
}

bool motorwayExit( const Track &track, long j )
{
    const Segment &seg = track.segment( j );
    if ( !seg.motorway() || j < 0 ) return false;
    const long     c = j / ExitCell;
    const uint64_t h = hash64( track.seed() * 613 + 11 + static_cast<uint64_t>( c ) );
    const long     first = c * ExitCell + 300 + static_cast<long>( h % 200 );
    if ( j < first || j > first + 90 || ( j - first ) % 30 != 0 ) return false;
    // The slip road must have open level ground and no gantry post in its way.
    auto room = [&]( long at )
    {
        for ( long q = at - ExitSign - 2; q <= at + 42; ++q )
        {
            const Segment &there = track.segment( q );
            if ( !openMotorway( there ) || ( there.m_flags & ( SEG_CHECKPOINT | SEG_START | SEG_FINISH ) ) ) return false;
            if ( q >= at - 3 && gantryAt( track, q ) ) return false;
        }
        const float side = static_cast<float>( track.segment( at ).m_ownSide );
        return !roadsideTaken( track, at + 20, 24 ) && !roadsideTaken( track, at - ExitSign, 3 ) &&
               !railwayBeside( track, static_cast<double>( at ) * SegmentLength, side );
    };
    for ( long q = first; q < j; q += 30 )
        if ( room( q ) ) return false;
    return room( j );
}

long exitNear( const Track &track, long j, long before, long after )
{
    // (The only places an exit can begin in the two cells around.)
    for ( long c = std::max( 0L, ( j - after ) / ExitCell ); c <= ( j + before ) / ExitCell; ++c )
    {
        const uint64_t h = hash64( track.seed() * 613 + 11 + static_cast<uint64_t>( c ) );
        const long     first = c * ExitCell + 300 + static_cast<long>( h % 200 );
        for ( long at = first; at <= first + 90; at += 30 )
            if ( at >= j - after && at <= j + before && motorwayExit( track, at ) ) return at;
    }
    return -1;
}

float motorwayLand( const Track &track, long j )
{
    if ( j < 0 || !track.segment( j ).motorway() ) return 0.0f;
    const long     c = j / CutCell;
    const uint64_t h = hash64( track.seed() * 733 + 5 + static_cast<uint64_t>( c ) );
    if ( h % 10 >= 3 ) return 0.0f;
    const long length = 60 + static_cast<long>( ( h >> 8 ) % 70 );
    const long from = c * CutCell + static_cast<long>( ( h >> 20 ) % static_cast<uint64_t>( CutCell - length ) );
    const long in = std::min( j - from, from + length - j );
    if ( in <= 0 ) return 0.0f;
    // Level again well before anything the land must meet the road at.
    float room = 1.0f;
    for ( long d = 0; d <= 24 && room >= 1.0f; d += 4 )
        for ( long q : { j - d, j + d } )
            if ( !openMotorway( track.segment( q ) ) ) room = std::min( room, static_cast<float>( d ) / 24.0f );
    if ( room <= 0.0f || railwayBeside( track, static_cast<double>( j ) * SegmentLength, 0.0f ) ) return 0.0f;
    const float depth = 2.0f + 0.02f * static_cast<float>( ( h >> 32 ) % 101 );
    const float ramp = std::min( 1.0f, static_cast<float>( in ) / 20.0f );
    return ( ( h >> 40 ) % 2 ? depth : -depth ) * smoothstepf( 0.0f, 1.0f, std::min( ramp, room ) );
}

bool motorwayTakes( const Track &track, long j, float side, float dist )
{
    const Segment &seg = track.segment( j );
    if ( !seg.motorway() || dist > 40.0f ) return false;
    uint64_t run = 0;
    if ( dist < 5.0f && placeOf( seg ).m_soundWall == SoundWallE::BANK && wallAt( track, j, side, run ) ) return true;
    if ( static_cast<float>( seg.m_ownSide ) == side && dist < 24.0f && exitNear( track, j, 4, 46 ) >= 0 )
        return true;
    return overpassDistance( track, j, 4 ) >= 0;
}

void bakeSoundWall( const MotorwaySite &site, float side, const WallSpot &wall )
{
    if ( wall.m_kind == SoundWallE::NONE ) return;
    const Segment &seg = site.m_track->segment( site.m_j );
    MeshBuilder   &m = *site.m_props;
    const float    out = seg.m_halfWidth + RumbleWidth + ( wall.m_bridge ? 0.75f : WallBeyond );
    const float    l = side * out, h = wall.m_height;
    if ( !wall.m_bridge )
        site.m_solid( static_cast<double>( site.m_j ) * SegmentLength, side * ( seg.m_halfWidth + RumbleWidth + WallCollider ),
                      0.5f );
    if ( wall.m_kind == SoundWallE::BANK )
    {
        earthBank( site, side, l, wall );
        return;
    }
    const float    back = l + side * 0.25f;
    const uint64_t pick = hash64( wall.m_run + static_cast<uint64_t>( site.m_j ) );
    const Color    snowTop = site.m_snow ? White : scaleColor( Concrete, 1.12f );
    // A panel of the face, the whole element long.
    auto face = [&]( float y0, float y1, Color col, Mat mat = {} ) { band( site, m, 0.0f, 1.0f, l, y0, l, y1, col, mat ); };
    switch ( wall.m_kind )
    {
    case SoundWallE::CONCRETE:
    {
        const Color tone = scaleColor( Concrete, site.m_j % 2 ? 0.95f : 1.0f );
        face( 0.0f, h, tone );
        // The relief: grooves along it, or ribs upright, one pattern a stretch.
        const float proud = l - side * 0.02f;
        if ( wall.m_run % 2 )
            for ( float y : { 0.3f, 0.55f, 0.8f } )
                band( site, m, 0.0f, 1.0f, proud, y * h, proud, y * h + 0.09f, scaleColor( tone, 0.8f ) );
        else
            for ( int k = 0; k < 5; ++k )
            {
                const float t = 0.1f + 0.19f * static_cast<float>( k );
                band( site, m, t, t + 0.07f, proud, 0.25f, proud, h - 0.3f, scaleColor( tone, 0.85f ) );
            }
        band( site, m, 0.0f, 1.0f, l, h, back, h, snowTop );
        post( site, m, 0.0f, l, 0.14f, h + 0.06f, scaleColor( Concrete, 0.72f ) );
        break;
    }
    case SoundWallE::TIMBER:
    {
        const Color tone = scaleColor( Timber, 0.9f + 0.05f * static_cast<float>( pick % 4 ) );
        face( 0.0f, h, tone );
        const float proud = l - side * 0.02f;
        for ( int k = 1; k < 8; ++k )
        {
            const float t = 0.125f * static_cast<float>( k );
            band( site, m, t, t + 0.012f, proud, 0.1f, proud, h - 0.1f, scaleColor( tone, 0.6f ) );
        }
        band( site, m, 0.0f, 1.0f, proud, h - 0.12f, proud, h, scaleColor( tone, 1.18f ) );
        band( site, m, 0.0f, 1.0f, l, h, back, h, site.m_snow ? White : scaleColor( tone, 1.2f ) );
        post( site, m, 0.0f, l - side * 0.04f, 0.09f, h + 0.12f, Color{ 112, 118, 126, 255 } );
        break;
    }
    case SoundWallE::GLASS:
    {
        const float low = wall.m_bridge ? 0.5f : 0.9f;
        face( 0.0f, low, Concrete );
        band( site, m, 0.0f, 1.0f, l, low, back, low, snowTop );
        if ( site.m_glass )
            band( site, *site.m_glass, 0.0f, 1.0f, l, low, l, h, Color{ 112, 170, 182, 255 }, Mat{ 0.0f, 0.9f } );
        band( site, m, 0.0f, 1.0f, l, h - 0.07f, l, h, Steel, Mat{ 0.0f, 0.5f } );
        post( site, m, 0.0f, l, 0.05f, h, Steel );
        post( site, m, 0.5f, l, 0.04f, h, Steel );
        break;
    }
    case SoundWallE::METAL:
    {
        static const Color pairs[4][2] = { { { 92, 132, 108, 255 }, { 188, 200, 182, 255 } },
                                           { { 84, 110, 150, 255 }, { 182, 194, 208, 255 } },
                                           { { 150, 112, 84, 255 }, { 214, 196, 160, 255 } },
                                           { { 120, 126, 134, 255 }, { 190, 194, 200, 255 } } };
        const Color *two = pairs[( wall.m_run >> 4 ) % 4];
        for ( int k = 0; k < 4; ++k )
        {
            const float y0 = h * 0.25f * static_cast<float>( k );
            face( y0, y0 + h * 0.25f - 0.03f, two[( k == 2 || k == 3 ) && wall.m_run % 3 ? 1 : k % 2], Mat{ 0.0f, 0.35f } );
        }
        band( site, m, 0.0f, 1.0f, l, h, back, h, snowTop );
        post( site, m, 0.0f, l - side * 0.03f, 0.08f, h + 0.05f, Steel );
        break;
    }
    case SoundWallE::BRICK:
    {
        const Color tone = scaleColor( Brick, 0.94f + 0.04f * static_cast<float>( pick % 3 ) );
        face( 0.0f, h, tone );
        const float proud = l - side * 0.02f;
        for ( float y = 0.45f; y < h - 0.2f; y += 0.5f )
            band( site, m, 0.0f, 1.0f, proud, y, proud, y + 0.04f, scaleColor( tone, 1.3f ) );
        band( site, m, 0.0f, 1.0f, l - side * 0.08f, h, back, h + 0.04f, snowTop );
        band( site, m, 0.0f, 1.0f, l - side * 0.08f, h - 0.1f, l - side * 0.08f, h, Color{ 208, 200, 184, 255 } );
        if ( site.m_j % 2 == 0 ) post( site, m, 0.0f, l, 0.27f, h + 0.22f, scaleColor( tone, 0.82f ) );
        break;
    }
    default: break;
    }
    if ( wall.m_inward && wall.m_kind != SoundWallE::GLASS )
    {
        band( site, m, 0.0f, 1.0f, l, h, l - side * 0.8f, h + 0.65f, Color{ 150, 160, 170, 255 }, Mat{ 0.0f, 0.4f } );
        post( site, m, 0.0f, l, 0.06f, h + 0.2f, Steel );
    }
    else if ( wall.m_inward && site.m_glass )
        band( site, *site.m_glass, 0.0f, 1.0f, l, h, l - side * 0.8f, h + 0.65f, Color{ 112, 170, 182, 255 }, Mat{ 0.0f, 0.9f } );
    if ( wall.m_ends || wall.m_begins )
    {
        const float t = wall.m_begins ? 0.0f : 1.0f;
        m.quad( site.m_at( t, l, 0.0f ), site.m_at( t, back, 0.0f ), site.m_at( t, back, h ), site.m_at( t, l, h ),
                scaleColor( Concrete, 0.8f ) );
    }
    const float proud = l - side * 0.05f;
    if ( wall.m_painted && wall.m_kind != SoundWallE::GLASS )
    {   // Triangles and squares in a few bright colours.
        static const Color paints[5] = { { 232, 96, 62, 255 }, { 244, 190, 50, 255 }, { 60, 150, 170, 255 },
                                         { 96, 170, 92, 255 }, { 180, 96, 160, 255 } };
        for ( int k = 0; k < 3; ++k )
        {
            const uint64_t q = hash64( pick + static_cast<uint64_t>( k ) );
            const float    t = 0.33f * static_cast<float>( k ), y = 0.3f + 0.1f * static_cast<float>( q % 5 );
            const float    top = std::min( h - 0.2f, y + 0.8f + 0.2f * static_cast<float>( ( q >> 8 ) % 5 ) );
            const Color    col = paints[( q >> 16 ) % 5];
            if ( ( q >> 24 ) % 2 )
                band( site, m, t + 0.04f, t + 0.29f, proud, y, proud, top, col );
            else
                m.tri( site.m_at( t + 0.02f, proud, y ), site.m_at( t + 0.32f, proud, y ),
                       site.m_at( t + 0.17f, proud, top ), col );
        }
    }
    if ( wall.m_ivy && wall.m_kind != SoundWallE::GLASS && !site.m_snow )
        for ( int k = 0; k < 6; ++k )
        {
            const uint64_t q = hash64( pick + 40 + static_cast<uint64_t>( k ) );
            const float    t = 0.16f * static_cast<float>( k ), y = h * ( 0.35f + 0.008f * static_cast<float>( q % 80 ) );
            m.tri( site.m_at( t, proud, 0.0f ), site.m_at( t + 0.22f, proud, 0.0f ), site.m_at( t + 0.1f, proud, y ),
                   scaleColor( Leaf, 0.8f + 0.1f * static_cast<float>( ( q >> 8 ) % 5 ) ), Mat{ LeafMat, 0.0f } );
        }
}

void bakeOverpass( const MotorwaySite &site, const Overpass &bridge )
{
    const Track   &track = *site.m_track;
    const Segment &seg = track.segment( site.m_j );
    MeshBuilder   &m = *site.m_props;
    // A frame of its own, straight across the road: l to the right, z along it, y above the road's middle.
    const Vector3 base = site.m_at( 0.5f, 0.0f, 0.0f );
    const Vector3 right = headingRight( seg.m_heading ), ahead = headingForward( seg.m_heading );
    auto          p = [&]( float l, float y, float z )
    { return Vector3{ base.x + right.x * l + ahead.x * z, base.y + y, base.z + right.z * l + ahead.z * z }; };
    auto ground = [&]( float l, float z ) { return site.m_ground( 0.5f, l, z ) - base.y; };
    const double mid = ( static_cast<double>( site.m_j ) + 0.5 ) * SegmentLength;
    const float  under = static_cast<float>( bridge.m_under - track.pointAt( mid, 0.0f, 0.0f ).m_y );
    const float  edge = seg.m_halfWidth + RumbleWidth + ShoulderWidth;
    const float  thick = bridge.m_kind == OverpassE::GIRDER ? 1.3f : bridge.m_kind == OverpassE::ARCH ? 0.7f : 0.9f;
    const float  top = under + thick, hw = bridge.m_width * 0.5f, end = edge + 3.6f;
    // A box from its eight corners' two cross-sections: between l0 and l1, from y0 to y1 at either end, z0 to z1 wide.
    auto beam = [&]( float l0, float y00, float y01, float l1, float y10, float y11, float z0, float z1, Color col )
    {
        m.quad( p( l0, y00, z0 ), p( l1, y10, z0 ), p( l1, y11, z0 ), p( l0, y01, z0 ), col );
        m.quad( p( l0, y00, z1 ), p( l1, y10, z1 ), p( l1, y11, z1 ), p( l0, y01, z1 ), col );
        m.quad( p( l0, y00, z0 ), p( l1, y10, z0 ), p( l1, y10, z1 ), p( l0, y00, z1 ), scaleColor( col, 0.65f ) );
        m.quad( p( l0, y01, z0 ), p( l1, y11, z0 ), p( l1, y11, z1 ), p( l0, y01, z1 ), scaleColor( col, 1.08f ) );
    };
    const Color stone = scaleColor( Concrete, 0.95f + 0.05f * static_cast<float>( bridge.m_seed % 3 ) );
    static const Color girders[4] = { { 84, 122, 104, 255 }, { 150, 82, 60, 255 }, { 76, 108, 146, 255 }, { 126, 130, 136, 255 } };
    // The deck and what carries its edges.
    const Color deckTop = bridge.m_wild ? ( site.m_snow ? White : Earth ) : ( site.m_snow ? Color{ 190, 192, 198, 255 } : Asphalt );
    m.quad( p( -end, under, -hw ), p( end, under, -hw ), p( end, under, hw ), p( -end, under, hw ), scaleColor( stone, 0.55f ) );
    m.quad( p( -end, top, -hw ), p( end, top, -hw ), p( end, top, hw ), p( -end, top, hw ), deckTop );
    for ( float z : { -hw, hw } )
    {
        const Color face = bridge.m_kind == OverpassE::GIRDER ? girders[( bridge.m_seed >> 16 ) % 4] : stone;
        m.quad( p( -end, under, z ), p( end, under, z ), p( end, top, z ), p( -end, top, z ), face );
        const float out = z + ( z < 0.0f ? -0.04f : 0.04f );
        if ( bridge.m_kind == OverpassE::GIRDER )
        {   // Flanges and stiffeners.
            for ( float y : { under, top - 0.14f } )
                m.quad( p( -end, y, out ), p( end, y, out ), p( end, y + 0.14f, out ), p( -end, y + 0.14f, out ),
                        scaleColor( face, 0.7f ) );
            for ( float x = -end + 1.0f; x < end; x += 2.4f )
                m.quad( p( x, under, out ), p( x + 0.12f, under, out ), p( x + 0.12f, top, out ), p( x, top, out ),
                        scaleColor( face, 0.8f ) );
        }
        else
            m.quad( p( -end, top - 0.2f, out ), p( end, top - 0.2f, out ), p( end, top, out ), p( -end, top, out ),
                    scaleColor( stone, 1.15f ) );
        if ( bridge.m_wild )
        {   // A screen of boards along either edge.
            const float in = z * 0.97f;
            m.quad( p( -end, top, in ), p( end, top, in ), p( end, top + 1.6f, in ), p( -end, top + 1.6f, in ), Timber );
        }
        else
        {
            const float in = z * 0.94f;
            for ( float y : { top + 0.6f, top + 1.05f } )
                m.quad( p( -end, y, in ), p( end, y, in ), p( end, y + 0.09f, in ), p( -end, y + 0.09f, in ), Steel );
            for ( float x = -end; x <= end; x += 2.5f )
                m.quad( p( x, top, in ), p( x + 0.09f, top, in ), p( x + 0.09f, top + 1.1f, in ), p( x, top + 1.1f, in ), Steel );
        }
    }
    // The walls at the two ends, down into the land.
    const float wallAtL = edge + 3.2f;
    for ( float side : { -1.0f, 1.0f } )
    {
        const float l = side * wallAtL;
        beam( l, ground( l, -hw ) - 0.6f, under, l + side * 0.6f, ground( l, hw ) - 0.6f, under, -hw - 0.2f, hw + 0.2f,
              scaleColor( stone, 0.86f ) );
    }
    const double s = mid;
    auto         pillar = [&]( float l, float halfL, float halfZ )
    {
        const float foot = std::min( 0.0f, ground( l, 0.0f ) ) - 0.3f;
        beam( l - halfL, foot, under, l + halfL, foot, under, -halfZ, halfZ, scaleColor( stone, 0.9f ) );
    };
    // Whether the strip between the carriageways has room for a pillar.
    const bool middle = seg.m_medianHalf >= BarrierHalf - 0.05f;
    switch ( bridge.m_kind )
    {
    case OverpassE::BEAM:
        for ( float side : { -1.0f, 1.0f } )
        {
            pillar( side * ( edge + 0.4f ), 0.28f, std::min( 1.2f, hw * 0.4f ) );
            site.m_solid( s, side * ( edge + 0.4f ), 0.5f );
        }
        if ( middle ) pillar( 0.0f, 0.28f, std::min( 1.2f, hw * 0.4f ) );
        break;
    case OverpassE::GIRDER:
        for ( float side : { -1.0f, 1.0f } )
        {
            pillar( side * ( edge + 0.7f ), 0.55f, hw * 0.8f );
            site.m_solid( s, side * ( edge + 0.7f ), 0.7f );
        }
        if ( middle ) pillar( 0.0f, 0.3f, hw * 0.7f );
        break;
    case OverpassE::FRAME:
        for ( float side : { -1.0f, 1.0f } )
            for ( float z : { -hw + 0.1f, hw - 0.9f } )
            {
                const float foot = side * ( edge + 3.0f ), head = side * ( edge + 0.2f );
                m.quad( p( foot, -0.3f, z ), p( foot + side * 0.9f, -0.3f, z ), p( head + side * 0.9f, under, z ), p( head, under, z ), stone );
                m.quad( p( foot, -0.3f, z + 0.8f ), p( foot + side * 0.9f, -0.3f, z + 0.8f ), p( head + side * 0.9f, under, z + 0.8f ),
                        p( head, under, z + 0.8f ), stone );
                m.quad( p( foot, -0.3f, z ), p( foot, -0.3f, z + 0.8f ), p( head, under, z + 0.8f ), p( head, under, z ),
                        scaleColor( stone, 0.7f ) );
            }
        break;
    case OverpassE::ARCH:
    {
        // A flat-crowned arch: its feet beyond the walls, over the whole road almost as high as the deck.
        const float feet = edge + 6.5f, crown = under - 0.05f;
        auto        arc = [&]( float l ) { return crown * ( 1.0f - std::pow( std::abs( l ) / feet, 6.0f ) ); };
        constexpr int N = 24;
        for ( int k = 0; k < N; ++k )
        {
            const float l0 = -feet + 2.0f * feet * static_cast<float>( k ) / N, l1 = -feet + 2.0f * feet * static_cast<float>( k + 1 ) / N;
            const float a0 = arc( l0 ), a1 = arc( l1 );
            for ( float z : { -hw, hw - 0.6f } )
                beam( l0, a0 - 0.1f, std::min( top, a0 + 0.55f ), l1, a1 - 0.1f, std::min( top, a1 + 0.55f ), z, z + 0.6f,
                      scaleColor( stone, 1.08f ) );
        }
        break;
    }
    default: break;
    }
    // The ramps of earth down to the land on both sides, the road on them.
    const Color grass = site.m_snow ? White : Earth;
    for ( float side : { -1.0f, 1.0f } )
    {
        constexpr int Steps = 6;
        const float   run = 2.4f * ( top + 1.0f );
        float         l[Steps + 1], y[Steps + 1], lo[Steps + 1], hi[Steps + 1], w[Steps + 1];
        for ( int k = 0; k <= Steps; ++k )
        {
            const float f = static_cast<float>( k ) / Steps;
            l[k] = side * ( end + run * f );
            const float land = ground( l[k], 0.0f );
            y[k] = lerpf( top, land + 0.05f, smoothstepf( 0.0f, 1.0f, f ) * 0.5f + f * 0.5f );
            w[k] = hw + 1.4f * std::max( 0.0f, y[k] - land );
            lo[k] = ground( l[k], -w[k] ) - 0.3f;
            hi[k] = ground( l[k], w[k] ) - 0.3f;
        }
        for ( int k = 0; k < Steps; ++k )
        {
            m.quad( p( l[k], y[k], -hw ), p( l[k + 1], y[k + 1], -hw ), p( l[k + 1], y[k + 1], hw ), p( l[k], y[k], hw ), deckTop );
            m.quad( p( l[k], y[k], -hw ), p( l[k + 1], y[k + 1], -hw ), p( l[k + 1], lo[k + 1], -w[k + 1] ), p( l[k], lo[k], -w[k] ),
                    scaleColor( grass, 0.9f ) );
            m.quad( p( l[k], y[k], hw ), p( l[k + 1], y[k + 1], hw ), p( l[k + 1], hi[k + 1], w[k + 1] ), p( l[k], hi[k], w[k] ), grass );
        }
        // Closed against the road's side, behind the wall.
        m.quad( p( l[0], lo[0], -w[0] ), p( l[0], y[0], -hw ), p( l[0], y[0], hw ), p( l[0], hi[0], w[0] ), scaleColor( grass, 0.8f ) );
    }
    if ( bridge.m_wild )
        // Bushes and young firs, so that it looks like the woods on both sides.
        for ( int k = 0; k < 26; ++k )
        {
            const uint64_t h = hash64( bridge.m_seed + static_cast<uint64_t>( k ) * 31 );
            const float    x = -end + 2.0f * end * ( static_cast<float>( k ) + 0.5f ) / 26.0f;
            const float    z = ( static_cast<float>( h % 100 ) / 100.0f - 0.5f ) * ( bridge.m_width - 3.0f );
            const float    size = 0.6f + 0.01f * static_cast<float>( ( h >> 8 ) % 60 );
            const Color    green = site.m_snow ? Color{ 196, 206, 210, 255 } : scaleColor( Leaf, 0.8f + 0.1f * static_cast<float>( ( h >> 16 ) % 4 ) );
            if ( k % 3 == 0 )
                m.cylinder( p( x, top, z ), size, 0.0f, 3.0f * size, 6, scaleColor( green, 0.8f ), Mat{ LeafMat, 0.0f } );
            else
                m.blob( p( x, top + size * 0.6f, z ), Vector3{ size, size, size }, green, static_cast<unsigned>( h >> 24 ), 0.3f, Mat{ LeafMat, 0.0f } );
        }
    else if ( site.m_models && !site.m_models->m_parkedBodies.empty() && ( bridge.m_seed >> 24 ) % 3 != 0 )
    {   // Who is just crossing: a few cars, a van or a small lorry.
        const EverydayData &traffic = everydayData();
        const int           n = 1 + static_cast<int>( ( bridge.m_seed >> 28 ) % 3 );
        for ( int k = 0; k < n; ++k )
        {
            const uint64_t h = hash64( bridge.m_seed + 101 + static_cast<uint64_t>( k ) );
            static const BodyE bodies[6] = { BodyE::HATCH, BodyE::SALOON, BodyE::SUV, BodyE::ESTATE, BodyE::VAN, BodyE::FLATBED };
            const size_t body = static_cast<size_t>( bodies[h % 6] ) * 2;
            if ( body >= site.m_models->m_parkedBodies.size() || traffic.m_paints.empty() ) continue;
            const EverydayPaint &col = traffic.m_paints[( h >> 8 ) % traffic.m_paints.size()];
            const Color          keys[3] = { col.m_body, col.m_roof, col.m_body };
            const float          x = ( static_cast<float>( k ) - 1.0f ) * 9.0f + static_cast<float>( ( h >> 16 ) % 50 ) * 0.1f - 2.5f;
            const bool           leftward = ( h >> 24 ) % 2;
            m.append( site.m_models->m_parkedBodies[body], p( x, top, leftward ? hw * 0.45f : -hw * 0.45f ),
                      seg.m_heading + ( leftward ? -Tau * 0.25f : Tau * 0.25f ), 1.0f, 1.0f, keys );
        }
    }
    // The shade on the road below, soft at both edges.
    if ( site.m_decals )
    {
        const Color dark = { 0, 0, 0, 84 }, none = { 0, 0, 0, 0 };
        const float z[4] = { -hw - 2.0f, -hw + 0.8f, hw - 0.8f, hw + 2.0f };
        for ( int k = 0; k < 3; ++k )
        {
            // (The cross-section's points carry on straight beyond the segment's ends.)
            auto onRoad = [&]( float l, float along ) { return site.m_at( 0.5f + along / SegmentLength, l, 0.04f ); };
            const Vector3 q[4] = { onRoad( -edge, z[k] ), onRoad( edge, z[k] ), onRoad( edge, z[k + 1] ), onRoad( -edge, z[k + 1] ) };
            const Color   col[4] = { k == 0 ? none : dark, k == 0 ? none : dark, k == 2 ? none : dark, k == 2 ? none : dark };
            const Mat     mats[4] = {};
            site.m_decals->quadV( q, col, mats );
        }
    }
}

void bakeMotorway( const MotorwaySite &site )
{
    const Track   &track = *site.m_track;
    const Segment &seg = track.segment( site.m_j );
    if ( !seg.motorway() ) return;
    for ( float side : { -1.0f, 1.0f } ) bakeSoundWall( site, side, motorwayWall( track, site.m_j, side ) );
    Overpass bridge;
    if ( motorwayOverpass( track, site.m_j, bridge ) ) bakeOverpass( site, bridge );
    const long exit = exitNear( track, site.m_j, 0, static_cast<long>( ExitLength / SegmentLength ) );
    if ( exit >= 0 ) slipRoad( site, exit );
    exitSigns( site );
    furniture( site );
}

}   // namespace sunstreak
