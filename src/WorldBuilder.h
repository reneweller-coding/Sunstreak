/**
 * @file WorldBuilder.h
 * @brief The light presets and the chained builder that the world tour's places are written with.
 *
 * Shared by WorldBiomes.cpp and WorldPlaces.cpp only; everything here has internal linkage.
 *
 * @author Rene Weller
 */
#pragma once

#include <array>
#include "Biome.h"

#include "MathUtil.h"

#include <algorithm>
#include <cstdint>

namespace sunstreak
{

namespace
{

/**
 * @brief A colour from 0xRRGGBB.
 * @param[in] v  the value
 * @return the opaque colour
 */
constexpr Color hx( uint32_t v )
{
    return Color{ static_cast<unsigned char>( v >> 16 ), static_cast<unsigned char>( ( v >> 8 ) & 255 ),
                  static_cast<unsigned char>( v & 255 ), 255 };
}

/** @brief Light presets: time of day and weather. */
enum class SkyE
{
    MORNING,    ///< temperate, clear, the sun still low
    NOON,       ///< high sun, deep blue
    HAZE,       ///< humid, milky
    DESERT,     ///< hot, pale horizon
    GOLDEN,     ///< late afternoon
    SUNSET,     ///< the sun on the horizon
    DUSK,       ///< the blue hour, lights on
    NIGHT,      ///< a city at night
    OVERCAST,   ///< grey, soft light
    RAIN,       ///< grey and wet
    MIST,       ///< morning mist
    ALPINE,     ///< thin, crisp mountain air
    ARCTIC,     ///< a low polar sun
    TROPICAL,   ///< bright, cumulus
    WINTER,     ///< snow falling from a white sky
};

/**
 * @brief An environment for a preset.
 * @param[in] s  the preset
 * @return its light and air
 */
Environment preset( SkyE s )
{
    Environment e{};
    e.m_sunSize = 1.6f;
    e.m_cloudColor = hx( 0xFFFFFF );
    e.m_exposure = 1.0f;
    e.m_saturation = 1.08f;
    e.m_bloom = 0.6f;
    e.m_planetElevation = 20.0f;
    e.m_planetAzimuth = 30.0f;
    e.m_mountainHeight = 4.0f;
    e.m_cloudAmount = 0.35f;
    e.m_sunAzimuth = 25.0f;
    auto set = [&]( uint32_t zenith, uint32_t horizon, uint32_t sun, float intensity, float elevation, uint32_t top,
                    uint32_t bottom, uint32_t fog, float density, uint32_t nearR, uint32_t farR )
    {
        e.m_skyZenith = hx( zenith );
        e.m_skyHorizon = hx( horizon );
        e.m_sunColor = hx( sun );
        e.m_sunIntensity = intensity;
        e.m_sunElevation = elevation;
        e.m_ambientTop = hx( top );
        e.m_ambientBottom = hx( bottom );
        e.m_fogColor = hx( fog );
        e.m_fogDensity = density;
        e.m_mountainNear = hx( nearR );
        e.m_mountainFar = hx( farR );
    };
    switch ( s )
    {
    case SkyE::MORNING:
        set( 0x3C7AD6, 0xBED6EC, 0xFFF0D6, 1.2f, 28.0f, 0x7896BE, 0x5A6448, 0xBCD2E6, 0.0011f, 0x648282, 0x96AFCD );
        break;
    case SkyE::NOON:
        set( 0x2864D2, 0xAAC8EB, 0xFFF6E2, 1.35f, 58.0f, 0x82A0C8, 0x6E6E5A, 0xB4CDE8, 0.0009f, 0x6E8796, 0xA0B9D7 );
        e.m_cloudAmount = 0.25f;
        break;
    case SkyE::HAZE:
        set( 0x5A8CC8, 0xD2DCDC, 0xFFF4DC, 1.2f, 50.0f, 0x96AABE, 0x6E785A, 0xCDD7D7, 0.0018f, 0x788C8C, 0xAAB9BE );
        e.m_cloudAmount = 0.5f;
        break;
    case SkyE::DESERT:
        set( 0x3270CE, 0xECD2AA, 0xFFEECD, 1.45f, 60.0f, 0x96A0B9, 0x966E4A, 0xE8CEA6, 0.0008f, 0xBE825F, 0xD7AF8C );
        e.m_cloudAmount = 0.08f;
        e.m_saturation = 1.1f;
        e.m_mountainHeight = 3.5f;
        break;
    case SkyE::GOLDEN:
        set( 0x466EBE, 0xFACE96, 0xFFCE8C, 1.25f, 14.0f, 0x8C8CAA, 0x826446, 0xF0C896, 0.0011f, 0x78646E, 0xBEA0A0 );
        e.m_sunAzimuth = -25.0f;
        e.m_cloudColor = hx( 0xFFDCBE );
        e.m_saturation = 1.12f;
        break;
    case SkyE::SUNSET:
        set( 0x323880, 0xFF965C, 0xFFAC6C, 1.15f, 5.0f, 0x7864A0, 0x785046, 0xEC9678, 0.0011f, 0x603E6E, 0xAA6482 );
        e.m_sunAzimuth = -10.0f;
        e.m_sunSize = 2.6f;
        e.m_cloudAmount = 0.45f;
        e.m_cloudColor = hx( 0xFFAA96 );
        e.m_headlights = 0.25f;
        e.m_saturation = 1.15f;
        e.m_bloom = 0.8f;
        e.m_mountainHeight = 3.0f;
        break;
    case SkyE::DUSK:
        set( 0x1A2456, 0xC8786E, 0xFF9678, 0.5f, 1.0f, 0x464C78, 0x3C323C, 0x6E5A6E, 0.0012f, 0x282846, 0x5A506E );
        e.m_sunAzimuth = 0.0f;
        e.m_sunSize = 2.0f;
        e.m_cloudAmount = 0.3f;
        e.m_cloudColor = hx( 0xB47882 );
        e.m_stars = 0.3f;
        e.m_headlights = 0.8f;
        e.m_bloom = 1.0f;
        e.m_mountainHeight = 3.0f;
        break;
    case SkyE::NIGHT:
        set( 0x080C1E, 0x282846, 0xC8D2FF, 0.2f, 30.0f, 0x32385A, 0x282432, 0x282840, 0.0014f, 0x141628, 0x282A42 );
        e.m_sunSize = 1.0f;
        e.m_cloudAmount = 0.2f;
        e.m_cloudColor = hx( 0x3C3C5A );
        e.m_stars = 0.6f;
        e.m_headlights = 1.0f;
        e.m_bloom = 1.1f;
        e.m_mountainHeight = 3.0f;
        break;
    case SkyE::OVERCAST:
        set( 0x8C96A0, 0xC4C8CC, 0xE6E8EC, 0.7f, 35.0f, 0xAAB0B8, 0x6E7068, 0xB4BAC0, 0.0018f, 0x6E787D, 0x96A0A8 );
        e.m_sunSize = 3.0f;
        e.m_cloudAmount = 0.9f;
        e.m_cloudColor = hx( 0xC8CCD2 );
        e.m_saturation = 0.95f;
        break;
    case SkyE::RAIN:
        set( 0x646C76, 0xA0A6AC, 0xDCDEE2, 0.5f, 35.0f, 0x969CA4, 0x5A5C56, 0x969CA4, 0.0025f, 0x5A646A, 0x828C94 );
        e.m_sunSize = 3.0f;
        e.m_cloudAmount = 1.0f;
        e.m_cloudColor = hx( 0x969CA4 );
        e.m_rain = 0.7f;
        e.m_saturation = 0.9f;
        e.m_headlights = 0.3f;
        break;
    case SkyE::MIST:
        set( 0x96AABE, 0xDCE2E6, 0xFFF8EC, 0.9f, 18.0f, 0xB4BEC8, 0x788278, 0xD6DCE0, 0.0035f, 0x96A5AA, 0xBEC8CE );
        e.m_sunSize = 3.0f;
        e.m_cloudAmount = 0.4f;
        break;
    case SkyE::ALPINE:
        set( 0x1E5AC8, 0xA0C3E8, 0xFFF8EC, 1.4f, 40.0f, 0x94A6C4, 0x5E645C, 0xAAC8E6, 0.0009f, 0x5A6E82, 0xC8D7EB );
        e.m_cloudAmount = 0.3f;
        e.m_mountainHeight = 10.0f;
        break;
    case SkyE::ARCTIC:
        set( 0x5A82BE, 0xE6D2D2, 0xFFE2C8, 1.0f, 8.0f, 0xAAB4D2, 0xA0A6B4, 0xDCDCE6, 0.0015f, 0xB4BED2, 0xD2D7E6 );
        e.m_sunSize = 2.2f;
        e.m_cloudAmount = 0.3f;
        e.m_saturation = 0.95f;
        e.m_mountainHeight = 6.0f;
        break;
    case SkyE::TROPICAL:
        set( 0x1E78DC, 0xAAD7F0, 0xFFF8E6, 1.4f, 62.0f, 0x8CAFD2, 0x6E8264, 0xBEDCEC, 0.0010f, 0x50826E, 0x96BEC8 );
        e.m_cloudAmount = 0.5f;
        e.m_saturation = 1.15f;
        break;
    case SkyE::WINTER:
        set( 0x96A5B9, 0xD7DEE8, 0xEBEEF5, 0.8f, 15.0f, 0xB4BCCD, 0xA0A6B2, 0xCDD4E0, 0.0022f, 0xAAB4C4, 0xC8D0DE );
        e.m_sunSize = 2.4f;
        e.m_cloudAmount = 0.8f;
        e.m_cloudColor = hx( 0xDCE0E8 );
        e.m_snow = 0.6f;
        e.m_saturation = 0.95f;
        e.m_mountainHeight = 6.0f;
        break;
    }
    return e;
}

/** @brief Fills one biome by chained calls; the defaults make a temperate two-lane country road. */
class W
{
public:
    /**
     * @brief Starts a place.
     * @param[out] table    the biome table
     * @param[in]  id       which biome
     * @param[in]  name     its name on screen
     * @param[in]  country  its country
     * @param[in]  sky      its light
     */
    W( BiomeDef *table, BiomeE id, const char *name, const char *country, SkyE sky )
        : m_d( table[static_cast<size_t>( id )] )
    {
        m_d = BiomeDef{};
        m_d.m_name = name;
        m_d.m_country = country;
        m_d.m_env = preset( sky );
        Surface &s = m_d.m_surface;
        s.m_groundA = hx( 0x62A03E );
        s.m_groundB = hx( 0x569236 );
        s.m_groundFar = hx( 0x689246 );
        road( 0x5A5C66 );
        s.m_rumbleA = hx( 0xD62828 );
        s.m_rumbleB = hx( 0xF0F0F0 );
        s.m_shoulder = hx( 0x968E74 );
        s.m_water = hx( 0x3C6EA0 );
        m_d.m_terrain = { 12.0f, 4.0f, 4.0f, 0.0f, 0.0f };
        m_d.m_grip = 1.0f;
        m_d.m_curviness = 0.5f;
        m_d.m_sharpness = 0.4f;
        m_d.m_hilliness = 0.5f;
        m_d.m_lanes = 2;
        m_d.m_traffic = 0.8f;
        m_d.m_postSpacing = 40.0f;
        if ( sky == SkyE::NIGHT || sky == SkyE::DUSK )
        {
            m_windows = hx( 0xFFD696 );
            m_d.m_lampSpacing = 35.0f;
        }
        switch ( sky )
        {
        case SkyE::DESERT: m_d.m_climate = ClimateE::ARID; break;
        case SkyE::ARCTIC:
        case SkyE::WINTER:
        case SkyE::ALPINE: m_d.m_climate = ClimateE::COLD; break;
        case SkyE::TROPICAL:
        case SkyE::HAZE: m_d.m_climate = ClimateE::TROPICAL; break;
        default: m_d.m_climate = ClimateE::TEMPERATE; break;
        }
    }

