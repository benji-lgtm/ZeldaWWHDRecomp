// SPDX-License-Identifier: MPL-2.0
// Great Sea Renderer, the sea: the storm sea, cloud shadows on the water, rain (row 8 of SeaUniforms).
// Included by great_sea_sea.h (after SeaInputs); its shader text goes into gs_sea (GLSL / MSL common subset:
// vec2/vec3/vec4, no texture calls except GS_SCENE / GS_DEPTH, no gl_ names).
#pragma once
#include <algorithm>
#include <cmath>

namespace great_sea {

// row 8 (s8): free for this file (SeaInputs storm / rain are its inputs; rain is filled in great_sea.cpp)
inline void build_sea_weather(const SeaInputs& in, float row[4]) { (void)in; row[0] = row[1] = row[2] = row[3] = 0.0f; }

inline const char* sea_shader_weather() {
    return R"sea(
vec3 gs_sea_weather(vec3 c, GS p, GSSea s, GSSeaPx q, GS_TEXP) {
    return c;
}
)sea";
}

}  // namespace great_sea
