/**
 * @file ModelSheet.h
 * @brief Development aid: rows of the cars or of people, drawn up close (--model-sheet NAME).
 * @author Rene Weller
 */
#pragma once

#include "MeshBuilder.h"

#include <raylib.h>

#include <string>

namespace sunstreak
{

/** @brief One picture of models standing on plain ground. */
struct ModelSheet
{
    MeshBuilder m_mesh;           ///< the ground and everything on it
    Vector3     m_eye{};          ///< where it is looked at from
    Vector3     m_target{};       ///< and at what
    float       m_fovY = 28.0f;   ///< the vertical field of view (degrees)
};

/**
 * @brief Builds a sheet.
 * @param[in] name  drives1 on (the data shapes that drive), lorries1 to lorries3, bikes (those on two wheels), bodies (everyday cars), cars, traffic1, traffic2, police, scooters, riders, trucks, people1 to people3, heads, seated, hitch, scenes1 on
 *                  (the people of the data shapes), roadside1 on, boats1 on, trains, machines and farm (the fields' work and buildings), animals1 on, trees1 (street trees, close by
 *                  and afar), trees2 and trees3 (the trees of the countryside, close by and afar) or
 *                  ornaments (animals in the landmarks, put together, and in the sky)
 * @return the sheet (only its ground if the name is unknown)
 */
ModelSheet buildModelSheet( const std::string &name );

}   // namespace sunstreak
