// SPDX-License-Identifier: MPL-2.0
// Smarter enemies' rules (runtime/src/mods/enemy_ai_policy.h).
#include "mods/enemy_ai_policy.h"
#include <cassert>
#include <cstdio>

using namespace mods::foes;

int main() {
    // the chain counts landed hits and starts again after a quiet spell
    HitChain h;
    assert(chain_hit(h, 100, 75) == 1);
    assert(chain_hit(h, 110, 75) == 2);
    assert(chain_hit(h, 185, 75) == 3);  // 75 steps after the last: still the same chain
    assert(chain_hit(h, 261, 75) == 1);  // 76 steps: a new one
    // a Darknut's ordinary stagger (10 steps, base 0.5): 5, 3, 2 (rounded), then nothing extra (1: ends now)
    assert(scaled_stun(10, .5f, keep_for(kStrong, 1)) == 5);
    assert(scaled_stun(10, .5f, keep_for(kStrong, 2)) == 3);
    assert(scaled_stun(10, .5f, keep_for(kStrong, 3)) == 2);
    assert(scaled_stun(10, .5f, keep_for(kStrong, 4)) == 1);
    assert(scaled_stun(10, .5f, keep_for(kStrong, 9)) == 1);
    // never longer than loaded, never below the "ends now" step, 0/1 untouched
    assert(scaled_stun(10, 2.f, 1.f) == 10);
    assert(scaled_stun(1, .5f, 1.f) == 1 && scaled_stun(0, .5f, 1.f) == 0);
    // light enemies keep their stagger whatever the chain
    assert(keep_for(kNoResistance, 7) == 1.f);
    // a wait the code just loaded: up from before (a countdown only goes down)
    assert(freshly_set(0, 30) && freshly_set(5, 30));
    assert(!freshly_set(30, 29) && !freshly_set(0, 0) && !freshly_set(0, 1));
    assert(scale_wait(30, .6f) == 18 && scale_wait(40, .6f) == 24 && scale_wait(2, .1f) == 1);
    assert(scale_wait(30, 1.f) == 30 && scale_wait(1, .5f) == 1);
    std::puts("enemy_ai_policy ok");
    return 0;
}
