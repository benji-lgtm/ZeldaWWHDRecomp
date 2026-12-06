# Treasure and Reward Overhaul: inventory (appendix)

Generated 2026-12-04 for [treasure-overhaul.md](treasure-overhaul.md). Research only: nothing in the game changes.

**Sources.** The location list is TWWHD Randomizer 1.2.0's own data, already in this repository
(`tools/rando/twwhd_rando/logic/data/location_data.yaml`, MIT): 355 locations, each with its original HD item.
Squares come from `tools/rando/places.py`, run on the user's own extracted game. "File check" reads the item byte
of each chest straight from the game's stage files (`z_rot >> 8` of the chest actor, the same field the randomizer
writes). "Stage" is the earliest story stage (1 to 10, as in the brief) at which the randomizer's own logic, given
the vanilla story items of that stage, reaches the location; `?` means only at the very end. Effort (1 trivial to 5
very hard) and tier (S, A, B, C, D as in the brief; `Req` required for progression or the Triforce, `Dun` ordinary
dungeon contents) are this audit's judgement, applied by fixed rules and listed per row so each can be argued.

Rupee values: green 1, blue 5, yellow 10, red 20, purple 50, orange 100, silver 200, rainbow 500.
The scripts that made these tables are in the side-session notes folder (`treasure-audit/`), not in the repository.

## Chart chains: where each treasure chart is found and what its salvage gives

| Sq | Island salvaged | Chart | Where the chart is found | Chart stage | Salvage gives | Salvage stage |
|---:|---|---|---|---:|---|---:|
| 1 | Forsaken Fortress Sector | Treasure Chart 25 | Cliff Plateau Isles - Highest Isle Chest | 4 | Silver Rupee | 4 |
| 2 | Star Island | Treasure Chart 7 | Windfall Island - Battle Squid Second Prize | 2 | Silver Rupee | 3 |
| 3 | Northern Fairy Island | Treasure Chart 24 | Windfall Island - Pompie & Vera Secret Meeting Photo | 2 | Silver Rupee | 3 |
| 4 | Gale Isle | Treasure Chart 42 | Windfall Island - Dampa Pig Minigame | 3 | Silver Rupee | 3 |
| 5 | Crescent Moon Island | Treasure Chart 11 | Dragon Roost Cavern - Swing Across Lava Chest | 3 | Silver Rupee | 3 |
| 6 | Seven Star Isles | Treasure Chart 45 | Windfall Island - Mrs. Marie 40 Joy Pendant | 3 | Silver Rupee | 5 |
| 7 | Overlook Island | Treasure Chart 13 | Two Eye Reef - Destroy Cannons and Gunboats | 5 | Secret Cave Chart | 5 |
| 8 | Four Eye Reef | Treasure Chart 41 | Five Eye Reef - Destroy Cannons | 4 | Great Fairy Chart | 5 |
| 9 | Mother & Child Isles | Treasure Chart 29 | Windfall Island - Lenzo House Left Chest | 2 | Silver Rupee | 3 |
| 10 | Spectacle Island | Treasure Chart 22 | Northern Fairy Island - Submarine Chest | 2 | Silver Rupee | 3 |
| 11 | Windfall Island | Treasure Chart 18 | Windfall Island - Auction 5 Rupee | 2 | Purple Rupee | 3 |
| 12 | Pawprint Isle | Treasure Chart 30 | Tower of the Gods - Second Armos Knights Chest | 5 | Piece of Heart | 5 |
| 13 | Dragon Roost Island | Treasure Chart 39 | Dragon Roost Cavern - Pot Room Chest | 2 | Silver Rupee | 3 |
| 14 | Flight Control Platform | Treasure Chart 19 | Four Eye Reef - Destroy Cannons and Gunboats | 5 | Island Hearts Chart | 5 |
| 15 | Western Fairy Island | Treasure Chart 8 | Horseshoe Island - Cave Chest | 4 | Silver Rupee | 4 |
| 16 | Rock Spire Isle | Treasure Chart 2 | Windfall Island - Maggie's Father Give 20 Skull Necklaces | 3 | Piece of Heart | 3 |
| 17 | Tingle Island | Treasure Chart 10 | Crescent Moon Island - Chest on Island | 2 | Silver Rupee | 3 |
| 18 | Northern Triangle Island | Treasure Chart 26 | Six Eye Reef - Destroy Cannons and Gunboats | 5 | Octo Chart | 5 |
| 19 | Eastern Fairy Island | Treasure Chart 3 | Forest Haven - Chest on Small Island | 4 | Silver Rupee | 4 |
| 20 | Fire Mountain | Treasure Chart 37 | Rock Spire Isle - Cave Chest | 5 | Silver Rupee | 5 |
| 21 | Star Belt Archipelago | Treasure Chart 27 | Private Oasis - Top of Waterfall Chest | 4 | Silver Rupee | 4 |
| 22 | Three Eye Reef | Treasure Chart 38 | Windfall Island - Auction 60 Rupee | 2 | Piece of Heart | 3 |
| 23 | Greatfish Isle | Triforce Chart 1 | Islet of Steel - Interior Chest | 5 | Triforce Shard 1 | 5 |
| 24 | Cyclops Reef | Treasure Chart 21 | Cyclops Reef - Destroy Cannons and Gunboats | 5 | Light Ring Chart | 5 |
| 25 | Six Eye Reef | Treasure Chart 6 | Tower of the Gods - Shoot Eye Above Skulls Chest | 6 | Silver Rupee | 6 |
| 26 | Tower of the Gods Sector | Treasure Chart 14 | Headstone Island - Submarine Chest | 2 | Silver Rupee | 3 |
| 27 | Eastern Triangle Island | Treasure Chart 34 | Great Sea - Salvage Corp Gift | 2 | Silver Rupee | 3 |
| 28 | Thorned Fairy Island | Treasure Chart 5 | Wind Temple - Kill All Basement Room Enemies | 9 | Piece of Heart | 9 |
| 29 | Needle Rock Isle | Treasure Chart 28 | Horseshoe Island - Play Golf | 4 | Silver Rupee | 4 |
| 30 | Islet of Steel | Treasure Chart 35 | Wind Temple - Spike Wall Room Destroy Floors | 8 | Silver Rupee | 8 |
| 31 | Stone Watcher Island | Triforce Chart 2 | (Triforce chart: see Tingle) | ? | Triforce Shard 3 | ? |
| 32 | Southern Triangle Island | Treasure Chart 44 | Star Belt Archipelago - Lookout Platform Chest | 2 | Silver Rupee | 4 |
| 33 | Private Oasis | Treasure Chart 1 | Forbidden Woods - Boko Baba Climb Chest | 4 | Silver Rupee | 4 |
| 34 | Bomb Island | Treasure Chart 20 | Earth Temple - Kill All Floormasters Chest | 9 | Piece of Heart | 9 |
| 35 | Birds Peak Rock | Treasure Chart 36 | Ice Ring Isle - Frozen Chest | 8 | Silver Rupee | 8 |
| 36 | Diamond Steppe Island | Treasure Chart 23 | Windfall Island - Battle Squid Under 20 Prize | 2 | Piece of Heart | 3 |
| 37 | Five Eye Reef | Treasure Chart 12 | Earth Temple - Stalfos Crypt Room Chest | 9 | Silver Rupee | 9 |
| 38 | Shark Island | Treasure Chart 16 | Seven Star Isles - Southern Lookout Platform Chest | 6 | Silver Rupee | 6 |
| 39 | Southern Fairy Island | Treasure Chart 4 | Rock Spire Isle - Beedle 900 Rupee Item | 2 | Piece of Heart | 3 |
| 40 | Ice Ring Isle | Treasure Chart 17 | Spectacle Island - Barrel Shooting Second Prize | 2 | Silver Rupee | 3 |
| 41 | Forest Haven | Treasure Chart 31 | Windfall Island - Kamo Full Moon Picture | 2 | Piece of Heart | 3 |
| 42 | Cliff Plateau Isles | Triforce Chart 3 | Birds Peak Rock - Cave Chest | 2 | Triforce Shard 5 | 3 |
| 43 | Horseshoe Island | Treasure Chart 9 | Crescent Moon Island - Submarine Chest | 2 | Silver Rupee | 3 |
| 44 | Outset Island | Treasure Chart 43 | Horseshoe Island - Northwestern Lookout Platform Chest | 2 | Triforce Shard 6 | 3 |
| 45 | Headstone Island | Treasure Chart 40 | Southern Fairy Island - Lookout Platform Destroy Northwest Cannons | 4 | Silver Rupee | 4 |
| 46 | Two Eye Reef | Treasure Chart 46 | Pawprint Isle - Wizzrobe Cave Chest | 9 | Piece of Heart | 9 |
| 47 | Angular Isles | Treasure Chart 15 | Forbidden Woods - Locked Tree Trunk Chest | 4 | Piece of Heart | 4 |
| 48 | Boating Course | Treasure Chart 32 | Three Eye Reef - Destroy Cannons and Gunboats | 5 | Sea Hearts Chart | 5 |
| 49 | Five Star Isles | Treasure Chart 33 | Windfall Island - Minenco Miss Windfall Picture | 2 | Piece of Heart | 3 |

Notes: the salvage items come from the randomizer's data; in HD the salvage actor's parameter byte does not hold
the item directly (it reads 0x06 at Outset and Gale Isle, 0x01 at Windfall, 0x07 at Crescent Moon and Pawprint),
so these are **not verified** against the game files. Check them in game before any change.

## The 49 sectors

