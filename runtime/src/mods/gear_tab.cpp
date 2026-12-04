// The item menu's Gear tab (gear_tab.h): the layout, the game's focus, the save's gear and the input.
#include "gear_tab.h"

#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

#include "equipment.h"
#include "game_look.h"
#include "game_progress_host.h"
#include "guest_addr.h"
#include "guest_png.h"
#include "heat_tunic.h"
#include "lyt_build.h"
#include "ppc.h"
#include "runtime.h"
#include "story_items.h"
#include "story_lyt_screen.h"
#include "story_lyt_text.h"
#include "story_notebook_art.h"
#include "story_notebook_game.h"

// the layout description (runtime/assets/gear_tab/GearTab_00.json, embedded by cmake/EmbedBytes.cmake)
extern const unsigned char wwhd_gear_tab_layout[];
extern const unsigned long wwhd_gear_tab_layout_size;

namespace gear_tab {
namespace {

constexpr const char* kLayout = "GearTab_00";
constexpr uint32_t kIconSize = 128;  // the layout's picture slots
// the places (tools/story_mods/make_gear_tab_layout.py), layout units from the screen's centre (y up)
constexpr float kLeftX = -495, kStep = 96, kRowY[3] = {150, -5, -160};
constexpr float kItemsX = 188, kItemStepX = 100, kItemStepY = 130;
// the in-game UI and its item menu (game_settings_page.cpp): the state Menu with the Items page's window
const uint32_t kIngameUi = GD(0x101F8344), kStateMenu = GD(0x1049ECB0);
const uint32_t kEvents = GD(0x101F4FF0);  // the menus' event manager (its focus +0x70)
constexpr uint32_t kUiCurrentState = 0x18, kUiPendingState = 0x14, kUiItemScreen = 0x17C, kMenuWindowMode = 0x54;
// an element's neighbours: +0x38 + 4 * direction; 7 is Right (a trace of the tabs: ITEMS and MAP link 7,
// BOTTLES doesn't)
constexpr uint32_t kLinks = 0x38, kLinkRight = 7;
constexpr const char* kLastTab = "L_BtnMenu_02";  // BOTTLES
// the save (dSv_player_c, cheats.cpp): the sword carried (an item number) and the swords had (collection bits)
constexpr uint32_t kSelectSword = 0x0E, kCollectSwords = 0xB4;
constexpr uint8_t kHeroSword = 0x38, kMasterSwords[3] = {0x39, 0x3A, 0x3E};
// the shields' places (equipment.h: what Link has and wears, putting one on; the Hylian Shield is ours, on the
// Hero's Shield's item, so the save's carried-shield byte can't tell them apart)
constexpr equipment::Id kShieldIds[kShields] = {equipment::Id::kHerosShield, equipment::Id::kHylianShield, equipment::Id::kMirrorShield};
constexpr int kHylian = 1;  // its picture is ours: GearShield1_00
struct Named { const char* name; const char* description; };
constexpr Named kHeroSwordName = {"Hero's Sword", "The sword Link took up on Outset Island. B swings it."};
constexpr Named kMasterNames[3] = {
    {"Master Sword", "The Blade of Evil's Bane, its power still asleep."},
    {"Master Sword", "The Blade of Evil's Bane, half of its power awake."},
    {"Master Sword", "The Blade of Evil's Bane, its full power awake."}};
// the swords' places: the Hero's Sword, the Master Sword at the power Link has (the save's collection bits 1..3:
// its highest), a mod's sword (none yet). The power: 0..2, -1 without it
int master_power(uint8_t collected) { return collected & 8 ? 2 : collected & 4 ? 1 : collected & 2 ? 0 : -1; }
// a place's sword item for these collection bits (0: none had)
uint8_t sword_item(int i, uint8_t collected) {
    if (i == 0) return collected & 1 ? kHeroSword : 0;
    if (i == 1) return master_power(collected) >= 0 ? kMasterSwords[master_power(collected)] : 0;
    return 0;  // shortcut: the third place waits for a mod's sword; give it an item and an icon when one exists
}
bool is_master(uint8_t item) { return item == kMasterSwords[0] || item == kMasterSwords[1] || item == kMasterSwords[2]; }

enum class Mode { Off, Tab, Page };

story_lyt_screen::Id g_id = -1;
bool g_configured = false;
Page g_page;
std::atomic<Mode> g_mode{Mode::Off};
std::atomic<bool> g_open{false};            // the Gear page is the page shown (A on GEAR), the cursor on it or the tab
Cell g_pop_at;                              // the place just chosen (an outfit, sword or shield) ...
int g_pop = 0;                              // ... and the frames left of its pop
std::atomic<bool> g_swallow_stick{false};   // the stick, until it is back in the middle, after we let go
std::atomic<uint32_t> g_swallow{0};         // buttons held when we let go: the game gets them once released
uint32_t g_prev = 0;
void (*g_after_assign)(Cpu*) = nullptr;
// what the page shows (game thread)
std::vector<uint16_t> g_items;              // the mod items, in the grid's order
uint16_t g_cloth_key[kClothes] = {}, g_item_key[kItems] = {};  // the item each picture slot holds (0: none written)
std::string g_name_shown, g_desc_shown;
std::filesystem::path g_data;               // the Story Notebook's data folder (the equipment's pictures)
bool g_hylian_written = false;
bool g_texts_set = false;

// ---- the four tabs ----
// The game's tabs are the parts L_BtnMenu_00..02 (BtnMenu_00) under N_MenuBtn_00..02 of its layout MenuBtns_00
// (x -462, -157, 148, y 330, scale 1); with GEAR there are four, each made smaller and set evenly (ours is our
// layout's N_Tab: tools/story_mods/make_gear_tab_layout.py TAB, TAB_SCALE).
constexpr float kTabScale = 0.8f, kTabY = 330, kTabX[3] = {-475, -205, 65};
constexpr uint32_t kPaneScale = 0x34, kPaneTranslate = 0x1C, kPaneFlags = 0x44, kPaneDirty = 0x10;
// our tab's colours (the game's: ITEMS black 0,51,147 white 0,160,233; its label's outline 0,49,146)
constexpr uint8_t kTabBlack[4] = {84, 20, 132, 0}, kTabWhite[4] = {190, 92, 230, 255}, kLabelBlack[4] = {80, 18, 128, 0};
constexpr uint8_t kGameBlack[4] = {0, 51, 147, 0}, kGameWhite[4] = {0, 160, 233, 255}, kGameLabelBlack[4] = {0, 49, 146, 0};
uint32_t g_tabs_root = 0;          // MenuBtns_00's root pane (found once per item screen)
uint32_t g_tab_panes[3] = {};      // its N_MenuBtn_00..02
bool g_tab_dressed = false;        // our part's colours and label are set

void place_pane(uint32_t pane, float x, float y, float scale) {
    if (!game_look::guest_pointer(pane)) return;
    st32(pane + kPaneTranslate, f32_as_u32(x)), st32(pane + kPaneTranslate + 4, f32_as_u32(y));
    st32(pane + kPaneScale, f32_as_u32(scale)), st32(pane + kPaneScale + 4, f32_as_u32(scale));
    st8(pane + kPaneFlags, uint8_t(ld8(pane + kPaneFlags) | kPaneDirty));
}
// the game's three tabs, smaller and moved to make room for GEAR (every draw: the menu's animations set them too)
void place_game_tabs() {
    const uint32_t ui = ld32(kIngameUi);
    if (!game_look::guest_pointer(ui)) return;
    if (g_tabs_root && game_look::pane_name(g_tabs_root) == "RootPane" && g_tab_panes[0] &&
        game_look::pane_name(g_tab_panes[0]) == "N_MenuBtn_00") {
        for (int i = 0; i < 3; i++) place_pane(g_tab_panes[i], kTabX[i], kTabY, kTabScale);
        return;
    }
    g_tabs_root = 0;
    // the screen with the tabs: one of the in-game UI's screens, or of its item screen
    const uint32_t holders[2] = {ui, ld32(ui + kUiItemScreen)};
    for (uint32_t h : holders) {
        if (!game_look::guest_pointer(h)) continue;
        for (uint32_t off = 0; off < 0x300 && !g_tabs_root; off += 4) {
            const uint32_t screen = ld32(h + off);
            if (!game_look::guest_pointer(screen)) continue;
            const uint32_t root = game_look::layout_root(screen);
            if (!root || game_look::pane_name(root) != "RootPane") continue;
            if (const uint32_t first = game_look::find_pane(root, "N_MenuBtn_00")) {
                g_tabs_root = root, g_tab_panes[0] = first;
                g_tab_panes[1] = game_look::find_pane(root, "N_MenuBtn_01"), g_tab_panes[2] = game_look::find_pane(root, "N_MenuBtn_02");
                LOG("[gear] the game's tabs: MenuBtns_00 (root %08X, screen %08X at +%X)", root, screen, off);
            }
        }
    }
}
// a material of a pane with the given colours (black, white: 8 bytes in a row) in its first 0x80 bytes: their address
uint32_t colours_of(uint32_t pane, const uint8_t* black, const uint8_t* white) {
    if (!game_look::guest_pointer(pane)) return 0;
    uint8_t want[8];
    memcpy(want, black, 4), memcpy(want + 4, white, 4);
    for (uint32_t off = 0; off < 0x120; off += 4) {
        const uint32_t m = ld32(pane + off);
        if (!game_look::guest_pointer(m)) continue;
        for (uint32_t k = 0; k + 8 <= 0x80; k += 4)
            if (!memcmp(mem::ptr(m + k), want, 8)) return m + k;
    }
    return 0;
}
// the part's layout root (a parts pane's nw::lyt::Layout: +0xC its root pane)
uint32_t part_root(uint32_t parts) {
    if (!game_look::guest_pointer(parts)) return 0;
    for (uint32_t off = 0x80; off < 0x140; off += 4) {
        const uint32_t lyt = ld32(parts + off);
        if (!game_look::guest_pointer(lyt)) continue;
        const uint32_t root = ld32(lyt + 0xC);
        if (game_look::guest_pointer(root) && game_look::pane_name(root) == "RootPane") return root;
    }
    return 0;
}

bool trace() {
    static const bool on = [] { const char* e = getenv("WWHD_GEAR_TRACE"); return e && *e == '1'; }();
    return on;
}
bool object(uint32_t p, uint32_t size) { return (p & 3) == 0 && p >= mem::kMem2Start && p <= mem::kMem2End - size; }

// the focused element's part: the first "L_" pane up its pane's ancestry (L_BtnMenu_02, ...)
std::string part_name(uint32_t receiver) {
    for (uint32_t pane = ld32(receiver + 0x18), depth = 0; pane && game_look::guest_pointer(pane) && depth < 24; pane = ld32(pane + 0xC), ++depth) {
        std::string name = game_look::pane_name(pane);
        if (name.rfind("L_", 0) == 0) return name;
    }
    return std::string();
}

struct Menu {
    bool items_page = false, still = false, on_last_tab = false;
};
Menu read_menu() {
    Menu m;
    const uint32_t ui = ld32(kIngameUi);
    if (!object(ui, 0x24C)) return m;
    const uint32_t current = ld32(ui + kUiCurrentState);
    const uint32_t descriptor = object(current, 12) ? ld32(current + 8) : ld32(ui + kUiPendingState);
    const uint32_t items = ld32(ui + kUiItemScreen);
    const uint32_t window = object(items, 0x58) ? ld32(items + kMenuWindowMode) : ~0u;
    m.items_page = descriptor == kStateMenu && window >= 3 && window != ~0u;
    if (!m.items_page) return m;
    m.still = object(items, 0x97) && ld8(items + 0x95) && !ld8(items + 0x96);
    const uint32_t events = ld32(kEvents);
    if (!object(events, 0xE4)) return m;
    const uint32_t r = ld32(events + 0x70);
    if (!object(r, 0x60) || ld32(r + 0xC) != events) return m;
    static uint32_t last = 0;
    static bool last_tab = false;
    if (r != last) last = r, last_tab = part_name(r) == kLastTab && ld32(r + kLinks + 4 * kLinkRight) == 0;
    m.on_last_tab = last_tab;
    return m;
}

void sound(Cpu* c, const char* label) {
    const story_notebook::GameUi& ui = story_notebook::game_ui();
    if (!c || !ui.sound) return;
    Cpu call = *c;
    ui.sound(&call, label);
}

uint32_t pane(Cpu* c, const char* name) { return story_lyt_screen::pane(c, g_id, name); }
void show(Cpu* c, const char* name, bool on) { story_lyt_screen::set_visible(pane(c, name), on); }
void showf(Cpu* c, const char* fmt, int i, bool on) {
    char name[32];
    snprintf(name, sizeof name, fmt, i);
    show(c, name, on);
}
void text(Cpu* c, const char* name, const std::string& t) {
    if (const uint32_t p = pane(c, name)) story_lyt_text::set_text(c, p, t);
}

// an item's picture in a slot texture (once per item); false if it can't be shown
bool icon_into(const char* fmt, int slot, uint16_t key, uint16_t& written) {
    if (written == key) return true;
    const std::optional<story_items::Item> it = story_items::find(key);
    if (!it) return false;
    char file[40];
    snprintf(file, sizeof file, fmt, slot);
    try {
        const std::filesystem::path path(it->icon_path);
        const guestmods::hud::Pixels px = guestmods::hud::load_png(path.parent_path(), path.filename().string());
        std::vector<uint8_t> rgba = heat_tunic::fit_icon(px.width, px.height, px.rgba, int(kIconSize));
        if (px.width < kIconSize && px.height < kIconSize) {  // a small picture (the mod's own drawing): grown
            story_notebook::art::Bitmap b;
            b.width = int(px.width), b.height = int(px.height), b.rgba = px.rgba;
            rgba = story_notebook::art::resized(b, int(kIconSize), int(kIconSize)).rgba;
        }
        if (rgba.empty() || !story_lyt_screen::set_texture_pixels(g_id, file, rgba.data(), kIconSize, kIconSize)) {
            LOG("[gear] %s: its picture not written into %s", it->name.c_str(), file);
            return false;
        }
    } catch (const std::exception& e) {
        LOG("[gear] %s: its picture can't be read: %s", it->name.c_str(), e.what());
        return false;
    }
    written = key;
    return true;
}

// the Hylian Shield's picture (<story data>/equipment/pictures/hylian-shield.png) in its slot, once per archive
bool hylian_picture() {
    if (g_hylian_written) return true;
    const equipment::Entry* e = equipment::find(equipment::Id::kHylianShield);
    if (!e || g_data.empty()) return false;
    static bool failed = false;
    if (failed) return false;
    try {
        const guestmods::hud::Pixels px = guestmods::hud::load_png(g_data / "equipment" / "pictures", std::string(e->slug) + ".png");
        const std::vector<uint8_t> rgba = heat_tunic::fit_icon(px.width, px.height, px.rgba, int(kIconSize));
        g_hylian_written = !rgba.empty() && story_lyt_screen::set_texture_pixels(g_id, "GearShield1_00^l.bflim", rgba.data(), kIconSize, kIconSize);
    } catch (const std::exception& ex) {
        LOG("[gear] the Hylian Shield's picture can't be read: %s", ex.what());
    }
    if (!g_hylian_written) failed = true, LOG("[gear] the Hylian Shield has no picture: its place stays empty");
    return g_hylian_written;
}

uint16_t cloth_key(int i) {
    if (i >= int(heat_tunic::Outfit::kCount) || !heat_tunic::enabled() || !heat_tunic::owns(heat_tunic::Outfit(i))) return 0;
    return story_items::item_key(heat_tunic::kMod, heat_tunic::info(heat_tunic::Outfit(i)).id);
}
// the mod items for the grid: the ones Link has, the outfits left out (they have their row)
std::vector<uint16_t> grid_items() {
    std::vector<uint16_t> out;
    for (uint16_t k : story_items::owned()) {
        const std::optional<story_items::Item> it = story_items::find(k);
        static const bool all = getenv("WWHD_GEAR_TEST_ALL") != nullptr;  // test aid: the outfits in the grid too
        if (it && (it->pages || all) && out.size() < size_t(kItems)) out.push_back(k);  // shortcut: twelve shown, no paging yet; add pages when a mod set needs more
    }
    return out;
}
uint8_t save_u8(uint32_t off) {
    const uint32_t save = game_progress::save_address();
    return save ? ld8(save + off) : 0;
}

// the selected place's name and description
void describe(const Cell& at, std::string& name, std::string& desc) {
    name.clear(), desc.clear();
    const int i = at.index();
    switch (at.area()) {
    case Area::Clothes:
        if (cloth_key(i)) name = heat_tunic::info(heat_tunic::Outfit(i)).name, desc = heat_tunic::info(heat_tunic::Outfit(i)).description;
        break;
    case Area::Swords:
        if (!sword_item(i, save_u8(kCollectSwords))) break;
        if (i == 0) name = kHeroSwordName.name, desc = kHeroSwordName.description;
        else name = kMasterNames[master_power(save_u8(kCollectSwords))].name, desc = kMasterNames[master_power(save_u8(kCollectSwords))].description;
        break;
    case Area::Shields:
        if (equipment::owns(kShieldIds[i]))
            if (const equipment::Entry* e = equipment::find(kShieldIds[i])) name = e->name, desc = e->description;
        break;
    case Area::Items:
        if (size_t(i) < g_items.size())
            if (const std::optional<story_items::Item> it = story_items::find(g_items[i])) name = it->name, desc = it->description;
        break;
    }
}

Cell place_of(const Cell& at, float& x, float& y) {
    if (at.area() == Area::Items) x = kItemsX + (at.col - kItemCol) * kItemStepX, y = kRowY[0] - at.row * kItemStepY;
    else x = kLeftX + at.col * kStep, y = kRowY[at.row];
    return at;
}

void built(Cpu* c, uint32_t) {
    for (uint16_t& k : g_cloth_key) k = 0;  // a new archive in memory: its slots are empty
    g_hylian_written = false;
    for (uint16_t& k : g_item_key) k = 0;
    g_name_shown.clear(), g_desc_shown.clear(), g_texts_set = false;
    g_tab_dressed = false, g_tabs_root = 0;
    if (const uint32_t p = pane(c, "T_Name")) story_lyt_text::set_capacity(c, p, 48);
    if (const uint32_t p = pane(c, "T_Desc")) story_lyt_text::set_capacity(c, p, 160);
    story_lyt_screen::play(c, g_id, "Breathe");
}

// a place just chosen pops, as the game's icons do
void pop(Cpu* c, const char* fmt, const Cell& at) {
    char nm[16];
    snprintf(nm, sizeof nm, fmt, at.col);
    if (const uint32_t n = pane(c, nm)) {
        const float k = at == g_pop_at && g_pop > 0 ? 1.0f + 0.25f * std::sin(3.14159f * g_pop / 10.0f) : 1.0f;
        st32(n + kPaneScale, f32_as_u32(k)), st32(n + kPaneScale + 4, f32_as_u32(k));
    }
}

bool frame(Cpu* c, uint32_t) {
    const Mode mode = g_mode.load(std::memory_order_relaxed);
    if (!read_menu().items_page) return false;
    place_game_tabs();
    if (!g_tab_dressed) {  // our tab part: purple, "GEAR"
        const uint32_t root = part_root(pane(c, "L_BtnMenu_03"));
        if (root) {
            int done = 0;
            for (const char* n : {"P_Btn_00", "P_Btn_01"})
                if (const uint32_t at = colours_of(game_look::find_pane(root, n), kGameBlack, kGameWhite))
                    memcpy(mem::ptr(at), kTabBlack, 4), memcpy(mem::ptr(at + 4), kTabWhite, 4), done++;
            const uint32_t label = game_look::find_pane(root, "T_Btn_00");
            static const uint8_t kWhite[4] = {255, 255, 255, 255};
            if (const uint32_t at = colours_of(label, kGameLabelBlack, kWhite)) memcpy(mem::ptr(at), kLabelBlack, 4), done++;
            if (label) story_lyt_text::set_capacity(c, label, 12), story_lyt_text::set_text(c, label, "GEAR");
            game_look::set_visible(game_look::find_pane(root, "P_NewMark_00"), false);  // the part's "new" badge
            LOG("[gear] the GEAR tab dressed (%d of 3 colours)", done);
        } else {
            LOG("[gear] the GEAR tab's part has no layout");
        }
        g_tab_dressed = true;
    }
    if (!g_texts_set) {
        text(c, "T_ClothesTitle", "Clothes"), text(c, "T_SwordsTitle", "Swords");
        text(c, "T_ShieldsTitle", "Shields"), text(c, "T_ItemsTitle", "Items");
        g_texts_set = true;
    }
    {
        const bool open = g_open.load(std::memory_order_relaxed);
        const float k = open ? kTabScale * 1.08f : kTabScale;  // the tab of the page shown stands out, as the game's
        story_lyt_screen::set_translate(pane(c, "N_Tab"), 335, open ? kTabY - 16 : kTabY);  // ... and drops a little
        if (const uint32_t t = pane(c, "N_Tab")) st32(t + kPaneScale, f32_as_u32(k)), st32(t + kPaneScale + 4, f32_as_u32(k));
    }
    show(c, "N_TabCursor", mode == Mode::Tab);
    const bool open = g_open.load(std::memory_order_relaxed);
    show(c, "N_Page", open);
    if (!open) return true;  // the tab alone, beside the game's
    const Cell at = g_page.at();
    const bool page = mode == Mode::Page;
    // the clothes
    const int worn = heat_tunic::enabled() ? int(heat_tunic::worn_now()) : -1;
    for (int i = 0; i < kClothes; i++) {
        const uint16_t key = cloth_key(i);
        const bool has = key && icon_into("GearCloth%d_00^l.bflim", i, key, g_cloth_key[i]);
        showf(c, "P_ClothIcon%d", i, has);
        showf(c, "P_ClothWorn%d", i, has && worn == i);
        pop(c, "N_Cloth%d", Cell{i, 0});
        showf(c, "P_ClothDisc%d", i, page && at.area() == Area::Clothes && at.index() == i);
    }
    // the swords and shields: the save's collection bits, the one carried marked
    const uint8_t swords = save_u8(kCollectSwords);
    const uint8_t sword = save_u8(kSelectSword);
    const equipment::Id shield = equipment::worn(equipment::Category::kShield);
    for (int i = 0; i < kSwords; i++) {
        const uint8_t item = sword_item(i, swords);
        const bool has = item != 0;
        showf(c, "P_SwordIcon%d", i, has && i != 1);
        if (i == 1)
            for (int p = 0; p < 3; p++) showf(c, "P_MasterIcon%d", p, has && master_power(swords) == p);  // its power's icon
        pop(c, "N_Sword%d", Cell{i, 1});
        showf(c, "P_SwordWorn%d", i, has && (sword == item || (i == 1 && is_master(sword))));
        showf(c, "P_SwordDisc%d", i, page && at.area() == Area::Swords && at.index() == i);
    }
    for (int i = 0; i < kShields; i++) {
        const bool has = equipment::owns(kShieldIds[i]) && (i != kHylian || hylian_picture());
        showf(c, "P_ShieldIcon%d", i, has);
        pop(c, "N_Shield%d", Cell{i, 2});
        showf(c, "P_ShieldWorn%d", i, has && shield == kShieldIds[i]);
        showf(c, "P_ShieldDisc%d", i, page && at.area() == Area::Shields && at.index() == i);
    }
    // the mod items
    for (int i = 0; i < kItems; i++) {
        const uint16_t key = size_t(i) < g_items.size() ? g_items[i] : 0;
        const bool has = key && icon_into("GearItem%d_00^l.bflim", i, key, g_item_key[i]);
        showf(c, "P_ItemIcon%d", i, has);
        showf(c, "P_ItemDisc%d", i, page && at.area() == Area::Items && at.index() == i);
        const unsigned n = key ? story_items::count(key) : 0;
        char tn[24];
        snprintf(tn, sizeof tn, "T_ItemCount%d", i);
        show(c, tn, has && n > 1);
        if (has && n > 1) text(c, tn, std::to_string(n));
    }
    if (g_pop > 0) g_pop--;
    // the cursor and what it is on
    show(c, "N_Cursor", page);
    std::string name, desc;
    if (page) {
        float x, y;
        place_of(at, x, y);
        story_lyt_screen::set_translate(pane(c, "N_Cursor"), x, y);
        describe(at, name, desc);
    }
    if (name != g_name_shown) text(c, "T_Name", name), g_name_shown = name;
    if (desc != g_desc_shown) text(c, "T_Desc", desc), g_desc_shown = desc;
    show(c, "T_Name", !name.empty()), show(c, "T_Desc", !desc.empty());
    return true;
}

void act(Cpu* c, const Cell& at) {
    const int i = at.index();
    switch (at.area()) {
    case Area::Clothes:
        if (!cloth_key(i) || heat_tunic::worn_now() == heat_tunic::Outfit(i)) return sound(c, "SE_MENU_CANCEL");
        heat_tunic::request_wear(heat_tunic::Outfit(i));
        sound(c, "SE_MENU_ITEM_SET");  // the game's sound when an item goes on a button
        g_pop_at = at, g_pop = 10;
        LOG("[gear] %s chosen", heat_tunic::info(heat_tunic::Outfit(i)).name);
        return;
    case Area::Shields: {  // one Link has: carried from now on (equipment.cpp: Link's shield changes at once)
        const equipment::Id id = kShieldIds[i];
        if (!equipment::owns(id) || equipment::worn(equipment::Category::kShield) == id) return sound(c, "SE_MENU_CANCEL");
        const equipment::Equip r = equipment::equip(id);
        if (r != equipment::Equip::kOk) return LOG("[gear] shield not put on: %s", equipment::equip_name(r)), sound(c, "SE_MENU_CANCEL");
        sound(c, "SE_MENU_ITEM_SET");
        g_pop_at = at, g_pop = 10;
        LOG("[gear] %s chosen", equipment::find(id)->name);
        return;
    }
    case Area::Swords: {  // one Link has: carried from now on (the save's equipment byte)
        const uint32_t save = game_progress::save_address();
        const uint8_t item = !save ? 0 : sword_item(i, ld8(save + kCollectSwords));
        const uint32_t select = kSelectSword;
        if (!item || ld8(save + select) == item) return sound(c, "SE_MENU_CANCEL");
        st8(save + select, item);
        sound(c, "SE_MENU_ITEM_SET");
        g_pop_at = at, g_pop = 10;
        LOG("[gear] %s chosen", i == 0 ? kHeroSwordName.name : "Master Sword");
        return;
    }
    case Area::Items: {
        if (size_t(i) >= g_items.size()) return sound(c, "SE_MENU_CANCEL");
        const uint16_t key = g_items[i];
        const std::optional<story_items::Item> it = story_items::find(key);
        const story_items::Action a = it && it->usable() ? story_items::Action::Use : story_items::Action::Info;
        if (!story_items::act(key, a)) LOG("[gear] item %04X: %s", key, story_items::reason().c_str()), sound(c, "SE_MENU_CANCEL");
        else sound(c, "SE_MENU_DECIDE"), LOG("[gear] item %04X: %s", key, a == story_items::Action::Use ? "used" : "told about");
        return;
    }
    }
}

void put(Cpu* c, const Cell& at, int button) {
    const int i = at.index();
    if (size_t(i) >= g_items.size()) return sound(c, "SE_MENU_CANCEL");
    const uint16_t key = g_items[i];
    // one button at a time, as the game moves its own items between X, Y and R (story_bag.cpp)
    if (story_items::act(key, story_items::Action::Assign, -1) && story_items::act(key, story_items::Action::Assign, button)) {
        LOG("[gear] item %04X on %s", key, button == 0 ? "X" : "Y");
        if (g_after_assign) g_after_assign(c);
        sound(c, "SE_MENU_ITEM_SET");
    } else {
        LOG("[gear] item %04X not put on a button: %s", key, story_items::reason().c_str());
        sound(c, "SE_MENU_CANCEL");
    }
}

void let_go(const input::PadState& p) {
    g_mode = Mode::Off, g_open = false;
    g_swallow.store(p.buttons, std::memory_order_relaxed);  // the button that let go never reaches the game
    g_swallow_stick = true;
}

}  // namespace

bool configure(const std::filesystem::path& cache_dir) {
    if (g_configured) return true;
    std::error_code ec;
    std::filesystem::create_directories(cache_dir, ec);
    const std::filesystem::path desc = cache_dir / (std::string(kLayout) + ".json");
    {
        const std::string want(reinterpret_cast<const char*>(wwhd_gear_tab_layout), wwhd_gear_tab_layout_size);
        std::string have;
        if (std::ifstream f(desc, std::ios::binary); f) have.assign(std::istreambuf_iterator<char>(f), {});
        if (have != want) {
            std::ofstream out(desc, std::ios::binary | std::ios::trunc);
            out.write(want.data(), std::streamsize(want.size()));
            if (!out) return LOG("[gear] can't write %s: no Gear tab", desc.string().c_str()), false;
        }
    }
    g_data = cache_dir.parent_path();
    const std::string archive = lyt_build::build_cached(desc, cache_dir);
    if (archive.empty()) return LOG("[gear] the layout %s can't be built: no Gear tab", kLayout), false;
    story_lyt_screen::Client client;
    client.layout = kLayout;
    client.archive = archive;
    client.owner = "the Gear tab";
    client.order = -2;                 // below the bag's pages and the notebook
    client.draw_hides_cursor = false;  // the game's cursor stays while it is on the game's own
    client.game_archives = {"Cursor_00", "BtnItemIcon_00", "BtnMenu_00", "BtnCollectIcon_00", "MenuItem_00"};
    client.anims = {{"Breathe", "G_Cursor", 0}};
    client.built = built;
    client.frame = frame;
    client.covers = [] { return g_mode.load(std::memory_order_relaxed) != Mode::Off; };
    g_id = story_lyt_screen::add_client(std::move(client));
    if (g_id < 0) return false;
    g_configured = true;
    LOG("[gear] the Gear tab: layout %s (%s)", kLayout, archive.c_str());
    return true;
}

bool configured() { return g_configured; }

void pad(input::PadState& p, Cpu* c) {
    if (!g_configured) return;
    // the left stick counts as the D-pad (the game moves its menu cursor with either)
    uint32_t held = p.buttons;
    if (p.ly < -0.5f) held |= kDown;
    if (p.ly > 0.5f) held |= kUp;
    if (p.lx < -0.5f) held |= kLeft;
    if (p.lx > 0.5f) held |= kRight;
    const uint32_t pressed = held & ~g_prev;
    g_prev = held;
    const Menu m = read_menu();
    Mode mode = g_mode.load(std::memory_order_relaxed);
    if (!m.items_page) g_open = false;
    if (mode != Mode::Off && !m.items_page) {  // the menu closed (or a state load): we let go
        g_mode = Mode::Off, g_open = false;
        LOG("[gear] the item menu's Items page went: the Gear tab lets go");
        return;
    }
    if (mode == Mode::Off) {
        if (const uint32_t s = g_swallow.load(std::memory_order_relaxed)) {
            g_swallow.store(s & p.buttons, std::memory_order_relaxed);
            p.buttons &= ~s;
        }
        if (g_swallow_stick.load(std::memory_order_relaxed)) {
            if (std::abs(p.lx) < 0.3f && std::abs(p.ly) < 0.3f) g_swallow_stick = false;
            else p.lx = p.ly = 0;
        }
        // Right on BOTTLES (nothing to its right): the cursor on GEAR
        if (m.items_page && m.still && m.on_last_tab && (pressed & kRight) && !(pressed & ~kRight)) {
            g_mode = Mode::Tab, g_open = false;  // only the cursor: A opens the page, as on the game's tabs
            g_items = grid_items();
            sound(c, "SE_MENU_CURSOR");
            LOG("[gear] the cursor is on the Gear tab");
            p = input::PadState{};
        }
        return;
    }
    if (pressed & kPlus) {  // + closes the menu, as on the game's tabs
        g_mode = Mode::Off, g_open = false;
        return;
    }
    if (pressed & kB) {  // B too: the game gets it on BOTTLES (its focus all along) and closes the menu
        g_mode = Mode::Off;  // the page stays drawn while the menu closes (g_open: until the Items page goes)
        LOG("[gear] B: the menu closes");
        return;
    }
    if (mode == Mode::Tab) {
        if (pressed & kLeft) {
            let_go(p);
            sound(c, "SE_MENU_CURSOR");
            LOG("[gear] the cursor is back on the game's tabs");
        } else if ((pressed & kA) || ((pressed & kDown) && g_open.load(std::memory_order_relaxed))) {
            if (!g_open.load(std::memory_order_relaxed)) {
                g_items = grid_items();
                g_page.reset();
                g_open = true;
                sound(c, "SE_MENU_TAB_SWITCH");
                LOG("[gear] the Gear page opens (%zu mod items)", g_items.size());
            } else {
                sound(c, "SE_MENU_CURSOR");
            }
            g_mode = Mode::Page;
        } else if (pressed & kDown) {  // GEAR only had the cursor: down into the Items page, from BOTTLES as the game goes
            g_mode = Mode::Off;
            LOG("[gear] the cursor goes down into the Items page");
            return;  // the game gets the press
        }
    } else {
        const Step s = g_page.input(pressed);
        switch (s.kind) {
        case Step::Kind::Moved:
            sound(c, "SE_MENU_CURSOR");
            if (trace()) LOG("[gear] cursor at %d,%d", g_page.at().col, g_page.at().row);
            break;
        case Step::Kind::ToTab: g_mode = Mode::Tab, sound(c, "SE_MENU_CURSOR"); break;
        case Step::Kind::Act: act(c, g_page.at()); break;
        case Step::Kind::PutX: put(c, g_page.at(), 0); break;
        case Step::Kind::PutY: put(c, g_page.at(), 1); break;
        case Step::Kind::Blocked: case Step::Kind::None: break;
        }
    }
    p = input::PadState{};  // the game sees an idle controller while the tab or page has the cursor
}

void mute(input::PadState& p) {
    if (g_mode.load(std::memory_order_relaxed) != Mode::Off) {
        const bool plus = (p.buttons & kPlus) != 0;
        p = input::PadState{};
        if (plus) p.buttons = kPlus;
        return;
    }
    if (const uint32_t s = g_swallow.load(std::memory_order_relaxed)) p.buttons &= ~s;
    if (g_swallow_stick.load(std::memory_order_relaxed)) p.lx = p.ly = 0;
}

void set_after_assign(void (*after)(Cpu*)) { g_after_assign = after; }

void state_loaded() {
    g_mode = Mode::Off, g_open = false, g_page.reset(), g_pop = 0;
    for (uint16_t& k : g_cloth_key) k = 0;
    for (uint16_t& k : g_item_key) k = 0;
    g_name_shown.clear(), g_desc_shown.clear(), g_texts_set = false;
    g_tab_dressed = false, g_tabs_root = 0;
}

}  // namespace gear_tab
