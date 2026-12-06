// SPDX-License-Identifier: MPL-2.0
// Equipment's pure part (runtime/src/mods/equipment.h): the registry, ownership read from the save and the record,
// the grant and equip paths, unlock conditions, flags, modifiers and the page's data, over a story record block as
// a save keeps it.
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <set>

#include "mods/equipment.h"

using namespace equipment;
using story_mail::Book;

namespace {
constexpr unsigned kN = 255;  // the story block's area (story_block.h)
struct Area {
    uint8_t bytes[4 + 4 * kN] = {};
    Book book() { return Book(bytes, kN); }
};
}  // namespace

int main() {
    // the registry: every piece the brief names, ids and slugs unique, each with a name, description and icon
    {
        std::set<uint8_t> ids;
        std::set<std::string> slugs;
        int shields = 0, tunics = 0, passives = 0;
        for (const Entry& e : registry()) {
            assert(ids.insert(uint8_t(e.id)).second && slugs.insert(e.slug).second);
            assert(*e.name && *e.description && *e.icon);
            shields += e.category == Category::kShield, tunics += e.category == Category::kTunic;
            passives += e.category == Category::kPassive;
            assert(find(e.id) == &e && find(std::string(e.slug)) == &e);
        }
        assert(shields == 3 && tunics == 6 && passives == 6);
        assert(!find(Id::kNone) && !find(Id(99)) && !find(std::string("nope")));
        assert(std::string(find(Id::kGoronTunic)->icon) == "story:heat-tunic/heat-tunic");
    }

    // 1. an old save (no record at all): the original gear its own data shows, nothing new, nothing written
    {
        Area a;
        Book b = a.book();
        Facts f;
        f.shields_had = 1, f.shield_worn = kHerosShieldItem, f.heros_clothes = true;
        assert(owns(b, f, Id::kHerosShield) && !owns(b, f, Id::kMirrorShield) && !owns(b, f, Id::kHylianShield));
        assert(owns(b, f, Id::kHerosTunic) && owns(b, f, Id::kPajamas) && !owns(b, f, Id::kGoronTunic));
        for (Id p : {Id::kHerosScabbard, Id::kPegasusBoots, Id::kGoldenBoomerang, Id::kSilverArrows, Id::kMagicPendant,
                     Id::kMarinersCharm, Id::kZoraTunic, Id::kRoyalTunic, Id::kDarkHerosTunic})
            assert(!owns(b, f, p));
        assert(shield_worn(b, f) == Id::kHerosShield && tunic_worn(b, f, Id::kHerosTunic) == Id::kHerosTunic);
        assert(b.empty());  // reading wrote nothing
        // before Outset's story gives the hero's clothes: no tunic, no shield
        Facts start;
        assert(!owns(b, start, Id::kHerosTunic) && !owns(b, start, Id::kPajamas) && shield_worn(b, start) == Id::kNone);
        // the Heat tunic already gave its tunic: owned without a record of ours
        f.goron_tunic = true;
        assert(owns(b, f, Id::kGoronTunic) && grant(b, f, Id::kGoronTunic) == Grant::kAlreadyOwned && b.empty());
        // a block this port did not write: read as nothing, never changed
        Area foreign;
        foreign.bytes[0] = 0x12, foreign.bytes[7] = 0x34;
        Book fb = foreign.book();
        assert(owns(fb, f, Id::kHerosShield) && !owns(fb, f, Id::kZoraTunic));
        assert(grant(fb, f, Id::kZoraTunic) == Grant::kNoRoom && foreign.bytes[0] == 0x12 && !foreign.bytes[4]);
        assert(!set_flag(fb, Flag::kMerchant, 1) && remember_worn(fb, Id::kHerosShield) == Equip::kNoRoom);
        // other users' records are left alone
        Area other;
        Book ob = other.book();
        assert(ob.set(story_mail::kRecordHeatTunic, 0, 1) && ob.set(story_mail::kRecordMapPin, 3, 9));
        assert(grant(ob, f, Id::kPegasusBoots) == Grant::kGranted);
        assert(ob.get(story_mail::kRecordHeatTunic, 0) == 1 && ob.get(story_mail::kRecordMapPin, 3) == 9);
    }

    // 2./7. what is granted, worn and flagged is in the record: the save's bytes copied back (save and reload, a
    // loading zone, a restart from the file) give the same state; a death that reloads the last save gives the saved one
    {
        Area a;
        Book b = a.book();
        Facts f;
        f.shields_had = 3, f.shield_worn = kHerosShieldItem, f.heros_clothes = true;
        assert(grant(b, f, Id::kHylianShield) == Grant::kGranted && grant(b, f, Id::kZoraTunic) == Grant::kGranted);
        assert(grant(b, f, Id::kMarinersCharm) == Grant::kGranted);
        assert(remember_worn(b, Id::kHylianShield) == Equip::kOk && remember_worn(b, Id::kZoraTunic) == Equip::kOk);
        assert(set_flag(b, Flag::kMerchant, 7) && set_flag(b, Flag::kAuctionReward, 2) && set_flag(b, Flag::kPotionRecipe, 1));
        assert(set_flag(b, Flag::kMerchantPurchase, 4));
        Area saved;
        std::memcpy(saved.bytes, a.bytes, sizeof a.bytes);
        Book r = saved.book();
        assert(owns(r, f, Id::kHylianShield) && owns(r, f, Id::kZoraTunic) && owns(r, f, Id::kMarinersCharm));
        assert(shield_worn(r, f) == Id::kHylianShield && tunic_worn(r, f, Id::kHerosTunic) == Id::kZoraTunic);
        assert(flag(r, Flag::kMerchant, 7) && flag(r, Flag::kAuctionReward, 2) && flag(r, Flag::kPotionRecipe, 1));
        assert(flag(r, Flag::kMerchantPurchase, 4) && !flag(r, Flag::kMerchant, 6) && !flag(r, Flag::kAuctionReward, 7));
        // after the save, more is granted but the game is not saved; death reloads the saved bytes: not owned there
        assert(grant(b, f, Id::kPegasusBoots) == Grant::kGranted && !owns(r, f, Id::kPegasusBoots));
        // the save's carried shield changed by the game (the Mirror Shield picked up): the game's wins
        f.shield_worn = kMirrorShieldItem;
        assert(shield_worn(r, f) == Id::kMirrorShield);
    }

    // 3. getting new gear never takes old gear away
    {
        Area a;
        Book b = a.book();
        Facts f;
        f.shields_had = 1, f.heros_clothes = true;
        f.shields_had |= 2;  // the Mirror Shield found
        for (Id g : {Id::kHylianShield, Id::kZoraTunic, Id::kRoyalTunic, Id::kDarkHerosTunic, Id::kPegasusBoots})
            assert(grant(b, f, g) == Grant::kGranted);
        for (Id g : {Id::kHerosShield, Id::kMirrorShield, Id::kHylianShield, Id::kHerosTunic, Id::kPajamas, Id::kZoraTunic,
                     Id::kRoyalTunic, Id::kDarkHerosTunic, Id::kPegasusBoots})
            assert(owns(b, f, g));
    }

    // 4. only owned shields and tunics can be worn, never passives, never during a scene
    {
        Area a;
        Book b = a.book();
        Facts f;
        f.shields_had = 1, f.shield_worn = kHerosShieldItem, f.heros_clothes = true;
        assert(can_equip(b, f, Id::kMirrorShield, false) == Equip::kNotOwned);
        assert(can_equip(b, f, Id::kZoraTunic, false) == Equip::kNotOwned);
        assert(can_equip(b, f, Id::kPegasusBoots, false) == Equip::kNotEquippable);
        assert(can_equip(b, f, Id::kNone, false) == Equip::kNotEquippable);
        assert(can_equip(b, f, Id::kHerosShield, true) == Equip::kBusy && can_equip(b, f, Id::kHerosShield, false) == Equip::kOk);
        // a record naming a tunic or shield Link doesn't own (written by hand, or the gear's mod gone) is not worn
        assert(b.set(kKind, kKeyTunic, uint8_t(Id::kRoyalTunic)) && b.set(kKind, kKeyShield, uint8_t(Id::kHylianShield)));
        assert(tunic_worn(b, f, Id::kHerosTunic) == Id::kHerosTunic && shield_worn(b, f) == Id::kHerosShield);
        // one of each: wearing an original tunic clears ours, the Hylian Shield and the Hero's share the game's model
        assert(grant(b, f, Id::kRoyalTunic) == Grant::kGranted && tunic_worn(b, f, Id::kHerosTunic) == Id::kRoyalTunic);
        assert(remember_worn(b, Id::kHerosTunic) == Equip::kOk && tunic_worn(b, f, Id::kHerosTunic) == Id::kHerosTunic);
        assert(grant(b, f, Id::kHylianShield) == Grant::kGranted && shield_worn(b, f) == Id::kHylianShield);
        assert(remember_worn(b, Id::kHerosShield) == Equip::kOk && shield_worn(b, f) == Id::kHerosShield);
        assert(find(Id::kHylianShield)->game_item == kHerosShieldItem && find(Id::kMirrorShield)->game_item == kMirrorShieldItem);
    }

    // 5. a passive's effect counts only once it was granted; a shield's or tunic's only while worn
    {
        Area a;
        Book b = a.book();
        Facts f;
        f.shields_had = 1, f.shield_worn = kHerosShieldItem, f.heros_clothes = true;
        Effects fx;
        fx.add(Id::kPegasusBoots, Mod::kMoveSpeed, {1.5f, 0});
        fx.add(Id::kZoraTunic, Mod::kSwimSpeed, {2, 0});
        fx.add(Id::kHylianShield, Mod::kBlockKnockback, {0.5f, 0});
        fx.add(Id::kMarinersCharm, Mod::kLootDuplication, {1, 0.25f});
        fx.add(Id::kMagicPendant, Mod::kMagicCost, {0.5f, 0});
        auto total = [&](Mod m) { return fx.total(m, [&](Id id) { return active(b, f, Id::kHerosTunic, id); }); };
        for (int m = 0; m < int(Mod::kCount); m++) assert(total(Mod(m)).neutral());  // nothing owned: neutral
        assert(grant(b, f, Id::kPegasusBoots) == Grant::kGranted && total(Mod::kMoveSpeed).scale == 1.5f);
        assert(grant(b, f, Id::kMarinersCharm) == Grant::kGranted && total(Mod::kLootDuplication).add == 0.25f);
        assert(total(Mod::kMagicCost).neutral());
        assert(grant(b, f, Id::kZoraTunic) == Grant::kGranted && total(Mod::kSwimSpeed).neutral());  // owned, not worn
        assert(remember_worn(b, Id::kZoraTunic) == Equip::kOk && total(Mod::kSwimSpeed).scale == 2);
        assert(grant(b, f, Id::kHylianShield) == Grant::kGranted && total(Mod::kBlockKnockback).neutral());
        assert(remember_worn(b, Id::kHylianShield) == Equip::kOk && total(Mod::kBlockKnockback).scale == 0.5f);
        // two pieces on one value: scales multiply, adds sum
        fx.add(Id::kMarinersCharm, Mod::kMoveSpeed, {1.2f, 0});
        assert(std::abs(total(Mod::kMoveSpeed).scale - 1.8f) < 1e-5f);
        // the damage site: neutral passes through, healing never changed, a real hit never to nothing
        assert(scale_damage(-4, {}) == -4 && scale_damage(4, {0.5f, 0}) == 4);
        assert(scale_damage(-4, {0.5f, 0}) == -2 && scale_damage(-4, {2, 0}) == -8 && scale_damage(-4, {1, 1}) == -5);
        assert(scale_damage(-4, {0, 0}) == -1 && scale_damage(-0.5f, {0, 0}) == -0.5f);
        assert(describe(Mod::kMoveSpeed, {1.5f, 0}) == "Movement speed x1.5");
        assert(describe(Mod::kLootDuplication, {1, 0.25f}) == "Loot duplication +0.25");
    }

    // 6. unique gear can't be gained twice (every source goes through grant)
    {
        Area a;
        Book b = a.book();
        Facts f;
        f.shields_had = 1;
        assert(grant(b, f, Id::kSilverArrows) == Grant::kGranted && grant(b, f, Id::kSilverArrows) == Grant::kAlreadyOwned);
        assert(grant(b, f, Id::kHerosShield) == Grant::kAlreadyOwned && grant(b, f, Id::kNone) == Grant::kUnknown);
        unsigned n = 0;
        for (unsigned r = 0; r < b.records(); r++) n += b.record_kind(r) == kKind;
        assert(n == 1);
        assert(set_flag(b, Flag::kAuctionReward, 3) && set_flag(b, Flag::kAuctionReward, 3));
        n = 0;
        for (unsigned r = 0; r < b.records(); r++) n += b.record_kind(r) == kKind;
        assert(n == 2);
        // a full record: the grant says so and owns nothing
        Area full;
        Book fb = full.book();
        for (unsigned r = 0; r < kN; r++) assert(fb.set(story_mail::kRecordLetter, uint16_t(r + 1), 1));
        assert(grant(fb, f, Id::kPegasusBoots) == Grant::kNoRoom && !owns(fb, f, Id::kPegasusBoots));
    }

    // unlock conditions: story, gear, merchants, quests, not yet had
    {
        Area a;
        Book b = a.book();
        Facts f;
        f.heros_clothes = true;
        bool boomerang = false;
        f.event = [](uint16_t e) { return e == 0x2A80; };
        f.slot = [&](int s) { return s == 5 && boomerang; };
        f.dungeon = [](int) { return true; };  // (the shop conditions of the upgrades: tested below)
        assert(met({Condition::kEvent, 0x2A80}, b, f) && !met({Condition::kEvent, 0x0101}, b, f));
        assert(!can_acquire(b, f, Id::kGoldenBoomerang));
        boomerang = true;
        assert(!can_acquire(b, f, Id::kGoldenBoomerang) && set_flag(b, Flag::kMerchant, kBombIslandMerchant));
        assert(can_acquire(b, f, Id::kGoldenBoomerang) && grant(b, f, Id::kGoldenBoomerang) == Grant::kGranted);
        assert(!can_acquire(b, f, Id::kGoldenBoomerang));  // already had
        assert(can_acquire(b, f, Id::kDarkHerosTunic));    // needs the Hero's Tunic: owned
        f.heros_clothes = false;
        assert(!can_acquire(b, f, Id::kDarkHerosTunic) && !can_acquire(b, f, Id::kSilverArrows));
        assert(!met({Condition::kMerchant, 3}, b, f) && set_flag(b, Flag::kMerchant, 3) && met({Condition::kMerchant, 3}, b, f));
        const uint16_t q = story_mail::letter_key("windfall", "lost-ledger");
        assert(!met({Condition::kQuest, q}, b, f));
        assert(b.set(story_mail::kRecordQuest, q, 4) && !met({Condition::kQuest, q}, b, f));
        assert(b.set(story_mail::kRecordQuest, q, 255) && met({Condition::kQuest, q}, b, f));
        assert(met({Condition::kNotOwned, uint16_t(Id::kZoraTunic)}, b, f) && met({Condition::kOwns, uint16_t(Id::kGoldenBoomerang)}, b, f));
        assert(met(std::vector<Condition>{{Condition::kMerchant, 3}, {Condition::kQuest, q}}, b, f));
        Facts none;  // no game readers: a story or slot condition is not met
        assert(!met({Condition::kEvent, 0x2A80}, b, none) && !met({Condition::kGameSlot, 5}, b, none));
    }

    // the page's data: every piece, owned and worn marks, the effects' words
    {
        Area a;
        Book b = a.book();
        Facts f;
        f.shields_had = 3, f.shield_worn = kMirrorShieldItem, f.heros_clothes = true, f.goron_tunic = true;
        Effects fx;
        fx.add(Id::kPegasusBoots, Mod::kMoveSpeed, {1.5f, 0});
        assert(grant(b, f, Id::kPegasusBoots) == Grant::kGranted);
        const std::vector<PageEntry> p = page(b, f, Id::kGoronTunic, fx);
        assert(p.size() == registry().size());
        int worn = 0, owned_passives = 0;
        for (const PageEntry& e : p) {
            worn += e.worn;
            if (e.entry->category == Category::kPassive) owned_passives += e.owned;
            if (e.entry->id == Id::kMirrorShield || e.entry->id == Id::kGoronTunic) assert(e.owned && e.worn);
            if (e.entry->id == Id::kPegasusBoots) assert(e.owned && !e.worn && e.effects.size() == 1 && e.effects[0] == "Movement speed x1.5");
            if (e.entry->id == Id::kHylianShield) assert(!e.owned && !e.worn);
        }
        assert(worn == 2 && owned_passives == 1);
    }

    // the six upgrades (job 2): passives, priced for Zunari's shop (the Mariner's Charm is a quest reward), their
    // shop conditions; a development revoke takes a granted one back and restores nothing else
    {
        Area a;
        Book b = a.book();
        Facts f;
        bool slots[21] = {}, bosses[7] = {};
        f.slot = [&](int s) { return s >= 0 && s < 21 && slots[s]; };
        f.dungeon = [&](int n) { return n >= 1 && n <= 6 && bosses[n]; };
        const Id ups[] = {Id::kHerosScabbard, Id::kPegasusBoots, Id::kGoldenBoomerang, Id::kSilverArrows, Id::kMagicPendant, Id::kMarinersCharm};
        const uint16_t prices[] = {300, 500, 600, 800, 1000, 0};
        for (int i = 0; i < 6; ++i) {
            const Entry* e = find(ups[i]);
            assert(e && e->category == Category::kPassive && e->price == prices[i] && *e->source);
            assert(!owns(b, f, ups[i]) && (e->needs.empty() || !can_acquire(b, f, ups[i])));  // a new save: unowned, not offered
            for (const char* l = e->description; *l;) {  // the game's boxes: 40 characters a line
                const char* n = std::strchr(l, '\n');
                const size_t len = n ? size_t(n - l) : std::strlen(l);
                assert(len <= 40);
                l += len + (n ? 1 : 0);
            }
        }
        assert(find(Id::kMarinersCharm)->needs.empty());  // a quest reward: the quest decides
        bosses[kDragonRoostCavern] = true;
        assert(can_acquire(b, f, Id::kHerosScabbard) && !can_acquire(b, f, Id::kPegasusBoots));
        bosses[kForbiddenWoods] = true;
        assert(can_acquire(b, f, Id::kPegasusBoots) && !can_acquire(b, f, Id::kGoldenBoomerang));
        slots[5] = true;
        assert(!can_acquire(b, f, Id::kGoldenBoomerang));  // the Bomb Island merchant too
        assert(set_flag(b, Flag::kMerchant, kBombIslandMerchant) && can_acquire(b, f, Id::kGoldenBoomerang));
        bosses[kTowerOfTheGods] = true;
        assert(!can_acquire(b, f, Id::kSilverArrows));  // the Hero's Bow first
        slots[12] = true;
        assert(can_acquire(b, f, Id::kSilverArrows));
        bosses[kForsakenFortress] = true;
        assert(!can_acquire(b, f, Id::kMagicPendant));
        assert(set_flag(b, Flag::kMerchant, kMotherChildMerchant) && can_acquire(b, f, Id::kMagicPendant));
        // granted once; a second grant changes nothing and an effect is counted once
        Effects fx;
        fx.add(Id::kPegasusBoots, Mod::kMoveSpeed, {1.15f, 0});
        assert(grant(b, f, Id::kPegasusBoots) == Grant::kGranted && grant(b, f, Id::kPegasusBoots) == Grant::kAlreadyOwned);
        const size_t used = b.records() - b.free_records();
        assert(grant(b, f, Id::kPegasusBoots) == Grant::kAlreadyOwned && b.records() - b.free_records() == used);
        auto on = [&](Id id) { return active(b, f, Id::kNone, id); };
        assert(fx.total(Mod::kMoveSpeed, on).scale == 1.15f && !can_acquire(b, f, Id::kPegasusBoots));
        // the development revoke: back to unowned and neutral; the game's own gear can't be revoked
        assert(revoke(b, Id::kPegasusBoots) && !owns(b, f, Id::kPegasusBoots) && fx.total(Mod::kMoveSpeed, on).neutral());
        assert(!revoke(b, Id::kPegasusBoots));
        f.shields_had = 1;
        assert(!revoke(b, Id::kHerosShield) && owns(b, f, Id::kHerosShield));
    }

    // the remainder carried: exact totals, the first use rounded up, nothing compounds
    {
        Carry arrows;
        int total = 0, threes = 0;
        for (int i = 0; i < 100; ++i) { const int v = arrows.apply(2, 1.3f); assert(v == 2 || v == 3); total += v; threes += v == 3; }
        assert(total == 260 && threes == 60);
        Carry magic;
        assert(magic.apply(1, 0.75f) == 1);  // a 1-magic cost is charged the first time
        int spent = 1;
        for (int i = 1; i < 400; ++i) spent += magic.apply(1, 0.75f);
        assert(spent == 300);
        Carry light;
        int l = 0;
        for (int i = 0; i < 4; ++i) l += light.apply(2, 0.75f);  // the Light Arrow's 2
        assert(l == 6);
        Carry same;
        assert(same.apply(5, 1) == 5 && same.apply(0, 0.75f) == 0);
        // the registered effects: each upgrade's own, counted once
        Effects fx;
        for (const UpgradeEffect& u : kUpgradeEffects) fx.add(u.id, u.mod, u.value);
        auto all = [](Id) { return true; };
        assert(fx.total(Mod::kSpinCharge, all).scale == 0.70f && fx.total(Mod::kMoveSpeed, all).scale == 1.15f);
        assert(fx.total(Mod::kArrowDamage, all).scale == 1.30f && fx.total(Mod::kMagicCost, all).scale == 0.75f);
        assert(fx.total(Mod::kSalvageSpeed, all).scale == 2.0f && fx.total(Mod::kBoomerangDamage, all).add == 1);
        assert(fx.total(Mod::kMoveSpeed, [](Id) { return false; }).neutral());
    }

    // the shields and tunics (job 3): each effect counts only while its piece is worn; a switch takes it away
    {
        Area a;
        Book b = a.book();
        Facts f;
        f.shields_had = 3, f.shield_worn = kHerosShieldItem, f.heros_clothes = true;
        Effects fx;
        for (const UpgradeEffect& u : kGearEffects) fx.add(u.id, u.mod, u.value);
        for (const UpgradeEffect& u : kUpgradeEffects) fx.add(u.id, u.mod, u.value);
        auto on = [&](Id id) { return active(b, f, Id::kHerosTunic, id); };
        for (Mod m : {Mod::kBlockKnockback, Mod::kSwimSpeed, Mod::kSwordDamage, Mod::kIncomingDamage, Mod::kLootDuplication})
            assert(fx.total(m, on).neutral());  // only original gear: nothing changes
        for (Id id : {Id::kHylianShield, Id::kZoraTunic, Id::kRoyalTunic, Id::kDarkHerosTunic}) {
            assert(!owns(b, f, id) && grant(b, f, id) == Grant::kGranted);
            assert(std::strncmp(find(id)->icon, "equipment/", 10) == 0);
        }
        assert(fx.total(Mod::kBlockKnockback, on).neutral());  // owned is not worn
        assert(remember_worn(b, Id::kHylianShield) == Equip::kOk && shield_worn(b, f) == Id::kHylianShield);
        assert(fx.total(Mod::kBlockKnockback, on).scale == 0.60f && fx.total(Mod::kBlockRecovery, on).scale == 0.60f);
        f.shield_worn = kMirrorShieldItem;  // the Mirror Shield: no Hylian blocking, and the Hero's Shield still owned
        assert(fx.total(Mod::kBlockKnockback, on).neutral() && owns(b, f, Id::kHerosShield) && owns(b, f, Id::kHylianShield));
        assert(remember_worn(b, Id::kDarkHerosTunic) == Equip::kOk);
        assert(fx.total(Mod::kSwordDamage, on).scale == 1.5f && fx.total(Mod::kIncomingDamage, on).scale == 2.0f);
        assert(scale_damage(-1, fx.total(Mod::kIncomingDamage, on)) == -2 && scale_damage(4, fx.total(Mod::kIncomingDamage, on)) == 4);
        assert(remember_worn(b, Id::kZoraTunic) == Equip::kOk);  // a switch: the Dark Hero's effects gone at once
        assert(fx.total(Mod::kIncomingDamage, on).neutral() && fx.total(Mod::kSwordDamage, on).neutral());
        assert(fx.total(Mod::kSwimSpeed, on).scale == 1.20f && fx.total(Mod::kSwimEndurance, on).scale == 2.0f);
        assert(remember_worn(b, Id::kRoyalTunic) == Equip::kOk && fx.total(Mod::kLootDuplication, on).add == 0.5f);
        assert(remember_worn(b, Id::kHerosTunic) == Equip::kOk && tunic_worn(b, f, Id::kHerosTunic) == Id::kHerosTunic);
        assert(fx.total(Mod::kLootDuplication, on).neutral() && owns(b, f, Id::kRoyalTunic));
        // the sword bonus on whole damage: 1.5 over many hits, the first rounded up
        Carry sword;
        int total = 0;
        for (int i = 0; i < 100; ++i) total += sword.apply(1, 1.5f);
        assert(total == 150);
        // the future shop and auction data: who offers it and when
        {
            Area a2;
            Book b2 = a2.book();
            Facts g;
            bool bosses[7] = {};
            g.dungeon = [&](int n) { return n >= 1 && n <= 6 && bosses[n]; };
            assert(!can_acquire(b2, g, Id::kHylianShield));
            g.shields_had = 1;
            assert(can_acquire(b2, g, Id::kHylianShield));  // after the Hero's Shield
            assert(!can_acquire(b2, g, Id::kZoraTunic));
            g.pearls = 1 << kNayrusPearl;
            assert(!can_acquire(b2, g, Id::kZoraTunic));  // the Greatfish Isle merchant too
            assert(set_flag(b2, Flag::kMerchant, kGreatfishMerchant) && can_acquire(b2, g, Id::kZoraTunic));
            assert(!can_acquire(b2, g, Id::kRoyalTunic));
            bosses[kTowerOfTheGods] = true;
            assert(can_acquire(b2, g, Id::kRoyalTunic) && find(Id::kRoyalTunic)->price == 300);
            assert(find(Id::kDarkHerosTunic)->price == 0);  // a hidden chamber's chest, not sold
        }
        // the future shop and auction data
        assert(find(Id::kHylianShield)->price == 250 && find(Id::kZoraTunic)->price == 600);
        assert(std::string(find(Id::kHylianShield)->source) == "Zunari" && std::string(find(Id::kZoraTunic)->source) == "Zunari");
    }

    std::puts("equipment_test: ok");
    return 0;
}
