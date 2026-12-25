/**
 * @file Traces.cpp
 * @brief The dirt, the washes, the stickers and the souvenirs: data/traces.txt and what follows from it.
 * @author Rene Weller
 */
#include "Traces.h"

#include "Data.h"
#include "Local.h"
#include "MathUtil.h"
#include "MeshBuilder.h"
#include "Passenger.h"
#include "Rng.h"
#include "Upkeep.h"
#include "VectorFont.h"
#include "Where.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>

namespace sunstreak
{

namespace
{

int g_tracesErrors = 0;   ///< lines of data/traces.txt that were wrong

/** @brief A line that holds somewhere. */
struct PlacedLine
{
    Color m_color{};            ///< a "dirt" line's colour
    WashE m_wash = WashE::BUCKETS;   ///< a "wash" line's kind
    Where m_where;              ///< where
};

/** @brief The file. */
struct TracesFile
{
    std::vector<PlacedLine>            m_dirt;       ///< the colours of the lands
    std::vector<PlacedLine>            m_wash;       ///< how they wash
    std::map<std::string, std::string> m_stickers;   ///< country to letters
    std::map<std::string, std::string> m_shelf;      ///< country to shape, where it has no souvenir of its own
    std::map<std::string, std::string> m_counts;     ///< country to the one it counts for on the shelf
};

/**
 * @brief Reads data/traces.txt.
 * @return it
 */
TracesFile readTraces()
{
    TracesFile out;
    g_tracesErrors = 0;
    for ( const std::string &line : dataLines( dataText( "traces.txt" ) ) )
    {
        const std::vector<std::string> parts = splitLine( line, '|' );
        const std::vector<std::string> w = parts.size() == 2 ? splitLine( parts[0], ' ' ) : std::vector<std::string>{};
        bool                           good = false;
        if ( w.size() == 2 && ( w[0] == "dirt" || w[0] == "wash" ) )
        {
            PlacedLine l;
            if ( w[0] == "dirt" && w[1].size() == 6 )
            {
                const auto v = static_cast<uint32_t>( std::strtoul( w[1].c_str(), nullptr, 16 ) );
                l.m_color = Color{ static_cast<unsigned char>( v >> 16 ), static_cast<unsigned char>( v >> 8 ),
                                   static_cast<unsigned char>( v ), 255 };
                good = parseWhere( parts[1], l.m_where, "traces.txt", line );
                if ( good ) out.m_dirt.push_back( l );
            }
            else if ( w[0] == "wash" )
            {
                static const char *const kinds[] = { "buckets", "rollers", "lance" };
                for ( int k = 0; k < static_cast<int>( WashE::COUNT ); ++k )
                    if ( w[1] == kinds[k] )
                    {
                        l.m_wash = static_cast<WashE>( k );
                        good = parseWhere( parts[1], l.m_where, "traces.txt", line );
                        if ( good ) out.m_wash.push_back( l );
                    }
            }
        }
        else if ( w.size() == 2 && w[0] == "sticker" )
        {
            for ( const std::string &c : splitLine( parts[1], ',' ) )
            {
                good = countryIndex( c.c_str() ) >= 0;
                if ( !good ) break;
                out.m_stickers[c] = w[1];
            }
        }
        else if ( parts.size() == 2 && ( parts[0].starts_with( "shelf " ) || parts[0].starts_with( "counts " ) ) )
        {
            // "shelf COUNTRY | SHAPE" and "counts COUNTRY | OTHER": a country's name may hold blanks.
            const bool        shelf = parts[0].starts_with( "shelf " );
            const std::string country = parts[0].substr( shelf ? 6 : 7 );
            good = countryIndex( country.c_str() ) >= 0;
            if ( good ) ( shelf ? out.m_shelf : out.m_counts )[country] = parts[1];
        }
        if ( !good ) ++g_tracesErrors;
    }
    return out;
}

/**
 * @brief The file, read again when the data changes.
 * @return it
 */
const TracesFile &traces()
{
    whereReady();
    static DataCache<TracesFile> cache;
    return cache.get( readTraces );
}

/**
 * @brief The most particular line for a place (of equals the later).
 * @param[in] lines  the lines
 * @param[in] place  where
 * @return it, or nullptr
 */
const PlacedLine *lineFor( const std::vector<PlacedLine> &lines, BiomeE place )
{
    const PlacedLine *found = nullptr;
    int               best = 1;
    const PlaceIs     is = placeIs( place );
    for ( const PlacedLine &l : lines )
    {
        const int rank = whereRank( l.m_where, is );
        if ( rank < best ) continue;
        best = rank;
        found = &l;
    }
    return found;
}

/**
 * @brief Where a line along an axis meets a body first, if what it meets is paint.
 * @param[in]  body   the vehicle
 * @param[in]  from   0 from behind (towards +z), 1 from its +x side, -1 from its -x side
 * @param[in]  u,v    the point across: (x, y) from behind, (z, y) from a side
 * @param[out] depth  how far along the axis (z, or x)
 * @return true if it meets paint
 */
bool hitPaint( const MeshBuilder &body, int from, float u, float v, float &depth )
{
    const std::vector<float> &pos = body.positions();
    const std::vector<float> &mat = body.materials();
    const int                 a = from == 0 ? 0 : 2, d = from == 0 ? 2 : 0;
    const float               sign = from == 1 ? -1.0f : 1.0f;   // (the depth grows going in)
    float                     best = 1.0e9f, gloss = 0.0f, glow = 0.0f, light = 0.0f;
    for ( size_t t = 0; t < body.triangleCount(); ++t )
    {
        const float *p = &pos[t * 9];
        const float  ax = p[a], ay = p[1], bx = p[3 + a], by = p[4], cx = p[6 + a], cy = p[7];
        const float  den = ( by - cy ) * ( ax - cx ) + ( cx - bx ) * ( ay - cy );
        if ( std::abs( den ) < 1.0e-8f ) continue;
        const float wa = ( ( by - cy ) * ( u - cx ) + ( cx - bx ) * ( v - cy ) ) / den;
        const float wb = ( ( cy - ay ) * ( u - cx ) + ( ax - cx ) * ( v - cy ) ) / den;
        const float wc = 1.0f - wa - wb;
        if ( wa < -1.0e-4f || wb < -1.0e-4f || wc < -1.0e-4f ) continue;
        const float z = sign * ( wa * p[d] + wb * p[3 + d] + wc * p[6 + d] );
        if ( z >= best ) continue;
        best = z;
        glow = mat[t * 6];
        gloss = mat[t * 6 + 1];
        const unsigned char *c = &body.colors()[t * 12];
        light = 0.3f * static_cast<float>( c[0] ) + 0.6f * static_cast<float>( c[1] ) + 0.1f * static_cast<float>( c[2] );
    }
    depth = sign * best;
    // No lamp, no glass, and not the dull dark of a diffuser or a mud guard.
    return best < 1.0e8f && glow < 0.05f && gloss < 0.9f && !( light < 45.0f && gloss < 0.3f );
}

/**
 * @brief Whether a spot on the tail would lie on one taken already.
 * @param[in] spots  those taken
 * @param[in] u,v    its middle
 * @param[in] w,h    its size
 * @return true if so
 */
bool taken( const std::vector<StickerSpot> &spots, float u, float v, float w, float h )
{
    return std::any_of( spots.begin(), spots.end(),
                        [&]( const StickerSpot &o )
                        {
                            return std::abs( o.m_at.x - u ) < 0.5f * ( w + o.m_width ) &&
                                   std::abs( o.m_at.y - v ) < 0.5f * ( h + o.m_height );
                        } );
}

/**
 * @brief Tries one spot: flat paint under the whole oval, and clear of the spots taken.
 * @param[in]     body   the vehicle
 * @param[in]     from   as hitPaint()
 * @param[in]     u,v    its middle
 * @param[in]     w,h    its size
 * @param[in,out] spots  it is added here
 */
void trySpot( const MeshBuilder &body, int from, float u, float v, float w, float h, std::vector<StickerSpot> &spots )
{
    float mid = 0.0f, l = 0.0f, r = 0.0f, lo = 0.0f, hi = 0.0f;
    const float du = w * 0.42f, dv = h * 0.42f;
    if ( !hitPaint( body, from, u, v, mid ) || !hitPaint( body, from, u - du, v, l ) ||
         !hitPaint( body, from, u + du, v, r ) || !hitPaint( body, from, u, v - dv, lo ) ||
         !hitPaint( body, from, u, v + dv, hi ) )
        return;
    // Nor may a lamp reach in between those five.
    for ( float a : { -0.7f, -0.35f, 0.0f, 0.35f, 0.7f } )
        for ( float b : { -0.7f, -0.35f, 0.35f, 0.7f } )
        {
            float depth = 0.0f;
            if ( !hitPaint( body, from, u + a * du, v + b * dv, depth ) ) return;
        }
    const float su = ( r - l ) / ( 2.0f * du ), sv = ( hi - lo ) / ( 2.0f * dv );
    if ( std::abs( 0.5f * ( l + r ) - mid ) > 0.025f || std::abs( 0.5f * ( lo + hi ) - mid ) > 0.025f ||
         std::abs( su ) > 0.8f || std::abs( sv ) > 1.0f )
        return;
    const float out = from == 1 ? 1.0f : -1.0f;   // away from the body along the depth
    StickerSpot s;
    s.m_width = w;
    s.m_height = h;
    const float lift = mid + out * 0.022f;
    if ( from == 0 )
    {
        // Seen from behind, +x is the reader's left.
        s.m_at = { u, v, lift };
        s.m_right = Vector3Normalize( { -1.0f, 0.0f, -su } );
        s.m_up = Vector3Normalize( { 0.0f, 1.0f, sv } );
    }
    else
    {
        s.m_at = { lift, v, u };
        // Seen from the +x side the reader's right is -z, from the -x side +z.
        const float k = from == 1 ? -1.0f : 1.0f;
        s.m_right = Vector3Normalize( { k * su, 0.0f, k } );
        s.m_up = Vector3Normalize( { sv, 1.0f, 0.0f } );
    }
    for ( const StickerSpot &o : spots )
        if ( Vector3Distance( o.m_at, s.m_at ) < 0.5f * ( w + o.m_width ) &&
             std::abs( o.m_at.y - s.m_at.y ) < 0.5f * ( h + o.m_height ) )
            return;
    spots.push_back( s );
}

}   // namespace

bool landDirt( BiomeE place, Color &color )
{
    const PlacedLine *l = lineFor( traces().m_dirt, place );
    if ( l ) color = l->m_color;
    return l != nullptr;
}

WashE washKind( BiomeE place )
{
    const PlacedLine *l = lineFor( traces().m_wash, place );
    return l ? l->m_wash : WashE::BUCKETS;
}

void gatherSoil( Soil &soil, float dt, const SoilFrom &from )
{
    float film = 0.0f, splash = 0.0f, most = 1.0f;
    Color with = soil.m_color;
    if ( from.m_moving )
    {
        const bool  snow = from.m_snow > 0.3f;
        const bool  salted = from.m_winter > 0.3f;
        Color       land{};
        const bool  own = landDirt( from.m_place, land );
        if ( from.m_offroad )
        {
            film = 0.12f;
            splash = 0.25f;
            with = snow ? Color{ 214, 220, 230, 255 }
                   : own ? land
                         : lerpColor( from.m_ground, Color{ 96, 78, 56, 255 }, 0.6f );
        }
        else if ( from.m_unpaved )
        {
            film = 0.05f;
            splash = 0.12f;
            with = own ? land : lerpColor( from.m_road, Color{ 170, 150, 120, 255 }, 0.4f );
        }
        else if ( snow )
        {
            film = 0.03f;
            splash = 0.08f;
            with = Color{ 176, 180, 188, 255 };
        }
        else if ( biomeDef( from.m_place ).m_country && !biomeDef( from.m_place ).m_underwater )
        {
            // A dirty road (data/upkeep.txt), or a salted one in winter: far slower than gravel.
            const CarDirt road = upkeepCars( upkeepOf( biomeDef( from.m_place ) ), from.m_winter );
            const float   k = road.m_share * road.m_amount / 0.36f;
            film = 0.006f * k;
            splash = 0.01f * k;
            most = SoilAsphaltMost;
            with = salted || !own ? road.m_color : land;
        }
    }
    if ( film > 0.0f ) soil.m_color = lerpColor( soil.m_color, with, std::min( 1.0f, dt * ( film > 0.02f ? 0.8f : 0.1f ) ) );
    const float wash = ( from.m_rain > 0.2f ? 0.1f * from.m_rain : 0.0f ) + ( from.m_flood ? 0.5f : 0.0f );
    soil.m_film = clampf( soil.m_film + ( ( soil.m_film < most ? film : 0.0f ) - wash ) * dt, 0.0f, 1.0f );
    soil.m_splash = clampf( soil.m_splash + ( ( soil.m_splash < most ? splash : 0.0f ) - 0.5f * wash ) * dt, 0.0f, 1.0f );
}

std::string soilText( const Soil &soil )
{
    char buf[64];
    std::snprintf( buf, sizeof( buf ), "%.3f|%.3f|%02X%02X%02X", static_cast<double>( soil.m_film ),
                   static_cast<double>( soil.m_splash ), soil.m_color.r, soil.m_color.g, soil.m_color.b );
    return buf;
}

bool readSoil( const std::string &text, Soil &soil )
{
    const std::vector<std::string> p = splitLine( text, '|' );
    if ( p.size() != 3 || p[2].size() != 6 ) return false;
    const auto v = static_cast<uint32_t>( std::strtoul( p[2].c_str(), nullptr, 16 ) );
    soil.m_film = clampf( std::strtof( p[0].c_str(), nullptr ), 0.0f, 1.0f );
    soil.m_splash = clampf( std::strtof( p[1].c_str(), nullptr ), 0.0f, 1.0f );
    soil.m_color = Color{ static_cast<unsigned char>( v >> 16 ), static_cast<unsigned char>( v >> 8 ),
                          static_cast<unsigned char>( v ), 255 };
    return true;
}

bool stageWash( const Track &track, int stage, double &s, float &side )
{
    if ( stage < 0 ) return false;
    const BiomeDef &place = biomeDef( track.stageBiome( stage ) );
    if ( !place.m_country || place.m_underwater || place.m_surface.m_lineGlow > 0.0f ) return false;
    const uint64_t h = hash64( track.seed() * 4099 + static_cast<uint64_t>( stage ) * 37 + 11 );
    if ( h % 2 == 0 ) return false;
    side = countryInfo( place.m_country ).m_left ? -1.0f : 1.0f;
    double      hitch = 0.0;
    float       hitchSide = 1.0f;
    const bool  someone = stageHitchhiker( track, stage, hitch, hitchSide );
    const double base = track.stageStart( stage ) + 900.0 + static_cast<double>( ( h >> 8 ) % 5000 );
    for ( int k = 0; k < 12; ++k )
    {
        s = base + 130.0 * k;
        bool clear = track.crossingAt( s ).m_type == CrossingE::NONE && !track.inForkZone( s, 150.0 ) &&
                     !track.levelNear( s, 70.0 ) && !( someone && std::abs( s - hitch ) < 300.0 );
        for ( double d = -60.0; d <= 60.0 && clear; d += SegmentLength )
        {
            const Segment &seg = track.segment( static_cast<long>( ( s + d ) / SegmentLength ) );
            clear = !seg.motorway() && !( seg.m_flags & ( SEG_TUNNEL | SEG_BRIDGE | SEG_JUMP | SEG_ROADWORKS ) );
        }
        if ( clear ) return true;
    }
    return false;
}

void Wash::update( float dt, const Track &track, double s, float x, float speed, bool enabled, Soil &soil,
                   WashEvents &ev )
{
    ev = WashEvents{};
    if ( !m_waiting )
    {
        m_busy = false;
        if ( !enabled || std::max( soil.m_film, soil.m_splash ) <= WashFrom ) return;
        const int stage = track.stageAt( s );
        for ( int st = stage; st <= stage + 1; ++st )
        {
            double ws = 0.0;
            float  side = 1.0f;
            if ( st <= m_lastStage || !stageWash( track, st, ws, side ) || ws < s + 200.0 || ws > s + 900.0 ||
                 ( m_keepOff >= 0.0 && std::abs( ws - m_keepOff ) < 260.0 ) )
                continue;
            const Segment &seg = track.segment( static_cast<long>( ws / SegmentLength ) );
            m_lastStage = st;
            m_waiting = true;
            m_noticed = false;
            m_washed = 0.0f;
            m_s = ws;
            m_side = side;
            m_x = side * ( seg.m_halfWidth + RumbleWidth + 1.2f );
            m_place = track.stageBiome( st );
            break;
        }
        return;
    }
    if ( s > m_s + 60.0 || !enabled )
    {
        m_waiting = false;
        m_busy = false;
        return;
    }
    if ( !m_noticed && m_s - s < WashNotice )
    {
        m_noticed = true;
        ev.m_spotted = true;
    }
    const bool beside = m_washed < WashSeconds && s > m_s - HitchBefore && s < m_s + HitchPast &&
                        std::abs( x - m_x ) < 6.0f && speed < WashStop;
    if ( beside && !m_busy ) ev.m_started = true;
    m_busy = beside;
    if ( !beside ) return;
    m_washed += dt;
    const float left = clampf( 1.0f - dt / std::max( dt, WashSeconds - m_washed + dt ), 0.0f, 1.0f );
    soil.m_film *= left;
    soil.m_splash *= left;
    if ( m_washed >= WashSeconds )
    {
        soil.m_film = soil.m_splash = 0.0f;
        m_busy = false;
        ev.m_done = true;
    }
}

const char *stickerOf( const char *country )
{
    if ( !country ) return nullptr;
    const auto &m = traces().m_stickers;
    const auto  it = m.find( country );
    return it == m.end() ? nullptr : it->second.c_str();
}

bool addSticker( std::vector<std::string> &list, const char *country )
{
    const char *letters = stickerOf( country );
    if ( !letters ) return false;
    for ( const std::string &c : list )
    {
        const char *other = stickerOf( c.c_str() );
        if ( other && std::string( other ) == letters ) return false;
    }
    list.emplace_back( country );
    return true;
}

std::vector<StickerSpot> stickerSpots( const MeshBuilder &body, bool bike, int most )
{
    std::vector<StickerSpot> out;
    Vector3                  lo{}, hi{};
    if ( !body.bounds( lo, hi ) ) return out;
    const auto full = [&] { return static_cast<int>( out.size() ) >= most; };
    if ( !bike )
    {
        // The tail, searched for free paint: at the plate's height and just above first, near the middle first. The
        // plate (0.52 by 0.2 round y 0.42) stays free.
        const float w = 0.23f, h = 0.152f;
        // Only what forms the tail itself: a spot on the roof or the windows would be far from the plate.
        MeshBuilder tail;
        for ( size_t t = 0; t < body.triangleCount(); ++t )
        {
            const float *q = &body.positions()[t * 9];
            if ( std::min( { q[2], q[5], q[8] } ) > lo.z + 0.9f ) continue;
            const unsigned char *c = &body.colors()[t * 12];
            tail.tri( { q[0], q[1], q[2] }, { q[3], q[4], q[5] }, { q[6], q[7], q[8] }, Color{ c[0], c[1], c[2], c[3] },
                      Mat{ body.materials()[t * 6], body.materials()[t * 6 + 1] } );
        }
        std::vector<std::pair<float, Vector2>> places;
        for ( float y = 0.28f; y < 1.0f; y += 0.035f )
            for ( float x = 0.11f; x < 0.86f; x += 0.05f )
                if ( x > 0.26f + 0.5f * w || std::abs( y - 0.42f ) > 0.1f + 0.5f * h )
                    places.push_back( { 2.0f * std::abs( y - 0.58f ) + x, Vector2{ x, y } } );
        std::stable_sort( places.begin(), places.end(),
                          []( const auto &a, const auto &b ) { return a.first < b.first; } );
        for ( const auto &p : places )
            for ( float side : { 1.0f, -1.0f } )
                if ( !full() && !taken( out, side * p.second.x, p.second.y, w, h ) )
                    trySpot( tail, 0, side * p.second.x, p.second.y, w, h, out );
        return out;
    }
    // A motorcycle: its tail from behind, then cases, tail and tank from both sides, small.
    const float w = 0.15f, h = 0.10f;
    for ( float y = 1.1f; y > 0.3f && !full(); y -= 0.11f )
        for ( float x : { 0.0f, 0.2f, -0.2f, 0.36f, -0.36f } )
            if ( !full() ) trySpot( body, 0, x, y, w, h, out );
    for ( float y = 0.95f; y > 0.4f && !full(); y -= 0.11f )
        for ( float z = lo.z + 0.2f; z < 0.35f && !full(); z += 0.16f )
            for ( int side : { 1, -1 } )
                if ( !full() ) trySpot( body, side, z, y, w, h, out );
    return out;
}

void buildSticker( MeshBuilder &out, const StickerSpot &spot, const std::string &letters )
{
    const Vector3 normal = Vector3Normalize( Vector3CrossProduct( spot.m_right, spot.m_up ) );
    const auto    at = [&]( float u, float v, float lift )
    {
        return Vector3Add( spot.m_at, Vector3Add( Vector3Scale( spot.m_right, u ),
                                                  Vector3Add( Vector3Scale( spot.m_up, v ),
                                                              Vector3Scale( normal, lift ) ) ) );
    };
    // A dark rim, then the white oval on it.
    constexpr int Sides = 16;
    const Color   rim{ 40, 40, 44, 255 }, face{ 240, 240, 236, 255 }, ink{ 18, 18, 20, 255 };
    for ( int ring = 0; ring < 2; ++ring )
    {
        const float  k = ring == 0 ? 1.0f : 0.9f, lift = 0.002f * static_cast<float>( ring );
        const Color &col = ring == 0 ? rim : face;
        for ( int i = 0; i < Sides; ++i )
        {
            const float a = Tau * static_cast<float>( i ) / Sides, b = Tau * static_cast<float>( i + 1 ) / Sides;
            out.tri( at( 0.0f, 0.0f, lift ),
                     at( std::cos( a ) * spot.m_width * 0.5f * k, std::sin( a ) * spot.m_height * 0.5f * k, lift ),
                     at( std::cos( b ) * spot.m_width * 0.5f * k, std::sin( b ) * spot.m_height * 0.5f * k, lift ), col,
                     Mat{ 0.1f, 0.3f } );
        }
    }
    std::vector<std::pair<Vector2, Vector2>> strokes;
    const float                              width = textStrokes( letters, strokes );
    const float cap = std::min( spot.m_height * 0.55f, spot.m_width * 0.68f / std::max( 0.1f, width ) );
    const float thick = cap * 0.11f;
    for ( const auto &[a, b] : strokes )
    {
        Vector2 p{ ( a.x - width * 0.5f ) * cap, ( a.y - 0.5f ) * cap };
        Vector2 q{ ( b.x - width * 0.5f ) * cap, ( b.y - 0.5f ) * cap };
        float   dx = q.x - p.x, dy = q.y - p.y;
        const float len = std::max( 1.0e-5f, std::sqrt( dx * dx + dy * dy ) );
        dx *= thick / len;
        dy *= thick / len;
        out.quad( at( p.x - dx + dy, p.y - dy - dx, 0.004f ), at( q.x + dx + dy, q.y + dy - dx, 0.004f ),
                  at( q.x + dx - dy, q.y + dy + dx, 0.004f ), at( p.x - dx - dy, p.y - dy + dx, 0.004f ), ink,
                  Mat{ 0.1f, 0.3f } );
    }
}

std::string souvenirCountry( const std::string &country )
{
    const auto &m = traces().m_counts;
    const auto  it = m.find( country );
    return it == m.end() ? country : it->second;
}

const std::vector<std::string> &shelfCountries()
{
    static DataCache<std::vector<std::string>> cache;
    return cache.get(
        []
        {
            std::vector<std::string> out;
            // (countries.txt is written in the alphabet of its names.)
            for ( const std::string &line : dataLines( dataText( "countries.txt" ) ) )
            {
                const std::vector<std::string> p = splitLine( line, '|' );
                if ( !p.empty() && souvenirCountry( p[0] ) == p[0] ) out.push_back( p[0] );
            }
            std::sort( out.begin(), out.end() );
            return out;
        } );
}

std::string souvenirShape( const std::string &country )
{
    std::string own = "SOUVENIR_" + country;
    std::replace( own.begin(), own.end(), ' ', '_' );
    std::replace( own.begin(), own.end(), '-', '_' );
    for ( const DataShape &d : dataShapes() )
        if ( d.m_name == own ) return own;
    const auto &m = traces().m_shelf;
    const auto  it = m.find( country );
    return it == m.end() ? std::string() : it->second;
}

bool addSouvenir( std::vector<std::string> &list, const char *country )
{
    if ( !country || countryIndex( country ) < 0 ) return false;
    const std::string name = souvenirCountry( country );
    if ( std::find( list.begin(), list.end(), name ) != list.end() ) return false;
    list.push_back( name );
    return true;
}

int tracesErrors()
{
    traces();
    return g_tracesErrors;
}

}   // namespace sunstreak
