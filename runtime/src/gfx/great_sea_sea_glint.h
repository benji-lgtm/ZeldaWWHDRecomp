// SPDX-License-Identifier: MPL-2.0
// Great Sea Renderer, the sea: the sun path and its sparkles, moonlight, wave-crest glow (row 5 of SeaUniforms).
// Included by great_sea_sea.h (after SeaInputs); its shader text goes into gs_sea (GLSL / MSL common subset:
// vec2/vec3/vec4, no texture calls except GS_SCENE / GS_DEPTH, no gl_ names).
#pragma once
#include <algorithm>
#include <cmath>

namespace great_sea {

// row 5 (s5): free for this file (SeaInputs moon / moonVisible are its inputs, filled in great_sea.cpp)
inline void build_sea_glint(const SeaInputs& in, float row[4]) { (void)in; row[0] = row[1] = row[2] = row[3] = 0.0f; }

inline const char* sea_shader_glint() {
    return R"sea(
// the sun: a lighter band of water where the waves mirror it, and sparkles in it
vec3 gs_sea_glint(vec3 c, GS p, GSSea s, GSSeaPx q, GS_TEXP) {
    float glint = s.s3.y * q.k * q.open;
    if (glint > 0.0) {
        vec3 L = s.s0.xyz;
        vec3 hv = normalize(L - q.d);  // the facet normal that mirrors the sun into the eye
        float tilt2 = (hv.x * hv.x + hv.z * hv.z) / max(hv.y * hv.y, 0.0001);
        float path = exp(-tilt2 / 0.1) * gs_ss(-0.02, 0.06, L.y);
        // the sun's path: a lighter band of water with a crisp cel edge and a glow; the dashes below make it glitter
        c = c + q.sunCol * (gs_ss(0.35, 0.6, path) * 0.07 + path * 0.1) * glint;
        // one candidate sparkle per world cell; the cell grows with distance so a sparkle stays a few pixels
        float H = q.pixel.y / max(q.uv.y, 0.000001);
        float foot = q.dist * 2.0 * p.v0.y / H;  // world units per pixel, across the view
        float sy = max(abs(q.d.y), 0.02);
        float cell = clamp(exp2(ceil(log2(max(foot * 16.0 / sqrt(sy), 16.0)))), 16.0, 2048.0);
        float per = 8192.0 / cell;
        vec2 ci = floor(q.P / cell);
        float h1 = gss_h(ci, per);
        float h2 = gss_h(ci + vec2(37.0, 11.0), per);
        float h3 = gss_h(ci + vec2(5.0, 71.0), per);
        if (h1 < path * 0.95 + 0.03) {
            vec2 off = q.P - (ci + vec2(0.2, 0.2) + 0.6 * vec2(h2, h3)) * cell;
            vec2 a = normalize(q.d.xz + vec2(0.00001, 0.0));
            float across = (off.x * a.y - off.y * a.x) / foot;  // pixels
            float along = dot(off, a) * sy / foot;
            float tw = fract(h2 * 7.13 + q.t * (0.45 + h3));
            float size = (1.0 + 1.3 * H / 720.0) * (1.0 + 0.8 * path) * gs_ss(0.0, 0.12, tw) * (1.0 - gs_ss(0.3, 0.55, tw));
            float rr = length(vec2(across / (1.0 + 2.5 * path), along));  // in the sun's path: horizontal dashes
            float arms = min(abs(across), abs(along));
            float st = max(1.0 - rr / max(size, 0.001), max(1.0 - arms / 0.6, 0.0) * max(1.0 - rr / max(size * 2.4, 0.001), 0.0));
            float sp = gs_ss(0.3, 0.6, st) * glint * (1.0 - gs_ss(15000.0, 40000.0, q.dist));
            c = mix(c, mix(q.sunCol * 1.5, p.v2.xyz, q.haze), clamp(sp, 0.0, 1.0));
        }
    }
    return c;
}
)sea";
}

}  // namespace great_sea
