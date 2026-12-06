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

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <random>
#include <unordered_map>
#include <vector>

#include "../runtime.h"
#include "../interp.h"
#include "../savestate.h"
#include "game_progress_host.h"
#include "guest_addr.h"
#include "heat_tunic.h"
#include "link_appearance.h"
#include "link_masks.h"
#include "story_resident_walk_clip.h"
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
// the stages' dSv_memBit_c and the working copy of the stage in play (game_progress.h)
constexpr uint32_t kStages = 0x380, kStageSize = 0x24, kDungeonItem = 0x21, kStageCopy = 0x778, kStageNo = 0x79C;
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
    f.pearls = ld8(save + 0xBF) & 7;  // dSv_player_collect_c pearls (game_progress.h GP_PEARLS)
    f.event = [save](uint16_t e) { return event(save, e); };
    f.slot = [save](int s) { return s >= 0 && unsigned(s) < kSlots && ld8(save + kItems + s) != 0xFF; };
    // the dungeon's boss bit (dSv_memBit_c mDungeonItem bit 3), with the working copy of the stage in play
    // (game_progress.h gp_stage_byte)
    f.dungeon = [save](int n) {
        if (n < 1 || n > 6) return false;
        const int stage = n + 1;
        uint8_t v = ld8(save + kStages + stage * kStageSize + kDungeonItem);
        if (int8_t(ld8(save + kStageNo)) == stage) v |= ld8(save + kStageCopy + kDungeonItem);
        return (v & 8) != 0;
    };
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

// ---- the permanent upgrades (job 2) ----
const uint32_t kSingleMoveAnime = GC(0x023E0A04);    // daPy_lk_c::setSingleMoveAnime(link, anm, rate f1, ...)
const uint32_t kCutTurnChargeAnime = GC(0x023ED9B4);  // its return address in procCutTurnCharge_init
const uint32_t kArrowShapeMaterial = GC(0x020526A8);  // daArrow_c::setDrawShapeMaterial: the arrow kind's attack set
constexpr uint32_t kProcOffset = 0x65F0, kSpinCounter = 0x6916;  // daPy_lk_c: mCurProc, mProcVar0 (s16)
constexpr uint32_t kProcMove = 0x06, kProcSwimMove = 0x37;
constexpr uint32_t kArrowKind = 0x71D, kArrowOwnerFlag = 0x3AC, kArrowAtp = 0x4B8 + 0x14;  // daArrow_c; its Cps atp
Carry g_arrow_carry;
const uint32_t kMagicGauge = GC(0x0259B698);  // the meter's magic gauge: applies play+0x5B60 (pending magic) to the save
const uint32_t kPendingMagic = GD(0x1046F0B0) + 0x5B60;  // mItemMagicCount (s16): every user adds to it
Carry g_magic_carry;
int16_t g_magic_last = 0;  // what was pending after the gauge's last call (it may wait a step to apply it)
const uint32_t kIncRopeCnt = GC(0x02476204);  // daShip_c::incRopeCnt(ship, delta, min): the crane's rope
const uint32_t kCraneUpFrom = GC(0x0247FBC4), kCraneUpTo = GC(0x0247FE54);  // daShip_c::procCraneUp (the pull)
const uint32_t kSalvageSetMtx = GC(0x02466928);  // daSalvage_c::set_mtx(salvage, model): a light column's matrix

// Hero's Scabbard: the standard spin attack is charged while Link raises his sword (procCutTurnCharge, proc 0x58:
// its clip 0x18 to frame 9 at rate 0.8, about 10 steps); when the clip ends he holds it ready (0x59) and a release
// spins. procCutTurnCharge_init starts that clip with daPy_lk_c::setSingleMoveAnime: its rate / 0.7 makes the
// charge 70% as long, the same clip, effects and sounds. (The Hurricane Spin's own counter, 47 steps in 0x59, and
// its magic are not touched.)
void single_move_anime(Cpu* c) {
    if (c->lr == kCutTurnChargeAnime && ready() && c->r[3] == ld32(kPlayer)) {
        const float scale = modifier(Mod::kSpinCharge).scale;
        if (scale > 0 && scale != 1) {
            c->f[1].ps0 = c->f[1].ps1 = c->f[1].ps0 / scale;
            LOG("[equip] spin charge: sword raised at rate %.3f", c->f[1].ps0);
        }
    }
    g_original(c, kSingleMoveAnime);
}
// Silver Arrows: a regular arrow's attack power (2 in the game) x1.3 with the remainder carried from arrow to
// arrow; fire, ice and light arrows and the enemies' arrows (+0x3AC) are left alone
bool boom_trace();
void arrow_shape_material(Cpu* c) {
    const uint32_t arrow = c->r[3];
    g_original(c, kArrowShapeMaterial);
    if (!ready() || ld8(arrow + kArrowKind) != 0 || ld8(arrow + kArrowOwnerFlag) != 0) return;
    const int base = ld8(arrow + kArrowAtp);
    const int atp = std::min(254, g_arrow_carry.apply(base, modifier(Mod::kArrowDamage).scale));
    if (atp != base) st8(arrow + kArrowAtp, uint8_t(atp));
    if (boom_trace()) LOG("[equip] arrow: attack power %d -> %d", base, atp);
}

