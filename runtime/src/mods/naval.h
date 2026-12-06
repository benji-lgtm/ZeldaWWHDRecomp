// SPDX-License-Identifier: MPL-2.0
// Great Sea overhaul (naval.cpp; rules in naval_policy.h): livelier naval enemies (warships, platform
// cannons, Gyorgs, Seahats, Octoroks) with fair shot spacing, and a harsher profile during the cursed endless
// night (event 0x0A02 until Nayru's Pearl). One switch in the mod manager ("naval-foes").
// Off, the game's own code runs unchanged: the seams return at once and the tuning blocks hold the game's values.
#pragma once
#include <cstdint>

struct Cpu;

namespace mods {
bool naval_foes();
void set_naval_foes(bool on);
// Boat handling (its own switch, "boat-handling"): the cannon aims 1.5x and the boat turns 1.25x as fast as the
// game's own step, with its limits and easing
bool boat_handling();
void set_boat_handling(bool on);
// Cursed storms (its own switch, "cursed-storms"): more of the game's own lightning while the curse lasts, on the sea
bool cursed_storms();
void set_cursed_storms(bool on);
bool naval_cursed();  // the cursed endless night is on now (the game's rule, or the dev override); any thread

// fpcM_Execute's hook (game_hooks.cpp), game thread, around every process's execute
void naval_before(Cpu* c, uint32_t proc, bool is_link);
void naval_after(uint32_t proc, bool is_link);
void naval_reset();  // save-state load: forget every actor
}  // namespace mods
