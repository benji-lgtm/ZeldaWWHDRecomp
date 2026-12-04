// SPDX-License-Identifier: MPL-2.0
// Great Sea Renderer, the sea: the ship's wake and hull foam (row 9 of SeaUniforms).
// Included by great_sea_sea.h (after SeaInputs); its shader text goes into gs_sea (GLSL / MSL common subset:
// vec2/vec3/vec4, no texture calls except GS_SCENE / GS_DEPTH, no gl_ names).
//   hull foam:  a churning white band on the water around anything afloat (character-tagged at sea level, as the
//               King of Red Lions), wider and fuller while the boat moves
//   trail:      a V of broken foam behind the boat's stern, world-anchored, fading with distance and speed
//   game wake:  the game's own whitish wake pixels snapped to crisp cel foam (isolated sparkle dots left alone)
// The boat comes from great_sea.cpp ([sea: wake]: dComIfGp_getShipActor's position and heading, speed from its
// motion). Env WWHD_GREAT_SEA_WAKE=<0..2>: the strength (0 = the look without this file).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace great_sea {

constexpr float kWakeFullSpeed = 900.0f;  // world units per second that count as full speed (sailing; unverified)
constexpr float kWakeShipRange = 6000.0f;  // a boat farther from the eye than this leaves no trail

inline float wake_strength(const char* e) {  // WWHD_GREAT_SEA_WAKE's value: default 1, 0..2
    const float v = e && *e ? std::strtof(e, nullptr) : 1.0f;
    return std::isfinite(v) ? std::clamp(v, 0.0f, 2.0f) : 1.0f;
}
inline float wake_strength_env() {
    static const float s = wake_strength(std::getenv("WWHD_GREAT_SEA_WAKE"));
    return s;
}

// row 9 (s9): x, y = the boat relative to the eye (world x, z); z = heading in 1/512 turns (integer part) +
// speed 0..0.999 (fraction); w = strength
inline void build_sea_wake(const SeaInputs& in, float row[4], float strength) {
    row[0] = row[1] = row[2] = 0.0f;
    row[3] = strength;
    if (!in.shipValid || !in.camValid) return;
    const float dx = in.ship[0] - in.eye[0], dz = in.ship[2] - in.eye[2];
    const float sp = in.shipSpeed / kWakeFullSpeed;
    if (!std::isfinite(dx) || !std::isfinite(dz) || !std::isfinite(in.shipYaw) || !std::isfinite(sp) ||
        dx * dx + dz * dz > kWakeShipRange * kWakeShipRange)
        return;
    float turns = in.shipYaw / 6.2831853f;
    turns -= std::floor(turns);
    row[0] = dx, row[1] = dz;
    row[2] = std::min(std::floor(turns * 512.0f), 511.0f) + std::clamp(sp, 0.0f, 0.999f);
}
inline void build_sea_wake(const SeaInputs& in, float row[4]) { build_sea_wake(in, row, wake_strength_env()); }

