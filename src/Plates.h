/**
 * @file Plates.h
 * @brief The number plates of the world (data/plates.txt): what a car of a place carries, its text, colours and
 *        extras. Everything depends only on the car's seed, so the same car always shows the same plate.
 * @author Rene Weller
 */
#pragma once

#include "Biome.h"
#include "Life.h"

#include <raylib.h>

#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace sunstreak
{

/** @brief What kind of vehicle a plate is for (the words after "for" in data/plates.txt). */
enum class PlateKindE : uint8_t
{
    CAR,           ///< private cars, and whatever nothing else is said for
    TRUCK,         ///< lorries
    TAXI,          ///< taxis
    BUS,           ///< buses
    KEI,           ///< the little kei cars
    ELECTRIC,      ///< electric cars
    TWO_WHEELER,   ///< motorcycles and scooters
    COUNT          ///< number of kinds
};

/** @brief The sizes of plates. */
enum class PlateShapeE : uint8_t
{
    LONG,     ///< 520 x 110 mm
    WIDE,     ///< 305 x 152 mm (America)
    HALF,     ///< 330 x 165 mm (Japan)
    CN,       ///< 440 x 140 mm
    SQUARE,   ///< 340 x 220 mm, two lines
    SMALL,    ///< 200 x 200 mm (two-wheelers)
    COUNT     ///< number of shapes
};

/** @brief What a DECOR entry is. */
enum class PlateDecorE : uint8_t
{
    BAND,      ///< a coloured band at a side, with a text and stars
    CODE,      ///< the local code, small, at a side
    FLAG,      ///< a small flag
    STRIPE,    ///< a thin line at the top or bottom
    SEAL,      ///< a disc of two colours at '*'
    TUV,       ///< Germany's inspection disc above the seal (rear only)
    STICKER,   ///< a small month or year sticker
    SHIELD,    ///< a small coloured shield
    MOTIF,     ///< a faint picture behind the letters
    EMBOSS,    ///< letters with a light edge
    NOFRONT,   ///< no plate at the front
};

/** @brief The side of a plate a decoration sits at. */
enum class PlateSideE : uint8_t
{
    LEFT,     ///< left as read
    RIGHT,    ///< right
    TOP,      ///< top
    BOTTOM,   ///< bottom
    CORNER,   ///< the upper right corner (stickers)
};

/** @brief One entry of the DECOR field. */
struct PlateDecor
{
    PlateDecorE        m_type = PlateDecorE::BAND;    ///< what it is
    PlateSideE         m_side = PlateSideE::LEFT;     ///< where
    Color              m_color{ 0, 0, 0, 255 };       ///< its colour
    Color              m_color2{ 0, 0, 0, 255 };      ///< the seal's second colour
    Color              m_ink{ 255, 255, 255, 255 };   ///< what is written on it
    std::string        m_text;                        ///< a band's letters, a motif's name
    std::vector<Color> m_colors;                      ///< a flag's stripes, a shield's colours
    bool               m_vertical = false;            ///< a flag of upright stripes
    bool               m_stars = false;               ///< a ring of stars on the band
};

/** @brief One "plate" line of data/plates.txt. */
struct PlateStyle
{
    LifeScene                                m_where;                        ///< where it holds
    std::vector<std::pair<std::string, int>> m_patterns;                     ///< what it says, with weights
    PlateShapeE                              m_shape = PlateShapeE::LONG;    ///< its size
    Color                                    m_face{ 240, 240, 236, 255 };   ///< the front plate's colour
    Color                                    m_rear{ 240, 240, 236, 255 };   ///< the rear plate's
    Color                                    m_ink{ 24, 24, 28, 255 };       ///< the letters'
    Color                                    m_rim{};                        ///< a frame round it
    Color                                    m_fade{};                       ///< the colour it runs into at the top
    bool                                     m_hasRim = false;               ///< framed
    bool                                     m_hasFade = false;              ///< two colours
    std::vector<PlateDecor>                  m_decor;                        ///< the extras
    uint32_t                                 m_kinds = 0;                    ///< a bit per PlateKindE (0: not said)
    float                                    m_share = -1.0f;                ///< per cent of the scope (-1: the rest)
};

/** @brief Where a car comes from. */
struct PlateContext
{
    const char *m_country = nullptr;        ///< the country
    const char *m_region = nullptr;         ///< its state or province
    PlaceIs     m_is;                       ///< the numbers the words of data/plates.txt ask
    FleetE      m_fleet = FleetE::EUROPE;   ///< the region of the world
};

constexpr char PlateSeal = '\x01';    ///< in a plate's line: where the seal sits
constexpr char PlateSmall = '\x02';   ///< at the start of a line: written small

/** @brief The plate of one car. */
struct Plate
{
    int                        m_style = -1;                  ///< index of its line (-1: the default)
    PlateShapeE                m_shape = PlateShapeE::LONG;   ///< its size
    std::array<std::string, 2> m_text;                        ///< what it says, by lines
    int                        m_lines = 1;                   ///< one or two
    std::string                m_code;                        ///< the local code drawn
    std::string                m_country;                     ///< whose plate (a visitor's: not the place's)
    int                        m_year = 2026;                 ///< Germany's inspection: the year
    int                        m_month = 1;                   ///< and the month (1..12)
    bool                       m_frontless = false;           ///< its state gives none for the front
};

/**
 * @brief How particular the line of data/plates.txt is that gives an ordinary car's plate at a place.
 * @param[in] car  the place (plateContext())
 * @return how particular the line is (whereRank()), 0 without one
 */
int plateRank( const PlateContext &car );

/**
 * @brief Where a place's cars come from.
 * @param[in] place  the place
 * @return its country, region, numbers and fleet
 */
PlateContext plateContext( BiomeE place );

/**
 * @brief The context of a country without a place (the player's home, the model sheet).
 * @param[in] country  its name
 * @return it
 */
PlateContext plateContextOf( const char *country );

/**
 * @brief The plate of a car.
 * @param[in] where  where the car is
 * @param[in] kind   what it is
 * @param[in] seed   the car's own number: the same gives the same plate
 * @param[in] year   the computer's year (inspection discs)
 * @return the plate
 */
Plate plateFor( const PlateContext &where, PlateKindE kind, uint64_t seed, int year );

/**
 * @brief The plate of a car at a place.
 * @param[in] place  the place
 * @param[in] kind   what it is
 * @param[in] seed   the car's own number
 * @param[in] year   the computer's year
 * @return the plate
 */
Plate plateFor( BiomeE place, PlateKindE kind, uint64_t seed, int year );

/**
 * @brief The player's own plate: the present private car's plate of the home country with the player's text.
 * @param[in] country  the home country
 * @param[in] text     what the player typed
 * @param[in] year     the computer's year
 * @return the plate
 */
Plate playerPlate( const char *country, const std::string &text, int year );

/**
 * @brief The plate drawn from one line of the data (the model sheet).
 * @param[in] style  its index
 * @param[in] where  a place it holds for
 * @param[in] kind   what it is for
 * @param[in] seed   the number
 * @param[in] year   the year
 * @return the plate
 */
Plate plateOfStyle( int style, const PlateContext &where, PlateKindE kind, uint64_t seed, int year );

/**
 * @brief The line of a plate.
 * @param[in] index  Plate::m_style
 * @return it (the plain default for -1)
 */
const PlateStyle &plateStyle( int index );

/**
 * @brief How many plate lines there are.
 * @return the number
 */
int plateStyleCount();

/**
 * @brief The letter groups that are not given out.
 * @return them
 */
const std::vector<std::string> &plateNever();

/**
 * @brief How many lines of data/plates.txt were wrong.
 * @return the number
 */
int plateErrors();

/**
 * @brief Every text of the data that is not plain ASCII, for the check that each sign can be drawn.
 * @return the words and signs
 */
std::vector<std::string> plateForeignWords();

}   // namespace sunstreak
