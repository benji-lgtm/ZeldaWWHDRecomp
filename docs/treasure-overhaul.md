# Treasure and Reward Overhaul: audit and proposal

Every proposed change below has an id (TR-nn, TC-n, RG-n) so it can be approved, edited or rejected on its own.

## Status (2026-12-04): first phase approved and built

The user approved the roadmap's first table (section 14) and TR-03 with the clue. Decisions: Tingle does not
decipher (travel-tingle's free deciphering is part of the restoration, so the main-story economy below holds). The
Ghost Ship keeps its new Heart Container; Greatfish no longer has one (no boss there): 21 hearts at full completion
(see "More than 20 hearts").

Built-in mod **Treasure overhaul** (`treasure-overhaul`, Gameplay, `WWHD_MOD_TREASURE=1`, off by default, restart
needed; off in randomized games):

| Id | Chest (stage, open flag) | Was | Now | State |
|---|---|---|---|---|
| RG-1 | `runtime/src/mods/rewards.h`, test `runtime/tools/rewards_test.cpp` | | registry with ids, chests, totals check | built |
| RG-2 | `runtime/src/mods/treasure.{h,cpp}`: replaces `daTbox_Create` (024B6268); only when the chest's item byte is still the original | | | built |
| TR-01 | Dragon Roost Island cave (`TF_06`, 0) | purple 50 | orange 100 | checked: item changes in game (warp test, log) |
| TR-02 | Pawprint Isle scale wall (`TyuTyu`, 2) | red 20 | purple 50 | checked: item changes in game (warp test, log) |
| TR-03 | Diamond Steppe maze first chest (`WarpD`, 23) | Joy Pendant | orange 100 + a clue to the Dark Hero's chamber in its get message (needs the Story system) | checked: item changes in game (warp test, log) |
| TR-04 | Cabana labyrinth lower floor (`TF_04`, 22) | orange 100 | silver 200 | checked: item changes in game (warp test, log) |
| TR-06 | Cliff Plateau Isles cave (`Cave03`, 7) | Joy Pendant | purple 50 | checked: item changes in game (warp test, log) |
| TR-07 | Big Octos (Fire Mountain, Private Oasis, Diamond Steppe) | orange 100 (a salvage after the fight, `SwSlvg`) | unchanged | not measured: the fight can't be scripted; decide after a playtest |
| TR-09 | Windfall pointer to the 1,000 wallet | | | checked: Zunari's talk starts with the hint while Link has the 200 wallet (section 8, TR-09) |

The clue reads: "Wrapped around it is a scrap of black cloth: 'Where no pot of this steppe will send you, my clothes
keep.'" The chamber itself is the equipment workstream's; it should be a place on Diamond Steppe Island the warp pots
don't reach, or the clue changes with it.

The full per-location inventory, the 49-sector table and the chart chains are in
[treasure-overhaul-inventory.md](treasure-overhaul-inventory.md).

## 1. How this audit was made, and what is verified

| What | How | Verified against the user's game files? |
|---|---|---|
| The list of rewards | TWWHD Randomizer 1.2.0's location data, already in this repository (`tools/rando/twwhd_rando/logic/data/location_data.yaml`): 355 locations with their original HD item | The list itself is the randomizer's (MIT) |
| Which sea square each is in | `tools/rando/places.py` run on the user's extracted game: 336 of 355 placed | Yes (actor positions in the stage files) |
| What each chest holds | The item byte of each chest actor read from the stage files (`z_rot >> 8`, the field the randomizer writes) | **Yes for 165 of 169 chests**; all agree with the randomizer except one chart number (below). 4 chests have no readable file entry (Dragon Roost Cavern mini boss, Hyrule sword chamber, Mother Isle, Jabun's cave) |
| What sunken treasure gives | The randomizer's data | **No.** In HD the salvage actor's parameter byte does not hold the item directly |
| Earliest story stage of each reward | The randomizer's own world logic, replayed with the vanilla story items of each stage | Estimated (logic, not a playthrough) |
| Rupee prices of shops and auctions | Location names in the randomizer data (Beedle 500/900/950, auction lots 5/40/60/80/100) and the brief | Not verified (auction numbers are lot names; the real price is the winning bid) |
| Effort, difficulty, tier | This audit's judgement by fixed rules (inventory header) | Judgement |

The scripts are kept outside the repository, in the side-session notes folder (`treasure-audit/`): `verify.py`
(file check), `stages.py` (stage replay), `v2.py` (salvage parameters).

### Could not be verified (check in game before acting on them)

- **Sunken treasure contents** for all 49 charts (27 silver rupees, 11 Pieces of Heart, 6 charts, 3 Triforce Shards,
  1 purple rupee per the randomizer).
- **Triforce Shard 6 is listed twice** by the randomizer: Outset Island's sunken treasure and Savage Labyrinth floor 30.
  Outset's salvage is reached with Treasure Chart 43 in the randomizer's own chart table, so one of the two is a
  randomizer convention.
- **Triforce Chart numbering:** the Birds Peak Rock cave chest holds the item byte the randomizer calls Triforce Chart 2,
  while its data calls that location's item Triforce Chart 3 (and also places Triforce Chart 3 at the Needle Rock golden
  gunboat). Only the numbering differs; which shard each chart leads to needs a check in game.
- **Pieces of Heart:** the randomizer lists 43; the port's completion counter (`game_progress.h`) counts 44. One heart
  piece is not a randomizer location.
- **Enemy drop tables:** not located in the HD content files in this pass (section 10).
- **Repeatable income amounts** (minigame replays, Big Octo rupee bursts, grass and pots): not measured.
- **Vanilla prices** not named in the data: the sail, Tingle's deciphering (travel-tingle notes "398 each, not confirmed"),
  Kane's decorations, potions, bait.

## 2. Ownership: what this workstream leaves alone

Reward locations already owned by another workstream are documented here and in the integration list (section 13),
never changed by this proposal:

| Workstream | Locations and rewards it owns |
|---|---|
| Windfall merchant and economy overhaul, Auction House, potion shop | Windfall Island (square 11): Zunari's stock, auctions, Kane's decorations, Mrs. Marie, potion shop. Equipment layer `runtime/src/mods/equipment.{h,cpp}` |
| Equipment (shields, tunics, upgrades) | All 12 unique items in the brief's section 9; Dark Hero's Tunic chamber on Diamond Steppe Island (36) |
| Traveling merchant expansion | Beedle's shops and the merchant connections (`kBombIslandMerchant`, `kMotherChildMerchant` in `equipment.h`) |
| Greatfish Isle expansion | Square 23, including the Keeper's Charms and a new Heart Container (`docs/greatfish-isle.md` on its branch) |
| Ghost Ship dungeon | The Ghost Ship and Shard 4 (moved to its boss chest), a new Heart Container, its rupee chests |
| Travel and Tingle | Swift Sail gift, free deciphering, the auction's Swift Sail lot becoming Tingle's Compass, Tingle Tower |
| Triforce hunt overhaul (planned) | All Triforce Charts and Shards: squares 7, 23, 31, 33, 42, 44, the Ghost Ship, Needle Rock's golden gunboat, Islet of Steel |
| Fire Mountain, Ice Ring Isle dungeons (planned) | Squares 20 and 40 interiors and caves |
| Jabun's Sanctuary (planned) | Outset Island's Jabun's cave (44) |
| Combat overhaul | Enemy drops, enemy behaviour |
| Graphics overhaul | Nothing here touches it |

## 3. A. The reward audit, in numbers

355 locations by how the randomizer writes them: 169 chests, 57 salvage points or ground items, 59 rewards given by
the game's code (mail, shops, NPCs), 34 talks, 11 events, 15 placed items, 6 bosses, 4 custom symbols.

| Kind | Count | Typical reward | Tier spread (optional ones) |
|---|---:|---|---|
| Sunken treasure (charts) | 49 | 27 silver rupees, 11 Pieces of Heart, 6 charts, 3 shards, 1 purple | A |
| Lookout platforms | 29 | spoils (golden feather, skull necklace, Boko Baba seed), red rupees, 4 charts, 1 PoH, 1 orange | B, 6 C |
| Secret caves (puzzle 18, combat 11) | 26 | PoH, charts, shards, silver/orange/purple rupees, Joy Pendants | mostly A/B; 6 C/D |
| Submarines | 7 | 4 charts, 2 PoH, 1 bottle | A |
| Eye reefs (cannons and gunboats) | 6 | 6 charts | A |
| Big Octos | 6 | 2 PoH, 1 magic (fairy), 3 orange rupees | A / B (C pending the drop burst) |
| Great Fairies | 7 | wallets, quivers, bomb bags, magic | S |
| Minigames, Battle Squid, auctions | 14 | PoH, charts, Swift Sail, bombs | A |
| Side quests (short 15, long 12) and mail (12) | 39 | PoH, charts, bottles, picto box, rupees | A / B, Windfall's few C/D |
| Spoils trading | 10 | PoH, charts, Hurricane Spin, Cabana Deed | A / S |
| Savage Labyrinth | 2 | Shard (floor 30), Hero's Charm (50) | Req / S |
| Dungeons | 98 + 11 secret pots | keys, maps, compasses, rupees, charts, Joy Pendants | Dun |

Tiers over all 355: S 21, A 99, B 91, C 17, D 6, required 70, ordinary dungeon contents 41, nothing (Ho Ho hints) 10.

**The game is not short of good rewards.** 44 Pieces of Heart, 46 treasure charts and 7 Great Fairy upgrades are spread
across the sea, and nearly every secret cave ends in a Piece of Heart, a chart or a shard. The weak spots are few and
specific (section 4). The real problem in the original is **what silver rupees are worth**, and the Windfall
economy fixes that (section 6).

## 4. Reward quality: the C and D rewards

All C and D optional rewards, with what is wrong. Windfall ones are listed for the Windfall team, not changed here.

| Location (square) | Reward now | Effort | Tier | Problem | Owner |
|---|---|---:|---|---|---|
| Dragon Roost Island cave (13) | purple 50 | 3 (combat cave behind a boulder, stage 5) | **D** | A full combat cave for 50 rupees | this workstream (TR-01) |
| Pawprint Isle Chu Chu cave, scale wall (12) | red 20 | 3 | **D** | A climbing puzzle for 20 | this workstream (TR-02) |
| Diamond Steppe maze, first chest (36) | Joy Pendant | 4 (Hookshot maze, stage 9) | **D** | Endgame maze, one spoil | equipment team first (TR-03) |
| Cabana Labyrinth lower floor (33) | orange 100 | 4 (stage 7) | C | Long labyrinth, modest money | this workstream (TR-04) |
| Rock Spire cave (16) and Horseshoe cave (43) | charts 37 and 8, each to a silver salvage | 4 + salvage | C | Two hard combat caves whose prize is "a chart to 200 rupees" | this workstream (TR-05) |
| Cliff Plateau Isles cave (42) | Joy Pendant | 3 | C | An early cave for one spoil | this workstream (TR-06) |
| Ice Ring Isle inner cave (40) | orange 100 | 4 (stage 8) | C | Puzzle and fight for 100 | **Ice Ring team** |
| Big Octos: Fire Mountain, Private Oasis, Diamond Steppe (20, 33, 36) | orange 100 | 3 | B, possibly C | A major sea fight; depends on the rupees it drops (unmeasured) | this workstream (TR-07, measure first) |
| 6 lookout platform rupee chests (6, 12, 16, 20, 31, 34) | red 20, yellow 10 | 2 | C by rule | Small challenge, small money. **Appropriate** under the brief's philosophy: no change proposed | - |
| Kane's decorations (11): six flags, six idols | red 20 | 3 + purchases | D | Costs more than it gives | Windfall team |
| Kane's decorations: postman statue, shop guru (11) | purple 50 | 3 + purchases | C | as above | Windfall team |
| Mrs. Marie, first Joy Pendant (11) | red 20 | 3 | D | fine as a first-step reward; see the 40-pendant chart | Windfall team |
| Mrs. Marie, 40 Joy Pendants (11) | chart 45, to a silver salvage | 4 | C | The longest spoils grind in the game ends in 200 rupees | Windfall team |
| Lenzo's forest firefly (11) | Joy Pendant | 3 | C | Long quest step, one spoil | Windfall team |
| Auction 40 lot (11) | Joy Pendant | 3 | C | | Auction House team |
| Letter advertising Rock Spire (mail) | green 1 | 1 | C | Flavour; no change | - |

What is **not** a problem once the Windfall prices exist: the 27 silver-rupee charts, the 3 orange-rupee Big Octos
(pending measurement), Shark Island's 200-rupee combat cave, Needle Rock's 100-rupee fire-arrow cave, the Rainbow Rupee
for all Tingle Statues. A Hylian Shield costs 250: one silver chart pays most of it.

## 5. B. Great Sea sector report

All 49 sectors are in the appendix table (existing content, rewards, reward and exploration quality, change, proposal,
complexity). Summary:

- **Change proposed (low effort):** 12 Pawprint (TR-02), 13 Dragon Roost (TR-01), 33 Private Oasis (TR-04), 42 Cliff
  Plateau (TR-06), 36 Diamond Steppe (TR-03, after the equipment team), 16 Rock Spire and 43 Horseshoe (TR-05).
- **Measure first:** 6, 20, 33, 36 Big Octos (TR-07).
- **New discoveries later (high effort, separate workstream):** the sectors with almost nothing but a salvage spot:
  4 Gale Isle (outside the Wind Temple), 18 Northern, 27 Eastern and 32 Southern Triangle Islands (keep clear of the
  goddess statues), 21 Star Belt Archipelago. These are the natural homes for the planned new charts (section 8).
- **Owned by others, integration only:** 11 Windfall, 20 Fire Mountain, 23 Greatfish, 40 Ice Ring, 44 Outset, 7, 31
  (Triforce caves), 36 Dark Hero's chamber.
- **No change:** the other 30 sectors are A or S already.

## 6. C. Economy analysis

### One-time rupees in the original game (measured from the location data)

Rupee rewards by the earliest stage they can be collected (charts counted at the stage their salvage becomes possible):

| Stage | From chests, quests, caves | From sunken treasure | Total | Pieces of Heart reachable |
|---|---:|---:|---:|---:|
| 1 Outset, first Forsaken Fortress | 100 | 0 | 100 | 1 |
| 2 First Windfall | 681 | 0 | 681 | 16 |
| 3 Dragon Roost Cavern done | 150 | 2,450 | 2,600 | 7 |
| 4 Forbidden Woods done | 560 | 1,600 | 2,160 | 7 |
| 5 Cursed night, Nayru's Pearl | 100 | 400 | 500 | 4 |
| 6 Tower of the Gods done | 0 | 400 | 400 | 1 |
| 7 Second Forsaken Fortress done | 130 | 0 | 130 | 1 |
| 8 Fire Mountain, Ice Ring | 500 | 400 | 900 | 3 |
| 9 Earth and Wind Temples | 790 | 200 | 990 | 3 |
| 10 Triforce hunt | (Triforce rewards only) | | | |
| **All** | **3,011** | **5,450** | **8,461** | 43 listed |

So 64% of all one-time money is chart salvage, and most of it is reachable early (stages 3 and 4) by a player who
collects charts: Windfall alone hands out 11 charts.

### Upgrades by stage (earliest, from the logic replay)

| Upgrade | Where | Stage |
|---|---|---:|
| Wallet 200 -> 1,000 | Northern Fairy Island (3) | 2 |
| Wallet 1,000 -> 5,000 | Outset Island fairy (44), needs bombs or Power Bracelets | 5 |
| Bomb bags | Eastern and Southern Fairy Islands (19, 39) | 5 |
| Quivers | Western and Thorned Fairy Islands (15, 28) | 7 |
| Double magic | Two Eye Reef Big Octo fairy (46) | 4 |
| Bottles | Mila (Windfall), Bomb Island submarine, Beedle 500 (Rock Spire), Tingle | 2 |

### Spending

| Spend | Rupees | Kind |
|---|---:|---|
| Windfall permanent equipment (brief) | 4,050 | optional |
| Elixirs: strength 60, defense 60, fairy 300 | per use | optional, repeatable |
| Royal Tunic auction | 300+ | optional |
| Rock Spire Beedle: bottle 500, chart 900, Piece of Heart 950 | 2,350 | **needed for 100%** |
| Windfall auction lots (Piece of Heart, two charts) | 145+ starting bids | needed for 100% |
| Tingle's deciphering, 3 Triforce Charts (vanilla, unconfirmed 398 each) | about 1,194 | **mandatory in vanilla; 0 with travel-tingle's free deciphering** |
| Sail (Zunari) | about 80 (unconfirmed) | mandatory |
| Kane's decorations, bait, potions, picto box needs | small | optional |

**Completionist total** (equipment + completion purchases + Royal Tunic, no elixirs): about 4,050 + 2,350 + 150 + 300
= **6,850**, against 8,461 one-time rupees plus everything repeatable. It works with no grinding, if the player
collects most charts. That is the outcome the brief asks for.

### Wallet: the 200 cap is the early-game gate

A new game holds 200 rupees. **Every Windfall item costs more than 200** (the cheapest is the Hylian Shield, 250), and
so do Beedle's 500/900/950 items. The 1,000 wallet (Northern Fairy Island, stage 2) is the real unlock; the 5,000
wallet waits for stage 5. Consequences:
- A player who has not found the Northern Fairy Island fairy cannot buy anything from Zunari's new stock. That is a
  good early goal, but only if the game points at it (TR-09).
- Under the 1,000 wallet, a silver-rupee salvage taken while holding more than 800 is partly wasted. Before stage 5 a
  player can hold at most one Magic Pendant's price.

### Three players (estimates, not measurements)

| Player | One-time rupees (estimate) | What they can afford |
|---|---|---|
| Main story only: dungeons, a few free charts (Salvage Corp, Tingle, Triforce) | 1,200 to 1,800, plus 1,000 to 2,000 from drops and grass over the game | 2 to 4 pieces, chosen. With travel-tingle's free deciphering; without it about 1,200 less (one or two fewer) |
| Moderately adventurous: Windfall quests, about 20 charts, half the caves | 4,000 to 5,000 | most of the 7 pieces by the Earth and Wind Temples, still choosing early |
| Completionist | 8,461 plus repeatables | everything by about stage 8, Beedle's items included |

Main-story players never need the equipment, so it stays optional. Players who explore get it all without farming.

### Impact of the Windfall overhaul

Rupees go from "nothing to spend them on after the Rock Spire shop" to "a 4,050 shopping list". The silver-rupee
charts, the weakest part of the original, become the best way to pay for it. **No rupee reward needs multiplying.**
Three rewards are too low for their effort even so (TR-01, TR-02, TR-04).

### Impact of the Royal Tunic (50% duplication of ordinary drops)

On drops alone, a 300-rupee tunic that adds half of every ordinary drop pays for itself after about 600 rupees of
drops. **Decided (2026-12-04, the user, equipment Job 3):** it copies drops from enemies **and** breakables (pots,
grass, barrels), not enemy kills only. Since pots and grass come back on every room load, the tunic is a steady rupee
source once bought; with the 1,000 wallet (stage 2) and the 5,000 wallet (stage 5) as caps, that mostly shortens
saving for Zunari's gear and Beedle's completion items. The other guard rails hold (section 10).

### Possible economic exploits

| Exploit | Why | Suggested guard (for the owning team) |
|---|---|---|
| Duplicating scene-reloaded pots and grass | pots and grass come back on every room load | accepted by the user (2026-12-04): the Royal Tunic copies breakable drops too; the copy can't roll again |
| Savage Labyrinth floors | enemies come back on every visit | count, don't block; it is hard content |
| Duplicating spoils | Mrs. Marie's 40 pendants, Orca's 10 crests, Hoskit's 20 feathers become half as long | decided: spoils 0x45-0x4B are copied too (Joy Pendants included), so these trading quests go faster with the Royal Tunic |
| Duplicating chest or salvage items | unique items, Pieces of Heart, charts | never: chests and salvage are not "drops" |
| Buy and resell | no shop buys items back in the original | Windfall team: if a buy-back is added, price it below cost |

## 7. Design philosophy, as applied here

Small challenge: modest rupees, spoils, ammunition (lookout platforms stay as they are). Moderate: 100 to 200 rupees,
Pieces of Heart, charts. Major: rare charts, hidden chambers, steps of a longer mystery. Legendary: unique equipment
or a major discovery. No rarity tiers, random stats or generic loot. Where a major challenge deserves unique equipment
and none is free, it is listed as an open design opportunity (section 9), not invented.

## 8. D. Proposed reward changes

Each change keeps the location, its chest and its open flag; only the item changes. None changes a Piece of Heart,
Heart Container, chart or progression item, so completion counts stay the same.

### TR-01 Dragon Roost Island cave: purple 50 -> orange 100
- Location: Dragon Roost Island secret cave chest (square 13, stage file `TF_06`), stage 5.
- Needs: bombs or Power Bracelets for the boulder; Keese and Red Chu Chus inside (randomizer logic).
- Why: a combat cave the player must come back for with bombs, for 50 rupees. 100 matches the other moderate caves
  (Needle Rock, Ice Ring); 200 would outrank harder ones.
- Progression: none (no logic depends on it). Completion: none.
- Implementation: one chest item override (RG-2).
- Conflicts: none.

### TR-02 Pawprint Isle Chu Chu cave, scale-wall chest: red 20 -> purple 50
- Location: square 12 (stage file `TyuTyu`), stage 3, needs the Grappling Hook. Why: a climbing puzzle inside a cave already full of chests; 50 matches the cave's
  other side chest. Progression: none. Implementation: RG-2. Conflicts: none.

### TR-03 Diamond Steppe maze, first chest: Joy Pendant -> a clue (or orange 100)
- Location: square 36, stage 9, the Hookshot maze before the Ghost Ship Chart chest.
- Why: an endgame maze for one spoil. The equipment team places the Dark Hero's Tunic's hidden chamber on this island:
  the first chest is the ideal place for an environmental clue to that chamber (a note, a chart marker).
- Proposal: **ask the equipment team first.** If they want the clue, this chest holds it; if not, orange 100.
- Progression: the second chest (Ghost Ship Chart) is untouched. Implementation: RG-2, or a mod item for a clue.
- Conflicts: equipment (Dark Hero's chamber), Ghost Ship.

### TR-04 Cabana Labyrinth lower floor: orange 100 -> silver 200
- Location: Private Oasis (33, stage file `TF_04`), stage 7 (Grappling Hook and Skull Hammer). The upper floor's shard is untouched
  (Triforce team).
- Why: a long labyrinth reached through the Cabana Deed side quest (21 Joy Pendants to Mrs. Marie). Progression:
  none. Implementation: RG-2.
- Conflicts: Triforce hunt (same labyrinth, other chest).

### TR-05 Rock Spire and Horseshoe combat caves: give their charts a better destination
- Locations: Rock Spire Isle cave (16, chart 37 -> Fire Mountain salvage) and Horseshoe Island cave (43, chart 8 ->
  Western Fairy Island salvage).
- Why: two of the hardest optional fights end in "a chart to 200 rupees", the same as a free chart from Windfall.
- Proposal: keep both charts and their salvage (chart completion stays). After each of these two salvages, the
  salvaged chest also hands over the planned **Pirate's Treasure Chart** pieces (TC-2): the two caves become the start
  of a pirate mystery.
- Progression: none. Completion: unchanged (the vanilla salvage still completes its chart).
- Implementation: a hook after a vanilla salvage ends (`daSalvage_c::end_salvage`, already used by
  `story_treasure_state.cpp` for mod charts) that grants a mod chart. Medium.
- Conflicts: Windfall overhaul (owns the Pirate's chart's name); Fire Mountain team (square 20 salvage).

### TR-06 Cliff Plateau Isles cave: Joy Pendant -> purple 50
- Location: square 42 (stage file `Cave03`), stage 2, Boko Babas inside. Why: an early cave fight for one spoil; 50 is a good early prize when a new player
  holds at most 200. Joy Pendants stay farmable from enemies, so Mrs. Marie's 40 are not harder.
- Progression: none. Implementation: RG-2. Conflicts: Triforce team (same island's salvage is a shard; not touched).

### TR-07 Big Octos: measure, then decide
- Locations: Fire Mountain (20), Private Oasis (33), Diamond Steppe (36), each an orange-rupee reward.
- Why: a major sea fight. If the rupee burst the Big Octo drops is small, these three are C.
- Proposal: measure the drops in a muted test run first. If under about 100, raise the reward to silver 200.
- Implementation: the Big Octo's reward item (randomizer type "Actor" or "Do"); RG-2-style override.
- Conflicts: Fire Mountain team (20), equipment team (36), combat team (drops).

### TR-08 Savage Labyrinth milestone rewards (larger, needs approval of the Outset owners)
- Location: Outset Island (44). Floors 1 to 50 have only floor 30 (shard) and floor 50 (Hero's Charm).
- Proposal: one new chest in the rest rooms at floors 10, 20 and 40: silver 200, silver 200, and a Pirate's or
  Ancient chart piece at 40. Reuses the rooms' geometry.
- Progression: none; the shard and charm are untouched. Implementation: new chests in a native stage with flags in the
  story record (RG-1), the same placement checks as world objects. Medium.
- Conflicts: Triforce hunt (floor 30), Jabun's Sanctuary (same island).

### TR-09 Point new players at the 1,000 wallet
- Not a reward change: Zunari points at the Great Fairy of Northern Fairy Island (square 3, straight north of
  Windfall), whose upgrade takes the wallet from 200 to 1,000.
- **Built (2026-12-04, the user's call)** in the treasure overhaul mod (`treasure.cpp`, text in `rewards.h`), not
  handed to a Windfall job after all.
- Where: Zunari's stall on Windfall. His message choice (`022D94B8`, no symbol; it returns his first line, 0x2845,
  0x284B, 0x2865 or 0x2862 by quest state and where Link stands) is hooked, so the hint is the first box of his talk,
  before his own line, as the Heat tunic's chieftain does.
- When: only while the wallet is the 200 one (save wallet byte 0), once per visit to Windfall; needs the Story system
  (the letter service's text slot). Off in randomized games with the rest of the mod.
- Text (our own):

  > My dear, that little wallet won't do!
  > A fairy on the isle north of Windfall
  > makes wallets bigger, they say. Hmm!

- Checked in the game (muted, noon, Link at the counter): the hint is the first box, Zunari's own line follows, the
  next talk has no hint; with the 1,000 wallet there is no hint.

### Not proposed
- Lookout platform spoils and small rupees: appropriate small rewards.
- The 27 silver-rupee charts: appropriate under the new economy.
- Dungeon contents: unchanged (the brief forbids redesigning dungeons).

## 9. E. Treasure chart redesign

**Keep unchanged (37 charts):** the 11 charts to Pieces of Heart, the 6 charts to other charts (Secret Cave, Great
Fairy, Island Hearts, Octo, Light Ring, Sea Hearts), and the silver-rupee charts that are found early or easily. Ocean
salvage stays the backbone.

**Improve (by their chain, not their item):**
- Charts 37 and 8 (TR-05): lead on to the Pirate's chart.
- Late silver charts, found in the Earth and Wind Temples or Ice Ring Isle (charts 12, 35, 36; charts 5 and 20 from
  the same temples lead to Pieces of Heart and stay as they are): by stage 8 or 9 the
  player has a 5,000 wallet and may own every piece of equipment, so 200 rupees no longer excite. Proposal: their
  salvage chest also gives a piece of the **Ancient Treasure Chart** (TC-3), so late-game salvage leads somewhere.
  Their own reward and completion stay.

**Lead to new discoveries (the planned Windfall charts; destinations proposed, not final):**

| Chart | Proposed destination | Reward idea | Fits with |
|---|---|---|---|
| TC-1 Adventurer's Chart | A sea grotto on one of the empty sectors (21 Star Belt, or a Triangle Island away from its statue): a cave entrance revealed only at low light, one room, one fight | silver rupees and the next chart | Windfall sells or gives it early: an early-mid adventure |
| TC-2 Pirate's Treasure Chart | Pieces from the Rock Spire and Horseshoe caves (TR-05) lead to an abandoned pirate hideout in a sea room, reusing the pirate-ship and gunboat kits | a large rupee hoard (about 500), and Tetra's crew's own story | Ghost Ship (pirate theme), travel-tingle's crew scenes |
| TC-3 Ancient Treasure Chart | Pieces from the late silver charts lead to ruins outside Gale Isle (4), the Wind Temple's island | a hidden chamber; reward open (section 9 note) | Wind Temple, Jabun's Sanctuary (ancient lore) |
| TC-4 Legendary Treasure Chart | A multi-island mystery: one clue each at three of the eye reefs, ending at the last | **open design opportunity**: no free unique equipment | Biggoron/Goron Forge quest (a forge material?) or the Triforce hunt |

These all use the mod chart system that already exists: mod charts are numbers 61 and up, at most 32
(`story_chart.h`), with the game's own salvage, light ring and chest (`story_treasure.h`). Four new charts plus their
pieces fit. A destination that is a cave or hideout needs a mod stage (`docs/mod-stages.md`): a separate workstream each.

**Open design opportunities** (no equipment invented): the Legendary chart's end, the Ancient chart's chamber, and the
Savage Labyrinth's floor 40. A unique non-equipment reward (a figurine, a Tingle Statue-like set, a story scene) could
fill them; the user decides.

## 10. Enemy loot (audit only; no change to drop logic)

- Breakable drops (pots, grass, barrels) go through `fopAcM_createItemFromTable` (025D8120), with a variant
  `fopAcM_createRaceItemFromTable` (025D86E0). Enemy kills do not: they go `createIball` (025D9154) ->
  `fopAcM_fastCreateItem`, and `story_enemies.cpp` already replaces 025D9154. The equipment layer's Royal Tunic
  replaces `fopAcM_fastCreateItem2` (025D7F20) and `fopAcM_fastCreateItem` (025D8AB0) and acts only on calls from
  `createItemFromTable` (return addresses 025D85B8, 025D84D8) and `createIball` (025D97A8, 025D983C).
- The drop table data itself was not located in the HD content files in this pass (only a single BFRES in
  `Common/Misc`); the GameCube keeps it in `ItemTable`. **Rupee, heart, magic and ammunition frequencies are therefore
  not measured.** Proposed measurement: a muted test run (`WWHD_AUDIO_VOLUME=0`) that logs every
  `createItemFromTable` call for 10 minutes each of Windfall grass, Outset pots, Forsaken Fortress 2 Moblins and Savage
  Labyrinth floors.
- Spoils: Golden Feathers (Kargarocs), Skull Necklaces (Moblins, Bokoblins), Knight's Crests (Darknuts), Joy Pendants
  (many, plus pots), Boko Baba Seeds, Chu jellies. The Grappling Hook steals one spoil per enemy.
- Respawning: room reloads bring back pots, grass and most enemies; the Savage Labyrinth refills every visit.
- Royal Tunic, as built by the equipment layer (Job 3): copies drops from enemies and breakables (the user's call,
  replacing "enemy kills only"); only items with no item bit (-1 / 0x7F) of the ordinary kinds: hearts, rupees,
  magic, bombs, arrows and spoils 0x45-0x4B (Joy Pendants included); never chests, salvage, shops, steals, bosses or
  NPC rupees; the extra copy can't roll again. Still open: duplication inside the Savage Labyrinth.

## 11. Target economy

The audit shows the existing distribution **already supports** the Windfall prices:

| Goal | Holds? | Why |
|---|---|---|
| Rupees matter from the start | Yes | 200 wallet, 250+ items |
| Desirable items you can't afford yet | Yes | 7 items from 250 to 1,000, 4,050 in all |
| Optional content pays | Yes | 64% of one-time money is chart salvage |
| Early and mid game choices | Yes | 1,000 wallet until stage 5 |
| Thorough exploration buys everything | Yes | 8,461 one-time vs about 6,850 completionist spending |
| No grinding for completion | Yes, if travel-tingle's free deciphering ships; else tighter by about 1,200 | |
| Royal Tunic useful, money still matters | Yes with the guard rails above | |
| Endgame treasure still valuable | **No**: late silver salvage after all purchases | TC-3 gives late salvage a destination |

No prices need to change. TR-01, TR-02, TR-04 and TR-06 add 230 rupees in all; that does not move the balance.

## 12. F. Reward registry

### What exists (reuse it)

| Concern | Existing piece |
|---|---|
| Unique equipment ids, sources, prices, conditions | `runtime/src/mods/equipment.h` `registry()` (ids saved, never renumbered) |
| Per-save flags for mods | story record book, `story_mail_book.h` (kinds 1..30, 40; 31..39 free; travel-tingle's shop uses 31 on its branch) |
| Mod actors' opened/read flags | `kRecordActorFlag` (17), keyed per mod actor |
| Mod charts and their salvage | `story_chart.h` (numbers 61+), `story_treasure.h` (save numbers 129..160) |
| Mod-stage chests | `mod_stages_actors.h` (chest items: rupees, keys, shards) |
| Completion counting | `game_progress.h` (44 Pieces of Heart, 49 charts, 134 figurines, 8 shards) |

### RG-1 Proposal: one reward table, next to the equipment table

A pure header, `runtime/src/mods/rewards.h` (tested like `equipment.h`), listing **every reward the restoration
adds, moves or changes**, one entry each:

| Field | Example (TR-01) |
|---|---|
| stable id (saved, never renumbered) | `1` |
| slug | `dragon-roost-cave-orange` |
| item | game item 0x06 (orange rupee), or a mod item or chart, or an equipment `Id` |
| display name | "Orange Rupee" |
| place | stage `TF_06` (Dragon Roost cave), room, chest index; or sea square + spot |
| acquisition | chest, salvage, NPC, shop, auction, quest step |
| story needs | stage number or dungeon boss bit (reuse `equipment::Condition`) |
| equipment needs | items, in the randomizer's names |
| unique | yes/no |
| persistence | the game's own chest flag (overrides), or story record kind + key (new chests) |
| replaces | the original item, or "new" |
| workstream | "treasure", "windfall", "greatfish"... |
| status | proposed / approved / built / checked in game |

and three checks in its test (run by ctest):
1. No unique item (`equipment::Id`, Piece of Heart, Heart Container, chart, shard) appears twice across `rewards.h`
   and `equipment.h`.
2. No two entries share a flag (record kind + key, or stage + chest flag).
3. Pieces of Heart, Heart Containers and the 49 counted charts stay at their vanilla numbers unless an entry says
   `changes_totals` with the user's approval.

**Initial content** (the unique rewards of the restoration known today):

| Reward | Where | Workstream | Unique | Status |
|---|---|---|---|---|
| Hylian Shield, Hero's Scabbard, Pegasus Boots, Golden Boomerang, Silver Arrows, Magic Pendant, Zora Tunic | Zunari | Windfall | yes | built (equipment.h); **Hylian Shield and Zora Tunic have no price or source in `equipment.h` yet** (brief: 250, 600) |
| Royal Tunic | Auction House | Auction | yes | registry entry only |
| Goron Tunic (Heat tunic) | Rito gift | Heat tunic | yes | built |
| Dark Hero's Tunic | Diamond Steppe hidden chamber | equipment | yes | registry entry only |
| Mariner's Charm | Greatfish, the Keepers' Offering Hall (an altar's talk gives it) | Greatfish | yes | built on its branch |
| Biggoron's Sword | Goron Forge quest | planned | yes | not in any table |
| Keeper's Charms x5, Keeper's Seal | Greatfish | Greatfish | yes | built on its branch |
| Shard 4 moved to the boss chest; **a new Heart Container** | Ghost Ship | Ghost Ship | yes | built |
| Swift Sail (boat gift after FF2); Tingle's Compass (auction lot) | travel-tingle | travel | yes | built on its branch |
| Adventurer's, Pirate's, Ancient, Legendary charts | Windfall / this proposal | Windfall + treasure | yes | proposed |
| TR-01..TR-08 overrides | section 8 | treasure | no | proposed |

**Decided (2026-12-04):** the Ghost Ship adds a Heart Container; Greatfish does not (the user: no Heart Container
without a boss; its reward is the Mariner's Charm). 21 hearts at full completion instead of 20.

#### More than 20 hearts

Checked in the game (a save with 22 hearts, muted): the game keeps and fills them all, but its heart meter draws only
two rows of 10, so any heart past 20 is not shown. The runtime took any save over 20 hearts for "no save loaded"
in four places (completion page `game_progress.cpp`, HUD fade `hud_fade.cpp`, `play_context.h`, cheats); these now
allow up to 30 hearts, and the cheats' "max stats" no longer lowers a save above 20. Showing the 21st heart needs the
heart meter's layout changed; the user chose to leave it working but hidden for now (2026-12-04).

### RG-2 Chest overrides

One small service that changes a vanilla chest's item when its room is set up (the same field the randomizer writes,
`z_rot` high byte of the `TRES` entry), driven by `rewards.h`. It keeps the chest's own open flag, so saves stay valid:
a chest already opened stays opened with what it gave. **It must switch itself off in randomized games**, where the
randomizer owns every location.

## 13. Progression and completion

| Risk | Status in this proposal |
|---|---|
| Removing required dungeon items, keys, story flags | No dungeon chest changes |
| Inaccessible progression items, circular needs | No progression item moves |
| Permanently missable rewards | None: every changed chest stays where it was; new charts are given, not sold once |
| Heart Piece completion | Unchanged (44); the Ghost Ship adds a Heart Container (21 hearts, decided) |
| Chart completion | Unchanged: vanilla salvage still completes each chart; mod charts are not counted by `game_progress` |
| Figurines, trading quests | Untouched (Joy Pendants stay farmable after TR-06) |
| Duplicate unique items | Prevented by RG-1's check |
| Old saves | Overrides keep the chests' flags; new chests use story records, which old saves simply lack |
| Randomizer | RG-2 off in randomized games |
| Triforce | Not touched; its owner decides shards and charts |

## 14. G. Roadmap

High impact, low effort (one service + table, then each is a line):

| Order | Change | Impact | Effort | Risk | Early game | Economy |
|---:|---|---|---|---|---|---|
| 1 | RG-1 registry header + test (no game change) | prevents conflicts for every team | low | none | - | - |
| 2 | RG-2 chest override service, off in randomizer games | enables 3..6 | low-medium | low | - | - |
| 3 | TR-01 Dragon Roost cave orange | high | trivial | none | mid | +50 |
| 4 | TR-06 Cliff Plateau cave purple | medium | trivial | none | **early** | +50 |
| 5 | TR-02 Pawprint scale wall purple | low | trivial | none | early | +30 |
| 6 | TR-04 Cabana lower floor silver | medium | trivial | none | late | +100 |
| 7 | TR-07 Big Octo measurement, then maybe silver | medium | low | none | mid | +300 max |
| 8 | TR-09 wallet hint at Zunari's (built) | high for new players | low | none | **early** | - |

Larger, each its own workstream after approval:

| Change | Needs |
|---|---|
| TR-03 Diamond Steppe clue | equipment team's chamber design |
| TR-05 + TC-2 Pirate's chart and hideout | salvage-end hook, a mod stage, Windfall's chart |
| TC-1 Adventurer's grotto | a mod stage on an empty sector |
| TC-3 Ancient chart and ruins | late salvage hook, a mod stage at Gale Isle |
| TC-4 Legendary mystery | a decision on its reward |
| TR-08 Savage Labyrinth milestones | chests in a native stage, Outset owners' ok |

## 15. Integration list, per workstream

| Workstream | What this audit gives them, or asks |
|---|---|
| Windfall economy | Prices hold with existing rewards (section 11). The 200 wallet blocks every Zunari item: the treasure mod's Zunari hint points at Northern Fairy Island (TR-09, built; it hooks his message choice at 022D94B8). Kane's four decorations and Mrs. Marie's first pendant are D/C. Mrs. Marie's 40-pendant chart is the weakest long quest. `equipment.h` lacks prices and source for the Hylian Shield (250) and Zora Tunic (600). Destinations proposed for the four new charts (section 9) |
| Auction House | The 40 lot (Joy Pendant) is C. Royal Tunic duplication guard rails (section 10). Travel-tingle replaces the Swift Sail lot with Tingle's Compass |
| Potion shop | Elixirs are the only repeatable sink; Chu jelly spoils feed it (23 fixed Blue Chu jellies) |
| Traveling merchant | Rock Spire Beedle's 2,350 rupees of completion purchases compete with Zunari's stock: keep the 1,000-wallet timing in mind |
| Equipment (shields, tunics, upgrades) | Royal Tunic: built by the equipment layer, copies enemy and breakable drops (section 10). Diamond Steppe: the maze's first chest can carry the Dark Hero's chamber clue (TR-03). Mariner's Charm makes the 49 salvages faster: the economy relies on salvage, so it is a good reward |
| Combat | Drop frequencies are unmeasured (section 10); the Big Octo burst decides TR-07 |
| Ghost Ship | Its Heart Container stays (decided, 21 hearts). Pirate theme for TC-2 |
| Greatfish Isle | No Heart Container (decided); the Mariner's Charm in the Keepers' Offering Hall instead. Its salvage (Shard 1) is the Triforce team's |
| Fire Mountain, Ice Ring Isle | Ice Ring inner cave (orange 100) is C; Fire Mountain's Big Octo (TR-07); chart 37's salvage is at Fire Mountain |
| Jabun's Sanctuary | Savage Labyrinth milestones (TR-08) share Outset Island |
| Triforce hunt | The Triforce Chart numbering and Shard 6 listing need a check in game (section 1). Chart chains to shards: 23, 31, 42. Deciphering cost decides how tight the main-story economy is |
| Biggoron's Sword, Goron Forge | TC-4's ending could be a forge material: an open opportunity |
| Travel and Tingle | Free deciphering removes about 1,194 mandatory rupees: the main-story player's economy depends on it. Tingle's Compass and the map pins should read `rewards.h` for new reward spots |
| Graphics | none |

## 16. Files a future implementation would touch

| File | Why | Owner today |
|---|---|---|
| `runtime/src/mods/rewards.h` (new), `runtime/tools/rewards_test.cpp` (new), `CMakeLists.txt` (one test) | RG-1 | this workstream |
| `runtime/src/mods/treasure_overrides.cpp` (new), `tools/recomp/hooks_mods.txt` (chest create hook) | RG-2 | this workstream; hooks file is shared |
| `runtime/src/mods/story_treasure_state.cpp` | salvage-end hook for TC-2/TC-3 | story system (shared) |
| `runtime/src/mods/equipment.h` | Hylian Shield and Zora Tunic price/source; Royal Tunic duplication value | equipment team |
| `runtime/src/mods/guest_mods.cpp` | install the override service | shared |
| `docs/mod-manager.md` | a line linking the overhaul | shared |
| new mod stages under `examples/guest-mods/` | TC-1..TC-3 destinations | future workstreams |

## 17. Questions for the user

1. ~~The Greatfish and Ghost Ship Heart Containers~~: keep both (decided 2026-12-04).
2. TR-03: should the Diamond Steppe maze chest carry the Dark Hero's chamber clue (equipment team's call)?
3. Is travel-tingle's free deciphering part of the restoration? The main-story economy assumes it.
4. Which proposals to approve for the first implementation phase (section 14's first table is the suggestion)?