    /**
     * @brief Sets the weather fronts the place gets (the sky preset decides otherwise).
     * @param[in] c  the climate
     * @return this
     */
    W &climate( ClimateE c )
    {
        m_d.m_climate = c;
        return *this;
    }

    // ---- Light and air.

    /**
     * @brief Moves the sun.
     * @param[in] elevation  height (degrees)
     * @param[in] azimuth    direction (degrees)
     * @return this
     */
    W &sun( float elevation, float azimuth )
    {
        m_d.m_env.m_sunElevation = elevation;
        m_d.m_env.m_sunAzimuth = azimuth;
        return *this;
    }

    /**
     * @brief Sets the haze.
     * @param[in] density  per metre
     * @param[in] color    its colour (0: keep)
     * @return this
     */
    W &fog( float density, uint32_t color = 0 )
    {
        m_d.m_env.m_fogDensity = density;
        if ( color ) m_d.m_env.m_fogColor = hx( color );
        return *this;
    }

    /**
     * @brief Sets the clouds.
     * @param[in] amount  0..1
     * @param[in] color   their colour (0: keep)
     * @return this
     */
    W &clouds( float amount, uint32_t color = 0 )
    {
        m_d.m_env.m_cloudAmount = amount;
        if ( color ) m_d.m_env.m_cloudColor = hx( color );
        return *this;
    }

