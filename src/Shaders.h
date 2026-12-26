/**
 * @file Shaders.h
 * @brief The GLSL 330 sources: world, sky, particles and the post-processing chain.
 *
 * The world is lit in linear space into a half-float target; bloom, tone mapping, the radial speed blur, grading and
 * FXAA follow. The world shader bends the ground down with distance (a small planet) the way modern takes on the
 * pseudo-3D racers do, which shows more of the road ahead over crests.
 *
 * @author Rene Weller
 */
#pragma once

namespace sunstreak::shaders
{

/** @brief World vertex shader: model transform, the planet bend. */
inline const char *WorldVs = R"(#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexColor;
in vec2 vertexTexCoord2;
in mat4 instanceTransform;
uniform mat4 matModel;
uniform mat4 matView;
uniform mat4 matProjection;
uniform float instanced;
uniform vec3 camPos;
uniform float bend;
uniform float time;
uniform float wind;
uniform vec2 swayOffset;
uniform float objectShade;
uniform float wheelRoll;
uniform float pedStride;
out vec3 vPos;
out vec3 vNormal;
out vec4 vColor;
out vec2 vMat;
out float vShade;
out vec3 vFlat;
out vec2 vPave;
out vec3 vLeaf;
void main()
{
    mat4 model = instanced > 0.5 ? instanceTransform : matModel;
    vec3 lp = vertexPosition;
    vec3 ln = vertexNormal;
    // A pavement (Pavement.h) keeps its place in the street in the second coordinates: no shade, no sway there.
    bool paved = vertexTexCoord.x < -999.5;
    vPave = vertexTexCoord2;
    float sway = paved ? 0.0 : vertexTexCoord2.y;
    if (sway <= -100.0 && wheelRoll != 0.0)
    {
        // A wheel (MeshBuilder::tagWheels): it turns about its axle by the way the vehicle has rolled.
        float code = -sway - 100.0;
        float high = floor(code / 1024.0);
        vec2 axle = vec2(high * 0.005, (code - high * 1024.0) * 0.025 - 12.8);
        float a = wheelRoll / max(axle.x, 0.05);
        float cs = cos(a), sn = sin(a);
        vec2 d = lp.yz - axle;
        lp.yz = axle + vec2(d.x * cs - d.y * sn, d.x * sn + d.y * cs);
        ln.yz = vec2(ln.y * cs - ln.z * sn, ln.y * sn + ln.z * cs);
    }
    else if (sway < -50.0 && sway > -100.0 && pedStride != 0.0)
    {
        // A walker's limb (MeshBuilder::tagLimb): a leg swings about the hip, an arm about the shoulder, the other way.
        float u = -sway - 52.0;
        float limb = floor(u / 7.0);
        float pivot = (u - limb * 7.0) / 3.0;
        float k = limb < 0.5 ? 1.0 : limb < 1.5 ? -1.0 : limb < 2.5 ? -0.8 : limb < 3.5 ? 0.8 : limb < 4.5 ? 0.4 : -0.4;
        float a = pedStride * k;
        float cs = cos(a), sn = sin(a);
        vec2 d = lp.yz - vec2(pivot, 0.0);
        lp.yz = vec2(pivot, 0.0) + vec2(d.x * cs - d.y * sn, d.x * sn + d.y * cs);
        ln.yz = vec2(ln.y * cs - ln.z * sn, ln.y * sn + ln.z * cs);
    }
    vec4 wp = model * vec4(lp, 1.0);
    if (sway > 0.0)
    {
        vec2 wpos = wp.xz + swayOffset;
        float ph = time * 1.7 + dot(wpos, vec2(0.069813, 0.055851));
        wp.x += sway * wind * (sin(ph) * 0.25 + sin(ph * 2.3 + 1.0) * 0.08);
        wp.z += sway * wind * cos(ph * 0.8) * 0.18;
    }
    else if (sway < 0.0 && sway > -50.0)
    {
        // Afloat: it rides the swell, rising and falling, a little later at one end than at the other.
        vec2 wpos = wp.xz + swayOffset;
        wp.y -= sway * 0.2 * sin(time * 1.3 + dot(wpos, vec2(0.069813, 0.055851)));
    }
    vShade = (paved ? 1.0 : vertexTexCoord2.x) * objectShade;
    vFlat = wp.xyz;
    vec2 d = wp.xz - camPos.xz;
    wp.y -= bend * dot(d, d);
    vPos = wp.xyz;
    vNormal = mat3(model) * ln;
    vColor = vertexColor;
    vMat = vertexTexCoord;
    // Where a leaf lies on its mesh, before wind and bend: its pattern stays with it.
    vLeaf = vertexPosition;
    gl_Position = matProjection * matView * wp;
}
)";

