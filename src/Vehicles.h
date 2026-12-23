/**
 * @file Vehicles.h
 * @brief What drives besides the cars of CarBody.h, and the list of what the regions drive: lorries, buses, pickups,
 *        rickshaws, tractors and the rest, built at any detail.
 * @author Rene Weller
 */
#pragma once

#include "CarBody.h"
#include "Local.h"
#include "MeshBuilder.h"

#include <cstdint>
#include <functional>
#include <vector>

namespace sunstreak
{

/** @brief One vehicle a region drives. */
struct VehicleSpec
{
    const char                                      *m_name;     ///< what it is
    std::function<void( MeshBuilder &, CarDetailE )> m_build;    ///< builds it
    float                                            m_length;   ///< metres
    float                                            m_width;    ///< metres
    uint32_t                                         m_fleets;   ///< the regions it belongs to (a bit per FleetE)
    uint8_t                                          m_where;    ///< 0 anywhere, 1 in cities, 2 in the country
    float                                            m_pace;     ///< its speed against an ordinary car
    bool                                             m_truck;    ///< slow and long
};

/**
 * @brief The regional vehicles, in the order they join the traffic. The scooters stand between the two halves and are
 *        built in Models.cpp.
 * @param[in] second  the half after the scooters
 * @return the vehicles
 */
std::vector<VehicleSpec> regionalVehicles( bool second );

/**
 * @brief A tractor unit with its trailer, the everyday lorry.
 * @param[out] mb       where the triangles go
 * @param[in]  cab      the cab's colour
 * @param[in]  trailer  the trailer's
 * @param[in]  detail   how finely
 */
void buildSemi( MeshBuilder &mb, Color cab, Color trailer, CarDetailE detail );

/**
 * @brief Gives a vehicle a lamp or a plate's board wherever the renderer puts a glow or a plate and the body does not
 *        reach: brake lights, indicators, headlights, number plates.
 * @param[in,out] mb      the vehicle, facing +z
 * @param[in]     length  its length
 * @param[in]     width   its width
 * @param[in]     height  the height of its brake lights and indicators (0.7, a lorry's 1.05)
 */
void fitSignals( MeshBuilder &mb, float length, float width, float height );

/** @brief Who rides the scooters: the shirt and the helmet each wears (a thrown rider is dressed by them). */
struct ScooterRider
{
    Color m_shirt{};          ///< the shirt
    Color m_helmet{};         ///< the helmet
    bool  m_female = false;   ///< a woman
};

/**
 * @brief The riders of the three scooters.
 * @param[in] which  0..2
 * @return the rider
 */
ScooterRider scooterRider( int which );

/**
 * @brief A scooter: curved leg shield, footboard, seat, rounded tail, handlebar with mirrors, round headlight.
 * @param[out] mb      where the triangles go (facing +z, its wheels on y = 0)
 * @param[in]  paint   body colour
 * @param[in]  detail  how finely (NEAR or FAR)
 * @param[in]  rider   0..2 who rides it, below 0 nobody
 */
void buildScooter( MeshBuilder &mb, Color paint, CarDetailE detail, int rider = -1 );

}   // namespace sunstreak
