# The Keepers of Greatfish (design)

Status: all seven milestones built and played in test runs (`examples/guest-mods/greatfish-keepers`): the
ruined house front, graves and charm pots on the beach; the Elder's House (R0), the Storehouse Cellar (R1),
the Drying Loft (R2) and the Tide Tunnels with the sea cave (R3); the Keepers' Shrine with the mural and the
chime (R4), the Offering Hall with the charm basin and the Mariner's Charm (R5), and Jabun's Chamber with the
Keeper's Seal, the last tablet and the warp home (R6). Not yet driven in a test run: bombing the boulder and
the barrel, the small-key door, the R2 push, the chuchus, the map screen, and one whole play from a fresh save.
The Outset side (the dungeon in Jabun's cave) is on hold; this plan only
leaves the Keeper's Seal and the last clue pointing at it.

Built with [mod stages](mod-stages.md) and [SDK v3 actors](mod-sdk-v3.md), as the
[Ghost Ship dungeon](ghost-ship-dungeon.md) is. Rules: no new characters, only the game's own actors and
our own generated models, nothing from the game in the package. The package needs the Story Notebook and code
mods (the clues are talks, and the island props are v3 actors).

Support labels as in the Ghost Ship plan: **TODAY** (works per the docs or the Ghost Ship's findings),
**UNVERIFIED** (must be tried in the game first), **NEW (S/M/L)** (runtime code).

## 1. The story the island tells

Greatfish was the home of the **Keepers**, a fishing village that tended Jabun's waters. They lived on the
cliffs, kept their stores in caves under the island, and sang to Jabun from a shrine above his pool. Ganon's
storm broke the island. Jabun fled through an old sea tunnel to his "second home" (Outset). The Keepers sealed
the shrine, buried their dead and left by boat. One boat didn't make it.

The player never meets a Keeper. Everything is told by what they left: graves, half-packed stores, a mural,
three engraved stones, a seal left on an altar.

## 2. When it opens

| Part | Opens | Why |
|---|---|---|
| The surface props and graves | First visit (after Forest Haven; the island is already ruined) | Nothing to gate |
| The Elder's House and the cellar | First visit | A first taste on the way to Quill's scene |
| The Tide Tunnels beyond the boulder | Bombs (Tetra's ship) | The same item opens Jabun's cave on Outset, so both caves open at the same point of the story |
| Shrine, Offering Hall, Jabun's Chamber | After the tunnels | |

## 3. Map

One mod stage, `keepers`, template `Cave01` (it has all four door models), lit like Greatfish
(`"light": {"stage": "sea", "room": 23}`). Kits: the house from Greatfish itself (sea room 23), the cellar and
loft from the Rito Aerie's rock-cut rooms (`Atorizk` room 0: rock wall `A_iwakabe_a_v`, stone flags
`Q_hasi_yuka_v` underfoot, worn planks `Q_ki_v` for wood),
Jabun's Chamber from Jabun's cave on Outset (`Pjavdou`), so the player sees the same rock later on Outset.

**Only one room may use a sea room as its kit.** A sea-room kit brings that island's particle scene with it;
when a second room with the same kit loads (a joined room, a room behind a door, or the same stage loaded
again by an exit) the game stops on its assertion `d_particle.cpp:1977 i_no != mSceneNo`. R0 keeps sea room 23;
every other room uses a kit from an ordinary stage.

```
SURFACE (sea room 23)
  house front on the beach ──► R0   cliff-foot sea cave (swim in) ──► R3
  graves, wrecked boat, pots         boulder on the shore path (optional view)

B1                     B2                              B3
R0 Elder's House ─hole─► R1 Storehouse Cellar ─d─► R2 Drying Loft
                           │                         (push-block climb)
                           d
                           ▼
                        R3 Tide Tunnels ══ boulder (bombs) ══► R4 Keepers' Shrine ─K─► R5 Offering Hall
                         (sea-cave exit)                        chime puzzle              │ slab (charms)
                                                                    │ slab (chime)         ▼
                                                                    ▼                  Mariner's Charm
                                                               R6 Jabun's Chamber ──warp──► surface
 d plain door   K small-key door   ══ blocked passage   slab: our own stone slab shown until a flag is set
```

## 4. Rooms

| Room | What it is | Storytelling (props) | Play | Reward |
|---|---|---|---|---|
| **R0 Elder's House** | Dug into the south hill; all that is left outside is its wooden front on the beach, whose doorway is the way in | Overturned table and stools, the shelf toppled, nets on the wall, a cold hearth | Clue 1 on the hearthstone. A broken floor: a hole drops Link into R1 | Small chest: red rupee |
| **R1 Storehouse Cellar** | Rock cellar under the house | Rows of pots and crates left half packed, a ladder that ends in nothing (the house above is gone) | Pots (one holds Charm 3). Door on to R2 and R3 | Small key chest |
| **R2 Drying Loft** | A high cave where fish were dried | Racks of rope with nothing on them | Mini puzzle 1: push the block under the ledge, climb it, reach the loft | Small chest: purple rupee, Charm 4 in a crate on the loft |
| **R3 Tide Tunnels** | Low wet tunnels open to the sea at the cliff foot | Wrecked oars and a smashed boat wedged in the rock | Swim the flooded stretch, keese and chuchus. A boulder (bombs) blocks the way on. An exit to the sea is the second way in and out | Charm 5 in a barrel (bombs) |
| **R4 Keepers' Shrine** | A carved hall over Jabun's pool | Offering pots, torches burning since the storm, a mural | Clue 2 (mural). Mini puzzle 2: the chime (section 6). Small-key door to R5 | Opens R6 |
| **R5 Offering Hall** | Where the village left its gifts | A stone basin, rows of tiny charm hooks, all empty | Bring the 5 Keeper's Charms to the basin | The Mariner's Charm behind the slab |
| **R6 Jabun's Chamber** | The great pool where Jabun lived | Rock worn smooth by a huge body, a ring of shells, an altar | Clue 3 (tablet). Take the Keeper's Seal from the altar | Keeper's Seal; orange rupee chest; return warp to the surface |

Seven rooms of the stage's 16. At most 16 actors per room; the busiest (R4) needs about 10.

## 5. Clue chain

| # | Where | What it says (draft) | What it teaches |
|---|---|---|---|
| 0 | Surface, the graves (3 stones) | "Here rests Oru, who sang to the Great Fish at dawn." / "…at noon." / "…at dusk." | The three singers, and their order (dawn, noon, dusk). Plants the chime answer |
| 1 | R0 hearthstone | "When the sky broke, we sealed the songs below. Only those who know the hours may pass." | There is something below, and a puzzle about "the hours" |
| 2 | R4 mural | Three fish swimming: one with the sun rising, one under the high sun, one with the setting sun; under them, the Great Fish swimming through a tunnel under the sea to a small island with a single tree | The chime order (again, for players who missed the graves), and a second island |
| 3 | R6 tablet | "The Great Fish has left for his second home, where the Hero's grandmother watches the sea. Take the Keeper's Seal. Below his new house there is a hall older than ours." | Outset, Jabun's cave there, and a hidden hall. The Seal is the key |

The last clue is the hook for the Outset dungeon: when that is built, a seal stone in Jabun's cave on Outset
asks for the Keeper's Seal.

## 6. Mini puzzles

| Puzzle | Room | How it plays | How it is built | Support |
|---|---|---|---|---|
| **The climb** | R2 | A stone block at the foot of a 3 m ledge; push it under the ledge and climb (a block is 1.5 m; the ledge has a 1.5 m step) | `game:push-block` | TODAY (the Ghost Ship's milestone 6) |
| **The chime** | R4 | Three fish stones around the pool. Check them in the hours' order (dawn, noon, dusk). Each right one hums; a wrong one resets all three ("The stones fall silent"). The third opens the slab to R6 | Static mod actors with talks. Each talk has `when` the previous flag is set and sets its own; the fallback talk clears all three. The slab is our own stone model shown `when not_flag chime.done` | Works (U1 answered) |
| **The charms** | Whole stage | Five Keeper's Charms lie in pots, crates and a barrel (surface 2, R1, R2, R3). Offering all five at the R5 basin opens the slab in front of the Mariner's Charm | Breakable props drop `item:keeper-charm`; the basin is a chain of five talks (`charms.1` .. `charms.5`), each taking one charm | Works (U2 yes; U3 no, hence the chain) |
| **The boulder** | R3 | Bombs open the way to the shrine | `game:boulder` | TODAY. It comes back when the room loads again, so R3 also gets a one-way ledge back from R4 so the player never has to bomb it twice |

## 7. Treasures and items

| Treasure | Where | How |
|---|---|---|
| Red rupee | R0 | stage chest |
| Small key | R1 | stage chest |
| Purple rupee | R2 loft | stage chest |
| Orange rupee | R6 | stage chest |
| Mariner's Charm (faster salvage, see [Equipment](equipment.md)) | R5, behind the charm slab | an altar's talk, `give equipment:mariners-charm`. No heart container: there is no boss |
| Keeper's Charm ×5 | surface ×2, R1, R2, R3 | mod item, from breakable props |
| Keeper's Seal | R6 altar | mod item with `hold_up` and a held model; given by the altar's talk. Kept for the Outset dungeon |

Chests are numbered in manifest order and the save remembers them by number: new chests go after these.

## 8. The surface (sea room 23)

v3 actors on the island itself, so the outside already tells the story before Link goes in:

| Prop | Where | |
|---|---|---|
| Three Keeper graves (our model, with talks) | On the slope above the ruined house | Clue 0 |
| `piece:shipwreck-bow` | In the shallows off the beach | Dropped: no spot clear of the island's rocks |
| Pots ×2 (Charms 1 and 2) | Beside the ruined house, and up on a ledge reached by the Deku Leaf | Rewards looking around |
| An overturned drying rack (our model) | Beach | Dropped (model budget) |
| The Elder's House front (our model, Greatfish's own materials) and its doorway entry box | On the beach against the south hill, by the wrecked boat | Into R0 |
| Sea-cave entry box | Cliff foot, swim in | Into R3 (and R3's exit back) |

Keep clear of the game's own Hidden Chest, the Beedle shop's mooring and Quill's scene spot.

### What the survey found (milestone 1)

Sea room 23's origin is (-200000, 0, 0). Greatfish is a ring of broken rocks; Link can only walk on the
south-west islet: the beach (the start point, -201600 / 3000, sand at y 0 to 2), the grassy terrace north of it
(y 4 to 7, with dead trees) and the south hill (y 6 to 10). The other rocks, the summit with the collapsed house
included, are slide slopes: Link placed on them slides into the sea, so no way in can be up there. The room has
one start point (0); every exit back to the island lands on the beach there.

The house front stands on the sand against the south hill at (-203500, 60, 2860), facing north; its doorway
box is at (-203500, 85, 2857). Placement needs it 50 units clear of the hill's cliff and of the wrecked boat's
collision to the west (a first try 30 units further west and south was refused).

### What milestone 2 found

- **The hole** is an open shaft from R0's floor down through R1's ceiling, with the two rooms joined
  (`"joins": [[0, 1]]`): Link simply falls 8 m into the cellar, no fade. A first try made the hole an exit to a
  `"start": "fall"` spawn of the same stage; that loads the stage again, which stops the game on the particle
  assertion above (with a sea-room kit at least). The way back up is the ladder that ends at the rock: there is
  none, the way on is the door.
- **R1 to R2 door** (plain, x 4, z -3, `"angle": 270, "rooms": [1, 2]`): it opens with A from about 0.6 m; from
  1.2 m A does nothing, and walking into it at an angle only slides Link along it.
- **The climb:** Link runs up onto the block (1.5 m) without A; the ledge is 1.5 m above the block's top, the
  same step. The block starts at x 725 and stops against the ledge after two pushes east (x 1025). The pushes
  were not driven in a test run: the scripted stick follows the camera, and holding A in a script makes Link roll
  about. The Ghost Ship's milestone 6 pushed the same `game:push-block` on a mod stage's floor. To check in a
  playtest. A block pushed into a corner comes back when R2 loads again (leave by the door and come back).
- Chests: R0 red rupee (0), R1 small key (1), R2 purple rupee (2). Both new ones opened in the game.
- The crack exit lands at sea room 23 point 0, on the beach by the house.
- **Look pass:** `game:shelf` draws only its shadow in this stage (a dark rectangle on the floor), so the
  shelves are our own planks in the room models: the Elder's shelf fallen on its face, a bare rack in the
  cellar. `Q_ki_v` on a floor reads as marble with a grid of seams; the cellar and loft floors are stone flags
  (`Q_hasi_yuka_v`). Rock ceilings must tile both ways (`ceiling(..., tile=True)`), or one band of the texture
  is stretched across the room and reads as planks. The house front's thin posts stretched Greatfish's trunk
  texture into green stripes; they are planks (`kowarewd_v`) now.

### What milestone 3 found
- **The sea cave is on the north-west rock's south face**, not the south hill's cliff foot: the villagers'
  routes (RPAT 24 and 28) run along nearly every cliff foot at y about 16 and refuse any model within 110 units
  under 300 units of clear air. Of 73 sampled cliff spots, (-202948, 8, -258), turned -86, is clear. The mouth
  is our own rock lumps round a dark opening (`sea-cave`, a kit model with sea 23's materials), at most 0.6 m
  deep so it stays off the route. Its entry box sends Link to R3 point 4 on the shingle.
- **An exit box takes whole floor triangles by their centre.** A large floor quad whose triangle centre falls in
  the box makes the whole quad an exit: the first shingle sent Link back to sea the moment he walked off his
  spawn. The shingle is two quads now, a 1.2 m exit strip at the mouth and the rest.
- **Water is our own 4 x 4 m `water` sheet with `col_water`** (its own dark sea-green PNG), one actor scaled
  5 x 3 over the chamber, inside its walls. A sheet that reached over the channel ramp (alone, or the chamber
  sheet stretched to cover it) failed to create ("create failed ... retry deferred until room reload") and Link
  walked the pool floor. Not the scale: the Ghost Ship's 5.5 and 2.75 work. Keep water sheets clear of sloped
  ground. The channel ramp up to the shingle is dry.
- Played: in by the sea cave (R3 point 4), swim in the pool, out over the shingle to sea 23 point 0; in from
  the cellar door (R1 to R3) and keese attacking in the passage. Not driven in a test run: bombing the boulder
  and fighting the chuchus.

### What milestones 4 to 7 found
- **No heart container**: the caves have no boss, so the R5 reward is the Mariner's Charm, given by an altar's
  talk (a new action, `give equipment:<slug>`). A chest can't hold gear yet.
- **Talks**: at most 3 lines (2 breaks) and 240 bytes, or the package is skipped ("invalid actor dialogue").
  The box is about 49 characters wide and does not wrap, so the text is wrapped by hand at 48.
- **Mod statics with mesh collision are refused near doors and through walls.** The slabs use cylinder
  collision (radius 180, height 360, solid) and stand 0.5 m off the wall.
- **The big chest opens only from about 90 units** in front of its centre.
- **The surface shipwreck bow was dropped**: every spot off the beach conflicts with the island's own rock
  objects.
- R4 and R5 use the Rito Aerie kit with its carved stone (`Q_horimono_v`) on pillars and door frames; R6 uses
  Jabun's cave rock, tiled 8 m on the ceiling so its light streaks don't form a grid.
- The Seal, the chime, the basin chain and the warp home were each driven in test runs with
  flags preset by the editor's `set_flag`, not in one play through.

## 9. Models (8 per package)

| # | Model | Used by |
|---|---|---|
| 0 | `house-front` | the Elder's House front on the beach (a kit model with Greatfish's materials) |
| 1 | `water` | the sea water in R3, the shrine pool (R4) and Jabun's pool (R6) |
| 2 | `sea-cave` | the sea cave's mouth on the north-west rock |
| 3 | `stone` | the three graves, the three chime stones, the R0 hearthstone and the R6 tablet (scaled) |
| 4 | `slab` | the chime slab (R4) and the charm slab (R5) |
| 5 | `altar` | the R5 basin and the R6 altar |
| 6 | `seal` | the Keeper's Seal held model |
| 7 | `mural` | the R4 mural (clue 2) |

The Keeper's Charm has no model, only its icon (`keeper_charm.png`): it is never held up. The drying rack was
dropped, and so was the surface `piece:shipwreck-bow` (milestone 4 to 7 findings). All of these have their own generated textures
except `house-front` and `sea-cave`.

Room ground models are not counted: they are generated by `assets/make_rooms.py`, as the Ghost Ship's are.

## 10. Questions to settle in the game

| # | Question | If it fails | Answer |
|---|---|---|---|
| U1 | Can a talk clear flags set by other talks (the chime's reset)? | Drop the reset: wrong stones just don't hum, and only the right order sets the next flag | **Yes**: the wrong stone's talk sets `chime.1` and `chime.2` false. |
| U2 | Do breakable props drop mod items in a mod stage and on sea room 23? | Put the charms in stage chests instead (rupee chests become charm chests) or give them by talks on small objects | **Yes**: pots, crates and barrels with `drops` give `item:keeper-charm`, on sea 23 and in the mod stage. |
| U3 | Can a talk's `when` ask for an item count (5 charms)? | Five flags, one per charm, set by the props' `broken_flag`; the basin asks for all five | **No**: `when` has `item` (owned), `flag` and `not_flag`. The basin is a chain of five talks, `charms.1` .. `charms.5`, each taking one charm (`take`). |
| U4 | Does an entry box at the ruined house's door work while Quill's first-visit scene can play? | Move the box a step inside, or condition the box's place on after the scene | Answered in milestone 1 (the box sits in the doorway). |
| U5 | Does Jabun's cave (`Pjavdou`) work as a kit for a room of another template? | Use a sea-cave kit for R6 too | **Yes**: R6 uses `Pjavdou` room 0 (`SC_00_iwakabe_B_v`) in a `Cave01` stage. |

## 11. Milestones

| # | Milestone | Done when |
|---|---|---|
| 1 | Survey: capture sea room 23 (the house door, cliffs, beaches, the game's own chest and scene spots); stub package with R0 and its doorway entry | **Done.** Link goes from the doorway into the Elder's House and back out to the beach |
| 2 | R1 and R2: the hole, the cellar, the small key, the push-block climb | **Done**, except that the push itself was not driven in a test run (see below). Both chests open, the door opens, the crack leads out |
| 3 | R3: tunnels, water, enemies, boulder, sea-cave entry and exit | **Done**, except that bombing the boulder was not driven in a test run. In by the sea cave and out over the shingle; in by the house, the hole and the cellar door |
| 4 | R4: mural, chime puzzle, slab, key door (U1) | **Done**, except the small-key door was not driven in a test run. Dawn, noon, dusk sets `chime.done`, the slab goes and the way to R6 opens |
| 5 | R5 and the charms (U2, U3); surface props and graves | **Done**. Charms drop from pots on sea 23 and in R1; the fifth offering moves the slab. The reward is now the Mariner's Charm (was a heart container) |
| 6 | R6: Jabun's Chamber, the Seal, clue 3, the return warp (U5) | **Done**. The altar gives the Seal (held up), the tablet talks, the warp pad leaves to sea 23 point 0 |
| 7 | Polish: dungeon map, shader template, a full playthrough from a fresh save at the bombs point | **Partly**: map title and room floors set, look pass over every room. The full fresh-save play is left to the user's playtest |
