// SPDX-License-Identifier: MPL-2.0
// Great Sea overhaul (naval.h; rules in naval_policy.h). Like enemy_ai.cpp it acts around each naval
// enemy's execute (fpcM_Execute's hook, game_hooks.cpp): before, it notes the enemy's countdowns; after, a wait the
// enemy's own code just loaded is scaled, and a shot about to leave is held while another shooter fired a moment
// ago. A few constants in the game's tuning blocks change while the switch is on, each only when it still holds the
// value the decompilation gives (a wrong address is left alone and logged). The enemies' state machines,
// telegraphs, health, damage, weak points and rewards stay the game's. Only on the sea stage, never in an event.
//
// Guest facts (USA; decomp/wwhd_src; audit notes in docs/great-sea-overhaul.md):
//   save (*0x101F84DC) +0x644 event bits (0x0A02 at byte 0x0A), +0xDF collect mSymbol (bit 0 Nayru's Pearl)
//   g_dComIfG_gameInfo GD(0x1046F0B0) +0x5292 event mode, +0x514C next-stage enable, +0x5134 stage name
//   fopAc_ac_c +0x08 process name, +0x3A1 health
// Development only (none of these is in the mod manager):
//   WWHD_NAVAL_TRACE=1 logs each change and each attack (with the switch off too: the game's own pacing)
//   WWHD_NAVAL_CURSE=0|1 forces the curse off or on
//   WWHD_NAVAL_SPAWN=name:params[,...] at Link step WWHD_NAVAL_SPAWN_AT (default 300): actors made 900 units ahead
//   of Link, 400 apart, in his layer (e.g. E5:FFFFFF31 a ring of three Gyorgs, E3:FFFFFF01 a sea Octorok)
#include "naval.h"
#include "naval_policy.h"
#include "guest_addr.h"
#include "runtime.h"
#include "../runtime.h"

#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <unordered_map>

