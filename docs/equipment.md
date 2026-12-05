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
icon, `story:<mod>/<item>` a story item's picture, `equipment/<slug>.png` our own drawing in `runtime/assets/equipment/`, made by `tools/equipment_icons.py`; no page
shows the six upgrade pictures yet: the equipment page is a later job), the game item a shield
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

## The permanent upgrades (job 2)

Always on once owned (no slot, nothing to equip); their values are `kUpgradeEffects` in `equipment.h`, registered
once at start-up, and each hook reads `modifier()` from the game's own value every time, so nothing compounds.

| Upgrade | Effect | Where | In game |
|---|---|---|---|
| Hero's Scabbard | standard spin attack charge (the sword raise, proc 0x58) at 70%: its clip rate / 0.7 | `daPy_lk_c::setSingleMoveAnime` 023E0A04, called from procCutTurnCharge_init | checked: 10 -> 7 steps; the swing before it unchanged (11 steps); the Hurricane Spin's 47-step counter and magic untouched |
| Pegasus Boots | ordinary running x1.15, the run clip x1.15 (no skating) | the movement mods' `posMoveFromFootPos` site and `setFrameCtrl` hook (`link_move_hooks.cpp`, `mods.cpp`) | checked: 229.3 -> 264.5 units per 16 steps (+15.3%); the game's speed value stays 17 |
| Golden Boomerang | the stun as before, plus one basic Hero's Sword strike's damage (the sword's own attack type and power, so no Master Sword scaling) through the enemies' common damage, once per enemy per throw; bosses (Helmaroc King, Gohma, Kalle Demos, Gohdan, Jalhalla, Molgera, Puppet Ganon, Ganondorf) untouched | `dCcD_GObjInf::ChkTgHit` 025162A4 / `GetTgHitObj` 02516300 (where an enemy reads the boomerang's hit) call `cc_at_check` 025192A8; `daBoomerang_c::procWait` 020CF4CC starts a new throw | checked: Bokoblin 5 -> 3 -> 1 -> -1 over three throws (a sword strike also takes 2), then one sword hit finished it; a ChuChu at 0 died on its own and dropped its rupee. An enemy whose own code doesn't check its health after a stun stays stunned at 0 or below and the next hit of anything finishes it |
| Silver Arrows | a regular arrow's attack power (2) x1.3, the remainder carried from arrow to arrow (3, 3, 2, 3, 2: 2.6 on average); fire, ice, light and enemies' arrows untouched | `daArrow_c::setDrawShapeMaterial` 020526A8 | checked: attack power 3, 2, 3, 2, 3 over five arrows; a Bokoblin went 5 -> 2 from a power-3 hit (plain arrows: 5 -> 3), three runs. Fire, ice and light arrows unchanged by reading the code only |
| Magic Pendant | magic spent x0.75, the remainder carried (a cost of 1: 1, 1, 1, 0); refills untouched; all users (Deku Leaf, magic arrows, Hurricane Spin) pass the same pending counter | the gauge that applies it, 0259B698 | checked: 8 magic spent -> 6 |
| Mariner's Charm | the salvage pull (procCraneUp's rope, 1 a step) at 2 a step; the salvage light columns the game already shows drawn 1.6x larger | `daShip_c::incRopeCnt` 02476204 (only from procCraneUp), `daSalvage_c::set_mtx` 02466928 | checked: the treasure pull (forced with `WWHD_TEST_EQUIPMENT_CRANE_UP`) reeled the rope 60 -> 20 in 20 steps instead of 40. The larger light columns are not checked (no charted salvage point in the test saves) |

Looks: owning the Golden Boomerang or the Silver Arrows points that texture of Link.bfres (`Boomerang`, `arrowS3TC`)
at a recoloured copy made in host memory (`looks_service`): BC endpoints only, gold through a grey base (every colour takes
gold's hue), silver from the texture's own commonest colour (every colour fades towards silver). Revoked, the game's own
bytes come back. Logged as `[equip] <texture>'s look made (..., its commonest colour A -> B)`: checked gold (EEEE4A ->
EEBA10, seen in game) and silver (the arrow's tan CDB294 -> C5CED5; the arrow is too thin on screen to see the change).

Save: checked with a real game save. Boots and Pendant granted, Link killed (`WWHD_TEST_EQUIPMENT_HIT`), the Game Over
save taken: the story block was written with the save, and a new run from that save had both owned and nothing else.
All six together: running x1.15 (313 vs 272 units per 16 steps), the same as the boots alone.

Shop data for the later jobs: each entry's `price`, `source` and `needs` (`Condition::kDungeon` reads a dungeon's
boss bit; `kMerchant` the merchant connections `kBombIslandMerchant`, `kMotherChildMerchant`). Grant with
`equipment::grant(Id::kPegasusBoots, "Zunari")` after the purchase.

## Test aids

`WWHD_TEST_EQUIPMENT_GRANT=slug,...`, `WWHD_TEST_EQUIPMENT_EQUIP=slug,...` (once Link is in play, after `WWHD_TEST_EQUIPMENT_DELAY=<steps>`),
`WWHD_TEST_EQUIPMENT_DAMAGE=<scale>` (an incoming-damage effect on every shield),
`WWHD_TEST_EQUIPMENT_HIT=<quarters>` (calls the damage function on Link), `WWHD_TEST_EQUIPMENT_REVOKE=slug,...` (takes
a granted piece back), `WWHD_TEST_EQUIPMENT_SPEND=<n>` (1 magic a step through the game's pending counter),
`WWHD_TEST_EQUIPMENT_TRACE=<n>` (Link every n steps: procedure, position, run speed, magic; Golden Boomerang hits),
`WWHD_TEST_EQUIPMENT_SPAWN=<process>:<params>,...` (hex; enemies in front of Link, their health logged as it changes;
use the variants' parameters from `story_enemy_variants.h`, e.g. `BD:FFFFFF04` a Bokoblin, `CE:FF000000` a green ChuChu).
`WWHD_TEST_EQUIPMENT_X_ITEM=<slot>` (the item in save slot <slot>, e.g. 12 the bow, on all three item buttons,
arrows refilled to 10), `WWHD_TEST_EQUIPMENT_CRANE_UP=1` (starts the treasure pull once the salvage rope is 60 long).
In a test run the boomerang is the L key with the jump mod's default mapping: one press aims, a second throws. The page's data is logged as `[equip] page:`.
