/**
 * @file Pavement.h
 * @brief What the pavements of a place are laid with (data/pavements.txt), how the choice travels in the ground mesh and
 *        the shader code that draws the pattern.
 * @author Rene Weller
 */
#pragma once

#include "Biome.h"
#include "MeshBuilder.h"

#include <raylib.h>

#include <cstdint>

namespace sunstreak
{

/** @brief The patterns (the shader below counts them in this order). */
enum class PaveE : uint8_t
{
    SLABS,      ///< large granite slabs
    BRICK,      ///< herringbone clinker
    SETTS,      ///< small stones in arcs
    WAVES,      ///< two colours in waves
    HEX,        ///< six-sided stones
    CHECKER,    ///< squares of two colours
    TERRAZZO,   ///< ground stone with chips
    TILES,      ///< coloured cement tiles
    CONCRETE,   ///< large fields with joints and patches
    EARTH,      ///< bare earth with a worn edge
    TIMBER,     ///< a boardwalk
    TACTILE,    ///< slabs with a yellow strip for the blind
    COUNT       ///< the number of patterns
};

/** @brief The pavement of a place. */
struct PavementLook
{
    PaveE m_kind = PaveE::SLABS;                  ///< the pattern
    Color m_a = { 184, 180, 172, 255 };           ///< the ground of the pattern
    Color m_b = { 166, 162, 154, 255 };           ///< what draws it
    Color m_kerb[2] = { { 0, 0, 0, 0 }, { 0, 0, 0, 0 } };   ///< the kerb, stone by stone (alpha 0: the plain stone)
    float m_size = 0.6f;                          ///< the pattern's measure (m)
};

/** @brief After so many metres along a street the pattern's coordinates start again (every pattern is whole there). */
constexpr float PaveWrap = 240.0f;

/**
 * @brief The pavement of a place, worked out once for all of them.
 * @param[in] place  the place (a reference into the table of biomeDef())
 * @return its look
 */
const PavementLook &pavementLook( const BiomeDef &place );

/**
 * @brief How particular the line of data/pavements.txt is that a place has.
 * @param[in] place  the place (a reference into the table of biomeDef())
 * @return how particular the line is (whereRank()), 0 without one
 */
int pavementRank( const BiomeDef &place );

/**
 * @brief How many lines of data/pavements.txt were wrong.
 * @return the number
 */
int pavementErrors();

/**
 * @brief Adds a quad of pavement to the ground: the colour of its ground, the pattern in the material and where each
 *        corner lies in the street's own coordinates.
 * @param[in,out] ground  the ground mesh
 * @param[in]     p       the four corners
 * @param[in]     at      per corner: metres along the street (x) and from the kerb (y)
 * @param[in]     lamp    per corner: how much lamp light falls on it, 0..1
 * @param[in]     look    what it is laid with
 */
void paveQuad( MeshBuilder &ground, const Vector3 p[4], const Vector2 at[4], const float lamp[4], const PavementLook &look );

/** @brief The fragment shader's part for the pavements: paving() returns the colour, in linear light. */
inline const char *PavingGlsl = R"(
float paveHash(vec2 i)
{
    return fract(sin(dot(i, vec2(127.1, 311.7))) * 43758.5453);
}
// A joint round the edges of a cell: f runs 0..1 across it, half is half the joint's width in the same measure.
float paveJoint(vec2 f, vec2 size, float width)
{
    vec2 d = min(f, 1.0 - f) * size;
    return 1.0 - step(width, min(d.x, d.y));
}
vec3 paveColour(float packed565)
{
    float v = floor(packed565 + 0.5);
    float r = floor(v / 2048.0);
    float g = floor((v - r * 2048.0) / 32.0);
    float b = v - r * 2048.0 - g * 32.0;
    return pow(vec3(r / 31.0, g / 63.0, b / 31.0), vec3(2.2));
}
vec3 paving(vec3 a, vec2 mat, vec2 p, vec2 width)
{
    float code = floor(-mat.x + 0.5) - 1000.0;
    float kind = floor(code / 100.0);
    float size = (code - kind * 100.0) * 0.1;
    vec3 b = paveColour(mat.y);
    float px = max(width.x, width.y);
    // Fine things (joints of a centimetre) go first, the pattern itself later: nothing shimmers far off.
    float fine = 1.0 - smoothstep(0.015, 0.06, px);
    float fade = 1.0 - smoothstep(0.2, 0.6, px / size);
    float t = 0.0;      // the share of the second colour
    float mean = 0.0;   // what that share is on average (seen from far)
    float tone = 1.0;
    float joint = 0.0;
    if (kind < 0.5)
    {
        // Slabs in rows along the kerb, every other one moved by half.
        vec2 q = p.yx / vec2(size, size * 1.5);
        q.y += mod(floor(q.x), 2.0) * 0.5;
        vec2 c = floor(q);
        tone = 0.9 + 0.2 * paveHash(c);
        joint = paveJoint(fract(q), vec2(size, size * 1.5), 0.012);
        mean = 0.04;
        t = joint;
    }
    else if (kind < 1.5)
    {
        // Herringbone: bricks two cells long, laid in turn across and along.
        vec2 q = p / size;
        vec2 c = floor(q);
        vec2 f = fract(q);
        float k = mod(c.x - c.y, 4.0);
        float w = 0.012 / size;
        float l = step(f.x, w), r = step(1.0 - w, f.x), d = step(f.y, w), u = step(1.0 - w, f.y);
        vec2 first = c;
        float j;
        if (k < 0.5) j = max(l, max(d, u));
        else if (k < 1.5) { j = max(r, max(d, u)); first.x -= 1.0; }
        else if (k < 2.5) { j = max(l, max(r, u)); first.y -= 1.0; }
        else j = max(l, max(r, d));
        tone = 0.82 + 0.36 * paveHash(first);
        t = j;
        mean = 0.12;
    }
    else if (kind < 2.5)
    {
        // Small stones in fans: the arcs of a scale pattern, size metres wide.
        float w = size, h = size * 0.5;
        float row = floor(p.y / h);
        vec2 at = vec2(0.0);
        float rr = 0.0;
        for (int n = -2; n <= 1; n++)
        {
            float j = row + float(n);
            float shift = mod(j, 2.0) * 0.5;
            float i = floor(p.x / w - shift + 0.5);
            vec2 d = p - vec2((i + shift) * w, j * h);
            if (length(d) <= 0.71 * w) { at = d; rr = length(d); break; }
        }
        float ring = floor(rr / 0.11);
        float turn = atan(at.x, at.y) * (ring + 0.5) * 0.11 / 0.11;
        tone = 0.82 + 0.34 * paveHash(vec2(ring, floor(turn)) + floor(p / w));
        t = max(step(0.82, fract(rr / 0.11)), step(0.86, fract(turn)));
        fade = 1.0 - smoothstep(0.03, 0.09, px);
        mean = 0.3;
    }
    else if (kind < 3.5)
    {
        // Waves running along the street, in two colours of small stones.
        float v = p.y + 0.45 * size * sin(p.x * 6.2831853 / 4.8);
        float s = fract(v / (size * 2.0));
        float e = clamp(width.y / (size * 2.0), 0.001, 0.5);
        t = smoothstep(0.5 - e, 0.5 + e, s) - smoothstep(1.0 - e, 1.0, s);
        vec2 c = floor(p / 0.09);
        tone = 1.0 + (paveHash(c) - 0.5) * 0.3 * fine;
        fade = 1.0 - smoothstep(0.3, 0.8, px / size);
        mean = 0.5;
    }
    else if (kind < 4.5)
    {
        // Six-sided stones.
        vec2 q = p / size;
        vec2 r = vec2(1.0, 1.7320508);
        vec2 h = r * 0.5;
        vec2 c1 = mod(q, r) - h, c2 = mod(q - h, r) - h;
        vec2 g = dot(c1, c1) < dot(c2, c2) ? c1 : c2;
        vec2 ag = abs(g);
        float edge = 0.5 - max(ag.x, dot(ag, vec2(0.5, 0.8660254)));
        t = 1.0 - step(0.015 / size, edge);
        tone = 0.9 + 0.2 * paveHash(floor((q - g) * 2.0 + 0.5));
        mean = 0.08;
    }
    else if (kind < 5.5)
    {
        vec2 c = floor(p / size);
        t = mod(c.x + c.y, 2.0);
        tone = 0.94 + 0.12 * paveHash(c);
        mean = 0.5;
    }
    else if (kind < 6.5)
    {
        // Terrazzo: chips of the second colour and light ones, in large fields.
        vec2 c = floor(p / 0.045);
        float h = paveHash(c);
        t = step(0.72, h);
        tone = 1.0 + step(h, 0.12) * 0.35 * fine;
        fade = fine;
        mean = 0.28;
        joint = paveJoint(fract(p / (size * 2.0)), vec2(size * 2.0), 0.01);
    }
    else if (kind < 7.5)
    {
        // Cement tiles: quarter circles at the corners, a diamond in the middle, turned about from tile to tile.
        vec2 q = p / size;
        vec2 c = floor(q);
        vec2 f = fract(q) - 0.5;
        float corner = step(length(abs(f) - 0.5), 0.3);
        float diamond = step(abs(f.x) + abs(f.y), 0.2);
        t = mod(c.x + c.y, 2.0) < 0.5 ? max(corner, diamond) : corner * (1.0 - step(length(abs(f) - 0.5), 0.18));
        joint = paveJoint(fract(q), vec2(size), 0.006);
        tone = 0.94 + 0.12 * paveHash(c);
        mean = 0.22;
    }
    else if (kind < 8.5)
    {
        // Poured concrete: large fields, some of them patched.
        vec2 q = p / size;
        vec2 c = floor(q);
        float h = paveHash(c);
        tone = 0.92 + 0.16 * h;
        vec2 f = fract(q);
        float patched = step(0.86, paveHash(c + 7.0)) * step(0.2, f.x) * step(f.x, 0.75) * step(0.15, f.y) * step(f.y, 0.6);
        joint = paveJoint(f, vec2(size), 0.012);
        t = max(patched * 0.8, joint);
        tone *= 1.0 + (paveHash(floor(p / 0.06)) - 0.5) * 0.16 * fine;
        mean = 0.06;
    }
    else if (kind < 9.5)
    {
        // Earth: blotches, pebbles, and a worn, darker edge at the kerb.
        vec2 q = p / (size * 0.8);
        vec2 i = floor(q), f = fract(q);
        f = f * f * (3.0 - 2.0 * f);
        vec2 m = mod(i, vec2(300.0, 64.0));
        float n = mix(mix(paveHash(m), paveHash(m + vec2(1.0, 0.0)), f.x),
                      mix(paveHash(m + vec2(0.0, 1.0)), paveHash(m + 1.0), f.x), f.y);
        t = smoothstep(0.35, 0.75, n);
        tone = 1.0 + (paveHash(floor(p / 0.07)) - 0.5) * 0.3 * fine;
        tone *= mix(0.75, 1.0, smoothstep(0.1, 0.45 + 0.3 * n, p.y));
        mean = 0.45;
    }
    else if (kind < 10.5)
    {
        // Planks across the way, each of its own tone.
        float q = p.x / size;
        tone = 0.82 + 0.36 * paveHash(vec2(floor(q), 3.0));
        t = step(fract(q), 0.07);
        tone *= 1.0 + 0.08 * sin(p.y * 40.0 + floor(q) * 9.0) * fine;
        mean = 0.07;
    }
    else
    {
        // Grey slabs with the yellow strip for the blind.
        vec2 q = p / size;
        joint = paveJoint(fract(q), vec2(size), 0.006);
        float strip = step(0.9, p.y) * step(p.y, 1.2);
        float bar = step(0.55, fract((p.y - 0.9) / 0.075));
        t = strip;
        tone = mix(0.93 + 0.14 * paveHash(floor(q)), 1.0 - 0.25 * bar * fine, strip);
        fade = 1.0;
        t = mix(0.0, t, 1.0 - smoothstep(0.1, 0.4, width.y));
    }
    vec3 col = mix(a, b, mix(mean, t, fade));
    col *= mix(1.0, tone, max(fade * 0.7, fine));
    col *= 1.0 - 0.3 * joint * fine;
    return col;
}
)";

}   // namespace sunstreak
