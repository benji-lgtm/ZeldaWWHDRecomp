// SPDX-License-Identifier: MPL-2.0
// Great Sea Renderer, the sea: the sun path and its sparkles, moonlight, wave-crest glow (row 5 of SeaUniforms).
// Included by great_sea_sea.h (after SeaInputs); its shader text goes into gs_sea (GLSL / MSL common subset:
// vec2/vec3/vec4, no texture calls except GS_SCENE / GS_DEPTH, no gl_ names).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace great_sea {

// WWHD_GREAT_SEA_GLINT=<0..2>: this file's master strength (unset or garbage: 1; 0: the plain sun path and sparkles)
inline float glint_strength_from_env(const char* e) {
    if (!e || !*e) return 1.0f;
    char* end = nullptr;
    const float v = std::strtof(e, &end);
    return end != e && std::isfinite(v) ? std::clamp(v, 0.0f, 2.0f) : 1.0f;
}

// row 5 (s5): xyz = direction towards the moon x moonlight amount (0 = none), w = strength.
// Moonlight fades in as the daylight drops from kMoonDayHi to kMoonDayLo, and only under a clear sky.
inline void build_sea_glint(const SeaInputs& in, float row[4], float strength) {
    constexpr float kMoonDayLo = 0.1f, kMoonDayHi = 0.3f;
    row[0] = row[1] = row[2] = 0.0f;
    row[3] = std::isfinite(strength) ? std::clamp(strength, 0.0f, 2.0f) : 0.0f;
    const float ml = std::sqrt(in.moon[0] * in.moon[0] + in.moon[1] * in.moon[1] + in.moon[2] * in.moon[2]);
    if (!in.moonVisible || !in.camValid || !std::isfinite(ml) || ml < 1e-4f) return;
    const float day = std::isfinite(in.daylight) ? in.daylight : 1.0f, storm = std::isfinite(in.storm) ? in.storm : 1.0f;
    const float night = std::clamp((kMoonDayHi - day) / (kMoonDayHi - kMoonDayLo), 0.0f, 1.0f);
    const float amount = night * (1.0f - std::clamp(storm, 0.0f, 1.0f));
    for (int i = 0; i < 3; i++) row[i] = in.moon[i] / ml * amount;
}
inline void build_sea_glint(const SeaInputs& in, float row[4]) {
    static const float strength = glint_strength_from_env(std::getenv("WWHD_GREAT_SEA_GLINT"));
    build_sea_glint(in, row, strength);
}

