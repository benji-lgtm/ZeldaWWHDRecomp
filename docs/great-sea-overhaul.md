# Great Sea overhaul (naval enemies, the cursed sea)

Livelier naval enemies with fair shot spacing, and a harsher profile during the cursed endless night. One switch in
the mod manager: **Livelier Great Sea** (`naval-foes`, Combat), env `WWHD_MOD_NAVAL_FOES=1`. Off, nothing is
touched: the hooks return at once and the tuning blocks hold the game's own values.

Code: `runtime/src/mods/naval_policy.h` (pure rules, tested by `runtime/tools/naval_policy_test.cpp`) and
`runtime/src/mods/naval.cpp` (game thread), around each actor's execute (`fpcM_Execute`'s hook in
`game_hooks.cpp`), the same method as the enemy AI mod (`enemy_ai.cpp`, branch `claude/enemy-ai`), which covers the
land enemies and leaves every one of these alone. Health, damage, weak points, telegraphs and rewards are the game's.
It acts only on the sea stage (`sea`), never during an event or a stage change, never on a dying enemy.

Milestone 1: audit, curse flags, naval enemies and fairness. Milestone 2: boat handling (its own switch, below) and
the weather audit. Milestone 3: Eye Reef, platform and submarine identities. Milestone 4: the cursed storm (its own
switch) and the cursed encounters.

## The cursed endless night

The game's own rule, `dKy_checkEventNightStop` (02556BC0): **event 0x0A02 set and Nayru's Pearl not held**.
- Start: event 0x0A02 (`ENDLESS_NIGHT` in `d_a_ship.h`) is set by the story event after Greatfish (stage event data,
  not code). End: Nayru's Pearl (`dSv_player_collect_c::mSymbol` bit 0, save +0xDF) from Jabun.
- Save bytes: `*0x101F84DC` +0x644 + 0x0A, mask 0x02; +0xDF bit 0. Both are saved, so the curse survives save and
  load, and the Pearl ends it for good. Nothing new is stored; re-entering a sector cannot bring it back.
- The same pair drives: frozen time and the storm sky/rain ramp (`d_kankyo`), the KoRL's talk (0x607/0x608),
  and the sea music (`JAIZelBasic::checkSeaBgmID`: 0x0A02 without event 0x3920, a different end flag).
- The mod reads it each step (`naval_cursed()`); the cursed profile applies only out on the sea.

## Profiles (`naval_policy.h`)

Multipliers on the game's own values; cursed is composed on the improved one, then clamped.

| | wait (cooldowns) | detect (ranges) | pursue (chase) | recover |
|---|---|---|---|---|
| improved | 0.65 | 1.0 | 1.0 | 0.70 |
| cursed (improved × 0.8 / 1.3 / 1.35 / 0.85) | 0.52 | 1.3 | 1.35 | 0.595 |
| clamps | ≥ 0.45 | ≤ 1.4 | ≤ 1.5 | ≥ 0.5 |

## Per family (original → improved → cursed)

Step = one game update (30 per second).

