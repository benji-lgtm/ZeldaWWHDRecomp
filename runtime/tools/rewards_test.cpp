// SPDX-License-Identifier: MPL-2.0
// The reward registry (runtime/src/mods/rewards.h): ids, slugs and chests unique, no counted item (Pieces of Heart,
// Heart Containers, charts, shards, pearls) given or taken by an override, clues that fit the game's message box,
// and the chest lookup.
#include <cassert>
#include <cstring>
#include <set>
#include <string>
#include <utility>

#include "mods/rewards.h"

using namespace rewards;

int main() {
    std::set<uint16_t> ids;
    std::set<std::string> slugs;
    std::set<std::pair<std::string, int>> chests;
    for (const Entry& e : registry()) {
        assert(e.id != 0 && ids.insert(e.id).second);
        assert(e.slug && *e.slug && slugs.insert(e.slug).second);
        assert(e.stage && *e.stage && e.open_flag < 32 && chests.insert({e.stage, e.open_flag}).second);
        assert(e.item != e.original_item);
        assert(!counted_item(e.original_item) && !counted_item(e.item));
        if (e.clue) {  // "You got ...!" takes the first line: three more of at most 40 characters
            int lines = 1;
            size_t len = 0;
            for (const char* p = e.clue; *p; p++) {
                if (*p == '\n') lines++, len = 0;
                else assert(++len <= 40);
            }
            assert(lines <= 3);
        }
        assert(chest_override(e.stage, e.open_flag, e.original_item) == &e);
        assert(!chest_override(e.stage, e.open_flag, e.item));  // a randomized or changed chest stays as it is
    }
    {  // the wallet hint fills one box: three lines of at most 40 characters
        int lines = 1;
        size_t len = 0;
        for (const char* p = kWalletHint; *p; p++) {
            if (*p == '\n') lines++, len = 0;
            else assert(++len <= 40);
        }
        assert(lines == 3);
    }
    assert(!chest_override(nullptr, 0, kPurpleRupee) && !chest_override("TF_06", 1, kPurpleRupee));
    assert(chest_flag(0xFF000B80) == 23 && chest_flag(0xFF000000) == 0);
    assert(counted_item(kPieceOfHeart) && counted_item(0x79) && counted_item(0x61) && !counted_item(kSilverRupee));
    return 0;
}
