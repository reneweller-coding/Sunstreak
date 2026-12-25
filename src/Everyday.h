/**
 * @file Everyday.h
 * @brief The everyday cars of the regions: their bodies, and data/traffic.txt which says what is common where.
 * @author Rene Weller
 */
#pragma once

#include "Biome.h"
#include "CarBody.h"
#include "MeshBuilder.h"
#include "Where.h"

#include <raylib.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace sunstreak
{

class Rng;

/** @brief The bodies of everyday cars. */
enum class BodyE
{
    HATCH,       ///< a small or middle hatchback
    SALOON,      ///< a saloon
    ESTATE,      ///< an estate
    SUV,         ///< an off-roader, high and square-tailed
    MPV,         ///< a people carrier, one box
    KEICAR,      ///< a small boxy city car
    KEIVAN,      ///< a boxy little van
    COUPE,       ///< a low two-door
    OLDSALOON,   ///< an older angular saloon
    PICKUP,      ///< a big pickup with an open bed
    FULLSIZE,    ///< a long, wide saloon
    FLATBED,     ///< a small lorry with a low-sided open bed
    VAN,         ///< a closed van
    COUNT        ///< number of bodies
};

/** @brief The kinds of everyday two-wheelers (data/traffic.txt). */
enum class TwoE : uint8_t
{
    SCOOTER,    ///< a step-through scooter
    MOTO,       ///< a small upright motorcycle
    TOURER,     ///< a bigger touring or sports motorcycle
    ELECTRIC,   ///< an electric scooter without exhaust
    CHOPPER,    ///< a long, low cruiser with deep mudguards and a big V-twin
    ENDURO,     ///< a light, tall trail motorcycle on knobbly tyres
    NAKED,      ///< a street motorcycle without a fairing
    SPORT,      ///< a supersport, fully faired
    ADVENTURE,  ///< a big touring enduro with a beak, a screen and cases
    SUPERMOTO,  ///< an enduro on wide road wheels
    LIGHT,      ///< a 125 for learners
    LONGFORK,   ///< a chopper: a very long raked fork, a high bar, a thin front and a fat rear wheel, no rear springs
    BOBBER,     ///< stripped bare: one seat, short mudguards, a low bar, fat tyres
    BAGGER,     ///< a heavy tourer: a wide fairing on the fork, floorboards, long hard cases
    COUNT       ///< number of kinds
};

constexpr float TwoMostData = 45.0f;   ///< the greatest per cent a line of data/traffic.txt may say

/**
 * @brief The kind of two-wheeler a word names, as data/traffic.txt writes them.
 * @param[in]  name  the word
 * @param[out] kind  the kind (left as it is where there is none)
 * @return false if the word names none
 */
bool twoNamed( const std::string &name, TwoE &kind );

/** @brief A paint of the traffic: the body and the roof (the same where it is one colour). */
struct EverydayPaint
{
    std::string m_name;   ///< as data/traffic.txt writes it
    Color       m_body{};   ///< the body
    Color       m_roof{};   ///< the roof and the pillars
};

/** @brief What is common in a fleet, a country, a region or at a place. */
struct EverydayMix
{
    std::vector<float>                  m_bodies;       ///< a weight per BodyE
    std::vector<std::pair<int, float>>  m_paints;       ///< paint (everydayPaints()) and its weight
    float                               m_trucks = 14.0f;   ///< per cent of lorries
    float                               m_local = 38.0f;    ///< per cent of the fleet's own models (Traffic.cpp)
    float                               m_two = 0.0f;       ///< per cent of the vehicles that are everyday two-wheelers
    std::array<float, static_cast<size_t>( TwoE::COUNT )> m_kinds{};   ///< a weight per TwoE
};

/** @brief The parts of a mix a line can say, each on its own. */
enum EverydayPartE : unsigned
{
    PartBodies = 1u << 0,   ///< the bodies
    PartPaints = 1u << 1,   ///< the paints
    PartTrucks = 1u << 2,   ///< "trucks N"
    PartLocal  = 1u << 3,   ///< "local N"
    PartTwo    = 1u << 4,   ///< the share of "two N"
    PartKinds  = 1u << 5    ///< the kinds of "two N"
};

/** @brief One "mix" line. */
struct EverydayLine
{
    Where       m_where;      ///< where it belongs
    EverydayMix m_mix;        ///< what it says
    unsigned    m_said = 0;   ///< which parts it says (EverydayPartE)
};

/** @brief What the lines together make of a fleet, a country or a place. */
struct EverydayResolved
{
    FleetE      m_fleet = FleetE::EUROPE;   ///< the part of the world it drives in
    EverydayMix m_mix;                      ///< its mix
};

/** @brief The whole of data/traffic.txt. */
struct EverydayData
{
    std::vector<EverydayPaint>    m_paints;      ///< the paints
    std::vector<EverydayLine>     m_lines;       ///< the "mix" lines, as written
    std::vector<EverydayResolved> m_mixes;       ///< every mix that drives somewhere, each once
    std::vector<int>              m_ofPlace;     ///< per biome its mix in m_mixes (-1: none)
    std::vector<int>              m_ofCountry;   ///< per countryIndex() the country's (-1: none)
    std::vector<int>              m_ofFleet;     ///< per FleetE the fleet's (-1: none)
    std::map<int, int>            m_ofRegion;    ///< per regionIndex() the region's (-1: none)
    int                           m_errors = 0;  ///< lines that did not read
};

/**
 * @brief A body's name in data/traffic.txt.
 * @param[in] body  the body
 * @return its name
 */
const char *bodyName( BodyE body );

/**
 * @brief Reads data/traffic.txt's lines.
 * @param[in] text  the file
 * @return what it says, and how many lines did not read
 */
EverydayData parseEveryday( const std::string &text );

/**
 * @brief data/traffic.txt, read once and again after the data was reloaded.
 * @return the data
 */
const EverydayData &everydayData();

/**
 * @brief The mix of a place: the country's line, else its fleet's, and over it what the lines of its region and of the
 *        place itself say, part by part.
 * @param[in] data   the data
 * @param[in] place  the place (without a biome number: its region's, else its country's, without a country its fleet's)
 * @return the mix, or nullptr where nothing is said (today's mix stays)
 */
const EverydayMix *everydayMix( const EverydayData &data, const PlaceIs &place );

/**
 * @brief How particular the lines are that make a place's mix.
 * @param[in] data   the data
 * @param[in] place  the place
 * @return whereRank() of the most particular line that belongs there, 0 without one
 */
int everydayRank( const EverydayData &data, const PlaceIs &place );

/**
 * @brief The mix of a country as a whole: the country's line, else its fleet's.
 * @param[in] data     the data
 * @param[in] country  the country's name (nullptr: a place off the map)
 * @param[in] fleet    its fleet
 * @return the mix, or nullptr where nothing is said (today's mix stays)
 */
const EverydayMix *everydayMix( const EverydayData &data, const char *country, FleetE fleet );

/**
 * @brief Every body in every paint some line asks for: the models to build.
 * @param[in] data  the data
 * @return (body, paint) pairs, each once
 */
std::vector<std::pair<BodyE, int>> everydayCombos( const EverydayData &data );

/**
 * @brief Draws one car of a mix.
 * @param[in]     mix  the mix
 * @param[in,out] rng  the draw
 * @return body and paint
 */
std::pair<BodyE, int> pickEveryday( const EverydayMix &mix, Rng &rng );

/**
 * @brief The everyday car parked at a spot: the same for the same hash.
 * @param[in] mix   the mix of the place
 * @param[in] hash  the spot's hash
 * @return body and paint
 */
std::pair<BodyE, int> parkedCar( const EverydayMix &mix, uint64_t hash );

/**
 * @brief Builds a body in the key colours: keyA() the body, keyB() the roof.
 * @param[out] mb      where the triangles go (facing +z, centred, wheels on y = 0)
 * @param[in]  body    which
 * @param[in]  detail  how finely (NEAR, PARKED or FAR)
 */
void buildEveryday( MeshBuilder &mb, BodyE body, CarDetailE detail );

}   // namespace sunstreak