inline const char* sea_shader_wake() {
    return R"sea(
#define GSW_HULL 0.8          // hull foam opacity next to anything afloat
#define GSW_HULL_BAND 45.0    // hull foam band width (world units) the outer taps reach out to
#define GSW_HULL_MOVING 0.35  // extra hull foam coverage at full speed (bow wave)
#define GSW_TRAIL 0.6         // trail foam opacity at the stern at full speed
#define GSW_TRAIL_LEN 1500.0  // how far behind the stern the trail reaches at full speed (world units)
#define GSW_STERN 150.0       // the stern behind the boat's origin (world units)
#define GSW_BEAM 60.0         // the trail's half-width at the stern (world units)
#define GSW_SPREAD 0.3        // the V opens by this much half-width per unit behind the stern
#define GSW_FIRM 0.5          // how far the game's own wake pixels are pushed to crisp foam
// the ship's wake, hull foam, and the game's own wake firmed up (great_sea_sea_wake.h)
vec3 gs_sea_wake(vec3 c, GS p, GSSea s, GSSeaPx q, GS_TEXP) {
    float k = s.s9.w * min(q.k, 1.0);
    if (k <= 0.0 || s.s3.z <= 0.0 || q.open <= 0.0) return c;
    float speed = s.s9.z - floor(s.s9.z);
    float yaw = floor(s.s9.z) * (6.2831853 / 512.0);
    vec2 rel = (q.P - s.s2.zw) - s.s9.xy;          // this pixel from the boat (world x, z)
    float shipNear = 1.0 - gs_ss(400.0, 900.0, length(rel));
    float mv = speed * shipNear;                     // the boat moves and this is near it
    float nearK = 1.0 - gs_ss(2500.0, 8000.0, q.dist);
    vec3 fc = mix(vec3(0.92, 0.97, 1.0) * (0.3 + 0.7 * q.day), p.v2.xyz, q.haze);
    float foam = 0.0;
    float firm = 0.0;
    // hull foam: water next to a character-tagged object at the same depth that sits at sea level
    if (q.tags && q.mat == 2 && gs_has_depth(p) && nearK > 0.0) {
        float cov = 0.0;
        for (int i = 0; i < 4; i++) {
            float za = gs_viewz(q.nDepth[i], p);
            float zb = gs_viewz(q.fDepth[i], p);
            float ha = p.v1.w + za * q.dy;
            float hb = p.v1.w + zb * q.dy;
            if (gs_tag(q.nTag[i]) == 3 && abs(za - q.z) < q.z * 0.03 + 12.0 && ha > -40.0 && ha < 150.0) cov = 1.0;
            if (gs_tag(q.fTag[i]) == 3 && abs(zb - q.z) < q.z * 0.03 + 12.0 && hb > -40.0 && hb < 150.0) cov = max(cov, 0.8);
        }
        // a wider band: four taps a world-sized distance out (and their colours for the game's wake below)
        vec2 px = q.uv / q.pixel;                    // uv per pixel
        float H = q.pixel.y / q.uv.y;
        float r = clamp(GSW_HULL_BAND * H / (2.0 * q.z * p.v0.y), H / 180.0, H / 30.0);
        vec3 e0 = GS_SCENE(q.uv).rgb;
        bool lin = (gs_flags(p) & 2) != 0;
        if (lin) e0 = gs_enc(e0);
        float w0 = gs_ss(0.5, 0.62, min(e0.x, e0.y)) * (1.0 - gs_ss(0.12, 0.25, e0.z - e0.x));  // whitish, not blue
        float whiteN = 0.0;
        for (int i = 0; i < 4; i++) {
            vec2 o = vec2(float(i == 1) - float(i == 0), float(i == 3) - float(i == 2)) * r;  // left, right, above, below
            vec2 u = clamp(q.uv + o * px, vec2(0.0), vec2(1.0));
            vec4 e = GS_SCENE(u);
            float zc = gs_viewz(GS_DEPTH(u), p);
            float hc = p.v1.w + zc * q.dy;
            if (cov < 0.5 && gs_tag(e.a) == 3 && abs(zc - q.z) < q.z * 0.05 + 20.0 && hc > -40.0 && hc < 150.0) cov = 0.5 + 0.5 * mv;
            vec3 en = lin ? gs_enc(e.rgb) : e.rgb;
            if (gs_tag(e.a) == 2 && min(en.x, en.y) > 0.45 && en.z - en.x < 0.25) whiteN += 1.0;
        }
        if (cov > 0.0) {
            float n = 0.55 * gss_noise(q.P / 16.0 + vec2(q.t * 1.1, -q.t * 0.7), 512.0) +
                      0.45 * gss_noise(q.P / 8.0 - vec2(q.t * 1.9, q.t * 1.4), 1024.0);
            foam = gs_ss(-0.04, 0.04, cov * (0.85 + GSW_HULL_MOVING * mv) - n) * GSW_HULL;
        }
        // the game's own wake: a whitish pixel with whitish water around it (an isolated sparkle has none); not
        // under the realistic sea (great_sea_sea_ocean.h): the cel sea's own white wave lines look the same
        firm = w0 * gs_ss(1.5, 2.5, whiteN) * (s.s12.w > 0.0 && !(s.s12.z > 0.0 && q.uv.x < 0.5) ? 0.0 : 1.0);
    }
    // the trail: a V behind the stern, broken by world-anchored noise, shorter and thinner as the boat slows
    if (speed > 0.02) {
        vec2 fwd = vec2(sin(yaw), cos(yaw));
        float along = -dot(rel, fwd) - GSW_STERN;    // behind the stern
        float len = GSW_TRAIL_LEN * speed;
        if (along > -GSW_STERN * 0.5 && along < len) {
            float a = max(along, 0.0);
            float side = abs(dot(rel, vec2(fwd.y, -fwd.x)));
            float hw = GSW_BEAM + a * GSW_SPREAD;
            float arm = 1.0 - gs_ss(0.0, 20.0 + a * 0.05, abs(side - hw));       // the two arms of the V
            float mid = (1.0 - gs_ss(0.0, GSW_BEAM, side)) * (1.0 - gs_ss(0.0, len * 0.4, a));  // churn right behind
            float fade = 1.0 - a / len;
            float n = gss_noise(q.P / 16.0 + vec2(0.0, q.t * 0.35), 512.0) * 0.6 + gss_noise(q.P / 8.0, 1024.0) * 0.4;
            float t = max(arm * 0.9, mid) * fade * (0.6 + 0.4 * speed) * nearK;
            foam = max(foam, gs_ss(-0.04, 0.04, t - n * 0.8) * GSW_TRAIL * min(speed * 2.0, 1.0));
        }
    }
    c = mix(c, fc, clamp(max(foam, firm * GSW_FIRM) * k, 0.0, 1.0) * q.open);
    return c;
}
)sea";
}

}  // namespace great_sea
