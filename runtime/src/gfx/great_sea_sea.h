// SPDX-License-Identifier: MPL-2.0
// Great Sea Renderer: the sea's own look (great_sea.h gs_shade calls gs_sea once, on pixels near sea level).
// Everything stays in the game's cel style: a lighter band of water under the sun with crisp star-shaped
// sparkles that twinkle, broken white foam where open water touches land or a boat, deeper saturated blue
// looking down into open water, greener shallows, and a slow drifting variation of the open sea.
//
// Per-frame inputs that do not fit the pass's 128-byte block live in a second small block (SeaUniforms, Metal
// fragment buffer 2). Vulkan has no room for it (128 bytes is its guaranteed push-constant size) and no
// material tags yet: its main passes a block without sun or camera basis, so it gets the colour depth and the
// variation only (no sparkles, no foam).
#pragma once
#include <algorithm>
#include <cmath>

namespace great_sea {

// world patterns repeat every kSeaPeriod units (the eye position is wrapped to it: float precision on the
// Great Sea's large coordinates) and the clock every kSeaTimeWrap seconds (the drifts are whole periods then)
constexpr float kSeaPeriod = 8192.0f, kSeaTimeWrap = 1024.0f;

struct SeaUniforms {
    float s[4][4];
};
static_assert(sizeof(SeaUniforms) == 64, "small fragment block");
// s0: direction towards the sun (world), daylight 0..1
// s1: camera forward.x, forward.z, right.x, right.z  (world; the .y parts are in the main block's v1)
// s2: up.x, up.z, eye.x, eye.z (eye wrapped to kSeaPeriod)
// s3: seconds (wrapped), sun glint 0..1, foam 0/1, warmth 0..1

struct SeaInputs {
    float eye[3] = {0, 0, 0}, center[3] = {0, 0, 1}, up[3] = {0, 1, 0};
    bool camValid = false;
    float sun[3] = {0, 1, 0};  // towards the sun
    bool sunVisible = false;
    float daylight = 0, warmth = 0, storm = 0, seconds = 0;
};

inline float sea_wrap(float v, float period) {
    if (!std::isfinite(v)) return 0.0f;
    const float w = v - period * std::floor(v / period);
    return w >= period ? 0.0f : w;
}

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
}

// render thread, after frame_uniforms returned true: this frame's block (great_sea.cpp)
void frame_sea(SeaUniforms& out);

