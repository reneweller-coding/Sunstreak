/**
 * @file Air.cpp
 * @brief The light and air of the regions: data/air.txt, and how it changes an Environment.
 * @author Rene Weller
 */
#include "Air.h"

#include "Data.h"
#include "MathUtil.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>

namespace sunstreak
{

namespace
{

int g_airErrors = 0;   ///< lines of the air file that were wrong

/** @brief The climate words of a line. */
struct ClimateWord
{
    const char *m_word;      ///< as the data writes it
    ClimateE    m_climate;   ///< the climate
};

/** @brief The climate words and their climates. */
constexpr ClimateWord ClimateWords[] = { { "dry", ClimateE::ARID },
                                         { "humid", ClimateE::TROPICAL },
                                         { "mild", ClimateE::TEMPERATE },
                                         { "cool", ClimateE::COLD } };

/**
 * @brief A number between bounds.
 * @param[in]  text  the number
 * @param[in]  lo    the least allowed
 * @param[in]  hi    the most allowed
 * @param[out] out   the value
 * @return false if it is none or out of bounds
 */
bool number( const std::string &text, float lo, float hi, float &out )
{
    char       *end = nullptr;
    const float v = std::strtof( text.c_str(), &end );
    if ( end == text.c_str() || *end != 0 || !( v >= lo && v <= hi ) ) return false;
    out = v;
    return true;
}

/**
 * @brief A colour written as RRGGBB.
 * @param[in]  text  six hex digits
 * @param[out] out   the colour
 * @return false if it is not one
 */
bool colour( const std::string &text, Color &out )
{
    char      *end = nullptr;
    const long v = std::strtol( text.c_str(), &end, 16 );
    if ( text.size() != 6 || *end != 0 ) return false;
    out = Color{ static_cast<unsigned char>( v >> 16 ), static_cast<unsigned char>( ( v >> 8 ) & 255 ),
                 static_cast<unsigned char>( v & 255 ), 255 };
    return true;
}

/**
 * @brief Reads "MM-MM" (a range that may go round the year's end) or "MM".
 * @param[in]  text    the months
 * @param[out] months  a bit per month
 * @return false if it is not one
 */
bool monthRange( const std::string &text, uint16_t &months )
{
    char      *end = nullptr;
    const long a = std::strtol( text.c_str(), &end, 10 );
    long       b = a;
    if ( *end == '-' ) b = std::strtol( end + 1, &end, 10 );
    if ( *end != 0 || a < 1 || a > 12 || b < 1 || b > 12 ) return false;
    for ( long m = a - 1;; m = ( m + 1 ) % 12 )
    {
        months = static_cast<uint16_t>( months | ( 1u << m ) );
        if ( m == b - 1 ) break;
    }
    return true;
}

/**
 * @brief Reads one KEY=VALUE word of a line.
 * @param[in]     word  the word
 * @param[in,out] line  the line it belongs to
 * @return false if it is wrong
 */
bool readWord( const std::string &word, AirLine &line )
{
    for ( const ClimateWord &c : ClimateWords )
        if ( word == c.m_word )
        {
            line.m_climates = static_cast<uint8_t>( line.m_climates | ( 1u << static_cast<unsigned>( c.m_climate ) ) );
            return true;
        }
    const size_t eq = word.find( '=' );
    if ( eq == std::string::npos ) return false;
    const std::string key = word.substr( 0, eq ), value = word.substr( eq + 1 );
    AirLook          &a = line.m_look;
    auto              set = [&line]( AirKeyE k, bool ok )
    {
        if ( ok ) line.m_set |= 1u << static_cast<unsigned>( k );
        return ok;
    };
    if ( key == "dust" )
    {
        const size_t colon = value.find( ':' );
        return set( AirKeyE::DUST, colon != std::string::npos && colour( value.substr( 0, colon ), a.m_dust ) &&
                                       number( value.substr( colon + 1 ), 0.0f, 0.6f, a.m_dustShare ) );
    }
    if ( key == "haze" ) return set( AirKeyE::HAZE, number( value, 0.6f, 1.5f, a.m_haze ) );
    if ( key == "sunwarm" ) return set( AirKeyE::SUNWARM, number( value, -1.0f, 1.0f, a.m_sunWarm ) );
    if ( key == "skyblue" ) return set( AirKeyE::ZENITH, number( value, -1.0f, 1.0f, a.m_skyBlue ) );
    if ( key == "contrast" ) return set( AirKeyE::CONTRAST, number( value, 0.85f, 1.2f, a.m_contrast ) );
    if ( key == "saturation" ) return set( AirKeyE::SATURATION, number( value, 0.8f, 1.2f, a.m_saturation ) );
    if ( key == "shadowtint" ) return set( AirKeyE::SHADOWTINT, colour( value, a.m_shadow ) );
    if ( key == "bounce" ) return set( AirKeyE::BOUNCE, colour( value, a.m_bounce ) );
    if ( key == "glow" ) return set( AirKeyE::GLOW, number( value, 0.0f, 1.0f, a.m_glow ) );
    if ( key == "months" ) return monthRange( value, line.m_months );
    if ( key == "above" ) return lifeParseOption( word, line.m_where );
    return false;
}

/**
 * @brief How strongly a line with months holds at a time of year: 1 within them, fading over half a month outside.
 * @param[in] months  a bit per month, 0 all year
 * @param[in] phase   the time of year (0: 1 January), -1 without seasons
 * @return 0..1
 */
float monthWeight( uint16_t months, float phase )
{
    if ( !months ) return 1.0f;
    if ( phase < 0.0f ) return 0.0f;
    const float now = ( phase - std::floor( phase ) ) * 12.0f;
    float       best = 0.0f;
    for ( int m = 0; m < 12; ++m )
    {
        if ( !( months & ( 1u << m ) ) ) continue;
        const float d = std::abs( now - ( static_cast<float>( m ) + 0.5f ) );
        const float outside = std::min( d, 12.0f - d ) - 0.5f;
        best = std::max( best, clampf( 1.0f - outside * 2.0f, 0.0f, 1.0f ) );
    }
    return best;
}

/**
 * @brief Puts a line's values over an air, as far as its weight says.
 * @param[in,out] a     the air
 * @param[in]     line  the line
 * @param[in]     w     0..1
 */
void applyLine( AirLook &a, const AirLine &line, float w )
{
    const AirLook &v = line.m_look;
    auto           has = [&line]( AirKeyE k ) { return ( line.m_set & ( 1u << static_cast<unsigned>( k ) ) ) != 0; };
    if ( has( AirKeyE::DUST ) )
    {
        // A line that brings dust where there was none keeps its own colour while it fades in.
        a.m_dust = a.m_dustShare > 0.0f ? lerpColor( a.m_dust, v.m_dust, w ) : v.m_dust;
        a.m_dustShare = lerpf( a.m_dustShare, v.m_dustShare, w );
    }
    if ( has( AirKeyE::HAZE ) ) a.m_haze = lerpf( a.m_haze, v.m_haze, w );
    if ( has( AirKeyE::SUNWARM ) ) a.m_sunWarm = lerpf( a.m_sunWarm, v.m_sunWarm, w );
    if ( has( AirKeyE::ZENITH ) ) a.m_skyBlue = lerpf( a.m_skyBlue, v.m_skyBlue, w );
    if ( has( AirKeyE::CONTRAST ) ) a.m_contrast = lerpf( a.m_contrast, v.m_contrast, w );
    if ( has( AirKeyE::SATURATION ) ) a.m_saturation = lerpf( a.m_saturation, v.m_saturation, w );
    if ( has( AirKeyE::SHADOWTINT ) ) a.m_shadow = lerpColor( a.m_shadow, v.m_shadow, w );
    if ( has( AirKeyE::BOUNCE ) ) a.m_bounce = lerpColor( a.m_bounce, v.m_bounce, w );
    if ( has( AirKeyE::GLOW ) ) a.m_glow = lerpf( a.m_glow, v.m_glow, w );
}

/**
 * @brief How bright a colour looks.
 * @param[in] c  the colour
 * @return 0..255
 */
float luma( Color c )
{
    return 0.2126f * static_cast<float>( c.r ) + 0.7152f * static_cast<float>( c.g ) + 0.0722f * static_cast<float>( c.b );
}

/**
 * @brief A colour with each channel multiplied.
 * @param[in] c  the colour
 * @param[in] r  red's factor
 * @param[in] g  green's
 * @param[in] b  blue's
 * @return the colour
 */
Color scaled( Color c, float r, float g, float b )
{
    auto one = []( unsigned char v, float k )
    { return static_cast<unsigned char>( clampf( static_cast<float>( v ) * k, 0.0f, 255.0f ) ); };
    return Color{ one( c.r, r ), one( c.g, g ), one( c.b, b ), c.a };
}

/**
 * @brief A colour moved towards another's hue while staying nearly as bright as it was (so a night stays a night).
 * @param[in] c     the colour
 * @param[in] hue   the colour whose hue it takes
 * @param[in] share 0..1
 * @return the tinted colour
 */
Color tinted( Color c, Color hue, float share )
{
    // Seven tenths of its own brightness, three of the dust's.
    const float k = lerpf( luma( c ), luma( hue ), 0.3f * ( luma( c ) / 255.0f ) ) / std::max( 1.0f, luma( hue ) );
    return lerpColor( c, scaled( hue, k, k, k ), share );
}

/**
 * @brief Light multiplied by a tint whose brightness is taken out: a grey tint changes nothing.
 * @param[in] light  the light
 * @param[in] tint   the tint
 * @return the light
 */
Color filtered( Color light, Color tint )
{
    const float l = std::max( 1.0f, luma( tint ) );
    return scaled( light, static_cast<float>( tint.r ) / l, static_cast<float>( tint.g ) / l,
                   static_cast<float>( tint.b ) / l );
}

/**
 * @brief Sets a float uniform whose location is looked up once per shader.
 * @param[in]     s      the shader
 * @param[in]     name   the uniform
 * @param[in]     v      the value
 * @param[in,out] id     the shader the location belongs to
 * @param[in,out] place  the location
 */
void uniform( const Shader &s, const char *name, float v, unsigned &id, int &place )
{
    if ( id != s.id )
    {
        id = s.id;
        place = GetShaderLocation( s, name );
    }
    SetShaderValue( s, place, &v, SHADER_UNIFORM_FLOAT );
}

}   // namespace

const std::vector<AirLine> &airLines()
{
    static DataCache<std::vector<AirLine>> cache;
    return cache.get(
        []
        {
            g_airErrors = 0;
            std::vector<AirLine> out;
            for ( const std::string &text : dataLines( dataText( "air.txt" ) ) )
            {
                // air | WHERE | KEY=VALUE ...
                const std::vector<std::string> f = splitLine( text, '|' );
                AirLine                        line;
                bool                           ok = f.size() == 3 && f[0] == "air" && lifeParseWhere( f[1], line.m_where );
                if ( ok )
                    for ( const std::string &word : splitLine( f[2], ' ' ) ) ok = readWord( word, line ) && ok;
                if ( !ok || !line.m_set )
                {
                    ++g_airErrors;
                    continue;
                }
                out.push_back( std::move( line ) );
            }
            return out;
        } );
}

int airErrors()
{
    return ( airLines(), g_airErrors );
}

AirLook airOf( BiomeE place, float phase )
{
    AirLook         air;
    const BiomeDef &def = biomeDef( place );
    if ( !def.m_country ) return air;
    LifeContext ctx;
    ctx.m_country = def.m_country;
    ctx.m_region = def.m_region;
    ctx.m_place = def.m_name;
    ctx.m_fleet = countryInfo( def.m_country ).m_fleet;
    ctx.m_climate = def.m_climate;
    ctx.m_altitude = def.m_altitude;
    // Ranks: all 1, a climate 2, a fleet 3, a country 4, a region 5, a place 6, high ground 7.
    std::vector<std::pair<int, const AirLine *>> fits;
    for ( const AirLine &line : airLines() )
    {
        if ( line.m_climates && !( line.m_climates & ( 1u << static_cast<unsigned>( def.m_climate ) ) ) ) continue;
        const int particular = lifeParticular( line.m_where, ctx );
        if ( !particular ) continue;
        int rank = particular >= 2 ? particular + 1 : line.m_climates ? 2 : 1;
        if ( line.m_where.m_above > -1e8f ) rank = 7;
        fits.emplace_back( rank * 2 + ( line.m_months ? 1 : 0 ), &line );
    }
    std::stable_sort( fits.begin(), fits.end(), []( const auto &a, const auto &b ) { return a.first < b.first; } );
    for ( const auto &[rank, line] : fits )
    {
        const float w = monthWeight( line->m_months, phase );
        if ( w > 0.0f ) applyLine( air, *line, w );
    }
    return air;
}

AirLook mixAir( const AirLook &a, const AirLook &b, float t )
{
    AirLine all;
    all.m_look = b;
    all.m_set = ~0u;
    AirLook out = a;
    applyLine( out, all, t );
    return out;
}

Environment withAir( Environment e, const AirLook &air )
{
    // By night the sun is the moon and the sky's own colour matters less.
    const float day = 1.0f - 0.7f * clampf( e.m_stars, 0.0f, 1.0f );
    if ( air.m_dustShare > 0.0f )
    {
        const float k = air.m_dustShare;
        e.m_fogColor = tinted( e.m_fogColor, air.m_dust, k );
        e.m_skyHorizon = tinted( e.m_skyHorizon, air.m_dust, k );
        e.m_mountainFar = tinted( e.m_mountainFar, air.m_dust, 0.7f * k );
        e.m_mountainNear = tinted( e.m_mountainNear, air.m_dust, 0.35f * k );
        e.m_skyZenith = tinted( e.m_skyZenith, air.m_dust, 0.2f * k );
    }
    const float blue = air.m_skyBlue * day;
    if ( blue > 0.0f )
        e.m_skyZenith = scaled( e.m_skyZenith, 1.0f - 0.4f * blue, 1.0f - 0.24f * blue, 1.0f - 0.04f * blue );
    if ( blue > 0.5f )
        e.m_skyHorizon = scaled( e.m_skyHorizon, 1.3f - 0.6f * blue, 1.18f - 0.36f * blue, 1.03f - 0.06f * blue );
    if ( blue < 0.0f )
        e.m_skyZenith = lerpColor( e.m_skyZenith, e.m_skyHorizon, -0.6f * blue );
    const float warm = air.m_sunWarm * day;
    e.m_sunColor = scaled( e.m_sunColor, 1.0f + 0.06f * warm, 1.0f - 0.01f * std::abs( warm ), 1.0f - 0.18f * warm );
    e.m_ambientTop = filtered( e.m_ambientTop, lerpColor( Color{ 128, 128, 128, 255 }, air.m_shadow, day ) );
    e.m_ambientBottom = filtered( e.m_ambientBottom, lerpColor( Color{ 128, 128, 128, 255 }, air.m_bounce, day ) );
    e.m_saturation *= air.m_saturation;
    e.m_airHaze = air.m_haze - 1.0f;
    e.m_airContrast = air.m_contrast - 1.0f;
    e.m_airGlow = air.m_glow;
    // A very little more bloom in moist air; more would wash out what drives against a bright sky.
    e.m_bloom *= 1.0f + 0.12f * air.m_glow;
    return e;
}

float airFogFactor( float haze, float distance )
{
    return haze < 1.0f ? haze : lerpf( 1.0f, haze, smoothstepf( 250.0f, 600.0f, distance ) );
}

void airSceneUniforms( const Shader &s, const Environment &e )
{
    static unsigned id = 0;
    static int      place = -1;
    uniform( s, "airHaze", e.m_airHaze * ( 1.0f - e.m_underwater ), id, place );
}

void airSkyUniforms( const Shader &s, const Environment &e )
{
    static unsigned id = 0;
    static int      place = -1;
    uniform( s, "airGlow", e.m_airGlow * ( 1.0f - e.m_underwater ), id, place );
}

void airPostUniforms( const Shader &s, const Environment &e )
{
    static unsigned id = 0;
    static int      place = -1;
    uniform( s, "airContrast", e.m_airContrast, id, place );
}

}   // namespace sunstreak