| Enemy (process) | Change | Values |
|---|---|---|
| Warship / gunboat `daOship_c` (0xB3) | cooldown in range C (and moving ships in B), HIO 0x1046CB7E | 200 → 130 → 104 |
| | range A/B boundaries (short-cooldown zone), HIO 0x1046CB70/74 | 2500/6000 → same → 3250/7800 (engagement limit 12000 kept) |
| | first-shot aim: mAimCounter (+0xE88) floor; aim error = (6 − it) × 500 short of Link, plus 300 + distance | 0 → 2 → 3 (error 3000 → 2000 → 1500; never perfect; a hit still sets 6 as before) |
| Platform cannon `daObj_Canon_c` (0x3F) | wait before it picks a target, HIO 0x1046949E | 30 → 20 → 16 (the 30-step slew telegraph kept) |
| Gyorg ring `daGyCtrl_c` (0xE5) | first Gyorg / between Gyorgs, HIO 0x1046463A/3C | 100/240 → 70/168 → 60/143 |
| Gyorg `daGy_c` (0xE4) | circling wait before a ram (mTimer +0xA30 in mode 1) | rnd 90..360 → ×0.65 → ×0.52, never under 60 (a group never strikes at once off one roll). It only counts while the boat is slow: sailing still evades |
| Seahat `ph_class` (0xD1, mType ≠ 0) | delay between charges (+0x48E) | 60 → 39 → 31 (floor 24) |
| | pause after a charge (+0x480 in fly mode 4–5) | 30 → 21 → 18 |
| | notice range / height / give-up (+0x4AC/+0x4B0/+0x4A8), from its created values | ×1 → ×1 → ×1.3 / ×1.3 / ×1.35 (at least notice + 800) |
| Octorok `oq_class` (0xE3, types 0, 1, 4, 5) | cooldown after an attack (mTimer[0] +0x3E6) | rocks 60..119, bombs 100..199 → ×0.65 → ×0.52 (floor 30) |

Every tuning-block write is guarded: it happens only while the address holds the value the decompilation gives (or
the mod's own), else it is left alone and logged once. All six matched in game.

### Left unchanged, and why
- **Big Octo** (0xE1/0xE2): no attack timers. Its only attack is the suction, and its eyes never close: there is no
  pacing or vulnerability window to tune without new behaviour. Defeat (all eyes) and the switch-driven salvage
  reward stay as they are. Proposal for a later milestone: cursed appear radius (HIO 0x10463944 +0x78) only.
- **Warship pursuit**: the warships have none. They follow a fixed room path (parameter bits 0–7: never, in ranges
  A/B, always). Real pursuit would be new movement code; proposal only.
- **Lead aim**: the cannons aim at Link's position (no velocity). The rule exists in principle (limited share of
  his velocity, capped), but the warship can fire on the same step it picks its aim point, so it would need a hook in
  `modeAttackInit` (023C6DB4); proposal only. The cannons' own short-fall stays.
- **Seagulls, rafts / lookout ships (Obj_Ikada 0x44), Tower exterior, msdan, seatag**: not combatants.
- **Lightning**: visual only on the sea; no damage to tune.

## Fairness

- **Shot spacing** (`hold_for_gap`): no two naval shots within 18 steps (0.6 s). A warship's or Octorok's fire
  countdown about to run out is held; a cannon's slew (its telegraph) is lengthened instead, since its wait cycles
  whether or not Link is in its area. Held shooters are staggered by address, so two held ones never leave together.
  Seen in game: Octorok attacks at steps 2509 and 2531 (held 1 → 8 at 2523).
- **No perfect accuracy**: the warship's base error (300 + distance) and the cannons' short-fall are untouched.
- **No infinite pursuit**: Seahat give-up range is at most 1.5× its own; Gyorgs keep their controller's give-up
  distance, land checks and event hiding; nothing new chases.
- **No overpopulation, peaceful stretches**: no enemy is added; the game's placement decides who is there.
- **No attacks in scripted scenes**: nothing changes during an event or a stage change (seen: the KoRL's talk
  pauses it all), and nothing changes off the sea stage (Forsaken Fortress cannons keep their own pacing).
- **Equipment**: no rule needs any item; Gyorgs still need the Boomerang to exist at all (the game's rule).

## Tests

- `naval_policy_test` (curse rule, profiles and clamps, wait scaling, shot spacing), `mod_manager_test`: pass.
- In game, muted, with `tools/great_sea_capture.py` (save, warp, trace):
  - Bombs save (mid-curse), at the save's own sea position (first written as Cyclops Reef: that recipe's warp
    fired on the title screen, before the Quest Log loaded): curse detected; ~100 s: warship attacks 16 (off) →
    22 (improved, curse forced off) → 35 (cursed).
  - Bombs save, open water, a test Gyorg ring: circling waits scaled (e.g. 176 → 92, 112 → 60).
  - After Earth Temple, open water, curse forced, Octoroks: attacks 26 (off) → 65 (cursed); cooldowns scaled
    (134 → 70); holds seen. Link idle the whole run: 2¾ hearts left (off), 1 (cursed).
