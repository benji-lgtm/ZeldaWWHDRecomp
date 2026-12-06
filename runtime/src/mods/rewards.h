// SPDX-License-Identifier: MPL-2.0
// Rewards the restoration adds, moves or changes, in one table (docs/treasure-overhaul.md, "Reward registry").
// Pure data and lookups; the game side of the chest overrides is treasure.cpp. Tested by runtime/tools/rewards_test.cpp,
// which also checks this table against the equipment table (equipment.h) so no unique reward is given twice.
//
// Chest overrides change only the item a vanilla chest gives (the high byte of its actor's home angle z, the field the
// TWWHD Randomizer writes too). The chest keeps its own open flag, so a save where it is already opened stays as it is.
// A chest is found by its stage, its open flag ((params >> 7) & 0x1F) and its original item: if the item byte is not
// the original (a randomized game, another mod), nothing changes.
//
// Ids are stable and may be saved: never renumber, never reuse.
#pragma once
#include <cstdint>
#include <cstring>
#include <vector>

namespace rewards {

// game item numbers used here (the TWWHD Randomizer's item_data.yaml "Game Item Id")
inline constexpr uint8_t kRedRupee = 0x04, kPurpleRupee = 0x05, kOrangeRupee = 0x06, kSilverRupee = 0x0F,
                         kPieceOfHeart = 0x07, kHeartContainer = 0x08, kJoyPendant = 0x1F;

enum class Status : uint8_t { kProposed, kApproved, kBuilt, kChecked };

struct Entry {
    uint16_t id;             // stable
    const char* slug;        // stable text id
    const char* proposal;    // TR-nn in docs/treasure-overhaul.md
    const char* place;       // for people
    const char* stage;       // the stage file's name (dStage_startStage_c), as the chest actor's stage
    uint8_t open_flag;       // the chest's open flag, (params >> 7) & 0x1F
    uint8_t original_item;   // the item the game's file has (checked against the user's game files)
    uint8_t item;            // the item it gives now
    const char* clue;        // a line after "You got ...!" in the get message (UTF-8, \n between lines), or null
    const char* workstream;
    Status status;
};

inline const std::vector<Entry>& registry() {
    static const std::vector<Entry> kAll = {
        {1, "dragon-roost-cave", "TR-01", "Dragon Roost Island, secret cave chest", "TF_06", 0, kPurpleRupee, kOrangeRupee,
         nullptr, "treasure", Status::kBuilt},
        {2, "pawprint-scale-wall", "TR-02", "Pawprint Isle, Chu Chu cave, scale-wall chest", "TyuTyu", 2, kRedRupee,
         kPurpleRupee, nullptr, "treasure", Status::kBuilt},
        {3, "diamond-steppe-maze-clue", "TR-03", "Diamond Steppe Island, warp maze, first chest", "WarpD", 23, kJoyPendant,
         kOrangeRupee,
         "Wrapped around it is a scrap of black\ncloth: \"Where no pot of this steppe\nwill send you, my clothes keep.\"",
         "treasure (clue to equipment's Dark Hero's chamber)", Status::kBuilt},
        {4, "cabana-labyrinth-lower", "TR-04", "Private Oasis, Cabana labyrinth, lower floor chest", "TF_04", 22, kOrangeRupee,
         kSilverRupee, nullptr, "treasure", Status::kBuilt},
        {5, "cliff-plateau-cave", "TR-06", "Cliff Plateau Isles, secret cave chest", "Cave03", 7, kJoyPendant, kPurpleRupee,
         nullptr, "treasure", Status::kBuilt},
    };
    return kAll;
}

// TR-09: on Windfall, while Link has the 200 wallet, Zunari's first line in a talk starts with this box once per
// visit, pointing at the Great Fairy of Northern Fairy Island (the 1,000 wallet). Three lines of at most 40.
inline constexpr const char* kWalletHint =
    "My dear, that little wallet won't do!\nA fairy on the isle north of Windfall\nmakes wallets bigger, they say. Hmm!";

inline uint8_t chest_flag(uint32_t params) { return uint8_t((params >> 7) & 0x1F); }

// the override for a chest of `stage` with this open flag whose item byte is `item_now`, or null
inline const Entry* chest_override(const char* stage, uint8_t open_flag, uint8_t item_now) {
    if (!stage) return nullptr;
    for (const Entry& e : registry())
        if (e.open_flag == open_flag && e.original_item == item_now && !std::strcmp(e.stage, stage)) return &e;
    return nullptr;
}

// items whose counts the game's completion tracks (game_progress.h): an override never adds or removes one
inline bool counted_item(uint8_t item) {
    return item == kPieceOfHeart || item == 0x3F /* Piece of Heart, second kind */ || item == kHeartContainer ||
           (item >= 0x61 && item <= 0x6B) /* Triforce Shards, pearls */ || item >= 0x79 /* charts */;
}

}  // namespace rewards
