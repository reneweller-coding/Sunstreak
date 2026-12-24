/**
 * @file Tractors.h
 * @brief The tractors of the fields and the roads, their wheels, trailers and rounded parts, and the one answer to
 *        "which tractor belongs here" (data/machines.txt) that both the fields and the traffic ask.
 * @author Rene Weller
 */
#pragma once

#include "CarBody.h"
#include "MeshBuilder.h"
#include "Where.h"

#include <cstdint>
#include <string>
#include <vector>

namespace sunstreak
{

/** @brief The forms of a tractor. */
enum class TractorE : uint8_t
{
    LARGE,      ///< a modern one with a glazed cab
    SMALL,      ///< a small old one without
    WALKING,    ///< a two-wheel walking tractor
    PRAIRIE,    ///< articulated, eight equal wheels
    CRAWLER,    ///< on tracks
    BOXY,       ///< a plain square cab, small front wheels
    NARROW,     ///< low and narrow for vineyards and orchards, a roll bar
    ALPINE,     ///< low and wide on twin tyres, the mower in front
    COMPACT,    ///< small with a rotary tiller
    CANOPY,     ///< open with a sunshade, seats on the mudguards, pennants
    TRICYCLE,   ///< an old row-crop tractor, the front wheels close together
    VETERAN,    ///< tiny, no roof, round mudguards
    COUNT       ///< the number of them
};

/**
 * @brief A form's name in the data files.
 * @param[in] form  the form
 * @return its name
 */
const char *tractorName( TractorE form );

/** @brief Which tractor: its form and its paint. */
struct TractorPick
{
    TractorE m_form = TractorE::LARGE;        ///< the form
    Color    m_paint{ 96, 122, 78, 255 };     ///< the paint (no make's)
};

/** @brief A form with its weight in a place. */
struct TractorShare
{
    TractorE m_form = TractorE::LARGE;   ///< the form
    float    m_weight = 1.0f;            ///< how often against the others
};

/** @brief One line of data/machines.txt. */
struct TractorLine
{
    Where                     m_where;    ///< where it holds
    std::vector<TractorShare> m_main;     ///< the working tractors
    std::vector<TractorShare> m_old;      ///< the old and the small ones
    std::vector<Color>        m_paints;   ///< the paints there
};

/**
 * @brief The lines of data/machines.txt, read again after a reload.
 * @return them
 */
const std::vector<TractorLine> &tractorLines();

/**
 * @brief How many lines of data/machines.txt were wrong.
 * @return the count
 */
int tractorErrors();

/**
 * @brief The most particular line for a place.
 * @param[in] place  the place
 * @return the line, or nullptr
 */
const TractorLine *tractorsAt( const PlaceIs &place );

/**
 * @brief Which tractor belongs here: the one answer for fields and roads.
 * @param[in] place  the place
 * @param[in] old    one of the old and small ones
 * @param[in] hash   which one of the place's
 * @return form and paint
 */
TractorPick tractorFor( const PlaceIs &place, bool old, uint64_t hash );

/**
 * @brief Every form and paint data/machines.txt can give, each pair once (the traffic builds its models by it).
 * @return them
 */
std::vector<TractorPick> everyTractor();

/**
 * @brief A rim's colour: a pale tone of the paint itself (never a maker's pair).
 * @param[in] paint  the paint
 * @return the rim
 */
Color rimOf( Color paint );

/**
 * @brief A wheel: a tyre round enough to read as round, with its rim on the outer face.
 * @param[in,out] mb     where the triangles go
 * @param[in]     at     its hub (the side of x says which face is the outer one)
 * @param[in]     r      its radius
 * @param[in]     width  the tyre's width
 * @param[in]     rim    the rim's colour
 * @param[in]     far    10 sides instead of 14, no inner face
 */
void buildWheelDisc( MeshBuilder &mb, Vector3 at, float r, float width, Color rim, bool far );

/**
 * @brief A rounded body along z: bevelled cross sections from the back to the front, the top falling or rising.
 * @param[in,out] mb      where the triangles go
 * @param[in]     z0      its back
 * @param[in]     z1      its front
 * @param[in]     bottom  its lower side
 * @param[in]     top0    its top at the back
 * @param[in]     top1    its top at the front
 * @param[in]     half0   half its width at the back
 * @param[in]     half1   half its width at the front
 * @param[in]     col     its colour
 * @param[in]     far     fewer faces
 */
void buildRounded( MeshBuilder &mb, float z0, float z1, float bottom, float top0, float top1, float half0, float half1,
                   Color col, bool far );

/**
 * @brief An arched mudguard over a wheel.
 * @param[in,out] mb    where the triangles go
 * @param[in]     at    the wheel's hub
 * @param[in]     r     the arch's radius
 * @param[in]     half  half its width
 * @param[in]     col   its colour
 * @param[in]     far   fewer pieces
 */
void buildArch( MeshBuilder &mb, Vector3 at, float r, float half, Color col, bool far );

/**
 * @brief A glazed cab with slanted panes and a curved roof.
 * @param[in,out] mb    where the triangles go
 * @param[in]     y     its floor
 * @param[in]     z     its middle
 * @param[in]     half  half its width and length at the floor
 * @param[in]     high  how high the panes are
 * @param[in]     roof  the roof's colour
 * @param[in]     far   the light one
 */
void buildCab( MeshBuilder &mb, float y, float z, Vector2 half, float high, Color roof, bool far );

/**
 * @brief A tractor facing +z, its wheels on y = 0.
 * @param[in,out] mb      where the triangles go
 * @param[in]     form    which
 * @param[in]     body    its paint
 * @param[in]     detail  how finely
 * @param[in]     manned  somebody drives it (where one can be seen)
 * @param[in]     key     who
 */
void buildTractor( MeshBuilder &mb, TractorE form, Color body, CarDetailE detail, bool manned, uint64_t key = 1 );

/**
 * @brief Where a tractor's drawbar is.
 * @param[in] form  which
 * @return z of the hitch
 */
float tractorHitch( TractorE form );

/**
 * @brief A two-axle trailer behind a hitch.
 * @param[in,out] mb      where the triangles go
 * @param[in]     z       where the drawbar is hitched
 * @param[in]     body    the boards' colour
 * @param[in]     load    what lies in it (alpha 0: empty)
 * @param[in]     heap    how high it is heaped over the boards (m)
 * @param[in]     detail  how finely
 */
void buildTrailer( MeshBuilder &mb, float z, Color body, Color load, float heap, CarDetailE detail );

}   // namespace sunstreak
