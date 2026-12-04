// SPDX-License-Identifier: MPL-2.0
// Travel and Tingle overhaul (travel_tingle.h, docs/travel-tingle.md). Hooks: tools/recomp/hooks_travel.txt.
//
// Facts from the WWHD code (USA addresses):
// - dComIfGp (0x1046F0B0) +0x5B60 is mItemMagicCount: every magic cost and gain is added there (arrows
//   02053AD0 with the table {0,-1,-1,-2}, Deku Leaf gust 02441A44 -2, glide 0241A3C4 / 02438E78 -1 per 40
//   frames, another drain 0248F484 -1 per 32 frames). The magic meter's move (0259B698) applies it to the save
//   once per frame at 0259B9F0 (`add r0, r7, r0`, r0 = the pending change): the one place to scale spending.
//   HD's Magic Armor costs Rupees when hit (023F4CB0), not magic, so Magic efficiency leaves it alone.
// - Event 0x3910 (byte 0x39, mask 0x10): the Ganondorf scene at the end of the second Forsaken Fortress.
// - The Swift Sail is item 0x77 in the sail's inventory slot (status + 0x3C + 1).
// - Triforce Chart deciphering: one bit per chart in byte +0x81 of dSv_player_map_c (save + 0xE4):
//   onDecode 025B82A0 / isDecode 025B8308.
#include "mods/travel_tingle.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <mutex>

#include "guest_addr.h"
#include "mods/game_progress_host.h"
#include "mods/story_block.h"
#include "mods/travel_tingle_rules.h"
#include "mods/travel_tingle_scene.h"
#include "runtime.h"

namespace travel_tingle {
namespace {

// the save, from game_progress::save_address() (dSv_player_status_a, save base + 0x20)
constexpr uint32_t kDataNum = 0x1290;  // dSv_info_c::mDataNum: the save file played (0..2)

int read_file() {
    const uint32_t s = game_progress::save_address();
    if (!s) return -1;
    const int f = int(ld8(s + kDataNum));
    return f >= 0 && f < 3 ? f : -1;
}

MagicScale g_magic;  // game thread
}  // namespace

}  // namespace travel_tingle

// ---- Magic efficiency: the magic meter applies the pending change (r0) to the save ----
extern "C" void site_0259B9F0(Cpu* c) {
    using namespace travel_tingle;
    if (!tingle_shop() || !(owned() & kMagic)) return;
    const int pending = int(int16_t(c->r[0]));
    if (pending >= 0) return;
    c->r[0] = uint32_t(g_magic.apply(pending));
}

// ---------------------------------------------------------------- the game's message boxes with our text
// As story_mail does for mod letters, but always present (static hooks, hooks_travel.txt): while armed,
// message `number` shows our text, keeping the original's leading codes (box style, speaker).
extern "C" {
void f_025F50E8_orig(Cpu* c);  // message manager getMessage(manager, out, set name, label)
void f_0273A2E8_orig(Cpu* c);  // MSBT text(msbt, label index)
}
namespace travel_tingle {
namespace text {
const uint32_t kTextLengthReturn = GC(0x0273A340);  // the MSBT text length's call (label check): the game's text
constexpr uint32_t kMsgSet = 0x8, kMsgLabelIndex = 0x118, kMsgNumber = 0x11C;  // getMessage's out entry
constexpr uint32_t kPrefixRoom = 64, kSlotBytes = 1024, kMaxUnits = (kSlotBytes - kPrefixRoom) / 2 - 1;
struct Slot {
    uint32_t number = 0;
    std::u16string text;
    bool armed = false, keyed = false;
    uint32_t msbt = 0, index = 0, buffer = 0;
};
std::array<Slot, 9> g_slots;  // game thread
enum { kTalk, kGet, kShop, kAuctionLot, kCompassGet, kGonzo /* ... 4 */ };

uint32_t leading_codes(uint32_t t) {  // bytes of 0x0E / 0x0F tags at the start of a UTF-16 text
    uint32_t n = 0;
    for (;;) {
        const uint16_t unit = ld16(t + n);
        const uint32_t len = unit == 0x0E ? 8u + ld16(t + n + 6) : unit == 0x0F ? 6u : 0u;
        if (!len || n + len > kPrefixRoom) return n;
        n += len;
    }
}
void arm(int slot, uint32_t number, std::u16string units) {
    Slot& s = g_slots[size_t(slot)];
    if (!s.buffer) s.buffer = mem::host_alloc(kSlotBytes, 16);
    if (units.size() > kMaxUnits) units.resize(kMaxUnits);
    s = Slot{number, std::move(units), true, false, 0, 0, s.buffer};
}
void arm(int slot, uint32_t number, const std::string& utf8) {
    std::u16string units;
    story_mail::append_utf16(utf8, true, units);
    arm(slot, number, std::move(units));
}
void disarm(int slot) { g_slots[size_t(slot)].armed = false; }
}  // namespace text
}  // namespace travel_tingle

extern "C" void hook_025F50E8(Cpu* c) {
    using namespace travel_tingle::text;
    const uint32_t out = c->r[4];
    f_025F50E8_orig(c);
    for (Slot& s : g_slots) {
        if (!s.armed || s.keyed || ld32(out + kMsgNumber) != s.number) continue;
        const uint32_t set = ld32(out + kMsgSet);
        if (!set) continue;
        s.msbt = ld32(set), s.index = ld32(out + kMsgLabelIndex), s.keyed = true;
        Cpu probe = *c;
        probe.r[3] = s.msbt, probe.r[4] = s.index;
        f_0273A2E8_orig(&probe);
        const uint32_t prefix = probe.r[3] ? leading_codes(probe.r[3]) : 0;
        for (uint32_t i = 0; i < prefix; i++) st8(s.buffer + i, ld8(probe.r[3] + i));
        for (size_t i = 0; i < s.text.size(); i++) st16(s.buffer + prefix + uint32_t(2 * i), s.text[i]);
        st16(s.buffer + prefix + uint32_t(2 * s.text.size()), 0);
    }
}
extern "C" void hook_0273A2E8(Cpu* c) {
    using namespace travel_tingle::text;
    if (c->lr != kTextLengthReturn)
        for (const Slot& s : g_slots)
            if (s.armed && s.keyed && c->r[3] == s.msbt && c->r[4] == s.index) {
                c->r[3] = s.buffer;
                return;
            }
    f_0273A2E8_orig(c);
}

