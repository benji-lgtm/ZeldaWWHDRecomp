// SPDX-License-Identifier: MPL-2.0
// Great Sea Renderer, the sea: the sky and the world in the water, the horizon glow (row 4 of SeaUniforms).
// Included by great_sea_sea.h (after SeaInputs); its shader text goes into gs_sea (GLSL / MSL common subset:
// vec2/vec3/vec4, no texture calls except GS_SCENE / GS_DEPTH, no gl_ names).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace great_sea {

// WWHD_GREAT_SEA_REFLECT=<0..2>: the master strength (default 1; 0 = the scaffold's sky mix only, no additions)
inline float sea_reflect_strength(const char* e) {
    if (!e || !*e) return 1.0f;
    const float v = std::strtof(e, nullptr);
    return std::isfinite(v) ? std::clamp(v, 0.0f, 2.0f) : 1.0f;
}

// row 4 (s4): x the horizon glow's sun factor (sun up x clear sky, 0 at night), y z unused, w master strength
inline void build_sea_reflect_with(const SeaInputs& in, float row[4], float strength) {
    const float day = std::clamp(std::isfinite(in.daylight) ? in.daylight : 0.0f, 0.0f, 1.0f);
    const float storm = std::clamp(std::isfinite(in.storm) ? in.storm : 0.0f, 0.0f, 1.0f);
    row[0] = in.sunVisible ? day * (1.0f - storm) : 0.0f;
    row[1] = row[2] = 0.0f;
    row[3] = std::isfinite(strength) ? std::clamp(strength, 0.0f, 2.0f) : 0.0f;
}
inline void build_sea_reflect(const SeaInputs& in, float row[4]) {
    static const float strength = sea_reflect_strength(std::getenv("WWHD_GREAT_SEA_REFLECT"));
    build_sea_reflect_with(in, row, strength);
}

