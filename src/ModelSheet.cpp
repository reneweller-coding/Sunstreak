/**
 * @file ModelSheet.cpp
 * @brief The model sheets: every car and a choice of people, up close.
 * @author Rene Weller
 */
#include "ModelSheet.h"

#include "PisteThings.h"
#include "Sled.h"

#include "Animals.h"
#include "Architecture.h"
#include "Biome.h"
#include "Data.h"
#include "Drives.h"
#include "Everyday.h"
#include "FieldWork.h"
#include "Life.h"
#include "MathUtil.h"
#include "Models.h"
#include "People.h"
#include "Riders.h"
#include "Rng.h"
#include "Rockers.h"
#include "Clubs.h"
#include "Flora.h"
#include "StreetBake.h"
#include "Trees.h"
#include "Vehicles.h"
#include "PlateDraw.h"
#include "VectorFont.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <set>
#include <string>
#include <vector>

namespace sunstreak
{

namespace
{

/** @brief One model on a sheet. */
struct Item
{
    std::function<void( MeshBuilder & )> m_build;         ///< builds it, facing +z
    float                                m_yaw = 0.65f;   ///< how it is turned
};

/**
 * @brief Puts the items in rows on a plain ground and places the camera to see them all.
 * @param[in] items  what to show, row by row from the back
 * @param[in] cols   how many in a row
 * @param[in] cw     the width of a place
 * @param[in] cd     the depth of a place
 * @return the sheet
 */
ModelSheet layout( const std::vector<Item> &items, int cols, float cw, float cd )
{
    ModelSheet  sheet;
    const int   rows = ( static_cast<int>( items.size() ) + cols - 1 ) / cols;
    const float W = static_cast<float>( cols ) * cw, D = static_cast<float>( rows ) * cd;
    sheet.m_mesh.quad( Vector3{ -W * 3, -0.005f, -D * 3 }, Vector3{ -W * 3, -0.005f, D * 3 },
                       Vector3{ W * 3, -0.005f, D * 3 }, Vector3{ W * 3, -0.005f, -D * 3 },
                       Color{ 150, 146, 136, 255 } );
    for ( size_t i = 0; i < items.size(); ++i )
    {
        MeshBuilder one;
        items[i].m_build( one );
        const int col = static_cast<int>( i ) % cols, row = static_cast<int>( i ) / cols;
        sheet.m_mesh.append( one,
                             Vector3{ ( static_cast<float>( col ) - 0.5f * static_cast<float>( cols - 1 ) ) * cw, 0.0f,
                                      ( static_cast<float>( row ) - 0.5f * static_cast<float>( rows - 1 ) ) * cd },
                             items[i].m_yaw, 1.0f );
    }
    const float dist = W * 1.3f, pitch = 0.42f;
    sheet.m_target = Vector3{ 0.0f, std::min( cw, cd ) * 0.12f, D * 0.04f };
    sheet.m_eye =
        Vector3{ 0.0f, sheet.m_target.y + std::sin( pitch ) * dist, sheet.m_target.z + std::cos( pitch ) * dist };
    return sheet;
}

/**
 * @brief A data shape of the services, rounded.
 * @param[out] mb      where it goes
 * @param[in]  prefix  the shape's name begins with this
 * @param[in]  skip    how many such shapes to pass over
 */
void service( MeshBuilder &mb, const std::string &prefix, int skip )
{
    for ( const DataShape &s : dataShapes() )
        if ( s.m_name.rfind( prefix, 0 ) == 0 && skip-- == 0 )
        {
            buildDataShape( mb, s, nullptr, true );
            return;
        }
}

/**
 * @brief A data shape's people with what stands within arm's length of them; of each repeated line only the first copy.
 * @param[in] s  the shape
 * @return the shape cut down to that, moved so that its first person stands at the origin
 */
DataShape aroundPerson( const DataShape &s )
{
    std::vector<Vector2> at;   // where its people are (x, z), those near the first
    for ( std::string_view line : s.m_lines )
    {
        const std::vector<std::string> w = splitLine( std::string( line ), ' ' );
        if ( w.front() != "person" || w.size() < 4 ) continue;
        const Vector2 p = { std::strtof( w[1].c_str(), nullptr ), std::strtof( w[3].c_str(), nullptr ) };
        if ( at.empty() || Vector2Distance( p, at.front() ) < 2.5f ) at.push_back( p );
    }
    DataShape cut = s;
    if ( at.empty() ) return cut;
    cut.m_lines = { "at " + std::to_string( -at.front().x ) + " 0 " + std::to_string( -at.front().y ) };
    for ( std::string_view line : s.m_lines )
    {
        const std::vector<std::string> w = splitLine( std::string( line ), ' ' );
        if ( w.size() < 5 || w.front() == "part" || w.front() == "at" || w.front() == "repeat" || w.front() == "ring" )
            continue;
        const float x = std::strtof( w[1].c_str(), nullptr ), y = std::strtof( w[2].c_str(), nullptr ),
                    z = std::strtof( w[3].c_str(), nullptr );
        bool near = false;
        for ( const Vector2 &p : at ) near = near || Vector2Distance( Vector2{ x, z }, p ) < 1.2f;
        bool big = false;   // roofs, walls and the like would hide the people
        if ( w.front() == "box" && w.size() >= 7 )
            for ( size_t i = 4; i < 7; ++i ) big = big || std::strtof( w[i].c_str(), nullptr ) > 1.1f;
        if ( w.front() == "person" ? near : near && !big && y < 2.0f ) cut.m_lines.push_back( line );
    }
    return cut;
}

/**
 * @brief A regional vehicle by its name.
 * @param[in] name  VehicleSpec::m_name
 * @return what builds the first of that name
 */
std::function<void( MeshBuilder & )> regional( const std::string &name )
{
    for ( bool second : { false, true } )
        for ( const VehicleSpec &v : regionalVehicles( second ) )
            if ( v.m_name == name ) return [build = v.m_build]( MeshBuilder &mb ) { build( mb, CarDetailE::NEAR ); };
    return []( MeshBuilder & ) {};
}

/**
 * @brief A look for a sheet.
 * @param[in] i      which
 * @param[in] fleet  its region
 * @return an ordinary look of that region
 */
Look lookOf( int i, FleetE fleet )
{
    LookContext ctx;
    ctx.m_fleet = fleet;
    return pickLook( ctx, hash64( static_cast<uint64_t>( i ) * 977 + 13 ) );
}

/**
 * @brief A person on a sheet.
 * @param[in] look    their look
 * @param[in] detail  how finely
 * @param[in] yaw     how they are turned
 * @return the item
 */
Item person( const Look &look, FigureDetailE detail = FigureDetailE::NEAR, float yaw = 0.45f )
{
    return { [look, detail]( MeshBuilder &mb ) { buildFigure( look, mb, detail ); }, yaw };
}

/**
 * @brief An animal on a sheet, scaled to fill its place.
 * @param[in] kind  its species
 * @param[in] pose  what it does
 * @return the item
 */
Item animal( const std::string &kind, AnimalPoseE pose )
{
    return { [kind, pose]( MeshBuilder &mb )
             {
                 AnimalSpec s;
                 s.m_kind = kind;
                 s.m_pose = pose;
                 MeshBuilder one;
                 buildAnimal( one, s, AnimalDetailE::NEAR );
                 Vector3 lo{}, hi{};
                 if ( !one.bounds( lo, hi ) ) return;
                 const float k = 3.1f / std::max( { hi.z - lo.z, hi.y - lo.y, ( hi.x - lo.x ) * 0.9f, 0.01f } );
                 const float up = pose == AnimalPoseE::FLY || lo.y < -0.05f * ( hi.y - lo.y ) ? -lo.y * k : 0.0f;
                 mb.append( one, Vector3{ 0.0f, up, -0.5f * ( lo.z + hi.z ) * k }, 0.0f, k );
             },
             1.15f };
}

/** @brief What the sheets animals1 on show, "species:pose", twenty a sheet after the first. */
const char *const SheetAnimals =
    "horse cow sheep dog elephant hen "
    "horse:graze zebra donkey:walk bull zebu:lie bison buffalo yak highland camel bactrian llama alpaca:graze "
    "giraffe deer stag:graze moose reindeer goat ram lion:lie tiger:run leopard cheetah:sit wolf husky:sit "
    "collie fox cat:sit tabby:lie hyena bear polarbear:walk panda:sit monkey:sit baboon gorilla kangaroo pig "
    "boar warthog:run hippo rhino beaver marmot:sit meerkat squirrel penguin lemur:sit otter rabbit okapi "
    "pronghorn ibex duck:swim goose swan:swim stork crane:graze flamingo heron pelican ostrich emu vulture "
    "eagle owl toucan peacock turkey eagle:fly stork:fly crocodile iguana turtle cobra seal sealion "
    "walrus fish shark whale orca dolphin manta squid octopus clownfish hammerhead narwhal mola "
    "seapenguin:swim wildebeest longhorn jaguar:lie anteater sloth:sit raccoon:sit tapir spidercrab";

/**
 * @brief A data shape on a sheet, shrunk or grown to its place.
 * @param[in] name  the shape's name
 * @return the item
 */
Item shapeItem( const std::string &name )
{
    return { [name]( MeshBuilder &mb )
             {
                 for ( const DataShape &shape : dataShapes() )
                 {
                     if ( shape.m_name != name ) continue;
                     MeshBuilder one;
                     buildDataShape( one, shape, nullptr, true );
                     Vector3 lo{}, hi{};
                     if ( !one.bounds( lo, hi ) ) return;
                     const float k = 4.2f / std::max( { hi.x - lo.x, hi.z - lo.z, ( hi.y - lo.y ) * 1.2f, 0.01f } );
                     mb.append( one, Vector3{ 0.0f, std::max( 0.0f, -lo.y * k ), 0.0f }, 0.0f, k );
                     return;
                 }
             },
             0.85f };
}

/**
 * @brief The animals that are put together elsewhere: a running dog of its two halves, hens and the birds of the sky.
 * @return the items
 */
std::vector<Item> ornaments()
{
    std::vector<Item> items;
    for ( const char *name : { "TOWN_MUSICIANS", "ROOSTER_TEEPEES", "PAINTED_HORN_BULLOCK_CART", "GAUCHO_RIDER",
                               "CAMEL_CARAVAN", "OXCART_PAINTED", "STORK_NEST_POLE", "GOAT_HERD" } )
        items.push_back( shapeItem( name ) );
    items.push_back( { []( MeshBuilder &mb )
                       {
                           AnimalSpec dog;
                           dog.m_kind = "dog";
                           dog.m_pose = AnimalPoseE::RUN;
                           dog.m_scale = 0.9f;
                           MeshBuilder both;
                           both.append( animalHalf( dog, true, 0.26f ), Vector3{ 0.0f, 0.0f, 0.26f }, 0.0f, 1.0f );
                           both.append( animalHalf( dog, false, -0.24f ), Vector3{ 0.0f, 0.0f, -0.24f }, 0.0f, 1.0f );
                           mb.append( both, Vector3{ 0.0f, 0.0f, 0.0f }, 0.0f, 2.6f );
                       },
                       1.3f } );
    items.push_back( { []( MeshBuilder &mb )
                       {
                           MeshBuilder hens;
                           for ( int i = 0; i < 3; ++i )
                           {
                               AnimalSpec hen;
                               hen.m_kind = i == 2 ? "rooster" : "hen";
                               hen.m_pose = i == 1 ? AnimalPoseE::GRAZE : AnimalPoseE::STAND;
                               hen.m_pos = { static_cast<float>( i - 1 ) * 0.55f, 0.0f, i == 1 ? 0.3f : 0.0f };
                               hen.m_yaw = 1.2f;
                               buildAnimal( hens, hen, AnimalDetailE::NEAR );
                           }
                           mb.append( hens, Vector3{ 0.0f, 0.0f, 0.0f }, 0.0f, 2.8f );
                       },
                       0.3f } );
    items.push_back( { []( MeshBuilder &mb )
                       {
                           const BirdQuadT quad = [&]( Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color col )
                           {
                               mb.quad( a, b, c, d, col );
                               mb.quad( a, d, c, b, col );
                           };
                           birdShape( { -0.9f, 1.4f, 0.0f }, { 0, 0, 1 }, { 1, 0, 0 }, 1.1f, 1.0f, 0.5f, false, 0.0f,
                                      Color{ 120, 110, 100, 255 }, quad );
                           skyBird( { 1.2f, 2.2f, 0.0f }, { 0, 0, 1 }, { 1, 0, 0 }, 0.6f, 1.2f, 0.4f, Color{ 60, 56, 52, 255 },
                                    quad );
                           birdShape( { 0.3f, 0.4f, 0.8f }, { 0, 0, 1 }, { 1, 0, 0 }, 1.0f, 1.0f, 0.0f, true, 0.0f,
                                      Color{ 110, 120, 140, 255 }, quad );
                           birdShape( { -0.9f, 0.7f, -0.2f }, { 0, 0, 1 }, { 1, 0, 0 }, 1.0f, 1.3f, 0.35f, false, 0.0f,
                                      Color{ 225, 225, 220, 255 }, quad, BirdWingE::POINTED );
                           birdShape( { 1.2f, 1.2f, 0.3f }, { 0, 0, 1 }, { 1, 0, 0 }, 1.0f, 1.3f, -0.3f, false, 0.0f,
                                      Color{ 40, 40, 46, 255 }, quad, BirdWingE::FINGERED );
                       },
                       0.6f } );
    for ( const char *name : { "SHARK", "KING_CRAB", "MANTA" } ) items.push_back( shapeItem( name ) );
    return items;
}

}   // namespace

/** @brief One plate of the plate sheet. */
struct SheetPlate
{
    Plate       m_plate;          ///< what it says
    bool        m_rear = true;    ///< which end
    std::string m_label;          ///< what is written under it
};

/**
 * @brief The plates of the sheet: every country's private car, then every line that is for a state, a place or a kind
 *        of vehicle, or whose front differs.
 * @return them
 */
std::vector<SheetPlate> sheetPlates()
{
    constexpr int           Year = 2026;
    std::vector<SheetPlate> out;
    for ( int i = 0; i < countryTableSize(); ++i )
    {
        const char *country = countryAt( i ).m_name;
        out.push_back( { plateFor( plateContextOf( country ), PlateKindE::CAR, 7u + static_cast<uint64_t>( i ) * 101u, Year ),
                         true, country } );
    }
    static const char *const kinds[] = { "", "TRUCK", "TAXI", "BUS", "KEI", "ELECTRIC", "TWO-WHEELER" };
    for ( int s = 0; s < plateStyleCount(); ++s )
    {
        const PlateStyle &style = plateStyle( s );
        PlateContext      where;
        std::string       label, region;
        const WhereList   &in = style.m_where.m_where.m_in;
        if ( !in.m_regions.empty() )
        {
            where = plateContextOf( countryAt( regionCountry( in.m_regions[0] ) ).m_name );
            region = regionName( in.m_regions[0] );
            label = region;
        }
        else if ( !in.m_countries.empty() )
        {
            where = plateContextOf( countryAt( in.m_countries[0] ).m_name );
            label = where.m_country;
        }
        else
            continue;
        where.m_region = region.empty() ? nullptr : region.c_str();
        where.m_is = countryPlace( where.m_country, where.m_region );
        PlateKindE kind = PlateKindE::CAR;
        for ( int k = 1; k < static_cast<int>( PlateKindE::COUNT ); ++k )
            if ( style.m_kinds & ( 1u << static_cast<unsigned>( k ) ) )
            {
                kind = static_cast<PlateKindE>( k );
                label += std::string( " " ) + kinds[k];
                break;
            }
        const Plate p = plateOfStyle( s, where, kind, 11u + static_cast<uint64_t>( s ) * 131u, Year );
        const bool  twoSided = ColorToInt( style.m_face ) != ColorToInt( style.m_rear );
        if ( kind != PlateKindE::CAR || !region.empty() || twoSided ) out.push_back( { p, true, label } );
        if ( twoSided ) out.push_back( { p, false, label + " FRONT" } );
    }
    return out;
}

/**
 * @brief One page of the plate sheet: plates upright in rows before a wall, each with its country under it.
 * @param[in] page  from 1
 * @return the sheet
 */
ModelSheet plateSheet( int page )
{
    constexpr int   Cols = 5, Rows = 8;
    constexpr float CellW = 0.74f, CellH = 0.33f, Floor = 1.0f;
    ModelSheet      sheet;
    const std::vector<SheetPlate> all = sheetPlates();
    const float                   W = Cols * CellW, H = Rows * CellH;
    sheet.m_mesh.quad( Vector3{ -W * 2, 0.0f, -0.06f }, Vector3{ W * 2, 0.0f, -0.06f }, Vector3{ W * 2, H + 3.0f, -0.06f },
                       Vector3{ -W * 2, H + 3.0f, -0.06f }, Color{ 34, 40, 52, 255 }, Mat{ 0.1f, 0.0f } );
    const size_t from = static_cast<size_t>( std::max( 1, page ) - 1 ) * Cols * Rows;
    for ( size_t i = from; i < all.size() && i < from + Cols * Rows; ++i )
    {
        const int   col = static_cast<int>( i - from ) % Cols, row = static_cast<int>( i - from ) / Cols;
        const float x = ( static_cast<float>( col ) - 0.5f * ( Cols - 1 ) ) * CellW;
        const float y = Floor + ( static_cast<float>( Rows - 1 - row ) + 0.5f ) * CellH;
        MeshBuilder one;
        buildPlate( one, all[i].m_plate, all[i].m_rear, 0.3f );
        sheet.m_mesh.append( one, Vector3{ x, y + 0.025f, 0.0f }, PI, 1.0f );
        std::vector<std::pair<Vector2, Vector2>> lines;
        const float width = textStrokes( all[i].m_label, lines );
        const float cap = std::min( 0.03f, CellW * 0.95f / std::max( 0.1f, width ) ), t = cap * 0.14f;
        const float x0 = x - width * cap * 0.5f, y0 = y - CellH * 0.5f + 0.012f;
        for ( const auto &[a, b] : lines )
        {
            const Vector2 p = { x0 + a.x * cap, y0 + a.y * cap }, q = { x0 + b.x * cap, y0 + b.y * cap };
            float         dx = q.x - p.x, dy = q.y - p.y;
            const float   len = std::sqrt( dx * dx + dy * dy );
            if ( len <= 0.0f ) continue;
            const float nx = -dy / len * t * 0.5f, ny = dx / len * t * 0.5f;
            sheet.m_mesh.quad( Vector3{ p.x - nx, p.y - ny, 0.0f }, Vector3{ q.x - nx, q.y - ny, 0.0f },
                               Vector3{ q.x + nx, q.y + ny, 0.0f }, Vector3{ p.x + nx, p.y + ny, 0.0f },
                               Color{ 220, 220, 220, 255 }, Mat{ 0.3f, 0.0f } );
        }
    }
    sheet.m_fovY = 18.0f;
    const float dist = H * 0.52f / std::tan( sheet.m_fovY * 0.5f * PI / 180.0f );
    sheet.m_target = Vector3{ 0.0f, Floor + H * 0.5f, 0.0f };
    sheet.m_eye = Vector3{ 0.0f, Floor + H * 0.5f, dist };
    return sheet;
}

ModelSheet buildModelSheet( const std::string &name )
{
    if ( name.rfind( "shapes:", 0 ) == 0 )
    {   // Data shapes by name, large (the souvenirs): shapes:A,B,...; their fronts (+x) half towards the eye.
        std::vector<Item> some;
        for ( const std::string &one : splitLine( name.substr( 7 ), ',' ) )
            some.push_back( { [one]( MeshBuilder &mb )
                              {
                                  for ( const DataShape &d : dataShapes() )
                                      if ( d.m_name == one ) buildDataShape( mb, d, nullptr, vehicleShape( d ) );
                              },
                              -1.1f + PI } );
        const int cols = std::min( 4, static_cast<int>( some.size() ) );
        return layout( some, std::max( 1, cols ), 1.5f, 1.6f );
    }
    if ( name.rfind( "plates", 0 ) == 0 ) return plateSheet( std::atoi( name.c_str() + 6 ) );
    std::vector<Item> items;
    const Color       reds[4] = {
        { 200, 30, 36, 255 }, { 240, 180, 30, 255 }, { 40, 110, 190, 255 }, { 225, 228, 232, 255 }
    };
    if ( name == "cars" )
    {
        const int decals[4] = { 1, 3, 0, 5 };
        for ( int row = 0; row < 3; ++row )
            for ( int car = 0; car < 4; ++car )
            {
                const Color paint = reds[car];
                Dress       dress;
                dress.m_decal = row == 0 ? decals[car] : 0;
                dress.m_decalColor = Color{ 30, 30, 34, 255 };
                if ( car == 2 ) dress.m_decalColor = Color{ 240, 240, 240, 255 };
                const CarDetailE d = row == 2 ? CarDetailE::FAR : CarDetailE::PLAYER;
                items.push_back( { [car, paint, dress, d]( MeshBuilder &mb )
                                   { buildCar( mb, playerShape( car ), paint, d, dress ); },
                                   row == 1 ? PI + 0.7f : 0.75f } );
            }
        return layout( items, 4, 5.6f, 5.6f );
    }
    auto everyday = [&]( const CarShape &s, Color c, float yaw )
    { items.push_back( { [s, c]( MeshBuilder &mb ) { buildCar( mb, s, c ); }, yaw } ); };
    auto add = [&]( const std::string &n, float yaw = 0.75f ) { items.push_back( { regional( n ), yaw } ); };
    auto law = [&]( const std::string &prefix, int skip )
    { items.push_back( { [prefix, skip]( MeshBuilder &mb ) { service( mb, prefix, skip ); }, 0.75f } ); };
    if ( name == "traffic1" )
    {
        everyday( hatchShape(), reds[2], 0.75f );
        everyday( saloonShape(), Color{ 120, 30, 34, 255 }, 0.75f );
        everyday( vanShape(), reds[3], 0.75f );
        add( "yellow cab" );
        add( "black cab" );
        add( "beetle" );
        add( "eastern saloon" );
        add( "land cruiser" );
        add( "camper van" );
        add( "minibus" );
        add( "pickup" );
        law( "POLICE_CAR", 0 );
        return layout( items, 4, 5.8f, 5.6f );
    }
    if ( name == "police" )
    {
        for ( const char *n : { "POLICE_CAR_USA", "POLICE_CAR_GERMANY", "POLICE_CAR_UK", "POLICE_CAR_JAPAN",
                                "POLICE_CAR_FRANCE", "POLICE_CAR_BRAZIL", "NYC_YELLOW_CAB", "LONDON_BLACK_CAB",
                                "AMBULANCE_USA", "FIRE_ENGINE_USA", "SCHOOL_BUS", "TRABANT_PARKED" } )
            law( n, 0 );
        return layout( items, 4, 7.5f, 8.5f );
    }
    if ( name == "scooters" )
    {
        const Color paints[3] = { { 220, 40, 40, 255 }, { 240, 240, 236, 255 }, { 50, 120, 200, 255 } };
        for ( int row = 0; row < 3; ++row )
            for ( int v = 0; v < 3; ++v )
            {   // Near with its rider, far with its rider, near without.
                const CarDetailE d = row == 1 ? CarDetailE::FAR : CarDetailE::NEAR;
                items.push_back( { [v, row, d, c = paints[v]]( MeshBuilder &mb )
                                   { buildScooter( mb, c, d, row == 2 ? -1 : v ); },
                                   v == 2 ? PI * 0.5f : 0.8f } );
            }
        return layout( items, 3, 2.3f, 2.5f );
    }
    if ( name == "rockers" || name == "rockers-back" || name == "rockers-front" || name == "patches" )
    {   // The rockers: eight club members on their machines from behind or from the front; standing ones, plain and in
        // their clubs' waistcoats; every club's patch.
        const int n = std::max( 1, static_cast<int>( clubs().size() ) );
        if ( name == "patches" )
        {
            for ( int c = 0; c < n; ++c )
                items.push_back( { [c]( MeshBuilder &mb )
                                   { buildClubMember( rockerLook( FleetE::EUROPE, 7 ), c, mb, FigureDetailE::NEAR ); },
                                   PI } );
            return layout( items, std::min( n, 9 ), 0.8f, 1.6f );
        }
        if ( name == "rockers" )
        {
            for ( int i = 0; i < 16; ++i )
                items.push_back( { [i, n]( MeshBuilder &mb )
                                   {
                                       const Look look = rockerLook( FleetE::NORTH_AMERICA, static_cast<uint64_t>( i ) + 3 );
                                       if ( i < 12 )
                                           buildFigure( look, mb );
                                       else
                                           buildClubMember( look, i % n, mb, i == 15 ? FigureDetailE::FAR : FigureDetailE::NEAR );
                                   },
                                   i % 8 < 4 ? 0.15f : 0.7f } );
            return layout( items, 8, 0.8f, 1.8f );
        }
        for ( int i = 0; i < ClubVariants; ++i )
        {
            const Ride ride = makeClubRide( ( i * 5 + 1 ) % n, i % 2 ? FleetE::EUROPE : FleetE::NORTH_AMERICA, i );
            items.push_back( { [ride, i]( MeshBuilder &mb )
                               {
                                   Ride two = ride;
                                   two.m_greets = i == 4 || i == 7;
                                   two.m_fist = i == 5;
                                   buildRide( mb, two, CarDetailE::NEAR, true );
                               },
                               name == "rockers-back" ? PI + 0.12f : 0.4f } );
        }
        return layout( items, 4, 1.5f, 3.0f );
    }
    if ( name == "riders" )
    {   // The everyday two-wheelers: each kind with riders of four parts of the world, then without and from afar.
        const std::pair<TwoE, FleetE> rows[] = { { TwoE::SCOOTER, FleetE::SOUTHEAST_ASIA },
                                                 { TwoE::MOTO, FleetE::AFRICA },
                                                 { TwoE::TOURER, FleetE::EUROPE },
                                                 { TwoE::ELECTRIC, FleetE::EAST_ASIA } };
        for ( const auto &[kind, fleet] : rows )
            for ( int k = 0; k < 6; ++k )
            {
                const Ride ride = makeRide( kind, fleet, k < RideVariants ? k : 0 );
                items.push_back( { [ride, k]( MeshBuilder &mb )
                                   { buildRide( mb, ride, k == 5 ? CarDetailE::FAR : CarDetailE::NEAR, k != 4 ); },
                                   k == 3 || k == 4 ? PI * 0.5f : 0.8f } );
            }
        return layout( items, 6, 2.5f, 2.6f );
    }
    if ( name == "bikes" )
    {   // The motorcycles: alone as the player's, put together from their pieces; ridden near, from the side and
        // from behind; and from afar.
        const std::pair<TwoE, FleetE> bikes[] = {
            { TwoE::CHOPPER, FleetE::NORTH_AMERICA }, { TwoE::ENDURO, FleetE::EUROPE }, { TwoE::NAKED, FleetE::EUROPE },
            { TwoE::SPORT, FleetE::EAST_ASIA },       { TwoE::ADVENTURE, FleetE::EUROPE },
            { TwoE::SUPERMOTO, FleetE::EUROPE },      { TwoE::LIGHT, FleetE::LATIN },
            { TwoE::LONGFORK, FleetE::NORTH_AMERICA }, { TwoE::BOBBER, FleetE::EUROPE },
            { TwoE::BAGGER, FleetE::NORTH_AMERICA } };
        for ( int row = 0; row < 4; ++row )
            for ( const auto &[kind, fleet] : bikes )
            {
                const Ride ride = makeRide( kind, fleet, row == 2 ? 3 : 1 );
                items.push_back( { [ride, row]( MeshBuilder &mb )
                                   {
                                       if ( row > 0 )
                                       {
                                           buildRide( mb, ride, row == 3 ? CarDetailE::FAR : CarDetailE::NEAR, true );
                                           return;
                                       }
                                       RideParts parts;
                                       buildRideParts( parts, ride, CarDetailE::PLAYER );
                                       mb.append( parts.m_frame, Vector3{ 0.0f, 0.0f, 0.0f }, 0.0f, 1.0f );
                                       mb.append( parts.m_front, Vector3{ 0.0f, 0.0f, 0.0f }, 0.0f, 1.0f );
                                       for ( int i = 0; i < 2; ++i )
                                           mb.append( parts.m_wheel[i], parts.m_axle[i], 0.0f, 1.0f );
                                   },
                                   row == 2 ? PI + 0.35f : row == 1 ? PI * 0.5f : 0.75f } );
            }
        return layout( items, 10, 2.5f, 3.0f );
    }
    if ( name == "sled" )
    {   // The snowmobile in three paints (three designs): from behind, from the side, from ahead, at a slant; and the
        // plane that flies there.
        const int   paints[] = { 0, 4, 9 };
        const float turns[] = { PI, PI * 0.5f, 0.0f, PI * 0.78f };
        for ( const int paint : paints )
            for ( int k = 0; k < 4; ++k )
                items.push_back( { [paint]( MeshBuilder &mb ) { buildSled( mb, paint, true, CarDetailE::PLAYER ); }, turns[k] } );
        return layout( items, 4, 3.6f, 3.6f );
    }
    if ( name == "skiplane" )
    {
        for ( const float turn : { 0.0f, PI * 0.5f, PI * 0.8f, PI * 1.25f } )
            items.push_back( { []( MeshBuilder &mb ) { buildSkiPlane( mb, 0.5f ); }, turn } );
        return layout( items, 2, 18.0f, 18.0f );
    }
    if ( name == "choppers" )
    {   // The four V-twins of the long road, close up: from the side, from behind, from ahead and ridden.
        const TwoE kinds[] = { TwoE::CHOPPER, TwoE::LONGFORK, TwoE::BOBBER, TwoE::BAGGER };
        const float turns[] = { PI * 0.5f, PI + 0.35f, 0.6f, PI * 0.75f };
        for ( int row = 0; row < 4; ++row )
            for ( int k = 0; k < 4; ++k )
            {
                const Ride ride = makeRide( kinds[k], FleetE::NORTH_AMERICA, k == 0 ? 1 : k );
                items.push_back( { [ride, row]( MeshBuilder &mb ) { buildRide( mb, ride, CarDetailE::PLAYER, row == 3 ); },
                                   turns[row] } );
            }
        return layout( items, 4, 2.7f, 2.6f );
    }
    // Data shapes beside the road, shrunk to their places: roadside1..N (vehicles of the new words), boats1..N, trains.
    if ( name.rfind( "roadside", 0 ) == 0 || name.rfind( "boats", 0 ) == 0 || name == "trains" )
    {
        const bool trains = name == "trains", boats = name.rfind( "boats", 0 ) == 0;
        const int  page = trains ? 0 : std::max( 0, std::atoi( name.c_str() + ( boats ? 5 : 8 ) ) - 1 );
        const int  per = trains ? 48 : 30;
        int        seen = 0;
        for ( const DataShape &shape : dataShapes() )
        {
            auto has = [&]( const char *word )
            {
                for ( std::string_view line : shape.m_lines )
                    if ( line.rfind( word, 0 ) == 0 ) return true;
                return false;
            };
            const bool train = shape.m_name.rfind( "TRAIN", 0 ) == 0 || shape.m_name.find( "_TRAIN" ) != std::string::npos ||
                               shape.m_name.find( "TRAM" ) != std::string::npos;
            const bool boat = has( "hull " );
            const bool road = has( "car " ) || has( "busbody " ) || has( "bonnet " ) || has( "scooter " ) ||
                              has( "motorbike " ) || has( "bicycle " ) || has( "wheel " );
            if ( trains ? !train : boats ? !boat : train || boat || !road ) continue;
            if ( seen++ < page * per || static_cast<int>( items.size() ) >= per ) continue;
            items.push_back( { [&shape]( MeshBuilder &mb )
                               {
                                   MeshBuilder one;
                                   buildDataShape( one, shape, nullptr, true );
                                   float ext = 1.0f;
                                   const std::vector<float> &at = one.positions();
                                   for ( size_t i = 0; i + 2 < at.size(); i += 3 )
                                       ext = std::max( { ext, std::abs( at[i] ) * 2.0f, std::abs( at[i + 2] ) * 2.0f,
                                                         at[i + 1] * 2.0f } );
                                   mb.append( one, Vector3{ 0, 0, 0 }, 0.0f, std::min( 1.6f, 7.4f / ext ) );
                               },
                               trains ? 1.1f : 0.85f } );
        }
        return layout( items, trains ? 6 : 6, 7.8f, trains ? 6.0f : 7.6f );
    }
    if ( name == "bodies" )
    {   // Every everyday body from ahead and from behind, in paints of data/traffic.txt.
        const auto &paints = everydayData().m_paints;
        for ( int k = 0; k < static_cast<int>( BodyE::COUNT ) * 2; ++k )
            items.push_back( { [k, &paints]( MeshBuilder &mb )
                               {
                                   MeshBuilder built;
                                   buildEveryday( built, static_cast<BodyE>( k / 2 ), CarDetailE::NEAR );
                                   const EverydayPaint &p = paints[static_cast<size_t>( k * 7 / 2 ) % paints.size()];
                                   const Color          keys[3] = { p.m_body, p.m_roof, p.m_body };
                                   mb.append( built, Vector3{ 0, 0, 0 }, 0.0f, 1.0f, 1.0f, keys );
                               },
                               k % 2 ? 0.75f : 2.45f } );
        return layout( items, 6, 6.6f, 7.0f );
    }
    if ( name == "bikes" )
    {   // The two-wheelers as they drive.
        for ( const SignatureShape &sig : signatureShapes() )
            if ( sig.m_twoWheeler )
                items.push_back( { [&sig]( MeshBuilder &mb )
                                   {
                                       const DrivenShape d = buildDriven(
                                           dataShapes()[static_cast<size_t>( sig.m_shape )], sig, 0, false, false );
                                       mb.append( d.m_mesh, Vector3{ 0, 0, 0 }, 0.0f, 1.0f );
                                   },
                                   1.15f } );
        return layout( items, 5, 3.0f, 3.2f );
    }
    if ( name.rfind( "lorries", 0 ) == 0 )
    {   // lorries1, lorries2: the lorries of data/landmarks/94-lorries.txt, fifteen a sheet; lorries3: the older shapes
        // that are lorries too, then the town buses and taxis of that file.
        const auto                         &all = signatureShapes();
        std::vector<const SignatureShape *> shown, rest;
        for ( const SignatureShape &sig : all )
        {
            const std::string &n = dataShapes()[static_cast<size_t>( sig.m_shape )].m_name;
            if ( n.rfind( "LORRY_", 0 ) == 0 )
                shown.push_back( &sig );
            else if ( sig.m_lorry || n.rfind( "TOWNBUS_", 0 ) == 0 || n.rfind( "ROOFTAXI_", 0 ) == 0 )
                rest.push_back( &sig );
        }
        const int  page = std::atoi( name.c_str() + 7 );
        const bool last = page >= 3;
        if ( last ) shown = rest;
        const size_t first = last ? 0 : static_cast<size_t>( std::max( 0, page - 1 ) ) * 15;
        for ( size_t k = first; k < shown.size() && k < first + ( last ? 20 : 15 ); ++k )
        {
            const SignatureShape &sig = *shown[k];
            items.push_back( { [&sig]( MeshBuilder &mb )
                               {
                                   const DrivenShape d = buildDriven(
                                       dataShapes()[static_cast<size_t>( sig.m_shape )], sig, 0, false, false );
                                   mb.append( d.m_mesh, Vector3{ 0, 0, 0 }, 0.0f,
                                              std::min( 1.0f, 10.5f / d.m_length ) );
                               },
                               k % 2 ? 0.8f : 2.35f } );
        }
        return layout( items, last ? 5 : 4, 9.0f, 9.0f );
    }
    if ( name.rfind( "drives", 0 ) == 0 )
    {
        // drives1, drives2 ...: the data shapes that drive, up close as they do, twenty a sheet; those with a shape of
        // their own first.
        const auto         &all = signatureShapes();
        std::vector<size_t> order;
        for ( bool own : { true, false } )
            for ( size_t i = 0; i < all.size(); ++i )
                if ( ( dataShapes()[static_cast<size_t>( all[i].m_shape )].m_name.rfind( "DRIVE_", 0 ) == 0 ) == own )
                    order.push_back( i );
        const size_t first = static_cast<size_t>( std::max( 0, std::atoi( name.c_str() + 6 ) - 1 ) ) * 20;
        for ( size_t k = first; k < order.size() && k < first + 20; ++k )
        {
            const SignatureShape &sig = all[order[k]];
            items.push_back( { [&sig]( MeshBuilder &mb )
                               {
                                   const DrivenShape d = buildDriven(
                                       dataShapes()[static_cast<size_t>( sig.m_shape )], sig, 0, false, false );
                                   mb.append( d.m_mesh, Vector3{ 0, 0, 0 }, 0.0f,
                                              std::min( 1.0f, 7.0f / d.m_length ) );
                               },
                               k % 2 ? 0.75f : 2.45f } );
        }
        return layout( items, 5, 6.6f, 7.4f );
    }
    if ( name == "machines" || name == "machinesfar" )
    {   // Every form of tractor, then every other machine, each in a paint of its own; "far": the light models.
        const bool  far = name == "machinesfar";
        const Color paints[5] = { { 96, 122, 78, 255 }, { 154, 74, 60, 255 }, { 78, 108, 138, 255 }, { 196, 162, 88, 255 },
                                  { 53, 117, 122, 255 } };
        auto        one = [&]( MachineE m, ImplementE i, TractorE form = TractorE::LARGE )
        {
            const Color paint = paints[items.size() % 5];
            items.push_back( { [m, i, form, paint, far]( MeshBuilder &mb )
                               { buildMachine( mb, m, i, paint, far, form, "ROMANIA" ); },
                               0.95f } );
        };
        for ( int f = 0; f < static_cast<int>( TractorE::COUNT ); ++f )
            one( MachineE::TRACTOR, ImplementE::NONE, static_cast<TractorE>( f ) );
        for ( int m = static_cast<int>( MachineE::COMBINE ); m < static_cast<int>( MachineE::COUNT ); ++m )
            one( static_cast<MachineE>( m ), ImplementE::NONE );
        one( MachineE::TRACTOR, ImplementE::STRAW, TractorE::CANOPY );
        one( MachineE::TRACTOR, ImplementE::CANE_TRAIN );
        one( MachineE::TRACTOR, ImplementE::GRAIN, TractorE::PRAIRIE );
        one( MachineE::TRACTOR, ImplementE::TUBS, TractorE::NARROW );
        return layout( items, 9, 8.0f, 9.0f );
    }
    if ( name == "farm" )
    {
        for ( const char *shape : { "HOP_POLES_BARE", "OAST_HOUSE", "PLASTIC_SHEDS", "FOIL_TUNNELS",
                                    "GLASS_ROWS", "VINYL_GREENHOUSES", "GREY_SILOS_FARM", "RED_BARN", "STILT_GRANARY",
                                    "HAY_STOOKS", "HAY_RACKS", "FRUIT_CRATES", "HONESTY_STALL", "IRRIGATION_CANAL",
                                    "BIRD_NET", "SCARECROW", "BEEHIVE_BOXES", "MILK_CHURN_STAND", "CENTER_PIVOT" } )
            items.push_back( { [shape]( MeshBuilder &mb )
                               {
                                   for ( const DataShape &s : dataShapes() )
                                   {
                                       if ( s.m_name != shape ) continue;
                                       MeshBuilder one;
                                       buildDataShape( one, s );
                                       Vector3 lo{}, hi{};
                                       if ( !one.bounds( lo, hi ) ) return;
                                       const float k = std::min( { 1.5f, 8.0f / std::max( hi.x - lo.x, hi.z - lo.z ),
                                                                   7.0f / hi.y } );
                                       mb.append( one, Vector3{ -0.5f * ( lo.x + hi.x ) * k, 0.0f, -0.5f * ( lo.z + hi.z ) * k },
                                                  0.0f, k );
                                   }
                               },
                               0.9f } );
        return layout( items, 5, 9.0f, 9.0f );
    }
    if ( name == "traffic2" )
    {
        add( "tuk-tuk" );
        add( "jeepney" );
        add( "kei truck" );
        add( "tractor" );
        law( "AMBULANCE", 0 );
        law( "POLICE_CAR", 3 );
        add( "tuk-tuk", PI + 0.7f );
        add( "pickup", PI + 0.7f );
        everyday( hatchShape(), reds[1], PI + 0.7f );
        everyday( saloonShape(), reds[2], PI + 0.7f );
        everyday( vanShape(), reds[0], PI + 0.7f );
        add( "beetle", PI + 0.7f );
        return layout( items, 4, 5.8f, 5.6f );
    }
    if ( name.rfind( "one:", 0 ) == 0 )
    {   // one:NAME,NAME ... (underscores for spaces): vehicles of the regions side by side, large.
        for ( std::string one : splitLine( name.substr( 4 ), ',' ) )
        {
            std::replace( one.begin(), one.end(), '_', ' ' );
            add( one, 0.95f );
        }
        return layout( items, std::max( 1, static_cast<int>( items.size() ) ), 9.0f, 9.0f );
    }
    if ( name == "trucks" )
    {
        items.push_back(
            { []( MeshBuilder &mb )
              { buildSemi( mb, Color{ 34, 70, 120, 255 }, Color{ 220, 170, 40, 255 }, CarDetailE::NEAR ); }, 0.95f } );
        add( "school bus", 0.95f );
        add( "chicken bus", 0.95f );
        law( "FIRE_ENGINE", 0 );
        add( "long-nose rig", 0.95f );
        add( "double-decker", 0.95f );
        add( "decorated truck", 0.95f );
        add( "road train", 1.45f );
        return layout( items, 4, 11.5f, 14.0f );
    }
    if ( name.rfind( "crowd:", 0 ) == 0 )
    {   // crowd:COUNTRY,COUNTRY ... (underscores for spaces; a place's ID stands for that place): a row of people for each,
        // nine passers-by, then those in traditional dress (up to three different ones), a school child and a farmer.
        const int cols = 14;
        for ( std::string country : splitLine( name.substr( 6 ), ',' ) )
        {
            LookContext ctx;
            if ( const int id = biomeId( country ); id >= 0 )
            {
                const BiomeDef &place = biomeDef( static_cast<BiomeE>( id ) );
                ctx.m_country = place.m_country;
                ctx.m_region = place.m_region;
                ctx.m_place = id;
            }
            else
            {
                std::replace( country.begin(), country.end(), '_', ' ' );
                ctx.m_country = country.c_str();
            }
            ctx.m_fleet = countryInfo( ctx.m_country ).m_fleet;
            std::vector<Look> row, dressed;
            std::set<int>     seen;
            for ( uint64_t i = 1; i < 4000 && dressed.size() < 3; ++i )
            {
                const Look l = pickLook( ctx, hash64( i ) );
                if ( l.m_traditional && seen.insert( l.m_outfit ).second ) dressed.push_back( l );
            }
            for ( uint64_t i = 1; row.size() + dressed.size() < cols - 2; ++i )
            {
                const Look l = pickLook( ctx, hash64( i * 977 ) );
                if ( !l.m_traditional || i > 400 ) row.push_back( l );
            }
            row.insert( row.end(), dressed.begin(), dressed.end() );
            for ( KindE kind : { KindE::SCHOOL, KindE::FARMER } )
            {
                ctx.m_kind = kind;
                row.push_back( pickLook( ctx, hash64( 7 ) ) );
            }
            for ( const Look &l : row ) items.push_back( person( l ) );
        }
        return layout( items, cols, 0.95f, 1.9f );
    }
    if ( name == "people1" )
    {
        const FullE  fulls[10] = { FullE::ROBE,      FullE::WIDEROBE, FullE::KIMONO, FullE::MONK, FullE::DRESS,
                                   FullE::LONGDRESS, FullE::HANBOK,   FullE::DIRNDL, FullE::SARI, FullE::SHUKA };
        const FleetE homes[10] = { FleetE::ARABIA,     FleetE::AFRICA,  FleetE::EAST_ASIA, FleetE::SOUTHEAST_ASIA,
                                   FleetE::EUROPE,     FleetE::EASTERN, FleetE::EAST_ASIA, FleetE::EUROPE,
                                   FleetE::SOUTH_ASIA, FleetE::AFRICA };
        for ( int i = 0; i < 10; ++i )
        {
            Look l = lookOf( i, homes[i] );
            l.m_full = fulls[i];
            l.m_female = i >= 4 && i != 9;
            l.m_longHair = l.m_female;
            l.m_umbrella = false;
            items.push_back( person( l ) );
        }
        const BottomE bottoms[5] = { BottomE::SKIRT, BottomE::MIDISKIRT, BottomE::LONGSKIRT, BottomE::WRAP,
                                     BottomE::KILT };
        const TopE    tops[5] = { TopE::TSHIRT, TopE::SLEEVELESS, TopE::PONCHO, TopE::COAT, TopE::JACKET };
        for ( int i = 0; i < 10; ++i )
        {
            Look l = lookOf( 20 + i, i % 2 ? FleetE::LATIN : FleetE::EUROPE );
            l.m_full = FullE::NONE;
            l.m_umbrella = false;
            if ( i < 5 )
                l.m_bottom = bottoms[i], l.m_top = i == 3 ? TopE::TUNIC : TopE::SHIRT, l.m_female = i < 4,
                l.m_longHair = i < 3;
            else
                l.m_top = tops[i - 5], l.m_bottom = i == 5 ? BottomE::SHORTS : BottomE::TROUSERS, l.m_female = i == 6;
            const uint32_t extras[10] = { ExtraApron, ExtraSash,  ExtraShawl, 0,          ExtraBraces,
                                          0,          ExtraScarf, 0,          ExtraScarf, ExtraVest };
            l.m_extras = static_cast<decltype( l.m_extras )>( extras[i] );
            items.push_back( person( l ) );
        }
        return layout( items, 10, 0.95f, 1.9f );
    }
    if ( name == "people2" )
    {
        const HeadE  heads[10] = { HeadE::CAP,     HeadE::HAT,   HeadE::COWBOY, HeadE::BOWLER,    HeadE::BERET,
                                   HeadE::CONICAL, HeadE::STRAW, HeadE::TURBAN, HeadE::HEADSCARF, HeadE::USHANKA };
        const HeadE  more[5] = { HeadE::CHULLO, HeadE::FEZ, HeadE::KEFFIYEH, HeadE::BEANIE, HeadE::FLATCAP };
        const CarryE carry[10] = { CarryE::BAG,    CarryE::BACKPACK, CarryE::SHOPPING, CarryE::JERRYCAN, CarryE::BASKET,
                                   CarryE::BUNDLE, CarryE::JAR,      CarryE::STICK,    CarryE::NONE,     CarryE::NONE };
        for ( int i = 0; i < 10; ++i )
        {
            Look l = lookOf( 40 + i, FleetE::EUROPE );
            l.m_head = heads[i];
            l.m_full = FullE::NONE;
            l.m_umbrella = false;
            items.push_back( person( l ) );
        }
        for ( int i = 0; i < 10; ++i )
        {
            Look l = lookOf( 60 + i, FleetE::AFRICA );
            l.m_head = i < 5 ? more[i] : HeadE::NONE;
            l.m_carry = carry[i];
            l.m_umbrella = i == 8;
            items.push_back( person( l ) );
        }
        // The middle distance, far away, and the riders.
        for ( int i = 0; i < 7; ++i )
            items.push_back(
                person( lookOf( i * 3, FleetE::EUROPE ), i < 4 ? FigureDetailE::BAKED : FigureDetailE::FAR ) );
        for ( uint8_t ride : { RideBicycle, RideRickshaw, RideCart } )
        {
            const Look l = lookOf( 80 + ride, FleetE::SOUTH_ASIA );
            items.push_back( { [l, ride]( MeshBuilder &mb ) { buildRider( mb, l, ride ); }, 1.2f } );
        }
        return layout( items, 10, 1.15f, 2.2f );
    }
    if ( name == "people3" )
    {
        // The poses: sitting, getting up, an arm raised, lying limp, on a bicycle; the second row in helmets.
        for ( int row = 0; row < 2; ++row )
        {
            for ( RiderPoseE pose : { RiderPoseE::SIT, RiderPoseE::CROUCH, RiderPoseE::STOOP, RiderPoseE::FIST,
                                      RiderPoseE::STAND } )
            {
                const Look l = lookOf( 90 + row * 7 + static_cast<int>( pose ), row ? FleetE::SOUTH_ASIA : FleetE::EUROPE );
                items.push_back( { [l, pose, row]( MeshBuilder &mb )
                                   { buildThrownRider( mb, l, pose, row == 1, Color{ 200, 50, 44, 255 } ); },
                                   1.0f } );
            }
            const Look l = lookOf( 130 + row, FleetE::EUROPE );
            items.push_back( { [l]( MeshBuilder &mb ) { buildRider( mb, l, RideBicycle ); }, 1.3f } );
            Look child = lookOf( 140 + row, FleetE::EUROPE );
            child.m_child = true;
            items.push_back( { [child]( MeshBuilder &mb )
                               {
                                   MeshBuilder one;
                                   buildFigure( child, one );
                                   // (Posed, as the game's scaled children are: append() would keep the swing codes.)
                                   mb.appendPosed( one, []( Vector3 p, int, float ) { return p; }, Vector3{ 0.0f, 0.0f, 0.0f }, 0.0f,
                                                   0.72f );
                               },
                               0.45f } );
        }
        return layout( items, 7, 1.0f, 1.6f );
    }
    if ( name.rfind( "flora", 0 ) == 0 )
    {   // flora1, flora2 ...: the species of data/flora.txt close by, 28 a sheet in the file's order, in summer (in May, so
        // that what blossoms late shows its leaves).
        const size_t skip = static_cast<size_t>( std::max( 1, std::atoi( name.c_str() + 5 ) ) - 1 ) * 28;
        for ( size_t i = skip; i < std::min( floraSpecies().size(), skip + 28 ); ++i )
            items.push_back( { [i]( MeshBuilder &mb )
                               {
                                   SeasonLook look;
                                   Color      keys[3] = {};
                                   floraColours( floraSpecies()[i], 5, biomeDef( BiomeE::MEADOW ), look, 0.5f, keys );
                                   const MeshBuilder &one = floraMesh( static_cast<int>( i ), 0, FloraLodE::NEAR );
                                   Vector3            lo{}, hi{};
                                   if ( !one.bounds( lo, hi ) ) return;
                                   const float k = std::min( { 1.6f, 6.0f / std::max( hi.x - lo.x, hi.z - lo.z ), 8.5f / hi.y } );
                                   mb.append( one, Vector3{ 0, 0, 0 }, 0.0f, k, 1.0f, keys );
                               },
                               0.5f } );
        return layout( items, 7, 7.0f, 9.0f );
    }
    if ( name.rfind( "trees", 0 ) == 0 )
    {   // trees1: every street tree close by and as seen from afar; trees2: the trees and bushes of the countryside close by
        // (tall ones shrunk to their place); trees3: the same as seen from afar. All in summer.
        const int sheet = std::atoi( name.c_str() + 5 );
        if ( sheet <= 1 )
        {
            for ( int far = 0; far < 2; ++far )
                for ( int s = 0; s < static_cast<int>( TreeE::COUNT ); ++s )
                {
                    if ( static_cast<TreeE>( s ) == TreeE::PALM ) continue;
                    items.push_back( { [s, far]( MeshBuilder &mb )
                                       {
                                           const Color keys[3] = { { 84, 138, 56, 255 }, { 244, 150, 30, 255 }, { 255, 255, 255, 255 } };
                                           mb.append( streetTree( static_cast<TreeE>( s ), 1, far != 0 ), Vector3{ 0, 0, 0 }, 0.0f,
                                                      1.0f, 1.0f, keys );
                                       },
                                       0.6f } );
                }
            return layout( items, 5, 7.0f, 9.0f );
        }
        static Models models;
        models.buildPropModels();
        static const PropKindE kinds[] = {
            PropKindE::OAK,        PropKindE::BROADLEAF,     PropKindE::AUTUMN_TREE, PropKindE::BIRCH,     PropKindE::CHERRY,
            PropKindE::POPLAR,     PropKindE::EUCALYPTUS,    PropKindE::ACACIA,      PropKindE::OLIVE,     PropKindE::UMBRELLA_PINE,
            PropKindE::JUNGLE_TREE, PropKindE::MOSS_TREE,    PropKindE::MANGROVE,    PropKindE::DRAGON_TREE, PropKindE::CEDAR,
            PropKindE::PINE,       PropKindE::SNOW_PINE,     PropKindE::SPRUCE,      PropKindE::REDWOOD,   PropKindE::CYPRESS,
            PropKindE::LIGHT_TREE, PropKindE::PALM,          PropKindE::DATE_PALM,   PropKindE::WAX_PALM,  PropKindE::TREE_FERN,
            PropKindE::BANANA,     PropKindE::BUSH,          PropKindE::SHRUB,       PropKindE::FLOWER_BUSH, PropKindE::HEDGE
        };
        for ( PropKindE kind : kinds )
            items.push_back( { [kind, sheet]( MeshBuilder &mb )
                               {
                                   const MeshBuilder &one = sheet == 2 ? models.propRound( kind, 0 ) : models.propFar( kind, 0 );
                                   Vector3            lo{}, hi{};
                                   if ( !one.bounds( lo, hi ) ) return;
                                   const float k = std::min( { 1.6f, 6.0f / std::max( hi.x - lo.x, hi.z - lo.z ), 8.5f / hi.y } );
                                   mb.append( one, Vector3{ 0, 0, 0 }, 0.0f, k, 1.0f, models.keys( kind ) );
                               },
                               0.5f } );
        return layout( items, 8, 6.6f, 9.0f );
    }
    if ( name.rfind( "towns", 0 ) == 0 )
    {   // towns1, towns2 ...: the buildings of data/architecture.txt in its order, ten a sheet, in their own colours.
        const size_t                       skip = static_cast<size_t>( std::max( 1, std::atoi( name.c_str() + 5 ) ) - 1 ) * 10;
        std::vector<std::pair<int, Color>> seen;
        for ( const BuildingStyle *s : buildingStyles() )
            for ( const auto &shape : s->m_shapes )
            {
                const auto same = [&]( const std::pair<int, Color> &o ) { return o.first == shape.first; };
                if ( std::none_of( seen.begin(), seen.end(), same ) )
                    seen.push_back( { shape.first, s->m_walls.empty() ? Color{ 214, 204, 186, 255 }
                                                                      : s->m_walls[seen.size() % s->m_walls.size()] } );
            }
        for ( size_t i = skip; i < std::min( seen.size(), skip + 10 ); ++i )
            items.push_back( { [which = seen[i]]( MeshBuilder &mb )
                               {
                                   const DataShape       *shape = nullptr;
                                   for ( const DataShape &s : dataShapes() )
                                       if ( s.m_name == landmarkName( which.first ) ) shape = &s;
                                   if ( !shape ) return;
                                   MeshBuilder            one;
                                   std::vector<PartModel> parts;
                                   buildDataShape( one, *shape, &parts );
                                   for ( const PartModel &p : parts ) one.append( p.m_mesh, Vector3{ 0.0f, 0.0f, 0.0f }, 0.0f, 1.0f );
                                   Vector3 lo{}, hi{};
                                   if ( !one.bounds( lo, hi ) ) return;
                                   const float k = std::min( 5.2f / std::max( hi.x - lo.x, hi.z - lo.z ), 8.5f / hi.y );
                                   const Color keys[3] = { which.second, Color{ 150, 84, 60, 255 }, Color{ 226, 190, 120, 255 } };
                                   mb.append( one, Vector3{ -0.5f * ( lo.x + hi.x ) * k, 0.0f, -0.5f * ( lo.z + hi.z ) * k }, 0.0f,
                                              k, 1.0f, keys );
                               },
                               1.2f } );
        return layout( items, 5, 6.4f, 10.0f );
    }
    if ( name.rfind( "regions", 0 ) == 0 )
    {   // regions1 ... regions4: the shapes of the regional variety files (from ISLAND_HAMMOCK on), twenty a sheet.
        const int skip = ( std::atoi( name.c_str() + 7 ) - 1 ) * 20;
        bool      mine = false;
        int       n = 0;
        for ( const DataShape &s : dataShapes() )
        {
            mine = mine || s.m_name == "ISLAND_HAMMOCK";
            if ( !mine ) continue;
            if ( n >= skip && n < skip + 20 )
                items.push_back( { [s]( MeshBuilder &mb )
                                   {
                                       MeshBuilder            one;
                                       std::vector<PartModel> parts;
                                       buildDataShape( one, s, &parts );
                                       for ( const PartModel &p : parts ) one.append( p.m_mesh, Vector3{ 0.0f, 0.0f, 0.0f }, 0.0f, 1.0f );
                                       Vector3 lo{}, hi{};
                                       if ( !one.bounds( lo, hi ) ) return;
                                       const float k = std::min( { 1.6f, 4.6f / std::max( hi.x - lo.x, hi.z - lo.z ), 4.2f / hi.y } );
                                       mb.append( one, Vector3{ -0.5f * ( lo.x + hi.x ) * k, 0.0f, -0.5f * ( lo.z + hi.z ) * k }, 0.0f, k );
                                   },
                                   1.15f } );
            ++n;
        }
        return layout( items, 5, 5.5f, 9.0f );
    }
    if ( name.rfind( "animals", 0 ) == 0 )
    {   // animals1: six to judge closely; animals2 on: twenty a sheet.
        const int sheet = std::max( 1, std::atoi( name.c_str() + 7 ) );
        const int from = sheet == 1 ? 0 : 6 + ( sheet - 2 ) * 20, count = sheet == 1 ? 6 : 20;
        int       n = 0;
        for ( const std::string &word : splitLine( SheetAnimals, ' ' ) )
        {
            if ( n >= from && n < from + count )
            {
                const std::vector<std::string> w = splitLine( word, ':' );
                size_t                         pose = 0;
                if ( w.size() > 1 )
                    while ( pose + 1 < std::size( AnimalPoseNames ) && w[1] != AnimalPoseNames[pose] ) ++pose;
                items.push_back( animal( w[0], static_cast<AnimalPoseE>( pose ) ) );
            }
            ++n;
        }
        return layout( items, sheet == 1 ? 3 : 5, 4.0f, 5.2f );
    }
    if ( name == "piste" )
    {   // What stands beside the tracks of Antarctica (PisteThings.h), seen from the track's side.
        for ( int k = 0; k < static_cast<int>( PisteThingE::COUNT ); ++k )
            items.push_back( { [k]( MeshBuilder &mb ) { buildPisteThing( mb, static_cast<PisteThingE>( k ), 7, false ); }, 2.1f } );
        return layout( items, 5, 6.6f, 8.0f );
    }
    if ( name == "ornaments" ) return layout( ornaments(), 5, 5.0f, 5.6f );
    if ( name == "heads" )
    {   // Heads and shoulders, up close: men with their beards, women with their hair, and both as built from afar.
        const HairE    men[8] = { HairE::DEFAULT, HairE::BALD,    HairE::AFRO,  HairE::CURLS,
                                  HairE::DREADS,  HairE::TOPKNOT, HairE::DEFAULT, HairE::DEFAULT };
        const BeardE   beards[8] = { BeardE::FULL, BeardE::SHORT, BeardE::GOATEE,    BeardE::MOUSTACHE,
                                     BeardE::NONE, BeardE::SHORT, BeardE::MOUSTACHE, BeardE::FULL };
        const HairE    women[8] = { HairE::AFRO,  HairE::BRAIDS, HairE::BOB,    HairE::STRAIGHT,
                                    HairE::PLAITS, HairE::BUN,   HairE::CURLS,  HairE::DEFAULT };
        const HeadE    hats[8] = { HeadE::NONE,   HeadE::CAP,     HeadE::HAT,      HeadE::TURBAN,
                                   HeadE::BEANIE, HeadE::HARDHAT, HeadE::HEADSCARF, HeadE::NONE };
        const FleetE   homes[8] = { FleetE::EUROPE,     FleetE::SOUTH_ASIA,     FleetE::AFRICA, FleetE::EAST_ASIA,
                                    FleetE::ISLANDS,    FleetE::SOUTHEAST_ASIA, FleetE::LATIN,  FleetE::ARABIA };
        for ( int row = 0; row < 3; ++row )
            for ( int i = 0; i < 8; ++i )
            {
                Look l = lookOf( 100 + row * 8 + i, homes[( i + row ) % 8] );
                l.m_female = row == 1;
                l.m_full = FullE::NONE;
                l.m_top = TopE::SHIRT;
                l.m_bottom = BottomE::TROUSERS;
                l.m_umbrella = false;
                l.m_carry = CarryE::NONE;
                l.m_child = false;
                l.m_old = i == 7;
                if ( l.m_old ) l.m_hair = Color{ 190, 188, 184, 255 };
                l.m_head = row == 2 ? hats[i] : HeadE::NONE;
                l.m_style = row == 1 ? women[i] : men[i];
                l.m_longHair = l.m_female;
                l.m_beard = row == 1 ? BeardE::NONE : beards[i];
                l.m_glasses = i == 1 || i == 6 ? GlassesE::GLASSES : i == 3 ? GlassesE::SUNGLASSES : GlassesE::NONE;
                const FigureDetailE d = row == 2 ? FigureDetailE::BAKED : FigureDetailE::NEAR;
                items.push_back( { [l, d]( MeshBuilder &mb )
                                   {
                                       MeshBuilder one;
                                       buildFigure( l, one, d );
                                       // Cut off below the shoulders.
                                       mb.appendPosed( one, []( Vector3 p, int, float )
                                                       { return p.y > 1.36f ? Vector3{ p.x, p.y - 1.36f, p.z }
                                                                            : Vector3{ p.x * 0.2f, 0.0f, p.z * 0.2f }; },
                                                       Vector3{ 0.0f, 0.0f, 0.0f }, 0.0f, 1.0f );
                                   },
                                   i % 2 ? 0.7f : 0.2f } );
            }
        return layout( items, 8, 0.5f, 0.58f );
    }
    if ( name == "seated" )
    {   // Skirts and robes sitting, squatting, kneeling and riding.
        const ActE    acts[6] = { ActE::SIT, ActE::CROSS, ActE::GROUND, ActE::SQUAT, ActE::KNEEL, ActE::RIDE };
        const FullE   fulls[3] = { FullE::SARI, FullE::ROBE, FullE::NONE };
        for ( int row = 0; row < 3; ++row )
            for ( int i = 0; i < 6; ++i )
            {
                PersonSpec s;
                s.m_key = static_cast<uint64_t>( row * 6 + i + 3 );
                s.m_act = acts[i];
                s.m_full = fulls[row];
                s.m_female = row != 1;
                s.m_longHair = s.m_female;
                s.m_bottom = BottomE::MIDISKIRT;
                s.m_topColor = row == 0 ? Color{ 196, 74, 90, 255 } : row == 1 ? Color{ 236, 232, 220, 255 } : Color{ 232, 160, 48, 255 };
                s.m_bottomColor = row == 0 ? s.m_topColor : Color{ 60, 90, 150, 255 };
                items.push_back( { [s]( MeshBuilder &mb ) { buildPerson( mb, s, FigureDetailE::NEAR ); }, i % 2 ? 1.2f : 0.7f } );
            }
        return layout( items, 6, 1.3f, 1.8f );
    }
    if ( name == "hitch" )
    {   // The hitchhikers, from the front and from the side of the road.
        for ( float yaw : { 1.5f, 0.6f } )
            for ( const DataShape &s : dataShapes() )
                if ( s.m_name.rfind( "HITCHHIKER", 0 ) == 0 )
                    items.push_back( { [s]( MeshBuilder &mb ) { buildDataShape( mb, aroundPerson( s ) ); }, yaw } );
        return layout( items, 6, 1.7f, 2.3f );
    }
    if ( name.rfind( "scenes", 0 ) == 0 )
    {   // scenes1, scenes2 ...: the people of the data shapes, thirty shapes a sheet.
        const int             skip = ( std::atoi( name.c_str() + 6 ) - 1 ) * 30;
        std::set<std::string> seen;   // the person lines already shown: the same stand in six languages is shown once
        int                   n = 0;
        for ( const DataShape &s : dataShapes() )
        {
            std::string people;
            for ( std::string_view line : s.m_lines )
                if ( line.rfind( "person ", 0 ) == 0 ) people += line;
            if ( people.empty() || !seen.insert( people ).second ) continue;
            if ( n >= skip && n < skip + 30 )
                items.push_back( { [s]( MeshBuilder &mb )
                                   {
                                       MeshBuilder one;
                                       buildDataShape( one, aroundPerson( s ) );
                                       mb.append( one, Vector3{ 0.0f, 0.0f, 0.0f }, 0.0f, 1.0f );
                                   },
                                   1.2f } );
            ++n;
        }
        return layout( items, 6, 3.2f, 3.6f );
    }
    return layout( items, 1, 4.0f, 4.0f );
}

}   // namespace sunstreak
