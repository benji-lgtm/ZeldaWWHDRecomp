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
  in `~/code/gs-captures`). An ink outline outside the silhouette was tried and removed: it looked wrong. Metal only; Vulkan still runs the pass without tags.
- **Shadows & contact** (`great_sea_contact.h`, slider 0..200%, Performance 0, Balanced 100, Cinematic 130):
  creases from four symmetric depth pairs (plane-exact: flat ground at any angle gives none) on world pixels,
  tinted by the sky colour. A contact shade under characters' feet was tried and removed (it doubled the game's
  own character shadow); pixels with a character among their taps are untouched. Metal only (needs the tags).
  Captures `contact/day3_*`, `contact/day4_*` in `~/code/gs-captures`.
- Tests: 774/774 (`great_sea` gained the materials checks: classification, tag round trip at 2 and 8 bits, the
  source rewrite, the flag packing).

## Remaining issues

**Renderer bugs**: none known.

**Material tags**: the rule is measured on Outset Island only; a program the rule misreads gets the wrong
tag (worst case: a rim on a world object, or none on a character). Blended layers (shallows, effects) are not
tagged: a pixel keeps the tag of the solid surface under it. Vulkan has no tags yet.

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
no temporal filtering (none needed: the kernel is fixed, no noise). Vulkan has no tags, so it is off there.

**Future enhancements**: material recognition → toon ramps and rim light; soft particles;
an item-menu Settings-page entry for the mode; LUT import for artists.
