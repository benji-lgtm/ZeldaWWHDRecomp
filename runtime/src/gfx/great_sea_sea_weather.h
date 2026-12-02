// SPDX-License-Identifier: MPL-2.0
// Great Sea Renderer, the sea: the storm sea, cloud shadows on the water, rain (row 8 of SeaUniforms).
// Included by great_sea_sea.h (after SeaInputs); its shader text goes into gs_sea (GLSL / MSL common subset:
// vec2/vec3/vec4, no texture calls except GS_SCENE / GS_DEPTH, no gl_ names).
// All three effects are zero at storm 0 and rain 0 (a clear day is unchanged), open water only (never the
// characters, the boat or the shallows), in the cel style: flat tints and crisp white or pale shapes.
// The game's own cloud shadows (Graphics > Cloud shadows, metal_clouds.mm / vulkan/clouds.cpp) already darken
// the sea where the game's clouds are; this file adds only the overcast patches a storm brings.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace great_sea {

// WWHD_GREAT_SEA_WEATHER=<0..2>: the row's master strength (default 1; 0 = the look without this file)
inline float sea_weather_strength(const char* env) {
    if (!env || !*env) return 1.0f;
    const float v = std::strtof(env, nullptr);
    return std::isfinite(v) ? std::clamp(v, 0.0f, 2.0f) : 1.0f;
}

// row 8 (s8): storm 0..1, rain 0..1, daylight 0..1, strength (0 = off; all zero then)
inline void build_sea_weather(const SeaInputs& in, float row[4], float strength) {
    auto c01 = [](float v) { return std::isfinite(v) ? std::clamp(v, 0.0f, 1.0f) : 0.0f; };
    const bool on = strength > 0.0f && std::isfinite(strength);
    row[0] = on ? c01(in.storm) : 0.0f;
    row[1] = on ? c01(in.rain) : 0.0f;
    row[2] = on ? c01(in.daylight) : 0.0f;
    row[3] = on ? std::min(strength, 2.0f) : 0.0f;
}
inline void build_sea_weather(const SeaInputs& in, float row[4]) {
    static const float strength = sea_weather_strength(std::getenv("WWHD_GREAT_SEA_WEATHER"));
    build_sea_weather(in, row, strength);
}

