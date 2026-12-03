// SPDX-License-Identifier: MPL-2.0
// Built-in mod "Heat tunic" (heat_tunic.h): the record, the burn and the red tunic, on the game thread.
#include "heat_tunic.h"

#include <atomic>
#include <cstdlib>

#include "../runtime.h"
#include "../savestate.h"
#include "game_progress_host.h"
#include "guest_addr.h"
#include "link_appearance.h"
#include "play_context.h"
#include "story_store.h"

namespace heat_tunic {
namespace {
std::atomic<bool> g_on{[] { const char* e = std::getenv("WWHD_MOD_HEAT_TUNIC"); return e && *e == '1'; }()};

const uint32_t kGame = GD(0x1046F0B0);                  // g_dComIfG_gameInfo
const uint32_t kStage = kGame + 0x5134;                  // the stage in play (char[8])
const uint32_t kTalkPartner = kGame + 0x51D0 + 0xCC;     // dEvt_control_c mPtTalk (~0: none)
const uint32_t kItemLife = kGame + 0x5B44;               // mItemLifeCount: hearts the game adds or takes (quarters)
const uint32_t kPlayer = kGame + 0x5B2C;                 // mPlayerInfo[0].mpPlayer
const uint32_t kEmitterKind = GD(0x101CEF16);            // Link's damage emitter: 0 flame (3 none)
const uint32_t kEmitterTimer = GD(0x101CEF14);           // ... its frames left (setDamageFlameEmitter: 100)
const uint32_t kSetFlame = GC(0x023F93FC);               // daPy_lk_c::setDamageFlameEmitter
constexpr uint32_t kSaveLife = 0x02;  // save_address(): dSv_player_c, its life (u16, quarters)

Burn g_burn;
Giver g_giver;
bool g_no_record_said = false;
}  // namespace

bool enabled() { return g_on.load(std::memory_order_relaxed); }
void set_enabled(bool on) {
    g_on.store(on, std::memory_order_relaxed);
    if (!on) link_appearance::set_tunic_override(0);
    LOG("[heat] heat tunic %s", on ? "on" : "off");
}

void service(Cpu* c) {
    if (!enabled()) return;
    static const bool wanted = (mods::play_context_want(true), true);
    (void)wanted;
    const uint32_t save = game_progress::save_address();
    char stage[9] = {};
    for (int i = 0; i < 8; i++) stage[i] = char(ld8(kStage + i));
    const mods::playctx::PlayContext ctx = mods::play_context();
    if (!save || !ctx.has(mods::playctx::kInGame)) {
        g_burn = {}, g_giver = {};
        link_appearance::set_tunic_override(0);
        return;
    }
    story_mail::Book book = story_store::book();
    const bool record = story_store::ready() && book.usable();
    bool have = record && owned(book);

    // a Rito's talk on Dragon Roost Island gives it
    const bool talking = ld32(kTalkPartner) != 0xFFFFFFFFu;
    if (talk_ended(g_giver, giver_stage(stage), talking) && !have) {
        if (record && give(book)) {
            have = true;
            LOG("[heat] the Rito gave Link the heat tunic (%s); kept when the game saves", stage);
            ss::notice("You got the Heat Tunic! Its red cloth keeps the volcano's heat off Link.");
        } else if (!g_no_record_said) {
            g_no_record_said = true;
            LOG("[heat] no story record (restart after switching the mod on, or the record is full): no tunic");
        }
    }

    const bool hot = hot_stage(stage);
    link_appearance::set_tunic_override(have && hot ? kRed : 0);

    const Step s = step(g_burn, hot, have, ctx.has(mods::playctx::kInPlay));
    if (s.warn) {
        LOG("[heat] %s is too hot without the heat tunic: Link burns in %d s", stage, kGrace / 30);
        ss::notice("It's scorching in here! Without heat protection Link will catch fire.");
    }
    const uint32_t link = ld32(kPlayer);
    if (s.burning && link) {
        if (ld16(kEmitterKind) != 0) {  // not burning yet (or the flame went out): the game's own fire on Link
            Cpu k = *c;
            guest_call(&k, kSetFlame, {link});
            LOG("[heat] Link catches fire in %s", stage);
        }
        st16(kEmitterTimer, 100);  // kept lit
    }
    if (s.hurt && ld16(save + kSaveLife) > 0) {
        stf32(kItemLife, ldf32(kItemLife) - 1.0f);
        LOG("[heat] burning: -1/4 heart (life %u)", unsigned(ld16(save + kSaveLife)));
    }
}

}  // namespace heat_tunic
