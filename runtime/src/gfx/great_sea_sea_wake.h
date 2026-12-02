// SPDX-License-Identifier: MPL-2.0
// Great Sea Renderer, the sea: the ship's wake and hull foam (row 9 of SeaUniforms).
// Included by great_sea_sea.h (after SeaInputs); its shader text goes into gs_sea (GLSL / MSL common subset:
// vec2/vec3/vec4, no texture calls except GS_SCENE / GS_DEPTH, no gl_ names).
#pragma once
#include <algorithm>
#include <cmath>

namespace great_sea {

// row 9 (s9): free for this file
inline void build_sea_wake(const SeaInputs& in, float row[4]) { (void)in; row[0] = row[1] = row[2] = row[3] = 0.0f; }

inline const char* sea_shader_wake() {
    return R"sea(
vec3 gs_sea_wake(vec3 c, GS p, GSSea s, GSSeaPx q, GS_TEXP) {
    return c;
}
)sea";
}

}  // namespace great_sea
