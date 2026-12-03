// SPDX-License-Identifier: MPL-2.0
// Great Sea Renderer, the sea: the "Realistic sea" mode (row 12 of SeaUniforms). A prototype.
// Included by great_sea_sea.h (after SeaInputs); its shader text goes into gs_sea (GLSL / MSL common subset:
// vec2/vec3/vec4, no texture calls except GS_SCENE / GS_DEPTH, no gl_ names).
//
// On open water this replaces the cel sea's shading (great_sea_sea_shore.h body, _reflect.h, _waves.h, _glint.h)
// with a procedural ocean evaluated where the view ray meets the game's own water (so the game's swell keeps
// the surface's shape, the boat floats as before): a sum of sharp-crested travelling waves from long swells to
// fine ripples gives the normal; a deep blue body you cannot see through, turquoise light through the wave tops
// (subsurface), the sky mirrored with Fresnel (the game's own sky where the mirrored ray lands on screen), a
// GGX sun path that widens with distance as the ripples get too small to draw, thin white foam streaks on the
// crests. Shore foam, the wake and the weather (the files after it in gs_sea) still run on top.
//
// WWHD_GREAT_SEA_OCEAN=<0..1> (default 0: the cel sea): 1 the realistic sea; "split" the cel sea on the left
// half of the picture and the realistic sea on the right (side-by-side captures of one frame).
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace great_sea {

struct OceanMode {
    float strength = 0.0f;
    bool split = false;
};
inline OceanMode ocean_mode(const char* e) {
    OceanMode m;
    if (!e || !*e) return m;
    if (std::strcmp(e, "split") == 0) return {1.0f, true};
    char* end = nullptr;
    const float v = std::strtof(e, &end);
    if (end != e && std::isfinite(v)) m.strength = std::clamp(v, 0.0f, 1.0f);
    return m;
}
inline OceanMode ocean_mode_env() {
    static const OceanMode m = ocean_mode(std::getenv("WWHD_GREAT_SEA_OCEAN"));
    return m;
}

// row 12 (s12): x, y unused, z 1 = split (realistic on the right half only), w strength (0 = the cel sea)
inline void build_sea_ocean(const SeaInputs& in, float row[4], OceanMode m) {
    row[0] = row[1] = 0.0f;
    row[2] = m.split ? 1.0f : 0.0f;
    row[3] = in.camValid && std::isfinite(m.strength) ? std::clamp(m.strength, 0.0f, 1.0f) : 0.0f;
}
inline void build_sea_ocean(const SeaInputs& in, float row[4]) { build_sea_ocean(in, row, ocean_mode_env()); }

// ---- the wave set (host side, baked into the shader text)
// Every wave fits the sea period (an integer number of crests per kSeaPeriod in x and z: the pattern tiles
// with the wrapped eye position) and the clock wrap (a whole number of cycles per kSeaTimeWrap seconds), so
// neither wrap shows a seam. Lengths shrink geometrically from the swell down to ripples; the smaller ones
// spread wider around the wind.
constexpr int kOceanWaves = 28;
constexpr float kOceanLongest = 1400.0f;  // world units (Link is about 100 tall: ~25 m)
constexpr float kOceanRatio = 0.8f;       // each wave this much shorter than the one before (shortest ~3.4 units)
constexpr float kOceanGravity = 590.0f;   // world units / s^2 (9.8 m/s^2 at ~60 units a metre): deep-water speed
constexpr float kOceanWind[2] = {0.8f, 0.6f};  // shortcut: a fixed wind; the game's own wind direction later
struct OceanWave {
    float kx, kz;     // wave vector (radians per world unit)
    float omega;      // radians per second
    float phase;      // radians
    float steep;      // slope amplitude (amplitude x wavenumber)
    float length;     // world units
};
inline const std::array<OceanWave, kOceanWaves>& ocean_waves() {
    static const std::array<OceanWave, kOceanWaves> w = [] {
        std::array<OceanWave, kOceanWaves> out{};
        const float tau = 6.28318531f;
        const float wind = std::atan2(kOceanWind[1], kOceanWind[0]);
        float len = kOceanLongest;
        for (int i = 0; i < kOceanWaves; i++) {
            const float u = float(i) / float(kOceanWaves - 1);
            auto hash = [](float x) { return std::fabs(std::fmod(std::sin(x) * 43758.5453f, 1.0f)); };  // 0..1, fixed
            const float jit = hash(float(i) * 12.9898f + 4.1f), side = hash(float(i) * 78.233f + 1.7f);
            // spread around the wind, wider for the small waves; uneven so no two neighbours mirror each other
            const float ang = wind + (side * 2.0f - 1.0f) * (0.35f + 1.1f * u);
            len = kOceanLongest * std::pow(kOceanRatio, float(i) + 0.6f * (jit - 0.5f));
            // nearest lattice vector (whole crests per period), never zero
            float nx = std::round(kSeaPeriod / len * std::cos(ang)), nz = std::round(kSeaPeriod / len * std::sin(ang));
            if (nx == 0.0f && nz == 0.0f) nx = 1.0f;
            OceanWave& o = out[size_t(i)];
            o.kx = tau * nx / kSeaPeriod, o.kz = tau * nz / kSeaPeriod;
            const float k = std::sqrt(o.kx * o.kx + o.kz * o.kz);
            o.length = tau / k;
            // whole cycles per clock wrap (at least one)
            const float cycles = std::max(1.0f, std::round(std::sqrt(kOceanGravity * k) * kSeaTimeWrap / tau));
            o.omega = tau * cycles / kSeaTimeWrap;
            o.phase = tau * jit;
            o.steep = 0.075f * (0.7f + 0.6f * jit) * (1.0f - 0.45f * u) * (i < 3 ? 0.8f : 1.0f);
        }
        return out;
    }();
    return w;
}
// the mid waves make the crests that foam (shares normalised by their total in the shader lines)
inline float ocean_smooth(float a, float b, float x) {
    const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
inline float ocean_crest_share(const OceanWave& w) {
    return ocean_smooth(12.0f, 40.0f, w.length) * (1.0f - ocean_smooth(300.0f, 900.0f, w.length)) * w.steep;
}
inline float ocean_crest_total() {
    float t = 0.0f;
    for (const OceanWave& w : ocean_waves()) t += ocean_crest_share(w);
    return std::max(t, 1e-6f);
}
// the shader lines summing the waves (gso_wave per wave), %.9g so the baked numbers are the host's
inline std::string ocean_wave_lines() {
    std::string s;
    char b[256];
    for (const OceanWave& w : ocean_waves()) {
        std::snprintf(b, sizeof b, "    acc += gso_wave(P, t, F, vec2(%.9g, %.9g), %.9g, %.9g, %.9g, %.9g, %.9g);\n", double(w.kx),
                      double(w.kz), double(w.omega), double(w.phase), double(w.steep), double(w.length),
                      double(ocean_crest_share(w) / ocean_crest_total()));
        s += b;
    }
    return s;
}

inline const char* sea_shader_ocean() {
    static const std::string text = std::string(R"sea(
// ---- realistic sea (great_sea_sea_ocean.h): look constants (linear light)
#define GSO_DEEP vec3(0.005, 0.034, 0.14)     // the body: deep blue, opaque
#define GSO_SSS vec3(0.02, 0.21, 0.19)        // light through the wave tops (turquoise)
#define GSO_SHARP 1.6                         // crest sharpness (troughs flat, tops peaked)
#define GSO_ROUGH 0.0025                      // GGX alpha^2 of the drawn surface (the sun's core)
#define GSO_SUN 2.6                           // the sun path's intensity (x sun colour; the grade's shoulder rolls it off)
#define GSO_FOAM 0.85                         // crest foam opacity
#define GSO_SKY_TAP 1.0                       // how much of the mirrored sky comes from the game's own sky on screen
#define GSO_HAZE 0.7                          // the haze over the sea, x this (the deep blue carries farther)
#define GSO_WORLD 0.8                         // islands and the boat mirrored (x the reflect row's strength)

// one wave: a sharp-crested travelling sine; F the footprint (world units per pixel along the view): a wave
// shorter than a few pixels fades out and its slope goes into `lost` (the sun path widens instead of aliasing).
// Returns (slope x, slope z, crest, lost); m: the wave's share in the crests that foam (host: ocean_crest_share)
vec4 gso_wave(vec2 P, float t, float F, vec2 k, float w, float ph, float S, float L, float m) {
    float a = gs_ss(1.5 * F, 4.0 * F, L);
    float x = dot(k, P) - w * t + ph;
    float e = exp(GSO_SHARP * (sin(x) - 1.0));
    vec2 sl = (a * S * GSO_SHARP * e * cos(x) / length(k)) * k;
    return vec4(sl.x, sl.y, a * m * e, (1.0 - a) * S * S * 0.6);
}
)sea") + R"sea(
// the sum of every wave; .z the crest height 0 (trough) .. 1 (every mid wave at its top)
vec4 gso_sum(vec2 P, float t, float F) {
    vec4 acc = vec4(0.0);
)sea" + ocean_wave_lines() + R"sea(    return acc;
}
// the sky seen in direction r: the game's own sky where r lands on screen over open sky (clouds, sunset
// colours), else a gradient from the horizon colour
vec3 gso_sky(vec3 r, GS p, GSSea s, GSSeaPx q, GS_TEXP) {
    r.y = max(r.y, 0.0);
    vec3 hor = min(p.v2.xyz * gsr_tint(s) * (1.1 + 0.2 * s.s3.w), vec3(1.0));
    vec3 zen = hor * mix(vec3(0.42, 0.62, 1.0), vec3(0.75, 0.75, 1.0), s.s3.w) * 0.85;
    vec3 col = mix(hor, zen, sqrt(r.y));
    float sd = max(dot(r, s.s0.xyz), 0.0);
    col += q.sunCol * s.s3.y * (0.08 + 0.4 * s.s3.w) * sd * sd * sd * sd * sd * sd * sd * sd;
    vec3 F = vec3(s.s1.x, p.v1.x, s.s1.y);
    vec3 Rt = vec3(s.s1.z, p.v1.y, s.s1.w);
    vec3 U = vec3(s.s2.x, p.v1.z, s.s2.y);
    float vz = dot(r, F);
    if (vz <= 0.05 || !gs_has_depth(p)) return col;
    vec2 ndc = vec2(dot(r, Rt) / (vz * p.v0.x), dot(r, U) / (vz * p.v0.y));
    vec2 uv = vec2(ndc.x * 0.5 + 0.5, 0.5 - ndc.y * 0.5);
    float edge = min(min(uv.x, 1.0 - uv.x), min(uv.y, 1.0 - uv.y));
    if (edge <= 0.0 || GS_DEPTH(uv) < 0.99999) return col;
    vec3 e = GS_SCENE(uv).xyz;
    vec3 tap = (gs_flags(p) & 2) != 0 ? max(e, vec3(0.0)) : gs_lin(e);
    return mix(col, tap, GSO_SKY_TAP * gs_ss(0.0, 0.08, edge));
}
// the realistic sea on one open-water pixel (c: what the cel path left; blended by `amount` x open water)
vec3 gs_sea_ocean(vec3 c, GS p, GSSea s, GSSeaPx q, float amount, GS_TEXP) {
    vec2 sz = q.pixel / q.uv;
    float Fx = q.dist * 2.0 * p.v0.y / sz.y;                // world units per pixel across the view
    float F = Fx / sqrt(max(abs(q.d.y), 0.03));             // ... and stretched along it at grazing angles
    vec4 W = gso_sum(q.P, q.t, F);
    vec2 slope = W.xy;
    float crest = W.z;
    float lost = W.w;
    vec3 n = normalize(vec3(-slope.x, 1.0, -slope.y));
    vec3 v = -q.d;
    float NoV = max(dot(n, v), 0.0);
    // Fresnel (water, F0 0.02), never below the flat sea's at this angle (no black rims on back faces)
    float f0 = 1.0 - max(NoV, 0.0);
    float fres = 0.02 + 0.98 * f0 * f0 * f0 * f0 * f0;
    vec3 r = reflect(q.d, n);
    if (r.y < 0.02) r = normalize(vec3(r.x, 0.02, r.z));
    vec3 sky = gso_sky(r, p, s, q, GS_TEXA);
    // the body: lit by the sky (ambient) and a little by the sun on faces turned to it
    vec3 sunL = s.s0.xyz;
    float day = q.day;
    float sunOn = s.s3.y;                                    // sun up and clear (0 at night, under storm clouds)
    float amb = 0.06 + 0.94 * day;
    vec3 body = GSO_DEEP * amb * (0.75 + 0.5 * max(dot(n, sunL), 0.0) * sunOn) * mix(vec3(1.0), vec3(1.15, 0.95, 0.8), s.s3.w);
    // subsurface: wave tops glow turquoise, most when looking towards a low sun (light through the crest)
    vec2 hd = normalize(q.d.xz + vec2(0.00001, 0.0));
    vec2 hs = normalize(sunL.xz + vec2(0.00001, 0.0));
    float back = max(dot(hd, hs), 0.0);
    float low = 1.0 - gs_ss(0.3, 0.9, sunL.y);
    float sss = (0.25 + 0.75 * crest * crest) * (0.35 + 0.65 * back * back * (0.4 + 0.6 * low)) * (0.3 + 0.7 * sunOn) * amb;
    body += GSO_SSS * q.sunCol * sss * (0.5 + 0.5 * f0);
    vec3 o = mix(body, sky, fres);
    // the sun: GGX, the drawn roughness plus the slope of every wave too small to draw (the path widens far away)
    vec3 h = normalize(sunL + v);
    float NoH = max(dot(n, h), 0.0);
    float a2 = GSO_ROUGH + lost;
    float dd = NoH * NoH * (a2 - 1.0) + 1.0;
    float D = a2 / (3.14159265 * dd * dd);
    float VoH = max(dot(v, h), 0.0);
    float fh = 0.02 + 0.98 * pow(1.0 - VoH, 5.0);
    float NoL = max(dot(n, sunL), 0.0);
    o += q.sunCol * (GSO_SUN * sunOn * D * fh * gs_ss(0.0, 0.05, NoL) / (4.0 * max(NoV, 0.15)));
    // islands and the boat mirrored (great_sea_sea_reflect.h's march)
    o = gsr_world(o, p, s, q, 1.0 - clamp(abs(q.d.y), 0.0, 1.0), s.s4.w * GSO_WORLD, GS_TEXA);
    // crest foam: thin swirling streaks (iso-lines of warped noise) on the tops of the mid waves
    float lineF = 1.0 - gs_ss(3.0, 24.0, F);
    vec2 wp = q.P / 128.0 + 1.6 * vec2(gss_noise(q.P / 512.0 + vec2(q.t / 64.0, 0.0), 16.0),
                                       gss_noise(q.P.yx / 512.0 + vec2(5.0, -q.t / 64.0), 16.0));
    float nz = gss_noise(wp, 64.0);
    float wid = 0.035 + 0.5 * F / 128.0;
    float streak = (1.0 - gs_ss(0.0, wid, abs(nz - 0.5))) * lineF;
    float cover = gs_ss(0.35, 0.75, gss_noise(q.P / 256.0 - vec2(0.0, q.t / 128.0), 32.0));
    float foam = max(streak * gs_ss(0.45, 0.8, crest), gs_ss(0.82, 0.97, crest) * 0.6) * cover;
    foam = max(foam, 0.08 * gs_ss(0.6, 0.9, crest) * (1.0 - lineF));  // far away: the streaks' average whitening
    vec3 fc = vec3(0.92, 0.96, 1.0) * (amb * 0.35 + 0.65 * q.sunCol * max(sunL.y, 0.15) * sunOn + 0.1);
    o = mix(o, fc, clamp(foam * GSO_FOAM, 0.0, 1.0));
    o = mix(o, p.v2.xyz, q.haze * GSO_HAZE);
    return mix(c, o, clamp(amount * q.open, 0.0, 1.0));
}
)sea";
    return text.c_str();
}

}  // namespace great_sea
