// SPDX-License-Identifier: MPL-2.0
// Equipment (Windfall Overhaul job 1): one registry of Link's shields, tunics and passive upgrades, what he owns
// apart from what he wears, one grant path, one equip path, the unlock checks shops and auctions share, and the
// gameplay modifiers gear gives. Later jobs (merchants, auctions, potions, each piece's own effect) build on it.
//
// What already exists is the truth, not copied:
//   - the Hero's Shield and the Mirror Shield: the save's shield collection bits and carried shield (dSv_player_c
//     +0xB5 / +0x0F, as gear_tab.cpp reads them);
//   - the Hero's Tunic and the Pajamas: the save's "has the hero's clothes" event bit (0x2A80, heat_tunic.cpp);
//   - the Goron Tunic is the built-in Heat tunic's red tunic (heat_tunic.h: its item, its outfit record, its burn).
// New gear (Hylian Shield, Zora/Royal/Dark Hero's Tunic, the six passives) is unowned until granted.
//
// What a save keeps (story_mail_book.h kRecordEquipment, in the story block: no record = the old save's state):
//   key 0x00NN  value 1: gear NN (Id) was granted (gear the save's own data already shows is never written)
//   key 0x0100  the shield worn when it is one the game can't tell apart (the Hylian Shield on the hero's model)
//   key 0x0101  the tunic worn when it is not one of the Heat tunic's outfits (Zora, Royal, Dark Hero's)
//   key 0x02NN / 0x03NN / 0x04NN / 0x05NN  value 1: merchant connection NN, unique merchant purchase NN, unique
//                                         auction reward NN, potion recipe NN (Flag)
// Pure part here (equipment_test); the game side in equipment.cpp.
#pragma once
#include <cmath>
#include <array>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

#include "story_mail_book.h"