// Magic Pendant: magic spent (pending decreases) x0.75, the remainder carried, so a per-step drain (the Deku Leaf's
// 1 each 40 steps) and a per-use cost (arrows, Hurricane Spin) both come to three quarters; refills untouched. The
// gauge may leave the pending value for a later step, so only what was added since its last call is scaled.
void magic_gauge(Cpu* c) {
    int16_t pending = int16_t(ld16(kPendingMagic));
    if (pending == 0) g_magic_last = 0;
    const int delta = pending - g_magic_last;
    if (delta < 0 && ready()) {
        const int spend = g_magic_carry.apply(-delta, modifier(Mod::kMagicCost).scale);
        if (spend != -delta) {
            pending = int16_t(g_magic_last - spend);
            st16(kPendingMagic, uint16_t(pending));
        }
    }
    g_original(c, kMagicGauge);
    g_magic_last = int16_t(ld16(kPendingMagic));
}
// Mariner's Charm: the salvage pull (procCraneUp reels 1 a step from 125 to 20) at twice the speed; the event, the
// animations and the chest's arrival are the game's. The crane's other uses (lowering, reeling) are not touched.
uint32_t g_ship = 0;  // the boat, seen at its crane (test aid)
constexpr uint32_t kRopeCnt = 0x686;  // daShip_c: the crane rope's length (s16, 0..125)
void inc_rope_cnt(Cpu* c) {
    if (c->lr >= kCraneUpFrom && c->lr < kCraneUpTo && int16_t(c->r[4]) == -1 && ready()) {
        const float scale = modifier(Mod::kSalvageSpeed).scale;
        if (scale > 1) c->r[4] = uint32_t(int32_t(-std::lround(scale)));
    }
    const uint32_t ship = c->r[3];
    g_ship = ship;
    const int delta = int16_t(c->r[4]);
    g_original(c, kIncRopeCnt);
    if (boom_trace() && delta) LOG("[equip] salvage rope %+d (from %08X): count %d", delta, c->lr, int16_t(ld16(ship + kRopeCnt)));
}
// ... and the salvage light columns the game already shows drawn larger (only columns that pass every one of the
// game's checks are drawn, so nothing new is revealed; a chart's and a plain point's stay told apart as the game
// tells them)
void salvage_set_mtx(Cpu* c) {
    const uint32_t model = c->r[4];
    g_original(c, kSalvageSetMtx);
    if (!ready() || model < 0x10000000u || model >= 0x68000000u) return;
    const ModValue v = modifier(Mod::kSalvageVisibility);
    if (v.add <= 0) return;
    for (uint32_t o : {0xBCu, 0xC0u, 0xC4u})
        st32(model + o, f32_as_u32(u32_as_f32(ld32(model + o)) * kSalvageLightScale));
}

// ---- the Golden Boomerang ----
// No enemy takes a boomerang hit as damage: each reads it (dCcD_GObjInf::GetTgHitObj) and only stuns itself. So when an
// enemy reads a boomerang hit, the Golden Boomerang also runs the enemies' common damage (cc_at_check) for it, as a
// basic Hero's Sword strike, once per enemy per throw. The stun is the enemy's own, as before; an enemy left with no
// health stays stunned and the next hit of anything finishes it (only its own code can start its death).
const uint32_t kAttackCheck = GC(0x025192A8);   // cc_at_check(enemy, dCcU_AtInfo*)
const uint32_t kGetTgHitObj = GC(0x02516300);   // dCcD_GObjInf::GetTgHitObj(this): the collider that hit this one
const uint32_t kChkTgHit = GC(0x025162A4);      // dCcD_GObjInf::ChkTgHit(this): was this one hit
const uint32_t kBoomWait = GC(0x020CF4CC);      // daBoomerang_c::procWait: in Link's hand (between throws)
constexpr uint16_t kBoomerangName = 0x1B0;      // daBoomerang_c's process name
constexpr uint32_t kActorName = 0x08, kHealth = 0x3A1, kActorGroup = 0x2DA;  // fopAc_ac_c; fopEn_enemy_c health (s8)
constexpr uint8_t kGroupEnemy = 2;
constexpr uint32_t kAtType = 0x10, kAtp = 0x14;  // a collider's attack type and power
constexpr uint32_t kSwordType = 0x2, kSwordAtp = 2;  // the Hero's Sword's basic strike (its collider, seen in game)
const uint32_t kActorQueue = GD(0x101F3328);   // g_fopAcTg_Queue: every actor (node +8 next, +0xC actor)
// the bosses keep their own rules: Helmaroc King, Gohma, Kalle Demos (body, foot, hand), Gohdan, Jalhalla, Molgera,
// Puppet Ganon, Ganondorf (each kind's create function, its process method table's first entry)
const uint32_t kBossCreate[] = {GC(0x02069C8C), GC(0x020F4308), GC(0x020B1918), GC(0x020B7FC8), GC(0x020BAD4C), GC(0x020E7DC0),
                                GC(0x020D6268), GC(0x020FE0B4), GC(0x02080BA4), GC(0x0208F218), GC(0x02157B30)};
