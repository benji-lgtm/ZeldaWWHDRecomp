// SPDX-License-Identifier: MPL-2.0
// The built-in Heat tunic's pure part (runtime/src/mods/heat_tunic.h): the hot stages, the burn's pacing, the
// end of the chieftain's talk, the outfit record, the chieftain's box and the items' pictures.
#include <cassert>
#include <cstdio>

#include "mods/gear_tab.h"
#include "mods/heat_tunic.h"

using namespace heat_tunic;

int main() {
    assert(hot_stage("M_NewD2") && hot_stage("M_DragB") && hot_stage("MiniKaz"));
    assert(!hot_stage("Adanmae") && !hot_stage("sea") && !hot_stage("MiniHyo") && !hot_stage(""));

    // not wearing the tunic: a warning on the first step, fire after kGrace steps, a quarter heart each kEvery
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
    // leaving, or putting the tunic on: no burn, and the count starts again
    assert(!step(b, false, false, true).burning && b.steps == 0);
    for (int i = 0; i < kGrace * 2; i++) assert(!step(b, true, true, true).burning && !step(b, true, true, true).hurt);
    assert(b.steps == 0 && step(b, true, false, true).warn);

    // an armed talk gives on its end, not on its start; an unarmed one never
    Giver g;
    assert(!talk_ended(g, true, false) && !talk_ended(g, true, true) && !talk_ended(g, true, true));
    assert(talk_ended(g, true, false) && !talk_ended(g, true, false));
    assert(!talk_ended(g, false, true) && !talk_ended(g, false, false));

    // the outfit record: the hero's clothes without one, kept beside other mods' records, the hero's erases it
    uint8_t bytes[4 + 4 * story_mail::kRecords] = {};
    story_mail::Book book(bytes);
    assert(worn(book) == Outfit::kHero && book.set(story_mail::kRecordAppearance, 0, 12));
    assert(wear(book, Outfit::kPajamas) && worn(book) == Outfit::kPajamas && casual(worn(book)));
    assert(wear(book, Outfit::kHeat) && worn(book) == Outfit::kHeat && !casual(Outfit::kHeat));
    assert(book.get(story_mail::kRecordAppearance, 0) == 12 && book.free_records() == story_mail::kRecords - 2);
    assert(wear(book, Outfit::kHero) && worn(book) == Outfit::kHero && book.free_records() == story_mail::kRecords - 1);
    book.set(story_mail::kRecordHeatTunic, 0, 9);  // a value from a later version: the hero's clothes
    assert(worn(book) == Outfit::kHero);
    story_mail::Book none(nullptr);
    assert(!wear(none, Outfit::kHeat) && !wear(none, Outfit::kHero) && worn(none) == Outfit::kHero);

    // the items: distinct ids and names within the item limits; the chieftain's box fits three lines
    for (uint8_t i = 0; i < uint8_t(Outfit::kCount); i++) {
        const OutfitInfo& o = info(Outfit(i));
        assert(strlen(o.name) <= 40 && strlen(o.description) <= 200 && strlen(o.id) <= 32);
        for (const char *line = o.description, *end; *line; line = *end ? end + 1 : end)
            end = line + strcspn(line, "\n"), assert(end - line <= 40);
        for (uint8_t j = 0; j < i; j++) assert(strcmp(o.id, info(Outfit(j)).id) != 0);
    }
    size_t lines = 1;
    for (char16_t u : chieftain_lines()) lines += u == u'\n';
    assert(lines <= 3 && chieftain_lines().size() <= 240);

    // the pictures: opaque cloth in each outfit's colour, transparent corners, a cap only on the hero's clothes
    for (uint8_t i = 0; i < uint8_t(Outfit::kCount); i++) {
        const std::vector<uint8_t> px = icon(Outfit(i));
        assert(px.size() == size_t(kIcon) * kIcon * 4 && px[3] == 0);
        auto at = [&](int x, int y) { return &px[(size_t(y) * kIcon + size_t(x)) * 4]; };
        const uint8_t* body = at(32, 30);
        assert(body[3] == 255);
        if (Outfit(i) == Outfit::kHeat) assert(body[0] == 0xE5 && body[1] == 0x2B);
        assert((at(38, 10)[3] == 255) == (Outfit(i) != Outfit::kPajamas));
    }
    // a player's picture: 200x100 opaque red fits 64 wide, 32 high, centred; transparent above and below
    {
        std::vector<uint8_t> big(200 * 100 * 4);
        for (size_t i = 0; i < big.size(); i += 4) big[i] = 200, big[i + 3] = 255;
        const std::vector<uint8_t> px = fit_icon(200, 100, big);
        assert(px.size() == size_t(kIcon) * kIcon * 4);
        assert(px[(size_t(32) * kIcon + 32) * 4] == 200 && px[(size_t(32) * kIcon + 32) * 4 + 3] == 255);
        assert(px[(size_t(5) * kIcon + 32) * 4 + 3] == 0 && px[(size_t(60) * kIcon + 32) * 4 + 3] == 0);
        assert(fit_icon(2, 2, big).empty() && fit_icon(0, 5, {}).empty());
        const std::vector<uint8_t> small = fit_icon(1, 1, {1, 2, 3, 255});  // never scaled up: one pixel, centred
        assert(small[(size_t(31) * kIcon + 31) * 4 + 3] == 255 && small[(size_t(31) * kIcon + 32) * 4 + 3] == 0);
    }
    // the Gear page's cursor: rows of 5 / 4 / 2 on the left, the items' 4 x 3 grid on the right
    {
        using namespace gear_tab;
        using K = gear_tab::Step::Kind;
        Page g;
        assert(g.at().area() == Area::Clothes && g.at().index() == 0);
        assert(g.input(kUp).kind == K::ToTab && g.input(kB).kind == K::ToTab);
        assert(g.input(kLeft).kind == K::Blocked);
        for (int i = 0; i < 4; i++) assert(g.input(kRight).kind == K::Moved);
        assert(g.at().col == 4 && g.at().area() == Area::Clothes);
        assert(g.input(kDown).kind == K::Moved && g.at().col == 3 && g.at().area() == Area::Swords);  // a shorter row: its last place
        assert(g.input(kDown).kind == K::Moved && g.at().col == 1 && g.at().area() == Area::Shields);
        assert(g.input(kDown).kind == K::Blocked);
        assert(g.input(kRight).kind == K::Moved && g.at().area() == Area::Items && g.at().index() == 8);  // the grid's bottom left
        assert(g.input(kLeft).kind == K::Moved && g.at().area() == Area::Shields && g.at().index() == 1);
        assert(g.input(kX).kind == K::Blocked && g.input(kA).kind == K::Act);
        g.input(kRight);
        assert(g.input(kX).kind == K::PutX && g.input(kY).kind == K::PutY);
        for (int i = 0; i < 3; i++) g.input(kRight);
        assert(g.at().index() == 11 && g.input(kRight).kind == K::Blocked);
        g.input(kUp), g.input(kUp);
        assert(g.at().index() == 3 && g.input(kUp).kind == K::ToTab);
        g.reset();
        assert(g.at() == Cell{});
    }
    std::puts("heat_tunic_test: ok");
}