// ---------------------------------------------------------------- on the boat: the King of Red Lions
// Free deciphering (his line, said like the game's own forced boat lines) and the Swift Sail gift (the
// game's get-item event, ordered by the boat as the salvage orders its treasure). Same moment rules as the
// story notebook's sail lines (story_sail.h): only while Link rides the boat, nothing else runs, and the
// game has no forced line of its own pending.
extern "C" {
void f_02477A24_orig(Cpu* c);  // daShip_c::execute
void f_024731BC_orig(Cpu* c);  // daShip_c::checkForceMessage
void f_024749DC_orig(Cpu* c);  // daShip_c::procTalk_init
}
namespace travel_tingle {
namespace {
const uint32_t kPlayFn = GC(0x025200D4);
const uint32_t kOrderSpeak = GC(0x025D76A8);      // fopAcM_orderSpeakEvent(actor)
const uint32_t kPresentItem = GC(0x025D7DEC);     // fopAcM_createItemForPresentDemo(pos, item, ...)
const uint32_t kOrderItemEvent = GC(0x025D7B98);  // fopAcM_orderItemEvent(actor)
const uint32_t kEndCheck = GC(0x0254457C);        // dEvent_manager_c::endCheck(name)
const uint32_t kDefaultGetItem = GD(0x10011EB8);  // "DEFAULT_GETITEM"
const uint32_t kOnDecode = GC(0x025B82A0);        // dSv_player_map_c::onDecode(i): Tingle's PRESENT cut sets only this
constexpr uint32_t kPlayEventManager = 0x52C4, kPlayEventFlags = 0x52B8, kPlayItemPartner = 0x52A0;
constexpr uint32_t kPlayOrderCount = 0x5290, kPlayEventMode = 0x5292;
const uint32_t kPlayPlayerStatus = GI(0x5CD8), kPlayMiniGame = GI(0x5CEA);
constexpr uint32_t kRideShip = 0x10000;
constexpr uint32_t kActorPos = 0x314, kEventCommand = 0xF8, kEventCondition = 0xFA;
constexpr uint32_t kAttentionFlags = 0x39C, kAttnLockonTalk = 0x2, kAttnSpeak = 0x8, kAttnShip = 0x80;
constexpr uint16_t kCommandTalk = 1, kCommandGetItem = 4, kConditionCanTalk = 1, kConditionCanGetItem = 8;
constexpr uint32_t kShipMode = 0x635, kShipState = 0x644, kShipNextMessage = 0x648;
constexpr uint32_t kShipTurnAfterTalk = 0x00400000;
constexpr uint8_t kModeWait = 0, kModeSteer = 1, kModePaddle = 2, kModeTalk = 8;
constexpr uint32_t kCarrier = 0x5DF;            // the boat's own one-box line, ended without side effects
constexpr uint32_t kSwiftSail = 0x77;
constexpr uint32_t kGetMessageBase = 0x65;      // the get message of item n is 0x65 + n
// the save (game_progress::save_address(), status base)
constexpr uint32_t kSailSlot = 0x3C + 1, kEvents = 0x624;
constexpr uint32_t kPlayerMap = 0xE4 - 0x20;     // dSv_player_map_c (save base + 0xE4)
constexpr uint32_t kMapGot = 0x10, kMapDecoded = 0x81;  // its first got-word (Triforce Charts 0..7 = bits 0..7), decode bits
constexpr uint64_t kQuietSteps = 60, kGiveUpSteps = 300;

enum class Job { None, Decipher, Gift };
enum class Phase { Idle, Ordered, Accepted, Talking, Giving, Given };
struct Boat {
    Phase phase = Phase::Idle;
    Job job = Job::None;
    uint32_t ship = 0, saved_message = 0, item = 0xFFFFFFFFu;
    bool saved_turn = false, force_checked = false, force_pending = false;
    uint64_t since = 0, busy = 0, step = 0;
} g_boat;  // game thread

bool fortress_two_done(uint32_t s) { return (ld8(s + kEvents + 0x39) & 0x10) != 0; }  // event 0x3910
// event 0x2D01: FF2's "rescue" scene in M2tower (Demo23 rescue.stb; d_a_demo00 l_eventBit[23], set as it
// starts): Tetra's crew takes the girls away, and Link climbs on to the Helmaroc King
bool crew_rescue_seen(uint32_t s) { return (ld8(s + kEvents + 0x2D) & 0x01) != 0; }
uint8_t undeciphered(uint32_t s) {
    return charts_to_decipher(uint8_t(ld32(s + kPlayerMap + kMapGot)), ld8(s + kPlayerMap + kMapDecoded));
}
Job due(uint32_t s) {
    if (swift_sail_gift() && swift_sail_due(fortress_two_done(s), ld8(s + kSailSlot) == kSwiftSail)) return Job::Gift;
    if (free_decipher() && undeciphered(s)) return Job::Decipher;
    return Job::None;
}
std::string decipher_line(uint8_t charts) {
    int n = 0;
    for (int i = 0; i < 8; i++) n += (charts >> i) & 1;
    return n == 1 ? "Let me see that Triforce Chart...\nThe old script reads plainly to me.\nI have marked where its shard lies."
                  : "Let me see those Triforce Charts...\nThe old script reads plainly to me.\nI have marked where their shards lie.";
}

void boat_after(Cpu* c, uint32_t ship) {
    const uint64_t now = ++g_boat.step;
    const uint8_t mode = ld8(ship + kShipMode);
    Cpu probe = *c;
    const uint32_t play = guest_call(&probe, kPlayFn, {});
    const bool event = ld8(play + kPlayEventMode) != 0;
    switch (g_boat.phase) {
    case Phase::Talking:
        if (mode == kModeTalk && ship == g_boat.ship) return;
        text::disarm(text::kTalk);
        if (ld32(ship + kShipNextMessage) == kCarrier) st32(ship + kShipNextMessage, g_boat.saved_message);
        if (g_boat.saved_turn) st32(ship + kShipState, ld32(ship + kShipState) | kShipTurnAfterTalk);
        g_boat = Boat{Phase::Idle, Job::None, 0, 0, 0xFFFFFFFFu, false, false, false, 0, now, now};
        return;
    case Phase::Accepted:
        if (ship == g_boat.ship && now - g_boat.since < kGiveUpSteps) return;
        g_boat.phase = Phase::Idle;
        break;
    case Phase::Giving:  // the get-item event's command arrives at the boat
        if (ld16(ship + kEventCommand) == kCommandGetItem) {
            if (g_boat.item != 0xFFFFFFFFu) st32(play + kPlayItemPartner, g_boat.item);
            g_boat.phase = Phase::Given, g_boat.since = now;
            LOG("[tingle] Tetra's crew's gift: the Swift Sail is handed over");
            return;
        }
        if (now - g_boat.since > kGiveUpSteps) {
            text::disarm(text::kGet);
            g_boat.phase = Phase::Idle, g_boat.busy = now;
            LOG("[tingle] the Swift Sail's get-item event did not start; tried again later");
            return;
        }
        guest_call(&probe, kOrderItemEvent, {ship});
        st16(ship + kEventCondition, uint16_t(ld16(ship + kEventCondition) | kConditionCanGetItem));
        return;
    case Phase::Given:  // the boat ordered it, so the boat ends it (as d_a_item does)
        if (guest_call(&probe, kEndCheck, {play + kPlayEventManager, kDefaultGetItem}) || now - g_boat.since > 1800) {
            st16(play + kPlayEventFlags, uint16_t(ld16(play + kPlayEventFlags) | 8));
            text::disarm(text::kGet);
            g_boat = Boat{};
            g_boat.busy = g_boat.step = now;
        }
        return;
    default: break;
    }
    if (event || mode == kModeTalk) g_boat.busy = now;
    if (g_boat.phase != Phase::Idle) return;
    const uint32_t s = game_progress::save_address();
    if (!s) return;
    const Job job = due(s);
    if (job == Job::None) return;
    // the moment (story_sail.h sail_refusal): Link rides, the boat is free, nothing else runs or was ordered
    const bool riding = (ld32(play + kPlayPlayerStatus) & kRideShip) != 0;
    const bool free_mode = mode == kModeWait || mode == kModeSteer || mode == kModePaddle;
    if (!riding || !free_mode || event || int8_t(ld8(play + kPlayOrderCount)) > 0 || ld8(play + kPlayMiniGame) ||
        !g_boat.force_checked || g_boat.force_pending || now - g_boat.busy < kQuietSteps)
        return;
    g_boat.ship = ship, g_boat.job = job, g_boat.since = now;
    if (job == Job::Gift) {
        g_boat.item = guest_call(&probe, kPresentItem, {ship + kActorPos, kSwiftSail, 0, 0xFFFFFFFFu, 0xFFFFFFFFu, 0, 0});
        g_boat.phase = Phase::Giving;
        LOG("[tingle] after the second Forsaken Fortress without the Swift Sail: Tetra's crew's gift is ordered");
        return;
    }
    guest_call(&probe, kOrderSpeak, {ship});
    st32(ship + kAttentionFlags, (ld32(ship + kAttentionFlags) & ~kAttnShip) | kAttnLockonTalk | kAttnSpeak);
    st16(ship + kEventCondition, uint16_t(ld16(ship + kEventCondition) | kConditionCanTalk));
    g_boat.phase = Phase::Ordered;
}
}  // namespace
}  // namespace travel_tingle