bool is_boss(uint32_t actor) {
    const uint32_t methods = ld32(actor + 0xF0);  // fopAc_ac_c::sub_method
    if (!span(methods, 4)) return false;
    return std::find(std::begin(kBossCreate), std::end(kBossCreate), ld32(methods)) != std::end(kBossCreate);
}
std::vector<uint32_t> g_boom_hit;               // enemies this throw has already hurt
uint32_t g_at_info = 0;                         // a dCcU_AtInfo for the call (guest memory)
bool boom_trace() { static const bool on = std::getenv("WWHD_TEST_EQUIPMENT_TRACE") != nullptr; return on; }
// the actor a collider belongs to (its Stts +0x44, the Stts' owner +0x0C)
uint32_t owner_of(uint32_t obj) {
    const uint32_t stts = span(obj, 0x48) ? ld32(obj + 0x44) : 0;
    const uint32_t actor = span(stts, 0x10) ? ld32(stts + 0x0C) : 0;
    return span(actor, 0x3A4) ? actor : 0;
}
// the actor whose memory holds `p` (a collider of its own)
uint32_t actor_holding(uint32_t p) {
    uint32_t n = ld32(kActorQueue), best = 0;
    for (int k = 0; n && k < 4096; k++, n = ld32(n + 8)) {
        if (n < 0x10000000u || n >= 0x50000000u) break;
        const uint32_t a = ld32(n + 0xC);
        if (a && a <= p && p - a < 0x8000 && a > best) best = a;
    }
    return span(best, 0x3A4) ? best : 0;
}
void boom_wait(Cpu* c) {
    g_boom_hit.clear();
    g_original(c, kBoomWait);
}
// a collider of an enemy (`self`) was hit by `obj`: the Golden Boomerang's damage, once per enemy per throw
void golden_hit(Cpu* c, uint32_t self, uint32_t obj) {
    const uint32_t boom = owner_of(obj);
    if (!boom || ld16(boom + kActorName) != kBoomerangName || !ready() || modifier(Mod::kBoomerangDamage).add <= 0) return;
    const uint32_t enemy = actor_holding(self);
    if (!enemy || ld8(enemy + kActorGroup) != kGroupEnemy || int8_t(ld8(enemy + kHealth)) <= 0 || is_boss(enemy)) return;
    if (std::find(g_boom_hit.begin(), g_boom_hit.end(), enemy) != g_boom_hit.end()) return;
    g_boom_hit.push_back(enemy);
    if (!g_at_info) g_at_info = mem::runtime_alloc(0x20, 16);
    std::memset(mem::ptr(g_at_info), 0, 0x20);
    st32(g_at_info, obj);
    const int before = int8_t(ld8(enemy + kHealth));
    const uint32_t type = ld32(obj + kAtType);
    const uint8_t atp = ld8(obj + kAtp);
    st32(obj + kAtType, kSwordType), st8(obj + kAtp, kSwordAtp);  // the shared damage reads them as a sword strike's
    Cpu k = *c;
    guest_call(&k, kAttackCheck, {enemy, g_at_info});
    st32(obj + kAtType, type), st8(obj + kAtp, atp);
    if (boom_trace())
        LOG("[equip] golden boomerang: %03X (create %08X) health %d -> %d", ld16(enemy + kActorName), ld32(ld32(enemy + 0xF0)), before, int(int8_t(ld8(enemy + kHealth))));
}
// both ways an enemy reads a hit: dCcD_GObjInf::ChkTgHit (hit flag +0x1C bit 0) and GetTgHitObj (the collider, +0x20)
void chk_tg_hit(Cpu* c) {
    const uint32_t self = c->r[3];
    g_original(c, kChkTgHit);
    if (c->r[3]) golden_hit(c, self, ld32(self + 0x20));
}
void get_tg_hit_obj(Cpu* c) {
    const uint32_t self = c->r[3];
    g_original(c, kGetTgHitObj);
    golden_hit(c, self, c->r[3]);
}

// ---- the Golden Boomerang's gold and the Silver Arrows' silver ----
// Link.bfres (found by Link's appearance, link_appearance::game_textures) holds the boomerang's texture and the
// arrows'. While the upgrade is owned, the texture's FTEX image (and mip) pointer is aimed at a recoloured copy
// (link_masks::tint over the whole texture: the metal's hue, the texture's own shading); otherwise at the game's own
// bytes. The copies are host memory, as Link's recoloured textures are: a pointer that is neither (a save state of
// another session) is put back to the game's own. The arrows' texture is every arrow's (fire, ice and light arrows
// and enemies' arrows look silver too while owned): the arrow model has one texture.
struct ItemLook {
    const char* texture;
    Id id;
    uint32_t rgb;
    uint32_t ftex = 0, game_img = 0, game_mip = 0, img = 0, mip = 0;
};
ItemLook g_looks[] = {{"Boomerang", Id::kGoldenBoomerang, 0xF2C230}, {"arrowS3TC", Id::kSilverArrows, 0xDDE3EA}};
uint32_t g_looks_base = 0;

