// SPDX-License-Identifier: MPL-2.0
// The built-in Heat tunic's pure part (runtime/src/mods/heat_tunic.h): the hot and giving stages, the burn's
// pacing, the end of a Rito's talk and the save record.
#include <cassert>
#include <cstdio>

#include "mods/heat_tunic.h"

using namespace heat_tunic;

int main() {
    assert(hot_stage("M_NewD2") && hot_stage("M_DragB") && hot_stage("MiniKaz"));
    assert(!hot_stage("Adanmae") && !hot_stage("sea") && !hot_stage("MiniHyo") && !hot_stage(""));
    assert(giver_stage("Atorizk") && giver_stage("Adanmae") && !giver_stage("M_NewD2"));

    // without the tunic: a warning on the first step, fire after kGrace steps, a quarter heart each kEvery
    Burn b;
    int warns = 0, hurts = 0, first_fire = 0;
    for (int i = 1; i <= kGrace + 3 * kEvery; i++) {
        const Step s = step(b, true, false, true);
        warns += s.warn, hurts += s.hurt;
        if (s.burning && !first_fire) first_fire = i;
        if (i < kGrace) assert(!s.burning && !s.hurt);
    }
    assert(warns == 1 && first_fire == kGrace && hurts == 3);
    // paused out of play (an event, the menu): nothing happens and the count is kept
    const int kept = b.steps;
    assert(!step(b, true, false, false).burning && b.steps == kept);
    assert(step(b, true, false, true).burning);
    // leaving, or the tunic: no burn, and the count starts again
    assert(!step(b, false, false, true).burning && b.steps == 0);
    for (int i = 0; i < kGrace * 2; i++) assert(!step(b, true, true, true).burning && !step(b, true, true, true).hurt);
    assert(b.steps == 0 && step(b, true, false, true).warn);

    // a talk on a giver stage gives on its end, not on its start; elsewhere never
    Giver g;
    assert(!talk_ended(g, true, false) && !talk_ended(g, true, true) && !talk_ended(g, true, true));
    assert(talk_ended(g, true, false) && !talk_ended(g, true, false));
    assert(!talk_ended(g, false, true) && !talk_ended(g, false, false));

    // the record: none in a fresh block, kept once given, beside other mods' records
    uint8_t bytes[4 + 4 * story_mail::kRecords] = {};
    story_mail::Book book(bytes);
    assert(!owned(book) && book.set(story_mail::kRecordAppearance, 0, 12));
    assert(give(book) && owned(book) && book.get(story_mail::kRecordAppearance, 0) == 12);
    assert(give(book) && book.free_records() == story_mail::kRecords - 2);
    story_mail::Book none(nullptr);
    assert(!give(none) && !owned(none));
    std::puts("heat_tunic_test: ok");
}
