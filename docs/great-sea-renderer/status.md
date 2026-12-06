# Great Sea Renderer: status

Last updated 2026-12-02. Branch `feature/great-sea-renderer` from `main` at ee0e94d7.

## Outcome

A working first vertical slice: an optional **Great Sea** mode (plus Vanilla and Enhanced) with one scene pass
on Metal and Vulkan that adds distance haze from reconstructed depth and height, a stylized sea-horizon
response, and per-scene colour profiles with a proven no-clip shoulder, without touching the HUD. Built,
unit-tested (774/774), shader-validated on both backends, and captured in-game on Outset Island by day.
Stylized lighting, material classification, shadows, edges and effects are **not** implemented (why:
[spec.md](spec.md#3-what-this-release-does-not-do-and-why)).

## Test machine

Apple M4 (10 cores), macOS (Darwin 27.2), Release build (`-O3`, Xcode command line tools), Metal renderer
unless stated, MoltenVK for Vulkan, internal resolution 1× (1280×720) unless stated, 16:9.

## Builds and tests

| Check | Baseline (`main`) | This branch |
|---|---|---|
| `wwhd` build | OK, 238 warnings (all pre-existing) | OK, 238 warnings: none new |
| All targets | OK | OK (three tests that link `aspect.cpp` got a `great_sea` stub beside their `framegen` stub) |
| CTest | 770/771 (`remote_video` aborted) | 774/774 (771 existing + `great_sea`, `great_sea_metal`, `great_sea_shader`); `remote_video` passed here: flaky, unrelated |
| Shader validation | — | MSL compiles and matches the host grade on the GPU for every profile; GLSL → SPIR-V compiles (5856 words) |

## Performance

GPU time of the pass (blit copy + full-screen triangle), Metal, `WWHD_GREAT_SEA_TIME=1`, averaged over 300
passes per line, Outset Island:

| Resolution | Pass GPU time |
|---|---|
| 1× (1280×720) | 0.32–0.40 ms |
| 2× (2560×1440) | 1.85–1.92 ms |

The whole-frame GPU time of Vanilla was not measured on this machine (the port has no per-frame GPU timer on
Metal outside these per-pass measurements), so the percentage budget (≤ 15% Balanced) is **not verified**.
At 1× the pass is about 2–2.5% of a 16.7 ms frame; at 2× about 11%. Presets share one pass, so Performance
saves only the sea branch's instructions; a cheaper Performance path (half-resolution haze, no copy via
framebuffer fetch on Apple GPUs) is future work. CPU: one uniform build per frame, no heap allocation per
frame (fixed-size state; the copy texture is made only on a size or format change). Pipelines compile once
on first use (Metal: one library; Vulkan: through the shared pipeline cache).

## Captures (`tools/great_sea_capture.py`, kept outside the repository)

Made from the player's own save states (slots 2–5, Outset Island by day; Quest Log 3 "Test"), with the
Settings defaults, Balanced preset:

- `beach2`: split, vanilla, greatsea, atmosphere amount; profile previews sunset / night / storm (frozen).
- `day3`: vanilla, greatsea, split, distance, classification.
- `sea4`: split, atmosphere amount, classification; Performance and Cinematic splits; Vulkan split; 2×.

Observed: the HUD is pixel-identical in every capture; haze is zero near the camera and rises toward the
horizon; far islands stay readable; the sea lifts toward a paler horizon; Link and NPC colours shift only by
the grade's few percent; Vulkan and Metal splits look the same.

## Findings during the work

- **The scene buffer holds linear light** (the TV scan buffer is sRGB, `set_tv_format`). The first version
  decoded it as sRGB a second time, which multiplied every grade change (blue channels fell to 0). Fixed: the
  pass receives the scan's encoding and works in linear light either way.
- **The shoulder's headroom must include contrast**: contrast above 1 lifts bright colours beyond exposure ×
  tint. Found by the unit test's clipping sweep; the bound now includes the contrast gain and contrast is
  held at ≥ 1.
- **Outset distances are short** (1500–6000 units in typical views): the first haze start (2500) and density
  were tuned for open-sea distances and gave almost no haze on the island. Retuned (start 800, 1/20000 by day).

## Material recognition (second session)

- **Shader map**: `WWHD_DUMP_DRAWS=1900:all` + `tools/great_sea_shader_map.py` on slots 2, 3, 4. Between 68 and
  82 pixel programs draw into the scene per frame; the material rule (`great_sea::classify`) puts every one of
  Link's 13 body-part programs, the NPCs and props in Character, ground/grass/houses/cliffs/boats in World and
  the sea bands in Water, the HUD, sky and post effects in Other. Debug › Classification (with tags) shows it.
- **Tags change nothing the game draws**: grade-only captures (debug 7) with tags on vs off differ in 589
  pixels of animated sea; two identical runs with tags off differ in 92,898 (clouds, animation). Vanilla never
  uses the tagged variants; their pipelines are keyed apart and not recorded in the pipeline cache.
  Blended draws are never tagged: the first version tagged the sea's shallows, which blend over the sand
  with their own alpha, and the beach lost its shallow-water colour and surf line (found on the beach
  capture, fixed). Beach grade-only, tags on vs off after the fix: no visible difference (94,839 differing
  pixels, the same scale as two identical runs, clouds and waves).
- **Characters**: a light rim (2 pixels at 720p) on characters, visible at normal size (captures `v3/day3_*`
  in `~/code/gs-captures`). An ink outline outside the silhouette was tried and removed: it looked wrong. Metal and Vulkan.
- **Shadows & contact** (`great_sea_contact.h`, slider 0..200%, Performance 0, Balanced 100, Cinematic 130):
  creases from four symmetric depth pairs (plane-exact: flat ground at any angle gives none) on world pixels,
  tinted by the sky colour. A contact shade under characters' feet was tried and removed (it doubled the game's
  own character shadow); pixels with a character among their taps are untouched. Metal and Vulkan (needs the tags).
  Captures `contact/day3_*`, `contact/day4_*` in `~/code/gs-captures`.