bool make_copy(ItemLook& l) {
    const uint32_t s = l.ftex + 4, format = ld32(s + 0x14), size = ld32(s + 0x20), mip_size = ld32(s + 0x28);
    if ((format & 0xFF) != 0x31 && (format & 0xFF) != 0x33) return false;
    const uint32_t align = std::max<uint32_t>(ld32(s + 0x38), 0x100);
    l.img = mem::host_alloc(size, align), l.mip = mip_size ? mem::host_alloc(mip_size, align) : 0;
    std::memcpy(mem::ptr(l.img), mem::ptr(l.game_img), size);
    if (mip_size) std::memcpy(mem::ptr(l.mip), mem::ptr(l.game_mip), mip_size);
    link_masks::Mask m;
    m.format = format, m.image_size = size, m.mip_size = mip_size;
    const uint32_t bs = (format & 0xFF) == 0x31 ? 8 : 16, blocks = size / bs + mip_size / bs;
    m.endpoints.assign(2 * size_t(blocks), uint8_t(link_masks::Part::kTunic));
    auto commonest = [&] {  // the commonest endpoint colour (RGB565) of the full-size image
        std::unordered_map<uint16_t, uint32_t> count;
        for (uint32_t i = 0; i < size / bs; i++) {
            const uint8_t* b = static_cast<const uint8_t*>(mem::ptr(l.img)) + size_t(i) * bs + (bs - 8);
            count[uint16_t(b[0] | b[1] << 8)]++, count[uint16_t(b[2] | b[3] << 8)]++;
        }
        uint16_t top = 0;
        uint32_t n = 0;
        for (const auto& [c, k] : count)
            if (k > n || (k == n && c < top)) top = c, n = k;
        return top;
    };
    const auto rgb = [](uint16_t c) { return ((c >> 11 & 31) * 255 / 31) << 16 | ((c >> 5 & 63) * 255 / 63) << 8 | (c & 31) * 255 / 31; };
    const uint16_t top = commonest();
    const uint32_t r = (top >> 11 & 31) * 255 / 31, g = (top >> 5 & 63) * 255 / 63, b = (top & 31) * 255 / 31;
    // a richer metal (gold): a grey base of the commonest colour's brightness, so every colour takes the metal's
    // hue (no hue turned to another) with its shading kept. A paler one (silver): the commonest colour itself, so
    // every colour's saturation falls with it (a grey base would keep the wood's tan as a blue tint).
    const uint32_t v = std::max({r, g, b, 1u});
    const auto sat = [](uint32_t c) {
        const uint32_t x = std::max({c >> 16 & 255, c >> 8 & 255, c & 255}), n = std::min({c >> 16 & 255, c >> 8 & 255, c & 255});
        return x ? double(x - n) / x : 0.0;
    };
    m.base_rgb[size_t(link_masks::Part::kTunic)] = sat(l.rgb) < sat(rgb(top)) ? rgb(top) : v << 16 | v << 8 | v;
    link_masks::tint(m, link_masks::Part::kTunic, l.rgb, static_cast<uint8_t*>(mem::ptr(l.img)),
                     mip_size ? static_cast<uint8_t*>(mem::ptr(l.mip)) : nullptr);
    LOG("[equip] %s's look made (%ux%u, its commonest colour %06X -> %06X)", l.texture, ld32(s + 4), ld32(s + 8),
        rgb(top), rgb(commonest()));
    return true;
}

