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

constexpr const char *TwoNames[] = { "scooter", "moto", "tourer", "electric" };   ///< TwoE

const Color Dark{ 34, 34, 38, 255 };      ///< bumpers, beds, undersides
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
 * @brief The cab of the small lorry, over its front wheels.
 * @return the outline
 */
CarShape cabShape()
{
    CarShape s = outline( { { 0.86f, 0.76f, 0.38f, 1.0f },
                            { 1.0f, 0.78f, 0.34f, 1.03f },
                            { 2.05f, 0.78f, 0.34f, 1.02f },
                            { 2.3f, 0.75f, 0.38f, 0.92f } },
                          { { 0.88f, 0.76f, 1.02f, 0.76f, 1.02f },
                            { 0.93f, 0.76f, 1.02f, 0.72f, 1.93f },
                            { 1.72f, 0.76f, 1.01f, 0.70f, 1.93f },
                            { 2.2f, 0.75f, 0.98f, 0.75f, 0.98f } },
                          1.68f, 0.31f );
    s.m_wheelRear = -20.0f;   // they stand under the bed: no arch in the cab
    s.m_tail = LampE::TALL;
    s.m_grille = 0.3f;
    return s;
}

/**
 * @brief A small lorry with an open bed: a cab, the bed with its sides, four wheels, lamps at both ends.
 * @param[out] mb     where the triangles go
 * @param[in]  d      how finely
 */
void openBed( MeshBuilder &mb, CarDetailE d )
{
    const Color    paint = keyA();
    const CarShape shape = cabShape();
    Dress          dress;
    dress.m_cabin = keyB();
    buildCar( mb, shape, paint, d, dress, false );
    auto board = [&]( Vector3 at, Vector3 half, Color col )
    {
        if ( d == CarDetailE::FAR )
            mb.box( at, half, col, Mat{ 0.0f, 0.55f } );
        else
            mb.roundBox( at, half, 0.028f, col, Mat{ 0.0f, 0.55f } );
    };
    // The lorry's frame and bed: its floor, the sides, the board behind the cab and the tailgate.
    const float half = 0.78f, z0 = -2.3f, z1 = 0.84f, mid = ( z0 + z1 ) * 0.5f, deep = ( z1 - z0 ) * 0.5f;
    mb.box( { 0.0f, 0.5f, mid + 0.1f }, { 0.36f, 0.09f, deep + 0.05f }, Dark );
    mb.box( { 0.0f, 0.73f, mid }, { half - 0.02f, 0.06f, deep - 0.01f }, Dark );
    for ( float side : { -1.0f, 1.0f } )
    {
        board( { side * ( half - 0.035f ), 0.92f, mid }, { 0.035f, 0.18f, deep }, paint );
        mb.box( { side * ( half - 0.14f ), 0.62f, z0 - 0.004f }, { 0.09f, 0.05f, 0.014f }, Tail, Mat{ 0.5f, 0.3f } );
        placeWheel( mb, { side * ( half - 0.13f ), shape.m_wheelR, -1.45f }, shape.m_wheelR, Rim,
                    d == CarDetailE::FAR ? 0 : 1, 0.26f, 5, d == CarDetailE::FAR ? 0 : 14 );
        placeWheel( mb, { side * ( half - 0.13f ), shape.m_wheelR, shape.m_wheelFront }, shape.m_wheelR, Rim,
                    d == CarDetailE::FAR ? 0 : 1, 0.26f, 5, d == CarDetailE::FAR ? 0 : 14 );
    }
    board( { 0.0f, 0.92f, z0 + 0.035f }, { half - 0.05f, 0.18f, 0.035f }, paint );
    board( { 0.0f, 0.97f, z1 }, { half - 0.05f, 0.23f, 0.03f }, paint );
    mb.box( { 0.0f, 0.42f, z0 + 0.02f }, { half * 0.9f, 0.05f, 0.04f }, Dark );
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
        mix.m_two = -1.0f;   // not said: the fleet's (below)
        for ( size_t i = 3; i < f.size(); ++i )
        {
            const std::vector<std::string> w = splitLine( f[i], ' ' );
            std::vector<std::string>       v;
            for ( const std::string &s : w )
                if ( !s.empty() ) v.push_back( s );
            if ( !v.empty() && v[0] == "two" )
            {   // two N [KIND:WEIGHT ...]
                char *end = nullptr;
                mix.m_two = v.size() > 1 ? std::strtof( v[1].c_str(), &end ) : -1.0f;
                good = good && end && *end == 0 && mix.m_two >= 0.0f && mix.m_two <= TwoMostData;
                std::string rest;
                for ( size_t k = 2; k < v.size(); ++k ) rest += v[k] + " ";
                std::vector<std::pair<std::string, float>> kinds;
                if ( !rest.empty() ) good = good && weights( rest, kinds );
                for ( const auto &[name, weight] : kinds )
                {
                    const auto at = std::find_if( std::begin( TwoNames ), std::end( TwoNames ),
                                                  [&]( const char *n ) { return name == n; } );
                    if ( at == std::end( TwoNames ) )
                        good = false;
                    else
                        mix.m_kinds[static_cast<size_t>( at - std::begin( TwoNames ) )] = weight;
                }
                continue;
            }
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
    // A country that says nothing of two-wheelers, or not of their kinds, has its fleet's.
    auto unsaid = []( const EverydayMix &m )
    { return std::all_of( m.m_kinds.begin(), m.m_kinds.end(), []( float w ) { return w <= 0.0f; } ); };
    for ( const bool countries : { false, true } )
        for ( auto &[scope, mix] : out.m_mixes )
        {
            if ( ( scope.rfind( "country:", 0 ) == 0 ) != countries ) continue;
            const EverydayMix *fleet = nullptr;
            if ( countries )
                fleet = everydayMix( out, nullptr, countryInfo( scope.c_str() + 8 ).m_fleet );
            if ( mix.m_two < 0.0f ) mix.m_two = fleet ? fleet->m_two : 0.0f;
            if ( unsaid( mix ) && fleet ) mix.m_kinds = fleet->m_kinds;
            if ( mix.m_two > 0.0f && unsaid( mix ) ) mix.m_kinds[static_cast<size_t>( TwoE::SCOOTER )] = 1.0f;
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
    if ( body == BodyE::PICKUP ) return buildPickup( mb, keyA(), keyB(), 5.7f, detail );
    if ( body == BodyE::FLATBED ) return openBed( mb, detail );
    Dress dress;
    dress.m_cabin = keyB();
    buildCar( mb, shapeOf( body ), keyA(), detail, dress );
}

}   // namespace sunstreak
