// The Heat tunic mod's outfit row (heat_tunic.h): the outfits Link has, at the bottom left of the item menu's
// Items page (below the bottles), as a layout of our own (story_lyt_screen.h, HeatOutfits_00). Down from an
// item with nothing below it (the game's focus doesn't move) puts the cursor on the row; Left / Right choose,
// A puts the outfit on, B or Up gives the cursor back to the game's item. The game sees an idle controller
// while the row has the cursor, and its own cursor isn't drawn.
#pragma once
#include <cstdint>
#include <filesystem>

#include "../input.h"

struct Cpu;

namespace heat_outfit_row {

inline constexpr int kSlots = 3;  // heat_tunic::Outfit order
inline constexpr uint32_t kA = 0x8000, kB = 0x4000, kUp = 0x0200, kDown = 0x0100, kLeft = 0x0800, kRight = 0x0400;

// ---- pure: the row's cursor ----
struct Step {
    enum class Kind { None, Moved, Wear, Leave, Blocked } kind = Kind::None;
    int slot = -1;
};
class Row {
public:
    bool focused() const { return focused_; }
    int cursor() const { return cursor_; }
    // the cursor comes onto the row, on the first outfit Link has (`owned`: bit per slot); false: none
    bool enter(unsigned owned) {
        for (int i = 0; i < kSlots; i++)
            if (owned >> i & 1) return cursor_ = i, focused_ = true;
        return false;
    }
    void leave() { focused_ = false; }
    Step input(uint32_t pressed, unsigned owned) {
        if (!focused_) return {};
        if (!(owned >> cursor_ & 1) && !enter(owned)) return leave(), Step{Step::Kind::Leave};
        if (pressed & (kB | kUp)) return leave(), Step{Step::Kind::Leave};
        if (pressed & (kLeft | kRight)) {
            const int d = (pressed & kLeft) ? -1 : 1;
            for (int i = cursor_ + d; i >= 0 && i < kSlots; i += d)
                if (owned >> i & 1) return cursor_ = i, Step{Step::Kind::Moved, i};
            return {Step::Kind::Blocked};
        }
        if (pressed & kA) return {Step::Kind::Wear, cursor_};
        return {};
    }
private:
    bool focused_ = false;
    int cursor_ = 0;
};

// ---- the port ----
// guest_mods.cpp, once the outfits are items (heat_tunic::declare): the layout built into `cache_dir`
bool configure(const std::filesystem::path& cache_dir);
// VPADRead (system_stubs.cpp): the row takes the controller while it has the cursor; KPADReadEx: mute()
void pad(input::PadState& p, Cpu* c);
void mute(input::PadState& p);
void state_loaded();

}  // namespace heat_outfit_row
