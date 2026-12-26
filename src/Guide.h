/**
 * @file Guide.h
 * @brief The travel guide: a sentence about each place (data/guide/), shown when the car arrives there and read again in
 *        the passport and the pause menu.
 * @author Rene Weller
 */
#pragma once

#include "Biome.h"

#include <string>
#include <string_view>
#include <vector>

namespace sunstreak
{

constexpr size_t GuideMost = 110;       ///< the characters a sentence may have
constexpr size_t GuideMostTranslated = 120;   ///< a translated one (other languages run longer)
constexpr float  GuideSize = 12.0f;     ///< cap height of a sentence in UI units
constexpr float  GuideStep = 19.0f;     ///< from one of its lines to the next, in UI units at text size 100 %
constexpr float  GuideWidth = 720.0f;   ///< how wide a line may be, in UI units at text size 100 %
constexpr float  GuideShown = 7.0f;     ///< seconds a sentence stays on the road screen
constexpr float  GuideGivesUp = 25.0f;  ///< after so many seconds behind other messages it is not shown any more

/**
 * @brief The sentence about a place.
 * @param[in] place  the place
 * @return it, empty if the guide says nothing of it
 */
const std::string &guideOf( BiomeE place );

/**
 * @brief The wrong lines of data/guide/ (unknown place, a place twice, too long, not ASCII, no sentence).
 * @return how many
 */
int guideErrors();

/**
 * @brief The wrong lines of a text written like a file of data/guide/ (for the tests).
 * @param[in] text        the lines
 * @param[in] translated  as a file of a translation (data/lang/CODE-guide/)
 * @return how many
 */
int guideLineErrors( const std::string &text, bool translated = false );

/**
 * @brief Breaks a sentence into lines between words.
 * @param[in] text   the sentence
 * @param[in] size   the size it is drawn with
 * @param[in] width  what a line may take (pixels); a single word longer than that stands alone
 * @return the lines
 */
std::vector<std::string> guideWrap( std::string_view text, float size, float width );

/**
 * @brief A sentence in the lines the game draws it in: two at most on any screen the game has.
 * @param[in] text    the sentence
 * @param[in] unit    pixels per UI unit
 * @param[in] screen  the screen's width (pixels)
 * @return the lines
 */
std::vector<std::string> guideLines( std::string_view text, float unit, float screen );

/**
 * @brief The places of a region on the world tour, in the order the tour meets them.
 * @param[in] country  the country
 * @param[in] region   its state or province (the country's own name: those of its places that name none)
 * @return them
 */
std::vector<BiomeE> guidePlaces( std::string_view country, std::string_view region );

/** @brief The sentence on the road screen: of the place arrived at, waiting while other messages have the middle. */
class GuideCard
{
public:
    /**
     * @brief The car has come to a place: its sentence is due (nothing happens if there is none).
     * @param[in] place  the place
     */
    void arrive( BiomeE place );

    /** @brief Nothing is due any more. */
    void clear() { m_due = false; }

    /**
     * @brief A frame of driving.
     * @param[in] dt    seconds
     * @param[in] held  something else is in the way: the sentence waits
     */
    void update( float dt, bool held );

    /** @return true while a sentence is due or shown */
    bool due() const { return m_due; }

    /** @return the place it is about */
    BiomeE place() const { return m_place; }

    /** @return 0..1 how much of it shows (it fades in and out) */
    float alpha() const;

private:
    BiomeE m_place{};         ///< the place arrived at
    bool   m_due = false;     ///< its sentence has not been shown to the end
    float  m_age = 0.0f;      ///< seconds it has been shown
    float  m_waited = 0.0f;   ///< seconds it has waited
};

}   // namespace sunstreak
