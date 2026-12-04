// SPDX-License-Identifier: MPL-2.0
// Combat mods (combat.cpp; rules in combat_policy.h), each its own switch in the mod manager (manager.cpp):
//   flurry-rush        a dodge (sidehop, backflip) under the parry prompt slows the enemies for a moment
//   hit-stop           a short freeze on sword hits, a camera shock on the strong ones
//   weapon-durability  a burning enemy weapon burns longer (the game's weapons never break; the flame is what runs out)
//   grapple-pull       the Grappling Hook pulls a small enemy to Link, stunned for a moment
//   shield-parry       the game's A-button parry is gone: the shield raised just before a blow deflects it
//   weapon-breaking    enemy weapons Link swings break after some hits
// Off, the game's own code runs unchanged: the seams below return at once.
#pragma once
#include <cstdint>

struct Cpu;
namespace input { struct PadState; }

namespace mods {
bool flurry_rush();
void set_flurry_rush(bool on);
bool hit_stop();
void set_hit_stop(bool on);
float hit_stop_strength();  // 0..2, 1 default (freeze length and shake)
void set_hit_stop_strength(float v);
bool weapon_durability();
void set_weapon_durability(bool on);
float weapon_durability_factor();  // 1..10 times as long; 0 until doused (default 3)
void set_weapon_durability_factor(float v);
bool grapple_pull();
void set_grapple_pull(bool on);
bool shield_parry();
void set_shield_parry(bool on);
bool weapon_breaking();
void set_weapon_breaking(bool on);
bool leaf_bombs();
void set_leaf_bombs(bool on);
void combat_filter_pad(input::PadState& s);  // a broken guard: the guard button does nothing for a moment

// fpcM_Execute's hook (game_hooks.cpp), game thread, logic passes
bool combat_hold(Cpu* c, uint32_t proc, bool is_link);  // true: this process waits this step (r3 set by caller)
void combat_before(uint32_t proc, bool is_link);
bool combat_after(Cpu* c, uint32_t proc, bool is_link);  // true: run Link's execute once more this step
// cCcS::Set (game_hooks.cpp): the colliders an enemy registers in its execute, for the steps it waits
uint32_t combat_collider_set(Cpu* c);  // a collider it took out of the attack list (0 none): restore after the Set
void combat_collider_restore(uint32_t obj);
void combat_reset();  // save-state load: forget every actor
}  // namespace mods