- Tests: 774/774 (`great_sea` gained the materials checks: classification, tag round trip at 2 and 8 bits, the
  source rewrite, the flag packing).

## Character light (third session)

Read from the translated character programs (`WWHD_DUMP_SHADERS=1`, all 24 Character programs on Outset
slot 3) and checked with interpolant views (`WWHD_GREAT_SEA_LIGHT_DEBUG=1..6`):

- The light is `mix(Sem5.rgb, cb0.rgb, L) + cb3.y × tex0`, multiplied by the albedo (tex4 at Sem10) plus the
  game's own rim (`Sem2.rgb × pow(1 + N·V, Sem2.w) × Sem6.w`), then fogged with Sem3. Sem5 is a per-vertex
  shade colour (grey-blue by day), cb0 (`remapped[0]`) the sun colour, tex0 the upsampled point-light buffer.
- `L = clamp(tex2(projected Sem8).x + cb2.y) × ramp`, where the toon ramp `ramp = tex5(Sem11.x × tex3, Sem11.y).x`:
  Sem11.x is a smooth 0..1 wrap of N·L from the vertex shader, tex3 the screen-space self shadow, Sem11.y
  the ramp row. N = Sem7, V = Sem6, view space (camera-facing N.z ≈ −1, up +y).
- The registers differ per program, the semantics do not; the rewrite (`runtime/src/gfx/great_sea_lighting.h`)
  keys on them and leaves a program unchanged if any step is missing (logged once). 24/24 programs rewrite
  and compile on the device; one has no Sem6 (no rim) and one no `cb0` read (white sun hue).
- Tagged Character variants only: a widened ramp lookup (soft, still stepped terminator), a sky-hued shade
  colour with a warm bounce on downward-facing surfaces, a lit side in the sun's own (warmer) colour with
  a wrapped falloff, and a cel rim band on the sun side of the silhouette (bright when backlit). Strength:
  the Characters control (0 = the game's light), bound as one float4 at fragment buffer 30. The pass's
  screen-space rim is no longer applied (its silhouette still feeds the classification view).
- World programs have no ramp texture (their light is a computed mix toward `remapped[5]`), so they are not
  rewritten.
- **Vulkan** (`add_character_lighting_glsl`): the same steps on the decompiler's GLSL (interpolants as globals,
  `intBitsToFloat(uf_remappedPS[i])`, CRLF line ends, main ends with one `passPixelColor0` write), kept with
  the translation and compiled only when a character draws (one background compile per program at a time,
  never waited for: the draw keeps its plain tagged variant until then). Game draws have no push constants,
  so the strength is a constant of the variant, in tenths: a new slider position builds new variants in
  the background. On Outset (slots 2, 3) 17 of the 18 character programs seen rewrite; Link matches Metal's
  captures (`vulkan/link_metal_vkbefore_vkafter.png` in `~/code/gs-captures`).

## The ocean (fourth session)

