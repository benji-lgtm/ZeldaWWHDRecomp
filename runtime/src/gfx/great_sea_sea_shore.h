// SPDX-License-Identifier: MPL-2.0
// Great Sea Renderer, the sea: depth colour and shallows, caustics, shore foam (row 7 of SeaUniforms).
// Included by great_sea_sea.h (after SeaInputs); its shader text goes into gs_sea (GLSL / MSL common subset:
// vec2/vec3/vec4, no texture calls except GS_SCENE / GS_DEPTH, no gl_ names).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace great_sea {

// row 7 (s7): x caustic light (daylight x clear sky, dimmer without the sun), w master strength 0..2
// (WWHD_GREAT_SEA_SHORE, default 1; 0 = the look before the shore upgrade)
inline float sea_shore_strength(const char* env) {
    if (!env || !*env) return 1.0f;
    const float v = std::strtof(env, nullptr);
    return std::isfinite(v) ? std::clamp(v, 0.0f, 2.0f) : 1.0f;
}
inline void build_sea_shore(const SeaInputs& in, float row[4]) {
    static const float strength = sea_shore_strength(std::getenv("WWHD_GREAT_SEA_SHORE"));
    const float day = std::clamp(std::isfinite(in.daylight) ? in.daylight : 0.0f, 0.0f, 1.0f);
    const float storm = std::clamp(std::isfinite(in.storm) ? in.storm : 0.0f, 0.0f, 1.0f);
    row[0] = day * (1.0f - 0.8f * storm) * (in.sunVisible ? 1.0f : 0.4f);
    row[1] = row[2] = 0.0f;
    row[3] = strength;
}

