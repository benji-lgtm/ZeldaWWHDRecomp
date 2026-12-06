// SPDX-License-Identifier: MPL-2.0
// naval_policy.h: the pure rules of the Great Sea overhaul.
#include "mods/naval_policy.h"
#include <algorithm>
#include <cassert>
#include <cstdio>

using namespace mods::sea;

int main() {
    assert(storm_extra(0.007f) > 0.0069f && storm_extra(0.007f) < 0.0071f);  // twice the game's chance in all
    assert(storm_extra(0.f) == 0.f && storm_extra(1.5f) == 0.f);           // nonsense read: nothing added
    // curse: event 0x0A02 without Nayru's Pearl
    assert(!cursed(0x00, 0x00));
    assert(cursed(0x02, 0x00));
    assert(cursed(0x03, 0x06));   // other bits and the other pearls do not matter
    assert(!cursed(0x02, 0x01));  // the Pearl lifts it for good
    assert(!cursed(0x01, 0x00));

    // profiles: off is the game's; cursed composes on improved but never past the clamps
    const Profile off = profile(false, false);
    assert(off.wait == 1.f && off.detect == 1.f && off.pursue == 1.f && off.recover == 1.f);
    const Profile imp = profile(true, false), cur = profile(true, true);
    assert(imp.wait < 1.f && cur.wait < imp.wait && cur.wait >= kMinWait);
    assert(std::fabs(cur.wait - std::max(kMinWait, imp.wait * 0.8f)) < 1e-5f);
    assert(cur.detect > 1.f && cur.detect <= kMaxDetect);
    assert(cur.pursue <= kMaxPursue && cur.recover >= kMinRecover);
    const Profile cursed_only = profile(false, true);  // improved off, curse on: only the curse's share
    assert(cursed_only.wait == 0.8f && cursed_only.detect == 1.3f);

    // countdowns
    assert(freshly_set(0, 40) && !freshly_set(40, 39) && !freshly_set(0, 1));
    assert(scale_wait(100, 0.5f) == 50);
    assert(scale_wait(1, 0.1f) == 1 && scale_wait(0, 0.5f) == 0);
    assert(scale_wait(10, 0.01f) == 1);
    assert(scale_wait(10, 0.01f, 4) == 4);
    assert(scale_wait(3, 0.5f, 6) == 3);  // never longer than it was
    assert(scale_wait(50, 1.2f) == 50);

    // shot spacing
    assert(hold_for_gap(5, 100, 0) == 5);            // nobody fired yet
    assert(hold_for_gap(1, 100, 95, 18) == 13);      // 5 steps since the last shot: leaves at 113
    assert(hold_for_gap(30, 100, 120, 18) == 38);    // a shot reserved at 120: this one leaves at 138, not 130
    assert(hold_for_gap(5, 100, 80, 18) == 5);       // leaves at 105, 25 after
    assert(hold_for_gap(30, 100, 95, 18) == 30);     // already longer than the gap
    assert(hold_for_gap(1, 200, 100, 18) == 1);      // gap passed

    // boat handling
    assert(amplify_turn(100, 200, 1.5f) == 250);
    assert(amplify_turn(200, 100, 1.5f) == 50);
    assert(amplify_turn(100, 100, 1.5f) == 100);           // no turn, nothing added
    assert(amplify_turn(32700, -32736, 1.5f) == -32686);   // across the wrap: +100 becomes +150
    assert(amplify_turn(-32700, 32736, 1.25f) == 32711);   // -100 becomes -125
    assert(clamp_pitch(0x1000) == kCannonPitchMin && clamp_pitch(0x5000) == kCannonPitchMax && clamp_pitch(0x2000) == 0x2000);

    std::puts("naval_policy: ok");
    return 0;
}