// The shader part (GLSL / MSL common subset, after the helpers of shader_common(), before gs_shade).
inline const char* sea_shader() {
    return R"sea(
struct GSSea { vec4 s0; vec4 s1; vec4 s2; vec4 s3; };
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
// c: linear colour after haze; z / dist / height / dy / rx / ry: gs_shade's reconstruction; nTag / nDepth: the
// rim neighbours (2 px), fTag / fDepth: four diagonal neighbours a little farther out (foam)
vec3 gs_sea(vec3 c, GS p, GSSea s, int mat, bool tags, float z, float dist, float height, float dy, float rx, float ry,
            float haze, vec2 uv, vec2 pixel, vec4 nTag, vec4 nDepth, vec4 fTag, vec4 fDepth) {
    float k = clamp(p.v3.w / 0.6, 0.0, 1.5);  // 1 = the Day profile at the default Ocean slider
    float level = 1.0 - gs_ss(20.0, 50.0, abs(height));
    float watery = gs_ss(0.0, 0.03, c.z - c.x);
    float open = tags ? (mat == 2 ? level : 0.0) : level * watery * gs_ss(300.0, 900.0, dist);
    // shallows: the game blends its shallow bands over the sand, which keeps the world tag
    float shallow = (tags && mat == 1) ? level * gs_ss(0.0, 0.04, min(c.y, c.z) - c.x) : 0.0;
    if (open + shallow <= 0.0) return c;
    vec3 wdir = vec3(s.s1.x + rx * s.s1.z + ry * s.s2.x, dy, s.s1.y + rx * s.s1.w + ry * s.s2.y);  // world ray per unit view depth
    vec3 d = normalize(wdir);
    vec2 P = s.s2.zw + z * wdir.xz;  // world position on the water (wrapped)
    float t = s.s3.x;
    float day = s.s0.w;
    // colour depth: looking down into open water reads deeper and more saturated (the horizon lift is gs_shade's)
    float l = gs_luma(c);
    vec3 deep = max(vec3(l) + (c - vec3(l)) * 1.3, vec3(0.0)) * vec3(0.92, 1.0, 1.02);  // deeper, not violet
    c = mix(c, deep, open * gs_ss(0.04, 0.45, -d.y) * 0.7 * k);
    vec3 lagoon = c * vec3(0.9, 1.08, 1.0) + vec3(0.0, 0.01, 0.006);
    c = mix(c, lagoon, shallow * 0.5 * k);
    // slow drifting variation of the open sea (the drift is a whole period per clock wrap: seamless)
    // the sky in the water: towards the horizon open water mirrors the sky's colour, warm at golden hour and
    // brightest in the sun's direction (a luminous horizon)
    vec3 sunCol = mix(vec3(1.0, 0.95, 0.84), vec3(1.0, 0.62, 0.32), s.s3.w);
    float graze = 1.0 - clamp(abs(d.y), 0.0, 1.0);
    float refl = graze * graze * graze * graze;
    vec2 fx = normalize(d.xz + vec2(0.00001, 0.0));
    vec2 sx = normalize(s.s0.xz + vec2(0.00001, 0.0));
    float toSun = max(dot(fx, sx), 0.0);
    toSun = toSun * toSun * toSun * day;
    vec3 skyCol = p.v2.xyz * (1.1 + 0.2 * s.s3.w) + sunCol * day * (0.04 + 0.5 * s.s3.w) * (0.4 + toSun);
    c = mix(c, skyCol, clamp(open * refl * (0.22 + 0.3 * s.s3.w + 0.15 * toSun) * k, 0.0, 0.75));
    float var = gss_noise(P / 512.0 + vec2(t, -t) * 0.015625, 16.0);
    c = c * (1.0 + (var - 0.5) * 0.08 * open * k);
    // the sun: a lighter band of water where the waves mirror it, and sparkles in it
    float glint = s.s3.y * k * open;
    if (glint > 0.0) {
        vec3 L = s.s0.xyz;
        vec3 hv = normalize(L - d);  // the facet normal that mirrors the sun into the eye
        float tilt2 = (hv.x * hv.x + hv.z * hv.z) / max(hv.y * hv.y, 0.0001);
        float path = exp(-tilt2 / 0.1) * gs_ss(-0.02, 0.06, L.y);
        // the sun's path: a lighter band of water with a crisp cel edge and a glow; the dashes below make it glitter
        c = c + sunCol * (gs_ss(0.35, 0.6, path) * 0.07 + path * 0.1) * glint;
        // one candidate sparkle per world cell; the cell grows with distance so a sparkle stays a few pixels
        float H = pixel.y / max(uv.y, 0.000001);
        float foot = dist * 2.0 * p.v0.y / H;  // world units per pixel, across the view
        float sy = max(abs(d.y), 0.02);
        float cell = clamp(exp2(ceil(log2(max(foot * 16.0 / sqrt(sy), 16.0)))), 16.0, 2048.0);
        float per = 8192.0 / cell;
        vec2 ci = floor(P / cell);
        float h1 = gss_h(ci, per);
        float h2 = gss_h(ci + vec2(37.0, 11.0), per);
        float h3 = gss_h(ci + vec2(5.0, 71.0), per);
        if (h1 < path * 0.95 + 0.03) {
            vec2 off = P - (ci + vec2(0.2, 0.2) + 0.6 * vec2(h2, h3)) * cell;
            vec2 a = normalize(d.xz + vec2(0.00001, 0.0));
            float across = (off.x * a.y - off.y * a.x) / foot;  // pixels
            float along = dot(off, a) * sy / foot;
            float tw = fract(h2 * 7.13 + t * (0.45 + h3));
            float size = (1.0 + 1.3 * H / 720.0) * (1.0 + 0.8 * path) * gs_ss(0.0, 0.12, tw) * (1.0 - gs_ss(0.3, 0.55, tw));
            float rr = length(vec2(across / (1.0 + 2.5 * path), along));  // in the sun's path: horizontal dashes
            float arms = min(abs(across), abs(along));
            float st = max(1.0 - rr / max(size, 0.001), max(1.0 - arms / 0.6, 0.0) * max(1.0 - rr / max(size * 2.4, 0.001), 0.0));
            float sp = gs_ss(0.3, 0.6, st) * glint * (1.0 - gs_ss(15000.0, 40000.0, dist));
            c = mix(c, mix(sunCol * 1.5, p.v2.xyz, haze), clamp(sp, 0.0, 1.0));
        }
    }
    // foam: open water next to land or a boat that rises from it at the same depth (cliffs, rocks, piers, hulls)
    if (tags && mat == 2 && s.s3.z > 0.0) {
        float cov = 0.0;
        for (int i = 0; i < 4; i++) {
            int na = gs_tag(nTag[i]);
            int nb = gs_tag(fTag[i]);
            float za = gs_viewz(nDepth[i], p);
            float zb = gs_viewz(fDepth[i], p);
            if ((na == 1 || na == 3) && abs(za - z) < z * 0.03 + 12.0 && p.v1.w + za * dy > 4.0) cov = 1.0;
            if ((nb == 1 || nb == 3) && abs(zb - z) < z * 0.03 + 12.0 && p.v1.w + zb * dy > 4.0) cov = max(cov, 0.65);
        }
        if (cov > 0.0) {
            float n = 0.6 * gss_noise(P / 32.0 + vec2(t * 0.25, 0.0), 256.0) + 0.4 * gss_noise(P / 16.0 + vec2(0.0, -t * 0.5), 512.0);
            float foam = gs_ss(-0.05, 0.05, cov * (1.0 - gs_ss(2500.0, 8000.0, dist)) * 0.95 - n);
            vec3 fc = mix(vec3(0.9, 0.96, 1.0) * (0.3 + 0.7 * day), p.v2.xyz, haze);
            c = mix(c, fc, foam * 0.85 * min(k, 1.0));
        }
    }
    return c;
}
)sea";
}

}  // namespace great_sea
