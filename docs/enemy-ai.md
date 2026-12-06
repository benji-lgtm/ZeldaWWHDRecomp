# Smarter enemies (enemy AI and combat behaviour)

Enemies stand around less, recover sooner, and stop being stunlocked by ordinary sword spam. Health, damage, the
sword's damage, difficulty settings, the parry, equipment, tunics and potions are unchanged. One switch in the mod
manager: **Smarter enemies** (`enemy-ai`, Combat), env `WWHD_MOD_ENEMY_AI=1`. Off, nothing is touched: the
hooks return at once and the tuning blocks hold the game's own values.

Code: `runtime/src/mods/enemy_ai_policy.h` (pure rules, tested by `runtime/tools/enemy_ai_policy_test.cpp`) and
`runtime/src/mods/enemy_ai.cpp` (game thread). It runs around each enemy's own execute (`fpcM_Execute`'s hook in
`game_hooks.cpp`): before, it notes the enemy's countdowns; after, it changes a value the enemy's own code just
loaded. The enemy's state machine, animations, attacks, weak points and death stay the game's.

## How it changes behaviour

Two mechanisms, both reversible:

1. **Tuning blocks.** Each enemy family reads its constants from a static "HIO" block. While the switch is on, a
   few of those values are replaced (`g_patches`); when it is off they are put back. They are re-checked once a
   second, so a save state that restored the originals is corrected.
2. **Freshly loaded values.** A countdown that went *up* during the enemy's execute was just loaded by its own
   code. If the enemy is in the state a rule names, the new value is scaled. A stagger is scaled the same way, and
   only when it was loaded by an ordinary sword cut (below).

