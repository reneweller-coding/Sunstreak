/**
 * @file Local.cpp
 * @brief Reading data/roads.txt; where the cameras and the toll plazas stand.
 * @author Rene Weller
 */
#include "Local.h"

#include "Climate.h"
#include "Data.h"
#include "Rng.h"
#include "Where.h"

#ifdef _WIN32
extern "C" __declspec( dllimport ) int __stdcall GetUserDefaultLocaleName( wchar_t *name, int size );
#endif

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <string>

namespace sunstreak
{

namespace
{

int g_roadErrors = 0;   ///< lines of data/roads.txt that were wrong

/** @brief The customs by country. */
using CustomsMapT = std::map<std::string, RoadCustoms>;

/** @brief One line of data/roads.txt: what it sets, and where. */
struct CustomsLine
{
    Where                                m_where;   ///< where it counts
    std::string                          m_key;     ///< what it sets
    std::function<void( RoadCustoms & )> m_set;     ///< what it sets there
};

/** @brief data/roads.txt, read. */
struct CustomsData
{
    std::vector<CustomsLine> m_lines;                ///< its lines, in the file's order
    CustomsMapT              m_countries;            ///< what they make of each country
    bool                     m_ofPlaces = false;     ///< some line names a region or a place
};

/**
 * @brief Sets the customs of a place: of the lines that set the same thing, the most particular counts, the later of
 *        equals; the styles add up.
 * @param[in]     data   the lines
 * @param[in]     place  the place
 * @param[in,out] out    its customs
 * @return false if no line is for it
 */
bool setCustoms( const CustomsData &data, const PlaceIs &place, RoadCustoms &out )
{
    bool any = false;
    for ( int rank = 1; rank <= 5; ++rank )
        for ( const CustomsLine &line : data.m_lines )
            if ( whereRank( line.m_where, place ) == rank )
            {
                line.m_set( out );
                any = true;
            }
    return any;
}

/**
 * @brief The lines and what they make of the countries, read again after a reload.
 * @return them
 */
const CustomsData &customs()
{
    static DataCache<CustomsData> cache;
    whereReady();   // a line may name a region or a place, which the table of places knows
    return cache.get(
        []
        {
            g_roadErrors = 0;
            CustomsData out;
            for ( const std::string &line : dataLines( dataText( "roads.txt" ) ) )
            {
                const std::vector<std::string> parts = splitLine( line, '|' );
                const std::vector<std::string> head =
                    parts.empty() ? std::vector<std::string>() : splitLine( parts[0], ' ' );
                if ( parts.size() != 2 || head.empty() )
                {
                    ++g_roadErrors;
                    continue;
                }
                static const char *const styles[] = { "SCOOTERS", "CHAOS", "TRACTORS", "ROADTRAINS" };
                int                      style = -1;
                if ( head[0] == "style" && head.size() == 2 )
                    for ( int k = 0; k < 4; ++k )
                        if ( head[1] == styles[k] ) style = k;
                int lamp = -1;
                if ( head[0] == "lamps" && head.size() == 2 )
                {
                    static const char *const tones[] = { "WARM", "SODIUM", "COOL" };
                    for ( int k = 0; k < 3; ++k )
                        if ( head[1] == tones[k] ) lamp = k;
                }
                int post = -1;
                if ( head[0] == "posts" && ( head.size() == 2 || head.size() == 3 ) )
                {
                    // posts SCHEME [BODY]
                    static const char *const schemes[] = { "-",           "WHITE",       "REDWHITE",
                                                           "YELLOWWHITE", "WHITEYELLOW", "SAME" };
                    static const char *const bodies[] = { "PLAIN",         "BAND",           "FLEX",   "STRIPES_RED",
                                                          "STRIPES_BLACK", "STRIPES_YELLOW", "REDCAP", "YELLOWFLAT" };
                    int                      scheme = -1, body = head.size() == 2 ? 0 : -1;
                    for ( int k = 1; k < static_cast<int>( PostSchemes ); ++k )
                        if ( head[1] == schemes[k] ) scheme = k;
                    for ( int k = 0; k < static_cast<int>( PostBodies ) && head.size() == 3; ++k )
                        if ( head[2] == bodies[k] ) body = k;
                    if ( scheme > 0 && body >= 0 )
                        post = postStyle( static_cast<uint8_t>( scheme ), static_cast<uint8_t>( body ) );
                }
                const std::string &key = head[0];
                // works LINE SIGN: what a road work looks like (Works.h)
                const bool worksHead = key == "works" && head.size() == 3;
                const int  worksLine = worksHead ? worksLineByName( head[1] ) : -1;
                const int  worksSign = worksHead ? worksSignByName( head[2] ) : -1;
                const bool works = worksLine >= 0 && worksSign >= 0;
                // motorway LANES, avenue LANES (of each carriageway); barrier KIND, island KIND
                static const char *const medians[] = { "-",    "STEEL", "CONCRETE", "HEDGE", "CABLE",
                                                       "KERB", "LAWN",  "PALMS",    "TREES", "FENCE" };
                int                      median = 0;
                if ( ( key == "barrier" || key == "island" ) && head.size() == 2 )
                    for ( int k = 1; k < static_cast<int>( MedianE::COUNT ); ++k )
                        if ( head[1] == medians[k] ) median = k;
                // soundwall KIND PER CENT, overpass KIND METRES
                static const char *const barriers[] = { "-", "CONCRETE", "TIMBER", "GLASS", "METAL", "GREEN", "BRICK" };
                static const char *const overpasses[] = { "-", "BEAM", "FRAME", "ARCH", "GIRDER" };
                static_assert( std::size( barriers ) == static_cast<size_t>( SoundWallE::COUNT ) &&
                               std::size( overpasses ) == static_cast<size_t>( OverpassE::COUNT ) );
                int                      beside = 0;
                if ( key == "soundwall" && head.size() == 3 )
                    for ( int k = 1; k < static_cast<int>( SoundWallE::COUNT ); ++k )
                        if ( head[1] == barriers[k] ) beside = k;
                if ( key == "overpass" && head.size() == 3 )
                    for ( int k = 1; k < static_cast<int>( OverpassE::COUNT ); ++k )
                        if ( head[1] == overpasses[k] ) beside = k;
                const float  often = beside ? std::strtof( head[2].c_str(), nullptr ) : 0.0f;
                if ( key == "overpass" ? often < 300.0f : often > 100.0f ) beside = 0;
                const bool   divided = ( key == "motorway" || key == "avenue" ) && head.size() == 2 &&
                                       ( head[1] == "2" || head[1] == "3" );
                // rail TYPE [RRGGBB [RRGGBB]], parapet the same, portal TYPE [RRGGBB]
                auto colour = []( const std::string &hex )
                {
                    const unsigned long v = std::strtoul( hex.c_str(), nullptr, 16 );
                    return Color{ static_cast<unsigned char>( v >> 16 ), static_cast<unsigned char>( v >> 8 ),
                                  static_cast<unsigned char>( v ), 255 };
                };
                const bool railing = key == "rail" || key == "parapet", mouth = key == "portal";
                int        kit = -1;   // GuardE or PortalE
                Color      tones[2] = {};
                if ( ( railing && head.size() >= 2 && head.size() <= 4 ) || ( mouth && head.size() >= 2 && head.size() <= 3 ) )
                {
                    for ( int k = 1; k < static_cast<int>( GuardE::COUNT ) && railing; ++k )
                        if ( head[1] == GuardNames[k] ) kit = k;
                    for ( int k = 0; k < static_cast<int>( PortalE::COUNT ) && mouth; ++k )
                        if ( head[1] == PortalNames[k] ) kit = k;
                    for ( size_t k = 2; k < head.size(); ++k )
                        if ( head[k].size() == 6 && head[k].find_first_not_of( "0123456789ABCDEFabcdef" ) == std::string::npos )
                            tones[k - 2] = colour( head[k] );
                        else
                            kit = -1;
                }
                const float        value = head.size() > 1 ? std::strtof( head[1].c_str(), nullptr ) : 0.0f;
                const bool         flag = ( key == "mph" || key == "board" || key == "tolls" || key == "cameras" ||
                                            key == "shoulders" || key == "studs" ) &&
                                          head.size() == 1;
                const bool number = ( key == "quality" || key == "width" || key == "gravel" || key == "concrete" ||
                                      key == "traffic" || key == "pollution" ) &&
                                    value > 0.0f && ( head.size() == 2 || ( key == "concrete" && head.size() == 3 ) );
                const bool figure = ( key == "waters" || key == "plastic" ) && head.size() == 2;   // 0 is a figure
                const bool kerbs = key == "kerbs" && head.size() == 3 && head[1].size() == 6 && head[2].size() == 6;
                if ( !flag && !number && !figure && !kerbs && style < 0 && lamp < 0 && post < 0 && !divided && !median &&
                     !beside && kit < 0 && !works )
                {
                    ++g_roadErrors;
                    continue;
                }
                CustomsLine set;
                if ( !parseWhere( parts[1], set.m_where, "roads.txt", line ) ) ++g_roadErrors;
                const WhereList &in = set.m_where.m_in, &not_ = set.m_where.m_out;
                out.m_ofPlaces = out.m_ofPlaces || !in.m_regions.empty() || !in.m_places.empty() ||
                                 !not_.m_regions.empty() || !not_.m_places.empty();
                set.m_set = [=]( RoadCustoms &c )
                {
                    if ( key == "mph" ) c.m_mph = true;
                    if ( key == "board" ) c.m_board = true;
                    if ( key == "tolls" ) c.m_tolls = true;
                    if ( key == "cameras" ) c.m_cameras = true;
                    if ( lamp >= 0 ) c.m_lamp = static_cast<uint8_t>( lamp );
                    if ( post >= 0 ) c.m_post = static_cast<uint8_t>( post );
                    if ( works )
                    {
                        c.m_works = true;
                        c.m_worksLine = static_cast<WorksLineE>( worksLine );
                        c.m_worksSign = static_cast<WorksSignE>( worksSign );
                    }
                    if ( key == "quality" ) c.m_quality = value;
                    if ( key == "width" ) c.m_width = value;
                    if ( key == "shoulders" ) c.m_shoulders = true;
                    if ( key == "studs" ) c.m_studs = true;
                    if ( key == "gravel" ) c.m_gravel = value / 100.0f;
                    if ( key == "traffic" ) c.m_traffic = value;
                    if ( key == "pollution" ) c.m_pollution = value;
                    if ( key == "waters" ) c.m_waterPollution = value;
                    if ( key == "plastic" ) c.m_plastic = value;
                    if ( style >= 0 ) c.m_styles = static_cast<uint8_t>( c.m_styles | ( 1u << style ) );
                    if ( key == "barrier" ) c.m_barrier = static_cast<MedianE>( median );
                    if ( key == "island" ) c.m_island = static_cast<MedianE>( median );
                    if ( key == "soundwall" )
                    {
                        c.m_soundWall = static_cast<SoundWallE>( beside );
                        c.m_soundShare = often / 100.0f;
                    }
                    if ( kit >= 0 && key == "rail" )
                        c.m_rail = static_cast<GuardE>( kit ), c.m_railMain = tones[0], c.m_railTrim = tones[1];
                    if ( kit >= 0 && key == "parapet" )
                        c.m_parapet = static_cast<GuardE>( kit ), c.m_parapetMain = tones[0], c.m_parapetTrim = tones[1];
                    if ( kit >= 0 && mouth ) c.m_portal = static_cast<PortalE>( kit ), c.m_portalColour = tones[0];
                    if ( key == "overpass" )
                    {
                        c.m_overpass = static_cast<OverpassE>( beside );
                        c.m_overpassEvery = often;
                    }
                    if ( divided )
                    {
                        c.m_road = key == "motorway" ? RoadE::MOTORWAY : RoadE::AVENUE;
                        c.m_carriage = head[1][0] - '0';
                    }
                    if ( key == "concrete" )
                    {
                        c.m_concrete = value / 100.0f;
                        c.m_concreteLanes = head.size() == 3 ? std::atoi( head[2].c_str() ) : 0;
                    }
                    if ( kerbs )
                    {
                        c.m_kerbs = true;
                        c.m_kerbA = colour( head[1] );
                        c.m_kerbB = colour( head[2] );
                    }
                };
                set.m_key = key;
                out.m_lines.push_back( std::move( set ) );
            }
            for ( int i = 0; i < countryTableSize(); ++i )
            {
                const char *country = countryAt( i ).m_name;
                RoadCustoms c;
                if ( setCustoms( out, countryPlace( country ), c ) ) out.m_countries.emplace( country, c );
            }
            return out;
        } );
}

/**
 * @brief Whether the road at a distance is free for a camera or a plaza: no tunnel, bridge, fork or crossing near.
 * @param[in] track  the road
 * @param[in] s      the distance
 * @return true if free
 */
bool clearAt( const Track &track, double s )
{
    if ( track.inForkZone( s, 150.0 ) || track.crossingAt( s ).m_type != CrossingE::NONE ) return false;
    for ( double d = -60.0; d <= 60.0; d += SegmentLength * 4.0 )
        if ( track.segment( static_cast<long>( ( s + d ) / SegmentLength ) ).m_flags &
             ( SEG_TUNNEL | SEG_BRIDGE | SEG_JUMP | SEG_ROADWORKS ) )
            return false;
    return true;
}

constexpr double GravelFrom = 1900.0;   ///< a stage keeps its asphalt this far (past its camera and its toll plaza)
constexpr double GravelTo = 600.0;      ///< and this far before its end
constexpr double GravelBlock = 600.0;   ///< a stretch of gravel, or of asphalt
constexpr double GravelRamp = 15.0;     ///< where the one turns into the other

/**
 * @brief A number for a name, the same on every machine.
 * @param[in] text  the name
 * @return its FNV-1a hash
 */
uint64_t nameHash( const char *text )
{
    uint64_t h = 14695981039346656037ull;
    for ( const char *c = text; c && *c; ++c ) h = ( h ^ static_cast<unsigned char>( *c ) ) * 1099511628211ull;
    return h;
}

/**
 * @brief Paves a place with concrete slabs.
 * @param[in,out] d  the place
 */
void pave( BiomeDef &d )
{
    d.m_concrete = true;
    d.m_surface.m_road = Color{ 122, 120, 114, 255 };
    d.m_surface.m_roadAlt = Color{ 117, 115, 109, 255 };
}

int g_roadsideErrors = 0;   ///< lines of data/roadside.txt that did not parse

/** @brief The roadside by place. */
using RoadsideMapT = std::map<std::string, PlaceRoadside>;

/**
 * @brief The places' roadside data (data/roadside.txt), by the places' IDs. The IDs are not checked here: this runs while
 *        the biome table is built.
 * @return the data
 */
const RoadsideMapT &roadsideData()
{
    static DataCache<RoadsideMapT> cache;
    return cache.get(
        []
        {
            g_roadsideErrors = 0;
            RoadsideMapT out;
            for ( const std::string &line : dataLines( dataText( "roadside.txt" ) ) )
            {
                // roadside PLACE pole=KIND lamp=KIND gravel=PCT concrete=PCT rail=1 cables=N
                const std::vector<std::string> w = splitLine( line, ' ' );
                if ( w.size() < 3 || w[0] != "roadside" )
                {
                    ++g_roadsideErrors;
                    continue;
                }
                PlaceRoadside r;
                for ( size_t i = 2; i < w.size(); ++i )
                {
                    const size_t      eq = w[i].find( '=' );
                    const std::string key = w[i].substr( 0, eq ),
                                      value = eq == std::string::npos ? std::string() : w[i].substr( eq + 1 );
                    if ( key == "pole" && ( value == "WOOD" || value == "CONCRETE" || value == "STEEL" ) )
                        r.m_pole = static_cast<uint8_t>( value == "WOOD" ? 1 : value == "CONCRETE" ? 2 : 3 );
                    else if ( key == "lamp" && ( value == "SODIUM" || value == "LED" ) )
                        r.m_lamp = value == "SODIUM" ? 1 : 0;
                    else if ( key == "gravel" && std::atof( value.c_str() ) > 0.0 )
                        r.m_unpaved = static_cast<float>( std::atof( value.c_str() ) ) / 100.0f;
                    else if ( key == "concrete" && std::atof( value.c_str() ) > 0.0 )
                        r.m_concrete = static_cast<float>( std::atof( value.c_str() ) ) / 100.0f;
                    else if ( key == "rail" && value == "1" )
                        r.m_rail = true;
                    else if ( key == "cables" && ( value == "3" || value == "6" ) )
                        r.m_cables = static_cast<uint8_t>( value == "3" ? 3 : 6 );
                    else
                        ++g_roadsideErrors;
                }
                out[w[1]] = r;
            }
            return out;
        } );
}

}   // namespace

const RoadCustoms &roadCustoms( const char *country )
{
    static const RoadCustoms plain;
    if ( !country ) return plain;
    const CustomsMapT &all = customs().m_countries;
    const auto         it = all.find( country );
    return it != all.end() ? it->second : plain;
}

RoadCustoms roadCustoms( const BiomeDef &place )
{
    const CustomsData &data = customs();
    if ( !place.m_country || !data.m_ofPlaces ) return roadCustoms( place.m_country );
    auto find = [&]
    {
        RoadCustoms c;
        setCustoms( data, place.m_is, c );
        return c;
    };
    thread_local PlaceMemo<RoadCustoms> known;   // (the traffic asks in every step)
    return place.m_is.m_key >= 0 ? known.get( place.m_is.m_key, find ) : find();
}

int roadErrors()
{
    customs();
    return g_roadErrors;
}

int customsRank( const char *key, const PlaceIs &place )
{
    int rank = 0;
    for ( const CustomsLine &line : customs().m_lines )
        if ( line.m_key == key ) rank = std::max( rank, whereRank( line.m_where, place ) );
    return rank;
}

int speedLimit( const Segment &seg, bool mph )
{
    if ( seg.motorway() )
    {
        const char *country = biomeDef( static_cast<BiomeE>( seg.m_blend < 0.5f ? seg.m_biome : seg.m_biomeTo ) ).m_country;
        if ( !mph ) return 130;
        return country && std::strcmp( country, "USA" ) == 0 ? 65 : 70;
    }
    const bool town = seg.m_lanes >= 3;
    return mph ? ( town ? 30 : 60 ) : ( town ? 50 : 100 );
}

bool stageCamera( const Track &track, int stage, double &s, int &limit, bool &mph )
{
    const BiomeDef    &place = biomeDef( track.stageBiome( stage ) );
    const RoadCustoms &c = roadCustoms( place );
    if ( place.m_piste || !c.m_cameras || place.m_underwater || hash64( track.seed() * 977 + static_cast<uint64_t>( stage ) ) % 3 == 0 )
        return false;
    // The first clear spot from CameraAt on, the limit sign clear before it.
    for ( int k = 0; k < 6; ++k )
    {
        s = track.stageStart( stage ) + CameraAt + 100.0 * k;
        if ( !clearAt( track, s ) || !clearAt( track, s - LimitAt ) ) continue;
        mph = c.m_mph;
        limit = speedLimit( track.segment( static_cast<long>( s / SegmentLength ) ), mph );
        return true;
    }
    return false;
}

bool stageToll( const Track &track, int stage, double &s )
{
    const BiomeDef    &place = biomeDef( track.stageBiome( stage ) );
    const RoadCustoms &c = roadCustoms( place );
    if ( place.m_piste || !c.m_tolls || place.m_underwater || hash64( track.seed() * 991 + static_cast<uint64_t>( stage ) ) % 3 == 0 )
        return false;
    // The first clear spot from TollAt on.
    for ( int k = 0; k < 6; ++k )
    {
        s = track.stageStart( stage ) + TollAt + 100.0 * k;
        if ( track.segment( static_cast<long>( s / SegmentLength ) ).m_lanes >= 2 && clearAt( track, s ) ) return true;
    }
    return false;
}

double policeBase( const Track &track, int stage )
{
    const BiomeDef &place = biomeDef( track.stageBiome( stage ) );
    if ( stage < 0 || !place.m_country || place.m_underwater || place.m_piste || place.m_surface.m_lineGlow > 0.0f ) return -1.0;
    const uint64_t h = hash64( track.seed() * 1013 + static_cast<uint64_t>( stage ) * 7 + 5 );
    if ( h % 3 != 0 ) return -1.0;   // one stage in three
    return track.stageStart( stage ) + PoliceAt + static_cast<double>( ( h >> 8 ) % 7000 );
}

bool stagePolice( const Track &track, int stage, double &s, float &side )
{
    const double base = policeBase( track, stage );
    if ( base < 0.0 ) return false;
    side = countryInfo( biomeDef( track.stageBiome( stage ) ).m_country ).m_left ? -1.0f : 1.0f;
    for ( int k = 0; k < 6; ++k )
    {
        s = base + 100.0 * k;
        if ( clearAt( track, s ) && clearAt( track, s + 60.0 ) && gravelAt( track, s ) <= 0.0f ) return true;
    }
    return false;
}

std::string countryFromLocale()
{
    // The region of "de-DE" or "de_DE.UTF-8".
    std::string locale;
#ifdef _WIN32
    wchar_t name[85] = {};
    if ( GetUserDefaultLocaleName( name, 85 ) > 0 )
        for ( const wchar_t *p = name; *p; ++p ) locale += static_cast<char>( *p );
#else
    for ( const char *var : { "LC_ALL", "LC_MESSAGES", "LANG" } )
        if ( const char *v = std::getenv( var ); v && *v )
        {
            locale = v;
            break;
        }
#endif
    const size_t sep = locale.find_first_of( "-_" );
    if ( sep == std::string::npos || locale.size() < sep + 3 ) return {};
    const std::string                                  region = locale.substr( sep + 1, 2 );
    static const std::pair<const char *, const char *> regions[] = {
        { "DE", "GERMANY" },     { "AT", "AUSTRIA" },    { "CH", "SWITZERLAND" }, { "FR", "FRANCE" },
        { "IT", "ITALY" },       { "ES", "SPAIN" },      { "PT", "PORTUGAL" },    { "BE", "BELGIUM" },
        { "NL", "NETHERLANDS" }, { "LU", "LUXEMBOURG" }, { "IE", "IRELAND" },     { "GB", "ENGLAND" },
        { "PL", "POLAND" },      { "CZ", "CZECHIA" },    { "SK", "SLOVAKIA" },    { "SI", "SLOVENIA" },
        { "HR", "CROATIA" },     { "HU", "HUNGARY" },    { "RO", "ROMANIA" },     { "BG", "BULGARIA" },
        { "GR", "GREECE" },      { "CY", "CYPRUS" },     { "MT", "MALTA" },       { "EE", "ESTONIA" },
        { "LV", "LATVIA" },      { "LT", "LITHUANIA" },  { "FI", "FINLAND" },     { "SE", "SWEDEN" },
        { "DK", "DENMARK" },     { "NO", "NORWAY" },     { "IS", "ICELAND" },     { "US", "USA" },
        { "CA", "CANADA" },      { "MX", "MEXICO" },     { "BR", "BRAZIL" },      { "AR", "ARGENTINA" },
        { "CL", "CHILE" },       { "AU", "AUSTRALIA" },  { "NZ", "NEW ZEALAND" }, { "JP", "JAPAN" },
        { "KR", "SOUTH KOREA" }, { "CN", "CHINA" },      { "TW", "TAIWAN" },      { "IN", "INDIA" },
        { "TR", "TURKEY" },      { "RU", "RUSSIA" },     { "UA", "UKRAINE" },     { "ZA", "SOUTH AFRICA" },
        { "IL", "ISRAEL" },      { "AE", "UAE" },        { "SG", "SINGAPORE" },   { "TH", "THAILAND" },
        { "VN", "VIETNAM" },     { "ID", "INDONESIA" },  { "MY", "MALAYSIA" },    { "PH", "PHILIPPINES" },
        { "EG", "EGYPT" },       { "MA", "MOROCCO" },
    };
    for ( const auto &[code, country] : regions )
        if ( region == code ) return country;
    return {};
}

bool rainPuddleAt( const Track &track, long index, float &x )
{
    const uint64_t h = hash64( static_cast<uint64_t>( index ) * 0x9E3779B97F4A7C15ull + 0x5EEDull );
    if ( h % 1000 >= 16 || index < 2 ) return false;
    const Segment     &seg = track.segment( index );
    constexpr uint16_t away = SEG_TUNNEL | SEG_BRIDGE | SEG_FORK | SEG_JUMP | SEG_ROADWORKS | SEG_PUDDLE |
                              SEG_CHECKPOINT | SEG_START | SEG_FINISH;
    if ( ( seg.m_flags & away ) ||
         track.crossingAt( static_cast<double>( index ) * SegmentLength ).m_type != CrossingE::NONE )
        return false;
    const float room = std::max( 0.0f, seg.m_halfWidth - 1.6f );
    x = ( static_cast<float>( ( h >> 16 ) % 1000 ) / 999.0f * 2.0f - 1.0f ) * room;
    return true;
}

bool floodAt( const Track &track, long index )
{
    if ( index < 2 || index % 16 >= 8 ) return false;
    if ( hash64( static_cast<uint64_t>( index / 16 ) * 0xA24BAED4963EE407ull + 0xF100Dull ) % 4 != 0 ) return false;
    const Segment &seg = track.segment( index );
    if ( seg.m_flags & ( SEG_TUNNEL | SEG_BRIDGE | SEG_FORK | SEG_JUMP | SEG_START | SEG_FINISH ) ) return false;
    return track.crossingAt( static_cast<double>( index ) * SegmentLength ).m_type == CrossingE::NONE;
}

float smogOf( const BiomeDef &place )
{
    return place.m_underwater ? 0.0f : clampf( ( place.m_pollution - 30.0f ) / 60.0f, 0.0f, 1.0f );
}

namespace
{

int g_waterErrors = 0;   ///< lines of data/waters.txt that were wrong

/** @brief A colour measured for a place's water (data/waters.txt). */
struct MeasuredWater
{
    bool  m_known = false;   ///< the file has a line for the place
    Color m_main{};          ///< its colour
    Color m_wet{};           ///< and in its wet season
    bool  m_hasWet = false;  ///< the wet colour is given
};

/**
 * @brief The colours measured for the places.
 * @param[in] place  the place
 * @return its line, or nullptr
 */
const MeasuredWater *measuredWater( BiomeE place )
{
    static DataCache<std::vector<MeasuredWater>> cache;
    const auto                                  &all = cache.get(
        []
        {
            g_waterErrors = 0;
            std::vector<MeasuredWater> out( static_cast<size_t>( biomeCount() ) );
            auto                       colour = []( const std::string &hex )
            {
                const unsigned long v = std::strtoul( hex.c_str(), nullptr, 16 );
                return Color{ static_cast<unsigned char>( v >> 16 ), static_cast<unsigned char>( v >> 8 ),
                              static_cast<unsigned char>( v ), 255 };
            };
            for ( const std::string &line : dataLines( dataText( "waters.txt" ) ) )
            {
                // PLACE RRGGBB [RRGGBB]
                const std::vector<std::string> w = splitLine( line, ' ' );
                const int                      id = w.size() >= 2 && w.size() <= 3 ? biomeId( w[0] ) : -1;
                if ( id < 0 || w[1].size() != 6 || ( w.size() == 3 && w[2].size() != 6 ) )
                {
                    ++g_waterErrors;
                    continue;
                }
                MeasuredWater &m = out[static_cast<size_t>( id )];
                m.m_known = true;
                m.m_main = colour( w[1] );
                m.m_hasWet = w.size() == 3;
                m.m_wet = m.m_hasWet ? colour( w[2] ) : m.m_main;
            }
            return out;
        } );
    const size_t i = static_cast<size_t>( place );
    return i < all.size() && all[i].m_known ? &all[i] : nullptr;
}

/**
 * @brief How far into its wet season the water of a place is.
 * @param[in] d      the place
 * @param[in] c      its climate (nullptr: none known)
 * @param[in] phase  the time of year (0: 1 January)
 * @return -1 (the driest month of a place with a strong wet season) .. 1 (the wettest); 0 where the year is even
 *         or unknown. In the cold and the heights the rivers swell with the thaw, so the warm months count as wet; the
 *         rivers peak a few weeks after the rain
 */
float wetSwing( const BiomeDef &d, const PlaceClimate *c, float phase )
{
    if ( !c ) return 0.0f;
    float tMin = 1e9f, tMax = -1e9f, pMin = 1e9f, pMax = -1e9f;
    for ( int m = 0; m < 12; ++m )
    {
        tMin = std::min( tMin, c->m_t[m] );
        tMax = std::max( tMax, c->m_t[m] );
        pMin = std::min( pMin, c->m_p[m] );
        pMax = std::max( pMax, c->m_p[m] );
    }
    if ( d.m_climate == ClimateE::COLD || d.m_altitude > 1500.0f )
    {
        if ( tMax - tMin < 4.0f ) return 0.0f;
        return 0.8f * clampf( 2.0f * ( climateTemperature( *c, phase - 0.04f ) - tMin ) / ( tMax - tMin ) - 1.0f,
                              -1.0f, 1.0f );
    }
    const float contrast = clampf( 1.4f * ( pMax - pMin ) / ( pMax + pMin + 30.0f ), 0.0f, 1.0f );
    if ( pMax - pMin < 1.0f ) return 0.0f;
    return contrast * clampf( 2.0f * ( climatePrecipitation( *c, phase - 0.06f ) - pMin ) / ( pMax - pMin ) - 1.0f,
                              -1.0f, 1.0f );
}

/**
 * @brief How silty a place's rivers are, as the data says or as the climate and the height make them.
 * @param[in] d  the place
 * @return 0..1
 */
float siltOf( const BiomeDef &d )
{
    if ( d.m_silt >= 0.0f ) return d.m_silt;
    float s = 0.35f;
    switch ( d.m_climate )
    {
    case ClimateE::TROPICAL: s = 0.7f; break;
    case ClimateE::ARID: s = 0.5f; break;
    case ClimateE::COLD: s = 0.25f; break;
    default: break;
    }
    return s * ( 1.0f - 0.6f * smoothstepf( 600.0f, 1800.0f, d.m_altitude ) );
}

/**
 * @brief The inland water of a place whose data sets no colour, with the silt of the year's mean.
 * @param[in]  d      the place
 * @param[out] gloss  how mirror-like it is
 * @return the colour
 */
Color defaultInland( const BiomeDef &d, float &gloss )
{
    Color low = { 116, 112, 74, 255 };   // the olive-brown of a lowland river
    gloss = 0.92f;
    switch ( d.m_climate )
    {
    case ClimateE::TROPICAL: low = Color{ 112, 100, 68, 255 }; break;
    case ClimateE::ARID:
        low = Color{ 154, 176, 168, 255 };   // pale, milky
        gloss = 0.7f;
        break;
    case ClimateE::COLD: low = Color{ 90, 70, 48, 255 }; break;   // tea, from the tundra's peat
    default: break;
    }
    // A bog (a marsh's ponds) is tea-brown wherever it is cold or mild.
    if ( d.m_terrain.m_ponds > 0.2f && d.m_climate != ClimateE::ARID && d.m_climate != ClimateE::TROPICAL )
        low = lerpColor( low, Color{ 90, 70, 48, 255 }, 0.5f );
    const bool  ice = d.m_climate == ClimateE::COLD || d.m_altitude > 2200.0f;
    // Glacial milk (a milky turquoise, dark enough to read as water in the bright light of the heights), or clear green.
    const Color high = ice ? Color{ 42, 136, 150, 255 } : Color{ 62, 122, 104, 255 };
    const float t = smoothstepf( 250.0f, 1400.0f, d.m_altitude );
    if ( ice ) gloss = lerpf( gloss, 0.8f, t );
    return lerpColor( low, high, t );
}

}   // namespace

float waterPollutionOf( const BiomeDef &place )
{
    const float index = place.m_waterPollution >= 0.0f ? place.m_waterPollution : place.m_pollution;
    return clampf( ( index - 35.0f ) / 50.0f, 0.0f, 1.0f );
}

float flotsamOf( const BiomeDef &place )
{
    const float score = place.m_plastic >= 0.0f           ? place.m_plastic
                        : place.m_waterPollution >= 0.0f ? place.m_waterPollution
                                                         : place.m_pollution;
    return clampf( ( score - 35.0f ) / 50.0f, 0.0f, 1.0f );
}

WaterTone waterTone( BiomeE place, bool inland, float phase )
{
    const BiomeDef &d = biomeDef( place );
    if ( const MeasuredWater *m = measuredWater( place ) )
    {
        if ( !d.m_underwater && d.m_surface.m_waterGlow <= 0.0f )
        {
            const float wet =
                m->m_hasWet ? clampf( 0.5f + 0.5f * wetSwing( d, placeClimate( place ), phase ) / 0.6f, 0.0f, 1.0f )
                            : 0.0f;
            return WaterTone{ lerpColor( m->m_main, m->m_wet, wet ), d.m_surface.m_waterGloss };
        }
    }
    return waterToneOf( d, placeClimate( place ), inland, phase );
}

/** @brief The least gloss of dull inland water: just above the band (0.1 to 0.35) the world shader takes for a road. */
constexpr float WaterGlossFloor = 0.37f;

WaterTone waterToneOf( const BiomeDef &d, const PlaceClimate *c, bool inland, float phase )
{
    WaterTone t{ d.m_surface.m_water, d.m_surface.m_waterGloss };
    if ( d.m_underwater || d.m_surface.m_waterGlow > 0.0f ) return t;
    auto        grey = [&]( Color col, float amount )
    {
        const float l = 0.3f * col.r + 0.59f * col.g + 0.11f * col.b;
        const Color target = { static_cast<unsigned char>( std::min( 255.0f, l * 0.92f ) ),
                               static_cast<unsigned char>( std::min( 255.0f, l * 1.0f + 4.0f ) ),
                               static_cast<unsigned char>( std::min( 255.0f, l * 0.84f ) ), col.a };
        return scaleColor( lerpColor( col, target, 0.7f * amount ), 1.0f - 0.12f * amount );
    };
    if ( !inland )
    {
        // The sea: only a town's harbour takes a little of the country's index.
        if ( builtUp( d ) )
        {
            const float p = 0.2f * waterPollutionOf( d );
            t.m_color = grey( t.m_color, p );
        }
        return t;
    }
    const float         silt = siltOf( d );
    const Color         siltColour = { 130, 102, 64, 255 };
    // The colour at the year's mean silt: the data's own, else the default with the mean silt in it.
    Color mean = t.m_color;
    if ( !d.m_surface.m_waterSet )
    {
        mean = defaultInland( d, t.m_gloss );
        mean = lerpColor( mean, siltColour, 0.5f * silt );
    }
    // More silt than the mean in the wet months, less in the dry ones.
    const float delta = 0.7f * silt * wetSwing( d, c, phase );
    if ( delta > 0.0f )
    {
        t.m_color = lerpColor( mean, siltColour, clampf( 0.9f * delta, 0.0f, 0.8f ) );
        t.m_gloss *= 1.0f - 0.55f * clampf( 2.0f * delta, 0.0f, 1.0f );
    }
    else
    {
        t.m_color = lerpColor( mean, Color{ 64, 116, 120, 255 }, clampf( -0.8f * delta, 0.0f, 0.6f ) );
        t.m_gloss = std::min( 0.98f, t.m_gloss * ( 1.0f + 0.1f * clampf( -delta, 0.0f, 1.0f ) ) );
    }
    const float p = waterPollutionOf( d ) * d.m_taint;
    if ( p > 0.0f )
    {
        t.m_color = grey( t.m_color, p );
        t.m_gloss *= 1.0f - 0.4f * p;
    }
    // Dull water stays water: the shader takes a gloss of 0.1 to 0.35 for a road, which mirrors the sky when it is wet,
    // and a muddy river in the monsoon would turn into a pale mirror.
    if ( d.m_surface.m_waterGloss >= WaterGlossFloor ) t.m_gloss = std::max( t.m_gloss, WaterGlossFloor );
    return t;
}

WaterTone waterBesideRoad( BiomeE place, float phase )
{
    return waterTone( place, biomeDef( place ).m_fresh, phase );
}

float riverFlow( BiomeE place, float phase )
{
    const BiomeDef &d = biomeDef( place );
    if ( d.m_climate != ClimateE::ARID || d.m_fresh ) return 1.0f;
    const PlaceClimate *c = placeClimate( place );
    if ( !c ) return 1.0f;
    const float perennial = smoothstepf( 150.0f, 400.0f, c->m_rain );
    const float wet = smoothstepf( 6.0f, 30.0f, climatePrecipitation( *c, phase - 0.06f ) );
    return std::max( perennial, wet );
}

bool bridgeHasRiver( BiomeE place )
{
    const BiomeDef &d = biomeDef( place );
    return !d.m_underwater && d.m_bridge != BridgeE::CAUSEWAY &&
           !( d.m_terrain.m_waterLeft >= 0.5f && d.m_terrain.m_waterRight >= 0.5f );
}

int waterErrors()
{
    measuredWater( static_cast<BiomeE>( 0 ) );
    return g_waterErrors;
}

float smogAt( BiomeE place, float phase, float hour )
{
    const float base = smogOf( biomeDef( place ) );
    if ( base <= 0.0f ) return 0.0f;
    const PlaceSmog *profile = placeSmog( place );
    return profile ? clampf( base * smogFactor( *profile, phase, hour ), 0.0f, 1.0f ) : base;
}

Environment withSmog( Environment e, float smog )
{
    if ( smog <= 0.0f ) return e;
    // The colour of smog: a colour's own brightness, a little yellow and brown.
    auto dirty = []( Color c, float r, float g, float b )
    {
        const float l = 0.3f * c.r + 0.59f * c.g + 0.11f * c.b;
        return Color{ static_cast<unsigned char>( std::min( 255.0f, l * r ) ),
                      static_cast<unsigned char>( std::min( 255.0f, l * g ) ),
                      static_cast<unsigned char>( std::min( 255.0f, l * b ) ), c.a };
    };
    e.m_fogColor = lerpColor( e.m_fogColor, dirty( e.m_fogColor, 1.14f, 1.0f, 0.74f ), 0.85f * smog );
    e.m_fogDensity = std::max( e.m_fogDensity, std::min( e.m_fogDensity * ( 1.0f + 0.9f * smog ), 0.0042f ) );
    e.m_skyHorizon = lerpColor( e.m_skyHorizon, e.m_fogColor, 0.55f * smog );
    e.m_skyZenith = lerpColor( e.m_skyZenith, dirty( e.m_skyZenith, 1.06f, 1.0f, 0.86f ), 0.6f * smog );
    e.m_mountainFar = lerpColor( e.m_mountainFar, e.m_fogColor, 0.5f * smog );
    e.m_mountainNear = lerpColor( e.m_mountainNear, e.m_fogColor, 0.3f * smog );
    e.m_cloudColor = lerpColor( e.m_cloudColor, dirty( e.m_cloudColor, 1.04f, 1.0f, 0.88f ), 0.5f * smog );
    e.m_sunColor = lerpColor( e.m_sunColor, Color{ 255, 190, 130, 255 }, 0.35f * smog );
    e.m_sunIntensity *= 1.0f - 0.2f * smog;
    e.m_saturation *= 1.0f - 0.22f * smog;
    return e;
}

void applyRoadCustoms( std::vector<BiomeDef> &table )
{
    for ( BiomeDef &d : table )
    {
        const bool neon = d.m_surface.m_lineGlow > 0.0f;
        if ( !d.m_country || d.m_underwater || d.m_piste || neon )
        {
            d.m_gravel = std::max( 0.0f, d.m_gravel );
            continue;
        }
        const RoadCustoms &c = roadCustoms( d );
        const bool         town = builtUp( d );
        Surface           &sf = d.m_surface;
        d.m_laneWidth = c.m_width;
        d.m_lampTone = c.m_lamp;
        d.m_postStyle = c.m_post;
        if ( d.m_pollution < 0.0f ) d.m_pollution = c.m_pollution;
        if ( d.m_waterPollution < 0.0f ) d.m_waterPollution = c.m_waterPollution;
        if ( d.m_plastic < 0.0f ) d.m_plastic = c.m_plastic;
        if ( c.m_traffic > 0.0f ) d.m_traffic *= clampf( std::sqrt( c.m_traffic / 130.0f ), 0.75f, 1.5f );
        d.m_wear = d.m_unpaved ? 0.0f : clampf( ( 5.0f - c.m_quality ) / 2.8f, 0.0f, 1.0f );
        if ( d.m_gravel < 0.0f ) d.m_gravel = town || d.m_unpaved || broadRoad( d ) ? 0.0f : c.m_gravel;
        d.m_studs = c.m_studs && !d.m_unpaved;
        // Two carriageways: on asphalt, and where no pass, canyon or rock wall holds the road narrow.
        if ( c.m_road != RoadE::PLAIN && !d.m_unpaved && !d.m_cobbles && !d.m_hairpins && !hasRelief( d ) )
        {
            d.m_road = c.m_road;
            d.m_carriage = c.m_carriage;
            d.m_median = c.m_road == RoadE::MOTORWAY ? c.m_barrier : c.m_island;
            if ( c.m_road == RoadE::MOTORWAY )
            {
                d.m_soundWall = c.m_soundWall;
                d.m_soundShare = c.m_soundShare;
                d.m_overpass = c.m_overpass;
                d.m_overpassEvery = c.m_overpassEvery;
            }
        }
        // Concrete for some of the country's places, the same ones every time.
        const int lanes = std::max( 2, c.m_concreteLanes );
        if ( !d.m_unpaved && !d.m_cobbles && d.m_lanes >= lanes &&
             static_cast<float>( nameHash( d.m_name ) % 1000 ) < c.m_concrete * 1000.0f )
            pave( d );
        if ( d.m_kerbs || d.m_unpaved ) continue;
        // The edges: the painted or plain stone kerbs of a town, a paved shoulder, or the verge right after the line.
        if ( town )
        {
            sf.m_rumbleA = c.m_kerbs ? c.m_kerbA : Color{ 184, 180, 172, 255 };
            sf.m_rumbleB = c.m_kerbs ? c.m_kerbB : Color{ 200, 196, 188, 255 };
        }
        else if ( c.m_shoulders && d.m_wear < 0.6f )
        {
            const Color paved = d.m_concrete ? Color{ 92, 94, 100, 255 } : scaleColor( sf.m_road, 1.05f );
            sf.m_rumbleA = sf.m_rumbleB = paved;
        }
        else
        {
            sf.m_rumbleA = sf.m_shoulder;
            sf.m_rumbleB = scaleColor( sf.m_shoulder, 0.95f );
        }
    }
}

void applyRoadside( std::vector<BiomeDef> &table )
{
    const RoadsideMapT &all = roadsideData();
    for ( size_t i = 0; i < table.size(); ++i )
    {
        BiomeDef &d = table[i];
        if ( !d.m_country || d.m_underwater || d.m_piste ) continue;
        const auto it = all.find( biomeKeyAt( i ) );
        if ( it == all.end() ) continue;
        const PlaceRoadside &r = it->second;
        const bool           town = builtUp( d );
        // Street lamps: sodium where the sample says so; LEDs take the orange out of a country's estimate.
        if ( r.m_lamp == 1 )
            d.m_lampTone = LampSodium;
        else if ( r.m_lamp == 0 && d.m_lampTone == LampSodium )
            d.m_lampTone = LampWarm;
        // Poles of overhead lines on the country roads (not in towns, not along motorways).
        if ( r.m_pole > 0 && !town && d.m_lanes < 3 )
        {
            d.m_poleKind = r.m_pole;
            d.m_poleWires = r.m_cables;
        }
        // Guard rails along both sides where the sample maps them thickly (the country roads, not the towns).
        if ( r.m_rail && !town && d.m_lanes < 3 ) d.m_railLeft = d.m_railRight = true;
        // More gravel than the country's share where the place's main roads have it; concrete slabs where they have many.
        if ( r.m_unpaved > 0.0f && !town && !d.m_unpaved && d.m_lanes < 3 )
            d.m_gravel = std::max( d.m_gravel, std::min( 0.9f, r.m_unpaved ) );
        if ( r.m_concrete >= 0.2f && !d.m_unpaved && !d.m_cobbles && d.m_lanes >= 2 && d.m_surface.m_lineGlow <= 0.0f )
            pave( d );
    }
}

int roadsideErrors()
{
    int errors = ( roadsideData(), g_roadsideErrors );
    for ( const auto &[key, data] : roadsideData() )
        if ( biomeId( key ) < 0 ) ++errors;
    return errors;
}

float gravelAt( const Track &track, double s )
{
    if ( s < 0.0 ) return 0.0f;
    const int       stage = track.stageAt( s );
    const BiomeDef &d = biomeDef( track.stageBiome( stage ) );
    const double    local = s - track.stageStart( stage ), length = track.stageLength( stage );
    if ( d.m_gravel <= 0.0f || local < GravelFrom || local > length - GravelTo ) return 0.0f;
    if ( track.segment( static_cast<long>( s / SegmentLength ) ).m_flags & ( SEG_TUNNEL | SEG_BRIDGE | SEG_FORK ) )
        return 0.0f;
    if ( track.inForkZone( s, 60.0 ) || track.crossingAt( s ).m_type != CrossingE::NONE ) return 0.0f;
    // Stretches of gravel and of asphalt by turns, as many of gravel as the place has of it.
    const long blocks = static_cast<long>( ( length - GravelTo - GravelFrom ) / GravelBlock );
    auto       on = [&]( long b )
    {
        if ( b < 0 || b >= blocks ) return 0.0f;
        return hashFloat( track.seed() * 7907 + static_cast<uint64_t>( stage ) * 131, static_cast<uint64_t>( b ) ) <
                       d.m_gravel
                   ? 1.0f
                   : 0.0f;
    };
    const double u = local - GravelFrom;
    const long   b = static_cast<long>( u / GravelBlock );
    const double t = u - static_cast<double>( b ) * GravelBlock;
    if ( t < GravelRamp ) return lerpf( on( b - 1 ), on( b ), 0.5f + 0.5f * static_cast<float>( t / GravelRamp ) );
    if ( t > GravelBlock - GravelRamp )
        return lerpf( on( b ), on( b + 1 ),
                      0.5f * static_cast<float>( ( t - GravelBlock + GravelRamp ) / GravelRamp ) );
    return on( b );
}

bool potholeAt( const Track &track, long j, float &x, float &r )
{
    const Segment     &seg = track.segment( j );
    const BiomeDef    &d = biomeDef( static_cast<BiomeE>( seg.m_blend < 0.5f ? seg.m_biome : seg.m_biomeTo ) );
    constexpr uint16_t clear = SEG_TUNNEL | SEG_BRIDGE | SEG_FORK | SEG_CHECKPOINT | SEG_START | SEG_FINISH |
                               SEG_PUDDLE | SEG_ROADWORKS | SEG_JUMP;
    if ( d.m_wear < 0.25f || ( seg.m_flags & clear ) || seg.m_halfWidth < 1.5f ) return false;
    const uint64_t seed = track.seed();
    if ( hashFloat( seed * 6271 + 3, static_cast<uint64_t>( j ) ) >= 0.07f * ( d.m_wear - 0.2f ) ) return false;
    if ( gravelAt( track, static_cast<double>( j ) * SegmentLength ) > 0.0f ) return false;
    x = ( hashFloat( seed * 17 + 5, static_cast<uint64_t>( j ) ) * 2.0f - 1.0f ) * ( seg.m_halfWidth - 0.9f );
    if ( seg.m_median != MedianE::NONE && std::abs( x ) < seg.medianClear( 0.9f ) ) return false;
    r = 0.35f + 0.4f * hashFloat( seed * 31 + 7, static_cast<uint64_t>( j ) );
    return !( seg.m_wide > 0.0f && std::abs( x ) < seg.m_medianHalf + r );   // none in the strip between carriageways
}

}   // namespace sunstreak
