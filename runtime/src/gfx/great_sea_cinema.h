// SPDX-License-Identifier: MPL-2.0
// Great Sea Renderer: the cinematic camera look (docs/great-sea-renderer/visual-style.md, "Cinematic camera").
// While the game frames a cutscene or a conversation (its own letterbox bars are up: dCamera_c mTrimHeight,
// interp.cpp) the background behind the camera's subject softens: a depth-of-field blur from the scene's depth,
// focused at the camera's look-at point (event cameras look at the speaker or Link). Cel-friendly by design:
// only what lies behind the subject blurs (the subject and the foreground stay sharp, no halo bleeds out of
// the subject), the taps are a plain average of the display-encoded colours (no highlight boost, so no bokeh
// discs), and a vista whose look-at point is far away is left alone. The blur eases in and out with the bars
// and the focus eases between camera cuts (a short focus pull). The gameplay camera is never touched.
//
// WWHD_GREAT_SEA_CINEMATIC=0 off, 1 subtle (default), 2 strong; the Settings window's "Cinematic camera"
// changes it for the session.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace great_sea {

constexpr int kCinemaLevels = 3;
constexpr float kCinemaRadius720[kCinemaLevels] = {0.0f, 3.0f, 5.5f};  // blur radius in pixels at 720 lines, fully out of focus
// sharp up to kCinemaSharpBehind x the focus distance, fully soft kCinemaSpan focus distances further
constexpr float kCinemaSharpBehind = 1.25f, kCinemaSpan = 2.0f;
// a look-at point this far away (game units; Link is ~100 tall) is a vista, not a subject: no blur beyond the end
constexpr float kCinemaVistaStart = 3000.0f, kCinemaVistaEnd = 6000.0f;
constexpr float kCinemaAmountTau = 0.35f;  // seconds: the blur easing in and out with the bars
constexpr float kCinemaFocusTau = 0.15f;   // seconds: the focus pull after a camera cut
constexpr float kCinemaTrimOn = 0.5f;      // letterbox height above which the game is framing a scene

inline const char* cinema_level_name(int l) {
    static const char* const n[] = {"Off", "Subtle", "Strong"};
    return n[std::clamp(l, 0, kCinemaLevels - 1)];
}
inline int cinema_env_level() {
    const char* e = std::getenv("WWHD_GREAT_SEA_CINEMATIC");
    return e && *e ? std::clamp(std::atoi(e), 0, kCinemaLevels - 1) : 1;
}

// how far out of focus (0 sharp .. 1 fully soft) a pixel at view depth z is, the subject at `focus`
inline float cinema_coc(float z, float focus) {
    if (!(focus > 0.0f)) return 0.0f;
    return std::clamp((z - focus * kCinemaSharpBehind) / (focus * kCinemaSpan), 0.0f, 1.0f);
}

// eased per pass on the render thread
struct CinemaState {
    float amount = 0.0f;  // 0 .. 1: how much of the blur
    float focus = 0.0f;   // view distance of the subject
};
// on: the bars are up and the level is not Off; focus: |center - eye| of the frame's camera; dt: seconds
inline void cinema_step(CinemaState& s, bool on, float focus, float dt) {
    const bool valid = std::isfinite(focus) && focus > 1.0f;
    const float vista = valid ? std::clamp((focus - kCinemaVistaStart) / (kCinemaVistaEnd - kCinemaVistaStart), 0.0f, 1.0f) : 1.0f;
    const float target = on && valid ? 1.0f - vista : 0.0f;
    const float t = std::isfinite(dt) && dt > 0.0f ? dt : 1e9f;
    if (valid) {
        // no blur yet: take the focus as it is; else pull it (in log distance: as fast near as far)
        if (s.amount < 0.001f || !(s.focus > 0.0f)) s.focus = focus;
        else s.focus = std::exp(std::log(s.focus) + (std::log(focus) - std::log(s.focus)) * (1.0f - std::exp(-t / kCinemaFocusTau)));
    }
    s.amount += (target - s.amount) * (1.0f - std::exp(-t / kCinemaAmountTau));
    if (s.amount < 0.001f) s.amount = 0.0f;
}

// the block both backends bind (Metal fragment buffer 3; Vulkan: the end of binding 2):
// focus view distance, amount (0: off), blur radius in pixels at 720 lines, unused
struct CinemaUniforms {
    float v[4] = {0, 0, 0, 0};
};
static_assert(sizeof(CinemaUniforms) == 16, "one vec4");
inline CinemaUniforms build_cinema(const CinemaState& s, int level) {
    CinemaUniforms u;
    const int l = std::clamp(level, 0, kCinemaLevels - 1);
    u.v[0] = s.focus;
    u.v[1] = l > 0 && s.focus > 0.0f ? s.amount : 0.0f;
    u.v[2] = kCinemaRadius720[l];
    return u;
}

// GLSL/MSL common subset (after gs_viewz and gs_has_depth, great_sea.h): the scene colour at this pixel with
// the background softened. k: CinemaUniforms. Twelve taps on a golden-angle spiral, each weighted by its own
// blur so the sharp subject never smears into the background around it.
inline const char* cinema_shader() {
    return R"cine(
float gs_cinema_coc(float z, float focus) {
    return clamp((z - focus * 1.25) / (focus * 2.0), 0.0, 1.0);
}
vec3 gs_cinema(vec3 c, float d, vec2 uv, vec2 size, GS p, vec4 k, GS_TEXP) {
    if (k.y <= 0.0 || k.x <= 0.0 || !gs_has_depth(p)) return c;
    if (int(p.v7.y + 0.5) == 1 && uv.x < 0.5) return c;  // the before / after split: the left half as drawn
    float r = gs_cinema_coc(gs_viewz(d, p), k.x) * k.y * k.z * size.y / 720.0;
    if (r < 0.5) return c;
    vec3 sum = c;
    float wsum = 1.0;
    for (int i = 0; i < 12; i++) {
        float a = float(i) * 2.39996;
        float rr = r * sqrt((float(i) + 0.5) / 12.0);
        vec2 q = clamp(uv + vec2(cos(a), sin(a)) * rr / size, vec2(0.0), vec2(1.0));
        float w = gs_cinema_coc(gs_viewz(GS_DEPTH(q), p), k.x);
        sum = sum + GS_SCENE(q).rgb * w;
        wsum = wsum + w;
    }
    return sum / wsum;
}
)cine";
}

}  // namespace great_sea
