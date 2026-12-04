// SPDX-License-Identifier: MPL-2.0
// Great Sea Renderer: the cinematic camera (row 11 of SeaUniforms; gs_shade blurs its input with gs_cinema_dof first
// and draws the letterbox last).
//
// While an event runs (a cutscene, a conversation, a get-item scene: dComIfGp_event_runCheck, the play state's event
// mode, great_sea.cpp frame_sea) the picture eases into a shallow depth of field focused on what the camera looks at
// and on the event's actors (its talk partner and the two it names: dEvt_control_c mPtT, mPt1, mPt2, read on the game
// thread, great_sea.cpp cinema_subjects_frame): the focus sits on the farthest of them, so the one speaking is never
// soft (the camera's centre alone is often Link, with the partner further away). Only what lies behind them goes
// soft, the sky fully; the foreground stays sharp. A conversation whose partner cannot be found gets no blur. It
// eases out again when the player has control. In the cel style the blur is gentle (a few pixels at 720 lines).
// The blur is a gather over a golden-angle disc of the scene copy: a neighbour counts where its own blur reaches this
// pixel, so a sharp subject never smears over a soft background.
// Letterbox (off unless WWHD_GREAT_SEA_LETTERBOX=1): bars easing in to 2.39:1 during events, drawn over the scene
// before the HUD (the message window stays on top).
// WWHD_GREAT_SEA_CINEMA=0..2 (default 1; 0 = off) scales the blur.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace great_sea {

constexpr float kCinemaEaseSeconds = 0.6f;  // in and out
constexpr float kCinemaBlur = 3.5f;         // the far side's blur radius at full (pixels at 720 lines)
constexpr float kCinemaSubjectMargin = 1.15f;  // the focus this much behind the farthest subject's eyes (its body, a fin)
constexpr int kCinemaSubjects = 3;          // mPtT (talk partner), mPt1, mPt2
constexpr float kCinemaBars = 0.5f * (1.0f - (16.0f / 9.0f) / 2.39f);  // each bar's share of the height at 2.39:1

inline float cinema_strength(const char* env) {
    if (!env || !*env) return 1.0f;
    const float v = std::strtof(env, nullptr);
    return std::isfinite(v) ? std::clamp(v, 0.0f, 2.0f) : 1.0f;
}
inline bool letterbox_wanted(const char* env) { return env && *env && std::strcmp(env, "0"); }

// eased amounts, stepped once per frame (render thread): towards 1 while an event runs, else towards 0
struct CinemaState { float amount = 0.0f, bars = 0.0f; };
inline void step_cinema(CinemaState& s, bool event, bool letterbox, float dt) {
    const float step = std::isfinite(dt) ? std::clamp(dt, 0.0f, 0.25f) / kCinemaEaseSeconds : 0.0f;
    auto toward = [&](float v, float target) { return target > v ? std::min(v + step, target) : std::max(v - step, target); };
    s.amount = toward(s.amount, event ? 1.0f : 0.0f);
    s.bars = toward(s.bars, event && letterbox ? 1.0f : 0.0f);
}

// row 11 (s11): x the blur's amount (eased, x strength), y the focus distance (world units, along the view),
// z the blur radius at full (pixels at 720 lines), w each letterbox bar's share of the height (eased)
inline void build_cinema(float row[4], const CinemaState& s, float focus, float strength) {
    auto ease = [](float t) { t = std::clamp(t, 0.0f, 1.0f); return t * t * (3.0f - 2.0f * t); };
    const float k = std::isfinite(strength) ? std::clamp(strength, 0.0f, 2.0f) : 0.0f;
    const bool focused = std::isfinite(focus) && focus > 1.0f;
    row[0] = focused ? ease(s.amount) * std::min(k, 1.0f) : 0.0f;
    row[1] = focused ? focus : 0.0f;
    row[2] = kCinemaBlur * std::max(k, 1.0f);
    row[3] = ease(s.bars) * kCinemaBars;
}

// the focus distance (view depth): the camera's centre (centreDepth) or the farthest event actor in front of the camera,
// whichever is farther. eye: camera position, fwd: unit view direction, subject: world positions (their eyes)
inline float cinema_focus(float centreDepth, const float eye[3], const float fwd[3], const float (*subject)[3], int n) {
    float f = centreDepth;
    for (int i = 0; i < n; i++) {
        const float z = (subject[i][0] - eye[0]) * fwd[0] + (subject[i][1] - eye[1]) * fwd[1] + (subject[i][2] - eye[2]) * fwd[2];
        if (std::isfinite(z) && z > 1.0f) f = std::max(f, z * kCinemaSubjectMargin);
    }
    return f;
}

// host mirror of the shader's blur radius (tests): pixels at 720 lines for a view depth z with focus f, at full
inline float cinema_coc(float z, float f) {
    auto ss = [](float a, float b, float x) { const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f); return t * t * (3.0f - 2.0f * t); };
    const float t = (z - f) / std::max(z, 1e-3f);
    return t > 0.0f ? ss(0.08f, 0.6f, t) * kCinemaBlur : 0.0f;
}

inline const char* cinema_shader() {
    return R"cine(
// the blur radius in pixels (at this resolution) of a view depth z: none up to the focus, full far behind it
float gsc_coc(float z, GSSea s, float scale) {
    float t = (z - s.s11.y) / max(z, 0.001);
    float r = t > 0.0 ? gs_ss(0.08, 0.6, t) : 0.0;
    return r * s.s11.z * scale * s.s11.x;
}
// the depth of field of an event (c: this pixel, linear); a gather of 16 neighbours, each counted where its own blur
// reaches here
vec3 gs_cinema_dof(vec3 c, float depth, vec2 uv, vec2 pixel, GS p, GSSea s, bool linearIn, GS_TEXP) {
    if (s.s11.x <= 0.001 || s.s11.y <= 0.0) return c;
    vec2 px = uv / max(pixel, vec2(1.0));  // one pixel in uv
    float scale = 1.0 / max(px.y * 720.0, 0.0001);
    float r = gsc_coc(gs_viewz(depth, p), s, scale);
    if (r < 0.5) return c;
    vec3 sum = c;
    float wsum = 1.0;
    for (int i = 0; i < 16; i++) {
        float a = float(i) * 2.39996;
        float d = r * sqrt((float(i) + 0.5) / 16.0);
        vec2 o = vec2(cos(a), sin(a)) * d;
        vec2 q = uv + o * px;
        float rs = gsc_coc(gs_viewz(GS_DEPTH(q), p), s, scale);
        float w = clamp(rs - d + 1.0, 0.0, 1.0);
        vec3 e = GS_SCENE(q).rgb;
        sum = sum + (linearIn ? max(e, vec3(0.0)) : gs_lin(e)) * w;
        wsum = wsum + w;
    }
    return sum / wsum;
}
// the letterbox (s.s11.w: each bar's share of the height)
vec3 gs_cinema_bars(vec3 c, vec2 uv, GSSea s) {
    return s.s11.w > 0.0 && (uv.y < s.s11.w || uv.y > 1.0 - s.s11.w) ? vec3(0.0) : c;
}
)cine";
}

}  // namespace great_sea
