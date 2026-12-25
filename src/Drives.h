/**
 * @file Drives.h
 * @brief The data shapes that drive: the "drives" lines of data/landmarks and which of them take part in the traffic of
 *        a place, how often.
 * @author Rene Weller
 */
#pragma once

#include "Customs.h"
#include "Where.h"

#include <raylib.h>

#include <cstdint>
#include <string>
#include <vector>

namespace sunstreak
{

/** @brief Where in a place a rule of "drives" holds. */
enum class DriveWhereE : uint8_t
{
    ANYWHERE,   ///< in town and country
    CITY,       ///< only in towns and on wide roads
    COUNTRY,    ///< only out of town
    PARK,       ///< only in national parks (their visitors' vehicles)
};

/**
 * @brief One "drives" line: drives SHARE [city|country|park] [pace P] [truck] [lorry] [two-wheeler] [convoy] [paint C,C]
 *        [on DAY,DAY] [from H to H] [winter] [term] [in WHERE, WHERE].
 */
struct DrivesRule
{
    float                    m_share = 0.0f;                  ///< its share of the traffic (per cent)
    DriveWhereE              m_where = DriveWhereE::ANYWHERE; ///< town, country or both
    float                    m_pace = 0.0f;                   ///< its speed against an ordinary car (0: not said)
    bool                     m_truck = false;                 ///< slow and long
    bool                     m_twoWheeler = false;            ///< it comes apart in a crash
    bool                     m_group      = false;            ///< comes in small groups (touring motorcycles)
    bool                     m_lorry      = false;            ///< one of the lorries of its places (m_share: weight)
    bool                     m_convoy     = false;            ///< drives only in a convoy (data/customs.txt)
    When                     m_when;                          ///< only at its time (timedMix())
    std::vector<Color>       m_paints;                        ///< paints for its key colour A, one model each
    Where                    m_in;                            ///< only there
    bool                     m_hasIn = false;                 ///< an "in" is said (else: everywhere it is at home)
};

/** @brief A data shape that drives. */
struct SignatureShape
{
    int                      m_shape = -1;           ///< index into dataShapes()
    Where                    m_homes;                ///< where it is at home: all its "home" lines together
    std::vector<DrivesRule>  m_rules;                ///< its "drives" lines
    float                    m_pace = 1.0f;          ///< its speed against an ordinary car
    bool                     m_truck = false;        ///< slow and long
    bool                     m_twoWheeler = false;   ///< it comes apart in a crash
    bool                     m_group      = false;   ///< comes in small groups (touring motorcycles)
    bool                     m_lorry      = false;   ///< picked when the traffic brings a lorry, not by a share of its own
    std::vector<Color>       m_paints;               ///< its paints (empty: one, its own)
};

/** @brief The part of a place that decides what drives there. */
struct DrivePlace
{
    PlaceIs m_is;            ///< what the "drives" and "home" words ask (a place without a country has no fleet)
    bool    m_town = false;  ///< a town or a wide road
    bool    m_park = false;  ///< a national park
};

/** @brief How often one shape drives at a place. */
struct SignaturePick
{
    int   m_signature = -1;   ///< index into signatureShapes()
    float m_share = 0.0f;     ///< per cent of the traffic there
};

constexpr float SignatureMost = 35.0f;   ///< the most of a place's traffic (per cent) the shapes take together
constexpr float ParkShare = 66.0f;       ///< in a national park its visitors' vehicles are this much of the traffic

/**
 * @brief Reads one "drives" line (without the word "drives").
 * @param[in]  line  the rest of the line
 * @param[out] rule  what it says
 * @return false if it cannot be read
 */
bool parseDrives( const std::string &line, DrivesRule &rule );

/**
 * @brief Every data shape with a "drives" line, read once from the data files (broken lines are passed over).
 * @return them, in the order of the shapes
 */
const std::vector<SignatureShape> &signatureShapes();

/**
 * @brief The shapes that drive at a place and how often: of each, the line with the most particular "in" that holds
 *        there; scaled down together where more than SignatureMost would come. In a national park only the lines
 *        with "park", scaled to ParkShare together.
 * @param[in] place  the place
 * @return the picks (empty: only everyday traffic)
 */
std::vector<SignaturePick> signatureMix( const DrivePlace &place );

/**
 * @brief The lorries of a place: the shapes whose "drives" line says "lorry". Their shares are weights among them; they
 *        are no part of signatureMix() and do not count for SignatureMost.
 * @param[in] place  the place
 * @return the picks (empty: the lorry that is the same everywhere)
 */
std::vector<SignaturePick> lorryMix( const DrivePlace &place );

constexpr float TimedMost = 25.0f;       ///< the most of a place's traffic (per cent) that comes only at its time

/**
 * @brief The shapes that drive at a place only at their time, at this moment: a share of their own beside
 *        signatureMix(), which they do not change; a share that does not hold now goes to nobody.
 * @param[in] place   the place
 * @param[in] moment  the day, the hour and the weather
 * @return the picks, scaled down together where more than TimedMost would come
 */
std::vector<SignaturePick> timedMix( const DrivePlace &place, const Moment &moment );

/**
 * @brief Every shape that drives at a place at some time (their models are asked for).
 * @param[in] place  the place
 * @return their indices into signatureShapes()
 */
std::vector<int> timedShapes( const DrivePlace &place );

}   // namespace sunstreak
