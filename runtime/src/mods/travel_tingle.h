// SPDX-License-Identifier: MPL-2.0
// Travel and Tingle overhaul (docs/travel-tingle.md): the Swift Sail gift, free Triforce Chart
// deciphering, Tingle's shop at Tingle Tower and Tingle's Compass. Each has its own switch
// (Mods > Gameplay); tunables in travel_tingle_config.h, rules in travel_tingle_rules.h.
#pragma once
#include <cstdint>

struct Cpu;

namespace travel_tingle {

bool swift_sail_gift();
void set_swift_sail_gift(bool on);
bool free_decipher();
void set_free_decipher(bool on);
bool tingle_shop();
void set_tingle_shop(bool on);
bool tingle_compass();  // the ping (the Compass itself is bought in the shop or won at the auction)
void set_tingle_compass(bool on);

// The current save file's upgrades (travel_tingle_rules.h Upgrade bits), from its story record; 0 without a save.
uint8_t owned();

void grant(uint8_t bits);  // the current save file gets these upgrades (kept when the game saves)

// story_store.cpp: cking.sav was read (its story block's areas, null: none) / is being written (the areas to keep)
void loaded(const uint8_t* payload);
void written(uint8_t* areas);
// The save file played now (0..2, -1: none). True when this leaves a file (back on the title screen): what
// was bought there and not saved is let go, as the Rupees paid for it are.
bool file_played(int file);
// interp.cpp, once per logic step
void service(Cpu* c);

// The Compass ping's opacity for this frame (0: none), already flashing; any thread (the renderers).
float compass_ping_alpha();

}  // namespace travel_tingle
