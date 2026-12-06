// SPDX-License-Identifier: MPL-2.0
// Combat mods (combat.cpp): pure rules shared by the runtime and combat_policy_test. No guest memory here.
//
// Link's procedures are daPy_lk_c::mCurProc ids (HD numbering, read from each procXxx_init's
// commonProcInit(id) call; names from runtime/guest/include/wwhd/functions.h):
//   0x0A SideStep  0x22 BackJump (the dodges)
//   0x41..0x44 CutA/F/R/L (the B combo)        0x45/0x46 CutEA/EB (its finisher, setFinishCutAtParam)
//   0x47 CutExA, 0x4A CutKesa (setExtraCutAtParam)  0x48 CutExB, 0x49 CutExMJ (setExtraFinishCutAtParam)
//   0x4B..0x4F weapon swings (an enemy's weapon)  0x55 CutTurn (spin attack)  0x56/0x57 CutRoll/End
//   0x58 CutTurnCharge  0x59 CutTurnMove (Hurricane Spin)  0x5A CutReverse  0x5B/0x5C JumpCut/Land
//   0x5E BtJumpCut, 0x61 BtRollCut, 0x63 BtVerticalJumpCut (the parries' cuts)  0xD8 dProcLastCombo
// The A prompt during a parry window is dActionStatus 0x1A (play mDoStatus): daPy_lk_c::changeSpecialBattle
// (023E5400) starts a parry only with it. The window itself is the enemy's (fopEn_enemy_c): +0x3C4 its parry kind
// (0 none), +0x3C0 a counter that runs through [+0x3B8, +0x3BC) as the swing comes, +0x3B4 the reach. In play the
// prompt did not show against a Bokoblin whose window was open, so the flurry reads the window too (parry_window).
#pragma once
#include <cmath>
#include <cstdint>

