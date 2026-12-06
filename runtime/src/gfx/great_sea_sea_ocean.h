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
#include <atomic>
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

// the game's own sea colours this frame, 0xRRGGBB (-1 = not seen yet): its sea colour function (025602F0),
// called after the sea's material setup (interp_fx.cpp); [0] the water, [1] its wave lines
inline std::atomic<int32_t> g_sea_colour[2] = {-1, -1};
// row 12 (s12): x the game's water colour (0xRRGGBB as a float, exact; -1 unknown), y unused, z 1 = split (realistic
// on the right half only), w strength (0 = the cel sea)
inline void build_sea_ocean(const SeaInputs& in, float row[4], OceanMode m) {
    row[0] = float(g_sea_colour[0].load(std::memory_order_relaxed));
    row[1] = 0.0f;
    row[2] = m.split ? 1.0f : 0.0f;
    row[3] = in.camValid && std::isfinite(m.strength) ? std::clamp(m.strength, 0.0f, 1.0f) : 0.0f;
}
inline void build_sea_ocean(const SeaInputs& in, float row[4]) { build_sea_ocean(in, row, ocean_mode_env()); }

// ---- the wave set (host side, baked into the shader text)
// Two layers, both seamless: every pattern repeats a whole number of times per kSeaPeriod in x and z (it tiles
// with the wrapped eye position) and moves a whole number of periods per kSeaTimeWrap seconds (no jump when
// the clock wraps).
//   swells:  a few long smooth travelling sines (no sharpened crests: summed sharp sines left straight creases
//            across the whole sea), at deep-water speed
//   ripples: octaves of gradient noise, each on a rotated integer lattice (rotation by an integer matrix keeps
//            the period) and drifting its own way, from ~260 units down to ~3: no straight lines anywhere
constexpr int kOceanWaves = 5;
constexpr int kOceanOctaves = 9;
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
        const float len[kOceanWaves] = {1500.0f, 1050.0f, 760.0f, 540.0f, 390.0f};
        const float turn[kOceanWaves] = {0.0f, 0.38f, -0.52f, 0.85f, -0.3f};
        const float steep[kOceanWaves] = {0.05f, 0.045f, 0.04f, 0.035f, 0.03f};
        for (int i = 0; i < kOceanWaves; i++) {
            const float ang = wind + turn[i];
            // nearest lattice vector (whole crests per period), never zero
            float nx = std::round(kSeaPeriod / len[i] * std::cos(ang)), nz = std::round(kSeaPeriod / len[i] * std::sin(ang));
            if (nx == 0.0f && nz == 0.0f) nx = 1.0f;
            OceanWave& o = out[size_t(i)];
            o.kx = tau * nx / kSeaPeriod, o.kz = tau * nz / kSeaPeriod;
            const float k = std::sqrt(o.kx * o.kx + o.kz * o.kz);
            o.length = tau / k;
            // whole cycles per clock wrap (at least one)
            const float cycles = std::max(1.0f, std::round(std::sqrt(kOceanGravity * k) * kSeaTimeWrap / tau));
            o.omega = tau * cycles / kSeaTimeWrap;
            o.phase = tau * float(i) * 0.37f;
            o.steep = steep[i];
        }
        return out;
    }();
    return w;
}
struct OceanOctave {
    int m[4];         // the integer rotation-scale matrix (m0 m1 / m2 m3) applied to the world position
    float n;          // lattice cells per sea period along the rotated axes (the noise's period too)
    float drift[2];   // lattice cells per second (whole periods per clock wrap)
    float steep;      // slope amplitude
    float length;     // world units per lattice cell
};
inline const std::array<OceanOctave, kOceanOctaves>& ocean_octaves() {
    static const std::array<OceanOctave, kOceanOctaves> o = [] {
        std::array<OceanOctave, kOceanOctaves> out{};
        // rotations by integer matrices (0, 45, 26.6, 63.4, -18.4 degrees ...), scaled by sqrt(det)
        static const int rot[5][4] = {{1, 0, 0, 1}, {1, 1, -1, 1}, {2, 1, -1, 2}, {1, -2, 2, 1}, {3, -1, 1, 3}};
        static const int dir[kOceanOctaves][2] = {{1, 0}, {0, 1}, {1, 1}, {-1, 1}, {2, 1}, {1, -2}, {-2, 1}, {1, 2}, {-1, -2}};
        float cell = 260.0f;
        for (int i = 0; i < kOceanOctaves; i++, cell *= 0.58f) {
            OceanOctave& v = out[size_t(i)];
            const int* r = rot[i % 5];
            for (int k = 0; k < 4; k++) v.m[k] = r[k];
            const float det = std::sqrt(float(r[0] * r[3] - r[1] * r[2]));
            v.n = std::max(1.0f, std::round(kSeaPeriod / (cell * det)));
            v.length = kSeaPeriod / (v.n * det);
            // drift: about the speed of a wave this long, rounded to whole periods per clock wrap
            const float speed = std::sqrt(kOceanGravity * v.length / 6.28318531f) * 0.35f;  // world units / s
            const float cells = std::max(1.0f, std::round(speed / v.length * kSeaTimeWrap / v.n));
            v.drift[0] = float(dir[i][0]) * cells * v.n / kSeaTimeWrap;
            v.drift[1] = float(dir[i][1]) * cells * v.n / kSeaTimeWrap;
            v.steep = 0.07f * std::pow(0.88f, float(i));  // gentle: steeper ripples read as an oily slick
        }
        return out;
    }();
    return o;
}
// the shader lines summing the swells and the ripple octaves, %.9g so the baked numbers are the host's
inline std::string ocean_wave_lines() {
    std::string s;
    char b[256];
    for (const OceanWave& w : ocean_waves()) {
        std::snprintf(b, sizeof b, "    acc += gso_wave(P, t, F, vec2(%.9g, %.9g), %.9g, %.9g, %.9g, %.9g);\n", double(w.kx),
                      double(w.kz), double(w.omega), double(w.phase), double(w.steep), double(w.length));
        s += b;
    }
    for (const OceanOctave& o : ocean_octaves()) {
        std::snprintf(b, sizeof b, "    acc += gso_oct(P, t, F, vec4(%d.0, %d.0, %d.0, %d.0), %.9g, vec2(%.9g, %.9g), %.9g, %.9g);\n",
                      o.m[0], o.m[1], o.m[2], o.m[3], double(o.n), double(o.drift[0]), double(o.drift[1]), double(o.steep),
                      double(o.length));
        s += b;
    }
    return s;
}

