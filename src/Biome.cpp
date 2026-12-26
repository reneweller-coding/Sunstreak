/**
 * @file Biome.cpp
 * @brief The biomes and their blending.
 * @author Rene Weller
 */
#include "Biome.h"
#include "StartLog.h"
#include "Data.h"

#include "MathUtil.h"

#include <array>
#include <utility>

namespace sunstreak
{

/**
 * @brief An environment with the values most biomes share.
 * @return the defaults
 */
Environment baseEnvironment()
{
    Environment e{};
    e.m_sunIntensity = 1.0f;
    e.m_sunElevation = 35.0f;
    e.m_sunAzimuth = 20.0f;
    e.m_sunSize = 1.6f;
    e.m_sunStripes = 0.0f;
    e.m_fogDensity = 0.0012f;
    e.m_mountainHeight = 4.0f;
    e.m_cloudAmount = 0.35f;
    e.m_cloudColor = Color{ 255, 255, 255, 255 };
    e.m_stars = 0.0f;
    e.m_headlights = 0.0f;
    e.m_rain = 0.0f;
    e.m_snow = 0.0f;
    e.m_lightning = 0.0f;
    e.m_exposure = 1.0f;
    e.m_saturation = 1.08f;
    e.m_bloom = 0.6f;
    e.m_planetElevation = 20.0f;
    e.m_planetAzimuth = 30.0f;
    return e;
}

namespace
{

/**
 * @brief Shorthand for an opaque colour.
 * @param[in] r  red
 * @param[in] g  green
 * @param[in] b  blue
 * @return the colour
 */
constexpr Color rgb( int r, int g, int b )
{
    return Color{ static_cast<unsigned char>( r ), static_cast<unsigned char>( g ), static_cast<unsigned char>( b ),
                  255 };
}

/**
 * @brief The common part of an environment in one call.
 * @param[in] zenith     sky straight up
 * @param[in] horizon    sky at the horizon
 * @param[in] sun        sun colour
 * @param[in] intensity  sun strength
 * @param[in] elevation  sun height (degrees)
 * @param[in] azimuth    sun direction (degrees)
 * @param[in] ambTop     light from above
 * @param[in] ambBottom  light from below
 * @param[in] fog        haze colour
 * @param[in] density    haze per metre
 * @param[in] nearRange  nearer mountains
 * @param[in] farRange   farther mountains
 * @param[in] height     mountain height (degrees)
 * @return the environment (the rest as in baseEnvironment())
 */
Environment sky( Color zenith, Color horizon, Color sun, float intensity, float elevation, float azimuth, Color ambTop,
                 Color ambBottom, Color fog, float density, Color nearRange, Color farRange, float height )
{
    Environment e = baseEnvironment();
    e.m_skyZenith = zenith;
    e.m_skyHorizon = horizon;
    e.m_sunColor = sun;
    e.m_sunIntensity = intensity;
    e.m_sunElevation = elevation;
    e.m_sunAzimuth = azimuth;
    e.m_ambientTop = ambTop;
    e.m_ambientBottom = ambBottom;
    e.m_fogColor = fog;
    e.m_fogDensity = density;
    e.m_mountainNear = nearRange;
    e.m_mountainFar = farRange;
    e.m_mountainHeight = height;
    return e;
}

/**
 * @brief The colours of road and ground in one call.
 * @param[in] a         ground stripes one
 * @param[in] b         ground stripes two
 * @param[in] farGround far ground
 * @param[in] road      asphalt
 * @param[in] rumbleA   kerb one
 * @param[in] rumbleB   kerb two
 * @param[in] line      markings
 * @param[in] shoulder  verge (and steep rock faces)
 * @param[in] water     water
 * @return the surface
 */
Surface ground( Color a, Color b, Color farGround, Color road, Color rumbleA, Color rumbleB, Color line, Color shoulder,
                Color water )
{
    Surface s{};
    s.m_groundA = a;
    s.m_groundB = b;
    s.m_groundFar = farGround;
    s.m_road = road;
    s.m_roadAlt = scaleColor( road, 0.93f );
    s.m_rumbleA = rumbleA;
    s.m_rumbleB = rumbleB;
    s.m_line = line;
    s.m_shoulder = shoulder;
    s.m_water = water;
    s.m_waterSet = true;
    return s;
}

/**
 * @brief The road's character in one call.
 * @param[out] d        the biome
 * @param[in]  grip     tyre grip
 * @param[in]  curvy    how often it bends
 * @param[in]  sharp    how tight
 * @param[in]  hilly    how much it climbs
 * @param[in]  lanes    lanes
 * @param[in]  traffic  traffic density
 * @param[in]  station  radio station in automatic mode
 */
void style( BiomeDef &d, float grip, float curvy, float sharp, float hilly, int lanes, float traffic, int station )
{
    d.m_grip = grip;
    d.m_curviness = curvy;
    d.m_sharpness = sharp;
    d.m_hilliness = hilly;
    d.m_lanes = lanes;
    d.m_traffic = traffic;
    d.m_station = station;
}

thread_local bool g_building = false;   ///< this thread is in makeBiomes()

/**
 * @brief Builds the table of biomes: the compiled ones, then the places of the data files.
 * @return all of them, indexed by BiomeE (and the numbers past it)
 */
std::vector<BiomeDef> makeBiomes()
{
    std::vector<BiomeDef> b( static_cast<size_t>( BiomeE::COUNT ) );

    {   // Night metro: four lanes, lamps, towers, heavy traffic.
        BiomeDef &d = b[static_cast<size_t>( BiomeE::CITY )];
        d.m_town = true;
        d.m_name = "NIGHT METRO";
        Environment e = baseEnvironment();
        e.m_skyZenith = rgb( 6, 8, 26 );
        e.m_skyHorizon = rgb( 46, 34, 80 );
        e.m_sunColor = rgb( 160, 176, 230 );
        e.m_sunIntensity = 0.22f;
        e.m_sunElevation = 34.0f;
        e.m_sunAzimuth = 25.0f;
        e.m_sunSize = 1.2f;
        e.m_ambientTop = rgb( 46, 50, 86 );
        e.m_ambientBottom = rgb( 30, 26, 40 );
        e.m_fogColor = rgb( 34, 30, 64 );
        e.m_fogDensity = 0.0016f;
        e.m_mountainNear = rgb( 20, 18, 40 );
        e.m_mountainFar = rgb( 40, 34, 70 );
        e.m_mountainHeight = 2.0f;
        e.m_cloudAmount = 0.2f;
        e.m_cloudColor = rgb( 60, 50, 90 );
        e.m_stars = 0.4f;
        e.m_headlights = 1.0f;
        e.m_exposure = 1.15f;
        e.m_saturation = 1.15f;
        e.m_bloom = 1.1f;
        d.m_env = e;
        d.m_surface = { rgb( 44, 46, 56 ),
                        rgb( 40, 42, 52 ),
                        rgb( 30, 32, 40 ),
                        rgb( 52, 52, 62 ),
                        rgb( 48, 48, 58 ),
                        rgb( 220, 200, 60 ),
                        rgb( 40, 40, 44 ),
                        rgb( 236, 230, 200 ),
                        rgb( 60, 60, 66 ),
                        rgb( 20, 30, 50 ),
                        0.0f,
                        0.0f };
        d.m_terrain = { 4.0f, 0.0f, 0.0f, 0.0f, 0.0f };
        d.m_grip = 1.0f;
        d.m_curviness = 0.35f;
        d.m_sharpness = 0.3f;
        d.m_hilliness = 0.3f;
        d.m_lanes = 4;
        d.m_traffic = 1.5f;
        d.m_railLeft = true;
        d.m_railRight = true;
        d.m_lampSpacing = 35.0f;
        d.m_props = { { PropKindE::BUILDING, 0.35f, 12.0f, 70.0f, 0.8f, 1.6f },
                      { PropKindE::TOWER, 0.08f, 50.0f, 220.0f, 0.8f, 1.6f },
                      { PropKindE::BILLBOARD, 0.03f, 6.0f, 14.0f, 1.0f, 1.2f } };
    }
    {   // Storm marsh: rain, thick fog, flashes, slippery.
        BiomeDef &d = b[static_cast<size_t>( BiomeE::MARSH )];
        d.m_name = "STORM MARSH";
        Environment e = baseEnvironment();
        e.m_skyZenith = rgb( 36, 44, 54 );
        e.m_skyHorizon = rgb( 92, 102, 108 );
        e.m_sunColor = rgb( 180, 190, 200 );
        e.m_sunIntensity = 0.35f;
        e.m_sunElevation = 20.0f;
        e.m_sunSize = 3.0f;
        e.m_ambientTop = rgb( 90, 100, 110 );
        e.m_ambientBottom = rgb( 50, 56, 50 );
        e.m_fogColor = rgb( 84, 94, 98 );
        e.m_fogDensity = 0.0034f;
        e.m_mountainNear = rgb( 60, 68, 72 );
        e.m_mountainFar = rgb( 80, 90, 96 );
        e.m_mountainHeight = 2.0f;
        e.m_cloudAmount = 1.0f;
        e.m_cloudColor = rgb( 70, 78, 86 );
        e.m_headlights = 0.8f;
        e.m_rain = 1.0f;
        e.m_lightning = 1.0f;
        e.m_saturation = 0.9f;
        e.m_bloom = 0.8f;
        d.m_env = e;
        d.m_surface = { rgb( 72, 88, 56 ),
                        rgb( 64, 80, 50 ),
                        rgb( 60, 72, 52 ),
                        rgb( 62, 64, 70 ),
                        rgb( 58, 60, 66 ),
                        rgb( 230, 230, 230 ),
                        rgb( 40, 40, 40 ),
                        rgb( 230, 230, 220 ),
                        rgb( 90, 90, 80 ),
                        rgb( 46, 60, 64 ),
                        0.0f,
                        0.0f };
        d.m_terrain = { 6.0f, -2.0f, -2.0f, 0.0f, 1.0f };
        d.m_grip = 0.86f;
        d.m_curviness = 0.6f;
        d.m_sharpness = 0.5f;
        d.m_hilliness = 0.25f;
        d.m_lanes = 2;
        d.m_traffic = 0.7f;
        d.m_postSpacing = 25.0f;
        d.m_props = { { PropKindE::DEAD_TREE, 0.12f, 4.0f, 80.0f, 0.8f, 1.5f },
                      { PropKindE::REEDS, 0.45f, 2.0f, 40.0f, 0.7f, 1.3f },
                      { PropKindE::POLE, 0.06f, 7.0f, 7.0f, 1.0f, 1.0f },
                      { PropKindE::BUSH, 0.06f, 3.0f, 40.0f, 0.6f, 1.0f } };
    }
    {   // Neon horizon: synthwave grid, striped sun, glowing lines.
        BiomeDef &d = b[static_cast<size_t>( BiomeE::NEON )];
        d.m_name = "NEON HORIZON";
        Environment e = baseEnvironment();
        e.m_skyZenith = rgb( 14, 0, 36 );
        e.m_skyHorizon = rgb( 230, 50, 140 );
        e.m_sunColor = rgb( 255, 120, 80 );
        e.m_sunIntensity = 0.6f;
        e.m_sunElevation = 9.0f;
        e.m_sunAzimuth = 0.0f;
        e.m_sunSize = 7.5f;
        e.m_sunStripes = 1.0f;
        e.m_ambientTop = rgb( 70, 30, 110 );
        e.m_ambientBottom = rgb( 40, 10, 50 );
        e.m_fogColor = rgb( 70, 14, 80 );
        e.m_fogDensity = 0.0011f;
        e.m_mountainNear = rgb( 26, 6, 46 );
        e.m_mountainFar = rgb( 90, 20, 110 );
        e.m_mountainHeight = 5.0f;
        e.m_cloudAmount = 0.0f;
        e.m_stars = 1.0f;
        e.m_headlights = 0.6f;
        e.m_exposure = 1.1f;
        e.m_saturation = 1.2f;
        e.m_bloom = 1.0f;
        d.m_env = e;
        d.m_surface = { rgb( 16, 8, 34 ),
                        rgb( 20, 10, 40 ),
                        rgb( 14, 6, 30 ),
                        rgb( 24, 18, 42 ),
                        rgb( 28, 22, 48 ),
                        rgb( 255, 40, 200 ),
                        rgb( 40, 220, 255 ),
                        rgb( 60, 230, 255 ),
                        rgb( 34, 20, 60 ),
                        rgb( 30, 10, 60 ),
                        1.0f,
                        1.0f };
        d.m_terrain = { 26.0f, 6.0f, 6.0f, 0.0f, 0.0f };
        d.m_grip = 1.0f;
        d.m_curviness = 0.5f;
        d.m_sharpness = 0.45f;
        d.m_hilliness = 0.65f;
        d.m_lanes = 3;
        d.m_traffic = 0.9f;
        d.m_postSpacing = 20.0f;
        d.m_props = { { PropKindE::NEON_PILLAR, 0.06f, 4.0f, 40.0f, 0.8f, 1.4f },
                      { PropKindE::PYRAMID, 0.012f, 40.0f, 240.0f, 1.0f, 2.5f } };
    }

    // Radio stations of the first eight (0 Sunset FM, 1 Turbo House, 2 Amiga Techno, 3 Trance Gate,
    // 4 Jungle Pressure, 5 8-Bit Racer, 6 Fusion Drive, 7 Big Beat).
    b[static_cast<size_t>( BiomeE::MEADOW )].m_station = 6;
    b[static_cast<size_t>( BiomeE::CITY )].m_station = 1;
    b[static_cast<size_t>( BiomeE::MARSH )].m_station = 4;
    b[static_cast<size_t>( BiomeE::NEON )].m_station = 0;

    auto at = [&]( BiomeE e ) -> BiomeDef & { return b[static_cast<size_t>( e )]; };

    {   // Neon rain: cyberpunk city, wet streets.
        BiomeDef &d = at( BiomeE::NEON_RAIN );
        d.m_name = "NEON RAIN";
        d.m_town = true;
        d.m_env = sky( rgb( 10, 6, 24 ), rgb( 60, 30, 80 ), rgb( 180, 140, 255 ), 0.15f, 30.0f, 0.0f, rgb( 50, 40, 90 ),
                       rgb( 40, 30, 50 ), rgb( 50, 30, 70 ), 0.0024f, rgb( 20, 14, 36 ), rgb( 40, 26, 60 ), 3.0f );
        d.m_env.m_sunSize = 1.0f;
        d.m_env.m_cloudAmount = 0.9f;
        d.m_env.m_cloudColor = rgb( 60, 40, 80 );
        d.m_env.m_rain = 1.0f;
        d.m_env.m_headlights = 1.0f;
        d.m_env.m_exposure = 1.2f;
        d.m_env.m_saturation = 1.25f;
        d.m_env.m_bloom = 1.2f;
        d.m_surface =
            ground( rgb( 30, 30, 40 ), rgb( 26, 26, 36 ), rgb( 22, 22, 32 ), rgb( 34, 34, 44 ), rgb( 255, 40, 180 ),
                    rgb( 30, 30, 40 ), rgb( 60, 220, 255 ), rgb( 40, 40, 50 ), rgb( 20, 20, 40 ) );
        d.m_surface.m_lineGlow = 0.5f;
        d.m_terrain = { 3.0f, 0.0f, 0.0f, 0.0f, 0.0f };
        style( d, 0.88f, 0.45f, 0.4f, 0.25f, 3, 1.4f, 4 );
        d.m_railLeft = true;
        d.m_railRight = true;
        d.m_lampSpacing = 30.0f;
        d.m_props = { { PropKindE::NEON_TOWER, 0.3f, 12.0f, 70.0f, 0.8f, 1.5f },
                      { PropKindE::TOWER, 0.08f, 50.0f, 220.0f, 0.8f, 1.6f },
                      { PropKindE::BILLBOARD, 0.06f, 6.0f, 14.0f, 1.0f, 1.2f } };
    }
    {   // Dawn expressway: four lanes, sound walls, sign gantries, the sun straight ahead.
        BiomeDef &d = at( BiomeE::EXPRESSWAY );
        d.m_name = "DAWN EXPRESSWAY";
        d.m_town = true;
        d.m_env =
            sky( rgb( 70, 90, 160 ), rgb( 255, 190, 140 ), rgb( 255, 190, 130 ), 1.1f, 3.0f, 0.0f, rgb( 120, 120, 160 ),
                 rgb( 110, 90, 80 ), rgb( 230, 180, 160 ), 0.0012f, rgb( 90, 80, 110 ), rgb( 170, 140, 160 ), 2.0f );
        d.m_env.m_sunSize = 2.8f;
        d.m_env.m_cloudAmount = 0.4f;
        d.m_env.m_cloudColor = rgb( 255, 190, 170 );
        d.m_env.m_headlights = 0.3f;
        d.m_env.m_bloom = 0.9f;
        d.m_surface = ground( rgb( 110, 130, 80 ), rgb( 100, 120, 74 ), rgb( 110, 120, 100 ), rgb( 80, 80, 88 ),
                              rgb( 220, 220, 220 ), rgb( 120, 120, 120 ), rgb( 245, 245, 245 ), rgb( 120, 120, 124 ),
                              rgb( 70, 100, 140 ) );
        d.m_terrain = { 6.0f, 2.0f, 2.0f, 0.0f, 0.0f };
        style( d, 1.0f, 0.25f, 0.2f, 0.2f, 4, 1.6f, 0 );
        d.m_railLeft = true;
        d.m_railRight = true;
        d.m_walls = true;
        d.m_gantrySpacing = 450.0f;
        d.m_lampSpacing = 50.0f;
        d.m_props = { { PropKindE::BUILDING, 0.04f, 30.0f, 120.0f, 0.8f, 1.4f },
                      { PropKindE::TOWER, 0.02f, 80.0f, 250.0f, 0.8f, 1.4f },
                      { PropKindE::OAK, 0.05f, 20.0f, 60.0f, 0.8f, 1.3f } };
    }
    {   // Lunar highway: black sky, the Earth above, low gravity.
        BiomeDef &d = at( BiomeE::MOON );
        d.m_name = "LUNAR HIGHWAY";
        d.m_env = sky( rgb( 0, 0, 0 ), rgb( 6, 6, 10 ), rgb( 255, 255, 250 ), 1.6f, 25.0f, 60.0f, rgb( 40, 40, 50 ),
                       rgb( 60, 60, 64 ), rgb( 10, 10, 14 ), 0.0004f, rgb( 70, 70, 74 ), rgb( 100, 100, 104 ), 5.0f );
        d.m_env.m_sunSize = 1.0f;
        d.m_env.m_cloudAmount = 0.0f;
        d.m_env.m_stars = 1.0f;
        d.m_env.m_planetSize = 6.0f;
        d.m_env.m_planetElevation = 18.0f;
        d.m_env.m_planetAzimuth = -20.0f;
        d.m_env.m_planetColor = rgb( 70, 120, 220 );
        d.m_env.m_headlights = 0.5f;
        d.m_env.m_saturation = 0.9f;
        d.m_env.m_bloom = 0.7f;
        d.m_surface =
            ground( rgb( 120, 120, 118 ), rgb( 112, 112, 110 ), rgb( 100, 100, 98 ), rgb( 54, 54, 58 ),
                    rgb( 240, 240, 240 ), rgb( 240, 120, 20 ), rgb( 240, 200, 60 ), rgb( 90, 90, 90 ), rgb( 0, 0, 0 ) );
        d.m_terrain = { 20.0f, 4.0f, 4.0f, 0.0f, 0.0f };
        style( d, 0.9f, 0.45f, 0.4f, 0.7f, 2, 0.3f, 3 );
        d.m_gravity = 0.35f;
        d.m_postSpacing = 40.0f;
        d.m_props = { { PropKindE::CRATER, 0.06f, 6.0f, 120.0f, 0.8f, 2.5f },
                      { PropKindE::DOME, 0.008f, 30.0f, 150.0f, 0.9f, 1.4f },
                      { PropKindE::ANTENNA, 0.008f, 20.0f, 120.0f, 0.9f, 1.3f },
                      { PropKindE::ROCK, 0.08f, 3.0f, 60.0f, 0.6f, 1.4f },
                      { PropKindE::BOULDER, 0.02f, 10.0f, 80.0f, 0.8f, 1.5f } };
    }
    {   // Red planet: butterscotch sky, red dust, Phobos.
        BiomeDef &d = at( BiomeE::MARS );
        d.m_name = "RED PLANET";
        d.m_env = sky( rgb( 120, 80, 60 ), rgb( 220, 160, 110 ), rgb( 255, 230, 200 ), 1.1f, 30.0f, 20.0f,
                       rgb( 170, 110, 80 ), rgb( 150, 80, 50 ), rgb( 210, 140, 100 ), 0.0012f, rgb( 150, 70, 40 ),
                       rgb( 200, 120, 80 ), 7.0f );
        d.m_env.m_sunSize = 1.0f;
        d.m_env.m_cloudAmount = 0.15f;
        d.m_env.m_cloudColor = rgb( 230, 180, 150 );
        d.m_env.m_planetSize = 1.2f;
        d.m_env.m_planetElevation = 40.0f;
        d.m_env.m_planetAzimuth = -60.0f;
        d.m_env.m_planetColor = rgb( 150, 130, 120 );
        d.m_surface =
            ground( rgb( 190, 90, 50 ), rgb( 178, 84, 46 ), rgb( 160, 80, 46 ), rgb( 80, 62, 56 ), rgb( 240, 240, 240 ),
                    rgb( 60, 60, 60 ), rgb( 250, 250, 250 ), rgb( 170, 90, 60 ), rgb( 0, 0, 0 ) );
        d.m_terrain = { 30.0f, 10.0f, 10.0f, 0.0f, 0.0f };
        style( d, 0.9f, 0.5f, 0.45f, 0.6f, 2, 0.3f, 2 );
        d.m_gravity = 0.45f;
        d.m_postSpacing = 40.0f;
        d.m_props = { { PropKindE::ROCK, 0.12f, 3.0f, 60.0f, 0.6f, 1.5f },
                      { PropKindE::BOULDER, 0.04f, 8.0f, 80.0f, 0.8f, 1.6f },
                      { PropKindE::BUTTE, 0.006f, 80.0f, 300.0f, 1.0f, 2.0f },
                      { PropKindE::DOME, 0.006f, 30.0f, 150.0f, 0.9f, 1.4f },
                      { PropKindE::ANTENNA, 0.006f, 20.0f, 120.0f, 0.9f, 1.3f },
                      { PropKindE::CRATER, 0.03f, 6.0f, 120.0f, 0.8f, 2.0f } };
    }
    {   // Crystal desert: violet twilight, glowing crystals.
        BiomeDef &d = at( BiomeE::CRYSTALS );
        d.m_name = "CRYSTAL DESERT";
        d.m_env =
            sky( rgb( 30, 20, 70 ), rgb( 180, 110, 200 ), rgb( 255, 170, 220 ), 0.5f, 3.0f, -15.0f, rgb( 90, 70, 140 ),
                 rgb( 80, 60, 110 ), rgb( 120, 80, 150 ), 0.0014f, rgb( 50, 30, 80 ), rgb( 110, 70, 150 ), 4.0f );
        d.m_env.m_sunSize = 2.2f;
        d.m_env.m_stars = 0.6f;
        d.m_env.m_cloudAmount = 0.2f;
        d.m_env.m_cloudColor = rgb( 200, 150, 220 );
        d.m_env.m_headlights = 0.6f;
        d.m_env.m_saturation = 1.15f;
        d.m_env.m_bloom = 1.1f;
        d.m_surface = ground( rgb( 110, 90, 140 ), rgb( 102, 84, 132 ), rgb( 90, 74, 120 ), rgb( 54, 48, 70 ),
                              rgb( 120, 240, 255 ), rgb( 40, 30, 60 ), rgb( 180, 240, 255 ), rgb( 100, 84, 120 ),
                              rgb( 60, 40, 90 ) );
        d.m_surface.m_lineGlow = 0.4f;
        d.m_terrain = { 18.0f, 6.0f, 6.0f, 0.0f, 0.0f };
        style( d, 0.98f, 0.5f, 0.45f, 0.45f, 2, 0.5f, 0 );
        d.m_props = { { PropKindE::CRYSTAL, 0.12f, 4.0f, 100.0f, 0.7f, 2.0f },
                      { PropKindE::ROCK, 0.05f, 3.0f, 60.0f, 0.6f, 1.3f } };
    }
    {   // Fungal glade: giant glowing mushrooms in a teal night.
        BiomeDef &d = at( BiomeE::FUNGI );
        d.m_name = "FUNGAL GLADE";
        d.m_env = sky( rgb( 6, 16, 24 ), rgb( 20, 60, 70 ), rgb( 150, 230, 220 ), 0.2f, 30.0f, 30.0f, rgb( 40, 70, 80 ),
                       rgb( 30, 50, 50 ), rgb( 20, 60, 64 ), 0.0028f, rgb( 10, 30, 34 ), rgb( 20, 50, 56 ), 4.0f );
        d.m_env.m_sunSize = 1.2f;
        d.m_env.m_stars = 0.5f;
        d.m_env.m_headlights = 1.0f;
        d.m_env.m_saturation = 1.2f;
        d.m_env.m_bloom = 1.2f;
        d.m_surface =
            ground( rgb( 30, 60, 50 ), rgb( 26, 54, 46 ), rgb( 20, 46, 40 ), rgb( 40, 40, 46 ), rgb( 100, 255, 200 ),
                    rgb( 30, 40, 40 ), rgb( 150, 255, 220 ), rgb( 40, 50, 46 ), rgb( 20, 60, 70 ) );
        d.m_surface.m_lineGlow = 0.3f;
        d.m_terrain = { 14.0f, 4.0f, 4.0f, 0.0f, 0.2f };
        style( d, 0.95f, 0.6f, 0.5f, 0.4f, 2, 0.5f, 4 );
        d.m_props = { { PropKindE::MUSHROOM, 0.18f, 4.0f, 60.0f, 0.7f, 1.8f },
                      { PropKindE::GLOW_SHROOM, 0.35f, 1.0f, 20.0f, 0.8f, 1.4f },
                      { PropKindE::FERN, 0.2f, 1.0f, 20.0f, 0.8f, 1.3f },
                      { PropKindE::FIREFLIES, 0.1f, 2.0f, 30.0f, 1.0f, 1.0f },
                      { PropKindE::MUSHROOM, 0.06f, 60.0f, 200.0f, 1.5f, 3.0f } };
    }
    {   // Cloud highway: a ridge road above a sea of clouds at sunrise.
        BiomeDef &d = at( BiomeE::CLOUDS );
        d.m_name = "CLOUD HIGHWAY";
        d.m_env = sky( rgb( 60, 100, 190 ), rgb( 255, 210, 170 ), rgb( 255, 220, 170 ), 1.3f, 6.0f, 25.0f,
                       rgb( 150, 160, 200 ), rgb( 230, 200, 190 ), rgb( 250, 225, 210 ), 0.0008f, rgb( 200, 170, 190 ),
                       rgb( 230, 210, 225 ), 3.0f );
        d.m_env.m_sunSize = 2.4f;
        d.m_env.m_cloudAmount = 0.25f;
        d.m_env.m_cloudColor = rgb( 255, 230, 210 );
        d.m_env.m_bloom = 0.8f;
        d.m_surface = ground( rgb( 120, 150, 90 ), rgb( 110, 140, 82 ), rgb( 150, 140, 130 ), rgb( 90, 90, 98 ),
                              rgb( 240, 240, 240 ), rgb( 60, 120, 220 ), rgb( 245, 245, 245 ), rgb( 150, 140, 130 ),
                              rgb( 250, 244, 240 ) );
        d.m_surface.m_waterGloss = 0.0f;
        d.m_surface.m_waterGlow = 0.15f;
        d.m_terrain = { 0.0f, -70.0f, -70.0f, 1.0f, 0.0f, 1.0f, -40.0f };
        style( d, 1.0f, 0.55f, 0.4f, 0.6f, 2, 0.5f, 3 );
        d.m_postSpacing = 30.0f;
        d.m_props = { { PropKindE::ROCK, 0.05f, 2.0f, 12.0f, 0.6f, 1.2f },
                      { PropKindE::PINE, 0.06f, 2.0f, 10.0f, 0.7f, 1.1f } };
    }
    {   // Pumpkin hollow: an orange moon, graves, jack-o'-lanterns.
        BiomeDef &d = at( BiomeE::HALLOWEEN );
        d.m_name = "PUMPKIN HOLLOW";
        d.m_env = sky( rgb( 10, 6, 20 ), rgb( 60, 30, 50 ), rgb( 255, 150, 60 ), 0.35f, 14.0f, 10.0f, rgb( 50, 40, 70 ),
                       rgb( 40, 30, 30 ), rgb( 50, 40, 60 ), 0.0026f, rgb( 16, 10, 20 ), rgb( 40, 24, 40 ), 4.0f );
        d.m_env.m_sunSize = 3.2f;
        d.m_env.m_cloudAmount = 0.4f;
        d.m_env.m_cloudColor = rgb( 60, 40, 60 );
        d.m_env.m_stars = 0.6f;
        d.m_env.m_headlights = 1.0f;
        d.m_env.m_saturation = 1.15f;
        d.m_env.m_bloom = 1.1f;
        d.m_surface =
            ground( rgb( 40, 40, 30 ), rgb( 36, 36, 26 ), rgb( 30, 30, 24 ), rgb( 44, 40, 46 ), rgb( 255, 120, 20 ),
                    rgb( 30, 20, 30 ), rgb( 255, 160, 60 ), rgb( 50, 44, 40 ), rgb( 30, 40, 40 ) );
        d.m_terrain = { 14.0f, 4.0f, 4.0f, 0.0f, 0.1f };
        style( d, 0.95f, 0.6f, 0.55f, 0.4f, 2, 0.4f, 5 );
        d.m_props = { { PropKindE::PUMPKIN, 0.25f, 1.0f, 15.0f, 0.8f, 1.6f },
                      { PropKindE::GRAVESTONE, 0.2f, 3.0f, 40.0f, 0.8f, 1.2f },
                      { PropKindE::DEAD_TREE, 0.15f, 4.0f, 80.0f, 0.8f, 1.5f },
                      { PropKindE::FENCE, 0.1f, 3.0f, 3.0f, 1.0f, 1.0f } };
    }
    {   // Total eclipse: the corona high ahead, dusk all round the horizon.
        BiomeDef &d = at( BiomeE::ECLIPSE );
        d.m_name = "TOTAL ECLIPSE";
        d.m_env =
            sky( rgb( 6, 8, 20 ), rgb( 190, 110, 70 ), rgb( 255, 240, 220 ), 0.25f, 22.0f, 0.0f, rgb( 40, 44, 70 ),
                 rgb( 60, 40, 40 ), rgb( 90, 70, 80 ), 0.0010f, rgb( 30, 26, 40 ), rgb( 80, 60, 70 ), 3.0f );
        d.m_env.m_sunSize = 1.6f;
        d.m_env.m_eclipse = 1.0f;
        d.m_env.m_stars = 0.8f;
        d.m_env.m_cloudAmount = 0.05f;
        d.m_env.m_headlights = 0.7f;
        d.m_env.m_bloom = 1.1f;
        d.m_surface = ground( rgb( 150, 120, 90 ), rgb( 140, 112, 84 ), rgb( 120, 100, 80 ), rgb( 60, 58, 62 ),
                              rgb( 230, 230, 230 ), rgb( 60, 60, 60 ), rgb( 240, 220, 160 ), rgb( 110, 96, 80 ),
                              rgb( 40, 50, 60 ) );
        d.m_terrain = { 14.0f, 4.0f, 4.0f, 0.0f, 0.0f };
        style( d, 0.97f, 0.4f, 0.35f, 0.35f, 2, 0.4f, 0 );
        d.m_postSpacing = 40.0f;
        d.m_props = { { PropKindE::ROCK, 0.06f, 3.0f, 60.0f, 0.6f, 1.4f },
                      { PropKindE::BOULDER, 0.02f, 10.0f, 80.0f, 0.8f, 1.5f },
                      { PropKindE::GRASS_TUFT, 0.2f, 1.0f, 30.0f, 0.7f, 1.2f },
                      { PropKindE::BUTTE, 0.004f, 80.0f, 300.0f, 1.0f, 1.8f } };
    }
    addWorldBiomes( b );

    // Tunnels in the mountains and under cities, bridges over valleys, canals and the clouds.
    const std::pair<BiomeE, float> tunnels[] = {
        { BiomeE::FOREST, 0.3f },      { BiomeE::SNOW, 0.25f },       { BiomeE::FJORD, 0.35f },
        { BiomeE::HIGHLANDS, 0.18f },  { BiomeE::SAKURA, 0.12f },     { BiomeE::JUNGLE, 0.12f },
        { BiomeE::VOLCANO, 0.22f },    { BiomeE::MESA_SUNSET, 0.1f }, { BiomeE::RICE, 0.1f },
        { BiomeE::CLIFFS, 0.12f },     { BiomeE::CITY, 0.15f },       { BiomeE::NEON_RAIN, 0.15f },
        { BiomeE::EXPRESSWAY, 0.12f }, { BiomeE::MARS, 0.1f },        { BiomeE::CRYSTALS, 0.08f },
        { BiomeE::DESERT, 0.08f },     { BiomeE::AURORA, 0.06f },     { BiomeE::WINTER_VILLAGE, 0.06f }
    };
    const std::pair<BiomeE, float> bridges[] = {
        { BiomeE::FJORD, 0.3f },          { BiomeE::FOREST, 0.14f },  { BiomeE::HIGHLANDS, 0.14f },
        { BiomeE::MEADOW, 0.1f },         { BiomeE::AUTUMN, 0.12f },  { BiomeE::JUNGLE, 0.14f },
        { BiomeE::RICE, 0.18f },          { BiomeE::TULIPS, 0.12f },  { BiomeE::CLIFFS, 0.1f },
        { BiomeE::COAST, 0.1f },          { BiomeE::DESERT, 0.1f },   { BiomeE::MESA_SUNSET, 0.12f },
        { BiomeE::BAYOU, 0.18f },         { BiomeE::CLOUDS, 0.25f },  { BiomeE::HALLOWEEN, 0.08f },
        { BiomeE::WINTER_VILLAGE, 0.1f }, { BiomeE::RAINBOW, 0.12f }, { BiomeE::HARBOR, 0.12f },
        { BiomeE::SAKURA, 0.1f },         { BiomeE::SAVANNA, 0.08f }, { BiomeE::FUNGI, 0.06f }
    };
    for ( const auto &[biome, chance] : tunnels ) b[static_cast<size_t>( biome )].m_tunnels = chance;
    for ( const auto &[biome, chance] : bridges ) b[static_cast<size_t>( biome )].m_bridges = chance;
    return b;
}

/**
 * @brief The table, built once.
 * @return it
 */
const std::vector<BiomeDef> &biomeTable()
{
    static DataCache<std::vector<BiomeDef>> cache;
    return cache.get(
        []
        {
            startMark( "  (before places)" );
            g_building = true;
            std::vector<BiomeDef> table = makeBiomes();
            g_building = false;
            startMark( "  (places built)" );
            return table;
        } );
}

}   // namespace

bool buildingPlaces()
{
    return g_building;
}

const BiomeDef &biomeDef( BiomeE biome )
{
    const auto &table = biomeTable();
    return table[static_cast<size_t>( biome ) % table.size()];
}

int biomeCount()
{
    return static_cast<int>( biomeTable().size() );
}

Environment blendEnvironment( const Environment &a, const Environment &b, float t )
{
    Environment e;
    e.m_skyZenith = lerpColor( a.m_skyZenith, b.m_skyZenith, t );
    e.m_skyHorizon = lerpColor( a.m_skyHorizon, b.m_skyHorizon, t );
    e.m_sunColor = lerpColor( a.m_sunColor, b.m_sunColor, t );
    e.m_sunIntensity = lerpf( a.m_sunIntensity, b.m_sunIntensity, t );
    e.m_sunElevation = lerpf( a.m_sunElevation, b.m_sunElevation, t );
    e.m_sunAzimuth = lerpf( a.m_sunAzimuth, b.m_sunAzimuth, t );
    e.m_sunSize = lerpf( a.m_sunSize, b.m_sunSize, t );
    e.m_sunStripes = lerpf( a.m_sunStripes, b.m_sunStripes, t );
    e.m_ambientTop = lerpColor( a.m_ambientTop, b.m_ambientTop, t );
    e.m_ambientBottom = lerpColor( a.m_ambientBottom, b.m_ambientBottom, t );
    e.m_fogColor = lerpColor( a.m_fogColor, b.m_fogColor, t );
    e.m_fogDensity = lerpf( a.m_fogDensity, b.m_fogDensity, t );
    e.m_mountainNear = lerpColor( a.m_mountainNear, b.m_mountainNear, t );
    e.m_mountainFar = lerpColor( a.m_mountainFar, b.m_mountainFar, t );
    e.m_mountainHeight = lerpf( a.m_mountainHeight, b.m_mountainHeight, t );
    e.m_cloudAmount = lerpf( a.m_cloudAmount, b.m_cloudAmount, t );
    e.m_cloudColor = lerpColor( a.m_cloudColor, b.m_cloudColor, t );
    e.m_stars = lerpf( a.m_stars, b.m_stars, t );
    e.m_headlights = lerpf( a.m_headlights, b.m_headlights, t );
    e.m_rain = lerpf( a.m_rain, b.m_rain, t );
    e.m_snow = lerpf( a.m_snow, b.m_snow, t );
    e.m_lightning = lerpf( a.m_lightning, b.m_lightning, t );
    e.m_exposure = lerpf( a.m_exposure, b.m_exposure, t );
    e.m_saturation = lerpf( a.m_saturation, b.m_saturation, t );
    e.m_bloom = lerpf( a.m_bloom, b.m_bloom, t );
    e.m_aurora = lerpf( a.m_aurora, b.m_aurora, t );
    e.m_rainbow = lerpf( a.m_rainbow, b.m_rainbow, t );
    e.m_eclipse = lerpf( a.m_eclipse, b.m_eclipse, t );
    e.m_dust = lerpf( a.m_dust, b.m_dust, t );
    e.m_groundFog = lerpf( a.m_groundFog, b.m_groundFog, t );
    e.m_heat = lerpf( a.m_heat, b.m_heat, t );
    e.m_airHaze = lerpf( a.m_airHaze, b.m_airHaze, t );
    e.m_airContrast = lerpf( a.m_airContrast, b.m_airContrast, t );
    e.m_airGlow = lerpf( a.m_airGlow, b.m_airGlow, t );
    e.m_underwater = lerpf( a.m_underwater, b.m_underwater, t );
    e.m_leaves = lerpf( a.m_leaves, b.m_leaves, t );
    e.m_petals = lerpf( a.m_petals, b.m_petals, t );
    e.m_confetti = lerpf( a.m_confetti, b.m_confetti, t );
    e.m_festival = t < 0.5f ? a.m_festival : b.m_festival;
    // A planet fades by size; its place and colour jump to whichever biome has one.
    e.m_planetSize = lerpf( a.m_planetSize, b.m_planetSize, t );
    const Environment &p = b.m_planetSize > 0.0f && ( t > 0.5f || a.m_planetSize <= 0.0f ) ? b : a;
    e.m_planetElevation = p.m_planetElevation;
    e.m_planetAzimuth = p.m_planetAzimuth;
    e.m_planetColor = p.m_planetColor;
    return e;
}

Surface blendSurface( const Surface &a, const Surface &b, float t )
{
    Surface s;
    s.m_groundA = lerpColor( a.m_groundA, b.m_groundA, t );
    s.m_groundB = lerpColor( a.m_groundB, b.m_groundB, t );
    s.m_groundFar = lerpColor( a.m_groundFar, b.m_groundFar, t );
    s.m_road = lerpColor( a.m_road, b.m_road, t );
    s.m_roadAlt = lerpColor( a.m_roadAlt, b.m_roadAlt, t );
    s.m_rumbleA = lerpColor( a.m_rumbleA, b.m_rumbleA, t );
    s.m_rumbleB = lerpColor( a.m_rumbleB, b.m_rumbleB, t );
    s.m_line = lerpColor( a.m_line, b.m_line, t );
    s.m_shoulder = lerpColor( a.m_shoulder, b.m_shoulder, t );
    s.m_water = lerpColor( a.m_water, b.m_water, t );
    s.m_lineGlow = lerpf( a.m_lineGlow, b.m_lineGlow, t );
    s.m_gridGlow = lerpf( a.m_gridGlow, b.m_gridGlow, t );
    s.m_fieldA =
        lerpColor( a.m_fields > 0.0f ? a.m_fieldA : b.m_fieldA, b.m_fields > 0.0f ? b.m_fieldA : a.m_fieldA, t );
    s.m_fieldB =
        lerpColor( a.m_fields > 0.0f ? a.m_fieldB : b.m_fieldB, b.m_fields > 0.0f ? b.m_fieldB : a.m_fieldB, t );
    s.m_fieldC =
        lerpColor( a.m_fields > 0.0f ? a.m_fieldC : b.m_fieldC, b.m_fields > 0.0f ? b.m_fieldC : a.m_fieldC, t );
    s.m_fields = lerpf( a.m_fields, b.m_fields, t );
    s.m_waterGlow = lerpf( a.m_waterGlow, b.m_waterGlow, t );
    s.m_groundGloss = lerpf( a.m_groundGloss, b.m_groundGloss, t );
    s.m_waterGloss = lerpf( a.m_waterGloss, b.m_waterGloss, t );
    return s;
}

Terrain blendTerrain( const Terrain &a, const Terrain &b, float t )
{
    Terrain r;
    r.m_hills = lerpf( a.m_hills, b.m_hills, t );
    r.m_wallLeft = lerpf( a.m_wallLeft, b.m_wallLeft, t );
    r.m_wallRight = lerpf( a.m_wallRight, b.m_wallRight, t );
    r.m_waterLeft = lerpf( a.m_waterLeft, b.m_waterLeft, t );
    r.m_ponds = lerpf( a.m_ponds, b.m_ponds, t );
    r.m_waterRight = lerpf( a.m_waterRight, b.m_waterRight, t );
    r.m_seaLevel = lerpf( a.m_seaLevel, b.m_seaLevel, t );
    return r;
}

}   // namespace sunstreak