Seventeen sea effects in six theme files (`great_sea_sea_{shore,reflect,waves,glint,wake,weather}.h`, one
uniform row each, `SeaUniforms` now 10 rows / 160 B; Vulkan's uniform block 208 B) plus soft particles
(`great_sea_soft.h`, Metal). See [visual-style.md](visual-style.md#the-ocean-runtimesrcgfxgreat_sea_seah) for
what each adds and its `WWHD_GREAT_SEA_<THEME>` switch.

- **First captures: too timid.** At default strength every theme but the shore sat under the run-to-run noise
  on open water (mean change 2–3 levels, the same as two identical runs), and even strength 2 barely showed.
  Causes: the wave shading took its slope only from depth, and the game's sea mesh is nearly flat (it never
  crossed the cel step); whitecaps and rain rings were gated on their foreshortened size (under a pixel at the
  usual low camera); sparkles and the crest glow were small. Retuned: a world-anchored drifting wave slope
  joins the depth slope, steps at 0.02, light / dark 16% / 13%, shading out to 40 units per pixel; sparkles
  1.1× larger with wider flare arms and more scatter; crest glow 0.2; storm tint 0.8; caps judged by their size
  across the view (512-unit cells); the horizon glow at noon 35% of golden hour.
- **Result** (slot 2 beach, Metal and Vulkan alike): with the sun ahead (`WWHD_GREAT_SEA_SUN_AHEAD=12`) the
  water breaks into cel wave facets with a glittering path and star sparkles; the storm preview is darker with
  whitecaps; with the sun high behind the camera the change is gentle. Village (slot 3) unchanged.
- **Cost**: Metal 720p pass 0.57–0.87 ms with the themes off, 0.81–1.04 ms on (about +0.35 ms on sea frames).
- **First play test** (pier and stepping stones): sparkles read as ice (a carpet of stars) → sparkles only in the
  sun's path (no scatter, 0.6× larger, half as many in the path); four ghost Links around him in the water → the
  shore taps counted characters as land and painted his silhouette one tap away in each direction: land only now
  (limiting the reflection first was wrong: it removed the reflections and kept the ghosts); foam slabs clipped to rectangles under the boardwalk, growing and
  shrinking in jumps, and a thin outline along the raised deck → foam and the wash only where land meets the
  water (its height under 60 units), the wash smaller (70 units), weighted by how many taps hit, pulse 0.2. A dark
  patch behind a rupee on a rock: not the sea code (its sun shadow; see the materials section).
- **Unverified on screen**: the wake (no sailing state: the log reads the ship actor, "boat none" on the
  beach), moonlight (no night state), rain rings, the world reflection of tall objects (only the far island
  and the pier tower in view); soft particles on Vulkan were wired later (see below).

## Materials: rupees (fifth session)

- **Jewel** (`great_sea_jewel.h`, Metal and Vulkan). One translated program draws every field rupee (two textures:
  a toon ramp at Sem7 and a sphere map at Sem6; fog in Sem2; four uniform registers: lit, shade and highlight
  colours; a glow output with luma weights). Found by drawing the rupee model with the model sweep
  (`WWHD_DSWEEP_FILTER=vlupl`), `WWHD_DUMP_DRAWS` and the shader map. The rewrite keeps the game's colours and
  light and draws a cut stone: each facet one of three cel tones (deep and saturated, the stone's colour, pale)
  from the light it catches plus its own variation, white glints only on the sphere map's brightest spots, and a
  more opaque body (alpha 60% of the way to 1; the game's rupee is half see-through, which read as plastic or glass).
  Rupees are blended, so the jewel is a variant of its own (no material tag, the game's alpha blend kept; Vulkan:
  tag bit 15, alpha not forced on). Strength: the Characters control (0 = the game's rupee).
  `WWHD_GREAT_SEA_JEWEL_DEBUG=1..3` shows the sphere-map coordinate, the ramp, the sphere map.
- **Size**: field rupees draw at 0.7 of the game's size (`WWHD_GREAT_SEA_RUPEE_SCALE`, 0.3..1.5). In the actor draw
  hook (`interp.cpp`, fopAc_Draw): daItem actors (the profile whose draw method is daItem_Draw) with item numbers
  1..6 get their model's base scale (J3DModel +0xBC) multiplied for the draw and restored after it; pick-up and
  collision are untouched. Checked: the rupee draw's model matrix scales exactly (0.966 → 0.290 at 0.3).
- **The dark halo**: the user's crop shows a blocky, doubled copy of the rupee's outline on the rock behind it,
  offset like a shadow: the rupee's sun shadow through the game's 960x540 noisy shadow mask. In Great Sea mode the
  rupee's shadow-pass draw is left out (recognised by the vertex buffer and first vertex the jewel program's draws
  use; logged once as "rupee shadow draw left out"); its round ground shadow is drawn apart and stays.
  `WWHD_GREAT_SEA_RUPEE_SHADOW=1` keeps it. Sharper shadows for everything are the next item.
- **Captures**: the swept rupee on Metal and Vulkan (identical); the size and shadow changes confirmed from the
  logs and the draw's uniforms (the test states' rupees are all behind the camera). **Not seen on screen yet**: a
  real rupee at the new size, and the halo gone; the green, red and other colours.
- **Not done**: chests, the sword and bottles. Which programs draw them is not checked yet; the sword is part of
  Link's model, so it most likely shares his (Character) programs. A metal or glass look for them needs a
  per-object way to tell them apart (the model's vertex buffer, as the shadow skip does, or a game-side hook).

## Shadows (sixth session)

- **What made them soft and blocky**: the sun shadow mask (`ProgramKind::SunShadowMask`) takes two depth-compare
  taps pushed off by a per-pixel random offset (a hash of the screen position), weighted 0.8 / 0.2, into G of the
  960x540 light buffer; the game's 3-tap Gaussian (PS 44B3AB00 / 44B39A00, also the bloom chain's) then blurs it.
  The random taps are noise that the blur turns into a soft, blocky edge, and the noise is tied to the screen, so
  it crawls when the camera moves. The map size barely matters (1x and 3x maps look the same).
- **Stable filter + cel step** (`great_sea_shadows.h`, Metal and Vulkan): the two taps become one fixed 12-tap
  Poisson filter of the same radius around the same point (the taps are c + o and c + 1.5 o, so c = 3 t1 - 2 t2),
  the same in every pixel and frame, then a smoothstep around 0.5. The normal-offset bias, the far fade and the
  softness channel are the game's. Recognised by the two compare taps' exact shape, the 0.8 / 0.2 weights and
  the radius uniform; anything else is left as it is (logged).
- **The blur**: the Gaussian's pass back into the light buffer re-steps G (a steeper smoothstep, so the far fade
  stays a gradient; R, the occlusion, and the other channels untouched). Only the first draw into that buffer
  after the mask: the bloom chain reuses the same buffer later in the frame with the same programs (re-stepping
  every pass into it changed 31% of the sky; armed once per mask draw: the sky is bit-identical to before).
- **Strength**: the Shadows control (0 = the game's taps and blur; 1 the default; 2 crisper). Vulkan: tag bit 14,
  the strength in tenths, compiled in the background like the jewel; alpha not forced on.
- **Captures** (`~/code/gs-captures/shadows`): slot 3 (Link on the grass by the house), Metal and Vulkan before
  and after; the edge is visibly crisper, Metal and Vulkan match, the sky and walls are unchanged.
- **Not done**: cascade texel snapping. The game's cascade setup (job 027C93A8 and its callees) has no
  float-to-int rounding, so the cascades are not snapped and can crawl by sub-texel amounts as the camera moves.
  The fixed wide filter turns that into a slowly moving contour instead of flickering stairs, but it is not
  gone. Snapping means rewriting the cascade matrices in guest memory after the job (they also feed culling, so
  it must stay deterministic for the interpolated passes); the cascade struct layout is not mapped yet.
  **Not seen in motion yet**: only stills were captured. More shadow casters (game-side) are a later milestone.

## Wind (seventh session)

- **What the game does**: grass, flowers and small trees (dGrass / dFlower / dTree packets) each keep 8 shared
  sway slots, written by the packet's calc every logic step as a sine of g_Counter.mTimer; every plant is given
  one at random. Grass and flowers: +2 yaw (always 0, so they tilt one fixed way), +4 tilt (0..3200, a flutter).
  Trees: +4 tilt (0..200), +6 its direction (slot j at j eighths of a turn plus a wobble). The game's wind
  (g_env_light +0x9FC direction, +0xA18 power; dKyw_get_wind_vec / _pow) only scales the grass on some stages.
  Flags and sails (cloth) and palms already follow the wind.
- **Great Sea** (`great_sea_wind.h`, applied in `interp_fx.cpp` right after the game's calc and before the
  interpolation records the slots, so 60 fps frames blend it): every plant on a shared slot gets the slot of its
  place along the wind (bands of 160 units); slot j carries a gust peak that moves one band downwind every
  ~9 steps under a slow swell; grass and flowers get the wind's yaw and a tilt of 0.6x the game's flutter plus
  power x (500 + 3000 x gust); trees point downwind (the game's wobble kept) and tilt up to ~4x further in a gust.
  Each angle is computed from the game's value: a field the calc doesn't rewrite (a tree's direction) would
  otherwise compound (seen: it ran to the clamp). Deterministic (game state only, logic steps only).
- **Captures** (slot 4, the cliff path, 6 frames apart by 10): the fence-line grass leans downwind and changes
  between frames; Metal and Vulkan show it the same. The palms in that scene differ from run to run with wind
  off too (3.8% of the frame), so they are not a measure. **Not seen in motion at speed**, nor in a storm (no
  state), nor a field with long grass.

## Storm testing and a storm crash (seventh session)

- **Developer switch** `WWHD_GREAT_SEA_STORM=1` (`interp_fx.cpp`): sets the game's own storm (dKy_change_colpat
  1, dKyw_rain_set 250, thunder mode 1) every 60 logic steps on a stage with grass, so storms can be tested
  without a stormy save. The game's thunder: g_env_light mThunderEff, +0xAB1 its state (11 when a strike
  starts, then 12, then waiting), +0xAB8 a 0..1 envelope (~23 steps up, ~70 down), +0xABC a 0.6..0.95 flicker.
- **Crash found and fixed** (all modes, Vanilla too, Metal): storms drop a too-small depth target in
  `metal_draw.mm` after `writesDepth` was computed; two later uses read it as null (signal 11). Both now check it.
- **Weather in the air** (rain streaks, drops on the screen, a lightning flash; row 10 of the sea block) was
  built and captured on Metal and Vulkan, then shelved: kept as a patch outside the repository.

## Materials: world surfaces (eighth session)

- **What the game gives**: a dump of one village frame (`WWHD_DUMP_DRAWS` + the shader map, kept outside the
  repository) shows the stage drawn by one program per stage material (consecutive addresses, one draw each),
  most of them from the packaged shader library, with nothing that names the surface; the world light is a
  flat mix with no ramp. A per-program or per-texture material id would need new pipeline variants per class on
  both renderers, so this first version works in the Great Sea pass instead.
- **Great Sea** (`great_sea_material.h`, row 10 of the sea block, so both renderers share it): world pixels
  (material tags) are classed by their painted colour (grass, wood, sand/thatch, stone = the rest) and get a
  facing from the depth (two-pixel taps, the nearer neighbour on each axis); then a cool cel shade on faces
  turned from the sun, warmth on faces square to it, a warm bounce in wood's shade, light through grass with
  the sun ahead and a sky sheen at grazing angles. Debug view 8 (Materials) shows the classes.
- **Captures** (slots 3 village, 4 cliff path, 2 beach; Metal, `--env WWHD_GREAT_SEA_MATERIALS=0` vs default):
  the class view matches what the eye sees (beams and posts wood, thatch and the path sand, the lawn grass, the
  cliffs and walls stone); the cliff path with the sun ahead gets the glowing grass (mean change 7.7 levels),
  the village with the sun behind a warmer path and thatch (3.1); the beach almost nothing (0.1: sand faces the
  sun, no grass). Metal and Vulkan agree (0.9 mean on the cliff path, the scene's own run-to-run noise).
- **Known limits**: green-painted wood (a plank wall in the village) is classed as grass; metal, glass and cloth
  are not recognised (no colour tells them apart); a pixel in the game's cast shadow still gets the facing
  shade and the grass light (both multiply what is there, so a shadow stays a shadow). Night, interiors and
  dungeons not captured (the tuning session is doing those scenes). The parked weather patch also used row 10:
  it would move to row 11 if brought back.

## Cinematic camera (ninth session)
- **What it does**: depth of field during events, focused on the camera's centre, and an optional letterbox
  (row 11 of `SeaUniforms`, now 12 rows / 192 B; Vulkan's uniform block 240 B). See
  [visual-style.md](visual-style.md#cinematic-camera-runtimesrcgfxgreat_sea_cinemah).
- **Event signal**: `ld8(play + 0x5292)` (dComIfGp_event_runCheck), read once per frame in `frame_sea`, as the
  portable states, the FOV scale and the mods read it. It also runs for short events (doors, chests), which then
  ease a soft background in and out.
- **Captures** (slot 4, cliff path, `WWHD_GREAT_SEA_CINEMA_FORCE=1`): Link and the HUD stay sharp, the fence, the
  house and the cliffs soften; Metal and Vulkan match up close (mean difference 3.4 levels, the scene's own
  animation included); the letterbox bars sit under the HUD.
- **Fix: the speaker was blurred** (play test: a Fishman talking from the water at night, Link sharp in the boat,
  the Fishman soft). The focus was the camera's centre, which talk cameras often put near Link. Now the game
  thread (`camera_draw` hook, `cinema_subjects_frame`) resolves the event's actors (`dEvt_control_c` mPtT, mPt1,
  mPt2 at play + 0x529C / 0x5294 / 0x5298, `fopAcM_SearchByID` only when an id changes) and the focus moves
  behind the farthest one's eyes (×1.15). The near-side blur is gone (it would soften Link in front of a far
  partner), the far blur is subtler (5 → 3.5 px), and a conversation (mode 1) without a partner gets none.
  Not verified in a real conversation: no portable state stands next to someone to talk to; the before / after
  captures are the forced switch (`~/code/gs-captures/cinema-talk`), the conversation case is covered by
  `great_sea_test`. Mode 1 = conversation follows the GameCube decompilation and is not checked on HD.
- **Not done**: gentler camera cuts (a short dissolve at a cut needs the previous frame kept; the interpolation
  already detects cuts in `interp_camera.h`); no capture of a real conversation (only the forced switch).
## Scene tuning (ninth session)

**Saves.** The 41 casual GameCube saves of CryZe/WindWakerSaves (`Casual/*.gci`, Japanese GZLJ01) convert
with the existing `tools/savegame/gc2hd.py --batch` (no new tool needed): every file converts and loads as
Quest Log 1 of `--save`; the game starts where the GameCube file was saved (island spawn, dungeon entrance)
at the saved clock. They live in `~/code/gs-captures/saves/{gc,wiiu}` (never in the repository). For dusk the
saved clock (`status_b.time`, degrees: 0 midnight, 180 noon) of a copy was moved with a scratch script
(`~/code/gs-captures/saves/wiiu-time`). The capture tool takes them with `--save-from <folder> --quest-log 1`
and a `--states` folder without the slot (`--load-at` past the last frame).

**Captured** (Vanilla / before / after on Metal, after on Vulkan; `~/code/gs-captures/tuning/{before,after}`,
frames 1800 / 2200, 2400 / 3000 for the storm):

| Scene | Save | Profile picked |
|---|---|---|
| night, Dragon Roost / Headstone | Medli, Earth Gods Lyric | Night |
| night sailing, Tower of the Gods | Forsaken Fortress 2 | Night |
| dawn sailing | Tower of the Gods (64 deg) | Night, warmth rising |
| sunset sailing, sunset at Windfall | Tower of the Gods / Windfall at 255 and 270 deg | Sunset 70-93% |
| dusk at Windfall | Windfall at 285 deg | Night 70%, Day / Sunset |
| rain at sea | Fire And Ice Arrows | Storm (cloud strength 1.000) |
| the game's storm | portable state on Outset + `WWHD_GREAT_SEA_STORM=1` | Storm |
| interior (no sky) | Hyrule 1 | Interior |
| dungeons | Dragon Roost Cavern, Forbidden Woods, Earth Temple, Wind Temple, Helmaroc (tower top) | Dungeon (Storm on the stormy tower) |
| Forsaken Fortress inside | Spoils Bag | Night (the stage draws its sky) |

**Found and changed.**
- Dungeons draw the game's sky box (Dragon Roost Cavern, Forbidden Woods), so they were "outdoors" and got
  Day / Night: the cavern went dark and blue, the woods washed out with day haze. The stage now decides first
  (`scene_weights`, tested): a dungeon stage is Dungeon, leaning to Storm under a stormy sky; under a sky the
  Dungeon haze takes 70% of the game's fog colour, and the sky treatment stays off.
- Storm threshold: measured, not a guess any more. Clear day, dusk and night read 0.000 everywhere captured;
  the game's storm climbs 0 -> 0.894 -> 1.000 within a few seconds; rain at sea reads 1.000. `kStormStart`
  0.55 / `kStormFull` 0.95 split these cleanly and stay. No intermediate (overcast) value was seen.
- Night: the game's night is already blue-teal; the blue shade tint pushed sand and grass to blue. Shade tint
  1.16 -> 1.10 blue, saturation 0.90 -> 0.95.
- Sunset: on the game's own dusk the warm light tint turned greens lime. Saturation 1.10 -> 1.05, light tint
  blue 0.84 -> 0.88.
- Storm: darker and greyer than the game's storm palette (already dark). Exposure -0.05 -> 0 EV, contrast
  1.10 -> 1.06, saturation 0.85 -> 0.90.
- Interior: max haze 0.15 -> 0.08 (a dark haze dims a bright hall such as Hyrule's).
- Dungeon: violet haze -> near-neutral dark, max 0.30 -> 0.15, contrast 1.06 -> 1.05, shade tint gentler
  (each dungeon has its own fog colour: teal, amber, green).

Metal and Vulkan pick the same profile on every scene and look alike (Vulkan has no material tags, as before).

**Not reachable / still open.**
- A lit house interior with characters: no casual save starts inside a house (the game restarts at the island
  spawn); Hyrule is the only no-sky interior captured.
- Open sea by day under sail: every sea save is at night, dawn or in rain; day sailing was covered by the ocean
  sessions' captures.
- Combat and effects: not captured.
- The Earth Temple's dense teal fog is cleared by the pass (split view: left foggy, right clear) with any
  profile. Not the profile: the haze there is at most ~3% (debug view 3), `WWHD_GREAT_SEA_MATERIALS=0` and
  Vulkan (no contact creases) clear it too, and the grade-only view (7) keeps it. Something gated on that view
  in `gs_shade` lifts the game's fog in a no-sky dungeon; needs a look by whoever owns that stage.

## Sea sparkles toned down (ninth session, play test)

Play test: at night under sail the moon path was wide and bright and big four-point star sparkles covered the
lower half of the screen ("confetti"). Reproduced from the Tower of the Gods save with the clock at midnight,
noon-ish (120 deg) and dusk (240 deg), sailing away from the tower (`WWHD_STICK`), with the light ahead of the
camera (`WWHD_GREAT_SEA_SUN_AHEAD`, the new `WWHD_GREAT_SEA_MOON_AHEAD`). Changed in `great_sea_sea_glint.h`:
sparkle cells twice as large (a quarter as many candidates), the chance squared with the path (they gather in
its middle), base size smaller, no size boost, a short flare and a mostly round core instead of a star; the
moon path half as bright and half as wide, its sparkles fewer and dimmer; the sun path a little narrower and its
glint boost halved. `WWHD_GREAT_SEA_GLINT` still scales the theme (0: the plain path). Captures:
`~/code/gs-captures/glint/{before,after}` (Metal; night also on Vulkan). Not checked: the user's exact spot near
Dragon Roost with the game's own moon low ahead (the moon there was high behind the camera, so the path was
forced ahead instead), storms at sea, `WWHD_GREAT_SEA_GLINT=0` / `2` visually.

## Realistic sea prototype (tenth session)

- **What**: `great_sea_sea_ocean.h`, row 12 of SeaUniforms, off by default. `WWHD_GREAT_SEA_OCEAN=1` replaces the cel
  sea's shading on open water (shore body, reflect, waves, glint) with a procedural ocean evaluated where the view ray
  meets the game's own water (so the game's swell keeps the shape and the boat floats as before); `=split` draws the
  cel sea on the left half and the realistic sea on the right (one frame, for comparisons). Shore foam, the wake and
  the weather still run on top. Metal and Vulkan share the shader text (the GLSL compiles); only Metal was looked at.
- **How**: 5 smooth swells (1500 down to 390 units) and 9 octaves of gradient noise (260 down to about 3 units), all
  on the integer lattice of the sea period, each swell a whole number of cycles and each octave a whole number of
  drift periods per clock wrap (no seam at either wrap; host test). Octaves smaller than a few pixels (measured along
  the view at grazing angles, against moire) fade out and their slope widens the GGX sun path instead. The body takes
  the game's own water colour (a little deeper and more saturated), turquoise subsurface in the crests, a capped
  Fresnel reflection of a sky gradient from the horizon colour (not the sky on screen: it slid off the edge as the
  camera tilted and the water near the horizon flickered), islands mirrored by the existing march, sparse thin broken
  foam wisps. The game's cel crest sprites (dKankyo_wave_Packet, hook 02582500) are hidden at full strength.
- **Steady at any pitch**: the realistic sea covers the game's whole swell (a 200-unit band around sea level, not the
  cel sea's 20: crests and troughs used to fall back to the cel sea and its sparkles underneath); the body's game
  colour loses the cel pattern (the plainest water within ~240 units on the same row, taken off as a shift); the
  crest height behind the whitecaps never fades with distance or angle, so they stay put in the world. About +0.3 ms
  over the cel sea at 1x (machine under load).
- **Play-test feedback** (Dragon Roost, sailing): sharp sines folded the whole sea like an accordion, high-contrast
  reflections read as oil, foam contour lines looked bad, a navy body looked like dark watercolour; all reworked as
  above. The surface still does not rise and fall: this pass shades the game's mesh, which is nearly flat near islands.
- **Captures** (slot 2 Outset beach, `--profile sunset` + `WWHD_GREAT_SEA_SUN_AHEAD=7` for golden hour: the game
  keeps the quest log's clock, so the sky stays day): bright azure close to the cel sea with soft moving ripples; the
  night / storm previews only darken it.
- **GPU time** (Metal, 1x, Outset beach, machine under heavy load from other builds): pass 1.10-1.23 ms cel,
  1.17-1.20 ms realistic. About +0.1 ms, within the noise.
- **Real swell** (`interp_fx.cpp`, hook on daSea_packet_c::CalcFlatInter): the realistic sea doubles the game's wave
  strength factor, which scales the 65x65 height table that both the sea mesh and daSea_calcWave read, so the open sea
  really rises and falls (about +-45 units in the game, +-90 here) and Link and the boat ride it; near islands the
  factor stays 0 (landings keep still water). `WWHD_GREAT_SEA_SWELL=x` sets the gain (1 = the game's; x3 sank the
  camera into the troughs).
- **Play-test 2 fixes**: the body colour is now the game's own sea colour (its function 025602F0, read after the
  sea's material setup in `interp_fx.cpp`; mapped to what the material draws, fitted by day and by night), not the
  pixels: the cel sea's wave lines (white by day, cyan at night) no longer show, and at night the realistic sea no
  longer looked like the cel one. The wake step's "game's own wake" rule (whitish water) is off under the realistic
  sea (it painted the game's white lines back as foam bands). A see-through model drawn over the sea (the sail: no
  depth, no tag) fades the water tag under it by its opacity (Metal and Vulkan blend state), so the pass no longer
  paints the sea over the lower sail. About +0.6 ms over the cel sea (machine under load).
- **For a full version**: real height (our own tessellated ocean mesh following the game's wave field, kept flat
  at landings); the swell from the game's own wave field (daSea_packet_c's 65x65 height table, +0x20C,
  grid origin +0x1FC/+0x200, strength CalcFlatInter +0x130) uploaded per frame, so the shaded swell and the boat's
  motion agree; the game's wind direction instead of the fixed one; shorelines (depth-based shallows, breaking
  foam bands); storms (rougher spectrum, darker body, whitecaps) and night (moonlight path, the game's night sky in
  the reflection); a sailing capture for the wake (no state with the boat exists yet); Vulkan captures; timing
  at 2x and on the Steam Deck.

## Remaining issues

**Renderer bugs**: none known.

**Material tags**: the rule is measured on Outset Island only; a program the rule misreads gets the wrong
tag (worst case: a rim on a world object, or none on a character). Blended layers (shallows, effects) are not
tagged: a pixel keeps the tag of the solid surface under it.
On Vulkan the tag is a SPIR-V patch of the compiled pixel shader (`gfx/vulkan/great_sea_tags.h`: colour 0's
alpha set before each return), a background-only pipeline variant, also for same-state batches and pass-subset
variants. A continued draw (fast path) keeps the pipeline its run started with, so a run that began before its
tagged pipeline was ready stays untagged until the run breaks. Captures `vulkan/outset_day3_dbg4tags2`,
`vulkan/s2_tags_compare`, `vulkan/s3_tags_compare` in `~/code/gs-captures`: the classification matches Metal's.

**Backend limitations**: Vulkan per-pass GPU timing is not implemented (Metal only). HDR output not checked on
an HDR display. Stereo modes skip the pass (Vulkan). The GamePad screen is not treated (TV only).

**Performance work**: whole-frame budget measurement against Vanilla; a cheaper 2×/3× path (framebuffer fetch
on Apple GPUs instead of the copy; the encode/decode `pow` calls).

**Scene tuning**: done on the game's own scenes (see "Scene tuning (ninth session)"). Still missing: a lit
house interior, day sailing, combat and effects; the Earth Temple's fog is cleared by the pass (not by a
profile).