namespace travel_tingle {
namespace {
// At the Forsaken Fortress (second visit), when the tower reloads after the crew's rescue scene: Gonzo
// (daNpc_P1_c, made by the mod at a floor-checked spot in front of where Link comes in) is standing there,
// speaks to Link in the game's own talk (his talk camera and animations; our words in his own message
// numbers), and when he is done Link gets the Swift Sail (the get-item event, ordered by Link as P1 does not
// handle it). Gonzo stays where he is; talked to again, he says one line. Facts (USA): create 022B36A8,
// talkAction 022B48D0 (step +0x7CD; first message to +0x7D4 at step 0), getNextMsgNo 022B205C (this, set):
// next number or -1 to end, with set == 1 also +0x7D4 = next, +0x7D8 = current. Params 3: P1a, standing,
// talkable, his own first line 0x100A touches no save flag. M2tower StartCode 20: Link at (4599.5, 4137.2,
// -3176.3) facing 0xAD83; 175 ahead the floor is flat (room 0 collision).
constexpr uint16_t kProcP1 = 0x142;
constexpr uint32_t kGonzoParams = 0x00000003;
constexpr float kGonzoPos[3] = {4442.f, 4137.f, -3253.f};
constexpr uint16_t kGonzoAngle = 0x2D83;  // facing Link's spawn
constexpr uint32_t kGonzoMessages[4] = {0x100A, 0x1007, 0x1009, 0x0C94};  // his own numbers, our words
constexpr uint32_t kP1Step = 0x7CD, kP1Message = 0x7D4, kP1PreviousMessage = 0x7D8;
const uint32_t kActorCreate = GC(0x025D5834), kSearchById = GC(0x025D54C4);
const uint32_t kCurrentLayer = GC(0x025DED64), kSetCurrentLayer = GC(0x025DEAB4);
constexpr uint32_t kProcessLayer = 0x2C;
enum class Visit { Idle, Spawned, Speak, Talking, Giving, Given, Done };
struct Tower {
    Visit visit = Visit::Idle;
    uint32_t pid = 0xFFFFFFFFu, gonzo = 0, item = 0xFFFFFFFFu;
    uint64_t since = 0, quiet = 0;
} g_tower;  // game thread
// the rescue scene played while we watched (its flag went from clear to set in the tower), kept over the reload
bool g_rescue_played = false;
int g_rescue_flag_before = -1;
uint64_t g_tower_step = 0;
uint32_t g_create_args = 0;  // guest scratch: fopAcM_create's position, angle, scale; +32 SearchByID's answer

bool stage_is(uint32_t addr, const char* name) {
    for (uint32_t i = 0; i < 8; i++) {
        const char ch = char(ld8(addr + i));
        if (ch != name[i]) return false;
        if (!ch) return true;
    }
    return true;
}
bool gonzo_talks(uint32_t self) { return self && self == g_tower.gonzo; }

uint32_t spawn_gonzo(Cpu* probe, uint32_t link) {
    if (!g_create_args) g_create_args = mem::host_alloc(48, 16);
    for (unsigned i = 0; i < 3; ++i) st32(g_create_args + i * 4, f32_as_u32(kGonzoPos[i]));
    std::memset(mem::ptr(g_create_args + 12), 0, 8);
    st16(g_create_args + 14, kGonzoAngle);  // angle x, y, z (s16 each)
    for (unsigned i = 0; i < 3; ++i) st32(g_create_args + 20 + i * 4, f32_as_u32(1.f));
    // in Link's process layer, as story_demo.cpp explains (an actor in the root layer is drawn twice and hangs)
    const uint32_t layer = ld32(link + kProcessLayer), previous = guest_call(probe, kCurrentLayer, {});
    guest_call(probe, kSetCurrentLayer, {layer});
    const uint32_t pid = guest_call(probe, kActorCreate, {kProcP1, kGonzoParams, g_create_args, 0, g_create_args + 12,
                                                          g_create_args + 20, 0xFFFFFFFFu, 0});
    guest_call(probe, kSetCurrentLayer, {previous});
    return pid;
}
void arm_gonzo_lines(bool again) {
    if (again) {
        text::arm(text::kGonzo, kGonzoMessages[0], kGonzoAgainLine);
        return;
    }
    for (unsigned i = 0; i < 4; ++i) text::arm(text::kGonzo + i, kGonzoMessages[i], kGonzoLines[i]);
}
void disarm_gonzo_lines() {
    for (unsigned i = 0; i < 4; ++i) text::disarm(text::kGonzo + i);
}

// Link gets the sail: the game's own item-get text for it (it describes the sail, as every item's does),
// ordered at once so the item-get follows Gonzo's talk without Link getting control in between
void give_sail(Cpu* probe, uint32_t link) {
    g_tower.item = guest_call(probe, kPresentItem, {link + kActorPos, kSwiftSail, 0, 0xFFFFFFFFu, 0xFFFFFFFFu, 0, 0});
    g_tower.visit = Visit::Giving, g_tower.since = g_tower_step;
    guest_call(probe, kOrderItemEvent, {link});
    st16(link + kEventCondition, uint16_t(ld16(link + kEventCondition) | kConditionCanGetItem));
}

void tower_service(Cpu* c) {
    const uint64_t now = ++g_tower_step;
    Cpu probe = *c;
    const uint32_t play = guest_call(&probe, kPlayFn, {});
    const uint32_t s = game_progress::save_address();
    if (!play || !s) return;
    const bool in_tower = stage_is(play + 0x5134, "M2tower");
    const int flag = crew_rescue_seen(s) ? 1 : 0;
    if (in_tower && g_rescue_flag_before == 0 && flag) g_rescue_played = true;
    g_rescue_flag_before = flag;
    const uint32_t link = ld32(play + GI(0x5B2C));
    if (!in_tower || link < 0x10000000 || link >= 0x50000000) {  // left the tower (or it is loading): Gonzo is gone
        if (!in_tower && ld8(play + kPlayEventMode) == 0) g_rescue_played = false;
        if (g_tower.visit != Visit::Idle) disarm_gonzo_lines(), text::disarm(text::kGet);
        g_tower = Tower{};
        return;
    }
    const bool busy = ld8(play + kPlayEventMode) != 0 || int8_t(ld8(play + kPlayOrderCount)) > 0 || ld8(play + kPlayMiniGame);
    if (busy) g_tower.quiet = now;
    switch (g_tower.visit) {
    case Visit::Idle: {
        // WWHD_TEST_CREW_GIFT=1 (test aid): any visit of the tower with the flag set counts, for saves in tests
        static const bool test_any_visit = [] { const char* v = std::getenv("WWHD_TEST_CREW_GIFT"); return v && *v && *v != '0'; }();
        if (!swift_sail_gift() || !flag || !(g_rescue_played || test_any_visit) || ld8(s + kSailSlot) == kSwiftSail) return;
        g_tower.pid = spawn_gonzo(&probe, link);
        g_tower.visit = Visit::Spawned, g_tower.since = now;
        LOG("[tingle] after the crew's rescue: Gonzo waits in the tower with the Swift Sail (process %u)", g_tower.pid);
        return;
    }
    case Visit::Spawned:  // made at once (there when the stage fades in); he speaks after a quiet second
        if (!g_tower.gonzo && g_tower.pid != 0xFFFFFFFFu) {  // fopAcM_SearchByID(id, &actor)
            st32(g_create_args + 32, 0);
            guest_call(&probe, kSearchById, {g_tower.pid, g_create_args + 32});
            const uint32_t a = ld32(g_create_args + 32);
            if (a >= 0x10000000 && a < 0x50000000) g_tower.gonzo = a;
        }
        if (!g_tower.gonzo) {
            if (now - g_tower.since < kGiveUpSteps) return;
            LOG("[tingle] Gonzo could not be made; the Swift Sail is given without him");
            g_tower.visit = Visit::Talking;  // straight to the item
            break;
        }
        if (now - g_tower.quiet < kQuietSteps) return;
        arm_gonzo_lines(false);
        g_tower.visit = Visit::Speak, g_tower.since = now;
        [[fallthrough]];
    case Visit::Speak:  // he speaks to Link (as the boat speaks): ordered until his talk command arrives
        if (ld16(g_tower.gonzo + kEventCommand) == kCommandTalk) {
            g_tower.visit = Visit::Talking;
            LOG("[tingle] Gonzo speaks to Link");
            return;
        }
        if (now - g_tower.since > kGiveUpSteps) {
            LOG("[tingle] Gonzo's talk did not start; the Swift Sail is given without it");
            g_tower.visit = Visit::Talking;
            break;
        }
        guest_call(&probe, kOrderSpeak, {g_tower.gonzo});
        st16(g_tower.gonzo + kEventCondition, uint16_t(ld16(g_tower.gonzo + kEventCondition) | kConditionCanTalk));
        return;
    case Visit::Talking: break;
    case Visit::Giving:
        if (ld16(link + kEventCommand) == kCommandGetItem) {
            if (g_tower.item != 0xFFFFFFFFu) st32(play + kPlayItemPartner, g_tower.item);
            g_tower.visit = Visit::Given, g_tower.since = now;
            LOG("[tingle] Gonzo hands Link the Swift Sail");
            return;
        }
        if (now - g_tower.since > kGiveUpSteps) {
            text::disarm(text::kGet);
            g_tower.visit = Visit::Talking, g_tower.quiet = now;  // tried again after a quiet second
            LOG("[tingle] the Swift Sail's get-item event did not start; tried again");
            return;
        }
        guest_call(&probe, kOrderItemEvent, {link});
        st16(link + kEventCondition, uint16_t(ld16(link + kEventCondition) | kConditionCanGetItem));
        return;
    case Visit::Given:
        if (guest_call(&probe, kEndCheck, {play + kPlayEventManager, kDefaultGetItem}) || now - g_tower.since > 1800) {
            st16(play + kPlayEventFlags, uint16_t(ld16(play + kPlayEventFlags) | 8));
            text::disarm(text::kGet), disarm_gonzo_lines();
            if (g_tower.gonzo) arm_gonzo_lines(true);  // talked to again: one line
            g_tower.visit = Visit::Done;
        }
        return;
    case Visit::Done: return;
    }
    // Visit::Talking: the moment his talk is over, Link gets the sail (ordered at once; the game takes it as
    // soon as the talk's event has closed). Ending his talk event early (dComIfGp_event_reset) loses the
    // item-get's text, so it is not done.
    if (g_tower.gonzo && ld16(g_tower.gonzo + kEventCommand) == kCommandTalk) return;
    const bool retry = !g_tower.gonzo || g_tower.item != 0xFFFFFFFFu;  // no talk, or the first order failed
    if (retry && (busy || now - g_tower.quiet < 10)) return;
    give_sail(&probe, link);
}
}  // namespace
}  // namespace travel_tingle