/** @brief World fragment shader: sun, ambient, headlights, gloss, emissive, neon grid, fog. */
inline const char *WorldFs = R"(#version 330
in vec3 vPos;
in vec3 vNormal;
in vec4 vColor;
in vec2 vMat;
in float vShade;
in vec3 vFlat;
in vec2 vPave;
in vec3 vLeaf;
vec3 paving(vec3 a, vec2 mat, vec2 p, vec2 width);
uniform mat4 lightVP;
uniform sampler2D shadowMap;
uniform float shadowStrength;
uniform float shadowTexel;
uniform vec3 camPos;
uniform vec3 sunDir;
uniform vec3 sunColor;
uniform vec3 ambTop;
uniform vec3 ambBottom;
uniform vec3 fogColor;
uniform float fogDensity;
uniform float viewDist;
uniform vec3 skyColor;
uniform vec3 headPos;
uniform vec3 headDir;
uniform float headStrength;
uniform float wetness;
uniform float slush;
uniform float groundFog;
uniform float writeMirror;
uniform float flash;
uniform float gridGlow;
uniform vec3 gridColor;
uniform vec2 gridOffset;
uniform float objectAlpha;
uniform float cloudShadow;
uniform vec2 cloudOffset;
uniform float windowGlow;
uniform float time;
uniform vec2 swayOffset;
uniform float grime;
uniform vec3 grimeColor;
uniform float grimeBase;
uniform vec4 splash;   // how much, the front and rear axle (model z), the half width
uniform float airHaze;
out vec4 finalColor;
// The region's air on the haze (data/air.txt): clearer air is clearer everywhere, thicker air thickens only beyond
// 250 m, so that nothing nearer is harder to see (airFogFactor() in Air.cpp is the same rule).
float airThick(float dist)
{
    return 1.0 + (airHaze < 0.0 ? airHaze : airHaze * smoothstep(250.0, 600.0, dist));
}
// A soft blot between -1 and 1 that runs smoothly over a surface: bent waves multiplied.
float leafBlot(vec3 q)
{
    float d = sin(q.x + 1.7 * sin(q.y * 0.71)) * sin(q.y * 0.93 + 1.7 * sin(q.z * 0.67)) * sin(q.z * 1.07 + 1.7 * sin(q.x * 0.83));
    return clamp(d * 2.2, -1.0, 1.0);
}
// The wear of a house's wall: soot, damp streaks, peeled patches and dust. All of it is cheap bent waves that stay
// with the wall; as they come down to pixels they give way to their average, so that nothing shimmers.
vec3 wornWall(vec3 base, vec3 n)
{
    float x = vMat.x - 100.0 + 0.5;
    float code = floor(x / 32.0);
    float h = max(x - 32.0 * code - 0.5, 0.0);
    float below = vColor.a * 25.5;
    float soot = mod(code, 3.0) * 0.5;
    float damp = mod(floor(code / 3.0), 3.0) * 0.5;
    float peel = mod(floor(code / 9.0), 3.0) * 0.5;
    float dust = mod(floor(code / 27.0), 3.0) * 0.5;
    float tone = floor(code / 81.0);
    float pixel = length(camPos - vPos) * 0.0016;
    float near = 1.0 - smoothstep(0.2, 0.5, pixel / 0.5);
    // Along the wall.
    float a = dot(vLeaf.xz, normalize(vec2(-n.z, n.x) + vec2(0.00001, 0.0)));
    float blot = leafBlot(vLeaf * 1.9);
    // Long upright stains anywhere on the wall, for soot and damp.
    float stain = mix(0.3, smoothstep(-0.1, 0.8, leafBlot(vec3(a * 2.3, vLeaf.y * 0.45, a * 0.9))), near);
    if (peel > 0.0)
    {
        // Plaster come off, more near the foot and under the eaves: ragged patches up to a storey high, brick or the old
        // coat showing under it.
        float p = 0.95 * leafBlot(vLeaf * 1.15 + 2.0) + 0.4 * leafBlot(vLeaf.zxy * 3.7 + 2.0) + 0.22 * leafBlot(vLeaf * 12.3);
        float from = 0.98 - 0.42 * peel - 0.3 * (1.0 - smoothstep(0.4, 3.4, h)) - 0.15 * (1.0 - smoothstep(0.3, 2.5, below));
        float aa = max(fwidth(p), 0.01);
        float patchy = mix(0.07 * peel, smoothstep(from - aa, from + aa, p), near);
        vec3 under = leafBlot(vLeaf * 0.43 + 5.0) > 0.0 ? vec3(0.24, 0.1, 0.062) : vec3(0.34, 0.28, 0.19);
        base = mix(base, mix(base, under, 0.85), patchy);
    }
    if (soot > 0.0)
    {
        float eaves = 1.0 - smoothstep(0.3, 4.0, below);
        base = mix(base, vec3(0.07, 0.062, 0.055), soot * (0.2 + 0.32 * eaves + 0.26 * stain));
    }
    if (damp > 0.0)
    {
        // Streaks running down from the top, each as long as it happens to be, stains further down and a dark foot.
        float s = sin(a * 5.3 + 2.0 * sin(a * 2.1)) * sin(a * 1.9 + 1.6 * sin(a * 0.8 + 4.0));
        float len = 2.5 + 8.0 * (0.5 + 0.5 * sin(a * 1.2 + 1.5 * sin(a * 0.45)));
        float fall = 1.0 - smoothstep(0.4 * len, len, below + 0.3 * blot);
        float streak = mix(0.35, smoothstep(-0.05, 0.55, s), near) * fall;
        float foot = 1.0 - smoothstep(0.5, 1.8, h + 0.5 * blot + 0.2 * sin(a * 2.3));
        float wet = clamp(max(max(streak, foot), 0.65 * stain), 0.0, 1.0);
        base = mix(base, base * vec3(0.16, 0.25, 0.17) + vec3(0.008, 0.017, 0.008), min(damp * 1.1, 1.0) * wet);
    }
    if (dust > 0.0)
    {
        // The land's dust: a film all over, thick from the foot up to above the shop fronts, settled in drifts.
        vec3 land = tone < 0.5 ? vec3(0.33, 0.11, 0.045) : tone < 1.5 ? vec3(0.5, 0.29, 0.115) : vec3(0.27, 0.2, 0.125);
        float up = 1.0 - smoothstep(0.6, 5.2, h + 0.9 * blot + 0.4 * sin(a * 3.1));
        base = mix(base, land, min(dust * (0.26 + 0.72 * up + 0.16 * stain), 0.9));
    }
    return base;
}
float roomHash(float n)
{
    return fract(sin(n * 12.9898 + 4.137) * 43758.5453);
}
// The room behind a lit window (MeshBuilder::pane): what the glass's colour is multiplied by at (u, v) of the window.
// From afar, where the details would shimmer, it is the plain colour again.
vec3 roomLight(vec2 uv, float room, float near)
{
    float lamp = roomHash(room), dim = roomHash(room + 71.0), what = roomHash(room + 137.0), where = roomHash(room + 213.0);
    // Warm, neutral and cool lamps; some rooms only dimly lit.
    vec3 c = lamp < 0.5 ? vec3(1.05, 0.95, 0.8) : lamp < 0.78 ? vec3(1.0, 1.02, 1.0) : vec3(0.8, 0.94, 1.15);
    c *= dim < 0.22 ? 0.42 : dim < 0.4 ? 0.72 : 1.0;
    vec3 plain = mix(vec3(1.0), c, 0.6);
    if (near <= 0.0) return plain;
    // A bright ceiling, a darker floor.
    vec3 d = c * mix(0.55, 1.25, smoothstep(0.05, 0.95, uv.y));
    float side = 0.5 - abs(uv.x - 0.5);
    if (what < 0.26)
    {
        // Curtains drawn to the sides, in folds.
        float curtain = 1.0 - smoothstep(0.1 + 0.16 * where, 0.13 + 0.16 * where + 0.05 * uv.y, side);
        vec3 cloth = where < 0.35 ? vec3(0.75, 0.22, 0.16) : where < 0.6 ? vec3(0.28, 0.45, 0.34)
                   : where < 0.8 ? vec3(0.9, 0.7, 0.4) : vec3(0.3, 0.34, 0.6);
        d = mix(d, c * cloth * (0.75 + 0.2 * sin(uv.x * 70.0)), curtain);
    }
    else if (what < 0.46)
    {
        // A blind half drawn, its slats.
        float foot = 0.35 + 0.4 * where;
        if (uv.y > foot) d = c * (0.42 + 0.2 * step(0.5, fract(uv.y * 11.0)));
        else d *= 0.9;
    }
    else if (what < 0.55)
    {
        // The bluish flicker of a television in a darkened room.
        float shot = roomHash(floor(time * 3.0 + where * 9.0) + room);
        float screen = 1.0 - smoothstep(0.1, 0.75, length((uv - vec2(0.25 + 0.5 * where, 0.3)) * vec2(1.0, 1.3)));
        d = vec3(0.3, 0.45, 0.85) * (0.25 + (0.55 + 0.35 * shot) * screen);
    }
    else if (what < 0.68)
    {
        // The dark shape of a plant on the sill.
        vec2 p = (uv - vec2(0.2 + 0.6 * where, 0.24)) * vec2(1.0, 0.8);
        float leaves = length(p) - 0.14 - 0.05 * sin(atan(p.y, p.x + 0.0001) * 7.0 + where * 20.0);
        float pot = max(abs(p.x) - 0.08, abs(uv.y - 0.07) - 0.09);
        d *= mix(0.3, 1.0, smoothstep(-0.02, 0.02, min(leaves, pot)));
    }
    else if (what < 0.8)
    {
        // A lamp's pool of light.
        d *= 0.75 + 0.6 * (1.0 - smoothstep(0.05, 0.6, length(uv - vec2(0.2 + 0.6 * where, 0.62))));
    }
    // The dark edge of the frame.
    d *= mix(0.45, 1.0, smoothstep(0.03, 0.09, side)) * mix(0.55, 1.0, smoothstep(0.02, 0.08, min(uv.y, 1.0 - uv.y)));
    return mix(plain, d, near);
}
float cloudHash(vec2 i)
{
    return fract(sin(dot(i, vec2(127.1, 311.7))) * 43758.5453);
}
// Value noise that repeats every `period` cells, so the pattern stays whole where the offset wraps (every 4096 m).
float cloudNoise(vec2 p, float period)
{
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = cloudHash(mod(i, period));
    float b = cloudHash(mod(i + vec2(1.0, 0.0), period));
    float c = cloudHash(mod(i + vec2(0.0, 1.0), period));
    float d = cloudHash(mod(i + vec2(1.0, 1.0), period));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}
