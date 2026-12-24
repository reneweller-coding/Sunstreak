/**
 * @file RegionDump.h
 * @brief The dump of everything the data decide for a place (SunstreakTests --regions FILE).
 * @author Rene Weller
 */
#pragma once

/**
 * @brief Writes one line per fact of what the data decide, for every biome: its definition after all files were applied
 *        and what comes out for it through the functions the game asks. Two dumps that are alike mean a game that looks
 *        alike.
 * @param[in] file  where the text goes
 * @return false if it cannot be written
 */
bool dumpRegions( const char *file );

/**
 * @brief Writes the report of src/Regions.h: a table, towns first, and per topic how many places a line of their own,
 *        of their region, country or part of the world counts for, and how many none.
 * @param[in] file  where the text goes
 * @return false if it cannot be written
 */
bool writeRegionReport( const char *file );
