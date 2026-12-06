// SPDX-License-Identifier: MPL-2.0
// Smarter enemies (enemy_ai.cpp; rules in enemy_ai_policy.h): less standing around, shorter stagger from ordinary
// sword hits, and no endless stunlock on the stronger enemies. One switch in the mod manager ("enemy-ai").
// Off, the game's own code runs unchanged: the seams return at once.
#pragma once
#include <cstdint>

struct Cpu;

namespace mods {
bool enemy_ai();
void set_enemy_ai(bool on);

// fpcM_Execute's hook (game_hooks.cpp), game thread, around every process's execute
void enemy_ai_before(Cpu* c, uint32_t proc, bool is_link);
void enemy_ai_after(uint32_t proc, bool is_link);
void enemy_ai_reset();  // save-state load: forget every actor
}  // namespace mods
