# Great Sea Renderer: status

Last updated 2026-12-01. Branch `feature/great-sea-renderer` from `main` at ee0e94d7.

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

**Scene tuning**: Night, Sunset, Storm, Interior and Dungeon were only previewed (profile frozen on day
scenes). They need captures of the game's own night, dusk, interiors, a dungeon room, storms at sea, sailing,
combat and effects (a portable state of each is enough). The storm threshold (`kStormStart` 0.55,
`kStormFull` 0.95 of the game's cloud strength) is a guess: Outset by day reads 0.000.

**Art assets required from human artists**: none for this slice; per-material work (next milestone) may want
hand-authored ramps per character.

**Shadows & contact**: one tap radius (40 units), so a crease band can show a faint second edge on thin posts;
no temporal filtering (none needed: the kernel is fixed, no noise).

**Future enhancements**: material recognition → toon ramps and rim light; soft particles;
an item-menu Settings-page entry for the mode; LUT import for artists.
