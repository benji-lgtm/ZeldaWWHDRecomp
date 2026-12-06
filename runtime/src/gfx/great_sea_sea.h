// SPDX-License-Identifier: MPL-2.0
// Great Sea Renderer: the sea's own look (great_sea.h gs_shade calls gs_sea once, on pixels near sea level).
// Everything stays in the game's cel style: a lighter band of water under the sun with crisp star-shaped
// sparkles that twinkle, broken white foam where open water touches land or a boat, deeper saturated blue
// looking down into open water, greener shallows, and a slow drifting variation of the open sea.
//
// Per-frame inputs that do not fit the pass's 128-byte block live in a second small block (SeaUniforms, Metal
// fragment buffer 2; on Vulkan a uniform buffer at binding 2 after the sky block).
//
// The look is split by theme, one file each (gs_sea below calls them in this order, each on the colour the
// previous one left; each owns its row of SeaUniforms and its build_sea_* part):
//   great_sea_sea_shore.h    depth colour and shallows, caustics (gs_sea_body); shore foam (gs_sea_foam)   row 7
//   great_sea_sea_reflect.h  the sky and the world in the water (gs_sea_reflect); horizon glow (gs_sea_horizon) row 4
//   great_sea_sea_waves.h    wave shading, cel highlight lines, distance detail (gs_sea_waves)              row 6
//   great_sea_sea_glint.h    the sun path and sparkles, moonlight, crest glow (gs_sea_glint)                row 5
//   great_sea_sea_wake.h     the ship's wake and hull foam (gs_sea_wake)                                    row 9
//   great_sea_sea_weather.h  storm sea, cloud shadows on the water, rain (gs_sea_weather)                    row 8
//   great_sea_sea_ocean.h    the "Realistic sea" mode, off by default (gs_sea_ocean replaces body to glint)  row 12
// Shared code samples the scene and depth with GS_SCENE(uv) / GS_DEPTH(uv) through the GS_TEXP parameter
// (great_sea.h prefixes: Vulkan's globals, Metal's textures passed down; nearest, clamped to the edge).
#pragma once
#include <algorithm>
#include <cmath>

