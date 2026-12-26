/**
 * @file RadioPlaces.cpp
 * @brief Reads data/radio.txt and gives the places their stations.
 * @author Rene Weller
 */
#include "RadioPlaces.h"

#include "Data.h"
#include "Rng.h"
#include "Where.h"

#include <string>

namespace sunstreak
{

namespace
{

constexpr int GenreStations = 8;   ///< the first stations are the genres the towns played before

/** @brief One line: where, and what plays there. */
struct RadioLine
{
    Where m_where;          ///< the places
    int   m_station = -1;   ///< their station, the first where there are several
    int   m_mix = -1;       ///< the list in m_mixes where there are several
};

/** @brief The file read. */
struct RadioData
{
    std::vector<RadioLine> m_lines;        ///< in order
    std::vector<std::vector<int>> m_mixes;   ///< the lines that name several stations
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
                std::vector<int>               stations;
                if ( parts.size() == 2 && parseRadioStations( parts[1], stations ) ) read.m_station = stations[0];
                if ( read.m_station < 0 || !parseWhere( parts[0], read.m_where, "radio.txt", line ) )
                {
                    ++out.m_errors;
                    continue;
                }
                if ( stations.size() > 1 )
                {
                    read.m_mix = static_cast<int>( out.m_mixes.size() );
                    out.m_mixes.push_back( std::move( stations ) );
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
        const int before = d.m_station;
        int       best = 0;
        for ( const RadioLine &line : data.m_lines )
        {
            const int rank = whereRank( line.m_where, d.m_is );
            if ( rank == 0 || rank < best ) continue;
            best = rank;
            d.m_station = line.m_station;
            d.m_radioMix = line.m_mix;
        }
        if ( best > 0 && before >= 0 && before < GenreStations ) d.m_townStation = before;
    }
}

bool parseRadioStations( std::string_view text, std::vector<int> &out )
{
    out.clear();
    for ( const std::string &word : splitLine( std::string( text ), ' ' ) )
    {
        const int station = stationByName( word );
        if ( station < 0 ) return false;
        out.push_back( station );
    }
    return !out.empty();
}

int radioPick( const std::vector<int> &stations, uint64_t seed )
{
    const uint64_t h = hash64( seed * 0x9E37ull + 11 );
    if ( stations.size() < 2 || h % 100 < 50 ) return stations[0];
    return stations[1 + ( h >> 8 ) % ( stations.size() - 1 )];
}

int placeStation( const BiomeDef &place, uint64_t seed )
{
    if ( place.m_townStation >= 0 && hash64( seed * 0x51EDull + 29 ) % 5 == 0 ) return place.m_townStation;
    const RadioData &data = radio();
    const bool       mixed = place.m_radioMix >= 0 && place.m_radioMix < static_cast<int>( data.m_mixes.size() );
    return mixed ? radioPick( data.m_mixes[static_cast<size_t>( place.m_radioMix )], seed ) : place.m_station;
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
