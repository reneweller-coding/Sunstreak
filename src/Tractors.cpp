/**
 * @file Tractors.cpp
 * @brief The tractors: their models and the table of where which one works (data/machines.txt).
 * @author Rene Weller
 */
#include "Tractors.h"

#include "Data.h"
#include "Life.h"
#include "MathUtil.h"
#include "Rng.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace sunstreak
{

namespace
{

int g_tractorErrors = 0;   ///< wrong lines in the last read

/** @brief The forms' names, in the order of TractorE. */
constexpr const char *FormNames[static_cast<int>( TractorE::COUNT )] = {
    "large", "small",  "walking", "prairie", "crawler",  "boxy",
    "narrow", "alpine", "compact", "canopy",  "tricycle", "veteran" };

/** @brief A paint of the table by name (none of them a maker's). */
struct PaintName
{
    const char *m_name;     ///< its name in data/machines.txt
    Color       m_colour;   ///< its colour
};

/** @brief The palette of data/machines.txt. */
constexpr PaintName Paints[] = {
    { "brick", { 154, 74, 60, 255 } },     { "slate", { 78, 108, 138, 255 } },     { "moss", { 96, 122, 78, 255 } },
    { "teal", { 53, 117, 122, 255 } },     { "sand", { 196, 162, 88, 255 } },      { "faded_red", { 162, 94, 85, 255 } },
    { "faded_blue", { 110, 142, 164, 255 } }, { "charcoal", { 86, 90, 98, 255 } }, { "cream", { 216, 204, 164, 255 } },
    { "wine", { 126, 58, 72, 255 } } };

constexpr Color Iron{ 60, 62, 66, 255 };        ///< chassis and posts
constexpr Color Glass{ 44, 58, 74, 255 };       ///< panes
constexpr Color Tyre{ 20, 20, 22, 255 };        ///< what MeshBuilder::tagWheels() knows a wheel by
constexpr Color LampFront{ 250, 244, 214, 255 };   ///< head lamps
constexpr Color LampBack{ 190, 40, 30, 255 };      ///< tail lamps

/**
 * @brief Reads "large:3 narrow".
 * @param[in]  text  the field
 * @param[out] out   the forms
 * @return false if a word is wrong
 */
bool readForms( const std::string &text, std::vector<TractorShare> &out )
{
    for ( const std::string &word : splitLine( text, ' ' ) )
    {
        if ( word.empty() ) continue;
        const size_t      colon = word.find( ':' );
        const std::string name = word.substr( 0, colon );
        TractorShare      share;
        int               i = 0;
        while ( i < static_cast<int>( TractorE::COUNT ) && name != FormNames[i] ) ++i;
        if ( i == static_cast<int>( TractorE::COUNT ) ) return false;
        share.m_form = static_cast<TractorE>( i );
        if ( colon != std::string::npos ) share.m_weight = static_cast<float>( std::atof( word.c_str() + colon + 1 ) );
        if ( share.m_weight <= 0.0f ) return false;
        out.push_back( share );
    }
    return !out.empty();
}

/**
 * @brief Somebody sitting at the wheel.
 * @param[in,out] mb    where the triangles go
 * @param[in]     at    the ground under the seat
 * @param[in]     seat  the seat's height above it
 * @param[in]     key   who
 */
void driver( MeshBuilder &mb, Vector3 at, float seat, uint64_t key )
{
    PersonSpec who;
    who.m_key = key;
    who.m_act = ActE::SIT;
    who.m_pos = at;
    who.m_seat = seat;
    who.m_top = TopE::SHIRT;
    who.m_head = HeadE::CAP;
    buildPerson( mb, who, FigureDetailE::MIDDLE );
}

}   // namespace

const char *tractorName( TractorE form )
{
    return FormNames[static_cast<int>( form )];
}

const std::vector<TractorLine> &tractorLines()
{
    static DataCache<std::vector<TractorLine>> cache;
    return cache.get(
        []
        {
            g_tractorErrors = 0;
            std::vector<TractorLine> out;
            for ( const std::string &line : dataLines( dataText( "machines.txt" ) ) )
            {
                const std::vector<std::string> f = splitLine( line, '|' );
                TractorLine                    t;
                bool good = f.size() == 4 && parseWhere( f[0], t.m_where, "machines.txt", line ) &&
                            readForms( f[1], t.m_main ) && readForms( f[2], t.m_old );
                for ( const std::string &word : good ? splitLine( f[3], ' ' ) : std::vector<std::string>{} )
                {
                    if ( word.empty() ) continue;
                    const auto paint = std::find_if( std::begin( Paints ), std::end( Paints ),
                                                     [&]( const PaintName &p ) { return word == p.m_name; } );
                    if ( paint == std::end( Paints ) )
                        good = false;
                    else
                        t.m_paints.push_back( paint->m_colour );
                }
                if ( !good || t.m_paints.empty() )
                {
                    ++g_tractorErrors;
                    TraceLog( LOG_WARNING, "machines.txt: cannot read \"%s\"", line.c_str() );
                    continue;
                }
                out.push_back( std::move( t ) );
            }
            return out;
        } );
}

int tractorErrors()
{
    tractorLines();
    return g_tractorErrors;
}

const TractorLine *tractorsAt( const PlaceIs &place )
{
    const TractorLine *best = nullptr;
    int                rank = 0;
    for ( const TractorLine &t : tractorLines() )
        if ( const int r = whereRank( t.m_where, place ); r > 0 && r >= rank ) best = &t, rank = r;
    return best;
}

TractorPick tractorFor( const PlaceIs &place, bool old, uint64_t hash )
{
    TractorPick        out;
    const TractorLine *line = tractorsAt( place );
    if ( !line ) return out;
    const std::vector<TractorShare> &forms = old ? line->m_old : line->m_main;
    float                            total = 0.0f;
    for ( const TractorShare &s : forms ) total += s.m_weight;
    float roll = hashFloat( hash, 61 ) * total;
    for ( const TractorShare &s : forms )
    {
        out.m_form = s.m_form;
        roll -= s.m_weight;
        if ( roll < 0.0f ) break;
    }
    out.m_paint = line->m_paints[hash64( hash + 63 ) % line->m_paints.size()];
    return out;
}

std::vector<TractorPick> everyTractor()
{
    std::vector<TractorPick> out;
    for ( const TractorLine &t : tractorLines() )
        for ( const std::vector<TractorShare> *forms : { &t.m_main, &t.m_old } )
            for ( const TractorShare &s : *forms )
                for ( const Color paint : t.m_paints )
                    if ( std::none_of( out.begin(), out.end(),
                                       [&]( const TractorPick &p )
                                       { return p.m_form == s.m_form && ColorToInt( p.m_paint ) == ColorToInt( paint ); } ) )
                        out.push_back( { s.m_form, paint } );
    return out;
}

Color rimOf( Color paint )
{
    const Color pale{ 230, 228, 218, 255 };
    auto        mix = []( unsigned char a, unsigned char b )
    { return static_cast<unsigned char>( ( static_cast<int>( a ) * 2 + static_cast<int>( b ) * 3 ) / 5 ); };
    return Color{ mix( paint.r, pale.r ), mix( paint.g, pale.g ), mix( paint.b, pale.b ), 255 };
}

void buildWheelDisc( MeshBuilder &mb, Vector3 at, float r, float width, Color rim, bool far )
{
    const int   n = far || r < 0.5f ? 10 : 14, hub = far ? 0 : 10;
    const float h = width * 0.5f, out = at.x < 0.0f ? -h : h;
    auto        ring = [&]( float x, float radius, int i, int of )
    {
        const float a = Tau * static_cast<float>( i ) / static_cast<float>( of );
        return Vector3{ at.x + x, at.y + radius * std::sin( a ), at.z + radius * std::cos( a ) };
    };
    // From afar the rim is one pale square on the outer face.
    auto pale = [&]()
    {
        const float x = at.x + out * 1.06f, k = r * 0.45f;
        mb.quad( Vector3{ x, at.y - k, at.z }, Vector3{ x, at.y, at.z + k }, Vector3{ x, at.y + k, at.z },
                 Vector3{ x, at.y, at.z - k }, rim );
    };
    if ( far && r < 0.7f )
    {   // A small wheel from afar: its round face alone.
        pale();
        for ( int i = 1; i < n - 1; ++i ) mb.tri( ring( 0.0f, r, 0, n ), ring( 0.0f, r, i, n ), ring( 0.0f, r, i + 1, n ), Tyre );
        return;
    }
    for ( int i = 0; i < n; ++i )
    {
        mb.quad( ring( -h, r, i, n ), ring( h, r, i, n ), ring( h, r, i + 1, n ), ring( -h, r, i + 1, n ), Tyre );
        // The outer face only: from the other side it is seen through the tread's ring.
        mb.tri( Vector3{ at.x + out, at.y, at.z }, ring( out, r, i, n ), ring( out, r, i + 1, n ), Tyre );
    }
    if ( far ) pale();
    const float face = out * 1.06f;
    for ( int i = 0; i < hub; ++i )
        mb.tri( Vector3{ at.x + face, at.y, at.z }, ring( face, r * 0.52f, i, hub ), ring( face, r * 0.52f, i + 1, hub ), rim );
}

void buildRounded( MeshBuilder &mb, float z0, float z1, float bottom, float top0, float top1, float half0, float half1,
                   Color col, bool far )
{
    // A section: straight sides, the upper edges rounded off.
    auto section = [&]( float z, float top, float half )
    {
        const float high = top - bottom, c = std::min( half, high ) * 0.45f;
        if ( far )
            return std::vector<Vector3>{ { -half, bottom, z }, { -half + c * 0.5f, top, z }, { half - c * 0.5f, top, z },
                                         { half, bottom, z } };
        return std::vector<Vector3>{ { -half, bottom, z },
                                     { -half, top - c, z },
                                     { -half + c * 0.3f, top - c * 0.3f, z },
                                     { -half + c, top, z },
                                     { half - c, top, z },
                                     { half - c * 0.3f, top - c * 0.3f, z },
                                     { half, top - c, z },
                                     { half, bottom, z } };
    };
    mb.loft( { section( z0, top0, half0 ), section( z1, top1, half1 ) }, col, Mat{ 0.0f, 0.4f }, 50.0f, true );
}

void buildArch( MeshBuilder &mb, Vector3 at, float r, float half, Color col, bool far )
{
    const int   n = far ? 2 : 5;
    const float a0 = 0.35f, a1 = 2.8f;
    for ( int i = 0; i < n; ++i )
    {
        const float a = a0 + ( a1 - a0 ) * static_cast<float>( i ) / n, b = a0 + ( a1 - a0 ) * static_cast<float>( i + 1 ) / n;
        const Vector3 p = { at.x, at.y + r * std::sin( a ), at.z + r * std::cos( a ) },
                      q = { at.x, at.y + r * std::sin( b ), at.z + r * std::cos( b ) };
        mb.quad( Vector3{ p.x - half, p.y, p.z }, Vector3{ p.x + half, p.y, p.z }, Vector3{ q.x + half, q.y, q.z },
                 Vector3{ q.x - half, q.y, q.z }, col, Mat{ 0.0f, 0.4f } );
    }
}

void buildCab( MeshBuilder &mb, float y, float z, Vector2 half, float high, Color roof, bool far )
{
    mb.taperedBox( Vector3{ 0.0f, y, z }, half, Vector3{ 0.0f, y + high, z - 0.04f },
                   Vector2{ half.x * 0.86f, half.y * 0.76f }, Glass, Mat{ 0.0f, 0.7f } );
    buildRounded( mb, z - half.y * 0.9f, z + half.y * 0.86f, y + high, y + high + 0.16f, y + high + 0.14f, half.x * 0.98f,
                  half.x * 0.94f, roof, far );
    if ( far ) return;
    for ( float side : { -1.0f, 1.0f } )
        for ( float end : { -1.0f, 1.0f } )
            mb.tube( Vector3{ side * half.x, y, z + end * half.y }, Vector3{ side * half.x * 0.87f, y + high, z + end * half.y * 0.76f },
                     0.035f, 3, Iron );
}

float tractorHitch( TractorE form )
{
    switch ( form )
    {
    case TractorE::PRAIRIE: return -2.6f;
    case TractorE::LARGE:
    case TractorE::BOXY:
    case TractorE::CRAWLER: return -1.5f;
    case TractorE::WALKING: return -0.2f;
    case TractorE::COMPACT: return -1.0f;
    default: return -1.25f;
    }
}

void buildTractor( MeshBuilder &mb, TractorE form, Color body, CarDetailE d, bool manned, uint64_t key )
{
    const bool  far = d == CarDetailE::FAR;
    const Color rim = rimOf( body );
    auto        wheels = [&]( float x, float r, float z, float width )
    {
        for ( float side : { -1.0f, 1.0f } ) buildWheelDisc( mb, Vector3{ side * x, r, z }, r, width, rim, far );
    };
    auto guards = [&]( float x, float r, float z, float half, Color col )
    {
        for ( float side : { -1.0f, 1.0f } ) buildArch( mb, Vector3{ side * x, r, z }, r + 0.09f, half, col, far );
    };
    auto chassis = [&]( float z0, float z1, float y )
    {
        if ( !far ) mb.box( Vector3{ 0.0f, y, ( z0 + z1 ) * 0.5f }, Vector3{ 0.2f, 0.13f, ( z1 - z0 ) * 0.5f }, Iron );
    };
    auto exhaust = [&]( float x, float z, float y0, float y1 )
    {
        if ( !far ) mb.tube( Vector3{ x, y0, z }, Vector3{ x, y1, z }, 0.05f, 5, Iron );
    };
    // An open seat with its wheel, and who sits there.
    auto seat = [&]( float z, float y )
    {
        if ( !far )
        {
            mb.box( Vector3{ 0.0f, y - 0.04f, z - 0.05f }, Vector3{ 0.2f, 0.04f, 0.17f }, Iron );
            mb.tube( Vector3{ 0.0f, y, z + 0.75f }, Vector3{ 0.0f, y + 0.42f, z + 0.4f }, 0.025f, 4, Iron );
            mb.tube( Vector3{ -0.18f, y + 0.42f, z + 0.4f }, Vector3{ 0.18f, y + 0.42f, z + 0.4f }, 0.025f, 4, Iron );
        }
        if ( !manned ) return;
        if ( far )
            mb.box( Vector3{ 0.0f, y + 0.45f, z }, Vector3{ 0.17f, 0.45f, 0.14f }, Color{ 90, 100, 130, 255 } );
        else
            driver( mb, Vector3{ 0.0f, y - 0.5f, z }, 0.5f, key );
    };
    auto lamps = [&]( float zf, float y, float x, float zr, float yr, float xr )
    {
        if ( far ) return;
        for ( float side : { -1.0f, 1.0f } )
        {
            mb.box( Vector3{ side * x, y, zf + 0.012f }, Vector3{ 0.07f, 0.055f, 0.012f }, LampFront, Mat{ 0.7f, 0.3f } );
            mb.box( Vector3{ side * xr, yr, zr - 0.012f }, Vector3{ 0.08f, 0.055f, 0.012f }, LampBack, Mat{ 0.5f, 0.3f } );
        }
    };
    switch ( form )
    {
    case TractorE::WALKING:
    {
        wheels( 0.34f, 0.34f, 0.2f, 0.14f );
        buildRounded( mb, 0.3f, 0.95f, 0.4f, 0.78f, 0.68f, 0.2f, 0.17f, body, far );
        for ( float side : { -1.0f, 1.0f } )
            mb.tube( Vector3{ side * 0.1f, 0.55f, 0.15f }, Vector3{ side * 0.28f, 1.0f, -0.9f }, 0.025f, far ? 3 : 4, Iron );
        exhaust( 0.1f, 0.6f, 0.72f, 1.02f );
        if ( manned )
        {
            PersonSpec who;
            who.m_key = key;
            who.m_act = ActE::PUSH;
            who.m_pos = Vector3{ 0.0f, 0.0f, -1.25f };
            who.m_head = HeadE::STRAW;
            if ( far )
                mb.box( Vector3{ 0.0f, 0.85f, -1.2f }, Vector3{ 0.2f, 0.85f, 0.18f }, Color{ 90, 100, 130, 255 } );
            else
                buildPerson( mb, who, FigureDetailE::MIDDLE );
        }
        return;
    }
    case TractorE::LARGE:
        wheels( 0.87f, 0.86f, -0.75f, 0.48f );
        wheels( 0.77f, 0.52f, 1.34f, 0.32f );
        guards( 0.84f, 0.86f, -0.75f, 0.24f, body );
        if ( !far ) guards( 0.77f, 0.52f, 1.34f, 0.16f, Iron );
        chassis( -0.8f, 1.6f, 0.72f );
        buildRounded( mb, 0.2f, 1.85f, 0.82f, 1.68f, 1.46f, 0.42f, 0.34f, body, far );
        buildCab( mb, 1.2f, -0.55f, Vector2{ 0.62f, 0.72f }, 1.45f, body, far );
        exhaust( 0.46f, 0.35f, 1.5f, 2.75f );
        lamps( 1.865f, 1.3f, 0.2f, -1.6f, 1.55f, 0.84f );
        return;
    case TractorE::PRAIRIE:
    {
        for ( float z : { -1.55f, 1.55f } )
        {
            // From afar the front pair is smaller: a round face alone.
            wheels( 1.28f, far && z > 0.0f ? 0.69f : 0.82f, z, 0.42f );
            if ( !far ) wheels( 0.82f, 0.82f, z, 0.4f );
        }
        chassis( -2.3f, 2.3f, 0.95f );
        buildRounded( mb, 0.35f, 2.6f, 1.15f, 2.25f, 1.85f, 0.62f, 0.5f, body, far );
        if ( !far ) buildRounded( mb, -2.5f, -0.9f, 1.05f, 1.65f, 1.65f, 0.55f, 0.55f, body, far );
        buildCab( mb, 1.7f, -0.35f, Vector2{ 0.72f, 0.66f }, 1.3f, body, far );
        if ( !far )
            for ( float z : { -1.55f, 1.55f } ) guards( 1.25f, 0.82f, z, 0.24f, body );
        exhaust( 0.5f, 0.5f, 2.0f, 3.2f );
        lamps( 2.62f, 1.6f, 0.3f, -2.52f, 1.45f, 0.45f );
        return;
    }
    case TractorE::CRAWLER:
    {
        // Two tracks: long rounded loops with their wheels showing.
        for ( float side : { -1.0f, 1.0f } )
        {
            auto outline = [&]( float x )
            {
                return std::vector<Vector3>{ { x, 0.2f, -1.25f }, { x, 0.52f, -1.32f }, { x, 0.82f, -1.05f },
                                             { x, 0.8f, 0.95f },  { x, 0.56f, 1.3f },   { x, 0.2f, 1.2f },
                                             { x, 0.02f, 0.85f }, { x, 0.02f, -0.9f } };
            };
            mb.loft( { outline( side * 0.52f ), outline( side * 0.92f ) }, Color{ 34, 34, 36, 255 }, {}, 40.0f, true );
            if ( !far )
                for ( float z : { -0.9f, 0.0f, 0.85f } )
                    for ( int i = 0; i < 10; ++i )
                    {
                        const float a = Tau * i / 10.0f, b = Tau * ( i + 1 ) / 10.0f, x = side * 0.93f;
                        mb.tri( Vector3{ x, 0.42f, z }, Vector3{ x, 0.42f + 0.27f * std::sin( a ), z + 0.27f * std::cos( a ) },
                                Vector3{ x, 0.42f + 0.27f * std::sin( b ), z + 0.27f * std::cos( b ) }, rim );
                    }
        }
        buildRounded( mb, 0.1f, 1.5f, 0.7f, 1.45f, 1.3f, 0.42f, 0.36f, body, far );
        buildCab( mb, 0.95f, -0.6f, Vector2{ 0.5f, 0.55f }, 1.15f, body, far );
        exhaust( 0.3f, 0.5f, 1.4f, 2.3f );
        lamps( 1.515f, 1.1f, 0.2f, -1.2f, 1.0f, 0.4f );
        return;
    }
    case TractorE::BOXY:
    {
        wheels( 0.8f, 0.8f, -0.8f, 0.4f );
        wheels( 0.66f, 0.36f, 1.35f, 0.22f );
        guards( 0.78f, 0.8f, -0.8f, 0.2f, body );
        chassis( -0.8f, 1.55f, 0.62f );
        buildRounded( mb, 0.1f, 1.62f, 0.7f, 1.45f, 1.38f, 0.33f, 0.31f, body, far );
        // The plain square cab with its thick corners.
        mb.box( Vector3{ 0.0f, 1.3f, -0.6f }, Vector3{ 0.64f, 0.32f, 0.64f }, body, Mat{ 0.0f, 0.3f } );
        mb.box( Vector3{ 0.0f, 2.08f, -0.6f }, Vector3{ 0.58f, 0.46f, 0.58f }, Glass, Mat{ 0.0f, 0.7f } );
        mb.box( Vector3{ 0.0f, 2.62f, -0.6f }, Vector3{ 0.66f, 0.08f, 0.66f }, body, Mat{ 0.0f, 0.3f } );
        if ( !far )
            for ( float x : { -0.6f, 0.6f } )
                for ( float z : { -1.2f, 0.0f } )
                    mb.box( Vector3{ x, 2.08f, z }, Vector3{ 0.045f, 0.46f, 0.045f }, body );
        exhaust( 0.2f, 1.0f, 1.4f, 2.45f );
        lamps( 1.635f, 1.15f, 0.18f, -1.46f, 1.3f, 0.5f );
        return;
    }
    case TractorE::NARROW:
        wheels( 0.48f, 0.56f, -0.65f, 0.28f );
        wheels( 0.46f, 0.34f, 1.1f, 0.18f );
        guards( 0.48f, 0.56f, -0.65f, 0.15f, body );
        chassis( -0.65f, 1.2f, 0.5f );
        buildRounded( mb, 0.05f, 1.42f, 0.56f, 1.14f, 0.96f, 0.3f, 0.24f, body, far );
        seat( -0.55f, 0.98f );
        // The roll bar, bent over.
        for ( float side : { -1.0f, 1.0f } )
        {
            mb.tube( Vector3{ side * 0.42f, 0.9f, -1.05f }, Vector3{ side * 0.38f, 2.2f, -1.1f }, 0.045f, far ? 3 : 5, Iron );
            mb.tube( Vector3{ side * 0.38f, 2.2f, -1.1f }, Vector3{ 0.0f, 2.38f, -1.1f }, 0.045f, far ? 3 : 5, Iron );
        }
        exhaust( 0.33f, 0.3f, 1.0f, 1.55f );
        lamps( 1.435f, 0.82f, 0.14f, -1.12f, 1.0f, 0.42f );
        return;
    case TractorE::ALPINE:
    {
        for ( float z : { -0.75f, 0.95f } )
        {
            wheels( 1.12f, 0.5f, z, 0.24f );
            if ( !far ) wheels( 0.84f, 0.5f, z, 0.24f );
            guards( 0.98f, 0.5f, z, 0.3f, body );
        }
        chassis( -1.0f, 1.2f, 0.5f );
        buildRounded( mb, -1.1f, 0.1f, 0.62f, 1.12f, 1.05f, 0.5f, 0.5f, body, far );
        buildCab( mb, 1.05f, 0.45f, Vector2{ 0.58f, 0.55f }, 0.95f, body, far );
        // The mower bar in front, wider than the machine.
        mb.box( Vector3{ 0.0f, 0.18f, 1.55f }, Vector3{ 1.55f, 0.05f, 0.13f }, Color{ 150, 154, 160, 255 } );
        for ( float side : { -1.0f, 1.0f } )
            mb.tube( Vector3{ side * 0.4f, 0.55f, 1.0f }, Vector3{ side * 0.6f, 0.2f, 1.52f }, 0.04f, 3, Iron );
        lamps( 1.02f, 1.0f, 0.4f, -1.115f, 0.95f, 0.38f );
        return;
    }
    case TractorE::COMPACT:
        wheels( 0.52f, 0.46f, -0.45f, 0.24f );
        wheels( 0.48f, 0.3f, 0.95f, 0.16f );
        guards( 0.52f, 0.46f, -0.45f, 0.14f, body );
        chassis( -0.6f, 1.0f, 0.44f );
        buildRounded( mb, 0.1f, 1.22f, 0.5f, 1.02f, 0.9f, 0.27f, 0.24f, body, far );
        seat( -0.4f, 0.82f );
        // The rotary tiller under its round hood, behind.
        buildRounded( mb, -1.4f, -0.95f, 0.25f, 0.62f, 0.55f, 0.72f, 0.72f, body, far );
        if ( !far )
            for ( int i = 0; i < 5; ++i )
                mb.box( Vector3{ -0.55f + 0.275f * i, 0.16f, -1.18f }, Vector3{ 0.02f, 0.16f, 0.14f }, Iron );
        for ( float side : { -1.0f, 1.0f } )
            mb.tube( Vector3{ side * 0.36f, 0.6f, -0.75f }, Vector3{ side * 0.34f, 1.85f, -0.8f }, 0.03f, far ? 3 : 4, Iron );
        mb.box( Vector3{ 0.0f, 1.87f, -0.62f }, Vector3{ 0.4f, 0.03f, 0.3f }, Color{ 226, 222, 208, 255 } );
        lamps( 1.235f, 0.76f, 0.12f, -1.415f, 0.5f, 0.55f );
        return;
    case TractorE::CANOPY:
    {
        wheels( 0.72f, 0.66f, -0.7f, 0.34f );
        wheels( 0.62f, 0.36f, 1.2f, 0.18f );
        guards( 0.7f, 0.66f, -0.7f, 0.2f, body );
        chassis( -0.7f, 1.3f, 0.58f );
        buildRounded( mb, 0.1f, 1.45f, 0.66f, 1.22f, 1.12f, 0.27f, 0.24f, body, far );
        seat( -0.65f, 1.02f );
        // The sunshade on its poles, a fringe round it, pennants at the corners.
        const Color shade{ 226, 196, 92, 255 }, red{ 196, 56, 60, 255 }, green{ 70, 146, 100, 255 };
        for ( float x : { -0.66f, 0.66f } )
            for ( float z : { -1.3f, 0.05f } )
                mb.tube( Vector3{ x, 1.2f, z }, Vector3{ x, 2.55f, z }, 0.028f, 3, Iron );
        buildRounded( mb, -1.45f, 0.2f, 2.55f, 2.72f, 2.72f, 0.82f, 0.82f, shade, far );
        if ( !far )
            for ( float x : { -0.82f, 0.82f } )
            {
                mb.box( Vector3{ x, 2.52f, -0.62f }, Vector3{ 0.012f, 0.06f, 0.82f }, red );
                for ( float z : { -1.45f, 0.2f } )
                {
                    mb.tube( Vector3{ x, 2.7f, z }, Vector3{ x, 3.05f, z }, 0.012f, 3, Iron );
                    mb.tri( Vector3{ x, 3.05f, z }, Vector3{ x, 2.88f, z }, Vector3{ x, 2.96f, z - 0.34f }, z < 0 ? red : green );
                }
            }
        // Somebody riding along on the mudguard.
        if ( manned && !far )
        {   // A few blocks do for the one riding along.
            const Color shirt{ 214, 208, 196, 255 }, legs{ 90, 92, 110, 255 }, skin{ 160, 112, 80, 255 };
            mb.box( Vector3{ 0.74f, 1.72f, -0.75f }, Vector3{ 0.16f, 0.28f, 0.12f }, shirt );
            mb.box( Vector3{ 0.74f, 1.5f, -0.55f }, Vector3{ 0.14f, 0.07f, 0.24f }, legs );
            mb.box( Vector3{ 0.74f, 1.22f, -0.3f }, Vector3{ 0.12f, 0.26f, 0.07f }, legs );
            mb.box( Vector3{ 0.74f, 2.12f, -0.75f }, Vector3{ 0.1f, 0.11f, 0.1f }, skin );
            mb.box( Vector3{ 0.74f, 2.26f, -0.75f }, Vector3{ 0.13f, 0.06f, 0.13f }, red );
        }
        lamps( 1.465f, 0.95f, 0.14f, -1.32f, 1.28f, 0.7f );
        return;
    }
    case TractorE::TRICYCLE:
        wheels( 0.82f, 0.82f, -0.7f, 0.26f );
        wheels( 0.13f, 0.34f, 1.55f, 0.16f );
        guards( 0.8f, 0.82f, -0.7f, 0.15f, body );
        chassis( -0.75f, 1.0f, 0.82f );
        buildRounded( mb, 0.0f, 1.5f, 0.92f, 1.44f, 1.34f, 0.2f, 0.17f, body, far );
        mb.tube( Vector3{ 0.0f, 0.34f, 1.55f }, Vector3{ 0.0f, 0.95f, 1.42f }, 0.06f, far ? 3 : 5, Iron );
        seat( -0.95f, 1.28f );
        exhaust( 0.0f, 0.85f, 1.42f, 2.15f );
        lamps( 1.515f, 1.2f, 0.08f, -1.0f, 1.0f, 0.3f );
        return;
    case TractorE::VETERAN:
    default:
        wheels( 0.62f, 0.55f, -0.55f, 0.24f );
        wheels( 0.55f, 0.3f, 0.95f, 0.14f );
        guards( 0.6f, 0.55f, -0.55f, 0.2f, body );
        chassis( -0.55f, 1.0f, 0.46f );
        buildRounded( mb, 0.05f, 1.12f, 0.52f, 1.08f, 1.0f, 0.24f, 0.22f, body, far );
        seat( -0.55f, 0.9f );
        exhaust( 0.18f, 0.7f, 1.0f, 1.65f );
        lamps( 1.135f, 0.82f, 0.1f, -1.2f, 0.75f, 0.55f );
        return;
    }
}

void buildTrailer( MeshBuilder &mb, float z, Color body, Color load, float heap, CarDetailE d )
{
    const bool  far = d == CarDetailE::FAR;
    const float mid = z - 2.3f;
    if ( far )
    {   // A box, its heap and two round faces.
        mb.box( Vector3{ 0.0f, 1.2f, mid }, Vector3{ 1.02f, 0.42f, 1.55f }, body );
        for ( float side : { -1.0f, 1.0f } )
            buildWheelDisc( mb, Vector3{ side * 1.05f, 0.45f, mid - 0.3f }, 0.45f, 0.26f, body, far );
        if ( load.a && heap > 0.0f )
            mb.box( Vector3{ 0.0f, 1.62f + heap * 0.45f, mid }, Vector3{ 0.85f, heap * 0.45f, 1.35f }, load );
        return;
    }
    mb.tube( Vector3{ 0.0f, 0.62f, z }, Vector3{ 0.0f, 0.75f, z - 0.8f }, 0.05f, 4, Iron );
    mb.box( Vector3{ 0.0f, 0.85f, mid }, Vector3{ 0.95f, 0.07f, 1.55f }, Iron );
    for ( float side : { -1.0f, 1.0f } )
    {
        mb.box( Vector3{ side * 0.99f, 1.25f, mid }, Vector3{ 0.05f, 0.36f, 1.55f }, body, Mat{ 0.0f, 0.3f } );
        mb.box( Vector3{ 0.0f, 1.25f, mid + side * 1.53f }, Vector3{ 0.95f, 0.36f, 0.05f }, body, Mat{ 0.0f, 0.3f } );
        buildWheelDisc( mb, Vector3{ side * 0.88f, 0.45f, mid - 0.3f }, 0.45f, 0.26f, Color{ 170, 172, 174, 255 }, far );
    }
    if ( load.a && heap > 0.0f )
        buildRounded( mb, mid - 1.45f, mid + 1.45f, 1.55f, 1.55f + heap, 1.55f + heap, 0.92f, 0.92f, load, far );
}

}   // namespace sunstreak
