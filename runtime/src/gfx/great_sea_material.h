// SPDX-License-Identifier: MPL-2.0
// Great Sea Renderer: world materials (row 10 of SeaUniforms; gs_shade calls gs_material on world pixels, after
// the contact shade and before the haze).
//
// The game draws its stages with one program per stage material and nothing that says what a surface is; its
// world light is a flat mix (no toon ramp, great_sea_lighting.h), so stone, wood and grass all read the same
// way. Wind Waker paints its surfaces in flat, clean colours, so the colour says what the surface is well
// enough: grass and leaves (green), wood (dark warm browns), sand and thatch (light warm yellows), stone and
// plaster (low saturation). The depth gives each pixel its facing (flat per polygon, which suits cel shading),
// and each material gets its own response to the sun, in the cel style:
//   - form: faces turned from the sun take a cool sky-hued cel shade (strongest on stone, which is all facets;
//     light on grass, whose ground faces up); faces square to the sun warm a few percent (stone, sand, wood);
//   - grass and leaves: light through the blades when looking towards the sun (a warm yellow-green lift) and a
//     pale sky sheen at grazing angles, as BotW's fields;
//   - wood: a warm bounce in its shade (a painted interior glow instead of grey);
//   - sand and thatch: the sun's warmth on the lit side.
// World pixels only (material tags): characters, water, effects, the sky and the HUD are never touched. Fades
// out with distance (depth facings get coarse) and at night (no sun: a weak top light).
// WWHD_GREAT_SEA_MATERIALS=0..2 (default 1; 0 = off). Debug view Materials shows the classes.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace great_sea {

inline float material_strength(const char* env) {
    if (!env || !*env) return 1.0f;
    const float v = std::strtof(env, nullptr);
    return std::isfinite(v) ? std::clamp(v, 0.0f, 2.0f) : 1.0f;
}

// row 10 (s10): strength (0 = off), the rest unused
inline void build_material(float row[4], float strength) {
    row[0] = std::isfinite(strength) ? std::clamp(strength, 0.0f, 2.0f) : 0.0f;
    row[1] = row[2] = row[3] = 0.0f;
}

// host mirror of the shader's classes (tests): weights of grass, wood, sand, stone for a linear colour
struct MaterialWeights { float grass, wood, sand, stone; };
inline float mat_ss(float a, float b, float x) { const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f); return t * t * (3.0f - 2.0f * t); }
inline MaterialWeights material_classes(float r, float g, float b) {
    const float mx = std::max(r, std::max(g, b)), mn = std::min(r, std::min(g, b));
    const float sat = mx > 1e-5f ? (mx - mn) / mx : 0.0f;
    const float l = 0.2126f * r + 0.7152f * g + 0.0722f * b;
    const float colour = mat_ss(0.18f, 0.32f, sat);
    const float green = mat_ss(0.0f, 0.06f, (g - std::max(r, b)) / std::max(mx, 1e-5f));
    const float warm = mat_ss(0.0f, 0.06f, (r - b) / std::max(mx, 1e-5f)) * (1.0f - green);
    MaterialWeights w;
    w.grass = colour * green;
    w.wood = colour * warm * (1.0f - mat_ss(0.12f, 0.24f, l));
    w.sand = colour * warm * mat_ss(0.12f, 0.24f, l);
    w.stone = std::max(1.0f - w.grass - w.wood - w.sand, 0.0f);  // everything else: stone, plaster, painted rock
    return w;
}

