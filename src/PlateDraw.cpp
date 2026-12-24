/**
 * @file PlateDraw.cpp
 * @brief Laying out and building the plates.
 * @author Rene Weller
 */
#include "PlateDraw.h"

#include "Data.h"
#include "MathUtil.h"
#include "Rng.h"
#include "VectorFont.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <unordered_map>

namespace sunstreak
{

namespace
{

/** @brief A segment of a letter. */
using SegmentT = std::pair<Vector2, Vector2>;

/** @brief A traced sign or word (data/plate-glyphs.txt). */
struct Glyph
{
    float                 m_width = 0.0f;   ///< ems
    std::vector<SegmentT> m_lines;          ///< ems, x from the left, y up from the baseline
};

/** @brief The signs by their UTF-8 text. */
using GlyphMapT = std::unordered_map<std::string, Glyph>;

int g_glyphErrors = 0;   ///< unreadable lines at the last read

/**
 * @brief The traced signs.
 * @return them
 */
const GlyphMapT &traced()
{
    static DataCache<GlyphMapT> cache;
    return cache.get(
        []
        {
            constexpr float Unit = 1.0f / 64.0f;
            g_glyphErrors = 0;
            GlyphMapT out;
            for ( const std::string &line : dataLines( dataText( "plate-glyphs.txt" ) ) )
            {
                const std::vector<std::string> f = splitLine( line, '|' );
                if ( f.size() != 3 )
                {
                    ++g_glyphErrors;
                    continue;
                }
                Glyph g;
                g.m_width = static_cast<float>( std::atof( f[1].c_str() ) ) * Unit;
                for ( const std::string &stroke : splitLine( f[2], ';' ) )
                {
                    Vector2 last{};
                    int     n = 0;
                    for ( const std::string &pair : splitLine( stroke, ' ' ) )
                    {
                        const size_t comma = pair.find( ',' );
                        if ( comma == std::string::npos ) continue;
                        const Vector2 p = { static_cast<float>( std::atof( pair.c_str() ) ) * Unit,
                                            static_cast<float>( std::atof( pair.c_str() + comma + 1 ) ) * Unit };
                        if ( n++ ) g.m_lines.push_back( { last, p } );
                        last = p;
                    }
                    if ( n == 1 ) g.m_lines.push_back( { last, last } );   // a dot
                }
                if ( g.m_lines.empty() )
                    ++g_glyphErrors;
                else
                    out.emplace( f[0], std::move( g ) );
            }
            return out;
        } );
}

/**
 * @brief The next code point of a UTF-8 text.
 * @param[in]     s  the text
 * @param[in,out] i  where to read, moved on
 * @return the code point
 */
uint32_t decode( const std::string &s, size_t &i )
{
    const auto c = static_cast<unsigned char>( s[i++] );
    int        more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
    uint32_t   u = more == 3 ? c & 0x07u : more == 2 ? c & 0x0Fu : more == 1 ? c & 0x1Fu : c;
    while ( more-- > 0 && i < s.size() ) u = ( u << 6 ) | ( static_cast<unsigned char>( s[i++] ) & 0x3Fu );
    return u;
}

/** @brief The mark over or under a Latin letter. */
enum class MarkE
{
    NONE,        ///< none
    DIAERESIS,   ///< two dots
    CARON,       ///< a wedge
    ACUTE,       ///< rising
    GRAVE,       ///< falling
    CIRCUMFLEX,  ///< a roof
    TILDE,       ///< a wave
    RING,        ///< a ring
    DOT,         ///< one dot
    BAR,         ///< a stroke through
    SLASH,       ///< a slash through
    CEDILLA,     ///< a tail below
    BREVE,       ///< a bowl
};

/** @brief A Latin letter with a mark, as base and mark. */
struct Accent
{
    uint32_t m_code;   ///< the letter (upper case)
    char     m_base;   ///< the plain letter
    MarkE    m_mark;   ///< its mark
};

/** @brief The letters the game puts marks on. */
constexpr Accent Accents[] = {
    { 0xC0, 'A', MarkE::GRAVE },     { 0xC1, 'A', MarkE::ACUTE },      { 0xC2, 'A', MarkE::CIRCUMFLEX },
    { 0xC3, 'A', MarkE::TILDE },     { 0xC4, 'A', MarkE::DIAERESIS },  { 0xC5, 'A', MarkE::RING },
    { 0xC7, 'C', MarkE::CEDILLA },   { 0xC8, 'E', MarkE::GRAVE },      { 0xC9, 'E', MarkE::ACUTE },
    { 0xCA, 'E', MarkE::CIRCUMFLEX }, { 0xCD, 'I', MarkE::ACUTE },     { 0xCE, 'I', MarkE::CIRCUMFLEX },
    { 0xD1, 'N', MarkE::TILDE },     { 0xD3, 'O', MarkE::ACUTE },      { 0xD4, 'O', MarkE::CIRCUMFLEX },
    { 0xD5, 'O', MarkE::TILDE },     { 0xD6, 'O', MarkE::DIAERESIS },  { 0xD8, 'O', MarkE::SLASH },
    { 0xDA, 'U', MarkE::ACUTE },     { 0xDC, 'U', MarkE::DIAERESIS },  { 0xDD, 'Y', MarkE::ACUTE },
    { 0x102, 'A', MarkE::BREVE },    { 0x104, 'A', MarkE::CEDILLA },   { 0x106, 'C', MarkE::ACUTE },
    { 0x10C, 'C', MarkE::CARON },    { 0x10E, 'D', MarkE::CARON },     { 0x110, 'D', MarkE::BAR },
    { 0x118, 'E', MarkE::CEDILLA },  { 0x11A, 'E', MarkE::CARON },     { 0x11E, 'G', MarkE::BREVE },
    { 0x130, 'I', MarkE::DOT },      { 0x141, 'L', MarkE::SLASH },     { 0x143, 'N', MarkE::ACUTE },
    { 0x147, 'N', MarkE::CARON },    { 0x158, 'R', MarkE::CARON },     { 0x15A, 'S', MarkE::ACUTE },
    { 0x15E, 'S', MarkE::CEDILLA },  { 0x160, 'S', MarkE::CARON },     { 0x164, 'T', MarkE::CARON },
    { 0x16E, 'U', MarkE::RING },     { 0x179, 'Z', MarkE::ACUTE },     { 0x17B, 'Z', MarkE::DOT },
    { 0x17D, 'Z', MarkE::CARON },    { 0x218, 'S', MarkE::CEDILLA },   { 0x21A, 'T', MarkE::CEDILLA },
};

/**
 * @brief The upper case of a Latin letter beyond ASCII, as far as the accents go.
 * @param[in] u  the code point
 * @return its capital
 */
uint32_t capital( uint32_t u )
{
    if ( u >= 0xE0 && u <= 0xFE && u != 0xF7 ) return u - 0x20;
    if ( u >= 0x100 && u < 0x17F && u != 0x131 ) return u & ~1u;
    return u;
}

/**
 * @brief The accented letter of a code point.
 * @param[in] u  the code point
 * @return it, or nullptr
 */
const Accent *accentOf( uint32_t u )
{
    const uint32_t c = capital( u );
    for ( const Accent &a : Accents )
        if ( a.m_code == u || a.m_code == c ) return &a;
    return nullptr;
}

/**
 * @brief Whether a letter reads from right to left when it stands alone on a plate.
 * @param[in] u  the code point
 * @return true for Arabic and Hebrew letters (not their digits)
 */
bool rightToLeft( uint32_t u )
{
    return ( u >= 0x05D0 && u <= 0x05EA ) || ( u >= 0x0621 && u <= 0x064A ) || ( u >= 0x066E && u <= 0x06D3 );
}

/** @brief A piece of a line: letters, a gap or the seal's room. */
struct Item
{
    std::vector<SegmentT> m_lines;        ///< in cap heights, x from the item's left, y from the baseline
    float                 m_width = 0;    ///< cap heights
    bool                  m_traced = false;   ///< a traced sign: thinner strokes
    bool                  m_seal = false;     ///< where the seal goes
};

/**
 * @brief A traced glyph fitted to the cap height.
 * @param[in] g  the glyph
 * @return the item
 */
Item fitted( const Glyph &g )
{
    Item  it;
    float lo = 1e9f, hi = -1e9f;
    for ( const SegmentT &s : g.m_lines )
    {
        lo = std::min( { lo, s.first.y, s.second.y } );
        hi = std::max( { hi, s.first.y, s.second.y } );
    }
    // An em of 0.8 makes a capital's height; taller words shrink; the ink sits in the middle of the line.
    const float k = std::min( 1.25f, 1.25f / std::max( 0.01f, ( hi - lo ) / 0.85f ) );
    const float shift = 0.5f - ( lo + hi ) * 0.5f * k;
    for ( const SegmentT &s : g.m_lines )
        it.m_lines.push_back( { { s.first.x * k, s.first.y * k + shift }, { s.second.x * k, s.second.y * k + shift } } );
    it.m_width = g.m_width * k + 0.12f;
    it.m_traced = true;
    return it;
}

/**
 * @brief The marks of an accented letter.
 * @param[in,out] it    the letter's item
 * @param[in]     mark  which
 */
void addMark( Item &it, MarkE mark )
{
    auto line = [&]( float x0, float y0, float x1, float y1 ) { it.m_lines.push_back( { { x0, y0 }, { x1, y1 } } ); };
    constexpr float m = 0.333f, lo = 1.14f, hi = 1.32f;
    switch ( mark )
    {
    case MarkE::DIAERESIS:
        line( 0.17f, 1.22f, 0.2f, 1.22f );
        line( 0.47f, 1.22f, 0.5f, 1.22f );
        break;
    case MarkE::CARON: line( 0.18f, hi, m, lo ), line( m, lo, 0.49f, hi ); break;
    case MarkE::CIRCUMFLEX: line( 0.18f, lo, m, hi ), line( m, hi, 0.49f, lo ); break;
    case MarkE::ACUTE: line( 0.28f, lo, 0.46f, hi ); break;
    case MarkE::GRAVE: line( 0.38f, lo, 0.2f, hi ); break;
    case MarkE::TILDE: line( 0.14f, lo, 0.27f, hi ), line( 0.27f, hi, 0.4f, lo ), line( 0.4f, lo, 0.53f, hi ); break;
    case MarkE::RING:
        line( 0.24f, 1.22f, m, hi ), line( m, hi, 0.43f, 1.22f ), line( 0.43f, 1.22f, m, lo ), line( m, lo, 0.24f, 1.22f );
        break;
    case MarkE::DOT: line( 0.31f, 1.22f, 0.36f, 1.22f ); break;
    case MarkE::BAR: line( -0.1f, 0.5f, 0.3f, 0.5f ); break;
    case MarkE::SLASH: line( 0.0f, 0.1f, 0.66f, 0.9f ); break;
    case MarkE::CEDILLA: line( m, 0.0f, m, -0.12f ), line( m, -0.12f, 0.2f, -0.24f ); break;
    case MarkE::BREVE: line( 0.18f, hi, 0.27f, lo ), line( 0.27f, lo, 0.4f, lo ), line( 0.4f, lo, 0.49f, hi ); break;
    default: break;
    }
}

/**
 * @brief The pieces of a line of text.
 * @param[in]  text     UTF-8, with the seal's marker
 * @param[out] items    the pieces
 * @return false if a sign cannot be drawn (it is left out)
 */
bool itemsOf( const std::string &text, std::vector<Item> &items )
{
    bool ok = true;
    auto latin = [&]( char c, MarkE mark )
    {
        Item it;
        // The display's zero is crossed out; a plate's is a narrow O.
        const char drawn = c == '0' ? 'O' : c;
        textStrokes( std::string_view( &drawn, 1 ), it.m_lines );
        if ( c == '0' )
            for ( SegmentT &s : it.m_lines ) s.first.x *= 0.84f, s.second.x *= 0.84f;
        it.m_width = c == '0' ? 0.79f : c == '-' || c == '.' || c == ':' || c == 'I' || c == '1' ? 0.66f : 0.9f;
        if ( c == '.' || c == ':' )
        {
            for ( SegmentT &s : it.m_lines ) s.first.x -= 0.15f, s.second.x -= 0.15f;
            it.m_width = 0.4f;
        }
        addMark( it, mark );
        items.push_back( std::move( it ) );
    };
    for ( size_t i = 0; i < text.size(); )
    {
        const auto c = static_cast<unsigned char>( text[i] );
        if ( c == static_cast<unsigned char>( PlateSeal ) || c == ' ' )
        {
            Item it;
            it.m_seal = c != ' ';
            it.m_width = it.m_seal ? 0.75f : 0.45f;
            items.push_back( it );
            ++i;
            continue;
        }
        if ( c < 0x80 )
        {
            if ( c >= 0x20 ) latin( static_cast<char>( c >= 'a' && c <= 'z' ? c - 32 : c ), MarkE::NONE );
            ++i;
            continue;
        }
        // A run beyond ASCII: a whole word where it was traced as one (joined scripts), else sign by sign.
        size_t end = i;
        while ( end < text.size() && static_cast<unsigned char>( text[end] ) >= 0x80 ) ++end;
        const std::string run = text.substr( i, end - i );
        i = end;
        if ( const auto whole = traced().find( run ); whole != traced().end() )
        {
            items.push_back( fitted( whole->second ) );
            continue;
        }
        const size_t first = items.size();
        bool         backwards = false;
        for ( size_t k = 0; k < run.size(); )
        {
            const size_t   from = k;
            const uint32_t u = decode( run, k );
            if ( const Accent *a = accentOf( u ) )
                latin( a->m_base, a->m_mark );
            else if ( const auto g = traced().find( run.substr( from, k - from ) ); g != traced().end() )
            {
                items.push_back( fitted( g->second ) );
                backwards = backwards || rightToLeft( u );
            }
            else
                ok = false;
        }
        if ( backwards ) std::reverse( items.begin() + static_cast<std::ptrdiff_t>( first ), items.end() );
    }
    return ok;
}

/**
 * @brief Drops the corners of the small letters of a small line.
 * @param[in,out] lines  segments of one letter, chained where they follow each other
 * @param[in]     eps    how far a point may be off (cap heights)
 */
void coarsen( std::vector<SegmentT> &lines, float eps )
{
    std::vector<SegmentT> out;
    for ( const SegmentT &s : lines )
    {
        if ( !out.empty() && out.back().second.x == s.first.x && out.back().second.y == s.first.y )
        {   // Joined to the last: one segment for both where the corner barely shows.
            const Vector2 a = out.back().first, b = s.first, c = s.second;
            const float   dx = c.x - a.x, dy = c.y - a.y, len = std::sqrt( dx * dx + dy * dy );
            if ( len > 1e-4f && std::abs( dx * ( a.y - b.y ) - dy * ( a.x - b.x ) ) / len < eps )
            {
                out.back().second = c;
                continue;
            }
        }
        out.push_back( s );
    }
    lines = std::move( out );
}

/** @brief Draws on a plate in its own two dimensions: u to the viewer's right, v up, both from the middle. */
struct Painter
{
    MeshBuilder &m_out;          ///< the triangles
    float        m_glow = 0.1f;  ///< how much it lights itself

