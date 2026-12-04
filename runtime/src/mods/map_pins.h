// SPDX-License-Identifier: MPL-2.0
// Built-in mod "Map pins": the player pins sea squares on the Game progress page's map (game_progress_page.h, A),
// optionally for one of the square's missing things (ZL), and the game's Sea Chart shows each pin as the game's
// white story ring on the square (story_chart.h publish_world_markers; the game's own marks first). A pin for a
// thing goes once the thing is found. Up to kMax pins per save file, kept in the save's story-mod record
// (story_mail_book.h kRecordMapPin), saved when the game saves. Pure part here (map_pins_test); the switch and the
// game thread's service in map_pins.cpp.
#pragma once
#include <cstdint>
#include <vector>

#include "game_progress_places.h"
#include "story_mail_book.h"

namespace map_pins {

inline constexpr unsigned kMax = 8;
struct Pin {
    int square = 0;   // 1..49 (row A..G * 7 + column 1..7)
    int place = -1;   // the thing it is for (gp_places index), -1 none
    bool operator==(const Pin&) const = default;
};

inline std::vector<Pin> read(const story_mail::Book& b) {
    std::vector<Pin> out;
    for (uint16_t slot = 0; slot < kMax; slot++) {
        const uint8_t v = b.get(story_mail::kRecordMapPin, slot);
        const int square = v & 0x3F;
        if (square < 1 || square > 49) continue;
        const int tied = (v >> 7) << 8 | b.get(story_mail::kRecordMapPin, uint16_t(0x100 | slot));
        out.push_back({square, tied >= 1 && tied <= int(GP_PLACES) ? tied - 1 : -1});
    }
    return out;
}

// all or nothing: false (the book unchanged) when it is not ours or has no room
inline bool write(story_mail::Book& b, const std::vector<Pin>& pins) {
    if (!b.usable() || pins.size() > kMax) return false;
    unsigned have = 0;
    for (uint16_t slot = 0; slot < kMax; slot++)
        have += b.has(story_mail::kRecordMapPin, slot) + b.has(story_mail::kRecordMapPin, uint16_t(0x100 | slot));
    unsigned need = 0;
    for (const Pin& p : pins) need += 1 + (p.place >= 0);
    if (need > b.free_records() + have) return false;
    for (uint16_t slot = 0; slot < kMax; slot++) {
        b.erase(story_mail::kRecordMapPin, slot);
        b.erase(story_mail::kRecordMapPin, uint16_t(0x100 | slot));
    }
    for (uint16_t slot = 0; slot < pins.size(); slot++) {
        const Pin& p = pins[slot];
        const int tied = p.place >= 0 ? p.place + 1 : 0;
        b.set(story_mail::kRecordMapPin, slot, uint8_t(p.square | (tied >> 8) << 7));
        if (tied) b.set(story_mail::kRecordMapPin, uint16_t(0x100 | slot), uint8_t(tied));
    }
    return true;
}

// the square's centre on the Great Sea (story_chart.h: 100000 units a square, D4's centre at 0, x east, z south)
inline void centre(int square, float& x, float& z) {
    x = float((square - 1) % 7 - 3) * 100000.0f;
    z = float((square - 1) / 7 - 3) * 100000.0f;
}

// the pins without those whose thing is found (state: gp_place_states)
inline std::vector<Pin> without_found(const std::vector<Pin>& pins, const unsigned char* state) {
    std::vector<Pin> out;
    for (const Pin& p : pins)
        if (p.place < 0 || p.place >= int(GP_PLACES) || state[p.place] == GP_MISSING) out.push_back(p);
    return out;
}

}  // namespace map_pins

struct Cpu;
namespace map_pins {
// the switch (manager.cpp "map-pins"; WWHD_MOD_MAP_PINS=1); the sea chart hooks are installed at start-up only
// (guest_mods.cpp init: on then, story_chart::note_import)
bool enabled();
void set_enabled(bool on);
// pins can be placed: on, the story record and the sea chart hooks are there (game thread)
bool ready();
// the pins of the save in play; keep() writes them (false: not kept) and shows them (game thread)
std::vector<Pin> current();
bool keep(const std::vector<Pin>& pins);
// once per full logic step (interp.cpp, game thread): drops pins whose thing is found, publishes the rest
void service(Cpu* c);
}  // namespace map_pins