// Gonzo's talk (ours only; every other P1 runs the game's own): his first line, then ours in order, then the end
extern "C" {
void f_022B48D0_orig(Cpu* c);  // daNpc_P1_c::talkAction
void f_022B205C_orig(Cpu* c);  // daNpc_P1_c::getNextMsgNo(this, set)
}
extern "C" void hook_022B48D0(Cpu* c) {
    using namespace travel_tingle;
    const uint32_t self = c->r[3];
    const bool first = gonzo_talks(self) && int8_t(ld8(self + kP1Step)) == 0;
    f_022B48D0_orig(c);
    if (first) st32(self + kP1Message, kGonzoMessages[0]);
}
extern "C" void hook_022B205C(Cpu* c) {
    using namespace travel_tingle;
    const uint32_t self = c->r[3], set = c->r[4];
    if (!gonzo_talks(self)) return f_022B205C_orig(c);
    const uint32_t current = ld32(self + kP1Message);
    uint32_t next = 0xFFFFFFFFu;
    if (g_tower.visit == Visit::Speak || g_tower.visit == Visit::Talking)  // talked to again later: his first line only
        for (unsigned i = 0; i + 1 < 4; ++i)
            if (current == kGonzoMessages[i]) next = kGonzoMessages[i + 1];
    if (set == 1) st32(self + kP1Message, next), st32(self + kP1PreviousMessage, current);
    c->r[3] = next;
}

