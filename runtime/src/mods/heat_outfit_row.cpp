// The Heat tunic mod's outfit row on the Items page (heat_outfit_row.h): the layout, the game's focus and input.
#include "heat_outfit_row.h"

#include <atomic>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <optional>
#include <string>

#include "game_look.h"
#include "game_settings_entry.h"
#include "gfx/renderer.h"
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

// the layout description (runtime/assets/heat_tunic/HeatOutfits_00.json, embedded by cmake/EmbedBytes.cmake)
extern const unsigned char wwhd_heat_outfits_layout[];
extern const unsigned long wwhd_heat_outfits_layout_size;

namespace heat_outfit_row {
namespace {

constexpr const char* kLayout = "HeatOutfits_00";
constexpr uint32_t kIconSize = 128;  // the layout's picture slots
constexpr float kStep = 104;         // between places (tools/story_mods/make_outfit_row_layout.py)
// the in-game UI and its item menu (game_settings_page.cpp): the state Menu with no bag window is the Items page
const uint32_t kIngameUi = GD(0x101F8344), kStateMenu = GD(0x1049ECB0);
const uint32_t kEvents = GD(0x101F4FF0);  // the menus' event manager (its focus +0x70, elements via +4)
constexpr uint32_t kUiCurrentState = 0x18, kUiPendingState = 0x14, kUiItemScreen = 0x17C, kMenuWindowMode = 0x54;
// an element's neighbours: +0x38 + 4 * direction; 3 is Down (a trace of the Items page: the ITEMS tab and Save
// link 3 to the element below, the bottom bottle doesn't; 0 is Up)
constexpr uint32_t kLinks = 0x38, kLinkDown = 3;

story_lyt_screen::Id g_id = -1;
bool g_configured = false;
Row g_row;
game_settings_page::EntryFocus g_entry;     // Down from an item with nothing below it
std::atomic<bool> g_show{false};            // the Items page stands with the row (pad() decides, frame() draws)
std::atomic<bool> g_focused{false};
std::atomic<bool> g_swallow_stick{false};   // ... and the stick, until it is back in the middle
std::atomic<uint32_t> g_swallow{0};         // buttons held when the row let go: the game gets them once released
uint32_t g_prev = 0;
unsigned g_owned = 0;                       // bit per outfit Link has (game thread)
uint16_t g_slot_key[kSlots] = {};           // the item each picture slot holds (0: none written)
std::string g_name_shown;

bool trace() {
    static const bool on = [] { const char* e = getenv("WWHD_OUTFIT_TRACE"); return e && *e == '1'; }();
    return on;
}
bool object(uint32_t p, uint32_t size) { return (p & 3) == 0 && p >= mem::kMem2Start && p <= mem::kMem2End - size; }

// the focused element's part: the first "L_" pane up its pane's ancestry (L_BtnItemIcon_12, L_MenuSave_00, ...)
std::string part_name(uint32_t receiver) {
    for (uint32_t pane = ld32(receiver + 0x18), depth = 0; pane && game_look::guest_pointer(pane) && depth < 24; pane = ld32(pane + 0xC), ++depth) {
        std::string name = game_look::pane_name(pane);
        if (name.rfind("L_", 0) == 0) return name;
    }
    return std::string();
}

struct Menu {
    bool items_page = false, still = false;
    uint32_t items = 0, receiver = 0, selected = 0;
    bool down_neighbour = true;  // fail closed unless the focus links are readable
};
Menu read_menu() {
    Menu m;
    const uint32_t ui = ld32(kIngameUi);
    if (!object(ui, 0x24C)) return m;
    const uint32_t current = ld32(ui + kUiCurrentState);
    const uint32_t descriptor = object(current, 12) ? ld32(current + 8) : ld32(ui + kUiPendingState);
    m.items = ld32(ui + kUiItemScreen);
    const uint32_t window = object(m.items, 0x58) ? ld32(m.items + kMenuWindowMode) : ~0u;
    m.items_page = descriptor == kStateMenu && window >= 3 && window != ~0u;
    if (!m.items_page) return m;
    m.still = object(m.items, 0x97) && ld8(m.items + 0x95) && !ld8(m.items + 0x96);
    m.selected = object(m.items, 0x5C) ? ld32(m.items + 0x58) : 0;
    const uint32_t events = ld32(kEvents);
    if (!object(events, 0xE4)) return m;
    const uint32_t r = ld32(events + 0x70);
    if (!object(r, 0x60) || ld32(r + 0xC) != events) return m;
    m.receiver = r;
    m.down_neighbour = ld32(r + kLinks + 4 * kLinkDown) != 0;
    if (trace()) {
        static uint32_t last = 0;
        if (r != last) {
            last = r;
            std::string links;
            for (uint32_t d = 0; d < 8; d++) links += ld32(r + kLinks + 4 * d) ? " 1" : " 0";
            LOG("[outfits] focus %08X %s, its links (up, clockwise):%s", r, part_name(r).c_str(), links.c_str());
        }
    }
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

// an outfit's picture in its slot texture (once per item); false if it can't be shown
bool icon_into(int slot) {
    const uint16_t key = story_items::item_key(heat_tunic::kMod, heat_tunic::info(heat_tunic::Outfit(slot)).id);
    if (g_slot_key[slot] == key) return true;
    const std::optional<story_items::Item> it = story_items::find(key);
    if (!it) return false;
    try {
        const std::filesystem::path path(it->icon_path);
        const guestmods::hud::Pixels px = guestmods::hud::load_png(path.parent_path(), path.filename().string());
        std::vector<uint8_t> rgba = heat_tunic::fit_icon(px.width, px.height, px.rgba, int(kIconSize));
        if (px.width < kIconSize && px.height < kIconSize) {  // a small picture (the mod's own drawing): grown
            story_notebook::art::Bitmap b;
            b.width = int(px.width), b.height = int(px.height), b.rgba = px.rgba;
            const story_notebook::art::Bitmap big = story_notebook::art::resized(b, int(kIconSize), int(kIconSize));
            rgba = big.rgba;
        }
        const std::string file = "OutfitIcon" + std::to_string(slot) + "_00^l.bflim";
        if (rgba.empty() || !story_lyt_screen::set_texture_pixels(g_id, file, rgba.data(), kIconSize, kIconSize)) {
            LOG("[outfits] %s: its picture not written into %s", it->name.c_str(), file.c_str());
            return false;
        }
    } catch (const std::exception& e) {
        LOG("[outfits] %s: its picture can't be read: %s", it->name.c_str(), e.what());
        return false;
    }
    g_slot_key[slot] = key;
    return true;
}

void built(Cpu* c, uint32_t) {
    for (uint16_t& k : g_slot_key) k = 0;  // a new archive in memory: its slots are empty
    g_name_shown.clear();
    if (const uint32_t p = pane(c, "T_Name")) story_lyt_text::set_capacity(c, p, 48);
    story_lyt_screen::play(c, g_id, "Breathe");
}

bool frame(Cpu* c, uint32_t) {
    if (!g_show.load(std::memory_order_relaxed)) return false;
    const bool focused = g_row.focused();
    const int worn = int(heat_tunic::worn_now());
    for (int i = 0; i < kSlots; i++) {
        const bool has = (g_owned >> i & 1) != 0;
        char name[16];
        snprintf(name, sizeof name, "P_Icon%d", i);
        show(c, name, has && icon_into(i));
        snprintf(name, sizeof name, "P_Worn%d", i);
        show(c, name, has && worn == i);
        snprintf(name, sizeof name, "P_Disc%d", i);
        show(c, name, focused && g_row.cursor() == i);
    }
    show(c, "N_Cursor", focused);
    show(c, "T_Name", focused);
    if (focused) {
        story_lyt_screen::set_translate(pane(c, "N_Cursor"), (g_row.cursor() - 1) * kStep, 0);
        const std::string text = heat_tunic::info(heat_tunic::Outfit(g_row.cursor())).name;
        if (text != g_name_shown)
            if (const uint32_t p = pane(c, "T_Name")) story_lyt_text::set_text(c, p, text), g_name_shown = text;
    }
    return true;
}

}  // namespace

bool configure(const std::filesystem::path& cache_dir) {
    if (g_configured) return true;
    if (!heat_tunic::enabled()) return false;
    std::error_code ec;
    std::filesystem::create_directories(cache_dir, ec);
    const std::filesystem::path desc = cache_dir / (std::string(kLayout) + ".json");
    {
        const std::string want(reinterpret_cast<const char*>(wwhd_heat_outfits_layout), wwhd_heat_outfits_layout_size);
        std::string have;
        if (std::ifstream f(desc, std::ios::binary); f) have.assign(std::istreambuf_iterator<char>(f), {});
        if (have != want) {
            std::ofstream out(desc, std::ios::binary | std::ios::trunc);
            out.write(want.data(), std::streamsize(want.size()));
            if (!out) return LOG("[outfits] can't write %s: no outfit row", desc.string().c_str()), false;
        }
    }
    const std::string archive = lyt_build::build_cached(desc, cache_dir);
    if (archive.empty()) return LOG("[outfits] the layout %s can't be built: no outfit row", kLayout), false;
    story_lyt_screen::Client client;
    client.layout = kLayout;
    client.archive = archive;
    client.owner = "the Heat tunic's outfit row";
    client.order = -2;                 // below the bag's pages and the notebook
    client.draw_hides_cursor = false;  // the game's cursor stays while it is on the game's items
    client.game_archives = {"Cursor_00", "BtnItemIcon_00"};
    client.anims = {{"Breathe", "G_Cursor", 0}};
    client.built = built;
    client.frame = frame;
    client.covers = [] { return g_focused.load(std::memory_order_relaxed); };
    g_id = story_lyt_screen::add_client(std::move(client));
    if (g_id < 0) return false;
    g_configured = true;
    LOG("[outfits] the outfit row on the Items page: layout %s (%s)", kLayout, archive.c_str());
    return true;
}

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
    unsigned owned = 0;
    for (int i = 0; i < kSlots; i++)
        if (heat_tunic::owns(heat_tunic::Outfit(i))) owned |= 1u << i;
    g_owned = owned;
    const Menu m = read_menu();
    g_show = m.items_page && owned;
    if (!g_row.focused()) {
        if (const uint32_t s = g_swallow.load(std::memory_order_relaxed)) {
            g_swallow.store(s & p.buttons, std::memory_order_relaxed);
            p.buttons &= ~s;
        }
        if (g_swallow_stick.load(std::memory_order_relaxed)) {
            if (std::abs(p.lx) < 0.3f && std::abs(p.ly) < 0.3f) g_swallow_stick = false;
            else p.lx = p.ly = 0;
        }
        game_settings_page::EntryPosition at;
        at.menu = m.items, at.receiver = m.receiver, at.selected = m.selected;
        // the Down goes to the game; only when its focus has nothing below and stays put does the row take it
        if (g_entry.update(g_show && m.still, (held & kDown) != 0, m.down_neighbour, at, render::frame_count()) && g_row.enter(owned)) {
            g_focused = true;
            sound(c, "SE_MENU_CURSOR");
            LOG("[outfits] the cursor is on the outfit row");
        }
        return;
    }
    if (!m.items_page) {  // the page went (the menu closed, a tab, a state load): the row lets go
        g_row.leave(), g_entry.clear(), g_focused = false;
        return;
    }
    const Step s = g_row.input(pressed, owned);
    switch (s.kind) {
    case Step::Kind::Moved: sound(c, "SE_MENU_CURSOR"); break;
    case Step::Kind::Blocked: break;
    case Step::Kind::Wear:
        if (heat_tunic::worn_now() == heat_tunic::Outfit(s.slot)) {
            sound(c, "SE_MENU_CANCEL");
        } else {
            heat_tunic::request_wear(heat_tunic::Outfit(s.slot));
            sound(c, "SE_MENU_DECIDE");
            LOG("[outfits] %s chosen on the row", heat_tunic::info(heat_tunic::Outfit(s.slot)).name);
        }
        break;
    case Step::Kind::Leave:
        g_entry.clear(), g_focused = false;
        g_swallow.store(p.buttons, std::memory_order_relaxed);  // the B / Up never reaches the game
        g_swallow_stick = true;
        sound(c, "SE_MENU_CURSOR");
        LOG("[outfits] the cursor is back on the game's items");
        break;
    case Step::Kind::None: break;
    }
    p = input::PadState{};  // the game sees an idle controller while the row has the cursor
}

void mute(input::PadState& p) {
    if (g_focused.load(std::memory_order_relaxed)) {
        p = input::PadState{};
        return;
    }
    if (const uint32_t s = g_swallow.load(std::memory_order_relaxed)) p.buttons &= ~s;
    if (g_swallow_stick.load(std::memory_order_relaxed)) p.lx = p.ly = 0;
}

void state_loaded() {
    g_row.leave(), g_entry.clear();
    g_focused = false, g_show = false;
    for (uint16_t& k : g_slot_key) k = 0;
    g_name_shown.clear();
}

}  // namespace heat_outfit_row