    /**
     * @brief A point of the plate.
     * @param[in] u  to the right
     * @param[in] v  up
     * @param[in] z  in front (negative)
     * @return in the mesh
     */
    static Vector3 at( float u, float v, float z ) { return Vector3{ -u, v, z }; }

    /**
     * @brief A triangle, its corners anticlockwise as the viewer sees them.
     * @param[in] a  a corner
     * @param[in] b  the next
     * @param[in] c  the last
     * @param[in] z  in front
     * @param[in] col its colour
     */
    void tri( Vector2 a, Vector2 b, Vector2 c, float z, Color col ) const
    {
        m_out.tri( at( a.x, a.y, z ), at( b.x, b.y, z ), at( c.x, c.y, z ), col, Mat{ m_glow, 0.0f } );
    }

    /**
     * @brief A rectangle.
     * @param[in] u0   left
     * @param[in] v0   bottom
     * @param[in] u1   right
     * @param[in] v1   top
     * @param[in] z    in front
     * @param[in] col  its colour
     */
    void rect( float u0, float v0, float u1, float v1, float z, Color col ) const
    {
        tri( { u0, v0 }, { u1, v0 }, { u1, v1 }, z, col );
        tri( { u0, v0 }, { u1, v1 }, { u0, v1 }, z, col );
    }