extern "C" void hook_024731BC(Cpu* c) {
    f_024731BC_orig(c);
    travel_tingle::g_boat.force_checked = true;
    travel_tingle::g_boat.force_pending = travel_tingle::g_boat.force_pending || c->r[3] != 0;
}
extern "C" void hook_02477A24(Cpu* c) {
    using namespace travel_tingle;
    const uint32_t ship = c->r[3];
    if (!swift_sail_gift() && !free_decipher() && g_boat.phase == Phase::Idle) return f_02477A24_orig(c);
    g_boat.force_checked = g_boat.force_pending = false;
    if (g_boat.phase == Phase::Ordered) {
        const bool ours = ship == g_boat.ship && ld16(ship + kEventCommand) == kCommandTalk && ld8(ship + kShipMode) != kModeTalk;
        g_boat.phase = ours ? Phase::Accepted : Phase::Idle;
        if (ours) g_boat.since = g_boat.step;
    }
    f_02477A24_orig(c);
    const uint32_t result = c->r[3];
    boat_after(c, ship);
    c->r[3] = result;
}
// procTalk_init: our talk shows the carrier line with his words; the charts are deciphered as he says it
extern "C" void hook_024749DC(Cpu* c) {
    using namespace travel_tingle;
    const uint32_t ship = c->r[3];
    const uint32_t before = ld32(ship + kShipNextMessage);
    f_024749DC_orig(c);
    if (g_boat.phase != Phase::Accepted || ship != g_boat.ship || g_boat.job != Job::Decipher) return;
    const uint32_t s = game_progress::save_address();
    const uint8_t charts = s ? undeciphered(s) : 0;
    if (!charts) {
        g_boat.phase = Phase::Idle;
        return;
    }
    g_boat.saved_message = before;
    const uint32_t state = ld32(ship + kShipState);
    g_boat.saved_turn = (state & kShipTurnAfterTalk) != 0;
    st32(ship + kShipState, state & ~kShipTurnAfterTalk);
    st32(ship + kShipNextMessage, kCarrier);
    text::arm(text::kTalk, kCarrier, decipher_line(charts));
    for (uint32_t i = 0; i < 8; i++)
        if (charts >> i & 1) {
            Cpu probe = *c;
            guest_call(&probe, kOnDecode, {s + kPlayerMap, i});
        }
    g_boat.phase = Phase::Talking;
    LOG("[tingle] the King of Red Lions deciphers Triforce Chart(s) %02X for free", charts);
}