    /**
     * @brief Sets the silhouettes of the mountains on the horizon.
     * @param[in] nearR   nearer range
     * @param[in] farR    farther range
     * @param[in] height  degrees
     * @return this
     */
    W &ranges( uint32_t nearR, uint32_t farR, float height )
    {
        m_d.m_env.m_mountainNear = hx( nearR );
        m_d.m_env.m_mountainFar = hx( farR );
        m_d.m_env.m_mountainHeight = height;
        return *this;
    }

    /**
     * @brief Puts a mountain on the horizon; a second one replaces the first.
     * @param[in] peak  the mountain
     * @return this
     */
    W &peak( const HorizonPeak &peak )
    {
        m_d.m_peak = peak;
        return *this;
    }

    /**
     * @brief Sets the colours of the sky.
     * @param[in] zenith   straight up
     * @param[in] horizon  at the horizon
     * @return this
     */
    W &sky( uint32_t zenith, uint32_t horizon )
    {
        m_d.m_env.m_skyZenith = hx( zenith );
        m_d.m_env.m_skyHorizon = hx( horizon );
        return *this;
    }

    /**
     * @brief Lets it rain.
     * @param[in] r  0..1
     * @return this
     */
    W &rain( float r )
    {
        m_d.m_env.m_rain = r;
        return *this;
    }

    /**
     * @brief Lets it snow.
     * @param[in] s  0..1
     * @return this
     */
    W &snow( float s )
    {
        m_d.m_env.m_snow = s;
        return *this;
    }

    /**
     * @brief Sets the colour grading.
     * @param[in] saturation  colourfulness
     * @return this
     */
    W &look( float saturation )
    {
        m_d.m_env.m_saturation = saturation;
        return *this;
    }

    // ---- Ground.

    /**
     * @brief Sets the ground.
     * @param[in] a         stripes one
     * @param[in] b         stripes two
     * @param[in] farLand   far from the road
     * @return this
     */
    W &land( uint32_t a, uint32_t b, uint32_t farLand )
    {
        m_d.m_surface.m_groundA = hx( a );
        m_d.m_surface.m_groundB = hx( b );
        m_d.m_surface.m_groundFar = hx( farLand );
        return *this;
    }

    /**
     * @brief Sets the verge (and steep rock faces).
     * @param[in] c  its colour
     * @return this
     */
    W &verge( uint32_t c )
    {
        m_d.m_surface.m_shoulder = hx( c );
        return *this;
    }

