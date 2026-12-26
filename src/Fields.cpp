/**
 * @file Fields.cpp
 * @brief The farmland: data/fields.txt and the lattice of fields along a stage.
 * @author Rene Weller
 */
#include "Fields.h"

#include "Data.h"
#include "FarmPlace.h"
#include "Life.h"
#include "MathUtil.h"
#include "Noise.h"
#include "Rng.h"
#include "Season.h"
#include "Track.h"
#include "Train.h"
#include "Verge.h"
#include "World.h"

#include "raylib.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <string>

namespace sunstreak
{

namespace
{

constexpr long BlockSegments = 400;   ///< a stage's fields are laid out in blocks of this many segments (2 km)

int g_fieldErrors = 0;   ///< lines of data/fields.txt that did not parse

/** @brief The whole of data/fields.txt. */
struct FieldTable
{
    std::vector<FieldRule> m_rules;   ///< the layouts, in the file's order
    std::vector<Where>     m_wild;    ///< the places without farmland
};

/**
 * @brief A field of a line without the blanks round it.
 * @param[in] s  it
 * @return trimmed
 */
std::string trimmed( const std::string &s )
{
    const size_t a = s.find_first_not_of( " \t\r" ), b = s.find_last_not_of( " \t\r" );
    return a == std::string::npos ? std::string() : s.substr( a, b - a + 1 );
}

/**
 * @brief Reads "a-b".
 * @param[in]  s    the text
 * @param[out] out  the two numbers
 * @return false if it is none or the second is the smaller
 */
bool readSpan( const std::string &s, float ( &out )[2] )
{
    const size_t dash = s.find( '-' );
    if ( dash == std::string::npos ) return false;
    out[0] = static_cast<float>( std::atof( s.substr( 0, dash ).c_str() ) );
    out[1] = static_cast<float>( std::atof( s.substr( dash + 1 ).c_str() ) );
    return out[0] > 0.0f && out[1] >= out[0];
}

/**
 * @brief Reads data/fields.txt.
 * @return the table
 */
FieldTable readFields()
{
    static const char *layouts[] = { "open", "strips", "patchwork", "hedged", "polder", "paddies",
                                     "terraces", "giant", "pivot", "oasis", "alpine" };
    static const char *edges[] = { "none", "hedge", "wall", "ditch", "bund", "track", "trees", "fence" };
    g_fieldErrors = 0;
    FieldTable         table;
    std::istringstream in( std::string( dataText( "fields.txt" ) ) );
    std::string        line;
    while ( std::getline( in, line ) )
    {
        if ( trimmed( line ).empty() || trimmed( line )[0] == '#' ) continue;
        std::vector<std::string> f;
        std::istringstream       cut( line );
        for ( std::string part; std::getline( cut, part, '|' ); ) f.push_back( trimmed( part ) );
        bool ok = false;
        if ( f.size() == 2 && f[0] == "wild" )
        {
            Where w;
            ok = parseWhere( f[1], w, "fields.txt", line );
            table.m_wild.push_back( w );
        }
        else if ( f.size() >= 6 )
        {
            FieldRule r;
            int       layout = -1, edge = -1;
            for ( int i = 0; i < static_cast<int>( std::size( layouts ) ); ++i )
                if ( f[1] == layouts[i] ) layout = i;
            for ( int i = 0; i < static_cast<int>( std::size( edges ) ); ++i )
                if ( f[5] == edges[i] ) edge = i;
            r.m_share = static_cast<float>( std::atof( f[4].c_str() ) );
            ok = parseWhere( f[0], r.m_where, "fields.txt", line ) && layout >= 0 && edge >= 0 &&
                 readSpan( f[2], r.m_length ) && readSpan( f[3], r.m_depth ) && r.m_share >= 0.0f && r.m_share <= 1.0f;
            if ( ok )
            {
                r.m_layout = static_cast<FieldLayoutE>( layout );
                r.m_edge = static_cast<FieldEdgeE>( edge );
                table.m_rules.push_back( r );
            }
        }
        if ( !ok )
        {
            TraceLog( LOG_WARNING, "fields.txt: wrong line: %s", line.c_str() );
            ++g_fieldErrors;
        }
    }
    return table;
}

/**
 * @brief The table.
 * @return it
 */
const FieldTable &fieldTable()
{
    whereReady();
    static DataCache<FieldTable> cache;
    return cache.get( readFields );
}

/** @brief A stretch of a lattice: from a segment up to before another. */
struct Span
{
    long m_from = 0;    ///< the first
    long m_to = 0;      ///< one past the last
    long m_index = 0;   ///< which of its lattice it is
};

/**
 * @brief The cell a position lies in, of a run of segments cut into cells of a length between two bounds.
 * @param[in] pos   the position, 0..n-1
 * @param[in] n     the run's length (segments)
 * @param[in] a     the shortest cell
 * @param[in] b     the longest
 * @param[in] key   the run's number
 * @return the cell
 */
Span cellAt( long pos, long n, float a, float b, uint64_t key )
{
    const long most = std::max( 1L, static_cast<long>( static_cast<float>( n ) / a ) );
    const long least = std::max( 1L, static_cast<long>( std::ceil( static_cast<float>( n ) / b ) ) );
    const long count = std::clamp( std::lround( static_cast<float>( n ) / ( 0.5f * ( a + b ) ) ), std::min( least, most ), most );
    const float even = static_cast<float>( n ) / static_cast<float>( count );
    // Each boundary shifts a little, so that no two cells are alike and none leaves the bounds.
    const float shift = 0.5f * std::max( 0.0f, std::min( even - a, b - even ) );
    auto        boundary = [&]( long i )
    {
        if ( i <= 0 ) return 0L;
        if ( i >= count ) return n;
        return std::lround( even * static_cast<float>( i ) + shift * ( 2.0f * hashFloat( key, static_cast<uint64_t>( i ) ) - 1.0f ) );
    };
    long i = std::clamp( static_cast<long>( static_cast<float>( pos ) / even ), 0L, count - 1 );
    while ( i > 0 && pos < boundary( i ) ) --i;
    while ( i < count - 1 && pos >= boundary( i + 1 ) ) ++i;
    return Span{ boundary( i ), boundary( i + 1 ), i };
}

/**
 * @brief The first band a field may take: behind a railway where one runs on that side.
 * @param[in] track  the road
 * @param[in] stage  the stage
 * @param[in] side   -1 left, 1 right
 * @param[in] s      where along the road
 * @return FieldFirstBand, FieldBehindViaduct or FieldBehindLine
 */
int firstFreeBand( const Track &track, int stage, int side, double s )
{
    RailStretch line;   // a ground line and its levelled land
    if ( stageRail( track, stage, line ) && line.m_side == static_cast<float>( side ) && s > line.m_from - LineMound - 130.0 &&
         s < line.m_to + LineMound + 130.0 )
        return FieldBehindLine;
    TrainStretch rails;
    if ( stageTrain( track, stage, rails ) && rails.m_side == static_cast<float>( side ) &&
         s >= rails.m_from - RailBefore - PortalLength && s < rails.m_to + RailAfter + PortalLength )
        return FieldBehindViaduct;
    return FieldFirstBand;
}

/**
 * @brief Whether the road or what stands beside it leaves no room for a field there.
 * @param[in] track    the road
 * @param[in] seed     the world's seed
 * @param[in] j        the segment
 * @param[in] side     -1 left, 1 right
 * @param[in] band     the band
 * @param[in] rule     the field's line
 * @param[in] stage    the stage
 * @param[in] biome    the stage's place
 * @return true if nothing may grow there
 */
bool blocked( const Track &track, uint64_t seed, long j, int side, int band, const FieldRule &rule, int stage, BiomeE biome )
{
    const Segment &seg = track.segment( j );
    const BiomeDef &d = biomeDef( biome );
    if ( static_cast<BiomeE>( seg.m_blend < 0.5f ? seg.m_biome : seg.m_biomeTo ) != biome ) return true;
    if ( ( seg.m_flags & ( SEG_TUNNEL | SEG_BRIDGE | SEG_FORK ) ) || seg.m_gallery != 0 ) return true;
    if ( ( side < 0 ? seg.m_reachL : seg.m_reachR ) > 0.0f ) return true;
    if ( seg.m_runway != 0.0f && ( seg.m_runway > 0.0f ) == ( side > 0 ) ) return true;
    const double s = static_cast<double>( j ) * SegmentLength;
    if ( track.crossingAt( s ).m_type != CrossingE::NONE ) return true;
    const Fork   fork = track.fork( seg.m_stage );
    const double along = s - fork.m_at;
    if ( fork.m_exists && along > ForkMedian - 60.0 && along < ForkMedian + ForkPeel + 40.0 ) return true;
    const int freeFrom = band <= FieldBehindLine ? firstFreeBand( track, stage, side, s ) : FieldFirstBand;
    if ( band < freeFrom ) return true;
    // A wood stands there.
    if ( woodClose( d, seed, j, side ) > 0.0f ) return true;
    // A village's plots reach some 100 m back.
    if ( LandOffsets[band] < 110.0f && placeHasHouses( d ) && inVillage( seed, j ) ) return true;

    const Terrain terrain = blendTerrain( biomeDef( static_cast<BiomeE>( seg.m_biome ) ).m_terrain,
                                          biomeDef( static_cast<BiomeE>( seg.m_biomeTo ) ).m_terrain, seg.m_blend );
    const float water = side < 0 ? terrain.m_waterLeft : terrain.m_waterRight;
    if ( water > 0.3f && band > 1 ) return true;
    if ( terrain.m_ponds > 0.4f && rule.m_layout != FieldLayoutE::PADDIES && rule.m_layout != FieldLayoutE::POLDER ) return true;
    const float edge = seg.m_halfWidth + RumbleWidth + ShoulderWidth;
    // (Behind a ground line the band lies nearer the road.)
    const bool  behind = freeFrom == FieldBehindLine;
    const float out0 = behind ? 40.0f : LandOffsets[band], out1 = behind ? out0 + LineField : LandOffsets[band + 1];
    const float l0 = static_cast<float>( side ) * ( edge + out0 ), l1 = static_cast<float>( side ) * ( edge + out1 );
    if ( reliefTakes( track, j, l1, edge ) ) return true;   // a canyon or a rock wall
    const float h0 = World::terrainHeight( track, j, l0, terrain, edge ),
                h1 = World::terrainHeight( track, j, l1, terrain, edge );
    const float slope = std::abs( h1 - h0 ) / ( out1 - out0 );
    const bool  steps = rule.m_layout == FieldLayoutE::TERRACES;
    if ( slope > ( steps ? 0.55f : rule.m_layout == FieldLayoutE::ALPINE ? 0.55f : 0.35f ) ) return true;
    if ( water > 0.0f && std::min( h0, h1 ) < terrain.m_seaLevel + 0.5f ) return true;
    const float treeLine = placeTreeLine( biome );
    return treeLine < 1e8f && static_cast<float>( seg.m_pos.m_y ) + 0.5f * ( h0 + h1 ) > treeLine;
}

/**
 * @brief Keeps of a choice only the rice, if it holds any.
 * @param[in,out] choice  what grows
 */
void onlyRice( PlantChoice &choice )
{
    PlantChoice rice;
    for ( size_t i = 0; i < choice.m_lines.size(); ++i )
        if ( std::strncmp( cropLooks()[static_cast<size_t>( choice.m_lines[i]->m_look )].m_name, "rice", 4 ) == 0 )
        {
            rice.m_lines.push_back( choice.m_lines[i] );
            rice.m_weights.push_back( choice.m_weights[i] );
            rice.m_total += choice.m_lines[i]->m_share;
        }
    if ( rice.m_lines.empty() ) return;
    rice.m_total = std::max( 1.0f, rice.m_total );
    choice = rice;
}

/**
 * @brief The line that grows grass where nothing is ploughed.
 * @param[in] alpine  an alpine meadow with flowers, else a plain one
 * @return it
 */
const PlantLine *grassLine( bool alpine )
{
    static const std::array<PlantLine, 2> lines = []
    {
        std::array<PlantLine, 2> made;
        for ( size_t k = 0; k < 2; ++k )
        {
            const char *name = k ? "alpine" : "meadow";
            made[k].m_name = name;
            made[k].m_crop = true;
            for ( size_t l = 0; l < cropLooks().size(); ++l )
                if ( std::strcmp( cropLooks()[l].m_name, name ) == 0 ) made[k].m_look = static_cast<int>( l );
        }
        return made;
    }();
    return &lines[alpine ? 1 : 0];
}

/**
 * @brief Whether a crop wants the plough (what stays on a slope does not: grass, orchards, vines, tea, olives, rice).
 * @param[in] look  the crop
 * @return true if it does
 */
bool arable( const CropLook &look )
{
    if ( look.m_form == CropFormE::MEADOW || look.m_form == CropFormE::ORCHARD || look.m_form == CropFormE::PALMS ||
         look.m_form == CropFormE::FLOODED || look.m_form == CropFormE::CUSHIONS )
        return false;
    for ( const char *stays : { "vines", "tea", "olives", "agave", "rice", "lavender", "coffee", "bananas", "oil_palms", "cranberry",
                               "vanilla", "cardamom", "wasabi", "taro", "dragon" } )
        if ( std::strncmp( look.m_name, stays, std::strlen( stays ) ) == 0 ) return false;
    return true;
}

/**
 * @brief Takes the plough off land too steep or too high for it: slopes beyond 12 percent everywhere (terraces
 *        excepted), and above 900 m in the mountains of Europe all but a few potato and rye strips near the road.
 * @param[in]     track  the road
 * @param[in]     d      the place
 * @param[in,out] field  the field, with its crop picked
 */
void leaveUnploughed( const Track &track, const BiomeDef &d, Field &field )
{
    if ( !field.m_crop || field.m_layout == FieldLayoutE::TERRACES || field.m_layout == FieldLayoutE::PADDIES ) return;
    const CropLook &look = cropLooks()[static_cast<size_t>( field.m_crop->m_look )];
    if ( !arable( look ) ) return;
    // The steepest of its bands, at its first segment and a little further on: the same from every spot of the field.
    float steep = 0.0f;
    for ( long j : { field.m_first, std::min( field.m_last, field.m_first + 12 ) } )
    {
        const Segment &seg = track.segment( j );
        const Terrain &terrain = d.m_terrain;
        const float    edge = seg.m_halfWidth + RumbleWidth + ShoulderWidth, side = field.m_side < 0 ? -1.0f : 1.0f;
        float          before = World::terrainHeight( track, j, side * ( edge + LandOffsets[field.m_band0] ), terrain, edge );
        for ( int k = field.m_band0; k <= field.m_band1; ++k )
        {
            const float after = World::terrainHeight( track, j, side * ( edge + LandOffsets[k + 1] ), terrain, edge );
            steep = std::max( steep, std::abs( after - before ) / ( LandOffsets[k + 1] - LandOffsets[k] ) );
            before = after;
        }
    }
    static const Where mountains = []
    {
        Where w;
        parseWhere( "country:SWITZERLAND, AUSTRIA, LIECHTENSTEIN, NORWAY, SCOTLAND, ANDORRA, SLOVENIA", w );
        return w;
    }();
    const bool highLand = field.m_layout == FieldLayoutE::ALPINE || whereFits( mountains, d.m_is );
    const bool high = highLand && ( track.segment( field.m_first ).m_pos.m_y > 900.0 || d.m_altitude > 900.0f );
    const bool strip = field.m_band0 == FieldFirstBand && field.m_hash % 6 == 0 &&
                       ( std::strncmp( look.m_name, "potatoes", 8 ) == 0 || std::strcmp( look.m_name, "rye" ) == 0 );
    if ( steep <= 0.12f && ( !high || strip ) ) return;
    field.m_crop = d.m_climate == ClimateE::ARID ? nullptr : grassLine( highLand );
}

}   // namespace

bool fieldWildHedges( const PlaceIs &place )
{
    static const Where wild = []
    {
        Where w;
        parseWhere( "country:IRELAND, NORTHERN IRELAND, region:FRANCE/BRITTANY", w );
        return w;
    }();
    return whereFits( wild, place );
}

bool inVillage( uint64_t seed, long j )
{
    const long     block = 160, b = j / block, at = j % block;
    const uint64_t key = seed ^ 0x5157A6Eull;
    if ( hashFloat( key, static_cast<uint64_t>( b ) ) >= 0.45f ) return false;
    const long len = 50 + static_cast<long>( 60.0f * hashFloat( key + 1, static_cast<uint64_t>( b ) ) );
    const long first = 5 + static_cast<long>( static_cast<float>( block - 10 - len ) *
                                              hashFloat( key + 2, static_cast<uint64_t>( b ) ) );
    return at >= first && at < first + len;
}

float woodShare( const BiomeDef &place )
{
    return place.m_park == ParkE::FOREST || place.m_park == ParkE::JUNGLE ? 0.25f : 0.45f;
}

float woodClose( const BiomeDef &place, uint64_t seed, long j, int side )
{
    // A forest or a rainforest that is a national park is wood nearly everywhere, with a clearing now and then.
    if ( place.m_underwater || place.m_town || place.m_climate == ClimateE::ARID || placeTreeShare( place ) < woodShare( place ) )
        return 0.0f;
    const float edge = place.m_park == ParkE::JUNGLE ? 0.12f : place.m_park == ParkE::FOREST ? 0.24f : 0.36f;
    const float close = smoothstepf( edge, edge + 0.1f, valueNoise( static_cast<double>( j ) * 0.012, side * 5.7, seed + 77 ) );
    if ( close > 0.0f && placeHasHouses( place ) )
        for ( long d : { -16L, 0L, 16L } )
            if ( j + d >= 0 && inVillage( seed, j + d ) ) return 0.0f;
    return close;
}

const FieldRule *fieldRule( const PlaceIs &place )
{
    const FieldRule *best = nullptr;
    int              rank = 0;
    for ( const FieldRule &r : fieldTable().m_rules )
    {
        const int got = whereRank( r.m_where, place );
        if ( got > 0 && got >= rank ) best = &r, rank = got;
    }
    return best;
}

bool fieldWild( const PlaceIs &place )
{
    // A national park is not farmed: like a wild place it has only the ground its "fields" step paints.
    if ( place.m_park ) return true;
    for ( const Where &w : fieldTable().m_wild )
        if ( whereFits( w, place ) ) return true;
    return false;
}

int fieldErrors()
{
    return ( fieldTable(), g_fieldErrors );
}

bool fieldAt( const Track &track, const SeasonClock &seasons, uint64_t seed, long segment, int side, int band, Field &out )
{
    if ( band < FieldFirstBand || band > FieldLastBand || segment < 0 ) return false;
    const int       stage = track.stageAt( static_cast<double>( segment ) * SegmentLength );
    const BiomeE    biome = track.stageBiome( stage );
    const BiomeDef &d = biomeDef( biome );
    const float     own = d.m_surface.m_fields;   // the share its "fields" step gives
    if ( d.m_underwater || d.m_ice || d.m_tide || d.m_town || ( !d.m_country && own <= 0.0f ) ) return false;
    const bool wild = fieldWild( d.m_is );
    if ( wild && own <= 0.0f ) return false;
    const FieldRule *rule = fieldRule( d.m_is );
    if ( !rule ) return false;

    // The block of the stage, the depths of its rows of fields, and the cell within the row.
    const long first = track.stageSegment( stage ), length = track.stageSegments( stage );
    const long local = segment - first;
    if ( local < 0 || local >= length ) return false;
    const long blocks = std::max( 1L, length / BlockSegments ), block = std::min( local / BlockSegments, blocks - 1 );
    const long blockFrom = block * BlockSegments, blockLength = ( block == blocks - 1 ? length : blockFrom + BlockSegments ) - blockFrom;
    const uint64_t key = hash64( seed ^ ( static_cast<uint64_t>( stage ) * 0x9E3779B1ull ) ^
                                 ( static_cast<uint64_t>( block ) << 32 ) ^ ( side < 0 ? 0xF1E1Dull : 0xF1E2Dull ) );
    int band0 = FieldFirstBand, band1 = FieldFirstBand, tier = 0;
    for ( ;; ++tier )
    {
        const float want = lerpf( rule->m_depth[0], rule->m_depth[1], hashFloat( key + 1, static_cast<uint64_t>( tier ) ) );
        // The row ends at the band's side nearest to the depth it wants.
        band1 = band0;
        while ( band1 < FieldLastBand && std::abs( LandOffsets[band1 + 2] - LandOffsets[band0] - want ) <
                                             std::abs( LandOffsets[band1 + 1] - LandOffsets[band0] - want ) )
            ++band1;
        if ( band <= band1 ) break;
        band0 = band1 + 1;
    }
    const Span cell = cellAt( local - blockFrom, blockLength, rule->m_length[0] / SegmentLength,
                              rule->m_length[1] / SegmentLength, hash64( key + 2 + static_cast<uint64_t>( tier ) ) );
    const uint64_t own64 = hash64( key + 0x1000ull + static_cast<uint64_t>( tier ) * 977ull + static_cast<uint64_t>( cell.m_index ) * 7919ull );

    // Fewer fields where the place's own trees stand dense.
    float share = rule->m_share * ( 1.0f - 0.7f * smoothstepf( 0.25f, 0.8f, placeTreeShare( d ) ) );
    share = std::max( share, own );
    if ( wild ) share = own;
    if ( hashFloat( own64, 1 ) >= share ) return false;
    if ( blocked( track, seed, segment, side, band, *rule, stage, biome ) ) return false;

    out = Field{};
    out.m_first = first + blockFrom + cell.m_from;
    out.m_last = first + blockFrom + cell.m_to - 1;
    const int freeFrom = band <= FieldBehindLine ? firstFreeBand( track, stage, side, static_cast<double>( segment ) * SegmentLength )
                                                 : FieldFirstBand;
    out.m_band0 = band0;
    out.m_band1 = band1;
    out.m_front = std::max( band0, freeFrom );
    out.m_behindLine = freeFrom == FieldBehindLine;
    out.m_layout = rule->m_layout;
    out.m_edge = rule->m_edge;
    out.m_hash = own64;
    out.m_rule = rule;
    out.m_side = side;
    out.m_wildHedge = fieldWildHedges( d.m_is );
    out.m_month = monthOf( seasons.dateAt( static_cast<double>( out.m_first ) * SegmentLength ) );
    if ( !wild && d.m_country )
    {
        LifeContext ctx;
        lifeHere( ctx, d );
        ctx.m_climate = d.m_climate;
        ctx.m_altitude = d.m_altitude;
        ctx.m_fresh = d.m_fresh;
        PlantChoice choice = plantsFor( cropLines(), ctx, out.m_month, false );
        // Paddies grow rice where the month has any.
        if ( out.m_layout == FieldLayoutE::PADDIES ) onlyRice( choice );
        out.m_crop = pickPlant( choice, hashFloat( own64, 2 ) );
        leaveUnploughed( track, d, out );
        // Greenhouses and farmsteads take the whole field: nothing grows on it.
        out.m_farm = out.m_layout == FieldLayoutE::TERRACES ? nullptr : farmFor( d.m_is, out, true );
        if ( out.m_farm && out.m_farm->m_spot != FarmSpotE::ROWS ) out.m_crop = nullptr;
    }
    return true;
}

bool fieldTaken( const Field &field )
{
    if ( !field.m_rule ) return false;
    return field.m_farm || ( field.m_crop && cropLooks()[static_cast<size_t>( field.m_crop->m_look )].m_form != CropFormE::MEADOW );
}

}   // namespace sunstreak
