import json, math, sys
A, P = [], []
def ring(cx, cz, r, n, start=0):
    return [{"x": round(cx + r*math.sin(math.radians(start + 360*i/n))), "y": 0,
             "z": round(cz + r*math.cos(math.radians(start + 360*i/n)))} for i in range(n)]
def path(id, room, pts, closed=True): P.append({"id": id, "stage": "sea", "room": room, "closed": closed, "points": pts})
def foe(id, actor, room, x, y, z, yaw=0, variant=None, path=None, when=None):
    a = {"id": id, "actor": actor}
    if variant: a["parameters"] = {"variant": variant}
    a.update({"stage": "sea", "room": room, "position": {"x": x, "y": y, "z": z}, "rotation": {"x": 0, "y": yaw, "z": 0}})
    if path: a["path"] = path
    if when: a["when"] = when
    a.update({"defeated_flag": id + ".defeated", "drops": []})
    A.append(a)
def face(x, z, cx, cz): return round(math.degrees(math.atan2(cx - x, cz - z)))

# Two Eye Reef (46): defending vessels -- two warships sail an escort ring round the reef, on opposite sides
C = (0, 280000); path("r2-escort", 46, ring(*C, 7500, 8))
for i, p in enumerate([ring(*C, 7500, 8)[0], ring(*C, 7500, 8)[4]]):
    foe(f"r2-escort-{'ab'[i]}", "warship", 46, p["x"], 0, p["z"], 90 + 180*i, "route", "r2-escort")

# Three Eye Reef (22): attacks from several directions -- the game's ships sit west; add ships north-east and
# south-east and Seahats north and east, so no single heading is safe
C = (-320000, 19500)
for id, (x, z) in [("r3-ship-ne", (-311500, 27500)), ("r3-ship-se", (-312000, 10500))]: foe(id, "warship", 22, x, 0, z, face(x, z, *C))
foe("r3-seahat-n", "peahat", 22, -320000, 900, 30500, 0, "seahat")
foe("r3-seahat-e", "peahat", 22, -308000, 900, 19500, 0, "seahat")

# Four Eye Reef (8): heavy defences forcing priorities -- two more warships cover the reef from outside, Octoroks
# spit rocks from the water among the cannons, and a Seahat harries a boat that lingers
C = (-280000, -220000)
for id, (x, z) in [("r4-ship-w", (-288500, -214500)), ("r4-ship-e", (-271500, -214500))]: foe(id, "warship", 8, x, 0, z, face(x, z, *C))
for id, (x, z) in [("r4-octo-s", (-280000, -226000)), ("r4-octo-w", (-285500, -220000))]: foe(id, "octorok", 8, x, 0, z, face(x, z, *C))
foe("r4-seahat", "peahat", 8, -280000, 900, -210000, 0, "seahat")

# Five Eye Reef (37): sea and platform -- Gyorgs hunt the channel between the reef and its lookout platform, a
# warship guards the platform's approach and Octoroks rise at the platform's foot (reflect their rocks from the deck)
R, L = (-220000, 179000), (-190000, 205000)
foe("r5-gyorg", "gyorg", 37, -205000, 0, 192000, 0, "two")
foe("r5-ship", "warship", 37, -197000, 0, 214000, face(-197000, 214000, *L))
for id, (x, z) in [("r5-octo-n", (-190000, 207200)), ("r5-octo-e", (-187800, 205000))]: foe(id, "octorok", 37, x, 0, z, face(x, z, *L))