    /**
     * @brief Sets the water.
     * @param[in] c      its colour
     * @param[in] gloss  0..1 mirror
     * @return this
     */
    W &water( uint32_t c, float gloss = 0.95f )
    {
        m_d.m_surface.m_water = hx( c );
        m_d.m_surface.m_waterGloss = gloss;
        m_d.m_surface.m_waterSet = true;
        return *this;
    }

    /**
     * @brief Makes the water beside the road (the sea step) a river or a lake: inland water, which silt and pollution
     *        tint.
     * @return this
     */
    W &fresh()
    {
        m_d.m_fresh = true;
        return *this;
    }

    /**
     * @brief Sets how silty its rivers are, instead of as its climate and height say.
     * @param[in] amount  0 (clear all year) .. 1 (a muddy river)
     * @return this
     */
    W &silt( float amount )
    {
        m_d.m_silt = amount;
        return *this;
    }

    /**
     * @brief Makes the road a groomed track of packed snow between flags.
     * @param[in] kind  what it lies on
     * @return this
     */
    W &piste( PisteE kind )
    {
        m_d.m_piste = true;
        m_d.m_pisteKind = kind;
        return *this;
    }

    /**
     * @brief Sets how much of the water pollution shows in its inland water (a mountain river stays clear).
     * @param[in] amount  0 (none) .. 1 (all of it)
     * @return this
     */
    W &taint( float amount )
    {
        m_d.m_taint = amount;
        return *this;
    }

    /**
     * @brief Sets how much plastic its rivers carry to the sea, instead of as its country says.
     * @param[in] score  0..100
     * @return this
     */
    W &plastic( float score )
    {
        m_d.m_plastic = score;
        return *this;
    }

    /**
     * @brief Sets how dirty its water is, instead of as its country says.
     * @param[in] index  a water pollution index, 0..100
     * @return this
     */
    W &waterPollution( float index )
    {
        m_d.m_waterPollution = index;
        return *this;
    }

    /**
     * @brief Sets the road's colours.
     * @param[in] asphalt  the surface
     * @param[in] line     the markings
     * @return this
     */
    W &road( uint32_t asphalt, uint32_t line = 0xF0F0F0 )
    {
        m_d.m_surface.m_road = hx( asphalt );
        m_d.m_surface.m_roadAlt = scaleColor( hx( asphalt ), 0.93f );
        m_d.m_surface.m_line = hx( line );
        if ( line == asphalt )
        {   // No markings: a gravel or dirt road, its edges of the same stuff.
            m_d.m_unpaved = 1;
            m_d.m_surface.m_rumbleA = scaleColor( hx( asphalt ), 0.88f );
            m_d.m_surface.m_rumbleB = scaleColor( hx( asphalt ), 1.06f );
        }
        return *this;
    }

    /**
     * @brief Makes the road a sand track (after road()).
     * @return this
     */
    W &sand()
    {
        m_d.m_unpaved = 2;
        return *this;
    }

    /**
     * @brief Sets the kerbs.
     * @param[in] a  one colour
     * @param[in] b  the other
     * @return this
     */
    W &kerbs( uint32_t a, uint32_t b )
    {
        m_d.m_surface.m_rumbleA = hx( a );
        m_d.m_surface.m_rumbleB = hx( b );
        m_d.m_kerbs = true;
        return *this;
    }

    /**
     * @brief Sets how much of the road runs on gravel, instead of as its country says.
     * @param[in] share  0..1
     * @return this
     */
    W &gravel( float share )
    {
        m_d.m_gravel = share;
        return *this;
    }

    /**
     * @brief Sets how dirty the air is, instead of as its country says (a city's own index).
     * @param[in] index  Numbeo's pollution index, 0..100
     * @return this
     */
    W &pollution( float index )
    {
        m_d.m_pollution = index;
        return *this;
    }

    /**
     * @brief Lays out fields.
     * @param[in] share  0..1 of the land
     * @param[in] a      crop one
     * @param[in] b      crop two
     * @param[in] c      crop three
     * @return this
     */
    W &fields( float share, uint32_t a, uint32_t b, uint32_t c )
    {
        m_d.m_surface.m_fields = share;
        m_d.m_surface.m_fieldA = hx( a );
        m_d.m_surface.m_fieldB = hx( b );
        m_d.m_surface.m_fieldC = hx( c );
        return *this;
    }

    /**
     * @brief Lays out fields in the colours they have already, or, where they have none, in shades of the land's own.
     * @param[in] share  0..1 of the land
     * @return this
     */
    W &fields( float share )
    {
        m_d.m_surface.m_fields = share;
        return *this;
    }

    /**
     * @brief Gives fields without colours of their own shades of the land's: ripe, green and ploughed.
     * @return this
     */
    W &fieldTones()
    {
        Surface &s = m_d.m_surface;
        if ( s.m_fields <= 0.0f || s.m_fieldA.r + s.m_fieldA.g + s.m_fieldA.b > 0 ) return *this;
        s.m_fieldA = lerpColor( s.m_groundA, Color{ 214, 186, 104, 255 }, 0.45f );
        s.m_fieldB = lerpColor( s.m_groundA, Color{ 118, 160, 74, 255 }, 0.45f );
        s.m_fieldC = lerpColor( s.m_groundB, Color{ 146, 106, 70, 255 }, 0.4f );
        return *this;
    }