// 1 in the sun, less where a cloud's shadow passes over (they drift with the wind).
float cloudLight()
{
    if (cloudShadow <= 0.0) return 1.0;
    vec2 p = vFlat.xz + cloudOffset;
    float n = 0.65 * cloudNoise(p / 256.0, 16.0) + 0.35 * cloudNoise(p / 128.0, 32.0);
    return 1.0 - cloudShadow * smoothstep(0.44, 0.68, n);
}
float sunShadow(vec3 n)
{
    if (shadowStrength <= 0.0) return 1.0;
    vec4 lp = lightVP * vec4(vFlat, 1.0);
    vec3 p = lp.xyz / lp.w * 0.5 + 0.5;
    float edge = max(abs(p.x - 0.5), abs(p.y - 0.5)) * 2.0;
    if (edge > 1.0 || p.z > 1.0) return 1.0;
    float bias = 0.0008 + 0.002 * (1.0 - max(dot(n, sunDir), 0.0));
    float lit = 0.0;
    for (int x = -1; x <= 1; x++)
        for (int y = -1; y <= 1; y++)
            lit += (p.z - bias > texture(shadowMap, p.xy + vec2(x, y) * shadowTexel).r) ? 0.0 : 1.0;
    lit /= 9.0;
    return mix(1.0, lit, shadowStrength * (1.0 - smoothstep(0.8, 1.0, edge)));
}
void main()
{
    vec3 n = normalize(vNormal);
    // (Leaves that stand out of a round crown carry its normal: seen from behind they keep its light.)
    if (!gl_FrontFacing && dot(n, camPos - vPos) < 0.0) n = -n;
    vec3 base = pow(vColor.rgb, vec3(2.2));
    // A worn wall (MeshBuilder::wear): its emissive value holds what wears it and how high above the foot this is, the
    // colour's alpha how far below the top. It does not glow and it is not see-through.
    bool worn = vMat.x > 99.0;
    if (worn) base = wornWall(base, n);
    // The ground carries the light of the street lamps in its colour's alpha (World.cpp, underLamp): warm on the road from
    // dusk on, nothing of it by day.
    float lampLight = writeMirror > 0.5 ? (1.0 - vColor.a) * windowGlow : 0.0;
    // Leaves (MeshBuilder::leaves): dapples of leaf size, a rim that dissolves leaf by leaf so that no edge of a triangle
    // shows, a frond cut into leaflets. Both sizes of pattern fade out as they come down to pixels, so nothing shimmers.
    bool leaf = vMat.x < -0.01 && vMat.x > -0.49;
    float leafRim = 0.0;
#ifdef LEAVES
    if (leaf)
    {
        vec3 toEye = camPos - vPos;
        float away = length(toEye);
        float pixel = away * 0.0016;   // the metres one pixel covers there
        // Two sizes of soft round blots lying over each other (periods of 0.17 and 0.45 m); no straight edge.
        float fine = 1.0 - smoothstep(0.2, 0.45, pixel / 0.17);
        float clump = 1.0 - smoothstep(0.2, 0.45, pixel / 0.45);
        float df = leafBlot(vLeaf * 37.0);
        float dc = leafBlot(vLeaf.zxy * 14.0 + 1.7);
        if (vMat.x > -0.05)
        {
            leafRim = 1.0 - smoothstep(0.1, 0.85, abs(dot(n, toEye / max(away, 0.001))));
            // (The underside is as ragged as the top.)
            float rag = leafRim + 0.2 * clamp(-n.y, 0.0, 1.0) * step(0.3, leafRim);
            if (0.5 + 0.5 * df < (rag - 0.12) * 0.85 * fine || 0.5 + 0.5 * dc < (rag - 0.34) * clump) discard;
        }
        else
        {
            float along = (-vMat.x - 0.08) / 0.37;
            float across = vMat.y / 0.09;
            float slit = fract(along * 17.0 - across * 1.6);
            if (across > 0.2 && slit < across * 0.6 * (1.0 - smoothstep(0.3, 0.8, pixel * 5.0))) discard;
        }
        base *= 1.0 + 0.17 * df * fine + 0.13 * dc * clump;
    }
#endif
    float paved = step(vMat.x, -999.5);
    float cobbles = step(vMat.x, -1.5) * (1.0 - paved);
    float ground = step(vMat.x, -0.5) * (1.0 - cobbles) * (1.0 - paved);
    float emissive = worn ? 0.0 : max(vMat.x, 0.0);
    if (lampLight > 0.0 && paved < 0.5)
    {
        base = pow(mix(vColor.rgb, vec3(1.0, 0.84, 0.63), lampLight * 0.6), vec3(2.2));
        if (cobbles < 0.5) emissive += lampLight * 0.264;
    }
    // A window pane (MeshBuilder::pane): its material holds the point on the window and which room lies behind.
    bool pane = vMat.y < -0.5;
    bool paneLit = pane && vMat.x > 0.5;
    vec2 paneUv = vec2(0.0);
    float paneNear = 0.0;
    if (pane)
    {
        float code = -vMat.y - 1.0;
        float room = floor(code * 0.5 + 0.001);
        paneUv = clamp(vec2(code - 2.0 * room, (vMat.x - (paneLit ? 0.85 : 0.004)) / 0.008 + 0.5), 0.0, 1.0);
        // How many pixels the window covers: the details go as it shrinks to a few.
        paneNear = 1.0 - smoothstep(0.07, 0.2, max(fwidth(paneUv.x), fwidth(paneUv.y)));
        emissive = paneLit ? 0.85 : 0.0;
        if (paneLit) base *= mix(vec3(1.0), roomLight(paneUv, room, paneNear), windowGlow);
    }
    // A lit window (the material of 0.85): dim by day, bright from dusk on.
    if (abs(vMat.x - 0.85) < 0.01) emissive *= mix(0.15, 1.0, windowGlow);
    if (grime > 0.0 && vMat.x <= 0.0)
    {
        // A dirty car (not its lamps): most along its sills, less up to the roof.
        float low = 1.0 - smoothstep(0.3, 1.3, vFlat.y - grimeBase);
        // (Glass and lamps stay clear enough to look through and to be seen.)
        base = mix(base, grimeColor, min(grime * (0.3 + 1.1 * low), 0.8) * (vMat.y > 0.9 ? 0.3 : 1.0));
    }
    if (splash.x > 0.0 && vMat.x <= 0.0 && vMat.y <= 0.9)
    {
        // Thrown up by the wheels: ragged blots behind each axle, up the flanks and onto the tail.
        float reach = 0.0;
        for (int i = 0; i < 2; i++)
        {
            float d = vLeaf.z - (i == 0 ? splash.y : splash.z);
            reach = max(reach, smoothstep(-2.2, -0.7, d) * (1.0 - smoothstep(0.05, 0.45, d)));
        }
        float high = 1.0 - smoothstep(0.55, 0.8 + 0.6 * splash.x, vLeaf.y);
        float side = splash.w > 0.0 ? smoothstep(0.35, 0.75, abs(vLeaf.x) / splash.w + 0.45 * reach) : 1.0;
        float blots = 0.5 + 0.5 * leafBlot(vLeaf * 11.0) + 0.35 * leafBlot(vLeaf.zxy * 27.0);
        float spot = smoothstep(1.05 - 0.9 * splash.x, 1.2 - 0.9 * splash.x, blots + 0.25 * reach);
        base = mix(base, grimeColor * 0.45, 0.95 * spot * min(reach * 1.5, 1.0) * high * side);
    }
    float gloss = pane ? (paneLit ? 0.0 : 0.95) : leaf ? 0.0 : vMat.y;
    vec2 paveWidth = fwidth(vPave);
    if (paved > 0.5)
    {
        // Its pattern, and the lamp light that fell on it (in the colour's alpha).
        base = mix(paving(base, vMat, vPave, paveWidth), pow(vec3(1.0, 0.84, 0.63), vec3(2.2)), lampLight * 0.4);
        emissive = lampLight * 0.15;
        gloss = 0.05;
    }
    float glitter = 0.0;
    if (gloss > 0.88 && n.y > 0.9 && vMat.x < 0.5)
    {
        // Open water: a swell runs over it, tilting what it mirrors and where the sun glints (its pattern repeats every
        // 450 m, as the offset does).
        vec2 w = vFlat.xz + swayOffset;
        float wa = w.x * 0.34907 + time * 1.1, wb = w.y * 0.20944 - time * 0.8, wc = (w.x + w.y) * 0.41888 + time * 1.5;
        n = normalize(n + vec3(0.07 * sin(wa) + 0.04 * sin(wc), 0.0, 0.07 * cos(wb) + 0.04 * cos(wc)));
        base *= 1.0 + 0.05 * sin(wa + wb);
        // Sun glitter: small facets of the swell flash where they face half-way between the sun and the eye, so the
        // sparkles lie along the sun's path and ride the swell. Strongest with a low sun; none at night, under cloud (the
        // sun's colour is dim then) or far away, where the plain highlight does it.
        float sunUp = smoothstep(0.0, 0.1, sunDir.y);
        float sunBright = smoothstep(0.3, 0.85, max(sunColor.r, max(sunColor.g, sunColor.b)));
        float closeBy = 1.0 - smoothstep(40.0, 260.0, length(camPos - vPos));
        if (sunUp * sunBright * closeBy > 0.0)
        {
            vec2 cellP = w * 1.6 + 0.35 * vec2(sin(wa * 0.7), cos(wb * 0.7));
            vec2 cell = floor(cellP);
            float rnd = cloudHash(mod(cell, 251.0));
            vec2 fp = fract(cellP) - 0.5;
            float facet = (1.0 - smoothstep(0.1, 0.5, length(fp)));
            float twinkle = 0.5 + 0.5 * sin(time * (1.2 + 2.4 * rnd) + rnd * 40.0);
            vec3 Hg = normalize(sunDir + normalize(camPos - vPos));
            vec3 nf = normalize(n + 0.16 * vec3(fp.x, 0.0, fp.y) * (rnd - 0.5) * 4.0);
            float aligned = pow(max(dot(nf, Hg), 0.0), 400.0);
            float lowSun = 1.0 - smoothstep(0.05, 0.6, sunDir.y);
            glitter = aligned * facet * (0.35 + 0.65 * twinkle) * (6.0 + 8.0 * lowSun) * sunUp * sunBright * closeBy;
        }
    }
    vec3 toCam = camPos - vPos;
    float dist = length(toCam);
    vec3 V = toCam / max(dist, 0.001);

    float shade = vShade;
    float clouded = cloudLight();
    float ndl = max(dot(n, sunDir), 0.0) * sunShadow(n) * clouded;
    vec3 light = mix(ambBottom, ambTop, n.y * 0.5 + 0.5) * (0.25 + 0.75 * shade) + (sunColor * ndl + vec3(flash)) * shade;
    light += ambTop * 0.55 * max(dot(n, V), 0.0) * (0.3 + 0.7 * shade);

    vec3 toP = vPos - headPos;
    float hd = length(toP);
    vec3 hdir = toP / max(hd, 0.001);
    float cone = smoothstep(0.86, 0.975, dot(hdir, headDir));
    float hl = headStrength * cone * max(dot(n, -hdir), 0.0) * 70.0 / (25.0 + hd * hd * 0.07);
    light += vec3(1.0, 0.92, 0.8) * hl;

    vec3 col = base * light;
    float roadLike = step(0.1, gloss) * step(gloss, 0.35);
    float slushy = 0.0;
    if (slush > 0.0 && roadLike > 0.5)
    {
        // Slush: grey-white blotches, repeating every 12 m like the grid's offset.
        vec2 p = (vPos.xz + gridOffset) * 0.5236;
        float n = 0.5 + 0.25 * (sin(p.x * 2.0 + 2.0 * sin(p.y)) + sin(p.y * 3.0 + p.x));
        slushy = smoothstep(0.42, 0.72, n) * slush;
        col = mix(col, pow(vec3(0.74, 0.73, 0.7), vec3(2.2)) * light, slushy * 0.75);
    }
    float g = clamp(gloss + wetness * 0.55 * roadLike, 0.0, 1.0);
    vec3 H = normalize(sunDir + V);
    float spec = pow(max(dot(n, H), 0.0), mix(12.0, 180.0, g)) * g * 2.0;
    col += sunColor * (spec + glitter) * shade * sunShadow(n) * clouded;
    float fres = pow(1.0 - max(dot(n, V), 0.0), 4.0) * g * (0.2 + 0.8 * shade);
    // Muddy water (flat, and a gloss of 0.37 to 0.5 from the baker: silt or dirt in it) shows its own colour: mirroring
    // the bright sky at the low angle a driver sees it from would wash its brown out to a pale grey.
    if (n.y > 0.9 && gloss > 0.36 && gloss < 0.5) fres *= 0.12 + 0.88 * (gloss - 0.37) / 0.13;
    col = mix(col, skyColor, clamp(fres, 0.0, 0.85));
    col += vec3(1.0, 0.9, 0.75) * hl * g * 0.6;
    col += base * emissive * 3.5;
    if (leaf)
    {
        // The sun shines through the leaves seen against it, most through the thin rim.
        float through = pow(max(dot(-V, sunDir), 0.0), 4.0);
        col += base * vec3(1.15, 1.1, 0.6) * sunColor * through * (0.7 + 1.1 * leafRim) * clouded * shade;
    }

    if (cobbles > 0.5)
    {
        // Cobblestones in staggered rows, their joints dark; repeating every 12 m like the grid's offset.
        vec2 q = (vPos.xz + gridOffset) * vec2(2.5, 3.0);
        q.x += mod(floor(q.y), 2.0) * 0.5;
        vec2 f = fract(q) - 0.5;
        vec2 w = fwidth(q);
        float joint = smoothstep(0.34, 0.5, max(abs(f.x), abs(f.y)));
        vec2 cell = mod(floor(q), vec2(30.0, 36.0));
        float stone = fract(sin(dot(cell, vec2(12.9898, 78.233))) * 43758.5453);
        float fade = 1.0 - smoothstep(0.25, 0.6, max(w.x, w.y));
        col *= mix(1.0, (1.0 - 0.5 * joint) * (0.82 + 0.32 * stone), fade);
    }
    if (gridGlow > 0.0 && ground > 0.5)
    {
        vec2 gp = (vPos.xz + gridOffset) / 12.0;
        vec2 gw = fwidth(gp);
        vec2 f = abs(fract(gp - 0.5) - 0.5) / max(gw, vec2(0.0001));
        float line = 1.0 - clamp(min(f.x, f.y) - 0.6, 0.0, 1.0);
        line *= 1.0 - smoothstep(180.0, 650.0, dist);
        col += gridColor * line * gridGlow * 1.3;
        emissive = max(emissive, line * gridGlow);
    }

    if (pane && windowGlow < 1.0)
    {
        // By day the glass mirrors a little sky, brighter towards its head and one side, in a dark frame.
        float up = smoothstep(0.15, 1.1, paneUv.y + 0.4 * paneUv.x - 0.2);
        col = mix(col, skyColor * mix(0.35, 1.0, up), (paneLit ? 0.25 : 0.42) * (1.0 - windowGlow));
        float edge = min(min(paneUv.x, 1.0 - paneUv.x), min(paneUv.y, 1.0 - paneUv.y));
        col *= 1.0 - 0.35 * paneNear * (1.0 - smoothstep(0.03, 0.08, edge)) * (1.0 - windowGlow);
    }

    float fog = 1.0 - exp(-pow(dist * fogDensity * airThick(dist), 1.6));
    // Haze lies low: a peak stands clear above it, its foot in the blue. (Not in fog or snowfall, less in thick air.)
    float high = smoothstep(camPos.y + 25.0, camPos.y + 150.0, vPos.y) * (1.0 - smoothstep(0.0022, 0.0045, fogDensity));
    fog *= 1.0 - 0.6 * high * (1.0 - 0.6 * clamp(airHaze, 0.0, 1.0));
    fog = max(fog, smoothstep(viewDist * 0.7, viewDist, dist));
    fog *= 1.0 - 0.55 * clamp(emissive, 0.0, 1.0) * (1.0 - smoothstep(viewDist * 0.5, viewDist, dist));
    col = mix(col, fogColor, clamp(fog, 0.0, 1.0));
    if (groundFog > 0.0)
    {
        // Fog lying low: thick below the road's height, thin above it, none close by.
        float low = 1.0 - smoothstep(camPos.y - 5.0, camPos.y + 10.0, vPos.y);
        float lf = groundFog * low * smoothstep(12.0, 160.0, dist);
        col = mix(col, fogColor * 1.06, clamp(lf, 0.0, 0.92));
        fog = max(fog, lf);
    }
    float alpha = (paved > 0.5 || worn ? 1.0 : vColor.a) * objectAlpha;
    if (writeMirror > 0.5)
    {
        // The ground pass: alpha is 1 less how much the surface mirrors (the wet road, a puddle), for the mirror pass.
        float mirror = wetness * roadLike * 0.42 * (1.0 - slushy) + step(0.97, gloss) * 0.8;
        alpha = 1.0 - clamp(mirror * (1.0 - clamp(fog, 0.0, 1.0)), 0.0, 0.9);
    }
    finalColor = vec4(col, alpha);
}
)";

