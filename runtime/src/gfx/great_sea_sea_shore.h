// SPDX-License-Identifier: MPL-2.0
// Great Sea Renderer, the sea: depth colour and shallows, caustics, shore foam (row 7 of SeaUniforms).
// Included by great_sea_sea.h (after SeaInputs); its shader text goes into gs_sea (GLSL / MSL common subset:
// vec2/vec3/vec4, no texture calls except GS_SCENE / GS_DEPTH, no gl_ names).
#pragma once
#include <algorithm>
#include <cmath>

namespace great_sea {

// row 7 (s7): free for this file
inline void build_sea_shore(const SeaInputs& in, float row[4]) { (void)in; row[0] = row[1] = row[2] = row[3] = 0.0f; }

inline const char* sea_shader_shore() {
    return R"sea(
// looking down into open water reads deeper and more saturated (the horizon lift is gs_shade's); the shallows
vec3 gs_sea_body(vec3 c, GS p, GSSea s, GSSeaPx q, GS_TEXP) {
    float l = gs_luma(c);
    vec3 deep = max(vec3(l) + (c - vec3(l)) * 1.3, vec3(0.0)) * vec3(0.92, 1.0, 1.02);  // deeper, not violet
    c = mix(c, deep, q.open * gs_ss(0.04, 0.45, -q.d.y) * 0.7 * q.k);
    vec3 lagoon = c * vec3(0.9, 1.08, 1.0) + vec3(0.0, 0.01, 0.006);
    c = mix(c, lagoon, q.shallow * 0.5 * q.k);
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
            if ((na == 1 || na == 3) && abs(za - q.z) < q.z * 0.03 + 12.0 && p.v1.w + za * q.dy > 4.0) cov = 1.0;
            if ((nb == 1 || nb == 3) && abs(zb - q.z) < q.z * 0.03 + 12.0 && p.v1.w + zb * q.dy > 4.0) cov = max(cov, 0.65);
        }
        if (cov > 0.0) {
            float n = 0.6 * gss_noise(q.P / 32.0 + vec2(q.t * 0.25, 0.0), 256.0) + 0.4 * gss_noise(q.P / 16.0 + vec2(0.0, -q.t * 0.5), 512.0);
            float foam = gs_ss(-0.05, 0.05, cov * (1.0 - gs_ss(2500.0, 8000.0, q.dist)) * 0.95 - n);
            vec3 fc = mix(vec3(0.9, 0.96, 1.0) * (0.3 + 0.7 * q.day), p.v2.xyz, q.haze);
            c = mix(c, fc, foam * 0.85 * min(q.k, 1.0));
        }
    }
    return c;
}
)sea";
}

}  // namespace great_sea
