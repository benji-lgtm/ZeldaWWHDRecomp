// SPDX-License-Identifier: MPL-2.0
// Treasure overhaul on the game thread (treasure.h): the chest create hook and the clue's get message.
#include "treasure.h"

#include <atomic>
#include <cstdlib>
#include <cstring>
#include <string>

#include "../randomizer_identity.h"
#include "../runtime.h"
#include "game_progress.h"
#include "game_progress_host.h"
#include "guest_addr.h"
#include "play_context.h"
#include "rewards.h"
#include "story_mail.h"
#include "story_mail_book.h"
#include "story_treasure_chest.h"

namespace treasure {
namespace {
const uint32_t kTboxCreate = GC(0x024B6268);               // daTbox_Create(daTbox_c*)
const uint32_t kStageName = GD(0x1046F0B0) + 0x5134;       // dStage_startStage_c: the stage's name
constexpr uint32_t kActorParams = 0xB0, kHomeAngleZ = 0x2FC;  // fopAc_ac_c (HD layout), as story_enemies reads them
const uint32_t kStayNo = GD(0x1047E6C8);                   // dStage_roomControl_c::mStayNo (walk_doors.cpp)
constexpr int kWindfallRoom = 11;                          // the sea stage's room for Windfall Island
const uint32_t kRsh1GetMsg = GC(0x022D94B8);               // Zunari's message choice (see rsh1_get_msg)

std::atomic<bool> g_on{[] { const char* e = std::getenv("WWHD_MOD_TREASURE"); return e && *e == '1'; }()};
void (*g_original)(Cpu*, uint32_t) = nullptr;
bool g_installed = false;
const rewards::Entry* g_clue = nullptr;  // the clue armed in the get message
std::u16string g_clue_text;

const char* stage_name() { return (const char*)mem::ptr(kStageName); }

void arm_clue(const rewards::Entry& e) {
    std::u16string text = u"You got ";
    text += e.item == rewards::kSilverRupee ? u"a Silver Rupee" : e.item == rewards::kOrangeRupee ? u"an Orange Rupee"
          : e.item == rewards::kPurpleRupee ? u"a Purple Rupee" : u"a treasure";
    text += u"!\n";
    if (!story_mail::append_utf16(e.clue, true, text)) return;
    g_clue_text = std::move(text);
    if (story_mail::item_get_text(story_treasure_chest::kMsgForItem + e.item, &g_clue_text)) {
        g_clue = &e;
        LOG("[treasure] %s: clue armed", e.slug);
    } else {
        LOG("[treasure] %s: the clue can't be shown (no letter service now)", e.slug);
    }
}

// daTbox_Create: a registry chest gets its new item before the game reads it (create may run more than once: the
// second time the byte is already the new item and the lookup finds nothing)
void tbox_create(Cpu* c) {
    const uint32_t actor = c->r[3];
    if (g_on.load(std::memory_order_relaxed) && actor) {
        const uint8_t flag = rewards::chest_flag(ld32(actor + kActorParams));
        const uint8_t item = ld8(actor + kHomeAngleZ);
        if (const rewards::Entry* e = rewards::chest_override(stage_name(), flag, item)) {
            st8(actor + kHomeAngleZ, e->item);
            LOG("[treasure] %s (%s): chest item %02X -> %02X", e->slug, e->proposal, item, e->item);
            if (e->clue) arm_clue(*e);
        }
    }
    g_original(c, kTboxCreate);
}

// TR-09: while Link, on Windfall, has the 200 wallet, Zunari's first line in a talk starts with the wallet hint
// (rewards.h); once per visit. The talk's end lets it go (service).
struct Hint { uint32_t armed = 0; int unused = 0; bool talked = false, shown = false; std::u16string text; } g_hint;

bool on_windfall() { return !std::strcmp(stage_name(), "sea") && int8_t(ld8(kStayNo)) == kWindfallRoom; }

// daNpc_Rsh1_c's message choice (022D94B8, no symbol: it returns 0x2845, 0x284B, 0x2865 or 0x2862 in r3)
void rsh1_get_msg(Cpu* c) {
    g_original(c, kRsh1GetMsg);
    const uint32_t number = c->r[3], save = game_progress::save_address();
    if (!enabled() || g_hint.armed || g_hint.shown || !number || !save || ld8(save + GP_WALLET) != 0 || !on_windfall() ||
        !story_mail::can_say())
        return;
    if (g_hint.text.empty() && !story_mail::append_utf16(rewards::kWalletHint, true, g_hint.text)) return;
    story_mail::say_before(number, &g_hint.text);
    g_hint.armed = number, g_hint.unused = 0, g_hint.talked = false;
    LOG("[treasure] wallet-hint (TR-09): Zunari's message %X starts with the wallet hint", number);
}

void wallet_hint_service() {
    if (!on_windfall()) g_hint.shown = false;  // a new visit
    if (!g_hint.armed) return;
    const bool talking = mods::play_context().has(mods::playctx::kEvent);
    if (talking) g_hint.talked = true, g_hint.unused = 0;
    else if (g_hint.talked || ++g_hint.unused > 60) {  // the talk ended, or the message was looked up without one
        g_hint.shown = g_hint.talked && story_mail::said();
        story_mail::unsay();
        g_hint.armed = 0;
        LOG("[treasure] wallet-hint (TR-09): %s", g_hint.shown ? "shown" : "not shown in a talk");
    }
}
}  // namespace

bool enabled() { return g_on.load(std::memory_order_relaxed); }
void set_enabled(bool on) {
    g_on.store(on, std::memory_order_relaxed);
    LOG("[treasure] treasure overhaul %s", on ? "on" : "off");
}
bool installed() { return g_installed; }

void install(void (*original)(Cpu*, uint32_t), void (*replace)(uint32_t, void (*)(Cpu*))) {
    if (g_installed || !enabled()) return;
    if (randomizer::compiled_seed()) {
        LOG("[treasure] a randomized game: the treasure overhaul stays off");
        return;
    }
    g_original = original;
    replace(kTboxCreate, tbox_create);
    replace(kRsh1GetMsg, rsh1_get_msg);
    g_installed = true;
}

void service(Cpu*) {
    if (g_installed) wallet_hint_service();
    if (!g_clue) return;
    if (!std::strcmp(stage_name(), g_clue->stage)) return;
    story_mail::item_get_text(0, nullptr);
    LOG("[treasure] %s: clue ended (left %s)", g_clue->slug, g_clue->stage);
    g_clue = nullptr;
}

}  // namespace treasure