inline const char* material_shader() {
    return R"mat(
// ---- tuning (linear light, world units)
#define GSM_SHADE_TINT vec3(0.70, 0.78, 0.95)  // a face turned from the sun x this (stone at full strength)
#define GSM_NEAR 2500.0                      // full strength out to here
#define GSM_FAR 9000.0                       // gone by here (depth facings get coarse)
// the classes of a linear colour (material_classes on the host): x grass, y wood, z sand, w stone
vec4 gsm_classes(vec3 c) {
    float mx = max(c.x, max(c.y, c.z));
    float mn = min(c.x, min(c.y, c.z));
    float sat = mx > 0.00001 ? (mx - mn) / mx : 0.0;
    float l = gs_luma(c);
    float colour = gs_ss(0.18, 0.32, sat);
    float green = gs_ss(0.0, 0.06, (c.y - max(c.x, c.z)) / max(mx, 0.00001));
    float warm = gs_ss(0.0, 0.06, (c.x - c.z) / max(mx, 0.00001)) * (1.0 - green);
    vec3 gws = vec3(colour * green, colour * warm * (1.0 - gs_ss(0.12, 0.24, l)), colour * warm * gs_ss(0.12, 0.24, l));
    return vec4(gws, max(1.0 - gws.x - gws.y - gws.z, 0.0));  // stone: everything else
}
// a pixel's position relative to the eye (world units), from the depth at uv
vec3 gsm_pos(vec2 uv, GS p, GSSea s, GS_TEXP) {
    float z = gs_viewz(GS_DEPTH(uv), p);
    vec2 ndc = vec2(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0);
    float rx = ndc.x * p.v0.x;
    float ry = ndc.y * p.v0.y;
    float dy = p.v1.x + rx * p.v1.y + ry * p.v1.z;
    return z * vec3(s.s1.x + rx * s.s1.z + ry * s.s2.x, dy, s.s1.y + rx * s.s1.w + ry * s.s2.y);
}
// world materials on one world pixel (c: linear, after the contact shade); dist: along the ray
vec3 gs_material(vec3 c, GS p, GSSea s, vec2 uv, vec2 pixel, float dist, GS_TEXP) {
    float k = s.s10.x * (1.0 - gs_ss(GSM_NEAR, GSM_FAR, dist));
    if (k <= 0.0 || s.s3.z <= 0.0) return c;
    // the facing: the nearer neighbour on each axis (no normals across an edge), two pixels out
    vec2 px = 2.0 * uv / max(pixel, vec2(1.0));
    vec3 P = gsm_pos(uv, p, s, GS_TEXA);
    vec3 Pr = gsm_pos(uv + vec2(px.x, 0.0), p, s, GS_TEXA);
    vec3 Pl = gsm_pos(uv - vec2(px.x, 0.0), p, s, GS_TEXA);
    vec3 Pd = gsm_pos(uv + vec2(0.0, px.y), p, s, GS_TEXA);
    vec3 Pu = gsm_pos(uv - vec2(0.0, px.y), p, s, GS_TEXA);
    vec3 dx = length(Pr - P) < length(Pl - P) ? Pr - P : P - Pl;
    vec3 dz = length(Pd - P) < length(Pu - P) ? Pd - P : P - Pu;
    vec3 N = cross(dz, dx);
    float nl = length(N);
    if (nl <= 0.000001) return c;
    N = N / nl;
    vec3 V = normalize(P);  // eye to pixel
    if (dot(N, V) > 0.0) N = -N;  // towards the camera
    // a facing that changes from pixel to pixel is depth noise (far or grazing), not a polygon: trust it less
    float trust = gs_ss(0.0, 0.25, -dot(N, V));
    float day = s.s0.w;
    vec3 L = s.s0.xyz;  // towards the sun; straight up without one (then weaker)
    float sunK = mix(0.35, 1.0, day);
    float ndl = dot(N, L);
    vec4 m = gsm_classes(c);
    float a = k * trust * sunK;
    // form: the cel shade on faces turned from the sun, a little warmth on faces square to it
    float away = 1.0 - gs_ss(-0.08, 0.08, ndl);
    float formW = m.w * 1.0 + m.y * 0.7 + m.z * 0.6 + m.x * 0.25;
    c = c * mix(vec3(1.0), GSM_SHADE_TINT, away * formW * a);
    float square = gs_ss(0.55, 0.85, ndl);
    vec3 warmth = mix(vec3(1.0, 0.95, 0.84), vec3(1.0, 0.62, 0.32), s.s3.w);  // the sun's colour (golden hour: s3.w)
    c = c * (vec3(1.0) + (warmth - vec3(0.84)) * 0.6 * square * (m.w * 0.6 + m.z + m.y * 0.5) * a);
    // wood: a warm bounce in its shade
    c = c + c * vec3(0.10, 0.05, 0.0) * away * m.y * a;
    // grass and leaves: light through the blades looking towards the sun, a pale sky sheen at grazing angles
    // (across the ground: the sun ahead of the camera, whatever its height; less as it climbs overhead)
    vec2 vh = V.xz / max(length(V.xz), 0.0001);
    vec2 lh = L.xz / max(length(L.xz), 0.0001);
    float toward = max(dot(vh, lh), 0.0) * (1.0 - 0.6 * gs_ss(0.5, 0.95, L.y));
    float through = toward * toward * day;
    c = c + c * vec3(0.30, 0.38, 0.06) * through * m.x * k * trust;
    float graze = 1.0 - clamp(-dot(N, V), 0.0, 1.0);
    graze = graze * graze * graze;
    c = mix(c, c * 0.85 + vec3(0.05, 0.07, 0.09) * mix(0.3, 1.0, day), graze * 0.35 * m.x * k);
    return c;
}
// debug view Materials: grass green, wood brown, sand yellow, stone grey (over the scene)
vec3 gs_material_debug(vec3 c) {
    vec4 m = gsm_classes(c);
    vec3 k = m.x * vec3(0.0, 0.62, 0.45) + m.y * vec3(0.55, 0.30, 0.10) + m.z * vec3(0.94, 0.89, 0.26) + m.w * vec3(0.6, 0.6, 0.6);
    return gs_lin(k);
}
)mat";
}

}  // namespace great_sea
