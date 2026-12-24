/**
 * @file Riders.h
 * @brief The everyday two-wheelers of the traffic with their riders: how many there are (data/traffic.txt, "two"), who
 *        rides them in which part of the world, and the four machines.
 * @author Rene Weller
 */
#pragma once

#include "Biome.h"
#include "CarBody.h"
#include "Everyday.h"
#include "MeshBuilder.h"
#include "People.h"

#include <raylib.h>

#include <utility>
#include <vector>

namespace sunstreak
{

class Rng;

constexpr int   RideVariants = 4;          ///< how many riders a kind has in a part of the world
constexpr float TwoMost = 0.45f;           ///< never more of the vehicles are two-wheelers
constexpr float TwoTown = 1.3f;            ///< in towns more than the data says
constexpr float TwoCountry = 0.7f;         ///< on country roads fewer
constexpr float TwoWintry = 0.1f;          ///< in snow or near freezing a tenth of them
constexpr int   FlockLeast = 3;            ///< the smallest swarm
constexpr int   FlockMost = 7;             ///< and the greatest
constexpr float KerbRidersFrom = 18.0f;    ///< from so many per cent of two-wheelers on some keep to the kerb besides
constexpr float KerbRidersApart = 600.0f;  ///< metres from one to the next, by the per cent beyond (Vietnam: 22, India: 50)

/** @brief The size and the lamps of a kind of two-wheeler. */
struct TwoShape
{
    float   m_length;      ///< metres
    float   m_width;       ///< metres
    float   m_mass;        ///< with its rider (kg)
    float   m_pace;        ///< its speed against an ordinary car
    Vector3 m_tail;        ///< the tail and brake lamp
    Vector3 m_turnRear;    ///< the right rear indicator (the left one mirrors it)
    Vector3 m_turnFront;   ///< the right front one
    Vector3 m_head;        ///< the headlight
};

/** @brief One two-wheeler with who sits on it. */
struct Ride
{
    TwoE   m_kind = TwoE::SCOOTER;       ///< the machine
    FleetE m_fleet = FleetE::EUROPE;     ///< whose people ride it
    Color  m_paint{};                    ///< its paint
    bool   m_pillion = false;            ///< a passenger behind
    Look   m_look[2];                    ///< the rider and the passenger, adults both
    Color  m_helmet[2]{};                ///< their helmets (alpha 0: bare)
};

/**
 * @brief The size and the lamps of a kind.
 * @param[in] kind  which
 * @return them
 */
const TwoShape &twoShape( TwoE kind );

/**
 * @brief The share of the vehicles that are everyday two-wheelers.
 * @param[in] mix     the mix of the place
 * @param[in] town    in a town or on a wide road
 * @param[in] wintry  in snow or near freezing
 * @return 0..TwoMost
 */
float twoShare( const EverydayMix &mix, bool town, bool wintry );

/**
 * @brief Draws whether the next spawn is two-wheelers, so that of all the vehicles twoShare() are.
 * @param[in]     mix     the mix of the place
 * @param[in]     town    in a town or on a wide road
 * @param[in]     wintry  in snow or near freezing
 * @param[in]     flocks  they come in swarms (style SCOOTERS of roads.txt)
 * @param[in,out] rng     the draw
 * @return 0 none, else how many ride together
 */
int twoSpawn( const EverydayMix &mix, bool town, bool wintry, bool flocks, Rng &rng );

/**
 * @brief Draws a kind of two-wheeler by the mix's weights.
 * @param[in]     mix  the mix of the place
 * @param[in,out] rng  the draw
 * @return the kind
 */
TwoE pickTwo( const EverydayMix &mix, Rng &rng );

/**
 * @brief The kinds of two-wheelers and the parts of the world whose people some country's line sends out on them.
 * @param[in] data  data/traffic.txt
 * @return (kind, fleet) pairs, each once: the models to build
 */
std::vector<std::pair<TwoE, FleetE>> rideCombos( const EverydayData &data );

/**
 * @brief A two-wheeler with its rider: skin and clothes of the part of the world (data/people.txt), a helmet as is
 *        common there, in the last variant a passenger too.
 * @param[in] kind     the machine
 * @param[in] fleet    the part of the world
 * @param[in] variant  0..RideVariants-1
 * @return the two-wheeler and its people
 */
Ride makeRide( TwoE kind, FleetE fleet, int variant );

/**
 * @brief Builds a two-wheeler, facing +z with its wheels on y = 0.
 * @param[out] mb      where the triangles go
 * @param[in]  ride    which, and who
 * @param[in]  detail  how finely (NEAR or FAR)
 * @param[in]  ridden  with its people (else as they have left it)
 */
void buildRide( MeshBuilder &mb, const Ride &ride, CarDetailE detail, bool ridden );

}   // namespace sunstreak
