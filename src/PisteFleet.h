/**
 * @file PisteFleet.h
 * @brief What drives over the ice (BiomeDef::m_piste): snowmobiles, a tracked carrier, a groomer, a tractor train with
 *        its sledges and a van on balloon tyres. All our own designs.
 * @author Rene Weller
 */
#pragma once

#include "Vehicles.h"

#include <vector>

namespace sunstreak
{

/** @brief Which vehicle of the ice a traffic model is (VehicleModel::m_ice). */
enum class IceE : int8_t
{
    NONE = -1,   ///< none: an ordinary vehicle
    SLED,        ///< a snowmobile with its rider
    CARRIER,     ///< a tracked carrier with a round cabin
    GROOMER,     ///< a groomer with its blade
    TRAIN,       ///< a tractor train
    BALLOON,     ///< a six-wheeled van on balloon tyres
};

/** @brief One vehicle of the ice and what it is. */
struct IceSpec
{
    IceE        m_ice;    ///< what it is
    VehicleSpec m_spec;   ///< and how it is built
};

/**
 * @brief The vehicles of the ice, in several paints.
 * @return the vehicles
 */
std::vector<IceSpec> pisteVehicles();

}   // namespace sunstreak
