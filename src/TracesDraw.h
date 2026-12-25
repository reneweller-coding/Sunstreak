/**
 * @file TracesDraw.h
 * @brief The meshes of what the journey leaves (the washes, the petrol station behind them, the stickers) and the
 *        souvenirs' shelf.
 * @author Rene Weller
 */
#pragma once

#include "Models.h"
#include "Traces.h"

#include <raylib.h>

#include <map>
#include <string>
#include <vector>

namespace sunstreak
{

/** @brief What the game holds for the traces: meshes built where they are wanted, and the kilometres of this run. */
class TraceGear
{
public:
    /** @brief Lets every mesh go (before the models are, and when the data is read again). */
    void release();

    /**
     * @brief The stickers on the player's vehicle.
     * @param[in] livery     the vehicle
     * @param[in] countries  whose, oldest first
     * @return the mesh in the vehicle's space, or nullptr if there are none
     */
    const Mesh *stickers( const Livery &livery, const std::vector<std::string> &countries );

    /**
     * @brief A wash's stand.
     * @param[in] kind  which
     * @return the mesh, or nullptr
     */
    const Mesh *stand( WashE kind );

    /**
     * @brief The petrol station of a place (data/landmarks PS_ shapes whose home it is).
     * @param[in] place  where
     * @return the mesh, or nullptr where the country has none
     */
    const Mesh *station( BiomeE place );

    std::map<std::string, float> m_driven;   ///< metres driven in each country in this run

private:
    /**
     * @brief A data shape's mesh, uploaded the first time.
     * @param[in] name  the shape
     * @return it, or nullptr if there is no such shape
     */
    const Mesh *shape( const std::string &name );

    std::map<std::string, Mesh> m_shapes;        ///< the stands and stations
    std::map<int, std::string>  m_stationOf;     ///< per place its station's shape (empty: none)
    Mesh                        m_stickerMesh{};   ///< the stickers
    std::string                 m_stickerKey;    ///< what m_stickerMesh shows
};

/**
 * @brief The shelf of souvenirs: boards with the things and their countries, those not there yet as shadows.
 * @param[in]     x,y,w,h  where
 * @param[in]     unit     the text's unit
 * @param[in]     owned    the countries whose souvenirs are there, in the order received
 * @param[in,out] sheet    the sheet shown (kept in range)
 */
void drawShelf( float x, float y, float w, float h, float unit, const std::vector<std::string> &owned, int &sheet );

}   // namespace sunstreak
