// SPDX-License-Identifier: MPL-2.0
// Built-in mod "Heat tunic", as in Ocarina of Time: Dragon Roost Cavern, Gohma's room and the inside of Fire
// Mountain are too hot for Link's green clothes. Not wearing the red Heat Tunic, a few seconds after he
// comes in he catches fire (the game's own flame on Link, as a fire hit gives him) and loses a quarter heart
// each second until he leaves or falls.
//
// The Rito chieftain gives the tunic: while Link has none, his talk in the Rito Aerie starts with a box of
// our own (take this tunic, without it you'll burn up in the cavern) before his own lines, and Link gets
// it when the talk ends. Three outfits are items (story_items.h, never on the Delivery Bag's pages) with a row of
// their own on the Items page (heat_outfit_row.h): the Hero's Clothes, the Heat Tunic and the Pajamas (his Outset
// Island clothes). A on one puts it on: the
// Heat Tunic is the hero's clothes in red (link_appearance's colours), the Pajamas are the game's own
// island clothes (the player's casual flag, which the game sets in daPy_lk_c::playerInit and reads when it
// draws Link: changed as soon as the menu closes, with no reload). Needs the story system (the Story Notebook package and a game
// translated with --mod-hooks): its items, its message hooks and its save record.
//
// What a save keeps: the items (story_items) and the outfit worn (story_mail_book.h kRecordHeatTunic),
// saved when the game saves. Pure part here (heat_tunic_test); the game side in heat_tunic.cpp.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "story_mail_book.h"

