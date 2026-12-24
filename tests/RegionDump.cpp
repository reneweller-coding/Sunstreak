/**
 * @file RegionDump.cpp
 * @brief The dump of everything the data decide for a place, to prove that a refactoring changed nothing.
 * @author Rene Weller
 */
#include "RegionDump.h"

#include "Regions.h"

#include "Air.h"
#include "Architecture.h"
#include "Data.h"
#include "Drives.h"
#include "EndWall.h"
#include "Everyday.h"
#include "Festival.h"
#include "Homes.h"
#include "Life.h"
#include "Local.h"
#include "Models.h"
#include "Pavement.h"
#include "People.h"
#include "Phrases.h"
#include "PlaceSounds.h"
#include "Plates.h"
#include "Police.h"
#include "Rng.h"
#include "Shops.h"
#include "Spectacle.h"
#include "Streetscape.h"
#include "Traffic.h"
#include "Train.h"
#include "Verge.h"
#include "Waterfront.h"
#include "Upkeep.h"

#include <cstdarg>
#include <cstdio>
#include <string>
#include <vector>

using namespace sunstreak;

namespace
{

/** @brief The dump's lines, one topic of one biome at a time. */
struct Out
{
    FILE       *m_file = nullptr;   ///< where they go
    std::string m_key;              ///< the biome's "NUMBER KEY"