namespace mods {
namespace {
using namespace sea;

bool env_on(const char* n) { const char* v = std::getenv(n); return v && std::atoi(v) != 0; }
std::atomic<bool> g_on{env_on("WWHD_MOD_NAVAL_FOES")};
std::atomic<bool> g_handling{env_on("WWHD_MOD_BOAT_HANDLING")};
std::atomic<bool> g_storms{env_on("WWHD_MOD_CURSED_STORMS")};
bool tracing() { static const bool on = env_on("WWHD_NAVAL_TRACE"); return on; }
int curse_override() {  // -1 the game's rule, 0 never, 1 always (development only)
    static const int v = [] { const char* e = std::getenv("WWHD_NAVAL_CURSE"); return e ? std::atoi(e) != 0 : -1; }();
    return v;
}

const uint32_t kPlay = GD(0x1046F0B0), kSavePtr = GD(0x101F84DC);
constexpr uint32_t kEventMode = 0x5292, kNextStage = 0x514C, kStageName = 0x5134;
constexpr uint32_t kSaveEvents = 0x644, kSaveSymbols = 0xDF;
constexpr uint32_t kProcName = 0x08, kHealth = 0x3A1;

int16_t ld_s16(uint32_t a) { return int16_t(ld16(a)); }
int32_t ld_s32(uint32_t a) { return int32_t(ld32(a)); }

bool on_sea() { return std::strncmp(reinterpret_cast<const char*>(mem::ptr(kPlay + kStageName)), "sea", 8) == 0; }
bool blocked() { return ld8(kPlay + kEventMode) || ld8(kPlay + kNextStage); }
bool curse_now() {
    if (curse_override() >= 0) return curse_override() != 0;
    const uint32_t save = ld32(kSavePtr);
    return save && cursed(ld8(save + kSaveEvents + kEndlessNightByte), ld8(save + kSaveSymbols));
}

uint64_t g_step = 0, g_last_shot = 0;
bool g_sea = false, g_curse = false, g_live = false;  // g_live: the switch is on (else only traced)
Profile g_prof = profile(false, false);

void trace(const char* what, uint32_t a, long before, long after) {
    if (tracing())
        std::fprintf(stderr, "[naval] step %llu %s %08X %ld -> %ld%s\n", (unsigned long long)g_step, what, a, before, after,
                     g_curse ? " (cursed)" : "");
}

// ---- tuning blocks (HIO): the game's value scaled by one of the profile's multipliers ----
enum class Use : uint8_t { kWait, kDetect, kRecover };
struct Patch {
    uint32_t addr;  // canonical (USA) data address
    bool is_float;
    float expect;   // the game's own value (decomp); anything else there means a wrong address: left alone
    Use use;
    float written = NAN;
    bool warned = false;
};
Patch g_patches[] = {
    // warship daOship_HIO_c l_HIO 0x1046CB48
    {0x1046CB48 + 0x36, false, 200.f, Use::kWait},    // cooldown in range C / moving in range B, 200
    {0x1046CB48 + 0x28, true, 2500.f, Use::kDetect},  // range A boundary (short cooldown) 2500
    {0x1046CB48 + 0x2C, true, 6000.f, Use::kDetect},  // range B boundary 6000 (12000 engagement limit kept)
    // platform cannon daObj_Canon_HIO_c 0x10469460
    {0x10469460 + 0x3E, false, 30.f, Use::kWait},     // wait before it picks a target, 30 (the 30-step slew is kept)
    // Gyorg ring controller daGy_Ctrl_HIO_c 0x10464634
    {0x10464634 + 0x06, false, 100.f, Use::kRecover}, // first Gyorg after 100
    {0x10464634 + 0x08, false, 240.f, Use::kRecover}, // the next ones every 240
};
float read_patch(const Patch& p) { const uint32_t a = GD(p.addr); return p.is_float ? float(ldf32(a)) : float(ld_s16(a)); }
void write_patch(const Patch& p, float v) {
    const uint32_t a = GD(p.addr);
    if (p.is_float) stf32(a, v); else st16(a, uint16_t(int16_t(std::lround(v))));
}
float mult_for(Use u, const Profile& pr) { return u == Use::kWait ? pr.wait : u == Use::kDetect ? pr.detect : pr.recover; }
// on: each block holds the profile's value (a save state may have put the original back); off: the original
void sync_patches(bool on) {
    for (Patch& p : g_patches) {
        const float now = read_patch(p);
        const bool ours = !std::isnan(p.written) && now == p.written;
        if (now != p.expect && !ours) {
            if (!p.warned) std::fprintf(stderr, "[naval] tuning %08X holds %g, not %g: left alone\n", p.addr, now, p.expect);
            p.warned = true;
            continue;
        }
        float want = on ? p.expect * mult_for(p.use, g_prof) : p.expect;
        if (!p.is_float) want = float(std::lround(want));
        if (now != want) write_patch(p, want);
        p.written = on ? want : NAN;
    }
}

// ---- per-enemy rules ----
constexpr uint16_t kNameOship = 0x00B3, kNameCanon = 0x003F, kNameGy = 0x00E4, kNamePh = 0x00D1, kNameOq = 0x00E3;
struct Actor {
    uint16_t name = 0;
    int32_t mode = 0, timer = 0, timer2 = 0;  // before its execute
    float notice = -1, height = -1, home = -1; // Seahat: its own ranges, as created
};
std::unordered_map<uint32_t, Actor> g_actors;  // by actor address; game thread

// a mod's own copy (story_enemies) runs under a private profile id at +0xE: its native family
uint16_t family(uint32_t a) {
    const uint16_t n = ld16(a + kProcName);
    switch (ld16(a + 0xE)) {
    case 0x7FDD: return kNameOship;  // story_enemies_more::kWarshipProfile
    case 0x7FD9: return kNameCanon;  // kWallCannonProfile
    case 0x7FF3: return kNamePh;     // the Peahat row (the Seahat variant)
    case 0x7FE8: return kNameOq;     // the Octorok row
    default: return n;
    }
}
bool naval(uint16_t n) { return n == kNameOship || n == kNameCanon || n == kNameGy || n == kNamePh || n == kNameOq; }
void claim(uint64_t at) { if (at > g_last_shot) g_last_shot = at; }  // the latest shot, fired or reserved
void shot(uint32_t a, const char* who) {
    claim(g_step);
    trace(who, a, 0, 1);
}
// a fire countdown about to run out while another shot left moments ago: hold it. Held shooters are staggered by
// their address, so two held to the same moment do not leave together; one let through claims the moment.
template <class Ld, class St> void space_shot(uint32_t addr, Ld ld, St st, const char* who, bool claim_it) {
    const int32_t t = ld(addr);
    if (!g_live || t != 1) return;  // runs out next step (0 is idle: never held or claimed)
    const int32_t held = hold_for_gap(t, g_step, g_last_shot);
    if (held != t) {
        const int32_t staggered = held + int32_t((addr >> 5) & 7);
        st(addr, staggered), trace(who, addr, t, staggered);
    } else if (claim_it) {
        claim(g_step + uint64_t(t));
    }
}
const auto ld_t32 = [](uint32_t a) { return ld_s32(a); };
const auto st_t32 = [](uint32_t a, int32_t v) { st32(a, uint32_t(v)); };
const auto ld_t16 = [](uint32_t a) { return int32_t(ld_s16(a)); };
const auto st_t16 = [](uint32_t a, int32_t v) { st16(a, uint16_t(int16_t(v))); };

// Warship daOship_c: mCurrentProc s32 +0x3C8 (0 wait, 1 attack, 2 damage, 3 sinking, 4..6 ranges A..C, 7 range D);
// mAimCounter s32 +0xE88 (aim error (6 - it) * 500 short of Link), mAttackTimer s32 +0xE90, mPlFireTimer s32 +0xE98
// (its answer to the boat's cannon, kept: a reaction the player reads)
constexpr uint32_t kOsMode = 0x3C8, kOsAim = 0xE88, kOsAttack = 0xE90, kOsAnswer = 0xE98;
void oship_before(uint32_t a, Actor& s) {
    s.mode = ld_s32(a + kOsMode);
    // the error that shrinks as the boat keeps firing starts smaller: a warship aims better from the first shot
    // (never perfectly: its base error of 300 + distance stays, and it still falls short)
    const int32_t floor = g_curse ? 3 : 2, aim = ld_s32(a + kOsAim);
    if (g_live && aim >= 0 && aim < floor) st32(a + kOsAim, uint32_t(floor));
}
void oship_after(uint32_t a, Actor& s) {
    const int32_t mode = ld_s32(a + kOsMode);
    if (mode == 1 && s.mode != 1) shot(a, "warship attack");
    if (mode >= 4 && mode <= 6) {
        space_shot(a + kOsAttack, ld_t32, st_t32, "warship hold", true);  // in range: it fires when this runs out
        space_shot(a + kOsAnswer, ld_t32, st_t32, "warship answer hold", true);
    }
}

// Platform cannon daObj_Canon_c: mCurMode s32 +0x3AC (0 wait, 1 attack: the slew, then the shot), mModeTimer s32 +0x560
constexpr uint32_t kCnMode = 0x3AC, kCnTimer = 0x560;
void canon_before(uint32_t a, Actor& s) { s.mode = ld_s32(a + kCnMode); }
void canon_after(uint32_t a, Actor& s) {
    // its wait cycles whether or not Link is in its area, so the spacing acts on the attack: the 30-step slew (the
    // telegraph) is lengthened until the gap since the last shot has passed, and the shot it ends in is claimed
    if (ld_s32(a + kCnMode) != 1 || s.mode == 1) return;
    const int32_t slew = ld_s32(a + kCnTimer);
    const int32_t at = g_live ? hold_for_gap(slew, g_step, g_last_shot) : slew;
    const int32_t longer = at + (at != slew ? int32_t((a >> 5) & 7) : 0);
    if (longer != slew) st32(a + kCnTimer, uint32_t(longer)), trace("cannon slew", a, slew, longer);
    claim(g_step + uint64_t(longer));
}

// Gyorg daGy_c: mMode s32 +0x3CC (1 circling its ring slot), mTimer s32 +0xA30: the circling wait before it rams
// (rnd 90..240 swimming Link, 180..360 the boat); it counts down only while the boat is slow, so sailing still evades
constexpr uint32_t kGyMode = 0x3CC, kGyTimer = 0xA30;
constexpr int32_t kGyFloor = 60;  // a group never strikes all at once off one shortened roll
void gy_before(uint32_t a, Actor& s) { s.timer = ld_s32(a + kGyTimer); }
void gy_after(uint32_t a, Actor& s) {
    if (ld_s32(a + kGyMode) != 1) return;
    const int32_t now = ld_s32(a + kGyTimer);
    if (!freshly_set(s.timer, now) || now < 90) return;
    const int32_t cut = scale_wait(now, g_prof.wait, kGyFloor);
    if (cut != now) st32(a + kGyTimer, uint32_t(cut)), trace("gyorg circle wait", a, now, cut);
}

// Seahat ph_class (mType u8 +0x45A, 0 a Peahat: left alone): mAction u8 +0x45B (0 fly), mMode s16 +0x462 (fly 4..5 the
// pause after a charge), mActionTimer s16 +0x480, mAttackDelay s16 +0x48E (60 between charges), ranges from its home:
// mHomeRange f32 +0x4A8 (give-up), mNoticeRange +0x4AC, mNoticeHeight +0x4B0
constexpr uint32_t kPhType = 0x45A, kPhAction = 0x45B, kPhMode = 0x462, kPhTimer = 0x480, kPhDelay = 0x48E,
                   kPhHome = 0x4A8, kPhNotice = 0x4AC, kPhHeight = 0x4B0;
void ph_before(uint32_t a, Actor& s) {
    if (s.notice < 0)
        trace("seahat seen: action/mode", a, ld8(a + kPhAction), ld_s16(a + kPhMode));
    s.mode = ld_s16(a + kPhMode);
    if (s.notice < 0) s.notice = float(ldf32(a + kPhNotice)), s.height = float(ldf32(a + kPhHeight)), s.home = float(ldf32(a + kPhHome));
    // its ranges follow the profile (the curse: farther, and a longer chase); written from the created values, so
    // nothing compounds and the curse lifting puts them back
    s.timer = ld_s16(a + kPhDelay);
    s.timer2 = ld_s16(a + kPhTimer);
    if (!g_live) return;
    const float notice = s.notice * g_prof.detect;
    stf32(a + kPhNotice, notice);
    stf32(a + kPhHeight, s.height * g_prof.detect);
    stf32(a + kPhHome, std::fmax(s.home * g_prof.pursue, notice + 800.f));
}
void ph_after(uint32_t a, Actor& s) {
    if (ld8(a + kPhAction) == 0 && s.mode == 1 && ld_s16(a + kPhMode) == 2) trace("seahat charge", a, 1, 2);
    const int32_t delay = ld_s16(a + kPhDelay);
    if (freshly_set(s.timer, delay)) {
        const int32_t cut = scale_wait(delay, g_prof.wait, 24);
        if (cut != delay) st16(a + kPhDelay, uint16_t(int16_t(cut))), trace("seahat charge delay", a, delay, cut);
    }
    const int16_t mode = ld_s16(a + kPhMode);
    const int32_t t = ld_s16(a + kPhTimer);
    if (ld8(a + kPhAction) == 0 && (mode == 4 || mode == 5) && freshly_set(s.timer2, t)) {  // the pause before it returns
        const int32_t cut = scale_wait(t, g_prof.recover, 10);
        if (cut != t) st16(a + kPhTimer, uint16_t(int16_t(cut))), trace("seahat pause", a, t, cut);
    }
}
void ph_off(uint32_t a, Actor& s) {  // switch off: its created ranges back
    if (s.notice < 0) return;
    stf32(a + kPhNotice, s.notice), stf32(a + kPhHeight, s.height), stf32(a + kPhHome, s.home);
}

// Octorok oq_class: mType u8 +0x3DC (0, 1, 4, 5 octoroks; 2, 3 spawners and 6 the rock left alone), mAction u8 +0x3DF
// (0xA idle, 0xB attack), mMode u8 +0x3E0 (3 on the surface), mTimer[0] s16 +0x3E6: the cooldown the attack's end
// loads (60..119 rocks, 100..199 bombs). The attack itself (its animation) is the telegraph, unchanged.
constexpr uint32_t kOqType = 0x3DC, kOqAction = 0x3DF, kOqMode = 0x3E0, kOqTimer = 0x3E6;
bool oq_fighter(uint32_t a) { const uint8_t t = ld8(a + kOqType); return t == 0 || t == 1 || t == 4 || t == 5; }
void oq_before(uint32_t a, Actor& s) { s.mode = ld8(a + kOqAction); s.timer = ld_s16(a + kOqTimer); }
void oq_after(uint32_t a, Actor& s) {
    const uint8_t action = ld8(a + kOqAction);
    if (action == 0xB && s.mode != 0xB) shot(a, "octorok attack");
    if (action != 0xA || ld8(a + kOqMode) != 3) return;
    const int32_t now = ld_s16(a + kOqTimer);
    if (s.mode == 0xB && freshly_set(s.timer, now) && now >= 60) {
        const int32_t cut = scale_wait(now, g_prof.wait, 30);
        if (cut != now) st16(a + kOqTimer, uint16_t(int16_t(cut))), trace("octorok cooldown", a, now, cut);
    } else {
        space_shot(a + kOqTimer, ld_t16, st_t16, "octorok hold", false);  // claimed by its attack
    }
}

// ---- boat handling: the King of Red Lions (daShip_c, process 0xA5) ----
// After the boat's own step, the turn that step made is scaled: the cannon's aim in cannon mode (free or locked on,
// pitch kept inside the game's 0x1556..0x4000), and the heading while Link steers (sail or paddle). Never while a
// tornado or whirlpool moves the boat, in an event, or in any other mode (story, tact warp, crane, getting off).
constexpr uint16_t kNameShip = 0x00A5;
constexpr uint32_t kShMode = 0x635, kShTornado = 0x704, kShWhirl = 0x70C, kShCannonY = 0x67C, kShCannonX = 0x67E;
constexpr uint32_t kCurAngleY = 0x322, kShapeAngleY = 0x32A;  // fopAc_ac_c current.angle.y, shape_angle.y
constexpr uint8_t kShSail = 1, kShPaddle = 2, kShCannon = 9;
struct Ship { uint8_t mode = 0xFF;  // 0xFF: not noted this step
    int16_t yaw = 0, cy = 0, cx = 0; } g_ship;
void ship_before(uint32_t a) {
    g_ship = {ld8(a + kShMode), ld_s16(a + kShapeAngleY), ld_s16(a + kShCannonY), ld_s16(a + kShCannonX)};
}
void ship_after(uint32_t a) {
    const uint8_t mode = ld8(a + kShMode);
    if (mode != g_ship.mode || ld32(a + kShTornado) || ld32(a + kShWhirl)) return;
    if (mode == kShCannon) {
        st16(a + kShCannonY, uint16_t(amplify_turn(g_ship.cy, ld_s16(a + kShCannonY), kCannonAimFactor)));
        st16(a + kShCannonX, uint16_t(clamp_pitch(amplify_turn(g_ship.cx, ld_s16(a + kShCannonX), kCannonAimFactor))));
    } else if (mode == kShSail || mode == kShPaddle) {
        const int16_t yaw = amplify_turn(g_ship.yaw, ld_s16(a + kShapeAngleY), kSteerFactor);
        st16(a + kShapeAngleY, uint16_t(yaw));
        st16(a + kCurAngleY, uint16_t(yaw));  // setMoveAngle keeps the two equal
    }
}

// ---- the cursed storm: the game's own flashes (dKyr_thunder_move 02577138 runs them), started more often ----
// The thunder (g_env_light +0xAB0, EF_THUNDER) runs while mStatus is 1 (the curse sets thunder mode 1); from idle
// (mState 0) the game rolls a far flash (state 11: sky and fog light up) or a near one (state 1, its light at the
// camera, with the thunder sound). This rolls once more, with the extra chance, and starts the same states the same
// way; the game's step then runs the flash, its fade and its sound. Its own random numbers: the game's are untouched.
constexpr uint32_t kEnvLight = 0x02555D0C, kSetEffectLight = 0x0255B9C8, kThunder = 0xAB0, kThunderLight = 0x18;
const uint32_t kFarChance = GD(0x1004FD18), kNearChance = GD(0x1004FB08), kThunderPower = GD(0x1004FD1C),
               kThunderHeight = GD(0x1004F574);
void storm_step(Cpu* c, uint32_t link) {
    // The storm itself: the game flashes only while its weather sets a thunder mode (env +0xAB4; the weather dice
    // and kytag set it, 0 when the sky is calm). While the curse holds on the sea, a calm sky gets mode 1, the game's
    // ordinary storm; it is handed back (0) once the curse lifts, Link leaves the sea, or the switch goes off, and a
    // stage change clears it anyway (dKyw_wether_init). A mode the game set itself is never touched.
    static bool owned = false;
    const bool want = g_storms.load(std::memory_order_relaxed) && g_sea && g_curse && !blocked();
    if (!want && !owned) return;
    Cpu k = *c;
    const uint32_t env = guest_call(&k, GC(kEnvLight), {});
    if (!env) return;
    const uint32_t t = env + kThunder;
    if (tracing() && g_step % 150 == 0)
        std::fprintf(stderr, "[naval] step %llu thunder status %u state %u mode %d\n", (unsigned long long)g_step, ld8(t), ld8(t + 1), ld_s32(t + 4));
    if (!want) {
        if (ld_s32(t + 4) == 1) st32(t + 4, 0), trace("storm: calm again", t, 1, 0);
        owned = false;
        return;
    }
    if (ld_s32(t + 4) == 0) {  // the weather rewrites its mode every step, so this holds it each step
        if (!owned) trace("storm: raised", t, 0, 1);
        st32(t + 4, 1), owned = true;
    }
    if (ld8(t) != 1 || ld8(t + 1) != 0) return;  // not running yet (the game starts it next step), or a flash under way
    static std::minstd_rand rng{0x5EA};
    std::uniform_real_distribution<float> roll(0.f, 1.f);
    if (roll(rng) < storm_extra(ldf32(kFarChance))) {
        st8(t + 1, 11);
        trace("storm: far flash", t, 0, 11);
    } else if (ld_s32(t + 4) < 10 && roll(rng) < storm_extra(ldf32(kNearChance))) {
        const uint32_t light = t + kThunderLight;  // LIGHT_INFLUENCE: at Link (the game: the camera's eye, nearby)
        stf32(light, ldf32(link + 0x314)), stf32(light + 4, ldf32(link + 0x318)), stf32(light + 8, ldf32(link + 0x31C));
        st16(light + 0xC, 0), st16(light + 0xE, 0), st16(light + 0x10, 0);
        stf32(light + 0x14, ldf32(kThunderPower)), stf32(light + 0x18, ldf32(kThunderHeight));
        guest_call(&k, GC(kSetEffectLight), {light});
        st8(t + 1, 1);
        trace("storm: near flash", t, 0, 1);
    }
}

// ---- development: make naval enemies near Link (as enemy_ai's test spawn) ----
void test_spawn(Cpu* c, uint32_t link) {
    static const char* spec = std::getenv("WWHD_NAVAL_SPAWN");
    static const uint64_t at = [] { const char* v = std::getenv("WWHD_NAVAL_SPAWN_AT"); return v ? std::strtoull(v, nullptr, 10) : 300ull; }();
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
        const float side = float(n++) * 400.f;
        stf32(scratch, lx + fx * 900.f + fz * side), stf32(scratch + 4, ly), stf32(scratch + 8, lz + fz * 900.f - fx * side);
        st16(scratch + 12, 0), st16(scratch + 14, uint16_t(facing + 0x8000)), st16(scratch + 16, 0);
        for (uint32_t k = 0; k < 3; ++k) stf32(scratch + 20 + 4 * k, 1.f);
        Cpu k = *c;
        const uint32_t previous = guest_call(&k, GC(0x025DED64), {});  // the current process layer
        guest_call(&k, GC(0x025DEAB4), {ld32(link + 0x2C)});            // Link's layer
        const uint32_t pid = guest_call(&k, GC(0x025D5834), {uint32_t(name), uint32_t(params), scratch,
                                                              uint32_t(int8_t(ld8(link + 0x326))), scratch + 12, scratch + 20,
                                                              0xFFFFFFFFu, 0});  // fopAcM_create
        guest_call(&k, GC(0x025DEAB4), {previous});
        std::fprintf(stderr, "[naval] test spawn %03lX params %08lX: pid %08X at step %llu\n", name, params, pid,
                     (unsigned long long)g_step);
        if (*end != ',') break;
        p = end + 1;
    }
}

}  // namespace

