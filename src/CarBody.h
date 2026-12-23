/**
 * @file CarBody.h
 * @brief The cars: their outlines, and the smooth body, greenhouse, wheels and lamps built from them.
 *
 * A car is an outline (cross-sections of the body and of the greenhouse, as points along the car) that is resampled
 * along a smooth curve without overshoot and swept into a surface. The same surface, sampled more coarsely, makes the
 * far model, so that nothing jumps when one takes the other's place. Stripes and other decals are cut from the surface
 * itself and lie just above it.
 *
 * @author Rene Weller
 */
#pragma once

#include "MeshBuilder.h"

#include <raylib.h>

#include <vector>

namespace sunstreak
{

/** @brief How finely a vehicle is built. */
enum class CarDetailE
{
    PLAYER,   ///< the car the player sees from behind all the time
    NEAR,     ///< up close: traffic, rivals, police
    PARKED,   ///< baked into the world along a street
    FAR,      ///< from afar and in the shadow map
};

/** @brief A cross-section of a car body. */
struct Station
{
    float m_z;    ///< position along the car
    float m_hw;   ///< half width
    float m_yb;   ///< bottom
    float m_yt;   ///< top (shoulder line)
};

/** @brief A cross-section of the greenhouse. */
struct CabinStation
{
    float m_z;     ///< position along the car
    float m_hwB;   ///< half width at the base
    float m_yB;    ///< base height
    float m_hwT;   ///< half width at the top
    float m_yT;    ///< top height
};

/** @brief The shape of a car's lamps. */
enum class LampE
{
    WIDE,    ///< a broad rounded rectangle
    SLIM,    ///< a long thin wedge
    ROUND,   ///< a round lamp
    TALL,    ///< upright, at the corners
    TWIN,    ///< two small round lamps side by side
};

/** @brief What a car looks like. */
struct CarShape
{
    std::vector<Station>      m_body;                ///< rear to front
    std::vector<CabinStation> m_cabin;               ///< rear to front: rear base, rear roof, front roof, front base
    float                     m_wheelFront = 1.3f;   ///< front axle z
    float                     m_wheelRear = -1.3f;   ///< rear axle z
    float                     m_wheelR = 0.33f;      ///< wheel radius
    float                     m_archGap = 0.065f;    ///< room between the tyre and the edge of its arch
    bool                      m_sideGlass = true;    ///< windows along the whole cabin (false: only by the front seats)
    float                     m_wing = 0.0f;         ///< rear wing height above the deck (0: none)
    bool                      m_rally = false;       ///< mud flaps, a light pod, a roof scoop, dark arches
    LampE                     m_head = LampE::WIDE;   ///< the headlights
    LampE                     m_tail = LampE::WIDE;   ///< the tail lights
    bool                      m_twoDoor = false;      ///< two doors: a long side window and a small one behind it
    bool                      m_dome = false;         ///< a domed roof, separate wings over the wheels and lamp pods
    float                     m_track = 0.0f;         ///< how far out the wheels stand (0: just inside the body)
    bool                      m_rearBar = false;      ///< a light bar across the whole tail
    bool                      m_intake = false;       ///< an air intake in each flank before the rear wheel
    int                       m_spokes = 5;           ///< spokes of a rim
    float                     m_grille = 0.5f;        ///< 0..1 how large the grille is
};

/** @brief What goes on a car besides its paint. */
struct Dress
{
    Color m_rims = Color{ 170, 172, 178, 255 };   ///< rim colour
    int   m_decal = 0;                            ///< decal (DecalNames)
    Color m_decalColor{};                         ///< decal colour
    Color m_cabin{};                              ///< the greenhouse's colour (alpha 0: the body's)
};

/**
 * @brief The outline of one of the player's cars.
 * @param[in] index  0..CarCount-1
 * @return its shape
 */
CarShape playerShape( int index );

/**
 * @brief The outline of the everyday hatchback.
 * @return its shape
 */
CarShape hatchShape();

/**
 * @brief The outline of the everyday saloon.
 * @return its shape
 */
CarShape saloonShape();

/**
 * @brief The outline of the everyday van.
 * @return its shape
 */
CarShape vanShape();

/**
 * @brief The outline of a small round car with a domed roof.
 * @return its shape
 */
CarShape beetleShape();

/**
 * @brief The outline of an estate: the saloon's body with its roof drawn out to the tail.
 * @return its shape
 */
CarShape estateShape();

/**
 * @brief A shade of a paint that stays a key colour if the paint is one (keyA(), keyB(), keyC()), so that one mesh serves every paint.
 * @param[in] paint  the paint
 * @param[in] k      the shade, 0..1
 * @return the colour
 */
Color paintShade( Color paint, float k );

/**
 * @brief One wheel, centred on its axle, which runs along x; the hub and the spokes on its +x face.
 * @param[out] mb      where the triangles go
 * @param[in]  r       its radius
 * @param[in]  rims    the rim's colour
 * @param[in]  level   0 far, 1 plain (lorries, tractors), 2 up close, 3 the player's
 * @param[in]  width   the tyre's width
 * @param[in]  spokes  how many spokes
 * @param[in]  round   sides round it (0: by the level)
 */
void buildWheel( MeshBuilder &mb, float r, Color rims, int level = 2, float width = 0.27f, int spokes = 5,
                 int round = 0 );

/**
 * @brief A wheel put on a vehicle, its hub outward.
 * @param[out] mb      where the triangles go
 * @param[in]  at      its centre (the sign of x says which flank)
 * @param[in]  r       its radius
 * @param[in]  rims    the rim's colour
 * @param[in]  level   as buildWheel()
 * @param[in]  width   the tyre's width
 * @param[in]  spokes  how many spokes
 * @param[in]  round   sides round it (0: by the level)
 */
void placeWheel( MeshBuilder &mb, Vector3 at, float r, Color rims, int level = 2, float width = 0.27f, int spokes = 5,
                 int round = 0 );

/**
 * @brief Builds a car: its body, its greenhouse, wheels, lamps and trim.
 * @param[out] mb      where the triangles go
 * @param[in]  shape   the outline
 * @param[in]  paint   body colour
 * @param[in]  detail  how finely
 * @param[in]  dress   rims and decal
 * @param[in]  wheels  with its wheels (false: they are drawn apart, turning)
 */
void buildCar( MeshBuilder &mb, const CarShape &shape, Color paint, CarDetailE detail = CarDetailE::NEAR,
               const Dress &dress = {}, bool wheels = true );

}   // namespace sunstreak
