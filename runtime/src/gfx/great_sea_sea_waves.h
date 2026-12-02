// SPDX-License-Identifier: MPL-2.0
// Great Sea Renderer, the sea: wave shading, cel highlight lines, distance detail (row 6 of SeaUniforms).
// Included by great_sea_sea.h (after SeaInputs); its shader text goes into gs_sea (GLSL / MSL common subset:
// vec2/vec3/vec4, no texture calls except GS_SCENE / GS_DEPTH, no gl_ names).
//
// The game's sea mesh has real wave geometry: the surface normal is estimated from the depth of the four rim
// neighbours gs_sea already has (2 px at 720p), then wave faces turned toward the sun step a little lighter and
// faces turned away a little darker and cooler (two flat cel steps); thin broken pale lines trace the wave
// crests (local height maxima); far away a finer, calmer octave of the drifting variation, faded out by the
// pixel's footprint so the horizon does not shimmer.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace great_sea {

// WWHD_GREAT_SEA_WAVES=<0..2>: master strength (default 1; 0 = the look before this file's effects)
inline float sea_waves_strength(const char* e) {
    if (!e || !*e) return 1.0f;
    char* end = nullptr;
    const float v = std::strtof(e, &end);
    if (end == e || !std::isfinite(v)) return 1.0f;
    return std::clamp(v, 0.0f, 2.0f);
}

// row 6 (s6): .w master strength; .xyz unused
inline void build_sea_waves(const SeaInputs& in, float row[4]) {
    (void)in;
    static const float strength = sea_waves_strength(std::getenv("WWHD_GREAT_SEA_WAVES"));
    row[0] = row[1] = row[2] = 0.0f;
    row[3] = strength;
}