inline const char* sea_shader_reflect() {
    return R"sea(
// ---- tuning (all scale with s4.w, the master strength, and q.k, the Ocean slider)
#define kReflWorld 0.34       // world mirrored in the water at grazing views (0..1 of the mix)
#define kReflNear 0.25        // ... and looking down into near water (fraction of kReflWorld)
#define kReflChar 0.45        // characters reflect at this fraction (soft, never a sharp double)
#define kReflWobble 0.07      // wave tilt of the mirror (normal x/z); breaks the image into bands
#define kReflFadeNear 25000.0  // water farther than this fades its world reflection ...
#define kReflFadeFar 70000.0   // ... to none here (units: world)
#define kReflEdge 0.06        // screen-edge fade width (uv) where the march leaves the picture
#define kReflSteps 14.0       // march taps (one GS_DEPTH each; one GS_SCENE on the hit)
#define kReflGrow 1.8         // march step growth (geometric)
#define kTodSky 1.0           // how far the sky colour in the water leans to the time of day
#define kTodBody 0.18         // ... and how much the far open sea body leans with it
#define kHorizonGlow 0.55     // the horizon line's peak (screen-blended, never past white)
#define kHorizonNoon 0.35     // its strength at noon relative to golden hour
#define kHorizonAway 0.25     // its strength facing away from the sun relative to towards it
#define kHorizonPx 1.6        // its half-width in pixels (below the horizon; the sky side is twice that)

// the time-of-day tint of the sky seen in the water: deep blue at dusk and night, pale at noon, amber at
// golden hour (multiplies the haze / fog colour, so the game's own sky colour stays the base)
vec3 gsr_tint(GSSea s) {
    vec3 t = mix(vec3(0.55, 0.72, 1.2), vec3(1.04, 1.05, 1.06), clamp(s.s0.w, 0.0, 1.0));
    return mix(t, vec3(1.3, 0.95, 0.62), clamp(s.s3.w, 0.0, 1.0) * clamp(s.s0.w * 2.0, 0.0, 1.0));
}

// the world in the water: a screen-space march of the view ray mirrored at the sea plane, the mirror tilted
// by slow world-anchored waves; misses keep the sky colour mixed before it
vec3 gsr_world(vec3 c, GS p, GSSea s, GSSeaPx q, float graze, float str, GS_TEXP) {
    float w = q.open * q.k * str * kReflWorld * mix(kReflNear, 1.0, graze * graze * graze)
            * (1.0 - gs_ss(kReflFadeNear, kReflFadeFar, q.dist));
    if (w < 0.004 || s.s3.z <= 0.0 || !gs_has_depth(p)) return c;
    vec3 F = vec3(s.s1.x, p.v1.x, s.s1.y);
    vec3 Rt = vec3(s.s1.z, p.v1.y, s.s1.w);
    vec3 U = vec3(s.s2.x, p.v1.z, s.s2.y);
    // the wave normal: one octave, 64 units a cell, drifting (8 units/s: whole periods at the clock wrap)
    float amp = kReflWobble * (1.0 - 0.7 * gs_ss(3000.0, 20000.0, q.dist));
    float nx = gss_noise(q.P / 64.0 + vec2(q.t / 8.0, 0.0), 128.0) - 0.5;
    float nz = gss_noise(q.P.yx / 64.0 + vec2(37.0, q.t / 8.0), 128.0) - 0.5;
    vec3 n = normalize(vec3(nx * amp * 2.0, 1.0, nz * amp * 2.0));
    vec3 r = q.d - 2.0 * dot(q.d, n) * n;
    if (r.y <= 0.002) return c;
    vec3 X = q.z * (F + q.rx * Rt + q.ry * U);  // the water point, relative to the eye
    X.y = -p.v1.w;                              // on the plane
    float t = max(30.0, q.dist * 0.01);
    float prev = q.z;  // the view depth where the ray was one step before
    for (int i = 0; i < int(kReflSteps); i++) {
        vec3 Y = X + r * t;
        float vz = dot(Y, F);
        if (vz <= p.v0.z) break;
        vec2 ndc = vec2(dot(Y, Rt) / (vz * p.v0.x), dot(Y, U) / (vz * p.v0.y));
        vec2 uv = vec2(ndc.x * 0.5 + 0.5, 0.5 - ndc.y * 0.5);
        float edge = min(min(uv.x, 1.0 - uv.x), min(uv.y, 1.0 - uv.y));
        if (edge <= 0.0) break;
        float d = GS_DEPTH(uv);
        if (d < 0.99999) {
            float sz = gs_viewz(d, p);
            float rxs = ndc.x * p.v0.x;
            float rys = ndc.y * p.v0.y;
            float sh = p.v1.w + sz * (p.v1.x + rxs * p.v1.y + rys * p.v1.z);  // the scene point's world height
            if (vz > sz && sz > prev - 20.0 && sh > 25.0) {  // the surface lies within the last step (no foreground smear)
                vec4 e = GS_SCENE(uv);
                int tag = q.tags ? gs_tag(e.w) : 0;
                if (tag != 2) {
                    vec3 col = (gs_flags(p) & 2) != 0 ? max(e.xyz, vec3(0.0)) : gs_lin(e.xyz);
                    col = mix(col, p.v2.xyz, q.haze);
                    float hw = w * gs_ss(0.0, kReflEdge, edge) * (tag == 3 ? kReflChar : 1.0);
                    return mix(c, min(col, vec3(1.0)), clamp(hw, 0.0, 0.8));
                }
            }
        }
        prev = vz;
        t = t * kReflGrow;
    }
    return c;
}

// the sky in the water: towards the horizon open water mirrors the sky's colour, warm at golden hour and
// brightest in the sun's direction (a luminous horizon), leaning to the time of day; then the world
vec3 gs_sea_reflect(vec3 c, GS p, GSSea s, GSSeaPx q, GS_TEXP) {
    float str = s.s4.w;
    float graze = 1.0 - clamp(abs(q.d.y), 0.0, 1.0);
    float refl = graze * graze * graze * graze;
    vec2 fx = normalize(q.d.xz + vec2(0.00001, 0.0));
    vec2 sx = normalize(s.s0.xz + vec2(0.00001, 0.0));
    float toSun = max(dot(fx, sx), 0.0);
    toSun = toSun * toSun * toSun * q.day;
    vec3 tint = mix(vec3(1.0), gsr_tint(s), clamp(kTodSky * str, 0.0, 1.0));
    vec3 skyCol = p.v2.xyz * tint * (1.1 + 0.2 * s.s3.w) + q.sunCol * q.day * (0.04 + 0.5 * s.s3.w) * (0.4 + toSun);
    if (str > 0.0) skyCol = min(skyCol, vec3(1.0));  // (strength 0: the scaffold's mix exactly)
    c = mix(c, skyCol, clamp(q.open * refl * (0.22 + 0.3 * s.s3.w + 0.15 * toSun) * q.k, 0.0, 0.75));
    if (str <= 0.0 || q.open <= 0.0) return c;
    // the far open sea leans with the sky (near water keeps the game's saturated blue)
    c = mix(c, min(c * gsr_tint(s), vec3(1.0)), clamp(q.open * graze * graze * kTodBody * str * q.k, 0.0, 0.5));
    return gsr_world(c, p, s, q, graze, str, GS_TEXA);
}

// every pixel (sky included), after the sea and before the air (gs_shade): the horizon glow, a thin bright
// line where the sea meets the sky, strongest at golden hour towards the sun, none at night
vec3 gs_sea_horizon(vec3 c, GS p, GSSea s, bool sky, bool hasDepth, vec2 uv, vec2 pixel, float dist, float height, float haze, GS_TEXP) {
    float a = s.s4.x * s.s4.w * kHorizonGlow * mix(kHorizonNoon, 1.0, clamp(s.s3.w, 0.0, 1.0)) * clamp(p.v3.w / 0.6, 0.0, 1.5);
    if (a <= 0.001 || s.s3.z <= 0.0) return c;
    float bg = sky ? 1.0 : 1.0 - gs_ss(20.0, 60.0, abs(height));  // sky and sea only, never islands or the ship
    if (bg <= 0.0) return c;
    vec2 ndc = vec2(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0);
    float rx = ndc.x * p.v0.x;
    float ry = ndc.y * p.v0.y;
    vec3 dw = vec3(s.s1.x + rx * s.s1.z + ry * s.s2.x, p.v1.x + rx * p.v1.y + ry * p.v1.z, s.s1.y + rx * s.s1.w + ry * s.s2.y);
    float elev = dw.y / length(dw);
    float px = 2.0 * p.v0.y * uv.y / max(pixel.y, 1.0);  // elevation per pixel, about (scene height = pixel / uv)
    float wid = kHorizonPx * px * (elev > 0.0 ? 2.0 : 1.0);
    float x = elev / max(wid, 0.00001);
    float line = exp(-x * x);
    if (line < 0.004) return c;
    vec2 fx = normalize(dw.xz + vec2(0.00001, 0.0));
    vec2 sx = normalize(s.s0.xz + vec2(0.00001, 0.0));
    float toSun = max(dot(fx, sx), 0.0);
    toSun = toSun * toSun * toSun * toSun;
    vec3 col = mix(vec3(1.0, 0.95, 0.84), vec3(1.0, 0.62, 0.32), clamp(s.s3.w, 0.0, 1.0));
    float g = clamp(a * line * bg * mix(kHorizonAway, 1.0, toSun), 0.0, 0.8);
    return c + col * g * max(vec3(1.0) - c, vec3(0.0));
}
)sea";
}

}  // namespace great_sea