inline const char* sea_shader_shore() {
    return R"sea(
// shore tuning (all scale with s.s7.w, the row strength, and q.k; strength 0 = the look before this upgrade)
#define GSSH_TURQ 0.55         // depth colour: how far water near a shore moves to turquoise
#define GSSH_TURQ_R 420.0      // depth colour: world radius of the near-shore band (wobbles +-30%)
#define GSSH_TURQ_FAR 9000.0   // depth colour: gone by this distance (no taps past it)
#define GSSH_CAUSTIC 0.45      // caustics: brightness of the lines on sand under shallow water
#define GSSH_CAUSTIC_SIZE 64.0 // caustics: world size of a cell (8192 / it must be whole: the pattern tiles)
#define GSSH_CAUSTIC_FAR 3500.0 // caustics: gone by this distance (thin lines would shimmer)
#define GSSH_PULSE 0.2         // foam: how much the edge band swells and shrinks with the waves
#define GSSH_PERIOD 4.0        // foam: seconds per wave (1024 / it must be whole: the clock wraps)
#define GSSH_WASH 0.35         // foam: opacity of the broken wash band behind the edge
#define GSSH_WASH_R 70.0       // foam: world reach of the wash at its furthest (it retreats to 30%)
#define GSSH_WASH_FAR 4000.0   // foam: wash gone by this distance (no taps past it)
// is there land or a boat (tag 1 or 3) rising at about this water pixel's depth, `wr` world units away in
// any of four screen directions? 4 samples = 4 GS_SCENE + 4 GS_DEPTH taps; the vertical reach is foreshortened
float gssh_near(GS p, GSSeaPx q, float wr, GS_TEXP) {
    vec2 size = q.pixel / q.uv;
    float rpx = clamp(wr * size.y / (2.0 * q.z * max(p.v0.y, 0.01)), 2.0, size.y * 0.12);
    vec2 o = vec2(rpx / size.x, rpx * max(abs(q.d.y), 0.12) / size.y);
    float hit = 0.0;
    for (int i = 0; i < 4; i++) {
        vec2 dir = vec2(i == 0 ? -1.0 : (i == 1 ? 1.0 : 0.0), i == 2 ? -1.0 : (i == 3 ? 1.0 : 0.0));
        vec2 u = clamp(q.uv + dir * o, vec2(0.0), vec2(1.0));
        int t = gs_tag(GS_SCENE(u).a);
        if (t == 1) {  // land only: a character here painted its silhouette one tap away in each direction
            float zt = gs_viewz(GS_DEPTH(u), p);
            vec2 nd = vec2(u.x * 2.0 - 1.0, 1.0 - u.y * 2.0);
            float ht = p.v1.w + zt * (p.v1.x + nd.x * p.v0.x * p.v1.y + nd.y * p.v0.y * p.v1.z);  // its world height
            if (abs(zt - q.z) < q.z * 0.08 + wr * 1.5 && ht < 60.0) hit += 0.5;  // meets the water (not a deck above it)
        }
    }
    return min(hit, 1.0);
}
// cel caustics: thin bright lines where two drifting world noises cross (loops that slide and reform)
float gssh_caustic(vec2 P, float t) {
    vec2 x = P / GSSH_CAUSTIC_SIZE;
    float a = gss_noise(x + vec2(t * 0.125, 0.0), 8192.0 / GSSH_CAUSTIC_SIZE);  // (drifts: whole periods per clock wrap)
    float b = gss_noise(x + vec2(17.0, 5.0) + vec2(0.0, -t * 0.125), 8192.0 / GSSH_CAUSTIC_SIZE);
    return 1.0 - gs_ss(0.025, 0.055, abs(a - b));
}
// the waves' rhythm at a world position, 0..1 (slow; nearby stretches of shore drift a little out of step)
float gssh_pulse(GSSeaPx q) {
    float ph = 6.2831853 * (q.t / GSSH_PERIOD + 0.6 * gss_noise(q.P / 1024.0, 8.0));
    return 0.5 + 0.5 * sin(ph);
}
// looking down into open water reads deeper and more saturated (the horizon lift is gs_shade's); the shallows
vec3 gs_sea_body(vec3 c, GS p, GSSea s, GSSeaPx q, GS_TEXP) {
    float l = gs_luma(c);
    vec3 deep = max(vec3(l) + (c - vec3(l)) * 1.3, vec3(0.0)) * vec3(0.92, 1.0, 1.02);  // deeper, not violet
    c = mix(c, deep, q.open * gs_ss(0.04, 0.45, -q.d.y) * 0.7 * q.k);
    vec3 lagoon = c * vec3(0.9, 1.08, 1.0) + vec3(0.0, 0.01, 0.006);
    c = mix(c, lagoon, q.shallow * 0.5 * q.k);
    float S = s.s7.w * min(q.k, 1.0);
    if (S <= 0.0) return c;
    // caustics on sand and rock under the shallows, brighter in sunlight
    float cf = q.shallow * s.s7.x * (1.0 - gs_ss(GSSH_CAUSTIC_FAR * 0.4, GSSH_CAUSTIC_FAR, q.dist));
    if (cf > 0.0) {
        float a = gssh_caustic(q.P, q.t) * cf * GSSH_CAUSTIC * S;
        vec3 hi = min(c * 1.4 + q.sunCol * 0.1, vec3(1.0));
        c = mix(c, mix(hi, p.v2.xyz, q.haze), min(a, 1.0));
    }
    // depth colour: open water within a wobbling world radius of a shore turns clear turquoise (the open sea
    // keeps the game's blue)
    if (q.tags && q.mat == 2 && gs_has_depth(p) && q.dist < GSSH_TURQ_FAR) {
        float wr = GSSH_TURQ_R * (0.7 + 0.6 * gss_noise(q.P / 128.0, 64.0));
        float shore = gssh_near(p, q, wr, GS_TEXA);
        if (shore > 0.0) {
            vec3 tq = min(c * vec3(0.8, 1.1, 1.02) + vec3(0.0, 0.03, 0.025) * (0.3 + 0.7 * q.day) * (1.0 - q.haze), vec3(1.0));
            c = mix(c, tq, min(shore * GSSH_TURQ * S * (1.0 - gs_ss(GSSH_TURQ_FAR * 0.5, GSSH_TURQ_FAR, q.dist)), 1.0));
        }
    }
    return c;
}
// foam: open water next to land or a boat that rises from it at the same depth (cliffs, rocks, piers, hulls)
vec3 gs_sea_foam(vec3 c, GS p, GSSea s, GSSeaPx q, GS_TEXP) {
    if (q.tags && q.mat == 2 && s.s3.z > 0.0) {
        float cov = 0.0;
        for (int i = 0; i < 4; i++) {
            int na = gs_tag(q.nTag[i]);
            int nb = gs_tag(q.fTag[i]);
            float za = gs_viewz(q.nDepth[i], p);
            float zb = gs_viewz(q.fDepth[i], p);
            float ha = p.v1.w + za * q.dy, hb = p.v1.w + zb * q.dy;
            if ((na == 1 || na == 3) && abs(za - q.z) < q.z * 0.03 + 12.0 && ha > 4.0 && ha < 60.0) cov = 1.0;
            if ((nb == 1 || nb == 3) && abs(zb - q.z) < q.z * 0.03 + 12.0 && hb > 4.0 && hb < 60.0) cov = max(cov, 0.65);
        }
        float S = s.s7.w;
        float pulse = S > 0.0 ? gssh_pulse(q) : 0.5;
        vec3 fc = mix(vec3(0.9, 0.96, 1.0) * (0.3 + 0.7 * q.day), p.v2.xyz, q.haze);
        // the wash: a softer broken band behind the edge that runs up to the shore and draws back
        if (S > 0.0 && cov < 1.0 && gs_has_depth(p) && q.dist < GSSH_WASH_FAR) {
            float wr = GSSH_WASH_R * (0.3 + 0.7 * pulse);
            float wash = gssh_near(p, q, wr, GS_TEXA);
            if (wash > 0.0) {
                float m = gss_noise(q.P / 16.0 + vec2(-q.t * 0.5, 0.0), 512.0);
                float w = gs_ss(-0.04, 0.04, 0.5 + 0.25 * pulse - m) * (1.0 - gs_ss(GSSH_WASH_FAR * 0.5, GSSH_WASH_FAR, q.dist));
                c = mix(c, fc, w * wash * GSSH_WASH * min(S, 1.0) * min(q.k, 1.0));
            }
        }
        // the edge: crisp bright band right at the contact, swelling and shrinking with the waves
        if (cov > 0.0) {
            float n = 0.6 * gss_noise(q.P / 32.0 + vec2(q.t * 0.25, 0.0), 256.0) + 0.4 * gss_noise(q.P / 16.0 + vec2(0.0, -q.t * 0.5), 512.0);
            float foam = gs_ss(-0.05, 0.05, cov * (1.0 - gs_ss(2500.0, 8000.0, q.dist)) * (0.95 + GSSH_PULSE * S * (pulse - 0.5)) - n);
            c = mix(c, fc, foam * min(0.85 + 0.05 * S, 0.95) * min(q.k, 1.0));
        }
    }
    return c;
}
)sea";
}

}  // namespace great_sea
