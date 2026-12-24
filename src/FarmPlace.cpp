/**
 * @file FarmPlace.cpp
 * @brief data/farm.txt and the placing of its shapes by the field.
 * @author Rene Weller
 */
#include "FarmPlace.h"

#include "Data.h"
#include "FieldWork.h"
#include "MathUtil.h"
#include "Models.h"
#include "Rng.h"
#include "Track.h"
#include "Verge.h"
#include "World.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace sunstreak
{

namespace
{

int g_farmErrors = 0;   ///< wrong lines in the last read

constexpr float FarmDeep = 44.0f;   ///< metres of a field's depth that are tiled (beyond it the land is a colour)

}   // namespace

const std::vector<FarmLine> &farmLines()
{
    whereReady();
    static DataCache<std::vector<FarmLine>> cache;
    return cache.get(
        []
        {
            static const char *const spots[] = { "cover", "yard", "rows", "edge", "scatter" };
            g_farmErrors = 0;
            std::vector<FarmLine> out;
            for ( const std::string &line : dataLines( dataText( "farm.txt" ) ) )
            {
                const std::vector<std::string> f = splitLine( line, '|' );
                FarmLine                       l;
                bool                           good = f.size() == 6 && !f[0].empty();
                if ( good )
                {
                    l.m_shape = f[0];
                    good = parseWhere( f[1], l.m_where, "farm.txt", line ) && readMonths( f[2], l.m_months ) &&
                           landmarkByName( l.m_shape ) >= 0;
                    for ( const std::string &crop : splitLine( f[3], ',' ) )
                        if ( crop != "any" ) l.m_crops.push_back( crop );
                    l.m_chance = static_cast<float>( std::atof( f[4].c_str() ) );
                    int spot = -1;
                    for ( int i = 0; i < 5; ++i )
                        if ( f[5] == spots[i] ) spot = i;
                    good = good && spot >= 0 && l.m_chance > 0.0f && l.m_chance <= 1.0f;
                    l.m_spot = static_cast<FarmSpotE>( std::max( 0, spot ) );
                }
                if ( good )
                    out.push_back( std::move( l ) );
                else
                {
                    ++g_farmErrors;
                    TraceLog( LOG_WARNING, "farm.txt: cannot read \"%s\"", line.c_str() );
                }
            }
            return out;
        } );
}

int farmErrors()
{
    farmLines();
    return g_farmErrors;
}

const FarmLine *farmFor( const PlaceIs &place, const Field &field, bool big )
{
    const std::string crop = field.m_crop ? cropLooks()[static_cast<size_t>( field.m_crop->m_look )].m_name : "";
    // Of each shape the most particular line that holds.
    std::vector<std::pair<const FarmLine *, int>> fits;
    for ( const FarmLine &l : farmLines() )
    {
        if ( ( l.m_spot <= FarmSpotE::ROWS ) != big ) continue;
        const int rank = whereRank( l.m_where, place );
        if ( rank == 0 || !( l.m_months & ( 1u << field.m_month ) ) ||
             ( !l.m_crops.empty() && std::find( l.m_crops.begin(), l.m_crops.end(), crop ) == l.m_crops.end() ) )
            continue;
        auto same = std::find_if( fits.begin(), fits.end(), [&]( const auto &o ) { return o.first->m_shape == l.m_shape; } );
        if ( same == fits.end() )
            fits.push_back( { &l, rank } );
        else if ( rank > same->second )
            *same = { &l, rank };
    }
    float total = 0.0f;
    for ( const auto &[l, rank] : fits ) total += l->m_chance;
    float roll = hashFloat( field.m_hash, big ? 41u : 43u ) * std::max( 1.0f, total );
    for ( const auto &[l, rank] : fits )
    {
        roll -= l->m_chance;
        if ( roll < 0.0f ) return l;
    }
    return nullptr;
}

float farmLift( const Track &track, long segment, float lateral )
{
    const Segment &seg = track.segment( segment );
    const Terrain  terrain = blendTerrain( biomeDef( static_cast<BiomeE>( seg.m_biome ) ).m_terrain,
                                           biomeDef( static_cast<BiomeE>( seg.m_biomeTo ) ).m_terrain, seg.m_blend );
    const float    edge = seg.m_halfWidth + RumbleWidth + ShoulderWidth;
    const float    a = std::max( 0.0f, std::abs( lateral ) - edge ), side = lateral < 0.0f ? -1.0f : 1.0f;
    int            k = 0;
    while ( k < static_cast<int>( std::size( LandOffsets ) ) - 2 && a > LandOffsets[k + 1] ) ++k;
    const float t = clampf( ( a - LandOffsets[k] ) / ( LandOffsets[k + 1] - LandOffsets[k] ), 0.0f, 1.0f );
    const float h0 = World::terrainHeight( track, segment, side * ( edge + LandOffsets[k] ), terrain, edge ),
                h1 = World::terrainHeight( track, segment, side * ( edge + LandOffsets[k + 1] ), terrain, edge );
    const float banked = clampf( lateral, -seg.m_halfWidth - RumbleWidth, seg.m_halfWidth + RumbleWidth );
    return lerpf( h0, h1, t ) - banked * std::tan( seg.m_bank );
}

void placeFarm( const Track &track, const SeasonClock &seasons, const Models &models, BakedChunk &c )
{
    const long     i0 = c.m_index * ChunkSegments;
    const uint64_t seed = track.seed();
    for ( long j = i0; j < i0 + ChunkSegments; ++j )
        for ( int side : { -1, 1 } )
            for ( int band = FieldFirstBand; band <= 5; )
            {
                Field f;
                if ( !fieldAt( track, seasons, seed, j, side, band, f ) )
                {
                    ++band;
                    continue;
                }
                band = f.m_band1 + 1;
                const Segment  &seg = track.segment( j );
                const BiomeDef &place = biomeDef( static_cast<BiomeE>( seg.m_biome ) );
                const float     edge = seg.m_halfWidth + RumbleWidth + ShoulderWidth;
                const float     in = edge + LandOffsets[f.m_band0] + 1.0f,
                            out = edge + std::min( LandOffsets[f.m_band1 + 1], LandOffsets[f.m_band0] + FarmDeep );
                const float  length = static_cast<float>( f.m_last - f.m_first + 1 ) * SegmentLength;
                const float  along = static_cast<float>( j - f.m_first ) * SegmentLength;
                const SeasonLook look =
                    seasonAt( static_cast<BiomeE>( seg.m_biome ), seasons.phaseAt( static_cast<double>( j ) * SegmentLength ) );
                for ( bool big : { true, false } )
                {
                    const FarmLine *line = big ? f.m_farm : farmFor( place.m_is, f, false );
                    if ( !line ) continue;
                    const int variant = landmarkByName( line->m_shape );
                    const MeshBuilder &model = models.prop( PropKindE::LANDMARK, static_cast<uint64_t>( variant ) );
                    Vector3            lo{}, hi{};
                    if ( !model.bounds( lo, hi ) ) continue;
                    const float deep = hi.x - lo.x, wide = hi.z - lo.z;
                    // One copy at `from` metres from the road's middle (its side towards the road there), at `s` along.
                    auto put = [&]( float from, float s )
                    {
                        const long at = f.m_first + static_cast<long>( s / SegmentLength );
                        if ( at != j ) return;
                        const float    lateral = static_cast<float>( side ) * ( from + hi.x );
                        const Segment &g = track.segment( j );
                        const Vector3  right = headingRight( g.m_heading );
                        Vector3        pos = relativeTo( g.m_pos, c.m_origin );
                        const float    middle = static_cast<float>( side ) * ( from + deep * 0.5f );
                        pos.x += right.x * lateral;
                        pos.z += right.z * lateral;
                        pos.y += farmLift( track, j, middle ) - 0.05f;
                        const float yaw = g.m_heading + ( side < 0 ? Tau * 0.5f : 0.0f );
                        const Color *keys = models.keys( PropKindE::LANDMARK );
                        c.m_scenery.append( model, pos, yaw, 1.0f, 1.0f, keys, &look );
                        c.m_sceneryFar.append( model, pos, yaw, 1.0f, 1.0f, keys, &look );
                    };
                    const float spread = hashFloat( f.m_hash, big ? 51u : 53u );
                    switch ( line->m_spot )
                    {
                    case FarmSpotE::COVER:
                    case FarmSpotE::ROWS:
                    {
                        const float step = wide + 2.0f;
                        const int   rows = std::max( 1, static_cast<int>( ( out - in ) / ( deep + 2.0f ) ) );
                        if ( out - in < deep * 0.6f ) break;
                        for ( float s = step * 0.5f + 1.0f; s + step * 0.5f <= length; s += step )
                            if ( std::abs( s - along ) < SegmentLength )
                                for ( int r = 0; r < std::min( rows, 2 ); ++r )
                                    put( in + static_cast<float>( r ) * ( deep + 2.0f ), s );
                        break;
                    }
                    case FarmSpotE::YARD:
                        if ( length > wide + 4.0f && out - in > deep + 2.0f )
                            put( std::min( in + 6.0f, out - deep ), lerpf( wide * 0.5f + 2.0f, length - wide * 0.5f - 2.0f, spread ) );
                        break;
                    case FarmSpotE::EDGE:
                        if ( length > wide + 4.0f ) put( in, lerpf( wide * 0.5f + 2.0f, length - wide * 0.5f - 2.0f, spread ) );
                        break;
                    case FarmSpotE::SCATTER:
                        if ( length > wide + 4.0f && out - in > deep + 4.0f )
                            put( in + 3.0f + spread * std::max( 0.0f, out - in - deep - 3.0f ),
                                 lerpf( wide * 0.5f + 2.0f, length - wide * 0.5f - 2.0f, hashFloat( f.m_hash, 55u ) ) );
                        break;
                    }
                }
            }
}

}   // namespace sunstreak
