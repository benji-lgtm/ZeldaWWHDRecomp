// SPDX-License-Identifier: MPL-2.0
// Travel and Tingle overhaul (docs/travel-tingle.md): the pure rules, without game memory.
// Unit-tested in runtime/tools/travel_tingle_test.cpp; the hooks are in travel_tingle.cpp.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "story_block.h"
#include "story_mail_book.h"
#include "travel_tingle_config.h"

namespace travel_tingle {

// The upgrades a save file owns: one story record (story_mail::kRecordTingleShop), value = these bits.
enum Upgrade : uint8_t {
    kQuickLoad = 1u << 0,
    kHeavyShells = 1u << 1,
    kMagic = 1u << 2,
    kCompass = 1u << 3,  // bought from Tingle or won at the Windfall auction: either removes the other
};

// A save file's upgrades in its story-block area (one record; none = nothing bought). An area this port did not
// write is never changed (write_area false).
inline uint8_t read_area(const uint8_t* area) {
    if (!area) return 0;
    return story_mail::Book(const_cast<uint8_t*>(area), story_block::kAreaRecords).get(story_mail::kRecordTingleShop, 0);
}
inline bool write_area(uint8_t* area, uint8_t owned) {
    story_mail::Book b(area, story_block::kAreaRecords);
    if (!area || !b.usable()) return false;
    if (!owned) return b.erase(story_mail::kRecordTingleShop, 0) || true;
    return b.set(story_mail::kRecordTingleShop, 0, owned);
}

inline uint16_t price(Upgrade u) {
    switch (u) {
    case kQuickLoad: return config::kPriceQuickLoad;
    case kHeavyShells: return config::kPriceHeavyShells;
    case kMagic: return config::kPriceMagic;
    case kCompass: return config::kPriceCompass;
    }
    return 0;
}

enum class Offer { kAvailable, kOwned, kLocked };  // kLocked: Heavy Shells before Quick-Load
inline Offer offer(Upgrade u, uint8_t owned) {
    if (owned & u) return Offer::kOwned;
    if (u == kHeavyShells && !(owned & kQuickLoad)) return Offer::kLocked;
    return Offer::kAvailable;
}
// The cannon line sells the next tier: Quick-Load, then Heavy Shells, then nothing (0).
inline Upgrade next_cannon(uint8_t owned) {
    if (!(owned & kQuickLoad)) return kQuickLoad;
    if (!(owned & kHeavyShells)) return kHeavyShells;
    return Upgrade(0);
}

enum class Buy { kOk, kOwned, kLocked, kTooFewRupees };
// rupees: what Link has after any change still pending (the HUD counter's)
inline Buy can_buy(Upgrade u, uint8_t owned, int rupees) {
    switch (offer(u, owned)) {
    case Offer::kOwned: return Buy::kOwned;
    case Offer::kLocked: return Buy::kLocked;
    case Offer::kAvailable: break;
    }
    return rupees >= int(price(u)) ? Buy::kOk : Buy::kTooFewRupees;
}

// The auction's Compass lot is offered only while the save file has no Compass.
inline bool auction_offers_compass(uint8_t owned) { return !(owned & kCompass); }

// Swift Sail gift: after the second Forsaken Fortress, a save file without the Swift Sail gets it.
inline bool swift_sail_due(bool fortress_two_done, bool has_swift_sail) { return fortress_two_done && !has_swift_sail; }

// Free deciphering: the Triforce Charts Link owns (bit i = chart index i) that are not deciphered yet.
inline uint8_t charts_to_decipher(uint8_t owned_charts, uint8_t deciphered) { return uint8_t(owned_charts & ~deciphered); }

// Magic efficiency: a pending magic change (negative = spending) scaled by kMagicNumerator /
// kMagicDenominator, with the remainder carried so that many small costs add up exactly
// (1 per tick halved is 0, 1, 0, 1 ...). Gains pass unchanged.
struct MagicScale {
    int carry = 0;  // spent units not applied yet, in 1/kMagicDenominator
    int apply(int pending) {
        if (pending >= 0) return pending;
        const int units = -pending * config::kMagicNumerator + carry;
        carry = units % config::kMagicDenominator;
        return -(units / config::kMagicDenominator);
    }
};

// ---- Tingle's shop: the talk, one game message box per screen (choices from the game's own choice box) ----
enum class Screen { kMenu, kList, kConfirm, kInfo, kBye, kEnd };
enum class Note { kNone, kThanks, kTooFew, kOwned, kSoldOut };
struct Shop {
    Screen screen = Screen::kMenu;
    Upgrade item = Upgrade(0);  // kConfirm: what is offered
    Note note = Note::kNone;    // kInfo: what is said
    Upgrade bought = Upgrade(0);  // set by step() when a purchase is made (the caller charges and grants it)
};
// The answer `choice` (0..2) to the box of `s`: the next box. rupees: what Link has, pending changes included.
inline Shop step(const Shop& s, int choice, uint8_t owned, int rupees) {
    Shop n;
    auto info = [&](Note note) { n.screen = Screen::kInfo, n.note = note; };
    auto confirm = [&](Upgrade u) {
        if (offer(u, owned) == Offer::kOwned) return info(Note::kOwned);
        n.screen = Screen::kConfirm, n.item = u;
    };
    switch (s.screen) {
    case Screen::kMenu:
        if (choice == 0) {
            const Upgrade u = next_cannon(owned);
            if (u) confirm(u);
            else info(Note::kSoldOut);
        } else if (choice == 1) {
            n.screen = Screen::kList;
        } else {
            n.screen = Screen::kBye;
        }
        break;
    case Screen::kList:
        if (choice == 0) confirm(kMagic);
        else if (choice == 1) confirm(kCompass);
        else n.screen = Screen::kMenu;
        break;
    case Screen::kConfirm:
        if (choice != 0) {
            n.screen = Screen::kMenu;
            break;
        }
        switch (can_buy(s.item, owned, rupees)) {
        case Buy::kOk: n.bought = s.item, info(Note::kThanks); break;
        case Buy::kTooFewRupees: info(Note::kTooFew); break;
        default: info(Note::kOwned); break;
        }
        break;
    default: n.screen = Screen::kEnd; break;
    }
    return n;
}

inline const char* name(Upgrade u) {
    switch (u) {
    case kQuickLoad: return "Quick-Load Cannon";
    case kHeavyShells: return "Heavy Shells";
    case kMagic: return "Magic efficiency";
    case kCompass: return "Tingle's Compass";
    }
    return "";
}
inline std::string rupees_text(uint16_t n) { return std::to_string(n) + " Rupees"; }
// A box's prose and its choices (empty: no choice box)
struct Box {
    std::string text;
    std::vector<std::string> choices;
};
inline Box box(const Shop& s, uint8_t owned) {
    switch (s.screen) {
    case Screen::kMenu:
        return {"Tingle's fairy workshop sells wonders\nfor brave sailors! Kooloo-limpah!", {"Cannon upgrades", "Magic & Compass", "Nothing"}};
    case Screen::kList: {
        auto line = [&](Upgrade u) { return std::string(name(u)) + (owned & u ? " (yours)" : " " + std::to_string(price(u))); };
        return {"Fairy magic, sir! Pick one!", {line(kMagic), line(kCompass), "Back"}};
    }
    case Screen::kConfirm: {
        const char* what = s.item == kQuickLoad ? "Faster reloads, faster and longer shots!"
                         : s.item == kHeavyShells ? "Bigger blasts that hit twice as hard!"
                         : s.item == kMagic ? "Your magic lasts twice as long!"
                         : "It flashes when a Piece of Heart is near!";
        return {std::string(name(s.item)) + "! " + what + "\nFor " + rupees_text(price(s.item)) + "?", {"Buy", "No thanks"}};
    }
    case Screen::kInfo:
        switch (s.note) {
        case Note::kThanks: return {"Thank you, sir! Tingle's fairy magic\nis yours now! Kooloo-limpah!", {}};
        case Note::kTooFew: return {"You don't have enough Rupees, sir!", {}};
        case Note::kOwned: return {"You already have that one, sir!", {}};
        case Note::kSoldOut: return {"Your cannon has all of Tingle's magic!\nThere is nothing more to add!", {}};
        case Note::kNone: break;
        }
        break;
    default: break;
    }
    return {};
}
// The box as the game's message text: the prose, then the game's choice tag (0x0E, group 1, type 7 for two
// choices or 8 for three, no parameters) and one line per choice. Empty on invalid text.
inline std::u16string compose(const Box& b) {
    std::u16string out;
    if (!story_mail::append_utf16(b.text, true, out)) return {};
    if (b.choices.size() < 2 || b.choices.size() > 3) return b.choices.empty() ? out : std::u16string{};
    out += u'\n';
    out += {char16_t(0x0E), char16_t(1), char16_t(b.choices.size() == 2 ? 7 : 8), char16_t(0)};
    for (size_t i = 0; i < b.choices.size(); i++) {
        if (i) out += u'\n';
        if (!story_mail::append_utf16(b.choices[i], false, out)) return {};
    }
    return out;
}

// Tingle's Compass: seconds between pings for the nearest spot at `distance`, or 0 outside the range.
inline float ping_period(float distance) {
    if (distance < 0 || distance > config::kCompassRange) return 0;
    const float t = distance / config::kCompassRange;  // 0 at the spot, 1 at the edge
    return config::kCompassFastPeriod + t * (config::kCompassSlowPeriod - config::kCompassFastPeriod);
}

}  // namespace travel_tingle
