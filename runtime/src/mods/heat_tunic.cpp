// SPDX-License-Identifier: MPL-2.0
// Built-in mod "Heat tunic" (heat_tunic.h): the outfits, the chieftain's gift and the burn, on the game thread.
#include "heat_tunic.h"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <filesystem>

#include "../runtime.h"
#include "../savestate.h"
#include "../screenshot.h"
#include "game_progress_host.h"
#include "guest_png.h"
#include "guest_addr.h"
#include "link_appearance.h"
#include "play_context.h"
#include "story_items.h"
#include "story_mail.h"
#include "story_notebook.h"
#include "story_store.h"

namespace heat_tunic {
namespace {
std::atomic<bool> g_on{[] { const char* e = std::getenv("WWHD_MOD_HEAT_TUNIC"); return e && *e == '1'; }()};

const uint32_t kGame = GD(0x1046F0B0);               // g_dComIfG_gameInfo
const uint32_t kStage = kGame + 0x5134;              // the stage in play (char[8])
const uint32_t kItemLife = kGame + 0x5B44;           // mItemLifeCount: hearts the game adds or takes (quarters)
const uint32_t kPlayer = kGame + 0x5B2C;             // mPlayerInfo[0].mpPlayer
const uint32_t kEmitterKind = GD(0x101CEF16);        // Link's damage emitter: 0 flame (3 none)
const uint32_t kEmitterTimer = GD(0x101CEF14);       // ... its frames left (setDamageFlameEmitter: 100)
const uint32_t kSetFlame = GC(0x023F93FC);           // daPy_lk_c::setDamageFlameEmitter
const uint32_t kBm1GetMsg = GC(0x0220269C);          // daNpc_Bm1_c::getMsg (the chieftain's first message)
const uint32_t kPlayerInit = GC(0x02410BE8);         // daPy_lk_c::playerInit (reads the hero's clothes bit)
constexpr uint32_t kSaveLife = 0x02;                 // save_address(): dSv_player_c, its life (u16, quarters)
constexpr uint32_t kHeroClothes = 0x624 + 0x2A;      // ... its event bit 0x2A80, "has the hero's clothes"
constexpr uint8_t kHeroClothesBit = 0x80;
// daPy_lk_c, the island clothes: flag 0x8 of its kept flags (the hat and hair shown, read when Link is drawn), and
// the body's texture entries (0x24 bytes each, the first the texture) swapped between the model's materials
// (+0x454: count, +8 the entries' list) and the actor's stash (+0x48C, 10 entries), as playerInit does them
constexpr uint32_t kPlayerFlags = 0x3BC, kCasualFlag = 0x8, kClothesEntries = 0x454, kClothesStash = 0x48C;
constexpr uint32_t kClothesCount = 10, kClothesEntry = 0x24;

void (*g_original)(Cpu*, uint32_t) = nullptr;
bool g_declared = false, g_installed = false;
Burn g_burn;
Giver g_giver;
uint32_t g_armed = 0;                             // the chieftain's message carrying our box (0 none)
int g_unused = 0;                                 // logic steps it has been armed with no talk
std::atomic<uint8_t> g_worn{uint8_t(Outfit::kHero)};  // the outfit worn, for playerInit
std::atomic<uint8_t> g_wear_request{0};  // request_wear: the outfit + 1, 0 none

std::string stage_now() {
    char s[9] = {};
    for (int i = 0; i < 8; i++) s[i] = char(ld8(kStage + i));
    return s;
}
bool write_file(const std::filesystem::path& path, const std::vector<uint8_t>& bytes) {
    FILE* f = std::fopen(path.string().c_str(), "wb");
    if (!f) return false;
    const bool ok = std::fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size();
    return std::fclose(f) == 0 && ok;
}

// daNpc_Bm1_c::getMsg: while Link has no tunic, the chieftain's talk in the Aerie starts with our box
void bm1_get_msg(Cpu* c) {
    g_original(c, kBm1GetMsg);
    const uint32_t number = c->r[3];
    if (!enabled() || g_armed || !number || stage_now() != kGiverStage || owns(Outfit::kHeat) || !story_mail::can_say())
        return;
    story_mail::say_before(number, &chieftain_lines());
    g_armed = number, g_unused = 0;
    LOG("[heat] the chieftain's message %X starts with the heat tunic's box", number);
}

// daPy_lk_c::playerInit: the island clothes when the Pajamas are worn (the game makes Link casual while the
// hero's clothes bit is clear; it is put back at once, so no other actor sees it)
void player_init(Cpu* c) {
    const uint32_t save = game_progress::save_address();
    const bool flip = enabled() && save && (ld8(save + kHeroClothes) & kHeroClothesBit) &&
                      casual(Outfit(g_worn.load(std::memory_order_relaxed)));
    if (flip) st8(save + kHeroClothes, ld8(save + kHeroClothes) & ~kHeroClothesBit);
    g_original(c, kPlayerInit);
    if (flip) st8(save + kHeroClothes, ld8(save + kHeroClothes) | kHeroClothesBit), LOG("[heat] Link is made in his pajamas");
}

// a new outfit on (the model's clothes change in service, once Link is back in play)
void put_on(Outfit o) {
    story_mail::Book book = story_store::book();
    if (!wear(book, o)) return LOG("[heat] the outfit could not be kept (no room in the save's story record)");
    g_worn = uint8_t(o);
    LOG("[heat] %s", info(o).put_on);
    ss::notice(info(o).put_on);
}
}  // namespace

bool owns(Outfit o) { return story_items::count(kMod, info(o).id) > 0; }
Outfit worn_now() { return Outfit(g_worn.load(std::memory_order_relaxed)); }
void request_wear(Outfit o) { g_wear_request.store(uint8_t(o) + 1, std::memory_order_relaxed); }

bool enabled() { return g_on.load(std::memory_order_relaxed); }
void set_enabled(bool on) {
    g_on.store(on, std::memory_order_relaxed);
    if (!on) link_appearance::set_tunic_override(0);
    LOG("[heat] heat tunic %s", on ? "on" : "off");
}

void declare(const std::string& dir) {
    if (!enabled() || g_declared) return;
    const std::filesystem::path root = std::filesystem::path(dir) / kMod;
    std::error_code ec;
    std::filesystem::create_directories(root, ec);
    for (uint8_t i = 0; i < uint8_t(Outfit::kCount); i++) {
        const OutfitInfo& o = info(Outfit(i));
        story_notebook::ManifestItem m;
        m.id = o.id, m.name = o.name, m.description = o.description, m.icon = std::string(o.id) + ".png";
        m.pages = false;  // never in the Delivery Bag: the outfits have their own row on the Items page (heat_outfit_row.cpp)
        if (Outfit(i) == Outfit::kHeat) m.held_model = kMod, m.hold_up = true;  // Link holds it up when he gets it
        std::vector<uint8_t> px;
        if (std::filesystem::exists(root / "pictures" / m.icon, ec)) {  // the player's own picture for it
            try {
                const guestmods::hud::Pixels own = guestmods::hud::load_png(root / "pictures", m.icon);
                px = fit_icon(own.width, own.height, own.rgba, kRowIcon);  // the row's size: sharp there
                LOG("[heat] %s: the picture pictures/%s (%ux%u)", o.name, m.icon.c_str(), own.width, own.height);
            } catch (const std::exception& e) { LOG("[heat] %s: pictures/%s is not used: %s", o.name, m.icon.c_str(), e.what()); }
        }
        const int size = px.empty() ? kIcon : kRowIcon;
        if (px.empty()) px = icon(Outfit(i));
        std::vector<uint8_t> png;  // with alpha: the row draws the picture's own shape
        std::string why;
        if (!screenshot::encode_png_rgba(size, size, px.data(), png) || !write_file(root / m.icon, png) ||
            !story_items::define(kMod, root.string(), m, why))
            return LOG("[heat] the outfit items are not available: %s", why.empty() ? "their pictures could not be written" : why.c_str());
    }
    story_items::note_import(), story_notebook::note_import(), story_mail::note_import();
    g_declared = true;
    LOG("[heat] the outfits are items (their row on the Items page)");
}

void install(void (*original)(Cpu*, uint32_t), void (*replace)(uint32_t, void (*)(Cpu*))) {
    if (!enabled() || !g_declared || g_installed) return;
    g_original = original;
    replace(kBm1GetMsg, bm1_get_msg);
    replace(kPlayerInit, player_init);
    g_installed = true;
}

void service(Cpu* c) {
    if (!enabled()) return;
    static const bool wanted = (mods::play_context_want(true), true);
    (void)wanted;
    const uint32_t save = game_progress::save_address();
    const std::string stage = stage_now();
    const mods::playctx::PlayContext ctx = mods::play_context();
    if (!save || !ctx.has(mods::playctx::kInGame) || !g_installed || !story_store::ready()) {
        static int last = -1;  // why the mod waits, once per change (a playtest without outfits says which)
        const int why = (save ? 0 : 1) | (ctx.has(mods::playctx::kInGame) ? 0 : 2) | (g_installed ? 0 : 4) | (story_store::ready() ? 0 : 8);
        if (why != last) last = why, LOG("[heat] waiting:%s%s%s%s", why & 1 ? " no save" : "", why & 2 ? " not in game" : "",
                                         why & 4 ? " hooks not installed" : "", why & 8 ? " no story record" : "");
        g_burn = {}, g_giver = {}, g_unused = 0;
        link_appearance::set_tunic_override(0);
        return;
    }
    // the clothes Link has: the hero's and the island's once the game gave him the hero's clothes
    if (ld8(save + kHeroClothes) & kHeroClothesBit)
        for (Outfit o : {Outfit::kHero, Outfit::kPajamas})
            if (!owns(o)) story_items::give(kMod, info(o).id, 1, "his clothes", false);
    if (std::getenv("WWHD_TEST_HEAT_TUNIC_GIVE"))  // test aid: all three outfits, as if the chieftain had given the tunic
        for (Outfit o : {Outfit::kHero, Outfit::kHeat, Outfit::kPajamas})
            if (!owns(o)) story_items::give(kMod, info(o).id, 1, "test", false);

    // the chieftain's talk with our box: the tunic once it ends
    const bool talking = ctx.has(mods::playctx::kEvent);  // the talk is an event (mPtTalk is kept after it)
    if (g_armed && talking != g_giver.talked) LOG("[heat] the chieftain's talk %s", talking ? "starts" : "ends");
    if (talk_ended(g_giver, g_armed != 0, talking)) {
        const bool shown = story_mail::said();
        story_mail::unsay();
        g_armed = 0;
        if (shown && !owns(Outfit::kHeat)) {
            story_items::give(kMod, info(Outfit::kHeat).id, 1, "the Rito chieftain");
            LOG("[heat] the Rito chieftain gave Link the heat tunic; kept when the game saves");
        }
    } else if (g_armed && !talking && !g_giver.talked) {
        // looked up without a talk (the line is looked up a little before the talk partner is set): let go
        if (++g_unused > 60) story_mail::unsay(), g_armed = 0, LOG("[heat] the chieftain's message was not shown in a talk");
    }
    if (talking) g_unused = 0;

    // the outfit worn (an outfit not owned, e.g. the mod's items gone: the hero's clothes)
    const story_mail::Book book = story_store::book();
    Outfit o = worn(book);
    if (!owns(o)) o = Outfit::kHero;
    const uint8_t asked = g_wear_request.exchange(0, std::memory_order_relaxed);  // the outfit row's A
    for (uint8_t i = 0; i < uint8_t(Outfit::kCount); i++)
        if ((story_items::used(kMod, info(Outfit(i)).id) > 0 || asked == i + 1) && Outfit(i) != o && owns(Outfit(i))) {
            put_on(Outfit(i));
            o = Outfit(i);
        }
    g_worn = uint8_t(o);
    link_appearance::set_tunic_override(o == Outfit::kHeat ? kRed : 0);
    // the clothes, once the game gave Link the hero's (before that he has only his own): the model's flag, no reload
    if (const uint32_t link = ld32(kPlayer); link && ctx.has(mods::playctx::kInPlay) && (ld8(save + kHeroClothes) & kHeroClothesBit)) {
        const uint32_t flags = ld32(link + kPlayerFlags);
        if (bool(flags & kCasualFlag) != casual(o)) {
            st32(link + kPlayerFlags, flags ^ kCasualFlag);
            const uint32_t list = ld32(link + kClothesEntries);
            const uint32_t n = std::min(ld32(list), kClothesCount), entries = ld32(list + 8);
            for (uint32_t i = 0; i < n; i++)
                for (uint32_t k = 0, a = ld32(entries + 4 * i), b = link + kClothesStash + kClothesEntry * i; k < kClothesEntry; k += 4) {
                    const uint32_t w = ld32(a + k);
                    st32(a + k, ld32(b + k)), st32(b + k, w);
                }
            LOG("[heat] Link is now in his %s", casual(o) ? "pajamas" : "hero's clothes");
        }
    }

    // the burn
    const bool hot = hot_stage(stage.c_str());
    const Step s = step(g_burn, hot, o == Outfit::kHeat, ctx.has(mods::playctx::kInPlay));
    if (s.warn) {
        LOG("[heat] %s is too hot without the heat tunic: Link burns in %d s", stage.c_str(), kGrace / 30);
        ss::notice(owns(Outfit::kHeat) ? "It's scorching in here! Put on the Heat Tunic, or Link will catch fire."
                                       : "It's scorching in here! Without heat protection Link will catch fire.");
    }
    const uint32_t link = ld32(kPlayer);
    if (s.burning && link) {
        if (ld16(kEmitterKind) != 0) {  // not burning yet (or the flame went out): the game's own fire on Link
            Cpu k = *c;
            guest_call(&k, kSetFlame, {link});
            LOG("[heat] Link catches fire in %s", stage.c_str());
        }
        st16(kEmitterTimer, 100);  // kept lit
    }
    if (s.hurt && ld16(save + kSaveLife) > 0) {
        stf32(kItemLife, ldf32(kItemLife) - 1.0f);
        LOG("[heat] burning: -1/4 heart (life %u)", unsigned(ld16(save + kSaveLife)));
    }
}

}  // namespace heat_tunic
