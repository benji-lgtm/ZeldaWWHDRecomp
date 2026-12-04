// SPDX-License-Identifier: MPL-2.0
// The pure rules of the travel and Tingle overhaul (runtime/src/mods/travel_tingle_rules.h).
#include <cassert>
#include <cstdio>

#include <algorithm>
#include <string>

#include "mods/travel_tingle_rules.h"
#include "mods/travel_tingle_scene.h"

using namespace travel_tingle;

int main() {
    // the cannon line: Quick-Load first, Heavy Shells only after it
    assert(next_cannon(0) == kQuickLoad);
    assert(next_cannon(kQuickLoad) == kHeavyShells);
    assert(next_cannon(kQuickLoad | kHeavyShells) == Upgrade(0));
    assert(offer(kHeavyShells, 0) == Offer::kLocked);
    assert(offer(kHeavyShells, kQuickLoad) == Offer::kAvailable);
    assert(offer(kMagic, kMagic) == Offer::kOwned);

    // buying
    assert(can_buy(kQuickLoad, 0, config::kPriceQuickLoad) == Buy::kOk);
    assert(can_buy(kQuickLoad, 0, config::kPriceQuickLoad - 1) == Buy::kTooFewRupees);
    assert(can_buy(kHeavyShells, 0, 5000) == Buy::kLocked);
    assert(can_buy(kCompass, kCompass, 5000) == Buy::kOwned);

    // the Compass comes once: from Tingle or the auction
    assert(auction_offers_compass(0));
    assert(!auction_offers_compass(kCompass));
    assert(can_buy(kCompass, kCompass | kMagic, 9999) == Buy::kOwned);

    // Swift Sail gift and its save fallback
    assert(swift_sail_due(true, false));
    assert(!swift_sail_due(true, true));
    assert(!swift_sail_due(false, false));

    // deciphering: only owned charts not yet deciphered
    assert(charts_to_decipher(0b00010101, 0b00000001) == 0b00010100);
    assert(charts_to_decipher(0, 0xFF) == 0);

    // magic: halved spending adds up exactly; gains unchanged
    MagicScale m;
    int spent = 0;
    for (int i = 0; i < 10; i++) spent += m.apply(-1);
    assert(spent == -5);
    assert(m.apply(-4) == -2);
    assert(m.apply(-3) == -1 && m.carry == 1);
    assert(m.apply(-1) == -1 && m.carry == 0);
    assert(m.apply(8) == 8);

    // compass ping: faster nearer, none outside the range
    assert(ping_period(config::kCompassRange + 1) == 0);
    assert(ping_period(0) == config::kCompassFastPeriod);
    assert(ping_period(config::kCompassRange) == config::kCompassSlowPeriod);
    assert(ping_period(config::kCompassRange / 4) < ping_period(config::kCompassRange / 2));

    // the save record: per area, untouched when not ours
    {
        uint8_t area[story_block::kAreaSize] = {};
        assert(read_area(area) == 0);
        assert(write_area(area, kQuickLoad | kCompass));
        assert(read_area(area) == (kQuickLoad | kCompass));
        assert(write_area(area, 0) && read_area(area) == 0);
        uint8_t foreign[story_block::kAreaSize] = {0x12, 0x34};
        assert(!write_area(foreign, kMagic) && foreign[0] == 0x12);
        assert(read_area(nullptr) == 0);
    }

    // Tingle's shop talk
    {
        Shop menu;
        Shop n = step(menu, 0, 0, 5000);
        assert(n.screen == Screen::kConfirm && n.item == kQuickLoad);
        Shop b = step(n, 0, 0, 5000);
        assert(b.screen == Screen::kInfo && b.note == Note::kThanks && b.bought == kQuickLoad);
        assert(step(n, 0, 0, 10).note == Note::kTooFew && step(n, 0, 0, 10).bought == Upgrade(0));
        assert(step(n, 1, 0, 5000).screen == Screen::kMenu);
        assert(step(menu, 0, kQuickLoad, 5000).item == kHeavyShells);
        assert(step(menu, 0, kQuickLoad | kHeavyShells, 5000).note == Note::kSoldOut);
        Shop list = step(menu, 1, 0, 0);
        assert(list.screen == Screen::kList);
        assert(step(list, 1, kCompass, 9999).note == Note::kOwned);  // won at the auction: not sold twice
        assert(step(list, 0, 0, 0).item == kMagic);
        assert(step(list, 2, 0, 0).screen == Screen::kMenu);
        assert(step(menu, 2, 0, 0).screen == Screen::kBye);
        assert(step(b, 0, 0, 0).screen == Screen::kEnd);
        // the game's choice tag after the prose
        const std::u16string t = compose(box(menu, 0));
        const size_t tag = t.find(char16_t(0x0E));
        assert(tag != std::u16string::npos && t[tag + 1] == 1 && t[tag + 2] == 8 && t[tag + 3] == 0);
        assert(compose(box(n, 0)).find(std::u16string{char16_t(0x0E), 1, 7, 0}) != std::u16string::npos);
        assert(compose(box(b, 0)).find(char16_t(0x0E)) == std::u16string::npos);
        for (Screen sc : {Screen::kMenu, Screen::kList}) assert(!compose(box(Shop{sc}, 0xFF)).empty());
    }

    // Gonzo's words: each a box of at most 3 lines of at most 42 characters, valid game text
    for (const char* line : kGonzoLines) {
        const std::string t = line;
        size_t lines = 1, width = 0, widest = 0;
        for (char ch : t) ch == '\n' ? (lines++, width = 0) : (widest = std::max(widest, ++width));
        assert(lines <= 3 && widest <= 42);
        std::u16string u;
        assert(story_mail::append_utf16(t, true, u));
    }

    std::puts("travel_tingle_test: ok");
    return 0;
}
