// SPDX-License-Identifier: MPL-2.0
// Great Sea Renderer, the sea: wave shading, cel highlight lines, distance detail (row 6 of SeaUniforms).
// Included by great_sea_sea.h (after SeaInputs); its shader text goes into gs_sea (GLSL / MSL common subset:
// vec2/vec3/vec4, no texture calls except GS_SCENE / GS_DEPTH, no gl_ names).
#pragma once
#include <algorithm>
#include <cmath>

namespace great_sea {

// row 6 (s6): free for this file
inline void build_sea_waves(const SeaInputs& in, float row[4]) { (void)in; row[0] = row[1] = row[2] = row[3] = 0.0f; }

inline const char* sea_shader_waves() {
    return R"sea(
// slow drifting variation of the open sea (the drift is a whole period per clock wrap: seamless)
vec3 gs_sea_waves(vec3 c, GS p, GSSea s, GSSeaPx q, GS_TEXP) {
    float var = gss_noise(q.P / 512.0 + vec2(q.t, -q.t) * 0.015625, 16.0);
    c = c * (1.0 + (var - 0.5) * 0.08 * q.open * q.k);
    return c;
}
)sea";
}

}  // namespace great_sea