namespace great_sea {

// world patterns repeat every kSeaPeriod units (the eye position is wrapped to it: float precision on the
// Great Sea's large coordinates) and the clock every kSeaTimeWrap seconds (the drifts are whole periods then)
constexpr float kSeaPeriod = 8192.0f, kSeaTimeWrap = 1024.0f;

struct SeaUniforms {
    float s[13][4];
};
static_assert(sizeof(SeaUniforms) == 208, "small fragment block");
// s0: direction towards the sun (world), daylight 0..1
// s1: camera forward.x, forward.z, right.x, right.z  (world; the .y parts are in the main block's v1)
// s2: up.x, up.z, eye.x, eye.z (eye wrapped to kSeaPeriod)
// s3: seconds (wrapped), sun glint 0..1, foam 0/1, warmth 0..1
// s4..s9: one row per theme file (the list above), filled by its build_sea_* function
// s10: world materials (great_sea_material.h; not a sea theme, the block carries it)
// s11: the cinematic camera (great_sea_cinema.h; likewise)
// s12: the realistic sea (great_sea_sea_ocean.h)

struct SeaInputs {
    float eye[3] = {0, 0, 0}, center[3] = {0, 0, 1}, up[3] = {0, 1, 0};
    bool camValid = false;
    float sun[3] = {0, 1, 0};  // towards the sun
    bool sunVisible = false;
    float daylight = 0, warmth = 0, storm = 0, seconds = 0;
    float moon[3] = {0, 1, 0};  // towards the moon (world); great_sea_sea_glint.h
    bool moonVisible = false;
    float rain = 0;  // 0..1; great_sea_sea_weather.h
    bool shipValid = false;  // the boat (great_sea_sea_wake.h): position (world), heading (radians), speed (units/s)
    float ship[3] = {0, 0, 0}, shipYaw = 0, shipSpeed = 0;
    float cinema = 0, bars = 0;  // the cinematic camera's eased amounts (great_sea_cinema.h CinemaState)
    float subject[3][3] = {};    // the event's actors to keep sharp (their eyes, world; great_sea_cinema.h cinema_focus)
    int subjects = 0;
    bool cinemaHold = false;     // a conversation whose partner was not found: no blur
};

inline float sea_wrap(float v, float period) {
    if (!std::isfinite(v)) return 0.0f;
    const float w = v - period * std::floor(v / period);
    return w >= period ? 0.0f : w;
}

}  // namespace great_sea
#include "great_sea_sea_shore.h"
#include "great_sea_sea_reflect.h"
#include "great_sea_sea_waves.h"
#include "great_sea_sea_glint.h"
#include "great_sea_sea_wake.h"
#include "great_sea_sea_weather.h"
#include "great_sea_sea_ocean.h"
#include "great_sea_material.h"
#include "great_sea_cinema.h"
#include <string>
namespace great_sea {

inline void build_sea(const SeaInputs& in, SeaUniforms& u) {
    for (auto& r : u.s)
        for (float& v : r) v = 0.0f;
    float f[3] = {in.center[0] - in.eye[0], in.center[1] - in.eye[1], in.center[2] - in.eye[2]};
    const float fl = std::sqrt(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
    float r[3] = {0, 0, 0}, up[3] = {0, 0, 0};
    bool basis = in.camValid && fl > 1e-4f;
    if (basis) {
        for (float& v : f) v /= fl;
        r[0] = f[1] * in.up[2] - f[2] * in.up[1], r[1] = f[2] * in.up[0] - f[0] * in.up[2], r[2] = f[0] * in.up[1] - f[1] * in.up[0];
        const float rl = std::sqrt(r[0] * r[0] + r[1] * r[1] + r[2] * r[2]);
        basis = rl > 1e-4f;
        if (basis) {
            for (float& v : r) v /= rl;
            up[0] = r[1] * f[2] - r[2] * f[1], up[1] = r[2] * f[0] - r[0] * f[2], up[2] = r[0] * f[1] - r[1] * f[0];
        }
    }
    const float day = std::clamp(std::isfinite(in.daylight) ? in.daylight : 0.0f, 0.0f, 1.0f);
    const float storm = std::clamp(std::isfinite(in.storm) ? in.storm : 0.0f, 0.0f, 1.0f);
    const float sl = std::sqrt(in.sun[0] * in.sun[0] + in.sun[1] * in.sun[1] + in.sun[2] * in.sun[2]);
    const bool sun = in.sunVisible && sl > 1e-4f && std::isfinite(sl);
    for (int i = 0; i < 3; i++) u.s[0][i] = sun ? in.sun[i] / sl : (i == 1 ? 1.0f : 0.0f);
    u.s[0][3] = day;
    if (basis) {
        u.s[1][0] = f[0], u.s[1][1] = f[2], u.s[1][2] = r[0], u.s[1][3] = r[2];
        u.s[2][0] = up[0], u.s[2][1] = up[2];
        u.s[2][2] = sea_wrap(in.eye[0], kSeaPeriod), u.s[2][3] = sea_wrap(in.eye[2], kSeaPeriod);
    }
    u.s[3][0] = sea_wrap(in.seconds, kSeaTimeWrap);
    // sparkles need the sun up and the camera basis (world-anchored cells); none at night or under storm clouds
    u.s[3][1] = sun && basis ? day * (1.0f - storm) : 0.0f;
    u.s[3][2] = basis ? 1.0f : 0.0f;
    u.s[3][3] = std::clamp(std::isfinite(in.warmth) ? in.warmth : 0.0f, 0.0f, 1.0f);
    build_sea_reflect(in, u.s[4]);
    build_sea_glint(in, u.s[5]);
    build_sea_waves(in, u.s[6]);
    build_sea_shore(in, u.s[7]);
    build_sea_weather(in, u.s[8]);
    build_sea_wake(in, u.s[9]);
    build_sea_ocean(in, u.s[12]);
    static const float materials = material_strength(std::getenv("WWHD_GREAT_SEA_MATERIALS"));
    build_material(u.s[10], materials);
    static const float cinema = cinema_strength(std::getenv("WWHD_GREAT_SEA_CINEMA"));
    const float focus = in.cinemaHold || !basis ? 0.0f : cinema_focus(fl, in.eye, f, in.subject, std::clamp(in.subjects, 0, kCinemaSubjects));
    build_cinema(u.s[11], CinemaState{in.cinema, in.bars}, focus, cinema);
    for (auto& r : u.s)  // (each theme's row: never NaN into the shader)
        for (float& v : r) if (!std::isfinite(v)) v = 0.0f;
}

// render thread, after frame_uniforms returned true: this frame's block (great_sea.cpp)
void frame_sea(SeaUniforms& out);

// The shader part (GLSL / MSL common subset, after the helpers of shader_common(), before gs_shade).
inline const char* sea_shader() {
    static const std::string text = std::string(R"sea(
struct GSSea { vec4 s0; vec4 s1; vec4 s2; vec4 s3; vec4 s4; vec4 s5; vec4 s6; vec4 s7; vec4 s8; vec4 s9; vec4 s10; vec4 s11; vec4 s12; };
// hash of a lattice point, periodic in `per` cells (the world pattern tiles with the wrapped eye position)
float gss_h(vec2 q, float per) { q = q - per * floor(q / per); return fract(sin(dot(q, vec2(127.1, 311.7))) * 43758.5453); }
float gss_noise(vec2 x, float per) {
    vec2 i = floor(x);
    vec2 f = x - i;
    f = f * f * (3.0 - 2.0 * f);
    float a = gss_h(i, per);
    float b = gss_h(i + vec2(1.0, 0.0), per);
    float c = gss_h(i + vec2(0.0, 1.0), per);
    float d = gss_h(i + vec2(1.0, 1.0), per);
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}
// one water pixel, as gs_sea reconstructed it (the theme files read it)
struct GSSeaPx {
    int mat; bool tags;           // material tag (2 water, 1 world: the shallows), tags on
    float z; float dist; float height; float dy; float rx; float ry; float haze;  // gs_shade's reconstruction
    vec2 uv; vec2 pixel;          // screen position (0..1, pixels): the scene's size is pixel / uv
    vec4 nTag; vec4 nDepth;       // the rim neighbours (2 px at 720p: left, right, above, below)
    vec4 fTag; vec4 fDepth;       // four diagonal neighbours a little farther out
    vec3 d;                       // the view ray (world, unit)
    vec2 P;                       // the world position on the water (x, z; wrapped to kSeaPeriod)
    float t; float day; float k;  // seconds (wrapped), daylight, strength (1 = Day profile at the default Ocean slider)
    float level; float open; float shallow;  // at sea level; open water; shallows over sand
    vec3 sunCol;                  // the sun's light colour (warm at golden hour)
};
)sea") + sea_shader_shore() + sea_shader_reflect() + sea_shader_waves() + sea_shader_glint() + sea_shader_wake() +
                                   sea_shader_weather() + sea_shader_ocean() + R"sea(
// c: linear colour after haze; z / dist / height / dy / rx / ry: gs_shade's reconstruction; nTag / nDepth: the
// rim neighbours (2 px), fTag / fDepth: four diagonal neighbours a little farther out (foam)
vec3 gs_sea(vec3 c, GS p, GSSea s, int mat, bool tags, float z, float dist, float height, float dy, float rx, float ry,
            float haze, vec2 uv, vec2 pixel, vec4 nTag, vec4 nDepth, vec4 fTag, vec4 fDepth, GS_TEXP) {
    float k = clamp(p.v3.w / 0.6, 0.0, 1.5);  // 1 = the Day profile at the default Ocean slider
    // the realistic sea's share (great_sea_sea_ocean.h); it takes all of the game's swell (crests and troughs
    // beyond 20 units would otherwise fall back to the cel sea, sparkles and all, under it)
    float ocean = s.s12.w * (s.s12.z > 0.0 && uv.x < 0.5 ? 0.0 : 1.0);
    float band = ocean > 0.0 ? 200.0 : 20.0;
    float level = 1.0 - gs_ss(band, band * 2.5, abs(height));
    float watery = gs_ss(0.0, 0.03, c.z - c.x);
    float open = tags ? (mat == 2 ? level : 0.0) : level * watery * gs_ss(300.0, 900.0, dist);
    // shallows: the game blends its shallow bands over the sand, which keeps the world tag
    float shallow = (tags && mat == 1) ? level * gs_ss(0.0, 0.04, min(c.y, c.z) - c.x) : 0.0;
    if (open + shallow <= 0.0) return c;
    vec3 wdir = vec3(s.s1.x + rx * s.s1.z + ry * s.s2.x, dy, s.s1.y + rx * s.s1.w + ry * s.s2.y);  // world ray per unit view depth
    GSSeaPx q;
    q.mat = mat; q.tags = tags;
    q.z = z; q.dist = dist; q.height = height; q.dy = dy; q.rx = rx; q.ry = ry; q.haze = haze;
    q.uv = uv; q.pixel = pixel;
    q.nTag = nTag; q.nDepth = nDepth; q.fTag = fTag; q.fDepth = fDepth;
    q.d = normalize(wdir);
    q.P = s.s2.zw + z * wdir.xz;
    q.t = s.s3.x; q.day = s.s0.w; q.k = k;
    q.level = level; q.open = open; q.shallow = shallow;
    q.sunCol = mix(vec3(1.0, 0.95, 0.84), vec3(1.0, 0.62, 0.32), s.s3.w);
    // the cel steps only where the realistic sea does not cover all
    if (ocean < 1.0 || open + shallow < 0.999) {
        c = gs_sea_body(c, p, s, q, GS_TEXA);     // depth colour, shallows, caustics (great_sea_sea_shore.h)
        c = gs_sea_reflect(c, p, s, q, GS_TEXA);  // the sky and the world in the water (great_sea_sea_reflect.h)
        c = gs_sea_waves(c, p, s, q, GS_TEXA);    // wave shading and lines (great_sea_sea_waves.h)
        c = gs_sea_glint(c, p, s, q, GS_TEXA);    // sun path, sparkles, moonlight, crest glow (great_sea_sea_glint.h)
    }
    if (ocean > 0.0 && open + shallow > 0.0) c = gs_sea_ocean(c, p, s, q, ocean, GS_TEXA);
    c = gs_sea_foam(c, p, s, q, GS_TEXA);     // shore foam (great_sea_sea_shore.h)
    c = gs_sea_wake(c, p, s, q, GS_TEXA);     // the ship's wake (great_sea_sea_wake.h)
    c = gs_sea_weather(c, p, s, q, GS_TEXA);  // storm, cloud shadows, rain (great_sea_sea_weather.h)
    return c;
}
)sea";
    return text.c_str();
}

}  // namespace great_sea
