/**
 * @file Data.h
 * @brief The game's data files (data/ in the source tree): embedded at build time, or read from a folder named by the
 *        environment variable SUNSTREAK_DATA (to try changes without building).
 * @author Rene Weller
 */
#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <iterator>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace sunstreak
{

/** @brief A file built into the program. */
struct EmbeddedFile
{
    const char          *m_name;   ///< path below data/, with forward slashes
    const unsigned char *m_data;   ///< its bytes
    size_t               m_size;   ///< how many
};

/**
 * @brief The files built into the program (EmbeddedData.cpp, generated).
 * @return them, sorted by name
 */
const std::vector<EmbeddedFile> &embeddedFiles();

/**
 * @brief A data file's text.
 * @param[in] name  path below data/
 * @return its contents (empty if there is none)
 */
std::string dataText( const std::string &name );

/**
 * @brief A built-in data file's text where it lies in the program, unless a file of the folder stands in for it.
 * @param[in] name  path below data/
 * @return it (empty: ask dataText())
 */
std::string_view dataBuiltIn( const std::string &name );

/**
 * @brief The data files below a folder, sorted.
 * @param[in] prefix  e.g. "places/"
 * @return their names
 */
std::vector<std::string> dataNames( const std::string &prefix );

/**
 * @brief Splits a data file into lines without comments ("#" to the end) and blank lines.
 * @param[in] text  the file
 * @return its lines, trimmed
 */
std::vector<std::string> dataLines( const std::string &text );

/**
 * @brief Splits a line at a separator, trimming each part.
 * @param[in] line  the line
 * @param[in] sep   the separator ('|' for tables, ' ' for words)
 * @return the parts (empty ones dropped for ' ')
 */
std::vector<std::string> splitLine( const std::string &line, char sep );

/**
 * @brief Many short lines held in one string: each string of its own costs 32 bytes and a piece of the heap, and the
 *        data shapes have half a million of them.
 */
class TextLines
{
public:
    /** @brief Walks the lines. */
    class Iterator
    {
    public:
        using iterator_category = std::forward_iterator_tag;   ///< it only goes forwards
        using value_type = std::string_view;                   ///< a line
        using difference_type = std::ptrdiff_t;                ///< between two of them
        using pointer = const std::string_view *;              ///< to a line
        using reference = std::string_view;                    ///< a line by value

        Iterator() = default;

        /**
         * @brief A place among the lines.
         * @param[in] lines  whose
         * @param[in] at     which line
         */
        Iterator( const TextLines *lines, size_t at ) : m_lines( lines ), m_at( at ) {}

        /** @return the line */
        std::string_view operator*() const { return ( *m_lines )[m_at]; }

        /** @return this, at the next line */
        Iterator &operator++()
        {
            ++m_at;
            return *this;
        }

        /** @return where it was before going to the next line */
        Iterator operator++( int )
        {
            const Iterator was = *this;
            ++m_at;
            return was;
        }

        /**
         * @brief Whether both stand at the same line.
         * @param[in] other  the other
         * @return true if they do
         */
        bool operator==( const Iterator &other ) const { return m_at == other.m_at; }

    private:
        const TextLines *m_lines = nullptr;   ///< whose lines
        size_t           m_at = 0;            ///< which of them
    };

    TextLines() = default;

    /**
     * @brief From lines written out.
     * @param[in] lines  them
     */
    TextLines( std::initializer_list<std::string_view> lines )
    {
        for ( std::string_view l : lines ) push_back( l );
    }

    /**
     * @brief Adds a line.
     * @param[in] line  the line
     */
    void push_back( std::string_view line )
    {
        own();
        m_text += line;
        m_ends.push_back( static_cast<uint32_t>( m_text.size() ) );
    }

    /**
     * @brief Adds a line that lies in a text which stays for as long as the program runs (the built-in files): only its
     *        place is kept. All of these lines come from the same text.
     * @param[in] text  the whole of it
     * @param[in] line  the line, a part of text
     */
    void borrow( std::string_view text, std::string_view line )
    {
        m_base = text.data();
        m_spans.push_back( { static_cast<uint32_t>( line.data() - text.data() ), static_cast<uint32_t>( line.size() ) } );
    }

    /** @return how many lines */
    size_t size() const { return m_base ? m_spans.size() : m_ends.size(); }

    /** @return true if there is none */
    bool empty() const { return size() == 0; }

    /**
     * @brief One line; it stays valid until a line is added.
     * @param[in] i  which
     * @return it (no terminating zero)
     */
    std::string_view operator[]( size_t i ) const
    {
        if ( m_base ) return { m_base + m_spans[i].m_at, m_spans[i].m_length };
        const size_t from = i ? m_ends[i - 1] : 0;
        return std::string_view( m_text ).substr( from, m_ends[i] - from );
    }

    /** @return the first line */
    Iterator begin() const { return { this, 0 }; }

    /** @return behind the last */
    Iterator end() const { return { this, size() }; }

    /** @brief Gives back what is reserved and not used. */
    void shrink_to_fit()
    {
        m_text.shrink_to_fit();
        m_ends.shrink_to_fit();
        m_spans.shrink_to_fit();
    }

    /** @return the memory it takes beside itself (bytes) */
    size_t bytes() const
    {
        return m_text.capacity() + m_ends.capacity() * sizeof( uint32_t ) + m_spans.capacity() * sizeof( Span );
    }

private:
    /** @brief Where a borrowed line lies. */
    struct Span
    {
        uint32_t m_at;       ///< bytes from the text's start
        uint32_t m_length;   ///< and its length
    };

    /** @brief Makes copies of borrowed lines, before one of another text is added. */
    void own()
    {
        if ( !m_base ) return;
        for ( const Span &p : m_spans )
        {
            m_text.append( m_base + p.m_at, p.m_length );
            m_ends.push_back( static_cast<uint32_t>( m_text.size() ) );
        }
        m_base = nullptr;
        m_spans = {};
    }

    const char       *m_base = nullptr;   ///< the text the borrowed lines lie in (nullptr: the lines are its own)
    std::vector<Span> m_spans;            ///< where
    std::string           m_text;   ///< the lines one after the other
    std::vector<uint32_t> m_ends;   ///< per line, where it ends in m_text
};

/** @brief A landmark's shape from data/landmarks/: its name and the lines that build it (ModelsWorld.cpp reads them). */
struct DataShape
{
    std::string              m_name;               ///< what the places call it ("landmark NAME ...")
    TextLines                m_lines;              ///< one primitive or modifier per line
    bool                     m_creature = false;   ///< from data/creatures: it swims (a traffic model too)
    std::vector<std::string>
                m_homes;    ///< its "home" lines: the countries and regions whose places strew it (WorldData.cpp)
    std::string m_litter;   ///< its "litter" line: CHANCE NEAREST FARTHEST [solid] FLEETS, for polluted places
    std::vector<std::string> m_drives;   ///< its "drives" lines: it takes part in the traffic (Drives.h)
};

/**
 * @brief The landmarks of the data files, read once, in the files' order (their variants follow the compiled ones).
 * @return them
 */
const std::vector<DataShape> &dataShapes();

/**
 * @brief How often the data files were read again: what is built from them is built again when it changes.
 * @return the generation (0 at the start)
 */
int dataGeneration();

/**
 * @brief Reads the data files again on their next use: from the folder SUNSTREAK_DATA names, else from a data folder in
 *        the working directory, beside the program or a few folders above either (a build's bin folder), else from the
 *        built-in copies. Nothing may be building from them meanwhile (the world's worker stands still).
 * @param[in] programDir  the program's folder
 * @return the folder they come from (empty: the built-in copies)
 */
std::string reloadData( const std::string &programDir );

/** @brief Something built from the data files: built on first use, and again after reloadData(). */
template <typename T>
class DataCache
{
public:
    /**
     * @brief The value, built if the data changed since.
     * @param[in] build  builds it
     * @return it
     */
    template <typename BuildT>
    const T &get( BuildT build )
    {
        const int g = dataGeneration();
        if ( m_generation.load( std::memory_order_acquire ) != g )
        {
            std::lock_guard<std::mutex> lock( m_mutex );
            if ( m_generation.load( std::memory_order_relaxed ) != g )
            {
                m_value = build();
                m_generation.store( g, std::memory_order_release );
            }
        }
        return m_value;
    }

private:
    T                m_value{};            ///< the value
    std::atomic<int> m_generation{ -1 };   ///< the data generation it was built from
    std::mutex       m_mutex;              ///< one builder at a time
};

/**
 * @brief What a table says of each place, found once and remembered until reloadData(). For lookups that run in every
 *        step or for every strip of land; each thread keeps its own (declare it thread_local).
 */
template <typename T>
class PlaceMemo
{
public:
    /**
     * @brief The value of a place.
     * @param[in] place  its number (PlaceIs::m_key, not negative)
     * @param[in] find   finds it the first time
     * @return it, valid until reloadData()
     */
    template <typename FindT>
    const T &get( int place, FindT find )
    {
        if ( const int g = dataGeneration(); m_generation != g )
        {
            m_known.clear();
            m_generation = g;
        }
        if ( const auto at = m_known.find( place ); at != m_known.end() ) return at->second;
        return m_known.emplace( place, find() ).first->second;
    }

private:
    std::unordered_map<int, T> m_known;             ///< by the place's number
    int                        m_generation = -1;   ///< the data generation they were read from
};

}   // namespace sunstreak
