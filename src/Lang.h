/**
 * @file Lang.h
 * @brief The languages of the screen texts. Every text in the code is English and is the key of the tables below
 *        data/lang/: the layer that draws text looks it up, so that the logic keeps comparing the English words and new
 *        texts need nothing but a line in a table. What a table lacks shows in English (data/lang/README.txt).
 * @author Rene Weller
 */
#pragma once

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace sunstreak::lang
{

/** @brief A language the game can show. */
struct Language
{
    std::string m_code;   ///< "en", "de", as the file is named and the settings keep it
    std::string m_name;   ///< what it calls itself, as the settings show it
};

/**
 * @brief The languages there are: English, then one for each table in data/lang/.
 * @return them
 */
const std::vector<Language> &languages();

/**
 * @brief The system's language.
 * @return its two letters in lower case ("de"; "en" where it cannot be told)
 */
std::string systemLanguage();

/**
 * @brief Chooses the language of the screen and reads its tables.
 * @param[in] code  "auto" (the system's), "en", or the code of a table; an unknown one means English
 */
void setLanguage( std::string_view code );

/** @return the code of the language shown */
const std::string &current();

/**
 * @brief The translation of one text, without taking it apart. A miss costs a hash and no memory.
 * @param[in] english  the text
 * @return the translation, else the text itself
 */
std::string_view tr( std::string_view english );

/**
 * @brief The pieces of a line that are translated on their own: what two or more spaces or a dash between spaces
 *        separate (also with a comma before two spaces), without the spaces around.
 * @param[in] line  the line
 * @return where each piece starts and how long it is
 */
std::vector<std::pair<size_t, size_t>> pieces( std::string_view line );

/**
 * @brief The translation of a line: as a whole where the table has it, else piece by piece.
 * @param[in]     english  the line
 * @param[in,out] buffer   holds the result where something of the line was translated
 * @return the translation (the text itself or the buffer's)
 */
std::string_view trLine( std::string_view english, std::string &buffer );

/**
 * @brief The translation of a line, as a string of its own: for a word that goes into a composed text.
 * @param[in] english  the line
 * @return the translation
 */
std::string text( std::string_view english );

/**
 * @brief The translation of a printf format; valid until the next call of the same thread.
 * @param[in] f  the English format
 * @return the translated format, else f
 */
const char *trFormat( const char *f );

/**
 * @brief While one of these lives, nothing is translated: for what the player typed, codes, titles of songs and
 *        whatever else must stand as it is.
 */
class Verbatim
{
public:
    Verbatim();
    ~Verbatim();
    Verbatim( const Verbatim & ) = delete;
    Verbatim &operator=( const Verbatim & ) = delete;
};

/**
 * @brief The entries of a table's text: "ENGLISH | TRANSLATION", a line each; "#" at the start of a line is a comment.
 * @param[in] file  the file's text
 * @return the pairs, in the file's order
 */
std::vector<std::pair<std::string, std::string>> entries( const std::string &file );

}   // namespace sunstreak::lang
