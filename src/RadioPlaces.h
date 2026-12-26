/**
 * @file RadioPlaces.h
 * @brief Which places play which station in AUTO (data/radio.txt).
 * @author Rene Weller
 */
#pragma once

#include "Biome.h"

#include <cstdint>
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
 * @brief Reads a line's stations: one key or several, blanks between them.
 *
 * @param[in]  text  e.g. "FLAMENCO GOA"
 *
 * @param[out] out   their numbers
 *
 * @return false if one is unknown or there is none
 */
bool parseRadioStations( std::string_view text, std::vector<int> &out );

/**
 * @brief One of several stations for a track: the first about half of the time, the others share the rest.
 *
 * @param[in] stations  at least one
 *
 * @param[in] seed      the track's
 *
 * @return a station
 */
int radioPick( const std::vector<int> &stations, uint64_t seed );

/**
 * @brief The station a place plays for a track.
 *
 * @param[in] place  the place
 *
 * @param[in] seed   the track's
 *
 * @return its station, one of its line's where radio.txt names several; in a town now and then the town's genre
 */
int placeStation( const BiomeDef &place, uint64_t seed );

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