Nothing runs during an event (cutscenes, the ReDead's grab, Forsaken Fortress catches) or a stage change, nor for a
dying enemy.

### What counts as an ordinary sword hit

Link's current procedure is an ordinary cut (`combat_policy.h` `strike()` light or medium) **and** his cut type is
1–4 (the A/F/R/L combo) **and** it is not a strong jump cut. That leaves out spin attacks, the Hurricane Spin,
parries, jump cuts, finishers and HD's extra combo cuts. Bombs, the boomerang (Golden Boomerang included), arrows,
the hammer, fire and ice never load the sword stagger value in the first place, so they keep their full effect.
Weak points and armour removal take their own reaction paths and are untouched.

### Anti-stunlock

Each landed ordinary hit (a stagger the game actually loaded, not a button press) counts in a chain. The stagger
keeps a share of its already-shortened length:

| Resistance | 1st hit | 2nd | 3rd | 4th on | Chain resets after |
|---|---|---|---|---|---|
| none (light) | 100% | 100% | 100% | 100% | – |
| moderate (medium) | 100% | 80% | 55% | 30% | 75 steps (2.5 s) |
| strong (heavy) | 100% | 65% | 30% | 0% | 75 steps |
| elite | 100% | 50% | 15% | 0% | 90 steps (3 s) |

"0%" means the stagger ends on that step; the hit still does its full damage. There is no immunity. A multi-hit
swing counts once because the game's own i-frames stop the stagger reloading inside it. The no-guard window that
follows a hit (Darknut, Moblin) shrinks with the stagger, so a resisting enemy can guard again. A Darknut on its
third hit or later rolls its next attack at once, using its own attack set: retaliation is always one of its normal,
readable swings.

## Per family

Step = one game update (30 per second). Percentages are changes from the game's own value.

| Family (process) | Category | Downtime | Ordinary-cut stagger |
|---|---|---|---|
| Darknut (0xBF) | heavy | steps between moves and attack-roll delay in the fight −40%; attack chance 75 → 90%; knockdown recovery 30 → 22 (−25%) | base −50%, strong resistance |
| Mighty Darknut (0xBF, equipment type 4–5: the cape) | elite | as the Darknut, −50% | base −60%, elite resistance |
| ReDead (0xE0) | heavy | walk speed 1.8 → 2.2; delay before a grab after its cry −30% (the cry itself and its cooldown unchanged); no cry for 20 steps after a stagger the mod shortened, so the shorter stagger does not mean more cries | damage animation 2.5× as fast (−60%), strong resistance; on the 4th hit it ends at once |
| Moblin (0xBC) | medium | strafe steps −40%; wait between attack rolls 15 → 10; attack chance 80 → 90%; knockdown recovery −25% | base −50%, moderate resistance |
| Bokoblin with shield or machete (0xBD) | medium | strafe steps −40%; wait between attack rolls 35 → 21; attack chance 50 → 65%; knockdown recovery −25% | base −40%, moderate resistance |
| Bokoblin, plain (0xBD) | light | as above | unchanged |
| Stalfos (0xBE) | heavy | strafe between swings −40%; re-engage delay after a swing −30%; time in pieces before reassembling 200 → 150 (−25%) | none to change: sword hits never stagger a Stalfos (they wear down its break counter) |
| Wizzrobe (0xD0) | light | charge before it shoots 90 → 54 steps; wait before reappearing while its summons live −40% | unchanged (its knock-back is a slide, not a timer) |
| ChuChu (0xCE) | light | lying down between hops −50% | unchanged |

Group behaviour: none of these enemies share attack turns or tokens. Each rolls its own attacks, so a group was
already free to attack together; there was nothing to loosen. Every rule above applies to each member of a group.

### Left unchanged, and why

- **Miniblin (0xF7)**: already constant pressure (short wind-up, no idle), no stagger timer, and its tuning block
  holds no values.
- **Keese (0xD7), Bubble (0xCF), Peahat/Seahat (0xD1), Octorok (0xE3), Kargaroc (0xB5), Magtail (0xD8),
  Morth (0xCD), Rat (0xC6), Boko Baba (0xD6), Poe (0xD4), Armos (0xCB), Floormaster (0x77), Dexivine (0xFC)**: light
  or hazard enemies whose threat is movement or position, not a combat loop with idle time and stagger. Not tuned.
- **Lantern Moblins** (Forsaken Fortress, param mode 1) keep their own stagger, so the catch-and-jail logic is
  exactly as before. The sleeping, standing and searchlight Bokoblins' wait and sleep timers are not touched
  (only their fight is), so sneaking works as before.
- **Bosses and mini-bosses with their own actor** (Gohma, Kalle Demos, Jalhalla, Molgera, Gohdan, Helmaroc King,
  Phantom Ganon, Puppet Ganon, Ganondorf, Mothula, Big Octo, Armos Knight) are excluded by design. Darknuts
  that guard a room as a mini-bossfight are ordinary Darknut actors and get the Darknut rules.

## Debugging

- `WWHD_ENEMY_AI_TRACE=1`: every changed wait and stagger (`step N <tag> <actor> before -> after hit #n`), and an `st`
  line every step for every tuned enemy (Link's procedure, the enemy's action, stagger, timers, health). It runs
  with the switch off too, for before/after numbers.
- `WWHD_TEST_ENEMY_AI_SPAWN=name:params[:angleX],...` with `WWHD_TEST_ENEMY_AI_SPAWN_AT=<step>`: spawns enemies 350
  units in front of Link (development only). Spawn after the save has loaded (step 1000 is safe from the Quest
  Log 1 load); the title screen's demo Link stands on a ledge. Darknut angleX is its equipment (bits 5–7): `A0` is a Mighty Darknut.

## Measured

In-game runs (December 2026, `Start_Earth_Temple` save, muted, enemies spawned with the test aid, L held and B
pressed every 12 frames for 1200 frames; the trace's own numbers):

| Enemy | Mod off | Mod on |
|---|---|---|
| Darknut | attack rolls every 102 steps on average | every 75 steps; fight waits 32.7 → 16.5 (Mighty) |
| Moblin | fight waits as loaded (avg 28.9) | 17.4; head flinch 30 → 15 steps |
| Bokoblin, shield and machete | stagger 10, 10 | 6, 5 (chain hits 1, 2) |
| Bokoblin, plain | – | stagger and flinch unchanged (light) |
| ReDead, two-hit string | 85 steps in the damage animation | 41; grab delay after its cry 45 → 32 |
| ReDead, cry after a stagger | 1 step after it ends | 21 steps after (cries no more often than before) |
| Stalfos | strafe between swings avg 34 | 21 |
| Wizzrobe | charge before shooting 90 | 54 |
| Forsaken Fortress (warp to `MajyuE`, Link unseen) | 4 Bokoblins, 1 Moblin | identical action sequences, nothing changed |

Most frontal sword spam on a Darknut hits its shield (no stagger to change), and the hits that land are parries,
which the mod leaves alone. Unit tests: `enemy_ai_policy` (chain, scaling, fresh-load rules) and
`mod_manager` (the switch is listed under Combat).

## Not verified

- A full playthrough. The Forsaken Fortress check covers the unseen state only, not being caught by a lantern
  Moblin (its stagger is left as the game's, so the catch path is unchanged by design).
- The Golden Boomerang in play: it is not a sword cut, so it never meets the ordinary-cut test.
- Mini-boss Darknut rooms and the Master Sword ambush (the intro runs as an event, when the mod is idle).
- ChuChu lying-down cut and Wizzrobe's summon wait: the rules fired in runs, but the spawned test enemies died or
  fled before a second cycle could be timed.
