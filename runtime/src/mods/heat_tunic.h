// SPDX-License-Identifier: MPL-2.0
// Built-in mod "Heat tunic", as in Ocarina of Time: Dragon Roost Cavern, Gohma's room and the inside of Fire
// Mountain are too hot for Link's green tunic. Without the red tunic, a few seconds after he comes in he
// catches fire (the game's own flame on Link, as a fire hit gives him) and loses a quarter heart each second
// until he leaves or falls. A Rito on Dragon Roost Island gives the tunic: the first talk with one in the
// Rito Aerie or at the cavern's path ends with it. Owned, Link wears it (his tunic and hat red, by
// link_appearance's colours) in the hot places and never burns. Kept in the save's story-mod record
// (story_mail_book.h kRecordHeatTunic), saved when the game saves. Pure part here (heat_tunic_test); the
// switch and the game thread's service in heat_tunic.cpp.
#pragma once
#include <cstdint>
#include <cstring>

#include "story_mail_book.h"

namespace heat_tunic {

// the stages (dStage names) that burn, and those where a Rito's talk gives the tunic
inline bool hot_stage(const char* stage) {
    return !strcmp(stage, "M_NewD2") || !strcmp(stage, "M_DragB") || !strcmp(stage, "MiniKaz");
}
inline bool giver_stage(const char* stage) { return !strcmp(stage, "Atorizk") || !strcmp(stage, "Adanmae"); }

inline constexpr uint32_t kRed = 0xE52B36;  // link_appearance's "Red" tunic preset

// pacing in 30 Hz logic steps while Link is in play (events, menus and fades pause it)
inline constexpr int kGrace = 90;  // 3 s before he catches fire
inline constexpr int kEvery = 30;  // then a quarter heart each second

struct Burn {
    int steps = 0;  // steps in play in a hot place without the tunic
};
struct Step {
    bool warn = false;     // just came in: say it is too hot
    bool burning = false;  // Link is on fire (keep the flame lit)
    bool hurt = false;     // take a quarter heart now
};
// one logic step
inline Step step(Burn& b, bool hot, bool owned, bool in_play) {
    Step s;
    if (!hot || owned) return b = {}, s;
    if (!in_play) return s;  // paused, kept
    b.steps++;
    s.warn = b.steps == 1;
    s.burning = b.steps >= kGrace;
    s.hurt = b.steps > kGrace && (b.steps - kGrace) % kEvery == 0;
    return s;
}

// a talk on a giver stage has just ended (talking: the event's talk partner is set)
struct Giver {
    bool talked = false;
};
inline bool talk_ended(Giver& g, bool giver, bool talking) {
    const bool ended = g.talked && !talking;
    g.talked = giver && talking;
    return ended;
}

// the record: key 0, value 1 owned
inline bool owned(const story_mail::Book& b) { return b.get(story_mail::kRecordHeatTunic, 0) == 1; }
inline bool give(story_mail::Book& b) { return b.usable() && b.set(story_mail::kRecordHeatTunic, 0, 1); }

}  // namespace heat_tunic

struct Cpu;
namespace heat_tunic {
// the switch (manager.cpp "heat-tunic"; WWHD_MOD_HEAT_TUNIC=1); the story record is made at start-up only
// (guest_mods.cpp init)
bool enabled();
void set_enabled(bool on);
// once per full logic step (interp.cpp, game thread, after the game's execute)
void service(Cpu* c);
}  // namespace heat_tunic
