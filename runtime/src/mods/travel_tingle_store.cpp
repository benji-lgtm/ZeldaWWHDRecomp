// SPDX-License-Identifier: MPL-2.0
// Travel and Tingle overhaul: each save file's upgrades, as cking.sav's story block has them and as they are
// now (travel_tingle.h). Kept apart from the hooks so the save tests link it alone.
#include <array>
#include <atomic>
#include <mutex>

#include "../runtime.h"
#include "story_block.h"
#include "travel_tingle.h"
#include "travel_tingle_rules.h"

namespace travel_tingle {
namespace {
std::mutex g_mu;
std::array<uint8_t, 3> g_saved{};  // as cking.sav has them
std::array<uint8_t, 3> g_live{};   // ... and as they are now (bought since the last save)
std::atomic<int> g_file{-1};
}  // namespace

void loaded(const uint8_t* payload) {
    std::lock_guard lk(g_mu);
    for (size_t f = 0; f < 3; f++) g_saved[f] = g_live[f] = payload ? read_area(payload + f * story_block::kAreaSize) : 0;
}

void written(uint8_t* areas) {
    std::lock_guard lk(g_mu);
    for (size_t f = 0; f < 3; f++) {
        if (!write_area(areas + f * story_block::kAreaSize, g_live[f])) {
            if (g_live[f]) LOG("[tingle] save file %zu: no room in the story block for Tingle's upgrades", f + 1);
            continue;
        }
        g_saved[f] = g_live[f];
    }
}

bool file_played(int file) {
    const int was = g_file.exchange(file);
    if (file >= 0 || was < 0) return false;
    std::lock_guard lk(g_mu);
    g_live = g_saved;
    return true;
}

uint8_t owned() {
    const int f = g_file.load();
    if (f < 0) return 0;
    std::lock_guard lk(g_mu);
    return g_live[size_t(f)];
}

void grant(uint8_t bits) {
    const int f = g_file.load();
    if (f < 0) return;
    std::lock_guard lk(g_mu);
    g_live[size_t(f)] |= bits;
    LOG("[tingle] save file %d: upgrades now %02X (kept when the game saves)", f + 1, g_live[size_t(f)]);
}

}  // namespace travel_tingle