namespace heat_tunic {

// the stages (dStage names) that burn
inline bool hot_stage(const char* stage) {
    return !strcmp(stage, "M_NewD2") || !strcmp(stage, "M_DragB") || !strcmp(stage, "MiniKaz");
}
inline constexpr const char* kGiverStage = "Atorizk";  // the Rito Aerie, where the chieftain (daNpc_Bm1_c) talks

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
// one logic step; `worn`: the Heat Tunic is on
inline Step step(Burn& b, bool hot, bool worn, bool in_play) {
    Step s;
    if (!hot || worn) return b = {}, s;
    if (!in_play) return s;  // paused, kept
    b.steps++;
    s.warn = b.steps == 1;
    s.burning = b.steps >= kGrace;
    s.hurt = b.steps > kGrace && (b.steps - kGrace) % kEvery == 0;
    return s;
}

// a talk that was armed (the chieftain's, with our box) has just ended (talking: an event runs)
struct Giver {
    bool talked = false;
};
inline bool talk_ended(Giver& g, bool armed, bool talking) {
    const bool ended = g.talked && !talking;
    g.talked = armed && talking;
    return ended;
}

// ---- the outfits ----
enum class Outfit : uint8_t { kHero, kHeat, kPajamas, kCount };
struct OutfitInfo {
    const char* id;    // the item's id (story_items, mod kMod)
    const char* name;  // its name on the outfit row
    const char* description;  // lines of 40 characters at most (the get message's box wraps longer ones)
    const char* put_on;  // the notice when it goes on
};
inline constexpr const char* kMod = "heat-tunic";
inline const OutfitInfo& info(Outfit o) {
    static const OutfitInfo kInfo[] = {
        {"heros-clothes", "Hero's Clothes", "The green clothes of the hero of legend.\nUse them to put them on.",
         "Link puts on the Hero's Clothes."},
        {"heat-tunic", "Heat Tunic", "A red tunic woven by the Rito. It keeps\nthe volcano's heat off Link.",
         "Link puts on the Heat Tunic."},
        {"pajamas", "Pajamas", "Link's comfy clothes from Outset Island.\nUse them to put your pajamas back on.",
         "Link puts his pajamas back on."},
    };
    return kInfo[size_t(o) < size_t(Outfit::kCount) ? size_t(o) : 0];
}
// the island clothes: the game's casual model (the hero's clothes bit cleared while Link is made)
inline bool casual(Outfit o) { return o == Outfit::kPajamas; }

// the record: key 0, the outfit worn (no record: the hero's clothes)
inline Outfit worn(const story_mail::Book& b) {
    const uint8_t v = b.get(story_mail::kRecordHeatTunic, 0);
    return v < uint8_t(Outfit::kCount) ? Outfit(v) : Outfit::kHero;
}
inline bool wear(story_mail::Book& b, Outfit o) {
    if (o == Outfit::kHero) return b.usable() && (b.erase(story_mail::kRecordHeatTunic, 0), true);
    return b.set(story_mail::kRecordHeatTunic, 0, uint8_t(o));
}

// the chieftain's box before his own lines (three lines at most: the message window's box holds four; about
// 40 characters a line, longer ones wrap)
inline const std::u16string& chieftain_lines() {
    static const std::u16string t =
        u"Wait! The cavern is as hot as a forge.\n"
        u"Take this red tunic, woven by our people.\n"
        u"Without it, you'll burn up in there!";
    return t;
}

// ---- the items' pictures: our own drawing (no game art), kIcon x kIcon RGBA; a player's own picture for an
// outfit (<the story data>/heat-tunic/pictures/<id>.png) is shown instead (declare) ----
inline constexpr int kIcon = 64;
inline constexpr int kRowIcon = 128;  // a player's picture: the outfit row's picture size (heat_outfit_row.cpp)
inline std::vector<uint8_t> icon(Outfit o) {
    std::vector<uint8_t> px(size_t(kIcon) * kIcon * 4, 0);
    auto put = [&](int x, int y, uint32_t rgb) {
        if (x < 0 || y < 0 || x >= kIcon || y >= kIcon) return;
        uint8_t* p = &px[(size_t(y) * kIcon + size_t(x)) * 4];
        p[0] = uint8_t(rgb >> 16), p[1] = uint8_t(rgb >> 8), p[2] = uint8_t(rgb), p[3] = 255;
    };
    const uint32_t cloth = o == Outfit::kHeat ? kRed : o == Outfit::kPajamas ? 0x4F7FD6 : 0x3FA34D;
    const uint32_t dark = o == Outfit::kHeat ? 0x7A1218 : o == Outfit::kPajamas ? 0x23407A : 0x1E5A26;
    // the shirt: shoulders to hem, wider at the bottom, with sleeves
    for (int y = 22; y < 60; y++) {
        const int half = 11 + (y - 22) / 4;
        for (int x = 32 - half; x < 32 + half; x++) put(x, y, x == 32 - half || x == 31 + half || y == 59 ? dark : cloth);
    }
    for (int y = 22; y < 36; y++)
        for (int d = 0; d < 8; d++) put(20 - d - (y - 22) / 3, y, cloth), put(43 + d + (y - 22) / 3, y, cloth);
    if (o == Outfit::kPajamas) {  // the island shirt's stripes, and no hat
        for (int y = 26; y < 58; y += 6)
            for (int x = 0; x < kIcon; x++)
                if (px[(size_t(y) * kIcon + size_t(x)) * 4 + 3]) put(x, y, 0xF2F2EE);
    } else {  // the belt and its buckle, and the pointed cap
        for (int y = 42; y < 46; y++)
            for (int x = 20; x < 44; x++) put(x, y, (x >= 29 && x < 35) ? 0xF2C230 : 0x5A3418);
        for (int y = 2; y < 20; y++)
            for (int x = 22 + (y - 2) / 2; x < 42; x++) put(x, y, x == 41 || y == 19 ? dark : cloth);
    }
    return px;
}

// A player's own picture (w x h RGBA) fitted into kIcon x kIcon (or another size): scaled down by area (never up), kept in
// proportion, centred on transparency. Empty for an empty or malformed picture.
inline std::vector<uint8_t> fit_icon(uint32_t w, uint32_t h, const std::vector<uint8_t>& rgba, int kIcon = heat_tunic::kIcon) {
    if (!w || !h || rgba.size() != size_t(w) * h * 4) return {};
    const double s = std::min(1.0, double(kIcon) / std::max(w, h));
    const int ow = std::max(1, int(w * s + 0.5)), oh = std::max(1, int(h * s + 0.5));
    const int ox = (kIcon - ow) / 2, oy = (kIcon - oh) / 2;
    std::vector<uint8_t> px(size_t(kIcon) * kIcon * 4, 0);
    for (int y = 0; y < oh; y++)
        for (int x = 0; x < ow; x++) {
            // the source pixels this one covers, colour weighted by alpha
            const uint32_t x0 = uint32_t(x * double(w) / ow), x1 = std::max(x0 + 1, uint32_t((x + 1) * double(w) / ow));
            const uint32_t y0 = uint32_t(y * double(h) / oh), y1 = std::max(y0 + 1, uint32_t((y + 1) * double(h) / oh));
            double c[3] = {}, a = 0;
            for (uint32_t sy = y0; sy < y1 && sy < h; sy++)
                for (uint32_t sx = x0; sx < x1 && sx < w; sx++) {
                    const uint8_t* q = &rgba[(size_t(sy) * w + sx) * 4];
                    for (int k = 0; k < 3; k++) c[k] += q[k] * double(q[3]);
                    a += q[3];
                }
            const double n = double(y1 - y0) * (x1 - x0);
            uint8_t* p = &px[(size_t(y + oy) * kIcon + size_t(x + ox)) * 4];
            for (int k = 0; k < 3; k++) p[k] = uint8_t(a > 0 ? c[k] / a + 0.5 : 0);
            p[3] = uint8_t(a / n + 0.5);
        }
    return px;
}

// the Heat Tunic held up when Link gets it: the game's hero's clothes get-item model (the player's own
// Common/Object archive), made red by tools/story_mods/tinted_item_model.py (guest_mods.cpp)
inline constexpr const char* kHeldArchive = "Vfuku.szs";

}  // namespace heat_tunic

struct Cpu;
namespace heat_tunic {
// the switch (manager.cpp "heat-tunic"; WWHD_MOD_HEAT_TUNIC=1); its items, record and hooks are set up at
// start-up only (guest_mods.cpp)
bool enabled();
void set_enabled(bool on);
// guest_mods.cpp, while the packages load (with the Story Notebook package): the outfit items, their
// pictures written into `dir`/kMod (guest_mods.cpp then makes the held model, kHeldArchive in red)
void declare(const std::string& dir);
// guest_mods.cpp, once the story system runs: the host replacements (the chieftain's getMsg, playerInit)
void install(void (*original)(Cpu*, uint32_t), void (*replace)(uint32_t addr, void (*fn)(Cpu*)));
// once per full logic step (interp.cpp, game thread, after the game's execute)
void service(Cpu* c);
// the outfit row on the Items page (heat_outfit_row.cpp): what Link has and wears, and a change of clothes
// (put on at the next service)
bool owns(Outfit o);
Outfit worn_now();
void request_wear(Outfit o);
}  // namespace heat_tunic
