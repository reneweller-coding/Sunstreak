/**
 * @file Rockers.h
 * @brief The people on the choppers: hair, beards, bandanas, helmets, leathers and the club's patch on the waistcoat.
 *
 * All of it is put on the figure buildFigure() builds, in the same standing place and with the same limb tags, so that a
 * rocker stands at a bar or sits on a machine like anybody else.
 *
 * @author Rene Weller
 */
#pragma once

#include "Biome.h"
#include "MeshBuilder.h"
#include "People.h"

#include <raylib.h>

#include <cstdint>

namespace sunstreak
{

/**
 * @brief Somebody who has ridden for thirty years: skin and hair of the part of the world, everything else their own.
 * @param[in] fleet   the part of the world
 * @param[in] seed    which of them
 * @param[in] female  a woman
 * @return the look, m_rocker.m_on set
 */
Look rockerPerson( FleetE fleet, uint64_t seed, bool female );

/**
 * @brief Gives a rocker's look its key anew, after something of it was changed.
 * @param[in,out] look  the look
 */
void rockerRekey( Look &look );

/**
 * @brief What buildFigure() adds for a rocker: boots, gloves without fingers, hair, beard, waistcoat and the rest.
 * @param[in]     look    a rocker's look
 * @param[in,out] mesh    the figure (appended to)
 * @param[in]     detail  how finely
 */
void buildRockerExtras( const Look &look, MeshBuilder &mesh, FigureDetailE detail );

/**
 * @brief A figure in a club's waistcoat: the name in an arc, the emblem, the word below, and a small badge on the chest.
 * @param[in]     look    who (anybody, not only a rocker)
 * @param[in]     club    its number in clubs()
 * @param[in,out] mesh    the figure (appended to)
 * @param[in]     detail  how finely: letters only NEAR, else blocks of colour
 */
void buildClubMember( const Look &look, int club, MeshBuilder &mesh, FigureDetailE detail );

/**
 * @brief High boots on a figure's two legs.
 * @param[in,out] figure  the figure
 * @param[in]     color   their leather
 * @param[in]     far     from afar: the shafts only
 */
void buildBoots( MeshBuilder &figure, Color color, bool far );

/**
 * @brief A rocker's helmet, matt: a half shell, or an open one with goggles (the look's m_goggles).
 * @param[in]     look    whose
 * @param[in]     color   its paint
 * @param[in,out] figure  the figure
 * @param[in]     detail  how finely
 */
void buildRockerHelmet( const Look &look, Color color, MeshBuilder &figure, FigureDetailE detail );

}   // namespace sunstreak
