# The Drowned Decks: a dungeon inside the Ghost Ship (design)

Status: second design. The first one had no mechanic of its own, and its puzzles were item checks on a
straight line. This one is built around one mechanic: **the Tide**.

Built and played so far (milestones 1 to 3, `examples/guest-mods/ghost-ship-dungeon`): the Gun Deck (R0),
entered from the Ghost Ship's hold and left by the ladder alcove; the stairs down; the Crew Quarters (R1)
behind a small-key door, with the map; the Cargo Hold (R2) with its net, key platform and pit. v3 actors
work in the stage. All of this is kept. R2's model is rebuilt (section 4).

Built with [mod stages](mod-stages.md) and [SDK v3 actors](mod-sdk-v3.md). The Blender and editor loop is in
[mod-stages-ai.md](mod-stages-ai.md).

Rules for the package:

- Only Wind Waker's own actors, enemies and items, plus our own models. Nothing from other games.
- Nothing taken from the game goes into the package.
- At most 16 actors per room (stage actors and v3 actors together).
- At most 64 v3 actors and 8 models in the package. This design uses 53 and 7.
- The package requires the Story Notebook and code mods (v3 actors need both).

Support labels:

| Label | Meaning |
|---|---|
| **TODAY** | Works with what the docs describe now. |
| **UNVERIFIED** | Documented or likely, but must be tested in the game first. Each has a number (U1...). |
| **NEW (S/M/L)** | New runtime code. S: under a day, one file. M: a few days. L: a week or more. |
| **OTHER MOD** | The grapple-pull mod. "Works well with", never required. |

## 1. Story and fit with the original

The Ghost Ship's hold (stage `PShip`, room 2) is only its top deck. The ship is bigger inside than outside.
Below the hold the hull is full of black water. The dead crew still work the pumps. Their captain keeps the
Triforce shard in his strongroom at the keel.

- **Way in:** the box entry in `PShip` room 2 at (0, -1000, -2600), "broken planks". Built.
- **Way out:** the ladder alcove in R0. Built.
- **Triforce Shard 4** moves to the boss chest (section 8). The hold's own chest no longer gives it.
- **Getting to the ship** is unchanged: the Ghost Ship Chart, night, the right moon.

## 2. The mechanic: the Tide

**One body of water. Pumps move it between the Cargo Hold and the bow. It is never gone, only elsewhere.**

There are two states. One flag holds them: `tide.ebb`.

| | Flood (the start) | Ebb |
|---|---|---|
| Cargo Hold (the hub) | Full. A black lake, 6 m deep. Link swims at gallery height. | Dry. The floor, 6 m down, is open. |
| R0's well (joins the hold) | Full | Dry |
| Bow Tank, R1's well (join the bow) | Dry | Full |

What each state gives the player:

- **Flood:** swim to any gallery of the hold. The floor and all on it is out of reach and out of sight.
- **Ebb:** walk the floor: its doors, its switch, its block. The galleries are cut off from each other.
- Link cannot dive in this game. So anything under water is locked away, and the water is opaque.
- Enemies change with the tide. Walkers stand on the dry floor. Swimmers and fliers come with the water.

How it is taught, grown, twisted and tested:

| Stage | Where | What the player learns |
|---|---|---|
| Safe start | R2, R3 | The hold is flooded and empty of enemies. One short swim. One pump. The sump beside the pump drains before his eyes. |
| Develop | R2, R0 | Switch at the bottom, gate at the top. Wells in other rooms follow the hold. |
| Twist 1 | R1, R5 | The bow fills when the hold empties. The water moved. |
| Twist 2 | R4 onwards | The Capstan Bar: Link can now pump from other places. Where he stands when the water moves matters: it lifts him, or leaves him up high. |
| Test | R6, R7 | The Bilge and the boss have water of their own. Three uses of the Tide under pressure. |

### How it is built

Three parts. All are v3 actors placed with `"stage": "stage:decks"`.

**1. The water** is a static world object: one model `water`, a flat sheet 10 m square with a `col_water`
collision sheet and our own dark texture. Each pool is one placement, scaled to fit, shown by a condition:

```json
{"id": "hold-water", "kind": "mod", "model": "water", "behaviour": "static",
 "stage": "stage:decks", "room": 2, "position": {"x": -100, "y": -830, "z": -2000},
 "scale": {"x": 3.1, "y": 1, "z": 1.9}, "collision": {"mesh": "water"},
 "when": {"not_flag": "tide.ebb"}}
```

The bow's pools use `"when": {"flag": "tide.ebb"}`. That one line is the whole twist.

**2. A capstan** is a static mod actor (model `capstan`, a cylinder collision, prompt "check"). Its two
talks flip the flag. The `stage` action then loads the room again with a fade, and Link stands by the
capstan in the changed room:

```json
"talks": [
  {"when": {"flag": "tide.ebb"}, "lines": ["The pump groans. The sea pours back into the hold."],
   "then": [{"action": "flag", "id": "tide.ebb", "value": false},
            {"action": "stage", "id": "decks", "room": 3, "point": 30}]},
  {"lines": ["The pump groans. The hold runs dry."],
   "then": [{"action": "flag", "id": "tide.ebb", "value": true},
            {"action": "stage", "id": "decks", "room": 3, "point": 30}]}
]
```

**3. Everything else follows the flag** with `when`: enemies, gratings, chests. No new code.

Support: the parts are each TODAY in the docs. Together they are **UNVERIFIED**. Milestone 4 is a one-day
spike in R0 that settles these before anything else is built:

| # | Question | If it fails |
|---|---|---|
| U1 | Is a water sheet that reaches the room's walls accepted? World objects must keep 50 units clear of walls and ground. | Plan B below. |
| U2 | Does Link swim on a world object's `col_water` inside a mod stage, and walk out over a kerb 10 units under the surface? | Plan C below. |
| U3 | Does the `stage` action into the room Link is already in load it again cleanly? | Drop the `stage` action. Conditions are checked every game step, so the water changes at once. Hide it with a fade scene. |
| U4 | Does a flag set by a talk survive a save, a Game Over and a save state? | It is a mod story record, so it should. No fallback needed if the docs hold. |
| U5 | Does an opaque sheet with our own texture look right as black water? | NEW (S): allow a world object's `shoreline` water surface outside the sea stage (`story_world_manifest.h`, the check near line 628, and `story_world_visuals.cpp`). |

**Spike results (milestone 4, played in R0 with the mod-hooks build):**