/** @brief Shadow pass vertex shader: depth from the sun. */
inline const char *DepthVs = R"(#version 330
in vec3 vertexPosition;
uniform mat4 mvp;
void main()
{
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)";

/** @brief Shadow pass fragment shader: nothing but depth. */
inline const char *DepthFs = R"(#version 330
out vec4 finalColor;
void main()
{
    finalColor = vec4(1.0);
}
)";

/** @brief Full-screen pass vertex shader (raylib's 2D batch). */
inline const char *ScreenVs = R"(#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec4 vertexColor;
uniform mat4 mvp;
out vec2 fragTexCoord;
out vec4 fragColor;
void main()
{
    fragTexCoord = vertexTexCoord;
    fragColor = vertexColor;
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)";

/** @brief Sky: gradient, sun (striped in the neon biome), stars, clouds, two mountain ranges. */
inline const char *SkyFs = R"(#version 330
in vec2 fragTexCoord;
in vec4 fragColor;
uniform vec2 resolution;
uniform vec3 camRight;
uniform vec3 camUp;
uniform vec3 camForward;
uniform float tanHalfFov;
uniform float aspect;
uniform vec3 zenith;
uniform vec3 horizon;
uniform vec3 fogColor;
uniform vec3 sunDir;
uniform vec3 sunColor;
uniform float sunRadius;
uniform float sunStripes;
uniform vec3 mountNear;
uniform vec3 mountFar;
uniform float mountHeight;
uniform float mountSeed;
uniform float clouds;
uniform vec3 cloudColor;
uniform float stars;
uniform float time;
uniform float flash;
uniform float horizonDrop;
uniform float aurora;
uniform float halo;
uniform float rainbow;
uniform float eclipse;
uniform vec3 planetDir;
uniform float planetRadius;
uniform vec3 planetColor;
uniform float airGlow;
uniform vec4 peak;            // azimuth, half width, height (radians), how clearly it is seen
uniform vec2 peakKnot[16];    // its outline: x -1..1 across the foot, y 0..1 up
uniform vec3 peakRock;
uniform vec3 peakSnow;
uniform vec3 peakLook;        // snow line 0..1 of the height, smoke 0 or 1, how much the ranges duck beside it
out vec4 finalColor;

