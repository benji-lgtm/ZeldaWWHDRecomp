# Travel and Tingle overhaul

Four built-in mods under **Mods > Gameplay**, each with its own switch. With a mod off, the game runs its
original code. They add no items: they use the game's own items, messages and save flags, and keep their
own purchases in the save file's story record (`story_mail::kRecordTingleShop`, in `cking.sav`, per slot).

| Mod | Switch at startup |
|---|---|
| Swift Sail from Tetra's pirates | `WWHD_MOD_SWIFT_SAIL_GIFT=1` |
| Free Triforce Chart deciphering | `WWHD_MOD_FREE_DECIPHER=1` |
| Tingle's shop at Tingle Tower | `WWHD_MOD_TINGLE_SHOP=1` |
| Tingle's Compass | `WWHD_MOD_TINGLE_COMPASS=1` |

Every price, factor and timing is in one header,
[`runtime/src/mods/travel_tingle_config.h`](../runtime/src/mods/travel_tingle_config.h). The rules
without game memory (purchases, the shop's talk, magic scaling, the ping's timing, the save record) are in
[`travel_tingle_rules.h`](../runtime/src/mods/travel_tingle_rules.h) and unit-tested by
`travel_tingle_test`. The hooks are in [`travel_tingle.cpp`](../runtime/src/mods/travel_tingle.cpp) and
listed in [`tools/recomp/hooks_travel.txt`](../tools/recomp/hooks_travel.txt); a build needs code
re-translated with `--mod-hooks`.

## Swift Sail from Tetra's pirates

At the second Forsaken Fortress, when the tower reloads after the crew's rescue scene (stage M2tower, event
0x2D01: Tetra's pirates take the captive girls away), Gonzo is standing a few steps in front of Link. He
speaks to Link in the game's own talk, with his talk camera and animations: Tetra had the crew take the
girls back to the ship, and before she ran off she told him to give the kid a real sail. Then Link gets the
Swift Sail (item 0x77) with the game's own item-get scene and text. Gonzo stays where he stands;
talked to again, he says one line. Gonzo is the game's own pirate (from the player's `P1` archive), made by
the mod with parameters that change no save flag, so this needs no code-mod support.

The scene plays only right after the rescue scene. A save file loaded later in the fortress, or already past
it (event 0x3910), without the sail gets it the next time Link rides the boat. The Windfall auction no
longer offers the Swift Sail: its lot is Tingle's Compass (see below). `WWHD_TEST_CREW_GIFT=1` (a test aid)
lets any visit of the tower after the rescue count, for test saves.

## Free Triforce Chart deciphering

Boarding the boat with an undeciphered Triforce Chart, the King of Red Lions says one line and translates
every chart Link owns. It sets exactly what Tingle's deciphering sets (`onDecode` on the chart's bit), so
the chart screen, the salvage light and the shard's chest behave as after a visit to Tingle; no Rupees are
paid. The IN-credible Chart is unchanged.

## Tingle's shop at Tingle Tower

Talking to Tingle at Tingle Tower when there is nothing to decipher opens his shop, in the game's own
message boxes with choices:

1. **Cannon upgrades / Magic & Compass / Nothing**
2. Cannon: the next tier (Quick-Load, then Heavy Shells). Magic & Compass: **Magic efficiency / Tingle's
   Compass / Back**.
3. **Buy / No thanks**, then his thanks, "not enough Rupees" or "you already have that one".

| Upgrade | Price | Effect |
|---|---|---|
| Quick-Load Cannon | 800 | Reload wait ×0.5; shots ×1.3 faster (so they fly further) |
| Heavy Shells (after Quick-Load) | 2000 | Cannonball blast radius ×2; gunboats take one more hit; Big Octo's eyes take cannon damage (2) |
| Magic efficiency | 1500 | Magic spending halved: arrows (fire, ice, light), the Deku Leaf's gust and glide |
| Tingle's Compass | 2500 | See below |

The Rupees are taken through the game's own counter. Upgrades are kept per save file when the game saves; a
purchase not saved is lost with the Rupees on returning to the title screen. The Magic Armor in HD drains
Rupees, not magic, so Magic efficiency does not change it.

## Tingle's Compass

With the Compass owned, a pink ring flashes at the top of the screen while a Piece of Heart is within 3000
units: slow at the edge, fast when close (OoT3D's Skulltula sound, as a light). The game decides what
counts, from live actors: a free-standing Piece of Heart (a collected one is never created) or a closed chest
holding one (its opened bit in the stage's chest flags). `kCompassTreasureTier` also pings every closed
chest. Not covered yet: pots, salvage points and chests that keep their flag in another stage's record.

The Compass is sold by Tingle and is also the Windfall auction's former Swift Sail lot, at a lower starting
bid (`kAuctionCompassStartBid`, 500). Whichever comes first removes the other: the lot is marked taken and
Tingle answers "you already have that one".

## Open points

- Gonzo's spot is for Link's spawn after the rescue (M2tower StartCode 20); his talk animations come from
  his own message numbers' attributes. Checked in game with a test save (`WWHD_TEST_CREW_GIFT=1`), not yet
  right after the real rescue scene.
- Between Gonzo's last line and the item-get the game's camera comes back for about a second, while his talk
  event closes. Ending that event early (`dComIfGp_event_reset`) made the item-get lose its text, so the mod
  waits.
- Boat and sail skins are on hold.
- Not yet checked in game; the actor layouts for the Compass come from reading the code (USA).
