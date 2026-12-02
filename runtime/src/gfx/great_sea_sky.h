// SPDX-License-Identifier: MPL-2.0
// Great Sea Renderer: sky and air (included by great_sea.h). Sun shafts from the sun's screen position,
// a horizon band that takes the colour of the time of day, and thicker haze over open water.
//
// Inputs per frame: the camera (great_sea.cpp on_camera) and the game's sun (cloud_proto Snapshot::sunPos,
// read from g_env_light.mpSunPacket (+0xA34) -> +0x98, the position the game draws the sun at around the
// eye; sky_frame.h turns it into the direction sun[0..2] with daylight sun[3] and warmth lit[3]).
// Metal binds SkyUniforms as fragment buffer 1; Vulkan passes zeros (the push constant is full), so there
// this whole file is a no-op.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace great_sea {

// 3 x vec4, the same layout in MSL (GSSky)
struct SkyUniforms {
    float v[3][4];
};
// s0: sun uv x, y (0,0 top left), shaft strength (0: off), extra haze over water (0: none)
// s1: sun direction in view space (x right, y up, z forward), horizon glow strength
// s2: light colour rgb (linear), - (the main writes the pixel's shaft amount here)
// shafts take 12 jittered samples per pixel towards the sun (the Metal main in great_sea.h)

