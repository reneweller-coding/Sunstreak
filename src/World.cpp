/**
 * @file World.cpp
 * @brief Chunk baking: road surface, land, water, furniture and props.
 * @author Rene Weller
 */
#include "World.h"
#include "Sled.h"

#include "RoadHabits.h"

#include "Upkeep.h"

#include "Architecture.h"
#include "Climate.h"
#include "ScriptNames.h"
#include "Homes.h"
#include "Shops.h"
#include "Spectacle.h"
#include "Pavement.h"
#include "SideStreet.h"
#include "EndWall.h"
#include "FieldDraw.h"
#include "Fields.h"
#include "Relief.h"
#include "FarmPlace.h"
#include "Waterfront.h"
#include "StreetBake.h"
#include "Trees.h"
#include "VectorFont.h"
#include "Streetscape.h"

#include "Festival.h"
#include "Festive.h"
#include "Data.h"
#include "Everyday.h"
#include "Life.h"
#include "Median.h"
#include "Motorway.h"
#include "Local.h"
#include "Park.h"
#include "Piste.h"
#include "Pedestrians.h"
#include "Verge.h"
#include "Flora.h"

#include "Noise.h"
#include "LevelCrossingBake.h"
#include "RailBake.h"
#include "RoadEdge.h"
#include "Train.h"
#include "PlateDraw.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <mutex>
#include <optional>
#include <array>
#include <cstdint>
#include <unordered_map>

namespace sunstreak
{

namespace
{

/** @brief One cross-section of the road, relative to the chunk's origin. */
struct Cross
{
    long           m_index = 0;       ///< segment index
    Vector3        m_center{};        ///< centre line
    Vector3        m_right{};         ///< horizontal right
    Vector3        m_forward{};       ///< horizontal forward
    float          m_heading = 0;     ///< yaw
    float          m_tanBank = 0;     ///< tan of the roll
    float          m_hw = 0;          ///< half paved width
    float          m_edge = 0;        ///< centre to the shoulder's outer edge
    Surface        m_surface{};       ///< blended colours
    Terrain        m_terrain{};       ///< blended land
    const Segment *m_seg = nullptr;   ///< the segment
    SeasonLook     m_season{};        ///< what the season does here
    WaterTone      m_sea{};           ///< the water beside the road (the "sea" step): sea, or river or lake where fresh
    WaterTone      m_inland{};        ///< ponds and the rivers under bridges
    float          m_fresh = 0.0f;    ///< 0..1 the water beside the road is a river or a lake
    float          m_flotsam = 0.0f;  ///< 0..1 how much flotsam floats on its inland water and in its harbours
    bool           m_overWater = false;   ///< in a pass over water: one flat sheet lies below, no water beside the road
    float          m_sheet = 0.0f;        ///< there the sheet's height, relative to the chunk's origin
};

/**
 * @brief Whether a place shows its hairpins' tunnels as mouths in a bare rock wall: a pass with "bendtunnels" whose place
 *        has "cliffs" (which do not stand in a pass otherwise).
 * @param[in] def  the place
 * @return the cliffs' side of the relief, or nullptr
 */
const ReliefSide *bendFace( const BiomeDef &def )
{
    if ( def.m_bendTunnels == 0 ) return nullptr;
    for ( const ReliefSide &r : def.m_relief )
        if ( r.m_type == ReliefE::CLIFFS ) return &r;
    return nullptr;
}

/** @brief Kinds of strips across the road. */
enum class StripE
{
    ROAD,   ///< asphalt
    LINE,    ///< solid edge line
    DASH,    ///< lane divider, dashed
    STRIP,   ///< between two carriageways: no road
};

constexpr float LampLightMost = 1.2f;   ///< the most lamp light a point of the ground gets

/**
 * @brief Lays the light of the street lamps on a colour of the ground: it travels in the colour's alpha (the ground pass
 *        writes its own), and the shader lets it shine from dusk on only.
 * @param[in] col    the colour
 * @param[in] light  the light, 0..LampLightMost
 * @return the colour with its light
 */
Color underLamp( Color col, float light )
{
    col.a = static_cast<unsigned char>( 255.0f * ( 1.0f - clampf( light / LampLightMost, 0.0f, 1.0f ) ) + 0.5f );
    return col;
}

constexpr Mat   GroundMat = { -1.0f, 0.0f };          ///< marks land for the shader's neon grid
constexpr long  PassRamp = 60;        ///< segments before and after a pass over water across which the water comes to its height

/**
 * @brief The water below a pass (Serpentine::m_sheet): a flat sheet on the side below the foot, about 2.5 km deep, pale
 *        along the shore and deepening away from it. Laid in cells, since the world bends down with distance.
 * @param[in,out] ground  the chunk's ground mesh
 * @param[in]     pass    the pass
 * @param[in]     foot    the cross-section at its first segment (colours and water tone)
 * @param[in]     origin  the chunk's origin
 */
void passWater( MeshBuilder &ground, const Serpentine &pass, const Cross &foot, const Vec3d &origin )
{
    const double ax = pass.m_axisX, az = pass.m_axisZ;
    float        shore = 0.0f;   // how far below the foot the mountainside dips under
    while ( shore > -2000.0f && pass.height( pass.m_origin.m_x + ax * shore, pass.m_origin.m_z + az * shore ) >
                                    static_cast<double>( pass.m_sheet ) )
        shore -= 10.0f;
    const Color sea = foot.m_sea.m_color;
    const float lake = foot.m_fresh;
    const Color shallow = lerpColor( lerpColor( sea, Color{ 190, 240, 228, 255 }, 0.4f ),
                                     lerpColor( sea, Color{ 196, 186, 150, 255 }, 0.18f ), lake );
    const Color deep = lerpColor( lerpColor( scaleColor( sea, 0.62f ), Color{ 16, 40, 96, 255 }, 0.25f ),
                                  scaleColor( sea, 0.8f ), lake );
    constexpr int Rows = 9, Columns = 20;
    const float   along[Rows] = { 120.0f, shore + 20.0f, shore - 40.0f,  shore - 180.0f, shore - 380.0f,
                                  shore - 640.0f, shore - 980.0f, shore - 1500.0f, shore - 2500.0f };
    // (Darker and duller than the water beside a road: seen from high up through the air it would else pale into the sky.)
    const Color   dark = scaleColor( deep, 0.72f ), open = scaleColor( sea, 0.8f );
    const Color   tone[Rows] = { shallow, shallow, lerpColor( shallow, open, 0.6f ), open, lerpColor( open, dark, 0.5f ),
                                 dark, dark, dark, dark };
    const Mat     water = { foot.m_surface.m_waterGlow, foot.m_sea.m_gloss * 0.4f };
    const float   y = static_cast<float>( static_cast<double>( pass.m_sheet ) - origin.m_y ) - 0.25f;
    auto          spot = [&]( int r, int k )
    {
        const double d = along[r], l = -2500.0 + 5000.0 * static_cast<double>( k ) / Columns;
        return Vector3{ static_cast<float>( pass.m_origin.m_x + ax * d + az * l - origin.m_x ), y,
                        static_cast<float>( pass.m_origin.m_z + az * d - ax * l - origin.m_z ) };
    };
    for ( int r = 0; r + 1 < Rows; ++r )
        for ( int k = 0; k < Columns; ++k )
        {
            const Vector3 q[4] = { spot( r, k ), spot( r, k + 1 ), spot( r + 1, k + 1 ), spot( r + 1, k ) };
            const Color   col[4] = { tone[r], tone[r], tone[r + 1], tone[r + 1] };
            const Mat     mat[4] = { water, water, water, water };
            ground.quadV( q, col, mat );
        }
}

constexpr int   LandRows = static_cast<int>( std::size( LandOffsets ) );   ///< how many
constexpr float FrontWater = -1.4f;     ///< how high a waterfront's water may stand, above the road (m)
constexpr float FrontLift = 3.5f;       ///< and how far above the place's own water at most (m)
constexpr long  FrontRise = 6;          ///< segments over which it rises there (less than GroundPad)
constexpr int   FrontPeople = 4;        ///< most people a chunk's waterfronts have beyond its walkers
constexpr long  GroundPad = 8;          ///< segments beyond a chunk's ends whose ground is known (for what reaches across)
constexpr float MaxSpread = 3.0f;       ///< the most the ground may climb under a building's walls (m); steeper, it moves or stays away
constexpr Color Snow = { 236, 240, 246, 255 };         ///< snow on the land above the snow line
constexpr Color BareRock = { 126, 122, 116, 255 };     ///< rock above the tree line

/**
 * @brief Whether a country's motorway signs are green (else blue, as in most of Europe and Africa).
 * @param[in] country  its name (nullptr: a place off the map)
 * @return true for green
 */
bool greenSigns( const char *country )
{
    static const char *const green[] = { "USA",     "CANADA", "MEXICO", "JAPAN",     "CHINA",       "SOUTH KOREA",
                                         "ITALY",   "SWITZERLAND",     "SWEDEN",    "FINLAND",     "GREECE",
                                         "TURKEY",  "AUSTRALIA",       "NEW ZEALAND", "DENMARK", "CROATIA",
                                         "SLOVENIA", "SERBIA",         "BULGARIA",  "ROMANIA",     "CZECHIA",
                                         "SLOVAKIA", "RUSSIA",         "UKRAINE",   "TAIWAN",      "MALAYSIA",
                                         "PHILIPPINES", "VIETNAM",     "BRAZIL",    "COLOMBIA" };
    return country && std::any_of( std::begin( green ), std::end( green ),
                                   [country]( const char *name ) { return std::strcmp( name, country ) == 0; } );
}

/**
 * @brief The snow line at a segment, blended between its two places.
 * @param[in] seg   the segment
 * @param[in] look  the season there
 * @return metres above the sea
 */
float snowLine( const Segment &seg, const SeasonLook &look )
{
    const float a = placeSnowLine( static_cast<BiomeE>( seg.m_biome ), look.m_winter );
    const float b = placeSnowLine( static_cast<BiomeE>( seg.m_biomeTo ), look.m_winter );
    if ( a > 1e8f || b > 1e8f ) return seg.m_blend < 0.5f ? a : b;
    return lerpf( a, b, seg.m_blend );
}

/**
 * @brief Whether a prop is a tree (it casts a round soft patch on the ground and stays below the tree line).
 * @param[in] k  the kind
 * @return true for trees
 */
bool isTree( PropKindE k )
{
    using KindT = PropKindE;
    switch ( k )
    {
    case KindT::PINE:
    case KindT::SNOW_PINE:
    case KindT::OAK:
    case KindT::PALM:
    case KindT::DEAD_TREE:
    case KindT::AUTUMN_TREE:
    case KindT::BIRCH:
    case KindT::CHERRY:
    case KindT::JUNGLE_TREE:
    case KindT::ACACIA:
    case KindT::CYPRESS:
    case KindT::MOSS_TREE:
    case KindT::OLIVE:
    case KindT::POPLAR:
    case KindT::UMBRELLA_PINE:
    case KindT::SPRUCE:
    case KindT::BAOBAB:
    case KindT::EUCALYPTUS:
    case KindT::BANANA:
    case KindT::CEDAR:
    case KindT::REDWOOD:
    case KindT::WAX_PALM:
    case KindT::DRAGON_TREE:
    case KindT::TREE_FERN:
    case KindT::BROADLEAF:
    case KindT::DATE_PALM: return true;
    default: return false;
    }
}

/**
 * @brief Whether a tree is a conifer (a forest of them stands dark and pointed).
 * @param[in] k  the kind
 * @return true for conifers
 */
bool isConifer( PropKindE k )
{
    using KindT = PropKindE;
    return k == KindT::PINE || k == KindT::SNOW_PINE || k == KindT::SPRUCE || k == KindT::CEDAR ||
           k == KindT::REDWOOD || k == KindT::CYPRESS;
}

/**
 * @brief Whether a prop stands in a line along the road and should follow the ground's slope (fences, walls, rows).
 * @param[in] k  the kind
 * @return true for those
 */
bool followsSlope( PropKindE k )
{
    using KindT = PropKindE;
    return k == KindT::FENCE || k == KindT::STONE_WALL || k == KindT::RANCH_FENCE || k == KindT::HEDGE ||
           k == KindT::VINE_ROW || k == KindT::TEA_ROW || k == KindT::PIPELINE;
}

/** @brief Paints for rows of houses whose rule asks for a different colour each (PropRule::m_pastel). */
constexpr Color Pastels[] = { { 236, 170, 180, 255 }, { 170, 206, 230, 255 }, { 240, 220, 140, 255 },
                              { 180, 220, 170, 255 }, { 240, 180, 130, 255 }, { 200, 180, 230, 255 },
                              { 240, 240, 232, 255 }, { 230, 130, 110, 255 }, { 140, 200, 200, 255 },
                              { 250, 200, 90, 255 } };

/**
 * @brief A point on a cross-section.
 * @param[in] x  the cross-section
 * @param[in] l  metres to the right
 * @param[in] h  metres above the road's height there
 * @return the point
 */
Vector3 at( const Cross &x, float l, float h )
{
    const float bankL = clampf( l, -x.m_hw - RumbleWidth, x.m_hw + RumbleWidth );
    return Vector3{ x.m_center.x + x.m_right.x * l, x.m_center.y - bankL * x.m_tanBank + h,
                    x.m_center.z + x.m_right.z * l };
}

/**
 * @brief The season a place's look shows, as a bit of PropRule::m_seasons (the tropics and the deserts: summer).
 * @param[in] s  the look
 * @return 1 spring, 2 summer, 4 autumn, 8 winter
 */
uint8_t seasonBit( const SeasonLook &s )
{
    if ( s.m_winter > 0.4f ) return 8;
    if ( s.m_autumn > 0.3f || s.m_bare > 0.4f ) return 4;
    return s.m_spring > 0.3f ? 1 : 2;
}

/**
 * @brief The species whose bare boughs stand for an older leafy model in winter.
 * @param[in] k  the prop
 * @return its number (floraSpecies()), or -1 for what keeps its own form
 */
int bareProxy( PropKindE k )
{
    static const int oak = floraByName( "oak" ), birch = floraByName( "birch" ), poplar = floraByName( "poplar" ),
                     lime = floraByName( "lime" );
    switch ( k )
    {
    case PropKindE::OAK: return oak;
    case PropKindE::AUTUMN_TREE: { static const int maple = floraByName( "sugar maple" ); return maple; }
    case PropKindE::BROADLEAF: return lime;
    case PropKindE::BIRCH: return birch;
    case PropKindE::POPLAR: return poplar;
    default: return -1;
    }
}

/**
 * @brief Whether a kind is a building that stands on a plot in a town, a city or a village.
 * @param[in] k     the kind
 * @param[out] tall  a high-rise
 * @return true for houses and high-rises
 */
bool plotted( PropKindE k, bool &tall )
{
    using KindT = PropKindE;
    tall = k == KindT::BUILDING || k == KindT::TOWER || k == KindT::NEON_TOWER || k == KindT::GLASS_TOWER ||
           k == KindT::PANEL_BLOCK;
    return tall || k == KindT::HOUSE || k == KindT::SNOW_HOUSE || k == KindT::CABIN || k == KindT::HUT ||
           k == KindT::COTTAGE || k == KindT::FLAT_HOUSE || k == KindT::CHALET || k == KindT::HALF_TIMBER ||
           k == KindT::ROW_HOUSES || k == KindT::ADOBE || k == KindT::RONDAVEL || k == KindT::FAVELA ||
           k == KindT::HANOK || k == KindT::GASSHO || k == KindT::HUIZHOU_HOUSE || k == KindT::CAPE_DUTCH ||
           k == KindT::YURT || k == KindT::REED_HOUSE || k == KindT::TRULLO;
}

/**
 * @brief Whether a prop is a building that stands on its own (a barn, a church, a castle): like the houses on the plots
 *        it needs flat enough ground under its footprint, and a plinth where the ground falls away.
 * @param[in] k  the kind
 * @return true for those
 */
bool standsOnFootprint( PropKindE k )
{
    using KindT = PropKindE;
    switch ( k )
    {
    case KindT::BARN:
    case KindT::SILO:
    case KindT::WINDMILL:
    case KindT::DUTCH_MILL:
    case KindT::ROUND_MILL:
    case KindT::PAGODA:
    case KindT::LIGHTHOUSE:
    case KindT::CHURCH:
    case KindT::ONION_CHURCH:
    case KindT::MOSQUE:
    case KindT::STUPA:
    case KindT::WAT:
    case KindT::TEMPLE_TOWER:
    case KindT::KASBAH:
    case KindT::CASTLE:
    case KindT::WATCHTOWER:
    case KindT::FORT:
    case KindT::GRAIN_ELEVATOR:
    case KindT::DINER:
    case KindT::GAS_STATION:
    case KindT::CASINO:
    case KindT::SUPERTALL:
    case KindT::CONTAINERS: return true;
    default: return false;
    }
}

/**
 * @brief Whether a prop is a structure that stands where it is put and never gives way to a slope: like a building it
 *        stands on its base (on a terrace where the ground climbs under it), but it neither moves nor stays away.
 * @param[in] k  the kind
 * @return true for the places' landmarks, towers, pylons, pyramids, ruins and the like
 */
bool keepsItsPlace( PropKindE k )
{
    using KindT = PropKindE;
    switch ( k )
    {
    case KindT::LANDMARK:
    case KindT::RUIN:
    case KindT::DOME:
    case KindT::CHIMNEY:
    case KindT::WATER_TOWER:
    case KindT::PUMPJACK:
    case KindT::WIND_PUMP:
    case KindT::COLUMNS:
    case KindT::AQUEDUCT:
    case KindT::PYRAMID:
    case KindT::STEP_PYRAMID:
    case KindT::STONE_PYRAMID:
    case KindT::TEMPLE_GATE:
    case KindT::TV_TOWER:
    case KindT::LATTICE_TOWER:
    case KindT::POWER_PYLON:
    case KindT::CRANE:
    case KindT::ANTENNA: return true;
    default: return false;
    }
}

/** @brief What a building stands on where the ground climbs under it. */
enum class UnderE
{
    EARTH,   ///< a terrace of earth in the land's colour
    STONE,   ///< a base of stone or plaster under its walls (and earth below it where the ground falls further)
    STILTS   ///< posts: the house stands over the ground
};

/** @brief The plots of a place: its buildings in rows back from the road instead of scattered. */
struct Plots
{
    std::array<size_t, 16> m_rule{};           ///< the building rules
    std::array<float, 16>  m_upTo{};           ///< their chances summed up to each (to pick one by weight)
    int                    m_count = 0;        ///< how many
    float                  m_along = 0.0f;     ///< a plot's length along the road (m)
    float                  m_across = 0.0f;    ///< a row's depth
    float                  m_nearest = 0.0f;   ///< the first row's front from the road's edge
    float                  m_half = 0.0f;      ///< half the widest building
    int                    m_rows = 0;         ///< rows back from the road
    bool                   m_city = false;     ///< a town or a city, built all along (else villages here and there)
    const PlaceStyles     *m_styles = nullptr;   ///< the shapes of its country in the place of the general buildings

    /**
     * @brief Whether a rule stands on the plots.
     * @param[in] r  the rule's index
     * @return true if it does
     */
    bool has( size_t r ) const
    {
        return std::find( m_rule.begin(), m_rule.begin() + m_count, r ) != m_rule.begin() + m_count;
    }
};

/**
 * @brief Lays out a place's plots: as wide as its widest building, a city's rows some 300 m back (the skyline behind
 *        the street), a village's two or three.
 * @param[in] rule    the place
 * @param[in] models  the footprints
 * @return the plots (m_count 0: no buildings)
 */
Plots plotsOf( const BiomeDef &rule, const Models &models )
{
    Plots p;
    float tallChance = 0.0f, houseChance = 0.0f, nearest = 1e9f, farthest = 0.0f, widest = 0.0f;
    p.m_styles = &placeStyles( rule );
    for ( size_t r = 0; r < rule.m_props.size() && p.m_count < static_cast<int>( p.m_rule.size() ); ++r )
    {
        const PropRule &pr = rule.m_props[r];
        bool            tall = false;
        if ( pr.m_perStage > 0 || pr.m_onWater || pr.m_soft || !plotted( pr.m_kind, tall ) ) continue;
        ( tall ? tallChance : houseChance ) += pr.m_chance;
        p.m_rule[static_cast<size_t>( p.m_count )] = r;
        p.m_upTo[static_cast<size_t>( p.m_count )] = tallChance + houseChance;
        ++p.m_count;
        nearest = std::min( nearest, pr.m_nearest );
        farthest = std::max( farthest, pr.m_farthest );
        const BuildingStyle *style = p.m_styles->m_any ? p.m_styles->m_ofRule[r] : nullptr;
        if ( !style )
            widest = std::max( widest, models.propFootprint( pr.m_kind ) * pr.m_scaleMax );
        else
            for ( const auto &shape : style->m_shapes )
                widest = std::max( widest, models.landmarkFootprint( shape.first ) );
    }
    if ( p.m_count == 0 ) return p;
    p.m_city = rule.m_town;
    p.m_along = std::max( 8.0f, widest ) + ( p.m_city ? 4.0f : 7.0f );
    if ( p.m_city && p.m_styles->m_any )
    {   // Closed rows of houses fill a plot from end to end.
        const float block = static_cast<float>( p.m_styles->m_block ) * SegmentLength;
        p.m_along = std::ceil( p.m_along / block - 0.01f ) * block;
    }
    p.m_across = p.m_along + 3.0f;
    p.m_nearest = nearest;
    p.m_half = std::max( 4.0f, widest * 0.5f );
    const float deepest =
        p.m_city ? std::max( farthest, tallChance >= 0.05f ? 320.0f : 160.0f ) : nearest + 3.0f * p.m_across;
    p.m_rows = std::clamp( static_cast<int>( ( deepest - nearest ) / p.m_across ), 2, p.m_city ? 10 : 3 );
    return p;
}

/**
 * @brief The biome definition that rules a segment's discrete choices (rails, lamps, props).
 * @param[in] seg  the segment
 * @param[in] h    a random number 0..1 (props pick either side of a crossfade)
 * @return the definition
 */
const BiomeDef &ruling( const Segment &seg, float h )
{
    return biomeDef( static_cast<BiomeE>( h < seg.m_blend ? seg.m_biomeTo : seg.m_biome ) );
}

/** @brief A town's street on one side of a segment. */
struct Pavement
{
    float m_width = 0.0f;       ///< the pavement's width beyond the parking lane (0: no town here)
    bool  m_crossing = false;   ///< a cross street meets the road here: its lights, a zebra, no pavement
};

/**
 * @brief Whether a segment's side is a town's street (its plots are a city's), and where its cross streets meet it.
 * @param[in] track   the road
 * @param[in] models  the props (their footprints set the plots)
 * @param[in] seed    the track's seed
 * @param[in] j       the segment
 * @param[in] side    -1 left, 1 right
 * @return the pavement there
 */
Pavement pavementAt( const Track &track, const Models &models, uint64_t seed, long j, float side )
{
    Pavement        p;
    // A motorway through a town has its houses behind the verge: no pavement, no parked cars, no side streets.
    if ( track.segment( j ).motorway() ) return p;
    const uint64_t  sideKey = side < 0 ? 0x1111ull : 0x2222ull;
    const BiomeDef &rule = ruling( track.segment( j ), hashFloat( seed ^ sideKey, static_cast<uint64_t>( j ) ) );
    const Plots     plots = plotsOf( rule, models );
    if ( !plots.m_city ) return p;
    p.m_width = clampf( plots.m_nearest - 2.0f, 2.5f, 6.0f );
    // A city leaves every fourth plot free for a cross street (the scattered props' loop does the same).
    const long segs = std::max( 2L, std::lround( plots.m_along / SegmentLength ) );
    p.m_crossing = ( j / segs ) % 4 == 0 && j % segs == segs / 2;
    return p;
}

constexpr float TunnelLift = 18.0f;    ///< height of the hill over a tunnel
constexpr float BendLift = 9.5f;       ///< and over a hairpin's ("bendtunnels"), under the leg above
constexpr float ValleyDepth = 22.0f;   ///< depth of the valley under a bridge
constexpr int   RampSegments = 7;      ///< segments over which the hill rises and the valley falls

/**
 * @brief How much of the hill over a tunnel stands at a segment (1 in the tunnel, falling off before and after).
 * @param[in] track  the road
 * @param[in] index  the segment
 * @return 0..1
 */
float tunnelCover( const Track &track, long index )
{
    float best = 0.0f;
    for ( long d = -RampSegments; d <= RampSegments; ++d )
        if ( track.segment( index + d ).m_flags & SEG_TUNNEL )
            best =
                std::max( best, 1.0f - static_cast<float>( std::abs( d ) ) / static_cast<float>( RampSegments + 1 ) );
    return best;
}

/**
 * @brief How much of a segment belongs to places of a kind (crossfaded at a border).
 * @param[in] seg   the segment
 * @param[in] what  the kind: BiomeDef::m_tide or m_ice
 * @return 0..1
 */
float placeShare( const Segment &seg, bool BiomeDef::*what )
{
    const float a = biomeDef( static_cast<BiomeE>( seg.m_biome ) ).*what ? 1.0f : 0.0f;
    const float b = biomeDef( static_cast<BiomeE>( seg.m_biomeTo ) ).*what ? 1.0f : 0.0f;
    return lerpf( a, b, seg.m_blend );
}

/**
 * @brief What lies on one segment's stretch of the frozen sea: drifts of snow, and dark cracks running off.
 * @param[in,out] out    the ground's triangles
 * @param[in]     A      the segment's start
 * @param[in]     B      its end
 * @param[in]     j      its number
 * @param[in]     side   -1 left, 1 right
 * @param[in]     seed   the road's seed
 * @param[in]     ya     the ice's height over the road at the start
 * @param[in]     yb     and at the end
 * @param[in]     ice    the ice's colour
 */
void iceSheet( MeshBuilder &out, const Cross &A, const Cross &B, long j, float side, uint64_t seed, float ya, float yb,
               Color ice )
{
    const uint64_t key = seed ^ ( side < 0.0f ? 0x1CE1ull : 0x1CE2ull );
    auto           roll = [&]( int k ) { return hashFloat( key + static_cast<uint64_t>( k ), static_cast<uint64_t>( j ) ); };
    // A point on the ice, t along the segment, off the road's edge.
    auto spot = [&]( float t, float off )
    {
        return Vector3Lerp( at( A, side * ( A.m_edge + off ), ya + 0.03f ), at( B, side * ( B.m_edge + off ), yb + 0.03f ),
                            t );
    };
    const Mat  matt = { 0.0f, 0.1f }, shine = { 0.0f, 0.6f };
    auto       lay = [&]( Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color col, Mat m )
    {
        // (Wound so that both sides of the road show it from above.)
        if ( side > 0.0f )
            out.quad( a, b, c, d, col, m );
        else
            out.quad( d, c, b, a, col, m );
    };
    for ( int k = 0; k < 3; ++k )
    {
        // A drift: a low, ragged patch of snow, longer than wide, some near the lane and most far out.
        if ( roll( k * 5 ) > 0.6f ) continue;
        const float off = 7.0f + roll( k * 5 + 1 ) * roll( k * 5 + 1 ) * 130.0f, wide = 0.8f + 3.0f * roll( k * 5 + 2 );
        const float t0 = roll( k * 5 + 3 ) * 0.4f, t1 = t0 + 0.3f + 0.7f * roll( k * 5 + 4 );
        const Color snow = scaleColor( Color{ 226, 234, 242, 255 }, 0.95f + 0.05f * roll( k * 5 + 2 ) );
        lay( spot( t0, off ), spot( t0 + 0.2f, off + wide ), spot( t1, off + wide * 0.8f ), spot( t1 + 0.15f, off - 0.3f ),
             snow, matt );
    }
    if ( roll( 40 ) < 0.4f )
    {
        // A crack in three kinks.
        float off = 6.0f + roll( 41 ) * 40.0f, t = roll( 42 ) * 0.5f;
        for ( int k = 0; k < 3; ++k )
        {
            const float next = off + ( roll( 43 + k ) - 0.35f ) * 9.0f, on = t + 0.35f + 0.3f * roll( 47 + k );
            lay( spot( t, off ), spot( t, off + 0.16f ), spot( on, next + 0.1f ), spot( on, next ), scaleColor( ice, 0.62f ),
                 shine );
            off = next, t = on;
        }
    }
}

/**
 * @brief The biome a bridge segment belongs to (the one ruling its middle, so a whole bridge has one style).
 * @param[in] seg  the segment
 * @return the definition
 */
const BiomeDef &bridgeBiome( const Segment &seg )
{
    return biomeDef( static_cast<BiomeE>( seg.m_blend < 0.5f ? seg.m_biome : seg.m_biomeTo ) );
}

/**
 * @brief The biome a bridge segment belongs to, by its number (see bridgeBiome).
 * @param[in] seg  the segment
 * @return the biome
 */
BiomeE bridgeBiomeId( const Segment &seg )
{
    return static_cast<BiomeE>( seg.m_blend < 0.5f ? seg.m_biome : seg.m_biomeTo );
}

/**
 * @brief The look of two waters mixed.
 * @param[in] a  one
 * @param[in] b  the other
 * @param[in] t  0 (a) .. 1 (b)
 * @return the mix
 */
WaterTone mixTone( const WaterTone &a, const WaterTone &b, float t )
{
    return WaterTone{ lerpColor( a.m_color, b.m_color, t ), lerpf( a.m_gloss, b.m_gloss, t ) };
}

/**
 * @brief Whether a biome's water carries flotsam: its inland water and a town's harbour.
 * @param[in] d  the biome
 * @return true if it may
 */
bool floats( const BiomeDef &d )
{
    return d.m_fresh || builtUp( d );
}

/**
 * @brief How deep the valley under a bridge of a style is.
 * @param[in] style  how the bridge is built
 * @return metres below the road
 */
float styleDepth( BridgeE style )
{
    switch ( style )
    {
    case BridgeE::VIADUCT: return 55.0f;
    case BridgeE::ARCH: return 24.0f;
    case BridgeE::TRUSS: return 20.0f;
    case BridgeE::SUSPENSION: return 34.0f;
    case BridgeE::CABLE_STAYED: return 30.0f;
    case BridgeE::COVERED: return 9.0f;
    case BridgeE::CAUSEWAY: return 3.2f;
    default: return ValleyDepth;
    }
}

/**
 * @brief How deep the valley under a bridge is at a segment (1 under the bridge, rising at its ends).
 * @param[in]  track   the road
 * @param[in]  index   the segment
 * @param[out] metres  the full depth for the nearest bridge's style (if not null)
 * @return 0..1
 */
float valleyDepth( const Track &track, long index, float *metres = nullptr )
{
    float best = 0.0f;
    for ( long d = -RampSegments; d <= RampSegments; ++d )
    {
        const Segment &s = track.segment( index + d );
        if ( !( s.m_flags & SEG_BRIDGE ) ) continue;
        const float v = 1.0f - static_cast<float>( std::abs( d ) ) / static_cast<float>( RampSegments + 1 );
        if ( v > best )
        {
            best = v;
            if ( metres ) *metres = styleDepth( bridgeBiome( s ).m_bridge );
        }
    }
    return smoothstepf( 0.0f, 1.0f, best );
}

/**
 * @brief A box turned to the road: centre, the road's right and forward, half sizes across, up and along.
 * @param[out] m        where the triangles go
 * @param[in]  c        centre
 * @param[in]  right    the road's right
 * @param[in]  forward  the road's forward
 * @param[in]  hx       half size across
 * @param[in]  hy       half height
 * @param[in]  hz       half size along
 * @param[in]  col      colour
 */
void obox( MeshBuilder &m, Vector3 c, Vector3 right, Vector3 forward, float hx, float hy, float hz, Color col )
{
    auto p = [&]( float x, float y, float z )
    { return Vector3{ c.x + right.x * x + forward.x * z, c.y + y, c.z + right.z * x + forward.z * z }; };
    const Vector3 v[8] = { p( -hx, -hy, -hz ), p( hx, -hy, -hz ), p( hx, hy, -hz ), p( -hx, hy, -hz ),
                           p( -hx, -hy, hz ),  p( hx, -hy, hz ),  p( hx, hy, hz ),  p( -hx, hy, hz ) };
    m.quad( v[0], v[1], v[2], v[3], col );
    m.quad( v[5], v[4], v[7], v[6], col );
    m.quad( v[4], v[0], v[3], v[7], scaleColor( col, 0.9f ) );
    m.quad( v[1], v[5], v[6], v[2], scaleColor( col, 0.9f ) );
    m.quad( v[3], v[2], v[6], v[7], scaleColor( col, 1.05f ) );
    m.quad( v[4], v[5], v[1], v[0], scaleColor( col, 0.7f ) );
}

/** @brief How a national park's gate is built. */
struct ParkStyle
{
    const char *m_pillar;   ///< the shape of its two pillars (data/landmarks/99z-park.txt)
    const char *m_kiosk;    ///< and of the kiosk beside them
    const char *m_ranger;   ///< the ranger before it
    Color       m_beam;     ///< the beam over the road
    Color       m_roof;     ///< a little roof on the beam (alpha 0: none)
};

/**
 * @brief The gate of a region: log beams in North America, thatch and stone in Africa, timber in Asia and Oceania,
 *        stone pillars in Europe, plain painted boards elsewhere.
 * @param[in] fleet  the country's region
 * @return the style
 */
ParkStyle parkStyle( FleetE fleet )
{
    switch ( fleet )
    {
    case FleetE::NORTH_AMERICA:
        return { "PARK_PILLAR_LOG", "PARK_KIOSK_LOG", "PARK_RANGER_B", { 112, 76, 46, 255 }, { 0, 0, 0, 0 } };
    case FleetE::AFRICA:
        return { "PARK_PILLAR_THATCH", "PARK_KIOSK_THATCH", "PARK_RANGER_A", { 104, 72, 44, 255 }, { 196, 164, 92, 255 } };
    case FleetE::SOUTH_ASIA:
        return { "PARK_PILLAR_TIMBER", "PARK_KIOSK_TIMBER", "PARK_RANGER_B", { 130, 84, 48, 255 }, { 120, 60, 40, 255 } };
    case FleetE::SOUTHEAST_ASIA:
    case FleetE::EAST_ASIA:
    case FleetE::OCEANIA:
        return { "PARK_PILLAR_TIMBER", "PARK_KIOSK_TIMBER", "PARK_RANGER_C", { 130, 84, 48, 255 }, { 70, 90, 62, 255 } };
    case FleetE::EUROPE:
    case FleetE::BRITISH:
    case FleetE::EASTERN:
        return { "PARK_PILLAR_STONE", "PARK_KIOSK_STONE", "PARK_RANGER_C", { 150, 144, 132, 255 }, { 0, 0, 0, 0 } };
    default:
        return { "PARK_PILLAR_BOARD", "PARK_KIOSK_BOARD", "PARK_RANGER_B", { 74, 96, 62, 255 }, { 0, 0, 0, 0 } };
    }
}

/**
 * @brief The beam of a park's gate over the road, its boards with the place's name hanging from it, in the frame of a
 *        sign: read by the driver, whose left is +x.
 * @param[out] out    where the triangles go
 * @param[in]  here   the place
 * @param[in]  style  the gate
 * @param[in]  span   half the distance between the pillars
 */
void buildParkGate( MeshBuilder &out, const BiomeDef &here, const ParkStyle &style, float span )
{
    out.box( Vector3{ 0.0f, 8.75f, 0.0f }, Vector3{ span + 0.7f, 0.25f, 0.25f }, style.m_beam );
    // The name as large as the gate allows, the kind of park under it.
    auto fitted = [&]( const char *text, float cap )
    {
        std::vector<std::pair<Vector2, Vector2>> lines;
        const float                              w = textStrokes( text, lines );
        return std::min( cap, ( span * 2.0f - 2.0f ) / ( w + 1.8f ) );
    };
    const float cap = fitted( here.m_name, 0.62f );
    buildPlaceSign( out, here.m_name, 5, cap, here.m_parkName ? 7.15f : 6.7f, false );
    if ( here.m_parkName ) buildPlaceSign( out, here.m_parkName, 5, fitted( here.m_parkName, 0.4f ), 6.2f, false );
    for ( float x : { -1.2f, 1.2f } )
        out.box( Vector3{ x, 7.6f, 0.06f }, Vector3{ 0.04f, 1.0f, 0.03f }, Color{ 60, 46, 34, 255 } );
    if ( style.m_roof.a == 0 ) return;
    const float s = span + 1.1f;
    for ( float z : { -0.9f, 0.9f } )
    {
        const float   a = z < 0.0f ? s : -s;
        const Vector3 q0{ a, 9.0f, z }, q1{ -a, 9.0f, z }, q2{ -a, 9.85f, 0.0f }, q3{ a, 9.85f, 0.0f };
        out.quad( q0, q1, q2, q3, style.m_roof );
        out.quad( q3, q2, q1, q0, scaleColor( style.m_roof, 0.6f ) );
    }
}

/** @brief Where the seller of a stand shape stands, in the shape's own frame. */
struct SellerSpot
{
    float m_x = 0.0f;    ///< across (+x towards the road)
    float m_z = 0.0f;    ///< along
    bool  m_ok = false;  ///< the shape has a place for a seller
};

/**
 * @brief Where the seller of a stand shape stands: behind its counter, else beside it away from the road (found once per
 *        shape, from its geometry).
 * @param[in] name   the shape's name
 * @param[in] shape  its triangles
 * @return the spot
 */
SellerSpot sellerSpotOf( const std::string &name, const MeshBuilder &shape )
{
    static std::mutex                            lock;
    static std::unordered_map<std::string, SellerSpot> spots;
    static int                                   generation = -1;
    const std::lock_guard<std::mutex>            guard( lock );
    if ( generation != dataGeneration() )
    {
        spots.clear();
        generation = dataGeneration();
    }
    const auto it = spots.find( name );
    if ( it != spots.end() ) return it->second;
    SellerSpot spot;
    bool       behind = false;
    spot.m_ok = lifeSellerSpot( shape, spot.m_x, spot.m_z, behind );
    return spots.emplace( name, spot ).first->second;
}

/**
 * @brief Whether a segment of a town lies where a cross street goes off (every fourth plot, SideStreet.h).
 * @param[in] j         segment
 * @param[in] plotSegs  segments per plot
 * @return true: what stands at the road is dropped there
 */
bool nearCrossStreet( long j, long plotSegs )
{
    const long  round = 4 * plotSegs, in = ( ( j % round ) + round ) % round;
    const float middle = ( static_cast<float>( plotSegs / 2 ) + 0.5f ) * SegmentLength;
    float       off = std::abs( ( static_cast<float>( in ) + 0.5f ) * SegmentLength - middle );
    off = std::min( off, static_cast<float>( round ) * SegmentLength - off );
    return off < SideHalfTaken + 0.5f * SegmentLength;
}

}   // namespace

bool townPlace( const BiomeDef &rule )
{
    return rule.m_town;
}

bool hasBuildings( const BiomeDef &rule )
{
    return std::any_of( rule.m_props.begin(), rule.m_props.end(),
                        []( const PropRule &pr )
                        {
                            bool tall = false;
                            return pr.m_perStage == 0 && !pr.m_onWater && !pr.m_soft && plotted( pr.m_kind, tall );
                        } );
}

bool placeHasHouses( const BiomeDef &place )
{
    return hasBuildings( place );
}

float placeTreeShare( const BiomeDef &place )
{
    float trees = 0.0f;
    for ( const PropRule &pr : place.m_props )
        if ( isTree( pr.m_kind ) && !pr.m_onWater && pr.m_perStage == 0 ) trees += pr.m_chance;
    return trees;
}

float placeSnowLine( BiomeE place, float winter )
{
    GeoPoint where;
    if ( biomeDef( place ).m_climate == ClimateE::NONE || !placeLocation( place, where ) ) return 1e9f;
    const float lat = std::abs( where.m_lat );
    float       line = std::max( 0.0f, 4900.0f - 80.0f * std::max( 0.0f, lat - 20.0f ) );
    const PlaceClimate *c = placeClimate( place );
    if ( !c ) return line - 1400.0f * winter;
    const float road = biomeDef( place ).m_altitude;
    if ( c->m_warm >= 6.0f && road > line - 300.0f ) line = std::max( line, road + 100.0f * ( c->m_warm - 1.0f ) );
    // What falls in the cold months, more where the frost keeps it lying; and no lower than where it freezes.
    const float lying = smoothstepf( 2.0f, 20.0f, c->m_winterP * ( 1.0f + std::max( 0.0f, -c->m_winterT ) * 0.25f ) );
    float       low = line - 1400.0f * lying;
    if ( c->m_winterT > 0.0f ) low = std::max( low, std::min( line, road + 150.0f * c->m_winterT ) );
    return lerpf( line, low, winter );
}

float placeTreeLine( BiomeE place )
{
    const float snow = placeSnowLine( place, 0.0f );
    if ( snow > 1e8f ) return 1e9f;
    // Where the data names woods they grow at the height of its road and well above: far from the sea the trees climb
    // higher than the snow line tells (Yellowstone, the Tetons).
    const BiomeDef &d = biomeDef( place );
    const float     line = snow - 700.0f;
    return placeTreeShare( d ) >= 0.15f ? std::max( line, d.m_altitude + 650.0f ) : line;
}

float World::terrainHeight( const Track &track, long index, float lateral, const Terrain &terrain, float edge )
{
    const float plain = plainHeight( track, index, lateral, terrain, edge );
    return reliefHeight( track, index, lateral < 0.0f ? 0 : 1, std::max( 0.0f, std::abs( lateral ) - edge ), plain );
}

float World::plainHeight( const Track &track, long index, float lateral, const Terrain &terrain, float edge )
{
    const float    a = std::max( 0.0f, std::abs( lateral ) - edge );
    const bool     left = lateral < 0.0f;
    const double   s = static_cast<double>( index ) * SegmentLength;
    const uint64_t seed = track.seed();
    if ( const Serpentine *sp = track.serpentineAt( index ) )
    {
        // A pass in hairpins: one mountainside for all its legs (Track.h, Serpentine), so the land at a point lies as
        // high whichever leg it is seen from; near the road it comes down to the shoulder.
        const Segment &seg = track.segment( index );
        const Vector3  r = headingRight( seg.m_heading );
        const double   x = seg.m_pos.m_x + static_cast<double>( r.x * lateral ),
                       z = seg.m_pos.m_z + static_cast<double>( r.z * lateral );
        const float    bankL = clampf( lateral, -seg.m_halfWidth - RumbleWidth, seg.m_halfWidth + RumbleWidth );
        const float    road = static_cast<float>( seg.m_pos.m_y ) - bankL * std::tan( seg.m_bank );
        const float    rough =
            6.0f * ( valueNoise( x * 0.012, z * 0.012, seed + 31 ) - 0.5f ) * smoothstepf( 15.0f, 70.0f, a );
        const float side = static_cast<float>( sp->height( x, z ) ) - road + rough;
        const float h = lerpf( -0.35f * smoothstepf( 0.0f, 4.0f, a ), side, smoothstepf( 2.0f, 9.0f, a ) );
        // Over a hairpin in the rock the mountain closes above the tube.
        float cover = tunnelCover( track, index );
        // (Where a rock face stands, no ramp of earth leads up to the mouth.)
        if ( !( seg.m_flags & SEG_TUNNEL ) && bendFace( biomeDef( static_cast<BiomeE>( seg.m_biome ) ) ) ) cover = 0.0f;
        if ( cover <= 0.0f ) return h;
        const float lid = BendLift * cover * smoothstepf( 0.0f, 3.0f, a ) * ( 1.0f - smoothstepf( 30.0f, 80.0f, a ) );
        return std::max( h, lid );
    }
    // Round a fork the land lies flat and level with the road, far out to where the other carriageway goes; so does the
    // land of a landing plane's runway, on its side.
    float       keep = 1.0f - track.segment( index ).m_flat * ( 1.0f - smoothstepf( 160.0f, 260.0f, a ) );
    const float runway = track.segment( index ).m_runway;
    if ( runway != 0.0f && ( runway > 0.0f ) != left ) keep *= 1.0f - std::abs( runway );
    float       h = -0.35f * smoothstepf( 0.0f, 4.0f, a ) * keep;
    const float wall = ( left ? terrain.m_wallLeft : terrain.m_wallRight ) * keep;
    const float n1 = valueNoise( s * 0.012, lateral * 0.02, seed + 11 );
    h += wall * smoothstepf( 8.0f, 70.0f, a ) * ( 0.75f + 0.45f * n1 );
    const float hills = fbm( s * 0.0035, lateral * 0.005, seed + 23 ) * 0.5f + 0.5f;
    h += terrain.m_hills * keep * smoothstepf( 30.0f, 220.0f, a ) * hills * 1.6f;
    const float water = ( left ? terrain.m_waterLeft : terrain.m_waterRight ) * keep;
    // Under an ice road's frozen sea the ground lies just below the ice, so that what stands out there stands on it.
    const float ice = placeShare( track.segment( index ), &BiomeDef::m_ice );
    if ( water > 0.0f )
        h = lerpf( h, terrain.m_seaLevel - lerpf( 4.5f, 0.15f, ice ), water * smoothstepf( 4.0f, 22.0f, a ) );
    if ( const float tide = placeShare( track.segment( index ), &BiomeDef::m_tide ); tide > 0.0f )
    {
        // Tidal flats: falling very gently from the causeway, rippled, with shallow pools and channels.
        const float ripple = valueNoise( s * 0.045, lateral * 0.07, seed + 71 ) - 0.5f;
        const float flats = -0.35f * smoothstepf( 0.0f, 4.0f, a ) - 0.2f * smoothstepf( 4.0f, 14.0f, a ) -
                            1.55f * smoothstepf( 14.0f, 260.0f, a ) + 0.45f * ripple * smoothstepf( 6.0f, 20.0f, a );
        h = lerpf( h, flats, tide );
    }
    const float cover = tunnelCover( track, index );
    if ( cover > 0.0f )
        h += TunnelLift * cover * smoothstepf( 0.0f, 6.0f, a ) * ( 1.0f - smoothstepf( 60.0f, 140.0f, a ) );
    float       metres = ValleyDepth;
    const float valley = valleyDepth( track, index, &metres );
    if ( valley > 0.0f )
    {
        const bool under = track.segment( index ).m_flags & SEG_BRIDGE;
        h -= metres * valley * ( under ? 1.0f : smoothstepf( 0.0f, 12.0f, a ) ) *
             ( 1.0f - smoothstepf( 80.0f, 200.0f, a ) );
    }
    // A motorway's shallow cutting or its bank (Motorway.h): the land beside it, not the water, rises or falls.
    if ( water <= 0.0f && a > 1.0f )
        h += motorwayLand( track, index ) * smoothstepf( 2.5f, 8.0f, a ) * ( 1.0f - smoothstepf( 45.0f, 120.0f, a ) );
    // The cutting to an undersea tunnel: the land stays up behind its walls while the road sinks.
    h += track.segment( index ).m_trench * smoothstepf( 2.0f, 3.0f, a );
    return h;
}

long landmarkSpot( uint64_t seed, size_t rule, int k, int of, long stage, long segments, bool &right )
{
    const uint64_t h =
        hash64( seed ^ ( rule * 131 + static_cast<uint64_t>( k ) * 977 + static_cast<uint64_t>( stage ) * 7919 ) );
    right = ( ( h >> 20 ) & 1u ) != 0;
    // The same building at even distances, so that nobody sees it twice at a time; the stage's landmarks are shifted
    // against one another by the golden section, which keeps any number of them apart.
    const double first = static_cast<double>( hashFloat( seed ^ 0x51EDull, static_cast<uint64_t>( stage ) ) );
    const double shift = first + 0.6180339887 * static_cast<double>( rule );
    const double at = ( static_cast<double>( k ) + shift - std::floor( shift ) ) / static_cast<double>( std::max( 1, of ) );
    return 60 + static_cast<long>( at * static_cast<double>( std::max( 1L, segments - 120 ) ) );
}

long propSpot( const Track &track, const PropRule &pr, size_t rule, int k, long stage, uint64_t seed, bool &right )
{
    const int  at = static_cast<int>( stage );
    const long segments = track.stageSegments( at );
    if ( pr.m_goal <= 0.0f ) return landmarkSpot( seed, rule, k, pr.m_perStage, stage, segments, right );
    right = true;
    long         local = segments - 1 - std::lround( pr.m_goal / SegmentLength );
    const double start = static_cast<double>( track.stageSegment( at ) ) * SegmentLength;
    const double end = start + static_cast<double>( segments ) * SegmentLength;
    if ( const Crossing xc = track.crossingAt( end - 1.0 ); xc.m_type != CrossingE::NONE && xc.m_board > start + 500.0 )
        local = std::min( local, static_cast<long>( ( xc.m_board - start - 120.0 ) / SegmentLength ) );
    return std::max( 0L, local );
}

namespace
{

/**
 * @brief The nine meshes of a chunk, in the order their data is copied.
 * @param[in] c  the chunk
 * @return the meshes
 */
std::array<Mesh *, 9> meshesOf( Chunk &c )
{
    return { &c.m_ground, &c.m_props, &c.m_scenery, &c.m_sceneryFar, &c.m_glass, &c.m_decals, &c.m_life, &c.m_lifeFair, &c.m_tide };
}

/**
 * @brief Their triangles, in the same order.
 * @param[in] c  the baked chunk
 * @return the builders
 */
std::array<MeshBuilder *, 9> buildersOf( BakedChunk &c )
{
    return { &c.m_ground, &c.m_props, &c.m_scenery, &c.m_sceneryFar, &c.m_glass, &c.m_decals, &c.m_life, &c.m_lifeFair, &c.m_tide };
}

/**
 * @brief Frees a chunk's meshes.
 * @param[in,out] c  the chunk
 */
void unload( Chunk &c )
{
    for ( Mesh *m : meshesOf( c ) ) UnloadMesh( *m );
}

}   // namespace

void boundChunk( BakedChunk &c )
{
    c.m_bounds = Bounds{};
    for ( MeshBuilder *m :
          { &c.m_ground, &c.m_props, &c.m_scenery, &c.m_sceneryFar, &c.m_glass, &c.m_decals, &c.m_life, &c.m_lifeFair,
            &c.m_tide } )
    {
        c.m_bounds.add( m->bounds() );
        m->weld();   // (on the baking thread: the upload only copies)
    }
}

World::~World()
{
    {
        std::lock_guard<std::mutex> lock( m_mutex );
        m_quit = true;
    }
    m_wake.notify_all();
    if ( m_thread.joinable() ) m_thread.join();
}

void World::clear()
{
    {
        // The worker may be baking on its track: drop the queues, wait until it is idle, then forget the track.
        std::unique_lock<std::mutex> lock( m_mutex );
        m_jobs.clear();
        m_done.clear();
        ++m_generation;
        m_idle.wait( lock, [this] { return !m_busy; } );
        m_workerTrack.reset();
        m_requested = -1;
    }
    m_ready.clear();
    if ( m_pending ) unload( m_pending->m_chunk );
    m_pending.reset();
    for ( Chunk &c : m_chunks ) unload( c );
    m_chunks.clear();
}

void World::work()
{
    std::unique_lock<std::mutex> lock( m_mutex );
    for ( ;; )
    {
        m_wake.wait( lock, [this] { return m_quit || ( !m_jobs.empty() && m_workerTrack ); } );
        if ( m_quit ) return;
        BakedChunk baked;
        baked.m_index = m_jobs.front();
        m_jobs.pop_front();
        const uint64_t generation = m_generation;
        Track         &track = *m_workerTrack;
        m_busy = true;
        lock.unlock();

        const auto t0 = std::chrono::steady_clock::now();
        buildChunk( track, baked );
        boundChunk( baked );
        baked.m_ms = std::chrono::duration<float, std::milli>( std::chrono::steady_clock::now() - t0 ).count();
        track.discardBefore( static_cast<double>( baked.m_index ) * ChunkLength - 2500.0 );

        lock.lock();
        m_busy = false;
        ++m_rounds;
        if ( generation == m_generation ) m_done.push_back( std::move( baked ) );
        m_idle.notify_all();
    }
}

void World::startUpload( BakedChunk &&baked )
{
    m_pending = std::make_unique<Pending>();
    Pending &p = *m_pending;
    p.m_baked = std::move( baked );
    p.m_chunk.m_index = p.m_baked.m_index;
    p.m_chunk.m_origin = p.m_baked.m_origin;
    p.m_chunk.m_bounds = p.m_baked.m_bounds;
    p.m_chunk.m_tideStage = p.m_baked.m_tideStage;
    const auto meshes = meshesOf( p.m_chunk );
    const auto builders = buildersOf( p.m_baked );
    for ( size_t i = 0; i < meshes.size(); ++i )
    {
        *meshes[i] = builders[i]->reserve();
        for ( size_t k = 0; k < MeshBuilder::Streams; ++k ) p.m_sizes.push_back( builders[i]->streamBytes( k ) );
    }
}

bool World::finishUpload( size_t &budget )
{
    Pending   &p = *m_pending;
    const auto meshes = meshesOf( p.m_chunk );
    const auto builders = buildersOf( p.m_baked );
    const bool whole = p.m_cursor.advance( p.m_sizes, budget,
                                           [&]( size_t stream, size_t offset, size_t bytes )
                                           {
                                               const size_t i = stream / MeshBuilder::Streams;
                                               builders[i]->fill( *meshes[i], stream % MeshBuilder::Streams, offset, bytes );
                                               budget -= bytes;
                                           } );
    if ( !whole ) return false;
    BakedChunk &baked = p.m_baked;
    Chunk      &c = p.m_chunk;
    c.m_chimneys = std::move( baked.m_chimneys );
    c.m_movers = std::move( baked.m_movers );
    c.m_colliders = std::move( baked.m_colliders );
    c.m_walkways = std::move( baked.m_walkways );
    c.m_zebras = std::move( baked.m_zebras );
    c.m_dogs = std::move( baked.m_dogs );
    c.m_games = std::move( baked.m_games );
    m_chunks.push_back( std::move( c ) );
    m_buildMaxMs = std::max( m_buildMaxMs, baked.m_ms );
    m_buildTotalMs += baked.m_ms;
    ++m_buildCount;
    m_pending.reset();
    return true;
}

double World::keptBehind( const Track &track, double s )
{
    for ( double back : { 0.0, 600.0 } )
        if ( const Serpentine *sp =
                 track.serpentineAt( static_cast<long>( std::max( 0.0, s - back ) / SegmentLength ) ) )
            return std::max( KeepBehind, std::min( 1500.0, s - static_cast<double>( sp->m_first ) * SegmentLength ) );
    return KeepBehind;
}

void World::bakeAhead( Track &track, long from, long to )
{
    // Helpers bake all but the last, each on a copy of the track, as the worker has one, while this thread sends what is
    // ready to the card, in order. The last is baked here on the track itself, which so grows as far as when it baked
    // them all. The helpers live as long as the call: what a baking thread remembers (thread_local) is not found anew.
    const long count = to - from - 1;   // the helpers' share
    const long hands = std::clamp<long>( static_cast<long>( std::thread::hardware_concurrency() ) - 1, 1, 4 );
    const long helpers = std::min( hands, std::max( 0L, count ) );
    auto       bakeOne = [&]( Track &on, BakedChunk &b, long index )
    {
        b.m_index = index;
        const auto t0 = std::chrono::steady_clock::now();
        buildChunk( on, b );
        boundChunk( b );
        b.m_ms = std::chrono::duration<float, std::milli>( std::chrono::steady_clock::now() - t0 ).count();
    };
    auto send = [&]( BakedChunk &&b )
    {
        startUpload( std::move( b ) );
        size_t all = SIZE_MAX;
        finishUpload( all );
    };
    if ( to <= from ) return;
    std::vector<std::unique_ptr<BakedChunk>> ready( static_cast<size_t>( std::max( 0L, count ) ) );
    std::mutex                               lock;
    std::condition_variable                  changed;
    long                                     taken = 0, sent = 0;
    std::vector<Track>                       copies( static_cast<size_t>( helpers ), track );
    std::vector<std::thread>                 threads;
    for ( long h = 0; h < helpers; ++h )
        threads.emplace_back(
            [&, h]
            {
                for ( ;; )
                {
                    long i = 0;
                    {   // Not far ahead of the card: what waits for it takes memory.
                        std::unique_lock<std::mutex> l( lock );
                        changed.wait( l, [&] { return taken >= count || taken < sent + hands + 1; } );
                        if ( taken >= count ) return;
                        i = taken++;
                    }
                    auto b = std::make_unique<BakedChunk>();
                    bakeOne( copies[static_cast<size_t>( h )], *b, from + i );
                    const std::lock_guard<std::mutex> l( lock );
                    ready[static_cast<size_t>( i )] = std::move( b );
                    changed.notify_all();
                }
            } );
    for ( long i = 0; i < count; ++i )
    {
        std::unique_ptr<BakedChunk> b;
        {
            std::unique_lock<std::mutex> l( lock );
            changed.wait( l, [&] { return ready[static_cast<size_t>( i )] != nullptr; } );
            b = std::move( ready[static_cast<size_t>( i )] );
        }
        send( std::move( *b ) );
        {
            const std::lock_guard<std::mutex> l( lock );
            sent = i + 1;
        }
        changed.notify_all();
    }
    for ( std::thread &t : threads ) t.join();
    BakedChunk last;
    bakeOne( track, last, to - 1 );
    send( std::move( last ) );
}

void World::update( Track &track, double s, int maxBuilds, double lead )
{
    const auto t0 = std::chrono::steady_clock::now();
    const long firstWanted =
        std::max( 0L, static_cast<long>( std::floor( ( s - keptBehind( track, s ) ) / ChunkLength ) ) );
    const long lastWanted = static_cast<long>( std::floor( ( std::max( s, lead ) + ViewDistance ) / ChunkLength ) );
    while ( !m_chunks.empty() && m_chunks.front().m_index < firstWanted )
    {
        unload( m_chunks.front() );
        m_chunks.pop_front();
    }
    // A chunk on its way that the car has left behind is dropped, too.
    if ( m_pending && m_pending->m_chunk.m_index < firstWanted )
    {
        unload( m_pending->m_chunk );
        m_pending.reset();
    }
    long next = m_chunks.empty() ? firstWanted : m_chunks.back().m_index + 1;
    // A chunk the car is about to reach is baked here if the worker has not delivered it (never in practice).
    auto bakeHere = [&]( long index )
    {
        BakedChunk baked;
        baked.m_index = index;
        const auto b0 = std::chrono::steady_clock::now();
        buildChunk( track, baked );
        boundChunk( baked );
        baked.m_ms = std::chrono::duration<float, std::milli>( std::chrono::steady_clock::now() - b0 ).count();
        startUpload( std::move( baked ) );
        size_t all = SIZE_MAX;
        finishUpload( all );
    };

    bool hasWorker;
    {
        std::lock_guard<std::mutex> lock( m_mutex );
        hasWorker = m_workerTrack != nullptr;
    }
    if ( !hasWorker )
    {
        // A new track: bake what is wanted now, then give the worker its copy.
        const long end = std::min( lastWanted + 1, next + static_cast<long>( maxBuilds ) );
        bakeAhead( track, next, end );
        next = std::max( next, end );
        std::lock_guard<std::mutex> lock( m_mutex );
        m_workerTrack = std::make_unique<Track>( track );
        m_requested = next - 1;
        if ( !m_thread.joinable() ) m_thread = std::thread( [this] { work(); } );
    }
    else
    {
        std::vector<BakedChunk> arrived;
        {
            std::lock_guard<std::mutex> lock( m_mutex );
            if ( m_requested < next - 1 ) m_requested = next - 1;
            while ( m_requested < lastWanted && m_jobs.size() < 6 ) m_jobs.push_back( ++m_requested );
            while ( !m_done.empty() )
            {
                arrived.push_back( std::move( m_done.front() ) );
                m_done.pop_front();
            }
        }
        m_wake.notify_one();
        for ( BakedChunk &b : arrived ) m_ready[b.m_index] = std::move( b );
        while ( !m_ready.empty() && m_ready.begin()->first < next ) m_ready.erase( m_ready.begin() );
        if ( m_pending && m_pending->m_chunk.m_index != next )
        {   // Its place is taken (a jump along the road): it is of no use any more.
            unload( m_pending->m_chunk );
            m_pending.reset();
        }
        // Chunks arrive far ahead, so their data can go over several frames without anything popping up.
        size_t budget = UploadBudget;
        for ( int uploaded = 0; uploaded < std::max( 1, maxBuilds ) && next <= lastWanted; ++next, ++uploaded )
        {
            // The car is close to the end of the world: no waiting, for the worker or for the budget.
            const bool urgent = static_cast<double>( next ) * ChunkLength - std::max( s, lead ) <= 250.0;
            if ( !m_pending )
            {
                auto it = m_ready.find( next );
                if ( it != m_ready.end() )
                {
                    startUpload( std::move( it->second ) );
                    m_ready.erase( it );
                }
                else if ( urgent )
                {
                    bakeHere( next );
                    ++m_syncBuilds;
                    continue;
                }
                else
                    break;
            }
            size_t all = SIZE_MAX;
            if ( !finishUpload( urgent ? all : budget ) ) break;
        }
    }
    m_buildMs = std::chrono::duration<float, std::milli>( std::chrono::steady_clock::now() - t0 ).count();
    m_buildPeakMs = std::max( m_buildMs, m_buildPeakMs * 0.995f );
}

void World::collidersNear( double s, double range, std::vector<const Collider *> &out ) const
{
    for ( const Chunk &c : m_chunks )
    {
        const double c0 = static_cast<double>( c.m_index ) * ChunkLength;
        if ( c0 > s + range || c0 + ChunkLength < s - range ) continue;
        for ( const Collider &k : c.m_colliders )
            if ( std::abs( k.m_s - s ) < range ) out.push_back( &k );
    }
}

void World::buildChunk( Track &track, BakedChunk &c ) const
{
    const long i0 = c.m_index * ChunkSegments;
    // (A motorway asks further ahead: what stands on it keeps clear of signs, exits and bridges to come.)
    track.generateTo( static_cast<double>( i0 + ChunkSegments + GroundPad + 80 ) * SegmentLength );
    // A canyon or a rock wall is laid along a smoothed line, so more of the road ahead must be known there.
    for ( long j = std::max( 0L, i0 - GroundPad ); j <= i0 + ChunkSegments + GroundPad; j += 4 )
    {
        const Segment &seg = track.segment( j );
        if ( hasRelief( biomeDef( static_cast<BiomeE>( seg.m_biome ) ) ) ||
             hasRelief( biomeDef( static_cast<BiomeE>( seg.m_biomeTo ) ) ) )
        {
            track.generateTo( static_cast<double>( i0 + ChunkSegments + ReliefAhead ) * SegmentLength );
            break;
        }
    }
    const ReliefMemo memo;
    c.m_origin = track.segment( i0 ).m_pos;
    const uint64_t seed = track.seed();
    const Models  &models = *m_models;

    auto cross = [&]( long j )
    {
        Cross          x;
        const Segment &seg = track.segment( j );
        x.m_index = j;
        x.m_seg = &seg;
        x.m_center = relativeTo( seg.m_pos, c.m_origin );
        x.m_heading = seg.m_heading;
        x.m_right = headingRight( seg.m_heading );
        x.m_forward = headingForward( seg.m_heading );
        x.m_tanBank = std::tan( seg.m_bank );
        x.m_hw = seg.m_halfWidth;
        x.m_edge = seg.m_halfWidth + RumbleWidth + ShoulderWidth;
        const BiomeDef &a = biomeDef( static_cast<BiomeE>( seg.m_biome ) );
        const BiomeDef &b = biomeDef( static_cast<BiomeE>( seg.m_biomeTo ) );
        // The season of either place, before they blend.
        const float      phase = m_seasons.phaseAt( static_cast<double>( j ) * SegmentLength );
        const SeasonLook la = seasonAt( static_cast<BiomeE>( seg.m_biome ), phase ),
                         lb = seasonAt( static_cast<BiomeE>( seg.m_biomeTo ), phase );
        Surface          sa = a.m_surface, sb = b.m_surface;
        seasonSurface( sa, la );
        seasonSurface( sb, lb );
        if ( a.m_piste ) pisteSurface( sa, a.m_pisteKind );   // a groomed track, not a road
        if ( b.m_piste ) pisteSurface( sb, b.m_pisteKind );
        x.m_surface = blendSurface( sa, sb, seg.m_blend );
        x.m_season =
            SeasonLook{ lerpf( la.m_autumn, lb.m_autumn, seg.m_blend ), lerpf( la.m_winter, lb.m_winter, seg.m_blend ),
                        lerpf( la.m_bare, lb.m_bare, seg.m_blend ), lerpf( la.m_spring, lb.m_spring, seg.m_blend ) };
        x.m_terrain = blendTerrain( a.m_terrain, b.m_terrain, seg.m_blend );
        // A pass over water (Serpentine::m_sheet): towards it the water beside the road comes to the sheet's height and
        // fills its sides; inside it there is none beside the road, so nothing floats or stands in the air.
        if ( const Serpentine *pass = track.waterPassNear( j, PassRamp ) )
        {
            const long  out = j < pass->m_first ? pass->m_first - j : j > pass->m_last ? j - pass->m_last : 0;
            const float t = 1.0f - smoothstepf( 0.0f, static_cast<float>( PassRamp ), static_cast<float>( out ) );
            Terrain    &land = x.m_terrain;
            land.m_seaLevel = lerpf( land.m_seaLevel, pass->m_sheet - static_cast<float>( seg.m_pos.m_y ), t );
            for ( float *water : { &land.m_waterLeft, &land.m_waterRight } )
                if ( *water > 0.3f ) *water = out == 0 ? 0.0f : lerpf( *water, 1.0f, t );
            x.m_overWater = out == 0;
            x.m_sheet = pass->m_sheet - static_cast<float>( c.m_origin.m_y );
        }
        // The water's tone at this time of year, of either place before they blend.
        const BiomeE ida = static_cast<BiomeE>( seg.m_biome ), idb = static_cast<BiomeE>( seg.m_biomeTo );
        const bool   same = ida == idb;
        x.m_sea = waterBesideRoad( ida, phase );
        x.m_inland = waterTone( ida, true, phase );
        x.m_fresh = a.m_fresh ? 1.0f : 0.0f;
        x.m_flotsam = floats( a ) ? flotsamOf( a ) : 0.0f;
        if ( !same || seg.m_blend > 0.0f )
        {
            const float f = floats( b ) ? flotsamOf( b ) : 0.0f;
            x.m_sea = same ? x.m_sea : mixTone( x.m_sea, waterBesideRoad( idb, phase ), seg.m_blend );
            x.m_inland = same ? x.m_inland : mixTone( x.m_inland, waterTone( idb, true, phase ), seg.m_blend );
            x.m_fresh = lerpf( x.m_fresh, b.m_fresh ? 1.0f : 0.0f, seg.m_blend );
            x.m_flotsam = lerpf( x.m_flotsam, f, seg.m_blend );
        }
        return x;
    };

    // The land's rows as its mesh draws them, from some segments before the chunk to some after it: what stands on the
    // land takes its height from them, so it stands on the ground as drawn (between the rows the formula strays by metres).
    struct LandRow
    {
        Cross m_cross;                       ///< the cross-section
        float m_lateral[2][LandRows] = {};   ///< the rows' lateral offsets, left and right
        float m_height[2][LandRows] = {};    ///< their heights above the road there
        float m_snowLine = 1e9f;             ///< where snow lies in this season (m above the sea; very high: nowhere)
        float m_treeLine = 1e9f;             ///< where the trees end, whatever the season
        float m_rockLine = 1e9f;             ///< from where on the land turns to rock: there, or above a high place's pastures
        float m_pave[2] = {};                ///< a town's pavement beyond the parking lane, left and right (m; 0: none)
        const FrontLook *m_front[2] = {};    ///< a town's waterfront at this cross-section, left and right (nullptr: none)
        bool  m_frontSeg[2] = {};            ///< and on the whole way to the next one
        float m_frontWater[2] = {};          ///< the water's height there, above the road's (m)
        float m_snowCover = 0.0f;            ///< 0..1 the land lies under snow (where the road runs between banks of it)
        bool  m_paved[2] = {};               ///< the ground between a town's buildings is paved, left and right
    };
    // The ground lines of the stages the chunk reaches into (Train.h); a mound at a line's end reaches beyond it.
    std::vector<std::pair<int, std::optional<RailStretch>>> groundLines;
    auto railOf = [&]( long j ) -> const RailStretch *
    {
        const int stage = track.stageAt( static_cast<double>( std::max( 0L, j ) ) * SegmentLength );
        for ( const auto &[of, line] : groundLines )
            if ( of == stage ) return line ? &*line : nullptr;
        RailStretch line;
        const bool  has = stageRail( track, stage, line );
        groundLines.reserve( 8 );   // (the pointers handed out stay good)
        groundLines.emplace_back( stage, has ? std::optional<RailStretch>( line ) : std::nullopt );
        return has ? &*groundLines.back().second : nullptr;
    };
    // Whether something with its middle at a lateral offset would stand on a level crossing's track or hide it.
    auto onCrossing = [&]( long j, float lateral, float reach )
    {
        const double               s = static_cast<double>( j ) * SegmentLength;
        const LevelCrossing *const at = track.levelNear( s, 260.0 );
        return at && gateTakes( *at, s, lateral, reach );
    };
    // Whether something with its middle at a lateral offset would stand on a ground line.
    auto onRails = [&]( long j, float lateral, float reach )
    {
        if ( onCrossing( j, lateral, reach ) ) return true;
        const RailStretch *line = railOf( j );
        return line && railTakes( track, *line, static_cast<double>( j ) * SegmentLength, lateral, reach );
    };
    // Whether a ground line runs on a side there.
    auto railSide = [&]( long j, float side )
    {
        const RailStretch *line = railOf( j );
        const double       s = static_cast<double>( j ) * SegmentLength;
        return line && line->m_side * side > 0.0f && s > line->m_from - LineMound - 40.0 && s < line->m_to + LineMound + 40.0;
    };
    std::vector<LandRow> landRows( static_cast<size_t>( ChunkSegments + 2 * GroundPad + 2 ) );
    for ( size_t r = 0; r < landRows.size(); ++r )
    {
        LandRow &w = landRows[r];
        w.m_cross = cross( i0 - GroundPad + static_cast<long>( r ) );
        const Cross   &X = w.m_cross;
        const Segment &xs = *X.m_seg;
        for ( int s = 0; s < 2; ++s )
        {
            // In a serpentine the land ends where the next leg's begins.
            const float reach = s == 0 ? xs.m_reachL : xs.m_reachR;
            const float squeeze =
                reach > 0.0f ? clampf( ( reach - X.m_edge ) / LandOffsets[LandRows - 1], 0.0f, 1.0f ) : 1.0f;
            // Where a canyon or a rock wall stands, the land's rows end at the rim or at its foot (Relief.h).
            const float clip = reliefClip( reliefAt( track, X.m_index, s ) );
            for ( int k = 0; k < LandRows; ++k )
            {
                w.m_lateral[s][k] =
                    ( s == 0 ? -1.0f : 1.0f ) * ( X.m_edge + std::min( LandOffsets[k] * squeeze, clip ) );
                w.m_height[s][k] = terrainHeight( track, X.m_index, w.m_lateral[s][k], X.m_terrain, X.m_edge );
            }
            // A town's pavement: not in the sea, a tunnel or a gallery, on a bridge, in a pass's hairpins, or where a
            // fork's other carriageway turns away.
            const Pavement pave = pavementAt( track, models, seed, X.m_index, s == 0 ? -1.0f : 1.0f );
            const float    water = s == 0 ? X.m_terrain.m_waterLeft : X.m_terrain.m_waterRight;
            const Fork     split = track.fork( xs.m_stage );
            const double   along = static_cast<double>( X.m_index ) * SegmentLength - split.m_at;
            const bool     peel = split.m_exists && along > ForkMedian - 60.0 && along < ForkMedian + ForkPeel + 40.0;
            if ( pave.m_width > 0.0f && !pave.m_crossing && water < 0.5f && xs.m_gallery == 0 && reach <= 0.0f &&
                 !peel && !( xs.m_flags & ( SEG_TUNNEL | SEG_BRIDGE ) ) )
                w.m_pave[s] = pave.m_width;
            const BiomeDef &town =
                ruling( xs, hashFloat( seed ^ ( s == 0 ? 0x1111ull : 0x2222ull ), static_cast<uint64_t>( X.m_index ) ) );
            w.m_paved[s] = pave.m_width > 0.0f && water < 0.5f && placeStyles( town ).m_any;
            // A town's water side: a quay or a promenade with a wall upright down to the water close by (Waterfront.h).
            // Not under a cliff, and only where the road is an ordinary street.
            const float level = X.m_terrain.m_seaLevel + xs.m_trench;
            const double sx = static_cast<double>( X.m_index ) * SegmentLength;
            TrainStretch rails;
            if ( pave.m_width > 0.0f && !xs.motorway() && water > 0.93f && level > -10.5f && level < -0.6f && xs.m_gallery == 0 &&
                 reach <= 0.0f && !peel && xs.m_runway == 0.0f && !( xs.m_flags & ( SEG_TUNNEL | SEG_BRIDGE | SEG_FORK ) ) &&
                 !track.serpentineAt( X.m_index ) && track.crossingAt( sx ).m_type == CrossingE::NONE &&
                 !( stageTrain( track, track.stageAt( sx ), rails ) && rails.m_side == ( s == 0 ? -1.0f : 1.0f ) &&
                    sx >= rails.m_from - RailBefore - PortalLength && sx < rails.m_to + RailAfter + PortalLength ) )
            {
                const FrontLook &look = frontLook( town );
                w.m_front[s] = &look;
                w.m_frontWater[s] = level;
                frontLand( look, X.m_edge, level, s == 0 ? -1.0f : 1.0f, w.m_lateral[s], w.m_height[s], LandRows );
            }
        }
        // A level crossing: the land its track runs over is as flat as the road.
        const double atS = static_cast<double>( X.m_index ) * SegmentLength;
        if ( const LevelCrossing *gate = track.levelNear( atS, 260.0 ) )
            for ( int s = 0; s < 2; ++s )
                for ( int k = 0; k < LandRows; ++k )
                {
                    const float f = gateLevel( *gate, atS, w.m_lateral[s][std::max( 0, k - 1 )],
                                               w.m_lateral[s][std::min( LandRows - 1, k + 1 )] );
                    w.m_height[s][k] = lerpf( w.m_height[s][k], -0.08f, f );
                }
        // A ground line: the land under and beside it is levelled to its height. Two of the rows run along its edges.
        if ( const RailStretch *line = railOf( X.m_index ) )
        {
            const double sx = static_cast<double>( X.m_index ) * SegmentLength;
            const float  f = railLevel( *line, sx );
            if ( f > 0.0f )
            {
                const int   s = line->m_side < 0.0f ? 0 : 1;
                const float middle = std::abs( railLateral( track, *line, sx ) ) - X.m_edge, half = railHalfWidth( *line );
                const bool  halt = !trainLines()[static_cast<size_t>( line->m_line )].m_halt.empty() &&
                                  std::abs( sx - ( line->m_from + line->m_to ) * 0.5 ) < 70.0;
                const float inner = std::max( 4.0f, middle - half - 1.4f ), outer = middle + half + ( halt ? 16.0f : 1.4f );
                float       rows[LandRows] = { 0.0f, inner * 0.22f, inner * 0.46f, inner * 0.72f, inner, outer, outer + 14.0f };
                rows[FieldBehindLine + 1] = rows[FieldBehindLine] + LineField;   // (a field with its crop lies there)
                for ( int k = FieldBehindLine + 2; k < LandRows; ++k )
                    rows[k] = std::max( LandOffsets[k], rows[k - 1] + 12.0f );
                // Not in the valley under a road bridge (the line has its own girder there) nor under a tunnel's hill.
                const float level = xs.m_flags & SEG_TUNNEL ? 0.0f : f * ( 1.0f - valleyDepth( track, X.m_index ) );
                for ( int k = 0; k < LandRows; ++k )
                {
                    const float nominal = std::abs( w.m_lateral[s][k] ) - X.m_edge;
                    const float a = lerpf( nominal, rows[k], f );
                    w.m_lateral[s][k] = ( s == 0 ? -1.0f : 1.0f ) * ( X.m_edge + a );
                    float h = terrainHeight( track, X.m_index, w.m_lateral[s][k], X.m_terrain, X.m_edge );
                    if ( k == 4 || k == 5 )
                        h = lerpf( h, -0.2f, level );
                    else if ( k < 4 && a > 8.0f )
                        h = lerpf( h, std::min( h, 0.25f ), level );
                    w.m_height[s][k] = h;
                }
                w.m_pave[s] = std::min( w.m_pave[s], std::max( 0.0f, inner - 2.0f ) );
            }
        }
        w.m_snowLine = snowLine( xs, X.m_season );
        const float lineA = placeTreeLine( static_cast<BiomeE>( xs.m_biome ) );
        const float lineB = placeTreeLine( static_cast<BiomeE>( xs.m_biomeTo ) );
        w.m_treeLine = lineA > 1e8f || lineB > 1e8f ? ( xs.m_blend < 0.5f ? lineA : lineB ) : lerpf( lineA, lineB, xs.m_blend );
        // A place high above the trees (the pastures of Song-Kul, the Altiplano) has the ground its data give it.
        w.m_rockLine = std::max( w.m_treeLine, lerpf( biomeDef( static_cast<BiomeE>( xs.m_biome ) ).m_altitude,
                                                      biomeDef( static_cast<BiomeE>( xs.m_biomeTo ) ).m_altitude, xs.m_blend ) );
        // Where the place clears its road through deep snow, the land beside it lies under snow as well.
        if ( bridgeBiome( xs ).m_snowWalls > 0.0f && ( X.m_season.m_winter > 0.25f || X.m_season.m_spring > 0.35f ) )
            w.m_snowCover = 1.0f;
    }
    // At a quay the water stands high, so that a driver sees it and what floats on it over the edge. It rises to there
    // over the first segments of a waterfront (the padding is wider than that, so every chunk sees the same).
    for ( size_t r = 0; r < landRows.size(); ++r )
        for ( int s = 0; s < 2; ++s )
        {
            if ( !landRows[r].m_front[s] ) continue;
            long in = 0;
            auto has = [&]( long q )
            { return q < 0 || q >= static_cast<long>( landRows.size() ) || landRows[static_cast<size_t>( q )].m_front[s]; };
            while ( in < FrontRise && has( static_cast<long>( r ) - in - 1 ) && has( static_cast<long>( r ) + in + 1 ) ) ++in;
            const float level = landRows[r].m_frontWater[s];
            landRows[r].m_frontWater[s] = level + clampf( FrontWater - level, 0.0f, FrontLift ) *
                                                      static_cast<float>( in ) / static_cast<float>( FrontRise );
        }
    // A waterfront's segment has it at both ends: its pavement lies there.
    for ( size_t r = 0; r + 1 < landRows.size(); ++r )
        for ( int s = 0; s < 2; ++s )
            if ( landRows[r].m_front[s] && landRows[r + 1].m_front[s] )
            {
                landRows[r].m_frontSeg[s] = true;
                landRows[r].m_pave[s] = landRows[r].m_front[s]->m_width;
            }
    auto landRow = [&]( long j ) -> const LandRow &
    {
        const long last = static_cast<long>( landRows.size() ) - 1;
        return landRows[static_cast<size_t>( std::clamp( j - ( i0 - GroundPad ), 0L, last ) )];
    };
    // The land's height on a row (relative to the chunk's origin): flat on the road, the shoulder sloping to the land's
    // first row, then straight from row to row.
    auto rowY = [&]( const LandRow &w, float l )
    {
        const Cross &X = w.m_cross;
        const int    s = l < 0.0f ? 0 : 1;
        const float  a = std::abs( l ), kerb = X.m_hw + RumbleWidth;
        float        h = 0.0f;
        if ( a > X.m_edge )
        {
            int k = 0;
            while ( k + 2 < LandRows && std::abs( w.m_lateral[s][k + 1] ) < a ) ++k;
            const float a0 = std::abs( w.m_lateral[s][k] ), a1 = std::abs( w.m_lateral[s][k + 1] );
            h = lerpf( w.m_height[s][k], w.m_height[s][k + 1], clampf( ( a - a0 ) / std::max( 0.01f, a1 - a0 ), 0.0f, 1.0f ) );
        }
        else if ( a > kerb )
        {
            h = w.m_height[s][0] * ( a - kerb ) / std::max( 0.01f, X.m_edge - kerb );
        }
        return at( X, l, h ).y;
    };
    // A town's pavement on a row: a kerb's height above the road, or the land where that lies higher.
    auto slabY = [&]( const LandRow &w, float l ) { return std::max( rowY( w, l ), at( w.m_cross, l, 0.0f ).y ) + 0.15f; };
    // The ground's height a share t of the way from segment j to the next, at a lateral offset: on the very triangles the
    // ground is drawn with (each strip's quad is split from its inner corner at j to its outer corner at j + 1).
    auto groundY = [&]( long j, float t, float l )
    {
        const LandRow &ra = landRow( j ), &rb = landRow( j + 1 );
        const Cross   &XA = ra.m_cross, &XB = rb.m_cross;
        const int      s = l < 0.0f ? 0 : 1;
        const float    sign = l < 0.0f ? -1.0f : 1.0f, a = std::abs( l );
        const float    kerbA = XA.m_hw + RumbleWidth, kerbB = XB.m_hw + RumbleWidth;
        const float    edge = lerpf( XA.m_edge, XB.m_edge, t );
        if ( a <= lerpf( kerbA, kerbB, t ) ) return lerpf( at( XA, l, 0.0f ).y, at( XB, l, 0.0f ).y, t );
        if ( ra.m_pave[s] > 0.0f && a <= edge + ra.m_pave[s] )
        {
            // A town's street: the parking lane at the road's level, the pavement beyond it.
            if ( a <= edge ) return lerpf( at( XA, l, 0.0f ).y, at( XB, l, 0.0f ).y, t );
            return lerpf( slabY( ra, l ), slabY( rb, l ), t );
        }
        // The strip the point lies in: its inner and outer edges at either end.
        float inA = kerbA, outA = XA.m_edge, inB = kerbB, outB = XB.m_edge;
        float hInA = 0.0f, hOutA = ra.m_height[s][0], hInB = 0.0f, hOutB = rb.m_height[s][0];
        if ( a > edge )
        {
            int k = 0;
            while ( k + 2 < LandRows &&
                    lerpf( std::abs( ra.m_lateral[s][k + 1] ), std::abs( rb.m_lateral[s][k + 1] ), t ) < a )
                ++k;
            inA = std::abs( ra.m_lateral[s][k] );
            outA = std::abs( ra.m_lateral[s][k + 1] );
            inB = std::abs( rb.m_lateral[s][k] );
            outB = std::abs( rb.m_lateral[s][k + 1] );
            hInA = ra.m_height[s][k];
            hOutA = ra.m_height[s][k + 1];
            hInB = rb.m_height[s][k];
            hOutB = rb.m_height[s][k + 1];
        }
        const float in = lerpf( inA, inB, t ), out = lerpf( outA, outB, t );
        const float u = clampf( ( a - in ) / std::max( 0.01f, out - in ), 0.0f, 1.0f );
        const Vector3 pInA = at( XA, sign * inA, hInA ), pOutA = at( XA, sign * outA, hOutA );
        const Vector3 pInB = at( XB, sign * inB, hInB ), pOutB = at( XB, sign * outB, hOutB );
        // Where the point lies on the map, and the drawn triangle over that spot: in a hairpin the strips fan out, and a
        // point's shares along and across them are not its place in the triangle.
        const Vector3 q = Vector3Lerp( at( XA, l, 0.0f ), at( XB, l, 0.0f ), t );
        auto          over = [&]( Vector3 p0, Vector3 p1, Vector3 p2, float &y )
        {
            const float d = ( p1.z - p2.z ) * ( p0.x - p2.x ) + ( p2.x - p1.x ) * ( p0.z - p2.z );
            if ( std::abs( d ) < 1e-5f ) return false;
            const float w0 = ( ( p1.z - p2.z ) * ( q.x - p2.x ) + ( p2.x - p1.x ) * ( q.z - p2.z ) ) / d;
            const float w1 = ( ( p2.z - p0.z ) * ( q.x - p2.x ) + ( p0.x - p2.x ) * ( q.z - p2.z ) ) / d;
            const float w2 = 1.0f - w0 - w1;
            y = w0 * p0.y + w1 * p1.y + w2 * p2.y;
            return w0 >= -0.02f && w1 >= -0.02f && w2 >= -0.02f;
        };
        float y = 0.0f;
        if ( over( pInA, pOutA, pOutB, y ) || over( pInA, pOutB, pInB, y ) ) return y;
        return u >= t ? pInA.y + u * ( pOutA.y - pInA.y ) + t * ( pOutB.y - pOutA.y )
                      : pInA.y + t * ( pInB.y - pInA.y ) + u * ( pOutB.y - pInB.y );
    };
    // The marsh's ponds: in the land's near rows, here and there.
    auto pondAt = [&]( long j, int s, int k )
    {
        const Cross &X = landRow( j ).m_cross;
        return X.m_terrain.m_ponds > 0.0f && k >= 1 && k <= 4 && !railSide( j, s == 0 ? -1.0f : 1.0f ) &&
               !track.levelNear( static_cast<double>( j ) * SegmentLength, 200.0 ) &&
               !reliefTakes( track, j, s == 0 ? -( X.m_edge + LandOffsets[k + 1] ) : X.m_edge + LandOffsets[k + 1], X.m_edge ) &&
               hashFloat( seed + 99 + static_cast<uint64_t>( k + s * 7 ), static_cast<uint64_t>( j / 2 ) ) <
                   X.m_terrain.m_ponds * 0.3f;
    };
    // What height and snow do to the land's colour: above the tree line rock; over the snow line (lower in winter) snow
    // where it is not too steep; and all of it under snow where the road runs between banks of snow.
    auto highTone = [&]( Color col, long j, float alt, float slope )
    {
        const LandRow &ra = landRow( j ), &rb = landRow( j + 1 );
        const float    line = lerpf( ra.m_snowLine, rb.m_snowLine, 0.5f );
        const float    lies = 1.0f - smoothstepf( 0.9f, 1.7f, slope );
        if ( line < 1e8f )
        {
            const float rock = lerpf( ra.m_rockLine, rb.m_rockLine, 0.5f );
            col = lerpColor( col, BareRock, 0.8f * smoothstepf( rock + 150.0f, rock + 550.0f, alt ) );
            col = lerpColor( col, Snow, smoothstepf( line - 80.0f, line + 120.0f, alt ) * lies );
        }
        const float cover = 0.5f * ( ra.m_snowCover + rb.m_snowCover );
        if ( cover > 0.0f ) col = lerpColor( col, Snow, 0.94f * cover * ( 0.45f + 0.55f * lies ) );
        return col;
    };
    // Between a town's buildings lie yards and paving, not meadows.
    auto pavedTone = [&]( Color land, long j, int s, float dist )
    {
        if ( !landRow( j ).m_paved[s] ) return land;
        const Color yard = lerpColor( landRow( j ).m_cross.m_surface.m_shoulder, Color{ 142, 138, 130, 255 }, 0.6f );
        return lerpColor( land, yard, 0.9f * ( 1.0f - smoothstepf( 60.0f, 130.0f, dist ) ) );
    };
    // The land's colour some way from the road at a height (relative to the chunk), without its fields and patches.
    auto landTone = [&]( long j, int s, float dist, float y )
    {
        const Surface &surface = landRow( j ).m_cross.m_surface;
        const Color    base =
            pavedTone( lerpColor( ( j / 2 ) % 2 == 0 ? surface.m_groundA : surface.m_groundB, surface.m_groundFar,
                                  smoothstepf( 20.0f, 110.0f, dist ) ),
                       j, s, dist );
        return highTone( base, j, static_cast<float>( c.m_origin.m_y ) + y, 0.0f );
    };
    // The same for a point given by its offset from where segment j's centre line lies a share t of the way along.
    auto groundAt = [&]( long j, float t, float l, Vector3 offset )
    {
        const Cross &X = landRow( j ).m_cross;
        const float  along = t * SegmentLength + Vector3DotProduct( offset, X.m_forward );
        const float  steps = std::floor( along / SegmentLength );
        return groundY( j + static_cast<long>( steps ), along / SegmentLength - steps,
                        l + Vector3DotProduct( offset, X.m_right ) );
    };

    // A point beside the road: at a lateral offset, a metres along the road from where segment j lies a share t of the way
    // (it follows the road's bends), on the ground as drawn and lifted a little.
    auto onGround = [&]( long j, float t, float l, float a, float lift )
    {
        const float along = t * SegmentLength + a;
        const float steps = std::floor( along / SegmentLength ), tt = along / SegmentLength - steps;
        const long  jj = j + static_cast<long>( steps );
        Vector3     p = Vector3Lerp( at( landRow( jj ).m_cross, l, 0.0f ), at( landRow( jj + 1 ).m_cross, l, 0.0f ), tt );
        p.y = groundY( jj, tt, l ) + lift;
        return p;
    };
    // How far a model reaches from its origin (walking its vertices once per model, not per prop).
    std::unordered_map<const MeshBuilder *, Vector3> extents;
    auto                                             extentOf = [&]( const MeshBuilder &m )
    {
        const auto it = extents.find( &m );
        if ( it != extents.end() ) return it->second;
        const Vector3 e = m.extent();
        extents.emplace( &m, e );
        return e;
    };
    // Where a building's walls meet the ground: the middle of their box and its half sizes (its roof may reach further).
    std::unordered_map<const MeshBuilder *, std::pair<Vector3, Vector3>> bases;
    auto baseOf = [&]( const MeshBuilder &m ) -> const std::pair<Vector3, Vector3> &
    {
        const auto it = bases.find( &m );
        if ( it != bases.end() ) return it->second;
        const Vector3 e = extentOf( m );
        Vector3       lo{}, hi{};
        if ( !m.baseBox( 0.3f, lo, hi ) || hi.x - lo.x < 1.0f || hi.z - lo.z < 1.0f )
        {
            lo = Vector3{ -e.x, 0.0f, -e.z };
            hi = Vector3{ e.x, 0.0f, e.z };
        }
        return bases
            .emplace( &m, std::make_pair( Vector3{ ( lo.x + hi.x ) * 0.5f, 0.0f, ( lo.z + hi.z ) * 0.5f },
                                          Vector3{ ( hi.x - lo.x ) * 0.5f, 0.0f, ( hi.z - lo.z ) * 0.5f } ) )
            .first->second;
    };
    // How far the ground lies under snow at a segment and a height above the sea, 0..1, as the land's colour has it.
    auto snowAt = [&]( long jj, float alt )
    {
        const float line = landRow( jj ).m_snowLine;
        return line < 1e8f ? smoothstepf( line - 80.0f, line + 120.0f, alt ) : 0.0f;
    };
    // Where each shape of a row's houses is wall on its ends.
    std::unordered_map<const MeshBuilder *, HouseEnds> houseEnds;
    auto endsOfShape = [&]( const MeshBuilder &m ) -> const HouseEnds &
    {
        const auto it = houseEnds.find( &m );
        if ( it != houseEnds.end() ) return it->second;
        return houseEnds.emplace( &m, endsOf( m ) ).first->second;
    };
    // A strip lying on the ground (a drive, a cross street): across from one lateral offset to another, w wide, centred
    // a metres along from segment j's point at share t.
    auto groundStrip = [&]( MeshBuilder &m, long j, float t, float a, float l0, float l1, float w, Color col, Mat mat )
    {
        const int n = std::max( 1, static_cast<int>( std::ceil( std::abs( l1 - l0 ) / 4.0f ) ) );
        for ( int i = 0; i < n; ++i )
        {
            const float la = lerpf( l0, l1, static_cast<float>( i ) / static_cast<float>( n ) );
            const float lb = lerpf( l0, l1, static_cast<float>( i + 1 ) / static_cast<float>( n ) );
            m.quad( onGround( j, t, la, a - w * 0.5f, 0.07f ), onGround( j, t, lb, a - w * 0.5f, 0.07f ),
                    onGround( j, t, lb, a + w * 0.5f, 0.07f ), onGround( j, t, la, a + w * 0.5f, 0.07f ), col, mat );
        }
    };
    // A low wall, a fence or a hedge on the ground from (l0, a0) to (l1, a1) (lateral offsets, metres along from segment
    // j's point at share t), following the slope.
    auto groundWall =
        [&]( MeshBuilder &m, long j, float t, float l0, float a0, float l1, float a1, float height, float thick, Color col )
    {
        const Vector3 p0 = onGround( j, t, l0, a0, 0.0f ), p1 = onGround( j, t, l1, a1, 0.0f );
        const Vector3 dir = Vector3Normalize( Vector3{ p1.x - p0.x, 0.0f, p1.z - p0.z } );
        const Vector3 across = { -dir.z * thick * 0.5f, 0.0f, dir.x * thick * 0.5f };
        const int     n = std::max( 1, static_cast<int>( std::ceil( std::hypot( l1 - l0, a1 - a0 ) / 3.0f ) ) );
        const Color   side = scaleColor( col, 0.88f ), top = scaleColor( col, 1.08f ), foot = scaleColor( col, 0.62f );
        for ( int i = 0; i < n; ++i )
        {
            const float   u0 = static_cast<float>( i ) / static_cast<float>( n ), u1 = static_cast<float>( i + 1 ) / n;
            const Vector3 g0 = onGround( j, t, lerpf( l0, l1, u0 ), lerpf( a0, a1, u0 ), 0.0f );
            const Vector3 g1 = onGround( j, t, lerpf( l0, l1, u1 ), lerpf( a0, a1, u1 ), 0.0f );
            const Vector3 lo0 = { g0.x, g0.y - 0.25f, g0.z }, lo1 = { g1.x, g1.y - 0.25f, g1.z };
            const Vector3 hi0 = { g0.x, g0.y + height, g0.z }, hi1 = { g1.x, g1.y + height, g1.z };
            for ( float s : { -1.0f, 1.0f } )
            {
                const Vector3 o = Vector3Scale( across, s );
                const Vector3 q[4] = { Vector3Add( lo0, o ), Vector3Add( lo1, o ), Vector3Add( hi1, o ), Vector3Add( hi0, o ) };
                const Color   c4[4] = { foot, foot, side, side };
                const Mat     m4[4] = {};
                m.quadV( q, c4, m4 );
            }
            m.quad( Vector3Add( hi0, across ), Vector3Add( hi1, across ), Vector3Subtract( hi1, across ),
                    Vector3Subtract( hi0, across ), top );
            if ( i == 0 )
                m.quad( Vector3Add( lo0, across ), Vector3Add( hi0, across ), Vector3Subtract( hi0, across ),
                        Vector3Subtract( lo0, across ), side );
            if ( i == n - 1 )
                m.quad( Vector3Add( lo1, across ), Vector3Add( hi1, across ), Vector3Subtract( hi1, across ),
                        Vector3Subtract( lo1, across ), side );
        }
    };

    MeshBuilder ground;
    MeshBuilder props;
    MeshBuilder scenery, sceneryFar;
    scenery.nearOnly();   // the far one takes the props' far models
    sceneryFar.nearOnly();
    MeshBuilder glass;
    MeshBuilder decals;
    MeshBuilder lifeMesh;   // the people of the street and village scenes (Life.h)
    lifeMesh.nearOnly();
    MeshBuilder lifeFairMesh;   // those of them who stay at home when it rains
    lifeFairMesh.nearOnly();
    FestiveBake festive( models );   // a town dressed for its festival (Festive.h)
    // The festival of a segment, or nullptr: none in a tunnel, on a bridge, at a fork or a crossing.
    auto festivalHere = [&]( long jj ) -> const Festival *
    {
        const Segment &s = track.segment( jj );
        if ( ( s.m_flags & SEG_FORK ) || s.motorway() ) return nullptr;
        // (A national park does not dress up for feasts.)
        if ( biomeDef( track.stageBiome( s.m_stage ) ).m_park != ParkE::NONE ) return nullptr;
        const int f = festivalAt( static_cast<BiomeE>( s.m_blend < 0.5f ? s.m_biome : s.m_biomeTo ),
                                  m_seasons.dateAt( static_cast<double>( jj ) * SegmentLength ) );
        return f < 0 ? nullptr : &festivals()[static_cast<size_t>( f )];
    };
    // The segment of the park's gate near a segment (-1: none, or the gate is far behind), asked once a stage.
    std::unordered_map<int, long> gates;
    auto                          gateOf = [&]( long jj ) -> long
    {
        const int stage = track.stageAt( static_cast<double>( jj ) * SegmentLength );
        if ( jj - track.stageSegment( stage ) >= ParkGateAt + 220 ) return -1;
        const auto it = gates.find( stage );
        if ( it != gates.end() ) return it->second;
        return gates.emplace( stage, parkGate( track, stage ) ).first->second;
    };
    // A town's large piece: every 1.2 km, away from the stage's signs; on one side of the road or the other.
    auto centreAt = [&]( long jj, float side )
    {
        const long local = jj - track.stageSegment( track.stageAt( static_cast<double>( jj ) * SegmentLength ) );
        return local % 240 == 48 && ( side > 0.0f ) == ( ( local / 240 ) % 2 == 0 );
    };
    int         plantBudget = VergeMaxPlants;   // the plants (tufts, flowers, reeds, single crop plants) this chunk may still bake
    int         ivyLeft = 8;                   // the trees close by that may still wear ivy or lianas
    int         groveBudget = VergeMaxGrove;    // and the trees of groves (Verge.h)
    /** @brief Where one side of one segment may carry the roadside's plants (recorded while the props are placed). */
    struct VergeSpot
    {
        bool m_land = false;   // tufts, flowers and the fields' crops
        bool m_lake = false;   // the plants of a lake or river bank
        bool m_pond = false;   // the plants of the ponds of a marsh
        float m_woods = 0.0f;  // how much of a wood stands there (undergrowth, stumps, logs)
    };
    std::vector<VergeSpot> vergeSpots( static_cast<size_t>( ChunkSegments * 2 ) );

    // Soft dark patches where something stands on the ground: a ring round a footprint (darkest at its walls), or a disc
    // under a tree's crown. Up close only (the chunk's decals).
    constexpr float OnTheGround = -1e9f;   // contactRing's level for a ring that follows the ground
    auto contactRing = [&]( long j, float t, float l, float yaw, Vector3 mid, float hx, float hz, float grow,
                            unsigned char alpha, float level )
    {
        const Vector3 L = Vector3Negate( headingRight( yaw ) ), F = headingForward( yaw );
        const float   cx[4] = { -1.0f, 1.0f, 1.0f, -1.0f }, cz[4] = { -1.0f, -1.0f, 1.0f, 1.0f };
        const Color   dark = { 0, 0, 0, alpha }, clear = { 0, 0, 0, 0 };
        const Mat     m4[4] = {};
        const Color   c4[4] = { dark, dark, clear, clear };
        for ( int e = 0; e < 4; ++e )
        {
            const int   f = ( e + 1 ) % 4;
            const float len = e % 2 == 0 ? hx * 2.0f : hz * 2.0f;
            const int   n = std::max( 1, static_cast<int>( std::ceil( len / 3.0f ) ) );
            for ( int i = 0; i < n; ++i )
            {
                Vector3 q[4];
                for ( int v = 0; v < 4; ++v )
                {
                    const float u = static_cast<float>( i + ( v == 1 || v == 2 ? 1 : 0 ) ) / static_cast<float>( n );
                    const float g = v >= 2 ? grow : 0.0f;
                    const float x = mid.x + lerpf( cx[e], cx[f], u ) * ( hx + g ),
                                z = mid.z + lerpf( cz[e], cz[f], u ) * ( hz + g );
                    const Vector3 off = Vector3Add( Vector3Scale( L, x ), Vector3Scale( F, z ) );
                    q[v] = onGround( j, t, l + Vector3DotProduct( off, landRow( j ).m_cross.m_right ),
                                     Vector3DotProduct( off, landRow( j ).m_cross.m_forward ), 0.07f );
                    if ( level > OnTheGround ) q[v].y = level;
                }
                decals.quadV( q, c4, m4 );
            }
        }
    };
    auto contactDisc = [&]( long j, float t, float l, float radius, unsigned char alpha )
    {
        const Vector3 c0 = onGround( j, t, l, 0.0f, 0.07f );
        Vector3       prev{};
        for ( int i = 0; i <= 8; ++i )
        {
            const float   a = Tau * static_cast<float>( i ) / 8.0f;
            const Vector3 p = onGround( j, t, l + std::cos( a ) * radius, std::sin( a ) * radius, 0.07f );
            if ( i > 0 ) decals.tri3( c0, prev, p, Color{ 0, 0, 0, alpha }, Color{ 0, 0, 0, 0 }, Color{ 0, 0, 0, 0 } );
            prev = p;
        }
    };

    // Light pools of the street lamps: lamps stand every k segments, right side at j % k == 0, left at k/2.
    auto lampLight = [&]( long j, float l, float t )
    {
        float light = 0.0f;
        for ( long m = j - 12; m <= j + 12; ++m )
        {
            const Segment  &seg = track.segment( m );
            const BiomeDef &d = ruling( seg, 0.5f );
            if ( d.m_lampSpacing <= 0.0f ) continue;
            const long k = std::max( 2L, static_cast<long>( d.m_lampSpacing / SegmentLength + 0.5f ) );
            float      side = 0.0f;
            if ( m % k == 0 )
                side = 1.0f;
            else if ( m % k == k / 2 )
                side = -1.0f;
            else
                continue;
            if ( d.m_road == RoadE::MOTORWAY )
            {
                // (Its masts stand in the middle and light both carriageways: StreetBake.cpp.)
                if ( side < 0.0f || seg.m_median == MedianE::NONE ) continue;
                const float ds = ( static_cast<float>( j - m ) + t ) * SegmentLength, dl = std::abs( l ) - 3.5f;
                light += std::exp( -( ds * ds / 90.0f + dl * dl / 45.0f ) );
                continue;
            }
            // Where the place's lamp has its light (Streetscape.h); a hung one over the middle, at one side's turn.
            const StreetStyle &street = streetStyle( d );
            if ( street.m_hung && side < 0.0f ) continue;
            const float headL =
                street.m_hung ? 0.0f : side * ( seg.m_halfWidth + RumbleWidth + 1.0f - street.m_reach );
            const float ds = ( static_cast<float>( j - m ) + t ) * SegmentLength;
            const float dl = l - headL;
            light += std::exp( -( ds * ds / 55.0f + dl * dl / 40.0f ) );
        }
        return std::min( light, LampLightMost );
    };

    // Flotsam on water: a few small pieces, pale and coloured, riding the swell between two lateral offsets of a segment.
    auto drift = [&]( const Cross &A, const Cross &B, long j, int s, float l0, float l1, float y, float amount )
    {
        static const Color pieces[5] = { { 236, 236, 230, 255 }, { 150, 190, 232, 255 }, { 232, 132, 52, 255 },
                                         { 96, 164, 98, 255 },   { 120, 92, 62, 255 } };
        const uint64_t     h0 = hash64( seed ^ ( static_cast<uint64_t>( j ) * 0x9E3779B97F4A7C15ull +
                                             static_cast<uint64_t>( s ) * 31ull + 7ull ) );
        if ( static_cast<float>( h0 % 1000 ) / 1000.0f > 0.55f * amount ) return;
        const int n = 1 + static_cast<int>( ( h0 >> 12 ) % 2 );
        for ( int i = 0; i < n; ++i )
        {
            const uint64_t hh = hash64( h0 + static_cast<uint64_t>( i ) * 977ull );
            const float    t = 0.1f + 0.8f * static_cast<float>( ( hh >> 8 ) % 1000 ) / 1000.0f;
            const float    l = lerpf( l0, l1, static_cast<float>( ( hh >> 20 ) % 1000 ) / 1000.0f );
            const float    h = 0.12f + 0.3f * static_cast<float>( ( hh >> 32 ) % 1000 ) / 1000.0f;
            const Vector3  pos = Vector3Lerp( at( A, l, y + 0.05f ), at( B, l, y + 0.05f ), t );
            const Vector3  r = Vector3Scale( A.m_right, h ), f = Vector3Scale( A.m_forward, h * 0.7f );
            ground.quad( Vector3Subtract( Vector3Subtract( pos, r ), f ), Vector3Add( Vector3Subtract( pos, f ), r ),
                         Vector3Add( Vector3Add( pos, r ), f ), Vector3Add( Vector3Subtract( pos, r ), f ),
                         pieces[( hh >> 44 ) % 5], Mat{ 0.0f, 0.3f } );
        }
    };
    // Where and when the plants of a place and distance are asked for (Verge.h): the country, region and climate of the
    // place, how high its road lies.
    auto plantContext = [&]( BiomeE id, bool fresh )
    {
        const BiomeDef    &rule = biomeDef( id );
        const CountryInfo &ci = countryInfo( rule.m_country );
        LifeContext        ctx;
        lifeHere( ctx, rule );
        ctx.m_left = ci.m_left;
        ctx.m_fresh = fresh;
        ctx.m_climate = rule.m_climate;
        ctx.m_altitude = rule.m_altitude;
        return ctx;
    };
    // The river under a bridge on segment j (the bridge runs from segment b0 to b1): a channel across the valley floor
    // with a bank of gravel or sand on both sides, running out over the land rows as far as the floor goes. It meanders
    // a little; in dry land it carries water only in the wet months and lies as a dry bed of gravel in between.
    auto river = [&]( const Cross &A, const Cross &B, long j, long b0, long b1, BiomeE place, BridgeE style )
    {
        const BiomeDef &d = biomeDef( place );
        float           width = 12.0f, bank = 3.0f, middle = 0.38f + 0.24f * hashFloat( seed + 73, static_cast<uint64_t>( b0 ) );
        switch ( style )
        {
        case BridgeE::COVERED: width = 3.5f, bank = 2.5f; break;       // a mountain stream
        case BridgeE::ARCH: width = 14.0f, bank = 4.0f; break;
        case BridgeE::TRUSS: width = 22.0f, bank = 5.0f; break;
        case BridgeE::VIADUCT: width = 9.0f, bank = 4.0f; break;      // a stream at the foot of a gorge
        case BridgeE::SUSPENSION: width = 55.0f, bank = 8.0f, middle = 0.5f; break;   // a wide river
        case BridgeE::CABLE_STAYED: width = 70.0f, bank = 8.0f, middle = 0.5f; break;
        default: break;
        }
        // The higher the place, the narrower its water; each river a little different.
        const float span = static_cast<float>( b1 - b0 + 1 ) * SegmentLength;
        width *= lerpf( 1.0f, 0.6f, smoothstepf( 800.0f, 2500.0f, d.m_altitude ) ) *
                 ( 0.8f + 0.4f * hashFloat( seed + 71, static_cast<uint64_t>( b0 ) ) );
        width = std::min( width, 0.4f * span );
        bank = std::min( bank, 0.12f * span );
        const float flow = riverFlow( place, m_seasons.phaseAt( static_cast<double>( j ) * SegmentLength ) );
        const float half = 0.5f * width, wet = half * smoothstepf( 0.08f, 0.7f, flow );
        const float centre = ( static_cast<float>( b0 ) + static_cast<float>( b1 - b0 + 1 ) * middle ) * SegmentLength;
        const float amp = std::min( 0.25f * width + 3.0f, 10.0f );
        const float turn = 6.2831853f * hashFloat( seed + 79, static_cast<uint64_t>( b0 ) );
        const float u0 = static_cast<float>( j ) * SegmentLength;
        if ( u0 > centre + half + bank + amp || u0 + SegmentLength < centre - half - bank - amp ) return;
        // The rows across: from the far left to the far right, as far as the valley floor goes on either side.
        const LandRow &ra = landRow( j ), &rb = landRow( j + 1 );
        const float    bottom[2] = { std::min( ra.m_height[0][0], rb.m_height[0][0] ),
                                     std::min( ra.m_height[1][0], rb.m_height[1][0] ) };
        int            reach[2] = { 2, 2 };
        for ( int s = 0; s < 2; ++s )
            while ( reach[s] < LandRows && ( ra.m_height[s][reach[s]] <= bottom[s] + 4.0f ||
                                              rb.m_height[s][reach[s]] <= bottom[s] + 4.0f ) )
                ++reach[s];
        struct Pt
        {
            float m_lateral, m_ya, m_yb;
        };
        Pt  pts[2 * LandRows];
        int n = 0;
        auto lift = [&]( float h, int s ) { return std::min( h, bottom[s] + 4.0f ) + 0.12f; };
        for ( int k = reach[0] - 1; k >= 0; --k )
            pts[n++] = Pt{ ra.m_lateral[0][k], lift( ra.m_height[0][k], 0 ), lift( rb.m_height[0][k], 0 ) };
        for ( int k = 0; k < reach[1]; ++k )
            pts[n++] = Pt{ ra.m_lateral[1][k], lift( ra.m_height[1][k], 1 ), lift( rb.m_height[1][k], 1 ) };
        // The gravel and sand of the banks, the bed a shade darker where it is wet.
        const bool  arid = d.m_climate == ClimateE::ARID;
        const Color gravel = lerpColor( arid ? Color{ 200, 180, 138, 255 } : Color{ 154, 146, 132, 255 },
                                        A.m_surface.m_shoulder, 0.25f );
        const Color bed = scaleColor( gravel, wet > 0.0f ? 0.72f : 0.9f );
        const Color flowing = A.m_inland.m_color;
        const Mat   dry = { 0.0f, 0.05f }, wetMat = { A.m_surface.m_waterGlow, A.m_inland.m_gloss };
        // Where along the road each band's edges lie on a row: the river's centre line wanders with the lateral offset.
        const float edges[6] = { -half - bank, -half, -wet, wet, half, half + bank };
        auto        along = [&]( const Pt &p, int e, float &t )
        {
            const float u = centre + amp * std::sin( p.m_lateral * 0.04f + turn ) + edges[e];
            t = clampf( ( u - u0 ) / SegmentLength, 0.0f, 1.0f );
        };
        // Three bands: the bank and the bed on the left, the water, the bed and the bank on the right.
        const int  from[3] = { 0, 2, 3 }, to[3] = { 2, 3, 5 };
        for ( int r = 0; r + 1 < n; ++r )
            for ( int band = 0; band < 3; ++band )
            {
                float ta[2], tb[2];
                for ( int q = 0; q < 2; ++q )
                {
                    along( pts[r + q], from[band], ta[q] );
                    along( pts[r + q], to[band], tb[q] );
                }
                if ( ta[0] == tb[0] && ta[1] == tb[1] ) continue;
                auto corner = [&]( int q, float t )
                {
                    const Pt &p = pts[r + q];
                    return Vector3Lerp( at( A, p.m_lateral, p.m_ya ), at( B, p.m_lateral, p.m_yb ), t );
                };
                const Vector3 quad[4] = { corner( 0, ta[0] ), corner( 1, ta[1] ), corner( 1, tb[1] ), corner( 0, tb[0] ) };
                Color         col[4];
                Mat           mat[4];
                for ( int v = 0; v < 4; ++v )
                {
                    const bool outer = v == 0 || v == 1;
                    col[v] = band == 1 ? ( wet > 0.0f ? flowing : bed ) : outer == ( band == 0 ) ? gravel : bed;
                    mat[v] = band == 1 && wet > 0.0f ? wetMat : dry;
                }
                ground.quadV( quad, col, mat );
            }
        // Reeds and cattails stand along both banks as far as the valley floor goes (Verge.h).
        if ( d.m_country && !arid && wet > 0.0f && plantBudget > 0 )
        {
            const double sRiver = static_cast<double>( j ) * SegmentLength;
            const PlantChoice reeds =
                plantsFor( vergeLines(), plantContext( place, true ), monthOf( m_seasons.dateAt( sRiver ) ), true );
            for ( int s = 0; s < 2 && !reeds.m_lines.empty(); ++s )
            {
                const float sign = s == 0 ? -1.0f : 1.0f, maxLat = std::abs( ra.m_lateral[s][reach[s] - 1] );
                for ( float off = 1.2f; plantBudget > 0; off += 2.2f )
                {
                    const float l = sign * ( ra.m_cross.m_edge + off );
                    if ( std::abs( l ) > maxLat ) break;
                    for ( float edgeOff : { -half, half } )
                    {
                        const uint64_t k = static_cast<uint64_t>( j ) * 977 + static_cast<uint64_t>( off * 10.0f ) * 7 + ( edgeOff < 0.0f ? 1 : 2 ) +
                                           static_cast<uint64_t>( s ) * 131;
                        const float    tt = ( centre + amp * std::sin( l * 0.04f + turn ) + edgeOff - u0 ) / SegmentLength;
                        if ( tt < 0.0f || tt >= 1.0f || hashFloat( seed + 91, k ) > reeds.m_total * 0.9f ) continue;
                        const PlantLine *line = pickPlant( reeds, hashFloat( seed + 92, k ) );
                        if ( !line || !( plantLooks()[static_cast<size_t>( line->m_look )].m_shape == PlantShapeE::REEDS ||
                                         plantLooks()[static_cast<size_t>( line->m_look )].m_shape == PlantShapeE::CATTAILS ) )
                            continue;
                        Vector3 p = Vector3Lerp( at( A, l, 0.0f ), at( B, l, 0.0f ), tt );
                        p.y = groundY( j, tt, l ) + 0.05f;
                        plantAppend( scenery, line->m_look, p, hashFloat( seed + 93, k ) * Tau, 0.8f + 0.6f * hashFloat( seed + 94, k ),
                                     hash64( k ) );
                        --plantBudget;
                    }
                }
            }
        }
    };

    // The shop fronts the plots got: where they stand along the road, on which side, how wide (for the pedestrians).
    struct ShopSpan
    {
        double m_s;      ///< along the road
        int    m_side;   ///< -1 left, 1 right
        float  m_half;   ///< half its width
    };
    std::vector<ShopSpan> shopFronts;
    // The single shops of those fronts, for their goods (which wait until the life scenes are placed).
    std::vector<std::pair<ShopSpan, ShopFront>> shopBays;
    std::vector<std::pair<ShopSpan, HomeFront>> homeBays;   // and the dwellings' bays, for what stands before them

    // Street and village life (Life.h): the scenes of this chunk and of its neighbours that reach into it. A cell of the
    // road on one side holds at most one, picked by the place, the country and the season; what a village's or a field's
    // scene needs of the land is kept free of buildings and scattered props.
    constexpr long LifeCellSegs = static_cast<long>( LifeCellLength / SegmentLength );
    struct LifePlan
    {
        const LifeScene *m_scene = nullptr;                     // what stands there (nullptr: nothing)
        int              m_side = 1;                            // -1 left, 1 right
        long             m_anchor = 0;                          // the segment of its middle
        LifePlaceE       m_place = LifePlaceE::VILLAGE;         // where it stands
        LifeContext      m_ctx;                                 // where and when
        uint64_t         m_seed = 0;                            // what varies
    };
    auto lifeContext = [&]( long j, float side, const BiomeDef *&ruleOut )
    {
        const Segment  &seg = track.segment( j );
        const uint64_t  sk = side < 0.0f ? 0x1111ull : 0x2222ull;
        const BiomeE    id =
            static_cast<BiomeE>( hashFloat( seed ^ sk, static_cast<uint64_t>( j ) ) < seg.m_blend ? seg.m_biomeTo : seg.m_biome );
        const BiomeDef &rule = biomeDef( id );
        LifeContext     ctx;
        const CountryInfo &ci = countryInfo( rule.m_country );
        lifeHere( ctx, rule );
        ctx.m_left = ci.m_left;
        ctx.m_season = lifeSeasonOf( seasonAt( id, m_seasons.phaseAt( static_cast<double>( j ) * SegmentLength ) ) );
        ctx.m_winter = ctx.m_season == LifeWinter;
        ctx.m_fresh = rule.m_fresh;
        ctx.m_climate = rule.m_climate;
        ctx.m_altitude = rule.m_altitude;
        if ( const PlaceClimate *air = placeClimate( id ) )
            ctx.m_warmth = climateTemperature( *air, m_seasons.phaseAt( static_cast<double>( j ) * SegmentLength ) );
        ruleOut = &rule;
        return ctx;
    };
    static const char *tryOutEnv = std::getenv( "SUNSTREAK_LIFE" );   // (see lifeCellPlan)
    const char         *tryOut = tryOutEnv && *tryOutEnv ? tryOutEnv : nullptr;   // (an empty one is none)
    auto               lifeCellPlan = [&]( long cell, int side )
    {
        LifePlan p;
        p.m_side = side;
        p.m_anchor = cell * LifeCellSegs + LifeCellSegs / 2;
        const long j = p.m_anchor;
        if ( j < 4 ) return p;
        const float     fs = static_cast<float>( side );
        const BiomeDef *rule = nullptr;
        p.m_ctx = lifeContext( j, fs, rule );
        // (No village life and no work on the fields in a national park.)
        if ( !rule->m_country || rule->m_underwater || rule->m_piste || rule->m_park != ParkE::NONE || rule->m_ice || rule->m_tide )
            return p;
        // The road there: nothing on a bridge, in a tunnel or a gallery, at a fork, a crossing, a runway, a rail, a
        // checkpoint, or where the land beyond belongs to the next leg of a pass.
        for ( long q = j - 4; q <= j + 4; ++q )
        {
            const Segment &sq = track.segment( q );
            if ( ( sq.m_flags & ( SEG_TUNNEL | SEG_BRIDGE | SEG_FORK | SEG_CHECKPOINT | SEG_START | SEG_FINISH ) ) ||
                 sq.m_gallery != 0 || sq.m_runway != 0.0f || ( side < 0 ? sq.m_reachL : sq.m_reachR ) > 0.0f ||
                 sq.motorway() )
                return p;
        }
        const double sj0 = static_cast<double>( j ) * SegmentLength;
        if ( track.crossingAt( sj0 ).m_type != CrossingE::NONE || track.levelNear( sj0, 150.0 ) ) return p;
        TrainStretch rails;
        // (Not beside a fast train's viaduct.)
        if ( stageTrain( track, track.stageAt( sj0 ), rails ) && rails.m_side == static_cast<float>( side ) &&
             sj0 >= rails.m_from - RailBefore - PortalLength - 60.0 && sj0 < rails.m_to + RailAfter + PortalLength + 60.0 )
            return p;
        const Plots plots = plotsOf( *rule, models );
        const bool  built = plots.m_count > 0 && ( plots.m_city || inVillage( seed, j ) );
        const Cross &A = landRow( j ).m_cross;
        const float water = side < 0 ? A.m_terrain.m_waterLeft : A.m_terrain.m_waterRight;
        p.m_place = plots.m_city ? LifePlaceE::TOWN
                    : water > 0.5f ? LifePlaceE::WATER
                    : built        ? LifePlaceE::VILLAGE
                                   : LifePlaceE::FIELD;
        p.m_seed = hash64( seed * 131 + static_cast<uint64_t>( cell ) * 2 + ( side > 0 ? 1 : 0 ) );
        const float roll = hashFloat( seed ^ 0x71FE00ull ^ ( side < 0 ? 0x6Cull : 0x6Dull ), static_cast<uint64_t>( cell ) );
        p.m_scene = lifePick( p.m_place, p.m_ctx, roll );
        // The environment variable SUNSTREAK_LIFE tries the scenes out: "off" bakes none; a kind's name (football), or
        // several with commas, bakes those kinds in turn in the cells where they can stand, wherever the data would not
        // have them; "list" leaves the data's own scenes and only prints where they stand.
        if ( tryOut && std::strcmp( tryOut, "list" ) != 0 )
        {
            p.m_scene = nullptr;
            std::vector<std::string> kinds;
            for ( const char *w = tryOut; *w; )
            {
                const char *comma = std::strchr( w, ',' );
                kinds.emplace_back( w, comma ? static_cast<size_t>( comma - w ) : std::strlen( w ) );
                w = comma ? comma + 1 : w + std::strlen( w );
            }
            if ( kinds[0] != "off" && roll < 0.6f )
            {
                const std::string &want = kinds[static_cast<size_t>( cell * 2 + ( side > 0 ? 1 : 0 ) ) % kinds.size()];
                const bool         patchCell = p.m_place == LifePlaceE::VILLAGE || p.m_place == LifePlaceE::FIELD;
                for ( const LifeScene &sc : lifeScenes() )
                    if ( want == lifeKindName( sc.m_kind ) &&
                         ( sc.m_place == p.m_place ||
                           ( patchCell && ( sc.m_place == LifePlaceE::VILLAGE || sc.m_place == LifePlaceE::FIELD ) ) ) &&
                         ( sc.m_water == 0 || ( sc.m_water == 1 ) == p.m_ctx.m_fresh ) )
                    {
                        p.m_scene = &sc;
                        break;
                    }
            }
        }
        return p;
    };
    std::vector<LifePlan> lifePlans;
    for ( long cell = std::max( 0L, ( i0 - 8 ) / LifeCellSegs - 1 ); cell <= ( i0 + ChunkSegments + 8 ) / LifeCellSegs + 1; ++cell )
        for ( int side : { -1, 1 } )
        {
            const LifePlan p = lifeCellPlan( cell, side );
            const double mid = ( static_cast<double>( p.m_anchor ) + 0.5 ) * SegmentLength;
            if ( p.m_scene && !railSide( static_cast<long>( mid / SegmentLength ), static_cast<float>( side ) ) )
                lifePlans.push_back( p );
        }
    // Whether a village's or a field's scene keeps a spot beside the road for itself (along the road at s, dist from the
    // road's edge).
    auto lifeReserved = [&]( int side, double s, float dist )
    {
        for ( const LifePlan &p : lifePlans )
        {
            if ( p.m_side != side || ( p.m_place != LifePlaceE::VILLAGE && p.m_place != LifePlaceE::FIELD ) ) continue;
            const LifeReach rc = lifeReach( p.m_scene->m_kind );
            const double    mid = ( static_cast<double>( p.m_anchor ) + 0.5 ) * SegmentLength;
            if ( std::abs( s - mid ) < static_cast<double>( rc.m_along * 0.5f + 5.0f ) && dist > rc.m_near - 6.0f &&
                 dist < rc.m_near + rc.m_depth + 6.0f )
                return true;
        }
        return false;
    };
    const BiomeDef *ruleOfLife = nullptr;   // (lifeContext's second answer, unused by the callers that follow)
    LifeOut         lifeOut;
    std::vector<LifeDog> lifeDogs;
    lifeOut.m_things = &scenery;
    lifeOut.m_people = &lifeMesh;
    lifeOut.m_dogs = &lifeDogs;
    std::vector<PlayPatch> lifeGames;
    lifeOut.m_games = &lifeGames;
    // The people of the waterfronts, with a budget of their own.
    LifeOut frontLife;
    frontLife.m_things = &scenery;
    frontLife.m_people = &lifeFairMesh;
    frontLife.m_cap = FrontPeople;
    // The roadside's plants, the fields' crops and what bounds them (appended to the scenery at the end).
    MeshBuilder verge, vergeFar;
    // The fields of the chunk (Fields.h), by segment, side and band; asked once, as the ground is laid.
    std::vector<Field> fields( static_cast<size_t>( ChunkSegments * 2 * ( FieldLastBand + 1 ) ) );
    auto fieldOfChunk = [&]( long j, int s, int k ) -> Field &
    { return fields[static_cast<size_t>( ( ( j - i0 ) * 2 + s ) * ( FieldLastBand + 1 ) + k )]; };
    // The quad of the land a segment's band is, as the land is drawn.
    auto fieldQuad = [&]( long j, int s, int k )
    {
        const LandRow &ra = landRow( j ), &rb = landRow( j + 1 );
        FieldQuad      q;
        for ( int f = 0; f < 2; ++f )
        {
            q.m_p[0][f] = at( ra.m_cross, ra.m_lateral[s][k + f], ra.m_height[s][k + f] );
            q.m_p[1][f] = at( rb.m_cross, rb.m_lateral[s][k + f], rb.m_height[s][k + f] );
        }
        q.m_segment = j;
        q.m_side = s == 0 ? -1 : 1;
        q.m_band = k;
        q.m_width = std::abs( ra.m_lateral[s][k + 1] - ra.m_lateral[s][k] );
        q.m_snowy = clampf( std::max( 0.85f * ra.m_cross.m_season.m_winter, 0.9f * ra.m_snowCover ), 0.0f, 1.0f );
        return q;
    };
    for ( long j = i0; j < i0 + ChunkSegments; ++j )
    {
        const Cross   &A = landRow( j ).m_cross;
        const Cross   &B = landRow( j + 1 ).m_cross;
        const Segment &seg = *A.m_seg;
        const Surface &sf = A.m_surface;
        const bool     tunnel = seg.m_flags & SEG_TUNNEL;
        const bool     bridge = seg.m_flags & SEG_BRIDGE;
        double         runwayS = 0.0;
        float          runwaySide = 0.0f;
        const bool     hasRunway =
            stageRunway( track, track.stageAt( static_cast<double>( j ) * SegmentLength ), runwayS, runwaySide );
        const bool runwayHere = hasRunway && static_cast<long>( runwayS / SegmentLength ) == j;
        ground.setShade( tunnel ? 0.12f : seg.m_gallery != 0 ? 0.5f : 1.0f );

        // Speed bumps, fords and the canals of opening bridges (RoadHabits.h).
        if ( track.params().m_habits > 0 && !tunnel && !bridge )
        {
            track.generateTo( static_cast<double>( j + 120 ) * SegmentLength );
            const BiomeDef    &here = biomeDef( track.stageBiome( track.stageAt( static_cast<double>( j ) * SegmentLength ) ) );
            const CountryInfo &nation = countryInfo( here.m_country );
            HabitSite          site;
            site.m_track = &track;
            site.m_j = j;
            site.m_hw = A.m_hw;
            site.m_heading = A.m_heading;
            site.m_side = nation.m_left ? -1.0f : 1.0f;
            site.m_water = A.m_inland.m_color;
            site.m_warn = nation.m_warn;
            site.m_road = [&]( float t, float x, float y ) { return Vector3Lerp( at( A, x, y ), at( B, x, y ), t ); };
            site.m_land = [&]( float t, float x, float lift ) { return onGround( j, t, x, 0.0f, lift ); };
            bakeHabits( site, props );
        }

        // A ferry or a car train over the sea: from where the car drives aboard to where it drives off, the vessels'
        // decks, open water to the horizon (or the bank the train goes into) and the vessels themselves.
        const double sj = static_cast<double>( j ) * SegmentLength;
        // A fast train's viaduct beside the road (Train.h), from a stone portal to a stone portal; props keep clear of it.
        TrainStretch   railway;
        const bool     hasRailway = !tunnel && !bridge && stageTrain( track, track.stageAt( sj ), railway );
        const double   viaFrom = railway.m_from - RailBefore, viaTo = railway.m_to + RailAfter;
        const bool     viaduct = hasRailway && sj >= viaFrom - PortalLength && sj < viaTo + PortalLength;
        const float    railL = railway.m_side * ( A.m_edge + RailOffset );
        if ( const RailStretch *line = railOf( j ) )
        {
            RailBakeSite site;
            site.m_track = &track;
            site.m_line = line;
            site.m_j = j;
            site.m_at = [&]( long jj, float l, float h ) { return at( landRow( jj ).m_cross, l, h ); };
            site.m_land = [&]( long jj, float l )
            { return rowY( landRow( jj ), l ) - at( landRow( jj ).m_cross, l, 0.0f ).y; };
            site.m_green = lerpColor( sf.m_groundA, sf.m_groundFar, 0.4f );
            site.m_props = &props;
            site.m_near = &scenery;
            bakeRailSegment( site );
            const TrainLine &own = trainLines()[static_cast<size_t>( line->m_line )];
            const double     sm = static_cast<double>( j ) * SegmentLength;
            // Bushes on the mounds, and the halt beyond the line.
            const bool over = ( sm < line->m_from - 8.0 && sm > line->m_from - 45.0 ) ||
                              ( sm > line->m_to + 8.0 && sm < line->m_to + 45.0 );
            if ( over && j % 2 == 0 && !tunnel )
            {
                const double   face = sm < line->m_from ? line->m_from - sm : sm - line->m_to;
                const float    u = static_cast<float>( face / LineMound );
                const uint64_t h = hash64( seed * 41 + static_cast<uint64_t>( j ) );
                const float    off = static_cast<float>( h % 9 ) - 4.0f;
                const float    l = railLateral( track, *line, sm ) + off;
                const PropKindE green = sf.m_groundA.g >= sf.m_groundA.r ? PropKindE::BUSH : PropKindE::AGAVE;
                const Vector3   pos = at( A, l, 10.0f * ( 1.0f - u * u ) * ( 1.0f - 0.01f * off * off ) - 0.5f );
                const float     turn = static_cast<float>( h % 628 ) * 0.01f;
                scenery.append( models.propFar( green, h >> 8 ), pos, turn, 1.6f, 1.0f, models.keys( green ), &A.m_season );
                sceneryFar.append( models.propFar( green, h >> 8 ), pos, turn, 1.6f, 1.0f, models.keys( green ),
                                   &A.m_season );
            }
            const double middle = ( line->m_from + line->m_to ) * 0.5;
            if ( !own.m_halt.empty() && !tunnel && !bridge && sm <= middle && sm + SegmentLength > middle )
            {
                const int variant = models.shapeVariant( own.m_halt );
                if ( variant >= 0 )
                {
                    const MeshBuilder &house = models.prop( PropKindE::LANDMARK, static_cast<uint64_t>( variant ) );
                    // Its platform's edge (what of it stands higher than a rail) comes to the edge of the bed.
                    float front = 0.0f;
                    for ( size_t k = 0; k < house.vertexCount(); ++k )
                        if ( const Vector3 v = house.vertexPosition( k ); v.y > 0.35f ) front = std::max( front, v.x );
                    const float l = railLateral( track, *line, sm ) + line->m_side * ( railHalfWidth( *line ) + 0.2f + front );
                    Vector3 pos = at( A, l, 0.0f );
                    pos.y = rowY( landRow( j ), l );
                    // (A shape's +x faces the road.)
                    const float yaw = A.m_heading + ( line->m_side < 0.0f ? Tau * 0.5f : 0.0f );
                    scenery.append( house, pos, yaw, 1.0f );
                    sceneryFar.append( house, pos, yaw, 1.0f );
                }
            }
        }
        if ( const LevelCrossing *gate = track.levelNear( sj, 4.0 );
             gate && gate->m_s >= sj && gate->m_s < sj + SegmentLength )
        {
            GateBakeSite site;
            site.m_track = &track;
            site.m_crossing = gate;
            site.m_origin = c.m_origin;
            site.m_props = &props;
            site.m_near = &scenery;
            site.m_colliders = &c.m_colliders;
            site.m_green = lerpColor( sf.m_groundA, sf.m_groundFar, 0.4f );
            bakeLevelCrossing( site );
        }
        const Crossing xc = track.crossingAt( sj );
        if ( xc.m_type != CrossingE::NONE && sj >= xc.m_board && sj < xc.m_land )
        {
            const bool      ferry = xc.m_type == CrossingE::FERRY, plane = xc.m_type == CrossingE::PLANE;
            const bool      out = sj < xc.m_board + xc.m_length, in = sj >= xc.m_land - xc.m_length;
            const BiomeE    shoreId = track.stageBiome(
                track.stageAt( sj < ( xc.m_board + xc.m_land ) * 0.5 ? xc.m_board : xc.m_land ) );
            const BiomeDef &shore = biomeDef( shoreId );
            const Surface &sh = shore.m_surface;
            if ( ferry )
            {
                const WaterTone open = waterTone( shoreId, false, m_seasons.phaseAt( sj ) );
                ground.quad( at( A, -1500.0f, -3.0f ), at( A, 1500.0f, -3.0f ), at( B, 1500.0f, -3.0f ),
                             at( B, -1500.0f, -3.0f ), open.m_color, Mat{ sh.m_waterGlow, open.m_gloss } );
            }
            else if ( plane || out || in )
            {
                ground.quad( at( A, -40.0f, -0.25f ), at( A, 40.0f, -0.25f ), at( B, 40.0f, -0.25f ),
                             at( B, -40.0f, -0.25f ), sh.m_shoulder );
                for ( float side : { -1.0f, 1.0f } )
                    ground.quad( at( A, side * 40.0f, -0.25f ), at( A, side * 900.0f, 0.0f ),
                                 at( B, side * 900.0f, 0.0f ), at( B, side * 40.0f, -0.25f ), sh.m_groundFar );
            }
            else
            {
                // The bank over the tunnel: its top, and its face where the trains go in and come out.
                ground.quad( at( A, -900.0f, 22.0f ), at( A, 900.0f, 22.0f ), at( B, 900.0f, 22.0f ),
                             at( B, -900.0f, 22.0f ), sh.m_groundFar );
                const double ua = sj - xc.m_board - xc.m_length, ub = xc.m_land - xc.m_length - sj - SegmentLength;
                if ( ua >= 0.0 && ua < SegmentLength )
                    ground.quad( at( A, -900.0f, -0.3f ), at( A, 900.0f, -0.3f ), at( A, 900.0f, 22.0f ),
                                 at( A, -900.0f, 22.0f ), scaleColor( sh.m_groundFar, 0.8f ) );
                if ( ub >= 0.0 && ub < SegmentLength )
                    ground.quad( at( B, -900.0f, -0.3f ), at( B, 900.0f, -0.3f ), at( B, 900.0f, 22.0f ),
                                 at( B, -900.0f, 22.0f ), scaleColor( sh.m_groundFar, 0.8f ) );
            }
            if ( plane || out || in )
                ground.quad( at( A, -A.m_hw, 0.0f ), at( A, A.m_hw, 0.0f ), at( B, B.m_hw, 0.0f ),
                             at( B, -B.m_hw, 0.0f ), plane && shore.m_piste ? sh.m_road : Color{ 70, 74, 80, 255 } );
            // A plane on skis waits beside the track, red flags round it: ahead as one drives up to it, and where
            // one has stepped out of it.
            if ( plane )
            {
                for ( const double stand : { xc.m_board + 34.0, xc.m_land - 8.0 } )
                {
                    if ( stand < sj || stand >= sj + SegmentLength ) continue;
                    MeshBuilder ski;
                    buildSkiPlane( ski, 0.4f );
                    const float side = -( A.m_hw + 13.0f );
                    props.append( ski, onGround( j, 0.0f, side, 0.0f, 0.0f ), A.m_heading + 0.45f, 1.0f );
                    MeshBuilder flag;
                    flag.limb( { 0.0f, 0.0f, 0.0f }, { 0.0f, 1.3f, 0.0f }, 0.025f, 0.02f, 5, Color{ 150, 118, 70, 255 } );
                    flag.quad( { 0.0f, 1.3f, 0.0f }, { 0.45f, 1.18f, 0.0f }, { 0.45f, 1.0f, 0.0f }, { 0.0f, 1.0f, 0.0f },
                               Color{ 214, 46, 34, 255 } );
                    flag.quad( { 0.0f, 1.0f, 0.0f }, { 0.45f, 1.0f, 0.0f }, { 0.45f, 1.18f, 0.0f }, { 0.0f, 1.3f, 0.0f },
                               Color{ 214, 46, 34, 255 } );
                    for ( int k = -3; k <= 3; ++k )
                        props.append( flag, onGround( j, 0.0f, -( A.m_hw + 3.0f ) - 0.02f * static_cast<float>( k * k ),
                                                      0.0f, 0.0f ),
                                      A.m_heading, 1.0f );
                }
            }
            // The vessels, open towards the land; beyond the trains the mouth of their tunnel.
            const int    vessel = plane ? -1 : landmarkByName( ferry ? "FERRY_SHIP" : "CAR_TRAIN" ),
                         mouth = landmarkByName( "TUNNEL_PORTAL" );
            const double ua = sj - xc.m_board, ub = xc.m_land - sj - SegmentLength;
            if ( vessel >= 0 && ua < SegmentLength )
                props.append( models.prop( PropKindE::LANDMARK, static_cast<uint64_t>( vessel ) ), onGround( j, 0.0f, 0.0f, 0.0f, 0.0f ),
                              A.m_heading, 1.0f );
            if ( vessel >= 0 && ub >= 0.0 && ub < SegmentLength )
                props.append( models.prop( PropKindE::LANDMARK, static_cast<uint64_t>( vessel ) ), at( B, 0.0f, 0.0f ),
                              B.m_heading + Tau * 0.5f, 1.0f );
            if ( !ferry && !plane && mouth >= 0 )
            {
                const double ma = ua - xc.m_length - 5.0, mb = ub - xc.m_length - 5.0;
                if ( ma >= 0.0 && ma < SegmentLength )
                    props.append( models.prop( PropKindE::LANDMARK, static_cast<uint64_t>( mouth ) ),
                                  onGround( j, 0.0f, 0.0f, 0.0f, 0.0f ), A.m_heading, 1.0f );
                if ( mb >= 0.0 && mb < SegmentLength )
                    props.append( models.prop( PropKindE::LANDMARK, static_cast<uint64_t>( mouth ) ),
                                  at( B, 0.0f, 0.0f ), B.m_heading + Tau * 0.5f, 1.0f );
            }
            continue;
        }
        const bool band = ( j / 2 ) % 2 == 0;
        const int  lanes = seg.m_lanes;
        // The country's markings: yellow between the directions (the Americas, Scandinavia, East Asia; on a road of an
        // odd number of lanes its centre-side edge), on the centre-side edge (Arabia) or on the outer edge (southern
        // Africa, Ireland), mirrored where they drive on the left.
        const BiomeDef    &here = ruling( seg, 0.5f );
        const CountryInfo &land = countryInfo( here.m_country );
        // A fork of the world tour: where its barrier begins (u = 0) and where the other carriageway goes.
        const Fork   fork = track.fork( seg.m_stage );
        const double u = static_cast<double>( j ) * SegmentLength - fork.m_at;
        const int    half = lanes / 2;
        const float  carriage =
            static_cast<float>( std::max( 1, half ) ) * here.m_laneWidth * 0.5f;   // half a carriageway
        auto branchX = [&]( double v ) -> float
        {
            const double w = std::clamp( v - ForkMedian, 0.0, ForkPeel );
            return static_cast<float>( -fork.m_chosen ) *
                   ( carriage + 0.6f + static_cast<float>( 130.0 * ( w / ForkPeel ) * ( w / ForkPeel ) ) );
        };
        const bool  peeling = fork.m_exists && fork.m_chosen != 0 && u >= ForkMedian && u < ForkMedian + ForkPeel;
        const Color roadCol = band ? sf.m_road : sf.m_roadAlt;
        const bool  marked = here.m_country && sf.m_lineGlow <= 0.0f && !here.m_unpaved && !here.m_piste;
        // Two carriageways, or one widening to them: everything is measured from the strip between them.
        const bool  parting = seg.m_wide > 0.0f;
        const bool  motorway = seg.divided() && here.m_road == RoadE::MOTORWAY;
        const bool  stripped = seg.m_median != MedianE::NONE;
        const bool  threeWay = lanes == 3 && !parting;   // one lane of three is for what comes the other way
        const int   middle = threeWay ? ( land.m_left ? 2 : 1 ) : lanes % 2 == 0 ? lanes / 2 : -1;   // its line
        const bool  between = marked && land.m_lines == 1 && !parting && middle >= 0;   // yellow down the middle
        Color       lineL = sf.m_line, lineR = sf.m_line, centre = sf.m_line;
        Color       inner = sf.m_line, outer = sf.m_line;   // a carriageway's edges: at the strip and away from it
        if ( marked )
        {
            const Color yellow = { 242, 188, 34, 255 };
            if ( land.m_lines == 3 || ( land.m_lines == 1 && !between ) ) ( land.m_left ? lineR : lineL ) = yellow;
            if ( land.m_lines == 2 ) ( land.m_left ? lineL : lineR ) = yellow;
            if ( between ) centre = yellow;
            if ( land.m_lines == 1 || land.m_lines == 3 ) inner = yellow;
            if ( land.m_lines == 2 ) outer = yellow;
            // Worn roads: the paint fades into the asphalt.
            const float fade = 0.55f * here.m_wear;
            lineL = lerpColor( lineL, roadCol, fade );
            lineR = lerpColor( lineR, roadCol, fade );
            centre = lerpColor( centre, roadCol, fade );
            inner = lerpColor( inner, roadCol, fade );
            outer = lerpColor( outer, roadCol, fade );
        }
        const Color dash = marked ? lerpColor( sf.m_line, roadCol, 0.55f * here.m_wear ) : sf.m_line;
        // Gravel where a poor country's asphalt ends, at either end of the segment; its colour that of the verge.
        const float gA = here.m_gravel > 0.0f ? gravelAt( track, static_cast<double>( j ) * SegmentLength ) : 0.0f;
        const float gB = here.m_gravel > 0.0f ? gravelAt( track, static_cast<double>( j + 1 ) * SegmentLength ) : 0.0f;
        Color       dirt = sf.m_shoulder;
        if ( dirt.g > dirt.r ) dirt = lerpColor( dirt, Color{ 150, 128, 96, 255 }, 0.65f );
        if ( !band ) dirt = scaleColor( dirt, 0.95f );

        // Road surface: strips between the edge lines and lane dividers, each with per-corner lamp light. A column
        // sits at a fraction of the half width plus fixed metres, plus so often half the strip between two
        // carriageways, resolved per cross-section.
        struct Column
        {
            float  m_frac;                ///< fraction of the half width (-1..1)
            float  m_off;                 ///< plus metres
            StripE m_kind;                ///< the strip that starts here
            float  m_strip = 0.0f;        ///< plus times Segment::m_medianHalf
            Color  m_col{};               ///< of a solid line or of the strip between the carriageways
            bool   m_middle = false;      ///< the line between the directions: never worn away
        };
        std::vector<Column> cols;
        if ( parting )
        {
            const Color paving = Color{ 120, 120, 118, 255 };
            const Color grass = lerpColor( sf.m_groundA, sf.m_groundFar, 0.3f );
            const Color strip = stripped ? medianGround( medianShown( seg.m_median, tunnel || bridge || seg.m_gallery != 0 ),
                                                         paving, grass )
                                         : roadCol;
            // The lanes of a carriageway and their width; while the road widens the lines move out with the strip.
            const int   carry = std::max( 1, track.divided( seg.m_stage ).m_carriage );
            const float laneW = seg.divided() && seg.m_wide >= 0.999f ? seg.laneWidth() : here.m_laneWidth;
            const float edge = motorway ? 0.65f : 0.45f;   // the outer edge line's inner side, from the road's edge
            auto        fits = [&]( int k )
            {
                const float x = static_cast<float>( k ) * laneW + edge + 0.6f;
                return x + seg.m_medianHalf < A.m_hw && x + B.m_seg->m_medianHalf < B.m_hw;
            };
            cols.push_back( { -1.0f, 0.0f, StripE::ROAD } );
            cols.push_back( { -1.0f, edge - 0.2f, StripE::LINE, 0.0f, outer } );
            cols.push_back( { -1.0f, edge, StripE::ROAD } );
            for ( int k = carry - 1; k >= 1; --k )
                if ( fits( k ) )
                {
                    cols.push_back( { 0.0f, -static_cast<float>( k ) * laneW - 0.08f, StripE::DASH, -1.0f } );
                    cols.push_back( { 0.0f, -static_cast<float>( k ) * laneW + 0.08f, StripE::ROAD, -1.0f } );
                }
            cols.push_back( { 0.0f, -0.4f, StripE::LINE, -1.0f, inner } );
            cols.push_back( { 0.0f, -0.2f, StripE::ROAD, -1.0f } );
            cols.push_back( { 0.0f, 0.0f, StripE::STRIP, -1.0f, strip } );
            cols.push_back( { 0.0f, 0.0f, StripE::ROAD, 1.0f } );
            cols.push_back( { 0.0f, 0.2f, StripE::LINE, 1.0f, inner } );
            cols.push_back( { 0.0f, 0.4f, StripE::ROAD, 1.0f } );
            for ( int k = 1; k < carry; ++k )
                if ( fits( k ) )
                {
                    cols.push_back( { 0.0f, static_cast<float>( k ) * laneW - 0.08f, StripE::DASH, 1.0f } );
                    cols.push_back( { 0.0f, static_cast<float>( k ) * laneW + 0.08f, StripE::ROAD, 1.0f } );
                }
            cols.push_back( { 1.0f, -edge, StripE::LINE, 0.0f, outer } );
            cols.push_back( { 1.0f, -edge + 0.2f, StripE::ROAD } );
            cols.push_back( { 1.0f, 0.0f, StripE::ROAD } );
        }
        else
        {
            cols.push_back( { -1.0f, 0.0f, StripE::ROAD } );
            cols.push_back( { -1.0f, 0.25f, StripE::LINE, 0.0f, lineL } );
            cols.push_back( { -1.0f, 0.45f, StripE::ROAD } );
            for ( int k = 1; k < lanes; ++k )
            {
                const float f = -1.0f + 2.0f * static_cast<float>( k ) / static_cast<float>( lanes );
                const bool  centred = k == middle;
                const Color solid = centred ? centre : sf.m_line;
                if ( fork.m_exists && k * 2 == lanes && u > -120.0 && u < ForkMedian )
                {
                    // The gore before the barrier: a hatched wedge between the carriageways.
                    const float g = u < 0.0 ? 0.6f * smoothstepf( -120.0f, 0.0f, static_cast<float>( u ) ) : 0.6f;
                    cols.push_back( { 0.0f, -g - 0.15f, StripE::LINE, 0.0f, centre, true } );
                    cols.push_back( { 0.0f, -g, StripE::DASH } );
                    cols.push_back( { 0.0f, g, StripE::LINE, 0.0f, centre, true } );
                    cols.push_back( { 0.0f, g + 0.15f, StripE::ROAD } );
                    continue;
                }
                // Between the directions: double on a wide road where it is yellow (and on three lanes).
                if ( between && centred && ( lanes >= 4 || threeWay ) )
                {
                    cols.push_back( { f, -0.22f, StripE::LINE, 0.0f, solid, true } );
                    cols.push_back( { f, -0.08f, StripE::ROAD } );
                    cols.push_back( { f, 0.08f, StripE::LINE, 0.0f, solid, true } );
                    cols.push_back( { f, 0.22f, StripE::ROAD } );
                    continue;
                }
                if ( centred && track.noPassing( j ) )
                {
                    // The middle of a road of two directions: solid on a wide road, and where nobody sees far enough
                    // to overtake (around a tight bend or a crest).
                    cols.push_back( { f, -0.08f, StripE::LINE, 0.0f, solid, true } );
                    cols.push_back( { f, 0.08f, StripE::ROAD } );
                    continue;
                }
                cols.push_back( { f, -0.08f, StripE::DASH, 0.0f, {}, centred } );
                cols.push_back( { f, 0.08f, StripE::ROAD } );
            }
            cols.push_back( { 1.0f, -0.45f, StripE::LINE, 0.0f, lineR } );
            cols.push_back( { 1.0f, -0.25f, StripE::ROAD } );
            cols.push_back( { 1.0f, 0.0f, StripE::ROAD } );
        }
        // (A motorway's dashes stand further apart.)
        const bool  dashOn = parting ? ( motorway ? j % 5 < 2 : band ) : band && !( seg.m_flags & SEG_NO_DASH );
        const float wear = marked ? here.m_wear : 0.0f;
        for ( size_t k = 0; k + 1 < cols.size(); ++k )
        {
            auto offset = [&]( const Column &col, const Cross &x )
            { return col.m_frac * x.m_hw + col.m_off + col.m_strip * x.m_seg->m_medianHalf; };
            const float la0 = offset( cols[k], A ), la1 = offset( cols[k + 1], A );
            const float lb0 = offset( cols[k], B ), lb1 = offset( cols[k + 1], B );
            const bool  noRoad = cols[k].m_kind == StripE::STRIP;
            Color       base = noRoad ? cols[k].m_col : roadCol;
            float       glow = 0.0f;
            float       gloss = 0.18f;
            const bool  cobbled = here.m_cobbles && cols[k].m_kind != StripE::LINE && !noRoad;
            // A worn road loses dashes, and stretches of its edge lines.
            const bool dashGone =
                wear > 0.0f && hashFloat( seed * 23 + k, static_cast<uint64_t>( j / 4 ) ) < 0.45f * wear;
            const bool lineGone = wear > 0.45f && !cols[k].m_middle &&
                                  hashFloat( seed * 29 + k, static_cast<uint64_t>( j / 3 ) ) < 1.2f * ( wear - 0.45f );
            if ( !here.m_piste && ( ( cols[k].m_kind == StripE::LINE && !lineGone ) ||
                                    ( cols[k].m_kind == StripE::DASH && dashOn && !dashGone ) ) )
            {
                base = cols[k].m_kind == StripE::LINE ? cols[k].m_col : cols[k].m_middle ? centre : dash;
                glow = sf.m_lineGlow * 0.45f;
                gloss = 0.3f;
            }
            else if ( wear > 0.0f && cols[k].m_kind == StripE::ROAD )
            {
                // Patches: fresh black tar, or old asphalt bleached grey.
                const float h = hashFloat( seed * 19 + k, static_cast<uint64_t>( j / 2 ) );
                if ( h < 0.22f * wear ) base = scaleColor( base, h < 0.11f * wear ? 0.78f : 1.12f );
            }
            const Vector3 p[4] = { at( A, la0, 0 ), at( A, la1, 0 ), at( B, lb1, 0 ), at( B, lb0, 0 ) };
            const float   ls[4] = { lampLight( j, la0, 0 ), lampLight( j, la1, 0 ), lampLight( j, lb1, 1 ),
                                    lampLight( j, lb0, 1 ) };
            Color         col[4];
            Mat           mat[4];
            for ( int v = 0; v < 4; ++v )
            {
                const float g = v < 2 ? gA : gB;
                col[v] = underLamp( lerpColor( base, dirt, g ), ls[v] );
                mat[v] = cobbled ? Mat{ -2.0f, 0.12f }
                                 : Mat{ glow * ( 1.0f - g ), lerpf( gloss, 0.04f, g ) };
            }
            ground.quadV( p, col, mat );
        }

        // On the road: the joints of concrete slabs, potholes, and the studs along the lines.
        auto along = [&]( float t, float l, float h )
        {
            const Vector3 a = at( A, l, h ), b = at( B, l, h );
            return Vector3{ a.x + ( b.x - a.x ) * t, a.y + ( b.y - a.y ) * t, a.z + ( b.z - a.z ) * t };
        };
        if ( parting && !stripped && seg.m_medianHalf > 0.25f )
        {
            // The wedge where the carriageways part, hatched towards the traffic.
            const float g = seg.m_medianHalf;
            for ( float t : { 0.1f, 0.6f } )
                for ( float side : { -1.0f, 1.0f } )
                    ground.quad( along( t, side * g, 0.01f ), along( t + 0.14f, side * g, 0.01f ),
                                 along( t + 0.4f, 0.0f, 0.01f ), along( t + 0.26f, 0.0f, 0.01f ), dash, Mat{ 0.0f, 0.3f } );
        }
        if ( here.m_concrete && gA <= 0.0f && !bridge )
        {
            const Color joint = scaleColor( roadCol, 0.72f );
            const float g = parting ? seg.m_medianHalf : 0.0f;
            for ( float side : { -1.0f, 1.0f } )
                ground.quad( along( 0.0f, side * g, 0.008f ), along( 0.0f, side * A.m_hw, 0.008f ),
                             along( 0.03f, side * A.m_hw, 0.008f ), along( 0.03f, side * g, 0.008f ), joint );
        }
        float holeX = 0.0f, holeR = 0.0f;
        if ( potholeAt( track, j, holeX, holeR ) )
        {
            // A broken edge of lighter gravel round a darker bottom, both with an uneven outline.
            const Vector3 pit = along( 0.5f, holeX, 0.012f ), deep = along( 0.5f, holeX, 0.018f );
            auto          rim = [&]( int k, float share, float h )
            {
                const float a = Tau * static_cast<float>( k % 10 ) / 10.0f;
                const float r = holeR * share *
                                ( 0.8f + 0.3f * hashFloat( seed * 47 + static_cast<uint64_t>( k % 10 ), static_cast<uint64_t>( j ) ) );
                return along( 0.5f - std::cos( a ) * r / SegmentLength, holeX + std::sin( a ) * r, h );
            };
            for ( int k = 0; k < 10; k += 2 )
            {
                ground.quad( pit, rim( k, 1.0f, 0.012f ), rim( k + 1, 1.0f, 0.012f ), rim( k + 2, 1.0f, 0.012f ),
                             scaleColor( roadCol, 0.74f ) );
                ground.quad( deep, rim( k, 0.72f, 0.018f ), rim( k + 1, 0.72f, 0.018f ), rim( k + 2, 0.72f, 0.018f ),
                             scaleColor( roadCol, 0.52f ) );
            }
        }
        if ( here.m_studs && marked && gA <= 0.0f && j % 2 == 0 )
        {
            // White between the lanes, red along the outer edge, amber along the centre side (and down a yellow middle).
            const Color white = { 236, 236, 230, 255 }, red = { 220, 40, 30, 255 }, amber = { 240, 160, 30, 255 };
            const float rimSide = land.m_left ? -1.0f : 1.0f;
            auto        stud = [&]( float l, Color col )
            {
                ground.quad( along( 0.0f, l - 0.07f, 0.02f ), along( 0.0f, l + 0.07f, 0.02f ),
                             along( 0.03f, l + 0.07f, 0.02f ), along( 0.03f, l - 0.07f, 0.02f ), col,
                             Mat{ 0.7f, 0.5f } );
            };
            stud( rimSide * ( A.m_hw - 0.35f ), red );
            stud( -rimSide * ( A.m_hw - 0.35f ), parting ? red : amber );
            if ( parting )
                for ( float side : { -1.0f, 1.0f } )
                {
                    stud( side * ( seg.m_medianHalf + 0.3f ), amber );
                    if ( !seg.divided() ) continue;
                    for ( int k = 1; k < lanes / 2; ++k )
                        stud( side * ( seg.m_medianHalf + static_cast<float>( k ) * seg.laneWidth() ), white );
                }
            for ( int k = 1; k < lanes && !parting; ++k )
            {
                if ( fork.m_exists && k * 2 == lanes && u > -120.0 && u < ForkMedian ) continue;
                stud( ( -1.0f + 2.0f * static_cast<float>( k ) / static_cast<float>( lanes ) ) * A.m_hw,
                      between && k == middle ? amber : white );
            }
        }

        // Kerbs and shoulders on both sides.
        for ( float side : { -1.0f, 1.0f } )
        {
            // A motorway has a paved hard shoulder.
            const Color hard = scaleColor( roadCol, 0.93f );
            Color       kerb = motorway ? hard : j % 2 == 0 ? sf.m_rumbleA : sf.m_rumbleB;
            if ( wear > 0.6f && !here.m_kerbs && !motorway &&
                 hashFloat( seed * 41 + ( side > 0.0f ), static_cast<uint64_t>( j ) ) < wear - 0.5f )
                kerb = scaleColor( roadCol, 0.9f );
            const float l0a = side * A.m_hw, l1a = side * ( A.m_hw + RumbleWidth ), l2a = side * A.m_edge;
            const float l0b = side * B.m_hw, l1b = side * ( B.m_hw + RumbleWidth ), l2b = side * B.m_edge;
            {
                const Vector3 p[4] = { at( A, l0a, 0.02f ), at( A, l1a, 0.02f ), at( B, l1b, 0.02f ),
                                       at( B, l0b, 0.02f ) };
                const Color   ka = lerpColor( kerb, dirt, gA ), kb = lerpColor( kerb, dirt, gB );
                const Color   col[4] = { ka, ka, kb, kb };
                const Mat     m = { sf.m_lineGlow * 0.35f, 0.2f };
                const Mat     mat[4] = { m, m, m, m };
                ground.quadV( p, col, mat );
            }
            if ( bridge )
            {
                const Color fascia = scaleColor( bridgeBiome( seg ).m_bridgeColor, 0.9f );
                ground.quad( at( A, l1a, 0.0f ), at( B, l1b, 0.0f ), at( B, l1b, -1.6f ), at( A, l1a, -1.6f ), fascia );
                continue;
            }
            const int   s = side < 0.0f ? 0 : 1;
            const float paveWidth = landRow( j ).m_pave[s];
            if ( paveWidth > 0.0f )
            {
                // A town's street: a parking lane at the road's level, a kerb, and a pavement up to the houses.
                const float   ls[4] = { lampLight( j, l1a, 0 ), lampLight( j, l2a, 0 ), lampLight( j, l2b, 1 ),
                                        lampLight( j, l1b, 1 ) };
                const Vector3 lane[4] = { at( A, l1a, 0.0f ), at( A, l2a, 0.0f ), at( B, l2b, 0.0f ), at( B, l1b, 0.0f ) };
                Color         col[4];
                Mat           mat[4];
                for ( int v = 0; v < 4; ++v )
                {
                    col[v] = underLamp( scaleColor( roadCol, 1.05f ), ls[v] );
                    mat[v] = Mat{ 0.0f, 0.16f };
                }
                ground.quadV( lane, col, mat );
                ground.quad( along( 0.0f, l1a, 0.02f ), along( 0.0f, l2a, 0.02f ), along( 0.025f, l2a, 0.02f ),
                             along( 0.025f, l1a, 0.02f ), Color{ 226, 226, 220, 255 }, Mat{ 0.0f, 0.3f } );
                const float l3a = l2a + side * paveWidth, l3b = l2b + side * paveWidth;
                auto        top = [&]( const Cross &X, long jj, float l )
                {
                    Vector3 p = at( X, l, 0.0f );
                    p.y = slabY( landRow( jj ), l );
                    return p;
                };
                auto foot = [&]( const Cross &X, long jj, float l )
                {
                    Vector3 p = at( X, l, 0.0f );
                    p.y = std::min( rowY( landRow( jj ), l ), p.y ) - 0.05f;
                    return p;
                };
                // The kerb in the country's paint: black and yellow in South Asia and Arabia, black and white in
                // Southeast Asia and Africa, yellow in Latin America, bare stone elsewhere.
                const PavementLook &look = pavementLook( ruling( seg, hashFloat( seed ^ ( side < 0.0f ? 0x1111ull : 0x2222ull ),
                                                                                  static_cast<uint64_t>( j ) ) ) );
                const FleetE kerbRegion = countryInfo( ruling( seg, 0.5f ).m_country ).m_fleet;
                const bool   kerbCountry = ruling( seg, 0.5f ).m_country != nullptr;
                Color        kerbStone = { 168, 166, 160, 255 };
                if ( kerbCountry && ( kerbRegion == FleetE::SOUTH_ASIA || kerbRegion == FleetE::ARABIA ) )
                    kerbStone = j % 2 ? Color{ 236, 196, 40, 255 } : Color{ 30, 30, 32, 255 };
                else if ( kerbCountry && ( kerbRegion == FleetE::SOUTHEAST_ASIA || kerbRegion == FleetE::AFRICA ) )
                    kerbStone = j % 2 ? Color{ 236, 236, 230, 255 } : Color{ 30, 30, 32, 255 };
                else if ( kerbCountry && kerbRegion == FleetE::LATIN )
                    kerbStone = Color{ 232, 196, 60, 255 };
                else if ( look.m_kerb[0].a )
                    kerbStone = look.m_kerb[j % 2 != 0];
                ground.quad( foot( A, j, l2a ), foot( B, j + 1, l2b ), top( B, j + 1, l2b ), top( A, j, l2a ), kerbStone );
                const Vector3 slab[4] = { top( A, j, l2a ), top( A, j, l3a ), top( B, j + 1, l3b ), top( B, j + 1, l2b ) };
                const float   lp[4] = { lampLight( j, l2a, 0 ), lampLight( j, l3a, 0 ), lampLight( j, l3b, 1 ),
                                        lampLight( j, l2b, 1 ) };
                // Where its corners lie along the street and from the kerb: the shader draws the pattern there.
                const float   paveU = std::fmod( static_cast<float>( j % 48 ) * SegmentLength, PaveWrap );
                const Vector2 st[4] = { { paveU, 0.0f }, { paveU, paveWidth }, { paveU + SegmentLength, paveWidth },
                                        { paveU + SegmentLength, 0.0f } };
                paveQuad( ground, slab, st, lp, look );
                if ( !landRow( j ).m_frontSeg[s] )
                    ground.quad( top( A, j, l3a ), top( B, j + 1, l3b ), foot( B, j + 1, l3b ), foot( A, j, l3a ),
                             scaleColor( kerbStone, 0.85f ) );
                continue;
            }
            {
                const float   ha = landRow( j ).m_height[s][0];
                const float   hb = landRow( j + 1 ).m_height[s][0];
                const Vector3 p[4] = { at( A, l1a, 0.0f ), at( A, l2a, ha ), at( B, l2b, hb ), at( B, l1b, 0.0f ) };
                const float   ls[4] = { lampLight( j, l1a, 0 ), lampLight( j, l2a, 0 ), lampLight( j, l2b, 1 ),
                                        lampLight( j, l1b, 1 ) };
                Color         col[4];
                Mat           mat[4];
                for ( int v = 0; v < 4; ++v )
                {
                    col[v] = underLamp( motorway ? hard : sf.m_shoulder, ls[v] * 0.75f );
                    mat[v] = Mat{ 0.0f, 0.0f };
                }
                ground.quadV( p, col, mat );
            }
        }

        // The land: stripes near the road, patchy colour further out, ponds in the marsh; above the tree line rock, above
        // the snow line snow, where the slope lets it lie.
        for ( float side : { -1.0f, 1.0f } )
        {
            const int      s = side < 0.0f ? 0 : 1;
            const LandRow &ra = landRow( j ), &rb = landRow( j + 1 );
            // Beyond a waterfront's wall there is only water, beyond a canal the land again.
            const int first = !ra.m_frontSeg[s] ? 0 : ra.m_front[s]->m_canal > 0.0f ? 4 : LandRows;
            for ( int k = first; k + 1 < LandRows; ++k )
            {
                const float la0 = ra.m_lateral[s][k], la1 = ra.m_lateral[s][k + 1];
                const float lb0 = rb.m_lateral[s][k], lb1 = rb.m_lateral[s][k + 1];
                const float h[4] = { ra.m_height[s][k], ra.m_height[s][k + 1], rb.m_height[s][k + 1],
                                     rb.m_height[s][k] };
                const float mid = ( LandOffsets[k] + LandOffsets[k + 1] ) * 0.5f;
                if ( here.m_piste && here.m_pisteKind == PisteE::MIXED )
                {
                    // Snow and stone in patches, not one tone to a strip of the land: the tone at every corner of a
                    // finer mesh, from a noise over the world.
                    const Vector3 corner[4] = { at( A, la0, h[0] ), at( A, la1, h[1] ), at( B, lb1, h[2] ), at( B, lb0, h[3] ) };
                    const float   wide = std::abs( la1 - la0 ), far = std::abs( ( la0 + la1 ) * 0.5f );
                    const int     across = std::clamp( static_cast<int>( std::ceil( wide / ( far < 70.0f ? 3.0f : 7.0f ) ) ), 1, 8 ),
                              rows = far < 70.0f ? 2 : 1;
                    const float steep = std::abs( h[1] - h[0] ) / std::max( 1.0f, wide );
                    for ( int ia = 0; ia < across; ++ia )
                        for ( int ib = 0; ib < rows; ++ib )
                        {
                            Vector3 p[4];
                            Color   tone[4];
                            Mat     mats[4];
                            for ( int q = 0; q < 4; ++q )
                            {
                                const float fu = static_cast<float>( ia + ( q == 1 || q == 2 ) ) / static_cast<float>( across ),
                                            fv = static_cast<float>( ib + ( q >= 2 ) ) / static_cast<float>( rows );
                                p[q] = Vector3Lerp( Vector3Lerp( corner[0], corner[1], fu ), Vector3Lerp( corner[3], corner[2], fu ), fv );
                                const float out = std::abs( lerpf( lerpf( la0, la1, fu ), lerpf( lb0, lb1, fu ), fv ) ),
                                            rise = lerpf( lerpf( h[0], h[1], fu ), lerpf( h[3], h[2], fu ), fv );
                                const float snowy = 0.55f * ( 1.0f - smoothstepf( A.m_edge + 1.0f, A.m_edge + 9.0f, out ) ) -
                                                    clampf( 0.07f * rise, -0.25f, 0.3f ) - 0.6f * steep +
                                                    0.12f * smoothstepf( 70.0f, 200.0f, out );
                                tone[q] = pisteMixedTone( sf.m_groundA, seed, c.m_origin.m_x + static_cast<double>( p[q].x ),
                                                          c.m_origin.m_z + static_cast<double>( p[q].z ), snowy );
                                mats[q] = Mat{ GroundMat.m_emissive, sf.m_groundGloss };
                            }
                            ground.quadV( p, tone, mats );
                        }
                    continue;
                }
                const Color stripe = band ? sf.m_groundA : sf.m_groundB;
                const float patch =
                    hashFloat( seed + static_cast<uint64_t>( k * 2 + ( side > 0 ) ), static_cast<uint64_t>( j / 3 ) );
                Color col = lerpColor( stripe, sf.m_groundFar, smoothstepf( 20.0f, 110.0f, mid ) );
                col = scaleColor( pavedTone( col, j, s, mid ), 0.92f + 0.16f * patch );
                // Steep faces show bare rock.
                const float run = std::max( 1.0f, std::abs( la1 - la0 ) );
                const float slope = std::max( std::abs( h[1] - h[0] ), std::abs( h[2] - h[3] ) ) / run;
                if ( slope > 0.7f ) col = lerpColor( col, sf.m_shoulder, smoothstepf( 0.7f, 1.4f, slope ) * 0.85f );
                // (A pass whose hairpins go into the rock: its steep flanks are that rock, bare and pale.)
                if ( slope > 0.25f )
                    if ( const ReliefSide *rock = bendFace( bridgeBiome( seg ) ); rock && track.serpentineAt( j ) )
                        col = lerpColor( col, scaleColor( rock->m_colour[k & 1], 1.08f ), smoothstepf( 0.25f, 0.8f, slope ) );
                // High up rock and snow, and snow where the road runs between banks of it.
                if ( here.m_piste )
                    col = pisteLandTone( col, here.m_pisteKind, seed, j, s == 0 ? -k - 1 : k + 1 );
                else
                    col = highTone( col, j,
                                    static_cast<float>( c.m_origin.m_y ) + ( at( A, la0, h[0] ).y + at( A, la1, h[1] ).y +
                                                                              at( B, lb1, h[2] ).y + at( B, lb0, h[3] ).y ) *
                                                                                0.25f,
                                    slope );
                Field &field = fieldOfChunk( j, s, std::min( k, FieldLastBand ) );
                if ( !here.m_piste && k >= FieldFirstBand && k <= FieldLastBand && fieldAt( track, m_seasons, seed, j, s == 0 ? -1 : 1, k, field ) )
                {
                    const Color colours[3] = { sf.m_fieldA, sf.m_fieldB, sf.m_fieldC };
                    // (A life scene brings its own crop: no crop of the field's on its patch.)
                    const bool kept = !lifePlans.empty() &&
                                      lifeReserved( s == 0 ? -1 : 1, ( static_cast<double>( j ) + 0.5 ) * SegmentLength, mid );
                    fieldGroundAppend( ground, verge, vergeFar, field, fieldQuad( j, s, k ), col,
                                       sf.m_fields > 0.0f ? colours : nullptr, !kept );
                    continue;
                }
                if ( !here.m_piste && pondAt( j, s, k ) )
                {
                    const float   y = std::min( { h[0], h[1], h[2], h[3] } ) - 0.15f;
                    const Vector3 p[4] = { at( A, la0, y ), at( A, la1, y ), at( B, lb1, y ), at( B, lb0, y ) };
                    ground.quad( p[0], p[1], p[2], p[3], A.m_inland.m_color, Mat{ sf.m_waterGlow, A.m_inland.m_gloss } );
                    continue;
                }
                const Vector3 p[4] = { at( A, la0, h[0] ), at( A, la1, h[1] ), at( B, lb1, h[2] ), at( B, lb0, h[3] ) };
                ground.quad( p[0], p[1], p[2], p[3], col, Mat{ GroundMat.m_emissive, sf.m_groundGloss } );
            }
            // Where the land of a pass's leg ends before other land (the way up to its foot lies far below a steep one), a
            // face of rock goes down from the edge: else one would look in under the mountain. Between two legs the lands
            // meet (a strip over the narrow gap planSerpentine() leaves between them), and it stays hidden below them.
            if ( const float ea = s == 0 ? A.m_seg->m_reachL : A.m_seg->m_reachR, eb = s == 0 ? B.m_seg->m_reachL : B.m_seg->m_reachR;
                 first == 0 && ea > 0.0f && eb > 0.0f && track.serpentineAt( j ) )
            {
                constexpr float Down = 90.0f, Gap = 1.1f;
                const float     la = ra.m_lateral[s][LandRows - 1], lb = rb.m_lateral[s][LandRows - 1];
                const float     oa = la + side * Gap, ob = lb + side * Gap;
                const float     ha = ra.m_height[s][LandRows - 1], hb = rb.m_height[s][LandRows - 1];
                const float     alt = static_cast<float>( c.m_origin.m_y ) + at( A, la, ha ).y;
                const float     patch = hashFloat( seed + static_cast<uint64_t>( ( LandRows - 2 ) * 2 + ( side > 0 ) ),
                                                   static_cast<uint64_t>( j / 3 ) );
                const Mat       mat{ GroundMat.m_emissive, sf.m_groundGloss };
                ground.quad( at( A, la, ha ), at( A, oa, ha ), at( B, ob, hb ), at( B, lb, hb ),
                             highTone( scaleColor( sf.m_groundFar, 0.92f + 0.16f * patch ), j, alt, 0.3f ), mat );
                Color col = lerpColor( band ? sf.m_groundA : sf.m_groundB, sf.m_shoulder, 0.85f );
                if ( const ReliefSide *rock = bendFace( bridgeBiome( seg ) ) )
                    col = lerpColor( rock->m_colour[0], rock->m_colour[1], patch );
                ground.quad( at( A, oa, ha ), at( A, oa, ha - Down ), at( B, ob, hb - Down ), at( B, ob, hb ),
                             highTone( col, j, alt, 2.0f ), mat );
            }
        }
        // Below a pass over water lies one flat sheet, the same in every chunk near it, so that from every hairpin one
        // looks down on it (the strips beside the road would stand above one another as dark slabs).
        if ( j == i0 )
            for ( long jj = i0; jj <= i0 + ChunkSegments; jj += 4 )
                if ( const Serpentine *pass = track.waterPassNear( std::min( jj, i0 + ChunkSegments - 1 ), PassRamp ) )
                {
                    passWater( ground, *pass, cross( pass->m_first ), c.m_origin );
                    break;
                }
        // Where the land of a pass ends high over its water, it falls away in a steep face.
        if ( A.m_overWater )
            for ( int s = 0; s < 2; ++s )
                if ( ( s == 0 ? seg.m_reachL : seg.m_reachR ) <= 0.0f )
                {
                    constexpr int Out = LandRows - 1;
                    const Vector3 p = at( A, landRow( j ).m_lateral[s][Out], landRow( j ).m_height[s][Out] ),
                                  q = at( B, landRow( j + 1 ).m_lateral[s][Out], landRow( j + 1 ).m_height[s][Out] );
                    if ( std::max( p.y, q.y ) > A.m_sheet )
                        ground.quad( p, q, { q.x, A.m_sheet - 1.0f, q.z }, { p.x, A.m_sheet - 1.0f, p.z },
                                     scaleColor( sf.m_groundFar, 0.8f ), GroundMat );
                }
        // The sea: left, right or both (sinking away while a crossfade removes it). Pale and green over the shallows,
        // deepening away from the shore; where it meets the land, a line of surf.
        for ( float side : { -1.0f, 1.0f } )
        {
            const float w = side < 0 ? A.m_terrain.m_waterLeft : A.m_terrain.m_waterRight;
            if ( w <= 0.05f ) continue;
            const int   s = side < 0.0f ? 0 : 1;
            const float y = A.m_terrain.m_seaLevel - ( 1.0f - w ) * 20.0f;
            const float ya = landRow( j ).m_front[s] ? landRow( j ).m_frontWater[s] : y + A.m_seg->m_trench,
                        yb = landRow( j + 1 ).m_front[s] ? landRow( j + 1 ).m_frontWater[s] : y + B.m_seg->m_trench;
            // Where the land as drawn goes under the water, on either row (14 m out where it does not).
            auto shore = [&]( const LandRow &row, float level )
            {
                for ( int k = 0; k + 1 < LandRows; ++k )
                    if ( row.m_height[s][k] > level && row.m_height[s][k + 1] <= level )
                        return lerpf( std::abs( row.m_lateral[s][k] ), std::abs( row.m_lateral[s][k + 1] ),
                                      ( row.m_height[s][k] - level ) /
                                          std::max( 0.01f, row.m_height[s][k] - row.m_height[s][k + 1] ) );
                return row.m_cross.m_edge + 14.0f;
            };
            const bool  front = landRow( j ).m_frontSeg[s];
            const float wa = front ? std::abs( landRow( j ).m_lateral[s][1] ) : shore( landRow( j ), ya ),
                        wb = front ? std::abs( landRow( j + 1 ).m_lateral[s][1] ) : shore( landRow( j + 1 ), yb );
            // Sea, or the river or lake the place's data makes of it: no surf, silt-pale shallows, a deep that stays brown.
            const Color sea = A.m_sea.m_color;
            const float lake = A.m_fresh;
            const Color shallow = lerpColor( lerpColor( sea, Color{ 190, 240, 228, 255 }, 0.4f ),
                                             lerpColor( sea, Color{ 196, 186, 150, 255 }, 0.18f ), lake );
            const Color deep = lerpColor( lerpColor( scaleColor( sea, 0.62f ), Color{ 16, 40, 96, 255 }, 0.25f ),
                                          scaleColor( sea, 0.8f ), lake );
            const float outs[4] = { 0.0f, 30.0f, 140.0f, 1200.0f };
            const bool  frozen = bridgeBiome( seg ).m_ice, tidal = bridgeBiome( seg ).m_tide;
            const Color tones[4] = { frozen ? scaleColor( sea, 1.08f ) : shallow,
                                     frozen ? sea : lerpColor( shallow, sea, 0.6f ), frozen ? scaleColor( sea, 0.96f ) : sea,
                                     frozen ? scaleColor( sea, 0.9f ) : deep };
            // (Ice shines, but no swell runs over it.)
            const Mat   water = { sf.m_waterGlow, frozen ? 0.55f : A.m_sea.m_gloss };
            const Mat   waters[4] = { water, water, water, water };
            const float canal = front ? landRow( j ).m_front[s]->m_canal : 0.0f;
            if ( canal > 0.0f )
                ground.quad( at( A, side * wa, ya ), at( A, side * ( wa + canal ), ya ), at( B, side * ( wb + canal ), yb ),
                             at( B, side * wb, yb ), sea, water );
            for ( int k = 0; k < 3 && canal <= 0.0f; ++k )
            {
                const float a1 = A.m_edge + 14.0f + outs[k + 1], b1 = B.m_edge + 14.0f + outs[k + 1];
                const float a0 = k == 0 ? std::min( wa, a1 - 1.0f ) : A.m_edge + 14.0f + outs[k];
                const float b0 = k == 0 ? std::min( wb, b1 - 1.0f ) : B.m_edge + 14.0f + outs[k];
                const Vector3 q[4] = { at( A, side * a0, ya ), at( A, side * a1, ya ), at( B, side * b1, yb ),
                                       at( B, side * b0, yb ) };
                const Color   col[4] = { tones[k], tones[k + 1], tones[k + 1], tones[k] };
                ground.quadV( q, col, waters );
            }
            if ( frozen )
                iceSheet( ground, A, B, j, s, seed, ya, yb, sea );
            if ( A.m_flotsam > 0.0f && !tunnel && !frozen )
                drift( A, B, j, s, side * wa, side * ( wa + 14.0f ), ya, A.m_flotsam );
            if ( w > 0.95f && !tunnel && lake < 0.5f && !front && !frozen && !tidal )
            {
                // The surf: white on the beach's edge, thinning out over the first metres of water; broken here and there.
                const float broken = hashFloat( seed + 47 + static_cast<uint64_t>( s ), static_cast<uint64_t>( j ) );
                const Color foam = { 244, 248, 250, 255 };
                const float in = -0.7f, mid = 0.6f + 0.8f * broken, out = 2.2f + 1.6f * broken;
                const Mat   froth = { 0.0f, 0.25f };
                const Mat   froths[4] = { froth, froth, froth, froth };
                const Vector3 q0[4] = { at( A, side * ( wa + in ), ya + 0.04f ), at( A, side * ( wa + mid ), ya + 0.04f ),
                                        at( B, side * ( wb + mid ), yb + 0.04f ), at( B, side * ( wb + in ), yb + 0.04f ) };
                const Color   c0[4] = { foam, foam, foam, foam };
                ground.quadV( q0, c0, froths );
                const Vector3 q1[4] = { at( A, side * ( wa + mid ), ya + 0.04f ), at( A, side * ( wa + out ), ya + 0.04f ),
                                        at( B, side * ( wb + out ), yb + 0.04f ), at( B, side * ( wb + mid ), yb + 0.04f ) };
                const Color   c1[4] = { foam, shallow, shallow, foam };
                ground.quadV( q1, c1, froths );
            }
        }

        if ( tunnel )
        {
            const float wa = A.m_hw + RumbleWidth + 0.6f, wb = B.m_hw + RumbleWidth + 0.6f;
            const bool  hewn = bridgeBiome( seg ).m_shortTunnels > 0;
            const Color concrete = hewn ? scaleColor( sf.m_shoulder, 0.8f ) : Color{ 140, 138, 132, 255 };
            const Color skirt = hewn ? scaleColor( concrete, 0.75f ) : Color{ 90, 92, 96, 255 };
            props.setShade( hewn ? 0.22f : 0.1f );
            Vector3 a[6] = { at( A, -wa, 0.0f ),        at( A, -wa, 5.0f ), at( A, -wa * 0.55f, 7.2f ),
                             at( A, wa * 0.55f, 7.2f ), at( A, wa, 5.0f ),  at( A, wa, 0.0f ) };
            Vector3 b[6] = { at( B, -wb, 0.0f ),        at( B, -wb, 5.0f ), at( B, -wb * 0.55f, 7.2f ),
                             at( B, wb * 0.55f, 7.2f ), at( B, wb, 5.0f ),  at( B, wb, 0.0f ) };
            if ( hewn )   // bare rock, broken out unevenly (the same at a segment's end as at the next one's start)
                for ( int k = 1; k < 5; ++k )
                {
                    const float ra = hashFloat( seed + 301, static_cast<uint64_t>( j * 8 + k ) ),
                                rb = hashFloat( seed + 301, static_cast<uint64_t>( ( j + 1 ) * 8 + k ) );
                    a[k] = Vector3Add( a[k], Vector3{ 0.0f, 1.1f * ra - 0.4f, 0.0f } );
                    b[k] = Vector3Add( b[k], Vector3{ 0.0f, 1.1f * rb - 0.4f, 0.0f } );
                }
            for ( int k = 0; k < 5; ++k )
                props.quad( a[k], b[k], b[k + 1], a[k + 1],
                            hewn ? scaleColor( concrete, 0.75f + 0.45f * hashFloat( seed + 302, static_cast<uint64_t>( j * 8 + k ) ) )
                            : k == 2 ? scaleColor( concrete, 0.8f )
                                     : concrete );
            for ( float side : { -1.0f, 1.0f } )
                props.quad( at( A, side * wa * 0.99f, 0.0f ), at( B, side * wb * 0.99f, 0.0f ),
                            at( B, side * wb * 0.99f, 1.0f ), at( A, side * wa * 0.99f, 1.0f ), skirt );
            // Lights every 10 m on both slopes: they rush past.
            if ( j % 2 == 0 && !hewn )
            {
                for ( float side : { -1.0f, 1.0f } )
                {
                    const Vector3 p0 = Vector3Lerp( at( A, side * wa, 5.0f ), at( A, side * wa * 0.55f, 7.2f ), 0.5f );
                    const Vector3 p1 = Vector3Lerp( at( B, side * wb, 5.0f ), at( B, side * wb * 0.55f, 7.2f ), 0.5f );
                    const Vector3 q0 = Vector3Lerp( p0, p1, 0.1f ), q1 = Vector3Lerp( p0, p1, 0.4f );
                    const Vector3 up = { 0.0f, 0.18f, 0.0f };
                    props.quad( Vector3Subtract( q0, up ), Vector3Subtract( q1, up ), Vector3Add( q1, up ),
                                Vector3Add( q0, up ), Color{ 255, 196, 120, 255 }, Mat{ 1.0f, 0.0f } );
                }
            }
            props.setShade( 1.0f );
            // The hill's lid over the tube, and the portals.
            const float ea = A.m_edge + 6.0f, eb = B.m_edge + 6.0f;
            const Color lid = sf.m_groundFar;
            const float lift = track.serpentineAt( j ) ? BendLift : TunnelLift;
            props.quad( at( A, -ea, lift ), at( B, -eb, lift ), at( B, eb, lift ), at( A, ea, lift ), lid );
            const bool entry = !( track.segment( j - 1 ).m_flags & SEG_TUNNEL );
            const bool exit = !( track.segment( j + 1 ).m_flags & SEG_TUNNEL );
            const RoadCustoms mouths = roadCustoms( bridgeBiome( seg ) );
            for ( int end = 0; end < 2; ++end )
            {
                if ( ( end == 0 && !entry ) || ( end == 1 && !exit ) ) continue;
                const Cross &X = end == 0 ? A : B;
                PortalSite   site;
                site.m_at = [&X]( float l, float h ) { return at( X, l, h ); };
                site.m_out = Vector3Scale( X.m_forward, end == 0 ? -1.0f : 1.0f );
                site.m_half = X.m_hw + RumbleWidth + 0.6f;
                site.m_edge = X.m_edge + 6.0f;
                site.m_top = lift;
                site.m_slope = lid;
                buildPortal( props, site, mouths.m_portal, mouths.m_portalColour );
                if ( const ReliefSide *rock = bendFace( bridgeBiome( seg ) ); rock && track.serpentineAt( j ) )
                {
                    // The wall of pale rock the hairpin goes into: upright slabs of uneven height round a black mouth.
                    const float out = end == 0 ? -1.0f : 1.0f;
                    auto        slab = [&]( float l0, float l1, float h0, float h1, float h2, int k )
                    {
                        const float  depth = 0.25f + 1.1f * hashFloat( seed + 331, static_cast<uint64_t>( j * 16 + k + 8 ) );
                        const Vector3 o = Vector3Scale( X.m_forward, out * depth );
                        const Color  tone = scaleColor( rock->m_colour[k & 1],
                                                        1.1f + 0.22f * hashFloat( seed + 332, static_cast<uint64_t>( j * 16 + k + 8 ) ) );
                        const Vector3 p = Vector3Add( at( X, l0, h0 ), o ), q = Vector3Add( at( X, l1, h0 ), o ),
                                      r = Vector3Add( at( X, l1, h2 ), o ), t = Vector3Add( at( X, l0, h1 ), o );
                        props.quad( p, q, r, t, tone, Mat{ 0.12f, 0.0f } );   // (pale in its own shade too)
                        const Vector3 in = Vector3Scale( o, -1.0f );
                        props.quad( t, r, Vector3Add( r, in ), Vector3Add( t, in ), scaleColor( tone, 1.1f ) );
                        props.quad( p, t, Vector3Add( t, in ), Vector3Add( p, in ), scaleColor( tone, 0.8f ) );
                        props.quad( q, r, Vector3Add( r, in ), Vector3Add( q, in ), scaleColor( tone, 0.8f ) );
                    };
                    auto high = [&]( int k )
                    { return 17.0f + 11.0f * hashFloat( seed + 333, static_cast<uint64_t>( j * 16 + k + 8 ) ); };
                    const float mouth = site.m_half + 0.2f;
                    for ( int k = -1; k <= 1; ++k )   // over the arch
                        slab( mouth * ( static_cast<float>( k ) - 0.5f ) / 1.5f, mouth * ( static_cast<float>( k ) + 0.5f ) / 1.5f,
                              k == 0 ? 7.6f : 6.4f, high( k ) + 2.0f, high( k + 1 ) + 2.0f, k + 2 );
                    for ( int k = 0; k < 9; ++k )   // and beside it, lower towards the ends
                        for ( float side : { -1.0f, 1.0f } )
                        {
                            const int   id = k * 2 + ( side > 0.0f ? 4 : 5 );   // (odd for the left)
                            const float from = mouth + 3.6f * static_cast<float>( k ), fade = 1.0f - 0.07f * static_cast<float>( k );
                            slab( side * from, side * ( from + 3.6f ), -4.0f, high( id ) * fade, high( id + 2 ) * fade * 0.92f, id );
                        }
                }
            }
        }
        if ( bridgeBiome( seg ).m_shortTunnels > 0 && !tunnel && ( track.segment( j + 7 ).m_flags & SEG_TUNNEL ) &&
             !( track.segment( j + 6 ).m_flags & SEG_TUNNEL ) )
        {
            // "Sound your horn": a blue disc with a white horn on it, a few metres before each mouth.
            const float   l = A.m_edge - 0.3f;
            const Vector3 foot = at( A, l, 0.0f ), back = Vector3Scale( A.m_forward, 0.08f );
            const Vector3 mid = { foot.x, foot.y + 2.7f, foot.z };
            props.cylinder( foot, 0.07f, 0.07f, 2.3f, 6, Color{ 150, 150, 154, 255 } );
            auto rim = [&]( int k, float r, float out )
            {
                const float t = Tau * static_cast<float>( k ) / 12.0f;
                return Vector3Add( Vector3Add( mid, Vector3Scale( A.m_right, r * std::cos( t ) ) ),
                                   Vector3Add( { 0.0f, r * std::sin( t ), 0.0f }, Vector3Scale( A.m_forward, -out ) ) );
            };
            for ( int k = 0; k < 12; ++k )
                props.tri( Vector3Subtract( mid, back ), rim( k, 0.55f, 0.08f ), rim( k + 1, 0.55f, 0.08f ),
                           Color{ 36, 88, 170, 255 }, Mat{ 0.15f, 0.3f } );
            auto on = [&]( float x, float y )
            {
                return Vector3Add( Vector3Add( mid, Vector3Scale( A.m_right, x ) ),
                                   Vector3Add( { 0.0f, y, 0.0f }, Vector3Scale( A.m_forward, -0.11f ) ) );
            };
            const Color white = { 236, 238, 240, 255 };
            props.quad( on( -0.3f, -0.07f ), on( -0.05f, -0.07f ), on( -0.05f, 0.07f ), on( -0.3f, 0.07f ), white,
                        Mat{ 0.3f, 0.3f } );
            props.quad( on( -0.05f, -0.07f ), on( 0.3f, -0.24f ), on( 0.3f, 0.24f ), on( -0.05f, 0.07f ), white,
                        Mat{ 0.3f, 0.3f } );
        }
        if ( seg.m_gallery != 0 && !tunnel && !bridge && bridgeBiome( seg ).m_rockGallery )
        {
            // A gallery hewn along a cliff: rock behind and above, and on the valley side rock with windows to the drop,
            // square ones and rounder ones by turns as they were blasted.
            const float m = static_cast<float>( seg.m_gallery );
            const float wa = A.m_hw + RumbleWidth + 0.7f, wb = B.m_hw + RumbleWidth + 0.7f;
            const Color rock = scaleColor( sf.m_shoulder, 0.85f );
            const auto  tone = [&]( int k )
            { return scaleColor( rock, 0.82f + 0.3f * hashFloat( seed + 311, static_cast<uint64_t>( j * 8 + k ) ) ); };
            auto v = [&]( float t, float h )   // on the valley side: along the segment, up
            {
                const Vector3 p = at( A, -m * wa, h ), q = at( B, -m * wb, h );
                return Vector3{ p.x + ( q.x - p.x ) * t, p.y + ( q.y - p.y ) * t, p.z + ( q.z - p.z ) * t };
            };
            auto face = [&]( float t0, float t1, float h0, float h1, int k )
            { props.quad( v( t0, h0 ), v( t1, h0 ), v( t1, h1 ), v( t0, h1 ), tone( k ) ); };
            props.setShade( 0.5f );
            props.quad( at( A, m * wa, 0.0f ), at( B, m * wb, 0.0f ), at( B, m * wb, 5.6f ), at( A, m * wa, 5.6f ), tone( 0 ) );
            props.quad( at( A, m * wa, 5.6f ), at( B, m * wb, 5.6f ), at( B, -m * wb, 5.2f ), at( A, -m * wa, 5.2f ),
                        scaleColor( tone( 1 ), 0.75f ) );
            props.setShade( 0.75f );
            face( 0.0f, 0.3f, 0.0f, 5.2f, 2 );    // the pier
            face( 0.3f, 1.0f, 0.0f, 1.0f, 3 );    // the sill
            face( 0.3f, 1.0f, 4.0f, 5.2f, 4 );    // the lintel
            const bool round = hashFloat( seed + 312, static_cast<uint64_t>( j ) ) < 0.55f;
            const float ct = round ? 0.28f : 0.08f, ch = round ? 1.2f : 0.4f;
            props.tri( v( 0.3f, 4.0f ), v( 0.3f + ct, 4.0f ), v( 0.3f, 4.0f - ch ), tone( 5 ) );
            props.tri( v( 1.0f, 4.0f ), v( 1.0f - ct, 4.0f ), v( 1.0f, 4.0f - ch ), tone( 5 ) );
            props.tri( v( 0.3f, 1.0f ), v( 0.3f + ct, 1.0f ), v( 0.3f, 1.0f + ch ), tone( 6 ) );
            props.tri( v( 1.0f, 1.0f ), v( 1.0f - ct, 1.0f ), v( 1.0f, 1.0f + ch ), tone( 6 ) );
            props.setShade( 1.0f );
            // The mountain goes on over the roof and hangs out beyond the windows.
            const float na = 0.6f + 1.2f * hashFloat( seed + 313, static_cast<uint64_t>( j ) ),
                        nb = 0.6f + 1.2f * hashFloat( seed + 313, static_cast<uint64_t>( j + 1 ) );
            props.quad( v( 0.0f, 5.2f ), v( 1.0f, 5.2f ), at( B, -m * ( wb + nb ), 7.4f ), at( A, -m * ( wa + na ), 7.4f ),
                        tone( 7 ) );
            props.quad( at( A, -m * ( wa + na ), 7.4f ), at( B, -m * ( wb + nb ), 7.4f ), at( B, m * ( wb + 3.0f ), 10.5f ),
                        at( A, m * ( wa + 3.0f ), 10.5f ), sf.m_groundFar );
            props.quad( at( A, m * wa, 5.6f ), at( B, m * wb, 5.6f ), at( B, m * ( wb + 3.0f ), 10.5f ),
                        at( A, m * ( wa + 3.0f ), 10.5f ), tone( 1 ) );
        }
        else if ( seg.m_gallery != 0 && !tunnel && !bridge )
        {
            // An avalanche gallery: a concrete roof from the mountain's wall over the road onto pillars on the valley
            // side, the slope going on over it.
            const float m = static_cast<float>( seg.m_gallery );
            const float wa = A.m_hw + RumbleWidth + 0.8f, wb = B.m_hw + RumbleWidth + 0.8f;
            // (Its stone, rock, paint or timber is that of the country's tunnel mouths.)
            const RoadCustoms mouths = roadCustoms( bridgeBiome( seg ) );
            const PortalE     build = mouths.m_portal;
            const bool        plain = build == PortalE::CONCRETE || build == PortalE::COLLAR || build == PortalE::PAINTED;
            const Color       concrete = plain ? Color{ 152, 150, 142, 255 }
                                               : scaleColor( portalColour( build, mouths.m_portalColour ), 0.9f );
            const Color       under = scaleColor( concrete, 0.72f );
            props.setShade( 0.45f );
            props.quad( at( A, m * wa, 0.0f ), at( B, m * wb, 0.0f ), at( B, m * wb, 6.0f ), at( A, m * wa, 6.0f ),
                        concrete );
            props.quad( at( A, m * wa, 6.0f ), at( B, m * wb, 6.0f ), at( B, -m * ( wb + 0.6f ), 5.6f ),
                        at( A, -m * ( wa + 0.6f ), 5.6f ), under );
            props.setShade( 1.0f );
            props.quad( at( A, m * ( wa + 5.0f ), 9.5f ), at( B, m * ( wb + 5.0f ), 9.5f ),
                        at( B, -m * ( wb + 0.6f ), 6.4f ), at( A, -m * ( wa + 0.6f ), 6.4f ), sf.m_groundFar );
            props.quad( at( A, -m * ( wa + 0.6f ), 5.6f ), at( B, -m * ( wb + 0.6f ), 5.6f ),
                        at( B, -m * ( wb + 0.6f ), 6.4f ), at( A, -m * ( wa + 0.6f ), 6.4f ), concrete );
            if ( j % 2 == 0 )
            {
                const float rough = build == PortalE::ROCK ? 1.9f : 1.0f;
                obox( props, at( A, -m * ( wa + 0.25f ), 2.8f ), A.m_right, A.m_forward, 0.3f * rough, 2.8f, 0.45f * rough,
                      concrete );
                if ( build == PortalE::ARCH || build == PortalE::TIMBER )
                    for ( float f : { -1.0f, 1.0f } )   // the springing of an arch, or a timber's brace
                    {
                        const Vector3 p = at( A, -m * ( wa + 0.3f ), 5.6f );
                        const Vector3 brace = Vector3Scale( A.m_forward, f * 3.0f );
                        const Vector3 foot = { p.x, p.y - 2.0f, p.z };
                        props.tri( foot, p, Vector3Add( p, brace ), concrete );
                    }
            }
            if ( build == PortalE::PAINTED )
            {
                const Color paint = portalColour( build, mouths.m_portalColour );
                props.quad( at( A, -m * ( wa + 0.62f ), 5.6f ), at( B, -m * ( wb + 0.62f ), 5.6f ),
                            at( B, -m * ( wb + 0.62f ), 6.4f ), at( A, -m * ( wa + 0.62f ), 6.4f ), paint );
            }
        }
        {
            // Banks of snow along the road in winter and spring where the place clears it through deep snow: a foot of
            // slush, a cut face that leans back and bulges here and there, a rounded shoulder, an uneven crest, and a slope
            // down to the land behind. Their height and their bulges change slowly along the road, not from segment to
            // segment.
            const BiomeDef &place = bridgeBiome( seg );
            const bool      snowy = A.m_season.m_winter > 0.25f || A.m_season.m_spring > 0.35f;
            if ( place.m_snowWalls > 0.0f && snowy && !tunnel && !bridge && seg.m_gallery == 0 )
            {
                const Color slush = { 198, 206, 222, 255 }, face = { 230, 236, 247, 255 }, crest = { 248, 250, 254, 255 };
                const Mat   sparkle = { 0.0f, 0.3f };
                const Mat   mats[4] = { sparkle, sparkle, sparkle, sparkle };
                for ( float side : { -1.0f, 1.0f } )
                {
                    const uint64_t key = seed + 91 + ( side > 0.0f ? 7u : 0u );
                    constexpr int  Points = 7, Steps = 2;
                    Vector3        ring[Steps + 1][Points];
                    for ( int i = 0; i <= Steps; ++i )
                    {
                        const float  t = static_cast<float>( i ) / static_cast<float>( Steps );
                        const double s = sj + static_cast<double>( t * SegmentLength );
                        const float  high = place.m_snowWalls * ( 0.7f + 0.5f * valueNoise( s * 0.03, side * 1.7, key ) +
                                                                 0.14f * valueNoise( s * 0.23, side * 5.1, key + 1 ) );
                        auto         bulge = [&]( int level )
                        { return 0.5f * ( valueNoise( s * 0.17, level * 3.3 + side, key + 2 ) - 0.5f ); };
                        const float in = lerpf( A.m_hw, B.m_hw, t ) + RumbleWidth + 0.4f;
                        float       back = lerpf( A.m_edge, B.m_edge, t ) + 2.5f + 0.5f * high;   // where the crest ends
                        float       out = back + 1.6f * high;   // where the slope meets the land
                        // In a serpentine the land ends where the next leg's begins.
                        const float reach = side < 0.0f ? seg.m_reachL : seg.m_reachR;
                        if ( reach > 0.0f )
                        {
                            out = std::min( out, reach - 1.0f );
                            back = std::min( back, out - 0.5f );
                        }
                        ring[i][0] = along( t, side * in, 0.0f );
                        ring[i][1] = along( t, side * ( in + 0.35f ), 0.12f * high );
                        ring[i][2] = along( t, side * ( in + 0.6f + bulge( 0 ) ), 0.55f * high );
                        ring[i][3] = along( t, side * ( in + 1.1f + bulge( 1 ) ), 0.9f * high );
                        ring[i][4] = along( t, side * ( in + 2.1f + bulge( 2 ) ), high );
                        ring[i][5] = along( t, side * back, high + 0.5f * bulge( 3 ) );
                        ring[i][6] = along( t, side * out, 0.0f );
                        ring[i][6].y = groundY( j, std::min( t, 0.999f ), side * out ) - 0.2f;
                    }
                    const Color tones[Points] = { slush, slush, face, face, crest, crest, crest };
                    for ( int i = 0; i < Steps; ++i )
                        for ( int k = 0; k + 1 < Points; ++k )
                        {
                            const Vector3 q[4] = { ring[i][k], ring[i + 1][k], ring[i + 1][k + 1], ring[i][k + 1] };
                            const Color   col[4] = { tones[k], tones[k], tones[k + 1], tones[k + 1] };
                            props.quadV( q, col, mats );
                        }
                    // Run into, the snow turns the car away like a rail.
                    c.m_colliders.push_back( { sj, side * ( A.m_hw + RumbleWidth + 1.4f ), 1.0f, true } );
                }
            }
        }
        if ( runwayHere )
        {
            // The runway the low planes land on (Spectacle.h): across the road from the crossing, its threshold
            // painted, lights along its edges; on the other side the approach lights on their poles, a tower beyond.
            const float s0 = runwaySide;
            auto        rw = [&]( float l, float f, float h )
            { return Vector3Add( at( A, l, h ), Vector3Scale( A.m_forward, f ) ); };
            const Color tarmac = { 74, 74, 80, 255 }, paint = { 236, 236, 232, 255 };
            for ( int k = 0; k < 12; ++k )
            {
                const float l0 = s0 * ( A.m_edge + RunwayNear + RunwayLength * static_cast<float>( k ) / 12.0f );
                const float l1 = s0 * ( A.m_edge + RunwayNear + RunwayLength * static_cast<float>( k + 1 ) / 12.0f );
                const float h = ( rowY( landRow( j ), ( l0 + l1 ) * 0.5f ) - at( A, ( l0 + l1 ) * 0.5f, 0.0f ).y ) + 0.08f;
                props.quad( rw( l0, -RunwayHalf, h ), rw( l1, -RunwayHalf, h ), rw( l1, RunwayHalf, h ),
                            rw( l0, RunwayHalf, h ), tarmac, Mat{ 0.0f, 0.15f } );
                props.quad( rw( l0 + s0 * 10.0f, -0.6f, h + 0.02f ), rw( l0 + s0 * 34.0f, -0.6f, h + 0.02f ),
                            rw( l0 + s0 * 34.0f, 0.6f, h + 0.02f ), rw( l0 + s0 * 10.0f, 0.6f, h + 0.02f ), paint );
                for ( float f : { -RunwayHalf - 0.8f, RunwayHalf + 0.8f } )
                    props.box( rw( l0, f, h + 0.25f ), Vector3{ 0.25f, 0.25f, 0.25f }, Color{ 255, 236, 180, 255 },
                               Mat{ 1.0f, 0.0f } );
                if ( k == 0 )
                    for ( float f : { -18.0f, -14.0f, -10.0f, -6.0f, 6.0f, 10.0f, 14.0f, 18.0f } )
                        props.quad( rw( l0 + s0 * 6.0f, f - 1.0f, h + 0.02f ),
                                    rw( l0 + s0 * 36.0f, f - 1.0f, h + 0.02f ),
                                    rw( l0 + s0 * 36.0f, f + 1.0f, h + 0.02f ),
                                    rw( l0 + s0 * 6.0f, f + 1.0f, h + 0.02f ), paint );
            }
            for ( int k = 0; k < 10; ++k )
            {
                const float l = -s0 * ( A.m_edge + 20.0f + 30.0f * static_cast<float>( k ) );
                const float h = ( rowY( landRow( j ), l ) - at( A, l, 0.0f ).y );
                const float top = 3.0f + 0.5f * static_cast<float>( k );
                props.cylinder( rw( l, 0.0f, h ), 0.12f, 0.1f, top, 6, Color{ 210, 120, 40, 255 } );
                props.box( rw( l, 0.0f, h + top ), Vector3{ 0.3f, 0.2f, 0.3f }, Color{ 255, 250, 230, 255 },
                           Mat{ 1.0f, 0.0f } );
                for ( float f : { -4.0f, -2.0f, 2.0f, 4.0f } )
                    props.box( rw( l, f, h + top ), Vector3{ 0.2f, 0.15f, 0.2f }, Color{ 255, 240, 200, 255 },
                               Mat{ 1.0f, 0.0f } );
            }
            const float tl = s0 * ( A.m_edge + 220.0f ), th = ( rowY( landRow( j ), tl ) - at( A, tl, 0.0f ).y );
            props.cylinder( rw( tl, 160.0f, th ), 2.4f, 2.0f, 26.0f, 10, Color{ 226, 224, 218, 255 } );
            props.cylinder( rw( tl, 160.0f, th + 26.0f ), 3.6f, 4.2f, 4.0f, 10, Color{ 60, 90, 120, 255 },
                            Mat{ 0.2f, 0.9f } );
            props.cylinder( rw( tl, 160.0f, th + 30.0f ), 4.4f, 3.0f, 1.2f, 10, Color{ 200, 200, 196, 255 } );
            obox( props, rw( s0 * ( A.m_edge + 330.0f ), 220.0f, th + 6.0f ), A.m_right, A.m_forward, 30.0f, 6.0f,
                  90.0f, Color{ 214, 216, 220, 255 } );
            for ( float side : { -1.0f, 1.0f } )
            {
                MeshBuilder sign;
                buildPlaceSign( sign, "LOW FLYING AIRCRAFT", 1, 0.32f, 1.6f );
                props.append(
                    sign, Vector3Add( at( A, side * ( A.m_edge + 2.4f ), 0.0f ), Vector3Scale( A.m_forward, -60.0f ) ),
                    A.m_heading, 1.0f );
            }
        }
        if ( bridge )
        {
            const BiomeDef &bd = bridgeBiome( seg );
            const Color     paint = bd.m_bridgeColor;
            const float     da = A.m_hw + RumbleWidth, db = B.m_hw + RumbleWidth;
            float           metres = ValleyDepth;
            const float     depth = valleyDepth( track, j, &metres ) * metres;
            const Mat       metal = { 0.0f, 0.45f };
            props.quad( at( A, -da, -1.6f ), at( B, -db, -1.6f ), at( B, db, -1.6f ), at( A, da, -1.6f ),
                        scaleColor( paint, 0.7f ) );
            // Where the bridge begins and ends (the towers and pylons stand by those).
            long b0 = j, b1 = j;
            track.generateTo( static_cast<double>( j + 420 ) * SegmentLength );
            while ( b0 > std::max( track.firstIndex(), j - 400 ) && ( track.segment( b0 - 1 ).m_flags & SEG_BRIDGE ) )
                --b0;
            while ( b1 < std::min( track.endIndex() - 2, j + 400 ) && ( track.segment( b1 + 1 ).m_flags & SEG_BRIDGE ) )
                ++b1;
            auto piers = [&]( float half, float inset, Color col )
            {
                const float h = ( depth + 2.4f ) * 0.5f;
                for ( float side : { -1.0f, 1.0f } )
                    obox( props, at( A, side * ( da - inset ), -1.6f - h ), A.m_right, A.m_forward, half, h, half,
                          col );
            };
            switch ( bd.m_bridge )
            {
            case BridgeE::VIADUCT:
                if ( j % 10 == 0 )
                {   // One tall slim pier with a hammerhead.
                    const float h = ( depth + 1.0f ) * 0.5f;
                    obox( props, at( A, 0.0f, -2.4f - h ), A.m_right, A.m_forward, 2.2f, h, 1.6f, paint );
                    obox( props, at( A, 0.0f, -2.0f ), A.m_right, A.m_forward, da, 0.4f, 1.8f,
                          scaleColor( paint, 0.9f ) );
                }
                break;
            case BridgeE::ARCH:
            {   // Stone arches of 20 m on piers, solid spandrels.
                const int   k = static_cast<int>( ( ( j % 4 ) + 4 ) % 4 );
                const float rise = 7.0f;
                auto        arch = [&]( float t ) { return -2.4f - rise * ( 1.0f - std::sin( 3.14159f * t ) ); };
                const float y0 = arch( k / 4.0f ), y1 = arch( ( k + 1 ) / 4.0f );
                for ( float side : { -1.0f, 1.0f } )
                    props.quad( at( A, side * da, -1.6f ), at( B, side * db, -1.6f ), at( B, side * db, y1 ),
                                at( A, side * da, y0 ), paint );
                props.quad( at( A, -da, y0 ), at( A, da, y0 ), at( B, db, y1 ), at( B, -db, y1 ),
                            scaleColor( paint, 0.55f ) );
                if ( k == 0 )
                {
                    const float top = -2.4f - rise, h = ( top + depth + 2.0f ) * 0.5f;
                    obox( props, at( A, 0.0f, top - h ), A.m_right, A.m_forward, da + 0.3f, h, 1.6f,
                          scaleColor( paint, 0.92f ) );
                }
                break;
            }
            case BridgeE::TRUSS:
            {   // A through truss on both sides, braced overhead.
                if ( j % 8 == 0 ) piers( 0.9f, 1.0f, scaleColor( paint, 0.8f ) );
                for ( float side : { -1.0f, 1.0f } )
                {
                    const float xa = side * ( da + 0.9f ), xb = side * ( db + 0.9f );
                    props.tube( at( A, xa, 6.5f ), at( B, xb, 6.5f ), 0.25f, 4, paint, metal );
                    props.tube( at( A, xa, 0.2f ), at( B, xb, 0.2f ), 0.22f, 4, paint, metal );
                    props.tube( at( A, xa, 0.2f ), at( A, xa, 6.5f ), 0.16f, 4, paint, metal );
                    if ( j % 2 == 0 )
                        props.tube( at( A, xa, 0.2f ), at( B, xb, 6.5f ), 0.12f, 4, paint, metal );
                    else
                        props.tube( at( A, xa, 6.5f ), at( B, xb, 0.2f ), 0.12f, 4, paint, metal );
                }
                if ( j % 2 == 0 )
                {
                    props.tube( at( A, -da - 0.9f, 6.5f ), at( A, da + 0.9f, 6.5f ), 0.14f, 4, paint, metal );
                    props.tube( at( A, -da - 0.9f, 6.5f ), at( B, db + 0.9f, 6.5f ), 0.08f, 4, paint, metal );
                }
                break;
            }
            case BridgeE::SUSPENSION:
            {   // Two towers, the main cables in a curve between them, hangers.
                const long  n = b1 - b0 + 1;
                const long  t1 = b0 + std::max( 2L, n / 5 ), t2 = b1 - std::max( 2L, n / 5 );
                const float top = 42.0f;
                auto        cable = [&]( long i )
                {
                    if ( i <= t1 )
                        return lerpf( 1.2f, top,
                                      static_cast<float>( i - b0 ) / static_cast<float>( std::max( 1L, t1 - b0 ) ) );
                    if ( i >= t2 )
                        return lerpf( top, 1.2f,
                                      static_cast<float>( i - t2 ) /
                                          static_cast<float>( std::max( 1L, b1 + 1 - t2 ) ) );
                    const float mid = 0.5f * static_cast<float>( t1 + t2 ), half = 0.5f * static_cast<float>( t2 - t1 );
                    const float u = ( static_cast<float>( i ) - mid ) / half;
                    return 2.5f + ( top - 2.5f ) * u * u;
                };
                for ( float side : { -1.0f, 1.0f } )
                {
                    const float xa = side * ( da + 1.3f ), xb = side * ( db + 1.3f );
                    props.tube( at( A, xa, cable( j ) ), at( B, xb, cable( j + 1 ) ), 0.3f, 5, paint, metal );
                    if ( cable( j ) > 2.6f )
                        props.tube( at( A, xa, 0.3f ), at( A, xa, cable( j ) ), 0.05f, 3, paint, metal );
                    props.quad( at( A, side * da, -1.6f ), at( B, side * db, -1.6f ), at( B, side * db, -3.4f ),
                                at( A, side * da, -3.4f ), scaleColor( paint, 0.75f ) );
                }
                if ( j == t1 || j == t2 )
                {
                    const float bottom = -depth - 2.0f, h = ( top + 3.0f - bottom ) * 0.5f;
                    for ( float side : { -1.0f, 1.0f } )
                        obox( props, at( A, side * ( da + 1.3f ), bottom + h ), A.m_right, A.m_forward, 1.1f, h, 1.5f,
                              paint );
                    for ( float y : { top * 0.55f, top + 1.5f } )
                        obox( props, at( A, 0.0f, y ), A.m_right, A.m_forward, da + 1.3f, 0.9f, 1.0f, paint );
                    obox( props, at( A, 0.0f, -3.0f ), A.m_right, A.m_forward, da + 1.3f, 0.9f, 1.2f,
                          scaleColor( paint, 0.85f ) );
                }
                break;
            }
            case BridgeE::CABLE_STAYED:
            {   // An A-shaped pylon every 180 m, a fan of stays to the deck edges.
                const long  n = b1 - b0 + 1, period = 36;
                const long  pylon = n < period ? ( b0 + b1 ) / 2
                                               : std::min( b1 - 4, b0 + ( ( j - b0 ) / period ) * period + period / 2 );
                const float top = 38.0f;
                const Cross P = cross( pylon );
                if ( j == pylon )
                {
                    const float bottom = -depth - 2.0f;
                    for ( float side : { -1.0f, 1.0f } )
                        props.tube( at( A, side * ( da + 2.0f ), bottom ), at( A, side * 0.7f, top ), 1.0f, 6, paint );
                    props.tube( at( A, -da - 1.4f, -2.0f ), at( A, da + 1.4f, -2.0f ), 0.8f, 6, paint );
                    props.tube( at( A, -1.0f, top - 1.0f ), at( A, 1.0f, top - 1.0f ), 0.9f, 6, paint );
                }
                const long d = std::abs( j - pylon );
                if ( d >= 2 && j % 2 == 0 )
                    for ( float side : { -1.0f, 1.0f } )
                        props.tube( at( P, side * 0.9f, top - 3.0f - 0.25f * static_cast<float>( std::min( d, 30L ) ) ),
                                    at( A, side * ( da + 0.6f ), 0.4f ), 0.07f, 3, scaleColor( paint, 1.05f ), metal );
                break;
            }
            case BridgeE::COVERED:
            {   // Plank walls and a shingled roof; stone abutments at the ends.
                const Color roof = { 70, 58, 52, 255 };
                for ( float side : { -1.0f, 1.0f } )
                {
                    const float xa = side * ( da + 0.7f ), xb = side * ( db + 0.7f );
                    props.quad( at( A, xa, 0.0f ), at( B, xb, 0.0f ), at( B, xb, 4.4f ), at( A, xa, 4.4f ), paint );
                    props.quad( at( A, xa, 4.4f ), at( B, xb, 4.4f ), at( B, 0.0f, 6.6f ), at( A, 0.0f, 6.6f ), roof );
                }
                for ( long end : { b0, b1 } )
                    if ( j == end )
                    {
                        const Cross &E = end == b0 ? A : B;
                        props.tri( at( E, -da - 0.7f, 4.4f ), at( E, da + 0.7f, 4.4f ), at( E, 0.0f, 6.6f ),
                                   scaleColor( paint, 0.85f ) );
                        const float h = ( depth + 2.0f ) * 0.5f;
                        obox( props, at( E, 0.0f, -1.6f - h ), E.m_right, E.m_forward, da + 1.0f, h, 1.4f,
                              Color{ 140, 134, 124, 255 } );
                    }
                break;
            }
            case BridgeE::CAUSEWAY:
                if ( j % 3 == 0 ) piers( 0.45f, 1.2f, scaleColor( paint, 0.85f ) );
                break;
            default:
                if ( j % 6 == 0 )
                {
                    piers( 0.75f, 1.2f, paint );
                    obox( props, at( A, 0.0f, -2.0f ), A.m_right, A.m_forward, da, 0.4f, 0.6f, paint );
                }
                break;
            }
            if ( bridgeHasRiver( bridgeBiomeId( seg ) ) )
            {
                river( A, B, j, b0, b1, bridgeBiomeId( seg ), bd.m_bridge );
            }
            else
            {
                // Over the sea: its water fills the dip.
                const float y = -depth + 1.2f;
                ground.quad( at( A, -160.0f, y ), at( B, -160.0f, y ), at( B, 160.0f, y ), at( A, 160.0f, y ),
                             A.m_sea.m_color, Mat{ sf.m_waterGlow, A.m_sea.m_gloss } );
            }
        }

        // A groomed track over the ice (Piste.h): its ribs and ruts, the banks, the flags and what stands beside it.
        if ( here.m_piste && !bridge && !tunnel )
        {
            PisteSite site;
            site.m_j = j;
            site.m_seed = seed;
            site.m_place = static_cast<int>( bridgeBiomeId( seg ) );
            site.m_kind = here.m_pisteKind;
            site.m_hwA = A.m_hw;
            site.m_hwB = B.m_hw;
            site.m_heading = A.m_heading;
            site.m_tall[0] = seg.m_flags & SEG_RAIL_L;
            site.m_tall[1] = seg.m_flags & SEG_RAIL_R;
            site.m_land[0] = A.m_terrain.m_waterLeft < 0.5f;
            site.m_land[1] = A.m_terrain.m_waterRight < 0.5f;
            site.m_flags = !( seg.m_flags & ( SEG_CHECKPOINT | SEG_START | SEG_FINISH | SEG_FORK ) );
            site.m_things = site.m_flags && xc.m_type == CrossingE::NONE;
            site.m_road = [&]( float t, float l, float h ) { return Vector3Lerp( at( A, l, h ), at( B, l, h ), t ); };
            site.m_ground = [&]( float along, float l, float lift ) { return onGround( j, 0.0f, l, along, lift ); };
            site.m_solid = [&]( float along, float l, float radius )
            { c.m_colliders.push_back( { static_cast<double>( j ) * SegmentLength + along, l, radius } ); };
            site.m_seen = [&]( float along, float l, float high )
            {
                c.m_standing.push_back( { static_cast<double>( j ) * SegmentLength + along, std::abs( l ) - A.m_edge, high,
                                          l < 0.0f ? -1 : 1, -1 } );
            };
            site.m_floor = &ground;
            site.m_props = &props;
            site.m_near = &scenery;
            site.m_far = &sceneryFar;
            bakePiste( site );
        }

        // Guard rails, or tall sound walls.
        for ( float side : { -1.0f, 1.0f } )
        {
            if ( here.m_piste ) break;   // (a bank of snow keeps the car off the water there)
            // (A noise barrier has its rail in front, whatever the place says.)
            if ( !( seg.m_flags & ( side < 0 ? SEG_RAIL_L : SEG_RAIL_R ) ) &&
                 ( !seg.motorway() || motorwayWall( track, j, side ).m_kind == SoundWallE::NONE ) )
                continue;
            const float   la = side * ( A.m_hw + RumbleWidth + 0.55f ), lb = side * ( B.m_hw + RumbleWidth + 0.55f );
            const BridgeE kind = bridge ? bridgeBiome( seg ).m_bridge : BridgeE::BEAM;
            if ( bridge && kind == BridgeE::COVERED ) continue;
            const RoadCustoms edge = roadCustoms( bridge ? bridgeBiome( seg ) : ruling( seg, 0.5f ) );
            const bool        parapet = bridge && edge.m_parapet != GuardE::NONE;
            if ( bridge && kind == BridgeE::ARCH && parapet )
                props.quad( at( A, la + side * 0.5f, -1.6f ), at( B, lb + side * 0.5f, -1.6f ), at( B, lb + side * 0.5f, 0.0f ),
                            at( A, la + side * 0.5f, 0.0f ), bridgeBiome( seg ).m_bridgeColor );
            else if ( bridge && kind == BridgeE::ARCH )
            {
                const Color stone = bridgeBiome( seg ).m_bridgeColor;
                const float lo = side * 0.5f;
                props.quad( at( A, la, 0.0f ), at( B, lb, 0.0f ), at( B, lb, 1.0f ), at( A, la, 1.0f ),
                            scaleColor( stone, 0.9f ) );
                props.quad( at( A, la, 1.0f ), at( B, lb, 1.0f ), at( B, lb + lo, 1.0f ), at( A, la + lo, 1.0f ),
                            scaleColor( stone, 1.05f ) );
                props.quad( at( A, la + lo, -1.6f ), at( B, lb + lo, -1.6f ), at( B, lb + lo, 1.0f ),
                            at( A, la + lo, 1.0f ), stone );
                continue;
            }
            if ( here.m_walls )
            {
                const Color concrete = { 172, 170, 162, 255 };
                const float lo = side * 0.3f;
                props.quad( at( A, la, 0.0f ), at( B, lb, 0.0f ), at( B, lb, 3.0f ), at( A, la, 3.0f ), concrete );
                props.quad( at( A, la, 3.0f ), at( B, lb, 3.0f ), at( B, lb + lo, 3.0f ), at( A, la + lo, 3.0f ),
                            scaleColor( concrete, 1.1f ) );
                props.quad( at( A, la + lo, 0.0f ), at( B, lb + lo, 0.0f ), at( B, lb + lo, 3.0f ),
                            at( A, la + lo, 3.0f ), scaleColor( concrete, 0.8f ) );
                if ( j % 2 == 0 )
                {
                    const Vector3 base = at( A, la - side * 0.02f, 0.0f );
                    props.box( Vector3{ base.x, base.y + 1.5f, base.z }, Vector3{ 0.06f, 1.5f, 0.06f },
                               scaleColor( concrete, 0.7f ) );
                }
                continue;
            }
            GuardE type = parapet ? edge.m_parapet : edge.m_rail;
            Color  main = parapet ? edge.m_parapetMain : edge.m_railMain, trim = parapet ? edge.m_parapetTrim : edge.m_railTrim;
            // In a tunnel the plain steel rail, on a motorway none of the old mountain road's.
            if ( tunnel || ( seg.motorway() && !guardFitsMotorway( type ) ) ) type = GuardE::NONE, main = {}, trim = {};
            EdgeRun run;
            run.m_from = at( A, la, 0.0f );
            run.m_to = at( B, lb, 0.0f );
            run.m_outA = Vector3Scale( A.m_right, side );
            run.m_outB = Vector3Scale( B.m_right, side );
            run.m_index = j;
            buildGuard( props, run, type, main, trim );
        }

        // On the sea floor: steel ribs of a glass tube over the road, rails along it, a light in every crown, a portal
        // where it begins and ends.
        {
            const bool under = ruling( seg, 0.5f ).m_underwater;
            const bool before = ruling( track.segment( j - 1 ), 0.5f ).m_underwater,
                       after = ruling( track.segment( j + 1 ), 0.5f ).m_underwater;
            if ( under )
            {
                const float radius = A.m_hw + RumbleWidth + 2.6f;
                const Color steel = { 70, 86, 96, 255 }, rail = { 110, 128, 138, 255 };
                const int   n = 10;
                auto        arc = [&]( const Cross &x, int k )
                {
                    const float th = Tau * 0.5f * static_cast<float>( k ) / static_cast<float>( n );
                    return at( x, -std::cos( th ) * radius, 0.2f + std::sin( th ) * radius * 0.82f );
                };
                if ( j % 3 == 0 )
                {
                    for ( int k = 0; k < n; ++k ) props.tube( arc( A, k ), arc( A, k + 1 ), 0.16f, 4, steel );
                    const Vector3 top = arc( A, n / 2 );
                    props.box( Vector3{ top.x, top.y - 0.25f, top.z }, Vector3{ 0.35f, 0.08f, 0.35f },
                               Color{ 200, 240, 255, 255 }, Mat{ 1.0f, 0.0f } );
                }
                for ( int k : { 1, 3, 5, 7, 9 } ) props.tube( arc( A, k ), arc( B, k ), 0.06f, 3, rail );
                // Tinted glass between the ribs, drawn see-through after everything solid.
                const Color tint = { 46, 110, 124, 255 };
                for ( int k = 0; k < n; ++k )
                    glass.quad( arc( A, k ), arc( B, k ), arc( B, k + 1 ), arc( A, k + 1 ), tint, Mat{ 0.0f, 0.9f } );
                if ( !before || !after )
                {
                    // The portal: a thick concrete ring, set in a wall up to the land above the cutting.
                    const Color  concrete = { 168, 170, 168, 255 };
                    const Cross &P = before ? B : A;
                    for ( int k = 0; k < n; ++k ) props.tube( arc( P, k ), arc( P, k + 1 ), 0.9f, 5, concrete );
                    const float top = SeaDipDepth + 1.5f, wide = radius + 7.0f;
                    auto        outerArc = [&]( int k )
                    {
                        const float th = Tau * 0.5f * static_cast<float>( k ) / static_cast<float>( n );
                        return at( P, -std::cos( th ) * wide, 0.2f + std::sin( th ) * top );
                    };
                    for ( int k = 0; k < n; ++k )
                    {
                        props.quad( arc( P, k ), outerArc( k ), outerArc( k + 1 ), arc( P, k + 1 ),
                                    scaleColor( concrete, 0.9f ) );
                        props.quad( arc( P, k + 1 ), outerArc( k + 1 ), outerArc( k ), arc( P, k ),
                                    scaleColor( concrete, 0.9f ) );
                    }
                }
            }
        }

        // The cutting down to an undersea tunnel: concrete walls hold the land back.
        {
            const float ta = A.m_seg->m_trench, tb = B.m_seg->m_trench;
            if ( ta > 0.05f || tb > 0.05f )
            {
                const Color wall = { 172, 172, 166, 255 };
                for ( float side : { -1.0f, 1.0f } )
                {
                    const float   la = side * ( A.m_edge + 2.5f ), lb = side * ( B.m_edge + 2.5f );
                    const Vector3 a0 = at( A, la, -0.5f ), a1 = at( A, la, ta + 0.7f ), b0 = at( B, lb, -0.5f ),
                                  b1 = at( B, lb, tb + 0.7f );
                    const Vector3 a2 = at( A, la + side * 0.6f, ta + 0.7f ), b2 = at( B, lb + side * 0.6f, tb + 0.7f );
                    props.quad( a0, b0, b1, a1, wall );
                    props.quad( a1, b1, b0, a0, wall );
                    props.quad( a1, b1, b2, a2, scaleColor( wall, 1.1f ) );
                    props.quad( a2, b2, b1, a1, scaleColor( wall, 1.1f ) );
                }
            }
        }

        // The port before a crossing: signs to the ferry (or the car train), the check-in, the quay wall; after the
        // crossing the far quay.
        if ( xc.m_type != CrossingE::NONE )
        {
            const bool         ferry = xc.m_type == CrossingE::FERRY, plane = xc.m_type == CrossingE::PLANE;
            const double       before = xc.m_board - sj, after = sj - xc.m_land;
            const BiomeDef    &dest = biomeDef( track.stageBiome( track.stageAt( xc.m_land ) ) );
            const CountryInfo &nation = countryInfo( here.m_country );
            const float        driver = nation.m_left ? -1.0f : 1.0f;
            for ( double at0 : { 600.0, 260.0 } )
                if ( before > at0 - SegmentLength && before <= at0 )
                {
                    MeshBuilder sign;
                    buildPlaceSign(
                        sign, std::string( ferry ? "FERRY TO " : plane ? "PLANE TO " : "CAR TRAIN TO " ) + ( dest.m_name ? dest.m_name : "" ),
                        3, 0.5f, 2.2f );
                    const float l = driver * ( A.m_edge + 3.0f );
                    props.append( sign, onGround( j, 0.0f, l, 0.0f, 0.0f ), A.m_heading, 1.0f );
                    c.m_colliders.push_back( { sj, l, 0.6f } );
                }
            const int canopy = landmarkByName( "TERMINAL_CANOPY" );
            if ( !plane && canopy >= 0 && before > 180.0 - SegmentLength && before <= 180.0 )
                props.append( models.prop( PropKindE::LANDMARK, static_cast<uint64_t>( canopy ) ), onGround( j, 0.0f, 0.0f, 0.0f, 0.0f ),
                              A.m_heading, 1.0f );
            if ( ferry && before > 0.0 && before <= SegmentLength )
                ground.quad( at( B, -1500.0f, -6.0f ), at( B, 1500.0f, -6.0f ), at( B, 1500.0f, 0.0f ),
                             at( B, -1500.0f, 0.0f ), Color{ 150, 150, 146, 255 } );
            if ( ferry && after >= 0.0 && after < SegmentLength )
                ground.quad( at( A, -1500.0f, -6.0f ), at( A, 1500.0f, -6.0f ), at( A, 1500.0f, 0.0f ),
                             at( A, -1500.0f, 0.0f ), Color{ 150, 150, 146, 255 } );
        }

        // The country's road customs: its speed limit after the place sign and before a speed camera, the camera, a
        // toll plaza across the road.
        {
            const int          stage = track.stageAt( static_cast<double>( j ) * SegmentLength );
            const long         stageSegs = track.stageSegments( stage ), local = j - track.stageSegment( stage );
            const BiomeDef    &place = biomeDef( track.stageBiome( stage ) );
            const RoadCustoms &roads = roadCustoms( place );
            const float        driver = countryInfo( place.m_country ).m_left ? -1.0f : 1.0f;
            double             cs = 0.0, ts = 0.0;
            int                limit = 0;
            bool               mph = false;
            const bool         camera = local < stageSegs / 2 && stageCamera( track, stage, cs, limit, mph );
            const bool         sign = ( local == limitSignSegment( track, stage ) && place.m_country && !place.m_underwater && !place.m_piste && !tunnel && !bridge &&
                                        xc.m_type == CrossingE::NONE ) ||
                                      ( camera && j == static_cast<long>( ( cs - LimitAt ) / SegmentLength ) );
            if ( sign )
            {
                MeshBuilder m;
                buildSpeedSign( m,
                                camera && j == static_cast<long>( ( cs - LimitAt ) / SegmentLength )
                                    ? limit
                                    : speedLimit( seg, roads.m_mph ),
                                roads.m_board );
                const float l = driver * ( A.m_edge + 1.6f );
                props.append( m, onGround( j, 0.0f, l, 0.0f, 0.0f ), A.m_heading, 1.0f );
                c.m_colliders.push_back( { sj, l, 0.3f } );
            }
            if ( camera && j == static_cast<long>( cs / SegmentLength ) )
            {
                const float l = driver * ( A.m_edge + 1.8f );
                props.append( models.m_camera, onGround( j, 0.0f, l, 0.0f, 0.0f ), A.m_heading, 1.0f );
                c.m_colliders.push_back( { sj, l, 0.4f } );
            }
            if ( local < stageSegs / 2 && stageToll( track, stage, ts ) &&
                 j == static_cast<long>( ts / SegmentLength ) )
            {
                // A canopy over the road, booths on islands between the lanes, their barriers up.
                const Color   white = { 236, 236, 230, 255 }, stripe = { 30, 90, 170, 255 },
                              concrete = { 176, 174, 166, 255 };
                const Vector3 mid = at( A, 0.0f, 0.0f );
                obox( props, Vector3{ mid.x, mid.y + 5.8f, mid.z }, A.m_right, A.m_forward, A.m_hw + 3.0f, 0.3f, 6.0f,
                      white );
                obox( props, Vector3{ mid.x, mid.y + 6.15f, mid.z }, A.m_right, A.m_forward, A.m_hw + 3.05f, 0.06f,
                      6.05f, stripe );
                // The lane lines, each with whether a lane lies right of it; two carriageways share the island between
                // them, as wide as the strip.
                struct Booth
                {
                    float m_x, m_half;
                    bool  m_arm;
                };
                std::vector<Booth> booths;
                if ( seg.divided() )
                {
                    booths.push_back( { 0.0f, seg.m_medianHalf + 0.45f, false } );
                    for ( int k = 1; k <= lanes / 2; ++k )
                    {
                        const float x = seg.m_medianHalf + static_cast<float>( k ) * seg.laneWidth();
                        booths.push_back( { -x, 0.45f, true } );
                        booths.push_back( { x, 0.45f, k < lanes / 2 } );
                    }
                }
                else
                    for ( int k = 0; k <= lanes; ++k )
                        booths.push_back( { -A.m_hw + 2.0f * A.m_hw * static_cast<float>( k ) / static_cast<float>( lanes ),
                                            0.45f, k < lanes } );
                for ( const Booth &booth : booths )
                {
                    const float   x = booth.m_x;
                    const Vector3 p = at( A, x, 0.0f );
                    obox( props, Vector3{ p.x, p.y + 0.12f, p.z }, A.m_right, A.m_forward, booth.m_half, 0.12f, 4.5f,
                          concrete );
                    obox( props, Vector3{ p.x, p.y + 1.35f, p.z }, A.m_right, A.m_forward, 0.36f, 1.15f, 1.1f, white );
                    obox( props, Vector3{ p.x, p.y + 3.6f, p.z + 0.0f }, A.m_right, A.m_forward, 0.1f, 2.2f, 0.1f,
                          Color{ 150, 150, 156, 255 } );
                    if ( booth.m_arm )
                        props.tube( at( A, x + 0.4f, 1.1f ), at( A, x + 0.7f, 3.4f ), 0.05f, 4,
                                    Color{ 220, 40, 40, 255 } );
                    c.m_colliders.push_back( { sj, x, 0.5f } );
                }
                MeshBuilder board;
                buildPlaceSign( board, "TOLL", 3, 0.7f, 4.2f, false );
                props.append( board, Vector3{ mid.x - A.m_forward.x * 6.1f, mid.y, mid.z - A.m_forward.z * 6.1f },
                              A.m_heading, 1.0f );
            }
        }

        // A festival: strings of flags, lanterns or lights across the road, little lamps along it, stalls, tents and
        // Christmas trees beside it. Not at a fork, from the first of its signs on (most stages end in one: not along
        // the whole stage).
        const bool forkNear = fork.m_exists && u > -800.0 && u < ForkMedian + ForkPeel;
        const int  fest = tunnel || bridge || forkNear || xc.m_type != CrossingE::NONE || seg.motorway() ||
                                  biomeDef( track.stageBiome( seg.m_stage ) ).m_park != ParkE::NONE
                             ? -1
                             : festivalAt( static_cast<BiomeE>( seg.m_blend < 0.5f ? seg.m_biome : seg.m_biomeTo ),
                                           m_seasons.dateAt( sj ) );
        if ( fest >= 0 )
        {
            const Festival           &f = festivals()[static_cast<size_t>( fest )];
            const std::vector<Color> &string = !f.m_lanterns.empty()  ? f.m_lanterns
                                               : !f.m_bunting.empty() ? f.m_bunting
                                                                      : f.m_lights;
            // In a town the curtains of lights take the place of the strings, where there are any.
            const bool town = pavementAt( track, models, seed, j, -1.0f ).m_width > 0.0f ||
                              pavementAt( track, models, seed, j, 1.0f ).m_width > 0.0f;
            const bool curtains = town && !f.m_garlands.empty();
            // Out in the country only the villages dress up.
            const BiomeDef &host = biomeDef( static_cast<BiomeE>( seg.m_blend < 0.5f ? seg.m_biome : seg.m_biomeTo ) );
            const bool      lived = town || townPlace( host ) || ( placeHasHouses( host ) && inVillage( seed, j ) );
            // Not where they would hang before a traffic light or the stage's signs.
            const long local = j - track.stageSegment( track.stageAt( sj ) );
            bool       lights = false;
            for ( long d = -2; d <= 2; ++d )
                for ( float side : { -1.0f, 1.0f } )
                    lights = lights || pavementAt( track, models, seed, j + d, side ).m_crossing;
            if ( curtains && j % 4 == 0 && local > 12 && !lights &&
                 festive.garland(
                     f, scenery, [&]( float x, float y ) { return at( A, x, y ); }, A.m_edge + 0.35f ) )
                for ( float side : { -1.0f, 1.0f } ) c.m_colliders.push_back( { sj, side * ( A.m_edge + 0.35f ), 0.2f } );
            // A town's large piece.
            for ( float side : { -1.0f, 1.0f } )
            {
                const float pave = pavementAt( track, models, seed, j, side ).m_width;
                if ( f.m_centre.m_shape.empty() || !centreAt( j, side ) || !town ) continue;
                if ( f.m_centre.m_shape == "ARCH" )
                {
                    if ( lights ) continue;
                    festive.arch( f, scenery, [&]( float x, float y ) { return at( A, x, y ); }, A.m_edge + 0.5f );
                    for ( float s2 : { -1.0f, 1.0f } ) c.m_colliders.push_back( { sj, s2 * ( A.m_edge + 0.5f ), 0.25f } );
                    continue;
                }
                const float   l = side * ( A.m_edge + std::max( pave, 1.0f ) + 1.0f );
                const Vector3 foot = onGround( j, 0.0f, l, 0.0f, 0.0f );
                const float   radius = festive.centre( f, scenery, foot, Vector3Scale( A.m_right, side ) );
                if ( radius > 0.0f ) c.m_colliders.push_back( { sj, l + side * radius, radius } );
            }
            if ( lived && !string.empty() && !curtains && j % 14 == 0 )
            {
                const float w = A.m_edge + 1.5f;
                for ( float side : { -1.0f, 1.0f } )
                    props.cylinder( at( A, side * w, 0.0f ), 0.09f, 0.07f, 7.0f, 5, Color{ 92, 92, 98, 255 } );
                const int n = 26;
                Vector3   last = at( A, -w, 6.8f );
                for ( int k = 1; k <= n; ++k )
                {
                    const float   x = -w + 2.0f * w * static_cast<float>( k ) / static_cast<float>( n ), t = x / w;
                    const Vector3 p = at( A, x, 6.8f - 1.5f * ( 1.0f - t * t ) );
                    const Color   col = string[static_cast<size_t>( k ) % string.size()];
                    props.tube( last, p, 0.025f, 3, Color{ 40, 40, 44, 255 } );
                    if ( !f.m_lanterns.empty() )
                        props.blob( Vector3{ p.x, p.y - 0.5f, p.z }, Vector3{ 0.28f, 0.36f, 0.28f }, col,
                                    static_cast<unsigned>( k ), 0.0f, Mat{ 0.8f, 0.0f } );
                    else if ( !f.m_bunting.empty() )
                        props.tri(
                            last, p,
                            Vector3{ ( p.x + last.x ) * 0.5f, ( p.y + last.y ) * 0.5f - 0.6f, ( p.z + last.z ) * 0.5f },
                            col );
                    else
                        props.blob( Vector3{ p.x, p.y - 0.12f, p.z }, Vector3{ 0.08f, 0.08f, 0.08f }, col,
                                    static_cast<unsigned>( k ), 0.0f, Mat{ 1.0f, 0.0f } );
                    last = p;
                }
            }
            if ( lived && !f.m_lamps.empty() && j % 2 == 0 )
                for ( float side : { -1.0f, 1.0f } )
                    props.blob( at( A, side * ( A.m_edge + 0.4f ), 0.12f ), Vector3{ 0.13f, 0.1f, 0.13f }, f.m_lamps[0],
                                static_cast<unsigned>( j ), 0.0f, Mat{ 1.0f, 0.0f } );
            // Beside the road, facing it, on alternate sides.
            auto beside =
                [&]( const char *shape, const std::vector<Color> &paint, long every, float away, float radius )
            {
                const int v = landmarkByName( shape );
                if ( !lived || v < 0 || j % every != 0 ) return;
                const float side = ( j / every ) % 2 ? 1.0f : -1.0f;
                // In a town only a stall has room, against the houses on a wide enough pavement.
                const float pave = pavementAt( track, models, seed, j, side ).m_width;
                if ( pave > 0.0f && ( radius > 2.5f || pave < 3.6f || std::strcmp( shape, "MARKET_STALL" ) != 0 ) ) return;
                const float l = side * ( A.m_edge + ( pave > 0.0f ? pave - 1.2f : away ) );
                const Color keys[3] = { paint.size() > 0 ? paint[0] : Color{ 176, 32, 32, 255 },
                                        paint.size() > 1 ? paint[1] : Color{ 242, 238, 228, 255 },
                                        !f.m_lights.empty() ? f.m_lights[0] : Color{ 255, 224, 160, 255 } };
                const float h = rowY( landRow( j ), l ) - at( A, l, 0.0f ).y;   // on the ground as drawn
                SeasonLook  snow = A.m_season;
                snow.m_autumn = snow.m_bare = snow.m_spring = 0.0f;
                props.append( models.prop( PropKindE::LANDMARK, static_cast<uint64_t>( v ) ), at( A, l, h ),
                              A.m_heading + ( side > 0.0f ? 0.0f : Tau * 0.5f ), 1.0f, 1.0f, keys, &snow );
                c.m_colliders.push_back( { sj, l, pave > 0.0f ? 1.1f : radius } );
            };
            if ( !f.m_stalls.empty() ) beside( "MARKET_STALL", f.m_stalls, 7, 5.0f, 2.0f );
            if ( !f.m_tents.empty() ) beside( "BEER_TENT", f.m_tents, 31, 16.0f, 8.0f );
            if ( f.m_trees ) beside( "CHRISTMAS_TREE", {}, 23, 9.0f, 1.5f );
        }

        // The fork: a barrier between the carriageways, a cushion at its nose, the gantry with both places; after it
        // the other carriageway turns away into the fields.
        if ( fork.m_exists )
        {
            const Color concrete = here.m_piste ? Color{ 196, 210, 232, 255 } : Color{ 196, 194, 186, 255 };
            if ( ( seg.m_flags & SEG_MEDIAN ) && here.m_piste )
            {
                // Where the two ways part, a ridge of snow with a black flag now and then.
                const Vector3 mid = Vector3Lerp( at( A, 0.0f, 0.0f ), at( B, 0.0f, 0.0f ), 0.5f );
                props.blob( Vector3{ mid.x, mid.y, mid.z }, Vector3{ 0.5f, 0.5f, 3.2f }, concrete, static_cast<unsigned>( j ),
                            0.25f );
                if ( j % 3 == 0 || u < SegmentLength )
                {
                    const Vector3 top{ mid.x, mid.y + 1.9f, mid.z };
                    props.tube( mid, top, 0.04f, 4, Color{ 168, 138, 80, 255 } );
                    props.blob( top, Vector3{ 0.22f, 0.16f, 0.22f }, Color{ 28, 28, 34, 255 }, 1, 0.0f );
                }
            }
            else if ( seg.m_flags & SEG_MEDIAN )
            {
                // (From one cross-section to the next, so that it follows the road up and down without steps.)
                const Vector3 a0 = at( A, 0.0f, 0.0f );
                for ( float side : { -1.0f, 1.0f } )
                    props.quad( at( A, side * 0.28f, 0.0f ), at( B, side * 0.28f, 0.0f ), at( B, side * 0.28f, 0.84f ),
                                at( A, side * 0.28f, 0.84f ), scaleColor( concrete, 0.9f ) );
                props.quad( at( A, -0.28f, 0.84f ), at( B, -0.28f, 0.84f ), at( B, 0.28f, 0.84f ), at( A, 0.28f, 0.84f ),
                            scaleColor( concrete, 1.05f ) );
                if ( u < SegmentLength )
                    props.quad( at( A, -0.28f, 0.0f ), at( A, 0.28f, 0.0f ), at( A, 0.28f, 0.84f ), at( A, -0.28f, 0.84f ), concrete );
                if ( u < SegmentLength )
                {
                    const Color   yellow = { 250, 200, 30, 255 }, black = { 24, 24, 26, 255 };
                    const Vector3 nose = Vector3Add( a0, Vector3Scale( A.m_forward, 1.6f ) );
                    obox( props, Vector3{ nose.x, nose.y + 0.6f, nose.z }, A.m_right, A.m_forward, 0.7f, 0.6f, 1.6f,
                          yellow );
                    for ( int k = 0; k < 3; ++k )
                        obox( props,
                              Vector3{ a0.x - A.m_forward.x * 0.02f, a0.y + 0.3f + 0.4f * k,
                                       a0.z - A.m_forward.z * 0.02f },
                              A.m_right, A.m_forward, 0.72f, 0.08f, 0.05f, black );
                }
            }
            if ( ( u >= -285.0 && u < -285.0 + SegmentLength ) || ( u >= -780.0 && u < -780.0 + SegmentLength ) )
            {
                std::string left, right;
                forkNames( fork.m_left, fork.m_right, track.stageBiome( seg.m_stage ), left, right );
                MeshBuilder sign;
                if ( here.m_piste )
                {
                    // A board at either side of the track, each with the place that way.
                    for ( float side : { -1.0f, 1.0f } )
                    {
                        MeshBuilder board;
                        buildPlaceSign( board, side < 0.0f ? left : right, 0, 0.42f, 1.4f );
                        props.append( board, onGround( j, 0.0f, side * ( A.m_edge + 1.5f ), 0.0f, 0.0f ), A.m_heading, 1.0f );
                    }
                }
                else
                {
                    buildForkSign( sign, left, right, A.m_hw );
                    props.append( sign, onGround( j, 0.0f, 0.0f, 0.0f, 0.0f ), A.m_heading, 1.0f );
                }
            }
            if ( peeling )
            {
                // The other carriageway, a little above the land, its kerbs along it.
                const double ua = u, ub = u + SegmentLength;
                const float  xa = branchX( ua ), xb = branchX( ub );
                const Color  kerb = j % 2 == 0 ? sf.m_rumbleA : sf.m_rumbleB;
                const float  lift = 0.04f;
                auto         strip = [&]( float a0, float a1, float b0, float b1, Color col )
                { ground.quad( at( A, a0, lift ), at( A, a1, lift ), at( B, b1, lift ), at( B, b0, lift ), col ); };
                strip( xa - carriage, xa + carriage, xb - carriage, xb + carriage, band ? sf.m_road : sf.m_roadAlt );
                strip( xa - carriage - RumbleWidth, xa - carriage, xb - carriage - RumbleWidth, xb - carriage, kerb );
                strip( xa + carriage, xa + carriage + RumbleWidth, xb + carriage, xb + carriage + RumbleWidth, kerb );
                if ( band ) strip( xa - 0.08f, xa + 0.08f, xb - 0.08f, xb + 0.08f, sf.m_line );
            }
        }

        // What stands between two carriageways (Median.h): not through a crossing or a toll plaza's middle island.
        if ( seg.m_median != MedianE::NONE )
        {
            const float driver = countryInfo( here.m_country ).m_left ? -1.0f : 1.0f;
            // (The zebra lies on the last half of the segment before its cross street.)
            auto crossed = [&]( long q )
            {
                return pavementAt( track, models, seed, q, driver ).m_crossing ||
                       pavementAt( track, models, seed, q + 1, driver ).m_crossing;
            };
            auto stands = [&]( long q )
            {
                const Segment &there = track.segment( q );
                double         ts = 0.0;
                if ( there.m_median == MedianE::NONE || crossed( q ) ) return false;
                if ( !stageToll( track, there.m_stage, ts ) ) return true;
                const long booth = static_cast<long>( ts / SegmentLength );
                return q != booth && q != booth - 1;
            };
            MedianSite site;
            site.m_j = j;
            site.m_seed = seed;
            site.m_kind = medianShown( seg.m_median, tunnel || bridge || seg.m_gallery != 0 );
            site.m_half = seg.m_medianHalf;
            site.m_open = !stands( j );
            site.m_begins = !stands( j - 1 );
            site.m_ends = !stands( j + 1 );
            const long every = gantryEvery( track, j );
            site.m_trees = every == 0 || std::abs( j % every - every / 3 ) > 6;
            site.m_snow = A.m_season.m_winter > 0.4f || landRow( j ).m_snowCover > 0.5f;
            const RoadCustoms &custom = roadCustoms( here );
            for ( int k = 0; k < 2; ++k )
            {
                const Color stone = k == 0 ? Color{ 184, 180, 172, 255 } : Color{ 204, 200, 192, 255 };
                site.m_kerb[( j + k ) % 2] = !custom.m_kerbs ? stone : k == 0 ? custom.m_kerbA : custom.m_kerbB;
            }
            site.m_season = A.m_season;
            site.m_month = monthOf( m_seasons.dateAt( sj ) );
            site.m_place = &here;
            site.m_at = [&]( float t, float l, float h ) { return Vector3Lerp( at( A, l, h ), at( B, l, h ), t ); };
            bakeMedian( site, models, props, scenery, sceneryFar );
        }

        // What stands beside and over a motorway (Motorway.h).
        if ( seg.motorway() )
        {
            MotorwaySite site;
            site.m_track = &track;
            site.m_j = j;
            site.m_green = greenSigns( here.m_country );
            site.m_snow = A.m_season.m_winter > 0.4f || landRow( j ).m_snowCover > 0.5f;
            site.m_models = &models;
            site.m_at = [&]( float t, float l, float h ) { return Vector3Lerp( at( A, l, h ), at( B, l, h ), t ); };
            site.m_ground = [&]( float t, float l, float along ) { return onGround( j, t, l, along, 0.0f ).y; };
            site.m_road = &ground;
            site.m_props = &props;
            site.m_glass = &glass;
            site.m_decals = &decals;
            site.m_solid = [&]( double s, float x, float r ) { c.m_colliders.push_back( { s, x, r, true } ); };
            bakeMotorway( site );
        }

        // A national park (Park.h): its gate where the stage begins, a lay-by with a view now and then.
        const long gateAt = gateOf( j );
        ParkView   view;
        const bool viewHere = parkViewAt( track, j, view );
        if ( j == gateAt || viewHere )
        {
            const BiomeDef &park = biomeDef( track.stageBiome( seg.m_stage ) );
            const ParkStyle style = parkStyle( countryInfo( park.m_country ).m_fleet );
            auto            stand = [&]( const char *name, long jj, float t, float l, float yaw, const Color *keys )
            {
                const int variant = models.shapeVariant( name );
                if ( variant < 0 ) return;
                props.append( models.prop( PropKindE::LANDMARK, static_cast<uint64_t>( variant ) ),
                              onGround( jj, t, l, 0.0f, 0.0f ), yaw, 1.0f, 1.0f, keys );
            };
            // (A shape's +x faces the road.)
            auto facing = [&]( long jj, float s )
            { return landRow( jj ).m_cross.m_heading + ( s < 0.0f ? Tau * 0.5f : 0.0f ); };
            if ( j == gateAt )
            {
                const float span = A.m_edge + 1.9f;
                for ( float s : { -1.0f, 1.0f } )
                {
                    stand( style.m_pillar, j, 0.0f, s * span, facing( j, s ), nullptr );
                    c.m_colliders.push_back( { static_cast<double>( j ) * SegmentLength, s * span, 0.8f } );
                }
                MeshBuilder gate;
                buildParkGate( gate, park, style, span );
                props.appendBasis( gate, Vector3Negate( A.m_right ), Vector3{ 0, 1, 0 }, A.m_forward, at( A, 0.0f, 0.0f ) );
                // The kiosk and the ranger, on the driver's side just before.
                const float s = countryInfo( park.m_country ).m_left ? -1.0f : 1.0f;
                const float kiosk = s * ( A.m_edge + 6.0f );
                stand( style.m_kiosk, j - 2, 0.0f, kiosk, facing( j - 2, s ), nullptr );
                stand( style.m_ranger, j - 3, 0.3f, s * ( A.m_edge + 3.4f ), facing( j - 3, s ), nullptr );
                c.m_colliders.push_back( { static_cast<double>( j - 2 ) * SegmentLength, kiosk, 1.8f } );
            }
            if ( viewHere )
            {
                const float s = static_cast<float>( view.m_side );
                const long  k = j - view.m_from;
                const float edge = A.m_hw + RumbleWidth + ShoulderWidth, edgeB = B.m_hw + RumbleWidth + ShoulderWidth;
                // The paved bay beyond the shoulder, narrowing at its ends.
                auto depth = [&]( long b )
                { return ( b <= 0 || b >= ParkViewSegs ? 0.15f : b == 1 || b == ParkViewSegs - 1 ? 0.8f : 1.0f ) * ( ParkViewDepth + 1.0f ); };
                for ( int strip = 0; strip < 4; ++strip )
                {
                    const float   u0 = static_cast<float>( strip ) * 0.25f, u1 = u0 + 0.25f;
                    const float   a0 = s * ( edge + depth( k ) * u0 ), a1 = s * ( edge + depth( k ) * u1 ),
                                  b0 = s * ( edgeB + depth( k + 1 ) * u0 ), b1 = s * ( edgeB + depth( k + 1 ) * u1 );
                    const Vector3 n0 = onGround( j, 0.0f, a0, 0.0f, 0.08f ), n1 = onGround( j, 0.0f, a1, 0.0f, 0.08f ),
                                  m0 = onGround( j, 1.0f, b0, 0.0f, 0.08f ), m1 = onGround( j, 1.0f, b1, 0.0f, 0.08f );
                    const Color   gravel = scaleColor( Color{ 172, 158, 134, 255 }, k % 2 ? 1.0f : 0.96f );
                    if ( s > 0.0f )
                        props.quad( n0, n1, m1, m0, gravel );
                    else
                        props.quad( n1, n0, m0, m1, gravel );
                }
                if ( k == ParkViewSegs / 2 )
                {
                    const long  from = view.m_from;
                    const float yaw = facing( j, s );
                    static const char *const furniture[3] = { "PARK_VIEW_RAIL", "PARK_VIEW_WALL", "PARK_VIEW_SCOPE" };
                    stand( furniture[view.m_hash % 3], j, 0.0f, s * ( edge + 10.5f ), yaw, nullptr );
                    stand( "PARK_VISITORS", from + 1, 0.0f, s * ( edge + 10.5f ), yaw, nullptr );
                    // One to three visitors' cars, noses to the view.
                    static const char *const africa[3] = { "PARK_VAN", "PARK_PICKUP", "DRIVE_SAFARI" };
                    static const char *const other[4] = { "PARK_ESTATE", "PARK_CAMPER", "PARK_PICKUP", "PARK_ESTATE" };
                    static const Color       paints[6] = { { 232, 232, 226, 255 }, { 176, 44, 36, 255 }, { 48, 92, 150, 255 },
                                                           { 150, 154, 158, 255 }, { 60, 110, 80, 255 }, { 206, 178, 120, 255 } };
                    const bool  safari = countryInfo( park.m_country ).m_fleet == FleetE::AFRICA;
                    const int   cars = 1 + static_cast<int>( ( view.m_hash >> 12 ) % 3 );
                    for ( int q = 0; q < cars; ++q )
                    {
                        const uint64_t h = hash64( view.m_hash + 31 * static_cast<uint64_t>( q ) );
                        const Color    keys[3] = { paints[h % 6], paints[0], Color{ 255, 226, 160, 255 } };
                        const long     jj = from + 3 + q;
                        const float    l = s * ( edge + 7.6f );
                        stand( safari ? africa[( h >> 8 ) % 3] : other[( h >> 8 ) % 4], jj, 0.3f, l,
                               landRow( jj ).m_cross.m_heading + s * Tau * 0.25f, keys );
                        c.m_colliders.push_back( { ( static_cast<double>( jj ) + 0.3 ) * SegmentLength, l, 1.6f } );
                    }
                }
            }
        }
        // Whether the gate or a lay-by keeps this side of the segment free of what is scattered.
        auto parkClear = [&]( float s, float dist )
        {
            if ( gateAt >= 0 && std::abs( j - gateAt ) <= 4 && dist < 14.0f ) return true;
            ParkView near;
            for ( long d : { -3L, 0L, 3L } )
                if ( parkViewAt( track, j + d, near ) && static_cast<float>( near.m_side ) == s && dist < 30.0f ) return true;
            return false;
        };

        // Furniture and props, per side.
        for ( float side : { -1.0f, 1.0f } )
        {
            const uint64_t     sideKey = side < 0 ? 0x1111ull : 0x2222ull;
            const BiomeDef    &rule = ruling( seg, hashFloat( seed ^ sideKey, static_cast<uint64_t>( j ) ) );
            const bool         railed = seg.m_flags & ( side < 0 ? SEG_RAIL_L : SEG_RAIL_R );
            const CountryInfo &signs = countryInfo( rule.m_country );

            // Where people may walk: a town's pavement, else the verge of a country road where people walk along it.
            {
                const int si = side < 0.0f ? 0 : 1;
                Walkway   w;
                w.m_seg = j;
                w.m_side = side < 0.0f ? -1 : 1;
                const float paveW = landRow( j ).m_pave[si];
                // (Nobody strolls or cycles along the road of a national park, or along a motorway.)
                if ( paveW > 0.0f && rule.m_park == ParkE::NONE )
                {
                    // On a waterfront the walk keeps to the road's side of the benches and trees.
                    const float walk = landRow( j ).m_frontSeg[si] ? std::max( 1.5f, paveW - 2.6f ) : paveW;
                    const float lA = side * ( A.m_edge + walk * 0.5f ), lB = side * ( B.m_edge + walk * 0.5f );
                    w.m_kind = WalkwayE::PAVEMENT;
                    w.m_x0 = side * A.m_edge;
                    w.m_x1 = side * B.m_edge;
                    w.m_width = walk;
                    w.m_lift0 = slabY( landRow( j ), lA ) - at( A, lA, 0.0f ).y;
                    w.m_lift1 = slabY( landRow( j + 1 ), lB ) - at( B, lB, 0.0f ).y;
                    w.m_busy = static_cast<uint8_t>( clampf( rule.m_traffic / 1.6f, 0.0f, 1.0f ) * 255.0f );
                    c.m_walkways.push_back( w );
                }
                else if ( rule.m_country && !rule.m_piste && rule.m_park == ParkE::NONE && !seg.motorway() && !railed && !tunnel && !bridge && seg.m_gallery == 0 &&
                          !( seg.m_flags & SEG_FORK ) && seg.m_lanes <= 3 && seg.m_runway == 0.0f &&
                          ( side < 0.0f ? seg.m_reachL : seg.m_reachR ) <= 0.0f &&
                          ( side < 0.0f ? A.m_terrain.m_waterLeft : A.m_terrain.m_waterRight ) < 0.5f &&
                          roadWalkers( signs.m_fleet ) > 0.0f &&
                          pavementAt( track, models, seed, j, side ).m_width <= 0.0f )
                {
                    const float l0 = side * ( A.m_hw + 1.5f ), l1 = side * ( B.m_hw + 1.5f );
                    w.m_kind = WalkwayE::VERGE;
                    w.m_x0 = l0;
                    w.m_x1 = l1;
                    w.m_width = 1.2f;
                    w.m_lift0 = onGround( j, 0.0f, l0, 0.0f, 0.0f ).y - at( A, l0, 0.0f ).y;
                    w.m_lift1 = onGround( j, 1.0f, l1, 0.0f, 0.0f ).y - at( B, l1, 0.0f ).y;
                    w.m_busy = static_cast<uint8_t>( roadWalkers( signs.m_fleet ) * 255.0f );
                    if ( std::abs( w.m_lift0 ) < 0.9f && std::abs( w.m_lift1 ) < 0.9f ) c.m_walkways.push_back( w );
                }
            }

            // The place's name at the start of its stage, a border post where the country changes.
            const long stage = track.stageAt( static_cast<double>( j ) * SegmentLength ),
                       local = j - track.stageSegment( static_cast<int>( stage ) );
            if ( local >= 3 && local <= 7 && !tunnel && !bridge )
            {
                const BiomeDef    &place = biomeDef( track.stageBiome( static_cast<int>( stage ) ) );
                const CountryInfo &nation = countryInfo( place.m_country );
                const float        driver = nation.m_left ? -1.0f : 1.0f;
                const BiomeDef    *last =
                    stage > 0 ? &biomeDef( track.stageBiome( static_cast<int>( stage - 1 ) ) ) : nullptr;
                const char *before = last ? shownCountry( *last ) : nullptr;
                // (No border posts on the ice: the continent belongs to nobody.)
                const bool  border = !place.m_piste && !( last && last->m_piste ) && shownCountry( place ) && before &&
                                    std::strcmp( place.m_country, before ) != 0;
                // A state or province line inside a country: its name on a board.
                const bool regionBorder = !border && !place.m_piste && place.m_region && last &&
                                          ( !last->m_region || std::strcmp( place.m_region, last->m_region ) != 0 );
                if ( regionBorder && local == 5 && side == driver )
                {
                    MeshBuilder sign;
                    buildPlaceSign( sign, place.m_region, 4, 0.5f, 2.0f );
                    props.append( sign, onGround( j, 0.0f, side * ( A.m_edge + 3.0f ), 0.0f, 0.0f ), A.m_heading, 1.0f );
                    c.m_colliders.push_back(
                        { static_cast<double>( j ) * SegmentLength, side * ( A.m_edge + 3.0f ), 0.6f } );
                }
                if ( local == 7 && side == driver && place.m_name )
                {
                    MeshBuilder sign;
                    buildPlaceSign( sign, place.m_name, nation.m_townSign, 0.42f, 1.4f, true,
                                    scriptName( track.stageBiome( static_cast<int>( stage ) ) ) );
                    const float l = side * ( A.m_edge + 2.4f );
                    props.append( sign, onGround( j, 0.0f, l, 0.0f, 0.0f ), A.m_heading, 1.0f );
                    c.m_colliders.push_back( { static_cast<double>( j ) * SegmentLength, l, 0.6f } );
                }
                if ( border && local == 3 && side == driver )
                {
                    const float l = side * ( A.m_edge + 2.0f );
                    props.append( models.m_borderPost, onGround( j, 0.0f, l, 0.0f, 0.0f ), A.m_heading + ( side < 0 ? Tau * 0.5f : 0.0f ),
                                  1.0f );
                    c.m_colliders.push_back( { static_cast<double>( j ) * SegmentLength, l, 1.4f } );
                }
                if ( border && local == 5 )
                {
                    // The new country's flag and name on the driver's side, the old country's flag across the road.
                    const int   flag = countryIndex( side == driver ? place.m_country : before );
                    const float l = side * ( A.m_edge + 6.0f );
                    if ( flag >= 0 )
                        props.append( models.m_flags[static_cast<size_t>( flag )], onGround( j, 0.0f, l, 0.0f, 0.0f ), A.m_heading,
                                      1.0f );
                    if ( side == driver )
                    {
                        MeshBuilder sign;
                        buildPlaceSign( sign, place.m_country, 3, 0.6f, 2.4f );
                        props.append( sign, onGround( j, 0.0f, side * ( A.m_edge + 3.0f ), 0.0f, 0.0f ), A.m_heading, 1.0f );
                        c.m_colliders.push_back(
                            { static_cast<double>( j ) * SegmentLength, side * ( A.m_edge + 3.0f ), 0.6f } );
                    }
                }
            }

            // The hairpins of a famous pass are numbered on the outside, counting down to the top, where its name and
            // height stand.
            if ( seg.m_hairpin > 0 && side * track.segment( j + 4 ).m_curve < 0.0f )
            {
                MeshBuilder sign;
                buildPlaceSign( sign,
                                ( rule.m_hairpinWord ? std::string( rule.m_hairpinWord ) + " " : std::string() ) +
                                    std::to_string( seg.m_hairpin ),
                                0, 0.42f, 1.2f );
                const float l = side * ( A.m_edge + 1.8f );
                props.append( sign, onGround( j, 0.0f, l, 0.0f, 0.0f ), A.m_heading, 1.0f );
                c.m_colliders.push_back( { static_cast<double>( j ) * SegmentLength, l, 0.5f } );
            }
            if ( ( seg.m_flags & SEG_SUMMIT ) && rule.m_summit && side == ( signs.m_left ? -1.0f : 1.0f ) )
            {
                MeshBuilder sign;
                buildPlaceSign( sign,
                                std::string( rule.m_summit ) + "  " + std::to_string( rule.m_summitHeight ) + " M",
                                signs.m_townSign, 0.5f, 1.8f );
                const float l = side * ( A.m_edge + 2.6f );
                props.append( sign, onGround( j, 0.0f, l, 0.0f, 0.0f ), A.m_heading, 1.0f );
                c.m_colliders.push_back( { static_cast<double>( j ) * SegmentLength, l, 0.6f } );
            }

            const bool forkClear =
                ( seg.m_flags & SEG_FORK ) && ( u < 250.0 || u > ForkMedian - 150.0 );   // the gore and the peel
            if ( rule.m_postSpacing > 0.0f && !railed && !tunnel && !bridge && !forkClear &&
                 pavementAt( track, models, seed, j, side ).m_width <= 0.0f )
            {
                const long k = std::max( 2L, static_cast<long>( rule.m_postSpacing / SegmentLength + 0.5f ) );
                if ( ( j + ( side < 0 ? k / 2 : 0 ) ) % k == 0 )
                {
                    // The reflectors differ between the traffic's own side and the other.
                    const bool   keepLeft = rule.m_country && countryInfo( rule.m_country ).m_left;
                    const size_t far = ( side < 0 ) == keepLeft ? 0 : 1;
                    props.append(
                        models.m_post[std::min<size_t>( rule.m_postStyle, PostSchemes * PostBodies - 1 ) * 2 + far],
                        onGround( j, 0.0f, side * ( A.m_hw + RumbleWidth + 0.7f ), 0.0f, 0.0f ), A.m_heading, 1.0f );
                }
            }
            if ( rule.m_lampSpacing > 0.0f && !tunnel && !bridge && !forkClear )
            {
                const long k = std::max( 2L, static_cast<long>( rule.m_lampSpacing / SegmentLength + 0.5f ) );
                if ( j % k == ( side > 0 ? 0 : k / 2 ) )
                {
                    StreetSite at0;
                    at0.m_j = j, at0.m_side = side, at0.m_hw = A.m_hw, at0.m_heading = A.m_heading, at0.m_rule = &rule;
                    // (No mast through a bridge over the road.)
                    at0.m_median = seg.m_median != MedianE::NONE && overpassDistance( track, j, 3 ) < 0;
                    at0.m_ground = [&]( float t, float l, float lift ) { return onGround( j, t, l, 0.0f, lift ); };
                    const size_t first = props.vertexCount();
                    bakeStreetLamp( at0, models, rule.m_lampTone, props, c.m_colliders );
                    if ( const Festival *f = festivalHere( j ); f && !streetStyle( rule ).m_hung )
                        festive.lamp( *f, scenery, props, first,
                                      onGround( j, 0.0f, side * ( A.m_hw + RumbleWidth + 1.0f ), 0.0f, 0.0f ),
                                      A.m_heading + ( side < 0.0f ? Tau * 0.5f : 0.0f ) );
                }
            }
            // The poles of the overhead lines beside the country road (data/roadside.txt), every 60 m on the right.
            if ( rule.m_poleKind > 0 && rule.m_park == ParkE::NONE && !rule.m_ice && !rule.m_tide && side > 0 && !tunnel && !bridge && !forkClear &&
                 j % std::max( 2L, static_cast<long>( 60.0f / SegmentLength + 0.5f ) ) == 0 )
            {
                const float l = A.m_hw + RumbleWidth + 5.5f;
                props.append( models.m_utilityPole[std::min<size_t>( rule.m_poleKind - 1, 2 )],
                              onGround( j, 0.0f, l, 0.0f, -0.1f ), A.m_heading, 1.0f );
            }
            // The wires between the poles: from the insulators of this segment's end to the next one's, sagging between
            // two poles; a pair more on the pole where the data says the line carries six conductors or more.
            if ( rule.m_poleKind > 0 && rule.m_park == ParkE::NONE && !rule.m_ice && !rule.m_tide && side > 0 && !tunnel && !bridge && !forkClear )
            {
                const long  span = std::max( 2L, static_cast<long>( 60.0f / SegmentLength + 0.5f ) );
                const float u0 = static_cast<float>( j % span ) / static_cast<float>( span ),
                            u1 = static_cast<float>( j % span + 1 ) / static_cast<float>( span );
                const float lA = A.m_hw + RumbleWidth + 5.5f, lB = B.m_hw + RumbleWidth + 5.5f;
                const float hA = rowY( landRow( j ), lA ) - at( A, lA, 0.0f ).y - 0.1f;
                const float hB = rowY( landRow( j + 1 ), lB ) - at( B, lB, 0.0f ).y - 0.1f;
                // Where the insulators of the three pole models sit: across the road and above the ground.
                static const float arms[3][4] = { { -1.1f, -0.4f, 0.4f, 1.1f },
                                                  { -1.0f, 0.0f, 1.0f, 0.0f },
                                                  { -1.4f, -0.7f, 0.7f, 1.4f } };
                static const float tops[3] = { 8.7f, 9.57f, 10.56f };
                static const int   counts[3] = { 4, 3, 4 };
                const size_t       kind = std::min<size_t>( rule.m_poleKind - 1, 2 );
                auto               wire = [&]( float x, float y )
                {
                    const float sag0 = 3.6f * u0 * ( 1.0f - u0 ), sag1 = 3.6f * u1 * ( 1.0f - u1 );
                    props.tube( at( A, lA + x, hA + y - sag0 ), at( B, lB + x, hB + y - sag1 ), 0.012f, 3,
                                Color{ 34, 34, 38, 255 } );
                };
                for ( int w = 0; w < counts[kind]; ++w ) wire( arms[kind][w], tops[kind] );
                if ( rule.m_poleWires >= 6 )
                    for ( float x : { -0.25f, 0.25f } ) wire( x, tops[kind] - 1.3f );
            }
            const bool chevron = seg.m_flags & ( side < 0 ? SEG_CHEVRON_L : SEG_CHEVRON_R );
            if ( chevron && j % 2 == 0 && !tunnel && !bridge )
            {
                const float  l = side * ( A.m_edge + 1.4f );
                const size_t style = std::min<size_t>( signs.m_chevrons, 2 );
                props.append( side < 0 ? models.m_chevronRight[style] : models.m_chevronLeft[style], onGround( j, 0.0f, l, 0.0f, 0.0f ),
                              A.m_heading, 1.0f );
                c.m_colliders.push_back( { static_cast<double>( j ) * SegmentLength, l, 0.5f } );
            }
            if ( ( seg.m_flags & SEG_JUMP ) && !tunnel && !rule.m_piste )
                props.append( models.m_jumpSign[std::min<size_t>( signs.m_warn, 3 )],
                              onGround( j, 0.0f, side * ( A.m_edge + 1.2f ), 0.0f, 0.0f ), A.m_heading, 1.0f );

            // Scattered props; the buildings of a town or a city on plots in rows back from the road, in the country in a
            // village here and there.
            const Plots plots = plotsOf( rule, models );
            // (A motorway passes the villages by.)
            const bool  built = plots.m_count > 0 && rule.m_park == ParkE::NONE &&
                               ( plots.m_city || ( !seg.motorway() && inVillage( seed, j ) ) );
            const long  plotSegs = std::max( 2L, std::lround( plots.m_along / SegmentLength ) ), plot = j / plotSegs;
            const bool  wet =
                ( side < 0.0f ? A.m_terrain.m_waterLeft : A.m_terrain.m_waterRight ) > 0.5f;   // no plots in the sea
            const float reachHere = side < 0.0f ? seg.m_reachL : seg.m_reachR;
            const bool  forkLand = fork.m_exists && u > ForkMedian - 60.0 && u < ForkMedian + ForkPeel + 40.0;
            const bool  green = sf.m_groundA.g > sf.m_groundA.r + 10;

            const bool cleared = habitKeepsClear( track, j );   // a ford's stream or a bridge's canal

            // A landmark on a town's land stands on an open square: the closed rows would hide it, so the plots before it
            // stay free as far as the driver looks at it past the houses, more on the side the car comes from. In a village
            // only the broad ones close to the road (an inn, a roadhouse, a market hall) get theirs, and a smaller one.
            auto squareDepth = [&]( long jn )
            {
                float deep = 0.0f;
                if ( !built ) return deep;
                for ( size_t q = 0; q < rule.m_props.size(); ++q )
                {
                    const PropRule &lm = rule.m_props[q];
                    if ( lm.m_perStage == 0 || lm.m_onWater || lm.m_nearest > ( plots.m_city ? 130.0f : 40.0f ) ) continue;
                    for ( int k = 0; k < lm.m_perStage; ++k )
                    {
                        bool       right = false;
                        const long where = propSpot( track, lm, q, k, stage, seed, right );
                        const long before = where - ( local + jn - j );   // segments still to go to it
                        if ( before > 47 || before < -12 ) continue;
                        const bool wetL = A.m_terrain.m_waterLeft > 0.5f, wetR = A.m_terrain.m_waterRight > 0.5f;
                        if ( ( right ? wetR : wetL ) && !( right ? wetL : wetR ) ) right = !right;
                        if ( right != ( side > 0 ) ) continue;
                        const uint64_t lk = seed ^ ( sideKey * 31 + q * 7919 );
                        const float    far = std::min( 130.0f, lerpf( lm.m_nearest, lm.m_farthest,
                                                                      hashFloat( lk + 1, static_cast<uint64_t>( where + j - local ) ) ) ),
                                       half = 0.5f * lm.m_scaleMax *
                                              ( lm.m_kind == PropKindE::LANDMARK && lm.m_variant >= 0 ? models.landmarkFootprint( lm.m_variant )
                                                                                                      : models.propFootprint( lm.m_kind ) ),
                                       away = static_cast<float>( before ) * SegmentLength;
                        // The look goes past the houses to it from twice its distance from the road on, till it leaves the
                        // picture at the side: one and a half to three seconds at speed.
                        if ( !plots.m_city && half < 10.0f ) continue;
                        if ( away < ( plots.m_city ? clampf( 2.0f * far, 70.0f, 230.0f ) : half + 40.0f ) &&
                             away > -std::min( half + 8.0f, 45.0f ) )
                            deep = std::max( deep, far + half );
                    }
                }
                return deep;
            };
            const float square = squareDepth( j );   // how deep the plots stay free here (0: no square)

            // A town's street: cars parked along it (not where a lamp stands or a cross street meets it), and at a cross
            // street the street itself, a zebra across the road and, on the driver's side, the lights.
            const Pavement pave = pavementAt( track, models, seed, j, side );
            const bool     street = pave.m_width > 0.0f && !wet && !tunnel && !bridge && seg.m_gallery == 0 &&
                                !forkLand && !viaduct && !hasRunway && reachHere <= 0.0f;
            auto lampAt = [&]( long jj )
            {
                const BiomeDef &d = ruling( track.segment( jj ), hashFloat( seed ^ sideKey, static_cast<uint64_t>( jj ) ) );
                if ( d.m_lampSpacing <= 0.0f ) return false;
                const long k = std::max( 2L, static_cast<long>( d.m_lampSpacing / SegmentLength + 0.5f ) );
                return jj % k == ( side > 0 ? 0 : k / 2 );
            };
            // A town's market (data/customs.txt) takes the parking lane for its stalls, where the pavement has room for
            // the buyers; it leaves the cross streets and their zebras free.
            MarketSpot townStall;
            if ( street && pave.m_width >= 3.0f && !railed && rule.m_park == ParkE::NONE &&
                 !( festivalHere( j ) && !festivalHere( j )->m_stalls.empty() ) && !track.levelNear( sj, 60.0 ) )
                townStall = townMarketSpot( track, m_calendar, rule.m_is, j, side );
            if ( townStall.m_line && townStall.m_stall && !pave.m_crossing &&
                 !pavementAt( track, models, seed, j - 1, side ).m_crossing &&
                 !pavementAt( track, models, seed, j + 1, side ).m_crossing )
            {
                const MarketLine &line = *townStall.m_line;
                const float       l = side * ( A.m_edge - 0.95f );
                const Color       keys[3] = { line.m_a, line.m_b, Color{ 255, 224, 160, 255 } };
                // Their fronts to the pavement, where the buyers stand: the sellers have the kerb behind them.
                const float   yaw = A.m_heading + ( side > 0.0f ? Tau * 0.5f : 0.0f );
                const Vector3 spot = Vector3Lerp( at( A, l, 0.0f ), at( B, l, 0.0f ), 0.5f );
                const size_t  which = static_cast<size_t>( townStall.m_index ) % line.m_stalls.size();
                for ( const std::string *name : { &line.m_stalls[which], &line.m_buyers } )
                    if ( const int v = landmarkByName( *name ); v >= 0 )
                        ( name == &line.m_buyers ? scenery : props )
                            .append( models.prop( PropKindE::LANDMARK, static_cast<uint64_t>( v ) ), spot, yaw, 1.0f, 1.0f,
                                     keys, &A.m_season );
                c.m_colliders.push_back( { sj + 2.5, l, 0.9f, true } );
            }
            if ( street && !pave.m_crossing && !railed && !townStall.m_line && !models.m_parked.empty() &&
                 hashFloat( seed + 61 + sideKey, static_cast<uint64_t>( j ) ) < 0.3f && !lampAt( j ) &&
                 !lampAt( j + 1 ) && !pavementAt( track, models, seed, j - 1, side ).m_crossing &&
                 !pavementAt( track, models, seed, j + 1, side ).m_crossing )
            {
                // Parked the way the traffic on that side goes: an everyday car, or as often what the country drives (a
                // scooter, a tuk-tuk, a pickup). Run into, it turns the car away like a rail: no crash.
                const bool     leftHand = signs.m_left;
                const uint64_t pick = hash64( seed + 63 + static_cast<uint64_t>( j * 2 + ( side > 0 ) ) );
                const uint32_t fleetBit = 1u << static_cast<int>( signs.m_fleet );
                size_t         locals = 0, everyday = 0;
                for ( const ParkedModel &pm : models.m_parked )
                {
                    if ( pm.m_fleets == 0 )
                        ++everyday;
                    else if ( pm.m_fleets & fleetBit )
                        ++locals;
                }
                // Where data/traffic.txt speaks, the everyday cars are the region's, and so is its own models' share.
                const EverydayData &traffic = everydayData();
                const EverydayMix  *mix = rule.m_country && !models.m_parkedSizes.empty()
                                              ? everydayMix( traffic, rule.m_is )
                                              : nullptr;
                const bool regional = locals > 0 && rule.m_country &&
                                      ( mix ? static_cast<float>( ( pick >> 20 ) % 100 ) < mix->m_local
                                            : ( ( pick >> 20 ) & 1 ) != 0 );
                size_t     nth = ( pick >> 4 ) % std::max<size_t>( 1, regional ? locals : everyday ), k = 0;
                for ( size_t i = 0; i < models.m_parked.size(); ++i )
                {
                    const ParkedModel &pm = models.m_parked[i];
                    if ( regional ? !( pm.m_fleets != 0 && ( pm.m_fleets & fleetBit ) ) : pm.m_fleets != 0 ) continue;
                    k = i;
                    if ( nth-- == 0 ) break;
                }
                const ParkedModel &car = models.m_parked[k];
                float              width = car.m_width, length = car.m_length;
                int                body = -1, paint = 0;
                if ( mix && !regional )
                {
                    const auto [drawn, colour] = parkedCar( *mix, hash64( pick ) );
                    body = static_cast<int>( drawn ), paint = colour;
                    // A long one only with room: nothing parked on the segments either side.
                    const bool crowded =
                        hashFloat( seed + 61 + sideKey, static_cast<uint64_t>( j - 1 ) ) < 0.3f ||
                        hashFloat( seed + 61 + sideKey, static_cast<uint64_t>( j + 1 ) ) < 0.3f;
                    if ( crowded && models.m_parkedSizes[static_cast<size_t>( body )].y > 5.0f )
                        body = static_cast<int>( BodyE::SUV );
                    width = models.m_parkedSizes[static_cast<size_t>( body )].x;
                    length = models.m_parkedSizes[static_cast<size_t>( body )].y;
                }
                const float   l = side * ( A.m_hw + RumbleWidth + 0.45f + width * 0.5f );
                const float   yawP = A.m_heading + ( ( side > 0.0f ) != leftHand ? 0.0f : Tau * 0.5f );
                const Vector3 spot = Vector3Lerp( at( A, l, 0.0f ), at( B, l, 0.0f ), 0.5f );
                const size_t  p0 = scenery.vertexCount(), pf = sceneryFar.vertexCount();
                if ( body >= 0 )
                {
                    const EverydayPaint &col = traffic.m_paints[static_cast<size_t>( paint )];
                    const Color          keys[3] = { col.m_body, col.m_roof, col.m_body };
                    scenery.append( models.m_parkedBodies[static_cast<size_t>( body ) * 2], spot, yawP, 1.0f, 1.0f, keys );
                    sceneryFar.append( models.m_parkedBodies[static_cast<size_t>( body ) * 2 + 1], spot, yawP, 1.0f, 1.0f,
                                       keys );
                }
                else
                {
                    const std::array<Color, 3> tint = car.keys();
                    scenery.append( *car.m_full, spot, yawP, 1.0f, 1.0f, car.m_keyed ? tint.data() : nullptr );
                    sceneryFar.append( *car.m_far, spot, yawP, 1.0f, 1.0f, car.m_keyed ? tint.data() : nullptr );
                }
                // As dirty as the cars that pass it (a two-wheeler not at all).
                if ( length > 2.4f )
                {
                    const CarDirt road = upkeepCars( upkeepOf( rule ), std::max( A.m_season.m_winter, landRow( j ).m_snowCover ) );
                    const float   grime = upkeepCarGrime( road, hash64( pick + 9 ), 0.9f, 0.0f );
                    scenery.grime( p0, spot.y, road.m_color, grime );
                    sceneryFar.grime( pf, spot.y, road.m_color, grime );
                }
                {   // Its number plate, on the end that faces whoever comes along.
                    PlateContext home;
                    home.m_country = rule.m_country;
                    home.m_region = rule.m_region;
                    home.m_is = rule.m_is;
                    home.m_fleet = signs.m_fleet;
                    addParkedPlate( scenery, home, hash64( pick + 5 ), ( side > 0.0f ) != leftHand,
                                    body >= 0 ? models.m_parkedEnds[static_cast<size_t>( body )] : car.m_ends, spot, yawP );
                }
                contactRing( j, 0.5f, l, yawP, Vector3{}, width * 0.5f, length * 0.5f, 0.6f, 110, OnTheGround );
                c.m_colliders.push_back( { sj + 2.5, l, std::max( 0.3f, width * 0.4f ), true } );
            }
            {
                // The town's street trees, cables and furniture (data/streetscape.txt).
                StreetSite spot;
                spot.m_j = j, spot.m_side = side, spot.m_seed = seed, spot.m_hw = A.m_hw, spot.m_edge = A.m_edge;
                spot.m_heading = A.m_heading, spot.m_street = street, spot.m_rule = &rule, spot.m_season = A.m_season;
                spot.m_month = monthOf( m_seasons.dateAt( static_cast<double>( j ) * SegmentLength ) );
                spot.m_season.m_winter = std::max( { A.m_season.m_winter, 0.85f * landRow( j ).m_snowCover,
                                                     snowAt( j, static_cast<float>( c.m_origin.m_y ) + A.m_center.y ) } );
                spot.m_pave = street ? landRow( j ).m_pave[side < 0.0f ? 0 : 1] : 0.0f;
                spot.m_reserved = townStall.m_line || ( !lifePlans.empty() && lifeReserved( side < 0.0f ? -1 : 1, sj + 2.5, 0.8f ) ) ||
                                  track.levelNear( sj, 60.0 ) != nullptr;
                // A town's scene stands against the houses; a deep one (a cafe, a stall) reaches to the kerb.
                for ( const LifePlan &p : lifePlans )
                {
                    if ( p.m_side != ( side < 0.0f ? -1 : 1 ) || p.m_place != LifePlaceE::TOWN ) continue;
                    const LifeReach rc = lifeReach( p.m_scene->m_kind );
                    const double    mid = ( static_cast<double>( p.m_anchor ) + 0.5 ) * SegmentLength;
                    spot.m_reserved = spot.m_reserved || ( std::abs( sj + 2.5 - mid ) < rc.m_along * 0.5f + 4.0f &&
                                                           spot.m_pave - rc.m_depth < 1.6f );
                }
                spot.m_ground = [&]( float t, float l, float lift ) { return onGround( j, t, l, 0.0f, lift ); };
                spot.m_lampAt = lampAt;
                spot.m_streetAt = [&]( long jj ) { return pavementAt( track, models, seed, jj, side ).m_width > 0.0f; };
                spot.m_crossingAt = [&]( long jj ) { return pavementAt( track, models, seed, jj, side ).m_crossing; };
                spot.m_festival = festivalHere( j );
                spot.m_festive = &festive;
                bakeStreet( spot, models, scenery, sceneryFar, c.m_colliders );
            }
            if ( const int si = side < 0.0f ? 0 : 1; landRow( j ).m_frontSeg[si] )
            {
                FrontSite spot;
                spot.m_j = j, spot.m_side = side, spot.m_seed = seed;
                spot.m_look = landRow( j ).m_front[si];
                spot.m_season = A.m_season;
                spot.m_month = monthOf( m_seasons.dateAt( static_cast<double>( j ) * SegmentLength ) );
                spot.m_rule = &rule;
                spot.m_water = landRow( j ).m_frontWater[si];
                spot.m_heading = A.m_heading, spot.m_edge = A.m_edge, spot.m_forward = A.m_forward;
                spot.m_out = Vector3Scale( A.m_right, side );
                spot.m_lamp = lampAt( j );
                spot.m_paving = pavementLook( rule ).m_a;
                for ( int i = 0; i < plots.m_count && !spot.m_houses && plots.m_styles->m_any; ++i )
                {
                    const size_t         r = plots.m_rule[static_cast<size_t>( i )];
                    const BuildingStyle *style = plots.m_styles->m_front[r] ? plots.m_styles->m_front[r] : plots.m_styles->m_ofRule[r];
                    if ( style && style->m_lot > 0 ) spot.m_houses = style;
                }
                for ( const LifePlan &p : lifePlans )
                {
                    if ( p.m_side != ( side < 0.0f ? -1 : 1 ) || p.m_place != LifePlaceE::TOWN ) continue;
                    const double mid = ( static_cast<double>( p.m_anchor ) + 0.5 ) * SegmentLength;
                    spot.m_reserved = spot.m_reserved ||
                                      std::abs( sj + 2.5 - mid ) < lifeReach( p.m_scene->m_kind ).m_along * 0.5f + 3.0f;
                }
                const BiomeDef *unused = nullptr;
                spot.m_ctx = lifeContext( j, side, unused );
                spot.m_at = [&, side]( float t, float away, float y )
                {
                    return Vector3Lerp( at( A, side * ( A.m_edge + away ), y ), at( B, side * ( B.m_edge + away ), y ), t );
                };
                buildWaterfront( spot, FrontOut{ ground, scenery, sceneryFar, c.m_colliders, models, frontLife } );
            }
            if ( street && pave.m_crossing && !railSide( j, side ) && !track.levelNear( sj, 120.0 ) )
            {
                {
                    // The side street itself, with its houses and its life (SideStreet.h).
                    SideSite street2;
                    street2.m_seed = hash64( seed + sideKey * 131 + static_cast<uint64_t>( j ) );
                    street2.m_s = sj + 2.5;
                    street2.m_side = side;
                    street2.m_edge = A.m_edge;
                    street2.m_pave = pave.m_width;
                    street2.m_rule = &rule;
                    street2.m_styles = plots.m_styles;
                    street2.m_season = A.m_season;
                    street2.m_month = monthOf( m_seasons.dateAt( static_cast<double>( j ) * SegmentLength ) );
                    street2.m_roadColour = scaleColor( sf.m_road, 1.02f );
                    street2.m_out = Vector3Scale( A.m_right, side );
                    street2.m_along = A.m_forward;
                    for ( int i = 0; i < plots.m_count && square <= 0.0f; ++i )
                    {
                        const size_t r = plots.m_rule[static_cast<size_t>( i )];
                        bool         towers = false;
                        // (A rule with a style of its own is a house of the place whatever the general kind it replaces.)
                        const bool styled = plots.m_styles->m_any && plots.m_styles->m_ofRule[r];
                        if ( !plotted( rule.m_props[r].m_kind, towers ) || ( towers && !styled ) ) continue;
                        const float before = street2.m_houses.empty() ? 0.0f : street2.m_houses.back().second;
                        street2.m_houses.emplace_back( r, before + std::max( 0.001f, rule.m_props[r].m_chance ) );
                    }
                    street2.m_ground = [&, j, side]( float d, float w, float lift )
                    { return onGround( j, 0.0f, side * ( A.m_edge + d ), 2.5f + w, lift ); };
                    buildSideStreet( street2, models, SideMeshes{ ground, scenery, sceneryFar, c.m_colliders } );
                }
                const bool driver = ( side > 0.0f ) != signs.m_left;
                {
                    // The way on across the cross street, and where people cross the road.
                    Walkway w;
                    w.m_seg = j;
                    w.m_side = side < 0.0f ? -1 : 1;
                    w.m_kind = WalkwayE::CROSS_STREET;
                    w.m_x0 = side * A.m_edge;
                    w.m_x1 = side * B.m_edge;
                    w.m_width = pave.m_width;
                    const float lm = side * ( A.m_edge + pave.m_width * 0.5f );
                    w.m_lift0 = w.m_lift1 = std::max( 0.0f, onGround( j, 0.5f, lm, 0.0f, 0.07f ).y -
                                                                0.5f * ( at( A, lm, 0.0f ).y + at( B, lm, 0.0f ).y ) );
                    w.m_busy = static_cast<uint8_t>( clampf( rule.m_traffic / 1.6f, 0.0f, 1.0f ) * 255.0f );
                    c.m_walkways.push_back( w );
                    if ( driver && pavementAt( track, models, seed, j, -side ).m_width > 0.0f )
                    {
                        c.m_zebras.push_back( { sj - 1.25, A.m_edge } );
                        // At school time somebody stands at its kerb with a board or a flag.
                        const SchoolLine *school = schoolAt( rule.m_is );
                        const Moment      now = m_calendar.at( track, sj );
                        const int         v = school && schoolTime( now ) && !school->m_guard.empty()
                                                  ? landmarkByName( school->m_guard )
                                                  : -1;
                        if ( v >= 0 )
                            scenery.append( models.prop( PropKindE::LANDMARK, static_cast<uint64_t>( v ) ),
                                            onGround( j, 0.0f, side * ( A.m_edge + 0.9f ), -2.6f, -0.02f ),
                                            A.m_heading + ( side > 0.0f ? 0.0f : Tau * 0.5f ), 1.0f );
                    }
                }
                if ( driver )
                {
                    // The crossing just before the cross street, as the country paints it: two lines across the road
                    // in North America, yellow stripes in Latin America, white stripes elsewhere; in Britain and where
                    // its ways were kept an orange globe on a striped post at either end (a Belisha beacon).
                    const FleetE region = signs.m_fleet;
                    const bool   american = region == FleetE::NORTH_AMERICA, british = region == FleetE::BRITISH;
                    const Color  paint = region == FleetE::LATIN ? Color{ 240, 196, 40, 255 } : Color{ 236, 236, 230, 255 };
                    if ( american )
                        for ( float f : { -0.62f, -0.06f } )
                            ground.quad( along( f, -A.m_hw + 0.3f, 0.025f ), along( f, A.m_hw - 0.3f, 0.025f ),
                                         along( f + 0.06f, A.m_hw - 0.3f, 0.025f ), along( f + 0.06f, -A.m_hw + 0.3f, 0.025f ),
                                         paint, Mat{ 0.0f, 0.3f } );
                    else
                        for ( float x = -A.m_hw + 0.4f; x + 0.5f <= A.m_hw - 0.3f; x += 1.0f )
                            ground.quad( along( 0.0f, x, 0.025f ), along( 0.0f, x + 0.5f, 0.025f ),
                                         along( -0.5f, x + 0.5f, 0.025f ), along( -0.5f, x, 0.025f ), paint,
                                         Mat{ 0.0f, 0.3f } );
                    const float   lp = side * ( A.m_edge + 0.5f );
                    const Vector3 foot = onGround( j, 0.0f, lp, -1.5f, -0.05f );
                    MeshBuilder   g;
                    if ( british )
                    {
                        // The beacon stands for the lights; the far one across the road.
                        for ( int k = 0; k < 5; ++k )
                            g.cylinder( Vector3{ 0.0f, 0.5f * static_cast<float>( k ), 0.0f }, 0.07f, 0.07f, 0.5f, 6,
                                        k % 2 ? Color{ 236, 236, 232, 255 } : Color{ 24, 24, 26, 255 } );
                        g.blob( Vector3{ 0.0f, 2.72f, 0.0f }, Vector3{ 0.24f, 0.24f, 0.24f }, Color{ 255, 170, 30, 255 }, 7,
                                0.0f, Mat{ 0.9f, 0.3f } );
                        props.append( g, foot, A.m_heading, 1.0f );
                        props.append( g, onGround( j, 0.0f, -lp, -1.5f, -0.05f ), A.m_heading, 1.0f );
                        c.m_colliders.push_back( { sj - 1.5, lp, 0.3f } );
                        c.m_colliders.push_back( { sj - 1.5, -lp, 0.3f } );
                    }
                    else
                    {
                        // The lights, facing the traffic and showing green. North and Latin America: yellow heads on
                        // a long arm over the road. East Asia: heads lying on their side on the arm. South and
                        // Southeast Asia: a post striped black and yellow with an arm. Elsewhere: black heads with a
                        // white border on a post at the kerb, one low and one high.
                        const bool  armed = american || region == FleetE::LATIN || region == FleetE::EAST_ASIA ||
                                           region == FleetE::SOUTH_ASIA || region == FleetE::SOUTHEAST_ASIA;
                        const bool  lying = region == FleetE::EAST_ASIA;
                        const bool  striped = region == FleetE::SOUTH_ASIA || region == FleetE::SOUTHEAST_ASIA;
                        const Color steel = lying ? Color{ 196, 198, 200, 255 } : Color{ 70, 74, 80, 255 };
                        const Color housing = american || region == FleetE::LATIN ? Color{ 232, 186, 36, 255 }
                                                                                   : Color{ 24, 26, 30, 255 };
                        const float reach = A.m_hw * 0.75f + RumbleWidth + 2.2f, top = armed ? 6.2f : 4.9f;
                        const Color lamps[3] = { { 120, 26, 22, 255 }, { 130, 96, 20, 255 }, { 70, 255, 150, 255 } };
                        const float glow[3] = { 0.08f, 0.08f, 1.0f };
                        if ( striped )
                            for ( int k = 0; k < 8; ++k )
                                g.cylinder( Vector3{ 0.0f, top * static_cast<float>( k ) / 8.0f, 0.0f }, 0.13f, 0.13f,
                                            top / 8.0f, 6, k % 2 ? Color{ 236, 196, 40, 255 } : Color{ 24, 24, 26, 255 } );
                        else
                            g.cylinder( Vector3{ 0.0f, 0.0f, 0.0f }, 0.13f, 0.11f, top, 8, steel );
                        if ( armed ) g.box( Vector3{ reach * 0.5f, 6.0f, 0.0f }, Vector3{ reach * 0.5f, 0.09f, 0.09f }, steel );
                        auto head = [&]( float x, float y, bool flat )
                        {
                            // The lamps one over the other, or side by side with the green one towards the kerb.
                            const Vector3 half = flat ? Vector3{ 0.55f, 0.2f, 0.16f } : Vector3{ 0.2f, 0.55f, 0.16f };
                            if ( !armed )
                                g.box( Vector3{ x, y, 0.01f }, Vector3{ half.x + 0.07f, half.y + 0.07f, 0.14f },
                                       Color{ 236, 236, 232, 255 } );
                            g.box( Vector3{ x, y, 0.0f }, half, housing );
                            for ( int k = 0; k < 3; ++k )
                            {
                                const float off = 0.34f - 0.34f * static_cast<float>( k );
                                g.box( Vector3{ x + ( flat ? off : 0.0f ), y + ( flat ? 0.0f : off ), -0.17f },
                                       Vector3{ 0.12f, 0.12f, 0.02f }, lamps[k], Mat{ glow[k], 0.4f } );
                            }
                        };
                        head( 0.0f, armed ? 3.2f : 2.7f, false );
                        if ( armed )
                            for ( float x : { reach * 0.62f, reach } ) head( x, 5.3f, lying );
                        else
                            head( 0.0f, 4.3f, false );
                        // The model's +x points from the post over the road.
                        props.appendBasis( g, Vector3Scale( A.m_right, -side ), Vector3{ 0.0f, 1.0f, 0.0f }, A.m_forward,
                                           foot );
                        c.m_colliders.push_back( { sj - 1.5, lp, 0.35f } );
                    }
                }
            }

            // A forest: where the place grows one and nothing is built, its trees close up some way off the road, in five
            // staggered rows of plain trees (two cones for a conifer, a pointed crown on a trunk for a broadleaf) in the
            // colours of the season, thinning out where the forest begins and ends.
            auto forestAt = [&]( long jj )
            {
                const float n = valueNoise( static_cast<double>( jj ) * 0.06, side * 3.1, seed + 79 );
                const BiomeDef &woods = ruling( seg, 0.5f );
                // (A rainforest comes nearer still: a wall of green on both sides, and even its clearings are small.)
                const bool  jungle = woods.m_park == ParkE::JUNGLE;
                const float near = jungle ? 15.0f + 7.0f * n : 25.0f + 9.0f * n;
                const float far = jungle ? 32.0f + 14.0f * n : woods.m_park == ParkE::FOREST ? 46.0f + 20.0f * n : 62.0f + 26.0f * n;
                const float stand = lerpf( far, near, woodClose( woods, seed, jj, side < 0.0f ? -1 : 1 ) );
                // A wood stands behind a ground line.
                if ( !railSide( jj, side ) ) return stand;
                const RailStretch &line = *railOf( jj );
                const double       s = static_cast<double>( jj ) * SegmentLength;
                return std::max( stand, std::abs( railLateral( track, line, s ) ) - track.segment( jj ).m_halfWidth + 14.0f );
            };
            // How much of a place's scattered props are trees, and how much of those conifers.
            auto treesOf = [&]( const BiomeDef &d, float &conifers )
            {
                float trees = 0.0f;
                conifers = 0.0f;
                for ( const PropRule &pr : d.m_props )
                    if ( isTree( pr.m_kind ) && !pr.m_onWater && pr.m_perStage == 0 )
                    {
                        trees += pr.m_chance;
                        if ( isConifer( pr.m_kind ) ) conifers += pr.m_chance;
                    }
                return trees;
            };
            // How dense the forest stands at this segment, 0..1 (0: none).
            float forest = 0.0f, conifers = 0.0f, close = 0.0f;
            const float trees = treesOf( ruling( seg, 0.5f ), conifers );
            if ( trees >= woodShare( ruling( seg, 0.5f ) ) && ruling( seg, 0.5f ).m_climate != ClimateE::ARID && !built && !wet && !tunnel &&
                 !bridge && !viaduct && !hasRunway && !forkLand && seg.m_gallery == 0 &&
                 !( reachHere > 0.0f && A.m_edge + forestAt( j ) + 34.0f > reachHere ) &&
                 !reliefTakes( track, j, side * ( A.m_edge + forestAt( j ) + 34.0f ), A.m_edge ) )
            {
                forest = smoothstepf( 0.3f, 0.52f, valueNoise( static_cast<double>( j ) * 0.02, side * 7.3, seed + 83 ) );
                // Where it comes to the roadside (Fields.h) it stands dense.
                close = woodClose( ruling( seg, 0.5f ), seed, j, side < 0.0f ? -1 : 1 );
                forest = std::max( forest, close );
                // A park that is a wood has one all along its road, only thinner here and there.
                if ( const ParkE park = ruling( seg, 0.5f ).m_park; park == ParkE::JUNGLE || park == ParkE::FOREST )
                    forest = std::max( forest, park == ParkE::JUNGLE ? 0.8f : 0.55f );
                // Towards the tree line the forest thins out.
                forest *= 1.0f - smoothstepf( landRow( j ).m_treeLine - 400.0f, landRow( j ).m_treeLine - 100.0f,
                                              static_cast<float>( c.m_origin.m_y ) + A.m_center.y );
            }
            const float forestD = forest > 0.0f ? forestAt( j ) : 0.0f;
            if ( forest > 0.0f )
            {
                const float coniferShare = conifers / trees;
                // Its species (data/flora.txt), so that a wood here has its own colours.
                const BiomeDef &woods = ruling( seg, 0.5f );
                const int       woodMonth = monthOf( m_seasons.dateAt( sj ) );
                const float snowy = std::max( A.m_season.m_winter, 0.85f * landRow( j ).m_snowCover );
                const Color bark = { 84, 64, 46, 255 };
                static const Color autumn[3] = { { 206, 120, 44, 255 }, { 184, 70, 42, 255 }, { 220, 176, 62, 255 } };
                // A crown from a ring of corners up to a point and down to a point.
                auto crown = [&]( Vector3 at0, float radius, float up, float down, Color top, Color under, float turn, int sides )
                {
                    Vector3 low[6], high[6];
                    for ( int k = 0; k < sides; ++k )
                    {
                        const float a = turn + Tau * static_cast<float>( k ) / static_cast<float>( sides );
                        // (A little in and out, so that it is no turned thing.)
                        const float r = radius * ( k % 2 ? 0.9f : 1.1f );
                        low[k] = Vector3{ at0.x + std::cos( a ) * r, at0.y - down * 0.42f, at0.z + std::sin( a ) * r };
                        const float b = a + Tau * 0.5f / static_cast<float>( sides );
                        high[k] = Vector3{ at0.x + std::cos( b ) * r * 0.78f, at0.y + up * 0.55f, at0.z + std::sin( b ) * r * 0.78f };
                    }
                    const Color side = lerpColor( under, top, 0.5f );
                    for ( int k = 0; k < sides; ++k )
                    {
                        const int n = ( k + 1 ) % sides;
                        props.tri3( low[n], low[k], high[k], side, side, top );
                        props.tri3( high[k], high[n], low[n], top, top, side );
                        props.tri( high[n], high[k], Vector3{ at0.x, at0.y + up, at0.z }, top );
                        if ( sides > 4 ) props.tri( low[k], low[n], Vector3{ at0.x, at0.y - down, at0.z }, under );   // (not seen further back)
                    }
                };
                // Now and then a clearing: the front rows are missing there.
                const bool clearing = valueNoise( static_cast<double>( j ) * 0.045, side * 2.1, seed + 91 ) > 0.72f;
                // The edge: bushes of every height in front of the trunks.
                if ( const float e = hashFloat( seed + 92 + sideKey, static_cast<uint64_t>( j ) ); e < 0.45f * forest && !clearing )
                {
                    const float t = std::fmod( e * 7.31f / 0.45f, 1.0f );
                    const float l = side * ( lerpf( A.m_edge, B.m_edge, t ) + lerpf( forestAt( j ), forestAt( j + 1 ), t ) - 2.0f -
                                             5.0f * std::fmod( e * 13.7f, 1.0f ) );
                    Vector3     foot = Vector3Lerp( at( A, l, 0.0f ), at( B, l, 0.0f ), t );
                    foot.y = groundY( j, t, l ) - 0.2f;
                    const float  h = 1.4f + 3.4f * std::fmod( e * 29.3f, 1.0f );
                    const Color  leaf = lerpColor( lerpColor( Color{ 56, 108, 46, 255 }, autumn[j % 3], 0.8f * A.m_season.m_autumn ), Snow, 0.6f * snowy );
                    const size_t first = props.vertexCount();
                    crown( Vector3{ foot.x, foot.y + h * 0.42f, foot.z }, h * 0.6f, h * 0.58f, h * 0.42f, scaleColor( leaf, 1.12f ),
                           scaleColor( leaf, 0.72f ), e * 40.0f, 3 );
                    props.smoothNormals( first, 180.0f );
                    props.leaves( first );
                }
                for ( int row = clearing ? 2 : 0; row < 4; ++row )
                {
                    const uint64_t g = static_cast<uint64_t>( j ) * 8 + static_cast<uint64_t>( row );
                    const float    h1 = hashFloat( seed + 81 + sideKey, g ), h2 = hashFloat( seed + 82 + sideKey, g ),
                                   h3 = hashFloat( seed + 84 + sideKey, g ), h4 = hashFloat( seed + 86 + sideKey, g );
                    if ( h1 > 0.3f + 0.7f * forest ) continue;   // thinner where the forest begins and ends
                    const float t = std::fmod( h2 + 0.37f * static_cast<float>( row ), 1.0f );
                    const float l = side * ( lerpf( A.m_edge, B.m_edge, t ) + lerpf( forestAt( j ), forestAt( j + 1 ), t ) +
                                             8.0f * static_cast<float>( row ) + 3.0f * ( h3 - 0.5f ) );
                    Vector3     foot = Vector3Lerp( at( A, l, 0.0f ), at( B, l, 0.0f ), t );
                    foot.y = groundY( j, t, l ) - 0.4f;
                    const bool  conifer = hashFloat( seed + 85 + sideKey, g ) < coniferShare;
                    const float tall = ( conifer ? 14.0f : 10.5f ) * ( 0.75f + 0.5f * h3 ) * ( 0.75f + 0.25f * forest );
                    const float shade = 0.84f + 0.3f * h4;
                    const float white = std::max( snowy, snowAt( j, static_cast<float>( c.m_origin.m_y ) + foot.y ) );
                    const size_t crownFirst = props.vertexCount();
                    // What this tree is, mostly as its neighbours along the road.
                    const float roll = hashFloat( seed + 87 + sideKey, h4 < 0.6f ? static_cast<uint64_t>( j / 24 ) : g );
                    int         species = floraPick( woods, conifer ? PropKindE::PINE : PropKindE::BROADLEAF, roll );
                    if ( species < 0 ) species = floraPick( woods, conifer ? PropKindE::SPRUCE : PropKindE::OAK, roll );
                    Color own{}, keys[3] = {};
                    SeasonLook look = A.m_season;
                    float spread = 1.0f;   // how broad its crown is, 1 as a wood's trees mostly are
                    if ( species >= 0 )
                    {
                        const FloraSpecies &sp = floraSpecies()[static_cast<size_t>( species )];
                        floraColours( sp, woodMonth, woods, look, h3, keys );
                        own = scaleColor( keys[0], shade );
                        spread = clampf( std::sqrt( sp.m_width / sp.m_height / 0.55f ), 0.65f, 1.3f );
                    }
                    // What shape: a pointed conifer, a pine with its crown high up, a bare tree, else a round crown.
                    const CrownE form = species >= 0 ? floraSpecies()[static_cast<size_t>( species )].m_form
                                        : conifer    ? CrownE::SPIRE
                                                     : CrownE::DOME;
                    const bool high = form == CrownE::SCOTS || form == CrownE::CEDAR || form == CrownE::CLOUD ||
                                      form == CrownE::UMBRELLA;
                    const bool bareHere = A.m_season.m_bare > 0.5f && species >= 0 &&
                                          !floraSpecies()[static_cast<size_t>( species )].m_evergreen;
                    if ( bareHere )
                    {
                        SeasonLook snowOn{};
                        snowOn.m_winter = white;
                        if ( row < 2 )
                            props.append( floraBare( species, static_cast<int>( g & 1u ), FloraLodE::FAR ), foot, h2 * Tau,
                                          tall / floraSpecies()[static_cast<size_t>( species )].m_height, 1.0f, nullptr, &snowOn, h3 );
                        else
                        {   // Further back a trunk and a few boughs do.
                            const Color wood = lerpColor( Color{ 90, 80, 74, 255 }, Snow, 0.4f * white );
                            props.tube( foot, Vector3{ foot.x, foot.y + tall * 0.5f, foot.z }, 0.2f, 3, wood );
                            for ( int b = 0; b < 5; ++b )
                            {
                                const float   a = h2 * Tau + 2.39996f * static_cast<float>( b );
                                const float   y = foot.y + tall * ( 0.3f + 0.08f * static_cast<float>( b ) );
                                const Vector3 end = { foot.x + std::cos( a ) * tall * 0.22f, y + tall * 0.3f,
                                                      foot.z + std::sin( a ) * tall * 0.22f };
                                props.tri( Vector3{ foot.x, y, foot.z }, Vector3{ foot.x, y + tall * 0.05f, foot.z }, end, wood );
                            }
                        }
                    }
                    else if ( ( ( close > 0.3f && row < 1 ) || ( high && row < 2 ) ) && species >= 0 )
                    {
                        // At the roadside one looks at them, and an umbrella crown is no plain cone or ball: the species' own
                        // light form.
                        look.m_winter = std::max( look.m_winter, white );
                        props.append( floraMesh( species, static_cast<int>( g & 1u ), FloraLodE::FAR ), foot, h2 * Tau,
                                      tall / floraSpecies()[static_cast<size_t>( species )].m_height, shade, keys, &look, h3 );
                        continue;
                    }
                    else if ( conifer && !high )
                    {
                        const Color fir = species >= 0 ? own : scaleColor( Color{ 30, 84, 46, 255 }, shade );
                        const Color tip = lerpColor( scaleColor( fir, 1.12f ), Snow, 0.75f * white );
                        const Color skirt = lerpColor( fir, Snow, 0.35f * white );
                        const float broad = form == CrownE::SPIRE ? 0.82f : form == CrownE::LARCH ? 0.9f : 1.08f;
                        const int   tiers = row < 2 ? 3 : 2, sides = row < 1 ? 7 : row < 2 ? 6 : 4;
                        for ( int k = 0; k < tiers; ++k )
                        {   // Tiers of boughs, their ends uneven and hanging.
                            const float f = static_cast<float>( k ) / static_cast<float>( tiers );
                            const float y = foot.y + tall * ( 0.16f + 0.62f * f );
                            const float r = tall * 0.25f * broad * ( 1.0f - 0.62f * f );
                            const float apex = k == tiers - 1 ? foot.y + tall : y + tall * ( row < 2 ? 0.36f : 0.5f );
                            auto        end = [&]( int i )
                            {
                                const uint64_t id = g * 64 + static_cast<uint64_t>( k * 16 + i % sides );
                                const float    at0 = h2 * Tau + Tau * static_cast<float>( i % sides ) / static_cast<float>( sides ) +
                                                  0.6f * static_cast<float>( k );
                                const float    out = r * ( 0.8f + 0.36f * hashFloat( seed + 88, id ) );
                                return Vector3{ foot.x + std::cos( at0 ) * out, y - tall * 0.07f * hashFloat( seed + 89, id ),
                                                foot.z + std::sin( at0 ) * out };
                            };
                            for ( int i = 0; i < sides; ++i )
                                props.tri( end( i + 1 ), end( i ), Vector3{ foot.x, apex, foot.z }, k == tiers - 1 ? tip : skirt );
                        }
                    }
                    else
                    {
                        Color leaf = own;
                        if ( species < 0 )
                        {
                            leaf = scaleColor( Color{ 62, 118, 50, 255 }, shade );
                            leaf = lerpColor( leaf, autumn[g % 3], 0.85f * A.m_season.m_autumn );
                            leaf = lerpColor( leaf, Color{ 116, 104, 92, 255 }, 0.7f * A.m_season.m_bare );
                            leaf = lerpColor( leaf, Color{ 132, 196, 96, 255 }, 0.3f * A.m_season.m_spring );
                        }
                        const Color top = lerpColor( scaleColor( leaf, 1.1f ), Snow, 0.6f * white );
                        const float crownAt = high ? 0.78f : 0.56f;
                        const float radius = tall * ( high ? 0.27f : 0.32f ) * spread;
                        // A round crown: two rings of corners, a low cap above and below (the front rows a corner more).
                        crown( Vector3{ foot.x, foot.y + tall * crownAt, foot.z }, radius, tall * ( high ? 0.2f : 0.4f ),
                               tall * ( high ? 0.1f : 0.28f ), top, scaleColor( leaf, 0.74f ), h2 * Tau, row < 1 ? 6 : row < 2 ? 5 : 3 );
                    }
                    // The light runs round the crowns, for no triangle more, and they are leaves.
                    if ( !bareHere ) props.smoothNormals( crownFirst, conifer && !high ? 75.0f : 180.0f );
                    if ( !bareHere ) props.leaves( crownFirst );
                    if ( row == 0 && !bareHere )
                        props.tube( foot, Vector3{ foot.x, foot.y + tall * ( high ? 0.72f : conifer ? 0.2f : 0.34f ), foot.z }, 0.26f, 3,
                                    bark );
                }
            }

            // A building: where its walls meet the ground, the lowest and the highest.
            auto footing = [&]( float dd, float yaw, Vector3 mid, Vector3 base, float t, float &lo, float &hi )
            {
                const float   l = side * ( A.m_edge + dd );
                const Vector3 L = Vector3Negate( headingRight( yaw ) ), F = headingForward( yaw );
                lo = 1e9f;
                hi = -1e9f;
                for ( float x : { -1.0f, 0.0f, 1.0f } )
                    for ( float z : { -1.0f, 0.0f, 1.0f } )
                    {
                        const float y = groundAt(
                            j, t, l,
                            Vector3Add( Vector3Scale( L, mid.x + x * base.x ), Vector3Scale( F, mid.z + z * base.z ) ) );
                        lo = std::min( lo, y );
                        hi = std::max( hi, y );
                    }
            };

            // The first row of a town where its houses stand side by side: what a plot has, and whether a house of the row
            // stands on a segment (else the end wall beside it shows).
            auto frontStyle = [&]( uint64_t key, long p, size_t &r ) -> const BuildingStyle *
            {
                const float pick = hashFloat( key + 14, static_cast<uint64_t>( p ) ) *
                                   plots.m_upTo[static_cast<size_t>( plots.m_count - 1 )];
                int i = 0;
                while ( i + 1 < plots.m_count && pick >= plots.m_upTo[static_cast<size_t>( i )] ) ++i;
                r = plots.m_rule[static_cast<size_t>( i )];
                const BuildingStyle *style = plots.m_styles->m_any ? plots.m_styles->m_ofRule[r] : nullptr;
                if ( plots.m_city && plots.m_styles->m_any && plots.m_styles->m_front[r] &&
                     hashFloat( key + 16, static_cast<uint64_t>( p ) ) < plots.m_styles->m_front[r]->m_front )
                    style = plots.m_styles->m_front[r];
                return style;
            };
            const uint64_t rowKey = seed ^ ( sideKey * 37 + 0x9107ull );
            auto houseInRow = [&]( long jn )
            {
                if ( jn < 0 || !built ) return false;
                const long p = jn / plotSegs;
                if ( p % 4 == 0 ) return false;   // a cross street
                const LandRow &there = landRow( jn );
                if ( ( side < 0.0f ? there.m_cross.m_terrain.m_waterLeft : there.m_cross.m_terrain.m_waterRight ) > 0.5f )
                    return false;
                size_t               r = 0;
                const BuildingStyle *style = frontStyle( rowKey, p, r );
                if ( !style ) return false;
                const long lot = style->m_lot > 0 ? style->m_lot : plotSegs, inPlot = jn % plotSegs;
                const float fill = lot < plotSegs ? 0.97f : 0.94f;
                if ( squareDepth( jn - inPlot % lot + lot / 2 ) > 0.0f ) return false;
                return hashFloat( rowKey, static_cast<uint64_t>( lot < plotSegs ? p * 16 + inPlot / lot : p ) ) < fill;
            };

            // A village's market day (data/customs.txt): stalls in a row on either side, sellers and buyers at them.
            MarketSpot spotOfMarket;
            if ( built && !plots.m_city && !wet && !tunnel && !bridge && !viaduct && !forkLand && seg.m_gallery == 0 &&
                 !railSide( j, side ) && rule.m_park == ParkE::NONE && placeHasHouses( rule ) &&
                 !( festivalHere( j ) && !festivalHere( j )->m_stalls.empty() ) )   // (a feast with stalls of its own)
                spotOfMarket = marketSpot( track, m_calendar, rule.m_is, j );
            const bool market = spotOfMarket.m_line != nullptr;
            if ( spotOfMarket.m_stall )
            {
                const MarketLine &line = *spotOfMarket.m_line;
                const float       l = side * ( A.m_edge + 3.4f );
                const float       h = rowY( landRow( j ), l ) - at( A, l, 0.0f ).y;
                const Color       keys[3] = { line.m_a, line.m_b, Color{ 255, 224, 160, 255 } };
                const float       yaw = A.m_heading + ( side > 0.0f ? 0.0f : Tau * 0.5f );
                const size_t      which =
                    static_cast<size_t>( spotOfMarket.m_index + ( side > 0.0f ? 2 : 0 ) ) % line.m_stalls.size();
                for ( const std::string *name : { &line.m_stalls[which], &line.m_buyers } )
                    if ( const int v = landmarkByName( *name ); v >= 0 )
                        ( name == &line.m_buyers ? scenery : props )
                            .append( models.prop( PropKindE::LANDMARK, static_cast<uint64_t>( v ) ), at( A, l, h ), yaw,
                                     1.0f, 1.0f, keys, &A.m_season );
                c.m_colliders.push_back( { sj, l, 1.2f } );
            }

            // (inSegment: how far into the segment, 0..1; less than 0 where chance says)
            // style: its country's own buildings in the place of the general one, if any.
            auto place = [&]( const PropRule &pr, uint64_t key, float dist, int plotRow, float inSegment, const BuildingStyle *style )
            {
                const bool onPlot = plotRow >= 0;
                const bool inRow = style && onPlot && plotRow == 0 && plots.m_city;   // its front at the pavement
                // Room for the town's large piece.
                for ( long d = -5; d <= 5 && pr.m_perStage == 0 && dist < 26.0f; ++d )
                    if ( centreAt( j + d, side ) )
                        if ( const Festival *f = festivalHere( j + d );
                             f && !f->m_centre.m_shape.empty() && f->m_centre.m_shape != "ARCH" )
                            return;
                if ( pr.m_seasons && !( pr.m_seasons & seasonBit( A.m_season ) ) ) return;   // a stand out of season
                if ( pr.m_when.any() && !holds( pr.m_when, m_calendar.at( track, sj ) ) ) return;   // or not its time
                if ( market && dist < 8.0f && pr.m_perStage == 0 ) return;   // a market's stalls have the spot
                if ( pr.m_perStage == 0 && rule.m_park != ParkE::NONE && parkClear( side, dist ) ) return;
                // A waterfront has its own things; only what floats far out still comes, and not into a canal.
                if ( const FrontLook *front = landRow( j ).m_front[side < 0.0f ? 0 : 1];
                     front && ( !pr.m_onWater || front->m_canal > 0.0f ) )
                    return;
                // What floats keeps clear of the bank; a landmark in the water may stand close to a town's quay, and is
                // never left out for being meant to stand too near. (The places' own floating shapes stand as near as the data says.)
                const FrontLook *quay = landRow( j ).m_front[side < 0.0f ? 0 : 1];
                const bool       ownShape = pr.m_perStage > 0 || ( pr.m_kind == PropKindE::LANDMARK && pr.m_variant >= 0 );
                const float      afloat = quay && ownShape ? quay->m_width + 6.0f : 35.0f;
                if ( pr.m_onWater && pr.m_perStage > 0 ) dist = std::max( dist, afloat + 0.5f );
                const float h2 = inSegment >= 0.0f ? inSegment : hashFloat( key + 2, static_cast<uint64_t>( j ) );
                if ( pr.m_perStage == 0 && !lifePlans.empty() &&
                     lifeReserved( side < 0.0f ? -1 : 1, sj + static_cast<double>( h2 * SegmentLength ), dist ) )
                    return;   // a scene of village or field life has the spot
                // Nothing scattered stands in the way of a side street (SideStreet.h).
                if ( plots.m_city && !onPlot && pr.m_perStage == 0 && dist < SideDepth )
                {
                    const long   first = plot - ( plot % 4 );
                    const double here2 = sj + static_cast<double>( h2 * SegmentLength );
                    for ( long p : { first, first + 4 } )
                        if ( std::abs( here2 - ( static_cast<double>( p * plotSegs + plotSegs / 2 ) * SegmentLength + 2.5 ) ) <
                             SideHalfTaken )
                            return;
                }
                const float h3 = hashFloat( key + 3, static_cast<uint64_t>( j ) );
                const float h4 = hashFloat( key + 4, static_cast<uint64_t>( j ) );
                const float waterSide = side < 0 ? A.m_terrain.m_waterLeft : A.m_terrain.m_waterRight;
                const float shoreLevel = A.m_terrain.m_seaLevel + A.m_seg->m_trench;
                // Where the land meets the water on this side (the lateral offset), or -1: the water is not drawn here
                // (a fork, a runway, a tunnel).
                auto waterLine = [&]()
                {
                    const LandRow &row = landRow( j );
                    const int      s = side < 0.0f ? 0 : 1;
                    for ( int k = 0; k + 1 < LandRows; ++k )
                        if ( row.m_height[s][k] > shoreLevel && row.m_height[s][k + 1] <= shoreLevel )
                            return lerpf( std::abs( row.m_lateral[s][k] ), std::abs( row.m_lateral[s][k + 1] ),
                                          ( row.m_height[s][k] - shoreLevel ) /
                                              std::max( 0.01f, row.m_height[s][k] - row.m_height[s][k + 1] ) );
                    return -1.0f;
                };
                // How far from the road's edge something may stand on a side with water: not far out on the water
                // (the places keep the sea off their land), but what stands by the sea (a lighthouse, a tower) goes as
                // far as the land does, less its reach (set below) and 2 m.
                float landLimit = rule.m_ice || rule.m_tide ? 1e9f : 12.0f, coastDist = -1.0f;
                if ( pr.m_coast && !pr.m_shore && !pr.m_onWater && waterSide > 0.5f && shoreLevel >= -8.0f )
                {
                    const float edge = waterLine();
                    if ( edge > 0.0f )
                    {
                        coastDist = edge - A.m_edge;
                        landLimit = coastDist - 2.0f;
                    }
                }
                // Whether something may stand this far from the road here.
                auto clear = [&]( float d )
                {
                    if ( pr.m_onWater )
                    {
                        if ( waterSide < 0.5f || d < afloat ) return false;
                    }
                    else if ( waterSide > 0.5f && d > landLimit && !pr.m_shore )
                    {
                        return false;
                    }
                    if ( railed && d < 2.0f ) return false;
                    // Nothing on land that lies under the water of a pass.
                    if ( A.m_overWater && rowY( landRow( j ), side * ( A.m_edge + d ) ) < A.m_sheet + 0.6f ) return false;
                    if ( motorwayTakes( track, j, side, d ) ) return false;   // a barrier's bank, a slip road, a bridge
                    // Nothing in the air over a canyon or inside a rock wall (Relief.h).
                    if ( reliefTakes( track, j, side * ( A.m_edge + d ), A.m_edge, 1.0f ) ) return false;
                    if ( ( tunnel && d < 7.0f ) || ( bridge && d < 4.0f ) ) return false;
                    const float lateral = side * ( A.m_edge + d );
                    if ( viaduct && std::abs( lateral - railL ) < 7.0f ) return false;
                    if ( onRails( j, lateral, 0.0f ) ) return false;
                    if ( reachHere > 0.0f && std::abs( lateral ) > reachHere - 3.0f ) return false;   // the next leg's land
                    if ( hasRunway &&
                         std::abs( sj + static_cast<double>( h2 * SegmentLength ) - runwayS ) < RunwayHalf + 130.0 &&
                         lateral * runwaySide > A.m_edge + RunwayNear - 30.0f &&
                         std::abs( lateral ) < A.m_edge + RunwayNear + RunwayLength + 40.0f )
                        return false;   // the runway's ground
                    if ( hasRunway && std::abs( sj + static_cast<double>( h2 * SegmentLength ) - runwayS ) < 12.0 &&
                         lateral * runwaySide < 0.0f && std::abs( lateral ) < A.m_edge + 320.0f )
                        return false;   // the approach lights
                    // Nothing where the other carriageway of a fork turns away (it is decided before this is baked).
                    if ( forkLand && ( fork.m_chosen == 0 || side * static_cast<float>( -fork.m_chosen ) > 0.0f ) )
                    {
                        const float bx = branchX( std::clamp( u, ForkMedian, ForkMedian + ForkPeel ) );
                        if ( std::abs( lateral - bx ) < carriage + 14.0f || std::abs( lateral ) < std::abs( bx ) + 14.0f )
                            return false;
                    }
                    // Not in a pond.
                    if ( !pr.m_onWater )
                    {
                        const LandRow &w = landRow( j );
                        const int      s = side < 0.0f ? 0 : 1;
                        for ( int k = 1; k <= 4; ++k )
                            if ( std::abs( lateral ) >= std::abs( w.m_lateral[s][k] ) &&
                                 std::abs( lateral ) < std::abs( w.m_lateral[s][k + 1] ) && pondAt( j, s, k ) )
                                return false;
                    }
                    return true;
                };
                // What reaches into the water stands where the land meets it, and only where that is not far below
                // the road (not under a cliff).
                if ( pr.m_shore )
                {
                    if ( waterSide < 0.5f || shoreLevel < -8.0f ) return;
                    const float edge = waterLine();
                    if ( edge < 0.0f ) return;
                    dist = std::max( 1.0f, edge - A.m_edge - 1.0f );
                }
                if ( !clear( dist ) ) return;
                // The terrace hill is for places without real terraces, and only for ground that is nearly level
                // under all of it: on a slope its slabs would stick out into the air.
                if ( pr.m_kind == PropKindE::TERRACES )
                {
                    const FieldRule *fields = fieldRule( rule.m_is );
                    if ( fields && ( fields->m_layout == FieldLayoutE::TERRACES || fields->m_layout == FieldLayoutE::PADDIES ) ) return;
                    float low = 1e9f, high = -1e9f;
                    for ( long along = -4; along <= 4; along += 2 )
                        for ( float out : { -26.0f, -13.0f, 0.0f, 13.0f, 26.0f } )
                        {
                            const long  at4 = std::clamp( j + along, i0, i0 + ChunkSegments - 1 );
                            const float y = groundY( at4, 0.5f, side * ( A.m_edge + std::max( 0.0f, dist + out ) ) );
                            low = std::min( low, y ), high = std::max( high, y );
                        }
                    if ( high - low > 1.5f && pr.m_goal <= 0.0f ) return;
                }
                // Where the town plants trees at its kerbs, none of the scattered ones stands on the pavement.
                if ( isTree( pr.m_kind ) && plots.m_city && dist < landRow( j ).m_pave[side < 0.0f ? 0 : 1] + 1.0f &&
                     !streetStyle( rule ).m_trees.empty() )
                    return;
                using KindT = PropKindE;
                const KindT kind = pr.m_kind;
                bool        tall = false;
                // The places' own landmarks and stands (the shapes of the data files) and every other structure that
                // keeps its place (towers, pylons, pyramids, ruins) stand on their base like houses.
                const bool landmark = keepsItsPlace( kind );
                const bool building = !pr.m_onWater && !pr.m_climb && !pr.m_shore &&
                                      ( landmark || ( pr.m_perStage == 0 && ( plotted( kind, tall ) ||
                                                                              standsOnFootprint( kind ) ) ) );
                // The forest's wall hides what would stand behind it.
                if ( forestD > 0.0f && !building && pr.m_perStage == 0 && dist > forestD - 4.0f ) return;
                if ( close > 0.0f && building && pr.m_perStage == 0 && !railed ) return;   // (no loose house among its trunks)
                // No trees above the tree line, fewer just below it.
                const float line = landRow( j ).m_treeLine;
                if ( isTree( kind ) && line < 1e8f )
                {
                    const float alt = static_cast<float>( c.m_origin.m_y ) + groundY( j, h2, side * ( A.m_edge + dist ) );
                    if ( hashFloat( key + 21, static_cast<uint64_t>( j ) ) < smoothstepf( line - 300.0f, line, alt ) )
                        return;
                }
                float yaw = A.m_heading + h3 * Tau;
                switch ( kind )
                {
                case PropKindE::FENCE:
                case PropKindE::STONE_WALL:
                case PropKindE::TORII: yaw = A.m_heading; break;
                case PropKindE::PUMPKIN:
                case PropKindE::GRAVESTONE: yaw = A.m_heading + ( h3 - 0.5f ) * 0.8f; break;
                case PropKindE::BILLBOARD: yaw = A.m_heading - side * 0.35f; break;
                case PropKindE::MAILBOX: yaw = A.m_heading + side * Tau * 0.25f; break;
                case PropKindE::CRANE: yaw = side < 0 ? A.m_heading : A.m_heading + Tau * 0.5f; break;
                case PropKindE::NEON_TOWER:
                case PropKindE::CABIN:
                case PropKindE::BARN:
                case PropKindE::SNOW_HOUSE:
                case PropKindE::HUT:
                case PropKindE::HOUSE: yaw = A.m_heading + side * Tau * 0.25f + ( h3 - 0.5f ) * 0.4f; break;
                case PropKindE::WINDMILL: yaw = A.m_heading + Tau * 0.5f + ( h3 - 0.5f ) * 0.8f; break;
                default:
                    // Fronts (+x) to the road: the road lies to the left of things on the right.
                    if ( models.facing( kind ) == FacingE::ROAD )
                        yaw = A.m_heading + ( side < 0 ? Tau * 0.5f : 0.0f ) + ( h3 - 0.5f ) * 0.3f;
                    else if ( models.facing( kind ) == FacingE::ALONG )
                        yaw = A.m_heading;
                    else if ( onPlot )
                        yaw = A.m_heading + Tau * 0.25f * std::floor( h3 * 4.0f ) + ( h3 - 0.5f ) * 0.1f;
                    break;
                }
                // A place's own shapes face the road with their fronts (+x), a little askew, unless they turn as they
                // will (boats, animals, trees, round things); what reaches into the water turns its front out over it,
                // what climbs a slope its back uphill; what brings its own water on its front side turns its back to
                // the road, the water behind it.
                const bool local = kind == KindT::LANDMARK && pr.m_perStage == 0 && pr.m_variant >= 0;
                if ( local && !pr.m_free )
                    yaw = A.m_heading + ( ( side < 0 ) != ( pr.m_shore || pr.m_away ) ? Tau * 0.5f : 0.0f ) +
                          ( h3 - 0.5f ) * ( pr.m_climb || pr.m_shore ? 0.1f : 0.35f );
                if ( style ) yaw = A.m_heading + ( side < 0 ? Tau * 0.5f : 0.0f ) + ( inRow ? 0.0f : ( h3 - 0.5f ) * 0.12f );
                const KindT  model = style ? KindT::LANDMARK : kind;
                // Which species a general tree or bush is in this land (data/flora.txt). A colour the place gives its prop
                // stands; a wood keeps together: most trees of a stretch are of one kind.
                int species = -1;
                if ( !style && !pr.m_a.a )
                {
                    const uint64_t stretch = seed ^ ( static_cast<uint64_t>( kind ) * 977u + ( side > 0.0f ? 13u : 0u ) );
                    float          roll = hashFloat( key + 91, static_cast<uint64_t>( j ) );
                    if ( hashFloat( key + 92, static_cast<uint64_t>( j ) ) < 0.55f )
                        roll = hashFloat( stretch, static_cast<uint64_t>( j / 36 ) );
                    species = floraPick( rule, kind, roll );
                }
                const float  scale = style ? 1.0f : lerpf( pr.m_scaleMin, pr.m_scaleMax, h4 );
                const float  bright = 0.88f + 0.24f * hashFloat( key + 5, static_cast<uint64_t>( j ) );
                const Color *defaults = models.keys( model );
                Color        keys[3] = {};
                if ( defaults )
                {
                    keys[0] = pr.m_a.a ? pr.m_a : defaults[0];
                    keys[1] = pr.m_b.a ? pr.m_b : defaults[1];
                    keys[2] = pr.m_c.a ? pr.m_c : defaults[2];
                    if ( pr.m_pastel )
                        keys[0] = Pastels[hash64( key + 7 + static_cast<uint64_t>( j ) ) % std::size( Pastels )];
                    if ( style && !style->m_walls.empty() )
                        keys[0] = style->m_walls[hash64( key + 8 + static_cast<uint64_t>( j ) ) % style->m_walls.size()];
                    if ( style && !style->m_roofs.empty() )
                        keys[1] = style->m_roofs[hash64( key + 9 + static_cast<uint64_t>( j ) ) % style->m_roofs.size()];
                }
                uint64_t variant = pr.m_variant >= 0 ? static_cast<uint64_t>( pr.m_variant )
                                                     : hash64( key + 6 + static_cast<uint64_t>( j ) );
                // Hedges clipped, or wild with blossom where the country lets them grow (the fourth and fifth form).
                if ( kind == PropKindE::HEDGE ) variant = fieldWildHedges( rule.m_is ) ? 3 + variant % 2 : variant % 3;
                // Warning signs in the country's shape: a yellow diamond, a white or a yellow triangle bordered red, a yellow
                // one bordered black.
                static const uint64_t warnShape[] = { 5, 10, 0, 15 };
                if ( style ) variant = static_cast<uint64_t>( style->pick( hash64( key + 6 + static_cast<uint64_t>( j ) ) ) );
                if ( kind == PropKindE::WARNING_SIGN )
                    variant = variant % 5 + warnShape[std::min<size_t>( signs.m_warn, 3 )];
                // Deciduous trees, bushes, hedges and vines turn, lose their leaves and some blossom; the rest only takes the
                // snow.
                const bool turns = kind == KindT::OAK || kind == KindT::BUSH || kind == KindT::BIRCH ||
                                   kind == KindT::POPLAR || kind == KindT::BROADLEAF || kind == KindT::SHRUB ||
                                   kind == KindT::HEDGE || kind == KindT::VINE_ROW || kind == KindT::FERN ||
                                   kind == KindT::FLOWER_BUSH;
                const bool blooms = kind == KindT::BROADLEAF || kind == KindT::BUSH || kind == KindT::SHRUB;
                SeasonLook look = A.m_season;
                if ( !turns ) look.m_autumn = look.m_bare = look.m_spring = 0.0f;
                const float        h = hashFloat( key + 13, static_cast<uint64_t>( j ) );
                const float        pick = blooms ? h : 0.3f + 0.7f * h;
                const int          twin = static_cast<int>( variant & 1u );
                // Where snow lies nothing flowers and no fern or fresh leaf stands; lupins and flower bushes keep to their
                // months. A deciduous tree of winter is bare: boughs and twigs, no crown.
                const int  month = monthOf( m_seasons.dateAt( sj ) ), northern = floraLocalMonth( month, rule );
                const bool snowed = !style && ( floraWhiteGround( rule ) ||
                                                std::max( { A.m_season.m_winter, 0.85f * landRow( j ).m_snowCover,
                                                            snowAt( j, static_cast<float>( c.m_origin.m_y ) +
                                                                           groundY( j, h2, side * ( A.m_edge + dist ) ) ) } ) > 0.4f );
                if ( !style )
                {
                    if ( snowed && ( kind == KindT::FERN || kind == KindT::BANANA || kind == KindT::FLOWER_BUSH ) && species < 0 )
                        return;
                    if ( kind == KindT::LUPIN && ( snowed || northern < 4 || northern > 7 ) ) return;
                }
                // Autumn trees, cherries and snow pines follow the calendar, not their paint: green from May to early
                // September, turned in late September and October, bare from November to April; snow on the pine only
                // in the cold months or where it lies.
                SeasonLook season = A.m_season;
                bool       pineSnow = false;
                if ( !style && ( kind == KindT::AUTUMN_TREE || kind == KindT::CHERRY || kind == KindT::SNOW_PINE ) )
                {
                    float p = m_seasons.dateAt( sj );
                    if ( northern != month ) p = std::fmod( p + 0.5f, 1.0f );
                    season.m_autumn = p < 0.835f ? smoothstepf( 0.695f, 0.735f, p ) : 0.0f;
                    season.m_bare = p >= 0.835f || p < 0.33f ? 1.0f : 0.0f;
                    season.m_spring = p >= 0.33f && p < 0.39f ? 0.6f : 0.0f;
                    pineSnow = kind == KindT::SNOW_PINE && ( snowed || A.m_season.m_winter > 0.3f || p >= 0.835f || p < 0.21f );
                    static const int maple = floraByName( "sugar maple" ), cherry = floraByName( "cherry" ),
                                     spruce = floraByName( "norway spruce" );
                    if ( kind == KindT::AUTUMN_TREE && species < 0 ) species = maple;
                    if ( kind == KindT::CHERRY && species < 0 ) species = cherry;
                    if ( kind == KindT::SNOW_PINE && species < 0 && !pineSnow ) species = spruce;
                }
                const bool bare = !style && season.m_bare > 0.5f &&
                                  ( species >= 0 ? !floraSpecies()[static_cast<size_t>( species )].m_evergreen &&
                                                       !floraBlooms( floraSpecies()[static_cast<size_t>( species )], month, rule )
                                                 : bareProxy( kind ) >= 0 );
                if ( bare && species < 0 ) species = bareProxy( kind );
                const bool         keyed = species >= 0 || defaults != nullptr;
                const MeshBuilder &full = bare           ? floraBare( species, twin, FloraLodE::MID )
                                          : species >= 0 ? floraMesh( species, twin, FloraLodE::MID )
                                                         : models.prop( model, variant );
                if ( species >= 0 )
                {   // A species takes its colours from the month and the season itself.
                    look = season;
                    floraColours( floraSpecies()[static_cast<size_t>( species )], month, rule, look, h, keys );
                    if ( pineSnow ) look.m_winter = std::max( look.m_winter, 0.95f );
                }
                const Vector3      ext = Vector3Scale( extentOf( full ), scale );
                // A ground line: nothing on it, and no house's plot reaches across it.
                if ( !pr.m_onWater && ( onRails( j, side * ( A.m_edge + dist ), std::max( ext.x, ext.z ) ) ||
                                        ( onPlot && railSide( j, side ) &&
                                          dist + ext.x > std::abs( railLateral( track, *railOf( j ), sj ) ) - A.m_edge - 7.0f ) ) )
                    return;
                // Nothing of it on the road: facing the road, its front (from some a walkway reaches far); turned as
                // it will, its longest reach.
                // What reaches into the water or up a slope: the side towards the road of its foot (behind a pier,
                // in front of a funicular); one by the water that would reach the road stays away.
                float reach = pr.m_free ? std::max( ext.x, ext.z ) : ext.x;
                if ( pr.m_shore || pr.m_climb )
                {
                    const std::pair<Vector3, Vector3> &foot = baseOf( full );
                    reach = scale * ( pr.m_shore ? foot.second.x - foot.first.x : foot.first.x + foot.second.x );
                }
                else if ( pr.m_away && !pr.m_free )
                {
                    // Turned round: the side towards the road is the back of its foot.
                    const std::pair<Vector3, Vector3> &foot = baseOf( full );
                    reach = scale * ( foot.second.x - foot.first.x );
                }
                if ( coastDist > 0.0f )
                {
                    landLimit = coastDist - reach - 2.0f;
                    if ( dist > landLimit ) return;   // beyond where its land ends
                }
                // A wide species stands back far enough that no crown hangs far over the shoulder, or stays away.
                if ( species >= 0 && reach > dist + 0.5f )
                {
                    if ( !clear( reach - 0.5f ) ) return;
                    dist = reach - 0.5f;
                }
                if ( local && reach > dist - 0.5f )
                {
                    if ( pr.m_shore || !clear( reach + 1.0f ) ) return;
                    dist = reach + 1.0f;
                }
                // Where the road runs between banks of snow, snow lies on the roofs and the trees as well; and a tree or a
                // bush stands in it wherever the ground's own cover does (above the season's snow line).
                look.m_winter = std::max( look.m_winter, 0.85f * landRow( j ).m_snowCover );
                if ( isTree( kind ) || blooms || turns || species >= 0 )
                    look.m_winter = std::max( look.m_winter, snowAt( j, static_cast<float>( c.m_origin.m_y ) +
                                                                            groundY( j, h2, side * ( A.m_edge + dist ) ) ) );
                // A building's walls where they meet the ground: the middle of their box and its half sizes.
                Vector3 mid{}, base = ext;
                if ( building )
                {
                    mid = Vector3Scale( baseOf( full ).first, scale );
                    base = Vector3Scale( baseOf( full ).second, scale );
                }

                // A mountain keeps off the whole road round about: where the road bends towards it, it stands further out.
                if ( const float broad = std::max( ext.x, ext.z ); broad > 40.0f )
                {
                    bool free = false;
                    for ( int go = 0; go < 4 && !free; ++go )
                    {
                        const Vector3 middle = at( A, side * ( A.m_edge + dist ), 0.0f );
                        float         gap = 1e9f;
                        for ( long k = std::max( track.firstIndex(), j - 60 ); k <= std::min( track.endIndex() - 1, j + ReliefAhead ); k += 3 )
                        {
                            const Vector3 road = relativeTo( track.segment( k ).m_pos, c.m_origin );
                            gap = std::min( gap, std::hypot( road.x - middle.x, road.z - middle.z ) );
                        }
                        free = gap > broad + A.m_edge + 6.0f;
                        if ( !free ) dist += broad + A.m_edge + 10.0f - gap;
                    }
                    if ( !free || ( coastDist > 0.0f && dist > landLimit ) ) return;
                }
                // A building needs ground that does not climb much under its walls: where it does, it moves back or forth,
                // or stays away.
                float d = dist, lo = 0.0f, hi = 0.0f;
                if ( building )
                {
                    footing( d, yaw, mid, base, h2, lo, hi );
                    if ( inRow && hi - lo > 2.0f * MaxSpread ) return;   // too steep: a gap in the row
                    if ( hi - lo > MaxSpread && !landmark && !inRow )
                    {
                        bool moved = false;
                        // Back from the road at will; towards it only while its walls keep well clear of the shoulder.
                        const float reachOut = std::max( ext.x, ext.z );
                        for ( float step : { 5.0f, -5.0f, 10.0f, -10.0f } )
                        {
                            float a = 0.0f, b = 0.0f;
                            if ( step < 0.0f && dist + step < reachOut + 3.0f ) continue;
                            if ( !clear( dist + step ) ) continue;
                            footing( dist + step, yaw, mid, base, h2, a, b );
                            if ( b - a > MaxSpread ) continue;
                            d = dist + step;
                            lo = a;
                            hi = b;
                            moved = true;
                            break;
                        }
                        if ( !moved ) return;
                    }
                }
                const float  lateral = side * ( A.m_edge + d );
                if ( reliefTakes( track, j, lateral, A.m_edge, 0.7f * std::max( ext.x, ext.z ) ) ) return;
                // On the strip before a canyon's rim few trees stand: they would hide the view.
                const ReliefAt brink = reliefAt( track, j, side < 0.0f ? 0 : 1 );
                if ( brink.m_f > 0.5f && brink.m_side->m_type == ReliefE::GORGE && d < brink.m_side->m_start &&
                     ( isTree( kind ) || building ) && hashFloat( key + 131, static_cast<uint64_t>( j ) ) < 0.8f )
                    return;
                const double ps = sj + h2 * SegmentLength;
                Vector3      pos = Vector3Lerp( at( A, lateral, 0.0f ), at( B, lateral, 0.0f ), h2 );
                // On ground that climbs under it a building stands on a terrace of earth, half in the slope; on ground
                // nearly level it stands on the lowest of it.
                // (Nothing as wide as a hill gets a terrace: it stands on the lowest ground under it.)
                bool terrace = building && ( hi - lo > 0.25f || inRow ) && std::max( base.x, base.z ) <= 20.0f;
                // How its part of the world builds on a slope: bases of stone under many houses of Europe (the Alps,
                // the Mediterranean) and East Asia, of plaster in Arabia and Latin America; houses on stilts in
                // Southeast Asia, Oceania and on the islands; earth elsewhere. A town's buildings stand on stone.
                UnderE under = UnderE::EARTH;
                Color  stone = { 132, 126, 118, 255 };
                if ( building && !pr.m_onWater && std::max( base.x, base.z ) <= 20.0f )
                {
                    const FleetE region = rule.m_country ? signs.m_fleet : FleetE::COUNT;
                    const float  share = hashFloat( key + 29, static_cast<uint64_t>( j ) );
                    float        walled = 0.2f, stilted = 0.0f;
                    switch ( region )
                    {
                    case FleetE::EUROPE: walled = 0.55f; break;
                    case FleetE::EAST_ASIA:
                        walled = 0.6f;
                        stone = Color{ 104, 102, 100, 255 };
                        break;
                    case FleetE::BRITISH: walled = 0.4f; break;
                    case FleetE::ARABIA:
                    case FleetE::LATIN:
                    case FleetE::SOUTH_ASIA:
                        walled = 0.5f;
                        stone = lerpColor( sf.m_shoulder, Color{ 226, 214, 190, 255 }, 0.7f );
                        break;
                    case FleetE::SOUTHEAST_ASIA:
                        walled = 0.15f;
                        stilted = 0.55f;
                        break;
                    case FleetE::OCEANIA:
                    case FleetE::ISLANDS:
                        walled = 0.15f;
                        stilted = 0.3f;
                        break;
                    default: break;
                    }
                    const bool house = onPlot && !plots.m_city && !tall && std::max( base.x, base.z ) <= 9.0f;
                    if ( ( onPlot && plots.m_city ) || tall )
                        under = UnderE::STONE;
                    else if ( house && share < stilted )
                        under = UnderE::STILTS;
                    else if ( share < stilted + walled )
                        under = UnderE::STONE;
                }
                // On the ice no house has a base of stone: a drift of snow (on bare ground: earth) runs out under it.
                if ( rule.m_piste ) under = UnderE::EARTH;
                // Colonies, camps and the like ("drape") stand on no floor at all: each foot on the ground under it.
                const long dataShape = static_cast<long>( variant ) - compiledLandmarks();
                const bool drape = kind == KindT::LANDMARK && !pr.m_onWater && !pr.m_shore && !pr.m_climb && dataShape >= 0 && dataShape < static_cast<long>( dataShapes().size() ) &&
                                   drapedShape( dataShapes()[static_cast<size_t>( dataShape )] );
                float climb = 0.0f;   // the slope it climbs (rise per metre away from the road)
                if ( pr.m_onWater )
                {
                    const int si = side < 0.0f ? 0 : 1;   // along a town's quay the water stands higher
                    pos.y = at( A, lateral, landRow( j ).m_front[si] ? landRow( j ).m_frontWater[si]
                                                                     : A.m_terrain.m_seaLevel + A.m_seg->m_trench ).y;
                }
                else if ( pr.m_shore )
                {
                    pos.y = at( A, lateral, shoreLevel ).y + 0.02f;   // its foot at the water (its own water on it)
                }
                else if ( pr.m_climb )
                {
                    // Up the land behind it: only where it climbs away from the road, steeply enough.
                    const float g0 = groundY( j, h2, lateral ), g1 = groundY( j, h2, lateral + side * ext.x );
                    climb = ( g1 - g0 ) / std::max( 1.0f, ext.x );
                    if ( climb < 0.15f || climb > 1.2f ) return;
                    pos.y = g0 - 0.15f;
                }
                else if ( building )
                {
                    // On stilts over the highest of the ground; else half in the slope, or on the lowest of level ground.
                    // Never high on a mound: what cannot move off a steep slope (a landmark) stands at most a storey's
                    // half over the lowest ground under it, the rest of it built into the slope.
                    // In a town's first row the ground floor lies level with the pavement.
                    pos.y = under == UnderE::STILTS ? hi + 0.7f
                            : inRow && pave.m_width > 0.0f
                                ? groundY( j, h2, side * ( A.m_edge + pave.m_width - 0.1f ) )
                            : terrace               ? std::min( lerpf( lo, hi, 0.5f ), lo + MaxSpread * 0.5f )
                                                    : lo;
                }
                else
                {
                    // Sunk a little where the ground slopes, so no foot hangs in the air.
                    const float slope =
                        std::abs( groundY( j, h2, lateral + 1.0f ) - groundY( j, h2, lateral - 1.0f ) ) * 0.5f;
                    pos.y = groundY( j, h2, lateral ) - std::min( 0.6f, 0.4f * slope + 0.03f );
                    // A mountain, a mesa or a rock tower on a slope: its foot reaches the ground all round, so it stands on
                    // the lowest ground under its rim (else its valley side would hang in the air).
                    if ( ext.y > 10.0f && !isTree( kind ) && species < 0 )
                    {
                        const std::pair<Vector3, Vector3> &foot = baseOf( full );
                        const Vector3 L = Vector3Negate( headingRight( yaw ) ), F = headingForward( yaw );
                        const float   rx = foot.second.x * scale, rz = foot.second.z * scale;
                        if ( std::max( rx, rz ) > 4.0f )
                        {
                            float low = pos.y;
                            for ( int k = 0; k < 8; ++k )
                            {
                                const float a = 0.7853982f * static_cast<float>( k );
                                const float x = foot.first.x * scale + rx * std::cos( a ), z = foot.first.z * scale + rz * std::sin( a );
                                low = std::min( low, groundAt( j, h2, lateral, Vector3Add( Vector3Scale( L, x ), Vector3Scale( F, z ) ) ) );
                            }
                            pos.y = std::max( low - 0.2f, pos.y - 0.6f * ext.y );
                        }
                    }
                }

                if ( drape )
                {
                    terrace = false;
                    pos.y = groundY( j, h2, lateral ) - 0.03f;
                }
                // In a terraced field what stands there stands on the step, not inside it.
                if ( !pr.m_onWater && !pr.m_shore && !pr.m_climb && !inRow )
                {
                    const int      si = side < 0.0f ? 0 : 1;
                    const LandRow &row = landRow( j );
                    for ( int k = FieldFirstBand; k <= FieldLastBand && k + 1 < LandRows; ++k )
                    {
                        const float l0 = std::abs( row.m_lateral[si][k] ), l1 = std::abs( row.m_lateral[si][k + 1] ),
                                    l = std::abs( lateral );
                        if ( l < l0 || l >= l1 ) continue;
                        const Field &there = fieldOfChunk( j, si, k );
                        if ( there.m_rule )
                            pos.y += fieldTerraceLift( there, fieldQuad( j, si, k ), h2, ( l - l0 ) / ( l1 - l0 ) );
                        break;
                    }
                }

                // Up close in full; from afar (and deep beside the road) lighter; landmarks always in full.
                const MeshBuilder &far = bare                 ? floraBare( species, twin, FloraLodE::FAR )
                                         : species >= 0       ? floraMesh( species, twin, FloraLodE::FAR )
                                         : pr.m_perStage > 0 ? full
                                                             : models.propFar( model, variant );
                // Trees and bushes close by are round; further out the lighter forms do, so that a forest stays cheap.
                // (A hedge is one long body: the round form, a row of balls, is not taken.)
                const MeshBuilder &near = d > LodLateral                ? far
                                          : d > RoundReach             ? full
                                          : bare                       ? floraBare( species, twin, FloraLodE::NEAR )
                                          : species >= 0               ? floraMesh( species, twin, FloraLodE::NEAR )
                                          : kind == PropKindE::HEDGE   ? full
                                                                       : models.propRound( model, variant );
                const size_t       n0 = scenery.vertexCount(), f0 = sceneryFar.vertexCount();
                if ( rule.m_piste && near.triangleCount() )
                    c.m_standing.push_back( { ps, d, ext.y, side < 0.0f ? -1 : 1, kind == KindT::LANDMARK ? static_cast<long>( variant ) : -1 } );
                if ( near.triangleCount() )
                    scenery.append( near, pos, yaw, scale, bright, keyed ? keys : nullptr, &look, pick );
                // What weather, age and traffic have left on a house's walls (data/upkeep.txt); landmarks stay as built.
                bool      towering = false;
                const bool aHouse = building && ( style || ( !landmark && plotted( kind, towering ) ) );
                HouseWear  worn;
                if ( aHouse )
                {
                    worn = upkeepHouse( upkeepOf( rule ), hash64( key + 101 + static_cast<uint64_t>( j ) ),
                                        upkeepPeels( model, variant ) );
                    if ( near.triangleCount() ) scenery.wear( n0, &near, pos.y, worn, d <= LodLateral );
                }
                // Ivy up the trunk, lianas hanging from the crown (data/flora.txt, "floor").
                if ( species >= 0 && ivyLeft > 0 && d <= LodLateral && near.triangleCount() )
                {
                    const FloraFloor   &floor = floraFloor( rule );
                    const FloraSpecies &tree = floraSpecies()[static_cast<size_t>( species )];
                    const uint64_t      vine = hash64( key + 7919 + static_cast<uint64_t>( j ) );
                    const float         ivy = floor[FloorE::IVY], liana = floor[FloorE::LIANA];
                    if ( tree.m_trunk > 1.0f && hashFloat( vine, 1 ) < std::max( ivy, liana ) && A.m_season.m_winter < 0.4f )
                    {
                        const float  girth = clampf( tree.m_height * 0.027f, 0.07f, 0.42f ) * scale;
                        const float  top = tree.m_trunk * scale * 0.95f;
                        const size_t first = scenery.vertexCount();
                        const Color  dark = { 40, 88, 40, 255 }, light = { 74, 128, 52, 255 };
                        for ( int k = 0; k < 6; ++k )
                        {
                            auto rim = [&]( int i, float y, float out )
                            {
                                const float a = Tau * static_cast<float>( i % 6 ) / 6.0f;
                                return Vector3{ pos.x + std::cos( a ) * out, pos.y + y, pos.z + std::sin( a ) * out };
                            };
                            const float high = top * ( 0.6f + 0.45f * hashFloat( vine, static_cast<uint64_t>( 2 + k ) ) );
                            scenery.tri3( rim( k + 1, 0.0f, girth * 1.9f ), rim( k, 0.0f, girth * 1.9f ), rim( k, high, girth * 1.25f ), dark, dark, light );
                            scenery.tri3( rim( k + 1, 0.0f, girth * 1.9f ), rim( k, high, girth * 1.25f ), rim( k + 1, high * 0.8f, girth * 1.3f ), dark, light, light );
                        }
                        for ( int k = 0; liana > 0.0f && k < 4; ++k )
                        {   // Strands from the crown.
                            const float   a = Tau * hashFloat( vine, static_cast<uint64_t>( 20 + k ) ), out = tree.m_width * scale * 0.3f;
                            const Vector3 up = { pos.x + std::cos( a ) * out, pos.y + top * 1.15f, pos.z + std::sin( a ) * out };
                            const float   drop = top * ( 0.5f + 0.5f * hashFloat( vine, static_cast<uint64_t>( 30 + k ) ) );
                            scenery.tri3( { up.x - 0.14f, up.y, up.z }, { up.x + 0.14f, up.y, up.z }, { up.x, up.y - drop, up.z }, light, light, dark );
                        }
                        scenery.leaves( first );
                        --ivyLeft;
                    }
                }
                if ( far.triangleCount() )
                {
                    sceneryFar.append( far, pos, yaw, scale, bright, keyed ? keys : nullptr, &look, pick );
                    if ( aHouse ) sceneryFar.wear( f0, &far, pos.y, worn, false );
                }
                const std::vector<PartModel> &moving = models.parts( model, variant );
                if ( !moving.empty() )
                {
                    // Its moving parts: near the road they are drawn on their own (the model has them at rest only in
                    // the far one), beyond LodLateral they stand at rest in the far model the near mesh took, and a
                    // far model of a stage's prop is the full one, which lacks them.
                    if ( &near == &full )
                        for ( size_t part = 0; part < moving.size(); ++part )
                        {
                            // (Each part of a shape starts elsewhere in its movement: a row of wheels is not in step.)
                            Mover mv{ pos, yaw, scale, std::fmod( h + 0.381966f * static_cast<float>( part ), 1.0f ), model,
                                      static_cast<uint32_t>( models.variantIndex( model, variant ) ),
                                      static_cast<uint32_t>( part ) };
                            if ( defaults && moving[part].m_keyed )
                            {
                                mv.m_keyed = true;
                                for ( int k = 0; k < 3; ++k ) mv.m_keys[k] = keys[k];
                            }
                            c.m_movers.push_back( mv );
                        }
                    if ( &far == &full )
                        for ( const PartModel &p : moving )
                            sceneryFar.append( p.m_mesh, pos, yaw, scale, bright, defaults ? keys : nullptr, &look, pick );
                }
                if ( building && d < LodLateral && lifeOut.m_peopleCount < lifeOut.m_cap )
                {
                    // A seller behind a roadside stand; a stork's nest on a village house's roof in spring and summer.
                    const Vector3 L = Vector3Negate( headingRight( yaw ) ), F = headingForward( yaw );
                    const long    shape = static_cast<long>( variant ) - compiledLandmarks();
                    if ( kind == KindT::LANDMARK && !seg.motorway() && shape >= 0 &&
                         shape < static_cast<long>( dataShapes().size() ) &&
                         lifeIsStand( dataShapes()[static_cast<size_t>( shape )].m_name ) && base.x <= 3.5f && base.z <= 6.0f )
                    {
                        const LifeContext ctx = lifeContext( j, side, ruleOfLife );
                        if ( hashFloat( key + 77, static_cast<uint64_t>( j ) ) < lifeShare( LifeKindE::SELLERS, ctx ) )
                        {
                            // Where a person would stand: behind the counter, else beside the stand away from the road.
                            const SellerSpot spot = sellerSpotOf( dataShapes()[static_cast<size_t>( shape )].m_name, full );
                            if ( spot.m_ok )
                            {
                                const float   x = spot.m_x * scale, z = spot.m_z * scale;
                                const Vector3 at0 = { pos.x + L.x * x + F.x * z, pos.y, pos.z + L.z * x + F.z * z };
                                lifeSeller( lifeOut, ctx, hash64( key + 79 + static_cast<uint64_t>( j ) ), at0,
                                            std::atan2( -L.x, L.z ) );
                                if ( tryOut )
                                    std::printf( "SELLER %s at %.0f m side %.0f, spot %.2f %.2f\n",
                                                 dataShapes()[static_cast<size_t>( shape )].m_name.c_str(),
                                                 static_cast<double>( j ) * SegmentLength, static_cast<double>( side ),
                                                 static_cast<double>( spot.m_x ), static_cast<double>( spot.m_z ) );
                            }
                        }
                    }
                    else if ( onPlot && !plots.m_city && !tall && kind != KindT::LANDMARK && ext.y > 4.0f &&
                              ext.y < 14.0f )
                    {
                        const LifeContext ctx = lifeContext( j, side, ruleOfLife );
                        if ( hashFloat( key + 80, static_cast<uint64_t>( j ) ) < lifeShare( LifeKindE::STORKS, ctx ) )
                            lifeStorkNest( scenery,
                                           hash64( key + 81 + static_cast<uint64_t>( j ) ),
                                           Vector3{ pos.x + L.x * mid.x + F.x * mid.z, pos.y + ext.y * 0.9f,
                                                    pos.z + L.z * mid.x + F.z * mid.z },
                                           yaw + Tau * 0.25f * std::floor( h3 * 4.0f ) );
                    }
                }
                if ( kind == KindT::BILLBOARD && d < LodLateral )
                {
                    // Where the country writes in its own script, many a billboard carries the place's name in it.
                    const BiomeE      town = track.stageBiome( static_cast<int>( stage ) );
                    const ScriptName *own = scriptName( town );
                    if ( own && biomeDef( town ).m_name && hashFloat( key + 27, static_cast<uint64_t>( j ) ) < 0.7f )
                    {
                        MeshBuilder board;
                        buildPlaceSign( board, biomeDef( town ).m_name, 0, 0.5f, 6.5f, false, own );
                        scenery.append( board, Vector3Add( pos, Vector3Scale( headingForward( yaw ), -0.3f * scale ) ), yaw,
                                        scale );
                    }
                }
                if ( drape )
                {
                    const float under0 = groundY( j, h2, lateral );
                    auto        lift = [&]( float x, float z )
                    { return groundAt( j, h2, lateral, Vector3{ x - pos.x, 0.0f, z - pos.z } ) - under0; };
                    scenery.drapeSince( n0, lift );
                    sceneryFar.drapeSince( f0, lift );
                }
                if ( climb > 0.0f )
                {
                    // Sheared to the slope: what stands on it stays upright, the track and the car follow the land.
                    const Vector3 away = Vector3Scale( A.m_right, side );
                    scenery.shearSince( n0, pos, away, climb );
                    sceneryFar.shearSince( f0, pos, away, climb );
                }
                if ( followsSlope( kind ) && !pr.m_onWater )
                {
                    // A fence or a row along the ground: tilted to its slope.
                    const Vector3 F = headingForward( yaw );
                    const float   len = std::max( 1.0f, ext.z );
                    const float   rise = groundAt( j, h2, lateral, Vector3Scale( F, len ) ) -
                                       groundAt( j, h2, lateral, Vector3Scale( F, -len ) );
                    scenery.shearSince( n0, pos, F, rise / ( 2.0f * len ) );
                    sceneryFar.shearSince( f0, pos, F, rise / ( 2.0f * len ) );
                }
                if ( building && !drape )
                {
                    // The foot of the walls a shade darker.
                    scenery.shadeBelow( n0, pos.y + 0.05f, 0.8f );
                    sceneryFar.shadeBelow( f0, pos.y + 0.05f, 0.8f );
                    {
                        // What the building stands on where the ground falls away under it (UnderE, chosen above): a
                        // base of stone or plaster under its walls, a terrace of earth in the land's colour, or both
                        // (the base at most a good metre high, the earth below it); a house on stilts stands on posts.
                        const Vector3 L = Vector3Negate( headingRight( yaw ) ), F = headingForward( yaw );
                        const float   sx[4] = { -1.0f, 1.0f, 1.0f, -1.0f }, sz[4] = { -1.0f, -1.0f, 1.0f, 1.0f };
                        auto          corner = [&]( int k, float grow )
                        {
                            return Vector3Add( Vector3Scale( L, mid.x + sx[k] * ( base.x + grow ) ),
                                               Vector3Scale( F, mid.z + sz[k] * ( base.z + grow ) ) );
                        };
                        const float fall = pos.y - lo;   // the deepest the ground lies under the floor
                        const Vector3 centre = { pos.x + L.x * mid.x + F.x * mid.z, 0.0f, pos.z + L.z * mid.x + F.z * mid.z };
                        if ( under == UnderE::STILTS )
                        {
                            // A floor of planks on posts at the corners and between them.
                            const Color wood = scaleColor( Color{ 96, 72, 50, 255 }, bright );
                            for ( MeshBuilder *m : { &scenery, &sceneryFar } )
                            {
                                obox( *m, Vector3{ centre.x, pos.y - 0.1f, centre.z }, headingRight( yaw ), F, base.x + 0.25f,
                                      0.1f, base.z + 0.25f, wood );
                                for ( int k = 0; k < 4; ++k )
                                    for ( float along : { 0.0f, 0.5f } )
                                    {
                                        const Vector3 a = corner( k, -0.15f ), b = corner( ( k + 1 ) % 4, -0.15f );
                                        const Vector3 o = Vector3Lerp( a, b, along );
                                        const float   g = groundAt( j, h2, lateral, o ) - 0.4f;
                                        obox( *m, Vector3{ pos.x + o.x, ( g + pos.y ) * 0.5f, pos.z + o.z }, headingRight( yaw ),
                                              F, 0.11f, ( pos.y - g ) * 0.5f, 0.11f, scaleColor( wood, 0.8f ) );
                                    }
                            }
                        }
                        else if ( terrace )
                        {
                            const bool  walled = under == UnderE::STONE;
                            const float course = walled ? std::min( fall, 1.1f ) + 0.08f : 0.0f;   // the base's height
                            if ( walled )
                                for ( MeshBuilder *m : { &scenery, &sceneryFar } )
                                {
                                    const size_t p0 = m->vertexCount();
                                    obox( *m, Vector3{ centre.x, pos.y - course * 0.5f + 0.01f, centre.z }, headingRight( yaw ), F,
                                          base.x + 0.22f, course * 0.5f, base.z + 0.22f, scaleColor( stone, bright ) );
                                    m->shadeBelow( p0, pos.y - course + 0.05f, 0.72f );
                                }
                            if ( !walled || fall > 1.1f )
                            {
                                // The terrace of earth: level, a little wider than what stands on it, its sides sloping
                                // down to the land where that lies lower (where it lies higher, it is under the ground).
                                const float level = pos.y - ( walled ? 1.1f : 0.03f ), wide = walled ? 0.7f : 1.0f;
                                Vector3     top[4], foot[4];
                                for ( int k = 0; k < 4; ++k )
                                {
                                    const Vector3 o = corner( k, wide );
                                    const float   drop = std::max( 0.0f, level - groundAt( j, h2, lateral, o ) );
                                    const Vector3 q = corner( k, wide + 0.3f + ( rule.m_piste ? 3.5f : 1.5f ) * drop );
                                    top[k] = Vector3{ pos.x + o.x, level, pos.z + o.z };
                                    foot[k] = Vector3{ pos.x + q.x, groundAt( j, h2, lateral, q ) - 0.3f, pos.z + q.z };
                                }
                                const Color tone = scaleColor( landTone( j, side < 0.0f ? 0 : 1, d, pos.y ), bright );
                                for ( MeshBuilder *m : { &scenery, &sceneryFar } )
                                {
                                    m->quad( top[0], top[1], top[2], top[3], tone );
                                    for ( int k = 0; k < 4; ++k )
                                        m->quad( top[k], top[( k + 1 ) % 4], foot[( k + 1 ) % 4], foot[k],
                                                 scaleColor( tone, 0.9f ) );
                                }
                            }
                        }
                    }
                    if ( d < LodLateral )
                    {
                        const bool onEarth = terrace && under == UnderE::EARTH;
                        contactRing( j, h2, lateral, yaw, mid, base.x, base.z, onEarth ? 0.9f : 1.8f, rule.m_piste ? 55 : 125,
                                     onEarth ? pos.y + 0.02f : OnTheGround );
                    }
                }
                else if ( isTree( kind ) && d < LodLateral && !pr.m_onWater )
                {
                    contactDisc( j, h2, lateral, clampf( std::max( ext.x, ext.z ) * 0.75f, 0.8f, 5.5f ), 80 );
                }
                const float radius = pr.m_radius > 0.0f ? pr.m_radius
                                     : style            ? std::min( base.x, base.z )
                                                        : models.propRadius( kind );
                if ( inRow )
                {   // A wall along the pavement, not a pillar in the middle of the house.
                    const float wall = d - mid.x - base.x + 2.5f;
                    for ( float a = 1.25f - base.z; a < base.z; a += 2.5f )
                        c.m_colliders.push_back( { ps + a, side * ( A.m_edge + wall ), 2.5f } );
                }
                else if ( radius > 0.0f && d < 45.0f && !pr.m_soft )
                {
                    c.m_colliders.push_back( { ps, lateral, radius * scale } );
                }

                // The ends of a house of a town's closed row, where they show (EndWall.h).
                if ( inRow && plotRow == 0 && building && d < LodLateral )
                {
                    const HouseEnds &ends = endsOfShape( full );
                    const long    lotOf = style->m_lot > 0 ? style->m_lot : plotSegs, first = j - lotOf / 2;
                    const Vector3 L = Vector3Negate( headingRight( yaw ) ), F = headingForward( yaw );
                    for ( int end = 0; end < 2; ++end )
                    {
                        const EndFace &face = ends.m_end[end];
                        const Vector3  out = Vector3Scale( F, face.m_side );
                        const bool     ahead = Vector3DotProduct( out, A.m_forward ) > 0.0f;
                        if ( face.m_columns == 0 || houseInRow( ahead ? first + lotOf : first - 1 ) ) continue;
                        EndSite site;
                        site.m_origin = Vector3Add( pos, Vector3Scale( out, face.m_plane ) );
                        site.m_out = out;
                        site.m_front = L;
                        site.m_place = &rule;
                        site.m_seed = hash64( key + 31 + static_cast<uint64_t>( j ) * 2 + static_cast<uint64_t>( end ) );
                        site.m_shops = hashFloat( key + 23, static_cast<uint64_t>( j ) ) < 0.75f;
                        site.m_wall = endWallColour( face.m_wall, defaults ? keys : nullptr, bright );
                        site.m_autumn = look.m_autumn;
                        const size_t e0 = scenery.vertexCount(), ef = sceneryFar.vertexCount();
                        buildEndWall( ends, end, site, scenery, sceneryFar );
                        // The end wall wears as its house does, but what is painted on it does not peel.
                        HouseWear gable = worn;
                        gable.m_level[static_cast<size_t>( WearE::PEEL )] = 0;
                        scenery.wear( e0, nullptr, pos.y, gable, true );
                        sceneryFar.wear( ef, nullptr, pos.y, gable, false );
                    }
                }

                // A town's first row: a shop on the ground floor of the front to the street, its window lit, its sign
                // above; a bay without one has the door and the windows of a dwelling (Homes.h).
                if ( onPlot && plots.m_city && plotRow == 0 && building && d < LodLateral )
                {
                    const Vector3 toRoad = Vector3Scale( A.m_right, -side );
                    const Vector3 L = Vector3Negate( headingRight( yaw ) ), F = headingForward( yaw );
                    const float   dl = Vector3DotProduct( toRoad, L ), df = Vector3DotProduct( toRoad, F );
                    const bool    byX = std::abs( dl ) > std::abs( df );
                    const Vector3 n = Vector3Scale( byX ? L : F, ( byX ? dl : df ) > 0.0f ? 1.0f : -1.0f );
                    const Vector3 t = byX ? F : L;
                    // On the outside of the wall that faces the street.
                    const float   depth = byX ? base.x : base.z, width = ( byX ? base.z : base.x ) * 0.92f;
                    const Vector3 wall = Vector3Add( Vector3Add( pos, Vector3Scale( L, mid.x ) ), Vector3Scale( F, mid.z ) );
                    if ( width > 2.0f )
                    {
                        const auto lot = static_cast<uint64_t>( inRow ? j : plot );
                        const bool shops = hashFloat( key + 23, lot ) < 0.75f;
                        if ( shops ) shopFronts.push_back( { ps, side < 0.0f ? -1 : 1, width } );
                        // Shops side by side, each some six metres wide, now and then a dwelling between them (Shops.h).
                        const int   bays = std::max( 1, static_cast<int>( 2.0f * width / 6.5f ) );
                        const float bay = 2.0f * width / static_cast<float>( bays );
                        const auto  trades = [&]( int b ) { return shops && hash64( key + 25 + lot * 16 + static_cast<uint64_t>( b ) ) % 5 != 0; };
                        bool        traded = false;
                        for ( int b = 0; b < bays; ++b ) traded = traded || trades( b );
                        for ( int b = 0; b < bays; ++b )
                        {
                            const uint64_t shop = hash64( key + 25 + lot * 16 + static_cast<uint64_t>( b ) );
                            const float    along = -width + bay * ( static_cast<float>( b ) + 0.5f );
                            const Vector3  face = Vector3Add( Vector3Add( wall, Vector3Scale( n, depth ) ), Vector3Scale( t, along ) );
                            const ShopFront front{ Vector3{ face.x, pos.y, face.z }, n, bay, 3.05f, shop, &rule };
                            const float     ahead = Vector3DotProduct( Vector3Scale( t, along ), A.m_forward );
                            const ShopSpan  span{ ps + ahead, side < 0.0f ? -1 : 1, bay * 0.5f };
                            if ( trades( b ) )
                            {
                                buildShop( front, scenery, sceneryFar );
                                shopBays.push_back( { span, front } );
                                continue;
                            }
                            // A house without any shop has its one door in the middle.
                            const HomeBayE role = traded ? HomeBayE::BESIDE : b == bays / 2 ? HomeBayE::MAIN : HomeBayE::SIDE;
                            const HomeFront home{ front, hash64( key + 24 + lot * 16 ), role };
                            buildHome( home, scenery, sceneryFar );
                            homeBays.push_back( { span, home } );
                        }
                    }
                }

                // The house's front dressed for the festival: a city's first row, a village's houses near the road.
                if ( onPlot && plotRow == 0 && building && d < 40.0f )
                    if ( const Festival *f = festivalHere( j ); f && !f->m_fronts.empty() )
                    {
                        const Vector3 toRoad = Vector3Scale( A.m_right, -side );
                        const Vector3 L = Vector3Negate( headingRight( yaw ) ), F = headingForward( yaw );
                        const float   dl = Vector3DotProduct( toRoad, L ), df = Vector3DotProduct( toRoad, F );
                        const bool    byX = std::abs( dl ) > std::abs( df );
                        HouseFront    house;
                        house.m_centre = Vector3Add( Vector3Add( pos, Vector3Scale( L, mid.x ) ), Vector3Scale( F, mid.z ) );
                        house.m_out = Vector3Scale( byX ? L : F, ( byX ? dl : df ) > 0.0f ? 1.0f : -1.0f );
                        house.m_along = byX ? F : L;
                        house.m_depth = byX ? base.x : base.z;
                        house.m_half = byX ? base.z : base.x;
                        house.m_shops = plots.m_city;
                        festive.front(
                            *f, scenery, n0, house,
                            [&]( Vector3 p )
                            {
                                const Vector3 rel = Vector3Subtract( p, at( A, 0.0f, 0.0f ) );
                                const float   l = Vector3DotProduct( rel, A.m_right );
                                const float   t = Vector3DotProduct( rel, A.m_forward ) / SegmentLength;
                                return onGround( j, t, l, 0.0f, 0.0f ).y;
                            },
                            hash64( key + 41 + static_cast<uint64_t>( j ) ) );
                    }

                // A house of a village: smoke from its chimney where it is cold (the game lets it rise), a drive from
                // the road to it (in the first row), a hedge, a fence or a wall round its plot, a bush or two in its garden.
                if ( !onPlot || plots.m_city || !building || d >= LodLateral ) return;
                if ( !tall && c.m_chimneys.size() < 24 )
                    c.m_chimneys.push_back( Vector3{ pos.x, pos.y + ext.y * 0.96f, pos.z } );
                const Vector3 toRoad = Vector3Scale( A.m_right, -side );
                const Vector3 L = Vector3Negate( headingRight( yaw ) ), F = headingForward( yaw );
                const float   deep = std::abs( Vector3DotProduct( toRoad, L ) ) * base.x +
                                   std::abs( Vector3DotProduct( toRoad, F ) ) * base.z;
                const float wide = std::abs( Vector3DotProduct( A.m_forward, L ) ) * base.x +
                                   std::abs( Vector3DotProduct( A.m_forward, F ) ) * base.z;
                const float front = d - deep;   // the house's front from the shoulder's edge
                const float h5 = hashFloat( key + 17, static_cast<uint64_t>( plot ) );
                const float driveAt = ( h5 < 0.5f ? -1.0f : 1.0f ) * std::max( 0.0f, std::min( wide * 0.55f, wide - 1.6f ) );
                const bool  drive = plotRow == 0 && front > 2.5f;
                if ( drive )
                    groundStrip( scenery, j, h2, driveAt, side * A.m_edge, side * ( A.m_edge + front + 0.4f ), 2.8f,
                                 scaleColor( lerpColor( sf.m_shoulder, Color{ 150, 146, 138, 255 }, 0.6f ), bright ),
                                 Mat{ 0.0f, 0.05f } );
                // The plot: from its first segment to the next plot's, in metres along from the house.
                const float lo0 = static_cast<float>( static_cast<double>( plot * plotSegs ) * SegmentLength - ps ) + 0.6f;
                const float hi0 =
                    static_cast<float>( static_cast<double>( ( plot + 1 ) * plotSegs ) * SegmentLength - ps ) - 0.6f;
                const float edgeFront = std::max( 3.0f, front - 1.8f ), edgeBack = d + deep + 2.5f;
                const float h6 = hashFloat( key + 18, static_cast<uint64_t>( plot ) );
                // What stands round the plot, as its part of the world builds it: dry stone walls and hedges in
                // Britain and Ireland, white pickets or open lawns in North America and Oceania, dark wooden fences in
                // East Asia, painted plank fences in the East, fences of sticks in Africa, plastered walls in Arabia,
                // South and Southeast Asia and Latin America; elsewhere hedges and wooden fences on green land and low
                // pale walls on dry.
                float       height = 0.0f, thick = 0.0f;
                Color       col{};
                const Color hedge = lerpColor( Color{ 58, 94, 50, 255 }, Snow, 0.7f * look.m_winter );
                const Color plaster = scaleColor( lerpColor( sf.m_shoulder, Color{ 226, 214, 190, 255 }, 0.7f ), bright );
                auto        fence = [&]( float tall, float wide, Color paint )
                {
                    height = tall;
                    thick = wide;
                    col = paint;
                };
                switch ( rule.m_country ? signs.m_fleet : FleetE::COUNT )
                {
                case FleetE::BRITISH:
                    if ( h6 < 0.5f )
                        fence( 1.0f, 0.45f, scaleColor( Color{ 134, 130, 122, 255 }, bright ) );
                    else if ( h6 < 0.9f )
                        fence( 1.3f, 0.8f, hedge );
                    break;
                case FleetE::NORTH_AMERICA:
                case FleetE::OCEANIA:
                    if ( h6 < 0.4f ) fence( 0.9f, 0.06f, Color{ 240, 238, 230, 255 } );
                    break;
                case FleetE::EAST_ASIA:
                    if ( h6 < 0.5f )
                        fence( 1.4f, 0.08f, Color{ 46, 38, 32, 255 } );
                    else if ( h6 < 0.85f )
                        fence( 1.1f, 0.6f, hedge );
                    break;
                case FleetE::EASTERN:
                {
                    static const Color paints[3] = { { 70, 110, 150, 255 }, { 78, 122, 84, 255 }, { 124, 92, 64, 255 } };
                    if ( h6 < 0.75f ) fence( 1.3f, 0.07f, paints[static_cast<int>( h5 * 2.99f )] );
                    break;
                }
                case FleetE::AFRICA:
                    if ( h6 < 0.6f ) fence( 1.1f, 0.1f, Color{ 112, 86, 58, 255 } );
                    break;
                case FleetE::ARABIA:
                case FleetE::SOUTH_ASIA:
                case FleetE::SOUTHEAST_ASIA:
                case FleetE::LATIN:
                    if ( h6 < 0.65f ) fence( 1.2f + 0.4f * h5, 0.3f, plaster );
                    break;
                default:
                    if ( green && h6 < 0.55f )
                        fence( 1.0f, 0.7f, hedge );
                    else if ( green && h6 < 0.8f )
                        fence( 1.0f, 0.07f, Color{ 122, 92, 64, 255 } );
                    else if ( !green && h6 < 0.6f )
                        fence( 0.8f, 0.35f, plaster );
                    break;
                }
                if ( height > 0.0f && edgeBack - edgeFront > 2.0f && hi0 - lo0 > 4.0f )
                {
                    const float lf = side * ( A.m_edge + edgeFront ), lb = side * ( A.m_edge + edgeBack );
                    if ( drive )
                    {
                        groundWall( scenery, j, h2, lf, lo0, lf, driveAt - 1.8f, height, thick, col );
                        groundWall( scenery, j, h2, lf, driveAt + 1.8f, lf, hi0, height, thick, col );
                    }
                    else
                    {
                        groundWall( scenery, j, h2, lf, lo0, lf, hi0, height, thick, col );
                    }
                    groundWall( scenery, j, h2, lf, lo0, lb, lo0, height, thick, col );
                    // Run into, the hedge or the wall turns the car away like a rail (and keeps it from the house).
                    if ( edgeFront < 45.0f )
                        for ( float a = lo0; a < hi0; a += 3.0f )
                            if ( !drive || std::abs( a - driveAt ) > 1.8f )
                                c.m_colliders.push_back( { ps + static_cast<double>( a ), lf, 0.5f, true, true } );
                }
                // A bush or two beside the house.
                // (No flowers in the snow or out of their season.)
                const int       gardenMonth = floraLocalMonth( monthOf( m_seasons.dateAt( sj ) ), rule );
                const bool      flowering = gardenMonth >= 3 && gardenMonth <= 8 && A.m_season.m_winter < 0.4f && !floraWhiteGround( rule );
                const PropKindE plant = green ? ( h6 < 0.5f && flowering ? KindT::FLOWER_BUSH : KindT::BUSH ) : KindT::AGAVE;
                SeasonLook      garden = A.m_season;
                for ( int b = 0; b < 1 + ( h5 > 0.6f ? 1 : 0 ); ++b )
                {
                    const float sideOf = ( b == 0 ? -1.0f : 1.0f ) * ( h5 < 0.5f ? -1.0f : 1.0f );
                    const float a = clampf( sideOf * ( wide + 1.6f ), lo0 + 1.0f, hi0 - 1.0f );
                    const float l =
                        side *
                        ( A.m_edge + d + ( hashFloat( key + 19 + b, static_cast<uint64_t>( plot ) ) - 0.5f ) * deep );
                    scenery.append( models.prop( plant, hash64( key + 20 + b ) ), onGround( j, h2, l, a, -0.05f ),
                                    yaw + static_cast<float>( b ), 0.8f + 0.4f * h6, bright, models.keys( plant ),
                                    &garden, hashFloat( key + 22, static_cast<uint64_t>( b ) ) );
                }
            };
            for ( size_t r = 0; r < rule.m_props.size(); ++r )
            {
                const PropRule &pr = rule.m_props[r];
                if ( pr.m_goal <= 0.0f && ( cleared || ( built && plots.has( r ) ) ) ) continue;   // (a finale is never left out)
                const uint64_t key = seed ^ ( sideKey * 31 + r * 7919 );
                // (Walls and hedges are drawn for by runs of eight segments, so that they stand unbroken.)
                const bool     run = pr.m_kind == PropKindE::STONE_WALL || pr.m_kind == PropKindE::HEDGE;
                const float    h0 = hashFloat( key, static_cast<uint64_t>( run ? j / 8 : j ) );
                if ( pr.m_perStage > 0 )
                {   // A landmark stands at a few fixed spots per stage, not by chance.
                    bool spot = false;
                    for ( int k = 0; k < pr.m_perStage && !spot; ++k )
                    {
                        bool       right = false;
                        const long where = propSpot( track, pr, r, k, stage, seed, right );
                        // On the dry side, or on the water for a monument that stands in it.
                        const bool wetL = A.m_terrain.m_waterLeft > 0.5f, wetR = A.m_terrain.m_waterRight > 0.5f;
                        if ( ( right ? wetR : wetL ) != pr.m_onWater && ( right ? wetL : wetR ) == pr.m_onWater )
                            right = !right;
                        // Where a canyon or a rock wall takes its ground, it stands on the other side if that is free.
                        if ( local == where && !pr.m_onWater && !( right ? wetL : wetR ) )
                        {
                            const float out = A.m_edge + pr.m_nearest;
                            if ( ( reliefTakes( track, j, right ? out : -out, A.m_edge ) &&
                                   !reliefTakes( track, j, right ? -out : out, A.m_edge ) ) ||
                                 railSide( j, right ? 1.0f : -1.0f ) )
                                right = !right;
                        }
                        spot = !tunnel && local == where && right == ( side > 0 );
                    }
                    if ( !spot ) continue;
                }
                else if ( pr.m_own && plots.m_city )
                {
                    // What a town alone has comes at a steady beat, clear of the cross streets, and twice as often where
                    // the other side is water, which has none of it.
                    const bool otherWet = ( side < 0.0f ? A.m_terrain.m_waterRight : A.m_terrain.m_waterLeft ) > 0.5f;
                    const long every = std::max( 4L, std::lround( ( otherWet ? 0.5f : 1.0f ) / std::max( 0.001f, pr.m_chance ) ) );
                    bool       turn = false;
                    for ( long beat = j / every; beat >= std::max( 0L, j / every - 1 ) && !turn; --beat )
                    {
                        long spot = beat * every +
                                    static_cast<long>( hashFloat( key + 31, static_cast<uint64_t>( beat ) ) * static_cast<float>( every ) );
                        for ( int step = 0; step < 6 && nearCrossStreet( spot, plotSegs ); ++step ) ++spot;
                        turn = spot == j;
                    }
                    if ( !turn ) continue;
                }
                else if ( h0 >= pr.m_chance )
                {
                    continue;
                }
                float dist = lerpf( pr.m_nearest, pr.m_farthest, hashFloat( key + 1, static_cast<uint64_t>( j ) ) );
                if ( close > 0.0f && pr.m_perStage == 0 && isTree( pr.m_kind ) && pr.m_nearest < 20.0f && pr.m_farthest > 24.0f )
                {
                    // Where the wood stands close, the place's own trees close up between the road and its first row.
                    const float first = std::max( pr.m_nearest, 6.0f );
                    dist = lerpf( dist, lerpf( first, forestD - 5.0f, hashFloat( key + 1, static_cast<uint64_t>( j ) ) ), close );
                }
                place( pr, key, dist, -1, -1.0f, plots.m_styles->m_any ? plots.m_styles->m_ofRule[r] : nullptr );
            }
            // One plot per few segments and row; a city leaves every fourth free for a cross street, a village thins out
            // towards its back.
            // Where the country has buildings of its own (data/architecture.txt), a town's first row stands at the pavement,
            // houses side by side in a closed row.
            if ( built && !wet && !cleared && !( plots.m_city && plot % 4 == 0 ) )
                for ( int row = 0; row < plots.m_rows; ++row )
                {
                    const uint64_t key = seed ^ ( sideKey * 37 + static_cast<uint64_t>( row ) * 104729 + 0x9107ull );
                    size_t               r = 0;
                    const BuildingStyle *style = nullptr;
                    if ( row == 0 )
                        style = frontStyle( key, plot, r );
                    else
                    {
                        const float pick = hashFloat( key + 14, static_cast<uint64_t>( plot ) ) *
                                           plots.m_upTo[static_cast<size_t>( plots.m_count - 1 )];
                        int i = 0;
                        while ( i + 1 < plots.m_count && pick >= plots.m_upTo[static_cast<size_t>( i )] ) ++i;
                        r = plots.m_rule[static_cast<size_t>( i )];
                        style = plots.m_styles->m_any ? plots.m_styles->m_ofRule[r] : nullptr;
                    }
                    const bool           inRow = style && row == 0 && plots.m_city;
                    const long           lot = inRow && style->m_lot > 0 ? style->m_lot : plotSegs, inPlot = j % plotSegs;
                    if ( inPlot % lot != lot / 2 ) continue;
                    const float fill = lot < plotSegs ? 0.97f
                                       : plots.m_city ? 0.94f
                                                      : 0.8f - 0.18f * static_cast<float>( row );
                    if ( hashFloat( key, static_cast<uint64_t>( lot < plotSegs ? plot * 16 + inPlot / lot : plot ) ) >= fill )
                        continue;
                    if ( square > 0.0f && ( row == 0 || plots.m_nearest + plots.m_across * static_cast<float>( row ) < square ) ) continue;
                    if ( inRow )
                    {
                        const int shape = style->pick( hash64( key + 6 + static_cast<uint64_t>( j ) ) );
                        const std::pair<Vector3, Vector3> &foot =
                            baseOf( models.prop( PropKindE::LANDMARK, static_cast<uint64_t>( shape ) ) );
                        const float front = pave.m_width > 0.0f ? pave.m_width + 0.3f : plots.m_nearest;
                        place( rule.m_props[r], key, front + foot.first.x + foot.second.x, row, lot % 2 ? 0.5f : 0.0f,
                               style );
                        continue;
                    }
                    const float dist = plots.m_nearest + plots.m_half + plots.m_across * static_cast<float>( row ) +
                                       ( hashFloat( key + 15, static_cast<uint64_t>( plot ) ) - 0.5f ) * 3.0f;
                    // Behind the first row, the plots beside a cross street give way to the houses along it.
                    if ( plots.m_city && row >= 1 && dist < SideDepth + 15.0f && ( plot % 4 == 1 || plot % 4 == 3 ) )
                        continue;
                    place( rule.m_props[r], key, dist, row, -1.0f, style );
                }

            // Where the roadside's own plants and crops may grow (Verge.h; they are baked after the props, which they keep
            // clear of): not where the road runs through a tunnel, over a bridge, beside a viaduct, a runway or a fork, in
            // a town, on a village's plots, under snow; at fresh water and at ponds their own plants.
            {
                VergeSpot &vs = vergeSpots[static_cast<size_t>( ( j - i0 ) * 2 + ( side > 0.0f ? 1 : 0 ) )];
                const bool common = rule.m_country && !rule.m_underwater && !rule.m_ice && !rule.m_tide && !rule.m_piste && !tunnel && !bridge && !viaduct && !hasRunway &&
                                    !forkLand && seg.m_gallery == 0 && reachHere <= 0.0f;
                vs.m_land = common && !wet && !railed && !street && !built && A.m_season.m_winter < 0.4f &&
                            landRow( j ).m_snowCover < 0.3f && !floraWhiteGround( rule );
                vs.m_lake = common && wet && A.m_fresh > 0.5f && !landRow( j ).m_front[side < 0.0f ? 0 : 1];
                vs.m_woods = forest > 0.0f ? forest : trees >= 0.3f && !built ? 0.6f : 0.0f;
                vs.m_pond = common && !wet && !street && !built && A.m_terrain.m_ponds > 0.0f;
            }
        }

        // Overhead sign gantries. On a divided road the signs hang over the car's own carriageway, over the other one
        // the backs of those for what comes the other way.
        if ( const long k = gantryEvery( track, j ); k > 0 && !tunnel && !here.m_piste )
        {
            if ( j % k == k / 3 && !( seg.m_flags & ( SEG_CHECKPOINT | SEG_START ) ) )
            {
                MeshBuilder g;
                const float span = A.m_hw + RumbleWidth + 0.3f;
                const Color steel = { 150, 154, 162, 255 };
                const Color white = { 240, 240, 240, 255 };
                const Color board = greenSigns( here.m_country ) ? Color{ 0, 112, 66, 255 } : Color{ 0, 72, 160, 255 };
                const Mat   paint = { 0.35f, 0.0f };
                for ( float x : { -span, span } ) g.box( Vector3{ x, 3.8f, 0 }, Vector3{ 0.25f, 3.8f, 0.25f }, steel );
                g.box( Vector3{ 0, 7.4f, 0 }, Vector3{ span + 0.3f, 0.3f, 0.3f }, steel );
                // A board with its white edges and an arrow down to its lane.
                auto panel = [&]( float cx, float hw )
                {
                    g.box( Vector3{ cx, 8.7f, -0.1f }, Vector3{ hw, 1.05f, 0.08f }, board, Mat{ 0.08f, 0.0f } );
                    g.box( Vector3{ cx, 9.65f, -0.19f }, Vector3{ hw - 0.1f, 0.04f, 0.01f }, white, paint );
                    g.box( Vector3{ cx, 7.75f, -0.19f }, Vector3{ hw - 0.1f, 0.04f, 0.01f }, white, paint );
                    g.tri( Vector3{ cx + 0.3f, 8.45f, -0.19f }, Vector3{ cx, 7.9f, -0.19f },
                           Vector3{ cx - 0.3f, 8.45f, -0.19f }, white, paint );
                };
                if ( seg.divided() )
                {
                    // (The gantry's x points to the driver's left.)
                    const float own = static_cast<float>( seg.m_ownSide );
                    const float width = A.m_hw - seg.m_medianHalf, hw = width * 0.235f;
                    const int   stage = track.stageAt( static_cast<double>( j ) * SegmentLength );
                    const long  km = std::max( 1L, std::lround( ( track.stageStart( stage + 1 ) -
                                                                  static_cast<double>( j ) * SegmentLength ) /
                                                                 1000.0 ) );
                    // Left and right as the driver reads them: the next place, and the one after it.
                    for ( int q = 0; q < 2; ++q )
                    {
                        const float middleX = seg.m_medianHalf + width * ( q == 0 ? 0.26f : 0.74f );
                        const float cx = -own * ( seg.m_medianHalf + width * 0.5f ) +
                                         ( q == 0 ? 1.0f : -1.0f ) * width * 0.245f;
                        panel( cx, hw );
                        const BiomeDef &to = biomeDef( track.stageBiome( stage + 1 + q ) );
                        std::string     text = to.m_name ? to.m_name : "CENTRE";
                        if ( q == 0 ) text += "  " + std::to_string( km ) + " KM";
                        std::vector<std::pair<Vector2, Vector2>> strokes;
                        const float cap = std::min( 0.55f, 2.0f * hw / ( textStrokes( text, strokes ) + 2.2f ) );
                        MeshBuilder name;
                        buildPlaceSign( name, text, greenSigns( here.m_country ) ? 4 : 3, cap, 9.05f - cap * 1.1f, false );
                        g.append( name, Vector3{ cx, 0, -0.2f }, 0.0f, 1.0f );
                        // The back of the other direction's board.
                        const float bx = own * middleX;
                        g.box( Vector3{ bx, 8.7f, 0.1f }, Vector3{ hw, 1.05f, 0.08f }, Color{ 128, 132, 140, 255 } );
                        for ( float y : { 8.2f, 9.2f } )
                            g.box( Vector3{ bx, y, 0.0f }, Vector3{ hw - 0.15f, 0.07f, 0.04f }, steel );
                    }
                }
                else
                    for ( float sx : { -0.5f, 0.5f } )
                    {
                        const float cx = sx * A.m_hw, hw = A.m_hw * 0.42f;
                        panel( cx, hw );
                        for ( int line = 0; line < 2; ++line )
                        {
                            const uint64_t key = static_cast<uint64_t>( j * 4 + line + ( sx > 0 ? 2 : 0 ) );
                            const float    len = hw * ( 0.5f + 0.3f * hashFloat( seed + 55, key ) );
                            g.box( Vector3{ cx - hw + 0.4f + len * 0.5f, 9.3f - 0.5f * static_cast<float>( line ), -0.19f },
                                   Vector3{ len * 0.5f, 0.14f, 0.01f }, white, paint );
                        }
                    }
                props.appendBasis( g, Vector3Negate( A.m_right ), Vector3{ 0, 1, 0 }, A.m_forward,
                                   at( A, 0.0f, 0.0f ) );
                c.m_colliders.push_back( { static_cast<double>( j ) * SegmentLength, -span, 0.5f } );
                c.m_colliders.push_back( { static_cast<double>( j ) * SegmentLength, span, 0.5f } );
            }
        }

        // Checkpoint gates and the start gantry.
        if ( ( seg.m_flags & ( SEG_CHECKPOINT | SEG_START | SEG_FINISH ) ) && !tunnel )
        {
            const bool  start = seg.m_flags & ( SEG_START | SEG_FINISH );
            MeshBuilder gate;
            const float span = A.m_edge + 1.0f;
            const Color pillar = start ? Color{ 60, 62, 70, 255 } : Color{ 230, 232, 240, 255 };
            for ( float x : { -span, span } ) gate.box( Vector3{ x, 4.6f, 0 }, Vector3{ 0.6f, 4.6f, 0.6f }, pillar );
            gate.box( Vector3{ 0, 9.0f, 0 }, Vector3{ span + 0.6f, 0.9f, 0.45f }, Color{ 30, 30, 34, 255 } );
            const int   squares = static_cast<int>( ( span + 0.6f ) * 2.0f / 0.9f );
            const float w = ( span + 0.6f ) * 2.0f / static_cast<float>( squares );
            for ( int row = 0; row < 2; ++row )
            {
                for ( int q = 0; q < squares; ++q )
                {
                    if ( ( q + row ) % 2 ) continue;
                    const float x0 = -span - 0.6f + w * static_cast<float>( q );
                    const float y0 = 8.1f + 0.9f * static_cast<float>( row );
                    gate.quad( Vector3{ x0, y0, -0.47f }, Vector3{ x0 + w, y0, -0.47f },
                               Vector3{ x0 + w, y0 + 0.9f, -0.47f }, Vector3{ x0, y0 + 0.9f, -0.47f },
                               Color{ 245, 245, 245, 255 }, Mat{ 0.55f, 0.0f } );
                }
            }
            const Color strip = start ? Color{ 255, 40, 40, 255 } : Color{ 60, 255, 140, 255 };
            gate.box( Vector3{ 0, 7.95f, -0.2f }, Vector3{ span, 0.08f, 0.08f }, strip, Mat{ 1.0f, 0.0f } );
            if ( start )
            {
                for ( int q = -2; q <= 2; ++q )
                    gate.box( Vector3{ static_cast<float>( q ) * 1.2f, 7.4f, -0.3f }, Vector3{ 0.35f, 0.35f, 0.1f },
                              Color{ 255, 30, 30, 255 }, Mat{ 1.0f, 0.0f } );
            }
            props.appendBasis( gate, Vector3Negate( A.m_right ), Vector3{ 0, 1, 0 }, A.m_forward, at( A, 0.0f, 0.0f ) );
            c.m_colliders.push_back( { static_cast<double>( j ) * SegmentLength, -span, 0.8f } );
            c.m_colliders.push_back( { static_cast<double>( j ) * SegmentLength, span, 0.8f } );
            // A chequered line across the road.
            MeshBuilder line;
            const int   n = here.m_piste ? 0 : static_cast<int>( A.m_hw * 2.0f / 0.8f );
            const float sq = A.m_hw * 2.0f / static_cast<float>( n );
            for ( int row = 0; row < 2; ++row )
                for ( int q = 0; q < n; ++q )
                {
                    const Color col = ( q + row ) % 2 ? Color{ 20, 20, 24, 255 } : Color{ 240, 240, 240, 255 };
                    const float x0 = -A.m_hw + sq * static_cast<float>( q );
                    const float z0 = sq * static_cast<float>( row );
                    line.quad( Vector3{ x0, 0.03f, z0 }, Vector3{ x0 + sq, 0.03f, z0 },
                               Vector3{ x0 + sq, 0.03f, z0 + sq }, Vector3{ x0, 0.03f, z0 + sq }, col,
                               Mat{ 0.0f, 0.2f } );
                }
            const Vector3 tiltedLeft = Vector3Normalize( Vector3{ -A.m_right.x, A.m_tanBank, -A.m_right.z } );
            ground.appendBasis( line, tiltedLeft, Vector3{ 0, 1, 0 }, A.m_forward, at( A, 0.0f, 0.0f ) );
        }

        // Puddles: dark mirrors on the road.
        if ( seg.m_flags & SEG_PUDDLE )
        {
            MeshBuilder pud;
            const Color dark = { 26, 30, 40, 255 };
            for ( int q = 0; q < 10; ++q )
            {
                const float a0 = Tau * static_cast<float>( q ) / 10.0f, a1 = Tau * static_cast<float>( q + 1 ) / 10.0f;
                pud.tri( Vector3{ 0, 0.025f, 0 }, Vector3{ std::cos( a0 ) * 1.4f, 0.025f, std::sin( a0 ) * 2.3f },
                         Vector3{ std::cos( a1 ) * 1.4f, 0.025f, std::sin( a1 ) * 2.3f }, dark, Mat{ 0.0f, 1.0f } );
            }
            const float   l = puddleLateral( track, j );
            const Vector3 p = Vector3Add( at( A, l, 0.0f ), Vector3Scale( A.m_forward, SegmentLength * 0.5f ) );
            const Vector3 tiltedLeft = Vector3Normalize( Vector3{ -A.m_right.x, A.m_tanBank, -A.m_right.z } );
            ground.appendBasis( pud, tiltedLeft, Vector3{ 0, 1, 0 }, A.m_forward, p );
        }

        if ( viaduct )
        {
            // Both windings: the viaduct is seen from below, beside and above.
            auto face = [&]( Vector3 a, Vector3 b, Vector3 cc, Vector3 d, Color col )
            {
                props.quad( a, b, cc, d, col );
                props.quad( d, cc, b, a, col );
            };
            const float l = railL, w = 2.6f, h = RailHeight;
            const Color concrete = { 178, 174, 166, 255 }, shade = { 128, 124, 118, 255 }, steel = { 64, 60, 58, 255 },
                        stone = { 132, 124, 112, 255 };
            const float groundA = rowY( landRow( j ), l ) - at( A, l, 0.0f ).y;   // the ground as drawn
            if ( sj >= viaFrom && sj < viaTo )
            {
                // The deck, its parapets and the rails.
                face( at( A, l - w, h - 0.15f ), at( A, l + w, h - 0.15f ), at( B, l + w, h - 0.15f ),
                      at( B, l - w, h - 0.15f ), concrete );
                face( at( A, l - w, h - 1.4f ), at( A, l + w, h - 1.4f ), at( B, l + w, h - 1.4f ),
                      at( B, l - w, h - 1.4f ), shade );
                for ( float edge : { -w, w } )
                    face( at( A, l + edge, h + 0.55f ), at( B, l + edge, h + 0.55f ), at( B, l + edge, h - 1.4f ),
                          at( A, l + edge, h - 1.4f ), concrete );
                for ( float r : { -0.75f, 0.75f } )
                    face( at( A, l + r - 0.07f, h ), at( A, l + r + 0.07f, h ), at( B, l + r + 0.07f, h ),
                          at( B, l + r - 0.07f, h ), steel );
                // A pillar down to the ground every 25 m, a mast for the wire every 50.
                if ( j % 5 == 0 && groundA < h - 1.4f )
                {
                    props.box( at( A, l, ( groundA + h - 1.4f ) * 0.5f ),
                               Vector3{ 0.9f, ( h - 1.4f - groundA ) * 0.5f, 0.9f }, shade );
                    c.m_colliders.push_back( { sj, l, 1.1f } );
                }
                if ( j % 10 == 5 )
                {
                    props.box( at( A, l + railway.m_side * ( w - 0.3f ), h + 3.0f ), Vector3{ 0.12f, 3.0f, 0.12f },
                               steel );
                    face( at( A, l - w, h + 5.9f ), at( A, l + w, h + 5.9f ), at( A, l + w, h + 5.75f ),
                          at( A, l - w, h + 5.75f ), steel );
                }
            }
            else
            {
                // A portal: a block of stone the rails run into, its mouth dark.
                const float bw = w + 1.6f, top = h + 5.0f;
                face( at( A, l - bw, top ), at( A, l + bw, top ), at( B, l + bw, top ), at( B, l - bw, top ), stone );
                for ( float edge : { -bw, bw } )
                    face( at( A, l + edge, top ), at( B, l + edge, top ), at( B, l + edge, groundA ),
                          at( A, l + edge, groundA ), stone );
                const bool startMouth = sj < viaFrom && sj + SegmentLength >= viaFrom,
                           endMouth = sj >= viaTo && sj - SegmentLength < viaTo;
                if ( startMouth || endMouth )
                {
                    const Cross &M = startMouth ? B : A;
                    const float  push = startMouth ? 0.06f : -0.06f;
                    auto         out = [&]( Vector3 p ) { return Vector3Add( p, Vector3Scale( M.m_forward, push ) ); };
                    face( at( M, l - bw, top ), at( M, l + bw, top ), at( M, l + bw, groundA ),
                          at( M, l - bw, groundA ), stone );
                    face( out( at( M, l - w, h + 4.2f ) ), out( at( M, l + w, h + 4.2f ) ),
                          out( at( M, l + w, h - 1.4f ) ), out( at( M, l - w, h - 1.4f ) ), Color{ 22, 20, 18, 255 } );
                }
            }
        }
    }

    // The roadside's plants and crops (Verge.h), after the props so that they keep clear of them: the crop of the country on the
    // fields nearest the road, tufts and flowers beyond the shoulder, plants at fresh water and ponds. None of it stands
    // where a building or a tree is, on a driveway or on the patches of the street and village life; none of it is solid.
    {
        // Whether a building or a tree crown stands over a spot, or a driveway, a crossing or another slab lies on it.
        // Sorted when first asked: a town's chunk has no fields to plant and never asks.
        std::optional<BlockGrid> standing, lying;
        auto                     occupied = [&]( Vector3 p, float r )
        {
            if ( !standing ) standing.emplace( scenery );
            if ( !lying ) lying.emplace( props );
            return standing->blocked( p.x, p.z, r, p.y + 2.2f, p.y + 16.0f ) || lying->blocked( p.x, p.z, r, p.y - 0.3f, p.y + 0.3f );
        };
        int floorLeft = 40, cardsLeft = 80;   // undergrowth and flower carpets this chunk may still take
        for ( long j = i0; j < i0 + ChunkSegments; ++j )
            for ( float side : { -1.0f, 1.0f } )
            {
                const VergeSpot &spot = vergeSpots[static_cast<size_t>( ( j - i0 ) * 2 + ( side > 0.0f ? 1 : 0 ) )];
                if ( !spot.m_land && !spot.m_lake && !spot.m_pond ) continue;
                const Cross   &A = landRow( j ).m_cross;
                const Cross   &B = landRow( j + 1 ).m_cross;
                const Segment &seg = *A.m_seg;
                const double   sj = static_cast<double>( j ) * SegmentLength;
                const bool     wet = spot.m_lake;
                (void)seg;
            // The roadside's own plants and crops (Verge.h): tufts and flowers in the strip beyond the shoulder, the
            // crop of the country on the fields near the road, plants and lilies at fresh water. Nothing of it where the
            // road runs through a tunnel, over a bridge, beside a viaduct, a runway or a fork, in a town, on a village's
            // plots, under snow or on the patches of the street and village life; none of it is solid.
            if ( spot.m_land )
            {
                const int    si = side < 0.0f ? 0 : 1;
                const int    month = monthOf( m_seasons.dateAt( sj ) );
                const LandRow &ra = landRow( j );
                const float  fsd = side;
                const bool   reserved = !lifePlans.empty();
                auto         reservedAt = [&]( float along, float dist )
                {
                    ParkView bay;   // nothing grows on a park's lay-by
                    if ( dist < ParkViewDepth + 3.0f && parkViewAt( track, j, bay ) && static_cast<float>( bay.m_side ) == side )
                        return true;
                    return reliefTakes( track, j, fsd * ( A.m_edge + dist ), A.m_edge, 1.0f ) ||
                           onRails( j, fsd * ( A.m_edge + dist ), 3.0f ) ||
                           ( reserved && lifeReserved( si == 0 ? -1 : 1, sj + static_cast<double>( along ), dist ) );
                };
                const float alt = static_cast<float>( c.m_origin.m_y ) + groundY( j, 0.5f, fsd * ( A.m_edge + 4.0f ) );
                const bool  bare = ( ra.m_treeLine < 1e8f && alt > ra.m_treeLine + 100.0f ) ||
                                  ( ra.m_snowLine < 1e8f && alt > ra.m_snowLine - 150.0f );
                const float steep = std::abs( ra.m_height[si][1] - ra.m_height[si][0] ) / ( LandOffsets[1] - LandOffsets[0] );
                // An avenue along the country road: stretches of 200 m, a tree on either side every few metres, its
                // trunk well beyond the shoulder; not where street lamps stand (towns) and not on a waterfront.
                if ( !wet && !bare && steep < 0.6f && !landRow( j ).m_frontSeg[si] )
                {
                    const BiomeDef *here = nullptr;
                    lifeContext( j, side, here );
                    const std::vector<FloraAvenue> *lines = here && here->m_lampSpacing <= 0.0f ? &floraAvenues( *here ) : nullptr;
                    const uint64_t                  stretch = hash64( seed + 4242 + static_cast<uint64_t>( j / 40 ) );
                    const FloraAvenue *avenue = lines && !lines->empty() ? &( *lines )[stretch % lines->size()] : nullptr;
                    if ( avenue && hashFloat( stretch, 3 ) < avenue->m_chance && j % avenue->m_every == 0 && !pondAt( j, si, 1 ) &&
                         !reservedAt( 0.0f, 3.2f ) )
                    {
                        const float   l = fsd * ( A.m_edge + 3.2f );
                        const Vector3 foot = onGround( j, 0.0f, l, 0.0f, -0.05f );
                        if ( !occupied( foot, 1.8f ) )
                        {
                            const FloraSpecies &tree = floraSpecies()[static_cast<size_t>( avenue->m_species )];
                            const uint64_t      h = hash64( stretch + static_cast<uint64_t>( j ) * 2 + static_cast<uint64_t>( si ) );
                            const int           v = static_cast<int>( h & 1u );
                            const float         yaw = hashFloat( h, 1 ) * Tau, size = 0.9f + 0.2f * hashFloat( h, 2 );
                            SeasonLook          look = A.m_season;
                            if ( look.m_bare > 0.5f && !tree.m_evergreen && !floraBlooms( tree, month, *here ) )
                            {
                                SeasonLook snowOn{};
                                snowOn.m_winter = look.m_winter;
                                scenery.append( floraBare( avenue->m_species, v, FloraLodE::MID ), foot, yaw, size, 1.0f, nullptr, &snowOn );
                                sceneryFar.append( floraBare( avenue->m_species, v, FloraLodE::FAR ), foot, yaw, size, 1.0f, nullptr, &snowOn );
                            }
                            else
                            {
                                Color keys[3] = {};
                                floraColours( tree, month, *here, look, hashFloat( h, 4 ), keys );
                                scenery.append( floraMesh( avenue->m_species, v, FloraLodE::MID ), foot, yaw, size, 1.0f, keys, &look );
                                sceneryFar.append( floraMesh( avenue->m_species, v, FloraLodE::FAR ), foot, yaw, size, 1.0f, keys, &look );
                            }
                            c.m_colliders.push_back( { sj, l, 0.3f } );
                        }
                    }
                }
                // The woods' floor and the flower carpets of the open land (data/flora.txt, "floor" and "bloom").
                // (Its herbs and grasses reach as far up as its pastures do.)
                const bool stony = ( ra.m_rockLine < 1e8f && alt > ra.m_rockLine + 100.0f ) ||
                                   ( ra.m_snowLine < 1e8f && alt > ra.m_snowLine - 150.0f );
                if ( !wet && !stony && steep < 0.7f )
                {
                    const BiomeDef *here = nullptr;
                    lifeContext( j, side, here );
                    const uint64_t at0 = static_cast<uint64_t>( j ) * 2 + static_cast<uint64_t>( si );
                    // A point d metres beyond the road's edge, a metres further on.
                    auto spotAt = [&]( float a, float d, float lift ) { return onGround( j, 0.0f, fsd * ( A.m_edge + d ), a, lift ); };
                    auto clearAt = [&]( float d, float r ) { return !reservedAt( 2.5f, d ) && !pondAt( j, si, 1 ) && !occupied( spotAt( 2.5f, d, 0.0f ), r ); };
                    if ( here && spot.m_woods > 0.0f )
                    {
                        const FloraFloor &floor = floraFloor( *here );
                        static const char *const LookNames[] = { "fern", "bilberry", "bamboo_grass", "palmetto", "broadleaf", "bracken" };
                        float total = 0.0f;
                        for ( int k = 0; k < 6; ++k ) total += floor.m_share[k];
                        for ( int n = 0; n < 1 && total > 0.0f && floorLeft > 0; ++n )
                        {
                            const uint64_t h = hash64( seed + 6100 + at0 * 8 + static_cast<uint64_t>( n ) );
                            if ( hashFloat( h, 1 ) > 0.6f * spot.m_woods * std::min( 1.0f, total ) ) continue;
                            const float a = 5.0f * hashFloat( h, 2 ), d = 4.5f + 25.0f * std::pow( hashFloat( h, 3 ), 1.4f );
                            float roll = hashFloat( h, 4 ) * total;
                            int   kind = 0;
                            while ( kind < 5 && roll >= floor.m_share[kind] ) roll -= floor.m_share[kind++];
                            const Vector3 p = spotAt( a, d, -0.05f );
                            if ( reservedAt( a, d ) || occupied( p, 0.7f ) ) continue;
                            for ( size_t l = 0; l < plantLooks().size(); ++l )
                                if ( std::string_view( plantLooks()[l].m_name ) == LookNames[kind] )
                                    plantAppend( verge, static_cast<int>( l ), p, hashFloat( h, 5 ) * Tau, 1.2f + 0.9f * hashFloat( h, 6 ), h,
                                                 &A.m_surface.m_groundA );
                            --floorLeft;
                        }
                        const uint64_t h = hash64( seed + 6500 + at0 );
                        if ( floorLeft > 0 && hashFloat( h, 1 ) < 0.3f * floor[FloorE::STUMP] && clearAt( 6.0f + 12.0f * hashFloat( h, 2 ), 0.8f ) )
                        {
                            const Vector3 p = spotAt( 2.5f, 6.0f + 12.0f * hashFloat( h, 2 ), -0.1f );
                            verge.cylinder( p, 0.34f, 0.26f, 0.5f + 0.3f * hashFloat( h, 3 ), 6, Color{ 120, 92, 62, 255 } );
                            --floorLeft;
                        }
                        if ( floorLeft > 0 && hashFloat( h, 4 ) < 0.25f * floor[FloorE::FALLEN_LOG] && clearAt( 8.0f + 10.0f * hashFloat( h, 5 ), 1.6f ) )
                        {
                            const float d = 8.0f + 10.0f * hashFloat( h, 5 );
                            verge.tube( spotAt( 0.4f, d - 1.0f, 0.22f ), spotAt( 3.8f, d + 1.2f, 0.22f ), 0.27f, 6, Color{ 96, 78, 52, 255 }, Mat{}, true );
                            --floorLeft;
                        }
                        // Stretches of 200 m: cut logs at the road, a high seat further in, a young plantation.
                        const uint64_t stretch = hash64( seed + 6900 + static_cast<uint64_t>( j / 40 ) * 2 + static_cast<uint64_t>( si ) );
                        if ( j % 40 == 7 && hashFloat( stretch, 1 ) < floor[FloorE::LOG_STACK] && clearAt( 4.2f, 1.5f ) )
                        {
                            for ( int layer = 0; layer < 3; ++layer )
                                for ( int k = 0; k < 3 - layer; ++k )
                                {
                                    const float d = 3.4f + 0.56f * static_cast<float>( k ) + 0.28f * static_cast<float>( layer );
                                    const float y = 0.27f + 0.47f * static_cast<float>( layer );
                                    verge.tube( spotAt( 0.5f, d, y ), spotAt( 4.3f, d, y ), 0.27f, 7,
                                                scaleColor( Color{ 150, 108, 66, 255 }, 0.9f + 0.1f * static_cast<float>( k ) ), Mat{}, true );
                                }
                            c.m_colliders.push_back( { sj + 2.5, fsd * ( A.m_edge + 4.0f ), 1.1f } );
                        }
                        if ( j % 40 == 23 && hashFloat( stretch, 2 ) < floor[FloorE::HIGH_SEAT] && clearAt( 11.0f, 1.8f ) )
                        {
                            const Vector3 p = spotAt( 2.5f, 11.0f, 0.0f );
                            const Color   wood = { 128, 100, 66, 255 };
                            for ( float x : { -0.8f, 0.8f } )
                                for ( float z : { -0.8f, 0.8f } )
                                    verge.tube( Vector3{ p.x + x, p.y - 0.3f, p.z + z }, Vector3{ p.x + x * 0.6f, p.y + 3.2f, p.z + z * 0.6f }, 0.08f, 4, wood );
                            verge.box( Vector3{ p.x, p.y + 3.75f, p.z }, Vector3{ 0.7f, 0.55f, 0.7f }, wood );
                            verge.box( Vector3{ p.x, p.y + 4.4f, p.z }, Vector3{ 0.95f, 0.08f, 0.95f }, scaleColor( wood, 0.6f ) );
                        }
                        if ( hashFloat( stretch, 3 ) < floor[FloorE::YOUNG_ROWS] && j % 40 < 14 )
                            for ( float d : { 7.0f, 10.5f, 14.0f } )
                            {
                                if ( !clearAt( d, 0.9f ) ) continue;
                                const Vector3 p = spotAt( 2.5f, d, -0.05f );
                                const float   tall = 1.5f + 0.5f * hashFloat( h, static_cast<uint64_t>( d ) );
                                const size_t  first = verge.vertexCount();
                                for ( int k = 0; k < 5; ++k )
                                {
                                    const float a0 = Tau * static_cast<float>( k ) / 5.0f, a1 = Tau * static_cast<float>( k + 1 ) / 5.0f;
                                    verge.tri( Vector3{ p.x + std::cos( a1 ) * 0.6f, p.y + 0.15f, p.z + std::sin( a1 ) * 0.6f },
                                               Vector3{ p.x + std::cos( a0 ) * 0.6f, p.y + 0.15f, p.z + std::sin( a0 ) * 0.6f },
                                               Vector3{ p.x, p.y + tall, p.z }, Color{ 52, 112, 56, 255 } );
                                }
                                verge.leaves( first );
                            }
                        // Kudzu: a ragged green drape over a dead tree, whose top and bare limbs stick out of it, in its summer.
                        const uint64_t v = hash64( seed + 7300 + at0 );
                        if ( floorLeft > 0 && month >= 4 && month <= 9 && hashFloat( v, 1 ) < 0.5f * floor[FloorE::KUDZU] )
                        {
                            const float d = 7.0f + 12.0f * hashFloat( v, 2 ), r = 2.0f + 2.0f * hashFloat( v, 3 ),
                                        tall = 1.8f + 3.0f * hashFloat( v, 4 );
                            if ( !reservedAt( 2.5f, d ) )
                            {
                                const Vector3 p = spotAt( 2.5f, d, -0.1f ), top = { p.x, p.y + tall, p.z };
                                auto          ring = [&]( int k, float out, float y )
                                {
                                    const float a = Tau * static_cast<float>( k % 7 ) / 7.0f;
                                    const float w = out * ( 0.7f + 0.6f * hashFloat( v, static_cast<uint64_t>( 8 + k % 7 ) ) );
                                    return Vector3{ p.x + std::cos( a ) * w, p.y + y * ( 0.7f + 0.6f * hashFloat( v, static_cast<uint64_t>( 20 + k % 7 ) ) ),
                                                    p.z + std::sin( a ) * w };
                                };
                                const Color low = { 52, 100, 36, 255 }, high = { 118, 164, 56, 255 }, snag = { 112, 100, 86, 255 };
                                // The snag it swallowed, and the hump it hangs in: off the middle, towards the snag's limb.
                                const Vector3 head = { p.x + 0.35f, p.y + tall + 1.4f, p.z }, arm = { p.x - r * 0.8f, p.y + tall * 0.95f, p.z + 0.3f };
                                verge.tube( p, head, 0.13f, 4, snag );
                                verge.tube( Vector3{ p.x + 0.2f, p.y + tall * 0.8f, p.z }, arm, 0.07f, 3, snag );
                                const size_t drape = verge.vertexCount();
                                for ( int k = 0; k < 7; ++k )
                                {
                                    const Vector3 a = ring( k, r, 0.0f ), b = ring( k + 1, r, 0.0f ), cc = ring( k, r * 0.92f, tall * 0.5f ),
                                                  dd = ring( k + 1, r * 0.92f, tall * 0.5f ), ee = ring( k, r * 0.5f, tall * 0.88f ),
                                                  ff = ring( k + 1, r * 0.5f, tall * 0.88f );
                                    verge.tri3( b, a, cc, low, low, high );
                                    verge.tri3( cc, dd, b, high, low, low );
                                    verge.tri3( dd, cc, ee, low, high, high );
                                    verge.tri3( ee, ff, dd, high, high, low );
                                    verge.tri3( ff, ee, top, k % 2 ? high : low, high, high );
                                    // Tongues hanging from the limb and creeping out over the ground.
                                    if ( k % 2 == 0 )
                                    {
                                        const Vector3 away = ring( k, r * 1.8f, 0.0f );
                                        verge.tri3( a, b, Vector3{ away.x, p.y + 0.15f, away.z }, low, low, high );
                                    }
                                    else
                                        verge.tri3( Vector3Lerp( top, arm, static_cast<float>( k ) / 8.0f ), Vector3Lerp( top, arm, static_cast<float>( k + 2 ) / 8.0f ),
                                                    Vector3Lerp( cc, arm, 0.6f ), high, high, low );
                                }
                                verge.smoothNormals( drape, 75.0f );
                                verge.leaves( drape );
                                floorLeft -= 2;
                            }
                        }
                    }
                    // Flower carpets: soft drifts, flat on the land where no field and no house is.
                    const float winter = std::max( A.m_season.m_winter, landRow( j ).m_snowCover );
                    if ( here && winter < 0.3f && cardsLeft > -60 )
                    {
                        const std::vector<FloraCarpet> &carpets = floraCarpets( *here );
                        const FloraCarpet *now[8] = {};
                        int                count = 0;
                        float              cover = 0.0f;
                        for ( const FloraCarpet &f : carpets )
                            if ( count < 8 && ( f.m_months & ( 1u << month ) ) ) now[count++] = &f, cover += f.m_cover;
                        // Where the flowers cover most of the land (Namaqualand, the Atacama) the drifts are wider and closer.
                        const bool sheet = cover > 0.65f;
                        for ( int n = 0; n < 3 && count > 0 && cardsLeft > ( sheet ? -60 : 0 ); ++n )
                        {
                            const uint64_t h = hash64( seed + 7700 + at0 * 4 + static_cast<uint64_t>( n ) );
                            if ( hashFloat( h, 1 ) > ( sheet ? 0.85f : 0.35f * std::min( 1.0f, cover ) + ( n == 0 ? 0.15f * cover : 0.0f ) ) )
                                continue;
                            // Neighbours share their colour, so that drifts form.
                            float roll = hashFloat( seed + 7777 + static_cast<uint64_t>( j / 6 ) * 8 + static_cast<uint64_t>( n + 4 * si ), 1 ) * cover;
                            int   pick = 0;
                            while ( pick < count - 1 && roll >= now[pick]->m_cover ) roll -= now[pick++]->m_cover;
                            const FloraCarpet &f = *now[pick];
                            const float r = ( 2.0f + 2.0f * hashFloat( h, 2 ) + 0.7f * static_cast<float>( n ) ) * ( sheet ? 1.7f : 1.0f );
                            const float d = ( n == 0 ? 1.0f + 3.0f * hashFloat( h, 3 ) : n == 1 ? 7.0f + 8.0f * hashFloat( h, 3 ) : 17.0f + 12.0f * hashFloat( h, 3 ) ) + r;
                            const float a = 5.0f * hashFloat( h, 4 );
                            if ( reservedAt( a, d ) || pondAt( j, si, 1 ) ) continue;
                            bool field = false;
                            for ( int k = FieldFirstBand; k <= FieldBodyBands; ++k )
                                field = field || ( d + r > LandOffsets[k] && d - r < LandOffsets[k + 1] && fieldTaken( fieldOfChunk( j, si, k ) ) );
                            const Vector3 mid = spotAt( a, d, 0.13f );
                            if ( field || ( f.m_trees ? !( standing && standing->blocked( mid.x, mid.z, 5.0f, mid.y + 2.2f, mid.y + 16.0f ) ) && !( spot.m_woods > 0.0f )
                                                      : occupied( mid, r * 0.8f ) ) )
                                continue;
                            if ( f.m_trees ) occupied( mid, 0.1f );   // (sorts the grid for the next one)
                            const Color  full = f.m_colour, edge = lerpColor( full, A.m_surface.m_groundA, 0.7f );
                            const Vector3 nrm = Vector3Normalize( { -A.m_forward.x * 0.45f, 1.0f, -A.m_forward.z * 0.45f } );
                            const size_t first = verge.vertexCount();
                            Vector3      rim[8];
                            for ( int k = 0; k < 8; ++k )
                            {
                                const float ang = Tau * static_cast<float>( k ) / 8.0f + hashFloat( h, 5 ) * Tau;
                                const float out = r * ( 0.55f + 0.85f * hashFloat( h, static_cast<uint64_t>( 10 + k ) ) );
                                // (longer along the road than across it)
                                rim[k] = spotAt( a + std::cos( ang ) * out * 1.6f, std::max( 0.5f, d + std::sin( ang ) * out ),
                                                 0.05f + 0.07f * hashFloat( h, static_cast<uint64_t>( 20 + k ) ) );
                            }
                            for ( int k = 0; k < 8; ++k )
                                verge.triSmooth( mid, rim[( k + 1 ) % 8], rim[k], nrm, nrm, nrm,
                                                 scaleColor( full, 0.9f + 0.2f * hashFloat( h, static_cast<uint64_t>( 30 + k / 2 ) ) ), edge, edge );
                            verge.leaves( first );
                            for ( size_t k = first; k < first + 24; k += 3 ) vergeFar.tri( verge.vertexPosition( k ), verge.vertexPosition( k + 1 ), verge.vertexPosition( k + 2 ), lerpColor( full, A.m_surface.m_groundA, 0.35f ) );
                            // Single flowers stand out of the nearest.
                            for ( int k = 0; n == 0 && k < 6; ++k )
                            {
                                const Vector3 p = spotAt( a + 4.0f * ( hashFloat( h, static_cast<uint64_t>( 40 + k ) ) - 0.5f ),
                                                          std::max( 0.7f, d + r * ( hashFloat( h, static_cast<uint64_t>( 50 + k ) ) - 0.8f ) ), 0.0f );
                                const float   up = 0.22f + 0.14f * hashFloat( h, static_cast<uint64_t>( 60 + k ) );
                                verge.triSmooth( { p.x - 0.09f, p.y + up, p.z }, { p.x + 0.09f, p.y + up, p.z }, { p.x, p.y + up - 0.14f, p.z + 0.02f },
                                                 nrm, nrm, nrm, full, full, scaleColor( full, 0.8f ) );
                            }
                            --cardsLeft;
                        }
                    }
                }
                // What stands on the fields near the road (FieldDraw.h): the crop, its edges, groves and bales.
                for ( int k = FieldFirstBand; k <= FieldBehindLine && !wet; ++k )
                {
                    const Field &field = fieldOfChunk( j, si, k );
                    if ( !field.m_rule || ( k > FieldEdgeBands && !field.m_behindLine ) ) continue;
                    // The life scenes of this stretch keep their own crop.
                    if ( reservedAt( 1.0f, LandOffsets[k] + 1.0f ) || reservedAt( 4.0f, LandOffsets[k + 1] - 1.0f ) ||
                         reservedAt( 2.5f, 0.5f * ( LandOffsets[k] + LandOffsets[k + 1] ) ) )
                        continue;
                    const FieldQuad q = fieldQuad( j, si, k );
                    // Not where a building or a tree stands over the band, nor on a driveway.
                    bool taken = false;
                    for ( float f : { 0.2f, 0.5f, 0.8f } )
                        taken = taken || occupied( Vector3Lerp( Vector3Lerp( q.m_p[0][0], q.m_p[0][1], f ),
                                                                Vector3Lerp( q.m_p[1][0], q.m_p[1][1], f ), 0.5f ), 2.2f );
                    if ( taken ) continue;
                    // (A terraced quad has its crop on its steps already.)
                    const bool terraced = fieldTerraced( field, q );
                    if ( !terraced ) fieldCropAppend( verge, vergeFar, field, q );
                    fieldEdgeAppend( verge, vergeFar, field, q );
                    if ( terraced || !field.m_crop || ( k > FieldBodyBands && !field.m_behindLine ) ) continue;
                    const CropLook &look = cropLooks()[static_cast<size_t>( field.m_crop->m_look )];
                    const float     la0 = ra.m_lateral[si][k], la1 = ra.m_lateral[si][k + 1];
                    const float     nominal = LandOffsets[k + 1] - LandOffsets[k];
                    // Groves of trees stand in a grid some ten metres apart.
                    if ( ( look.m_extra == CropExtraE::OLIVES || look.m_extra == CropExtraE::OIL_PALMS || look.m_extra == CropExtraE::BANANAS ) &&
                         k <= 2 && j % 2 == 0 )
                    {
                        const PropKindE kind = look.m_extra == CropExtraE::OLIVES ? PropKindE::OLIVE
                                               : look.m_extra == CropExtraE::OIL_PALMS ? PropKindE::PALM
                                                                                      : PropKindE::BANANA;
                        const int  slots = std::max( 1, static_cast<int>( nominal / 9.0f ) );
                        SeasonLook orchard = A.m_season;
                        for ( int i = 0; i < slots && groveBudget > 0; ++i )
                        {
                            const uint64_t key = static_cast<uint64_t>( j ) * 8 + static_cast<uint64_t>( i ) + static_cast<uint64_t>( si ) * 6007;
                            const float    f = ( static_cast<float>( i ) + 0.3f + 0.4f * hashFloat( seed + 890, key ) ) / static_cast<float>( slots );
                            const float    l = lerpf( la0, la1, f );
                            verge.append( models.prop( kind, hash64( key ) ), onGround( j, 0.0f, l, 1.0f + 3.0f * hashFloat( seed + 891, key ), -0.05f ),
                                          hashFloat( seed + 892, key ) * Tau, 0.85f + 0.3f * hashFloat( seed + 893, key ), 1.0f,
                                          models.keys( kind ), &orchard, hashFloat( seed + 894, key ) );
                            --groveBudget;
                        }
                    }
                    // Bales, haystacks and straw stacks on the stubble.
                    if ( look.m_extra >= CropExtraE::ROUND_BALES && plantBudget > 0 &&
                         hashFloat( seed + 900 + static_cast<uint64_t>( k ), static_cast<uint64_t>( j ) + static_cast<uint64_t>( si ) * 100003 ) <
                             ( look.m_extra == CropExtraE::ROUND_BALES ? 0.14f : 0.1f ) )
                    {
                        const uint64_t key = static_cast<uint64_t>( j ) * 4 + static_cast<uint64_t>( k ) + static_cast<uint64_t>( si ) * 5003;
                        const float    l = lerpf( la0, la1, 0.3f + 0.4f * hashFloat( seed + 901, key ) );
                        baleAppend( verge, look.m_extra, onGround( j, 0.0f, l, 0.5f + 4.0f * hashFloat( seed + 902, key ), 0.0f ),
                                    A.m_heading + 0.4f * ( hashFloat( seed + 903, key ) - 0.5f ), key );
                        --plantBudget;
                    }
                }
                // Tufts and flowers beyond the shoulder, not on rock or snow, not on a steep face, not in a field's crop.
                if ( !wet && !bare && steep < 0.9f && plantBudget > 0 )
                {
                    const LifeContext vc = lifeContext( j, side, ruleOfLife );
                    if ( ruleOfLife && ruleOfLife->m_country )
                    {
                        VergeCell cell;
                        cell.m_seed = hash64( seed ^ ( side < 0 ? 0x5151ull : 0x5252ull ) );
                        cell.m_segment = j;
                        cell.m_length = SegmentLength;
                        cell.m_choice = plantsFor( vergeLines(), vc, month, false );
                        const bool crop = fieldOfChunk( j, si, 1 ).m_rule != nullptr;
                        cell.m_reach = crop ? LandOffsets[1] - 0.6f : VergeReach;
                        cell.m_soil = A.m_surface.m_groundA;
                        cell.m_ground = [&]( float along, float dist )
                        {
                            const float t = along / SegmentLength;
                            const float l = fsd * ( lerpf( A.m_edge, B.m_edge, t ) + dist );
                            return onGround( j, 0.0f, l, along, -0.03f );
                        };
                        cell.m_free = [&]( float along, float dist )
                        {
                            if ( dist >= LandOffsets[1] && pondAt( j, si, 1 ) ) return false;
                            return !reservedAt( along, dist ) && !occupied( cell.m_ground( along, dist ), 0.8f );
                        };
                        plantBudget -= vergeScatter( cell, verge, plantBudget );
                    }
                }
            }
            // Fresh water: reeds, cattails and papyrus along the bank, lilies and lotus on the water.
            if ( spot.m_lake && plantBudget > 0 )
            {
                const int       si = side < 0.0f ? 0 : 1;
                const LandRow  &ra = landRow( j );
                const float     level = A.m_terrain.m_seaLevel + A.m_seg->m_trench;
                float           shoreAt = -1.0f;
                for ( int k = 0; k + 1 < LandRows && shoreAt < 0.0f; ++k )
                    if ( ra.m_height[si][k] > level && ra.m_height[si][k + 1] <= level )
                        shoreAt = lerpf( std::abs( ra.m_lateral[si][k] ), std::abs( ra.m_lateral[si][k + 1] ),
                                         ( ra.m_height[si][k] - level ) / std::max( 0.01f, ra.m_height[si][k] - ra.m_height[si][k + 1] ) );
                const BiomeDef *rr = nullptr;
                const LifeContext wc = lifeContext( j, side, rr );
                const PlantChoice water = plantsFor( vergeLines(), [&]
                                                     {
                                                         LifeContext x = wc;
                                                         x.m_fresh = true;
                                                         return x;
                                                     }(),
                                                     monthOf( m_seasons.dateAt( sj ) ), true );
                if ( shoreAt > A.m_edge + 2.0f && level >= -8.0f && !water.m_lines.empty() )
                {
                    const int n = 1 + static_cast<int>( 3.0f * std::min( 1.0f, water.m_total ) );
                    for ( int i = 0; i < n && plantBudget > 0; ++i )
                    {
                        const uint64_t key = static_cast<uint64_t>( j ) * 16 + static_cast<uint64_t>( i ) + static_cast<uint64_t>( si ) * 9973;
                        const PlantLine *line = pickPlant( water, hashFloat( seed + 950, key ) );
                        if ( !line ) continue;
                        const PlantShapeE shape = plantLooks()[static_cast<size_t>( line->m_look )].m_shape;
                        const bool        afloat = shape == PlantShapeE::PAD || shape == PlantShapeE::LOTUS;
                        const float       ua = hashFloat( seed + 951, key ) * SegmentLength, t = ua / SegmentLength;
                        const float       out = afloat ? shoreAt + 1.0f + 6.0f * hashFloat( seed + 952, key ) : shoreAt - 1.4f + 2.2f * hashFloat( seed + 952, key );
                        const float       l = side * out;
                        Vector3           p = Vector3Lerp( at( A, l, 0.0f ), at( B, l, 0.0f ), t );
                        const float       waterY = at( A, l, level ).y;
                        p.y = afloat ? waterY + 0.04f : std::max( groundY( j, t, l ), waterY ) - 0.05f;
                        plantAppend( verge, line->m_look, p, hashFloat( seed + 953, key ) * Tau, 0.8f + 0.6f * hashFloat( seed + 954, key ), hash64( key ) );
                        --plantBudget;
                    }
                }
            }
            // The ponds of a marsh carry lilies, lotus and reeds.
            if ( spot.m_pond && plantBudget > 0 )
            {
                const int si = side < 0.0f ? 0 : 1;
                for ( int k = 1; k <= 4 && plantBudget > 0; ++k )
                {
                    if ( !pondAt( j, si, k ) ) continue;
                    const BiomeDef   *rr = nullptr;
                    LifeContext       pc = lifeContext( j, side, rr );
                    pc.m_fresh = true;
                    const PlantChoice water = plantsFor( vergeLines(), pc, monthOf( m_seasons.dateAt( sj ) ), true );
                    if ( water.m_lines.empty() ) continue;
                    const LandRow &ra = landRow( j ), &rb = landRow( j + 1 );
                    const float    la0 = std::abs( ra.m_lateral[si][k] ), la1 = std::abs( ra.m_lateral[si][k + 1] );
                    const float    y = std::min( { ra.m_height[si][k], ra.m_height[si][k + 1], rb.m_height[si][k], rb.m_height[si][k + 1] } ) - 0.15f;
                    for ( int i = 0; i < 2 && plantBudget > 0; ++i )
                    {
                        const uint64_t key = static_cast<uint64_t>( j ) * 64 + static_cast<uint64_t>( k * 4 + i ) + static_cast<uint64_t>( si ) * 99991;
                        const PlantLine *line = pickPlant( water, hashFloat( seed + 960, key ) );
                        if ( !line ) continue;
                        const PlantShapeE shape = plantLooks()[static_cast<size_t>( line->m_look )].m_shape;
                        const bool        afloat = shape == PlantShapeE::PAD || shape == PlantShapeE::LOTUS;
                        const float       t = hashFloat( seed + 961, key ), f = afloat ? 0.2f + 0.6f * hashFloat( seed + 962, key ) : ( i == 0 ? 0.04f : 0.96f );
                        const float       l = side * lerpf( la0, la1, f );
                        Vector3           p = Vector3Lerp( at( A, l, y ), at( B, l, y ), t );
                        p.y += afloat ? 0.05f : -0.05f;
                        plantAppend( verge, line->m_look, p, hashFloat( seed + 963, key ) * Tau, 0.8f + 0.5f * hashFloat( seed + 964, key ), hash64( key ) );
                        --plantBudget;
                    }
                }
            }
            }
        scenery.append( verge, Vector3{ 0.0f, 0.0f, 0.0f }, 0.0f, 1.0f );
        sceneryFar.append( vergeFar, Vector3{ 0.0f, 0.0f, 0.0f }, 0.0f, 1.0f );
    }

    // Street and village life: the scenes whose middle lies in this chunk, baked where the land allows them.
    {
        int built = 0;
        for ( const LifePlan &p : lifePlans )
        {
            if ( p.m_anchor < i0 || p.m_anchor >= i0 + ChunkSegments || built >= LifeMaxScenes ) continue;
            const LifeScene &sc = *p.m_scene;
            const LifeReach  rc = lifeReach( sc.m_kind );
            const float      fs = static_cast<float>( p.m_side );
            const int        si = p.m_side < 0 ? 0 : 1;
            long             ja = p.m_anchor;
            float            ua = SegmentLength * 0.5f;   // metres along from segment ja's start
            float            off = rc.m_near;             // from the road's edge to the anchor
            float            waterY = -1e9f;
            const long       half = static_cast<long>( std::ceil( rc.m_along * 0.5f / SegmentLength ) );
            bool             ok = true;
            if ( sc.m_place == LifePlaceE::TOWN )
            {
                if ( rc.m_shop )
                {
                    // In front of the shop nearest the cell's middle on that side.
                    const double mid = ( static_cast<double>( p.m_anchor ) + 0.5 ) * SegmentLength;
                    const ShopSpan *best = nullptr;
                    for ( const ShopSpan &sf : shopFronts )
                        if ( sf.m_side == p.m_side && std::abs( sf.m_s - mid ) < 30.0 &&
                             ( !best || std::abs( sf.m_s - mid ) < std::abs( best->m_s - mid ) ) )
                            best = &sf;
                    if ( !best ) continue;
                    ja = static_cast<long>( std::floor( best->m_s / SegmentLength ) );
                    ua = static_cast<float>( best->m_s - static_cast<double>( ja ) * SegmentLength );
                }
                {
                    // The whole scene lies inside this chunk (the pavement's narrowing reaches no other): moved along.
                    const double lo = static_cast<double>( i0 ) * SegmentLength + 0.5 * static_cast<double>( rc.m_along ),
                                 hi = static_cast<double>( i0 + ChunkSegments ) * SegmentLength - 0.5 * static_cast<double>( rc.m_along );
                    if ( lo > hi )
                    {
                        ok = false;
                    }
                    else
                    {
                        const double at0 = std::clamp( static_cast<double>( ja ) * SegmentLength + static_cast<double>( ua ), lo, hi );
                        ja = static_cast<long>( std::floor( at0 / SegmentLength ) );
                        ua = static_cast<float>( at0 - static_cast<double>( ja ) * SegmentLength );
                    }
                }
                // On a waterfront the scene keeps clear of the railing.
                const float keep = landRow( ja ).m_frontSeg[si] ? 0.6f : 0.0f;
                for ( long q = ja - half; q <= ja + half; ++q ) ok = ok && landRow( q ).m_pave[si] >= rc.m_depth + 0.5f + keep;
                off = landRow( ja ).m_pave[si] - rc.m_depth - keep;
            }
            const Cross &A0 = landRow( ja ).m_cross;
            if ( sc.m_place == LifePlaceE::VILLAGE || sc.m_place == LifePlaceE::FIELD )
                ok = ok && !reliefTakes( track, ja, fs * ( A0.m_edge + rc.m_near + rc.m_depth ), A0.m_edge );
            if ( ok && sc.m_place == LifePlaceE::WATER )
            {
                // The shore: where the land meets the water; the anchor lies so far back from it that the scene's
                // waterline falls there.
                const LandRow &row = landRow( ja );
                const float    level = A0.m_terrain.m_seaLevel + A0.m_seg->m_trench;
                float          shoreAt = -1.0f;
                for ( int k = 0; k + 1 < LandRows && shoreAt < 0.0f; ++k )
                    if ( row.m_height[si][k] > level && row.m_height[si][k + 1] <= level )
                        shoreAt = lerpf( std::abs( row.m_lateral[si][k] ), std::abs( row.m_lateral[si][k + 1] ),
                                         ( row.m_height[si][k] - level ) / std::max( 0.01f, row.m_height[si][k] - row.m_height[si][k + 1] ) );
                ok = shoreAt > 0.0f && level >= -8.0f && shoreAt - A0.m_edge - rc.m_shore >= rc.m_near;
                if ( ok )
                {
                    off = shoreAt - A0.m_edge - rc.m_shore;
                    waterY = at( A0, fs * shoreAt, level ).y;
                }
            }
            if ( !ok ) continue;
            const float lateral0 = fs * ( A0.m_edge + off );
            LifeSite    site;
            site.m_ground = [&, ja, ua, lateral0, fs]( float u, float v )
            { return onGround( ja, 0.0f, lateral0 + fs * v, ua + u, 0.0f ); };
            site.m_forward = headingForward( A0.m_heading );
            site.m_outward = Vector3Scale( A0.m_right, fs );
            site.m_ctx = p.m_ctx;
            site.m_seed = p.m_seed;
            site.m_waterY = waterY;
            site.m_fromRoad = off;
            site.m_tone = A0.m_surface.m_groundA;
            site.m_models = &models;
            if ( sc.m_place == LifePlaceE::VILLAGE || sc.m_place == LifePlaceE::FIELD )
            {
                // A patch that is not level enough stays as it is.
                float lo = 1e9f, hi = -1e9f;
                for ( float u : { -0.5f, 0.0f, 0.5f } )
                    for ( float v : { 0.0f, 0.5f, 1.0f } )
                    {
                        const float y = site.m_ground( u * rc.m_along, v * rc.m_depth ).y;
                        lo = std::min( lo, y );
                        hi = std::max( hi, y );
                    }
                if ( hi - lo > 1.7f ) continue;
            }
            lifeDogs.clear();
            lifeGames.clear();
            lifeOut.m_people = lifeFairWeather( sc.m_kind ) ? &lifeFairMesh : &lifeMesh;
            const bool stands = lifeBuild( sc, site, lifeOut );
            lifeOut.m_people = &lifeMesh;
            if ( !stands ) continue;
            for ( PlayPatch pp : lifeGames )
            {
                // A patch where a game is played: the field and the players in the road's own coordinates.
                const double base = static_cast<double>( ja ) * SegmentLength + static_cast<double>( ua );
                auto         toS = [&]( double u ) { return base + u; };
                auto         toX = [&]( float v ) { return lateral0 + fs * v; };
                auto         liftAt = [&]( float u, float v )
                {
                    const Vector3 g = site.m_ground( u, v );
                    return static_cast<float>( c.m_origin.m_y + static_cast<double>( g.y ) - track.pointAt( toS( static_cast<double>( u ) ), toX( v ), 0.0f ).m_y );
                };
                const float u0 = static_cast<float>( pp.m_field.m_s0 ), u1 = static_cast<float>( pp.m_field.m_s1 ),
                            v0 = pp.m_field.m_x0, v1 = pp.m_field.m_x1;
                const float x0 = toX( v0 ), x1 = toX( v1 );
                pp.m_field = PlayField{ toS( static_cast<double>( u0 ) ), toS( static_cast<double>( u1 ) ), std::min( x0, x1 ), std::max( x0, x1 ) };
                // Lifts at (s0, x0), (s1, x0), (s0, x1), (s1, x1) of the sorted field.
                const float vLow = fs > 0.0f ? v0 : v1, vHigh = fs > 0.0f ? v1 : v0;
                pp.m_lift[0] = liftAt( u0, vLow );
                pp.m_lift[1] = liftAt( u1, vLow );
                pp.m_lift[2] = liftAt( u0, vHigh );
                pp.m_lift[3] = liftAt( u1, vHigh );
                pp.m_edge = A0.m_edge;
                auto toRoad = [&]( double &s, float &x, float &yaw )
                {
                    s = toS( s );
                    x = toX( x );
                    yaw *= fs;
                };
                for ( PlayerSpec &ps : pp.m_players )
                {
                    toRoad( ps.m_s, ps.m_x, ps.m_yaw );
                    if ( ps.m_zoned )
                    {
                        const float zx0 = toX( ps.m_zone.m_x0 ), zx1 = toX( ps.m_zone.m_x1 );
                        ps.m_zone = PlayField{ toS( ps.m_zone.m_s0 ), toS( ps.m_zone.m_s1 ), std::min( zx0, zx1 ), std::max( zx0, zx1 ) };
                    }
                }
                float ay = 0.0f, by = 0.0f;
                toRoad( pp.m_ball.m_aS, pp.m_ball.m_aX, ay );
                toRoad( pp.m_ball.m_bS, pp.m_ball.m_bX, by );
                c.m_games.push_back( std::move( pp ) );
            }
            for ( const LifeDog &ld : lifeDogs )
            {
                // A free dog: where it lies, as road coordinates for the runtime (it is not in the scenery).
                const Vector3 g = site.m_ground( ld.m_u, ld.m_v );
                DogSpot       d;
                d.m_s = static_cast<double>( ja ) * SegmentLength + static_cast<double>( ua + ld.m_u );
                d.m_x = lateral0 + fs * ld.m_v;
                d.m_lift = static_cast<float>( c.m_origin.m_y + static_cast<double>( g.y ) - track.pointAt( d.m_s, d.m_x, 0.0f ).m_y );
                d.m_yaw = ld.m_theta * fs;
                d.m_edge = A0.m_edge;
                d.m_coat = ld.m_coat;
                d.m_lying = ld.m_lying;
                c.m_dogs.push_back( d );
            }
            ++built;
            if ( tryOut )
                std::printf( "LIFE %s side %d at %.0f m, %d people\n", lifeKindName( sc.m_kind ), p.m_side,
                             ( static_cast<double>( ja ) + 0.5 ) * SegmentLength, lifeOut.m_peopleCount );
            if ( sc.m_place == LifePlaceE::TOWN )
            {
                // The people who walk there keep to the pavement's inner part.
                const double mid = static_cast<double>( ja ) * SegmentLength + static_cast<double>( ua );
                // Where the scene stands, the shops and the dwellings put nothing out.
                const auto taken = [&]( const auto &b )
                {
                    return b.first.m_side == p.m_side &&
                           std::abs( b.first.m_s - mid ) < static_cast<double>( rc.m_along * 0.5f + b.first.m_half );
                };
                std::erase_if( shopBays, taken );
                std::erase_if( homeBays, taken );
                for ( Walkway &w : c.m_walkways )
                    if ( w.m_kind == WalkwayE::PAVEMENT && w.m_side == p.m_side &&
                         std::abs( ( static_cast<double>( w.m_seg ) + 0.5 ) * SegmentLength - mid ) < static_cast<double>( rc.m_along * 0.5f ) )
                        w.m_width = std::max( 0.6f, w.m_width - rc.m_depth );
            }
        }
    }

    // Testing: how much of a chunk's scenery the festival is, into the file the variable names.
    if ( const char *path = std::getenv( "SUNSTREAK_FESTIVE_LOG" ); path && festive.triangles() > 0 )
        if ( std::FILE *out = std::fopen( path, "a" ) )
        {
            std::fprintf( out, "chunk %ld: festive %zu of %zu scenery triangles; %s\n", c.m_index, festive.triangles(),
                          scenery.triangleCount(), festive.shares().c_str() );
            std::fclose( out );
        }

    // The canyon and the rock walls of the place (Relief.h).
    {
        ReliefLand land;
        land.m_plain = [&]( long j, int s, float a )
        {
            const Cross &X = landRow( j ).m_cross;
            return plainHeight( track, j, ( s == 0 ? -1.0f : 1.0f ) * ( X.m_edge + a ), X.m_terrain, X.m_edge );
        };
        land.m_colour = [&]( long j, int s, float a, float y ) { return landTone( j, s, a, y ); };
        land.m_trees = [&]( long j )
        {
            float all = 0.0f, conifers = 0.0f;
            for ( const PropRule &pr : biomeDef( static_cast<BiomeE>( track.segment( j ).m_biome ) ).m_props )
                if ( isTree( pr.m_kind ) && !pr.m_onWater && pr.m_perStage == 0 )
                {
                    all += pr.m_chance;
                    if ( isConifer( pr.m_kind ) ) conifers += pr.m_chance;
                }
            return Vector2{ all, all > 0.0f ? conifers / all : 0.0f };
        };
        reliefBake( track, i0, ChunkSegments, c.m_origin, land, ground, props );
    }

    // The goods in front of the shops' windows, where no scene of street life took the pavement.
    for ( const auto &[span, front] : shopBays ) buildShopGoods( front, scenery );
    for ( const auto &[span, home] : homeBays ) buildHomeThings( home, scenery );

    // People stand at the shops: the pavements in front of one.
    for ( Walkway &w : c.m_walkways )
        for ( const ShopSpan &sf : shopFronts )
            if ( w.m_kind == WalkwayE::PAVEMENT && w.m_side == sf.m_side &&
                 std::abs( ( static_cast<double>( w.m_seg ) + 0.5 ) * SegmentLength - sf.m_s ) < static_cast<double>( sf.m_half ) )
                w.m_flags = static_cast<uint8_t>( w.m_flags | WalkShop );

    c.m_ground = std::move( ground );
    c.m_props = std::move( props );
    c.m_scenery = std::move( scenery );
    c.m_sceneryFar = std::move( sceneryFar );
    c.m_glass = std::move( glass );
    c.m_decals = std::move( decals );
    c.m_life = std::move( lifeMesh );
    c.m_lifeFair = std::move( lifeFairMesh );
    // The tide's water (Tide.h): a flat sheet at the road's height, which the renderer draws as high as the water
    // stands. At the causeway's ends it dips away under the flats.
    for ( long j = i0; j < i0 + ChunkSegments; ++j )
    {
        const Segment &seg = track.segment( j );
        const float    share = placeShare( seg, &BiomeDef::m_tide ), next = placeShare( track.segment( j + 1 ), &BiomeDef::m_tide );
        if ( share <= 0.0f && next <= 0.0f ) continue;
        if ( c.m_tideStage < 0 ) c.m_tideStage = seg.m_stage;
        const Cross  &A = landRow( j ).m_cross, &B = landRow( j + 1 ).m_cross;
        const Color   muddy = lerpColor( A.m_sea.m_color, Color{ 150, 160, 140, 255 }, 0.35f );
        constexpr float Across[] = { -600.0f, -260.0f, -130.0f, -60.0f, -26.0f, -9.0f, 0.0f,
                                     9.0f,    26.0f,   60.0f,   130.0f, 260.0f, 600.0f };
        auto spot = []( const Cross &X, float l, float w )
        {
            Vector3 p = Vector3Add( at( X, 0.0f, 0.0f ), Vector3Scale( X.m_right, l ) );
            p.y += ( w - 1.0f ) * 4.0f;
            return p;
        };
        for ( size_t k = 0; k + 1 < std::size( Across ); ++k )
            c.m_tide.quad( spot( A, Across[k], share ), spot( B, Across[k], next ), spot( B, Across[k + 1], next ),
                           spot( A, Across[k + 1], share ), muddy, Mat{ 0.0f, 0.95f } );
    }
    placeFarm( track, m_seasons, models, c );
}

}   // namespace sunstreak