    /**
     * @brief Writes one line "KEY|topic|...".
     * @param[in] topic   the topic
     * @param[in] format  as printf
     */
    void line( const char *topic, const char *format, ... )
    {
        std::fprintf( m_file, "%s|%s|", m_key.c_str(), topic );
        va_list args;
        va_start( args, format );
        std::vfprintf( m_file, format, args );
        va_end( args );
        std::fputc( '\n', m_file );
    }
};

/**
 * @brief A colour as eight hex digits.
 * @param[in] c  the colour
 * @return the text
 */
std::string hex( Color c )
{
    char text[12];
    std::snprintf( text, sizeof text, "%02x%02x%02x%02x", c.r, c.g, c.b, c.a );
    return text;
}

/**
 * @brief A list of colours.
 * @param[in] list  the colours
 * @return them, with commas
 */
std::string hexes( const std::vector<Color> &list )
{
    std::string text;
    for ( Color c : list ) text += hex( c ) + ",";
    return text;
}

/**
 * @brief A string that may not be there.
 * @param[in] text  it or nullptr
 * @return it, "-" for none
 */
const char *str( const char *text )
{
    return text ? text : "-";
}

/**
 * @brief Numbers in one line.
 * @param[in] list  them
 * @return them as %.5g, with blanks
 */
std::string nums( std::initializer_list<double> list )
{
    std::string text;
    char        one[32];
    for ( double v : list )
    {
        std::snprintf( one, sizeof one, "%.5g ", v );
        text += one;
    }
    return text;
}

/**
 * @brief A number for what a mesh holds: its corners, colours and materials.
 * @param[in] mesh  the mesh
 * @return the FNV-1a hash of its arrays
 */
unsigned long long meshHash( const MeshBuilder &mesh )
{
    unsigned long long h = 14695981039346656037ull;
    auto               add = [&h]( const void *data, size_t bytes )
    {
        const unsigned char *b = static_cast<const unsigned char *>( data );
        for ( size_t i = 0; i < bytes; ++i ) h = ( h ^ b[i] ) * 1099511628211ull;
    };
    add( mesh.positions().data(), mesh.positions().size() * sizeof( float ) );
    add( mesh.colors().data(), mesh.colors().size() );
    add( mesh.materials().data(), mesh.materials().size() * sizeof( float ) );
    return h;
}

/**
 * @brief A biome's definition, every member.
 * @param[in,out] out  the dump
 * @param[in]     d    the definition
 */
void dumpDef( Out &out, const BiomeDef &d )
{
    out.line( "def", "%s|%s|%s|island=%s|words=%s %s %s %s", str( d.m_name ), str( d.m_country ), str( d.m_region ),
              str( d.m_island ), str( d.m_hairpinWord ), str( d.m_summit ), str( d.m_legend ), str( d.m_local ) );
    out.line( "road", "%s",
              nums( { d.m_grip, d.m_curviness, d.m_sharpness, d.m_hilliness, double( d.m_lanes ), d.m_traffic,
                      double( d.m_railLeft ), double( d.m_railRight ), d.m_postSpacing, d.m_lampSpacing, d.m_gravity,
                      double( d.m_walls ), d.m_gantrySpacing, double( d.m_station ), d.m_tunnels, d.m_bridges,
                      double( d.m_bridge ), double( d.m_climate ), double( d.m_unpaved ), double( d.m_lampTone ),
                      double( d.m_postStyle ), double( d.m_poleKind ), double( d.m_poleWires ), double( d.m_underwater ),
                      double( d.m_crossing ), double( d.m_cobbles ), double( d.m_kerbs ), d.m_laneWidth, d.m_wear,
                      d.m_gravel, d.m_pollution, double( d.m_concrete ), double( d.m_studs ), double( d.m_hairpins ),
                      double( d.m_summitHeight ), d.m_altitude, double( d.m_humps ), d.m_galleries, d.m_snowWalls,
                      double( d.m_fresh ), d.m_silt, d.m_plastic, d.m_taint, d.m_waterPollution } )
                  .c_str() );
    const Environment &e = d.m_env;
    out.line( "sky", "%s %s %s %s %s %s %s %s %s %s|%s", hex( e.m_skyZenith ).c_str(), hex( e.m_skyHorizon ).c_str(),
              hex( e.m_sunColor ).c_str(), hex( e.m_ambientTop ).c_str(), hex( e.m_ambientBottom ).c_str(),
              hex( e.m_fogColor ).c_str(), hex( e.m_mountainNear ).c_str(), hex( e.m_mountainFar ).c_str(),
              hex( e.m_cloudColor ).c_str(), hex( e.m_planetColor ).c_str(),
              nums( { e.m_sunIntensity, e.m_sunElevation, e.m_sunAzimuth, e.m_sunSize, e.m_sunStripes, e.m_fogDensity,
                      e.m_mountainHeight, e.m_cloudAmount, e.m_stars, e.m_headlights, e.m_rain, e.m_snow, e.m_lightning,
                      e.m_exposure, e.m_saturation, e.m_bloom, e.m_aurora, e.m_rainbow, e.m_eclipse, e.m_planetSize,
                      e.m_planetElevation, e.m_planetAzimuth, e.m_dust, e.m_underwater, e.m_leaves, e.m_petals,
                      e.m_confetti, double( e.m_festival ), e.m_groundFog, e.m_heat, e.m_airHaze, e.m_airContrast,
                      e.m_airGlow } )
                  .c_str() );
    const Surface &s = d.m_surface;
    out.line( "ground", "%s %s %s %s %s %s %s %s %s %s %s %s %s|%s bridge=%s", hex( s.m_groundA ).c_str(),
              hex( s.m_groundB ).c_str(), hex( s.m_groundFar ).c_str(), hex( s.m_road ).c_str(),
              hex( s.m_roadAlt ).c_str(), hex( s.m_rumbleA ).c_str(), hex( s.m_rumbleB ).c_str(),
              hex( s.m_line ).c_str(), hex( s.m_shoulder ).c_str(), hex( s.m_water ).c_str(), hex( s.m_fieldA ).c_str(),
              hex( s.m_fieldB ).c_str(), hex( s.m_fieldC ).c_str(),
              nums( { s.m_lineGlow, s.m_gridGlow, s.m_fields, s.m_waterGlow, s.m_groundGloss, s.m_waterGloss,
                      double( s.m_waterSet ) } )
                  .c_str(),
              hex( d.m_bridgeColor ).c_str() );
    const Terrain &t = d.m_terrain;
    out.line( "terrain", "%s",
              nums( { t.m_hills, t.m_wallLeft, t.m_wallRight, t.m_waterLeft, t.m_ponds, t.m_waterRight, t.m_seaLevel } )
                  .c_str() );
    for ( size_t i = 0; i < d.m_props.size(); ++i )
    {
        const PropRule &p = d.m_props[i];
        out.line( "prop", "%d %s %s %s %s %s|%s", int( i ),
                  p.m_kind == PropKindE::LANDMARK && p.m_variant >= 0 ? landmarkName( p.m_variant ).c_str()
                                                                     : std::to_string( int( p.m_kind ) ).c_str(),
                  hex( p.m_a ).c_str(), hex( p.m_b ).c_str(), hex( p.m_c ).c_str(), std::to_string( p.m_variant ).c_str(),
                  nums( { p.m_chance, p.m_nearest, p.m_farthest, p.m_scaleMin, p.m_scaleMax, double( p.m_onWater ),
                          double( p.m_pastel ), double( p.m_perStage ), double( p.m_soft ), p.m_radius,
                          double( p.m_seasons ), double( p.m_climb ), double( p.m_shore ), double( p.m_free ),
                          double( p.m_away ), double( p.m_coast ) } )
                      .c_str() );
    }
    for ( const SwimRule &w : d.m_swim )
        out.line( "swim", "%s %s",
                  w.m_shape >= 0 ? dataShapes()[static_cast<size_t>( w.m_shape )].m_name.c_str() : "-",
                  nums( { w.m_weight, w.m_liftMin, w.m_liftMax, double( w.m_countMin ), double( w.m_countMax ),
                          double( w.m_circle ) } )
                      .c_str() );
}

/**
 * @brief A building style in words.
 * @param[in] style  the style
 * @return its shapes, weights, colours and options
 */
std::string styleText( const BuildingStyle &style )
{
    std::string text;
    for ( const auto &[shape, upTo] : style.m_shapes ) text += landmarkName( shape ) + ":" + nums( { upTo } );
    return text + "lot=" + std::to_string( style.m_lot ) + " walls=" + hexes( style.m_walls ) +
           " roofs=" + hexes( style.m_roofs ) + " front=" + nums( { style.m_front } );
}

/**
 * @brief How a place's streets are built: houses, street, pavement, end walls, homes, waterfront, shops.
 * @param[in,out] out  the dump
 * @param[in]     d    the place
 */
void dumpStreet( Out &out, const BiomeDef &d )
{
    const PlaceStyles &styles = placeStyles( d );
    out.line( "houses", "block=%d any=%d", styles.m_block, int( styles.m_any ) );
    for ( size_t r = 0; r < styles.m_ofRule.size(); ++r )
    {
        if ( styles.m_ofRule[r] ) out.line( "house", "%d %s", int( r ), styleText( *styles.m_ofRule[r] ).c_str() );
        if ( styles.m_front[r] ) out.line( "front", "%d %s", int( r ), styleText( *styles.m_front[r] ).c_str() );
    }
    const StreetStyle &street = streetStyle( d );
    std::string        trees, furniture;
    for ( const auto &[tree, upTo] : street.m_trees ) trees += std::to_string( int( tree ) ) + ":" + nums( { upTo } );
    for ( const FurnitureGroup &g : street.m_furniture )
    {
        for ( int shape : g.m_shapes ) furniture += landmarkName( shape ) + "+";
        furniture += nums( { g.m_upTo } );
    }
    out.line( "street", "lamp=%s %s wires=%d trees=%s furniture=%s",
              street.m_lamp >= 0 ? landmarkName( street.m_lamp ).c_str() : "-",
              nums( { street.m_reach, double( street.m_hung ) } ).c_str(), int( street.m_wires ), trees.c_str(),
              furniture.c_str() );
    const PavementLook &pave = pavementLook( d );
    out.line( "pavement", "%d %s %s %s %s %s", int( pave.m_kind ), hex( pave.m_a ).c_str(), hex( pave.m_b ).c_str(),
              hex( pave.m_kerb[0] ).c_str(), hex( pave.m_kerb[1] ).c_str(), nums( { pave.m_size } ).c_str() );
    std::string ends;
    for ( int w : endKinds( d ) ) ends += std::to_string( w ) + " ";
    out.line( "endwalls", "%s", ends.c_str() );
    for ( int i = 0; i < 4; ++i )
    {
        HomeFront home;
        home.m_bay.m_width = 5.0f;
        home.m_bay.m_place = &d;
        home.m_bay.m_seed = hash64( 911u + static_cast<uint64_t>( i ) );
        home.m_house = hash64( 77u + static_cast<uint64_t>( i ) );
        home.m_role = static_cast<HomeBayE>( i % 3 );
        const HomeChoice choice = homeChoice( home );
        MeshBuilder      near, far;
        buildHome( home, near, far );
        buildHomeThings( home, near );
        out.line( "home", "%s %s %d %d %llx %llx", choice.m_door.c_str(), choice.m_window.c_str(), int( choice.m_arch ),
                  int( choice.m_plinth ), meshHash( near ), meshHash( far ) );
    }
    const FrontLook &front = frontLook( d );
    std::string      boats;
    for ( int b : front.m_boats ) boats += landmarkName( b ) + ",";
    out.line( "waterfront", "%d %d %s %s %s tree=%d boats=%s %d %d rank=%d", int( front.m_kind ), int( front.m_rail ),
              nums( { front.m_width, front.m_canal } ).c_str(), hex( front.m_wall ).c_str(),
              ( hex( front.m_coping ) + " " + hex( front.m_paint ) ).c_str(), front.m_tree, boats.c_str(),
              int( front.m_beach ), int( front.m_tetrapods ), frontParticular( d ) );
    for ( int i = 0; i < 12; ++i )
    {
        ShopFront shop;
        shop.m_place = &d;
        shop.m_seed = hash64( 4242u + static_cast<uint64_t>( i ) );
        const ShopChoice c = shopChoice( shop );
        if ( c.m_trade.empty() ) break;
        MeshBuilder near, far;
        if ( i < 4 )
        {
            buildShop( shop, near, far );
            buildShopGoods( shop, near );
        }
        out.line( "shop", "%s %s %s %s %s %llx %llx", c.m_trade.c_str(), c.m_lang.c_str(), c.m_word.c_str(),
                  c.m_second.c_str(), c.m_other.c_str(), meshHash( near ), meshHash( far ) );
    }
}

/**
 * @brief Where and when at a place, as the world's baker says it.
 * @param[in] d  the place
 * @return the context, in summer
 */
LifeContext contextOf( const BiomeDef &d )
{
    const CountryInfo &country = countryInfo( d.m_country );
    LifeContext        ctx;
    lifeHere( ctx, d );
    ctx.m_left = country.m_left;
    ctx.m_fresh = d.m_fresh;
    ctx.m_climate = d.m_climate;
    ctx.m_altitude = d.m_altitude;
    return ctx;
}

/**
 * @brief The air, the sounds, the plants and the scenes of street life of a place.
 * @param[in,out] out  the dump
 * @param[in]     d    the place
 * @param[in]     b    its biome
 */
void dumpLand( Out &out, const BiomeDef &d, BiomeE b )
{
    for ( int m = 0; m < 12; ++m )
    {
        const AirLook a = airOf( b, ( static_cast<float>( m ) + 0.5f ) / 12.0f );
        out.line( "air", "%d %s %s %s %s", m, hex( a.m_dust ).c_str(), hex( a.m_shadow ).c_str(),
                  hex( a.m_bounce ).c_str(),
                  nums( { a.m_dustShare, a.m_haze, a.m_sunWarm, a.m_skyBlue, a.m_contrast, a.m_saturation, a.m_glow } )
                      .c_str() );
    }
    const SoundPlace sounds = soundPlaceOf( d );
    for ( size_t i = 0; i < soundLines().size(); ++i )
    {
        const SoundLine &l = soundLines()[i];
        if ( soundFits( l, sounds ) )
            out.line( "sound", "%s %d times=%d %s", soundName( l.m_sound ), int( i ), int( l.m_times ),
                      nums( { double( sounds.m_kinds ), l.m_perKm, l.m_loud, l.m_reach } ).c_str() );
    }
    LifeContext ctx = contextOf( d );
    for ( int m = 0; m < 12; ++m )
    {
        for ( int water = 0; water < 2; ++water )
        {
            const PlantChoice c = plantsFor( vergeLines(), ctx, m, water != 0 );
            std::string       text;
            for ( size_t i = 0; i < c.m_lines.size(); ++i )
                text += c.m_lines[i]->m_name + "#" + std::to_string( c.m_lines[i] - vergeLines().data() ) + ":" +
                        nums( { c.m_weights[i] } );
            out.line( "verge", "%d %d %s total=%s", m, water, text.c_str(), nums( { c.m_total } ).c_str() );
        }
        const PlantChoice c = plantsFor( cropLines(), ctx, m, false );
        std::string       text;
        for ( size_t i = 0; i < c.m_lines.size(); ++i )
            text += c.m_lines[i]->m_name + "#" + std::to_string( c.m_lines[i] - cropLines().data() ) + ":" +
                    nums( { c.m_weights[i] } );
        out.line( "crop", "%d %s total=%s", m, text.c_str(), nums( { c.m_total } ).c_str() );
    }
    for ( int season = 0; season < 4; ++season )
    {
        ctx.m_season = static_cast<uint8_t>( 1u << season );
        ctx.m_winter = ctx.m_season == LifeWinter;
        std::string scenes[4];
        for ( size_t i = 0; i < lifeScenes().size(); ++i )
        {
            const LifeScene &s = lifeScenes()[i];
            if ( s.m_kind < LifeKindE::SELLERS && lifeBelongs( s, ctx ) )
                scenes[static_cast<size_t>( s.m_place )] +=
                    std::string( lifeKindName( s.m_kind ) ) + "#" + std::to_string( i ) + " ";
        }
        for ( int p = 0; p < 4; ++p ) out.line( "life", "%d %d %s", season, p, scenes[p].c_str() );
        float         share = 0.0f;
        const uint8_t ride = lifeRider( ctx, share );
        out.line( "lifeshare", "%d sellers=%s storks=%s strays=%s ride=%d %s", season,
                  nums( { lifeShare( LifeKindE::SELLERS, ctx ) } ).c_str(),
                  nums( { lifeShare( LifeKindE::STORKS, ctx ) } ).c_str(),
                  nums( { lifeShare( LifeKindE::STRAYS, ctx ) } ).c_str(), int( ride ), nums( { share } ).c_str() );
    }
}

/**
 * @brief The vehicles, words and events of a place.
 * @param[in,out] out     the dump
 * @param[in]     d       the place
 * @param[in]     b       its biome
 * @param[in]     models  a model number for every shape a patrol car could be
 */
void dumpTraffic( Out &out, const BiomeDef &d, BiomeE b, const Models &models )
{
    const CountryInfo &country = countryInfo( d.m_country );
    const EverydayMix *mix = everydayMix( everydayData(), d.m_country, country.m_fleet );
    if ( mix )
    {
        std::string text;
        for ( float w : mix->m_bodies ) text += nums( { w } );
        text += "|";
        for ( const auto &[paint, w] : mix->m_paints ) text += std::to_string( paint ) + ":" + nums( { w } );
        text += "|" + nums( { mix->m_trucks, mix->m_local, mix->m_two } ) + "|";
        for ( float w : mix->m_kinds ) text += nums( { w } );
        out.line( "everyday", "%s", text.c_str() );
    }
    for ( int wide = 0; wide < 2; ++wide )
    {
        const DrivePlace  place = drivePlace( d, b, wide != 0 );
        const auto       &shapes = signatureShapes();
        std::string       own, lorries;
        for ( const SignaturePick &p : signatureMix( place ) )
            own += dataShapes()[static_cast<size_t>( shapes[static_cast<size_t>( p.m_signature )].m_shape )].m_name +
                   ":" + nums( { p.m_share } );
        for ( const SignaturePick &p : lorryMix( place ) )
            lorries += dataShapes()[static_cast<size_t>( shapes[static_cast<size_t>( p.m_signature )].m_shape )].m_name +
                       ":" + nums( { p.m_share } );
        out.line( "drives", "%d town=%d %s", wide, int( place.m_town ), own.c_str() );
        out.line( "lorries", "%d %s", wide, lorries.c_str() );
    }
    std::string services;
    for ( const char *what : { "POLICE_CAR", "AMBULANCE", "FIRE_ENGINE" } )
    {
        const int i = serviceModel( models, d, what );
        services += i >= 0 ? dataShapes()[static_cast<size_t>( i )].m_name + " " : std::string( "- " );
    }
    out.line( "services", "%s", services.c_str() );
    const RoadCustoms &r = roadCustoms( d.m_country );
    out.line( "customs", "%s %s %s",
              nums( { double( r.m_mph ), double( r.m_board ), double( r.m_tolls ), double( r.m_cameras ), r.m_quality,
                      r.m_width, double( r.m_shoulders ), double( r.m_kerbs ), double( r.m_studs ), r.m_concrete,
                      double( r.m_concreteLanes ), r.m_gravel, r.m_traffic, double( r.m_styles ), r.m_pollution,
                      r.m_waterPollution, r.m_plastic, double( r.m_lamp ), double( r.m_post ) } )
                  .c_str(),
              hex( r.m_kerbA ).c_str(), hex( r.m_kerbB ).c_str() );
    const Phrases &words = phrasesOf( d.m_country );
    std::string    names;
    for ( const std::string &n : words.m_names ) names += n + ",";
    out.line( "phrases", "%s|%s|%s|%s|%s|%s", words.m_hello.c_str(), words.m_thanks.c_str(), words.m_challenge.c_str(),
              words.m_taunt.c_str(), words.m_grumble.c_str(), names.c_str() );
    for ( size_t i = 0; i < skyRules().size(); ++i )
        if ( skyAt( skyRules()[i], b ) ) out.line( "spectacle", "%d %d", int( i ), int( skyRules()[i].m_kind ) );
    for ( const TrainLine &line : trainLines() )
        if ( trainRunsIn( line, d ) ) out.line( "train", "%s", line.m_name.c_str() );
    std::string days;
    int         last = -1, from = 0;
    for ( int day = 0; day <= 365; ++day )
    {
        const int fest = day < 365 ? festivalAt( b, ( static_cast<float>( day ) + 0.5f ) / 365.0f ) : -1;
        if ( fest == last ) continue;
        if ( last >= 0 )
            days += festivals()[static_cast<size_t>( last )].m_name + " " + std::to_string( from ) + "-" +
                    std::to_string( day - 1 ) + ";";
        last = fest;
        from = day;
    }
    if ( !days.empty() ) out.line( "festivals", "%s", days.c_str() );
}

/**
 * @brief The people and the number plates of a place.
 * @param[in,out] out  the dump
 * @param[in]     d    the place
 * @param[in]     b    its biome
 */
void dumpPeople( Out &out, const BiomeDef &d, BiomeE b )
{
    LookContext ctx;
    ctx.m_country = d.m_country;
    ctx.m_region = d.m_region;
    ctx.m_fleet = countryInfo( d.m_country ).m_fleet;
    auto look = [&]( const char *what, uint64_t seed )
    {
        const Look l = pickLook( ctx, seed );
        out.line( what, "%llu %llx %d %d %d %d", static_cast<unsigned long long>( seed ),
                  static_cast<unsigned long long>( l.m_key ), l.m_outfit, int( l.m_female ), int( l.m_old ),
                  int( l.m_traditional ) );
    };
    // Thirty women and thirty men, in summer and in winter.
    std::vector<uint64_t> seeds;
    int                   women = 0, men = 0;
    for ( uint64_t seed = 1; ( women < 30 || men < 30 ) && seed < 1000; ++seed )
    {
        const bool female = pickLook( ctx, hash64( seed ) ).m_female;
        if ( female ? women++ < 30 : men++ < 30 ) seeds.push_back( hash64( seed ) );
    }
    for ( uint64_t seed : seeds ) look( "summer", seed );
    ctx.m_winter = true;
    for ( uint64_t seed : seeds ) look( "winter", seed );
    ctx.m_winter = false;
    ctx.m_sunny = true;
    for ( int k = 0; k < static_cast<int>( KindE::COUNT ); ++k )
    {
        ctx.m_kind = static_cast<KindE>( k );
        for ( uint64_t i = 0; i < 4; ++i ) look( "kind", hash64( 5000 + static_cast<uint64_t>( k ) * 10 + i ) );
    }
    ctx.m_kind = KindE::ORDINARY;
    ctx.m_rain = true;
    ctx.m_rural = true;
    ctx.m_sunny = false;
    for ( uint64_t i = 0; i < 6; ++i ) look( "rain", hash64( 9000 + i ) );
    for ( int i = 0; i < 40; ++i )
    {
        const PlateKindE  kind = static_cast<PlateKindE>( i % static_cast<int>( PlateKindE::COUNT ) );
        const Plate       p = plateFor( b, kind, hash64( 31337 + static_cast<uint64_t>( i ) ), 2026 );
        std::string       colours = "-";
        if ( p.m_style >= 0 )
        {
            const PlateStyle &s = plateStyle( p.m_style );
            colours = hex( s.m_face ) + " " + hex( s.m_rear ) + " " + hex( s.m_ink );
        }
        out.line( "plate", "%d %d %d %s|%s|%s|%s %s %d %d %d %d", i, p.m_style, int( p.m_shape ), p.m_text[0].c_str(),
                  p.m_text[1].c_str(), p.m_code.c_str(), p.m_country.c_str(), colours.c_str(), p.m_lines, p.m_year,
                  p.m_month, int( p.m_frontless ) );
    }
}

/**
 * @brief Whether a place is a town, by each of the definitions the code has.
 * @param[in,out] out  the dump
 * @param[in]     d    the place
 */
void dumpTown( Out &out, const BiomeDef &d )
{
    const bool lamps = d.m_lampSpacing > 0.0f;
    out.line( "town", "houses=%d built=%d lamps=%d wide=%d widebuilt=%d floats=%d", int( townPlace( d ) ),
              int( lamps || d.m_cobbles ), int( lamps ), int( d.m_lanes >= 3 || lamps ),
              int( d.m_lanes >= 3 || lamps || d.m_cobbles ), int( d.m_fresh || lamps || d.m_cobbles ) );
}

/**
 * @brief The rows of one part of the report.
 * @param[in,out] f     the file
 * @param[in]     rows  places or countries
 */
void reportRows( std::FILE *f, const std::vector<RegionEntry> &rows )
{
    for ( const RegionEntry &e : rows )
    {
        std::fprintf( f, "%-28s %-22s", e.m_name.c_str(), e.m_country.c_str() );
        for ( int rank : e.m_rank ) std::fprintf( f, " %d", rank );
        std::fprintf( f, " | %d %d %d %d %d\n", e.m_shapes, e.m_landmarks, e.m_things, e.m_vehicles, e.m_named );
    }
}

}   // namespace

