// SPDX-License-Identifier: MPL-2.0
// Great Sea Renderer: wind in the grass, flowers and small trees (Great Sea mode only).
//
// The game sways its plants (dGrass_packet_c, dFlower_packet_c, dTree_packet_c: interp_fx.cpp) through 8 shared
// animation slots per kind, each a sine of the game timer with a fixed amplitude; every plant is given one of them
// at random. Grass and flowers tilt one way whatever the wind (the slots' yaw stays 0), and the game's wind (the
// direction the Wind Waker sets, g_env_light +0x9FC, and its power, +0xA18) only scales the grass on some stages.
//
// Great Sea, after the game's calc on each logic step (so the interpolated frames blend these values):
//   - each plant on a shared slot gets the slot of its position along the wind (8 bands of kBand units), and
//     slot j carries a gust that travels downwind across the bands: waves of wind rolling through a field;
//     (dGrass / dFlower slots: +2 yaw, +4 tilt; dTree: +4 tilt, +6 yaw)
//   - grass and flowers lean downwind (the slots' yaw from the wind direction), more in stronger wind, and bend
//     further as a gust passes; the game's own flutter stays on top;
//   - small trees: their tops tilt downwind (the game points each slot a different way) and further in a gust.
// Only the drawn angles and which shared slot a plant draws with change; hit, cut and walked-through plants
// (their own slots, 8 and up) are the game's. WWHD_GREAT_SEA_WIND=0..2 (default 1; 0: the game's sway).
#pragma once
#include <cmath>
#include <cstdint>

namespace great_sea_wind {

constexpr int kSlots = 8;
constexpr float kBand = 160.0f;      // units of ground per slot (a gust wave is 8 of them long)
constexpr float kGustSteps = 70.0f;  // logic steps for a gust to cross one wave

// the shared slot of a plant at (x, z), the wind blowing along (dx, dz) (unit length)
inline int slot_of(float x, float z, float dx, float dz) {
    const float d = (x * dx + z * dz) / kBand;
    const int j = int(std::floor(d)) % kSlots;
    return j < 0 ? j + kSlots : j;
}

// the gust on slot j at game time t (logic steps): 0..1, a short peak that moves to higher j (downwind) as t
// grows, under a slow swell so gusts come and go
inline float gust(int j, uint32_t t) {
    const float tf = float(t % 72000u);
    const float phase = float(j) / kSlots - tf / kGustSteps;
    const float s = 0.5f + 0.5f * std::sin(6.2831853f * phase);
    const float peak = s * s * s * s;
    const float swell = 0.6f + 0.4f * std::sin(6.2831853f * tf / 640.0f);
    return peak * swell;
}

// the yaw (s16 angle, 0x10000 = a turn) of the wind's direction: the game's angle Y convention, atan2(x, z)
inline int16_t yaw(float dx, float dz) { return int16_t(std::lround(std::atan2(dx, dz) * (32768.0f / 3.14159265f))); }

// grass and flowers: the slot's tilt from the game's (g0, its flutter) at wind power p (0..1), gust g, strength k
inline int16_t lean(int16_t g0, float p, float g, float k, float scale) {
    const float base = float(g0) * (1.0f - 0.4f * std::fmin(k, 1.0f));
    const float wind = k * p * scale * (500.0f + 3000.0f * g);
    const float v = std::fmax(-7000.0f, std::fmin(7500.0f, base + wind));
    return int16_t(std::lround(v));
}

// trees: the game's small top tilt (0..200), larger as a gust passes
inline int16_t rustle(int16_t g0, float p, float g, float k) {
    const float v = float(g0) * (1.0f + k * (0.5f + p) * 3.0f * g);
    return int16_t(std::lround(std::fmax(-3000.0f, std::fmin(3000.0f, v))));
}

}  // namespace great_sea_wind