namespace equipment {

enum class Category : uint8_t { kShield, kTunic, kPassive };

// Stable ids: saved as record keys, never renumber or reuse.
enum class Id : uint8_t {
    kNone = 0,
    kHerosShield = 1, kHylianShield = 2, kMirrorShield = 3,
    kHerosTunic = 16, kPajamas = 17, kGoronTunic = 18, kZoraTunic = 19, kRoyalTunic = 20, kDarkHerosTunic = 21,
    kHerosScabbard = 32, kPegasusBoots = 33, kGoldenBoomerang = 34, kSilverArrows = 35, kMagicPendant = 36,
    kMarinersCharm = 37,
};

// The gameplay values gear can change. Each is a scale (x, neutral 1) and an add (+, neutral 0); the site that
// applies it (a hook) decides what the numbers mean. Only kIncomingDamage has a site yet (equipment.cpp).
enum class Mod : uint8_t {
    kMoveSpeed, kSwimSpeed, kSwimEndurance, kSwordDamage, kIncomingDamage, kBlockKnockback, kBlockRecovery,
    kSpinCharge, kBoomerangDamage, kArrowDamage, kMagicCost, kLootDuplication /* add: the chance 0..1 */,
    kSalvageSpeed, kSalvageVisibility /* add > 0: salvage spots shown */, kCount
};
inline const char* mod_name(Mod m) {
    static const char* const kNames[] = {"Movement speed", "Swim speed", "Swim endurance", "Sword damage",
                                         "Damage taken", "Block knockback", "Block recovery time", "Spin charge time",
                                         "Boomerang damage", "Arrow damage", "Magic use", "Loot duplication",
                                         "Salvage speed", "Salvage visibility"};
    return size_t(m) < size_t(Mod::kCount) ? kNames[size_t(m)] : "";
}
struct ModValue {
    float scale = 1, add = 0;
    bool neutral() const { return scale == 1 && add == 0; }
    ModValue& operator+=(const ModValue& o) { return scale *= o.scale, add += o.add, *this; }
};
inline std::string describe(Mod m, const ModValue& v) {
    char s[96];
    if (v.add != 0 && v.scale == 1) std::snprintf(s, sizeof s, "%s %+g", mod_name(m), double(v.add));
    else if (v.add == 0) std::snprintf(s, sizeof s, "%s x%g", mod_name(m), double(v.scale));
    else std::snprintf(s, sizeof s, "%s x%g %+g", mod_name(m), double(v.scale), double(v.add));
    return s;
}

// ---- unlock conditions (shared by grants, shops and auctions) ----
// kEvent: a game event bit (0xHHLL: save byte 0x624 + HH, mask LL); kGameSlot: the inventory slot `value` is not
// empty (dSv_player_item_c, cheats.cpp's numbering: 5 boomerang, 12 bow); kOwns: owns gear `value`; kNotOwned: does
// not own it (unique gear not yet had); kMerchant: merchant connection `value`; kQuest: notebook quest key `value`
// (story_notebook_list.h quest_key) is done; kDungeon: dungeon `value`'s boss is beaten (Dungeon below); kPearl: the
// pearl `value` is had (Pearl below).
struct Condition {
    enum Kind : uint8_t { kEvent, kGameSlot, kOwns, kNotOwned, kMerchant, kQuest, kDungeon, kPearl } kind;
    uint16_t value;
};

// what the game's own save says, read by equipment.cpp (zero: a fresh file or no file)
// the game's dungeons, numbered as game_progress.h counts them (stage table entries 2..7); the Forsaken Fortress's boss
// is the Helmaroc King
enum Dungeon : uint16_t { kForsakenFortress = 1, kDragonRoostCavern, kForbiddenWoods, kTowerOfTheGods, kEarthTemple, kWindTemple };
// merchant connections (Flag::kMerchant numbers; set by the merchant jobs)
enum Merchant : uint8_t { kBombIslandMerchant = 1, kMotherChildMerchant = 2, kGreatfishMerchant = 3 };
// the pearls, as the save's pearl bits (dSv_player_collect_c +0xBF) number them
enum Pearl : uint16_t { kNayrusPearl = 0, kDinsPearl = 1, kFaroresPearl = 2 };

struct Facts {
    uint8_t shields_had = 0;    // collection bits: 1 Hero's Shield, 2 Mirror Shield
    uint8_t shield_worn = 0xFF;  // carried shield item: 0x3B Hero's, 0x3C Mirror, 0xFF none
    bool heros_clothes = false;  // event 0x2A80
    bool goron_tunic = false;    // the Heat tunic's red tunic item
    uint8_t pearls = 0;          // the pearl bits (kPearl)
    std::function<bool(uint16_t)> event;  // a game event bit (kEvent)
    std::function<bool(int)> slot;        // an inventory slot holds an item (kGameSlot)
    std::function<bool(int)> dungeon;     // a dungeon's boss is beaten (kDungeon)
};
inline constexpr uint8_t kHerosShieldItem = 0x3B, kMirrorShieldItem = 0x3C;

struct Entry {
    Id id;
    Category category;
    const char* slug;  // stable text id (scripts, pictures)
    const char* name;
    const char* description;  // 40 characters a line at most (the game's boxes)
    const char* icon;   // "item:0xNN" a game item's icon, "story:<mod>/<item>" a story item's, "equipment/<slug>.png" ours
    bool original;      // the game (or the Heat tunic) already has it: ownership read from the save
    uint8_t game_item;  // shields: the game's item (and model) worn for it
    uint32_t tint;      // tunics not in the Heat tunic: Link's tunic colour (link_appearance), 0 the game's own
    std::vector<Condition> needs;  // to be offered (shops, auctions); grants from story events don't check them
    uint16_t price = 0;            // rupees, where a shop sells it (0: not sold)
    const char* source = "";       // who offers it (for the shop and quest jobs)
};

inline const std::vector<Entry>& registry() {
    using C = Condition;
    static const std::vector<Entry> kAll = {
        {Id::kHerosShield, Category::kShield, "heros-shield", "Hero's Shield", "Link's family shield.", "item:0x3B", true, kHerosShieldItem, 0, {}},
        {Id::kHylianShield, Category::kShield, "hylian-shield", "Hylian Shield", "A sturdy shield bearing the crest of\nHyrule. It lets you recover more quickly\nafter blocking enemy attacks.",
         "equipment/hylian-shield.png", false, kHerosShieldItem, 0, {C{C::kOwns, uint16_t(Id::kHerosShield)}}, 250, "Zunari"},
        {Id::kMirrorShield, Category::kShield, "mirror-shield", "Mirror Shield", "It throws light back where it came\nfrom.",
         "item:0x3C", true, kMirrorShieldItem, 0, {}},
        {Id::kHerosTunic, Category::kTunic, "heros-tunic", "Hero's Tunic", "The green clothes of the hero of legend.",
         "story:heat-tunic/heros-clothes", true, 0, 0, {}},
        {Id::kPajamas, Category::kTunic, "pajamas", "Pajamas", "Link's comfy clothes from Outset Island.",
         "story:heat-tunic/pajamas", true, 0, 0, {}},
        {Id::kGoronTunic, Category::kTunic, "goron-tunic", "Heat Tunic", "A red tunic woven by the Rito. It keeps\nthe volcano's heat off Link.",
         "story:heat-tunic/heat-tunic", true, 0, 0, {}},
        {Id::kZoraTunic, Category::kTunic, "zora-tunic", "Zora Tunic", "A mysterious blue garment that allows\nyou to swim faster and remain in the\nwater longer.",
         "equipment/zora-tunic.png", false, 0, 0x2E5FD0, {C{C::kPearl, kNayrusPearl}, C{C::kMerchant, kGreatfishMerchant}},
         600, "Zunari"},
        {Id::kRoyalTunic, Category::kTunic, "royal-tunic", "Royal Tunic", "A golden garment said to bring good\nfortune to its wearer. Enemies and\nobjects may yield additional spoils.",
         "equipment/royal-tunic.png", false, 0, 0xE8B828, {C{C::kDungeon, kTowerOfTheGods}}, 300, "the Auction House (starting bid)"},
        {Id::kDarkHerosTunic, Category::kTunic, "dark-heros-tunic", "Dark Hero's Tunic", "A shadowy garment that grants great\noffensive power at a terrible cost. Your\nsword strikes harder, but so do your\nenemies.",
         "equipment/dark-heros-tunic.png", false, 0, 0x2A2A30, {C{C::kOwns, uint16_t(Id::kHerosTunic)}}},
        // the permanent upgrades (job 2): always on once owned, no slot
        {Id::kHerosScabbard, Category::kPassive, "heros-scabbard", "Hero's Scabbard",
         "A finely crafted scabbard that lets you\ncharge your Spin Attack more quickly.", "equipment/heros-scabbard.png",
         false, 0, 0, {C{C::kDungeon, kDragonRoostCavern}}, 300, "Zunari"},
        {Id::kPegasusBoots, Category::kPassive, "pegasus-boots", "Pegasus Boots",
         "These legendary boots allow you to run\nfaster across the land.", "equipment/pegasus-boots.png",
         false, 0, 0, {C{C::kDungeon, kForbiddenWoods}}, 500, "Zunari"},
        {Id::kGoldenBoomerang, Category::kPassive, "golden-boomerang", "Golden Boomerang",
         "This golden Boomerang damages enemies\nas well as stunning them.", "equipment/golden-boomerang.png",
         false, 0, 0, {C{C::kGameSlot, 5}, C{C::kDungeon, kForbiddenWoods}, C{C::kMerchant, kBombIslandMerchant}}, 600, "Zunari"},
        {Id::kSilverArrows, Category::kPassive, "silver-arrows", "Silver Arrows",
         "These specially crafted arrows deal\ngreater damage to enemies.", "equipment/silver-arrows.png",
         false, 0, 0, {C{C::kGameSlot, 12}, C{C::kDungeon, kTowerOfTheGods}}, 800, "Zunari"},
        {Id::kMagicPendant, Category::kPassive, "magic-pendant", "Magic Pendant",
         "The power of this mysterious pendant\nreduces the magic you consume.", "equipment/magic-pendant.png",
         false, 0, 0, {C{C::kDungeon, kForsakenFortress}, C{C::kMerchant, kMotherChildMerchant}}, 1000, "Zunari"},
        {Id::kMarinersCharm, Category::kPassive, "mariners-charm", "Mariner's Charm",
         "This sailor's charm helps you locate\nand recover sunken treasure.", "equipment/mariners-charm.png",
         false, 0, 0, {}, 0, "the Greatfish Isle traveling merchant's quest"},
    };
    return kAll;
}
inline const Entry* find(Id id) {
    for (const Entry& e : registry())
        if (e.id == id) return &e;
    return nullptr;
}
inline const Entry* find(const std::string& slug) {
    for (const Entry& e : registry())
        if (slug == e.slug) return &e;
    return nullptr;
}

// ---- ownership ----
inline constexpr uint8_t kKind = story_mail::kRecordEquipment;
inline constexpr uint16_t kKeyShield = 0x100, kKeyTunic = 0x101;
inline bool granted(const story_mail::Book& b, Id id) { return b.get(kKind, uint16_t(id)) != 0; }
// what the save's own data shows (never granted from the record)
inline bool derived(const Facts& f, Id id) {
    switch (id) {
        case Id::kHerosShield: return f.shields_had & 1;
        case Id::kMirrorShield: return f.shields_had & 2;
        case Id::kHerosTunic: case Id::kPajamas: return f.heros_clothes;
        case Id::kGoronTunic: return f.goron_tunic;
        default: return false;
    }
}
inline bool owns(const story_mail::Book& b, const Facts& f, Id id) { return find(id) && (derived(f, id) || granted(b, id)); }

// ---- unlock conditions ----
enum class Flag : uint8_t { kMerchant = 2, kMerchantPurchase = 3, kAuctionReward = 4, kPotionRecipe = 5 };
inline bool flag(const story_mail::Book& b, Flag k, uint8_t n) { return b.get(kKind, uint16_t(uint16_t(k) << 8 | n)) != 0; }
// idempotent: false when the save's record is not ours or full (already set: true)
inline bool set_flag(story_mail::Book& b, Flag k, uint8_t n) {
    return flag(b, k, n) || b.set(kKind, uint16_t(uint16_t(k) << 8 | n), 1);
}
inline bool met(const Condition& c, const story_mail::Book& b, const Facts& f) {
    switch (c.kind) {
        case Condition::kEvent: return f.event && f.event(c.value);
        case Condition::kGameSlot: return f.slot && f.slot(c.value);
        case Condition::kOwns: return owns(b, f, Id(c.value));
        case Condition::kNotOwned: return !owns(b, f, Id(c.value));
        case Condition::kMerchant: return flag(b, Flag::kMerchant, uint8_t(c.value));
        case Condition::kQuest: return b.get(story_mail::kRecordQuest, c.value) == 255;
        case Condition::kDungeon: return f.dungeon && f.dungeon(c.value);
        case Condition::kPearl: return c.value < 8 && (f.pearls >> c.value & 1);
    }
    return false;
}
inline bool met(const std::vector<Condition>& all, const story_mail::Book& b, const Facts& f) {
    for (const Condition& c : all)
        if (!met(c, b, f)) return false;
    return true;
}
// a shop or auction may offer it: its requirements hold and Link doesn't have it yet (all gear is unique)
inline bool can_acquire(const story_mail::Book& b, const Facts& f, Id id) {
    const Entry* e = find(id);
    return e && !owns(b, f, id) && met(e->needs, b, f);
}

// ---- the grant path (merchants, auctions, chests, NPCs, quests, story events) ----
enum class Grant : uint8_t { kGranted, kAlreadyOwned, kUnknown, kNoRoom };
inline const char* grant_name(Grant g) {
    static const char* const k[] = {"granted", "already owned", "unknown gear", "no room in the save's record"};
    return k[size_t(g)];
}
// The record part: idempotent, unique gear never twice. Original gear the game's data must show (the shields, the
// Heat tunic's tunic) is given by equipment.cpp through the game before this is asked.
inline Grant grant(story_mail::Book& b, const Facts& f, Id id) {
    if (!find(id)) return Grant::kUnknown;
    if (owns(b, f, id)) return Grant::kAlreadyOwned;
    return b.set(kKind, uint16_t(id), 1) ? Grant::kGranted : Grant::kNoRoom;
}
// development only (test aids): a granted piece taken back (the game's own gear can't be); true when it was granted
inline bool revoke(story_mail::Book& b, Id id) { return granted(b, id) && b.erase(kKind, uint16_t(id)); }

// ---- what is worn ----
// the shield: the game's carried shield, the record telling the Hylian Shield from the Hero's (same model)
inline Id shield_worn(const story_mail::Book& b, const Facts& f) {
    if (f.shield_worn == kMirrorShieldItem) return Id::kMirrorShield;
    if (f.shield_worn != kHerosShieldItem) return Id::kNone;
    return b.get(kKind, kKeyShield) == uint8_t(Id::kHylianShield) && owns(b, f, Id::kHylianShield) ? Id::kHylianShield
                                                                                                     : Id::kHerosShield;
}
// the tunic: the record's (a tunic of ours, still owned), otherwise `outfit`, the Heat tunic's (or the game's)
inline Id tunic_worn(const story_mail::Book& b, const Facts& f, Id outfit) {
    const Id r = Id(b.get(kKind, kKeyTunic));
    if (r != Id::kNone && owns(b, f, r)) return r;
    return outfit;
}
enum class Equip : uint8_t { kOk, kNotOwned, kNotEquippable, kBusy, kNoRoom };
inline const char* equip_name(Equip e) {
    static const char* const k[] = {"ok", "not owned", "not a shield or tunic", "not now (a scene or action is running)",
                                    "no room in the save's record"};
    return k[size_t(e)];
}
inline Equip can_equip(const story_mail::Book& b, const Facts& f, Id id, bool busy) {
    const Entry* e = find(id);
    if (!e || e->category == Category::kPassive) return Equip::kNotEquippable;
    if (!owns(b, f, id)) return Equip::kNotOwned;
    return busy ? Equip::kBusy : Equip::kOk;
}
// The record part of wearing `id` (can_equip said kOk): the Hylian Shield and our own tunics are kept in the
// record; the others are the game's or the Heat tunic's, so the record is cleared for them.
inline Equip remember_worn(story_mail::Book& b, Id id) {
    const Entry* e = find(id);
    if (!e || e->category == Category::kPassive) return Equip::kNotEquippable;
    const uint16_t key = e->category == Category::kShield ? kKeyShield : kKeyTunic;
    const bool ours = id == Id::kHylianShield || (e->category == Category::kTunic && !e->original);
    if (ours) return b.set(kKind, key, uint8_t(id)) ? Equip::kOk : Equip::kNoRoom;
    if (!b.usable()) return Equip::kNoRoom;
    b.erase(kKind, key);
    return Equip::kOk;
}

// ---- modifiers ----
// Effects later jobs give a piece (register at start-up): only the shield and tunic worn and the passives owned count.
class Effects {
public:
    void add(Id id, Mod m, ModValue v) { list_.push_back({id, m, v}); }
    void clear() { list_.clear(); }
    std::vector<std::pair<Mod, ModValue>> of(Id id) const {
        std::vector<std::pair<Mod, ModValue>> out;
        for (const Item& i : list_)
            if (i.id == id) out.push_back({i.mod, i.value});
        return out;
    }
    template <class Active> ModValue total(Mod m, Active active) const {
        ModValue v;
        for (const Item& i : list_)
            if (i.mod == m && active(i.id)) v += i.value;
        return v;
    }
private:
    struct Item { Id id; Mod mod; ModValue value; };
    std::vector<Item> list_;
};
inline bool active(const story_mail::Book& b, const Facts& f, Id outfit, Id id) {
    const Entry* e = find(id);
    if (!e || !owns(b, f, id)) return false;
    if (e->category == Category::kPassive) return true;
    return id == (e->category == Category::kShield ? shield_worn(b, f) : tunic_worn(b, f, outfit));
}

// ---- the equipment page's data (no page yet) ----
struct PageEntry {
    const Entry* entry;
    bool owned, worn;
    std::vector<std::string> effects;  // describe() of each registered effect
};
inline std::vector<PageEntry> page(const story_mail::Book& b, const Facts& f, Id outfit, const Effects& fx) {
    std::vector<PageEntry> out;
    for (const Entry& e : registry()) {
        PageEntry p{&e, owns(b, f, e.id), false, {}};
        p.worn = e.category != Category::kPassive && p.owned && active(b, f, outfit, e.id);
        for (const auto& [m, v] : fx.of(e.id)) p.effects.push_back(describe(m, v));
        out.push_back(std::move(p));
    }
    return out;
}

// the incoming-damage site (daPy_lk_c::setDamagePoint's amount, negative = damage): only damage is scaled, never
// healing; a hit of a quarter heart or more still takes at least a quarter (scale: x, add: + quarters of damage)
inline float scale_damage(float amount, const ModValue& v) {
    if (amount >= 0 || v.neutral()) return amount;
    const float d = -amount, out = d * v.scale + v.add, floor = d < 1.0f ? d : 1.0f;
    return -(out > floor ? out : floor);
}

}  // namespace equipment