    /**
     * @brief Makes the ground shine (salt, ice).
     * @param[in] g  0..1
     * @return this
     */
    W &shine( float g )
    {
        m_d.m_surface.m_groundGloss = g;
        return *this;
    }

    // ---- Land.

    /**
     * @brief Shapes the land.
     * @param[in] amplitude  the far hills (m)
     * @param[in] wallLeft   rise (or drop) on the left (m)
     * @param[in] wallRight  and on the right
     * @param[in] ponds      0..1 ponds and lakes
     * @return this
     */
    W &hills( float amplitude, float wallLeft, float wallRight, float ponds = 0.0f )
    {
        m_d.m_terrain.m_hills = amplitude;
        m_d.m_terrain.m_wallLeft = wallLeft;
        m_d.m_terrain.m_wallRight = wallRight;
        m_d.m_terrain.m_ponds = ponds;
        return *this;
    }

    /**
     * @brief Puts the sea (or a lake or a river) beside the road.
     * @param[in] left   0..1 on the left
     * @param[in] right  0..1 on the right
     * @param[in] level  its height below the road
     * @return this
     */
    W &sea( float left, float right, float level = -4.5f )
    {
        m_d.m_terrain.m_waterLeft = left;
        m_d.m_terrain.m_waterRight = right;
        m_d.m_terrain.m_seaLevel = level;
        return *this;
    }

    // ---- Road.

    /**
     * @brief Sets the road's size, traffic, grip and music.
     * @param[in] lanes    lanes
     * @param[in] traffic  density factor
     * @param[in] grip     tyre grip
     * @param[in] station  radio station in AUTO
     * @return this
     */
    W &drive( int lanes, float traffic, float grip, int station )
    {
        m_d.m_lanes = lanes;
        m_d.m_traffic = traffic;
        m_d.m_grip = grip;
        m_d.m_station = station;
        return *this;
    }

    /**
     * @brief Sets how the road bends and climbs.
     * @param[in] curvy  how often it bends
     * @param[in] sharp  how tight
     * @param[in] hilly  how much it climbs
     * @return this
     */
    W &bends( float curvy, float sharp, float hilly )
    {
        m_d.m_curviness = curvy;
        m_d.m_sharpness = sharp;
        m_d.m_hilliness = hilly;
        return *this;
    }

    /**
     * @brief Sets the delineator posts.
     * @param[in] spacing  metres (0: none)
     * @return this
     */
    W &posts( float spacing )
    {
        m_d.m_postSpacing = spacing;
        return *this;
    }

    /**
     * @brief Sets the street lamps.
     * @param[in] spacing  metres (0: none)
     * @return this
     */
    W &lamps( float spacing )
    {
        m_d.m_lampSpacing = spacing;
        return *this;
    }

    /**
     * @brief Sets the overhead sign gantries.
     * @param[in] spacing  metres (0: none)
     * @return this
     */
    W &gantries( float spacing )
    {
        m_d.m_gantrySpacing = spacing;
        return *this;
    }

    /**
     * @brief Puts guard rails on both sides.
     * @return this
     */
    W &rails()
    {
        m_d.m_railLeft = m_d.m_railRight = true;
        return *this;
    }

    /**
     * @brief Sets the tunnels.
     * @param[in] chance  per suitable stretch
     * @return this
     */
    W &tunnels( float chance )
    {
        m_d.m_tunnels = chance;
        return *this;
    }

    /**
     * @brief Climbs a pass in numbered hairpins once per stage.
     * @param[in] hairpins  how many (counted down to 1 at the top)
     * @param[in] word      the word on their boards before the number (nullptr: the number alone)
     * @return this
     */
    W &serpentine( int hairpins, const char *word )
    {
        m_d.m_hairpins = static_cast<uint8_t>( std::clamp( hairpins, 0, 60 ) );
        m_d.m_hairpinWord = word;
        return *this;
    }

    /**
     * @brief Names the pass on the board at its top.
     * @param[in] height  its altitude (m)
     * @param[in] name    its name
     * @return this
     */
    W &summit( int height, const char *name )
    {
        m_d.m_summitHeight = height;
        m_d.m_summit = name;
        return *this;
    }

    /**
     * @brief Makes the place a legendary road: a banner when it begins, a best time over it.
     * @param[in] text  what the banner says of it
     * @return this
     */
    W &legend( const char *text )
    {
        m_d.m_legend = text;
        return *this;
    }

    /**
     * @brief Humped bridges over the sea.
     * @param[in] count  per stage
     * @return this
     */
    W &humps( int count )
    {
        m_d.m_humps = static_cast<uint8_t>( std::clamp( count, 0, 8 ) );
        return *this;
    }

    /**
     * @brief Names the place in its own script (traced for the signs by tools/make_signs.py).
     * @param[in] name  the name (UTF-8)
     * @return this
     */
    W &local( const char *name )
    {
        m_d.m_local = name;
        return *this;
    }

    /**
     * @brief Avalanche galleries over the road below the mountain wall.
     * @param[in] chance  per suitable stretch
     * @return this
     */
    W &galleries( float chance )
    {
        m_d.m_galleries = chance;
        return *this;
    }

    /**
     * @brief Walls of snow along the road in winter and spring.
     * @param[in] height  how high (m)
     * @return this
     */
    W &snowWalls( float height )
    {
        m_d.m_snowWalls = height;
        return *this;
    }