float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float noise(vec2 p)
{
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), f.x), mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), f.x), f.y);
}
float fbm(vec2 p)
{
    float v = 0.0;
    float a = 0.5;
    for (int i = 0; i < 5; i++) { v += a * noise(p); p *= 2.03; a *= 0.5; }
    return v;
}
float ridge(float az, float seed)
{
    float h = 0.50 * sin(az * 3.0 + seed) + 0.30 * sin(az * 7.0 + seed * 1.7) + 0.18 * sin(az * 13.0 + seed * 2.3)
            + 0.10 * abs(sin(az * 29.0 + seed * 3.1)) + 0.06 * abs(sin(az * 61.0 + seed * 4.7));
    return h;
}
// The mountain's outline at x (straight lines between the knots).
float peakTop(float x)
{
    for (int i = 0; i < 15; i++)
    {
        vec2 a = peakKnot[i];
        vec2 b = peakKnot[i + 1];
        if (x >= a.x && x < b.x) return mix(a.y, b.y, (x - a.x) / (b.x - a.x));
    }
    return 0.0;
}
// A zigzag between -0.5 and 0.5, for straight facet edges.
float zig(float v) { return abs(fract(v) - 0.5) * 2.0 - 0.5; }
// The mountain on the horizon, in front of the far range: flat facets, a snow cap, its foot in the haze.
vec3 drawPeak(vec3 col, float az, float el, float base)
{
    // x grows to the right on the screen, where the azimuth falls.
    float x = (mod(peak.x - az + 3.14159265, 6.2831853) - 3.14159265) / peak.y;
    float t = (el - base) / max(peak.z, 0.0001);
    float apex = 0.0;
    float high = 0.0;
    for (int i = 0; i < 16; i++)
        if (peakKnot[i].y > high) { high = peakKnot[i].y; apex = peakKnot[i].x; }
    if (abs(x) < 1.0 && t >= 0.0 && t < peakTop(x))
    {
        // Ridges run from the summit to the foot; the face towards the sun is the light one.
        float sunSide = sin(peak.x - atan(sunDir.x, sunDir.z)) >= 0.0 ? 1.0 : -1.0;
        float down = max(1.0 - t, 0.0);
        float u = (x - apex) * sunSide;
        float lit = 0.22 * down * sunSide + 0.09 * zig(t * 2.3) * down;
        float shade = -0.30 * down * sunSide + 0.11 * zig(t * 3.1 + 0.3) * down;
        float side = (x - apex - lit) * sunSide;
        float tone = side > 0.0 ? 1.12 : ((x - apex - shade) * sunSide > 0.0 ? 0.86 : 0.64);
        // A spur on each face.
        if (u > 0.50 * down + 0.10 * zig(t * 4.1)) tone *= 0.90;
        if (u < -0.62 * down + 0.10 * zig(t * 3.7 + 0.5)) tone *= 1.14;
        // A thin cap gets short teeth, a mountain deep in snow long tongues.
        float teeth = clamp((1.0 - peakLook.x) * 2.5, 0.0, 1.0);
        float line = peakLook.x + teeth * (0.13 * zig(x * 6.3 + 0.1) + 0.07 * zig(x * 15.7));
        bool snowy = peakLook.x < 1.0 && t > line;
        vec3 surface = (snowy ? peakSnow * mix(1.0, tone, 0.75) : peakRock * tone)
                     * mix(vec3(1.0), sunColor * 1.1, tone > 1.0 ? 0.6 : 0.2);
        col = mix(col, mix(surface, fogColor, mix(0.8, 0.15, smoothstep(0.0, 0.75, t))), peak.w);
    }
    if (peakLook.y > 0.0)
    {
        // A thin plume from the top, leaning with the wind.
        float v = el - (base + peak.z * high);
        if (v > -0.004 && v < 0.12)
        {
            float u = (x - apex) * peak.y - 1.5 * max(v, 0.0) - 0.004 * sin(v * 90.0 - time * 0.6);
            float w = 0.007 + max(v, 0.0) * 0.55;
            float a = max(1.0 - abs(u) / w, 0.0);
            if (a > 0.0)
            {
                float n = noise(vec2((x - apex) * peak.y * 110.0 - time * 0.35, v * 110.0 - time * 0.15));
                a = sqrt(a) * smoothstep(-0.004, 0.003, v) * (1.0 - smoothstep(0.05, 0.12, v)) * (0.45 + 1.1 * n);
                vec3 smoke = mix(fogColor, vec3(dot(peakRock, vec3(0.6))), 0.6);
                col = mix(col, smoke, clamp(a, 0.0, 0.85) * peak.w);
            }
        }
    }
    return col;
}
void main()
{
    vec2 uv = (gl_FragCoord.xy / resolution) * 2.0 - 1.0;
    vec3 dir = normalize(camForward + camRight * uv.x * tanHalfFov * aspect + camUp * uv.y * tanHalfFov);
    float el = asin(clamp(dir.y, -1.0, 1.0));
    float az = atan(dir.x, dir.z);
    float up = max(dir.y, 0.0);
    vec3 col = mix(horizon, zenith, pow(up, 0.5));

    if (stars > 0.0)
    {
        vec2 sp = vec2(az * 160.0, el * 160.0);
        float h = hash(floor(sp));
        float tw = 0.6 + 0.4 * sin(time * 3.0 + h * 50.0);
        col += vec3(step(0.995, h) * stars * tw * smoothstep(0.03, 0.25, up)) * 2.0;
    }

    if (aurora > 0.0 && dir.y > 0.02)
    {
        vec2 p = dir.xz / (dir.y + 0.25);
        float band = fbm(vec2(p.x * 0.9 + time * 0.02, p.y * 0.35 - time * 0.01));
        float curtain = smoothstep(0.45, 0.7, band) * smoothstep(0.02, 0.15, dir.y) * (1.0 - smoothstep(0.55, 0.95, up));
        float rays = 0.65 + 0.35 * sin(p.x * 30.0 + band * 12.0 + time * 0.5);
        vec3 ac = mix(vec3(0.05, 1.0, 0.45), vec3(0.75, 0.2, 1.0), smoothstep(0.25, 0.6, up));
        col += ac * curtain * rays * aurora * 1.4;
    }

    if (planetRadius > 0.0)
    {
        float pa = acos(clamp(dot(dir, planetDir), -1.0, 1.0));
        if (pa < planetRadius)
        {
            vec3 t1 = normalize(cross(planetDir, vec3(0.0001, 1.0, 0.0)));
            vec3 t2 = cross(t1, planetDir);
            vec2 q = vec2(dot(dir - planetDir, t1), dot(dir - planetDir, t2)) / sin(planetRadius);
            float h = sqrt(max(0.0, 1.0 - dot(q, q)));
            vec3 n = normalize(t1 * q.x + t2 * q.y - planetDir * h);
            float lit = max(dot(n, sunDir), 0.0);
            float cl = smoothstep(0.55, 0.75, fbm(q * 3.0 + 7.0));
            vec3 pc = mix(planetColor, vec3(1.0), cl * 0.7) * (lit * 1.3 + 0.03);
            col = mix(col, pc, 1.0 - smoothstep(planetRadius * 0.97, planetRadius, pa));
        }
    }

    float sd = dot(dir, sunDir);
    float sunEl = asin(clamp(sunDir.y, -1.0, 1.0));
    float ang = acos(clamp(sd, -1.0, 1.0));
    float disk = 1.0 - smoothstep(sunRadius * 0.97, sunRadius * 1.03, ang);
    float v = (el - sunEl) / sunRadius;
    if (sunStripes > 0.0 && v < 0.15)
    {
        float gap = step(fract(v * 4.5 + 0.1), 0.22 + 0.45 * clamp(-v, 0.0, 1.0));
        disk *= 1.0 - gap * sunStripes;
    }
    vec3 sunCol = sunColor * mix(vec3(1.0), mix(vec3(1.4, 0.35, 0.8), vec3(1.1, 1.25, 0.35), clamp(v * 0.5 + 0.5, 0.0, 1.0)), sunStripes);
    float glow = pow(max(sd, 0.0), 900.0) * 1.5 + pow(max(sd, 0.0), 60.0) * 0.35 + pow(max(sd, 0.0), 6.0) * 0.12;

    // Ice crystals in the air: a ring 22 degrees round the low sun, and a sun dog at its height on either side.
    if (halo > 0.0 && dir.y > -0.01)
    {
        float deg = degrees(ang);
        float ring = exp(-pow((deg - 22.0) / 0.8, 2.0));
        float dog = exp(-pow((deg - 23.0) / 1.7, 2.0)) * exp(-pow(degrees(el - sunEl) / 1.7, 2.0));
        col = mix(col, vec3(1.0, 0.97, 0.93), ring * 0.28 * halo);
        col += mix(vec3(1.0, 0.62, 0.3), vec3(0.7, 0.85, 1.0), smoothstep(21.5, 25.0, deg)) * dog * 0.8 * halo;
    }

    // Moist and dusty air glows widely round the sun.
    glow += airGlow * (0.3 * pow(max(sd, 0.0), 14.0) + 0.07 * pow(max(sd, 0.0), 3.0));

    if (clouds > 0.0 && dir.y > 0.0)
    {
        vec2 p = dir.xz / (dir.y + 0.08) * 0.7 + vec2(time * 0.006, time * 0.002);
        float c = fbm(p * 1.4);
        float cover = 1.0 - clouds * 0.8;
        float dens = smoothstep(cover - 0.15, cover + 0.2, c) * smoothstep(0.0, 0.12, up);
        vec3 cc = cloudColor * (0.75 + 0.5 * pow(max(sd, 0.0), 4.0)) + flash * vec3(0.8);
        col = mix(col, cc, dens * 0.92);
        disk *= 1.0 - dens * 0.85;
        glow *= 1.0 - dens * 0.6;
    }
    float corona = 0.0;
    if (eclipse > 0.0)
    {
        vec3 c1 = normalize(cross(sunDir, vec3(0.0001, 1.0, 0.0)));
        vec3 c2 = cross(c1, sunDir);
        float phi = atan(dot(dir, c2), dot(dir, c1));
        float rr = ang / sunRadius;
        float streamers = 0.65 + 0.35 * sin(phi * 7.0 + 1.3) * sin(phi * 3.0);
        corona = step(1.0, rr) * exp(-(rr - 1.0) * 2.2) * streamers + exp(-(rr - 1.0) * 14.0) * step(1.0, rr);
        glow *= 1.0 - 0.9 * eclipse;
    }
    col += sunColor * glow;
    col = mix(col, mix(sunCol * 14.0, vec3(0.0), eclipse), disk);
    col += vec3(1.0, 0.97, 0.9) * corona * 2.6 * eclipse;

    if (rainbow > 0.0)
    {
        float ra = degrees(acos(clamp(dot(dir, -sunDir), -1.0, 1.0)));
        float t = (ra - 40.0) / 3.0;
        if (t > 0.0 && t < 1.0)
        {
            float hue = (1.0 - t) * 0.78;
            vec3 rc = clamp(abs(fract(hue + vec3(0.0, 2.0 / 3.0, 1.0 / 3.0)) * 6.0 - 3.0) - 1.0, 0.0, 1.0);
            col += rc * sin(t * 3.14159) * rainbow * 0.45 * smoothstep(-0.02, 0.06, dir.y);
        }
    }

    float base = -horizonDrop;
    float range = mountHeight;
    if (peak.w > 0.0)
    {
        float off = abs(mod(peak.x - az + 3.14159265, 6.2831853) - 3.14159265) / peak.y;
        range *= 1.0 - peakLook.z * peak.w * (1.0 - smoothstep(0.9, 2.4, off));
    }
    float farTop = base + radians(range * (0.75 + 0.45 * ridge(az, mountSeed)));
    float nearTop = base + radians(range * (0.42 + 0.32 * ridge(az * 1.0, mountSeed + 5.0)));
    if (el < farTop)
    {
        float k = clamp((farTop - el) / max(farTop - base, 0.001), 0.0, 1.0);
        col = mix(mountFar, fogColor, 0.25 + 0.5 * k);
    }
    if (peak.w > 0.0) col = drawPeak(col, az, el, base);
    if (el < nearTop)
    {
        float k = clamp((nearTop - el) / max(nearTop - base, 0.001), 0.0, 1.0);
        col = mix(mountNear, fogColor, 0.1 + 0.6 * k);
    }
    if (el < base) col = fogColor;
    col += flash * vec3(0.55, 0.6, 0.75) * (0.4 + 0.6 * up);
    finalColor = vec4(col, 1.0);
}
)";