bool writeRegionReport( const char *file )
{
    std::FILE *f = nullptr;
#ifdef _MSC_VER
    if ( fopen_s( &f, file, "wb" ) != 0 ) f = nullptr;
#else
    f = std::fopen( file, "wb" );
#endif
    if ( !f ) return false;
    const RegionReport       report = regionReport();
    std::vector<RegionEntry> towns, others;
    for ( const RegionEntry &e : report.m_places ) ( e.m_town ? towns : others ).push_back( e );
    std::fprintf( f, "Columns: 5 the place, 4 its region, 3 its country, 2 its part of the world, 1 all, 0 none;\nthen" );
    for ( size_t t = 0; t < TopicCount; ++t ) std::fprintf( f, " %s", topicName( static_cast<TopicE>( t ) ) );
    std::fprintf( f, " | house shapes, landmarks, street things only it has; countries: vehicles that\ndrive there, and of them at home by its name\n\nTOWNS\n" );
    reportRows( f, towns );
    std::fprintf( f, "\nOTHER PLACES\n" );
    reportRows( f, others );
    std::fprintf( f, "\nCOUNTRIES\n" );
    reportRows( f, report.m_countries );
    // What works each farming country's land: the forms of tractor, then the other machines and hands by name.
    std::fprintf( f, "\nFARM MACHINES\n" );
    for ( const RegionEntry &e : report.m_countries )
    {
        if ( !e.m_farms ) continue;
        std::fprintf( f, "%-22s", e.m_name.c_str() );
        for ( const std::string &m : e.m_machines ) std::fprintf( f, " %s", m.c_str() );
        std::fprintf( f, "\n" );
    }
    for ( const auto *rows : { &towns, &others } )
    {
        std::fprintf( f, "\n%s (%d): topic, by place, region, country, part of world, none\n",
                      rows == &towns ? "TOWNS" : "OTHER PLACES", static_cast<int>( rows->size() ) );
        for ( size_t t = 0; t < TopicCount; ++t )
        {
            int count[6] = {};
            for ( const RegionEntry &e : *rows ) ++count[e.m_rank[t]];
            std::fprintf( f, "%-11s %4d %4d %4d %4d %4d\n", topicName( static_cast<TopicE>( t ) ), count[5], count[4],
                          count[3], count[2], count[1] + count[0] );
        }
    }
    // How clean or worn each place is (data/upkeep.txt): a value's source is 0 derived, else how particular its line is.
    std::fprintf( f, "\nUPKEEP (value:source; soot damp peel dust, share of fresh houses, share and amount of dirty cars)\n" );
    for ( int i = 0; i < biomeCount(); ++i )
    {
        const BiomeE    b = static_cast<BiomeE>( i );
        const BiomeDef &d = biomeDef( b );
        if ( !d.m_country ) continue;
        const Upkeep &u = upkeepOf( d );
        std::fprintf( f, "%-28s %-22s", biomeKey( b ).c_str(), d.m_country );
        for ( size_t k = 0; k < WearKinds; ++k ) std::fprintf( f, " %.2f:%d", static_cast<double>( u.m_wall[k] ), u.m_wallRank[k] );
        std::fprintf( f, " | fresh %.2f:%d | cars %.2f %.2f:%d%s", static_cast<double>( u.m_fresh ), u.m_freshRank,
                      static_cast<double>( u.m_carShare ), static_cast<double>( u.m_carAmount ), u.m_carRank,
                      u.m_salt ? " salt" : "" );
        std::fprintf( f, "    dust %s\n", u.m_tone == DustToneE::LATERITE ? "red" : u.m_tone == DustToneE::SAND ? "sand" : "earth" );
    }
    std::fclose( f );
    return true;
}

bool dumpRegions( const char *file )
{
    Out out;
#ifdef _MSC_VER
    if ( fopen_s( &out.m_file, file, "wb" ) != 0 ) out.m_file = nullptr;
#else
    out.m_file = std::fopen( file, "wb" );
#endif
    if ( !out.m_file ) return false;
    Models models;   // no meshes: a shape's number stands for its model
    models.m_policeModel.assign( dataShapes().size(), -1 );
    for ( size_t i = 0; i < dataShapes().size(); ++i ) models.m_policeModel[i] = static_cast<int>( i );
    for ( int i = 0; i < biomeCount(); ++i )
    {
        const BiomeE    b = static_cast<BiomeE>( i );
        const BiomeDef &d = biomeDef( b );
        char            number[16];
        std::snprintf( number, sizeof number, "%04d ", i );
        out.m_key = number + biomeKey( b );
        dumpDef( out, d );
        dumpTown( out, d );
        dumpStreet( out, d );
        dumpLand( out, d, b );
        dumpTraffic( out, d, b, models );
        dumpPeople( out, d, b );
    }
    std::fclose( out.m_file );
    return true;
}