bool naval_foes() { return g_on.load(); }
void set_naval_foes(bool on) { g_on = on; }
bool naval_cursed() { return curse_now(); }
bool boat_handling() { return g_handling.load(); }
bool cursed_storms() { return g_storms.load(); }
void set_cursed_storms(bool on) { g_storms = on; }
void set_boat_handling(bool on) { g_handling = on; }

void naval_before(Cpu* c, uint32_t proc, bool is_link) {
    if (is_link) {
        ++g_step;
        const bool on = g_on.load(std::memory_order_relaxed);
        const bool sea = on_sea(), curse = curse_now();
        const bool changed = sea != g_sea || curse != g_curse;
        if (changed && tracing())
            std::fprintf(stderr, "[naval] step %llu sea %d cursed %d\n", (unsigned long long)g_step, sea, curse);
        g_sea = sea, g_curse = curse;
        g_prof = on ? profile(true, curse && sea) : profile(false, false);  // the curse profile only out on the sea
        static int last_on = -1;
        static uint64_t synced = 0;
        if (changed || int(on) != last_on || g_step - synced >= 30) {  // tuning blocks: on change, and once a second
            sync_patches(on && sea);
            if (!on && last_on == 1)
                for (auto& [a, s] : g_actors)
                    if (s.name == kNamePh && family(a) == kNamePh) ph_off(a, s);
            last_on = on;
            synced = g_step;
        }
        if (tracing() && g_step % 150 == 0 && ld32(kSavePtr))
            std::fprintf(stderr, "[naval] step %llu life %u/%u\n", (unsigned long long)g_step, ld16(ld32(kSavePtr) + 0x22), ld16(ld32(kSavePtr) + 0x20));  // quarters (cheats.cpp)
        storm_step(c, proc);
        test_spawn(c, proc);
        return;
    }
    const uint16_t name = family(proc);
    if (name == kNameShip) {
        if (tracing() && g_step % 10 == 0)
            std::fprintf(stderr, "[naval] ship %llu mode %u yaw %d cannon %d %d speed %.1f\n", (unsigned long long)g_step,
                         ld8(proc + kShMode), ld_s16(proc + kShapeAngleY), ld_s16(proc + kShCannonY), ld_s16(proc + kShCannonX),
                         ldf32(proc + 0x370));
        if (g_handling.load(std::memory_order_relaxed) && !blocked()) ship_before(proc);
        else g_ship.mode = 0xFF;  // nothing to scale after
        return;
    }
    if (!(g_on.load(std::memory_order_relaxed) || tracing()) || !g_sea || blocked()) return;
    g_live = g_on.load(std::memory_order_relaxed);
    if (!naval(name)) return;
    if (name == kNamePh && !ld8(proc + kPhType)) return;  // a Peahat
    if (name == kNameOq && !oq_fighter(proc)) return;
    Actor& s = g_actors[proc];
    if (s.name != name) {
        s = Actor{name};
        if (tracing())
            std::fprintf(stderr, "[naval] seen %03X %08X room %d at %.0f %.0f %.0f yaw %d\n", name, proc, int8_t(ld8(proc + 0x326)),
                         ldf32(proc + 0x314), ldf32(proc + 0x318), ldf32(proc + 0x31C), ld_s16(proc + 0x322));
    } else if (tracing() && name == kNameOship && g_step % 150 == 0) {
        std::fprintf(stderr, "[naval] warship %08X at %.0f %.0f mode %d\n", proc, ldf32(proc + 0x314), ldf32(proc + 0x31C),
                     ld_s32(proc + kOsMode));
    }
    switch (name) {
    case kNameOship: oship_before(proc, s); break;
    case kNameCanon: canon_before(proc, s); break;
    case kNameGy: gy_before(proc, s); break;
    case kNamePh: ph_before(proc, s); break;
    case kNameOq: oq_before(proc, s); break;
    }
}

void naval_after(uint32_t proc, bool is_link) {
    if (is_link) return;
    if (g_ship.mode != 0xFF && ld16(proc + kProcName) == kNameShip) {
        if (g_handling.load(std::memory_order_relaxed) && !blocked()) ship_after(proc);
        g_ship.mode = 0xFF;
        return;
    }
    const auto it = g_actors.find(proc);
    if (it == g_actors.end()) return;
    Actor& s = it->second;
    if (family(proc) != s.name) {
        g_actors.erase(it);
        return;
    }
    if (!(g_on.load(std::memory_order_relaxed) || tracing()) || !g_sea || blocked()) return;
    if (s.name != kNameCanon && int8_t(ld8(proc + kHealth)) <= 0) return;  // dying: the game's own death plays out
    switch (s.name) {
    case kNameOship: oship_after(proc, s); break;
    case kNameCanon: canon_after(proc, s); break;
    case kNameGy: gy_after(proc, s); break;
    case kNamePh: ph_after(proc, s); break;
    case kNameOq: oq_after(proc, s); break;
    }
}

void naval_reset() {
    g_actors.clear();
    g_last_shot = 0;
}

}  // namespace mods
