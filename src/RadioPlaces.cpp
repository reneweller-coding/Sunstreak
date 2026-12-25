/**
 * @file RadioPlaces.cpp
 * @brief Reads data/radio.txt and gives the places their stations.
 * @author Rene Weller
 */
#include "RadioPlaces.h"

#include "Data.h"
#include "Where.h"

#include <string>

namespace sunstreak
{

namespace
{

/** @brief One line: where, and what plays there. */
struct RadioLine
{
    Where m_where;          ///< the places
    int   m_station = -1;   ///< their station
};

/** @brief The file read. */
struct RadioData
{
    std::vector<RadioLine> m_lines;        ///< in order
    int                    m_errors = 0;   ///< lines left out
};

/**
 * @brief The lines, read once (again after a reload of the data).
 * @return them
 */
const RadioData &radio()
{
    static DataCache<RadioData> cache;
    whereReady();   // a line may name a region or a place, which the table of places knows
    return cache.get(
        []
        {
            RadioData out;
            for ( const std::string &line : dataLines( dataText( "radio.txt" ) ) )
            {
                const std::vector<std::string> parts = splitLine( line, '|' );
                RadioLine                      read;
                if ( parts.size() == 2 ) read.m_station = stationByName( parts[1] );
                if ( read.m_station < 0 || !parseWhere( parts[0], read.m_where, "radio.txt", line ) )
                {
                    ++out.m_errors;
                    continue;
                }
                out.m_lines.push_back( std::move( read ) );
            }
            return out;
        } );
}

}   // namespace

void applyRadio( std::vector<BiomeDef> &table )
{
    const RadioData &data = radio();
    for ( BiomeDef &d : table )
    {
        if ( !d.m_country || d.m_underwater || d.m_road == RoadE::MOTORWAY ) continue;
        int best = 0;
        for ( const RadioLine &line : data.m_lines )
        {
            const int rank = whereRank( line.m_where, d.m_is );
            if ( rank == 0 || rank < best ) continue;
            best = rank;
            d.m_station = line.m_station;
        }
    }
}

int radioErrors()
{
    return radio().m_errors;
}

int radioLineCount()
{
    return static_cast<int>( radio().m_lines.size() );
}

}   // namespace sunstreak
