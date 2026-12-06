// SPDX-License-Identifier: MPL-2.0
// A mod stage's boss (Boss in mod_stages_manifest.h, docs/mod-stages.md "Boss"); game thread, once per logic pass
// while Link is in the boss's room. The boss leaves and comes back through its own `when` (the flags below), so
// the game deletes it and makes it again; what it keeps is its health, capped at its phase's.
#include <algorithm>

#include "mod_stages.h"
#include "runtime.h"
#include "story_actors.h"
#include "story_store.h"

namespace mod_stages {
// shortcut: the Darknut's health byte (d_a_tn, story_enemies.cpp's trace); another kind of boss needs its own offset.
constexpr uint32_t kHealth = 0x3A1;

void boss_step(Cpu* c, const std::string& mod, const Boss& b) {
    auto book = story_store::book();
    if (!book.usable()) return;
    const auto get = [&](const std::string& f) { return story_actors::flag(book, mod, f); };
    const auto put = [&](const std::string& f, bool on) {
        if (get(f) != on) story_actors::set_flag(book, mod, f, on);
    };
    const std::string& a = b.actor;
    bool flood = get(b.flood_flag), t2 = get(a + ".tide2"), t3 = get(a + ".tide3");
    static uint32_t pid = 0;
    static int full = 0;  // the most health seen: a new copy is whole
    const uint32_t at = story_actors::actor_address(c, mod, a);
    int health = at ? int(int8_t(ld8(at + kHealth))) : 0;
    if (at && health > 0) {
        if (const uint32_t p = ld32(at + 4); p != pid) {
            pid = p;
            full = std::max(full, health);
            const int cap = boss_cap(t3 ? 3 : t2 ? 2 : 1, full);
            if (health > cap) {
                st8(at + kHealth, uint8_t(cap));
                LOG("[mod-stages] boss %s:%s back with %d of %d health (phase %d)", mod.c_str(), a.c_str(), cap, full, t3 ? 3 : 2);
                health = cap;
            }
        }
        const unsigned reached = boss_phase(health, full);
        if ((reached >= 2 && !t2) || (reached >= 3 && !t3)) {
            t2 = flood = true;
            t3 = t3 || reached >= 3;
            put(a + ".tide2", true);
            if (t3) put(a + ".tide3", true);
            put(b.flood_flag, true);
            LOG("[mod-stages] boss %s:%s at %d of %d health: phase %u, the room floods", mod.c_str(), a.c_str(), health, full, reached);
        }
    }
    const bool away = flood || (t3 && !get(b.well_flag));
    put(a + ".away", away);  // its `when` not_flag: gone while flooded, and in phase 3 until the well is done
    if (!away && !at && (t2 || t3)) story_actors::renew_enemy(mod, a);  // a deleted enemy comes back only with a new copy
    put(a + ".tide", flood && t2);                         // the tide's own enemies
    put(a + ".up", at && health > 0);                      // the capstans' lock
}
}  // namespace mod_stages