namespace equipment {
// ---- the permanent upgrades' effects (job 2): registered once at start-up (install), so a grant, a load or a
// second install can't add them twice; each hook site reads modifier() from the game's own base value each time ----
struct UpgradeEffect { Id id; Mod mod; ModValue value; };
inline constexpr float kSalvageLightScale = 1.6f;  // the Mariner's Charm: salvage light columns this much larger
inline const UpgradeEffect kUpgradeEffects[] = {
    {Id::kHerosScabbard, Mod::kSpinCharge, {0.70f, 0}},        // the standard spin attack's charge (the sword raise)
    {Id::kPegasusBoots, Mod::kMoveSpeed, {1.15f, 0}},          // ordinary running on the ground
    {Id::kGoldenBoomerang, Mod::kBoomerangDamage, {1, 1}},     // on: a basic Hero's Sword strike per enemy per throw
    {Id::kSilverArrows, Mod::kArrowDamage, {1.30f, 0}},        // regular arrows only
    {Id::kMagicPendant, Mod::kMagicCost, {0.75f, 0}},          // magic spent
    {Id::kMarinersCharm, Mod::kSalvageSpeed, {2.0f, 0}},       // the salvage pull-up
    {Id::kMarinersCharm, Mod::kSalvageVisibility, {1, 1}},     // the salvage lights
};

// ---- the worn shield's and tunic's effects (job 3): registered with the upgrades; active only while worn ----
inline const UpgradeEffect kGearEffects[] = {
    {Id::kHylianShield, Mod::kBlockKnockback, {0.60f, 0}},   // the slide back after a blocked hit
    {Id::kHylianShield, Mod::kBlockRecovery, {0.60f, 0}},    // the time before Link can act again after it
    {Id::kZoraTunic, Mod::kSwimSpeed, {1.20f, 0}},           // ordinary swimming (procSwimMove), on top of other mods
    {Id::kZoraTunic, Mod::kSwimEndurance, {2.0f, 0}},        // the air meter drains half as fast
    {Id::kRoyalTunic, Mod::kLootDuplication, {1, 0.5f}},     // an ordinary drop: one more copy, half the time
    {Id::kDarkHerosTunic, Mod::kSwordDamage, {1.5f, 0}},     // Link's sword hits
    {Id::kDarkHerosTunic, Mod::kIncomingDamage, {2.0f, 0}},  // every hit Link takes (setDamagePoint)
};

// whole-number game values scaled by a fraction: rounded up, the difference carried to the next use, so over many
// uses the total is exactly value x scale (2 x 1.3: 3, 3, 2, 3, 2 ... 2.6 a shot; a cost of 1 x 0.75: 1, 1, 1, 0).
struct Carry {
    double carry = 0;
    int apply(int value, float scale) {
        if (scale == 1 || value == 0) return value;
        const double exact = double(value) * scale + carry;
        const double whole = std::ceil(exact - 1e-9);  // the first use rounds up: a cost is never free at once
        carry = exact - whole;
        return int(whole);
    }
};
}  // namespace equipment