    /**
     * @brief A round disc or a part of it.
     * @param[in] c      its middle
     * @param[in] r      its radius
     * @param[in] from   the angle it starts at
     * @param[in] sweep  how far it goes
     * @param[in] n      its triangles
     * @param[in] z      in front
     * @param[in] col    its colour
     */
    void disc( Vector2 c, float r, float from, float sweep, int n, float z, Color col ) const
    {
        for ( int k = 0; k < n; ++k )
        {
            const float a = from + sweep * static_cast<float>( k ) / static_cast<float>( n ),
                        b = from + sweep * static_cast<float>( k + 1 ) / static_cast<float>( n );
            tri( c, { c.x + std::cos( a ) * r, c.y + std::sin( a ) * r },
                 { c.x + std::cos( b ) * r, c.y + std::sin( b ) * r }, z, col );
        }
    }

    /**
     * @brief A stroke with square ends.
     * @param[in] a      from
     * @param[in] b      to
     * @param[in] thick  its width
     * @param[in] z      in front
     * @param[in] col    its colour
     */
    void stroke( Vector2 a, Vector2 b, float thick, float z, Color col ) const
    {
        float dx = b.x - a.x, dy = b.y - a.y, len = std::sqrt( dx * dx + dy * dy );
        if ( len > 1e-5f )
            dx /= len, dy /= len;
        else
            dx = 1.0f, dy = 0.0f;
        const float   e = thick * 0.4f, h = thick * 0.5f;
        const Vector2 p = { a.x - dx * e, a.y - dy * e }, q = { b.x + dx * e, b.y + dy * e };
        const Vector2 n = { -dy * h, dx * h };
        tri( { p.x - n.x, p.y - n.y }, { q.x - n.x, q.y - n.y }, { q.x + n.x, q.y + n.y }, z, col );
        tri( { p.x - n.x, p.y - n.y }, { q.x + n.x, q.y + n.y }, { p.x + n.x, p.y + n.y }, z, col );
    }
};

/**
 * @brief Writes a text into a box.
 * @param[in] paint  the plate
 * @param[in] text   UTF-8
 * @param[in] u0     the box's left
 * @param[in] u1     its right
 * @param[in] mid    its middle height
 * @param[in] cap    the letters' height at most
 * @param[in] z      in front
 * @param[in] ink    their colour
 * @param[in] budget how many triangles the strokes may take
 * @param[out] seal  where the seal's room came to lie (unchanged without one)
 */
void writeText( const Painter &paint, const std::string &text, float u0, float u1, float mid, float cap, float z,
                Color ink, int budget, Vector2 *seal = nullptr )
{
    std::vector<Item> items;
    itemsOf( text, items );
    float width = 0.0f;
    for ( const Item &it : items ) width += it.m_width;
    if ( items.empty() || width <= 0.0f ) return;
    // Plate letters are narrow and tall: a long text is squeezed sideways first, then made lower.
    const float room = u1 - u0;
    const float sx = std::min( cap, room / width ), sy = std::min( cap, sx * 1.6f );
    const bool  little = sy < 0.04f;
    int         segments = 0;
    for ( Item &it : items )
    {
        if ( little ) coarsen( it.m_lines, 0.13f );
        segments += static_cast<int>( it.m_lines.size() );
    }
    // Too many strokes: the shortest of the traced signs go.
    float shortest = 0.0f;
    if ( segments * 2 > budget )
    {
        std::vector<float> lengths;
        for ( const Item &it : items )
            for ( const SegmentT &s : it.m_lines )
                lengths.push_back( it.m_traced ? std::hypot( s.second.x - s.first.x, s.second.y - s.first.y ) : 1e9f );
        std::sort( lengths.begin(), lengths.end() );
        const size_t drop = std::min( lengths.size() - 1, lengths.size() - static_cast<size_t>( std::max( 0, budget / 2 ) ) );
        shortest = std::min( lengths[drop], 0.16f );
    }
    float pen = ( u0 + u1 ) * 0.5f - width * sx * 0.5f;
    for ( const Item &it : items )
    {
        if ( it.m_seal && seal ) *seal = { pen + it.m_width * sx * 0.5f, mid };
        const float thick = std::max( 0.0018f, std::min( sy * ( it.m_traced ? 0.09f : 0.135f ), sx * 0.15f ) );
        const float left = pen + ( it.m_width - ( it.m_traced ? it.m_width - 0.12f : 0.667f ) ) * 0.5f * sx;
        for ( const SegmentT &s : it.m_lines )
        {
            if ( it.m_traced && shortest > 0.0f &&
                 std::hypot( s.second.x - s.first.x, s.second.y - s.first.y ) <= shortest )
                continue;
            float x0 = s.first.x, x1 = s.second.x;
            if ( !it.m_traced && it.m_width < 0.5f ) x0 += 0.1f, x1 += 0.1f;
            paint.stroke( { left + x0 * sx, mid - sy * 0.5f + s.first.y * sy },
                          { left + x1 * sx, mid - sy * 0.5f + s.second.y * sy }, thick, z, ink );
        }
        pen += it.m_width * sx;
    }
}

/**
 * @brief The first decoration of a type.
 * @param[in] style  the line
 * @param[in] type   which
 * @return it, or nullptr
 */
const PlateDecor *decorOf( const PlateStyle &style, PlateDecorE type )
{
    for ( const PlateDecor &d : style.m_decor )
        if ( d.m_type == type ) return &d;
    return nullptr;
}

/**
 * @brief The inspection disc's colour.
 * @param[in] year  the year it is due
 * @return its colour
 */
Color inspectionColor( int year )
{
    static const Color colors[6] = { { 140, 90, 50, 255 }, { 236, 120, 160, 255 }, { 60, 150, 70, 255 },
                                     { 238, 130, 30, 255 }, { 40, 100, 190, 255 }, { 240, 200, 30, 255 } };
    return colors[( ( year % 6 ) + 6 - 2022 % 6 ) % 6];
}

/**
 * @brief A faint picture behind the letters.
 * @param[in] paint  the plate
 * @param[in] name   which
 * @param[in] c      its colour, mixed with the face already
 * @param[in] hw     half the plate's width
 * @param[in] hh     half its height
 */
void motif( const Painter &paint, const std::string &name, Color c, float hw, float hh )
{
    constexpr float z = -0.0112f;
    const float     b = -hh * 0.85f;
    auto            tri = [&]( float au, float av, float bu, float bv, float cu, float cv )
    { paint.tri( { au * hw, av * hh }, { bu * hw, bv * hh }, { cu * hw, cv * hh }, z, c ); };
    if ( name == "sun" )
        paint.disc( { 0.0f, -hh * 0.15f }, hh * 0.6f, 0.0f, Tau, 12, z, c );
    else if ( name == "mountain" || name == "hills" )
    {
        const float top = name == "hills" ? -0.2f : 0.35f;
        tri( -0.9f, -0.85f, -0.05f, -0.85f, -0.5f, top );
        tri( -0.3f, -0.85f, 0.8f, -0.85f, 0.25f, top - 0.2f );
    }
    else if ( name == "wave" )
        for ( int k = 0; k < 4; ++k )
        {
            const float u = -0.9f + 0.45f * static_cast<float>( k );
            tri( u, -0.85f, u + 0.45f, -0.85f, u + 0.2f, -0.35f );
        }
    else if ( name == "star" )
    {
        const float r = hh * 0.65f;
        for ( int k = 0; k < 5; ++k )
        {
            const float a = Tau * ( 0.25f + static_cast<float>( k ) / 5.0f );
            paint.tri( { std::cos( a - 0.6f ) * r * 0.4f, std::sin( a - 0.6f ) * r * 0.4f },
                       { std::cos( a ) * r, std::sin( a ) * r },
                       { std::cos( a + 0.6f ) * r * 0.4f, std::sin( a + 0.6f ) * r * 0.4f }, z, c );
        }
        paint.disc( { 0, 0 }, r * 0.4f, 0.0f, Tau, 5, z, c );
    }
    else if ( name == "tree" || name == "maple" || name == "palm" || name == "cactus" )
    {
        paint.rect( -hh * 0.06f, b, hh * 0.06f, 0.0f, z, c );
        if ( name == "tree" )
        {
            paint.tri( { -hh * 0.5f, -hh * 0.3f }, { hh * 0.5f, -hh * 0.3f }, { 0, hh * 0.75f }, z, c );
        }
        else if ( name == "maple" )
        {
            paint.disc( { 0, hh * 0.1f }, hh * 0.45f, 0.0f, Tau, 7, z, c );
            paint.tri( { -hh * 0.2f, hh * 0.3f }, { hh * 0.2f, hh * 0.3f }, { 0, hh * 0.8f }, z, c );
        }
        else if ( name == "palm" )
            for ( int k = 0; k < 5; ++k )
            {
                const float a = Tau * ( 0.02f + 0.115f * static_cast<float>( k ) );
                paint.tri( { 0, -hh * 0.1f }, { std::cos( a ) * hh * 0.75f, std::sin( a ) * hh * 0.6f },
                           { std::cos( a + 0.2f ) * hh * 0.35f, std::sin( a + 0.2f ) * hh * 0.4f }, z, c );
            }
        else
        {
            paint.rect( -hh * 0.12f, 0.0f, hh * 0.12f, hh * 0.65f, z, c );
            paint.rect( -hh * 0.45f, -hh * 0.2f, -hh * 0.3f, hh * 0.3f, z, c );
            paint.rect( -hh * 0.3f, -hh * 0.2f, -hh * 0.1f, -hh * 0.06f, z, c );
            paint.rect( hh * 0.3f, 0.0f, hh * 0.45f, hh * 0.45f, z, c );
            paint.rect( hh * 0.1f, 0.0f, hh * 0.3f, hh * 0.14f, z, c );
        }
    }
}

/**
 * @brief Two colours mixed.
 * @param[in] a  the first
 * @param[in] b  the second
 * @param[in] t  how much of the second
 * @return the mix
 */
Color mix( Color a, Color b, float t )
{
    auto m = [t]( unsigned char x, unsigned char y )
    { return static_cast<unsigned char>( static_cast<float>( x ) + ( static_cast<float>( y ) - static_cast<float>( x ) ) * t ); };
    return Color{ m( a.r, b.r ), m( a.g, b.g ), m( a.b, b.b ), 255 };
}

/**
 * @brief How wide a band at a side is, and how high one at the top or bottom.
 * @param[in] size  the plate's size
 * @return width of a side band, height of a flat one
 */
Vector2 bandSize( Vector2 size )
{
    return { size.x * ( size.x > size.y * 3.0f ? 0.092f : 0.13f ), size.y * 0.21f };
}

}   // namespace

Vector2 plateSize( PlateShapeE shape )
{
    static constexpr Vector2 sizes[] = { { 0.52f, 0.11f }, { 0.305f, 0.152f }, { 0.33f, 0.165f },
                                         { 0.44f, 0.14f }, { 0.34f, 0.22f },   { 0.2f, 0.2f } };
    return sizes[static_cast<size_t>( shape )];
}

void buildPlate( MeshBuilder &out, const Plate &plate, bool rear, float glow )
{
    const PlateStyle &style = plateStyle( plate.m_style );
    const Vector2     size = plateSize( plate.m_shape );
    const float       hw = size.x * 0.5f, hh = size.y * 0.5f;
    const Painter     paint{ out, glow };
    const size_t      start = out.triangleCount();
    const Color       face = rear ? style.m_rear : style.m_face;
    const Color       ink = style.m_ink;
    out.box( Vector3{ 0, 0, 0 }, Vector3{ hw, hh, 0.01f }, face, Mat{ glow, 0.0f } );
    if ( style.m_hasFade )
        for ( int k = 0; k < 3; ++k )
        {
            const float v = -hh + size.y * static_cast<float>( k ) / 3.0f;
            paint.rect( -hw, v, hw, v + size.y / 3.0f, -0.0108f, mix( face, style.m_fade, static_cast<float>( k ) / 2.0f ) );
        }
    if ( const PlateDecor *m = decorOf( style, PlateDecorE::MOTIF ) )
        motif( paint, m->m_text, mix( face, m->m_color, 0.4f ), hw, hh );

    // What the sides take away from the text.
    float left = -hw + size.x * 0.035f, right = hw - size.x * 0.035f, bottom = -hh * 0.92f, top = hh * 0.92f;
    const Vector2     band = bandSize( size );
    const PlateDecor *code = decorOf( style, PlateDecorE::CODE );
    bool              codeDrawn = false;
    // A sticker in the corner keeps what is written along the top clear of it.
    const PlateDecor *sticker = decorOf( style, PlateDecorE::STICKER );
    const bool        corner = sticker && sticker->m_side == PlateSideE::CORNER;
    const float       clear = corner ? hw - size.y * 0.17f - size.x * 0.05f : hw * 0.9f;
    for ( const PlateDecor &d : style.m_decor )
    {
        if ( d.m_type != PlateDecorE::BAND ) continue;
        const bool  side = d.m_side == PlateSideE::LEFT || d.m_side == PlateSideE::RIGHT;
        const float u0 = d.m_side == PlateSideE::RIGHT ? hw - band.x : -hw, u1 = d.m_side == PlateSideE::LEFT ? -hw + band.x : hw;
        const float v0 = d.m_side == PlateSideE::TOP ? hh - band.y : -hh, v1 = d.m_side == PlateSideE::BOTTOM ? -hh + band.y : hh;
        paint.rect( u0, v0, u1, v1, -0.012f, d.m_color );
        const bool  holdsCode = code && code->m_side == d.m_side && !plate.m_code.empty();
        const float mid = ( u0 + u1 ) * 0.5f;
        if ( side )
        {
            left = d.m_side == PlateSideE::LEFT ? u1 + size.x * 0.018f : left;
            right = d.m_side == PlateSideE::RIGHT ? u0 - size.x * 0.018f : right;
            const float cap = std::min( band.x * 0.55f, size.y * 0.24f );
            if ( d.m_stars )
                for ( int k = 0; k < 8; ++k )
                {
                    const float a = Tau * static_cast<float>( k ) / 8.0f, r = std::min( band.x * 0.3f, hh * 0.34f );
                    const Vector2 c = { mid + std::cos( a ) * r, hh * 0.42f + std::sin( a ) * r };
                    const float   s = r * 0.17f;
                    paint.tri( { c.x - s, c.y - s * 0.6f }, { c.x + s, c.y - s * 0.6f }, { c.x, c.y + s }, -0.0135f,
                               Color{ 250, 204, 0, 255 } );
                }
            if ( !d.m_text.empty() )
                writeText( paint, d.m_text, u0 + 0.004f, u1 - 0.004f, holdsCode ? hh * 0.45f : -hh * 0.48f, cap, -0.0135f,
                           d.m_ink, 60 );
            if ( holdsCode )
            {
                writeText( paint, plate.m_code, u0 + 0.003f, u1 - 0.003f, d.m_text.empty() ? -hh * 0.35f : -hh * 0.45f,
                           size.y * 0.34f, -0.0135f, d.m_ink, 60 );
                codeDrawn = true;
            }
        }
        else
        {
            top = d.m_side == PlateSideE::TOP ? v0 - size.y * 0.02f : top;
            bottom = d.m_side == PlateSideE::BOTTOM ? v1 + size.y * 0.02f : bottom;
            const std::string &text = holdsCode && d.m_text.empty() ? plate.m_code : d.m_text;
            codeDrawn = codeDrawn || holdsCode;
            if ( !text.empty() )
                writeText( paint, text, -clear, clear, ( v0 + v1 ) * 0.5f, band.y * 0.68f, -0.0135f, d.m_ink, 110 );
        }
    }
    if ( code && !codeDrawn && !plate.m_code.empty() )
    {   // No band for it: room of its own at its side, set off by a thin line.
        const float w = size.x * 0.17f;
        if ( code->m_side == PlateSideE::LEFT || code->m_side == PlateSideE::RIGHT )
        {
            const bool  r = code->m_side == PlateSideE::RIGHT;
            const float u0 = r ? right - w : left, u1 = r ? right : left + w;
            writeText( paint, plate.m_code, u0, u1, hh * 0.18f, size.y * 0.45f, -0.0135f, ink, 80 );
            const float edge = r ? u0 - size.x * 0.012f : u1 + size.x * 0.012f;
            paint.rect( edge - 0.0016f, -hh * 0.86f, edge + 0.0016f, hh * 0.86f, -0.0125f, ink );
            if ( r )
                right = edge - size.x * 0.012f;
            else
                left = edge + size.x * 0.012f;
        }
        else
        {
            const float v = code->m_side == PlateSideE::TOP ? top - size.y * 0.1f : bottom + size.y * 0.1f;
            writeText( paint, plate.m_code, left, right, v, size.y * 0.18f, -0.0135f, ink, 80 );
            if ( code->m_side == PlateSideE::TOP )
                top = v - size.y * 0.13f;
            else
                bottom = v + size.y * 0.13f;
        }
    }
    for ( const PlateDecor &d : style.m_decor )
    {
        if ( d.m_type == PlateDecorE::STRIPE )
        {
            const bool  up = d.m_side == PlateSideE::TOP;
            const float t = size.y * 0.07f, v = up ? top - t : bottom;
            paint.rect( -hw, v, hw, v + t, -0.0122f, d.m_color );
            if ( up )
                top = v - size.y * 0.03f;
            else
                bottom = v + t + size.y * 0.03f;
        }
        else if ( d.m_type == PlateDecorE::SHIELD )
        {
            const bool  r = d.m_side == PlateSideE::RIGHT;
            const float w = std::min( size.y * 0.44f, size.x * 0.085f ), u = r ? right - w : left, v = -w * 0.65f;
            const Color second = d.m_colors[d.m_colors.size() > 1 ? 1 : 0];
            paint.rect( u, v + w * 0.45f, u + w, v + w * 1.3f, -0.0125f, d.m_colors[0] );
            paint.tri( { u, v + w * 0.45f }, { u + w * 0.5f, v }, { u + w, v + w * 0.45f }, -0.0125f, d.m_colors[0] );
            paint.rect( u + w * 0.38f, v + w * 0.4f, u + w * 0.62f, v + w * 1.15f, -0.013f, second );
            if ( d.m_colors.size() > 2 )
                paint.rect( u + w * 0.15f, v + w * 0.66f, u + w * 0.85f, v + w * 0.89f, -0.0132f, d.m_colors[2] );
            else if ( d.m_colors.size() > 1 )
                paint.rect( u + w * 0.15f, v + w * 0.66f, u + w * 0.85f, v + w * 0.89f, -0.0132f, second );
            if ( r )
                right = u - size.x * 0.018f;
            else
                left = u + w + size.x * 0.018f;
        }
        else if ( d.m_type == PlateDecorE::FLAG )
        {
            const bool  r = d.m_side == PlateSideE::RIGHT, up = d.m_side == PlateSideE::TOP;
            const float w = std::min( size.x * 0.085f, size.y * 0.42f ), h = w * 0.66f;
            const float u = up ? -w * 0.5f : r ? right - w : left, v = up ? top - h : -hh * 0.82f;
            const int   n = static_cast<int>( d.m_colors.size() );
            for ( int k = 0; k < n; ++k )
            {
                const float a = static_cast<float>( k ) / static_cast<float>( n ),
                            b = static_cast<float>( k + 1 ) / static_cast<float>( n );
                const Color c = d.m_colors[static_cast<size_t>( k )];
                if ( d.m_vertical )
                    paint.rect( u + w * a, v, u + w * b, v + h, -0.013f, c );
                else
                    paint.rect( u, v + h * ( 1.0f - b ), u + w, v + h * ( 1.0f - a ), -0.013f, c );
            }
            if ( up )
                top = v - size.y * 0.03f;
            else if ( !code || code->m_side != d.m_side )
            {
                if ( r )
                    right = u - size.x * 0.018f;
                else
                    left = u + w + size.x * 0.018f;
            }
        }
        else if ( d.m_type == PlateDecorE::STICKER )
        {
            const float s = size.y * 0.17f;
            const float u = d.m_side == PlateSideE::LEFT ? -hw + size.x * 0.03f : hw - size.x * 0.03f - s;
            const float v = d.m_side == PlateSideE::CORNER ? hh - s * 1.25f : -hh + s * 0.35f;
            paint.rect( u, v, u + s, v + s, -0.0142f, d.m_color );
            if ( d.m_side == PlateSideE::LEFT ) left = std::max( left, u + s + size.x * 0.015f );
            if ( d.m_side == PlateSideE::RIGHT ) right = std::min( right, u - size.x * 0.015f );
        }
    }
    if ( style.m_hasRim )
    {
        const float t = size.y * 0.05f;
        paint.rect( -hw, hh - t, hw, hh, -0.0128f, style.m_rim );
        paint.rect( -hw, -hh, hw, -hh + t, -0.0128f, style.m_rim );
        paint.rect( -hw, -hh + t, -hw + t, hh - t, -0.0128f, style.m_rim );
        paint.rect( hw - t, -hh + t, hw, hh - t, -0.0128f, style.m_rim );
        top = std::min( top, hh - t * 1.6f );
        bottom = std::max( bottom, -hh + t * 1.6f );
    }

    // The lines of text.
    Vector2     seal{ 1e9f, 0.0f };
    const float room = top - bottom;
    const bool  emboss = decorOf( style, PlateDecorE::EMBOSS ) != nullptr;
    float       heights[2] = { room, 0.0f };
    if ( plate.m_lines == 2 )
    {
        const bool s0 = !plate.m_text[0].empty() && plate.m_text[0][0] == PlateSmall,
                   s1 = !plate.m_text[1].empty() && plate.m_text[1][0] == PlateSmall;
        float      share = s0 ? 0.32f : s1 ? 0.68f : plate.m_shape == PlateShapeE::HALF ? 0.36f : 0.5f;
        heights[0] = room * share;
        heights[1] = room - heights[0];
    }
    float v = top;
    for ( int k = 0; k < plate.m_lines; ++k )
    {
        const std::string &text = plate.m_text[static_cast<size_t>( k )];
        const float        h = heights[k], mid = v - h * 0.5f;
        v -= h;
        const float cap = std::min( h * ( plate.m_lines == 1 ? 0.74f : 0.8f ), size.y * 0.66f );
        const int   used = static_cast<int>( out.triangleCount() - start );
        const int   budget = ( PlateTriangles - used - 24 ) / ( plate.m_lines - k );
        const size_t before = out.triangleCount();
        const bool  under = corner && k == 0 && !text.empty() && text[0] == PlateSmall;
        const float from = under ? std::max( left, -clear ) : left, to = under ? std::min( right, clear ) : right;
        writeText( paint, text, from, to, mid, cap, -0.014f, ink, budget, &seal );
        const int letters = static_cast<int>( out.triangleCount() - before );
        if ( emboss && static_cast<int>( out.triangleCount() - start ) + letters * plate.m_lines + 24 <= PlateTriangles )
        {   // A light edge below and to the right, behind the letters, where the plate can bear it.
            writeText( paint, text, from + 0.0016f, to + 0.0016f, mid - 0.0016f, cap, -0.0136f,
                       mix( face, Color{ 255, 255, 255, 255 }, 0.7f ), budget );
        }
    }
    if ( seal.x < 1e8f )
    {
        const PlateDecor *s = decorOf( style, PlateDecorE::SEAL );
        const bool        tuv = rear && decorOf( style, PlateDecorE::TUV ) != nullptr;
        const float       r = std::min( size.y * 0.16f, size.x * 0.045f );
        const float       v0 = tuv ? seal.y - r * 1.15f : seal.y - ( s ? r * 0.6f : 0.0f );
        if ( s )
        {
            paint.disc( { seal.x, v0 }, r, 0.0f, Tau * 0.5f, 4, -0.0145f, s->m_color );
            paint.disc( { seal.x, v0 }, r, Tau * 0.5f, Tau * 0.5f, 4, -0.0145f, s->m_color2 );
        }
        if ( tuv )
        {
            const Vector2 c = { seal.x, seal.y + r * 1.15f };
            paint.disc( c, r, 0.0f, Tau, 8, -0.0145f, inspectionColor( plate.m_year ) );
            const float a = Tau * ( 0.25f - static_cast<float>( plate.m_month % 12 ) / 12.0f );
            paint.stroke( c, { c.x + std::cos( a ) * r * 0.85f, c.y + std::sin( a ) * r * 0.85f }, r * 0.28f, -0.015f,
                          Color{ 20, 20, 20, 255 } );
        }
    }
}

void buildPlateFar( MeshBuilder &out, const PlateStyle &style, PlateShapeE shape, bool rear )
{
    const Vector2 size = plateSize( shape );
    const float   hw = size.x * 0.5f, hh = size.y * 0.5f;
    const Painter paint{ out, 0.1f };
    paint.rect( -hw, -hh, hw, hh, -0.01f, rear ? style.m_rear : style.m_face );
    float         left = -hw, right = hw, bottom = -hh, top = hh;
    const Vector2 band = bandSize( size );
    int           bands = 0;
    for ( const PlateDecor &d : style.m_decor )
    {
        if ( d.m_type != PlateDecorE::BAND || bands == 2 ) continue;
        ++bands;
        float u0 = -hw, u1 = hw, v0 = -hh, v1 = hh;
        if ( d.m_side == PlateSideE::LEFT ) u1 = left = -hw + band.x;
        if ( d.m_side == PlateSideE::RIGHT ) u0 = right = hw - band.x;
        if ( d.m_side == PlateSideE::TOP ) v0 = top = hh - band.y;
        if ( d.m_side == PlateSideE::BOTTOM ) v1 = bottom = -hh + band.y;
        paint.rect( u0, v0, u1, v1, -0.0125f, d.m_color );
    }
    // Four bars for the letters.
    const float w = ( right - left ) * 0.9f, start = left + ( right - left ) * 0.05f;
    const float mid = ( top + bottom ) * 0.5f, h = ( top - bottom ) * 0.27f;
    for ( int k = 0; k < 4; ++k )
    {
        const float u = start + w * static_cast<float>( k ) * 0.26f;
        paint.rect( u, mid - h, u + w * 0.2f, mid + h, -0.0125f, style.m_ink );
    }
}

void addParkedPlate( MeshBuilder &out, const PlateContext &where, uint64_t seed, bool rear, Vector2 ends, Vector3 spot,
                     float yaw )
{
    const Plate p = plateFor( where, PlateKindE::CAR, seed, 2026 );
    if ( !rear && p.m_frontless ) return;
    MeshBuilder plate;
    buildPlateFar( plate, plateStyle( p.m_style ), p.m_shape, rear );
    const float z = rear ? ends.x - 0.006f : ends.y + 0.006f, up = rear ? 0.52f : 0.44f;
    MeshBuilder local;
    local.append( plate, Vector3{ 0.0f, up, z }, rear ? 0.0f : PI, 1.0f );
    out.append( local, spot, yaw, 1.0f );
}

bool plateCanWrite( const std::string &text )
{
    std::vector<Item> items;
    return itemsOf( text, items );
}

int plateGlyphErrors()
{
    traced();
    return g_glyphErrors;
}

PlateCache::~PlateCache()
{
    clear();
}

void PlateCache::release( Entry &e )
{
    if ( e.m_near.vaoId ) UnloadMesh( e.m_near );
    e.m_near = Mesh{};
    e.m_key = 0;
}

void PlateCache::clear()
{
    for ( Entry &e : m_slots ) release( e );
    for ( Mesh &m : m_far )
        if ( m.vaoId ) UnloadMesh( m );
    m_far.clear();
}

void PlateCache::frame()
{
    ++m_frame;
    m_built = 0;
    if ( m_generation != dataGeneration() )
    {
        clear();
        m_generation = dataGeneration();
    }
    for ( Entry &e : m_slots )
        if ( e.m_key && m_frame - e.m_used > 90 ) release( e );
}

const Mesh *PlateCache::mesh( uint64_t key, BiomeE place, PlateKindE kind, bool rear, bool near, int year )
{
    const uint64_t id = hash64( key * 2 + ( rear ? 1 : 0 ) ) | 1u;
    Entry         *found = nullptr, *spare = &m_slots[0];
    for ( Entry &e : m_slots )
    {
        if ( e.m_key == id )
        {
            found = &e;
            break;
        }
        if ( spare->m_key && ( !e.m_key || e.m_used < spare->m_used ) ) spare = &e;
    }
    if ( !found )
    {
        release( *spare );
        found = spare;
        found->m_key = id;
        found->m_plate = plateFor( place, kind, key, year );
    }
    found->m_used = m_frame;
    const Plate &p = found->m_plate;
    if ( !rear && p.m_frontless ) return nullptr;
    if ( near )
    {
        if ( !found->m_near.vaoId && m_built < PerFrame )
        {
            MeshBuilder mb;
            buildPlate( mb, p, rear );
            found->m_near = mb.upload();
            ++m_built;
        }
        if ( found->m_near.vaoId ) return &found->m_near;
    }
    // The plain form: one for every line, shape and end.
    const size_t shapes = static_cast<size_t>( PlateShapeE::COUNT );
    const size_t at = ( static_cast<size_t>( p.m_style + 1 ) * shapes + static_cast<size_t>( p.m_shape ) ) * 2 + rear;
    if ( at >= m_far.size() ) m_far.resize( at + 1 );
    if ( !m_far[at].vaoId )
    {
        MeshBuilder mb;
        buildPlateFar( mb, plateStyle( p.m_style ), p.m_shape, rear );
        m_far[at] = mb.upload();
    }
    return &m_far[at];
}

}   // namespace sunstreak
