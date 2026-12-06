// SPDX-License-Identifier: MPL-2.0
// Combat mods (combat.h; the rules in combat_policy.h). They act at the game's process loop: fpcM_Execute's hook
// (game_hooks.cpp) lets an actor wait a step, which is how the world slows down (flurry rush), freezes (hit-stop)
// and how a pulled enemy stays stunned. An enemy that waits still registers the colliders of its last step
// (recorded at cCcS::Set while it executed), so Link's sword still finds it; a hit lets it run the next step so it
// reacts at once. Hit-stop is a whole freeze: nothing is registered then.
//
// Guest facts (USA addresses; GD/GC map other builds):
//   g_dComIfG_gameInfo GD(0x1046F0B0): +0x5BB7 mDoStatus (A prompt; 0x1A the parry), +0x599C dVibration_c,
//     +0x5292 event mode, +0x514C next-stage enable
//   daPy_lk_c: +0x65B0 lock-on actor, +0x65F0 mCurProc, +0x3B8 reset flags (0x10000000: a sword collider hit an
//     enemy this step; daPy_lk_c::execute after checkAtHitEnemy 023FBC7C)
//   fopAc_ac_c: +0x04 process id, +0x08 process name, +0x2DA group (2 enemy), +0x314 position, +0x3A1 health
//   dVibration_c::StartShock(this, pattern, flags, cXyz*) 025CB374: flags 0x3E camera, 0x1 rumble
//   cCcS::Set(this, obj) 0200E240: a collider joins the attack list when its +0x00 has bit 0, the target list
//     with +0x18, the push list with +0x2C (cCcD_Obj). A stunned enemy re-registers without its attack.
//   daPy_lk_c: +0x6594 the held equip actor, +0x69B0 equip item (0x101 an enemy weapon, 0x103 the sword);
//     deleteEquipItem(this, 0) 023DC7AC lets go of it. Guard: combat_policy.h guard_raised (ZR).
//   setSpecialBattle 023EC370 (the A parry prompt) and changeSpecialBattle 023E5400 (its counter move): the
//     shield parry makes both answer 0, so the game never offers or starts its own parry.
//   daBoko_c (process name 0x1CF, the weapons Link picks up): +0x43C s16 flame timer. Wind Waker's weapons never
//     break from use; a daBoko weapon set alight burns 900 steps (+0x43C counts down in boko_execute 020C183C) and goes out
//     at 0. Water sets it to 1 (out the same step). So "lasts longer" here is the flame: each step's tick counts
//     once in `factor` (wear_counts), 0 never.
// WWHD_COMBAT_TRACE=1 logs to WWHD_MODS_TRACE: Link's procedure and prompt each step, the enemies every 15 steps.
// WWHD_COMBAT_DUMP=<process name hex> logs each step's byte changes of those actors (finding fields).
#include "combat.h"
#include "combat_policy.h"
#include "mods.h"
#include "guest_addr.h"
#include "runtime.h"
#include "../input.h"

#include <atomic>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <unordered_map>
#include <vector>

