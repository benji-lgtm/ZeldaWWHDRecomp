# Great Sea strongholds

A content package (SDK v3 native enemies; no code, no game files) that gives each Eye Reef, a few lookout
platforms and two submarines their own identity with the game's own enemies. The places' own cannons, warships,
Bokoblins, switches, completion flags and treasure are untouched: the added enemies never count toward the game's
sea-enemy tally, so a reef is cleared exactly as before, and none of them drops anything (`drops: []`; rewards
belong to the Treasure overhaul). Each one, once defeated, stays defeated (its own mod flag).

| Place (sea room) | Identity | Added |
| --- | --- | --- |
| Cyclops Reef (24) | Introduction | nothing: its cannons, two warships and ten Seahats stay the first lesson |
| Two Eye Reef (46) | Defending vessels | two warships sailing an escort ring (radius 7500) round the reef, on opposite sides |
| Three Eye Reef (22) | Attacks from several directions | warships north-east and south-east (the game's sit west), Seahats north and east |
| Four Eye Reef (8) | Heavy defences, priorities | two warships covering the reef from outside, two Octoroks among the cannons, a Seahat |
| Five Eye Reef (37) | Sea and platform | Gyorgs in the channel to the lookout platform, a warship on its approach, two Octoroks at its foot |
| Six Eye Reef (25) | Hardest stronghold | a patrol warship ringing the reef, a fourth warship east, two Seahats, Gyorgs, Octoroks at the platform |
| Star Island platform (2) | Picket | a warship moored off the platform's seaward side |
| Pawprint Isle platform (12) | Patrol | a warship sailing a loop round the lone platform |
| Western Fairy Island platform (15) | Night watch | two Seahats circling the platform, at night only |
| Eastern Fairy Island platform (19) | Shoal | two Octoroks rising round the platform's legs |
| Bomb Island (34) | Sub and platform | Gyorgs in the water between the submarine and the platform |
| Five Star Isles submarine (Abship 0) | Burning hold | two Fire Keese among its Keese |
| Bomb Island submarine (Abship 2) | Overrun galley | a rat hole by the door (rats with a bomb rat) |

While Ganondorf's curse holds the sea (`"when": {"cursed": true}`; gone once Nayru's Pearl lifts it):

| Place (sea room) | Encounter | Added |
| --- | --- | --- |
| Greatfish waters (23) | Hostile fleet | two warships on a ring round the island, Gyorgs south-east |
| Crescent Moon submarine (Abship 7) | Haunted | two Poes over the hold |
| East of the centre (26) | Optional convoy | three warships sailing a ring in open water, off every story route |
| Outset waters (44) | Hostile waters | Gyorgs east, two Seahats south, far from the Jabun cave |

Platforms that already stand apart (the Wizzrobe platforms, the Kargaroc platforms, Rock Spire's four, Star Belt,
the fleet sector, Fire Mountain) and the other submarines are left as they are.

`python3 make_manifest.py manifest.json` writes the manifest (positions from a survey of each place; see
`docs/great-sea-overhaul.md`). Needs code mods (`WWHD_CODE_MODS=1`). The pacing and fairness of all of them,
the game's and these, come from the Livelier Great Sea switch (`naval-foes`) when it is on.