| # | Result |
|---|---|
| U1 | **Passed.** A 400 × 400 sheet touching the well's walls is accepted; plan B is not needed. |
| U2 | **Passed** for swimming: Link swims on the sheet at y -20. Climbing out by the well's net was not tried. |
| U3 | **Passed.** The capstan's talk shows its line, flips `tide.ebb` and reloads R0 with Link back at the capstan. Pumped twice: dry, then full again. |
| U4 | **Partly.** The flag holds after leaving R0 for R1 and coming back. Actor flags are kept in the save file's story block (`kRecordActorFlag`), like the chest records; a real save, a Game Over and a save state were not tried. |
| U5 | **Good enough for now.** Flooded, the sheet reads as dark water with a ripple texture at deck level; drained, the well is an open pit. |

Plan A stands. Two rules from the spike: the capstan only offers "Check" when Link faces it from close
by (about 80 units, straight on), so its return spawn stands right in front of it; and keep knockback
enemies away from it, as with locked doors.

- **Plan B (geometry, no code):** keep every sheet 60 units inside the walls. Under its edge the room model
  has a steep hull rib, 10 units below the surface, so Link slides back into the water and never finds the
  gap. Or NEW (S): let a world object that is only `col_water` skip the wall clearance in its package's own
  stage (`story_world_placement.cpp`, `check()`).
- **Plan C (NEW, M):** water as part of the stage. A room lists pools (`level`, `box`, a mod flag); the stage
  builder writes them as their own collision pieces and the port shows the ones whose flag matches
  (`mod_stages_manifest.h`, `mod_stages_files.cpp`). The design does not change.

Limits to design around (all from the docs):

- A v3 floor switch latches and is pressed by Link. Blocks and bombs pressing it: not relied on.
- A pushed block, a broken boulder and an undefeated enemy come back when their room loads again. So a
  block puzzle is solved in one visit, and pumping resets it. That makes block puzzles safe.
- An enemy removed by the tide is not defeated. It is back at the next ebb.
- Game objects (blocks, torches) take no `when`. Only enemies, props, chests and our own models do.
- Darknuts must stay away from deep water: one that falls in is gone until the room loads again.
- Poes need light to be hit, and the stage has no light beams. No Poe is ever required.

## 3. The dungeon item: the Capstan Bar

A capstan is turned with wooden bars. The Main Pump in R3 still has its bars. Every other capstan in the
ship is bare. Link finds the **Capstan Bar** in the Bosun's Store (R4), behind the mini-boss.

- Before it: one pump, in one place. The player sees bare capstans everywhere and cannot use them.
- After it: every bare capstan works. Some move the Tide from a new place. Some move a room's own water.
- So the item does not add a new verb. It adds **places to use the verb**, and place is the puzzle.

Build: a mod item (`"items"`, kept in the Delivery Bag's extra pages), given by the Bosun himself: the
stage Darknut's `then` gives `item:capstan-bar` and sets `bosun.defeated` (a v3 chest in a mod stage is
not drawn, so no chest appears). With `hold_up` and a `held_model`, Link holds the bar up. A bare capstan's first two talks ask for the item
(`"when": {"item": "item:capstan-bar", "flag": ...}`); its last talk says "A bare capstan. It wants a bar."
Support: TODAY.

Why not one of the game's own items: a mod chest cannot hold a story or key item of the game (rupees,
hearts and mod items only). And a player who reaches the Ghost Ship owns nearly all of them already.

The dungeon needs no item of the game beyond sword and shield. The Grappling Hook opens one optional
shortcut (the crane). The grapple-pull mod pulls Octoroks and Keese in over the
water (OTHER MOD).

## 4. Layout

Eight rooms on three levels. Units below are metres (1 m = 100 game units). x runs along the ship (stern
at -x, bow at +x), z across it. Levels: deck y 0, gallery y -8, hold floor y -14.

```
B1  deck, y 0                    stern  <-- x -->  bow

               +--------------------------+K+----------------+
               | R0 Gun Deck   [way in]   |K| R1 Crew        |
               |   well ~     stairs v    | | Quarters well ~|
               +-------------+d+----------+ +------+g+-------+
                             |d|                   |g|  stairs, gate g
B2  gallery, y -8  (the flood line)                |g|  (opened from below)
   +-----------+ +-----------+d+----------+ +------+g+-------+
   | R3 Pump   |d|  R2 CARGO HOLD  (hub)  |K| R5 Bow Tank    |
   | Room  (P) |d|  galleries: N, W, S, E |K|  landing (c)   |
   +-----------+ +-----------+G+----------+ +----------------+
                             |d|
                  +----------+d+----------+
                  | R4 Bosun's Store (c)  |
                  +-----------------------+

B3  floor, y -14  (open at ebb only)
   +-------------+B+--------------+d+---------------------+
   | R7 The      |B| R6 Bilge     |d|  R2 hold floor      |
   | Strongroom  |B|  (c)  (c)    |d|  switch, block, lift|
   +-------------+ +--------------+ +---------------------+

 d plain door   K small-key door   B boss door   G gate (v3, opened by a switch)
 (P) the Main Pump   (c) a bare capstan (needs the Capstan Bar)   ~ a well
```

| Room | Name | Level | Size x * z, metres | Purpose | Model |
|---|---|---|---|---|---|
| 0 | Gun Deck | B1 | 30 * 14, built | Arrival. A well that follows the hold. Compass. | script, add the well |
| 1 | Crew Quarters | B1 | 16 * 12, built | Map. A well that follows the bow. | script, add the well and a south doorway |
| 2 | Cargo Hold | B2 + B3 | 32 * 20, 20 high | The hub. Two states. | script, rebuilt |
| 3 | Pump Room | B2 | 12 * 12 | The Main Pump. Key 1. | script |
| 4 | Bosun's Store | B2 | 14 * 14 | Mini-boss. The Capstan Bar. | script |
| 5 | Bow Tank | B2 + B3 | 16 * 16, 14 high | The twist. Boss Key. | script |
| 6 | Bilge | B3 | 24 * 8 | Its own water. The way to the boss. | script |
| 7 | The Strongroom | B3 | 18 * 18, 9 high | Boss, heart container, shard, way out. | Blender |

Starting positions (adjust in the editor; the rooms share one coordinate space and must not overlap):

