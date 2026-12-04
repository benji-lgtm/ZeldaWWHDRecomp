# Equipment (Windfall Overhaul, job 1)

One layer for Link's shields, tunics and passive upgrades that later jobs (merchants, auctions, potions, each
piece's own effect) build on. Code: `runtime/src/mods/equipment.h` (pure, tested by `runtime/tools/equipment_test.cpp`)
and `runtime/src/mods/equipment.cpp` (game thread). No menu page yet: `equipment::page()` has the data for one.

## The registry

| Category | Pieces (stable id) | Owned when |
|---|---|---|
| Shields | Hero's Shield (1), Hylian Shield (2), Mirror Shield (3) | the save's shield collection bits (1, 3); granted (2) |
| Tunics | Hero's Tunic (16), Pajamas (17), Goron Tunic = the Heat tunic's red tunic (18), Zora (19), Royal (20), Dark Hero's (21) | the hero's clothes event bit 0x2A80 (16, 17); the Heat tunic's item (18); granted (others) |
| Passives | Hero's Scabbard (32), Pegasus Boots (33), Golden Boomerang (34), Silver Arrows (35), Magic Pendant (36), Mariner's Charm (37) | granted |

Ids are saved: never renumber. Each entry has a slug, name, description, icon reference (`item:0xNN` a game item's
icon, `story:<mod>/<item>` a story item's picture, `equipment/<slug>.png` art still to make), the game item a shield
uses, a tunic colour for our tunics, and the conditions a shop or auction checks before offering it.

## Save

Story record kind 40 (`story_mail::kRecordEquipment`) in the story block (`story_store`), saved with the game's own
saves. Original gear is read from the save every time, never copied, so an old save shows exactly what it earned
and has no record until something new happens. Keys: `0x00NN` piece NN granted, `0x0100` the Hylian Shield worn,
`0x0101` our tunic worn, `0x02NN` merchant connection, `0x03NN` unique merchant purchase, `0x04NN` unique auction
reward, `0x05NN` potion recipe. Kinds 31..39 are left for other branches (Tingle's shop uses 31 on its branch).

## Using it (game thread)

```cpp
#include "equipment.h"
using namespace equipment;
grant(Id::kPegasusBoots, "Zunari");             // kGranted / kAlreadyOwned / kUnknown / kNoRoom; a notice, or the
                                                // Heat tunic's item-get scene for its tunic
equip(Id::kZoraTunic);                           // kOk / kNotOwned / kNotEquippable / kBusy (a scene) / kNoRoom
can_acquire(Id::kSilverArrows);                  // its conditions hold and Link doesn't have it
met({Condition::kQuest, story_notebook::quest_key("windfall", "ledger")});
set_flag(Flag::kAuctionReward, 2); flag(Flag::kMerchant, 1);
register_effect(Id::kPegasusBoots, Mod::kMoveSpeed, {1.3f, 0});   // at start-up
ModValue v = modifier(Mod::kMoveSpeed);                            // at the hook site: owned passives, worn shield/tunic
```

A new effect is a value in `Mod` plus one hook site that reads `modifier()`. The only site so far is incoming damage
(`daPy_lk_c::setDamagePoint`, installed with the story system): damage is scaled, healing never, and a hit of a
quarter heart or more still takes a quarter. All other values have no site yet and stay neutral.

## What switching does

- Tunics change at once: the Heat tunic's outfits through `heat_tunic::request_wear`, our tunics as Link's tunic
  colour (`link_appearance::set_tunic_override`, set after the Heat tunic's own each step). They have no models of
  their own.
- Shields change at once: Link always has both shield models (`daPy_lk_c::createHeap` makes the Hero's and the
  Mirror Shield's), and the game picks the one drawn each step from the carried-shield byte, which the Mirror
  Shield's light also reads. The Hylian Shield carries the Hero's Shield's byte (its blocking and poses are the
  Hero's Shield's) and is drawn with its own model when the player has one (below), else as the Hero's Shield.
- Refused during an event (a talk, cutscene, item-get) or with no Quest Log in play; allowed from the menu.

## The Hylian Shield's model

The model is the player's own, never in this repository: `equipment/hylian-shield.glb` in the Story Notebook's data
folder (`ModManager/Data/story-notebook/`), with its menu picture in `equipment/pictures/hylian-shield.png`. At
start-up the game turns the GLB into its model format with the item models' toon material (`actor_model.py`, cached
next to it by the GLB's hash) and the held models' resource hooks serve it (`story_item_models::declare_archive`).
In play it is loaded once worn and drawn in place of Link's shield model (`daPy_lk_c::entryDLSetLight` and
`entryHDPacket`) with that model's matrix; it is let go when a Quest Log loads.

`tools/story_mods/prepare_equipment_model.py` makes the GLB from a source model and its base-colour texture: the
texture flattened to a few clear colours (the cel look), one mesh, sized and turned to Link's shield frame. The values
that match the worn Hero's Shield, found in game (on his back and in his hand), a little larger than it:

```
prepare_equipment_model.py --source HylianShield.fbx --texture Shield_BaseColor.png --out hylian-shield.glb \
    --rotate 180,0,0 --height 0.55 --offset 0,0.10,-0.04
```

## Test aids

`WWHD_TEST_EQUIPMENT_GRANT=slug,...`, `WWHD_TEST_EQUIPMENT_EQUIP=slug,...` (once Link is in play, after `WWHD_TEST_EQUIPMENT_DELAY=<steps>`),
`WWHD_TEST_EQUIPMENT_DAMAGE=<scale>` (an incoming-damage effect on every shield),
`WWHD_TEST_EQUIPMENT_HIT=<quarters>` (calls the damage function on Link). The page's data is logged as `[equip] page:`.
