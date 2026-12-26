/**
 * @file VectorFont.cpp
 * @brief The stroke glyphs and their drawing.
 * @author Rene Weller
 */
#include "VectorFont.h"

#include "Lang.h"
#include "MathUtil.h"

#include <rlgl.h>

#include <array>
#include <cmath>
#include <string>
#include <unordered_map>
#include <vector>

namespace sunstreak
{

namespace
{

constexpr float Slant = 0.22f;    ///< italic lean (x per y)
constexpr float Advance = 5.6f;   ///< glyph advance in grid units (glyphs are 4 wide, 6 high)

/** @brief A glyph: polylines on a 4 x 6 grid, y up. */
using GlyphT = std::vector<std::vector<Vector2>>;

/**
 * @brief Parses "x,y x,y | x,y ..." into polylines.
 * @param[in] spec  the outline
 * @return the glyph
 */
GlyphT parse( const char *spec )
{
    GlyphT            g( 1 );
    std::string       token;
    const std::string s = spec;
    size_t            i = 0;
    while ( i <= s.size() )
    {
        const char ch = i < s.size() ? s[i] : ' ';
        if ( ch == '|' )
        {
            g.emplace_back();
        }
        else if ( ch == ' ' )
        {
            if ( !token.empty() )
            {
                const auto comma = token.find( ',' );
                g.back().push_back(
                    Vector2{ std::stof( token.substr( 0, comma ) ), std::stof( token.substr( comma + 1 ) ) } );
                token.clear();
            }
        }
        else
        {
            token += ch;
        }
        ++i;
    }
    return g;
}

/**
 * @brief The glyph table, built once.
 * @return glyphs indexed by ASCII code
 */
const std::array<GlyphT, 128> &glyphs()
{
    static const std::array<GlyphT, 128> table = []
    {
        std::array<GlyphT, 128> t{};
        auto                    set = [&]( char c, const char *spec ) { t[static_cast<size_t>( c )] = parse( spec ); };
        set( '0', "0,1 0,5 1,6 3,6 4,5 4,1 3,0 1,0 0,1 | 1,1.5 3,4.5" );
        set( '1', "1,5 2,6 2,0 | 1,0 3,0" );
        set( '2', "0,5 1,6 3,6 4,5 4,4 0,0 4,0" );
        set( '3', "0,5 1,6 3,6 4,5 4,4 3,3 4,2 4,1 3,0 1,0 0,1 | 1.5,3 3,3" );
        set( '4', "3,0 3,6 0,2 4,2" );
        set( '5', "4,6 0,6 0,3.4 3,3.4 4,2.4 4,1 3,0 1,0 0,1" );
        set( '6', "4,5 3,6 1,6 0,5 0,1 1,0 3,0 4,1 4,2.4 3,3.4 0,3.4" );
        set( '7', "0,6 4,6 4,5 1.5,0" );
        set( '8', "1,3 0,4 0,5 1,6 3,6 4,5 4,4 3,3 1,3 0,2 0,1 1,0 3,0 4,1 4,2 3,3" );
        set( '9', "0,1 1,0 3,0 4,1 4,5 3,6 1,6 0,5 0,3.6 1,2.6 4,2.6" );
        set( 'A', "0,0 0,5 1,6 3,6 4,5 4,0 | 0,3 4,3" );
        set( 'B', "0,0 0,6 3,6 4,5 4,4 3,3 0,3 | 3,3 4,2 4,1 3,0 0,0" );
        set( 'C', "4,5 3,6 1,6 0,5 0,1 1,0 3,0 4,1" );
        set( 'D', "0,0 0,6 3,6 4,5 4,1 3,0 0,0" );
        set( 'E', "4,6 0,6 0,0 4,0 | 0,3 3,3" );
        set( 'F', "4,6 0,6 0,0 | 0,3 3,3" );
        set( 'G', "4,5 3,6 1,6 0,5 0,1 1,0 3,0 4,1 4,3 2.2,3" );
        set( 'H', "0,0 0,6 | 4,0 4,6 | 0,3 4,3" );
        set( 'I', "1,6 3,6 | 2,6 2,0 | 1,0 3,0" );
        set( 'J', "1,6 4,6 4,1 3,0 1,0 0,1" );
        set( 'K', "0,0 0,6 | 4,6 1,3 0,3 | 1,3 4,0" );
        set( 'L', "0,6 0,0 4,0" );
        set( 'M', "0,0 0,6 2,3.5 4,6 4,0" );
        set( 'N', "0,0 0,6 4,0 4,6" );
        set( 'O', "0,1 0,5 1,6 3,6 4,5 4,1 3,0 1,0 0,1" );
        set( 'P', "0,0 0,6 3,6 4,5 4,4 3,3 0,3" );
        set( 'Q', "0,1 0,5 1,6 3,6 4,5 4,1 3,0 1,0 0,1 | 2.6,1.6 4.2,-0.2" );
        set( 'R', "0,0 0,6 3,6 4,5 4,4 3,3 0,3 | 1.6,3 4,0" );
        set( 'S', "4,5 3,6 1,6 0,5 0,4 1,3 3,3 4,2 4,1 3,0 1,0 0,1" );
        set( 'T', "0,6 4,6 | 2,6 2,0" );
        set( 'U', "0,6 0,1 1,0 3,0 4,1 4,6" );
        set( 'V', "0,6 2,0 4,6" );
        set( 'W', "0,6 0.8,0 2,3 3.2,0 4,6" );
        set( 'X', "0,6 4,0 | 4,6 0,0" );
        set( 'Y', "0,6 2,3 4,6 | 2,3 2,0" );
        set( 'Z', "0,6 4,6 0,0 4,0" );
        set( '-', "0.8,3 3.2,3" );
        set( '+', "0.6,3 3.4,3 | 2,1.6 2,4.4" );
        set( '.', "1.9,0 2.1,0" );
        set( ',', "2,0.4 1.4,-0.8" );
        set( ':', "2,1.4 2,1.6 | 2,4.4 2,4.6" );
        set( ';', "2,3.9 2,4.1 | 2,0.9 1.4,-0.3" );
        set( '"', "1.3,6 1.3,4.6 | 2.7,6 2.7,4.6" );
        set( '/', "0.5,0 3.5,6" );
        set( '!', "2,6 2,2 | 2,0.1 2,-0.1" );
        set( '?', "0,5 1,6 3,6 4,5 4,4 2,2.6 2,1.8 | 2,0.1 2,-0.1" );
        set( '%', "0,0 4,6 | 0.6,5.2 0.8,5.2 | 3.2,0.8 3.4,0.8" );
        set( '\'', "2,6 2,4.6" );
        set( '(', "3,6 1.6,4.4 1.6,1.6 3,0" );
        set( ')', "1,6 2.4,4.4 2.4,1.6 1,0" );
        set( '<', "4,5 0.5,3 4,1" );
        set( '>', "0,5 3.5,3 0,1" );
        set( '*', "2,1.5 2,4.5 | 0.7,2.2 3.3,3.8 | 0.7,3.8 3.3,2.2" );
        set( '=', "0.6,2 3.4,2 | 0.6,4 3.4,4" );
        set( '_', "0,-0.6 4,-0.6" );
        set( '#', "1.2,0 1.6,6 | 2.6,0 3,6 | 0,2 4,2 | 0,4 4,4" );
        return t;
    }();
    return table;
}

/**
 * @brief The next character of a UTF-8 text.
 * @param[in]     text  the text
 * @param[in,out] i     where it starts; behind it afterwards
 * @return its code point (a broken byte stands for itself)
 */
uint32_t nextCode( std::string_view text, size_t &i )
{
    const auto first = static_cast<unsigned char>( text[i++] );
    if ( first < 0xC0 ) return first;
    const int more = first < 0xE0 ? 1 : first < 0xF0 ? 2 : 3;
    uint32_t  code = first & ( 0x3F >> more );
    for ( int k = 0; k < more && i < text.size() && ( text[i] & 0xC0 ) == 0x80; ++k )
        code = ( code << 6 ) | ( text[i++] & 0x3F );
    return code;
}

/**
 * @brief The capitals beyond ASCII: a plain letter under its mark (umlauts, accents), and the few letters of their own.
 * @return glyphs by code point, small letters pointing to the capital's
 */
const std::unordered_map<uint32_t, GlyphT> &latinGlyphs()
{
    static const std::unordered_map<uint32_t, GlyphT> table = []
    {
        std::unordered_map<uint32_t, GlyphT> t;
        const char *dots = "1,7.1 1,7.5 | 3,7.1 3,7.5", *acute = "1.6,6.9 2.8,7.9", *grave = "2.4,6.9 1.2,7.9";
        const char *roof = "0.9,6.9 2,7.8 3.1,6.9", *tilde = "0.7,7 1.5,7.6 2.5,7 3.3,7.6";
        const char *caron = "0.9,7.8 2,6.9 3.1,7.8", *ring = "1.5,7 1.5,7.9 2.5,7.9 2.5,7 1.5,7";
        const char *cedilla = "2,0 2.3,-0.8 1.4,-1.3", *bar = "1,7.3 3,7.3", *point = "2,7.1 2,7.5";
        const char *breve = "0.9,7.8 1.6,7 2.4,7 3.1,7.8", *tail = "3,0 2.4,-0.8 3.2,-1.3";
        auto marked = [&]( uint32_t upper, uint32_t lower, char base, const char *mark )
        {
            GlyphT g = glyphs()[static_cast<size_t>( base )];
            for ( auto &line : parse( mark ) ) g.push_back( line );
            t[upper] = g;
            if ( lower ) t[lower] = g;
        };
        auto own = [&]( uint32_t upper, uint32_t lower, const char *spec )
        {
            t[upper] = parse( spec );
            if ( lower ) t[lower] = t[upper];
        };
        // Latin-1: the small letters stand 32 above the capitals.
        const std::pair<uint32_t, std::pair<char, const char *>> latin1[] = {
            { 0xC0, { 'A', grave } }, { 0xC1, { 'A', acute } }, { 0xC2, { 'A', roof } },    { 0xC3, { 'A', tilde } },
            { 0xC4, { 'A', dots } },  { 0xC5, { 'A', ring } },  { 0xC7, { 'C', cedilla } }, { 0xC8, { 'E', grave } },
            { 0xC9, { 'E', acute } }, { 0xCA, { 'E', roof } },  { 0xCB, { 'E', dots } },    { 0xCC, { 'I', grave } },
            { 0xCD, { 'I', acute } }, { 0xCE, { 'I', roof } },  { 0xCF, { 'I', dots } },    { 0xD1, { 'N', tilde } },
            { 0xD2, { 'O', grave } }, { 0xD3, { 'O', acute } }, { 0xD4, { 'O', roof } },    { 0xD5, { 'O', tilde } },
            { 0xD6, { 'O', dots } },  { 0xD9, { 'U', grave } }, { 0xDA, { 'U', acute } },   { 0xDB, { 'U', roof } },
            { 0xDC, { 'U', dots } },  { 0xDD, { 'Y', acute } } };
        for ( const auto &[code, how] : latin1 ) marked( code, code + 32, how.first, how.second );
        // Latin Extended-A: capital and small letter stand side by side.
        marked( 0x100, 0x101, 'A', bar );
        marked( 0x102, 0x103, 'A', breve );
        marked( 0x104, 0x105, 'A', tail );
        marked( 0x106, 0x107, 'C', acute );
        marked( 0x10C, 0x10D, 'C', caron );
        marked( 0x10E, 0x10F, 'D', caron );
        marked( 0x112, 0x113, 'E', bar );
        marked( 0x118, 0x119, 'E', tail );
        marked( 0x11A, 0x11B, 'E', caron );
        marked( 0x11E, 0x11F, 'G', breve );
        marked( 0x12A, 0x12B, 'I', bar );
        marked( 0x130, 0, 'I', point );
        marked( 0x143, 0x144, 'N', acute );
        marked( 0x147, 0x148, 'N', caron );
        marked( 0x14C, 0x14D, 'O', bar );
        marked( 0x158, 0x159, 'R', caron );
        marked( 0x15A, 0x15B, 'S', acute );
        marked( 0x15E, 0x15F, 'S', cedilla );
        marked( 0x160, 0x161, 'S', caron );
        marked( 0x162, 0x163, 'T', cedilla );
        marked( 0x164, 0x165, 'T', caron );
        marked( 0x16A, 0x16B, 'U', bar );
        marked( 0x16E, 0x16F, 'U', ring );
        marked( 0x179, 0x17A, 'Z', acute );
        marked( 0x17B, 0x17C, 'Z', point );
        marked( 0x17D, 0x17E, 'Z', caron );
        marked( 0x218, 0x219, 'S', cedilla );
        marked( 0x21A, 0x21B, 'T', cedilla );
        own( 0x1E9E, 0xDF, "0,0 0,5 1,6 3,6 4,5 4,4.6 2.2,3.2 4,2 4,1 3,0 1.8,0" );   // sharp s, as its capital
        own( 0xC6, 0xE6, "0,0 0,4 2,6 4,6 | 2,6 2,0 4,0 | 0,3 3.5,3" );
        own( 0xD8, 0xF8, "0,1 0,5 1,6 3,6 4,5 4,1 3,0 1,0 0,1 | 0,0 4,6" );
        own( 0x110, 0x111, "0.5,0 0.5,6 3,6 4,5 4,1 3,0 0.5,0 | 0,3 2,3" );
        own( 0x141, 0x142, "0.5,6 0.5,0 4,0 | 0,2.2 2.4,3.8" );
        own( 0x131, 0, "1,6 3,6 | 2,6 2,0 | 1,0 3,0" );
        own( 0xB0, 0, "1.4,4.6 1.4,5.6 2,6 2.6,5.6 2.6,4.6 2,4.2 1.4,4.6" );
        own( 0xB7, 0, "1.9,3 2.1,3" );
        own( 0x2013, 0x2014, "0.3,3 3.7,3" );
        own( 0x2019, 0x2018, "2,6 2,4.6" );
        return t;
    }();
    return table;
}

/**
 * @brief The strokes of a character.
 * @param[in] code  its code point
 * @return them (none for what the font does not have)
 */
const GlyphT &glyphOf( uint32_t code )
{
    static const GlyphT none;
    if ( code >= 'a' && code <= 'z' ) code -= 'a' - 'A';
    if ( code < 128 ) return glyphs()[code];
    const auto at = latinGlyphs().find( code );
    return at == latinGlyphs().end() ? none : at->second;
}

/**
 * @brief Draws the strokes of a text once.
 * @param[in] text   the text
 * @param[in] x      left edge
 * @param[in] y      top of the capitals
 * @param[in] size   cap height
 * @param[in] color  colour
 * @param[in] thick  stroke width in pixels
 * @param[in] round  round joints (off for translucent passes, where overlaps would show as beads)
 */
void strokes( std::string_view text, float x, float y, float size, Color color, float thick, bool round = true )
{
    const float u = size / 6.0f;
    // The joints: small polygons with as few corners as their radius needs (raylib's circles have 36, and they were most
    // of what the HUD cost), each polyline sent as one batch of quads in raylib's own winding: a quad costs four vertices
    // where two triangles cost six, and the corners of a joint need no centre.
    const float r = thick * 0.5f;
    const int   segs = r < 1.5f ? 6 : r < 3.0f ? 8 : r < 6.0f ? 12 : 16;
    Vector2     ring[17];
    for ( int k = 0; k <= segs; ++k )
    {
        const float a = Tau * static_cast<float>( k ) / static_cast<float>( segs );
        ring[k] = Vector2{ std::cos( a ) * r, std::sin( a ) * r };
    }
    float pen = x;
    // Quads join the draw before them, texture and all: it must be the white one.
    rlSetTexture( rlGetTextureIdDefault() );
    for ( size_t at = 0; at < text.size(); )
    {
        {
            for ( const auto &line : glyphOf( nextCode( text, at ) ) )
            {
                const size_t n = line.size();
                rlCheckRenderBatchLimit( static_cast<int>( ( n > 1 ? ( n - 1 ) * 4 : 0 ) +
                                                           ( round ? n * static_cast<size_t>( segs - 2 ) * 2 : 0 ) ) );
                rlBegin( RL_QUADS );
                rlColor4ub( color.r, color.g, color.b, color.a );
                Vector2 prev{};
                for ( size_t i = 0; i < n; ++i )
                {
                    const Vector2 p = { pen + ( line[i].x + line[i].y * Slant ) * u, y + ( 6.0f - line[i].y ) * u };
                    if ( round )
                        // The polygon of the ring's corners, cut into quads that share the first of them.
                        for ( int k = 0; k + 2 < segs; k += 2 )
                            for ( const int corner : { segs, segs - 1 - k, segs - 2 - k, segs - 3 - k } )
                                rlVertex2f( p.x + ring[corner].x, p.y + ring[corner].y );
                    if ( i > 0 )
                    {
                        // The segment from the last point: a quad of two triangles, as DrawLineEx builds it.
                        const Vector2 d = { p.x - prev.x, p.y - prev.y };
                        const float   len = std::sqrt( d.x * d.x + d.y * d.y );
                        if ( len > 0.0f )
                        {
                            const float   s = thick / ( 2.0f * len );
                            const Vector2 h = { -s * d.y, s * d.x };
                            const Vector2 s0 = { prev.x - h.x, prev.y - h.y }, s1 = { prev.x + h.x, prev.y + h.y };
                            const Vector2 s2 = { p.x - h.x, p.y - h.y }, s3 = { p.x + h.x, p.y + h.y };
                            rlVertex2f( s2.x, s2.y );
                            rlVertex2f( s0.x, s0.y );
                            rlVertex2f( s1.x, s1.y );
                            rlVertex2f( s3.x, s3.y );
                        }
                    }
                    prev = p;
                }
                rlEnd();
            }
        }
        pen += Advance * u;
    }
}

}   // namespace

float textStrokes( std::string_view text, std::vector<std::pair<Vector2, Vector2>> &lines )
{
    float pen = 0.0f;
    for ( size_t at = 0; at < text.size(); )
    {
        for ( const auto &line : glyphOf( nextCode( text, at ) ) )
            for ( size_t i = 0; i + 1 < line.size(); ++i )
                lines.push_back( { Vector2{ ( pen + line[i].x ) / 6.0f, line[i].y / 6.0f },
                                   Vector2{ ( pen + line[i + 1].x ) / 6.0f, line[i + 1].y / 6.0f } } );
        pen += Advance;
    }
    return text.empty() ? 0.0f : ( pen - ( Advance - 4.0f ) ) / 6.0f;
}

namespace
{

float g_textScale = 1.0f;   ///< the UI's text scale

/**
 * @brief The width of a text at a size already scaled.
 * @param[in] text  the text
 * @param[in] size  cap height in pixels
 * @return the width in pixels
 */
float rawWidth( std::string_view text, float size )
{
    if ( text.empty() ) return 0.0f;
    const float u = size / 6.0f;
    size_t count = 0;   // characters, not bytes
    for ( const char c : text ) count += ( c & 0xC0 ) != 0x80 ? 1 : 0;
    return ( static_cast<float>( count ) * Advance - ( Advance - 4.0f ) ) * u + 6.0f * Slant * u;
}

}   // namespace

void setTextScale( float scale )
{
    g_textScale = std::clamp( scale, 0.5f, 2.0f );
}

float textScale()
{
    return g_textScale;
}

float textWidth( std::string_view text, float size )
{
    std::string buffer;
    return rawWidth( lang::trLine( text, buffer ), size * g_textScale );
}

void drawText( std::string_view text, float x, float y, float size, Color color, AlignE align, float weight )
{
    std::string buffer;
    text = lang::trLine( text, buffer );
    size *= g_textScale;
    const float w = rawWidth( text, size );
    if ( align == AlignE::CENTER )
        x -= w * 0.5f;
    else if ( align == AlignE::RIGHT )
        x -= w;
    strokes( text, x, y, size, color, std::max( 1.2f, size * weight ) );
}

void drawTextFx( std::string_view text, float x, float y, float size, Color color, AlignE align, float glow )
{
    std::string buffer;
    text = lang::trLine( text, buffer );
    size *= g_textScale;
    const float w = rawWidth( text, size );
    if ( align == AlignE::CENTER )
        x -= w * 0.5f;
    else if ( align == AlignE::RIGHT )
        x -= w;
    const float thick = std::max( 1.2f, size * 0.13f );
    if ( glow > 0.0f )
    {
        Color g = color;
        g.a = static_cast<unsigned char>( 22.0f * glow * static_cast<float>( color.a ) / 255.0f );
        strokes( text, x, y, size, g, thick * 2.6f, false );
        strokes( text, x, y, size, g, thick * 1.7f, false );
    }
    const Color shadow = { 0, 0, 0, static_cast<unsigned char>( 150.0f * static_cast<float>( color.a ) / 255.0f ) };
    strokes( text, x + size * 0.06f, y + size * 0.08f, size, shadow, thick );
    strokes( text, x, y, size, color, thick );
}

}   // namespace sunstreak