void looks_service(const story_mail::Book& b) {
    bool want = false;
    for (const ItemLook& l : g_looks) want |= granted(b, l.id) || l.img;
    if (!want) return;  // nothing owned and nothing shown: Link's textures aren't even looked for
    link_appearance::want_textures();
    const std::vector<link_appearance::GameTexture> tex = link_appearance::game_textures();
    if (tex.empty() || !tex[0].mask) return;
    const uint32_t base = tex[0].tex - tex[0].mask->ftex;
    if (base != g_looks_base) {  // Link.bfres found (again): its textures' FTEX objects
        g_looks_base = base;
        const uint32_t file_size = ld32(base + 0xC);
        if (std::memcmp(mem::ptr(base), "FRES", 4) || file_size < 0x60 || file_size > (64u << 20)) return;
        const story_resident_walk_clip::Bytes file(static_cast<const uint8_t*>(mem::ptr(base)),
                                                   static_cast<const uint8_t*>(mem::ptr(base)) + file_size);
        story_resident_walk_clip::Reader r{file};
        const auto group = r.group(0x24);
        for (ItemLook& l : g_looks) {
            const uint64_t at = story_resident_walk_clip::find(group, l.texture);
            l.ftex = at && r.in(at, 0xC0) && !std::memcmp(&file[at], "FTEX", 4) ? base + uint32_t(at) : 0;
            const uint64_t data = l.ftex ? r.rel(at + 0xB0) : 0, mips = l.ftex ? r.rel(at + 0xB4) : 0;
            l.game_img = data ? base + uint32_t(data) : 0, l.game_mip = mips ? base + uint32_t(mips) : 0;
            l.img = l.mip = 0;  // (a copy of another file's bytes is not used again)
            if (!l.game_img) l.ftex = 0;
        }
    }
    for (ItemLook& l : g_looks) {
        if (!l.ftex) continue;
        const uint32_t s = l.ftex + 4, now = ld32(s + 0x24);
        const bool owned = granted(b, l.id);
        if (owned && !l.img && !make_copy(l)) { l.ftex = 0; continue; }
        const uint32_t img = owned ? l.img : l.game_img, mip = owned ? l.mip : l.game_mip;
        if (now == img) continue;
        if (now != l.game_img && now != l.img) LOG("[equip] %s: its texture pointer put back (save state)", l.texture);
        st32(s + 0x24, img);
        if (ld32(s + 0x28)) st32(s + 0x2C, mip);
        LOG("[equip] %s: %s look", l.texture, owned ? "the upgrade's" : "the game's own");
    }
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
bool g_aids_done = false;
std::vector<uint32_t> g_spawned;  // the test aid's enemies (process ids)
std::vector<int> g_spawned_health;
void test_aids(Cpu* c) {
    bool& done = g_aids_done;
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
    // WWHD_TEST_EQUIPMENT_X_ITEM=<inventory slot> : that item on all three item buttons (save +0x09; the bow is 12)
    if (const char* xi = std::getenv("WWHD_TEST_EQUIPMENT_X_ITEM"); xi && save) {
        const uint32_t slot = std::strtoul(xi, nullptr, 0);
        for (int b = 0; b < 3; b++) {  // the save's slot and the play's item number (story_item_buttons.cpp)
            st8(save + 0x09 + b, uint8_t(slot));
            st8(GD(0x1046F0B0) + 0x5BBB + b, ld8(save + 0x3C + slot));
        }
        LOG("[equip] test: item buttons on slot %s (that slot holds %02X); arrows %u / %u", xi, ld8(save + 0x3C + slot), ld8(save + 0x69), ld8(save + 0x6F));
        if (ld8(save + 0x69) < 10) st8(save + 0x69, std::max<uint8_t>(10, ld8(save + 0x6F)));
    }
    // WWHD_TEST_EQUIPMENT_SPAWN=name:params,... : enemies (process name hex, params hex) made 400 units in front of
    // Link, side by side, in his layer (as story_demo.cpp does); their health is traced every step
    if (const char* sp = std::getenv("WWHD_TEST_EQUIPMENT_SPAWN"); sp && ld32(kPlayer)) {
        const uint32_t link = ld32(kPlayer), scratch = mem::fixed_slot(mem::kFixLinkScratch) + 0x40;
        const float lx = u32_as_f32(ld32(link + 0x314)), ly = u32_as_f32(ld32(link + 0x318)), lz = u32_as_f32(ld32(link + 0x31C));
        const float yaw = float(int16_t(ld16(link + 0x32A))) * 3.14159265f / 32768.f;
        int n = 0;
        for (const char* p = sp; *p;) {
            char* end = nullptr;
            const unsigned long name = std::strtoul(p, &end, 16);
            const unsigned long params = *end == ':' ? std::strtoul(end + 1, &end, 16) : 0xFFFFFFFFul;
            const float side = float(n++ - 1) * 150.f;
            const float fx = std::sin(yaw), fz = std::cos(yaw);
            st32(scratch, f32_as_u32(lx + fx * 400.f + fz * side));
            st32(scratch + 4, f32_as_u32(ly));
            st32(scratch + 8, f32_as_u32(lz + fz * 400.f - fx * side));
            st16(scratch + 12, 0), st16(scratch + 14, uint16_t(int16_t(ld16(link + 0x32A)) + 0x8000)), st16(scratch + 16, 0);
            for (uint32_t k = 0; k < 3; ++k) st32(scratch + 20 + 4 * k, f32_as_u32(1.f));
            Cpu k = *c;
            const uint32_t previous = guest_call(&k, GC(0x025DED64), {});
            guest_call(&k, GC(0x025DEAB4), {ld32(link + 0x2C)});
            const uint32_t pid = guest_call(&k, GC(0x025D5834), {uint32_t(name), uint32_t(params), scratch, uint32_t(int8_t(ld8(link + 0x326))),
                                                                  scratch + 12, scratch + 20, 0xFFFFFFFFu, 0});
            guest_call(&k, GC(0x025DEAB4), {previous});
            g_spawned.push_back(pid);
            LOG("[equip] test spawn %03lX params %08lX: pid %08X", name, params, pid);
            p = *end == ',' ? end + 1 : end;
            if (end == p && *p && *p != ',') break;
        }
    }
    each(std::getenv("WWHD_TEST_EQUIPMENT_REVOKE"), [](const std::string& slug) {  // development only
        const Entry* e = find(slug);
        story_mail::Book b = story_store::book();
        LOG("[equip] test revoke %s: %s", slug.c_str(), e && equipment::revoke(b, e->id) ? "taken back" : "not granted");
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

// ---- the Hylian Shield (job 3): a blocked hit's slide. changeDamageProc (023FA578) sends a hit that
// checkSuccessGuard passed, and only that, to procGuardSlip_init (023FA1B8; crouching, procCrouchDefenseSlip_init
// 023F9F40). They set the slide speed (mNormalSpeed +0x6A14, from the hit's vector) and its decay, which procGuardSlip
// runs (cLib_addCalc(&speed, 0, +0x69F8 scale, +0x69FC max step, +0x6A00 min step)) until the speed is small: so the
// slide's length and its time are both set here; the stagger some hits add after it (+0x69C0) is left as the game rolls. Scaled after the game's own init, for the shield worn now.
constexpr uint32_t kGuardSlipInit = 0x023FA1B8, kCrouchSlipInit = 0x023F9F40;
constexpr uint32_t kSlideSpeed = 0x6A14, kSlideScale = 0x69F8, kSlideMaxStep = 0x69FC, kSlideMinStep = 0x6A00;
uint32_t g_slip_proc = 0;  // the proc the last slide init set (for the trace)
void guard_slip(Cpu* c, uint32_t fn) {
    const uint32_t link = c->r[3];
    g_original(c, fn);
    if (link == ld32(kPlayer)) g_slip_proc = ld32(link + kProcOffset);
    if (!ready() || link != ld32(kPlayer)) return;
    const float knock = modifier(Mod::kBlockKnockback).scale, recover = modifier(Mod::kBlockRecovery).scale;
    if (knock == 1 && recover == 1) return;
    auto scale = [&](uint32_t off, float k) { st32(link + off, f32_as_u32(u32_as_f32(ld32(link + off)) * k)); };
    const float before = u32_as_f32(ld32(link + kSlideSpeed));
    // The slide slows by a near-constant step (seen: 10.6 at first, steps 0.30..1.12, its proportional half always the
    // larger, so the max step decides): time = speed / step, distance = speed^2 / (2 step). The knockback (distance)
    // x knock and the recovery (time) x recover: speed x knock/recover, step x knock/recover^2 (0.6 and 0.6: the
    // same speed, a step 1/0.6 larger).
    // measured (Bokoblin hits on the Hero's Shield, 10.6 at first): 11 steps and ~36 units; with these exact
    // factors 7 steps but ~17 units (the slide's end isn't purely the step's), so the speed is given back 5% (kTune)
    constexpr float kTune = 1.05f;
    scale(kSlideSpeed, knock / recover * (knock < 1 ? kTune : 1.0f));
    scale(kSlideMaxStep, knock / (recover * recover)), scale(kSlideMinStep, knock / (recover * recover));
    if (boom_trace())
        LOG("[equip] blocked hit: slide %.2f -> %.2f (decay scale %.3f, steps %.2f..%.2f)", double(before),
            double(u32_as_f32(ld32(link + kSlideSpeed))), double(u32_as_f32(ld32(link + kSlideScale))),
            double(u32_as_f32(ld32(link + kSlideMinStep))), double(u32_as_f32(ld32(link + kSlideMaxStep))));
}
void guard_slip_init(Cpu* c) { guard_slip(c, kGuardSlipInit); }
void crouch_slip_init(Cpu* c) { guard_slip(c, kCrouchSlipInit); }

// ---- the Dark Hero's Tunic (job 3): Link's sword hits. at_power_check (powerCheck 02518DB0, d_cc_uty) copies a
// collider's attack power into the hit (dCcU_AtInfo +8) once, after the sword's own power and Elixir Soup's doubling
// (setAtParam) and before an enemy's immunities zero it (cc_at_check) or a boss reads it its own way. Only Link's
// own sword colliders (his three cut spheres, daPy_lk_c +0x7B1C, AtType 2) count: never the boomerang (its own
// actor, also type 2 in the Golden Boomerang's call), arrows, bombs or other weapons.
constexpr uint32_t kPowerCheck = 0x02518DB0, kCutColliders = 0x7B1C, kCutColliderSize = 0x138;
Carry g_sword_carry;  // 1 x 1.5: 2, 1, 2, 1 ... (rounded up first, the remainder carried)
void power_check(Cpu* c) {
    const uint32_t info = c->r[3];
    g_original(c, kPowerCheck);
    const uint32_t link = ld32(kPlayer), col = ld32(info);
    if (!ready() || !link || ld32(info + 4) != link || ld32(col + kAtType) != kSwordType) return;
    if (col < link + kCutColliders || col >= link + kCutColliders + 3 * kCutColliderSize) return;
    const float k = modifier(Mod::kSwordDamage).scale;
    const int before = ld8(info + 8);
    if (k == 1 || before == 0) return;
    // one hit is checked more than once in a step (seen: three times): the same collider and power that step get the
    // same answer, so the carry moves once a hit
    static uint64_t last_step = ~0ull;
    static uint32_t last_col = 0;
    static int last_before = -1, last_after = 0;
    const uint64_t step = interp::logic_steps();
    const bool again = step == last_step && col == last_col && before == last_before;
    const int after = again ? last_after : std::min(g_sword_carry.apply(before, k), 127);  // signed bytes
    last_step = step, last_col = col, last_before = before, last_after = after;
    st8(info + 8, uint8_t(after));
    if (boom_trace() && !again) LOG("[equip] sword hit: damage %d -> %d", before, after);
}

// ---- the Royal Tunic (job 3): an ordinary drop gets one more copy, half the time. Two places create a drop the
// game rolled from a table, the item number final: fopAcM_fastCreateItem2 (025D7F20) called by
// fopAcM_createItemFromTable (pots, grass, barrels, breakables: return addresses 025D85B8, 025D84D8 a list's items) and
// fopAcM_fastCreateItem (025D8AB0) called by fopAcM_createIball (an enemy's death puff, a frozen enemy: 025D97A8,
// 025D983C). Their other callers (chests, shops, presents, bosses, steals, Link's bottle, NPCs' rupees, digging) are
// left alone by the return address. Only repeatable items (no item bit: -1 or 0x7F) of the ordinary kinds copy. The
// copy is one more call of the game's own function with the same arguments, made with a guard so it never rolls
// again; the pickup limits are the game's own when it is collected.
constexpr uint32_t kFastCreateItem2 = 0x025D7F20, kFastCreateItem = 0x025D8AB0;
bool ordinary_drop(uint8_t item) {
    return item <= 0x06 || (item >= 0x09 && item <= 0x0F) ||  // heart, rupees; magic, bombs, the silver rupee
           (item >= 0x10 && item <= 0x12) || item == 0x1E || item == 0x1F || (item >= 0x45 && item <= 0x4B);
}
bool repeatable(int32_t bit) { return bit == -1 || bit == 0x7F; }
bool g_in_copy = false;
uint32_t g_drop_rng = uint32_t(std::random_device{}()) | 1u;  // xorshift: never 0
uint64_t g_drops = 0, g_copies = 0;
void drop(Cpu* c, uint32_t fn, bool rolled, uint8_t item, int32_t bit) {
    const Cpu saved = *c;
    g_original(c, fn);
    if (g_in_copy || !rolled || !ready()) return;
    const float chance = modifier(Mod::kLootDuplication).add;
    const bool eligible = ordinary_drop(item) && repeatable(bit);
    if (boom_trace()) LOG("[equip] drop item %02X bit %d from %08X%s", item, bit, saved.lr, eligible ? "" : " (not copied)");
    if (chance <= 0 || !eligible) return;
    g_drops++;
    g_drop_rng ^= g_drop_rng << 13, g_drop_rng ^= g_drop_rng >> 17, g_drop_rng ^= g_drop_rng << 5;
    if (double(g_drop_rng) / 4294967296.0 >= chance) return;
    g_copies++;
    Cpu k = saved;
    g_in_copy = true;
    g_original(&k, fn);
    g_in_copy = false;
    if (boom_trace()) LOG("[equip] Royal Tunic: item %02X copied (%llu of %llu drops)", item, (unsigned long long)g_copies,
                          (unsigned long long)g_drops);
}
void fast_create_item2(Cpu* c) {
    drop(c, kFastCreateItem2, c->lr == 0x025D85B8 || c->lr == 0x025D84D8, uint8_t(c->r[4]), int32_t(c->r[5]));
}
void fast_create_item(Cpu* c) {
    drop(c, kFastCreateItem, c->lr == 0x025D97A8 || c->lr == 0x025D983C, uint8_t(c->r[4]), int32_t(c->r[8]));
}

void install(void (*original)(Cpu*, uint32_t), void (*replace)(uint32_t, void (*)(Cpu*))) {
    if (g_installed) return;
    g_original = original;
    replace(kSetDamagePoint, set_damage_point);
    replace(kSingleMoveAnime, single_move_anime);
    replace(kArrowShapeMaterial, arrow_shape_material);
    replace(kMagicGauge, magic_gauge);
    replace(kIncRopeCnt, inc_rope_cnt);
    replace(kSalvageSetMtx, salvage_set_mtx);
    replace(kGetTgHitObj, get_tg_hit_obj);
    replace(kChkTgHit, chk_tg_hit);
    replace(kBoomWait, boom_wait);
    replace(kGuardSlipInit, guard_slip_init);
    replace(kCrouchSlipInit, crouch_slip_init);
    replace(kPowerCheck, power_check);
    replace(kFastCreateItem2, fast_create_item2);
    replace(kFastCreateItem, fast_create_item);
    for (const UpgradeEffect& u : kUpgradeEffects) register_effect(u.id, u.mod, u.value);
    for (const UpgradeEffect& u : kGearEffects) register_effect(u.id, u.mod, u.value);
    if (!g_shield_archive.empty()) {
        g_area = mem::runtime_alloc(kAreaBytes, 16);
        std::memset(mem::ptr(g_area), 0, kAreaBytes);
        std::memcpy(mem::ptr(g_area + kName), g_shield_archive.c_str(), g_shield_archive.size() + 1);
        replace(kEntryDLSetLight, entry_dl_set_light);
        replace(kEntryHDPacket, entry_hd_packet);
    }
    g_installed = true;
}

// Pegasus Boots: ordinary running only. Not with the iron boots or a heavy load (daPy_lk_c::checkHeavyStateOn's
// flags +0x3B8 & 0x42000000, a held heavy actor), in an event or a demo, off the ground, or in any procedure but
// the plain move (rolls, crawling, climbing, swimming, sailing, sidling are their own)
float run_bonus(uint32_t link) {
    if (!link || link != ld32(kPlayer) || !ready()) return 1;
    if (ld32(link + kProcOffset) == kProcSwimMove)  // the Zora Tunic: ordinary swimming, not during an event
        return ld8(GD(0x1046F0B0) + 0x5292) || ld16(link + 0x420) ? 1 : modifier(Mod::kSwimSpeed).scale;
    if (ld32(link + kProcOffset) != kProcMove) return 1;
    if (ld32(link + 0x3B8) & 0x42000000u) return 1;
    if (const uint32_t held = ld32(link + 0x65A4); held >= 0x10000000u && held < 0x68000000u &&
                                                     int16_t(ld16(held + 8)) == 220 && (ld32(held + 0xB0) & 8))
        return 1;
    if (ld8(GD(0x1046F0B0) + 0x5292) || ld16(link + 0x420) || !(ld32(link + 0x834) & 0x20)) return 1;
    return modifier(Mod::kMoveSpeed).scale;
}

void set_shield_model(const std::string& archive) {
    if (!g_installed && !archive.empty() && archive.size() < kSafe - kName) g_shield_archive = archive;
}
void progress_loaded() {
    g_release = true;
    g_magic_carry = {}, g_arrow_carry = {}, g_magic_last = 0;
}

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

// the Zora Tunic's endurance: the air meter (g_dComIfG_gameInfo +0x5B4C left, +0x50 max, +0xB0 running; the HUD's
// update takes 1 a step, procSwimUp sinks Link at 0) loses `scale` times less: what it lost since the last step is
// given back in part, the remainder carried (x2: every other point). Polled, so its max and the meter's scale stay.
constexpr uint32_t kAirLeft = 0x5B4C, kAirRunning = 0x5BB0;
void swim_endurance() {
    static int32_t last = -1;
    static double carry = 0;
    const uint32_t play = GD(0x1046F0B0);
    const int32_t now = int32_t(ld32(play + kAirLeft));
    const int32_t lost = last - now;
    if (lost > 0 && lost <= 4 && ld8(play + kAirRunning)) {
        const float scale = ready() ? modifier(Mod::kSwimEndurance).scale : 1;
        if (scale > 1) {
            const double back = lost * (1 - 1 / double(scale)) + carry;
            const int32_t whole = int32_t(back);
            carry = back - whole;
            if (whole) st32(play + kAirLeft, uint32_t(now + whole));
            last = now + whole;
            return;
        }
    }
    if (now > last) carry = 0;  // a refill (out of the water): a new swim
    last = now;
}

void service(Cpu* c) {
    swim_endurance();
    // WWHD_TEST_EQUIPMENT_CRANE_UP=1: once the crane's rope is 60 long, the boat's treasure pull (procCraneUp_init), as
    // when the claw grabs a treasure, to time the pull without a salvage point
    if (static bool done = false; !done && g_ship && std::getenv("WWHD_TEST_EQUIPMENT_CRANE_UP") && int16_t(ld16(g_ship + kRopeCnt)) >= 60) {
        done = true;
        Cpu k = *c;
        guest_call(&k, GC(0x02475030), {g_ship});
        LOG("[equip] test: crane pull started at rope %d", int16_t(ld16(g_ship + kRopeCnt)));
    }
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
    looks_service(b);
    test_aids(c);
    for (size_t i = 0; i < g_spawned.size(); ++i) {  // the spawned enemies' health, logged when it changes
        Cpu k = *c;
        const uint32_t out = mem::fixed_slot(mem::kFixLinkScratch) + 0x80;
        st32(out, 0);
        guest_call(&k, GC(0x025D54C4), {g_spawned[i], out});
        const uint32_t a = ld32(out);
        const int h = span(a, 0x3A4) ? int(int8_t(ld8(a + kHealth))) : -999;
        if (g_spawned_health.size() <= i) g_spawned_health.push_back(-1000);
        if (h != g_spawned_health[i]) {
            LOG("[equip] spawned %08X health %d at step %llu", g_spawned[i], h, (unsigned long long)interp::logic_steps());
            g_spawned_health[i] = h;
        }
    }
    // development: WWHD_TEST_EQUIPMENT_SPEND=N spends 1 magic a step for N steps from the test aids' step on, through
    // the game's pending counter (as the Deku Leaf, arrows and the Hurricane Spin do)
    static int spend_left = [] { const char* t = std::getenv("WWHD_TEST_EQUIPMENT_SPEND"); return t ? std::atoi(t) : 0; }();
    if (spend_left > 0 && g_aids_done) {
        st16(kPendingMagic, uint16_t(int16_t(ld16(kPendingMagic)) - 1));
        if (--spend_left == 0) LOG("[equip] test spend done");
    }
    // with the trace on: each blocked hit's slide (procGuardSlip 0x6D, crouching 0x0E... any proc the slide init
    // started), its steps and distance, logged when Link leaves it
    if (static uint64_t start = 0; boom_trace()) {
        static uint32_t proc_then = 0;
        static float x0 = 0, z0 = 0;
        const uint32_t link = ld32(kPlayer);
        const uint32_t proc = link ? ld32(link + kProcOffset) : 0;
        if (link && proc != proc_then) {
            if (start && proc_then == g_slip_proc)
                LOG("[equip] block slide: %llu steps, %.1f units", (unsigned long long)(interp::logic_steps() - start),
                    double(std::hypot(u32_as_f32(ld32(link + 0x314)) - x0, u32_as_f32(ld32(link + 0x31C)) - z0)));
            start = 0;
            if (proc == g_slip_proc && g_slip_proc)
                start = interp::logic_steps(), x0 = u32_as_f32(ld32(link + 0x314)), z0 = u32_as_f32(ld32(link + 0x31C));
            proc_then = proc;
        }
    }
    // WWHD_TEST_EQUIPMENT_DROPS=<table>:<count>: the game's own fopAcM_createItemFromTable (025D8120) beside Link,
    // one call every 4 steps, as a pot or grass makes its drop (the Royal Tunic's sample)
    if (static const char* d = std::getenv("WWHD_TEST_EQUIPMENT_DROPS"); d && ready()) {
        static int table = -1, left = 0;
        static unsigned rupees = 0;
        if (table < 0 && std::sscanf(d, "%x:%d", &table, &left) != 2) table = 0, left = 0;
        if (table >= 0 && !rupees) rupees = ld16(save + 4) | 0x10000u;  // dSv_player_status_a mRupee (u16)
        const uint32_t link = ld32(kPlayer);
        if (left > 0 && link && interp::logic_steps() % 4 == 0 && mods::play_context().has(mods::playctx::kInPlay)) {
            left--;
            static uint32_t pos = 0;
            if (!pos) pos = mem::runtime_alloc(16, 16);
            for (int i = 0; i < 3; i++) st32(pos + 4 * i, ld32(link + 0x314 + 4 * i));  // current.pos
            st32(pos, f32_as_u32(u32_as_f32(ld32(pos)) + 60));  // a little to his side
            Cpu k = *c;
            guest_call(&k, GC(0x025D8120), {pos, uint32_t(table), 0xFFFFFFFFu, uint32_t(int8_t(ld8(link + 0x326))), 0, 0, 0, 0});
            if (left == 0) LOG("[equip] test drops done: %llu ordinary drops, %llu copied; rupees %u at the start",
                               (unsigned long long)g_drops, (unsigned long long)g_copies, rupees & 0xFFFF);
        }
    }
    // development: WWHD_TEST_EQUIPMENT_TRACE=N logs Link every N steps (procedure, position, run speed, the spin
    // charge counter, magic) for measuring the upgrades
    static const int trace = [] { const char* t = std::getenv("WWHD_TEST_EQUIPMENT_TRACE"); return t ? std::atoi(t) : 0; }();
    if (const uint32_t link = ld32(kPlayer); trace > 0 && link && interp::logic_steps() % uint64_t(trace) == 0)
        LOG("[equip] trace step %llu proc %02X pos %.1f %.1f speed %.2f spin %d magic %u/%u air %d rupees %u", (unsigned long long)interp::logic_steps(),
            ld32(link + kProcOffset), double(u32_as_f32(ld32(link + 0x314))), double(u32_as_f32(ld32(link + 0x31C))),
            double(u32_as_f32(ld32(link + 0x6A14))), int(int16_t(ld16(link + kSpinCounter))), ld8(save + 0x14), ld8(save + 0x13),
            int32_t(ld32(GD(0x1046F0B0) + kAirLeft)), ld16(save + 4));
}

}  // namespace equipment
