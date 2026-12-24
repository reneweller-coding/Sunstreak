/**
 * @file Air.h
 * @brief The light and air of the regions (data/air.txt): what tints the haze and the shade of a place, how clear and
 *        how hard its light is; and the hooks that hand those values to the shaders.
 * @author Rene Weller
 */
#pragma once

#include "Biome.h"
#include "Life.h"

#include <cstdint>
#include <vector>

#include <raylib.h>

namespace sunstreak
{

/** @brief The air of one place at one time of year. The defaults change nothing. */
struct AirLook
{
    Color m_dust{ 128, 128, 128, 255 };     ///< what hangs in the air and tints haze and horizon
    float m_dustShare = 0.0f;               ///< 0..0.6 how much of that tint
    float m_haze = 1.0f;                    ///< factor on the haze (above 1 only far away, see airFogFactor)
    float m_sunWarm = 0.0f;                 ///< -1..1 the sun cooler or warmer
    float m_skyBlue = 0.0f;                 ///< -1..1 the sky paler or deeper
    float m_contrast = 1.0f;                ///< 0.85..1.2 soft or hard light
    float m_saturation = 1.0f;              ///< factor on the colours
    Color m_shadow{ 128, 128, 128, 255 };   ///< the colour of the shade (grey: as the light has it)
    Color m_bounce{ 128, 128, 128, 255 };   ///< the colour of the light thrown back by the ground (grey: none)
    float m_glow = 0.0f;                    ///< 0..1 the glow round the sun in moist air
};

/** @brief The values a line of data/air.txt may set (bits of AirLine::m_set). */
enum class AirKeyE : uint8_t
{
    DUST,         ///< dust=RRGGBB:share
    HAZE,         ///< haze=factor
    SUNWARM,      ///< sunwarm=
    ZENITH,       ///< skyblue=
    CONTRAST,     ///< contrast=
    SATURATION,   ///< saturation=
    SHADOWTINT,   ///< shadowtint=RRGGBB
    BOUNCE,       ///< bounce=RRGGBB
    GLOW,         ///< glow=
};

/** @brief One line of data/air.txt. */
struct AirLine
{
    LifeScene m_where;           ///< where it holds (only the "where" fields and the altitude are used)
    AirLook   m_look;            ///< the values it gives
    uint32_t  m_set = 0;         ///< which of them it gives (a bit per AirKeyE)
    uint16_t  m_months = 0;      ///< the months it holds in (bit 0: January), 0: all year
    uint8_t   m_climates = 0;    ///< only in these climates (a bit per ClimateE), 0: any
};

/**
 * @brief The lines of data/air.txt.
 * @return them, in the file's order
 */
const std::vector<AirLine> &airLines();

/**
 * @brief How many lines of data/air.txt were wrong.
 * @return the count
 */
int airErrors();

/**
 * @brief The air of a place. Lines apply from the general to the particular (all, climate, fleet, country, region,
 *        place, then those for high ground), each setting only what it names; a line with months fades in and out over
 *        half a month.
 * @param[in] place  the biome
 * @param[in] phase  the time of year (0: 1 January), -1 without seasons (then no line with months holds)
 * @return its air; the neutral one for places off the map
 */
AirLook airOf( BiomeE place, float phase );

/**
 * @brief The air between two places.
 * @param[in] a  one
 * @param[in] b  the other
 * @param[in] t  0 gives a, 1 gives b
 * @return the mixture
 */
AirLook mixAir( const AirLook &a, const AirLook &b, float t );

/**
 * @brief Puts a place's air on its light.
 * @param[in] e    the light and air so far
 * @param[in] air  the place's air
 * @return the changed light and air
 */
Environment withAir( Environment e, const AirLook &air );

/**
 * @brief The factor on the haze's density at a distance: the world shader's rule, here for the tests. Clearer air is
 *        clearer everywhere; thicker air only thickens beyond 250 m, so that nothing nearer is harder to see.
 * @param[in] haze      the air's factor
 * @param[in] distance  metres
 * @return the factor
 */
float airFogFactor( float haze, float distance );

/**
 * @brief Hands the haze to the world shader (which must be the one in use).
 * @param[in] s  the shader
 * @param[in] e  the light and air
 */
void airSceneUniforms( const Shader &s, const Environment &e );

/**
 * @brief Hands the sun's glow to the sky shader.
 * @param[in] s  the shader
 * @param[in] e  the light and air
 */
void airSkyUniforms( const Shader &s, const Environment &e );

/**
 * @brief Hands the contrast to the composite shader.
 * @param[in] s  the shader
 * @param[in] e  the light and air
 */
void airPostUniforms( const Shader &s, const Environment &e );

}   // namespace sunstreak