inline const char* sea_shader_waves() {
    return R"sea(
// --- waves: strengths (all scale with the row's strength s6.w and the Ocean slider q.k) ---
#define GSW_LIGHT 0.16        // sunward wave faces: colour x (1 + this)
#define GSW_DARK 0.13         // faces turned away: colour x (1 - this), slightly cooler
#define GSW_STEP 0.02         // slope toward / away from the sun (dot of the normal's xz with the sun's xz) for a step
#define GSW_PROC 0.05        // the wave pattern's slope (per unit of noise gradient)
#define GSW_EDGE 0.012        // width of the cel step (crisp)
#define GSW_SHADE_F0 8.0      // shading fades out between these footprints (world units per pixel; depth precision)
#define GSW_SHADE_F1 40.0
#define GSW_LINE 0.55         // crest lines: mix toward pale
#define GSW_RIDGE 0.1         // a crest must bulge this many world units per unit of footprint over the tap spacing
#define GSW_LINE_F0 4.0       // lines fade out between these footprints
#define GSW_LINE_F1 16.0
#define GSW_DETAIL 0.10       // the far octave: colour x (1 +- this / 2)
#define GSW_DETAIL_NEAR0 800.0   // ... fading in with distance (the game's own waves carry the near sea)
#define GSW_DETAIL_NEAR1 3000.0
// world position (x, height, z) and view depth of a screen point (gs_shade's reconstruction; x / z wrap with the eye)
vec4 gsw_pos(vec2 uv, float d, GS p, GSSea s) {
    float rx = (uv.x * 2.0 - 1.0) * p.v0.x;
    float ry = (1.0 - uv.y * 2.0) * p.v0.y;
    float z = gs_viewz(d, p);
    vec2 w = vec2(s.s1.x + rx * s.s1.z + ry * s.s2.x, s.s1.y + rx * s.s1.w + ry * s.s2.y);
    return vec4(s.s2.z + z * w.x, p.v1.w + z * (p.v1.x + rx * p.v1.y + ry * p.v1.z), s.s2.w + z * w.y, z);
}
// a neighbour counts if it is water (when tags are on), not sky, near sea level and at a similar depth
float gsw_ok(vec4 w, float d, float tag, GSSeaPx q) {
    bool ok = d < 0.99999 && abs(w.y) < 60.0 && abs(w.w - q.z) < 0.25 * q.z + 40.0;
    if (q.tags) ok = ok && gs_tag(tag) == 2;
    return ok ? 1.0 : 0.0;
}
// a crest between two taps: a / b the centre's height above each; 1 when the maximum lies within half a pixel
float gsw_ridge(float a, float b, float r, float eps) {
    float t = a + b;
    if (a <= 0.0 || b <= 0.0 || t <= eps) return 0.0;
    float x = abs(b - a) / (2.0 * t);  // the crest's offset from the centre, in tap spacings (parabola fit)
    return (1.0 - gs_ss(0.5 / r, 1.0 / r, x)) * gs_ss(eps, 2.0 * eps, t);
}
// slow drifting variation of the open sea (the drift is a whole period per clock wrap: seamless)
vec3 gs_sea_waves(vec3 c, GS p, GSSea s, GSSeaPx q, GS_TEXP) {
    float var = gss_noise(q.P / 512.0 + vec2(q.t, -q.t) * 0.015625, 16.0);
    float w = s.s6.w * q.k * q.open;
    if (w <= 0.0) return c * (1.0 + (var - 0.5) * 0.08 * q.open * q.k);
    vec2 sz = q.pixel / q.uv;
    float F = q.dist * 2.0 * p.v0.y / sz.y;  // world units per pixel
    float on = min(s.s6.w, 1.0);
    // distance detail: the base octave loses its shimmer at the horizon, a finer calmer one joins far away
    float base = mix(1.0, 1.0 - gs_ss(96.0, 256.0, F), on);
    float fine = gss_noise(q.P / 128.0 + vec2(-q.t, q.t) * 0.0625, 64.0);
    float amp = GSW_DETAIL * w * gs_ss(GSW_DETAIL_NEAR0, GSW_DETAIL_NEAR1, q.dist) * (1.0 - gs_ss(24.0, 64.0, F));
    c = c * (1.0 + (var - 0.5) * 0.08 * q.open * q.k * base) * (1.0 + (fine - 0.5) * amp);
    float clear = 1.0 - q.haze;
    float fadeS = (1.0 - gs_ss(GSW_SHADE_F0, GSW_SHADE_F1, F)) * clear * w;
    float fadeL = (1.0 - gs_ss(GSW_LINE_F0, GSW_LINE_F1, F)) * clear * w;
    if (max(fadeS, fadeL) <= 0.0) return min(c, vec3(1.0));
    // the rim neighbours (left, right, above, below; 2 px at 720p); without tags gs_sea has none, so tap them
    float r = max(2.0, floor(sz.y / 360.0 + 0.5));
    vec2 lo = 0.5 / sz;
    vec2 uvL = clamp(q.uv - vec2(r, 0.0) / sz, lo, 1.0 - lo);
    vec2 uvR = clamp(q.uv + vec2(r, 0.0) / sz, lo, 1.0 - lo);
    vec2 uvA = clamp(q.uv - vec2(0.0, r) / sz, lo, 1.0 - lo);
    vec2 uvB = clamp(q.uv + vec2(0.0, r) / sz, lo, 1.0 - lo);
    vec4 nd = q.nDepth;
    if (!q.tags) nd = vec4(GS_DEPTH(uvL), GS_DEPTH(uvR), GS_DEPTH(uvA), GS_DEPTH(uvB));
    vec4 wL = gsw_pos(uvL, nd.x, p, s);
    vec4 wR = gsw_pos(uvR, nd.y, p, s);
    vec4 wA = gsw_pos(uvA, nd.z, p, s);
    vec4 wB = gsw_pos(uvB, nd.w, p, s);
    float kL = gsw_ok(wL, nd.x, q.nTag.x, q);
    float kR = gsw_ok(wR, nd.y, q.nTag.y, q);
    float kA = gsw_ok(wA, nd.z, q.nTag.z, q);
    float kB = gsw_ok(wB, nd.w, q.nTag.w, q);
    vec3 C = vec3(q.P.x, q.height, q.P.y);
    // tangents (one-sided where a neighbour is missing), the normal facing up
    vec3 tx = mix(C, wR.xyz, kR) - mix(C, wL.xyz, kL);
    vec3 ty = mix(C, wB.xyz, kB) - mix(C, wA.xyz, kA);
    vec3 n = cross(tx, ty);
    float nl = length(n);
    // the slope: the mesh's own (from depth; the game's sea is nearly flat) plus a world-anchored wave pattern
    // (two octaves drifting; whole periods at the sea period and the clock wrap), so the cel steps read on any sea
    vec2 slope = vec2(0.0, 0.0);
    float a = fadeS;
    if (nl > 1e-6 && kL + kR > 0.0 && kA + kB > 0.0) {
        n = n / nl;
        if (n.y < 0.0) n = -n;
        a = a * (1.0 - gs_ss(0.6, 0.9, length(n.xz)));  // a steep "normal" is a depth discontinuity
        slope = n.xz;
    }
    vec2 x1 = q.P / 256.0 + vec2(q.t, -q.t) * 0.03125;
    vec2 x2 = q.P.yx / 128.0 + vec2(-q.t, q.t) * 0.0625;
    float e = 0.08;
    slope += GSW_PROC * vec2(gss_noise(x1 + vec2(e, 0.0), 32.0) - gss_noise(x1 - vec2(e, 0.0), 32.0),
                             gss_noise(x1 + vec2(0.0, e), 32.0) - gss_noise(x1 - vec2(0.0, e), 32.0)) / (2.0 * e);
    slope += 0.5 * GSW_PROC * vec2(gss_noise(x2 + vec2(0.0, e), 64.0) - gss_noise(x2 - vec2(0.0, e), 64.0),
                                   gss_noise(x2 + vec2(e, 0.0), 64.0) - gss_noise(x2 - vec2(e, 0.0), 64.0)) / (2.0 * e);
    // cel steps: lit / shaded relative to a flat sea; no sun (night, hidden) leaves s0.xz at zero
    float dl = dot(slope, s.s0.xz) * s.s0.w;
    float up = gs_ss(GSW_STEP, GSW_STEP + GSW_EDGE, dl);
    float dn = gs_ss(GSW_STEP, GSW_STEP + GSW_EDGE, -dl);
    c = mix(c, c * (1.0 + GSW_LIGHT), up * a);
    c = mix(c, c * (1.0 - GSW_DARK) * vec3(0.96, 0.99, 1.03), dn * a);
    // crest lines: the height is a local maximum along a screen axis, broken by a world-anchored mask
    float eps = GSW_RIDGE * max(F, 0.25);
    float ridge = max(kL * kR * gsw_ridge(q.height - wL.y, q.height - wR.y, r, eps),
                      kA * kB * gsw_ridge(q.height - wA.y, q.height - wB.y, r, eps));
    float brk = gs_ss(0.42, 0.5, gss_noise(q.P / 64.0, 128.0));
    float line = ridge * brk * fadeL * GSW_LINE * mix(0.35, 1.0, q.day);
    vec3 pale = mix(vec3(0.9, 0.96, 1.0), p.v2.xyz, q.haze);
    c = mix(c, max(pale, c), line);
    return min(c, vec3(1.0));
}
)sea";
}

}  // namespace great_sea
