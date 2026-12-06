// The item menu's Gear tab: a fourth tab (GEAR) right of the game's BOTTLES tab, and its page over the
// Items page, as a layout of our own (story_lyt_screen.h, GearTab_00, made by
// tools/story_mods/make_gear_tab_layout.py). The page shows, in the manner of the Ocarina of Time remakes'
// equipment screen:
//   Clothes  six places: the outfits Link has (the Heat tunic mod, heat_tunic.h), room for more; A puts one on
//            (Link changes when the menu closes; the one worn has the game's yellow glow)
//   Swords   the Hero's Sword, the Master Sword (at the power it has: the save's collection bits) and a place
//            for a mod's sword; the one he carries glows, A on another he has carries that one (the save's
//            equipment byte; Link's model follows)
//   Shields  the Hero's Shield, the Hylian Shield and the Mirror Shield (equipment.h: what he has and wears, and
//            putting one on), the same way
//   Items    the mod items Link has (story_items.h) in a grid of twelve; A uses one (or tells about it), X / Y
//            put it on that button
// with the selected thing's name and description at the bottom.
//
// The game's tabs are its focus elements L_BtnMenu_00..02 (ITEMS, MAP, BOTTLES); Right on BOTTLES (which has
// nothing to its right) puts the cursor on GEAR; as on the game's tabs the page shown doesn't change until A
// opens the Gear page (then Down from the tab goes back into it; before, Down goes into the Items page, from
// BOTTLES). Left gives the cursor back to BOTTLES and the Items page; B (on the tab or the page) closes the menu,
// as on the game's tabs. On the page the cross (or the stick) moves, Up from the top row goes back to the tab. While the tab or the page has the cursor the game sees an idle
// controller (+ still closes the menu) and its own cursor isn't drawn.
#pragma once
#include <cstdint>
#include <filesystem>

#include "../input.h"

struct Cpu;

namespace gear_tab {

inline constexpr int kClothes = 6, kSwords = 3, kShields = 3, kItemCols = 4, kItemRows = 3, kItems = kItemCols * kItemRows;
inline constexpr uint32_t kA = 0x8000, kB = 0x4000, kX = 0x2000, kY = 0x1000, kPlus = 0x0008, kUp = 0x0200, kDown = 0x0100,
                          kLeft = 0x0800, kRight = 0x0400;

// ---- pure: the page's cursor ----
// The page is a grid of three rows: on the left the clothes (row 0), swords (1) and shields (2) from
// column 0, on the right the items' four columns (columns kItemCol..) of three rows.
enum class Area { Clothes, Swords, Shields, Items };
inline constexpr int kItemCol = kClothes;
inline int row_length(int row) { return row == 0 ? kClothes : row == 1 ? kSwords : kShields; }
struct Cell {
    int col = 0, row = 0;
    Area area() const { return col >= kItemCol ? Area::Items : row == 0 ? Area::Clothes : row == 1 ? Area::Swords : Area::Shields; }
    int index() const { return col >= kItemCol ? row * kItemCols + (col - kItemCol) : col; }  // in its area
    bool operator==(const Cell& o) const { return col == o.col && row == o.row; }
};
struct Step {
    enum class Kind { None, Moved, ToTab, Act, PutX, PutY, Blocked } kind = Kind::None;
};
class Page {
public:
    Cell at() const { return at_; }
    void reset() { at_ = Cell{}; }
    Step input(uint32_t pressed) {
        if (pressed & kB) return {Step::Kind::ToTab};
        if (pressed & kA) return {Step::Kind::Act};
        if (pressed & kX) return {at_.area() == Area::Items ? Step::Kind::PutX : Step::Kind::Blocked};
        if (pressed & kY) return {at_.area() == Area::Items ? Step::Kind::PutY : Step::Kind::Blocked};
        Cell n = at_;
        if (pressed & kUp) {
            if (n.row == 0) return {Step::Kind::ToTab};
            n.row--;
        } else if (pressed & kDown) {
            if (n.row == kItemRows - 1) return {Step::Kind::Blocked};
            n.row++;
        } else if (pressed & kLeft) {
            if (n.col == 0) return {Step::Kind::Blocked};
            n.col = n.col == kItemCol ? row_length(n.row) - 1 : n.col - 1;
        } else if (pressed & kRight) {
            if (n.col == kItemCol + kItemCols - 1) return {Step::Kind::Blocked};
            n.col = n.col < kItemCol && n.col + 1 >= row_length(n.row) ? kItemCol : n.col + 1;
        } else {
            return {};
        }
        if (n.col < kItemCol && n.col >= row_length(n.row)) n.col = row_length(n.row) - 1;  // a shorter row: its last place
        at_ = n;
        return {Step::Kind::Moved};
    }
private:
    Cell at_;
};

// ---- the port ----
// guest_mods.cpp, with the story system (after the mods' items are declared): the layout built into `cache_dir`
bool configure(const std::filesystem::path& cache_dir);
bool configured();
// VPADRead (system_stubs.cpp): the tab and page take the controller while they have the cursor; KPADReadEx: mute()
void pad(input::PadState& p, Cpu* c);
void mute(input::PadState& p);
// after X / Y put an item on a button: the item menu's strip refresh (story_item_buttons::refresh_strip)
void set_after_assign(void (*after)(Cpu*));
void state_loaded();

}  // namespace gear_tab