| Sq | Sector | Existing rewards (stage files and randomizer data) | Reward | Exploration | Change | Proposal | Complexity |
|---:|---|---|---|---|---|---|---|
| 1 | Forsaken Fortress Sector | Sunken: 200r | B | Low: fortress is story-only after FF2 | No | - | - |
| 2 | Star Island | Cave Chest: PoH; LP Chest: Golden Feather; Sunken: 200r | A | Good: cave + platform | No | - | - |
| 3 | Northern Fairy Island | Great Fairy: Progressive Wallet; Submarine Chest: Chart 22; Sunken: 200r | S | Good: wallet fairy | Yes | Signpost: Windfall NPC points players to the 1,000 wallet before Zunari's 250+ stock (Windfall team) | Low |
| 4 | Gale Isle | Sunken: 200r | B | Low: temple island, salvage only | Later | Candidate for an Ancient Treasure Chart ruin outside the temple (TC-3) | High |
| 5 | Crescent Moon Island | Chest on Island: Chart 10; Submarine Chest: Chart 9; Sunken: 200r | A | Medium | No | - | - |
| 6 | Seven Star Isles | Big Octo: PoH; Center LP Chest: 20r; Northern LP Chest: Golden Feather; Southern LP Chest: Chart 16; Sunken: 200r | B | Good: 3 platforms + Big Octo | Maybe | TR-07 Big Octo check (PoH here already, keep) | - |
| 7 | Overlook Island | Cave Chest: Triforce Shard 8; Sunken: Secret Cave Chart | Req | Good: shard cave | No (Triforce) | Triforce overhaul owns the cave | - |
| 8 | Four Eye Reef | destroy Cannons and Gunboats: Chart 19; Sunken: Great Fairy Chart | A | Medium: eye reef | No | - | - |
| 9 | Mother & Child Isles | Inside Mother Isle: Fire Ice Arrows; Sunken: 200r | A | Medium | No | Mother Isle fairy: Fire & Ice Arrows; traveling merchant link (equipment kMotherChildMerchant) | - |
| 10 | Spectacle Island | Barrel Shooting First Prize: PoH; Barrel Shooting Second Prize: Chart 17; Sunken: 200r | A | Good: minigame | No | - | - |
| 11 | Windfall Island | Auction 100 Rupee: Swift Sail; Auction 40 Rupee: Joy Pendant; Auction 5 Rupee: Chart 18; Auction 60 Rupee: Chart 38; Auction 80 Rupee: PoH; Battle Squid First Prize: PoH; Battle Squid Second Prize: Chart 7; Battle Squid Under 20 Prize: Chart 23; Cafe Postman Delivery: Moblin's Letter; Dampa Pig Minigame: Chart 42; House of Wealth Chest: 20r; Ivan Catch Killer Bees: PoH; Kamo Full Moon Picture: Chart 31; Kane Decorate Postman Statue: 50r; Kane Decorate Shop Guru: 50r; Kane Decorate Six Flags: 20r; Kane Decorate Six Idols: 20r; Kreeb Light the Lighthouse: PoH; Lenzo Become Assistant: Progressive Picto Box; Lenzo Bring Forest Firefly: Joy Pendant; Lenzo House Left Chest: Chart 29; Lenzo House Right Chest: 50r; Linda and Anton: PoH; Maggie Delivery Reward: PoH; Maggie Free Item: Maggie's Letter; Maggie's Father Give 20 Skull Necklaces: Chart 2; Mila Catch Thief: Empty Bottle; Minenco Miss Windfall Picture: Chart 33; Mrs. Marie 1 Joy Pendant: 20r; Mrs. Marie 21 Joy Pendant: Cabana Deed; Mrs. Marie 40 Joy Pendant: Chart 45; Mrs. Marie Catch Killer Bees: 50r; Pirate Ship Chest: Bombs; Pompie & Vera Secret Meeting Photo: Chart 24; Potion Shop 15 Blue Chu: Blue Potion; Potion Shop 15 Green Chu: Green Potion; Sam Decorate Island: PoH; Sunken: 50r; Tingle First Gift: Tingle Bottle; Tingle Second Gift: Tingle's Chart; Tott Teach Rhythm: Song of Passing; Transparent Chest: PoH; Windfall Jail Maze Chest: Progressive Picto Box; Zunari Exotic Flower: Magic Armor | A | Rich | No (Windfall overhaul) | Integration only: Kane decorations, Mrs. Marie, auctions | - |
| 12 | Pawprint Isle | Chu Chu Cave Chest: PoH; Chu Chu Cave Chest Behind Left Boulder: 50r; Chu Chu Cave Chest Behind Right Boulder: Joy Pendant; Chu Chu Cave Chest Scale Wall: 20r; LP Defeat Enemies: 20r; Sunken: PoH; Wizzrobe Cave Chest: Chart 46 | B | Good: two caves | Yes | TR-02 Scale Wall chest 20r -> 50r | Low |
| 13 | Dragon Roost Island | Baito Mail Game: Note to Mom; Boulder Chest: 200r; Cave Chest: 50r; Fly Across Platforms Around Island: 100r; Hoskit Give 20 Golden Feathers: 100r; Sunken: 200r; Wind Shrine: Wind's Requiem | C | Good | Yes | TR-01 Dragon Roost cave 50r -> 100r | Low |
| 14 | Flight Control Platform | First Prize: PoH; Submarine Chest: Platform Chart; Sunken: Island Hearts Chart | A | Good: bird-man contest | No | - | - |
| 15 | Western Fairy Island | Great Fairy: Progressive Quiver; LP Chest: Skull Necklace; Sunken: 200r | A | Medium | No | - | - |
| 16 | Rock Spire Isle | Beedle 500 Rupee Item: Empty Bottle; Beedle 900 Rupee Item: Chart 4; Beedle 950 Rupee Item: PoH; Cave Chest: Chart 37; Center LP Chest: 20r; Defeat Southeast Gunboat: PoH; Eastern LP destroy Cannons: Golden Feather; Sunken: PoH; Western LP destroy Cannons: 100r | A | Rich: 4 platforms, gunboat, cave, Beedle | Yes | TR-05 cave chart 37 chain (see Pirate's chart TC-2) | Medium |
| 17 | Tingle Island | Ankle All Statues Reward: 500r; Big Octo: PoH; Sunken: 200r | A | Medium | No | - | - |
| 18 | Northern Triangle Island | Sunken: Octo Chart | A | Low: goddess statue only | Later | Adventurer's Chart grotto candidate (TC-1), away from the statue | High |
| 19 | Eastern Fairy Island | Great Fairy: Progressive Bomb Bag; LP Defeat Cannons and Enemies: Boko Baba Seed; Sunken: 200r | S | Medium | No | - | - |
| 20 | Fire Mountain | Big Octo: 100r; Interior Chest: Power Bracelets; LP Chest: 10r; LP destroy Cannons: Golden Feather; Sunken: 200r | B | Good | No (Fire Mountain dungeon) | Integration only: platforms/Big Octo stay; interior owned by Fire Mountain | - |
| 21 | Star Belt Archipelago | LP Chest: Chart 44; Sunken: 200r | B | Low: one platform | Later | Adventurer's Chart grotto candidate (TC-1) | High |
| 22 | Three Eye Reef | destroy Cannons and Gunboats: Chart 32; Sunken: PoH | A | Medium | No | - | - |
| 23 | Greatfish Isle | Hidden Chest: PoH; Sunken: Triforce Shard 1 | Req | Expanding | No (Greatfish) | Integration only | - |
| 24 | Cyclops Reef | destroy Cannons and Gunboats: Chart 21; LP Defeat Enemies: Golden Feather; Sunken: Light Ring Chart | A | Medium | No | - | - |
| 25 | Six Eye Reef | destroy Cannons and Gunboats: Chart 26; LP destroy Cannons: Skull Necklace; Submarine Chest: PoH; Sunken: 200r | A | Medium | No | - | - |
| 26 | Tower of the Gods Sector | Defeat Ganondorf: Game Beatable; Sunken: 200r | B | Story | No | - | - |
| 27 | Eastern Triangle Island | Sunken: 200r | B | Low: goddess statue only | Later | Adventurer's Chart grotto candidate (TC-1) | High |
| 28 | Thorned Fairy Island | Great Fairy: Progressive Quiver; Northeastern LP destroy Cannons: Golden Feather; Southwestern LP Defeat Enemies: Boko Baba Seed; Sunken: PoH | S | Good | No | - | - |
| 29 | Needle Rock Isle | Cave Chest: 100r; Chest: PoH; Golden Gunboat: Triforce Chart 3; Sunken: 200r | A | Good | Maybe | Cave chest 100r (fire arrows puzzle, st 8): B, keep | - |
| 30 | Islet of Steel | Interior Chest: Triforce Chart 1; LP Defeat Enemies: Skull Necklace; Sunken: 200r | Req | Medium | No | - | - |
| 31 | Stone Watcher Island | Cave Chest: Triforce Shard 7; LP Chest: 20r; LP destroy Cannons: PoH; Sunken: Triforce Shard 3 | Req | Good | No (Triforce) | - | - |
| 32 | Southern Triangle Island | Sunken: 200r | B | Low: goddess statue only | Later | Adventurer's Chart grotto candidate (TC-1) | High |
| 33 | Private Oasis | Big Octo: 100r; Cabana Labyrinth Lower Floor Chest: 100r; Cabana Labyrinth Upper Floor Chest: Triforce Shard 2; Sunken: 200r; Top of Waterfall Chest: Chart 27 | B | Good: labyrinth | Yes | TR-04 Cabana lower chest 100r -> 200r | Low |
| 34 | Bomb Island | Cave Chest: PoH; LP Defeat Enemies: 20r; Submarine Chest: Empty Bottle; Sunken: PoH | A | Good | No | Bomb Island merchant: traveling merchant (equipment kBombIslandMerchant) | - |
| 35 | Birds Peak Rock | Cave Chest: Triforce Chart 3; Sunken: 200r | B | Medium | No | - | - |
| 36 | Diamond Steppe Island | Big Octo: 100r; Maze First Chest: Joy Pendant; Maze Second Chest: Ghost Ship Chart; Sunken: PoH | D | Good: hookshot maze | Yes, after equipment team | TR-03 maze first chest Joy Pendant -> clue to the Dark Hero's chamber, or 100r | Low |
| 37 | Five Eye Reef | destroy Cannons: Chart 41; LP Chest: Golden Feather; Sunken: 200r | A | Medium | No | - | - |
| 38 | Shark Island | Cave Chest: 200r; Sunken: 200r | B | Good: combat cave | No | Cave 200r for a hard fight: B under the new economy | - |
| 39 | Southern Fairy Island | Great Fairy: Progressive Bomb Bag; LP destroy Northwest Cannons: Chart 40; LP destroy Southeast Cannons: Skull Necklace; Sunken: PoH | S | Good | No | - | - |
| 40 | Ice Ring Isle | Frozen Chest: Chart 36; Inner Cave Chest: 100r; Interior Chest: Iron Boots; Sunken: 200r | B | Good | No (Ice Ring dungeon) | Integration: inner cave 100r is C; flag to Ice Ring Isle team | - |
| 41 | Forest Haven | Chest on Small Island: Chart 3; On Tree Branch: Deku Leaf; Sunken: PoH | A | Good | No | - | - |
| 42 | Cliff Plateau Isles | Cave Chest: Joy Pendant; Highest Isle Chest: Chart 25; LP Chest: Boko Baba Seed; Sunken: Triforce Shard 5 | C | Good | Yes | TR-06 cave Joy Pendant -> 50r (Joy Pendants stay farmable) | Low |
| 43 | Horseshoe Island | Cave Chest: Chart 8; Northwestern LP Chest: Chart 43; Play Golf: Chart 28; Southeastern LP Chest: Golden Feather; Sunken: 200r | A | Good: golf, cave, 2 platforms | Yes | TR-05 cave chart 8 chain (Pirate's chart TC-2) | Medium |
| 44 | Outset Island | Dig up Black Soil: PoH; Great Fairy: Progressive Wallet; Jabun's Cave Chest: Nayru's Pearl; Mesa's House Chest: 20r; Orca Give 10 Knight's Crests: Hurricane Spin; Orca Hit 500 Times: PoH; Savage Labyrinth Floor 30: Triforce Shard 6; Savage Labyrinth Floor 50: Hero's Charm; Sunken: Triforce Shard 6; Under Link's House: 100r | S | Rich | No (Jabun's Sanctuary, Triforce) | Integration only; Savage Labyrinth milestones TR-08 need Outset owners' ok | Medium |
| 45 | Headstone Island | Submarine Chest: Chart 14; Sunken: 200r; Top of Island: PoH | A | Medium | No | - | - |
| 46 | Two Eye Reef | Big Octo Great Fairy: Progressive Magic Meter; destroy Cannons and Gunboats: Chart 13; LP Chest: 50r; Sunken: PoH | S | Good | No | - | - |
| 47 | Angular Isles | Cave Chest: 200r; Peak Chest: PoH; Sunken: PoH | A | Good | No | - | - |
| 48 | Boating Course | Cave Chest: Submarine Chart; Raft Chest: Boko Baba Seed; Sunken: Sea Hearts Chart | A | Good | No | - | - |
| 49 | Five Star Isles | LP destroy Cannons: Golden Feather; Raft Chest: 20r; Submarine Chest: PoH; Sunken: PoH | A | Good | No | - | - |

## Every reward location

| Location | Sq | Reward | File check | Category | Stage | Effort | Tier |
|---|---:|---|---|---|---:|---:|---|
| Great Sea - Beedle Shop 20 Rupee Item | - | Bait Bag | no file (event, shop or mail) | Misc | 1 | 1 | B |
| Great Sea - Cyclos | - | Ballad of Gales | no file (event, shop or mail) | Misc | 6 | 1 | S |
| Great Sea - Ghost Ship Chest | - | Triforce Shard 4 | matches | Misc | 9 | 1 | Req |
| Great Sea - Goron Trading Reward | - | Piece of Heart | no file (event, shop or mail) | Long Side Quest, Expensive Purchase | 2 | 4 | A |
| Great Sea - Salvage Corp Gift | - | Treasure Chart 34 (salvage: Silver Rupee, sq 27) | no file (event, shop or mail) | Free Gift | 2 | 1 | B |
| Great Sea - Withered Trees | - | Piece of Heart | no file (event, shop or mail) | Long Side Quest | 6 | 4 | A |
| Hyrule Castle - Sword Chamber Chest | - | Master Sword Powerless | no file (event, shop or mail) | Misc | ? | 1 | Req |
| Mailbox - Beedle's Gold Membership Reward | - | Fill Up Coupon | no file (event, shop or mail) | Mail, Expensive Purchase, Obscure | 2 | 3 | B |
| Mailbox - Beedle's Silver Membership Reward | - | Complimentary ID | no file (event, shop or mail) | Mail, Expensive Purchase, Obscure | 2 | 3 | B |
| Mailbox - Letter Advertising Bombs | - | Beedle's Chart | no file (event, shop or mail) | Mail | 5 | 1 | A |
| Mailbox - Letter Advertising Rock Spire Shop Ship | - | Green Rupee = 1 rupees | no file (event, shop or mail) | Mail | 2 | 1 | C |
| Mailbox - Letter from Aryll | - | Red Rupee = 20 rupees | no file (event, shop or mail) | Mail, Dungeon | 7 | 1 | Dun |
| Mailbox - Letter from Baito | - | Red Rupee = 20 rupees | no file (event, shop or mail) | Mail, Dungeon | 9 | 1 | Dun |
| Mailbox - Letter from Baito's Mother | - | Piece of Heart | no file (event, shop or mail) | Mail | 2 | 1 | A |
| Mailbox - Letter from Grandma | - | Red Rupee = 20 rupees | no file (event, shop or mail) | Mail | 2 | 1 | B |
| Mailbox - Letter from Hoskit's Girlfriend | - | Piece of Heart 2 | no file (event, shop or mail) | Mail, Spoils Trading | 3 | 4 | A |
| Mailbox - Letter from Komali's Father | - | Piece of Heart | no file (event, shop or mail) | Mail | 4 | 1 | A |
| Mailbox - Letter from Orca | - | Red Rupee = 20 rupees | no file (event, shop or mail) | Mail, Dungeon | 4 | 1 | Dun |
| Mailbox - Letter from Tingle | - | INcredible Chart | no file (event, shop or mail) | Mail, Expensive Purchase, Dungeon | 7 | 2 | Dun |
| Forsaken Fortress - Chest Guarded by Bokoblin | 1 | Compass | matches | Dungeon | 7 | - | Req |
| Forsaken Fortress - Chest Inside Lower Jail Cell | 1 | Piece of Heart | matches | Dungeon | 7 | - | Dun |
| Forsaken Fortress - Chest Outside Upper Jail Cell | 1 | Dungeon Map | matches | Dungeon | 7 | - | Req |
| Forsaken Fortress - Chest on Bed | 1 | Yellow Rupee = 10 rupees | matches | Dungeon | 7 | - | Dun |
| Forsaken Fortress - Helmaroc King Heart Container | 1 | Heart Container | actor Bitem (item not in params) | Dungeon | 7 | - | Req |
| Forsaken Fortress - Phantom Ganon | 1 | Skull Hammer | matches | Dungeon | 7 | - | Req |
| Forsaken Fortress Sector - Old Man Ho Ho | 1 | Nothing | no file (event, shop or mail) | Ho Ho Hint | 2 | 1 | - |
| Forsaken Fortress Sector - Sunken Treasure | 1 | Silver Rupee = 200 rupees | matches | Sunken Treasure | 4 | 1 | A |
| Star Island - Blue Chu Chu | 2 | Blue Chu Jelly | no file (event, shop or mail) | Blue Chu Chu | 5 | 2 | B |
| Star Island - Cave Chest | 2 | Piece of Heart | matches | Combat Secret Cave | 5 | 4 | A |
| Star Island - Lookout Platform Chest | 2 | Golden Feather | matches | Platform | 2 | 2 | B |
| Star Island - Sunken Treasure | 2 | Silver Rupee = 200 rupees | matches | Sunken Treasure | 3 | 1 | A |
| Northern Fairy Island - Blue Chu Chu | 3 | Blue Chu Jelly | no file (event, shop or mail) | Blue Chu Chu | 3 | 2 | B |
| Northern Fairy Island - Great Fairy | 3 | Progressive Wallet | no file (event, shop or mail) | Great Fairy | 2 | 2 | S |
| Northern Fairy Island - Old Man Ho Ho | 3 | Nothing | no file (event, shop or mail) | Ho Ho Hint | 2 | 1 | - |
| Northern Fairy Island - Submarine Chest | 3 | Treasure Chart 22 (salvage: Silver Rupee, sq 10) | matches | Submarine | 2 | 2 | B |
| Northern Fairy Island - Sunken Treasure | 3 | Silver Rupee = 200 rupees | matches | Sunken Treasure | 3 | 1 | A |
| Gale Isle - Sunken Treasure | 4 | Silver Rupee = 200 rupees | salvage param: unverified | Sunken Treasure | 3 | 1 | A |
| Wind Temple - Behind Armos Chest | 4 | Small Key | matches | Dungeon | 8 | - | Req |
| Wind Temple - Behind Stone Head Chest | 4 | Joy Pendant | matches | Dungeon | 9 | - | Dun |
| Wind Temple - Behind Stone Head in Hidden Upper Room | 4 | Joy Pendant | pot param: unverified | Dungeon, Dungeon Secret | 9 | 2 | B |
| Wind Temple - Behind Stone Head in Many Cyclones Room | 4 | Joy Pendant | pot param: unverified | Dungeon, Dungeon Secret | 9 | 2 | B |
| Wind Temple - Between Dirt Patches Chest | 4 | Orange Rupee = 100 rupees | matches | Dungeon | 8 | - | Dun |
| Wind Temple - Big Key Chest | 4 | Big Key | matches | Dungeon | 9 | - | Req |
| Wind Temple - Cyclones Room Chest | 4 | Dungeon Map | matches | Dungeon | 8 | - | Req |
| Wind Temple - Hub Room Center Chest | 4 | Compass | matches | Dungeon | 8 | - | Req |
| Wind Temple - Hub Room Top Chest | 4 | Joy Pendant | matches | Dungeon | 8 | - | Dun |
| Wind Temple - Kill All Basement Room Enemies | 4 | Treasure Chart 5 (salvage: Piece of Heart, sq 28) | matches | Dungeon | 9 | - | Dun |
| Wind Temple - Left Alcove Chest | 4 | Joy Pendant | matches | Dungeon | 8 | - | Dun |
| Wind Temple - Molgera Heart Container | 4 | Heart Container | actor Bitem (item not in params) | Dungeon | 9 | - | Req |
| Wind Temple - Spike Wall Room Destroy Floors | 4 | Treasure Chart 35 (salvage: Silver Rupee, sq 30) | matches | Dungeon | 8 | - | Dun |
| Wind Temple - Spike Wall Room First Chest | 4 | Small Key | matches | Dungeon | 8 | - | Req |
| Wind Temple - Tingle Statue Chest | 4 | Wind Tingle Statue | matches | Dungeon, Tingle Chest | 8 | 2 | Req |
| Wind Temple - Wizzrobe Mini Boss | 4 | Hookshot | matches | Dungeon | 8 | - | Req |
| Crescent Moon Island - Blue Chu Chu North | 5 | Blue Chu Jelly | no file (event, shop or mail) | Blue Chu Chu | 3 | 2 | B |
| Crescent Moon Island - Blue Chu Chu South | 5 | Blue Chu Jelly | no file (event, shop or mail) | Blue Chu Chu | 3 | 2 | B |
| Crescent Moon Island - Chest on Island | 5 | Treasure Chart 10 (salvage: Silver Rupee, sq 17) | matches | Misc | 2 | 1 | B |
| Crescent Moon Island - Old Man Ho Ho | 5 | Nothing | no file (event, shop or mail) | Ho Ho Hint | 2 | 1 | - |
| Crescent Moon Island - Submarine Chest | 5 | Treasure Chart 9 (salvage: Silver Rupee, sq 43) | matches | Submarine | 2 | 2 | B |
| Crescent Moon Island - Sunken Treasure | 5 | Silver Rupee = 200 rupees | salvage param: unverified | Sunken Treasure | 3 | 1 | A |
| Seven Star Isles - Big Octo | 6 | Piece of Heart | matches | Big Octo | 4 | 3 | A |
| Seven Star Isles - Center Lookout Platform Chest | 6 | Red Rupee = 20 rupees | matches | Platform | 2 | 2 | C |
| Seven Star Isles - Northern Lookout Platform Chest | 6 | Golden Feather | matches | Platform | 2 | 2 | B |
| Seven Star Isles - Southern Lookout Platform Chest | 6 | Treasure Chart 16 (salvage: Silver Rupee, sq 38) | matches | Platform | 6 | 2 | B |
| Seven Star Isles - Sunken Treasure | 6 | Silver Rupee = 200 rupees | matches | Sunken Treasure | 5 | 1 | A |
| Overlook Island - Blue Chu Chu | 7 | Blue Chu Jelly | no file (event, shop or mail) | Blue Chu Chu | 9 | 2 | B |
| Overlook Island - Cave Chest | 7 | Triforce Shard 8 | matches | Combat Secret Cave | 9 | 4 | Req |
| Overlook Island - Sunken Treasure | 7 | Secret Cave Chart | matches | Sunken Treasure | 5 | 1 | A |
| Four Eye Reef - Destroy Cannons and Gunboats | 8 | Treasure Chart 19 (salvage: Island Hearts Chart, sq 14) | matches | Eye Reef Chests | 5 | 2 | A |
| Four Eye Reef - Sunken Treasure | 8 | Great Fairy Chart | matches | Sunken Treasure | 5 | 1 | A |
| Mother & Child Isles - Blue Chu Chu | 9 | Blue Chu Jelly | no file (event, shop or mail) | Blue Chu Chu | 3 | 2 | B |
| Mother & Child Isles - Inside Mother Isle | 9 | Fire Ice Arrows | no file (event, shop or mail) | Misc | 6 | 1 | S |
| Mother & Child Isles - Sunken Treasure | 9 | Silver Rupee = 200 rupees | actor SW (item not in params) | Sunken Treasure | 3 | 1 | A |
| Spectacle Island - Barrel Shooting First Prize | 10 | Piece of Heart | no file (event, shop or mail) | Minigame | 2 | 3 | A |
| Spectacle Island - Barrel Shooting Second Prize | 10 | Treasure Chart 17 (salvage: Silver Rupee, sq 40) | no file (event, shop or mail) | Minigame | 2 | 3 | B |
| Spectacle Island - Blue Chu Chu | 10 | Blue Chu Jelly | no file (event, shop or mail) | Blue Chu Chu | 3 | 2 | B |
| Spectacle Island - Sunken Treasure | 10 | Silver Rupee = 200 rupees | matches | Sunken Treasure | 3 | 1 | A |
| Windfall Island - Auction 100 Rupee | 11 | Swift Sail | no file (event, shop or mail) | Expensive Purchase, Minigame | 2 | 3 | S |
| Windfall Island - Auction 40 Rupee | 11 | Joy Pendant | no file (event, shop or mail) | Expensive Purchase, Minigame | 2 | 3 | C |
| Windfall Island - Auction 5 Rupee | 11 | Treasure Chart 18 (salvage: Purple Rupee, sq 11) | no file (event, shop or mail) | Expensive Purchase, Minigame | 2 | 3 | B |
| Windfall Island - Auction 60 Rupee | 11 | Treasure Chart 38 (salvage: Piece of Heart, sq 22) | no file (event, shop or mail) | Expensive Purchase, Minigame | 2 | 3 | A |
| Windfall Island - Auction 80 Rupee | 11 | Piece of Heart | no file (event, shop or mail) | Expensive Purchase, Minigame | 2 | 3 | A |
| Windfall Island - Battle Squid First Prize | 11 | Piece of Heart | no file (event, shop or mail) | Battle Squid | 2 | 3 | A |
| Windfall Island - Battle Squid Second Prize | 11 | Treasure Chart 7 (salvage: Silver Rupee, sq 2) | no file (event, shop or mail) | Battle Squid | 2 | 3 | B |
| Windfall Island - Battle Squid Under 20 Prize | 11 | Treasure Chart 23 (salvage: Piece of Heart, sq 36) | no file (event, shop or mail) | Battle Squid | 2 | 3 | A |
| Windfall Island - Cafe Postman Delivery | 11 | Moblin's Letter | no file (event, shop or mail) | Short Side Quest | 2 | 2 | Req |
| Windfall Island - Dampa Pig Minigame | 11 | Treasure Chart 42 (salvage: Silver Rupee, sq 4) | no file (event, shop or mail) | Spoils Trading, Minigame | 3 | 3 | B |
| Windfall Island - House of Wealth Chest | 11 | Red Rupee = 20 rupees | matches | Misc | 2 | 1 | B |
| Windfall Island - Ivan Catch Killer Bees | 11 | Piece of Heart | no file (event, shop or mail) | Short Side Quest | 2 | 2 | A |
| Windfall Island - Kamo Full Moon Picture | 11 | Treasure Chart 31 (salvage: Piece of Heart, sq 41) | no file (event, shop or mail) | Long Side Quest | 2 | 3 | A |
| Windfall Island - Kane Decorate Postman Statue | 11 | Purple Rupee = 50 rupees | no file (event, shop or mail) | Obscure, Expensive Purchase, Long Side Quest | 2 | 3 | C |
| Windfall Island - Kane Decorate Shop Guru | 11 | Purple Rupee = 50 rupees | no file (event, shop or mail) | Obscure, Expensive Purchase, Long Side Quest | 2 | 3 | C |
| Windfall Island - Kane Decorate Six Flags | 11 | Red Rupee = 20 rupees | no file (event, shop or mail) | Obscure, Expensive Purchase, Long Side Quest | 2 | 3 | D |
| Windfall Island - Kane Decorate Six Idols | 11 | Red Rupee = 20 rupees | no file (event, shop or mail) | Obscure, Expensive Purchase, Long Side Quest | 2 | 3 | D |
| Windfall Island - Kreeb Light the Lighthouse | 11 | Piece of Heart | no file (event, shop or mail) | Short Side Quest | 8 | 2 | A |
| Windfall Island - Lenzo Become Assistant | 11 | Progressive Picto Box | no file (event, shop or mail) | Long Side Quest | 2 | 3 | S |
| Windfall Island - Lenzo Bring Forest Firefly | 11 | Joy Pendant | no file (event, shop or mail) | Long Side Quest | 3 | 3 | C |
| Windfall Island - Lenzo House Left Chest | 11 | Treasure Chart 29 (salvage: Silver Rupee, sq 9) | matches | Short Side Quest | 2 | 2 | B |
| Windfall Island - Lenzo House Right Chest | 11 | Purple Rupee = 50 rupees | matches | Short Side Quest | 2 | 2 | B |
| Windfall Island - Linda and Anton | 11 | Piece of Heart | no file (event, shop or mail) | Long Side Quest | 2 | 3 | A |
| Windfall Island - Maggie Delivery Reward | 11 | Piece of Heart | no file (event, shop or mail) | Short Side Quest | 2 | 2 | A |
| Windfall Island - Maggie Free Item | 11 | Maggie's Letter | no file (event, shop or mail) | Free Gift | 2 | 1 | Req |
| Windfall Island - Maggie's Father Give 20 Skull Necklaces | 11 | Treasure Chart 2 (salvage: Piece of Heart, sq 16) | no file (event, shop or mail) | Spoils Trading | 3 | 3 | A |
| Windfall Island - Mila Catch Thief | 11 | Empty Bottle | no file (event, shop or mail) | Short Side Quest | 2 | 2 | S |
| Windfall Island - Minenco Miss Windfall Picture | 11 | Treasure Chart 33 (salvage: Piece of Heart, sq 49) | no file (event, shop or mail) | Short Side Quest | 2 | 2 | A |
| Windfall Island - Mrs. Marie 1 Joy Pendant | 11 | Red Rupee = 20 rupees | no file (event, shop or mail) | Spoils Trading, Short Side Quest | 3 | 3 | D |
| Windfall Island - Mrs. Marie 21 Joy Pendant | 11 | Cabana Deed | no file (event, shop or mail) | Spoils Trading, Short Side Quest | 3 | 3 | S |
| Windfall Island - Mrs. Marie 40 Joy Pendant | 11 | Treasure Chart 45 (salvage: Silver Rupee, sq 6) | no file (event, shop or mail) | Spoils Trading, Short Side Quest | 3 | 4 | C |
| Windfall Island - Mrs. Marie Catch Killer Bees | 11 | Purple Rupee = 50 rupees | no file (event, shop or mail) | Short Side Quest | 2 | 2 | B |
| Windfall Island - Pirate Ship Chest | 11 | Bombs | matches | Minigame | 2 | 3 | Req |
| Windfall Island - Pompie & Vera Secret Meeting Photo | 11 | Treasure Chart 24 (salvage: Silver Rupee, sq 3) | no file (event, shop or mail) | Short Side Quest | 2 | 2 | B |
| Windfall Island - Potion Shop 15 Blue Chu | 11 | Blue Potion | no file (event, shop or mail) | Spoils Trading, Long Side Quest | 3 | 3 | B |
| Windfall Island - Potion Shop 15 Green Chu | 11 | Green Potion | no file (event, shop or mail) | Spoils Trading | 3 | 3 | B |
| Windfall Island - Sam Decorate Island | 11 | Piece of Heart | no file (event, shop or mail) | Long Side Quest | 2 | 3 | A |
| Windfall Island - Sunken Treasure | 11 | Purple Rupee = 50 rupees | salvage param: unverified | Sunken Treasure | 3 | 1 | A |
| Windfall Island - Tingle First Gift | 11 | Tingle Bottle | no file (event, shop or mail) | Free Gift | 2 | 1 | S |
| Windfall Island - Tingle Second Gift | 11 | Tingle's Chart | no file (event, shop or mail) | Free Gift | 2 | 1 | A |
| Windfall Island - Tott Teach Rhythm | 11 | Song of Passing | no file (event, shop or mail) | Free Gift | 2 | 1 | S |
| Windfall Island - Transparent Chest | 11 | Piece of Heart | matches | Short Side Quest | 8 | 2 | A |
| Windfall Island - Windfall Jail Maze Chest | 11 | Progressive Picto Box | matches | Island Puzzle | 2 | 2 | S |
| Windfall Island - Zunari Exotic Flower | 11 | Magic Armor | no file (event, shop or mail) | Short Side Quest | 2 | 2 | S |
| Pawprint Isle - Blue Chu Chu | 12 | Blue Chu Jelly | no file (event, shop or mail) | Blue Chu Chu | 3 | 2 | B |
| Pawprint Isle - Chu Chu Cave Chest | 12 | Piece of Heart | matches | Puzzle Secret Cave | 2 | 3 | A |
| Pawprint Isle - Chu Chu Cave Chest Behind Left Boulder | 12 | Purple Rupee = 50 rupees | matches | Puzzle Secret Cave | 5 | 2 | B |
| Pawprint Isle - Chu Chu Cave Chest Behind Right Boulder | 12 | Joy Pendant | matches | Puzzle Secret Cave | 5 | 2 | B |
| Pawprint Isle - Chu Chu Cave Chest Scale Wall | 12 | Red Rupee = 20 rupees | matches | Puzzle Secret Cave | 3 | 3 | D |
| Pawprint Isle - Lookout Platform Defeat Enemies | 12 | Red Rupee = 20 rupees | matches | Platform | 2 | 2 | C |
| Pawprint Isle - Sunken Treasure | 12 | Piece of Heart | matches | Sunken Treasure | 5 | 1 | A |
| Pawprint Isle - Wizzrobe Cave Chest | 12 | Treasure Chart 46 (salvage: Piece of Heart, sq 46) | matches | Combat Secret Cave | 9 | 4 | A |
| Dragon Roost Cavern - Big Key Chest | 13 | Big Key | matches | Dungeon | 3 | - | Req |
| Dragon Roost Cavern - Bird's Nest | 13 | Small Key | pot param: unverified | Dungeon | 2 | - | Req |
| Dragon Roost Cavern - Boarded Up Chest | 13 | Small Key | matches | Dungeon | 2 | - | Req |
| Dragon Roost Cavern - Boss Stairs Left Chest | 13 | Yellow Rupee = 10 rupees | matches | Dungeon | 3 | - | Dun |
| Dragon Roost Cavern - Boss Stairs Right Chest | 13 | Knights Crest | matches | Dungeon | 3 | - | Dun |
| Dragon Roost Cavern - Boss Stairs Right Pot | 13 | Joy Pendant | pot param: unverified | Dungeon, Dungeon Secret | 3 | 2 | B |
| Dragon Roost Cavern - Dark Room Chest | 13 | Joy Pendant | matches | Dungeon | 2 | - | Dun |
| Dragon Roost Cavern - First Room Chest | 13 | Small Key | matches | Dungeon | 2 | - | Req |
| Dragon Roost Cavern - Gohma Heart Container | 13 | Heart Container | actor Bitem (item not in params) | Dungeon | 3 | - | Req |
| Dragon Roost Cavern - Mini Boss | 13 | Grappling Hook | no file (event, shop or mail) | Dungeon | 2 | - | Req |
| Dragon Roost Cavern - Pot Room Chest | 13 | Treasure Chart 39 (salvage: Silver Rupee, sq 13) | matches | Dungeon | 2 | - | Dun |
| Dragon Roost Cavern - Pot on Upper Shelf in Pot Room | 13 | Joy Pendant | pot param: unverified | Dungeon, Dungeon Secret | 2 | 2 | B |
| Dragon Roost Cavern - Rat Room Boarded Up Chest | 13 | Small Key | matches | Dungeon | 2 | - | Req |
| Dragon Roost Cavern - Rat Room Chest | 13 | Compass | matches | Dungeon | 2 | - | Req |
| Dragon Roost Cavern - Swing Across Lava Chest | 13 | Treasure Chart 11 (salvage: Silver Rupee, sq 5) | matches | Dungeon | 3 | - | Dun |
| Dragon Roost Cavern - Tingle Statue Chest | 13 | Dragon Tingle Statue | matches | Dungeon, Tingle Chest | 5 | 2 | Req |
| Dragon Roost Cavern - Under Rope Bridge Chest | 13 | Joy Pendant | matches | Dungeon | 3 | - | Dun |
| Dragon Roost Cavern - Water Jug Alcove Chest | 13 | Dungeon Map | matches | Dungeon | 2 | - | Req |
| Dragon Roost Cavern - Water Jug On Upper Shelf | 13 | Joy Pendant | pot param: unverified | Dungeon, Dungeon Secret | 2 | 2 | B |
| Dragon Roost Island - Baito Mail Game | 13 | Note to Mom | no file (event, shop or mail) | Minigame | 2 | 3 | Req |
| Dragon Roost Island - Boulder Chest | 13 | Silver Rupee = 200 rupees | matches | Island Puzzle | 2 | 2 | A |
| Dragon Roost Island - Cave Chest | 13 | Purple Rupee = 50 rupees | matches | Combat Secret Cave | 5 | 4 | D |
| Dragon Roost Island - Fly Across Platforms Around Island | 13 | Orange Rupee = 100 rupees | matches | Island Puzzle | 4 | 2 | A |
| Dragon Roost Island - Hoskit Give 20 Golden Feathers | 13 | Orange Rupee = 100 rupees | no file (event, shop or mail) | Spoils Trading | 3 | 3 | B |
| Dragon Roost Island - Sunken Treasure | 13 | Silver Rupee = 200 rupees | matches | Sunken Treasure | 3 | 1 | A |
| Dragon Roost Island - Wind Shrine | 13 | Wind's Requiem | no file (event, shop or mail) | Misc | 2 | 1 | Req |
| Flight Control Platform - First Prize | 14 | Piece of Heart | no file (event, shop or mail) | Minigame | 4 | 4 | A |
| Flight Control Platform - Old Man Ho Ho | 14 | Nothing | no file (event, shop or mail) | Ho Ho Hint | 2 | 1 | - |
| Flight Control Platform - Submarine Chest | 14 | Platform Chart | matches | Submarine | 6 | 2 | A |
| Flight Control Platform - Sunken Treasure | 14 | Island Hearts Chart | matches | Sunken Treasure | 5 | 1 | A |
| Western Fairy Island - Blue Chu Chu | 15 | Blue Chu Jelly | no file (event, shop or mail) | Blue Chu Chu | 3 | 2 | B |
| Western Fairy Island - Great Fairy | 15 | Progressive Quiver | no file (event, shop or mail) | Great Fairy | 7 | 2 | S |
| Western Fairy Island - Lookout Platform Chest | 15 | Skull Necklace | matches | Platform | 2 | 2 | B |
| Western Fairy Island - Sunken Treasure | 15 | Silver Rupee = 200 rupees | matches | Sunken Treasure | 4 | 1 | A |
| Rock Spire Isle - Beedle 500 Rupee Item | 16 | Empty Bottle | no file (event, shop or mail) | Expensive Purchase | 2 | 2 | S |
| Rock Spire Isle - Beedle 900 Rupee Item | 16 | Treasure Chart 4 (salvage: Piece of Heart, sq 39) | no file (event, shop or mail) | Expensive Purchase | 2 | 2 | A |
| Rock Spire Isle - Beedle 950 Rupee Item | 16 | Piece of Heart | no file (event, shop or mail) | Expensive Purchase | 2 | 2 | A |
| Rock Spire Isle - Blue Chu Chu | 16 | Blue Chu Jelly | no file (event, shop or mail) | Blue Chu Chu | 5 | 2 | B |
| Rock Spire Isle - Cave Chest | 16 | Treasure Chart 37 (salvage: Silver Rupee, sq 20) | matches | Combat Secret Cave | 5 | 4 | C |
| Rock Spire Isle - Center Lookout Platform Chest | 16 | Red Rupee = 20 rupees | matches | Platform | 2 | 2 | C |
| Rock Spire Isle - Defeat Southeast Gunboat | 16 | Piece of Heart | matches | Gunboat | 5 | 3 | A |
| Rock Spire Isle - Eastern Lookout Platform Destroy Cannons | 16 | Golden Feather | matches | Platform | 4 | 2 | B |
| Rock Spire Isle - Sunken Treasure | 16 | Piece of Heart | matches | Sunken Treasure | 3 | 1 | A |
| Rock Spire Isle - Western Lookout Platform Destroy Cannons | 16 | Orange Rupee = 100 rupees | matches | Platform | 4 | 2 | A |
| Tingle Island - Ankle All Statues Reward | 17 | Rainbow Rupee = 500 rupees | no file (event, shop or mail) | Misc | 9 | 4 | A |
| Tingle Island - Big Octo | 17 | Piece of Heart | matches | Big Octo | 4 | 3 | A |
| Tingle Island - Blue Chu Chu | 17 | Blue Chu Jelly | no file (event, shop or mail) | Blue Chu Chu | 3 | 2 | B |
| Tingle Island - Sunken Treasure | 17 | Silver Rupee = 200 rupees | matches | Sunken Treasure | 3 | 1 | A |
| Northern Triangle Island - Sunken Treasure | 18 | Octo Chart | matches | Sunken Treasure | 5 | 1 | A |
| Eastern Fairy Island - Blue Chu Chu | 19 | Blue Chu Jelly | no file (event, shop or mail) | Blue Chu Chu | 3 | 2 | B |
| Eastern Fairy Island - Great Fairy | 19 | Progressive Bomb Bag | no file (event, shop or mail) | Great Fairy | 5 | 2 | S |
| Eastern Fairy Island - Lookout Platform Defeat Cannons and Enemies | 19 | Boko Baba Seed | matches | Platform | 4 | 2 | B |
| Eastern Fairy Island - Sunken Treasure | 19 | Silver Rupee = 200 rupees | matches | Sunken Treasure | 4 | 1 | A |
| Fire Mountain - Big Octo | 20 | Orange Rupee = 100 rupees | matches | Big Octo | 4 | 3 | B |
| Fire Mountain - Interior Chest | 20 | Power Bracelets | matches | Puzzle Secret Cave, Combat Secret Cave | 8 | 4 | Req |
| Fire Mountain - Lookout Platform Chest | 20 | Yellow Rupee = 10 rupees | matches | Platform | 2 | 2 | C |
| Fire Mountain - Lookout Platform Destroy Cannons | 20 | Golden Feather | matches | Platform | 4 | 2 | B |
| Fire Mountain - Sunken Treasure | 20 | Silver Rupee = 200 rupees | matches | Sunken Treasure | 5 | 1 | A |
| Star Belt Archipelago - Lookout Platform Chest | 21 | Treasure Chart 44 (salvage: Silver Rupee, sq 32) | matches | Platform | 2 | 2 | B |
| Star Belt Archipelago - Sunken Treasure | 21 | Silver Rupee = 200 rupees | matches | Sunken Treasure | 4 | 1 | A |
| Three Eye Reef - Destroy Cannons and Gunboats | 22 | Treasure Chart 32 (salvage: Sea Hearts Chart, sq 48) | matches | Eye Reef Chests | 5 | 2 | A |
| Three Eye Reef - Sunken Treasure | 22 | Piece of Heart | matches | Sunken Treasure | 3 | 1 | A |
| Greatfish Isle - Hidden Chest | 23 | Piece of Heart | matches | Island Puzzle | 4 | 2 | A |
| Greatfish Isle - Sunken Treasure | 23 | Triforce Shard 1 | matches | Sunken Treasure | 5 | 1 | Req |
| Cyclops Reef - Destroy Cannons and Gunboats | 24 | Treasure Chart 21 (salvage: Light Ring Chart, sq 24) | matches | Eye Reef Chests | 5 | 2 | A |
| Cyclops Reef - Lookout Platform Defeat Enemies | 24 | Golden Feather | matches | Platform | 2 | 2 | B |
| Cyclops Reef - Sunken Treasure | 24 | Light Ring Chart | matches | Sunken Treasure | 5 | 1 | A |
| Six Eye Reef - Destroy Cannons and Gunboats | 25 | Treasure Chart 26 (salvage: Octo Chart, sq 18) | matches | Eye Reef Chests | 5 | 2 | A |
| Six Eye Reef - Lookout Platform Destroy Cannons | 25 | Skull Necklace | matches | Platform | 4 | 2 | B |
| Six Eye Reef - Submarine Chest | 25 | Piece of Heart | matches | Submarine | 2 | 2 | A |
| Six Eye Reef - Sunken Treasure | 25 | Silver Rupee = 200 rupees | matches | Sunken Treasure | 6 | 1 | A |
| Ganon's Tower - Defeat Ganondorf | 26 | Game Beatable | no file (event, shop or mail) | Always Progression | ? | - | Req |
| Ganon's Tower - Maze Chest | 26 | Light Arrow | matches | Dungeon | ? | - | Dun |
| Tower of the Gods - Big Key Chest | 26 | Big Key | matches | Dungeon | 6 | - | Req |
| Tower of the Gods - Chest Behind Bombable Wall | 26 | Dungeon Map | matches | Dungeon | 5 | - | Req |
| Tower of the Gods - Darknut Mini Boss | 26 | Progressive Bow | matches | Dungeon | 5 | - | Req |
| Tower of the Gods - Eastern Pot in Big Key Chest Room | 26 | Joy Pendant | actor kotubo (item not in params) | Dungeon, Dungeon Secret | 6 | 2 | B |
| Tower of the Gods - First Armos Knights Chest | 26 | Joy Pendant | matches | Dungeon | 6 | - | Dun |
| Tower of the Gods - Floating Platforms Room Lower Chest | 26 | Small Key | matches | Dungeon | 5 | - | Req |
| Tower of the Gods - Floating Platforms Room Upper Chest | 26 | Joy Pendant | matches | Dungeon | 6 | - | Dun |
| Tower of the Gods - Gohdan Heart Container | 26 | Heart Container | actor Bitem (item not in params) | Dungeon | 6 | - | Req |
| Tower of the Gods - Hop Across Floating Boxes Chest | 26 | Small Key | matches | Dungeon | 5 | - | Req |
| Tower of the Gods - Light Two Torches Chest | 26 | Joy Pendant | matches | Dungeon | 5 | - | Dun |
| Tower of the Gods - Pot Behind Bombable Wall | 26 | Joy Pendant | actor kotubo (item not in params) | Dungeon, Dungeon Secret | 5 | 2 | B |
| Tower of the Gods - Second Armos Knights Chest | 26 | Treasure Chart 30 (salvage: Piece of Heart, sq 12) | matches | Dungeon | 5 | - | Dun |
| Tower of the Gods - Shoot Eye Above Skulls Chest | 26 | Treasure Chart 6 (salvage: Silver Rupee, sq 25) | matches | Dungeon | 6 | - | Dun |
| Tower of the Gods - Skull Room Chest | 26 | Compass | matches | Dungeon | 5 | - | Req |
| Tower of the Gods - Stone Tablet | 26 | Command Melody | no file (event, shop or mail) | Dungeon | 5 | - | Dun |
| Tower of the Gods - Tingle Statue Chest | 26 | Goddess Tingle Statue | matches | Dungeon, Tingle Chest | 5 | 2 | Req |
| Tower of the Gods Sector - Sunken Treasure | 26 | Silver Rupee = 200 rupees | matches | Sunken Treasure | 3 | 1 | A |
| Eastern Triangle Island - Sunken Treasure | 27 | Silver Rupee = 200 rupees | matches | Sunken Treasure | 3 | 1 | A |
| Thorned Fairy Island - Blue Chu Chu | 28 | Blue Chu Jelly | no file (event, shop or mail) | Blue Chu Chu | 3 | 2 | B |
| Thorned Fairy Island - Great Fairy | 28 | Progressive Quiver | no file (event, shop or mail) | Great Fairy | 7 | 2 | S |
| Thorned Fairy Island - Northeastern Lookout Platform Destroy Cannons | 28 | Golden Feather | matches | Platform | 4 | 2 | B |
| Thorned Fairy Island - Southwestern Lookout Platform Defeat Enemies | 28 | Boko Baba Seed | matches | Platform | 4 | 2 | B |
| Thorned Fairy Island - Sunken Treasure | 28 | Piece of Heart | matches | Sunken Treasure | 9 | 1 | A |
| Needle Rock Isle - Blue Chu Chu | 29 | Blue Chu Jelly | no file (event, shop or mail) | Blue Chu Chu | 3 | 2 | B |
| Needle Rock Isle - Cave Chest | 29 | Orange Rupee = 100 rupees | matches | Puzzle Secret Cave | 8 | 3 | B |
| Needle Rock Isle - Chest | 29 | Piece of Heart | matches | Island Puzzle | 2 | 2 | A |
| Needle Rock Isle - Golden Gunboat | 29 | Triforce Chart 3 | matches | Gunboat | 5 | 3 | Req |
| Needle Rock Isle - Sunken Treasure | 29 | Silver Rupee = 200 rupees | matches | Sunken Treasure | 4 | 1 | A |
| Islet of Steel - Interior Chest | 30 | Triforce Chart 1 | matches | Misc | 5 | 1 | Req |
| Islet of Steel - Lookout Platform Defeat Enemies | 30 | Skull Necklace | matches | Platform | 6 | 2 | B |
| Islet of Steel - Sunken Treasure | 30 | Silver Rupee = 200 rupees | matches | Sunken Treasure | 8 | 1 | A |
| Stone Watcher Island - Blue Chu Chu | 31 | Blue Chu Jelly | no file (event, shop or mail) | Blue Chu Chu | 3 | 2 | B |
| Stone Watcher Island - Cave Chest | 31 | Triforce Shard 7 | matches | Combat Secret Cave | 8 | 4 | Req |
| Stone Watcher Island - Lookout Platform Chest | 31 | Red Rupee = 20 rupees | matches | Platform | 2 | 2 | C |
| Stone Watcher Island - Lookout Platform Destroy Cannons | 31 | Piece of Heart | matches | Platform | 4 | 2 | A |
| Stone Watcher Island - Old Man Ho Ho | 31 | Nothing | no file (event, shop or mail) | Ho Ho Hint | 2 | 1 | - |
| Stone Watcher Island - Sunken Treasure | 31 | Triforce Shard 3 | matches | Sunken Treasure | ? | 1 | Req |
| Southern Triangle Island - Sunken Treasure | 32 | Silver Rupee = 200 rupees | salvage param: unverified | Sunken Treasure | 4 | 1 | A |
| Private Oasis - Big Octo | 33 | Orange Rupee = 100 rupees | matches | Big Octo | 4 | 3 | B |
| Private Oasis - Cabana Labyrinth Lower Floor Chest | 33 | Orange Rupee = 100 rupees | matches | Puzzle Secret Cave | 7 | 4 | C |
| Private Oasis - Cabana Labyrinth Upper Floor Chest | 33 | Triforce Shard 2 | matches | Puzzle Secret Cave | 7 | 4 | Req |
| Private Oasis - Old Man Ho Ho | 33 | Nothing | no file (event, shop or mail) | Ho Ho Hint | 2 | 1 | - |
| Private Oasis - Sunken Treasure | 33 | Silver Rupee = 200 rupees | matches | Sunken Treasure | 4 | 1 | A |
| Private Oasis - Top of Waterfall Chest | 33 | Treasure Chart 27 (salvage: Silver Rupee, sq 21) | matches | Island Puzzle | 4 | 2 | B |
| Bomb Island - Cave Chest | 34 | Piece of Heart | matches | Puzzle Secret Cave | 5 | 3 | A |
| Bomb Island - Lookout Platform Defeat Enemies | 34 | Red Rupee = 20 rupees | matches | Platform | 2 | 2 | C |
| Bomb Island - Old Man Ho Ho | 34 | Nothing | no file (event, shop or mail) | Ho Ho Hint | 2 | 1 | - |
| Bomb Island - Submarine Chest | 34 | Empty Bottle | matches | Submarine | 2 | 2 | S |
| Bomb Island - Sunken Treasure | 34 | Piece of Heart | matches | Sunken Treasure | 9 | 1 | A |
| Birds Peak Rock - Blue Chu Chu | 35 | Blue Chu Jelly | no file (event, shop or mail) | Blue Chu Chu | 3 | 2 | B |
| Birds Peak Rock - Cave Chest | 35 | Triforce Chart 3 | differs: the chest byte is the randomizer's Triforce Chart 2 (numbering only, see the main doc) | Puzzle Secret Cave | 2 | 3 | Req |
| Birds Peak Rock - Sunken Treasure | 35 | Silver Rupee = 200 rupees | matches | Sunken Treasure | 8 | 1 | A |
| Diamond Steppe Island - Big Octo | 36 | Orange Rupee = 100 rupees | matches | Big Octo | 4 | 3 | B |
| Diamond Steppe Island - Blue Chu Chu | 36 | Blue Chu Jelly | no file (event, shop or mail) | Blue Chu Chu | 9 | 2 | B |
| Diamond Steppe Island - Maze First Chest | 36 | Joy Pendant | matches | Puzzle Secret Cave | 9 | 4 | D |
| Diamond Steppe Island - Maze Second Chest | 36 | Ghost Ship Chart | matches | Puzzle Secret Cave | 9 | 4 | Req |
| Diamond Steppe Island - Sunken Treasure | 36 | Piece of Heart | matches | Sunken Treasure | 3 | 1 | A |
| Five Eye Reef - Destroy Cannons | 37 | Treasure Chart 41 (salvage: Great Fairy Chart, sq 8) | matches | Eye Reef Chests | 4 | 2 | A |
| Five Eye Reef - Lookout Platform Chest | 37 | Golden Feather | matches | Platform | 2 | 2 | B |
| Five Eye Reef - Sunken Treasure | 37 | Silver Rupee = 200 rupees | matches | Sunken Treasure | 9 | 1 | A |
| Shark Island - Blue Chu Chu | 38 | Blue Chu Jelly | no file (event, shop or mail) | Blue Chu Chu | 8 | 2 | B |
| Shark Island - Cave Chest | 38 | Silver Rupee = 200 rupees | matches | Combat Secret Cave | 8 | 4 | B |
| Shark Island - Sunken Treasure | 38 | Silver Rupee = 200 rupees | matches | Sunken Treasure | 6 | 1 | A |
| Southern Fairy Island - Blue Chu Chu | 39 | Blue Chu Jelly | no file (event, shop or mail) | Blue Chu Chu | 3 | 2 | B |
| Southern Fairy Island - Great Fairy | 39 | Progressive Bomb Bag | no file (event, shop or mail) | Great Fairy | 5 | 2 | S |
| Southern Fairy Island - Lookout Platform Destroy Northwest Cannons | 39 | Treasure Chart 40 (salvage: Silver Rupee, sq 45) | matches | Platform | 4 | 2 | B |
| Southern Fairy Island - Lookout Platform Destroy Southeast Cannons | 39 | Skull Necklace | matches | Platform | 4 | 2 | B |
| Southern Fairy Island - Sunken Treasure | 39 | Piece of Heart | matches | Sunken Treasure | 3 | 1 | A |
| Ice Ring Isle - Frozen Chest | 40 | Treasure Chart 36 (salvage: Silver Rupee, sq 35) | matches | Island Puzzle | 8 | 2 | B |
| Ice Ring Isle - Inner Cave Chest | 40 | Orange Rupee = 100 rupees | matches | Puzzle Secret Cave, Combat Secret Cave | 8 | 4 | C |
| Ice Ring Isle - Interior Chest | 40 | Iron Boots | matches | Puzzle Secret Cave | 8 | 3 | Req |
| Ice Ring Isle - Sunken Treasure | 40 | Silver Rupee = 200 rupees | matches | Sunken Treasure | 3 | 1 | A |
| Forbidden Woods - Big Key Chest | 41 | Big Key | matches | Dungeon | 4 | - | Req |
| Forbidden Woods - Boko Baba Climb Chest | 41 | Treasure Chart 1 (salvage: Silver Rupee, sq 33) | matches | Dungeon | 4 | - | Dun |
| Forbidden Woods - Chest Across Hanging Flower | 41 | Yellow Rupee = 10 rupees | matches | Dungeon | 4 | - | Dun |
| Forbidden Woods - Double Mothula Room Chest | 41 | Joy Pendant | matches | Dungeon | 4 | - | Dun |
| Forbidden Woods - First Room Chest | 41 | Dungeon Map | matches | Dungeon | 4 | - | Req |
| Forbidden Woods - Highest Pot in Vine Maze | 41 | Joy Pendant | pot param: unverified | Dungeon, Dungeon Secret | 4 | 2 | B |
| Forbidden Woods - Hole In Tree Chest | 41 | Red Rupee = 20 rupees | matches | Dungeon | 4 | - | Dun |
| Forbidden Woods - Inside Hollow Tree Chest | 41 | Knights Crest | matches | Dungeon | 4 | - | Dun |
| Forbidden Woods - Kalle Demos Heart Container | 41 | Heart Container | actor Bitem (item not in params) | Dungeon | 4 | - | Req |
| Forbidden Woods - Locked Tree Trunk Chest | 41 | Treasure Chart 15 (salvage: Piece of Heart, sq 47) | matches | Dungeon | 4 | - | Dun |
| Forbidden Woods - Morth Pit Chest | 41 | Yellow Rupee = 10 rupees | matches | Dungeon | 4 | - | Dun |
| Forbidden Woods - Mothula Mini Boss Chest | 41 | Boomerang | matches | Dungeon | 4 | - | Req |
| Forbidden Woods - Past Seeds Hanging by Vines Chest | 41 | Joy Pendant | matches | Dungeon | 4 | - | Dun |
| Forbidden Woods - Pot High Above Hollow Tree | 41 | Joy Pendant | pot param: unverified | Dungeon, Dungeon Secret | 4 | 2 | B |
| Forbidden Woods - Tall Room Chest | 41 | Joy Pendant | matches | Dungeon | 4 | - | Dun |
| Forbidden Woods - Tingle Statue Chest | 41 | Forbidden Tingle Statue | matches | Dungeon, Tingle Chest | 5 | 2 | Req |
| Forbidden Woods - Vine Maze Left Chest | 41 | Compass | matches | Dungeon | 4 | - | Req |
| Forbidden Woods - Vine Maze Right Chest | 41 | Small Key | matches | Dungeon | 4 | - | Req |
| Forest Haven - Chest on Small Island | 41 | Treasure Chart 3 (salvage: Silver Rupee, sq 19) | matches | Island Puzzle | 4 | 2 | B |
| Forest Haven - On Tree Branch | 41 | Deku Leaf | pot param: unverified | Island Puzzle | 3 | 2 | Req |
| Forest Haven - Sunken Treasure | 41 | Piece of Heart | matches | Sunken Treasure | 3 | 1 | A |
| Cliff Plateau Isles - Blue Chu Chu | 42 | Blue Chu Jelly | no file (event, shop or mail) | Blue Chu Chu | 4 | 2 | B |
| Cliff Plateau Isles - Cave Chest | 42 | Joy Pendant | matches | Puzzle Secret Cave | 2 | 3 | C |
| Cliff Plateau Isles - Highest Isle Chest | 42 | Treasure Chart 25 (salvage: Silver Rupee, sq 1) | matches | Puzzle Secret Cave | 4 | 3 | B |
| Cliff Plateau Isles - Lookout Platform Chest | 42 | Boko Baba Seed | matches | Platform | 2 | 2 | B |
| Cliff Plateau Isles - Sunken Treasure | 42 | Triforce Shard 5 | matches | Sunken Treasure | 3 | 1 | Req |
| Horseshoe Island - Blue Chu Chu | 43 | Blue Chu Jelly | no file (event, shop or mail) | Blue Chu Chu | 4 | 2 | B |
| Horseshoe Island - Cave Chest | 43 | Treasure Chart 8 (salvage: Silver Rupee, sq 15) | matches | Combat Secret Cave | 4 | 4 | C |
| Horseshoe Island - Northwestern Lookout Platform Chest | 43 | Treasure Chart 43 (salvage: Triforce Shard 6, sq 44) | matches | Platform | 2 | 2 | B |
| Horseshoe Island - Old Man Ho Ho | 43 | Nothing | no file (event, shop or mail) | Ho Ho Hint | 4 | 1 | - |
| Horseshoe Island - Play Golf | 43 | Treasure Chart 28 (salvage: Silver Rupee, sq 29) | matches | Island Puzzle | 4 | 2 | B |
| Horseshoe Island - Southeastern Lookout Platform Chest | 43 | Golden Feather | matches | Platform | 2 | 2 | B |
| Horseshoe Island - Sunken Treasure | 43 | Silver Rupee = 200 rupees | matches | Sunken Treasure | 3 | 1 | A |
| Outset Island - Dig up Black Soil | 44 | Piece of Heart | matches | Island Puzzle | 8 | 2 | A |
| Outset Island - Great Fairy | 44 | Progressive Wallet | no file (event, shop or mail) | Great Fairy | 5 | 2 | S |
| Outset Island - Jabun's Cave Chest | 44 | Nayru's Pearl | no file (event, shop or mail) | Island Puzzle | 5 | 2 | Req |
| Outset Island - Mesa's House Chest | 44 | Red Rupee = 20 rupees | matches | Misc | 2 | 1 | B |
| Outset Island - Old Man Ho Ho | 44 | Nothing | no file (event, shop or mail) | Ho Ho Hint | 1 | 1 | - |
| Outset Island - Orca Give 10 Knight's Crests | 44 | Hurricane Spin | no file (event, shop or mail) | Spoils Trading | 8 | 4 | S |
| Outset Island - Orca Hit 500 Times | 44 | Piece of Heart | no file (event, shop or mail) | Obscure | 1 | 4 | A |
| Outset Island - Savage Labyrinth Floor 30 | 44 | Triforce Shard 6 | matches | Savage Labyrinth | 8 | 5 | Req |
| Outset Island - Savage Labyrinth Floor 50 | 44 | Hero's Charm | matches | Savage Labyrinth | 9 | 5 | S |
| Outset Island - Sunken Treasure | 44 | Triforce Shard 6 | salvage param: unverified | Sunken Treasure | 3 | 1 | Req |
| Outset Island - Under Link's House | 44 | Orange Rupee = 100 rupees | matches | Misc | 1 | 1 | A |
| Earth Temple - Behind Statues Chest | 45 | Joy Pendant | matches | Dungeon | 9 | - | Dun |
| Earth Temple - Big Key Chest | 45 | Big Key | matches | Dungeon | 9 | - | Req |
| Earth Temple - Chest Behind Destructable Wall | 45 | Joy Pendant | matches | Dungeon | 9 | - | Dun |
| Earth Temple - First Crypt Chest | 45 | Small Key | matches | Dungeon | 8 | - | Req |
| Earth Temple - Foggy Floormaster Room End Chest | 45 | Small Key | matches | Dungeon | 9 | - | Req |
| Earth Temple - Jalhalla Heart Container | 45 | Heart Container | actor Bitem (item not in params) | Dungeon | 9 | - | Req |
| Earth Temple - Kill All Floormasters Chest | 45 | Treasure Chart 20 (salvage: Piece of Heart, sq 34) | matches | Dungeon | 9 | - | Dun |
| Earth Temple - Many Mirrors Room Left Chest | 45 | Joy Pendant | matches | Dungeon | 9 | - | Dun |
| Earth Temple - Many Mirrors Room Right Chest | 45 | Purple Rupee = 50 rupees | matches | Dungeon | 9 | - | Dun |
| Earth Temple - Near Hammer Button Behind Curtain | 45 | Joy Pendant | pot param: unverified | Dungeon, Dungeon Secret | 9 | 2 | B |
| Earth Temple - Second Crypt Casket | 45 | Small Key | pot param: unverified | Dungeon | 9 | - | Req |
| Earth Temple - Stalfos Crypt Room Chest | 45 | Treasure Chart 12 (salvage: Silver Rupee, sq 37) | matches | Dungeon | 9 | - | Dun |
| Earth Temple - Stalfos Mini Boss | 45 | Mirror Shield | matches | Dungeon | 9 | - | Req |
| Earth Temple - Third Crypt Chest | 45 | Red Rupee = 20 rupees | matches | Dungeon | 9 | - | Dun |
| Earth Temple - Three Blocks Room Chest | 45 | Compass | matches | Dungeon | 9 | - | Req |
| Earth Temple - Tingle Statue Chest | 45 | Earth Tingle Statue | matches | Dungeon, Tingle Chest | 9 | 2 | Req |
| Earth Temple - Warp Pot Room Behind Curtain | 45 | Joy Pendant | pot param: unverified | Dungeon, Dungeon Secret | 8 | 2 | B |
| Earth Temple - Warp Pot Room Chest | 45 | Dungeon Map | matches | Dungeon | 8 | - | Req |
| Headstone Island - Submarine Chest | 45 | Treasure Chart 14 (salvage: Silver Rupee, sq 26) | matches | Submarine | 2 | 2 | B |
| Headstone Island - Sunken Treasure | 45 | Silver Rupee = 200 rupees | matches | Sunken Treasure | 4 | 1 | A |
| Headstone Island - Top of Island | 45 | Piece of Heart | pot param: unverified | Island Puzzle | 2 | 2 | A |
| Two Eye Reef - Big Octo Great Fairy | 46 | Progressive Magic Meter | no file (event, shop or mail) | Big Octo, Great Fairy | 4 | 3 | S |
| Two Eye Reef - Destroy Cannons and Gunboats | 46 | Treasure Chart 13 (salvage: Secret Cave Chart, sq 7) | matches | Eye Reef Chests | 5 | 2 | A |
| Two Eye Reef - Lookout Platform Chest | 46 | Purple Rupee = 50 rupees | matches | Platform | 2 | 2 | B |
| Two Eye Reef - Old Man Ho Ho | 46 | Nothing | no file (event, shop or mail) | Ho Ho Hint | 2 | 1 | - |
| Two Eye Reef - Sunken Treasure | 46 | Piece of Heart | matches | Sunken Treasure | 9 | 1 | A |
| Angular Isles - Blue Chu Chu | 47 | Blue Chu Jelly | no file (event, shop or mail) | Blue Chu Chu | 3 | 2 | B |
| Angular Isles - Cave Chest | 47 | Silver Rupee = 200 rupees | matches | Puzzle Secret Cave | 9 | 3 | A |
| Angular Isles - Peak Chest | 47 | Piece of Heart | matches | Island Puzzle | 2 | 2 | A |
| Angular Isles - Sunken Treasure | 47 | Piece of Heart | matches | Sunken Treasure | 4 | 1 | A |
| Boating Course - Blue Chu Chu | 48 | Blue Chu Jelly | no file (event, shop or mail) | Blue Chu Chu | 4 | 2 | B |
| Boating Course - Cave Chest | 48 | Submarine Chart | matches | Puzzle Secret Cave, Combat Secret Cave | 4 | 4 | A |
| Boating Course - Raft Chest | 48 | Boko Baba Seed | matches | Raft | 2 | 1 | B |
| Boating Course - Sunken Treasure | 48 | Sea Hearts Chart | matches | Sunken Treasure | 5 | 1 | A |
| Five Star Isles - Lookout Platform Destroy Cannons | 49 | Golden Feather | matches | Platform | 4 | 2 | B |
| Five Star Isles - Raft Chest | 49 | Red Rupee = 20 rupees | matches | Raft | 2 | 1 | B |
| Five Star Isles - Submarine Chest | 49 | Piece of Heart | matches | Submarine | 2 | 2 | A |
| Five Star Isles - Sunken Treasure | 49 | Piece of Heart | matches | Sunken Treasure | 3 | 1 | A |