    /**
     * @brief Sets the bridges.
     * @param[in] chance  per suitable straight
     * @param[in] style   how they are built
     * @param[in] color   their paint or stone (0: concrete)
     * @return this
     */
    W &bridges( float chance, BridgeE style, uint32_t color = 0 )
    {
        m_d.m_bridges = chance;
        m_d.m_bridge = style;
        if ( color ) m_d.m_bridgeColor = hx( color );
        return *this;
    }

    // ---- Props.

    /**
     * @brief Adds a scatter rule.
     * @param[in] kind     what
     * @param[in] chance   per segment and side
     * @param[in] nearest  least distance from the road (m)
     * @param[in] farthest largest distance (m)
     * @param[in] smin     smallest scale
     * @param[in] smax     largest scale
     * @return this
     */
    W &p( PropKindE kind, float chance, float nearest, float farthest, float smin = 0.8f, float smax = 1.2f )
    {
        PropRule r{ kind, chance, nearest, farthest, smin, smax };
        if ( m_windows.a ) r.m_c = m_windows;
        m_d.m_props.push_back( r );
        return *this;
    }

    /**
     * @brief Paints the last rule's props.
     * @param[in] a  key colour one
     * @param[in] b  key colour two (0: the kind's)
     * @param[in] c  key colour three (0: the kind's, or the lit windows)
     * @return this
     */
    W &c( uint32_t a, uint32_t b = 0, uint32_t c = 0 )
    {
        PropRule &r = m_d.m_props.back();
        r.m_a = hx( a );
        if ( b ) r.m_b = hx( b );
        if ( c ) r.m_c = hx( c );
        return *this;
    }

    /**
     * @brief Gives each of the last rule's props another paint.
     * @return this
     */
    W &pastel()
    {
        m_d.m_props.back().m_pastel = true;
        return *this;
    }

    /**
     * @brief Puts the last rule's props on the water.
     * @return this
     */
    W &floating()
    {
        m_d.m_props.back().m_onWater = true;
        return *this;
    }

    /**
     * @brief Whether the scatter rule set last strews a landmark, whose variant is its name.
     * @return true for "landmark" and "scatter" lines
     */
    bool strewsLandmark() const
    {
        return !m_d.m_props.empty() && m_d.m_props.back().m_kind == PropKindE::LANDMARK;
    }

    /**
     * @brief Picks one variant for the last rule.
     * @param[in] n  which
     * @return this
     */
    W &v( int n )
    {
        m_d.m_props.back().m_variant = static_cast<int16_t>( n );
        return *this;
    }

    /**
     * @brief Places the last rule's props a few times per stage at fixed spots (landmarks).
     * @param[in] n  how many per stage
     * @return this
     */
    W &once( int n = 1 )
    {
        m_d.m_props.back().m_perStage = static_cast<uint8_t>( n );
        return *this;
    }

    /**
     * @brief Puts a landmark beside the road, once per stage.
     * @param[in] variant   which (landmarkVariant(): the compiled ones, then those of data/landmarks)
     * @param[in] nearest   least distance from the road (m)
     * @param[in] farthest  largest distance (m)
     * @param[in] scale     its size
     * @return this
     */
    W &landmark( int variant, float nearest, float farthest, float scale = 1.0f )
    {
        return p( PropKindE::LANDMARK, 0.0f, nearest, farthest, scale, scale ).v( variant ).once();
    }

    /**
     * @brief A stage's finale: the landmark exactly once, so far before the stage's end.
     * @param[in] variant   which (as landmark())
     * @param[in] nearest   least distance from the road (m)
     * @param[in] farthest  largest distance (m)
     * @param[in] metres    before the stage's end
     * @return this
     */
    W &goal( int variant, float nearest, float farthest, float metres )
    {
        landmark( variant, nearest, farthest );
        m_d.m_props.back().m_goal = std::max( 1.0f, metres );
        return *this;
    }

    /**
     * @brief Starts from another place or template: everything but the name, the country and the region.
     * @param[in] src        the model
     * @param[in] keepLight  take its light and weather too (else this place's sky stays)
     * @return this
     */
    W &from( const BiomeDef &src, bool keepLight )
    {
        const char       *name = m_d.m_name, *country = m_d.m_country, *region = m_d.m_region, *island = m_d.m_island;
        const Environment env = m_d.m_env;
        const ClimateE    climate = m_d.m_climate;
        const bool        town = m_d.m_town, noHomes = m_d.m_noHomes, nameAlone = m_d.m_nameAlone;
        // Only its own steps make a place a park: a place "like" a park is none.
        const ParkE                 park = m_d.m_park;
        const char                 *parkName = m_d.m_parkName;
        const std::vector<RoamRule> roam = m_d.m_roam;
        m_d = src;
        m_d.m_park = park;
        m_d.m_parkName = parkName;
        m_d.m_roam = roam;
        m_d.m_town = town;   // only its own steps say so
        m_d.m_noHomes = noHomes;
        m_d.m_nameAlone = nameAlone;
        m_d.m_name = name;
        m_d.m_country = country;
        m_d.m_region = region;
        m_d.m_island = island;
        if ( !keepLight )
        {
            m_d.m_env = env;
            m_d.m_climate = climate;
        }
        return *this;
    }