/** @brief Particle vertex shader (raylib's batch, in world space). */
inline const char *ParticleVs = R"(#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec4 vertexColor;
uniform mat4 mvp;
out vec2 fragTexCoord;
out vec4 fragColor;
out vec3 wpos;
void main()
{
    fragTexCoord = vertexTexCoord;
    fragColor = vertexColor;
    wpos = vertexPosition;
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)";

/** @brief Particle fragment shader: round soft sprites or streaks, fogged, optionally above 1 for bloom. */
inline const char *ParticleFs = R"(#version 330
in vec2 fragTexCoord;
in vec4 fragColor;
in vec3 wpos;
uniform float intensity;
uniform float roundSprite;
uniform vec3 camPos;
uniform vec3 fogColor;
uniform float fogDensity;
out vec4 finalColor;
void main()
{
    vec2 d = fragTexCoord * 2.0 - 1.0;
    float a = roundSprite > 0.5 ? clamp(1.0 - dot(d, d), 0.0, 1.0) : 1.0 - abs(d.x);
    vec3 c = pow(fragColor.rgb, vec3(2.2)) * intensity;
    float dist = length(wpos - camPos);
    float fog = 1.0 - exp(-pow(dist * fogDensity, 1.6));
    c = mix(c, fogColor, fog * 0.8);
    finalColor = vec4(c, fragColor.a * a);
}
)";