- After Earth Temple, sailing, a test Seahat: charges every 118 steps (off) → 89 (cursed; delay 60 → 31).
- After Jabun save: the curse reads as lifted (`cursed 0`) on the sea.
- Not yet seen in game: a platform cannon firing (Link stayed outside their firing areas).

## Boat handling (milestone 2)

Its own switch: **Boat handling** (`boat-handling`, Gameplay), env `WWHD_MOD_BOAT_HANDLING=1`. After the King of
Red Lions' own step (process 0xA5, through the same execute hook), the turn that step made is scaled: the cannon's
aim ×1.5 in cannon mode (free or locked on; pitch kept in the game's 0x1556..0x4000), the heading ×1.25 while Link
steers (sail or paddle). Nothing while a tornado or whirlpool moves the boat, during an event, or in any other mode
(story sailing, tact warp, crane, getting off). Its own easing, stick response, rates at speed and limits stay.

Measured in game (After Earth Temple, full stick): cannon yaw 384 → 576 units a step; paddle turn 3240 → 4050
units per 10 steps, settling without wobble.

Left as they are, and why:
- **Speed and wind**: the existing `sail-speed` and automatic-wind mods (`traversal.cpp`) already cover them.
- **Acceleration**: the boat eases to its wind speed at 2 units a step (top speed in about a second); not a problem.
- **Turning at speed**: HD already lets the turn rate fall off only up to speed 100 (GameCube 55); the ×1.25 adds
  to that.
- **Cannon camera, target visibility, impact feedback**: the camera already follows the cannon's yaw, HD already
  draws an aiming sight that simulates the shot, and the shot keeps its own splash and hit effects.
- **Boarding and dismounting, item switching**: Link's own procedures (`procShipReady_init`, `procShipGetOff_init`,
  …); changing them needs new hooks and risks story boat scenes. Proposal only.
- **Cannon fire rate** (30 steps): unchanged; a faster cannon would be the upgrade the brief rules out.

## Weather (audit, milestone 2)

- The curse already sets rain 250 and thunder mode 1 on the sea and outdoors (`dKyeff_Create` 02586294), with the
  storm sky; dice weather is skipped while it lasts. Lightning is visual only.
- More lightning would mean the flash chances (0.007 far at 0x1004FD18, 0.005 near at 0x1004FB08): pooled float
  constants that other effects may read, so not changed blindly. Needs a hook on the thunder step (02577138)
  or a check of every reader. Done in milestone 4 without touching them (below).
- Dice weather (normal sea): patterns 0x101E8CC0, intervals 0x101E8CF0 (writable game data), only runs when not
  cursed, so it is not the curse's lever.

## Development switches (not in the mod manager)

