// SPDX-License-Identifier: MPL-2.0
// Smarter enemies (enemy_ai.h; rules in enemy_ai_policy.h). It acts around each enemy's execute (fpcM_Execute's
// hook, game_hooks.cpp): before, it notes the enemy's timers; after, a timer the enemy's own code just loaded is
// scaled, and the stagger an ordinary sword hit loaded is cut by the enemy's resistance. Each enemy's own state
// machine, animations, attacks, damage, weak points and death are the game's; only waits and stagger change.
// Two kinds of enemy-wide tuning live in the game's own tuning blocks (the "HIO" structs each enemy reads its
// constants from), written while the switch is on and put back when it is off.
//
// Guest facts (USA; from the decompilation, decomp/wwhd_src, checked against the recompiled code):
//   fopAc_ac_c +0x08 process name, +0x2DA group (2 enemy), +0x3A1 health
//   g_dComIfG_gameInfo GD(0x1046F0B0) +0x5292 event mode, +0x514C next-stage enable (as combat.cpp)
//   daPy_lk_c +0x65F0 mCurProc (combat_policy.h strike()), +0x3AC mCutType, +0x69E8 strong jump cut
//   each family's fields and tuning blocks: kFamilies, rd_* and g_patches below; docs/enemy-ai.md
// WWHD_ENEMY_AI_TRACE=1 logs each changed wait and each stagger to stderr, and every step of each tuned enemy.
#include "enemy_ai.h"
#include "enemy_ai_policy.h"
#include "combat_policy.h"
#include "guest_addr.h"
#include "runtime.h"
#include "../runtime.h"

#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <unordered_map>