// the sun in view space and on screen; false when behind the camera or the basis is degenerate
inline bool sun_on_screen(const float eye[3], const float center[3], const float up[3], float tanY, float aspect, const float sun[3],
                          float uv[2], float view[3]) {
    float f[3] = {center[0] - eye[0], center[1] - eye[1], center[2] - eye[2]};
    float fl = std::sqrt(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
    if (!(fl > 1e-4f) || !(tanY > 0) || !(aspect > 0)) return false;
    for (float& v : f) v /= fl;
    float r[3] = {f[1] * up[2] - f[2] * up[1], f[2] * up[0] - f[0] * up[2], f[0] * up[1] - f[1] * up[0]};  // f x up
    float rl = std::sqrt(r[0] * r[0] + r[1] * r[1] + r[2] * r[2]);
    if (!(rl > 1e-4f)) return false;
    for (float& v : r) v /= rl;
    const float u[3] = {r[1] * f[2] - r[2] * f[1], r[2] * f[0] - r[0] * f[2], r[0] * f[1] - r[1] * f[0]};  // r x f
    auto dot = [](const float* a, const float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
    view[0] = dot(sun, r), view[1] = dot(sun, u), view[2] = dot(sun, f);
    if (!(view[2] > 0.01f)) return false;
    uv[0] = 0.5f + 0.5f * view[0] / (view[2] * tanY * aspect);
    uv[1] = 0.5f - 0.5f * view[1] / (view[2] * tanY);
    return std::isfinite(uv[0]) && std::isfinite(uv[1]);
}

struct SkyInputs {
    float eye[3], center[3], up[3];
    float tanY = 0.5f, aspect = 16.0f / 9.0f;
    float sun[3] = {0, 1, 0};  // world direction towards the sun
    bool sunValid = false;     // the game has a sun this frame
    float daylight = 1, warmth = 0, storm = 0;
    float fogLinear[3] = {0, 0, 0};  // the haze colour the pass uses (Uniforms v2), linear
    float atmosphere = 1;            // Controls::atmosphere
    bool outdoors = false, depth = false;
};

// Strengths (art direction: visible light and air, bolder at golden hour, never a wash at noon;
// docs/great-sea-renderer/visual-style.md)
constexpr float kShaftMax = 0.55f;      // screen-blended light at the sun with a fully open sky (golden hour)
constexpr float kSeaHazeExtra = 0.15f;  // water: 0.55x + this of land's haze (more washes out its saturated blue)
constexpr float kGlowDay = 0.32f, kGlowSunset = 0.55f, kGlowNight = 0.22f;

inline void build_sky(const SkyInputs& in, SkyUniforms& s) {
    s = {};
    if (!in.outdoors || !in.depth) return;
    const float day = std::clamp(in.daylight, 0.0f, 1.0f), warm = std::clamp(in.warmth, 0.0f, 1.0f);
    const float clear = 1.0f - std::clamp(in.storm, 0.0f, 1.0f);
    const float atm = std::clamp(in.atmosphere, 0.0f, 2.0f);
    s.v[0][3] = kSeaHazeExtra * std::min(atm, 1.5f);
    // the light colour: pale gold by day, deep amber low in the sky; the night glow is a cool blue
    const float dayCol[3] = {1.0f, 0.93f, 0.78f}, sunsetCol[3] = {1.0f, 0.52f, 0.24f}, nightCol[3] = {0.10f, 0.16f, 0.34f};
    for (int i = 0; i < 3; i++) {
        const float lit = dayCol[i] + (sunsetCol[i] - dayCol[i]) * warm;
        const float c = nightCol[i] + (lit - nightCol[i]) * day;
        s.v[2][i] = c * 0.75f + in.fogLinear[i] * 0.25f;  // a quarter of the game's own fog: its palette leads
    }
    const float glow = kGlowNight + ((kGlowDay + (kGlowSunset - kGlowDay) * warm) - kGlowNight) * day;
    s.v[1][3] = glow * clear * std::min(atm, 1.5f);
    float uv[2], view[3];
    if (!in.sunValid || !sun_on_screen(in.eye, in.center, in.up, in.tanY, in.aspect, in.sun, uv, view)) {
        s.v[1][0] = s.v[1][1] = 0, s.v[1][2] = -1;  // the glow loses its sunward side
        return;
    }
    for (int i = 0; i < 3; i++) s.v[1][i] = view[i];
    // shafts: fade out as the sun leaves the screen (most of a screen of margin, so a sun just out of view still lights the air) and as it sets
    const float out = std::max(std::fabs(uv[0] - 0.5f), std::fabs(uv[1] - 0.5f)) - 0.5f;
    const float onScreen = std::clamp(1.0f - out / 0.8f, 0.0f, 1.0f);
    const float high = std::clamp((in.sun[1] + 0.02f) / 0.12f, 0.0f, 1.0f);
    const float k = kShaftMax * (0.8f + 0.2f * warm) * day * high * clear * onScreen * std::min(atm, 1.5f);
    if (k < 0.002f) return;
    s.v[0][0] = uv[0], s.v[0][1] = uv[1], s.v[0][2] = k;
}

// developer switch WWHD_GREAT_SEA_SUN="x,y,z": force the sun's world direction (the saved states are all
// daytime with the sun often off-screen); null or garbage: no override
inline bool parse_sun(const char* s, float out[3]) {
    if (!s) return false;
    float v[3];
    if (std::sscanf(s, "%f,%f,%f", &v[0], &v[1], &v[2]) != 3) return false;
    const float l = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (!(l > 1e-4f) || !std::isfinite(l)) return false;
    for (int i = 0; i < 3; i++) out[i] = v[i] / l;
    return true;
}

// shader functions (GLSL/MSL common subset), placed before shader_common()'s body
inline const char* sky_shader() {
    return R"sky(
struct GSSky { vec4 s0; vec4 s1; vec4 s2; };
float gss_ss(float a, float b, float x) { float t = clamp((x - a) / (b - a), 0.0, 1.0); return t * t * (3.0 - 2.0 * t); }
// shaft taps: from the pixel towards the sun, jittered per pixel
vec2 gss_tap(vec2 uv, GSSky s, int i, float jitter) { return mix(uv, s.s0.xy, (float(i) + jitter) / 12.0 * 0.9); }
float gss_jitter(vec2 pixel) { return fract(52.9829189 * fract(dot(pixel, vec2(0.06711056, 0.00583715)))); }
// the light a sky tap gives (the main skips taps on geometry: islands, the sea and the ship block it): the sky
// around the sun, brighter where it is white (the sun's glare, sunlit cloud edges). Geometry in front of that
// disc leaves dark gaps along the lines to the sun, so the light between them reads as rays.
float gss_light(vec3 enc, vec2 q, GSSky s, float aspect) {
    float disc = exp(-length((q - s.s0.xy) * vec2(aspect, 1.0)) * 6.0);
    return disc * (0.4 + 0.6 * gss_ss(0.5, 0.95, min(enc.x, min(enc.y, enc.z))));
}
// the pixel's shaft amount from the taps' sum: fades with distance from the sun
float gss_falloff(vec2 uv, GSSky s, float aspect) { vec2 d = (uv - s.s0.xy) * vec2(aspect, 1.0); return exp(-length(d) * 1.2) * s.s0.z; }
float gss_shafts(float sum, vec2 uv, GSSky s, float aspect) { return min(sum / 4.0, 1.0) * gss_falloff(uv, s, aspect); }
// haze over water: lighter than on land so the sea keeps its blue (tagged water, or the band at sea level)
float gss_sea_haze(float haze, bool tags, int mat, float height, GSSky s) {
    float water = tags ? (mat == 2 ? 1.0 : 0.0) : 1.0 - gss_ss(25.0, 60.0, abs(height));
    return min(haze * (1.0 - water * (0.45 - s.s0.w)), 0.85);
}
// the horizon band in the time of day's colour (warm towards the sun), on the sky and through the haze on far
// things, then the shafts (screen blend: never past white). hazeFrac: the pixel's haze / the maximum (0..1)
vec3 gss_air(vec3 c, bool sky, float hazeFrac, vec2 uv, vec4 v0, vec4 v1, GSSky s) {
    vec2 ndc = vec2(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0);
    vec3 d = normalize(vec3(ndc.x * v0.x, ndc.y * v0.y, 1.0));
    float elev = v1.x * d.z + v1.y * d.x + v1.z * d.y;  // world-up component of the view ray
    float band = 1.0 - gss_ss(0.0, 0.45, abs(elev));
    float sunward = max(dot(d, s.s1.xyz), 0.0);
    sunward = sunward * sunward * sunward;
    float glow = s.s1.w * band * (0.4 + 0.6 * sunward) * (sky ? 1.0 : min(hazeFrac * 1.3, 1.0));  // far things lift towards the sky
    c = mix(c, s.s2.xyz, clamp(glow, 0.0, 0.7));
    return c + s.s2.xyz * clamp(s.s2.w, 0.0, 1.0) * max(vec3(1.0) - c, vec3(0.0));
}
)sky";
}

}  // namespace great_sea