// ---------------------------------------------------------------- the boat's cannon (Tingle's shop)
// daShip_c::execute fires when the timer +0x662 is 30, then stores 29 at 02479748 (r6) and counts down: the
// reload is 29 frames. The shot (a bomb actor, r20) gets speedF +0x370 and speed.y +0x340 (110 along the
// barrel) and gravity +0x374 (-2.5) just before 0247970C. Every bomb explodes through 020C5EF8 / 020C7CC0,
// which set the blast sphere's radius (f1 = 200) at 020C6270 / 020C7D4C; the cannonball is the bomb with
// params (+0xB0) 0x80020004. Gunboats (Oship) lose 1 of 3 health per bomb hit at 023C7274 (r6 = new health);
// Gyorgs and lookout platforms already fall to one hit, so for them the wider blast is the upgrade. Big Octo
// eyes (0211E114) take no damage from bombs in the game; with Heavy Shells a bomb hit takes the 2-damage path
// of its other attacks (AT bit 0x4000 added to r9 at 0211E150).
namespace travel_tingle {
namespace {
constexpr uint32_t kCannonball = 0x80020004;
bool has(uint8_t bit) { return tingle_shop() && (owned() & bit); }
}  // namespace
}  // namespace travel_tingle

extern "C" void site_02479748(Cpu* c) {  // the reload wait (stock 29 frames)
    if (!travel_tingle::has(travel_tingle::kQuickLoad)) return;
    c->r[6] = uint32_t(std::max(1, int(std::lround(int(int16_t(c->r[6])) * travel_tingle::config::kReloadFactor))));
}
extern "C" void site_0247970C(Cpu* c) {  // the shot's launch speed (r20 = the cannonball)
    if (!travel_tingle::has(travel_tingle::kQuickLoad)) return;
    const uint32_t ball = c->r[20];
    for (uint32_t o : {0x370u, 0x340u}) st32(ball + o, f32_as_u32(u32_as_f32(ld32(ball + o)) * travel_tingle::config::kShotSpeedFactor));
}
namespace {
void heavy_radius(Cpu* c, uint32_t bomb) {
    if (!travel_tingle::has(travel_tingle::kHeavyShells) || ld32(bomb + 0xB0) != travel_tingle::kCannonball) return;
    c->f[1].ps0 = c->f[1].ps1 = (float)c->f[1].ps0 * travel_tingle::config::kSplashFactor;
}
}  // namespace
extern "C" void site_020C6270(Cpu* c) { heavy_radius(c, c->r[27]); }
extern "C" void site_020C7D4C(Cpu* c) { heavy_radius(c, c->r[30]); }
extern "C" void site_023C7274(Cpu* c) {  // a gunboat's health after a bomb hit
    if (!travel_tingle::has(travel_tingle::kHeavyShells)) return;
    const int health = int(int8_t(c->r[6])) - (travel_tingle::config::kDamageFactor - 1);
    c->r[6] = uint32_t(std::max(0, health));
}
extern "C" void site_0211E150(Cpu* c) {  // a Big Octo eye's hit: r9 = the attack's AT bits
    if (travel_tingle::has(travel_tingle::kHeavyShells) && (c->r[9] & 0x20)) c->r[9] |= 0x4000;
}