namespace mods {
namespace {
using namespace foes;

bool env_on(const char* n) { const char* v = std::getenv(n); return v && std::atoi(v) != 0; }
std::atomic<bool> g_on{env_on("WWHD_MOD_ENEMY_AI")};
bool tracing() { static const bool on = env_on("WWHD_ENEMY_AI_TRACE"); return on; }

const uint32_t kPlay = GD(0x1046F0B0);
constexpr uint32_t kEventMode = 0x5292, kNextStage = 0x514C;
constexpr uint32_t kProcName = 0x08, kGroup = 0x2DA, kHealth = 0x3A1, kCurProc = 0x65F0;
constexpr uint8_t kGroupEnemy = 2;

int16_t ld_s16(uint32_t a) { return int16_t(ld16(a)); }
void st_s16(uint32_t a, int16_t v) { st16(a, uint16_t(v)); }

// ---- tuning blocks (HIO) ----
struct Patch {
    uint32_t addr;      // canonical (USA) data address
    bool is_float;
    float target;       // the value while the switch is on
    float original = 0; // the game's own value, read the first time
    bool known = false;
};
Patch g_patches[] = {
    // Darknut l_tnHIO (decomp offsets are GameCube-style: block at 0x1046E774)
    {0x1046E774 + 0x70, true, 90.f},   // attack chance per roll, 75 -> 90 (fewer idle rolls)
    {0x1046E774 + 0x80, false, 22.f},  // knockdown recovery delay, 30 -> 22 (-25%)
    // Bokoblin l_bkHIO
    {0x10462368 + 0x74, false, 21.f},  // wait between attack rolls, 35 -> 21 (-40%)
    {0x10462368 + 0x78, true, 65.f},   // attack chance per roll, 50 -> 65
    {0x10462368 + 0x88, false, 22.f},  // knockdown recovery delay, 30 -> 22 (-25%)
    // Moblin l_mo2HIO
    {0x104654E0 + 0x70, false, 10.f},  // wait between attack rolls, 15 -> 10 (-33%)
    {0x104654E0 + 0x74, true, 90.f},   // attack chance per roll, 80 -> 90
    {0x104654E0 + 0x84, false, 22.f},  // knockdown recovery delay, 30 -> 22 (-25%)
    // Stalfos l_HIO
    {0x1046DFF0 + 0x16, false, 150.f}, // time it lies in pieces before reassembling, 200 -> 150 (-25%)
    // ReDead daRd_HIO_c
    {0x1046D6A0 + 0x68, true, 2.2f},   // walk speed, 1.8 -> 2.2 (closes in a little faster)
};
float read_patch(const Patch& p) { const uint32_t a = GD(p.addr); return p.is_float ? float(ldf32(a)) : float(ld_s16(a)); }
void write_patch(const Patch& p, float v) {
    const uint32_t a = GD(p.addr);
    if (p.is_float) stf32(a, v); else st_s16(a, int16_t(std::lround(v)));
}
// on: each block holds its target (a save state may have put the original back); off: the original
void sync_patches(bool on) {
    for (Patch& p : g_patches) {
        const float now = read_patch(p);
        if (on) {
            if (now == p.target) continue;
            p.original = now;
            p.known = true;
            write_patch(p, p.target);
        } else if (p.known && now == p.target) {
            write_patch(p, p.original);
        }
    }
}

// ---- per-enemy state ----
constexpr uint16_t kNameBk = 0x00BD, kNameMo = 0x00BC, kNameSt = 0x00BE, kNameTn = 0x00BF, kNameCc = 0x00CE,
                   kNameWz = 0x00D0, kNameRd = 0x00E0;
constexpr int kMaxTimers = 7;
struct Actor {
    uint16_t name = 0;
    HitChain chain;
    int16_t timers[kMaxTimers] = {};  // countdowns before its execute
    int16_t stun = 0, noguard = 0;
    int8_t hp = 0;
    int32_t mode = 0;                 // ReDead
    float frame = 0;
    bool waited = false;              // ReDead: this cry-wait's grab delay is done
    uint64_t quiet_until = 0;         // ReDead: no cry before this step (just out of a shortened stagger)
    float cry_radius = -1;            // ReDead: the cry radius to put back after its execute (-1: none)
    bool shortened = false;           // ReDead: the mod shortened its current stagger
};
std::unordered_map<uint32_t, Actor> g_actors;  // by actor address; game thread
uint32_t g_link = 0;
uint64_t g_step = 0, g_synced = 0;
int g_last_on = -1;

bool blocked() { return ld8(kPlay + kEventMode) || ld8(kPlay + kNextStage); }
// Link is swinging an ordinary cut (the A/F/R/L combo): not a spin, parry, jump cut, finisher or HD's extra combo cuts
bool ordinary_cut() {
    if (!g_link) return false;
    const auto s = combat::strike(ld32(g_link + kCurProc));
    const uint8_t cut = ld8(g_link + 0x3AC);  // mCutType; 0x69E8 strong jump cut
    return (s == combat::Strike::kLight || s == combat::Strike::kMedium) && cut >= 1 && cut <= 4 && !ld8(g_link + 0x69E8);
}
void trace(const char* what, uint32_t a, int before, int after, uint32_t nth = 0) {
    if (!tracing()) return;
    std::fprintf(stderr, "[enemy-ai] step %llu %s %08X %d -> %d", (unsigned long long)g_step, what, a, before, after);
    if (nth) std::fprintf(stderr, " hit #%u", nth);
    std::fputc('\n', stderr);
}

// ---- families ----
// A wait rule: in `action`, a countdown `timer` the enemy's own code just loaded (at least `at_least`) is scaled.
struct Wait { int16_t action; uint8_t timer; float mult; int16_t at_least; };
struct Family {
    uint16_t name;
    const char* tag;
    uint32_t action; uint8_t action_bytes;  // where the state machine's action lives
    uint32_t timers; uint8_t ntimers;       // s16 countdowns
    Wait waits[2]; uint8_t nwaits;
    uint32_t stun, knocked, noguard;        // damagereaction families: an ordinary body cut loads stun 10 (0: none)
};
// Offsets from the decompilation (decomp/wwhd_src), each checked against the recompiled code.
constexpr Family kFamilies[] = {
    // Darknut tn_class: damagereaction at +0x590; mCountDownTimers +0x4F8 ([1] steps between moves, [3] attack-roll
    // delay) in FIGHT_RUN (4); no-guard timer +0x50A (25 after a hit)
    {kNameTn, "tn", 0x596, 2, 0x4F8, 5, {{4, 1, .6f, 2}, {4, 3, .6f, 2}}, 2, 0xA4E, 0xA4C, 0x50A},
    // Moblin daMo2_c: damagereaction at +0x8BC; mTimers +0x848 ([1] strafe steps) in FIGHT_RUN; no-guard +0x85A
    {kNameMo, "mo", 0x8C2, 2, 0x848, 5, {{4, 1, .6f, 2}}, 1, 0xD7A, 0xD78, 0x85A},
    // Bokoblin daBk_c: damagereaction at +0x49C; mTimers +0x418 ([1] strafe steps, rnd 20..40) in FIGHT_RUN
    {kNameBk, "bk", 0x4A2, 2, 0x418, 5, {{4, 1, .6f, 2}}, 1, 0x95A, 0x958, 0},
    // Stalfos st_class: mActionState +0x3E2, mTimers +0x408: in the fight (5) [0] the strafe between swings
    // (rnd 30..80); in patrol (0) [1] the wait before it re-engages after a swing (rnd 0..40)
    {kNameSt, "st", 0x3E2, 2, 0x408, 5, {{5, 0, .6f, 2}, {0, 1, .7f, 2}}, 2, 0, 0, 0},
    // Wizzrobe daWZ_c: mAction u8 +0x468 (0 normal), mTimers +0x4F0: [0] the 90-step charge before it shoots,
    // [1] the wait before it reappears while its summons live (rnd 100..200)
    {kNameWz, "wz", 0x468, 1, 0x4F0, 5, {{0, 0, .6f, 2}, {0, 1, .6f, 2}}, 2, 0, 0, 0},
    // ChuChu daCC_c: mCurrAction u8 +0x3FC (0 normal), mTimers +0x456: [0] lying down between hops (rnd 70..85)
    {kNameCc, "cc", 0x3FC, 1, 0x456, 7, {{0, 0, .5f, 60}}, 1, 0, 0, 0},
};
const Family* family_of(uint16_t name) {
    for (const Family& f : kFamilies)
        if (f.name == name) return &f;
    return nullptr;
}
int action_of(const Family& f, uint32_t a) { return f.action_bytes == 1 ? ld8(a + f.action) : ld_s16(a + f.action); }

// Darknut equipment type +0x4DD ((angle.x >> 5) & 7): 4 and 5 wear the cape, the Mighty Darknut
bool mighty(uint32_t a) { return ld8(a + 0x4DD) >= 4; }

// Ordinary-cut stagger by family: medium enemies resist moderately, heavy strongly, the Mighty Darknut most.
// Light enemies (the plain Bokoblin, ChuChu, Miniblin, Keese) keep theirs.
struct Stagger { const Resistance* r; float base; };
Stagger stagger_for(uint16_t name, uint32_t a) {
    switch (name) {
    case kNameTn: return mighty(a) ? Stagger{&kElite, .4f} : Stagger{&kStrong, .5f};
    case kNameMo: return ld8(a + 0x3D8) == 1 ? Stagger{} : Stagger{&kModerate, .5f};  // Forsaken Fortress lantern: as is
    case kNameBk: return (ld8(a + 0x3F0) || ld8(a + 0x3F1)) ? Stagger{&kModerate, .6f} : Stagger{};  // shield or machete
    default: return {};
    }
}
bool elite(const Actor& s, uint32_t a) { return s.name == kNameTn && mighty(a); }

void family_before(const Family& f, uint32_t a, Actor& s) {
    for (int i = 0; i < f.ntimers; ++i) s.timers[i] = ld_s16(a + f.timers + 2 * i);
    if (f.stun) s.stun = ld_s16(a + f.stun);
    if (f.noguard) s.noguard = ld_s16(a + f.noguard);
    s.hp = int8_t(ld8(a + kHealth));
}
void family_after(const Family& f, uint32_t a, Actor& s) {
    const int act = action_of(f, a);
    // a damagereaction enemy that just lost health is reacting, not idling: its timers are left to the stagger rules
    const bool hit = f.stun && int8_t(ld8(a + kHealth)) < s.hp;
    // downtime: a wait the enemy just loaded in the state the rule names
    for (int w = 0; w < f.nwaits && !hit; ++w) {
        const Wait& rule = f.waits[w];
        if (act != rule.action) continue;
        const uint32_t t = a + f.timers + 2 * rule.timer;
        const int16_t now = ld_s16(t);
        if (!freshly_set(s.timers[rule.timer], now) || now < rule.at_least) continue;
        const int16_t cut = scale_wait(now, elite(s, a) ? rule.mult - .1f : rule.mult);
        st_s16(t, cut);
        trace(f.tag, a, now, cut, 0);
    }
    if (!hit || ld_s16(a + f.knocked) || !ordinary_cut()) return;
    // the stagger an ordinary cut loaded: on the body the stun timer (10, reaction 5), on the head a flinch that
    // stands it still in FIGHT_RUN for timer[1] (30, reaction 4). Strong cuts, parries and items take other paths.
    uint32_t at = 0;
    if (ld_s16(a + f.stun) == 10 && freshly_set(s.stun, 10)) at = a + f.stun;
    else if (act == 4 && freshly_set(s.timers[1], ld_s16(a + f.timers + 2))) at = a + f.timers + 2;
    const Stagger g = stagger_for(s.name, a);
    if (!at || !g.r) return;
    const uint32_t nth = chain_hit(s.chain, g_step, g.r->reset_steps);
    const float keep = keep_for(*g.r, nth);
    const int16_t loaded = ld_s16(at), kept = scaled_stun(loaded, g.base, keep);
    st_s16(at, kept);
    // the no-guard window after a hit goes with the stagger, so a resisting enemy can guard again sooner
    if (f.noguard) {
        const int16_t ng = ld_s16(a + f.noguard);
        if (freshly_set(s.noguard, ng)) st_s16(a + f.noguard, scaled_stun(ng, g.base, keep));
    }
    // a Darknut past the second hit of a string rolls its next attack at once: readable retaliation, no new attack
    if (s.name == kNameTn && nth >= 3) st_s16(a + f.timers + 2 * 3, 0);
    trace(at == a + f.stun ? "stagger" : "flinch", a, loaded, kept, nth);
}

// ---- ReDead ----
// daRd_c (name 0xE0): +0x3C8 s32 mode (1 damage, 3 death, 6 cry-wait, 7 grab), +0x3E1 u8 hit type (0 ordinary
// slash), +0x3EC morf (+0x98 f32 rate, +0x9C f32 frame, +0xA2 s16 end frame); the stagger is the DAMAGE animation
// (restarted by each hit); +0x4F0 s32 mTimer2 (the cry-wait's delay before a grab, 45).
constexpr uint32_t kRdMode = 0x3C8, kRdHitType = 0x3E1, kRdMorf = 0x3EC, kRdTimer2 = 0x4F0;
constexpr uint32_t kMorfRate = 0x98, kMorfFrame = 0x9C, kMorfEnd = 0xA2;
constexpr int32_t kRdDamage = 1, kRdCryWait = 6;
constexpr float kRdStunBase = 0.4f;   // the damage animation runs 2.5 times as fast: -60%
constexpr float kRdRecovery = 0.7f;   // the cry-wait's delay before it can grab: -30% (its cry cooldown is untouched)
// Out of DAMAGE it walks (MOVE), which checks its cry before its grab: a shorter stagger would mean more cries. For
// the steps its stagger lost, its cry radius (daRd_HIO_c +0x38, 500, shared) reads 0 during its own execute only.
const uint32_t kRdCryRadius = GD(0x1046D6A0 + 0x38);
constexpr uint64_t kRdQuietSteps = 20;

void rd_before(uint32_t a, Actor& s) {
    const int32_t was = s.mode;
    s.mode = int32_t(ld32(a + kRdMode));
    if (was == kRdDamage && s.mode != kRdDamage && s.shortened) s.quiet_until = g_step + kRdQuietSteps, s.shortened = false;
    if (g_on.load(std::memory_order_relaxed) && g_step < s.quiet_until && !blocked()) {
        s.cry_radius = float(ldf32(kRdCryRadius));
        stf32(kRdCryRadius, 0.f);
    }
    if (s.mode != kRdCryWait) s.waited = false;
    const uint32_t morf = ld32(a + kRdMorf);
    s.frame = morf ? float(ldf32(morf + kMorfFrame)) : 0.f;
}
void rd_after(uint32_t a, Actor& s) {
    const int32_t mode = int32_t(ld32(a + kRdMode));
    // the cry-wait often starts inside the grab's event, which reloads the delay each step: cut it once, at the
    // first step outside the event
    if (mode == kRdCryWait && !s.waited) {
        s.waited = true;
        const int32_t t2 = int32_t(ld32(a + kRdTimer2));
        if (t2 > 1) {
            const int32_t cut = std::max<int32_t>(1, int32_t(std::lround(t2 * kRdRecovery)));
            st32(a + kRdTimer2, uint32_t(cut));
            trace("rd grab delay", a, t2, cut);
        }
    }
    if (mode != kRdDamage) return;
    const uint32_t morf = ld32(a + kRdMorf);
    if (!morf) return;
    const float frame = float(ldf32(morf + kMorfFrame));
    const bool started = s.mode != kRdDamage || frame < s.frame;  // entered, or restarted by another hit
    if (!started || ld8(a + kRdHitType) != 0 || !ordinary_cut()) return;
    const uint32_t nth = chain_hit(s.chain, g_step, kStrong.reset_steps);
    const float keep = kRdStunBase * keep_for(kStrong, nth);
    if (keep <= 0.f) {
        stf32(morf + kMorfFrame, float(ld_s16(morf + kMorfEnd)));  // no stagger left: the animation ends now
        s.shortened = true;
        trace("rd stagger end", a, 0, 0, nth);
    } else {
        stf32(morf + kMorfRate, 1.f / keep);
        s.shortened = true;
        trace("rd stagger rate x100", a, 100, int(100.f / keep), nth);
    }
}

// ---- development aids ----
// WWHD_ENEMY_AI_TRACE=1 also logs every step of each tuned enemy (with the switch on or off, for before/after
// numbers): "st" lines with Link's procedure, the enemy's action, stagger, timers and health
void trace_state(uint32_t a, const Actor& s) {
    const uint32_t lp = g_link ? ld32(g_link + kCurProc) : 0;
    if (const Family* f = family_of(s.name)) {
        std::fprintf(stderr, "[enemy-ai] st %llu %s %08X link %02X act %d stun %d t", (unsigned long long)g_step, f->tag, a,
                     lp, action_of(*f, a), f->stun ? ld_s16(a + f->stun) : 0);
        for (int i = 0; i < f->ntimers; ++i) std::fprintf(stderr, " %d", ld_s16(a + f->timers + 2 * i));
        std::fprintf(stderr, " hp %d\n", int8_t(ld8(a + kHealth)));
    } else {
        const uint32_t morf = ld32(a + kRdMorf);
        std::fprintf(stderr, "[enemy-ai] st %llu rd %08X link %02X act %d frame %.1f rate %.2f t2 %d hp %d\n",
                     (unsigned long long)g_step, a, lp, int32_t(ld32(a + kRdMode)), morf ? ldf32(morf + kMorfFrame) : 0.0,
                     morf ? ldf32(morf + kMorfRate) : 0.0, int32_t(ld32(a + kRdTimer2)), int8_t(ld8(a + kHealth)));
    }
}
// WWHD_TEST_ENEMY_AI_SPAWN=name:params[:angleX],... at Link step WWHD_TEST_ENEMY_AI_SPAWN_AT (default 300): enemies
// (process name and params hex) made 350 units in front of Link, side by side, facing him, in his layer.
// angleX carries the Darknut's equipment (bits 5..7; 0xA0 a Mighty Darknut).
void test_spawn(Cpu* c, uint32_t link) {
    static const char* spec = std::getenv("WWHD_TEST_ENEMY_AI_SPAWN");
    static const uint64_t at = [] { const char* v = std::getenv("WWHD_TEST_ENEMY_AI_SPAWN_AT"); return v ? std::strtoull(v, nullptr, 10) : 300ull; }();
    if (!spec || g_step != at) return;
    const uint32_t scratch = mem::fixed_slot(mem::kFixLinkScratch) + 0x40;
    const float lx = float(ldf32(link + 0x314)), ly = float(ldf32(link + 0x318)), lz = float(ldf32(link + 0x31C));
    const int16_t facing = int16_t(ld16(link + 0x32A));
    const float yaw = float(facing) * 3.14159265f / 32768.f, fx = std::sin(yaw), fz = std::cos(yaw);
    int n = 0;
    for (const char* p = spec; *p;) {
        char* end = nullptr;
        const unsigned long name = std::strtoul(p, &end, 16);
        const unsigned long params = *end == ':' ? std::strtoul(end + 1, &end, 16) : 0xFFFFFFFFul;
        const unsigned long ax = *end == ':' ? std::strtoul(end + 1, &end, 16) : 0ul;
        const float side = float(n++) * 160.f;
        stf32(scratch, lx + fx * 350.f + fz * side);
        stf32(scratch + 4, ly);
        stf32(scratch + 8, lz + fz * 350.f - fx * side);
        st16(scratch + 12, uint16_t(ax)), st16(scratch + 14, uint16_t(facing + 0x8000)), st16(scratch + 16, 0);
        for (uint32_t k = 0; k < 3; ++k) stf32(scratch + 20 + 4 * k, 1.f);
        Cpu k = *c;
        const uint32_t previous = guest_call(&k, GC(0x025DED64), {});  // the current process layer
        guest_call(&k, GC(0x025DEAB4), {ld32(link + 0x2C)});            // Link's layer
        const uint32_t pid = guest_call(&k, GC(0x025D5834), {uint32_t(name), uint32_t(params), scratch,
                                                              uint32_t(int8_t(ld8(link + 0x326))), scratch + 12, scratch + 20,
                                                              0xFFFFFFFFu, 0});  // fopAcM_create
        guest_call(&k, GC(0x025DEAB4), {previous});
        std::fprintf(stderr, "[enemy-ai] test spawn %03lX params %08lX angle.x %04lX: pid %08X at step %llu\n", name, params,
                     ax, pid, (unsigned long long)g_step);
        if (*end != ',') break;
        p = end + 1;
    }
}

}  // namespace

bool enemy_ai() { return g_on.load(); }
void set_enemy_ai(bool on) { g_on = on; }

void enemy_ai_before(Cpu* c, uint32_t proc, bool is_link) {
    if (is_link) {
        g_link = proc;
        ++g_step;
        const bool on = g_on.load(std::memory_order_relaxed);
        if (int(on) != g_last_on || g_step - g_synced >= 30) {  // tuning blocks: on change, and once a second
            sync_patches(on);
            g_last_on = on;
            g_synced = g_step;
        }
        test_spawn(c, proc);
        return;
    }
    if (!(g_on.load(std::memory_order_relaxed) || tracing()) || ld8(proc + kGroup) != kGroupEnemy) return;
    const uint16_t name = ld16(proc + kProcName);
    const Family* f = family_of(name);
    if (!f && name != kNameRd) return;
    Actor& s = g_actors[proc];
    if (s.name != name) s = Actor{name};
    if (f) family_before(*f, proc, s); else rd_before(proc, s);
}

void enemy_ai_after(uint32_t proc, bool is_link) {
    if (is_link) return;
    const auto it = g_actors.find(proc);
    if (it == g_actors.end()) return;
    if (it->second.cry_radius >= 0) {  // the ReDead's quiet window: its cry radius back for everyone else
        stf32(kRdCryRadius, it->second.cry_radius);
        it->second.cry_radius = -1;
    }
    if (ld8(proc + kGroup) != kGroupEnemy || ld16(proc + kProcName) != it->second.name) return;
    if (tracing()) trace_state(proc, it->second);
    if (!g_on.load(std::memory_order_relaxed) || blocked()) return;
    if (int8_t(ld8(proc + kHealth)) <= 0) return;  // dying: the game's own death plays out
    if (const Family* f = family_of(it->second.name)) family_after(*f, proc, it->second); else rd_after(proc, it->second);
}

void enemy_ai_reset() {
    g_actors.clear();
    g_link = 0;
}

}  // namespace mods