- `WWHD_NAVAL_TRACE=1`: each change and attack; with the switch off it only observes (the game's own pacing).
- `WWHD_NAVAL_CURSE=0|1`: force the curse off or on.
- `WWHD_NAVAL_SPAWN=name:params,...` at step `WWHD_NAVAL_SPAWN_AT`: actors 900 units ahead of Link, 400 apart.
  E5:FFFFFF31 a ring of three Gyorgs (needs the Boomerang), E3:FFFFFF01 / E3:FFFFFF04 sea Octoroks.

Recipe: `great_sea_capture.py --exe <build>/wwhd --save-from ~/code/gs-captures/saves/cryze-hd/<save> --quest-log 1
--states <empty> --slot 9 --load-at 999999 --env WWHD_AUDIO_VOLUME=0 --env WWHD_NAVAL_TRACE=1
--env WWHD_PORTABLE_LOAD=<state>`. To start in the boat at a given place: write a portable state once
(`--env WWHD_PORTABLE_SAVE_AT=2600:5 --env WWHD_STATE_DIR=<dir>`), then `tools/portable_state_place.py src dst room x z angle` moves it (Link
on the boat; the checksum is rewritten). Sea rooms are 100000 apart on a 7×7 grid (room n: x = ((n-1)%7-3)·100000, z = ((n-1)//7-3)·100000).
`WWHD_TEST_WARP_AT` before frame ~1200 fires on the title screen (the Quest Log then loads at its own place); after
it, the position form leaves Link swimming. The Bombs save's boat starts a one-time talk, which pauses everything:
use a later save with the curse forced for enemy runs.

## Compatibility

- Enemy AI (`claude/enemy-ai`): separate families (it leaves Seahat and Octorok alone), separate module; both add
  two lines around `f_025DF940_orig` in `game_hooks.cpp` (a trivial merge).
- Combat mods: untouched. Equipment layer (Mariner's Charm, Royal Tunic, Zora Tunic): no salvage, drop or swim
  change here. Renderer / ocean sessions: no lighting, shader or water change.

## Tuning

All numbers are in `naval_policy.h` (profiles, clamps, shot gap) and the tables at the top of each family in
`naval.cpp` (`g_patches`, floors). Audit notes with every offset and state: the session notes
`great-sea-audit-*.md` (ships, Gyorg, Seahat/Octorok, boat/Big Octo/weather).

## Eye Reefs, lookout platforms and submarines (milestone 3)

A content package, `examples/guest-mods/great-sea-strongholds` (SDK v3 native enemies; no code, no game files),
written by its `make_manifest.py`. The places' own actors, geometry, switches, completion flags and treasure are
untouched; the added enemies don't count toward the game's sea-enemy tally (a reef clears exactly as before), drop
nothing (`drops: []`; rewards are the Treasure overhaul's) and, once defeated, stay defeated (each has its own mod
flag). `naval.cpp` treats them as the game's own (it recognises the SDK's private profile ids 0x7FDD warship,
0x7FD9 wall cannon, 0x7FF3 Peahat/Seahat, 0x7FE8 Octorok), so shot spacing and the profiles cover them too.

Survey (verified): the sea rooms' own actor lists, read locally from the player's files (`room.dzr`; nothing kept),
and a traced visit of each reef. Room n of the 7×7 grid: x = ((n−1)%7−3)·100000, z = ((n−1)//7−3)·100000.

| Reef (room) | The game's own | Identity | Added |
| --- | --- | --- | --- |
| Cyclops (24) | 12 cannons (8 on the reef, 4 on its platform), 2 warships, 10 Seahats, 4 Bokoblins | Introduction | nothing |
| Two Eye (46) | 4 cannons, 3 warships, platform with 8 Bokoblins and 3 Kargarocs, Big Octo | Defending vessels | 2 warships sailing an escort ring (r 7500) |
| Three Eye (22) | 6 cannons, 2 warships (west) | Attacks from several directions | warships NE and SE, Seahats N and E |
| Four Eye (8) | 4 cannons, 2 warships | Heavy defences, priorities | 2 warships covering from outside, 2 Octoroks among the cannons, a Seahat |
| Five Eye (37) | 10 cannons, platform (4 cannons, 6 Bokoblins), 2 Gyorg groups, no warship | Sea and platform | Gyorgs in the channel, a warship on the platform's approach, 2 Octoroks at its foot |
| Six Eye (25) | 6 cannons, 3 warships, platform (4 cannons), submarine | Hardest stronghold | patrol warship ringing the reef (r 9500), a warship east, 2 Seahats, Gyorgs, 2 Octoroks |

Lookout platforms: 23 in 18 rooms (`Aygr`; Bokoblins and four cannons on most). Those that already stand apart
keep their roster: Wizzrobes (6 ×3, 30, 42), Kargarocs (43, 46), Rock Spire's four (16), Star Belt's flock (21),
the fleet sector (31, 12 warships), Fire Mountain (20). Five get an identity from what stands round them:

| Platform (room) | Identity | Added |
| --- | --- | --- |
| Star Island (2) | Picket | a warship moored off the seaward side: the approach runs between its guns and the platform's cannons |
| Pawprint Isle (12) | Patrol | a warship sailing a loop round the lone platform, seaward of the island |
| Western Fairy Island (15) | Night watch | two Seahats circling it, at night only (`when: {"time": "night"}`) |
| Eastern Fairy Island (19) | Shoal | two Octoroks rising round its legs (their rocks can be reflected from the deck) |
| Bomb Island (34) | Sub and platform | Gyorgs in the water between the submarine and the platform |

Submarines: 7 (stage `Abship`, one room each: Five Star 0, Six Eye 1, Bomb Island 2, Northern Fairy 4,
Headstone 5, Flight Control 6, Crescent Moon 7; room 3 is in the files but no submarine leads to it). Their rosters
already differ (Keese and Bokoblins; Moblins and ChuChus; dining Bokoblins and rats; Moblins on ropes; rat holes
and Bomb Flowers; Wizzrobes and ChuChus; Miniblins and Morths). Chests open on switches set by particular enemies,
or (Headstone) when every enemy is dead: Headstone is left alone. Two get a sharper identity: Five Star's hold
gets two Fire Keese among its Keese; Bomb Island's galley gets a rat hole by the door (rats with a bomb rat).

Story-dependent variants: an actor's `when` can test day or night, mod quests, items and flags, and (new, below)
the curse; not the game's other story flags, so the platforms vary by night and, in milestone 4, by the curse.

### Tests (milestone 3)

Link placed in the boat at each place (a portable state moved with `tools/portable_state_place.py`), idle, ~100 s,
naval-foes on, muted. "Off" is the same run without the package. Health in quarter hearts (12 = 3 hearts).

| Place | Shots (off → on) | Idle Link (off → on) |
| --- | --- | --- |
| Two Eye | warship 38 → 80 | untouched → untouched (the ships miss a boat at rest there) |
| Three Eye | warship 16 → 12, Seahat charges 0 → 16 | untouched → down in ~20 s |
| Four Eye | warship 41 → 34, Seahat 0 → 22 | untouched → down at ~70 s |
| Five Eye | warship 0 → 17 | down (the game's own Gyorgs) → down, same time |
| Six Eye | warship 42 → 33, Seahat 0 → 24 | down at ~95 s → down at ~60 s |
| Cyclops (the game's own) | warship 32 | down at ~70 s |
| Star Island picket | warship 11 | one hit (2 hearts) |
| Pawprint patrol | warship 5 | untouched; the patrol ship was sunk by the island's own warship firing at Link |
| Western Fairy night watch | Seahat 56 | down |
| Eastern Fairy shoal | Octorok 8 | 5 quarters; both Octoroks later sunk by cannon fire |
| Bomb Island Gyorgs | (Gyorgs surfaced) | down |
| Submarines 0 and 2 | Fire Keese and the rat hole made in place (seen) | 1 quarter to a rat |

- Every added actor was created in its room; the escort and patrol warships sail their rings (positions traced).
- Shot spacing held with the added ships mixed in: no two shots within 18 steps in any run.
- An idle boat dies at the game's own Cyclops Reef too, so idle deaths are not by themselves unfair; the added
  Seahats are the sharpest change (two of them wear an idle boat down in ~20 s). They only charge a sailing Link
  and fall to the Boomerang, arrows or the cannon, as the game's own.
- Not verified: a player actually clearing each reef with the package on; Five Eye's channel Gyorgs surfacing
  (the start was out of their reach); the night watch by day (absent, by the condition).

## Cursed storm and encounters (milestone 4)

### The cursed storm (switch "Cursed storms", `cursed-storms`, Gameplay, off by default; env `WWHD_MOD_CURSED_STORMS=1`)

While the curse holds and Link is on the sea, the game's own lightning comes twice as often (`kStormLightning`,
`naval_policy.h`). The game's thunder step (`dKyr_thunder_move`, 02577138) rolls a far flash (0.007 a step) or a near
one (0.005, with the thunder sound) while idle; the mod rolls once more with the same chance (its own random numbers;
the pooled chance constants are read, never written) and starts the same state the same way (the near flash fills
the light at Link and calls `setEffectLight` 0255B9C8, as the game does at the camera). The game then runs the flash,
fade, sound and light removal. If the sky is calm (thunder mode 0, as when the curse is only forced for a test), the
switch holds the game's ordinary storm mode (1) and hands it back once the curse lifts, Link leaves the sea, or the
switch goes off; a stage change clears it anyway. Ordinary nights: untouched (checked: no storm line, mode untouched).
No lighting, shader, fog or water change (renderer sessions' ground); fog in chosen regions is left as a proposal.

### Encounters (`great-sea-strongholds`, `"when": {"cursed": true}`)

`when` gained `cursed` (true/false) for story actors and native enemies (`story_world_manifest.h`, tested in
`story_world_manifest_test.cpp`; `docs/mod-sdk-v3.md`), driven by the game's own rule (`naval_cursed()`): no
competing state. The actors appear only while the curse holds and are gone the next time the room loads after the
Pearl. None drops anything (`drops: []`), none stands on a story step, so nothing is missable and none is mandatory.

| Place | Encounter | Actors | Safeguards |
| --- | --- | --- | --- |
| Greatfish waters (sea 23) | Hostile fleet and predators | two warships on one ring (radius 16000 round the island), Gyorgs south-east | offshore; the Greatfish session's actors sit on the south-west islet (10 in the room of 16) |
| Crescent Moon submarine (Abship 7) | Haunted submarine | two Poes over the hold | a sword is enough; switches and chest untouched |
| East of the centre (sea 26) | Optional cursed convoy | three warships on one ring (radius 22000) in open water | off every story route; before Bombs it is sailed round; the chase gives up (naval-foes) |
| Outset waters (sea 44) | Hostile waters | Gyorgs off the east shore, two Seahats over the south | 27000+ from the Jabun cave's boulder (north side, -205500, 324300), off its approach |

Not done (proposals):
- **Defended platform at Greatfish**: room 23 has no platform; a new one would be new geometry. Alternative: the
  fleet stands in for it.
- **Abandoned lookout platform that rewards investigation**: a reward belongs to the Treasure overhaul; proposal: a
  platform (e.g. Star Belt's) whose garrison is gone while cursed, with a Poe and a Treasure-overhaul chest.
- **Ghost Ship foreshadowing** (visual only): the Ghost Ship session owns the ship and its chart; proposal for it:
  a distant, unreachable ghost-ship silhouette or its lantern lights at the Diamond Steppe edge while cursed.
- **Fog in chosen regions, rougher waves**: renderer and ocean sessions' ground.

### Tests (milestone 4)

From the After Earth Temple state moved onto each place (curse forced with `WWHD_NAVAL_CURSE=1` unless "uncursed"),
naval-foes on, ~100 s, muted:

| Run | Result |
| --- | --- |
| Storm, cursed, switch on (sea 45) | the storm raised; 7 far and 3 near extra flashes; the game's own ran too |
| Storm, uncursed, switch on | nothing: no storm line, the sky untouched |
| Greatfish waters, cursed (storm on) | both warships and the Gyorgs created; the fleet seen on the horizon; 10 extra flashes |
| Convoy, cursed | the three warships created and sailing |
| Outset, cursed / uncursed | Gyorgs and both Seahats created / none |
| Crescent Moon submarine, cursed / uncursed | both Poes created / none |

Unit tests: `naval_policy_test` (the extra chance), `mod_manager_test` (39 entries, cursed-storms off by default),
`story_world_manifest_test` (cursed parse and match), `story_actors_runtime_test`. Not verified: a real cursed save
(the Bombs save's boat talk pauses the run), the curse lifting in play (Jabun), a player fighting each encounter.

## Next (proposed)

- A full playthrough of the cursed chapter with a real save, and the curse lifting at Jabun.
- The proposals above, with the Treasure overhaul, Ghost Ship and renderer sessions.
