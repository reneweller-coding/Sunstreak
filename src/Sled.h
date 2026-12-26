/**
 * @file Sled.h
 * @brief The player's snowmobile (the Antarctic places), its rider in a thick parka, and the two-engined plane on skis
 *        that flies to and from that continent. Designs of our own.
 * @author Rene Weller
 */
#pragma once

#include "Riders.h"

#include <functional>
#include <vector>

namespace sunstreak
{

class MeshBuilder;

constexpr int   SledBeltFrames = 4;       ///< copies of the track's lugs, each a quarter of a spacing on: they run round
constexpr float SledBeltSpacing = 0.17f;  ///< metres from lug to lug
constexpr float SledLean = 0.17f;         ///< the most the machine leans into a bend (rad, 10 degrees)

/** @brief The snowmobile in the pieces that move on their own: facing +z, its skis and track on y = 0. */
struct SledParts
{
    MeshBuilder m_body;                   ///< cowl, windscreen, seat, track guides, rack, bag and can
    MeshBuilder m_bars;                   ///< the handlebar on its column
    MeshBuilder m_ski[2];                 ///< the left (+x) and the right ski about its own pivot
    MeshBuilder m_belt[SledBeltFrames];   ///< the track's lugs
    MeshBuilder m_rider;                  ///< the rider on the seat, the hands on the grips
    Vector3     m_skiAt[2]{};             ///< where the skis' pivots are
    Vector3     m_barsAt{};               ///< a point on the steering column
    float       m_rake = 0.0f;            ///< the column leans back by this (radians)
    Vector3     m_eyes{};                 ///< the rider's eyes, for the view from the saddle
};

/**
 * @brief Builds the snowmobile in its moving pieces.
 * @param[out] out     the pieces
 * @param[in]  paint   the player's paint (0..PaintCount-1): it colours the cowl and chooses one of three designs
 * @param[in]  detail  how finely (PLAYER or NEAR)
 */
void buildSledParts( SledParts &out, int paint, CarDetailE detail );

/**
 * @brief Builds the whole snowmobile as one mesh (ghosts, the model sheet).
 * @param[out] mb      where the triangles go
 * @param[in]  paint   the paint
 * @param[in]  ridden  with its rider
 * @param[in]  detail  how finely
 */
void buildSled( MeshBuilder &mb, int paint, bool ridden, CarDetailE detail );

/**
 * @brief The snowmobile's rider: a thick parka and a helmet (thrown off in a crash, they are dressed by it).
 * @param[in] paint  the paint: the parka stands out against it
 * @return the rider on a machine of the upright posture the sled's seat is built to
 */
Ride sledRide( int paint );

/**
 * @brief The snowmobile's size and lamps, as TwoShape says a two-wheeler's.
 * @return them
 */
const TwoShape &sledShape();

/**
 * @brief The two-engined plane on skis, facing +z, its skis on y = 0: a round fuselage, a high wing with two engines.
 * @param[out] mb      where the triangles go
 * @param[in]  turned  the propellers' blades' angle (radians)
 */
void buildSkiPlane( MeshBuilder &mb, float turned );

/**
 * @brief Floes and, every sixth, an iceberg strewn on the water (y = 0) on both sides of the way (the crossings to
 *        Antarctica; GameSled.cpp).
 * @param[out] mb        where the triangles go
 * @param[in]  count     how many
 * @param[in]  nearest   at least so far to a side
 * @param[in]  farthest  and at most
 * @param[in]  from      from this z
 * @param[in]  to        to this
 */
void buildIce( MeshBuilder &mb, int count, float nearest, float farthest, float from, float to );

/**
 * @brief The places a duel of two can be driven at: the eight classic ones and every one driven through, none of the
 *        ice (a duel is driven in the chosen vehicles).
 * @param[in] seen  whether a place has been driven through
 * @return their numbers
 */
std::vector<int> duelPlaces( const std::function<bool( int )> &seen );

}   // namespace sunstreak