// ---------------------------------------------------------------- Tingle's shop at Tingle Tower (daTc type 0)
// getMsg 022EB24C picks his first message; when he has nothing to decipher it is 0xDB5 ("bring me a chart").
// The talk's next-message function 022EB35C(this, u32* msg) returns 0xF to show *msg next, 0x10 to end the
// talk; the answer to a choice box is ld32(dMsgObject (*0x101F4B5C) + 0x948). The shop runs on his spare
// one-box messages 0xDB6..0xDB9 (each ends his talk in the game), whose text is replaced per screen.
extern "C" {
void f_022EB24C_orig(Cpu* c);
void f_022EB35C_orig(Cpu* c);
}
namespace travel_tingle {
namespace {
const uint32_t kMsgObject = GD(0x101F4B5C);
constexpr uint32_t kMsgChoice = 0x948;
constexpr uint32_t kTingleNothing = 0xDB5, kTingleGoodbye = 0xDBA;
constexpr uint32_t kCarriers[4] = {0xDB6, 0xDB7, 0xDB8, 0xDB9};
const uint32_t kPlayRupeeChange = GI(0x5B48);  // dComIfGp mItemRupeeCount: a shop does -= price
constexpr uint32_t kRupees = 0x04;             // status: u16 Rupees
struct ShopTalk {
    bool active = false;
    Shop shop;
    uint32_t carrier = 0;
} g_shop;  // game thread

int rupees_now() {
    const uint32_t s = game_progress::save_address();
    return s ? int(ld16(s + kRupees)) + int(int32_t(ld32(GD(0x1046F0B0) + GI(kPlayRupeeChange)))) : 0;
}
uint32_t show(const Shop& shop) {  // arms the screen's text on the next carrier, returns its number
    g_shop.carrier = g_shop.carrier == kCarriers[0] ? kCarriers[1] : kCarriers[0];
    if (shop.screen == Screen::kConfirm) g_shop.carrier = kCarriers[2];
    if (shop.screen == Screen::kInfo) g_shop.carrier = kCarriers[3];
    text::arm(text::kShop, g_shop.carrier, compose(box(shop, owned())));
    g_shop.shop = shop;
    return g_shop.carrier;
}
}  // namespace
}  // namespace travel_tingle

extern "C" void hook_022EB24C(Cpu* c) {
    using namespace travel_tingle;
    f_022EB24C_orig(c);
    if (!tingle_shop() || c->r[3] != kTingleNothing || !game_progress::save_address()) return;
    g_shop.active = true;
    c->r[3] = show(Shop{});
    LOG("[tingle] Tingle's shop opens");
}
extern "C" void hook_022EB35C(Cpu* c) {
    using namespace travel_tingle;
    const uint32_t msg = c->r[4];
    const uint32_t shown = ld32(msg);
    const bool ours = g_shop.active && shown == g_shop.carrier;
    if (!ours) {
        if (g_shop.active) text::disarm(text::kShop), g_shop = {};
        return f_022EB35C_orig(c);
    }
    const int choice = int(int32_t(ld32(ld32(kMsgObject) + kMsgChoice)));
    const Shop next = step(g_shop.shop, choice, owned(), rupees_now());
    if (next.bought) {
        const uint32_t change = GD(0x1046F0B0) + GI(kPlayRupeeChange);
        st32(change, uint32_t(int32_t(ld32(change)) - int32_t(price(next.bought))));
        grant(next.bought);
        LOG("[tingle] bought %s for %u Rupees", name(next.bought), price(next.bought));
    }
    if (next.screen == Screen::kEnd) {
        text::disarm(text::kShop), g_shop = {};
        c->r[3] = 0x10;
        return;
    }
    if (next.screen == Screen::kBye) {
        text::disarm(text::kShop), g_shop = {};
        st32(msg, kTingleGoodbye);
        c->r[3] = 0xF;
        return;
    }
    st32(msg, show(next));
    c->r[3] = 0xF;
}

// ---------------------------------------------------------------- the Windfall auction: Tingle's Compass lot
// daAuction_c's lots (0x1019016C, 8 bytes each: s16 item, u16 message, s16 start bid, u16 event flag). Lot 4 is
// the Swift Sail (0x77, message 0x1D14, 100 Rupees, no flag: "taken" when the sail slot holds 0x77, 0205A608).
// With the Swift Sail gift on, lot 4 is Tingle's Compass: shown as the dungeon Compass item (0x4D) on the
// pedestal and in the get scene, its name and get message replaced; taken = the save file owns the Compass; on
// winning, the give (02059A44) marks the get, and execItemGet(0x4D) grants the Compass instead of a dungeon's.
extern "C" {
void f_0205A608_orig(Cpu* c);
void f_02059A44_orig(Cpu* c);
void f_0254DA38_orig(Cpu* c);
}
namespace travel_tingle {
namespace {
const uint32_t kLot4 = GD(0x1019018C);
constexpr uint16_t kCompassItem = 0x4D, kStockItem = 0x77, kStockBid = 100;
constexpr uint32_t kLotMessage = 0x1D14;
bool g_auction_compass = false;
uint64_t g_compass_get_until = 0, g_steps = 0;

std::u16string lot_name() {  // the game's red name: {0.3:0001} ... {0.3:ffff} (colour 1, then back)
    std::u16string t;
    story_mail::append_utf16("Tingle's Compass", false, t);
    return t + std::u16string{char16_t(0x0E), 0, 3, 2, char16_t(0xFFFF)};
}
void auction_service() {
    const bool on = swift_sail_gift();
    const uint16_t item = on ? kCompassItem : kStockItem, bid = on ? config::kAuctionCompassStartBid : kStockBid;
    if (ld16(kLot4) != item) st16(kLot4, item);
    if (ld16(kLot4 + 4) != bid) st16(kLot4 + 4, bid);
    if (on && !text::g_slots[text::kAuctionLot].armed) text::arm(text::kAuctionLot, kLotMessage, lot_name());
    if (!on && text::g_slots[text::kAuctionLot].armed) text::disarm(text::kAuctionLot);
    if (g_compass_get_until && g_steps > g_compass_get_until) {
        text::disarm(text::kCompassGet);
        g_compass_get_until = 0, g_auction_compass = false;
    }
}
}  // namespace
}  // namespace travel_tingle

