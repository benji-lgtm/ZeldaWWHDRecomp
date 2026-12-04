// SPDX-License-Identifier: MPL-2.0
// Equipment (equipment.h) on the game thread: the save's own gear read as Facts, the grant and equip paths, the
// Heat tunic's outfits as tunics, our tunics' colours, the carried shield, and the incoming-damage site
// (daPy_lk_c::setDamagePoint).
//
// Shields switch at once: daPy_lk_c::createHeap always makes both shield models (+0xE84 the Hero's, +0xE88 the
// Mirror), and daPy_lk_c::setItemModel (02403C24) picks the one drawn (+0xE80) each step from the carried shield
// byte, the same byte the Mirror Shield's light reads. Writing that byte is the whole switch.
//
// The Hylian Shield carries the Hero's Shield's byte (0x3B), so the game's collision, blocking and poses are the
// Hero's Shield's. With its own model (set_shield_model, the player's, prepared at start-up) that model is loaded the
// way the held item models are (story_item_models.cpp create) and drawn in the place of the shield model (+0xE80):
// daPy_lk_c::entryDLSetLight and entryHDPacket get ours, with the game shield's matrix.
#include "equipment.h"

#include <atomic>
#include <cstdlib>
#include <cstring>

#include "../runtime.h"
#include "../interp.h"
#include "../savestate.h"
#include "game_progress_host.h"
#include "guest_addr.h"
#include "heat_tunic.h"
#include "link_appearance.h"
#include "play_context.h"
#include "story_items.h"
#include "story_store.h"