namespace mods::combat {

constexpr uint32_t kProcSideStep = 0x0A, kProcBackJump = 0x22;
constexpr uint8_t kDoParry = 0x1A;

inline bool dodge_proc(uint32_t p) { return p == kProcSideStep || p == kProcBackJump; }
// the locked enemy's parry window is open: an attack is coming (fields above)
inline bool parry_window(uint8_t kind, float counter, float from, float to, float reach, float dist) {
    return kind && counter >= from && counter < to && dist < reach;
}

enum class Strike : uint8_t { kNone, kLight, kMedium, kHeavy };
inline Strike strike(uint32_t p) {
    switch (p) {
        case 0x41: case 0x42: case 0x43: case 0x44:
        case 0x4B: case 0x4C: case 0x4D: case 0x4E: case 0x4F: case 0x57: return Strike::kLight;
        case 0x47: case 0x4A: case 0x56: case 0x5A: return Strike::kMedium;
        case 0x45: case 0x46: case 0x48: case 0x49: case 0x55: case 0x59: case 0x5B: case 0x5C:
        case 0x5E: case 0x61: case 0x63: case 0xD8: return Strike::kHeavy;
        default: return Strike::kNone;
    }
}
inline bool attack_proc(uint32_t p) { return strike(p) != Strike::kNone || p == 0x58; }

// ---- flurry rush ----
constexpr uint32_t kParryGrace = 8;      // steps: the parry prompt was up this recently when the dodge began
constexpr uint32_t kFlurrySteps = 75;    // 2.5 s at 30 steps a second
constexpr uint32_t kFlurryHits = 6;
constexpr uint32_t kWorldEvery = 3;      // the world steps once in 3 (a third of its speed)

struct Flurry {
    uint32_t prev_proc = 0;
    uint64_t parry_step = 0;     // last step the parry prompt showed (0: never)
    uint64_t until = 0;          // flurry runs while step < until
    uint32_t hits = 0;
    uint64_t cooldown_until = 0;  // no new flurry right after one
};
// One logic step, after Link's execute: is a new flurry started at `step`? `incoming`: the parry prompt or the
// locked enemy's parry window; `locked`: the enemy lock-on holds.
inline bool flurry_step(Flurry& f, uint64_t step, uint32_t proc, bool incoming, bool locked, bool blocked) {
    if (blocked) { f.until = 0; f.prev_proc = proc; return false; }
    if (incoming && locked) f.parry_step = step;
    const bool dodge_began = dodge_proc(proc) && !dodge_proc(f.prev_proc);
    f.prev_proc = proc;
    if (step < f.until || step < f.cooldown_until || !dodge_began || !locked || !f.parry_step) return false;
    if (step - f.parry_step > kParryGrace) return false;
    f.until = step + kFlurrySteps;
    f.cooldown_until = f.until + 30;
    f.hits = 0;
    f.parry_step = 0;
    return true;
}
inline bool flurry_active(const Flurry& f, uint64_t step) { return step < f.until; }
inline void flurry_hit(Flurry& f, uint64_t step) {
    if (step < f.until && ++f.hits >= kFlurryHits) f.until = step + 1;  // the last hit still lands this step
}
// the world (enemies) runs this step during a flurry: once in kWorldEvery
inline bool world_runs(uint64_t step, uint64_t started) { return (step - started) % kWorldEvery == 0; }

// ---- hit-stop ----
// freeze steps for a sword hit; strength scales them (0 off .. 2), at most 8 steps
inline uint32_t hit_stop_steps(Strike s, float strength) {
    const float base = s == Strike::kHeavy ? 5.f : s == Strike::kMedium ? 3.f : s == Strike::kLight ? 2.f : 0.f;
    if (!(strength > 0)) return 0;
    const float n = std::round(base * (strength > 2.f ? 2.f : strength));
    return n < 1 ? (base > 0 ? 1 : 0) : n > 8 ? 8 : uint32_t(n);
}
// the game's camera shock strength (dVibration_c::StartShock pattern 1..8) for a hit; 0 none
inline int shake_power(Strike s, float strength) {
    if (s != Strike::kHeavy || !(strength > 0)) return 0;
    const int p = int(std::lround(3 * (strength > 2.f ? 2.f : strength)));
    return p < 1 ? 1 : p > 6 ? 6 : p;
}
inline float clamp_strength(float v) { return std::isfinite(v) ? (v < 0 ? 0 : v > 2 ? 2 : v) : 1.f; }

// ---- enemy weapon durability ----
// factor 0 = never wears; else 1..10. One wear tick (a flame step) in `factor` counts, so it lasts `factor` times as long.
inline float clamp_durability(float v) { return std::isfinite(v) ? (v < 0.5f ? 0 : v < 1 ? 1 : v > 10 ? 10 : std::round(v)) : 3.f; }
struct Wear { uint32_t owed = 0; };  // ticks since the last one that counted
inline bool wear_counts(Wear& w, float factor) {
    if (factor <= 0) return false;
    if (++w.owed >= uint32_t(factor)) { w.owed = 0; return true; }
    return false;
}

// ---- shield parry (replaces the game's A-button parry) ----
// Link guards (daPy_lk_c::checkPlayerGuard 02443728) in proc 0x0C/0x0D (procCrouchDefense, its slip) or, locked on,
// with the guard pose (+0x5888 22 or 27); 0x6D (GuardSlip) is a blow taken on the shield. A guard raised while an enemy's blow is at most
// kParryLead counter units (about a step each) from landing deflects it: Link goes into the game's own parry move
// for that enemy (jump, roll or vertical jump, by its parry kind), and the enemy's blow stays harmless kParryDisarm.
// A guard raised earlier in that enemy's swing (its window open, the blow not yet near) spends the swing: no parry
// until it is over, so raising the guard on a rhythm does not work.
// Raising the guard kMashPresses times within kMashSteps without a parry breaks it for kGuardBreakSteps.
inline bool guard_raised(uint32_t proc, uint16_t pose) { return proc == 0x0C || proc == 0x0D || pose == 22 || pose == 27; }
constexpr float kParryLead = 6.f;            // 0.2 s
constexpr uint32_t kParryDisarm = 30;        // 1 s
constexpr uint32_t kMashPresses = 3, kMashSteps = 30, kGuardBreakSteps = 45;
// the blow lands within kParryLead: the window is open and its end is near (the hit comes about at `to`)
inline bool parry_timing(uint8_t kind, float counter, float from, float to, float reach, float dist) {
    return parry_window(kind, counter, from, to + 1.f, reach, dist) && to - counter <= kParryLead;
}
// the enemy is winding up its swing but the blow is not yet within kParryLead: a guard now is too early
inline bool parry_early(uint8_t kind, float counter, float from, float to, float reach, float dist) {
    return parry_window(kind, counter, from, to + 1.f, reach, dist) && to - counter > kParryLead;
}
struct GuardMash { uint64_t older = 0, newer = 0; };  // the two guards before this one (steps; 0 none)
// a guard raised without a parry at `step`: true when it is the third within kMashSteps (the guard breaks)
inline bool guard_mashed(GuardMash& m, uint64_t step) {
    static_assert(kMashPresses == 3, "two kept presses");
    const bool mashed = m.older && step - m.older <= kMashSteps;
    m = mashed ? GuardMash{} : GuardMash{m.newer, step};
    return mashed;
}

// ---- stolen weapons break ----
// Link's swings with an enemy weapon (procs 0x4B..0x4F, 0x5A) that hit wear it: a Boko stick lasts 8 hits, the others 15.
// It breaks once the swing is over. `kind` is daBoko's params & 0xF.
// Seen in play: kind 1 the machete (Dragon Roost Cavern); kind 0 is taken as the Boko stick.
// shortcut: kind 0 = stick not confirmed by sight, check it when a stick is stolen in a test.
inline bool weapon_swing(uint32_t p) { return (p >= 0x4B && p <= 0x4F) || p == 0x5A; }
inline uint32_t weapon_hits(uint8_t kind) { return kind == 0 ? 8 : 15; }

// ---- the Deku Leaf aims bombs ----
// Link's Deku Leaf swing is proc 0x92 (procFanSwing). A bomb the gust catches keeps a wind vector (daBomb +0xB0C,
// set_wind_vec) that carries it; aim_gust turns it toward an enemy ahead of the push, at kGustSpeed or more.
constexpr uint32_t kProcFanSwing = 0x92, kGustSteps = 30;  // a bomb's push this soon after the swing is the gust's
constexpr float kGustReach = 1500.f, kGustCone = 0.5f, kGustSpeed = 30.f;  // cos 60 degrees
constexpr float kGustSafe = 250.f;  // never at an enemy this close to Link: the blast would catch him too
// true (and the push turned toward the enemy at ex, ez) when the enemy is within kGustReach and the cone (cos of the
// angle) of the push; cone 0: anywhere ahead
inline bool aim_gust(float& wx, float& wz, float bx, float bz, float ex, float ez, float cone = kGustCone) {
    const float dx = ex - bx, dz = ez - bz, d = std::sqrt(dx * dx + dz * dz), w = std::sqrt(wx * wx + wz * wz);
    if (!(w > 0.5f) || !(d > 1.f) || d > kGustReach || dx * wx + dz * wz < cone * d * w) return false;
    const float v = w > kGustSpeed ? w : kGustSpeed;
    wx = dx / d * v;
    wz = dz / d * v;
    return true;
}

// ---- grapple pull ----
constexpr float kPullSpeed = 45.f;   // units a step
constexpr float kPullStop = 90.f;    // stop this far from Link
constexpr uint32_t kStunSteps = 40;  // after arrival
constexpr float kGrabRadius = 90.f;   // the hook this close (xz) to the locked enemy catches it
constexpr float kHookOut = 120.f;     // ...and this far from Link: thrown, not spinning over his head
// flying enemies the hook pulls into Link's jump cut: Keese, Kargaroc, Peahat
inline bool flying(uint16_t name) { return name == 0x0D7 || name == 0x0B5 || name == 0x0D1; }
// small and medium enemies the hook pulls (process names): Bokoblin, Miniblin, ChuChu, rat, Wizzrobe, Poe and the
// flying ones. Moblins, Darknuts, Stalfos, Armos and the bosses stay put.
inline bool pullable(uint16_t name) {
    switch (name) {
        case 0x0BD: case 0x0F7: case 0x0CE: case 0x0C6: case 0x0D0: case 0x0D4: return true;
        default: return flying(name);
    }
}
inline bool hook_catches(float hx, float hy, float hz, float ex, float ey, float ez, float lx, float lz) {
    const float dx = hx - ex, dz = hz - ez, ox = hx - lx, oz = hz - lz;
    return dx * dx + dz * dz < kGrabRadius * kGrabRadius && std::fabs(hy - ey) < 200.f &&
           ox * ox + oz * oz > kHookOut * kHookOut;
}
// one step of the pull: the new (x, z) toward Link; true when it arrived
inline bool pull_step(float& x, float& z, float lx, float lz) {
    const float dx = lx - x, dz = lz - z, d = std::sqrt(dx * dx + dz * dz);
    if (!(d > kPullStop)) return true;
    const float move = d - kPullStop < kPullSpeed ? d - kPullStop : kPullSpeed;
    x += dx / d * move;
    z += dz / d * move;
    return d - move <= kPullStop + 0.01f;
}

}  // namespace mods::combat
