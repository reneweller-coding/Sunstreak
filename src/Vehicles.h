/**
 * @file Vehicles.h
 * @brief What drives besides the cars of CarBody.h, and the list of what the regions drive: lorries, buses, pickups,
 *        rickshaws, tractors and the rest, built at any detail.
 * @author Rene Weller
 */
#pragma once

#include "CarBody.h"
#include "Local.h"
#include "MeshBuilder.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace sunstreak
{

struct Look;

/** @brief One vehicle a region drives. */
struct VehicleSpec
{
    const char                                      *m_name;     ///< what it is
    std::function<void( MeshBuilder &, CarDetailE )> m_build;    ///< builds it
    float                                            m_length;   ///< metres
    float                                            m_width;    ///< metres
    uint32_t                                         m_fleets;   ///< the regions it belongs to (a bit per FleetE)
    uint8_t                                          m_where;    ///< 0 anywhere, 1 in cities, 2 in the country
    float                                            m_pace;     ///< its speed against an ordinary car
    bool                                             m_truck;    ///< slow and long
};

/**
 * @brief The regional vehicles, in the order they join the traffic. The scooters stand between the two halves and are
 *        built in Models.cpp.
 * @param[in] second  the half after the scooters
 * @return the vehicles
 */
std::vector<VehicleSpec> regionalVehicles( bool second );

/**
 * @brief A tractor unit with its trailer, the everyday lorry.
 * @param[out] mb       where the triangles go
 * @param[in]  cab      the cab's colour
 * @param[in]  trailer  the trailer's
 * @param[in]  detail   how finely
 */
void buildSemi( MeshBuilder &mb, Color cab, Color trailer, CarDetailE detail );

/** @brief The forms of a tractor. */
enum class TractorE : uint8_t
{
    LARGE,     ///< a modern one with a cab
    SMALL,     ///< a small old one without
    WALKING,   ///< a two-wheel walking tractor
};

/**
 * @brief A cheap wheel with its axle along x, which MeshBuilder::tagWheels() finds and turns.
 * @param[out] mb     where the triangles go
 * @param[in]  at     its hub
 * @param[in]  r      its radius
 * @param[in]  width  the tyre's width
 * @param[in]  rim    the rim's colour
 * @param[in]  far    without the rim, fewer sides
 */
void buildWheelDisc( MeshBuilder &mb, Vector3 at, float r, float width, Color rim, bool far );

/**
 * @brief A tractor, facing +z, its wheels on y = 0.
 * @param[out] mb      where the triangles go
 * @param[in]  form    which
 * @param[in]  body    its paint
 * @param[in]  detail  how finely
 * @param[in]  manned  somebody drives it
 * @param[in]  key     who
 */
void buildTractor( MeshBuilder &mb, TractorE form, Color body, CarDetailE detail, bool manned, uint64_t key = 1 );

/**
 * @brief A farm trailer behind its drawbar.
 * @param[out] mb      where the triangles go
 * @param[in]  z       where the drawbar is hitched
 * @param[in]  body    the boards' colour
 * @param[in]  load    what lies in it (alpha 0: empty)
 * @param[in]  heap    how high it is heaped over the boards (m)
 * @param[in]  detail  how finely
 */
void buildTrailer( MeshBuilder &mb, float z, Color body, Color load, float heap, CarDetailE detail );

/**
 * @brief Gives a vehicle a lamp or a plate's board wherever the renderer puts a glow or a plate and the body does not
 *        reach: brake lights, indicators, headlights, number plates.
 * @param[in,out] mb      the vehicle, facing +z
 * @param[in]     length  its length
 * @param[in]     width   its width
 * @param[in]     height  the height of its brake lights and indicators (0.7, a lorry's 1.05)
 */
void fitSignals( MeshBuilder &mb, float length, float width, float height );

constexpr Vector3 ScooterTailLamp{ 0.0f, 0.69f, -0.955f };   ///< where a scooter's tail and brake lamp is
constexpr Vector3 ScooterTurnRear{ 0.17f, 0.67f, -0.89f };   ///< its right rear indicator (the left one mirrors it)
constexpr Vector3 ScooterTurnFront{ 0.17f, 1.03f, 0.53f };   ///< its right front indicator
constexpr Vector3 ScooterHeadLamp{ 0.0f, 1.085f, 0.58f };    ///< its headlight

/** @brief Who rides the scooters: the shirt and the helmet each wears (a thrown rider is dressed by them). */
struct ScooterRider
{
    Color m_shirt{};          ///< the shirt
    Color m_helmet{};         ///< the helmet
    bool  m_female = false;   ///< a woman
};

/**
 * @brief The riders of the three scooters.
 * @param[in] which  0..2
 * @return the rider
 */
ScooterRider scooterRider( int which );

/**
 * @brief A scooter: curved leg shield, footboard, seat, rounded tail, handlebar with mirrors, round headlight.
 * @param[out] mb      where the triangles go (facing +z, its wheels on y = 0)
 * @param[in]  paint   body colour
 * @param[in]  detail  how finely (NEAR or FAR)
 * @param[in]  rider   0..2 who rides it, below 0 nobody
 */
void buildScooter( MeshBuilder &mb, Color paint, CarDetailE detail, int rider = -1 );

constexpr float SeatLean = 10.0f * DEG2RAD;   ///< how far a scooter's rider leans forward

/**
 * @brief Seats a point of a standing figure (People.cpp) on a two-wheeler.
 * @param[in] p     the point
 * @param[in] limb  the limb it belongs to (-1: the trunk and head)
 * @param[in] lean  how far the rider leans forward (radians)
 * @return where it goes
 */
Vector3 astride( Vector3 p, int limb, float lean = SeatLean );

/**
 * @brief A rider on a two-wheeler's seat, with a helmet if one is said.
 * @param[in,out] mb      where the triangles go
 * @param[in]     look    who
 * @param[in]     helmet  the helmet's colour (alpha 0: bare)
 * @param[in]     shift   from the rider's seat (a passenger's sits behind)
 * @param[in]     lean    how far they lean forward (radians)
 * @param[in]     spread  how far the legs go apart (1: together on a footboard)
 * @param[in]     detail  how finely
 */
void seatRider( MeshBuilder &mb, const Look &look, Color helmet, Vector3 shift, float lean, float spread,
                CarDetailE detail );

/** @brief What a two-wheeler carries on its rack. */
enum class LoadE
{
    NONE,      ///< nothing
    BOX,       ///< a delivery rider's box
    BASKET,    ///< a woven basket heaped with greens
    CRATE,     ///< stacked crates
    FLOWERS,   ///< bunches of flowers
};

/**
 * @brief A load's word in the shape language ("load WORD x y z").
 * @param[in] word  box, basket, crate or flowers
 * @return the load, NONE for any other word
 */
LoadE loadKind( const std::string &word );

/**
 * @brief Builds a load, about half a metre across.
 * @param[out] mb    where the triangles go
 * @param[in]  load  which
 * @param[in]  at    the middle of its bottom
 */
void buildLoad( MeshBuilder &mb, LoadE load, Vector3 at );

/**
 * @brief A vehicle that stands beside the road: a car of a kind (hatch, saloon, estate, van, minibus, beetle, classic,
 *        sports, pickup, jeep, jeepopen, bubble, tinsnail, tuktuk, jeepney, keitruck, tractor, chickenbus,
 *        decotruck, semi), a motorbike or a bicycle. It faces +z with its wheels on y = 0.
 * @param[out] mb      where the triangles go
 * @param[in]  kind    which
 * @param[in]  a       its paint (jeepney, kei truck, chicken bus and decorated truck keep their own)
 * @param[in]  b       a second colour (a greenhouse, a hood, a trailer); alpha 0 for none
 * @param[in]  detail  how finely
 * @return false if there is no such kind
 */
bool buildRoadsideModel( MeshBuilder &mb, const std::string &kind, Color a, Color b, CarDetailE detail );

/**
 * @brief A pickup with a crew cab and an open bed.
 * @param[out] mb      where the triangles go
 * @param[in]  paint   its paint
 * @param[in]  roof    the cab's
 * @param[in]  length  its length (m)
 * @param[in]  detail  how finely
 */
void buildPickup( MeshBuilder &mb, Color paint, Color roof, float length, CarDetailE detail );

/**
 * @brief The rounded body of a bus, a van, a wagon or a coach: fills a box, upright flanks, rounded corners and roof.
 * @param[out] mb      where the triangles go
 * @param[in]  mid     the box's middle
 * @param[in]  half    half its size
 * @param[in]  col     its colour
 * @param[in]  roof    the roof's colour
 * @param[in]  detail  how finely
 */
void buildShellBody( MeshBuilder &mb, Vector3 mid, Vector3 half, Color col, Color roof, CarDetailE detail );

/** @brief The front and roofline of a bus or minibus. */
enum class CoachE
{
    FLAT,    ///< an upright flat front with a visor
    OLD,     ///< a round old one: a domed roof, on a bonnet if it has a nose
    SLOPE,   ///< a modern one: windscreen and roof lean back
    HIGH,    ///< a small high minibus: a raised roof and a stubby nose
};

/**
 * @brief A whole minibus or bus, facing +z, as it drives: a rounded body with glass all round between pillars, roof,
 *        lamps at both ends, bumpers, mirrors, a passenger door on the kerb side, a closed underside and wheels.
 * @param[out] mb        where the triangles go
 * @param[in]  half      half its width
 * @param[in]  length    its length with the nose
 * @param[in]  height    to the top of its roof
 * @param[in]  nose      the length of a bonnet ahead of the windscreen (0: a flat front)
 * @param[in]  wheel     the tyres' radius
 * @param[in]  paint     the lower body's colour
 * @param[in]  roof      the roof's and the pillars' colour
 * @param[in]  band      the colour of a stripe under the windows
 * @param[in]  style     its front and roofline
 * @param[in]  leftHand  where they drive on the left: the passenger door on its left (+x)
 * @param[in]  detail    how finely
 */
void buildCoach( MeshBuilder &mb, float half, float length, float height, float nose, float wheel, Color paint,
                 Color roof, Color band, bool leftHand, CoachE style, CarDetailE detail );

/**
 * @brief A rounded bonnet with its lamps in a box, its nose towards +z.
 * @param[out] mb      where the triangles go
 * @param[in]  mid     the box's middle
 * @param[in]  half    half its size
 * @param[in]  col     its colour
 * @param[in]  detail  how finely
 */
void buildBonnet( MeshBuilder &mb, Vector3 mid, Vector3 half, Color col, CarDetailE detail );

/**
 * @brief A thin wheel with spokes, of a cart; its axle along x.
 * @param[out] mb      where the triangles go
 * @param[in]  at      its centre
 * @param[in]  r       its radius
 * @param[in]  col     the tyre's colour
 * @param[in]  detail  how finely
 */
void buildSpokedWheel( MeshBuilder &mb, Vector3 at, float r, Color col, CarDetailE detail );

}   // namespace sunstreak