/** @brief Bright pass with a 4-tap downsample. */
inline const char *BrightFs = R"(#version 330
in vec2 fragTexCoord;
uniform sampler2D texture0;
uniform vec2 texel;
uniform float threshold;
out vec4 finalColor;
void main()
{
    vec3 c = texture(texture0, fragTexCoord + texel * vec2(-0.5, -0.5)).rgb;
    c += texture(texture0, fragTexCoord + texel * vec2(0.5, -0.5)).rgb;
    c += texture(texture0, fragTexCoord + texel * vec2(-0.5, 0.5)).rgb;
    c += texture(texture0, fragTexCoord + texel * vec2(0.5, 0.5)).rgb;
    c *= 0.25;
    float l = max(c.r, max(c.g, c.b));
    float k = smoothstep(threshold, threshold * 2.5, l);
    finalColor = vec4(min(c * k, vec3(40.0)), 1.0);
}
)";

/**
 * @brief Reflections: where the ground mirrors (alpha below 1), up the picture to the foot of what stands on it, then as
 *        far again, a little blurred and rippled; mixed in as strongly as the surface mirrors.
 */
inline const char *MirrorFs = R"(#version 330
in vec2 fragTexCoord;
uniform sampler2D texture0;
uniform float time;
uniform float aspect;
out vec4 finalColor;
void main()
{
    vec2 uv = fragTexCoord;
    vec4 here = texture(texture0, uv);
    float mirror = 1.0 - here.a;
    if (mirror < 0.01)
    {
        finalColor = vec4(here.rgb, 1.0);
        return;
    }
    float foot = -1.0;
    float stepY = 0.009;
    for (int i = 1; i <= 44; i++)
    {
        float y = uv.y + float(i) * stepY;
        if (y >= 1.0) break;
        if (texture(texture0, vec2(uv.x, y)).a > 0.99)
        {
            foot = y;
            break;
        }
    }
    vec3 col = here.rgb;
    if (foot > 0.0)
    {
        // Close in on the foot.
        float lo = foot - stepY, hi = foot;
        for (int k = 0; k < 4; k++)
        {
            float m = 0.5 * (lo + hi);
            if (texture(texture0, vec2(uv.x, m)).a > 0.99) hi = m; else lo = m;
        }
        float ry = hi + (hi - uv.y);
        if (ry < 0.995)
        {
            float wob = sin(uv.y * 500.0 + time * 5.0) * 0.0012 + sin(uv.x * 300.0 * aspect - time * 3.0) * 0.0008;
            vec2 r = vec2(uv.x + wob, ry);
            vec3 refl = texture(texture0, r).rgb * 0.5 + texture(texture0, r + vec2(0.0, 0.004)).rgb * 0.25 +
                        texture(texture0, r - vec2(0.0, 0.004)).rgb * 0.25;
            float fade = smoothstep(0.995, 0.9, ry) * smoothstep(0.0, 0.03, hi - uv.y);
            col = mix(here.rgb, refl * 0.8, mirror * fade);
        }
    }
    finalColor = vec4(col, 1.0);
}
)";

/** @brief Separable Gaussian blur (9 taps through 5 bilinear reads). */
inline const char *BlurFs = R"(#version 330
in vec2 fragTexCoord;
uniform sampler2D texture0;
uniform vec2 dir;
out vec4 finalColor;
void main()
{
    vec3 c = texture(texture0, fragTexCoord).rgb * 0.227027;
    c += (texture(texture0, fragTexCoord + dir * 1.3846).rgb + texture(texture0, fragTexCoord - dir * 1.3846).rgb) * 0.316216;
    c += (texture(texture0, fragTexCoord + dir * 3.2308).rgb + texture(texture0, fragTexCoord - dir * 3.2308).rgb) * 0.070270;
    finalColor = vec4(c, 1.0);
}
)";

