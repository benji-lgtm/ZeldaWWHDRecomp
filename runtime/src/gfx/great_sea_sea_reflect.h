// SPDX-License-Identifier: MPL-2.0
// Great Sea Renderer, the sea: the sky and the world in the water, the horizon glow (row 4 of SeaUniforms).
// Included by great_sea_sea.h (after SeaInputs); its shader text goes into gs_sea (GLSL / MSL common subset:
// vec2/vec3/vec4, no texture calls except GS_SCENE / GS_DEPTH, no gl_ names).
#pragma once
#include <algorithm>
#include <cmath>

namespace great_sea {

// row 4 (s4): free for this file
inline void build_sea_reflect(const SeaInputs& in, float row[4]) { (void)in; row[0] = row[1] = row[2] = row[3] = 0.0f; }

inline const char* sea_shader_reflect() {
    return R"sea(
// the sky in the water: towards the horizon open water mirrors the sky's colour, warm at golden hour and
// brightest in the sun's direction (a luminous horizon)
vec3 gs_sea_reflect(vec3 c, GS p, GSSea s, GSSeaPx q, GS_TEXP) {
    float graze = 1.0 - clamp(abs(q.d.y), 0.0, 1.0);
    float refl = graze * graze * graze * graze;
    vec2 fx = normalize(q.d.xz + vec2(0.00001, 0.0));
    vec2 sx = normalize(s.s0.xz + vec2(0.00001, 0.0));
    float toSun = max(dot(fx, sx), 0.0);
    toSun = toSun * toSun * toSun * q.day;
    vec3 skyCol = p.v2.xyz * (1.1 + 0.2 * s.s3.w) + q.sunCol * q.day * (0.04 + 0.5 * s.s3.w) * (0.4 + toSun);
    c = mix(c, skyCol, clamp(q.open * refl * (0.22 + 0.3 * s.s3.w + 0.15 * toSun) * q.k, 0.0, 0.75));
    return c;
}
// every pixel (sky included), after the sea and before the air (gs_shade): the horizon glow
vec3 gs_sea_horizon(vec3 c, GS p, GSSea s, bool sky, bool hasDepth, vec2 uv, vec2 pixel, float dist, float height, float haze, GS_TEXP) {
    return c;
}
)sea";
}

}  // namespace great_sea
