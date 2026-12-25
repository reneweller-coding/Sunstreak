/**
 * @file Everyday.cpp
 * @brief The bodies of the everyday cars and data/traffic.txt.
 * @author Rene Weller
 */
#include "Everyday.h"
#include "Where.h"

#include "Data.h"
#include "Rng.h"
#include "Vehicles.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <map>

namespace sunstreak
{

namespace
{

constexpr const char *BodyNames[] = { "hatch",   "saloon", "estate",    "suv",    "mpv",      "keicar",  "keivan",
                                      "coupe",   "oldsaloon", "pickup", "fullsize", "flatbed", "van" };   ///< BodyE

constexpr const char *TwoNames[] = { "scooter", "moto",  "tourer",    "electric",  "chopper", "enduro",
                                     "naked",   "sport", "adventure", "supermoto", "light",   "longfork",
                                     "bobber",  "bagger" };   ///< TwoE
static_assert( std::size( TwoNames ) == static_cast<size_t>( TwoE::COUNT ) );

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

/**
 * @brief Whether a mix names no kind of two-wheeler.
 * @param[in] m  the mix
 * @return true if it names none
 */
bool noKinds( const EverydayMix &m )
{
    return std::all_of( m.m_kinds.begin(), m.m_kinds.end(), []( float w ) { return w <= 0.0f; } );
}

/**
 * @brief The line of the whole country, or of its part of the world, that holds at a place.
 * @param[in] data   the lines
 * @param[in] place  the place
 * @return the most particular of them that names no region and no place, of equals the first; nullptr without one
 */
const EverydayLine *wideLine( const EverydayData &data, const PlaceIs &place )
{
    const EverydayLine *found = nullptr;
    int                 best = 0;
    for ( const EverydayLine &line : data.m_lines )
    {
        const int rank = whereRank( line.m_where, place );
        if ( rank <= 3 && rank > best ) best = rank, found = &line;
    }
    return found;
}

/**
 * @brief Resolves a place: the wide line's mix, then part by part what its region's and its own lines say.
 * @param[in,out] data   the data; its m_mixes grow
 * @param[in]     place  the place, a country or a fleet
 * @param[in,out] seen   the mixes made so far, by the lines they came from
 * @return its mix in data.m_mixes, or -1 where no wide line holds
 */
int resolve( EverydayData &data, const PlaceIs &place, std::map<std::array<const EverydayLine *, 7>, int> &seen )
{
    std::array<const EverydayLine *, 7> from{};   // the wide line, then who says each part over it
    std::array<int, 7>                  best{ 0, 3, 3, 3, 3, 3, 3 };
    for ( const EverydayLine &line : data.m_lines )
    {
        const int rank = whereRank( line.m_where, place );
        if ( rank <= 3 && rank > best[0] ) best[0] = rank, from[0] = &line;
        for ( size_t part = 0; part < 6; ++part )
            if ( rank > best[part + 1] && ( line.m_said & ( 1u << part ) ) ) best[part + 1] = rank, from[part + 1] = &line;
    }
    if ( !from[0] ) return -1;
    const auto [it, fresh] = seen.emplace( from, static_cast<int>( data.m_mixes.size() ) );
    if ( !fresh ) return it->second;
    EverydayResolved out;
    out.m_fleet = static_cast<FleetE>( std::max( 0, place.m_fleet ) );
    out.m_mix = from[0]->m_mix;
    EverydayMix &m = out.m_mix;
    if ( from[1] ) m.m_bodies = from[1]->m_mix.m_bodies;
    if ( from[2] ) m.m_paints = from[2]->m_mix.m_paints;
    if ( from[3] ) m.m_trucks = from[3]->m_mix.m_trucks;
    if ( from[4] ) m.m_local = from[4]->m_mix.m_local;
    if ( from[5] ) m.m_two = from[5]->m_mix.m_two;
    if ( from[6] ) m.m_kinds = from[6]->m_mix.m_kinds;
    if ( m.m_two > 0.0f && noKinds( m ) ) m.m_kinds[static_cast<size_t>( TwoE::SCOOTER )] = 1.0f;
    data.m_mixes.push_back( std::move( out ) );
    return it->second;
}

/**
 * @brief Gives the lines of countries what they leave to their fleets, then makes the mix of every fleet, country and
 *        place.
 * @param[in,out] data  the data, its lines read
 */
void settle( EverydayData &data )
{
    // A country that says nothing of two-wheelers, or not of their kinds (or "-" for its cars), has its fleet's.
    for ( EverydayLine &line : data.m_lines )
    {
        const WhereList &in = line.m_where.m_in;
        if ( !in.m_regions.empty() || !in.m_places.empty() ) continue;
        const EverydayLine *fleet = nullptr;
        if ( !in.m_countries.empty() )
        {
            PlaceIs abroad = countryPlace( countryAt( in.m_countries.front() ).m_name );
            abroad.m_country = -1;
            fleet = wideLine( data, abroad );
        }
        if ( !fleet ) continue;
        if ( !( line.m_said & PartBodies ) ) line.m_mix.m_bodies = fleet->m_mix.m_bodies;
        if ( !( line.m_said & PartPaints ) ) line.m_mix.m_paints = fleet->m_mix.m_paints;
        if ( !( line.m_said & PartTwo ) ) line.m_mix.m_two = fleet->m_mix.m_two;
        if ( !( line.m_said & PartKinds ) ) line.m_mix.m_kinds = fleet->m_mix.m_kinds;
    }
    std::map<std::array<const EverydayLine *, 7>, int> seen;
    for ( int f = 0; f < static_cast<int>( FleetE::COUNT ); ++f )
    {
        PlaceIs is;
        is.m_fleet = f;
        data.m_ofFleet.push_back( resolve( data, is, seen ) );
    }
    for ( int i = 0; i < countryTableSize(); ++i )
        data.m_ofCountry.push_back( resolve( data, countryPlace( countryAt( i ).m_name ), seen ) );
    for ( int i = 0; i < biomeCount(); ++i )
    {
        const BiomeDef &d = biomeDef( static_cast<BiomeE>( i ) );
        data.m_ofPlace.push_back( d.m_country ? resolve( data, d.m_is, seen ) : -1 );
        if ( d.m_country && d.m_is.m_region >= 0 && !data.m_ofRegion.count( d.m_is.m_region ) )
        {
            PlaceIs region = countryPlace( d.m_country );
            region.m_region = d.m_is.m_region;
            data.m_ofRegion[region.m_region] = resolve( data, region, seen );
        }
    }
}

/**
 * @brief The mix at a number of a table.
 * @param[in] data  the data
 * @param[in] of    m_ofPlace, m_ofCountry or m_ofFleet
 * @param[in] i     the number
 * @return the mix, or nullptr
 */
const EverydayMix *mixAt( const EverydayData &data, const std::vector<int> &of, int i )
{
    if ( i < 0 || i >= static_cast<int>( of.size() ) || of[static_cast<size_t>( i )] < 0 ) return nullptr;
    return &data.m_mixes[static_cast<size_t>( of[static_cast<size_t>( i )] )].m_mix;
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
        EverydayLine                   read;
        EverydayMix                   &mix = read.m_mix;
        mix.m_bodies.assign( static_cast<size_t>( BodyE::COUNT ), 0.0f );
        std::vector<std::pair<std::string, float>> bodies, paints;
        // A "-" leaves a part to the next wider line.
        auto part = [&]( size_t i, std::vector<std::pair<std::string, float>> &to, EverydayPartE said )
        {
            if ( splitLine( f[i], ' ' ) == std::vector<std::string>{ "-" } ) return true;
            read.m_said |= said;
            return weights( f[i], to );
        };
        bool good = f.size() >= 3 && part( 1, bodies, PartBodies ) && part( 2, paints, PartPaints );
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
            if ( !v.empty() && v[0] == "two" )
            {   // two N [KIND:WEIGHT ...]
                char *end = nullptr;
                mix.m_two = v.size() > 1 ? std::strtof( v[1].c_str(), &end ) : -1.0f;
                good = good && end && *end == 0 && mix.m_two >= 0.0f && mix.m_two <= TwoMostData;
                read.m_said |= PartTwo;
                std::string rest;
                for ( size_t k = 2; k < v.size(); ++k ) rest += v[k] + " ";
                std::vector<std::pair<std::string, float>> kinds;
                if ( !rest.empty() ) good = good && weights( rest, kinds );
                if ( !rest.empty() ) read.m_said |= PartKinds;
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
            if ( to ) read.m_said |= to == &mix.m_trucks ? PartTrucks : PartLocal;
            good = good && to && end && *end == 0 && *to >= 0.0f && *to <= 60.0f;
        }
        // Where it belongs, as every table writes it (data/README.txt).
        if ( !good || !parseWhere( f[0], read.m_where, "traffic.txt", line ) )
        {
            ++out.m_errors;
            continue;
        }
        out.m_lines.push_back( std::move( read ) );
    }
    settle( out );
    return out;
}

bool twoNamed( const std::string &name, TwoE &kind )
{
    const auto at = std::find_if( std::begin( TwoNames ), std::end( TwoNames ),
                                  [&]( const char *n ) { return name == n; } );
    if ( at == std::end( TwoNames ) ) return false;
    kind = static_cast<TwoE>( at - std::begin( TwoNames ) );
    return true;
}

const EverydayData &everydayData()
{
    static DataCache<EverydayData> cache;
    return cache.get( [] { return parseEveryday( dataText( "traffic.txt" ) ); } );
}

const EverydayMix *everydayMix( const EverydayData &data, const PlaceIs &place )
{
    if ( place.m_key >= 0 ) return mixAt( data, data.m_ofPlace, place.m_key );
    if ( const auto at = data.m_ofRegion.find( place.m_region ); at != data.m_ofRegion.end() && at->second >= 0 )
        return &data.m_mixes[static_cast<size_t>( at->second )].m_mix;
    if ( place.m_country >= 0 ) return mixAt( data, data.m_ofCountry, place.m_country );
    return mixAt( data, data.m_ofFleet, place.m_fleet );
}

int everydayRank( const EverydayData &data, const PlaceIs &place )
{
    int top = 0;
    for ( const EverydayLine &line : data.m_lines ) top = std::max( top, whereRank( line.m_where, place ) );
    return top;
}

const EverydayMix *everydayMix( const EverydayData &data, const char *country, FleetE fleet )
{
    const EverydayMix *mix = country ? mixAt( data, data.m_ofCountry, countryIndex( country ) ) : nullptr;
    return mix ? mix : mixAt( data, data.m_ofFleet, static_cast<int>( fleet ) );
}

std::vector<std::pair<BodyE, int>> everydayCombos( const EverydayData &data )
{
    std::vector<std::pair<BodyE, int>> out;
    for ( const auto &[fleet, mix] : data.m_mixes )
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