    /**
     * @brief Removes scatter rules (a template's landmark that belongs elsewhere).
     * @param[in] kind     what
     * @param[in] variant  only this variant (-1: all)
     * @return this
     */
    W &drop( PropKindE kind, int variant = -1 )
    {
        auto &rules = m_d.m_props;
        rules.erase( std::remove_if( rules.begin(), rules.end(), [&]( const PropRule &r )
                                     { return r.m_kind == kind && ( variant < 0 || r.m_variant == variant ); } ),
                     rules.end() );
        return *this;
    }

    /**
     * @brief Lays a canyon or a rock wall beside the road.
     * @param[in] type   gorge or cliffs
     * @param[in] words  the step's words (parseRelief)
     * @return false for a wrong line
     */
    bool relief( ReliefE type, const std::vector<std::string> &words )
    {
        return parseRelief( type, words, m_d.m_relief );
    }

    /**
     * @brief Cobbles the road (an old town).
     * @return this
     */
    W &cobbles()
    {
        m_d.m_cobbles = true;
        return *this;
    }

    /**
     * @brief Makes the road a causeway the tide takes (Tide.h).
     * @return this
     */
    W &tide()
    {
        m_d.m_tide = true;
        return *this;
    }

    /**
     * @brief Makes the road an ice road over the frozen sea, in winter all the year.
     * @return this
     */
    W &ice()
    {
        m_d.m_ice = true;
        return *this;
    }

    /**
     * @brief Lays hairpins of the serpentine in tunnels.
     * @param[in] count  how many (255 all)
     * @return this
     */
    W &bendTunnels( int count )
    {
        m_d.m_bendTunnels = static_cast<uint8_t>( std::clamp( count, 0, 255 ) );
        return *this;
    }

    /**
     * @brief Sends the road through short, rough, unlit tunnels in quick succession.
     * @param[in] count  how many in the stage (0..255)
     * @return this
     */
    W &shortTunnels( int count )
    {
        m_d.m_shortTunnels = static_cast<uint8_t>( std::clamp( count, 0, 255 ) );
        return *this;
    }

    /**
     * @brief Makes the tunnels galleries along the cliff with windows to the drop (the road's shape stays).
     * @return this
     */
    W &rockGallery()
    {
        m_d.m_rockGallery = true;
        return *this;
    }

    /**
     * @brief Keeps the landmarks of data/landmarks away: none is strewn here.
     * @return this
     */
    W &noHomes()
    {
        m_d.m_noHomes = true;
        return *this;
    }

    /**
     * @brief Makes the place a national park.
     * @param[in] kind  its kind
     * @return this
     */
    W &park( ParkE kind )
    {
        m_d.m_park = kind;
        return *this;
    }

    /**
     * @brief Says what stands under the name on a park's gate.
     * @param[in] text  e.g. "NATIONAL PARK"
     * @return this
     */
    W &parkName( const char *text )
    {
        m_d.m_parkName = text;
        return *this;
    }

    /**
     * @brief Lets animals move about beside the road.
     * @param[in] rule  which and how
     * @return this
     */
    W &roam( const RoamRule &rule )
    {
        m_d.m_roam.push_back( rule );
        return *this;
    }
    /**
     * @brief Shows the place without a country: for a town whose status is disputed.
     * @return this
     */
    W &nameAlone()
    {
        m_d.m_nameAlone = true;
        return *this;
    }

    /**
     * @brief Sets a guard rail on the left only.
     * @return this
     */
    W &railLeft()
    {
        m_d.m_railLeft = true;
        return *this;
    }

    /**
     * @brief Sets the whole daylight, the rest of light and air as most places have it (baseEnvironment()).
     * @param[in] zenith     sky straight up
     * @param[in] horizon    sky at the horizon
     * @param[in] sun        sun colour
     * @param[in] intensity  sun strength
     * @param[in] elevation  sun height (degrees)
     * @param[in] azimuth    sun direction (degrees)
     * @param[in] above      light from above
     * @param[in] below      light from below
     * @param[in] fog        haze colour
     * @param[in] density    haze per metre
     * @param[in] nearRange  nearer mountains
     * @param[in] farRange   farther mountains
     * @param[in] height     mountain height (degrees)
     * @return this
     */
    W &daylight( uint32_t zenith, uint32_t horizon, uint32_t sun, float intensity, float elevation, float azimuth,
                 uint32_t above, uint32_t below, uint32_t fog, float density, uint32_t nearRange, uint32_t farRange,
                 float height )
    {
        Environment &e = m_d.m_env;
        e = baseEnvironment();
        e.m_skyZenith = hx( zenith );
        e.m_skyHorizon = hx( horizon );
        e.m_sunColor = hx( sun );
        e.m_sunIntensity = intensity;
        e.m_sunElevation = elevation;
        e.m_sunAzimuth = azimuth;
        e.m_ambientTop = hx( above );
        e.m_ambientBottom = hx( below );
        e.m_fogColor = hx( fog );
        e.m_fogDensity = density;
        e.m_mountainNear = hx( nearRange );
        e.m_mountainFar = hx( farRange );
        e.m_mountainHeight = height;
        return *this;
    }

