// SPDX-License-Identifier: MPL-2.0
// Great Sea overhaul (naval.cpp): pure rules shared by the runtime and naval_policy_test. No guest memory.
//
// Like the enemy AI mod (enemy_ai.cpp), it works from outside each naval enemy's own state machine: a countdown
// the enemy's own code has just loaded is scaled once (only waits: never a wind-up or telegraph), a few constants
// in the game's tuning blocks change while the switch is on, and a shot about to leave is held back when another
// shooter fired a moment ago. Health and damage are never touched.
#pragma once
#include <cmath>
#include <cstdint>

namespace mods::sea {

constexpr uint32_t kStepsPerSecond = 30;

// ---- the cursed endless night ----
// The game's own rule (dKy_checkEventNightStop 02556BC0): event 0x0A02 is set and Nayru's Pearl is not held.
// Both live in the save, so the state survives save and load and ends for good with the Pearl.
constexpr uint32_t kEndlessNightByte = 0x0A, kEndlessNightMask = 0x02;  // event 0x0A02
constexpr uint8_t kNayruPearlMask = 0x01;                                // dSv_player_collect_c mSymbol bit 0
inline bool cursed(uint8_t event_byte_0a, uint8_t symbols) {
    return (event_byte_0a & kEndlessNightMask) && !(symbols & kNayruPearlMask);
}

// ---- tuning ----
// One profile per state. Multipliers apply to the game's own value; the cursed profile is composed on top of the
// improved one, and every result is clamped so the two never stack into extremes.
struct Profile {
    float wait;      // idle waits and attack cooldowns (1 = the game's)
    float detect;    // detection and engagement ranges
    float pursue;    // how long a chase lasts before it gives up
    float recover;   // recovery after a miss or a hit (getting back into the fight)
};
constexpr Profile kImproved{0.65f, 1.0f, 1.0f, 0.7f};
constexpr Profile kCursedExtra{0.8f, 1.3f, 1.35f, 0.85f};  // brief: ~20% shorter cooldowns, ~30% more range
// limits on the final multipliers (against the game's own values)
constexpr float kMinWait = 0.45f, kMaxDetect = 1.4f, kMaxPursue = 1.5f, kMinRecover = 0.5f;

inline float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
inline Profile profile(bool improved, bool cursed_on) {
    Profile p = improved ? kImproved : Profile{1, 1, 1, 1};
    if (cursed_on) {
        p.wait *= kCursedExtra.wait;
        p.detect *= kCursedExtra.detect;
        p.pursue *= kCursedExtra.pursue;
        p.recover *= kCursedExtra.recover;
    }
    p.wait = clampf(p.wait, kMinWait, 1.f);
    p.detect = clampf(p.detect, 1.f, kMaxDetect);
    p.pursue = clampf(p.pursue, 1.f, kMaxPursue);
    p.recover = clampf(p.recover, kMinRecover, 1.f);
    return p;
}

// ---- countdowns ----
// a countdown the enemy's code loaded this step: higher than after its last step (a running one only goes down).
// 0 and 1 are left alone (1 is "ends now").
inline bool freshly_set(int32_t before, int32_t now) { return now > before && now > 1; }
// a loaded wait, shortened: at least `floor` steps (and 1), never longer than it was
inline int32_t scale_wait(int32_t v, float mult, int32_t floor = 1) {
    if (v <= 1 || mult >= 1.f) return v;
    int32_t s = int32_t(std::lround(float(v) * mult));
    if (s < floor) s = floor;
    if (s < 1) s = 1;
    return s > v ? v : s;
}

// ---- fairness: shot spacing ----
// No two naval shots (cannon ships, platform cannons, Octorok rocks) leave within `gap` steps of each other, so
// a salvo is always a sequence Link can steer through, never one overlapping wall. `last_shot` is the step of the
// latest shot, fired or reserved (it may lie ahead). A countdown with `timer` steps left (its shot leaves then) is
// lengthened to the first step at least `gap` after it.
constexpr uint32_t kShotGap = 18;  // 0.6 s
inline int32_t hold_for_gap(int32_t timer, uint64_t step, uint64_t last_shot, uint32_t gap = kShotGap) {
    if (last_shot == 0) return timer;
    const int64_t need = int64_t(last_shot + gap) - int64_t(step);
    return int64_t(timer) >= need ? timer : int32_t(need);
}

// ---- boat handling: a share more of the turn the boat's own step just made ----
// The cannon's aim (free or locked on) and the boat's steering keep the game's own rates, limits, easing and stick
// response; the turn each step made is scaled by `factor`. Angles are s16 (65536 a full turn), so the step is the
// wrapped difference.
constexpr float kCannonAimFactor = 1.5f, kSteerFactor = 1.25f;

// The cursed storm (its own switch): the game's own far and near lightning come this many times as often while the
// curse lasts, out on the sea (the game's chances per step, 0.007 far and 0.005 near, are read, not changed)
constexpr float kStormLightning = 2.0f;
constexpr float storm_extra(float game_chance) { return game_chance > 0.f && game_chance < 1.f ? game_chance * (kStormLightning - 1.f) : 0.f; }
inline int16_t amplify_turn(int16_t before, int16_t after, float factor) {
    const int32_t step = int16_t(uint16_t(after) - uint16_t(before));
    return int16_t(uint16_t(int32_t(after) + int32_t(std::lround(float(step) * (factor - 1.f)))));
}
// the cannon's pitch stays inside the game's own limits (procCannon: 0x1556..0x4000)
constexpr int16_t kCannonPitchMin = 0x1556, kCannonPitchMax = 0x4000;
inline int16_t clamp_pitch(int16_t v) { return v < kCannonPitchMin ? kCannonPitchMin : v > kCannonPitchMax ? kCannonPitchMax : v; }

}  // namespace mods::sea