inline const char* sea_shader_weather() {
    return R"sea(
// ---- tuning (world units, seconds)
#define GSW_STORM_TINT vec3(0.66, 0.84, 0.72)  // open water x this at full storm: darker, greener (blue drops most)
#define GSW_STORM_MIX 0.8                     // how far the full storm goes to that tint
#define GSW_CAP_CELL 512.0                    // whitecap cell (one candidate cap per cell)
#define GSW_CAP_DENSITY 0.45                  // share of cells with a cap at full storm
#define GSW_CAP_LIFE 2.56                     // seconds a cap lives (grows, holds, shrinks); 1024 / 2.56 whole
#define GSW_CAP_ALPHA 0.85                    // whitecap opacity
#define GSW_SHADOW_CELL 2048.0                // cloud shadow pattern scale (noise lattice)
#define GSW_SHADOW_DRIFT 5.0                  // pattern periods drifted per 1024 s (about 40 units/s; x (0.8, 0.6) whole)
#define GSW_SHADOW_TINT vec3(0.70, 0.78, 0.90)  // cool shade: water x this under a patch
#define GSW_SHADOW_MIX 0.5                    // shadow opacity
#define GSW_RING_CELL 64.0                    // rain ring cell (one candidate ring per cell and cycle)
#define GSW_RING_LIFE 0.64                    // seconds a ring expands and fades; 1024 / 0.64 whole
#define GSW_RING_DENSITY 0.5                  // share of cells with a ring at full rain
#define GSW_RING_RADIUS 18.0                  // final ring radius
#define GSW_RING_ALPHA 0.45                   // ring line opacity
#define GSW_RING_FAR 2500.0                   // rings fade out by this distance
// storm sea, cloud shadows, rain rings on open water (row s8: storm, rain, daylight, strength)
vec3 gs_sea_weather(vec3 c, GS p, GSSea s, GSSeaPx q, GS_TEXP) {
    float storm = s.s8.x;
    float rain = s.s8.y;
    float amt = min(q.k * s.s8.w * q.open, 1.0) * (1.0 - q.haze);
    if (amt <= 0.0 || storm + rain <= 0.0) return c;
    float H = q.pixel.y / max(q.uv.y, 0.000001);
    float foot = q.dist * 2.0 * p.v0.y / H;  // world units per pixel
    float sy = max(abs(q.d.y), 0.05);
    vec3 pale = vec3(0.92, 0.96, 0.97) * mix(0.5, 1.0, s.s8.z);  // white by day, moonlit grey-blue at night

    // storm: the open sea turns darker and greener (a flat tint, the cel regions stay)
    c = mix(c, c * GSW_STORM_TINT, GSW_STORM_MIX * storm * amt);

    // cloud shadows: drifting world-anchored patches, coverage grows with the storm, crisp-ish cel edge
    if (storm > 0.0) {
        float per = 8192.0 / GSW_SHADOW_CELL;
        vec2 drift = vec2(0.8, 0.6) * (q.t * GSW_SHADOW_DRIFT * per / 1024.0);
        vec2 x = q.P / GSW_SHADOW_CELL + drift;
        float n = gss_noise(x, per) * 0.65 + gss_noise(x * 2.0 + vec2(3.1, 7.7), per * 2.0) * 0.35;
        float th = mix(0.66, 0.46, storm);  // lower threshold = more of the sea under cloud
        float e = clamp(0.012 + foot / GSW_SHADOW_CELL, 0.012, 0.05);
        float sh = gs_ss(th - e, th + e, n) * gs_ss(0.0, 0.3, storm);
        c = mix(c, c * GSW_SHADOW_TINT, GSW_SHADOW_MIX * sh * amt);
    }

    // whitecaps: one candidate per world cell, re-rolled every life; an elongated fleck along the wind that
    // grows, holds and shrinks; crisp edge about a pixel wide; gone once a cap is a couple of pixels
    if (storm > 0.0) {
        float per = 8192.0 / GSW_CAP_CELL;
        vec2 ci = floor(q.P / GSW_CAP_CELL);
        float h0 = gss_h(ci + vec2(13.0, 29.0), per);
        float ph = q.t / GSW_CAP_LIFE + h0;
        float cyc = floor(ph);
        float life = ph - cyc;
        vec2 cr = ci + vec2(cyc * 7.0, cyc * 3.0);
        float h1 = gss_h(cr, per);
        float h2 = gss_h(cr + vec2(37.0, 11.0), per);
        float h3 = gss_h(cr + vec2(5.0, 71.0), per);
        float rmax = GSW_CAP_CELL * 0.12 * (0.6 + 0.4 * storm) * (0.7 + 0.3 * h3);
        float vis = gs_ss(1.5, 4.0, rmax / foot) * gs_ss(0.4, 1.2, rmax * sy / foot);
        if (h1 < GSW_CAP_DENSITY * storm && vis > 0.0) {
            float r = rmax * gs_ss(0.0, 0.25, life) * (1.0 - gs_ss(0.6, 1.0, life));
            vec2 off = q.P - (ci + vec2(0.3, 0.3) + 0.4 * vec2(h2, h3)) * GSW_CAP_CELL;
            vec2 a = vec2(0.8, 0.6);  // the wind (the shadows drift the same way)
            float along = dot(off, a);
            float across = off.x * a.y - off.y * a.x;
            float v = 1.0 - length(vec2(along / 1.8, across)) / max(r, 0.001);
            v = v + 0.35 * (gss_noise(off / max(rmax * 0.35, 1.0) + vec2(h2 * 31.0, h3 * 17.0), 4096.0) - 0.5);
            float ew = clamp(1.2 * foot / max(r * sy, 0.001), 0.05, 0.6);
            float cap = gs_ss(0.0, ew, v) * vis * GSW_CAP_ALPHA * amt;
            c = mix(c, pale, clamp(cap, 0.0, 1.0));
        }
    }

    // rain: thin pale rings that expand and fade over GSW_RING_LIFE, one candidate per cell and cycle
    if (rain > 0.0) {
        float fade = (1.0 - gs_ss(GSW_RING_FAR * 0.4, GSW_RING_FAR, q.dist)) * gs_ss(3.0, 6.0, GSW_RING_RADIUS * sy / foot);
        if (fade > 0.0) {
            float per = 8192.0 / GSW_RING_CELL;
            vec2 ci = floor(q.P / GSW_RING_CELL);
            float ph = q.t / GSW_RING_LIFE + gss_h(ci + vec2(41.0, 3.0), per);
            float cyc = floor(ph);
            float life = ph - cyc;
            vec2 cr = ci + vec2(cyc * 5.0, cyc * 11.0);
            float h1 = gss_h(cr, per);
            if (h1 < GSW_RING_DENSITY * rain) {
                vec2 ctr = (ci + vec2(0.3, 0.3) + 0.4 * vec2(gss_h(cr + vec2(17.0, 2.0), per), gss_h(cr + vec2(3.0, 23.0), per))) * GSW_RING_CELL;
                float rr = GSW_RING_RADIUS * (0.15 + 0.85 * sqrt(life));
                float w = max(0.9 * foot / sy, GSW_RING_RADIUS * 0.05);
                float dd = abs(length(q.P - ctr) - rr);
                float ring = (1.0 - gs_ss(w * 0.5, w, dd)) * (1.0 - life) * fade;
                c = mix(c, pale, clamp(ring * GSW_RING_ALPHA * amt, 0.0, 1.0));
            }
        }
    }
    return c;
}
)sea";
}

}  // namespace great_sea