extern "C" void hook_0205A608(Cpu* c) {  // the lot is taken already (r3 = its table entry)
    using namespace travel_tingle;
    if (!swift_sail_gift() || c->r[3] != kLot4) return f_0205A608_orig(c);
    c->r[3] = (owned() & kCompass) ? 1 : 0;
}
extern "C" void hook_02059A44(Cpu* c) {  // the won lot is handed over
    using namespace travel_tingle;
    const uint32_t self = c->r[3];
    if (swift_sail_gift() && ld8(self + 0x93B) == 4 && ld8(self + 0x93A) != 2) {
        g_auction_compass = true;
        g_compass_get_until = g_steps + 3600;  // the get scene is over long before (2 minutes)
        text::arm(text::kCompassGet, kGetMessageBase + kCompassItem,
                  "You got Tingle's Compass!\nWhen a Piece of Heart is near, a pink\nring flashes at the top of the screen.");
        LOG("[tingle] Tingle's Compass won at the auction");
    }
    f_02059A44_orig(c);
}
extern "C" void hook_0254DA38(Cpu* c) {  // execItemGet(itemNo)
    using namespace travel_tingle;
    if (g_auction_compass && (c->r[3] & 0xFF) == kCompassItem) {
        g_auction_compass = false;
        grant(kCompass);
        return;
    }
    f_0254DA38_orig(c);
}

// ---------------------------------------------------------------- Tingle's Compass: the HUD ping
// Once a logic step: the nearest live actor that holds an uncollected Piece of Heart (heart_holder), by its
// distance to Link. The game only spawns items not collected yet and marks opened chests, so its own flags
// decide; nothing is listed by hand. The renderers read the ping (compass_ping_alpha) on their thread.
namespace travel_tingle {
namespace {
const uint32_t kActorQueue = GD(0x101F3328);  // g_fopAcTg_Queue: node +8 next, node +0xC actor
std::atomic<float> g_ping_period{0};          // seconds between pings now (0: none)
std::atomic<int64_t> g_ping_start_ms{0};      // when the pinging started (pings stay in phase while it goes on)

bool guest_ptr(uint32_t p) { return p >= 0x10000000 && p < 0x50000000; }
bool heart_holder(uint32_t actor);  // (below)

float nearest_heart(uint32_t link) {
    const float lx = u32_as_f32(ld32(link + kActorPos)), ly = u32_as_f32(ld32(link + kActorPos + 4)),
                lz = u32_as_f32(ld32(link + kActorPos + 8));
    float best = -1;
    uint32_t n = ld32(kActorQueue);
    for (int k = 0; n && k < 2048; k++, n = ld32(n + 8)) {
        if (!guest_ptr(n)) break;
        const uint32_t a = ld32(n + 0xC);
        if (!guest_ptr(a) || !heart_holder(a)) continue;
        const float dx = u32_as_f32(ld32(a + kActorPos)) - lx, dy = u32_as_f32(ld32(a + kActorPos + 4)) - ly,
                    dz = u32_as_f32(ld32(a + kActorPos + 8)) - lz;
        const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (best < 0 || d < best) best = d;
    }
    return best;
}
int64_t now_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
void compass_service(Cpu* c) {
    float period = 0;
    if (tingle_compass() && (owned() & kCompass)) {
        Cpu probe = *c;
        const uint32_t play = guest_call(&probe, kPlayFn, {});
        const uint32_t link = ld32(play + GI(0x5B2C));  // dComIfGp_getPlayer(0)
        if (guest_ptr(link)) {
            const float d = nearest_heart(link);
            if (d >= 0) period = ping_period(d);
        }
    }
    if ((period > 0) != (g_ping_period.load() > 0)) g_ping_start_ms = now_ms();
    g_ping_period = period;
}
}  // namespace

float compass_ping_alpha() {
    const float period = g_ping_period.load(std::memory_order_relaxed);
    if (period <= 0) return 0;
    const float t = std::fmod(float(now_ms() - g_ping_start_ms.load(std::memory_order_relaxed)) / 1000.f, period);
    return std::max(0.f, 1.f - t / std::min(0.3f, period * 0.8f));  // a flash that fades in 0.3 s
}
}  // namespace travel_tingle

namespace travel_tingle {
// interp.cpp, once per logic step: which save file is played. Back on the title screen, what was bought
// and not saved is let go, as the Rupees paid for it are.
void service(Cpu* c) {
    g_steps++;
    auction_service();
    compass_service(c);
    tower_service(c);
    if (file_played(read_file())) g_magic = {};
}

}  // namespace travel_tingle

namespace travel_tingle { namespace {
// A live actor holding an uncollected Piece of Heart (item 0x07): a free-standing item (daItem_c, proc 0xFF,
// item = params low byte; a collected one is never created) or a closed chest (daTbox_c, proc 0x124, item =
// home.angle.z high byte, opened = bit `chest no` of the stage's working mTbox at dSv_info_c + 0x778).
// With kCompassTreasureTier, every closed chest counts.
// shortcut: chests of function type 7/8 (their flag lives in stage 1's record) and pots, salvage points and
// other holders are not pinged; add them if a heart piece turns out to be missed.
bool heart_holder(uint32_t a) {
    constexpr uint8_t kHeartPiece = 0x07;
    const int16_t proc = int16_t(ld16(a + 0x08));
    const uint32_t params = ld32(a + 0xB0);
    if (proc == 0xFF) return ld8(a + 0xB3) == kHeartPiece;
    if (proc != 0x124) return false;
    if (!config::kCompassTreasureTier && ld8(a + 0x2FC) != kHeartPiece) return false;
    const uint32_t type = params & 0x7F, no = (params >> 7) & 0x1F;
    if (type == 7 || type == 8) return false;
    const uint32_t info = ld32(GD(0x101F84DC)) + 0x20;  // dSv_info_c
    return !((ld32(info + 0x778) >> no) & 1);
}
} }  // namespace travel_tingle
