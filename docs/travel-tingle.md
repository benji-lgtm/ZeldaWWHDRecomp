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

After the second Forsaken Fortress (event 0x3910, the Ganondorf scene), the first time Link rides the King
of Red Lions without the Swift Sail, the King of Red Lions says that Tetra had her crew's finest sail
stowed aboard for him, and Link gets the Swift Sail (item 0x77) with the game's own item-get scene and
text. It waits for a free moment, as the game's own boat lines do (Link riding, no event, no forced line).
The Windfall auction no longer offers the Swift Sail: its lot is Tingle's Compass (see below).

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

- The Swift Sail gift was checked in game with a save after the second Forsaken Fortress, starting in the
  boat; not yet on the very first boat ride after the Ganondorf scene.
- Boat and sail skins are on hold.
- Not yet checked in game; the actor layouts for the Compass come from reading the code (USA).