| Room | x | z | Levels (y) |
|---|---|---|---|
| R0 | -15..15 | -7..7 | floor 0; well x 3..7, z -2..2, bottom -4 |
| R1 | 15..31 | -6..6 | floor 0; well x 21..25, z -2..2, bottom -4 |
| R2 | -17..15 | -30..-10 | floor -14, galleries -8, flood line -8.3, crane platform -2, ceiling 6 |
| R3 | -29..-17 | -26..-14 | floor -8; sump x -27..-18, z -26..-23, bottom -12; alcove x -29..-27 |
| R4 | -6..8 | -44..-30 | floor -8 |
| R5 | 15..37 | -33..-11 | floor -14, landing and ledges -8, stairs up to 0 at z -11..-6; the Boss Key's niche x 37..40.5 |
| R6 | -41..-17 | -16..-8 | landing and boss-door ledge -14, A floor -17.5, weir -14.4, B floor -19.5, ceiling -9 (under R3's deck) |
| R7 | -59..-41 | -27..-9 | floor -19, balcony and gallery -14, ceiling -10; alcove z -30..-27, nook z -9..-5 |

Doors (8 of 16): R0-R1 small key (built), R0-R2 plain (built), R2-R3 plain, R2-R4 plain, R2-R5 small key,
R1-R5 plain, R2-R6 plain, R6-R7 boss. A door's `angle` faces the first room of its `rooms` list.

Every edge that meets water is a **kerb**: the last metre of a gallery or ledge steps down to 10 units
under the surface. Link walks out of the water there, as on a beach. Crate tops that should be islands
are kerbs too.

### The hub's two states

| Place in R2 | At Flood | At Ebb |
|---|---|---|
| N gallery (the way in, from R0's stairs) | Swim from here. | Net down to the floor. |
| W gallery (door to R3, a torch) | Swim to it. | Net down to the floor. |
| S gallery (gate, then door to R4) | Swim to it. | No way up. A 6 m drop down. |
| E gallery (small-key door to R5) | Swim to it. | No way up. A 6 m drop down. |
| Floor: dais switch, block, hatch covers, door to R6, the lift's doorway | Under water. | Open. Two Stalfos. |
| Lift shaft (crate walls from the floor to y -5, against the crane platform) | Sealed. Its inside is its own pool. | Enter at the floor. |
| Crane platform (y -2): key 2, the crane | Reached only up the net inside the lift shaft. | The same net ends 5.6 m above the shaft's floor. |

So the hub is four doors at the top, two at the bottom, and one way up that needs both.

### Loops and shortcuts

- **Hold loop:** N gallery, floor, W gallery, Pump Room and back. Open at both tides (nets at ebb, a swim
  at flood). This loop is why the player can never be stuck (section 6).
- **Bow back door:** R5's north ledge has stairs up to R1. A gate bars them until Link steps on the switch
  on the R5 side. After that R0, R1, R5 is a dry way to the bow at any tide.
- **The Bosun's capstan:** pumps the hold dry from R4, so the player need not swim back to R3.
- **The crane (optional):** a beam with a grapple point by the crane platform. Swing to the N gallery.
- **After a Game Over** Link starts at R0. With the boss key in hand the run back is: stairs, net down,
  Bilge, boss door. About a minute.

### Template and kit (as built)

- **Template:** `Cave01`. It has all four door kinds.
- **Kit:** `{"stage": "PShip", "room": 2}` for every room. Materials: `floor` = `kaizokusen_v_2_`,
  `wall` = `test_kabe_v_2_`, `ceiling` = `tenjou_v_2_`, `beam` = `lambert73_v_3_`, `trim` = `hashiramoyou_v_2_`.
- **Light:** `{"stage": "PShip", "room": 2}`. **Music:** `music_like: "PShip"`.
- **Entrance** (where a save continues without the package): sea room 36, point 1.
- **Map title:** "The Drowned Decks". Floors: R0, R1 on -1; R2 to R5 on -2; R6, R7 on -3.
- **Collision:** `col_wood` decks, `col_wall` walls, `col_climb` nets. No `col_void` and no `col_hookshot`
  any more: the old pit is now the hold's floor, and the old hookshot target would skip the lift.
- **Models (7 of 8):** `water`, `capstan` (with bars), `capstan-bare`, `capstan-bar` (held up), `bell`,
  `grate`, `crane-beam`. All from `assets/make_rooms.py` or Blender, our own textures.
- Clues are cut into the room models (studs, notches). They cost no actors.

## 5. Room by room

Each puzzle: setup, what the player sees, the solution, why it is good, support.

### R0 Gun Deck (arrival)

Link drops in. Bow door: locked. Stairs: down. A Stalfos stands at the stern end, far from both doors.
The red ChuChus and the milestone-2 test actors (switch, gate, bomb flower, boulder) are removed.

**P1 The sounding well** (spans rooms)
- Setup: a well in the deck, 4 m square and 4 m deep, with a net. It joins the hold. A chest stands at its
  bottom, hidden by the water. (As built: a chest keeps about 3 m clear above it, water included, so its lid
  cannot show above a pool.)
- Sees: on arrival, black water to the brim. Later, coming
  back up the stairs at ebb: a dry well.
- Solution: pump the hold dry in R3. Walk down. The chest holds the **compass**.
- Why: the first proof that the pump changes rooms he is not in. He passes it again on his own.
- Support: TODAY once U1 and U2 pass.

Actors: 7 (well water, Stalfos, compass chest, 4 pots).

### R1 Crew Quarters (map; behind small-key door A)

Two ReDeads stand between the bunks at the bow end, 8 m from the door. They wake as Link nears the well.

**P2 The other well** (spans rooms; teaches the twist)
- Setup: the same well as R0's. This one joins the bow. The **map** chest is at its bottom.
- Sees: at flood, a dry well. At ebb, a full one, right after he saw R0's well go dry.
- Solution: come while the hold is flooded.
- Why: two wells, one door apart, never both dry. He learns "the water moved" in a safe room, long before
  the bow asks him to use it.
- Support: TODAY once U1 and U2 pass.

Also here: a doorway in the south wall. Behind it, stairs down and a closed gate (P12). He sees a way
he cannot take yet.

Actors: 6 (well water, 2 ReDeads, map chest, 2 pots).

### R2 Cargo Hold (the hub)

First visit: flooded, quiet, no enemies. A torch burns on the W gallery, across 10 m of water.

**Intro: the first swim.** Nothing to solve. He swims to the light. The S gallery's gate is shut. The E
gallery's door is locked. So only one way is open. (The Keese come only once the pump has been turned.)

**P4 The low switch** (ebb)
- Setup: on the hold floor stands a dais, 3 m high, with a floor switch on top. A stone block
  (`game:push-block`) stands in an L-shaped lane of crates near it.
- Sees: at flood, nothing: it is all under water. At ebb, from the W gallery, the switch on its dais.
- Solution: climb down the net. Push the block out of the lane and against the dais (two pushes, one
  turn). Climb block, then dais. Step on the switch. It latches. Up on the S gallery, the barred gate is gone.
- Why: the hold's floor is a new room he could not see. The block is classic. Getting it wrong costs
  nothing: pumping puts the block back.
- Support: TODAY, played in milestone 6. **U6 passed:** the block slides on the stage's own floor, 1.5 m
  per push, Link holding A. Two pushes south take it out of the lane and four east stop it against the dais,
  whose west edge sits on that grid (x 1.5). The dais (3 m) cannot be climbed from the floor; block, then
  dais, can. Running into the block without A, Link climbs onto it instead, which is harmless.

**P5 The high gate** (flood)
- Setup: the open gate is on the S gallery. No net leads there.
- Sees: an open gate 6 m above the dry floor.
- Solution: back to the pump. Flood the hold. Swim to the S gallery.
- Why: the first puzzle that needs both tides, in the right order. It is the dungeon in small.
- Support: TODAY once U1 and U2 pass.

**P6 The lift** (needs the Capstan Bar)
- Setup: a shaft of crate walls stands on the floor against the crane platform. It has a doorway at floor
  level and a bare capstan inside. Its walls rise above the flood line, so no swimmer gets in. Inside, a
  net hangs from the crane platform down to a kerb at the flood line.
- Sees: at ebb, a doorway, a bare capstan and a net that starts far too high. At flood, a wooden tower.
- Solution: at ebb, walk in. Turn the capstan. The hold floods and the water carries Link up the shaft
  (he arrives on the kerb). Climb the net to the crane platform. Its chest holds **small key 2**.
- Why: he has pumped many times, always from above. Now he stands in the water's path on purpose.
- Support: TODAY once U1 to U3 pass. The capstan only floods (at flood it is under water).

**P7 The hatch covers** (spans rooms: the clue for the bow's bells, P9)
- Setup: three hatch covers lie in a row on the floor under the E gallery. They bear two, three and one
  iron studs.
- Sees: at ebb, three covers with studs. They open nothing. From the E gallery above they read clearly.
- Solution: none here. Remember 2, 3, 1.
- Why: he walks over the answer early. The bow gives it meaning later, and he can look again from the
  bow's door, because flooding the bow drains the hold.
- Support: TODAY (room model only).

**P14 The crane** (optional)
- Setup: a beam with a grapple point stands out from the crane platform, toward the N gallery.
- Solution: swing across. A fast way back to the entrance at any tide.
- Support: built (U7): the `crane` model (a post 6.6 m high, a 7.5 m boom toward the N gallery) and its
  grapple point `boom` under the boom's tip, at (-1050, 420, -1580). It loads as a target; the swing is not played yet.
  Fallback: jump into the water, or climb down inside the shaft.

**Combat with the tide:** at ebb, two Stalfos rise on the floor, mid-room, away from both floor doors. The
nets are the way out of a bad fight. At flood they are gone and two Keese hang under the deck beams.
**U8 failed:** a native Octorok in a world object's water claims a defeat the moment play starts and is
removed, so the fallback is built. Nothing here must be defeated.

Actors: 15 (main water, shaft water, 2 Stalfos, switch, gate, block, 2 Keese, lift capstan, crane beam,
torch, key chest, 2 pots).

### R3 Pump Room (safe; the mechanic's first use)

No enemies, ever. The Main Pump stands in the middle. Behind it is the sump, a pit 4 m deep that joins
the hold.

**P3 The sump** (two small puzzles, one for each tide)
- Setup: a chest stands at the sump's bottom, hidden by the water. A second chest stands in an alcove at
  the sump's far end, on a kerb. No floor leads to the alcove.
- Sees: water, and a chest he can swim to.
- Solution: at flood, swim to the alcove (purple rupee). Turn the pump. The screen fades; the sump is
  dry. Walk down the ramp: **small key 1**. Now the alcove is out of reach.
- Why: cause and effect in one small room, with no danger. And both tides give something here, so he
  does not learn that "dry" means "solved".
- Support: TODAY once U1 to U3 pass.

Actors: 4 (sump water, pump, rupee chest, key chest).

### R4 Bosun's Store (mini-boss and item; flood only, through the gate)

A dry deck with a ring of crates. The Bosun is a Darknut (`helmet`) in the middle. A bare capstan stands
at the back. This fight is a plain duel on purpose: a breather between water rooms.

- When the Bosun falls, he drops the **Capstan Bar** and Link holds it up.

**P11 The first heave**
- Setup: the bare capstan, 5 m behind where the Bosun stood, facing the doorway.
- Sees: the same bare capstan he has passed in the hold. Now he has a bar.
- Solution: turn it. The room looks the same. He leaves: the S gallery now hangs over a dry hold.
- Why: one safe use teaches the item's rule: every capstan moves the same water. He drops to the floor
  beside the lift's doorway, which is the next step.
- Support: TODAY. If he does not turn it, nothing is lost: R3's pump does the same.

Actors: 6 (Bosun, capstan, 4 pots). The S gallery's gate stands on the kerb at the mouth of a short walled
vestibule (its walls run out over the kerb), so the R4 door cannot be reached from the hold's water around the gate.

### R5 Bow Tank (the twist; behind small-key door C)

He can only reach the E gallery at flood. So he first sees the bow **dry**: a landing at y -8, a tank floor
6 m below, a net between them. Across the tank, behind a grating on the east ledge, stands a big chest.
Three ledges (north, east, south) and an island in the middle are far out of reach. A bell hangs on the
north ledge, one on the south ledge and one at the bottom of a walled well beside the island. Two
Floormasters come up on the flat tank floor. Before the Capstan Bar there is nothing to solve here.
He sees the prize and what he lacks.

**P8 Ballast** (the twist, used)
- Setup: a bare capstan on the landing.
- Sees: a dry tank. But he came here across a full hold.
- Solution: turn it. The bow floods to the landing. Now he can swim to every ledge and to the island.
  Behind him, through the door, the hold is dry.
- Why: the rule R1's well hinted at becomes a tool. Pumping here changes two rooms at once.
- Support: TODAY once U1 to U3 pass.

**P9 The watch bells** (spans rooms, with P7)
- Setup: the three bells bear studs. North: two. The well: three. South: one. Ringing them in the order of
  the hatch covers (2, 3, 1) opens the grating. A wrong bell clanks and starts the count again.
- Sees: three bells and a grating. If he has forgotten the covers, he opens the door behind him: the
  hold is dry now, and the covers lie in plain view under the E gallery.
- Solution: swim to the north ledge and ring. Then the well's bell (P10). Then flood again and ring the
  south bell. The grating is gone. Swim to the east ledge: **Boss Key**.
- Why: the answer was in the hub all along, and the Tide itself shows it to him when he needs it.
- Support: TODAY. Each bell is a static mod actor whose talks set and read flags; the grating is a world
  object with `"when": {"not_flag": "bells.done"}`. A scene with a `sound` step can ring them (optional).

**P10 Down the chain well** (the lift, upside down)
- Setup: the well's walls rise from the tank floor to 1.2 m under the flood line. Its only opening is the
  top. The island beside it has a bare capstan.
- Sees: at flood he swims over the well and cannot go down. At ebb its walls are 4.5 m high.
- Solution: swim to the island. Turn the capstan there. The bow drains and leaves him standing above the
  open well. Drop in. Ring the bell. Step out through a gap in its wall (a 2.5 m drop to the tank floor:
  out, never in). Fight past the Floormasters to the net, climb to the landing, flood the bow again.
- Why: the lift taught "stand low and flood". This asks for the reverse, and he works it out himself.
- Support: TODAY once U1 to U3 pass.

**P12 The back door**
- Setup: stairs rise from the north ledge to R1. A gate bars them. Its switch is in the Boss Key's niche, between
  the grating and the chest (it stood 2 m in front of the gate, which made it pointless).
- Solution: on his way to the Boss Key he steps on it, and the gate up the E ledge opens for good: the reward
  for the bells is the key and the way back up.
- Why: the map folds. The bow is now two rooms from the way in, at any tide.
- Support: TODAY. If he never opened door A, this is his way to the map; one key is then left over.

Actors: 14 (water, 2 capstans, 3 bells, grating, 2 Floormasters, gate, switch, Boss Key chest, 2 pots).

### R6 Bilge (its own water; the way to the boss)

Reached at ebb through the door in the hold's floor. Watertight: the Tide does not reach it. It has one
pool's worth of water of its own and two chambers, A then B, with a weir between them. Flags: `bilge.a`,
`bilge.b`. A landing at the door, the weir's top and the boss door's ledge are all kerbs.

**P13 Drown the dead** (combat with the mechanic)
- Setup: three ReDeads stand on chamber A's floor, between the landing and the weir. A bare capstan
  stands on the landing. The floor is 3 m down; there is no way up from it.
- Sees: three ReDeads in a pit he must cross. Their screams overlap.
- Solution: let the sea in. Chamber A floods, the ReDeads are gone, and he swims over them to the weir.
  A strong player may jump down and fight instead; then he needs the water to get out again.
- Why: the Tide as a weapon. The player chooses.
- Support: TODAY once U1 to U3 pass. ReDeads carry `"when": {"not_flag": "bilge.a"}`.

**P15 Borrowed water**
- Setup: chamber B is dry and too deep to cross. A bare capstan on the weir moves the water from A to B.
- Sees: one pool, two pits.
- Solution: turn it. B fills. Behind him A runs dry and the dead stand up again. Swim B to the boss door.
- Why: the dungeon's rule in one picture: the water is never gone, only elsewhere. And the way back is
  now guarded, which makes the boss door feel final.
- Support: TODAY. The landing's capstan always brings the water back to A, whatever the state, so a
  player who returns from a Game Over can cross again.

Actors: 10 (2 waters, 2 capstans, 3 ReDeads, two Keese over B when it is full (U8 failed, no Octorok), 2 pots).

### R7 The Strongroom

The boss. Section 7.

### Puzzle count

15 puzzles and the boss. Three span rooms (P1, P2, P7 with P9), and P8 changes the hub from the bow.
All but P14 need only the water spike (U1 to U3) and things the docs already describe.

## 6. Keys, map, compass, Boss Key

Chest order in the manifest (a save remembers the stage's chests by number; fixed from the first release):
compass (R0), map (R1), key 2 (R2), key 1 (R3), the alcove's purple rupee (R3), Boss Key (R5), heart (R7), then
the shard chest. The order
changes from the build of milestone 3, so test saves need `reset_stage_save` once.

| Step | Room | Tide | What the player does | Gets | Opens |
|---|---|---|---|---|---|
| 1 | R0 | Flood | Arrives. Sees the full well. Goes down. | - | - |
| 2 | R2 | Flood | Swims to the torch. | - | - |
| 3 | R3 | to Ebb | Swims the sump, turns the pump, walks the sump. | Rupee, small key 1 | Door A or C |
| 4 | R2 | Ebb | Block, dais, switch. Sees the hatch covers. | - | The S gallery's gate |
| 5 | R0 | Ebb | (optional) The dry well. | Compass | - |
| 6 | R3, R2 | to Flood | Floods the hold, swims to the S gallery. | - | - |
| 7 | R4 | Flood | Beats the Bosun. Turns the capstan. | Capstan Bar | Every bare capstan |
| 8 | R2 | Ebb, to Flood | The lift. | Small key 2 | The other key door |
| 9 | R1 | Flood | (optional) The dry well. | Map | - |
| 10 | R5 | Flood, then both | Ballast, bells, chain well, back door. | Boss Key | The grating; the gate to R1 |
| 11 | R2, R6 | Ebb | Drops to the hold floor. Crosses the Bilge. | - | Boss door |
| 12 | R7 | own water | The Phantom Captain. | Heart container, Triforce Shard 4 | The way out |

After step 10 the bow is full, so the hold is dry: the Bilge's door is open without another trip.

### Why no order can lock the player out

**Keys.** Two small keys, two small-key doors (A: R0-R1, C: R2-R5). Key 1 needs only the free pump. Key 2
needs the Capstan Bar, and the Bar needs no key (the S gallery has a gate, not a lock). So both keys can be
had with no key spent. Whichever door he opens first, the other key is still reachable. The Boss Key lies
behind door C and the Bar. `check_stage` confirms the counts.

**The Tide.** Five rules, kept by the layout:

1. The Main Pump is free and reachable from the way in at both tides: N gallery, then a swim (flood) or
   net, floor, net (ebb).
2. From every place Link can stand in R2 he can reach the water or the floor: galleries by kerb or drop,
   the crane platform by the net and a drop, the shaft by its doorway. From there rule 1 applies.
3. A capstan that moves the Tide stands at gallery height or above, where the door out is dry at both
   tides (R3, R4, R5's landing and island). The lift's capstan is the one exception: it only floods, and it
   puts Link on a kerb.
4. No room with a floor-level door (R6, R7) holds a Tide capstan. So the hold cannot flood while he is
   behind such a door.
5. Rooms with their own water (R6, R7) have a capstan on the landing by their door. It works in every
   state and restores a crossable one.

**Other things that could strand him.**

- A save or a Game Over puts Link at R0 with all flags kept. Rule 1 covers it.
- The block resets when the room loads. The switch and both gates latch.
- No tide-dependent enemy has to be defeated. The Bosun stands on a dry deck. The boss's three Bubbles are
  each reachable in the state they exist in.
- Drops are 6 m at most. UNVERIFIED (U9): what such a drop costs in hearts. If it hurts, a 3 m crate goes
  under each drop.
- Gaps between galleries are 5.5 m or more. UNVERIFIED (U10): the port's jump button must not clear them.
  If it does, widen them.
- Bells: any wrong order only restarts the count.

## 7. The boss: the Phantom Captain

The Strongroom has its own water (flag `vault.flood`) and two capstans. The fight tests the three things the
dungeon taught: go up with the water, work at the bottom, go down with the water.

The room: a balcony at the door (y -14) with a capstan. A floor 5 m below, reached by a net. A gallery on
the far side with pots. In the middle, a walled well with an island and a second capstan beside it, as in
the bow. A treasure nook behind a grating.

The Captain is a ghost. Three **Bubbles** (burning skulls, the game's own enemy) moor him to the ship. He
cannot be fought until all three are out.

| Mooring | Where | How Link reaches it | Lesson |
|---|---|---|---|
| 1 | On the far gallery | Flood the room from the balcony. Swim across. | Up with the water (P5) |
| 2 | In an alcove at floor level | Drain. Climb down. Cross the floor past the crew. | Work at the bottom (P4) |
| 3 | At the bottom of the well | Flood, swim to the island, drain from there, drop in. | Down with the water (P10) |

**The crew:** two ReDeads and a Stalfos stand on the floor at ebb. Flooding sends them away, as in the
Bilge. They return with each ebb unless defeated. So the water is the player's rest: the pots on the
gallery are only reachable at flood.

**The duel:** when the third Bubble dies, the Captain (a Mighty Darknut) stands on the dry floor. If the
room is flooded at that moment, he comes with the next ebb. Once he is up and the room is dry, the
capstans lock ("A cold hand holds the bar") and it is a duel to the end.

When he falls, the nook's grating is gone: the heart container, and the shard.

Built in tiers. Each tier is a complete boss.

| Tier | The fight | Code | Size |
|---|---|---|---|
| 1 | Moorings, crew and duel, as above. | None for the fight. Bubbles carry `"defeat_switch"` naming a hidden switch; the Captain has `"when": {"flag": "moorings.cut", "not_flag": "vault.flood"}`; the crew `"when": {"not_flag": "vault.flood"}`; the grating `"when": {"not_flag": "captain.defeated"}`; the return warp waits `after` the heart chest. | TODAY once U1 to U3 pass |
| 2 | The Captain uses the Tide himself, below. Time-boxed to two days. | A boss behaviour in the runtime. | M |
| 3 | A see-through look while faded, an intro scene, a health bar. | The intro scene is TODAY (camera and fade steps). The rest is unknown. | L, optional |

Tier 2, phase by phase:

| Phase | Starts when | What he does | How Link answers |
|---|---|---|---|
| 1 Duel | The moorings are cut | The ordinary Mighty Darknut. | Parry. Cut the armour off. |
| 2 Flood tide | Health at 2/3 | He raises a hand. The room floods. He fades. Octoroks rise. | Swim to a capstan and drain the room. He returns as he was. |
| 3 Spring tide | Health at 1/3 | He floods the room again and unlocks the well: a fourth Bubble burns at its bottom. While it burns he will not return. | The chain-well move, under fire. |

Built (milestone 9) as `"boss": {"room": 7, "actor": "captain", "flood_flag": "vault.flood", "well_flag": "spring.cut"}`.
Steps 1 and 2 are as planned; step 3 is done without hiding him (results under the build order). The plan was:

1. Find the Captain's live actor and read its health each game step (30 Hz). Needs the Darknut's offsets.
2. At each threshold set the flood flag once.
3. While the flag is set, **hide** him instead of deleting him: no draw, no attention, no collision
   (`mod_actor_attention.*` has the attention part). Today's `when` would delete him and bring him back
   whole; that is the one thing tier 1 cannot do.
4. Save states: phase goes into the stage's state section, or the duel restarts on load (fine at first).

The risk is step 3 on a native Darknut (it may keep attacking while hidden). If two days do not solve it,
ship tier 1.

Tier 1 fallbacks: if a Bubble will not stay in its alcove or well (UNVERIFIED, U11), the moorings become
three soul jars: v3 pots with `broken_flag`. Pots have no `defeat_switch`, so the Captain then needs
NEW (S): a `when` that takes a list of flags (`story_world_manifest.h`, where `quests` already takes a list).

Actors: 16 (water, 2 capstans, 3 Bubbles, hidden switch, 2 ReDeads, Stalfos, Captain, grating, heart
chest, shard chest, and for tier 2 the fourth Bubble and one Octorok in place of the gallery's 2 pots). The
room is full.

## 8. Rewards

- **Heart container:** one, in the nook. It raises the hearts of the player's real save and stays when
  the mod is off. The package description says so.
- **Triforce Shard 4:** in the big chest beside it. NEW (S to M), unchanged from the first design:
  1. (Built as `"item": "triforce_shard_4"`; the one-per-package check is not built.) A mod-stage chest item `"triforce_shard"` with `"shard": 4` (item 0x64; shards are 0x61 to 0x68,
     `tools/rando/twwhd_rando/logic/GameItem.hpp`). The chest gives the game's own item with its own
     scene, so the save is set as the original chest sets it. Check refuses a shard outside 1 to 8 and
     more than one shard chest per package.
  2. The hold's own chest (`PShip` room 2) must not give it too: while the package is on and the player
     has no Shard 4, that chest is not created, or is created open.
  3. A player who already has Shard 4 gets only the heart container.
- **Way out:** a return warp in the nook, `after` the heart chest, to `PShip` room 2. If returning there
  misbehaves, to the stage's `entrance` at sea.
- **Optional quest text** (Story Notebook): steps on the way in, the Capstan Bar, the Boss Key, the
  Captain's fall and the warp. Last of all.

## 9. Build order

Milestones 1 to 3 are done and kept. Each new one is playable on its own and ends with `check_stage`
clean and a screenshot per room.

| # | Built | Playable slice | Settles |
|---|---|---|---|
| 1-3 | Done: R0, R1, R2's shell, stairs, door A, the map chest, v3 actors in the stage. | Walk in, find a key, open a door. | Entries, saves, doors, v3 in a stage. |
| 4 | **The Tide spike, in R0 only.** The well cut into `gun_deck`. The `water` and `capstan` models. One water sheet, one capstan (temporary, on the deck). | Stand by the well and pump it full and dry. Swim in it. Save, die, load a state. | U1 to U5. Chooses plan A, B or C. One day. Nothing else starts before this. **Done: plan A (results in section 2).** |
| 5 | **Act 1.** R2 rebuilt (floor at -14, four galleries, nets, crane platform kept, pit and hookshot target removed). R3 with the pump and the sump. R0's well gets the compass, R1 its well. The temporary capstan goes. | Arrive, swim, pump, key 1, map, compass. Both wells. | Steps 1 to 5. The hub's two states. U9, U10. **Done, except the R1 south doorway (comes with R5); results below the table.** |
| 6 | **Act 2.** The dais, block, switch and gate. Stalfos and Keese by tide. Hatch covers. R4, the Bosun, the Capstan Bar, R4's capstan. | Up to holding the Bar. | Steps 6 and 7. U6, U8. The mod item and its chest. **Done, except the Bosun duel itself and the hatch covers' use (R5); results below the table.** |
| 7 | **Act 3.** The lift. R5 with all four puzzles. Door C, the back door, the Boss Key. | Up to holding the Boss Key. Both key orders. | Steps 8 to 10. Bell flags. **Done, except door C opened with a key and both key orders in one run; results below the table.** |
| 8 | **The end.** R6. R7 with boss tier 1, the heart chest, the shard chest (new code, section 8), the hold's chest held back, the warp. | The whole dungeon from a fresh save, and from a save that has Shard 4. | Steps 11 and 12. U11. Every softlock rule of section 6, tried on purpose. **Built; parts played, results below the table.** |
| 9 | Boss tier 2. Two days at most. | Each phase, a death and retry, a save state mid-fight. | The hide on a native Darknut. **Built without the hide; the phases played with the test aid, results below the table.** |
| 10 | Polish: the game's own water look (U5), the crane (U7), bell sounds, intro scene, quest text, shader template (`shaderprep.py stage-template`), the grapple-pull hook. | A full run with and without the grapple-pull mod. | Looks only. **Partly done; results below the table.** |

**Milestone 5 results (played with the mod-hooks build):** at flood Link walks off the N gallery and swims
13 m across the hold; the map opens at the bottom of R1's dry well; he swims to R3's alcove and opens the
purple rupee; the Main Pump drains the hold, the sump and R0's well and fills R1's; key 1 opens at the dry
sump's bottom, and the compass in R0's dry well. **U9 passed:** the 6 m drop from a gallery to the dry floor
costs no hearts. Also played: Link swims onto the W gallery's kerb and walks up onto the gallery; he climbs
both of the hold's nets from the floor onto their galleries, and out of R0's dry well. **U10 passed:** a running
jump from the S gallery's corner does not reach the E gallery's kerb 6.3 m away; he falls to the floor. Running
off the N gallery at ebb, the 6 m drop carries him almost 10 m: he landed 35 units short of the W gallery's
floor-level side, which is harmless (both have nets), but keep 10 m between a high place and anything below it
that must stay out of reach (the crane platform to the S gallery is 6 m; by the time Link stands on the crane
platform the S gallery is open anyway). Two rules for nets: collision is one-sided, so a net must face the side
Link climbs from, and he climbs over its top only with no wall behind it (the wall behind is left open into a
closed hollow: the kerb's inside, or a 1 m recess behind a well's net). Changes from the design, all in the build: the wells and the sump are 4 m deep and
their chests are hidden under the water, because a chest keeps about 3 m clear above it; the alcove's chest is
one of the stage's own chests, which now also hold red, purple and orange rupees (a v3 chest in a mod stage
spawns but is not drawn); dry surfaces use plank and beam materials (the kit's `trim` is a blue wave pattern
that reads as water).

**Milestone 6 results:** at ebb Link grabs the block (A), pushes it out of the lane and against the dais,
climbs block then dais, and steps on the switch: `hold.gate` latches and the S gallery's barred gate goes.
The dais cannot be climbed from the floor on its own. At flood, through the open gate and the vestibule, the
door takes him into R4. R4's capstan says "It wants a bar" without the item; given the bar, Link holds it up,
and the capstan then drains the hold and reloads R4 at its door (the flag shows ebb). The two Stalfos come
with the ebb and fight. U6 passed, U8 failed (two Keese instead of the Octorok). Not played: defeating the
Bosun (the `give` was tried through a test talk; a stage Darknut's `then` runs the same actions), and the
whole route from a fresh save in one go.

**Milestone 7 results:** the lift works: with the bar, the shaft's capstan floods the hold and reloads R2 at
the kerb; Link climbs the shaft's net to the crane top and gets the Open prompt at key 2's chest. In R5 the
landing's capstan floods the bow and the island's capstan drains it; Link drops into the chain well, walks
out through its gap onto the tank floor, and climbs the net back to the landing. The bells rung 2, 3, 1 set
`bells.done`; a wrong bell clanks and resets the count. The grating blocks the E arm until then and is gone
after; the chest behind it gives the Boss Key. The back-door switch, inside the niche before the chest, opens the gate, the stairs climb to y 0,
and the doorway takes him into R1. Changes in the build: R5 is 22 x 22 m (x 15..37, z -33..-11) and the
chest stands in a niche east of the E arm, since a world object must stay clear of chests and start points;
the three bells share one model, with their studs on plates in the room (a package holds at most 8 models);
the grating is a cage of solid bars used as its own collision mesh (a simple `box` collision is centred on
the actor and goes through the floor). Not played: door C opened with a key (a test chest in R2 gave no Open
prompt; door A's lock is the same code and was played in milestone 2), both key orders in one run, and the
Floormaster fights (they render bright magenta, and their grab is refused). Found: arriving in R1 by the back
door puts Link beside the two ReDeads, which grabbed him; milestone 8 should move them or the doorway.

**Milestone 8 results:** R6 and R7 load with every world object placed. Played: the door in the hold's floor
(at ebb) into R6; with A flooded Link swims from the landing over the ReDeads' pit to the weir; with B flooded
the Keese hang over it and the boss door stands beyond; the Boss Key opens the boss door into R7; R7 dry
(crew on the floor, Bubbles on the far gallery) and flooded; the Captain (a v3 Mighty Darknut) appears once
`moorings.cut` is set; the nook's heart container raises the hearts; the shard chest gives Triforce Shard 4
with the game's own scene; the warp waits for the heart chest and then takes Link to the stage's entrance at
sea. Changes in the build: R6 moved to z -16..-8 so its door clears the hold's W gallery (the door is in R2's
west wall at z -14..-11); A's floor is 3.5 m down and B is 5.5 m across; nets from A to the landing and from
B to the weir mean a fall into a dry pit never strands Link; R1's ReDeads moved to the north bunks, away from
the back door. New runtime: chest items `triforce_shard_1` to `triforce_shard_8` (docs/mod-stages.md), and the
hold's own chest held back (PShip's chest 23, Shard 4): while the package's chest holds the shard and the
player lacks it, the save-record hooks open that chest's bit as PShip loads and clear it before the record
goes back into the save. Played: the log shows it open on entry, cleared for the save on leaving, and the
record closed once Link has the shard. Seen only in the log, not on screen: the chest itself standing open
(it lies beyond the broken planks). Not played: the
capstans of R6 and R7 by hand (the same talks as R5's, set by flags in the tests), killing the Bubbles (U11),
the Captain's fight and his defeat lifting the grating (the editor can't set a defeat flag), the capstans'
lock during the duel, and the whole dungeon from a fresh save in one go.

**Milestone 9 results (boss tier 2):** built as the stage's `boss` (docs/mod-stages.md, "Boss rooms";
`mod_stages_boss.cpp`). The hide of the plan is not needed: the Captain leaves with the water through his own
`when` (`not_flag: captain.away`), so the game deletes him, and when he comes back he is given a new copy and the
health of his phase. Played with the test aid that sets an enemy's health (WWHD_TEST_ENEMY_HEALTH): at 19 of 30
the room floods and the Octorok rises (made mid-fight it stays until the drain; U8's false defeat was an
Octorok made with its room, which can still happen when a flooded room loads: then it is simply gone); drained, he comes back with 20; at 9 the room floods again and the fourth
Bubble burns in the well; drained, he stays away; with the well's flag set he comes back with 10. Link floats to
the surface and swims when the water comes in around him. To make room the gallery's two pots go, and there is
one Octorok, not several. The capstans lock only while the Captain is in the room (`captain.up`), so in phase 3
Link can flood again to reach the well from the island. Not played yet: the fight itself by hand (parry, the
armour, which comes back whole after a flood), killing the fourth Bubble (the test aid's health 0 is not a
defeat), the Octorok seen in the water, a death and retry, and a save state mid-fight (the phase flags are in the
save; the health of a copy in a state is kept as it is).

**Milestone 10 results (polish):** done: the quest text (the journal's quest "The Drowned Decks", five
steps: the entry, the Bosun, the Boss Key, the moorings, the heart; done at the warp); the intro scene
`captain-rises` (a fixed camera on the Captain and his two lines, started by the moorings switch, which may now
have `then`: docs/mod-sdk-v3.md); the bell sound (scene `bell-ring`, a short demo step that plays the game's
chime at Link, run by every bell's talk); the crane (P14: model and grapple point, loaded as a target); the
shader template (see below). Played: quest step 1 set by the entry; the intro scene's frames; the bell scene
plays and ends (captures are muted, so the sound is not heard). Not played: the swing from the crane by hand,
quest steps 2 to 5 on a real run, the intro started by real Bubble kills, a full run. After the first playtest: the Pump Room's doorway was cut 2 m south of its door (a black hole beside it), and every doorway now has a wooden frame on each room's side (the walls are planes, so at a slant the hole's edge showed the next room, undrawn behind a shut door, as a black sliver). Deferred: the game's own
water look (U5: the shoreline water is sea-only and porting it is new runtime code; the opaque sheet stays), and
the grapple-pull hook for Octoroks (it lives in `combat.cpp`, which another change is editing now).

**Milestone 10, second playtest (feedback: glitches, silent puzzles, the reload):** found with a scripted replay
(warps to each puzzle, timed stick and A, every 10th frame dumped into contact sheets) and fixed:
- The walls used the kit's `test_kabe_v_2_`, whose `B_ItaNuke` board-hole mask drew jagged black holes on every
  wall and dais side; walls now use the floor's plain planks (`kaizokusen_v_2_`).
- Each doorway's frame stopped 0.1 m inside the 3 m opening, so the sliding door cut through it and its edges
  flickered; the frames are now flush with the opening (`make_rooms.py`, `wall()`).
- The rooms were bare boxes drawn at full brightness. They now have vertex colours (walls darken towards their
  foot, undersides and ceilings are darker), hull ribs every 3 m on tall walls, joists under the ceilings,
  cannons with gunports on the Gun Deck, a mess table and barrels in the Crew Quarters, battened crates and
  barrels in the Bosun's Store, and the Main Pump's machinery in the Pump Room: a hooped pump cylinder, a
  rocker, a suction pipe down into the sump and a delivery pipe under the ceiling to the hold. The package
  already declares the 8 models it may, so all of this is room geometry (`make_rooms.py`). The capstans are
  modelled anew: an iron foot with pawls, a ribbed drum between iron bands, a drumhead with bar sockets.
- No pump or capstan reloads the stage any more. `assets/make_tide_scenes.py` gives each of them a 5 s scene: a
  stand-in copy of the room's water (`<water>-anim`, a mod actor, since a demo cannot move a static world object)
  rises or sinks under a fixed camera, with pouring water and the solved chime. Flags that hide water are set
  before the scene, those that show water after it; `when` is checked live in the current room. Capstans that move
  the same water the same way share a scene (16 scenes per package).
- The dais switch cuts to the gate it opens, with the shutter sound and the chime (scene `hold-gate-opens`, an area
  trigger naming the stage's game name `Zqrd46f`, since scene triggers don't take `stage:<id>`).
- The two gates are no longer the game's rotating gate (`"actor": "door"`). That gate is about 1.5 m wide, so Link
  walked round it in a 3 m doorway; and once open it still stopped Link coming from the side its leaf swings to
  (replays, Link traced: the Bow's back gate let him down from the stairs but not up, the hold's let him into R4
  but not back out), with the gate created open or opened in front of him. Each gate is now the grating's model
  flattened into a 2.9 m barred panel (`scale` 1.2, 1, 0.1, its own collision), shown while its switch's flag is
  unset (`when: {not_flag}`, checked live). A world object may not stand within 3 m of a door, so the hold's gate
  moved from the vestibule's mouth (2 m from R4's door) out onto the kerb, and the vestibule's walls with it.
  Verified by replay: both gates stop Link while shut, and he passes both ways once each switch is pressed.
- Each bell swings and strikes its own count (2, 3, 1); a wrong bell clanks (`bell-clank`); the last bell shows the
  grating going. The wrong-bell line no longer sounds like a timer: "Clank! A sour note. The tune is broken. Start
  again from the first bell."
- Signs: at the Gun Deck arrival (the pumps move one sea through the ship) and inside the Bow Tank door (ring the
  bells in the order of the hatch covers).
- Keese: the hold's hang from two new cross-beams (visual only), the Bilge's at its ceiling.

If the spike fails on every plan, stop and ask: the design depends on the Tide.

## 10. Open questions

1. Does the Ghost Ship vanish once its chest is opened? If so, players who have the shard need a second
   way in. Proposed: an entry at sea near Diamond Steppe (TODAY). Still to be checked in the game.
2. Black, opaque water for the first version: fine? The game's own water look is small new code (U5).
3. R2's model is rebuilt and its floor drops 6 m. Test saves in the dungeon must be reset once. Fine?
4. The Capstan Bar lives in the Delivery Bag's mod pages, not on the item screen. Fine?
5. The mini-boss is a plain Darknut duel with no water. Keep it as a breather, or give it a pool?
6. Flooding the Strongroom mid-duel is blocked in tier 1 (the capstans lock). Or should it stay allowed,
   at the price that the Captain returns whole?
7. Is a heart container the right reward, given it is permanent in the real save?
8. Eight rooms, two more than are built. Is that the right size, or should the Bilge fold into the hold?