struct Cpu;
namespace equipment {
// ---- the game side (equipment.cpp, game thread) ----
// guest_mods.cpp, once the story system runs: the incoming-damage site (daPy_lk_c::setDamagePoint)
void install(void (*original)(Cpu*, uint32_t), void (*replace)(uint32_t addr, void (*fn)(Cpu*)));
// guest_mods.cpp at start-up, before install: the Hylian Shield's own model, a prepared archive the held models'
// resource hooks serve (story_item_models::declare_archive). Without one it is drawn as the Hero's Shield.
void set_shield_model(const std::string& archive);
// story_store's progress-loaded callback (a Quest Log loaded): the shield model is let go and loaded again
void progress_loaded();
// Link's move factor from gear this step (mods/link_move_hooks.cpp): the Pegasus Boots' when running, the Zora Tunic's
// when swimming (procSwimMove), otherwise 1
float run_bonus(uint32_t link);
// interp.cpp, once per full logic step after the Heat tunic's service
void service(Cpu* c);
// false without a save in play or its story record
bool ready();
bool owns(Id id);
Id worn(Category c);
// `source` for the log ("Zunari", "auction", ...); `present`: the item-get scene where the gear has one (the Heat
// tunic's tunic), otherwise a notice
Grant grant(Id id, const char* source, bool present = true);
// shields and tunics, at once (from the menu too); refused during a scene
Equip equip(Id id);
bool met(const Condition& c);
bool can_acquire(Id id);
bool flag(Flag k, uint8_t n);
bool set_flag(Flag k, uint8_t n);
// later jobs, at start-up: what a piece does; the hook sites ask modifier()
void register_effect(Id id, Mod m, ModValue v);
ModValue modifier(Mod m);
std::vector<PageEntry> page();
}  // namespace equipment