# Six Eye Reef (25): the hardest stronghold -- a patrol warship rings the reef, a fourth warship closes the
# east, Seahats over both flanks, Gyorgs off the south rocks, Octoroks at the lookout platform
C = (20000, -20000); path("r6-patrol", 25, ring(*C, 9500, 8, 22.5))
p = ring(*C, 9500, 8, 22.5)[2]; foe("r6-patrol", "warship", 25, p["x"], 0, p["z"], 180, "route", "r6-patrol")
foe("r6-ship-e", "warship", 25, 31000, 0, -10000, face(31000, -10000, *C))
foe("r6-seahat-n", "peahat", 25, 22000, 900, -7000, 0, "seahat")
foe("r6-seahat-w", "peahat", 25, 7000, 900, -22000, 0, "seahat")
foe("r6-gyorg", "gyorg", 25, 20000, 0, -33500, 0, "three")
for id, (x, z) in [("r6-octo-s", (10000, 8000)), ("r6-octo-e", (12000, 10000))]: foe(id, "octorok", 25, x, 0, z, face(x, z, 10000, 10000))

# ---- lookout platforms: an identity from composition and position (the platforms' own Bokoblins, cannons and
# chests stay). Rooms whose platforms already stand apart (Wizzrobes 6/30/42, Kargarocs 43/46, Rock Spire 16, the
# Star Belt flock 21, the fleet of 31, Fire Mountain 20) are left as they are.
def away(px, pz, ix, iz, d):  # d units from the platform, on the side away from the island
    l = math.hypot(px - ix, pz - iz); return round(px + (px - ix) / l * d), round(pz + (pz - iz) / l * d)
# Star Island (2): a picket -- a warship moored off the platform's seaward side, so the approach runs between
# its guns and the platform's cannons
x, z = away(-210000, -290000, -200000, -300000, 3200); foe("p2-picket", "warship", 2, x, 0, z, face(x, z, -210000, -290000))
# Pawprint Isle (12): a patrol -- the lone platform gets a warship sailing a loop round it, seaward of the island
c = away(105000, -205000, 100000, -200000, 4000); path("p12-patrol", 12, ring(*c, 4000, 6))
q = ring(*c, 4000, 6)[0]; foe("p12-patrol", "warship", 12, q["x"], 0, q["z"], 90, "route", "p12-patrol")
# Western Fairy Island (15): a night watch -- two Seahats circle the platform after dark only
for i, (dx, dz) in enumerate([(2600, 0), (-2600, 0)]):
    foe(f"p15-night-{'ab'[i]}", "peahat", 15, -295000 + dx, 900, -90000 + dz, 0, "seahat", when={"time": "night"})
# Eastern Fairy Island (19): a shoal -- Octoroks rise round the platform's legs (reflect their rocks from the deck)
for i, (x, z) in enumerate([away(90000, -100000, 100000, -100000, 1800), (90000, -101900)]):
    foe(f"p19-octo-{'ab'[i]}", "octorok", 19, x, 0, z, face(x, z, 90000, -100000))
# Bomb Island (34): sub and platform -- Gyorgs hunt the water between the submarine and the lookout platform
foe("p34-gyorg", "gyorg", 34, 203000, 0, 110000, 0, "two")

# ---- submarines (stage Abship, one room per submarine): their rosters already differ; two get a sharper one.
# Neither touches the switches that open a submarine's chest (Bokoblins/Moblins with switch parameters, or
# Headstone's "every enemy dead" rule, left alone), and the interiors are not changed.
def sub(id, actor, room, x, y, z, yaw=0, variant=None):
    a = {"id": id, "actor": actor}
    if variant: a["parameters"] = {"variant": variant}
    a.update({"stage": "Abship", "room": room, "position": {"x": x, "y": y, "z": z}, "rotation": {"x": 0, "y": yaw, "z": 0},
              "defeated_flag": id + ".defeated", "drops": []})
    A.append(a)
# Five Star Isles' submarine (Abship room 0): its Keese hold gets two Fire Keese among the ordinary ones
sub("s0-firekeese-a", "keese", 0, -300, 0, -1000, 0, "fire")
sub("s0-firekeese-b", "keese", 0, 300, 0, -2900, 0, "fire")
# Bomb Island's submarine (Abship room 2): its galley is overrun -- a rat hole by the door sends rats, a bomb rat
# among them (Bomb Island's own trade)
sub("s2-rathole", "rat_hole", 2, -500, -1000, -403, 0, "mixed")

