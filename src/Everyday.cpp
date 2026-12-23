/**
 * @file Everyday.cpp
 * @brief The bodies of the everyday cars and data/traffic.txt.
 * @author Rene Weller
 */
#include "Everyday.h"

#include "Data.h"
#include "Rng.h"
#include "Vehicles.h"

#include <algorithm>
#include <cstdlib>

namespace sunstreak
{

namespace
{

constexpr const char *BodyNames[] = { "hatch",   "saloon", "estate",    "suv",    "mpv",      "keicar",  "keivan",
                                      "coupe",   "oldsaloon", "pickup", "fullsize", "flatbed", "van" };   ///< BodyE

const Color Dark{ 34, 34, 38, 255 };      ///< bumpers, beds, undersides
const Color Window{ 30, 40, 56, 255 };    ///< glass
const Color Head{ 255, 246, 224, 255 };   ///< headlights
const Color Tail{ 255, 24, 24, 255 };     ///< tail lights
const Color Rim{ 170, 172, 178, 255 };    ///< rims

/**
 * @brief A car of an outline.
 * @param[in] body   the stations of the body, rear to front
 * @param[in] cabin  the four of the greenhouse
 * @param[in] axle   the axles' distance from the middle
 * @param[in] wheel  the wheel radius
 * @return the shape
 */
CarShape outline( std::vector<Station> body, std::vector<CabinStation> cabin, float axle, float wheel )
{
    CarShape s;
    s.m_body = std::move( body );
    s.m_cabin = std::move( cabin );
    s.m_wheelFront = axle;
    s.m_wheelRear = -axle;
    s.m_wheelR = wheel;
    return s;
}

/**
 * @brief The outline of a body built by buildCar().
 * @param[in] body  which (not PICKUP or FLATBED)
 * @return the shape
 */
CarShape shapeOf( BodyE body )
{
    switch ( body )
    {
    case BodyE::HATCH: return hatchShape();
    case BodyE::ESTATE: return estateShape();
    case BodyE::VAN: return vanShape();
    case BodyE::SUV:
    {
        CarShape s = outline( { { -2.25f, 0.93f, 0.46f, 1.14f },
                                { -2.05f, 0.96f, 0.40f, 1.20f },
                                { 1.25f, 0.96f, 0.40f, 1.16f },
                                { 2.15f, 0.92f, 0.44f, 1.04f },
                                { 2.3f, 0.92f, 0.52f, 0.98f } },
                              { { -2.2f, 0.90f, 1.18f, 0.90f, 1.18f },
                                { -2.1f, 0.90f, 1.18f, 0.82f, 1.86f },
                                { 0.45f, 0.90f, 1.16f, 0.80f, 1.86f },
                                { 1.05f, 0.90f, 1.14f, 0.88f, 1.14f } },
                              1.4f, 0.40f );
        s.m_tail = LampE::TALL;
        s.m_grille = 1.0f;
        return s;
    }
    case BodyE::MPV:
    {
        CarShape s = outline( { { -2.2f, 0.88f, 0.34f, 1.02f },
                                { -2.0f, 0.90f, 0.28f, 1.06f },
                                { 1.5f, 0.90f, 0.28f, 0.98f },
                                { 2.15f, 0.84f, 0.34f, 0.82f },
                                { 2.3f, 0.86f, 0.42f, 0.76f } },
                              { { -2.15f, 0.84f, 1.05f, 0.84f, 1.05f },
                                { -2.05f, 0.84f, 1.05f, 0.76f, 1.76f },
                                { 0.55f, 0.84f, 1.02f, 0.74f, 1.76f },
                                { 1.7f, 0.82f, 0.94f, 0.82f, 0.94f } },
                              1.45f, 0.32f );
        s.m_tail = LampE::TALL;
        return s;
    }
    case BodyE::KEICAR:
    {
        CarShape s = outline( { { -1.65f, 0.72f, 0.34f, 0.98f },
                                { -1.5f, 0.74f, 0.27f, 1.02f },
                                { 1.05f, 0.74f, 0.27f, 0.94f },
                                { 1.6f, 0.70f, 0.32f, 0.82f },
                                { 1.7f, 0.72f, 0.40f, 0.78f } },
                              { { -1.62f, 0.70f, 1.0f, 0.70f, 1.0f },
                                { -1.56f, 0.70f, 1.0f, 0.66f, 1.74f },
                                { 0.45f, 0.70f, 0.98f, 0.64f, 1.74f },
                                { 1.02f, 0.70f, 0.94f, 0.70f, 0.94f } },
                              1.18f, 0.28f );
        s.m_tail = LampE::TALL;
        s.m_head = LampE::ROUND;
        return s;
    }
    case BodyE::KEIVAN:
    {
        CarShape s = outline( { { -1.68f, 0.73f, 0.36f, 1.0f }, { 1.45f, 0.73f, 0.36f, 1.0f },
                                { 1.7f, 0.72f, 0.38f, 0.9f } },
                              { { -1.67f, 0.72f, 1.0f, 0.72f, 1.0f },
                                { -1.64f, 0.72f, 1.0f, 0.69f, 1.9f },
                                { 1.3f, 0.72f, 1.0f, 0.68f, 1.9f },
                                { 1.62f, 0.72f, 1.0f, 0.72f, 1.0f } },
                              1.15f, 0.27f );
        s.m_tail = LampE::TALL;
        s.m_grille = 0.3f;
        return s;
    }
    case BodyE::COUPE:
    {
        CarShape s = outline( { { -2.15f, 0.88f, 0.32f, 0.88f },
                                { -1.8f, 0.92f, 0.26f, 0.92f },
                                { 1.3f, 0.92f, 0.26f, 0.84f },
                                { 2.1f, 0.84f, 0.30f, 0.68f },
                                { 2.25f, 0.84f, 0.34f, 0.62f } },
                              { { -1.75f, 0.80f, 0.92f, 0.80f, 0.92f },
                                { -0.7f, 0.80f, 0.92f, 0.66f, 1.29f },
                                { 0.15f, 0.80f, 0.88f, 0.66f, 1.30f },
                                { 1.05f, 0.80f, 0.86f, 0.80f, 0.86f } },
                              1.42f, 0.33f );
        s.m_twoDoor = true;
        s.m_head = LampE::SLIM;
        s.m_tail = LampE::SLIM;
        return s;
    }
    case BodyE::OLDSALOON:
    {
        CarShape s = outline( { { -2.15f, 0.82f, 0.36f, 0.96f },
                                { -2.05f, 0.83f, 0.30f, 0.98f },
                                { 1.95f, 0.83f, 0.30f, 0.94f },
                                { 2.15f, 0.82f, 0.36f, 0.90f } },
                              { { -1.25f, 0.78f, 0.98f, 0.78f, 0.98f },
                                { -1.1f, 0.78f, 0.98f, 0.73f, 1.48f },
                                { 0.6f, 0.78f, 0.96f, 0.73f, 1.48f },
                                { 0.85f, 0.78f, 0.96f, 0.78f, 0.96f } },
                              1.32f, 0.31f );
        s.m_head = LampE::ROUND;
        s.m_grille = 1.0f;
        return s;
    }
    case BodyE::FULLSIZE:
    {
        CarShape s = outline( { { -2.65f, 0.94f, 0.34f, 0.96f },
                                { -2.3f, 0.98f, 0.28f, 1.0f },
                                { 1.6f, 0.98f, 0.28f, 0.96f },
                                { 2.5f, 0.92f, 0.34f, 0.82f },
                                { 2.65f, 0.94f, 0.40f, 0.78f } },
                              { { -1.55f, 0.88f, 1.0f, 0.88f, 1.0f },
                                { -0.95f, 0.90f, 0.99f, 0.76f, 1.45f },
                                { 0.4f, 0.90f, 0.97f, 0.76f, 1.47f },
                                { 1.15f, 0.88f, 0.98f, 0.88f, 0.98f } },
                              1.7f, 0.35f );
        s.m_grille = 1.0f;
        return s;
    }
    default: return saloonShape();
    }
}

/**
 * @brief A big pickup or a small lorry with an open bed: a cab, the bed with its sides, four wheels, lamps at both ends.
 * @param[out] mb     where the triangles go
 * @param[in]  lorry  the small lorry, its cab over the front wheels
 * @param[in]  d      how finely
 */
void openBed( MeshBuilder &mb, bool lorry, CarDetailE d )
{
    const Color paint = keyA(), roof = keyB();
    const bool  far = d == CarDetailE::FAR;
    const float half = lorry ? 0.78f : 0.99f, length = lorry ? 4.6f : 5.7f, wheel = lorry ? 0.31f : 0.42f;
    const float z0 = -length * 0.5f, z1 = length * 0.5f, floor = wheel + 0.02f, deck = lorry ? 0.78f : 0.86f;
    const float back = lorry ? z1 - 1.45f : z1 - 3.05f;   // where the cab ends and the bed begins
    const float cabFront = lorry ? z1 - 0.02f : z1 - 1.45f, top = lorry ? 1.95f : 1.98f;

    // A shell's rounded box up close, a plain one from afar and where many stand parked.
    auto shell = [&]( Vector3 at, Vector3 size, Color col )
    {
        if ( d != CarDetailE::NEAR )
            mb.box( at, size, col, Mat{ 0.0f, 0.55f } );
        else
            buildShellBody( mb, at, size, col, col, d );
    };
    // The frame, the cab's lower half and (the pickup's) nose.
    mb.box( { 0.0f, floor, 0.0f }, { half - 0.22f, 0.1f, length * 0.5f - 0.12f }, Dark );
    shell( { 0.0f, ( floor + 1.14f ) * 0.5f, ( back + cabFront ) * 0.5f },
           { half, ( 1.14f - floor ) * 0.5f, ( cabFront - back ) * 0.5f }, paint );
    if ( !lorry )
        shell( { 0.0f, ( floor + 1.14f ) * 0.5f, ( cabFront + z1 ) * 0.5f - 0.04f },
               { half - 0.01f, ( 1.14f - floor ) * 0.5f - 0.015f, ( z1 - cabFront ) * 0.5f + 0.04f }, paint );
    // Glass all round between corner posts, the roof on top.
    const float gy = 1.14f + ( top - 1.14f ) * 0.45f, gh = ( top - 1.14f ) * 0.45f;
    const float mid = ( back + cabFront ) * 0.5f, deep = ( cabFront - back ) * 0.5f;
    mb.box( { 0.0f, gy, mid - 0.04f }, { half - 0.09f, gh + 0.02f, deep - 0.1f }, Window, Mat{ 0.0f, 0.9f } );
    for ( float side : { -1.0f, 1.0f } )
        for ( float z : { back + 0.12f, cabFront - 0.16f } )
            mb.box( { side * ( half - 0.1f ), gy, z }, { 0.045f, gh + 0.01f, 0.06f }, roof, Mat{ 0.0f, 0.55f } );
    shell( { 0.0f, top - 0.07f, mid - 0.04f }, { half - 0.06f, 0.09f, deep - 0.05f }, roof );
    // The bed: its floor, sides and tailgate.
    const float bed = ( z0 + back ) * 0.5f, bedDeep = ( back - z0 ) * 0.5f, wall = lorry ? 0.17f : 0.22f;
    mb.box( { 0.0f, deck - 0.05f, bed }, { half - 0.02f, 0.06f, bedDeep - 0.01f }, Dark );
    for ( float side : { -1.0f, 1.0f } )
        mb.box( { side * ( half - 0.045f ), deck + wall, bed }, { 0.04f, wall, bedDeep - 0.02f }, paint, Mat{ 0.0f, 0.55f } );
    mb.box( { 0.0f, deck + wall - 0.01f, z0 + 0.045f }, { half - 0.09f, wall, 0.04f }, paint, Mat{ 0.0f, 0.55f } );
    if ( !lorry )   // the pickup's flanks reach down to the frame
        for ( float side : { -1.0f, 1.0f } )
            mb.box( { side * ( half - 0.06f ), ( floor + deck ) * 0.5f, bed }, { 0.05f, ( deck - floor ) * 0.5f, bedDeep - 0.03f },
                    paint, Mat{ 0.0f, 0.55f } );
    // Bumpers, the grille, lamps.
    mb.box( { 0.0f, floor + 0.06f, z1 + 0.02f }, { half * 0.95f, 0.08f, 0.05f }, Dark );
    mb.box( { 0.0f, floor + 0.06f, z0 }, { half * 0.95f, 0.07f, 0.04f }, Dark );
    mb.box( { 0.0f, floor + 0.3f, z1 + 0.004f }, { half * 0.42f, 0.11f, 0.008f }, Dark, Mat{ 0.0f, 0.75f } );
    for ( float side : { -1.0f, 1.0f } )
    {
        mb.box( { side * half * 0.68f, floor + 0.32f, z1 + 0.008f }, { 0.11f, 0.08f, 0.012f }, Head, Mat{ 0.7f, 0.3f } );
        mb.box( { side * ( half - 0.1f ), deck + 0.04f, z0 - 0.004f }, { 0.07f, 0.13f, 0.012f }, Tail, Mat{ 0.5f, 0.3f } );
        if ( d == CarDetailE::NEAR )
        {
            mb.box( { side * ( half + 0.08f ), 1.25f, cabFront - 0.14f }, { 0.09f, 0.012f, 0.012f }, Dark );
            mb.box( { side * ( half + 0.17f ), 1.2f, cabFront - 0.14f }, { 0.035f, 0.12f, 0.055f }, Dark );
        }
    }
    const float front = lorry ? z1 - 0.62f : z1 - 0.95f, rear = z0 + ( lorry ? 0.85f : 1.15f );
    for ( float z : { front, rear } )
        for ( float side : { -1.0f, 1.0f } )
            placeWheel( mb, { side * ( half - 0.1f ), wheel, z }, wheel, Rim, d == CarDetailE::NEAR ? 1 : 0, 0.26f );
}

/**
 * @brief Splits a list "name:weight name:weight".
 * @param[in]  text  the field
 * @param[out] out   the pairs
 * @return false if a word is no name with a positive weight, or the list is empty
 */
bool weights( const std::string &text, std::vector<std::pair<std::string, float>> &out )
{
    for ( const std::string &w : splitLine( text, ' ' ) )
    {
        if ( w.empty() ) continue;
        const size_t colon = w.find( ':' );
        if ( colon == std::string::npos ) return false;
        char       *end = nullptr;
        const float v = std::strtof( w.c_str() + colon + 1, &end );
        if ( !end || *end != 0 || !( v > 0.0f ) ) return false;
        out.push_back( { w.substr( 0, colon ), v } );
    }
    return !out.empty();
}

/**
 * @brief A colour written RRGGBB.
 * @param[in]  word  the word
 * @param[out] col   the colour
 * @return false if it is none
 */
bool hex( const std::string &word, Color &col )
{
    char               *end = nullptr;
    const unsigned long v = std::strtoul( word.c_str(), &end, 16 );
    if ( word.size() != 6 || !end || *end != 0 ) return false;
    col = Color{ static_cast<unsigned char>( v >> 16 & 255 ), static_cast<unsigned char>( v >> 8 & 255 ),
                 static_cast<unsigned char>( v & 255 ), 255 };
    return true;
}

}   // namespace

const char *bodyName( BodyE body )
{
    return BodyNames[static_cast<int>( body )];
}

EverydayData parseEveryday( const std::string &text )
{
    EverydayData out;
    for ( const std::string &line : dataLines( text ) )
    {
        if ( line.rfind( "paint ", 0 ) == 0 )
        {
            std::vector<std::string> w;
            for ( const std::string &s : splitLine( line.substr( 6 ), ' ' ) )
                if ( !s.empty() ) w.push_back( s );
            EverydayPaint p;
            if ( ( w.size() == 2 || w.size() == 3 ) && hex( w[1], p.m_body ) && hex( w.back(), p.m_roof ) )
            {
                p.m_name = w[0];
                out.m_paints.push_back( p );
            }
            else
                ++out.m_errors;
            continue;
        }
        if ( line.rfind( "mix ", 0 ) != 0 )
        {
            ++out.m_errors;
            continue;
        }
        const std::vector<std::string> f = splitLine( line.substr( 4 ), '|' );
        EverydayMix                    mix;
        mix.m_bodies.assign( static_cast<size_t>( BodyE::COUNT ), 0.0f );
        std::vector<std::pair<std::string, float>> bodies, paints;
        bool good = f.size() >= 3 && weights( f[1], bodies ) && weights( f[2], paints );
        for ( const auto &[name, weight] : bodies )
        {
            const auto at = std::find_if( std::begin( BodyNames ), std::end( BodyNames ),
                                          [&]( const char *n ) { return name == n; } );
            if ( at == std::end( BodyNames ) )
                good = false;
            else
                mix.m_bodies[static_cast<size_t>( at - std::begin( BodyNames ) )] = weight;
        }
        for ( const auto &[name, weight] : paints )
        {
            const auto at = std::find_if( out.m_paints.begin(), out.m_paints.end(),
                                          [&]( const EverydayPaint &p ) { return p.m_name == name; } );
            if ( at == out.m_paints.end() )
                good = false;
            else
                mix.m_paints.push_back( { static_cast<int>( at - out.m_paints.begin() ), weight } );
        }
        for ( size_t i = 3; i < f.size(); ++i )
        {
            const std::vector<std::string> w = splitLine( f[i], ' ' );
            std::vector<std::string>       v;
            for ( const std::string &s : w )
                if ( !s.empty() ) v.push_back( s );
            float *to = v.size() == 2 && v[0] == "trucks" ? &mix.m_trucks : v.size() == 2 && v[0] == "local" ? &mix.m_local
                                                                                                          : nullptr;
            char *end = nullptr;
            if ( to ) *to = std::strtof( v[1].c_str(), &end );
            good = good && to && end && *end == 0 && *to >= 0.0f && *to <= 60.0f;
        }
        // Scopes: fleet:NAME or country:NAME, several names after one colon.
        const std::string scope = f.empty() ? std::string() : f[0];
        const size_t      colon = scope.find( ':' );
        const std::string kind = colon == std::string::npos ? std::string() : scope.substr( 0, colon );
        if ( !good || ( kind != "fleet" && kind != "country" ) )
        {
            ++out.m_errors;
            continue;
        }
        for ( const std::string &name : splitLine( scope.substr( colon + 1 ), ',' ) )
        {
            bool known = false;
            if ( kind == "fleet" )
                for ( int k = 0; k < static_cast<int>( FleetE::COUNT ); ++k )
                    known = known || name == fleetName( static_cast<FleetE>( k ) );
            else
                known = countryIndex( name.c_str() ) >= 0;
            if ( known )
                out.m_mixes.push_back( { kind + ":" + name, mix } );
            else
                ++out.m_errors;
        }
    }
    return out;
}

const EverydayData &everydayData()
{
    static DataCache<EverydayData> cache;
    return cache.get( [] { return parseEveryday( dataText( "traffic.txt" ) ); } );
}

const EverydayMix *everydayMix( const EverydayData &data, const char *country, FleetE fleet )
{
    for ( const std::string &want :
          { country ? "country:" + std::string( country ) : std::string(), std::string( "fleet:" ) + fleetName( fleet ) } )
        for ( const auto &[scope, mix] : data.m_mixes )
            if ( scope == want ) return &mix;
    return nullptr;
}

std::vector<std::pair<BodyE, int>> everydayCombos( const EverydayData &data )
{
    std::vector<std::pair<BodyE, int>> out;
    for ( const auto &[scope, mix] : data.m_mixes )
        for ( int b = 0; b < static_cast<int>( BodyE::COUNT ); ++b )
            for ( const auto &[paint, weight] : mix.m_paints )
            {
                const std::pair<BodyE, int> one{ static_cast<BodyE>( b ), paint };
                if ( mix.m_bodies[static_cast<size_t>( b )] > 0.0f && std::find( out.begin(), out.end(), one ) == out.end() )
                    out.push_back( one );
            }
    return out;
}

std::pair<BodyE, int> pickEveryday( const EverydayMix &mix, Rng &rng )
{
    float all = 0.0f;
    for ( float w : mix.m_bodies ) all += w;
    float at = rng.range( 0.0f, all );
    int   body = 0;
    for ( int b = 0; b < static_cast<int>( BodyE::COUNT ); ++b )
    {
        const float w = mix.m_bodies[static_cast<size_t>( b )];
        if ( w <= 0.0f ) continue;
        body = b;
        if ( at < w ) break;
        at -= w;
    }
    all = 0.0f;
    for ( const auto &p : mix.m_paints ) all += p.second;
    at = rng.range( 0.0f, all );
    int paint = mix.m_paints.empty() ? 0 : mix.m_paints.back().first;
    for ( const auto &p : mix.m_paints )
    {
        if ( at < p.second )
        {
            paint = p.first;
            break;
        }
        at -= p.second;
    }
    return { static_cast<BodyE>( body ), paint };
}

std::pair<BodyE, int> parkedCar( const EverydayMix &mix, uint64_t hash )
{
    Rng rng( hash );
    return pickEveryday( mix, rng );
}

void buildEveryday( MeshBuilder &mb, BodyE body, CarDetailE detail )
{
    if ( body == BodyE::PICKUP || body == BodyE::FLATBED )
    {
        openBed( mb, body == BodyE::FLATBED, detail );
        return;
    }
    Dress dress;
    dress.m_cabin = keyB();
    buildCar( mb, shapeOf( body ), keyA(), detail, dress );
}

}   // namespace sunstreak