inline const char* sea_shader_ocean() {
    static const std::string text = std::string(R"sea(
// ---- realistic sea (great_sea_sea_ocean.h): look constants (linear light)
#define GSO_DEEP vec3(0.005, 0.034, 0.14)     // the body: deep blue, opaque
#define GSO_GAME_TINT 0.85                    // how much of the game's own water colour the body keeps
#define GSO_GAME_DEPTH 0.8                    // ... darkened by this (a little deeper than the cel sea)
#define GSO_SSS vec3(0.02, 0.21, 0.19)        // light through the wave tops (turquoise)
#define GSO_ROUGH 0.0025                      // GGX alpha^2 of the drawn surface (the sun's core)
#define GSO_SUN 2.6                           // the sun path's intensity (x sun colour; the grade's shoulder rolls it off)
#define GSO_FOAM 0.9                          // foam opacity
#define GSO_STREAKS 0.6                       // the thin foam streaks across the whole surface (old foam drifting)
#define GSO_HAZE 0.7                          // the haze over the sea, x this (the deep blue carries farther)
#define GSO_WORLD 0.8                         // islands and the boat mirrored (x the reflect row's strength)

// a lattice hash without sin (sin of large arguments repeats on GPUs: grid patterns); the lattice wraps per axis
float gso_hash(vec2 i, vec2 per) {
    i = i - per * floor(i / per);
    vec3 p3 = fract(vec3(i.x, i.y, i.x) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}
vec2 gso_grad(vec2 i, vec2 per) { float a = 6.2831853 * gso_hash(i, per); return vec2(cos(a), sin(a)); }
// gradient noise with its derivative (value, d/dx, d/dy), quintic: smooth slopes, no lattice creases
vec3 gso_gnoise(vec2 x, vec2 per) {
    vec2 i = floor(x);
    vec2 f = x - i;
    vec2 u = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
    vec2 du = 30.0 * f * f * (f * (f - 2.0) + 1.0);
    vec2 ga = gso_grad(i, per);
    vec2 gb = gso_grad(i + vec2(1.0, 0.0), per);
    vec2 gc = gso_grad(i + vec2(0.0, 1.0), per);
    vec2 gd = gso_grad(i + vec2(1.0, 1.0), per);
    float va = dot(ga, f);
    float vb = dot(gb, f - vec2(1.0, 0.0));
    float vc = dot(gc, f - vec2(0.0, 1.0));
    float vd = dot(gd, f - vec2(1.0, 1.0));
    float k = va - vb - vc + vd;
    float v = va + u.x * (vb - va) + u.y * (vc - va) + u.x * u.y * k;
    vec2 d = ga + u.x * (gb - ga) + u.y * (gc - ga) + u.x * u.y * (ga - gb - gc + gd) + du * (u.yx * k + vec2(vb - va, vc - va));
    return vec3(v, d.x, d.y);
}
// one swell: a smooth travelling sine. F the footprint (world units per pixel along the view): a wave shorter
// than a few pixels fades out and its slope goes into `lost` (the sun path widens instead of aliasing).
// Returns (slope x, slope z, height -1..1 x share, lost)
vec4 gso_wave(vec2 P, float t, float F, vec2 k, float w, float ph, float S, float L) {
    float a = gs_ss(1.5 * F, 4.0 * F, L);
    float x = dot(k, P) - w * t + ph;
    vec2 sl = (a * S * cos(x) / length(k)) * k;
    return vec4(sl.x, sl.y, 0.12 * sin(x), (1.0 - a) * S * S * 0.5);  // (height unfaded: crests stay put in the world)
}
// one ripple octave: gradient noise on the lattice M x P (n cells per sea period), drifting
vec4 gso_oct(vec2 P, float t, float F, vec4 M, float n, vec2 dr, float S, float L) {
    float a = gs_ss(1.5 * F, 4.0 * F, L);
    if (a <= 0.0 && L < 60.0) return vec4(0.0, 0.0, 0.0, S * S * 0.5);
    vec2 q = vec2(M.x * P.x + M.y * P.y, M.z * P.x + M.w * P.y) * (n / 8192.0) + dr * t;
    vec3 v = gso_gnoise(q, vec2(n, n));
    vec2 g = vec2(M.x * v.y + M.z * v.z, M.y * v.y + M.w * v.z) / length(M.xy);
    return vec4(a * S * g.x, a * S * g.y, 0.25 * v.x * step(60.0, L), (1.0 - a) * S * S * 0.5);
}
)sea") + R"sea(
// the sum of every swell and ripple octave; .z the height (crests above about 0.25)
vec4 gso_sum(vec2 P, float t, float F) {
    vec4 acc = vec4(0.0);
)sea" + ocean_wave_lines() + R"sea(    return acc;
}
// the sky seen in direction r: a gradient from the horizon colour (not the sky on screen: that one slides off
// the edge as the camera tilts and the water near the horizon flickers between the two)
vec3 gso_sky(vec3 r, GS p, GSSea s, GSSeaPx q, GS_TEXP) {
    r.y = max(r.y, 0.0);
    vec3 hor = min(p.v2.xyz * gsr_tint(s) * (1.1 + 0.2 * s.s3.w), vec3(1.0));
    vec3 zen = hor * mix(vec3(0.42, 0.62, 1.0), vec3(0.75, 0.75, 1.0), s.s3.w) * 0.85;
    vec3 col = mix(hor, zen, sqrt(r.y));
    float sd = max(dot(r, s.s0.xyz), 0.0);
    col += q.sunCol * s.s3.y * (0.08 + 0.4 * s.s3.w) * sd * sd * sd * sd * sd * sd * sd * sd;
    return col;
}
// the realistic sea on one open-water pixel (c: what the cel path left; blended by `amount` x open water)
vec3 gs_sea_ocean(vec3 c, GS p, GSSea s, GSSeaPx q, float amount, GS_TEXP) {
    vec2 sz = q.pixel / q.uv;
    float Fx = q.dist * 2.0 * p.v0.y / sz.y;                // world units per pixel across the view
    float F = Fx / max(abs(q.d.y), 0.06);                   // ... and stretched along it at grazing angles (moire)
    vec4 W = gso_sum(q.P, q.t, F);
    vec2 slope = W.xy;
    float crest = clamp(W.z * 1.4 + 0.5, 0.0, 1.0);     // 0 trough .. 1 crest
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
    // the body keeps the game's own water colour (its azure, and its time of day and weather), a little deeper
    // and more saturated, lit by the waves; GSO_DEEP only where the game's colour is missing. The colour comes
    // from the game's sea colour function, not the pixels: those carry the cel sea's own pattern (its long wave
    // lines, white by day and cyan at night)
    vec3 cw = c;
    float hazeK = 0.5;  // (half: the game's colour in the pixels carries its haze already)
    if (s.s12.x >= 0.0) {
        float R = floor(s.s12.x / 65536.0), G = floor((s.s12.x - R * 65536.0) / 256.0);
        // what the game's material makes of it on plain water (fitted to its own output by day and by night:
        // 004CFF -> 006FB7, 000C20 -> 002A48; shortcut: two points, refit if sunset or storms look off)
        vec3 dif = vec3(R, G, s.s12.x - R * 65536.0 - G * 256.0);
        cw = gs_lin(clamp((dif * vec3(1.0, 1.08, 0.5) + vec3(0.0, 29.0, 56.0)) / 255.0, 0.0, 1.0));
        hazeK = 1.0;
    }
    float cl = gs_luma(cw);
    vec3 game = max(vec3(cl) + (cw - vec3(cl)) * 1.15, vec3(0.0)) * GSO_GAME_DEPTH;
    vec3 base = mix(GSO_DEEP * amb, game, GSO_GAME_TINT * gs_ss(0.002, 0.02, cl));
    // the shallows over sand (world tag): the game's cel turquoise band becomes clear water, the sand under it
    // (its brightness in a sand hue: the band hides the sand's own colour) tinted by the water
    if (q.shallow > 0.0) {
        vec3 sand = gs_luma(c) * vec3(1.13, 1.04, 0.79);
        base = mix(base, mix(sand * vec3(0.8, 0.92, 0.84), game, 0.15), q.shallow);
    }
    vec3 body = base * (0.8 + 0.4 * max(dot(n, sunL), 0.0) * sunOn) * mix(vec3(1.0), vec3(1.15, 0.95, 0.8), s.s3.w * 0.5);
    // subsurface: wave tops glow turquoise, most when looking towards a low sun (light through the crest)
    vec2 hd = normalize(q.d.xz + vec2(0.00001, 0.0));
    vec2 hs = normalize(sunL.xz + vec2(0.00001, 0.0));
    float back = max(dot(hd, hs), 0.0);
    float low = 1.0 - gs_ss(0.3, 0.9, sunL.y);
    float sss = (1.0 - 0.7 * q.shallow) * (0.25 + 0.75 * crest * crest) * (0.35 + 0.65 * back * back * (0.4 + 0.6 * low)) * (0.3 + 0.7 * sunOn) * amb;
    body += GSO_SSS * q.sunCol * sss * (0.5 + 0.5 * f0);
    // a rippled surface mirrors a blurred sky: lean the sharp tap towards the horizon colour, and keep the
    // reflection from taking over (sharp cyan-on-navy swirls read as oil)
    sky = mix(sky, min(p.v2.xyz * gsr_tint(s), vec3(1.0)), 0.45);
    vec3 o = mix(body, sky, min(fres, mix(0.55, 0.2, q.shallow)));  // (shallows: the sand shows through)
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
    // foam: thin swirling streaks across the whole surface (iso-lines of warped noise, stretched along the wind
    // on the lattice (4 3 / -3 4): seamless), in drifting patches, fuller and whiter on the crests
    float lineF = 1.0 - gs_ss(2.5, 10.0, F);
    vec2 fw = vec2(4.0 * q.P.x + 3.0 * q.P.y, -3.0 * q.P.x + 4.0 * q.P.y) / 8192.0;  // (x 5: along, across the wind)
    vec2 fq = fw * vec2(16.0, 48.0) + vec2(q.t * 16.0 / 1024.0, 0.0);           // ~100 units along, ~34 across
    vec3 w1 = gso_gnoise(fw * vec2(4.0, 8.0) + vec2(q.t * 4.0 / 1024.0, 0.0), vec2(4.0, 8.0));
    vec3 w2 = gso_gnoise(fw * vec2(8.0, 4.0) + vec2(3.5, -q.t * 4.0 / 1024.0), vec2(8.0, 4.0));
    vec3 fn = gso_gnoise(fq + vec2(6.0, 18.0) * vec2(w1.x, w2.x), vec2(16.0, 48.0));  // (the warp is seamless too)
    // thin everywhere: the distance to the contour (value / slope, in world units) against a width of ~1.3 units
    // or ~1.3 pixels, so flat spots of the noise do not swell into blobs
    float gq = length(vec2(fn.y * 16.0, fn.z * 48.0)) * (5.0 / 8192.0);          // noise value per world unit (warp aside)
    float dW = abs(fn.x) / max(gq, 0.0001);
    float lw = max(1.3, 1.3 * Fx);
    float streak = (1.0 - gs_ss(0.5 * lw, lw, dW)) * lineF;
    // broken into wisps: a second noise cuts each line into pieces tens of units long
    vec3 br = gso_gnoise(fw * vec2(40.0, 120.0) + vec2(q.t * 40.0 / 1024.0, 0.0), vec2(40.0, 120.0));
    streak *= gs_ss(0.0, 0.3, br.x);
    vec3 pn = gso_gnoise(fw * vec2(6.0, 6.0) - vec2(0.0, q.t * 6.0 / 1024.0), vec2(6.0, 6.0));
    float cover = gs_ss(0.1, 0.45, pn.x + 0.3 * (crest - 0.5));                  // sparse drifting patches
    float foam = streak * cover * GSO_STREAKS * (1.0 - q.shallow);
    foam = max(foam, gs_ss(0.8, 0.98, crest) * gs_ss(-0.2, 0.2, pn.x) * 0.4 * (1.0 - gs_ss(40.0, 160.0, F)));  // whitecaps on the highest crests
    foam = max(foam, 0.05 * cover * (1.0 - lineF));                              // far away: the streaks' average
    vec3 fc = vec3(0.92, 0.96, 1.0) * (amb * 0.35 + 0.65 * q.sunCol * max(sunL.y, 0.15) * sunOn + 0.1);
    o = mix(o, fc, clamp(foam * GSO_FOAM, 0.0, 1.0));
    o = mix(o, p.v2.xyz, q.haze * GSO_HAZE * hazeK);
    return mix(c, o, clamp(amount * (q.open + q.shallow), 0.0, 1.0));
}
)sea";
    return text.c_str();
}

}  // namespace great_sea