# ---- the cursed sea: these appear only while Ganondorf's curse holds the sea (save event 0x0A02 set, Nayru's Pearl
# not yet in hand) and leave with it. None is on the way of a story step, none drops anything, so nothing is missable.
K = {"cursed": True}
def sub_cursed(id, actor, room, x, y, z, variant=None):
    sub(id, actor, room, x, y, z, 0, variant); A[-1]["when"] = K
# Greatfish waters (23): a hostile fleet circles the island's wreck offshore, two warships on one ring (radius 16000,
# outside the rocks; the Greatfish session's own actors sit on the south-west islet) and Gyorgs in the water south-east
C = (-200000, 0); path("c23-fleet", 23, ring(*C, 16000, 8))
for i in (0, 1):
    q = ring(*C, 16000, 8)[4*i]; foe(f"c23-fleet-{'ab'[i]}", "warship", 23, q["x"], 0, q["z"], 90 + 180*i, "route", "c23-fleet", K)
foe("c23-gyorg", "gyorg", 23, -188000, 0, -12000, 0, "two", when=K)
# Crescent Moon's submarine (Abship room 7): haunted -- two Poes drift over its hold among the Miniblins; a sword is
# enough (their lanterns show where to strike). The hold's switches and chest are untouched.
sub_cursed("s7-poe-a", "poe", 7, -300, -800, -1200)
sub_cursed("s7-poe-b", "poe", 7, 300, -800, -2200)
# An optional cursed convoy (26): three warships sailing one ring in the open water east of the sea's centre, off
# every story route; before Bombs (no cannon) it is simply sailed round, and Livelier Great Sea gives up a chase
C = (100000, 0); path("c26-convoy", 26, ring(*C, 22000, 8))
for i in range(3):
    q = ring(*C, 22000, 8)[i*3 % 8]; foe(f"c26-convoy-{'abc'[i]}", "warship", 26, q["x"], 0, q["z"], 90, "route", "c26-convoy", K)
# Outset's waters (44): Gyorgs off the east shore and Seahats over the south, at least 25000 from the Jabun cave's
# boulder (north side, -205500, 324300) and away from the approach to it, so the cave opening is never in reach
foe("c44-gyorg", "gyorg", 44, -178000, 0, 320000, 0, "two", when=K)
foe("c44-seahat-sw", "peahat", 44, -215000, 900, 299000, 0, "seahat", when=K)
foe("c44-seahat-se", "peahat", 44, -195000, 900, 296000, 0, "seahat", when=K)

m = {"format_version": 1, "id": "great-sea-strongholds", "name": "Great Sea strongholds", "version": "0.1.0",
     "author": "ZeldaWWHDRecomp contributors",
     "description": "Gives each Eye Reef, and a few lookout platforms, its own defence with the game's own warships, Seahats, Octoroks and Gyorgs: Cyclops Reef stays the introduction; Two Eye has an escort of patrol ships; Three Eye is attacked from every side; Four Eye stacks defences you must take in order; Five Eye joins the sea to its lookout platform; Six Eye is the hardest stronghold. Platforms: a moored picket (Star Island), a patrol (Pawprint), a night watch (Western Fairy), an Octorok shoal (Eastern Fairy), Gyorgs between sub and platform (Bomb Island). Submarines: Fire Keese in Five Star's, a rat hole in Bomb Island's galley. While the curse holds the sea: a fleet and Gyorgs off Greatfish, Poes in Crescent Moon's submarine, an avoidable convoy east of the centre, Gyorgs and Seahats off Outset (never near the Jabun cave). The reefs' and platforms' own cannons, ships, flags and treasure are unchanged. Needs code mods.",
     "game_id": "wwhd", "kind": "content", "experimental": True, "minimum_manager_version": "1.5.0",
     "paths": P, "actors": A}
json.dump(m, open(sys.argv[1], "w"), indent=2); open(sys.argv[1], "a").write("\n")
print(len(A), "actors", len(P), "paths")