/** @brief Composite: radial speed blur, aberration, bloom, exposure, ACES, grading, vignette, grain. */
inline const char *CompositeFs = R"(#version 330
in vec2 fragTexCoord;
uniform sampler2D texture0;
uniform sampler2D bloom1;
uniform sampler2D bloom2;
uniform float bloomStrength;
uniform float exposure;
uniform float saturation;
uniform float vignette;
uniform float blurAmount;
uniform float aberration;
uniform vec2 blurCenter;
uniform float time;
uniform vec2 sunUv;
uniform float flare;
uniform float aspect;
uniform float lensRain;
uniform float speed;
uniform float heat;
uniform sampler2D sceneDepth;
uniform vec2 depthRange;
uniform float airContrast;
out vec4 finalColor;
// How far (m) the scene is at a point of the picture; the sky, which writes no depth, is the far plane.
float sceneDistance(vec2 p)
{
    float z = texture(sceneDepth, p).r * 2.0 - 1.0;
    return 2.0 * depthRange.x * depthRange.y / (depthRange.y + depthRange.x - z * (depthRange.y - depthRange.x));
}
// 0 near, 1 from 400 m on, 0 again at the sky (the far plane): only the far land shimmers.
float hazeAt(vec2 p)
{
    float d = sceneDistance(p);
    return smoothstep(150.0, 400.0, d) * (1.0 - smoothstep(0.9 * depthRange.y, 0.98 * depthRange.y, d));
}
float hash12(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
vec2 rainOffset(vec2 uv)
{
    vec2 grid = vec2(14.0, 8.0);
    vec2 cell = floor(uv * grid);
    vec2 f = fract(uv * grid);
    float h = hash12(cell);
    float h2 = hash12(cell + 7.13);
    float life = fract(time * (0.25 + h * 0.3) + h2);
    vec2 c = vec2(0.2 + 0.6 * h, 0.25 + 0.5 * h2 + life * 0.2 * speed);
    vec2 d = (f - c) * vec2(1.0, 0.75);
    float r = 0.1 + 0.12 * h;
    float m = smoothstep(r, r * 0.6, length(d)) * smoothstep(1.0, 0.6, life) * step(0.45, hash12(cell + 3.3));
    return d * m * 0.7 / grid;
}
vec3 aces(vec3 x)
{
    const float a = 2.51; const float b = 0.03; const float c = 2.43; const float d = 0.59; const float e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}
void main()
{
    vec2 uv = fragTexCoord;
    if (lensRain > 0.0) uv += rainOffset(uv) * lensRain;
    if (heat > 0.0)
    {
        // Hot air over the far road and land, low at the horizon: slow, irregular and small, and nothing near by (the
        // distance of both the pixel and the one it takes its colour from decides).
        float band = smoothstep(0.34, 0.46, uv.y) * (1.0 - smoothstep(0.52, 0.64, uv.y));
        if (band > 0.0)
        {
            float wave = sin(uv.y * 170.0 + time * 1.7) + 0.6 * sin(uv.y * 390.0 - time * 2.3 + uv.x * 7.0) +
                         0.4 * sin(uv.y * 90.0 + uv.x * 41.0 + time * 1.1);
            vec2 moved = vec2(uv.x + wave * 0.0005 * heat, uv.y + wave * 0.00025 * heat);
            float w = band * min(hazeAt(uv), hazeAt(moved));
            uv = mix(uv, moved, w);
        }
    }
    vec2 d = uv - blurCenter;
    float edge = smoothstep(0.12, 0.65, length(d * vec2(1.6, 1.0)));
    vec3 col;
    float strength = blurAmount * edge * 0.07;
    if (strength > 0.0005)
    {
        vec3 acc = vec3(0.0);
        float wsum = 0.0;
        for (int i = 0; i < 10; i++)
        {
            float t = float(i) / 9.0;
            float w = 1.0 - t * 0.6;
            acc += texture(texture0, uv - d * t * strength).rgb * w;
            wsum += w;
        }
        col = acc / wsum;
    }
    else
    {
        col = texture(texture0, uv).rgb;
    }
    if (aberration > 0.0)
    {
        vec2 off = d * aberration * 0.0045 * edge;
        col.r = texture(texture0, uv + off).r;
        col.b = texture(texture0, uv - off).b;
    }
    col += (texture(bloom1, uv).rgb * 0.55 + texture(bloom2, uv).rgb * 0.8) * bloomStrength;
    if (flare > 0.0)
    {
        // Ghosts along the line through the centre, as bright as the sun is visible.
        vec3 sc = texture(texture0, sunUv).rgb + texture(texture0, sunUv + vec2(0.004, 0.0)).rgb + texture(texture0, sunUv - vec2(0.004, 0.0)).rgb;
        float vis = smoothstep(3.0, 18.0, max(sc.r, max(sc.g, sc.b)));
        vec2 axis = vec2(0.5) - sunUv;
        const float k[5] = float[](0.45, 0.75, 1.15, 1.5, 1.95);
        const float r[5] = float[](0.025, 0.06, 0.035, 0.09, 0.05);
        const vec3 tint[5] = vec3[](vec3(1.0, 0.7, 0.4), vec3(0.4, 0.8, 1.0), vec3(1.0, 0.5, 0.8), vec3(0.5, 1.0, 0.6), vec3(0.8, 0.6, 1.0));
        for (int i = 0; i < 5; i++)
        {
            vec2 p = sunUv + axis * k[i];
            float dd = length((uv - p) * vec2(aspect, 1.0));
            col += tint[i] * smoothstep(r[i], r[i] * 0.6, dd) * vis * flare * 0.22;
        }
        float dh = length((uv - sunUv) * vec2(aspect, 1.0));
        col += vec3(1.0, 0.85, 0.65) * smoothstep(0.012, 0.0, abs(dh - 0.22)) * vis * flare * 0.12;
    }
    col *= exposure;
    col = aces(col);
    float l = dot(col, vec3(0.2126, 0.7152, 0.0722));
    col = mix(vec3(l), col, saturation);
    col = pow(col, vec3(1.0 / 2.2));
    // Hard or soft light: towards or away from an S curve, which keeps black and white where they are.
    col = mix(col, col * col * (3.0 - 2.0 * col), airContrast);
    float v = smoothstep(1.0, 0.35, length(d * vec2(1.0, 0.9)));
    col *= mix(1.0 - vignette, 1.0, v);
    col += (fract(sin(dot(uv * 1000.0 + time, vec2(12.9898, 78.233))) * 43758.5453) - 0.5) * 0.014;
    finalColor = vec4(col, 1.0);
}
)";

/** @brief FXAA (the compact console variant). */
inline const char *FxaaFs = R"(#version 330
in vec2 fragTexCoord;
uniform sampler2D texture0;
uniform vec2 texel;
out vec4 finalColor;
float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }
void main()
{
    vec2 uv = fragTexCoord;
    vec3 rgbNW = texture(texture0, uv + vec2(-1.0, -1.0) * texel).rgb;
    vec3 rgbNE = texture(texture0, uv + vec2(1.0, -1.0) * texel).rgb;
    vec3 rgbSW = texture(texture0, uv + vec2(-1.0, 1.0) * texel).rgb;
    vec3 rgbSE = texture(texture0, uv + vec2(1.0, 1.0) * texel).rgb;
    vec3 rgbM = texture(texture0, uv).rgb;
    float lNW = luma(rgbNW); float lNE = luma(rgbNE); float lSW = luma(rgbSW); float lSE = luma(rgbSE); float lM = luma(rgbM);
    float lMin = min(lM, min(min(lNW, lNE), min(lSW, lSE)));
    float lMax = max(lM, max(max(lNW, lNE), max(lSW, lSE)));
    vec2 dir = vec2(-((lNW + lNE) - (lSW + lSE)), ((lNW + lSW) - (lNE + lSE)));
    float reduce = max((lNW + lNE + lSW + lSE) * (0.25 / 8.0), 1.0 / 128.0);
    float rcpMin = 1.0 / (min(abs(dir.x), abs(dir.y)) + reduce);
    dir = clamp(dir * rcpMin, vec2(-8.0), vec2(8.0)) * texel;
    vec3 rgbA = 0.5 * (texture(texture0, uv + dir * (1.0 / 3.0 - 0.5)).rgb + texture(texture0, uv + dir * (2.0 / 3.0 - 0.5)).rgb);
    vec3 rgbB = rgbA * 0.5 + 0.25 * (texture(texture0, uv - dir * 0.5).rgb + texture(texture0, uv + dir * 0.5).rgb);
    float lB = luma(rgbB);
    finalColor = vec4((lB < lMin || lB > lMax) ? rgbA : rgbB, 1.0);
}
)";

}   // namespace sunstreak::shaders