namespace mods {
namespace {
using namespace combat;

bool env_on(const char* name) { const char* v = std::getenv(name); return v && std::atoi(v) != 0; }
float env_float(const char* name, float fallback) {
    const char* v = std::getenv(name);
    if (!v || !*v) return fallback;
    char* end = nullptr;
    const float f = std::strtof(v, &end);
    return end != v && !*end ? f : fallback;
}
std::atomic<bool> g_flurry_on{env_on("WWHD_MOD_FLURRY_RUSH")}, g_hitstop_on{env_on("WWHD_MOD_HIT_STOP")},
    g_weapon_on{env_on("WWHD_MOD_WEAPON_DURABILITY")}, g_grapple_on{env_on("WWHD_MOD_GRAPPLE_PULL")},
    g_parry_on{env_on("WWHD_MOD_SHIELD_PARRY")}, g_break_on{env_on("WWHD_MOD_WEAPON_BREAKING")},
    g_leaf_on{env_on("WWHD_MOD_LEAF_BOMBS")};
std::atomic<uint64_t> g_guard_broken_until{0};  // read by the input thread (combat_filter_pad)
std::atomic<float> g_strength{clamp_strength(env_float("WWHD_MOD_HIT_STOP_STRENGTH", 1.f))};
std::atomic<float> g_factor{clamp_durability(env_float("WWHD_MOD_WEAPON_FACTOR", 3.f))};

const uint32_t kPlay = GD(0x1046F0B0);
const uint32_t kStartShock = GC(0x025CB374);
const uint32_t kCcsSet = GC(0x0200E240);
const uint32_t kDeleteEquip = GC(0x023DC7AC), kDeleteActor = GC(0x025D57E0);
const uint32_t kJumpCutInit = GC(0x023ED5A4);  // daPy_lk_c::procJumpCut_init(this, 1), as checkJumpCutFromButton
constexpr uint32_t kGuardPose = 0x5888, kHeldActor = 0x6594, kEquip = 0x69B0, kBokoState = 0x430;
constexpr uint16_t kEquipEnemyWeapon = 0x101, kEquipSword = 0x103;
constexpr uint32_t kDoStatus = 0x5BB7, kVibration = 0x599C, kEventMode = 0x5292, kNextStage = 0x514C;
constexpr uint32_t kLinkLockOn = 0x65B0, kCurProc = 0x65F0, kLinkResetFlags = 0x3B8, kHitEnemy = 0x10000000;
constexpr uint32_t kPid = 0x04, kProcName = 0x08, kGroup = 0x2DA, kPos = 0x314, kHealth = 0x3A1;
constexpr uint8_t kGroupEnemy = 2;
constexpr uint16_t kNameBoko = 0x1CF, kNameRope = 0x1BE, kNameBomb = 0x126;
constexpr uint32_t kBombWind = 0xB0C;  // daBomb's wind push (x, y, z), set_wind_vec  // daBoko, daHimo2 (its +0x314 is the hook)
constexpr uint32_t kParryReach = 0x3B4, kParryFrom = 0x3B8, kParryTo = 0x3BC, kParryCounter = 0x3C0, kParryKind = 0x3C4;
constexpr uint32_t kBokoFlame = 0x43C;
// daPy_lk_c's parry moves (this, enemy), as changeSpecialBattle (023E5400) starts them by the enemy's parry kind (+0x3C4)
const uint32_t kBtJumpInit = GC(0x023E4F04), kBtRollInit = GC(0x023E50E0), kBtVerticalJumpInit = GC(0x023E533C);
constexpr uint32_t kCurrentYaw = 0x322, kShapeYaw = 0x32A;  // fopAc_ac_c current.angle.y, shape_angle.y
constexpr uint32_t kProcBtRoll = 0x60, kProcBtRollCut = 0x61;
constexpr unsigned kMaxColliders = 24;

struct Rec {
    uint32_t pid = 0, ccs = 0, n = 0;
    uint32_t objs[kMaxColliders] = {};
    uint64_t seen = 0, stun_from = 0, stun_until = 0;
    uint64_t disarm_until = 0;  // parried: its colliders register without their attack (the swing it resumes is spent)
    bool spent = false;  // shield parry: the guard went up too early in this swing (no parry until its window closes)
    bool pull = false;  // the Grappling Hook caught it: drawn to Link after each of its steps
};
std::unordered_map<uint32_t, Rec> g_recs;  // by actor address (the process id guards reuse); game thread
Rec* g_recording = nullptr;
Flurry g_flurry;
uint64_t g_flurry_start = 0, g_enemies_run = 0, g_freeze_until = 0;
bool g_prev_hit = false;
std::unordered_map<uint32_t, Wear> g_wear;  // by daBoko address; game thread
uint32_t g_boko = 0;                        // the daBoko executing now, and its flame before
int16_t g_boko_flame = 0;
bool g_prev_guard = false;
uint32_t g_prev_proc = 0;                   // Link's procedure last step
uint32_t g_threat = 0;                      // an enemy whose blow lands within kParryLead (set as it executes)
uint64_t g_threat_step = 0;
GuardMash g_mash;
struct Foe { float x, z; uint32_t addr; };
std::unordered_map<uint32_t, uint32_t> g_bomb_aim;  // a pushed bomb -> its target enemy (0 none)
std::vector<Foe> g_foes, g_foes_prev;        // living enemies' positions: this step's so far, the last complete step's
uint64_t g_foes_step = 0, g_gust_step = 0;   // the step g_foes is for; Link's last Deku Leaf swing
uint64_t g_aerial = 0;                      // a flying enemy the hook pulled arrived: Link's jump cut follows
uint32_t g_aerial_target = 0;               // ...that enemy
uint32_t g_parry_target = 0;                // the enemy a shield parry's roll cut turns to
struct Worn { uint32_t pid = 0, hits = 0; };
std::unordered_map<uint32_t, Worn> g_worn;  // held weapons' hits, by daBoko address

// test aid: WWHD_TEST_WEAPON_HITS=n breaks a stolen weapon after n hits (scripted fights land few)
uint32_t hits_to_break(uint32_t w) {
    static const uint32_t test = [] { const char* v = std::getenv("WWHD_TEST_WEAPON_HITS"); return v ? uint32_t(std::atoi(v)) : 0u; }();
    return test ? test : weapon_hits(uint8_t(ld32(w + 0xB0) & 0xF));
}
bool tracing() { static const bool on = env_on("WWHD_COMBAT_TRACE"); return on; }
uint32_t dump_name() {
    static const uint32_t n = [] { const char* v = std::getenv("WWHD_COMBAT_DUMP"); return v ? uint32_t(std::strtoul(v, nullptr, 16)) : 0u; }();
    return n;
}
bool any_on() { return g_flurry_on.load(std::memory_order_relaxed) || g_hitstop_on.load(std::memory_order_relaxed) ||
                       g_weapon_on.load(std::memory_order_relaxed) || g_grapple_on.load(std::memory_order_relaxed) ||
                       g_parry_on.load(std::memory_order_relaxed) || g_break_on.load(std::memory_order_relaxed) ||
                       g_leaf_on.load(std::memory_order_relaxed) || tracing() || dump_name(); }
bool slows() { return g_flurry_on.load(std::memory_order_relaxed) || g_grapple_on.load(std::memory_order_relaxed) ||
                      g_parry_on.load(std::memory_order_relaxed); }
bool enemy(uint32_t a) { return ld8(a + kGroup) == kGroupEnemy; }
// events, stage changes, fades and the game's menus (as lock_on.cpp's playable)
bool blocked() {
    return ld8(kPlay + kEventMode) || ld8(kPlay + kNextStage) || ld32(GD(0x101F36CC)) || ld8(GD(0x101EA069));
}
float dist_xz(uint32_t a, uint32_t b) {
    const float dx = float(ldf32(a + kPos) - ldf32(b + kPos)), dz = float(ldf32(a + kPos + 8) - ldf32(b + kPos + 8));
    return std::sqrt(dx * dx + dz * dz);
}
// turn Link (body and heading) to an actor; its distance
float face(uint32_t link, uint32_t e) {
    const float dx = float(ldf32(e + kPos) - ldf32(link + kPos)), dz = float(ldf32(e + kPos + 8) - ldf32(link + kPos + 8));
    const uint16_t yaw = uint16_t(int32_t(std::lround(std::atan2(dx, dz) * (32768.0 / M_PI))));
    st16(link + kShapeYaw, yaw);
    st16(link + kCurrentYaw, yaw);
    return std::hypot(dx, dz);
}
Rec* find(uint32_t a) {
    auto it = g_recs.find(a);
    return it != g_recs.end() && it->second.pid == ld32(a + kPid) ? &it->second : nullptr;
}
// the colliders of the enemy's last step, again (it waits this step); a stunned one without its attack
void set_again(Cpu* c, const Rec& r, bool attack) {
    if (!r.ccs || !r.n) return;
    const Cpu saved = *c;
    for (uint32_t i = 0; i < r.n; ++i) {
        const uint32_t at = ld32(r.objs[i]);
        if (!attack) st32(r.objs[i], at & ~1u);
        guest_call(c, kCcsSet, {r.ccs, r.objs[i]});
        st32(r.objs[i], at);
    }
    *c = saved;
}
void shock(Cpu* c, int pattern) {
    if (pattern <= 0) return;
    const uint32_t dir = mem::fixed_slot(mem::kFixLinkScratch) + 0xE0;  // (mods.cpp uses up to +0xAC)
    stf32(dir, 0.0);
    stf32(dir + 4, 1.0);
    stf32(dir + 8, 0.0);
    const Cpu saved = *c;
    guest_call(c, kStartShock, {kPlay + kVibration, uint32_t(pattern), 0x1E, dir});
    *c = saved;
}
void dump(uint32_t a) {
    static std::unordered_map<uint32_t, std::vector<uint8_t>> before;
    constexpr uint32_t kFrom = 0x290, kTo = 0xC00;
    auto& b = before[a];
    const uint8_t* now = mem::ptr(a + kFrom);
    if (b.size() == kTo - kFrom) {
        int lines = 0;
        for (uint32_t o = 0; o < kTo - kFrom && lines < 40; o += 4)
            if (std::memcmp(&b[o], now + o, 4)) {
                uint32_t was, is;
                std::memcpy(&was, &b[o], 4);
                std::memcpy(&is, now + o, 4);
                trace("dump %08X +%03X %08X -> %08X", a, kFrom + o, __builtin_bswap32(was), __builtin_bswap32(is));
                ++lines;
            }
    }
    b.assign(now, now + (kTo - kFrom));
}
}  // namespace

bool flurry_rush() { return g_flurry_on.load(); }
void set_flurry_rush(bool on) { if (g_flurry_on.exchange(on) != on && !on) g_flurry = {}; }
bool hit_stop() { return g_hitstop_on.load(); }
void set_hit_stop(bool on) { if (g_hitstop_on.exchange(on) != on && !on) g_freeze_until = 0; }
float hit_stop_strength() { return g_strength.load(); }
void set_hit_stop_strength(float v) { g_strength = clamp_strength(v); }
bool weapon_durability() { return g_weapon_on.load(); }
void set_weapon_durability(bool on) { g_weapon_on = on; }
float weapon_durability_factor() { return g_factor.load(); }
void set_weapon_durability_factor(float v) { g_factor = clamp_durability(v); }
bool grapple_pull() { return g_grapple_on.load(); }
void set_grapple_pull(bool on) { g_grapple_on = on; }
bool shield_parry() { return g_parry_on.load(); }
void set_shield_parry(bool on) { if (g_parry_on.exchange(on) != on && !on) g_guard_broken_until = 0; }
bool weapon_breaking() { return g_break_on.load(); }
void set_weapon_breaking(bool on) { g_break_on = on; }
bool leaf_bombs() { return g_leaf_on.load(); }
void set_leaf_bombs(bool on) { g_leaf_on = on; }

void combat_filter_pad(input::PadState& s) {
    if (g_guard_broken_until.load(std::memory_order_relaxed) > step()) s.buttons &= ~uint32_t(input::kZR);  // guard
}

void combat_reset() {
    g_recs.clear();
    g_recording = nullptr;
    g_flurry = {};
    g_flurry_start = g_enemies_run = g_freeze_until = 0;
    g_prev_hit = false;
    g_wear.clear();
    g_boko = 0;
    g_prev_guard = false;
    g_prev_proc = 0;
    g_threat = 0;
    g_threat_step = 0;
    g_mash = {};
    g_aerial = 0;
    g_aerial_target = 0;
    g_parry_target = 0;
    g_foes.clear();
    g_foes_prev.clear();
    g_bomb_aim.clear();
    g_foes_step = g_gust_step = 0;
    g_worn.clear();
    g_guard_broken_until = 0;
}

bool combat_hold(Cpu* c, uint32_t proc, bool is_link) {
    if (!any_on()) return false;
    const uint64_t s = step();
    if (g_freeze_until > s && (is_link || enemy(proc))) return true;  // hit-stop: the fight stands still
    if (is_link || !slows() || !enemy(proc)) return false;
    Rec* r = find(proc);
    if (r && r->stun_until > s && blocked()) {  // an event (the hook's steal, say) does not use up the stun
        ++r->stun_until;
        ++r->stun_from;
        return false;
    }
    const bool slow = flurry_active(g_flurry, s) && s != g_enemies_run && !world_runs(s, g_flurry_start);
    const bool stunned = r && r->stun_until > s && s >= r->stun_from && s != g_enemies_run;
    if (!slow && !stunned) return false;
    if (r) set_again(c, *r, !stunned);
    return true;
}

void combat_before(uint32_t proc, bool is_link) {
    g_recording = nullptr;
    g_boko = 0;
    if (is_link || !any_on()) return;
    if (dump_name() && ld16(proc + kProcName) == dump_name()) dump(proc);
    if (g_weapon_on.load(std::memory_order_relaxed) && ld16(proc + kProcName) == kNameBoko) {
        g_boko = proc;
        g_boko_flame = int16_t(ld16(proc + kBokoFlame));
    }
    if (!slows() || !enemy(proc)) return;
    Rec& r = g_recs[proc];
    const uint32_t pid = ld32(proc + kPid);
    if (r.pid != pid) r = Rec{};
    r.pid = pid;
    r.n = 0;
    r.seen = step();
    g_recording = &r;
}

uint32_t combat_collider_set(Cpu* c) {
    Rec* r = g_recording;
    if (!r) return 0;
    r->ccs = c->r[3];
    if (r->n < kMaxColliders) r->objs[r->n++] = c->r[4];
    if (r->disarm_until <= step() || !(ld32(c->r[4]) & 1)) return 0;
    st32(c->r[4], ld32(c->r[4]) & ~1u);  // out of the attack list (membership is decided here)
    return c->r[4];
}
void combat_collider_restore(uint32_t obj) { st32(obj, ld32(obj) | 1u); }

bool combat_after(Cpu* c, uint32_t proc, bool is_link) {
    g_recording = nullptr;
    if (!any_on()) return false;
    const uint64_t s = step();
    if (!is_link) {
        if (g_boko == proc) {  // the flame ticked this step: count it once in `factor` (water's 1 -> 0 still counts)
            g_boko = 0;
            const int16_t now = int16_t(ld16(proc + kBokoFlame));
            if (g_boko_flame > 1 && now == g_boko_flame - 1 && !wear_counts(g_wear[proc], g_factor.load()))
                st16(proc + kBokoFlame, uint16_t(g_boko_flame));
            if (now == 0 && g_boko_flame > 0) g_wear.erase(proc);
            if (tracing() && now != g_boko_flame && (now % 30 == 0 || now <= 1))
                trace("weapon: boko %08X flame %d -> %d", proc, g_boko_flame, int16_t(ld16(proc + kBokoFlame)));
        }
        if (g_grapple_on.load(std::memory_order_relaxed)) {
            if (ld16(proc + kProcName) == kNameRope) {  // the hook reached the locked enemy: catch it
                const uint32_t link = ld32(kPlay + GI(0x5B34));
                const uint32_t lock = link ? ld32(link + kLinkLockOn) : 0;
                if (tracing() && lock)
                    trace("combat rope %08X hook %.0f %.0f %.0f enemy %.0f %.0f %.0f", proc, ldf32(proc + kPos), ldf32(proc + kPos + 4),
                          ldf32(proc + kPos + 8), ldf32(lock + kPos), ldf32(lock + kPos + 4), ldf32(lock + kPos + 8));
                Rec* r = lock && enemy(lock) && pullable(ld16(lock + kProcName)) ? find(lock) : nullptr;
                if (r && !r->pull && !blocked() &&
                    hook_catches(float(ldf32(proc + kPos)), float(ldf32(proc + kPos + 4)), float(ldf32(proc + kPos + 8)),
                                 float(ldf32(lock + kPos)), float(ldf32(lock + kPos + 4)), float(ldf32(lock + kPos + 8)),
                                 float(ldf32(link + kPos)), float(ldf32(link + kPos + 8)))) {
                    r->pull = true;
                    trace("grapple pull: caught %08X name %03X", lock, ld16(lock + kProcName));
                }
            } else if (Rec* r = enemy(proc) ? find(proc) : nullptr; r && r->pull) {  // drawn in, after its own step
                const uint32_t link = ld32(kPlay + GI(0x5B34));
                float x = float(ldf32(proc + kPos)), z = float(ldf32(proc + kPos + 8));
                const bool there = !link || blocked() ||
                                   pull_step(x, z, float(ldf32(link + kPos)), float(ldf32(link + kPos + 8)));
                stf32(proc + kPos, x);
                stf32(proc + kPos + 8, z);
                if (there) {  // one more step of its own (its colliders where it stands), then stunned
                    r->pull = false;
                    r->stun_from = s + 2;
                    r->stun_until = s + 2 + kStunSteps;
                    trace("grapple pull: %08X arrived, stunned %u steps", proc, kStunSteps);
                    if (flying(ld16(proc + kProcName))) { g_aerial = s; g_aerial_target = proc; }
                }
            }
        }
        if (g_parry_on.load(std::memory_order_relaxed) && enemy(proc)) {  // its blow lands within the parry lead
            const uint32_t link = ld32(kPlay + GI(0x5B34));
            const uint8_t kind = ld8(proc + kParryKind);
            const float counter = float(ldf32(proc + kParryCounter)), from = float(ldf32(proc + kParryFrom)), to = float(ldf32(proc + kParryTo));
            Rec* rec = find(proc);
            if (rec && rec->spent && !parry_window(kind, counter, from, to + 1.f, 1e9f, 0.f)) rec->spent = false;  // the swing is over
            if (link && !(rec && rec->spent) && parry_timing(kind, counter, from, to, float(ldf32(proc + kParryReach)), dist_xz(proc, link))) {
                g_threat = proc;
                g_threat_step = s;
            }
        }
        if (g_leaf_on.load(std::memory_order_relaxed)) {
            if (enemy(proc) && ld8(proc + kHealth) && int8_t(ld8(proc + kHealth)) > 0) {
                if (g_foes_step != s) { g_foes_prev.swap(g_foes); g_foes.clear(); g_foes_step = s; }
                g_foes.push_back({float(ldf32(proc + kPos)), float(ldf32(proc + kPos + 8)), proc});
            } else if (ld16(proc + kProcName) == kNameBomb && !blocked()) {
                // the gust's push carries the bomb at an enemy: picked when the push starts (ahead of it, not beside
                // Link), then followed while it stays ahead of the bomb (last step's positions)
                const float bx = float(ldf32(proc + kPos)), bz = float(ldf32(proc + kPos + 8));
                float wx = float(ldf32(proc + kBombWind)), wz = float(ldf32(proc + kBombWind + 8));
                static const std::vector<Foe> none;
                const auto& foes = g_foes_step == s ? g_foes_prev : g_foes_step + 1 == s ? g_foes : none;
                const uint32_t link = ld32(kPlay + GI(0x5B34));
                auto aim = g_bomb_aim.find(proc);
                if (!(std::hypot(wx, wz) > 0.5f)) {
                    if (aim != g_bomb_aim.end()) g_bomb_aim.erase(aim);  // the push is over
                } else if (aim == g_bomb_aim.end() && link && g_gust_step && s - g_gust_step <= kGustSteps) {
                    const float lx = float(ldf32(link + kPos)), lz = float(ldf32(link + kPos + 8));
                    float best = kGustReach + 1;
                    uint32_t pick = 0;
                    for (const auto& f : foes) {
                        float ax = wx, az = wz;
                        const float d = std::hypot(f.x - bx, f.z - bz);
                        if (d < best && std::hypot(f.x - lx, f.z - lz) >= kGustSafe && aim_gust(ax, az, bx, bz, f.x, f.z)) {
                            best = d;
                            pick = f.addr;
                        }
                    }
                    aim = g_bomb_aim.emplace(proc, pick).first;  // 0: no target, this push stays the game's
                    if (tracing()) trace("leaf bombs: %08X pushed, target %08X %.0f away", proc, pick, pick ? best : 0.f);
                }
                if (aim != g_bomb_aim.end() && aim->second) {
                    const Foe* f = nullptr;
                    for (const auto& x : foes) if (x.addr == aim->second) f = &x;
                    if (f && aim_gust(wx, wz, bx, bz, f->x, f->z, 0.f)) {
                        stf32(proc + kBombWind, wx);
                        stf32(proc + kBombWind + 8, wz);
                    } else {
                        aim->second = 0;  // passed it (or it is gone): the push carries on as it is
                    }
                }
            }
        }
        if (tracing() && ld16(proc + kProcName) == kNameBomb && s % 3 == 0)
            trace("combat bomb %08X pos %.0f %.0f %.0f wind %.1f %.1f %.1f", proc, ldf32(proc + kPos), ldf32(proc + kPos + 4),
                  ldf32(proc + kPos + 8), ldf32(proc + kBombWind), ldf32(proc + kBombWind + 4), ldf32(proc + kBombWind + 8));
        if (tracing() && ld16(proc + kProcName) == kNameBoko && s % 15 == 0)
            trace("combat weapon %08X params %08X state %u pos %.0f %.0f %.0f", proc, ld32(proc + 0xB0), ld8(proc + kBokoState), ldf32(proc + kPos),
                  ldf32(proc + kPos + 4), ldf32(proc + kPos + 8));
        if (tracing() && enemy(proc) && s % 15 == 0) {
            const uint32_t link = ld32(kPlay + GI(0x5B34));
            trace("combat enemy %08X pid %u name %03X hp %d pos %.0f %.0f %.0f dist %.0f", proc, ld32(proc + kPid),
                  ld16(proc + kProcName), int(int8_t(ld8(proc + kHealth))), ldf32(proc + kPos), ldf32(proc + kPos + 4),
                  ldf32(proc + kPos + 8), link ? double(dist_xz(proc, link)) : -1.0);
        }
        return false;
    }
    // Link, after his step
    if (tracing() && std::getenv("WWHD_COMBAT_PROFILES")) {  // once: process name -> execute method (finding names)
        static bool done = false;
        for (uint32_t i = 0; !done && i < 0x340; ++i) {
            const uint32_t prof = ld32(GD(0x101F3EE0) + i * 4);
            if (prof < 0x10000000 || prof >= 0x50000000) continue;
            const uint32_t methods = ld32(prof + 0x24);
            if (methods >= 0x10000000 && methods < 0x50000000) trace("profile %03X execute %08X", i, ld32(methods + 8));
        }
        done = true;
    }
    if (s % 600 == 0)  // forget actors long gone
        for (auto it = g_recs.begin(); it != g_recs.end();) it = s - it->second.seen > 300 ? g_recs.erase(it) : std::next(it);
    const uint32_t proc_id = ld32(proc + kCurProc);
    if (proc_id == kProcFanSwing) g_gust_step = s;
    const bool blk = blocked();
    const uint32_t lock = ld32(proc + kLinkLockOn);
    const uint8_t prompt = ld8(kPlay + kDoStatus);
    const bool incoming = prompt == kDoParry ||
        (lock && enemy(lock) && parry_window(ld8(lock + kParryKind), float(ldf32(lock + kParryCounter)), float(ldf32(lock + kParryFrom)),
                                             float(ldf32(lock + kParryTo)), float(ldf32(lock + kParryReach)), dist_xz(lock, proc)));
    const bool hit = (ld32(proc + kLinkResetFlags) & kHitEnemy) != 0;
    if (tracing())
        trace("combat link pos %.0f %.0f %.0f equip %03X held %08X", ldf32(proc + kPos), ldf32(proc + kPos + 4), ldf32(proc + kPos + 8),
              ld16(proc + kEquip), ld32(proc + kHeldActor));
    if (tracing())
        trace("combat link proc %02X do %02X in %d lock %08X lockname %03X hit %d flurry %d freeze %d parry %d %.1f %.1f %.1f %.1f",
              proc_id, prompt, int(incoming), lock, lock ? ld16(lock + kProcName) : 0, int(hit), int(flurry_active(g_flurry, s)),
              int(g_freeze_until > s), lock ? int(ld8(lock + kParryKind)) : -1, lock ? ldf32(lock + kParryReach) : 0.0,
              lock ? ldf32(lock + kParryFrom) : 0.0, lock ? ldf32(lock + kParryTo) : 0.0, lock ? ldf32(lock + kParryCounter) : 0.0);
    if (g_flurry_on && flurry_step(g_flurry, s, proc_id, incoming, lock != 0, blk)) {
        g_flurry_start = s + 1;
        trace("flurry rush: start (dodge %02X)", proc_id);
        shock(c, 2);
    } else if (!g_flurry_on && flurry_active(g_flurry, s)) {
        g_flurry = {};
    }
    if (hit && !g_prev_hit && !blk) {
        const Strike st = strike(proc_id);
        if (Rec* r = lock ? find(lock) : nullptr; r && r->stun_until > s) {  // the free hit ends the stun
            r->stun_until = 0;
            g_enemies_run = s + 1;
        }
        if (flurry_active(g_flurry, s)) {
            flurry_hit(g_flurry, s);
            g_enemies_run = s + 1;  // the enemy reacts at once
        }
        if (g_hitstop_on && st != Strike::kNone) {
            const float strength = g_strength.load();
            const uint32_t n = hit_stop_steps(st, strength);
            g_freeze_until = s + 1 + n;
            const int p = shake_power(st, strength);
            shock(c, p);
            trace("hit-stop: proc %02X strength %d, %u steps, shock %d", proc_id, int(st), n, p);
        }
    }
    const bool guard = guard_raised(proc_id, ld16(proc + kGuardPose));
    if (tracing() && guard != g_prev_guard) trace("combat guard %d", int(guard));
    if (g_parry_on && !blk && guard && !g_prev_guard) {  // the shield goes up
        Rec* r = g_threat && s - g_threat_step <= 1 ? find(g_threat) : nullptr;
        if (r) {  // deflected: Link goes into the game's own parry move for this enemy; its blow is spent
            const uint8_t kind = ld8(g_threat + kParryKind);
            // the moves end in a cut that needs the sword in hand (its trail animation), as the game's own parry does
            const bool sword = ld16(proc + kEquip) == kEquipSword;
            const uint32_t move = !sword ? 0 : kind == 1 ? kBtJumpInit : kind == 2 ? kBtRollInit : kind == 3 ? kBtVerticalJumpInit : 0;
            if (move) {
                const Cpu saved = *c;
                guest_call(c, move, {proc, g_threat});  // (Link, the enemy), as changeSpecialBattle calls them
                *c = saved;
            }
            if (move) g_parry_target = g_threat;
            r->disarm_until = s + kParryDisarm;
            shock(c, 3);
            g_mash = {};
            trace("shield parry: deflected %08X name %03X, parry move %u", g_threat, ld16(g_threat + kProcName), kind);
        } else if (Rec* e = lock && enemy(lock) ? find(lock) : nullptr;
                   e && !e->spent && parry_early(ld8(lock + kParryKind), float(ldf32(lock + kParryCounter)), float(ldf32(lock + kParryFrom)),
                                                 float(ldf32(lock + kParryTo)), float(ldf32(lock + kParryReach)), dist_xz(lock, proc))) {
            e->spent = true;  // too early: this swing can no longer be parried
            trace("shield parry: too early for %08X, swing spent", lock);
            if (guard_mashed(g_mash, s)) { g_guard_broken_until = s + kGuardBreakSteps; shock(c, 2); }
        } else if (guard_mashed(g_mash, s)) {
            g_guard_broken_until = s + kGuardBreakSteps;
            shock(c, 2);
            trace("shield parry: guard broken (mashed) for %u steps", kGuardBreakSteps);
        }
        g_threat = 0;
    }
    if (g_break_on && ld16(proc + kEquip) == kEquipEnemyWeapon) {  // a stolen weapon wears with its hits
        const uint32_t w = ld32(proc + kHeldActor);
        if (w && ld16(w + kProcName) == kNameBoko) {
            Worn& wr = g_worn[w];
            if (wr.pid != ld32(w + kPid)) wr = Worn{ld32(w + kPid), 0};
            if (hit && !g_prev_hit && weapon_swing(proc_id)) {
                ++wr.hits;
                trace("weapon break: %08X kind %u hit %u of %u", w, ld32(w + 0xB0) & 0xF, wr.hits, hits_to_break(w));
            }
            // after the swing, or between chained ones (the follow-through 0x5A ends)
            const bool swing_over = (!weapon_swing(proc_id) && proc_id != 0x50) || (g_prev_proc == 0x5A && proc_id != 0x5A);
            if (wr.hits >= hits_to_break(w) && swing_over && !blk) {
                const Cpu saved = *c;
                guest_call(c, kDeleteEquip, {proc, 0});
                guest_call(c, kDeleteActor, {w});
                *c = saved;
                g_worn.erase(w);
                shock(c, 2);
                trace("weapon break: %08X broke", w);
            }
        }
    }
    if (g_aerial && s - g_aerial <= 2 && !blk && g_grapple_on) {  // straight into the aerial slash
        g_aerial = 0;
        const Cpu saved = *c;
        guest_call(c, kJumpCutInit, {proc, 1});
        *c = saved;
        // on the ground the jump cut goes straight to its landing slash (0x5C): turn it to the enemy
        trace("grapple pull: jump cut at the flying enemy (%.0f away)", face(proc, g_aerial_target));
    } else if (g_aerial && s - g_aerial > 2) {
        g_aerial = 0;
    }
    // the roll cut leaps where Link faces, and the enemy has stepped off the roll's circle: turn it to the enemy
    if (g_parry_target && proc_id == kProcBtRollCut && find(g_parry_target)) face(proc, g_parry_target);
    else if (proc_id != kProcBtRoll && proc_id != kProcBtRollCut && !(guard && !g_prev_guard)) g_parry_target = 0;
    g_prev_guard = guard;
    g_prev_hit = hit;
    g_prev_proc = proc_id;
    return flurry_active(g_flurry, s) && attack_proc(proc_id) && !blk && g_freeze_until <= s;
}
}  // namespace mods

// the game's own parry: no prompt (setSpecialBattle) and no counter move (changeSpecialBattle) with the shield parry
extern "C" void f_023EC370_orig(Cpu* c);
extern "C" void f_023E5400_orig(Cpu* c);
extern "C" void hook_023EC370(Cpu* c) {
    if (mods::shield_parry()) { c->r[3] = 0; return; }
    f_023EC370_orig(c);
}
extern "C" void hook_023E5400(Cpu* c) {
    if (mods::shield_parry()) { c->r[3] = 0; return; }
    f_023E5400_orig(c);
}
