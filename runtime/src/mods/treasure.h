// SPDX-License-Identifier: MPL-2.0
// Treasure overhaul (docs/treasure-overhaul.md): a few vanilla chests give a better reward (rewards.h). Built-in mod
// "treasure-overhaul" (Gameplay). Off in randomized games, where the randomizer owns every location.
//
// daTbox_Create (024B6268) is replaced: before the game's create runs, a chest of the registry gets its new item in its
// home angle z's high byte, which is where the game's chest reads it. A clue (rewards::Entry::clue) is shown in the
// item's get message while Link is in that chest's stage; needs the letter service (the Story system), else the chest
// gives its item with the game's own message.
//
// TR-09: Zunari's message choice (022D94B8) is replaced too: while Link, on Windfall, has the 200 wallet, his talk
// starts with the wallet hint (rewards::kWalletHint), once per visit; needs the letter service as well.
#pragma once
#include <cstdint>

struct Cpu;

namespace treasure {

bool enabled();
void set_enabled(bool on);
// after the game code is set up (guest_mods.cpp), with the hook replacement of the other built-in mods
void install(void (*original)(Cpu*, uint32_t), void (*replace)(uint32_t addr, void (*fn)(Cpu*)));
bool installed();
void service(Cpu* c);  // game thread, each step (interp.cpp): ends the clue once Link leaves its stage

}  // namespace treasure