inline const char* sea_shader_glint() {
    return R"sea(
// row 5 strengths (each x the row's master strength s5.w; at 0 the plain sun path and sparkles)
// (play test: big four-point stars all over the water read as confetti; sparkles stay small dashes, few, and
// gather in the middle of the light's path)
#define GSG_BIG 0.0          // sparkles larger (more so at golden hour)
#define GSG_FLARE 0.3        // a longer cross flare (x the sparkle size)
#define GSG_STAR 0.25        // the core from a round dash to a four-point star
#define GSG_GOLD 0.5         // sparkles brighter at golden hour (s3.w)
#define GSG_SCATTER 0.0      // share of cells with a sparkle outside the sun path (wave faces turned to the sun)
#define GSG_MOON_PATH 0.06   // the moon's silver path on the water
#define GSG_MOON_SPARK 0.3   // sparkles in the moon's path
#define GSG_CREST 0.2        // turquoise glow through thin wave tops, backlit by a low-to-mid sun

// one candidate sparkle per world cell; the cell grows with distance so a sparkle stays a few pixels.
// path: 0..1 in the light's path; chance: share of cells with a sparkle; scatter: extra share on wave faces turned
// to the light (dir: its horizontal direction); amount: brightness; g: row strength; gold: warmth
vec3 gsg_sparkle(vec3 c, GS p, GSSeaPx q, float path, float chance, float scatter, vec2 dir, float amount, vec3 col,
                 float g, float gold) {
    float H = q.pixel.y / max(q.uv.y, 0.000001);
    float foot = q.dist * 2.0 * p.v0.y / H;  // world units per pixel, across the view
    float sy = max(abs(q.d.y), 0.02);
    float cell = clamp(exp2(ceil(log2(max(foot * 32.0 / sqrt(sy), 32.0)))), 32.0, 4096.0);
    float per = 8192.0 / cell;
    vec2 ci = floor(q.P / cell);
    float h1 = gss_h(ci, per);
    float h2 = gss_h(ci + vec2(37.0, 11.0), per);
    float h3 = gss_h(ci + vec2(5.0, 71.0), per);
    if (scatter > 0.0) {
        // a world wave pattern at the cell's centre (one decision per cell): its slope down towards the light
        vec2 w = (ci + vec2(0.5, 0.5)) * cell / 64.0 + vec2(0.25, 0.125) * q.t;
        float face = gss_noise(w, 128.0) - gss_noise(w + dir * 0.35, 128.0);
        chance = chance + scatter * gs_ss(0.0, 0.08, face);
    }
    if (h1 < chance) {
        vec2 off = q.P - (ci + vec2(0.2, 0.2) + 0.6 * vec2(h2, h3)) * cell;
        vec2 a = normalize(q.d.xz + vec2(0.00001, 0.0));
        float across = (off.x * a.y - off.y * a.x) / foot;  // pixels
        float along = dot(off, a) * sy / foot;
        float tw = fract(h2 * 7.13 + q.t * (0.45 + h3));
        float size = (0.8 + 0.8 * H / 720.0) * (1.0 + 0.4 * path) * gs_ss(0.0, 0.12, tw) * (1.0 - gs_ss(0.3, 0.55, tw));
        size = size * (1.0 + g * GSG_BIG * (0.6 + 0.8 * gold));
        float sx = across / (1.0 + 2.5 * path);  // in the sun's path: horizontal dashes
        float rr = length(vec2(sx, along));
        rr = mix(rr, (abs(sx) + abs(along)) * 0.8, clamp(g * GSG_STAR, 0.0, 1.0));  // a diamond core: four points
        float arms = min(abs(across), abs(along));
        float st = max(1.0 - rr / max(size, 0.001),
                       max(1.0 - arms / (0.6 + 0.6 * g), 0.0) * max(1.0 - rr / max(size * (2.4 + g * GSG_FLARE), 0.001), 0.0));
        float sp = gs_ss(0.3, 0.6, st) * amount * (1.0 + g * GSG_GOLD * gold) * (1.0 - gs_ss(15000.0, 40000.0, q.dist));
        c = mix(c, mix(col, p.v2.xyz, q.haze), clamp(sp, 0.0, 1.0));
    }
    return c;
}

// the sun: a lighter band of water where the waves mirror it, and sparkles in it; turquoise light through the wave
// tops between the camera and a low sun; at night the moon's silver path
vec3 gs_sea_glint(vec3 c, GS p, GSSea s, GSSeaPx q, GS_TEXP) {
    float g = s.s5.w;
    float glint = s.s3.y * q.k * q.open;
    if (glint > 0.0) {
        vec3 L = s.s0.xyz;
        vec3 hv = normalize(L - q.d);  // the facet normal that mirrors the sun into the eye
        float tilt2 = (hv.x * hv.x + hv.z * hv.z) / max(hv.y * hv.y, 0.0001);
        float path = exp(-tilt2 / 0.06) * gs_ss(-0.02, 0.06, L.y);
        // the sun's path: a lighter band of water with a crisp cel edge and a glow; the sparkles make it glitter
        c = c + q.sunCol * (gs_ss(0.35, 0.6, path) * 0.07 + path * 0.1) * glint * (1.0 + 0.4 * g);
        vec2 ld = normalize(L.xz + vec2(0.00001, 0.0));
        float gold = s.s3.w;
        // a sparse scatter outside the path while the sun is up, fewer at noon (no glitter carpet)
        float scatter = g * GSG_SCATTER * gs_ss(0.05, 0.2, L.y) * (0.35 + 0.65 * gold);
        c = gsg_sparkle(c, p, q, path, path * path * mix(0.8, 0.4, min(g, 1.0)), scatter, ld, glint, q.sunCol * 1.5, g, gold);
        if (g > 0.0) {
            // wave-crest glow: thin wave tops lit from behind, a world-anchored wave pattern, one soft cel step
            float elev = gs_ss(0.03, 0.12, L.y) * (1.0 - gs_ss(0.35, 0.6, L.y));
            float back = gs_ss(0.4, 0.85, dot(normalize(q.d.xz + vec2(0.00001, 0.0)), ld));
            float close = 1.0 - gs_ss(3000.0, 9000.0, q.dist);
            float amt = g * GSG_CREST * glint * elev * back * close * (1.0 - q.haze);
            if (amt > 0.0) {
                float w = gss_noise(q.P / 64.0 + vec2(0.25, 0.125) * q.t, 128.0) * 0.65 +
                          gss_noise(q.P / 32.0 + vec2(-0.5, 0.25) * q.t, 256.0) * 0.35;
                c = c + max(vec3(1.0) - c, vec3(0.0)) * vec3(0.25, 0.85, 0.7) * (amt * gs_ss(0.6, 0.68, w));
            }
        }
    }
    // the moon (row 5 xyz: its direction x the moonlight amount): a cool silver path and faint sparkles in it
    float moon = length(s.s5.xyz);
    float mk = g * moon * q.k * q.open;
    if (mk > 0.001) {
        vec3 M = s.s5.xyz / moon;
        vec3 hm = normalize(M - q.d);
        float tm = (hm.x * hm.x + hm.z * hm.z) / max(hm.y * hm.y, 0.0001);
        float mpath = exp(-tm / 0.03) * gs_ss(0.02, 0.1, M.y);  // narrower than the sun's
        vec3 silver = vec3(0.72, 0.8, 0.95);
        float band = GSG_MOON_PATH * mk * (1.0 - q.haze) * (gs_ss(0.35, 0.6, mpath) * 0.6 + mpath * 0.4);
        c = c + max(vec3(1.0) - c, vec3(0.0)) * silver * band;
        if (mpath > 0.01)
            c = gsg_sparkle(c, p, q, mpath, mpath * mpath * 0.25, 0.0, vec2(0.0, 0.0), GSG_MOON_SPARK * mk, silver, min(g, 1.0), 0.0);
    }
    return c;
}
)sea";
}

}  // namespace great_sea