**Art assets required from human artists**: none for this slice; per-material work (next milestone) may want
hand-authored ramps per character.

**Shadows & contact**: one tap radius (40 units), so a crease band can show a faint second edge on thin posts;
no temporal filtering (none needed: the kernel is fixed, no noise).

**Soft particles** (`gfx/great_sea_soft.h`, Metal and Vulkan): blended effect draws into the scene with the depth test on
and depth writes off (splashes, spray, bubbles; programs of no 3D material, reading uniform blocks) fade out over
`kSoftFadeDistance` in front of the scene depth, from a copy of the depth taken before the first such draw of a
frame (again after more depth was drawn, `kSoftCopiesPerFrame` at most). Effects lying on the surface behind them
(the swimming wake, footprints) keep their look (`kSoftFlatBelow` / `kSoftFlatAbove`). The game's dust puffs are
opaque cel shapes and are not touched. `WWHD_GREAT_SEA_SOFT_PARTICLES=0` turns it off,
`WWHD_GREAT_SEA_SOFT_DEBUG=1` paints faded draws red (faded) to green (kept), `WWHD_GREAT_SEA_SOFT_LOG=1` lists
the candidate programs. **Vulkan** (ninth session): each candidate pixel shader keeps the GLSL fade text
(`add_soft_fade_glsl`, `Shader::greatSeaSoft`); a draw that qualifies asks for its variant per blend mode (tag
`kSoftTag | mode << 4`, compiled in the background like the jewel and shadow variants, never waited for), whose
pipeline layout has one more pixel binding (`kSoftBindingGlsl`); once it is ready the draw ends the open pass for
the depth copy (`vulkan/great_sea.cpp great_sea_soft_depth`: a full-screen pass writing view depth into R32F) and
`bind_stage` adds the copy last among the pixel stage's writes (ranked or not). Never for continued, batched,
replayed or stereo draws. Checked on the cliff path (slot 4): the floating leaves are kept (green) on both
renderers in the debug view, and a temporary raw view of the variant's own view depth (`1 / gl_FragCoord.w`)
against the copy's showed the two agree. No capture with sea spray yet (no saved state at sea).

**Future enhancements**: material recognition → toon ramps and rim light;
an item-menu Settings-page entry for the mode; LUT import for artists.
