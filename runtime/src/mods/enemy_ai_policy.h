// SPDX-License-Identifier: MPL-2.0
// Smarter enemies (enemy_ai.cpp): pure rules shared by the runtime and enemy_ai_policy_test. No guest memory here.
//
// The mod works from outside each enemy's own state machine, at fpcM_Execute (game_hooks.cpp):
//  - downtime: a timer the enemy's code has just loaded (its value went up since the last step) is scaled once.
//    Only waits are scaled (steps between attacks, getting up, the delay before an attack roll), never an
//    animation's playback, so every swing keeps its wind-up;
//  - hitstun: the stagger an ordinary sword hit loads is scaled, more with each landed hit in a row (the chain);
//    the damage itself is the game's, unchanged. Spin attacks, parries, jump attacks, items and weak points do
//    not load the ordinary stagger, so they keep their full effect.
#pragma once
#include <cmath>
#include <cstdint>

namespace mods::foes {

constexpr uint32_t kStepsPerSecond = 30;

// Consecutive ordinary sword hits. A hit is one landed strike (the enemy's stagger loaded), not a button press:
// the game's own invulnerability after a hit (a few steps) already keeps one swing from counting twice.
struct HitChain {
    uint32_t count = 0;
    uint64_t last = 0;  // step of the last counted hit
};
// count a landed hit at `step`; the chain starts again after `reset_steps` without one. Returns the hit's place (1..)
inline uint32_t chain_hit(HitChain& h, uint64_t step, uint32_t reset_steps) {
    if (h.count && step - h.last > reset_steps) h.count = 0;
    ++h.count;
    h.last = step;
    return h.count;
}

// How much of the (already scaled) stagger the nth hit in a row keeps. Light enemies keep it all.
struct Resistance {
    float keep[4];          // 1st, 2nd, 3rd, 4th-and-later hit
    uint32_t reset_steps;   // quiet steps that end the chain
};
constexpr Resistance kNoResistance{{1.f, 1.f, 1.f, 1.f}, 75};
constexpr Resistance kModerate{{1.f, .8f, .55f, .3f}, 75};
constexpr Resistance kStrong{{1.f, .65f, .3f, 0.f}, 75};
constexpr Resistance kElite{{1.f, .5f, .15f, 0.f}, 90};

inline float keep_for(const Resistance& r, uint32_t nth) { return r.keep[nth == 0 ? 0 : nth > 4 ? 3 : nth - 1]; }

// The stagger the enemy keeps: `loaded` steps (what its code set) times its base factor and the chain's share.
// Never below 1 step: the enemy's own code ends the stagger at 1 (back to its fight), so 1 is "no extra stagger".
inline int16_t scaled_stun(int16_t loaded, float base, float keep) {
    if (loaded <= 1) return loaded;
    const long v = std::lround(float(loaded) * base * keep);
    return int16_t(v < 1 ? 1 : v > loaded ? loaded : v);
}

// A countdown the enemy's code loaded this step: it is higher than it was after the last step (a running
// countdown only goes down). 0 and 1 are left alone (1 is "ends now").
inline bool freshly_set(int16_t before, int16_t now) { return now > before && now > 1; }
// a loaded wait, shortened: at least 1 step, never longer than it was
inline int16_t scale_wait(int16_t v, float mult) {
    if (v <= 1 || mult >= 1.f) return v;
    const long s = std::lround(float(v) * mult);
    return int16_t(s < 1 ? 1 : s);
}

}  // namespace mods::foes