    /**
     * @brief Sets one more value of light and air (after daylight()).
     * @param[in] name    Environment's member without "m_"
     * @param[in] value   for a number
     * @param[in] colour  for a colour (0xRRGGBB)
     * @return false if there is no such value
     */
    bool env( const std::string &name, float value, uint32_t colour )
    {
        Environment &e = m_d.m_env;
        if ( name == "cloudColor" )
        {
            e.m_cloudColor = hx( colour );
            return true;
        }
        const std::pair<const char *, float Environment::*> numbers[] = {
            { "sunSize", &Environment::m_sunSize },         { "sunStripes", &Environment::m_sunStripes },
            { "cloudAmount", &Environment::m_cloudAmount }, { "stars", &Environment::m_stars },
            { "headlights", &Environment::m_headlights },   { "rain", &Environment::m_rain },
            { "snow", &Environment::m_snow },               { "lightning", &Environment::m_lightning },
            { "exposure", &Environment::m_exposure },       { "saturation", &Environment::m_saturation },
            { "bloom", &Environment::m_bloom },             { "aurora", &Environment::m_aurora },
            { "rainbow", &Environment::m_rainbow }
        };
        for ( const auto &[key, member] : numbers )
            if ( name == key )
            {
                e.*member = value;
                return true;
            }
        return false;
    }

    /**
     * @brief Sets every colour of road and ground.
     * @param[in] c  ground stripes, far ground, road and its other bands, both kerbs, line, shoulder, water
     * @return this
     */
    W &ground( const std::array<uint32_t, 10> &c )
    {
        Surface     &s = m_d.m_surface;
        Color *const to[] = { &s.m_groundA, &s.m_groundB, &s.m_groundFar, &s.m_road,     &s.m_roadAlt,
                              &s.m_rumbleA, &s.m_rumbleB, &s.m_line,      &s.m_shoulder, &s.m_water };
        for ( size_t i = 0; i < c.size(); ++i ) *to[i] = hx( c[i] );
        return *this;
    }

    /**
     * @brief Sets one value of the surface.
     * @param[in] name   waterSet, waterGlow, waterGloss or groundGloss
     * @param[in] value  it
     * @return false if there is no such value
     */
    bool surface( const std::string &name, float value )
    {
        Surface &s = m_d.m_surface;
        if ( name == "waterSet" )
            s.m_waterSet = value > 0.0f;
        else if ( name == "waterGlow" )
            s.m_waterGlow = value;
        else if ( name == "waterGloss" )
            s.m_waterGloss = value;
        else if ( name == "groundGloss" )
            s.m_groundGloss = value;
        else
            return false;
        return true;
    }

    /**
     * @brief Sets the land beside the road.
     * @param[in] t  all of it
     * @return this
     */
    W &terrain( const Terrain &t )
    {
        m_d.m_terrain = t;
        return *this;
    }

    /**
     * @brief Says that its houses make a town or a city.
     * @return this
     */
    W &town()
    {
        m_d.m_town = true;
        return *this;
    }

    /**
     * @brief Crosses this sea aboard a ferry or a car train instead of under it.
     * @param[in] type  how
     * @return this
     */
    W &crossing( CrossingE type )
    {
        m_d.m_crossing = type;
        return *this;
    }

    /**
     * @brief Puts the road in a glass tunnel on the sea floor.
     * @return this
     */
    W &underwater()
    {
        m_d.m_underwater = true;
        m_d.m_climate = ClimateE::NONE;
        // The surface's glow overhead, no clouds, stars, rain or wonders; the light comes from above.
        Environment &e = m_d.m_env;
        e.m_sunSize = 0.7f;
        e.m_sunElevation = 72.0f;
        e.m_sunStripes = 0.0f;
        e.m_cloudAmount = 0.0f;
        e.m_stars = 0.0f;
        e.m_rain = 0.0f;
        e.m_lightning = 0.0f;
        e.m_aurora = 0.0f;
        e.m_rainbow = 0.0f;
        e.m_eclipse = 0.0f;
        e.m_planetSize = 0.0f;
        e.m_dust = 0.0f;
        return *this;
    }

    /**
     * @brief Sets an island of its own (a sea lies between it and its country's mainland).
     * @param[in] name  the island
     * @return this
     */
    W &island( const char *name )
    {
        m_d.m_island = name;
        return *this;
    }

    /**
     * @brief Adds a creature that swims round the tunnel.
     * @param[in] rule  what, how often, how high, how many
     * @return this
     */
    W &swim( const SwimRule &rule )
    {
        m_d.m_swim.push_back( rule );
        return *this;
    }

    /**
     * @brief Sets the light: the sun's (or the surface's) strength, the headlights, the exposure.
     * @param[in] sun         the sun's intensity
     * @param[in] headlights  0..1
     * @param[in] exposure    brightness
     * @return this
     */
    W &light( float sun, float headlights, float exposure )
    {
        m_d.m_env.m_sunIntensity = sun;
        m_d.m_env.m_headlights = headlights;
        m_d.m_env.m_exposure = exposure;
        return *this;
    }

    /**
     * @brief Lights the windows of the props that follow.
     * @param[in] color  their light
     * @return this
     */
    W &windows( uint32_t color )
    {
        m_windows = hx( color );
        return *this;
    }

private:
    BiomeDef &m_d;           ///< the place
    Color     m_windows{};   ///< window light for the rules that follow (alpha 0: dark)
};

}   // namespace

}   // namespace sunstreak
