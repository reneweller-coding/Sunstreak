/**
 * @file LangTest.h
 * @brief Whether every text of the game has a translation (the unit tests, and SunstreakTests --lang-report).
 * @author Rene Weller
 */
#pragma once

#include <string>
#include <vector>

/**
 * @brief The texts of the code and the data that a language's table lacks. The code is read as the doc check reads it:
 *        every string literal of src/ that stands for the screen (capitals and no small letters), taken apart as the
 *        game takes a line apart; the data give the names of countries, festivals, landmarks and the like.
 *        tests/lang-exceptions.txt says what needs no entry.
 * @param[in] code  the language
 * @return "TEXT    (where)" per missing one, sorted
 */
std::vector<std::string> missingTranslations( const std::string &code );

/**
 * @brief The wrong lines of a language's tables: other placeholders than the English, a letter the font lacks, a key twice,
 *        a translation that is itself another text's key, an unknown place.
 * @param[in] code  the language
 * @return what is wrong, a line each
 */
std::vector<std::string> translationErrors( const std::string &code );