namespace equipment {
namespace {
const uint32_t kPlayer = GD(0x1046F0B0) + 0x5B2C;  // g_dComIfG_gameInfo.mPlayerInfo[0].mpPlayer
const uint32_t kSetDamagePoint = GC(0x023F51D0);   // daPy_lk_c::setDamagePoint(f32): f1 added to mItemLifeCount
// the save (game_progress::save_address(), dSv_player_c; gear_tab.cpp, cheats.cpp, heat_tunic.cpp)
constexpr uint32_t kSelectShield = 0x0F, kCollectShields = 0xB5, kItems = 0x3C, kSlots = 21, kEvents = 0x624;
constexpr uint32_t kLife = 0x02;  // u16, quarters
constexpr uint16_t kHeroClothesEvent = 0x2A80;

void (*g_original)(Cpu*, uint32_t) = nullptr;
bool g_installed = false;
Effects g_effects;
Id g_tint_worn = Id::kNone;            // our tunic whose colour is on Link
heat_tunic::Outfit g_last_outfit = heat_tunic::Outfit::kHero;

// the Hylian Shield's model: a guest record (part of save states) magic, heap, model, failed, load phase, name, safe
const uint32_t kEntryDLSetLight = GC(0x023D8DF0), kEntryHDPacket = GC(0x023D9340);
constexpr uint32_t kShieldModel = 0xE80;  // daPy_lk_c: the shield model drawn
constexpr uint32_t kModelMagic = 0x48534D31, kHeap = 4, kModel = 8, kFailed = 12, kPhase = 16, kName = 32, kSafe = 128,
                   kAreaBytes = 144;
std::string g_shield_archive;
uint32_t g_area = 0;
std::atomic<bool> g_release{false};
bool g_hylian_worn = false;

bool event(uint32_t save, uint16_t e) { return ld8(save + kEvents + (e >> 8)) & (e & 0xFF); }
Facts facts() {
    Facts f;
    const uint32_t save = game_progress::save_address();
    if (!save) return f;
    f.shields_had = ld8(save + kCollectShields) & 3;
    f.shield_worn = ld8(save + kSelectShield);
    f.heros_clothes = event(save, kHeroClothesEvent);
    f.goron_tunic = heat_tunic::enabled() && heat_tunic::owns(heat_tunic::Outfit::kHeat);
    f.event = [save](uint16_t e) { return event(save, e); };
    f.slot = [save](int s) { return s >= 0 && unsigned(s) < kSlots && ld8(save + kItems + s) != 0xFF; };
    return f;
}
// the tunic the game or the Heat tunic has on Link
Id outfit(const Facts& f) {
    if (heat_tunic::enabled()) {
        switch (heat_tunic::worn_now()) {
            case heat_tunic::Outfit::kHeat: return Id::kGoronTunic;
            case heat_tunic::Outfit::kPajamas: return Id::kPajamas;
            default: break;
        }
    }
    return f.heros_clothes ? Id::kHerosTunic : Id::kNone;
}
bool busy() {
    const mods::playctx::PlayContext ctx = mods::play_context();
    return !ctx.has(mods::playctx::kInGame) || ctx.has(mods::playctx::kEvent);  // the menu is fine: applied after it
}

bool span(uint32_t p, uint32_t n) { return p >= 0x10000000u && p < 0x68000000u && n <= 0x68000000u - p; }
uint32_t free_space(Cpu* c, uint32_t heap) {
    if (!span(heap, 0x30)) return 0;
    const uint32_t vt = ld32(heap + 0xC);
    if (!span(vt, 0x78)) return 0;
    const uint32_t fn = ld32(vt + 0x74);
    return fn ? guest_call(c, fn, {heap}) : 0;
}
uint32_t shield_model() { return g_area && ld32(g_area) == kModelMagic ? ld32(g_area + kModel) : 0; }
void shield_failed(const char* why) {
    st32(g_area + kFailed, 1);
    LOG("[equip] the Hylian Shield's model did not load (%s): it is drawn as the Hero's Shield", why);
}
// story_item_models.cpp create(): the archive through the game's resource loader, the model in its own solid heap
void load_shield(Cpu* c) {
    if (ld32(g_area + kFailed) || shield_model()) return;
    const uint32_t phase = guest_call(c, GC(0x02520460), {g_area + kPhase, g_area + kName});
    if (phase != 4) {
        if (phase >= 5) shield_failed("its archive");
        return;
    }
    st32(g_area + kSafe, g_area + kName);
    st32(g_area + kSafe + 4, GD(0x10012504));
    const uint32_t data = guest_call(c, GC(0x026066C4), {ld32(GD(0x101F4F28)), g_area + kSafe, 1});
    if (!data) return shield_failed("its model data");
    const uint32_t old = guest_call(c, GC(0x027EC230)), saved_heap = ld32(GD(0x101F4754)), saved_align = ld32(GD(0x101F4758));
    const uint32_t parent = guest_call(c, GC(0x025E2FBC));
    if (free_space(c, parent) < 0x140000) return shield_failed("memory");
    const uint32_t heap = guest_call(c, GC(0x025E33A8), {0x40000, parent, 32});
    uint32_t model = 0;
    if (heap) {
        guest_call(c, GC(0x027EC220), {heap});
        model = guest_call(c, GC(0x025E38E0), {data, 0x80000});
        guest_call(c, GC(0x027EC220), {old});
    }
    st32(GD(0x101F4754), saved_heap);
    st32(GD(0x101F4758), saved_align);
    if (!model) {
        if (heap) guest_call(c, GC(0x025E3868), {heap});
        return shield_failed("its model");
    }
    st32(g_area + kHeap, heap);
    st32(g_area + kModel, model);
    st32(g_area, kModelMagic);
    LOG("[equip] the Hylian Shield's model is ready");
}
// story_item_models.cpp release(): false while the model is still in a draw list (next step again)
bool release_shield(Cpu* c) {
    if (const uint32_t model = shield_model()) {
        if (!span(model, 0x144)) return false;
        const uint32_t count = ld32(model + 0x128), packets = ld32(model + 0x12C);
        if (count > 64 || (count && !span(packets, count * 0xAC))) return false;
        for (uint32_t i = 0; i < count; ++i)
            if (ld32(packets + i * 0xAC + 0x94)) return false;
    }
    if (ld32(g_area + kPhase + 4) == 1) {  // a load in flight ends first
        guest_call(c, GC(0x02520460), {g_area + kPhase, g_area + kName});
        if (ld32(g_area + kPhase + 4) == 1) return false;
    }
    const uint32_t heap = ld32(g_area + kHeap);
    st32(g_area, 0);
    st32(g_area + kModel, 0);
    st32(g_area + kHeap, 0);
    if (heap && span(heap, 0x30)) guest_call(c, GC(0x025E3868), {heap});
    if (ld32(g_area + kPhase + 4) == 2) guest_call(c, GC(0x025204C8), {g_area + kPhase, g_area + kName});
    std::memset(mem::ptr(g_area + kPhase), 0, kName - kPhase);
    st32(g_area + kFailed, 0);
    return true;
}
// our model for the game's shield model (link, model) while the Hylian Shield is worn, else 0
uint32_t hylian_for(uint32_t link, uint32_t model) {
    if (!g_hylian_worn || g_release || !model || link != ld32(kPlayer) || model != ld32(link + kShieldModel)) return 0;
    return shield_model();
}
// daPy_lk_c::entryDLSetLight(link, model, flag): the shield's draw; ours with the game shield's matrix, its joints
// worked out (J3DModel::calc) since the game only calculates its own
void entry_dl_set_light(Cpu* c) {
    if (const uint32_t ours = hylian_for(c->r[3], c->r[4])) {
        std::memcpy(mem::ptr(ours + 0xC8), mem::ptr(c->r[4] + 0xC8), 0x30);  // J3DModel base matrix
        Cpu k = *c;
        guest_call(&k, GC(0x027F4D5C), {ours});
        c->r[4] = ours;
    }
    g_original(c, kEntryDLSetLight);
}
// daPy_lk_c::entryHDPacket(link, packet, model): the same model in Link's second pass
void entry_hd_packet(Cpu* c) {
    if (const uint32_t ours = hylian_for(c->r[3], c->r[5])) c->r[5] = ours;
    g_original(c, kEntryHDPacket);
}

// daPy_lk_c::setDamagePoint: damage scaled by the worn and owned gear (equipment.h scale_damage)
void set_damage_point(Cpu* c) {
    if (ready()) {
        const float before = float(c->f[1].ps0), after = scale_damage(before, modifier(Mod::kIncomingDamage));
        if (after != before) {
            c->f[1].ps0 = c->f[1].ps1 = after;
            LOG("[equip] damage %g -> %g", double(before), double(after));
        }
    }
    g_original(c, kSetDamagePoint);
}

// ---- test aids (WWHD_TEST_EQUIPMENT_*): grants, a piece put on, an effect, a hit on Link ----
void test_aids(Cpu* c) {
    static bool done = false;
    static int hit_wait = -1;
    static unsigned life_before = 0;
    const uint32_t save = game_progress::save_address();
    if (hit_wait > 0 && --hit_wait == 0)
        LOG("[equip] test hit: life %u -> %u quarters", life_before, unsigned(ld16(save + kLife)));
    if (done || !mods::play_context().has(mods::playctx::kInPlay)) return;
    static int wait = std::getenv("WWHD_TEST_EQUIPMENT_DELAY") ? std::atoi(std::getenv("WWHD_TEST_EQUIPMENT_DELAY")) : 0;
    if (wait-- > 0) return;  // in-play steps first (a picture before the change)
    done = true;
    LOG("[equip] test aids at step %llu", (unsigned long long)interp::logic_steps());
    auto each = [](const char* list, auto fn) {
        std::string s = list ? list : "";
        for (size_t at = 0; at < s.size();) {
            size_t end = s.find(',', at);
            if (end == std::string::npos) end = s.size();
            fn(s.substr(at, end - at));
            at = end + 1;
        }
    };
    each(std::getenv("WWHD_TEST_EQUIPMENT_GRANT"), [](const std::string& slug) {
        const Entry* e = find(slug);
        LOG("[equip] test grant %s: %s", slug.c_str(), e ? grant_name(grant(e->id, "test")) : "unknown");
        if (e) LOG("[equip] test grant %s again: %s", slug.c_str(), grant_name(grant(e->id, "test", false)));
    });
    each(std::getenv("WWHD_TEST_EQUIPMENT_EQUIP"), [](const std::string& slug) {
        const Entry* e = find(slug);
        LOG("[equip] test equip %s: %s", slug.c_str(), e ? equip_name(equip(e->id)) : "unknown");
    });
    if (const char* d = std::getenv("WWHD_TEST_EQUIPMENT_DAMAGE"))  // an effect on every shield, as a later job would
        for (Id s : {Id::kHerosShield, Id::kHylianShield, Id::kMirrorShield}) register_effect(s, Mod::kIncomingDamage, {float(std::atof(d)), 0});
    for (const PageEntry& p : page()) {
        std::string fx;
        for (const std::string& s : p.effects) fx += " [" + s + "]";
        LOG("[equip] page: %-17s %-8s %s%s%s", p.entry->name,
            p.entry->category == Category::kShield ? "shield" : p.entry->category == Category::kTunic ? "tunic" : "passive",
            p.owned ? "owned" : "-", p.worn ? " worn" : "", fx.c_str());
    }
    if (const char* h = std::getenv("WWHD_TEST_EQUIPMENT_HIT"); h && ld32(kPlayer)) {
        Cpu k = *c;
        k.f[1].ps0 = k.f[1].ps1 = -std::atof(h);
        life_before = ld16(save + kLife);
        guest_call(&k, kSetDamagePoint, {ld32(kPlayer)});
        hit_wait = 15;
    }
}
}  // namespace

void install(void (*original)(Cpu*, uint32_t), void (*replace)(uint32_t, void (*)(Cpu*))) {
    if (g_installed) return;
    g_original = original;
    replace(kSetDamagePoint, set_damage_point);
    if (!g_shield_archive.empty()) {
        g_area = mem::runtime_alloc(kAreaBytes, 16);
        std::memset(mem::ptr(g_area), 0, kAreaBytes);
        std::memcpy(mem::ptr(g_area + kName), g_shield_archive.c_str(), g_shield_archive.size() + 1);
        replace(kEntryDLSetLight, entry_dl_set_light);
        replace(kEntryHDPacket, entry_hd_packet);
    }
    g_installed = true;
}

void set_shield_model(const std::string& archive) {
    if (!g_installed && !archive.empty() && archive.size() < kSafe - kName) g_shield_archive = archive;
}
void progress_loaded() { g_release = true; }

bool ready() { return game_progress::save_address() && story_store::ready(); }

bool owns(Id id) { return ready() && equipment::owns(story_store::book(), facts(), id); }
Id worn(Category c) {
    if (!ready() || c == Category::kPassive) return Id::kNone;
    const Facts f = facts();
    const story_mail::Book b = story_store::book();
    return c == Category::kShield ? shield_worn(b, f) : tunic_worn(b, f, outfit(f));
}
bool met(const Condition& c) { return ready() && equipment::met(c, story_store::book(), facts()); }
bool can_acquire(Id id) { return ready() && equipment::can_acquire(story_store::book(), facts(), id); }
bool flag(Flag k, uint8_t n) { return ready() && equipment::flag(story_store::book(), k, n); }
bool set_flag(Flag k, uint8_t n) {
    story_mail::Book b = story_store::book();
    return ready() && equipment::set_flag(b, k, n);
}
void register_effect(Id id, Mod m, ModValue v) {
    g_effects.add(id, m, v);
    LOG("[equip] %s: %s", find(id) ? find(id)->name : "?", describe(m, v).c_str());
}
ModValue modifier(Mod m) {
    if (!ready()) return {};
    const Facts f = facts();
    const story_mail::Book b = story_store::book();
    const Id o = outfit(f);
    return g_effects.total(m, [&](Id id) { return active(b, f, o, id); });
}
std::vector<PageEntry> page() {
    if (!ready()) return {};
    const Facts f = facts();
    return equipment::page(story_store::book(), f, outfit(f), g_effects);
}

Grant grant(Id id, const char* source, bool present) {
    const Entry* e = find(id);
    if (!e) return Grant::kUnknown;
    if (!ready()) return Grant::kNoRoom;
    Facts f = facts();
    story_mail::Book b = story_store::book();
    if (equipment::owns(b, f, id)) return Grant::kAlreadyOwned;
    const uint32_t save = game_progress::save_address();
    Grant g = Grant::kGranted;
    if (id == Id::kHerosShield || id == Id::kMirrorShield) {  // the game's own: its collection bit, as its chest gives it
        st8(save + kCollectShields, ld8(save + kCollectShields) | (id == Id::kHerosShield ? 1 : 2));
        if (ld8(save + kSelectShield) == 0xFF) st8(save + kSelectShield, e->game_item);  // none carried: this one
    } else if (id == Id::kGoronTunic && heat_tunic::enabled()) {  // the Heat tunic's item and its item-get scene
        if (story_items::give(heat_tunic::kMod, "heat-tunic", 1, source, present) <= 0) g = Grant::kNoRoom;
        present = false;
    } else {
        g = equipment::grant(b, f, id);
    }
    LOG("[equip] %s from %s: %s", e->name, source ? source : "?", grant_name(g));
    if (g == Grant::kGranted && present) ss::notice(std::string("Link got the ") + e->name + "!");
    return g;
}

Equip equip(Id id) {
    const Entry* e = find(id);
    if (!e || e->category == Category::kPassive) return Equip::kNotEquippable;
    if (!ready()) return Equip::kBusy;
    const Facts f = facts();
    story_mail::Book b = story_store::book();
    Equip r = can_equip(b, f, id, busy());
    // the Pajamas and the Heat tunic's tunic are worn through the Heat tunic only
    if (r == Equip::kOk && (id == Id::kPajamas || id == Id::kGoronTunic) && !heat_tunic::enabled()) r = Equip::kNotEquippable;
    if (r == Equip::kOk) r = remember_worn(b, id);
    if (r != Equip::kOk) return LOG("[equip] %s not put on: %s", e->name, equip_name(r)), r;
    if (e->category == Category::kTunic) {
        if (heat_tunic::enabled())
            heat_tunic::request_wear(id == Id::kGoronTunic ? heat_tunic::Outfit::kHeat
                                     : id == Id::kPajamas  ? heat_tunic::Outfit::kPajamas
                                                           : heat_tunic::Outfit::kHero);
        LOG("[equip] Link puts on the %s", e->name);
        return r;
    }
    st8(game_progress::save_address() + kSelectShield, e->game_item);  // the model and the game's rules follow it
    LOG("[equip] Link carries the %s", e->name);
    return r;
}

void service(Cpu* c) {
    const uint32_t save = game_progress::save_address();
    if (g_area) {  // the Hylian Shield's model: let go after a Quest Log load, loaded while it is worn
        Cpu k = *c;
        if (g_release) {
            if (release_shield(&k)) g_release = false;
        } else if (g_hylian_worn && mods::play_context().has(mods::playctx::kInGame)) {
            load_shield(&k);
        }
    }
    g_hylian_worn = save && story_store::ready() && shield_worn(story_store::book(), facts()) == Id::kHylianShield;
    if (!save || !story_store::ready()) {
        if (g_tint_worn != Id::kNone) link_appearance::set_tunic_override(0), g_tint_worn = Id::kNone;
        return;
    }
    const Facts f = facts();
    story_mail::Book b = story_store::book();
    // the Gear tab (or the Heat tunic's own use) put one of its outfits on: our tunic comes off
    if (heat_tunic::enabled()) {
        const heat_tunic::Outfit now = heat_tunic::worn_now();
        if (now != g_last_outfit && now != heat_tunic::Outfit::kHero && b.get(kKind, kKeyTunic)) b.erase(kKind, kKeyTunic);
        g_last_outfit = now;
    }
    const Id t = tunic_worn(b, f, outfit(f));
    const Entry* e = find(t);
    if (e && e->tint) {
        link_appearance::set_tunic_override(e->tint);  // after the Heat tunic's service, which sets its own each step
        g_tint_worn = t;
    } else if (g_tint_worn != Id::kNone) {
        link_appearance::set_tunic_override(0);
        g_tint_worn = Id::kNone;
    }
    test_aids(c);
}

}  // namespace equipment
