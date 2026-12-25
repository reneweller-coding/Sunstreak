/**
 * @file RadioPlaces.h
 * @brief Which places play which station in AUTO (data/radio.txt).
 * @author Rene Weller
 */
#pragma once

#include "Biome.h"

#include <string_view>
#include <vector>

namespace sunstreak
{

/**
 * @brief A station by the name the data files give it (countries.txt, radio.txt).
 * @param[in] name  e.g. "FLAMENCO"
 * @return its number, or -1
 */
int stationByName( std::string_view name );

/**
 * @brief Gives every place a line of radio.txt names its station; motorways keep theirs.
 * @param[in,out] table  the places, their numbers (m_is) set
 */
void applyRadio( std::vector<BiomeDef> &table );

/**
 * @brief The lines of radio.txt that could not be read: a wrong WHERE or station.
 * @return how many
 */
int radioErrors();

/**
 * @brief The lines of radio.txt that were read.
 * @return how many
 */
int radioLineCount();

}   // namespace sunstreak
