# Great Sea Renderer: plan

Milestones of the request, mapped to this repository. Done means built, tested and captured; see
[status.md](status.md) for the evidence.

| # | Milestone | State | Where |
|---|---|---|---|
| 1 | Architecture and baseline | Done | [spec.md](spec.md) §1; baseline build and tests in status.md |
| 2 | Modes, settings, resource lifecycle | Done | `gfx/great_sea.{h,cpp}`, `overlay/overlay.cpp`, `gfx/menu.mm`, `gfx/vulkan/overlay_sdl.cpp`, `gfx/renderer.h` (`scene_complete`) |
| 3 | Colour, tone mapping, bloom | Done for the scene pass: linear-light processing, documented shoulder, dithering, per-profile scale of the game's bloom. No separate bloom chain | `great_sea.h` |
| 4 | Stylized lighting and materials | **Started**: material recognition and tags (Metal); character rim light in the pass. No lighting inside the game's shaders yet | `great_sea.h` materials, `metal_draw.mm`, `tools/great_sea_shader_map.py` |
| 5 | Shadows and ambient depth | Existing systems kept; Enhanced selects their fixed modes | — |
| 6 | Atmosphere and ocean | Done (depth/height reconstruction, profiles, sea band response) | `great_sea.h` |
| 7 | Vertical-slice art direction | Partial: tuned on Outset by day; other profiles previewed by freezing | `great_sea.h` `profile()` |
| 8 | Optimisation and release | Measured (one pass, ~0.4 ms at 720p on Apple M4); docs written | status.md |

## Files changed

New: `runtime/src/gfx/great_sea.h` (modes, presets, profiles, colour math, uniforms, the shared shader body),
`runtime/src/gfx/great_sea.cpp` (settings and per-frame state), `runtime/src/gfx/metal_great_sea.mm`,
`runtime/src/gfx/vulkan/great_sea.cpp`, `runtime/tools/great_sea_test.cpp`, `great_sea_metal_test.mm`,
`great_sea_shader_test.cpp`, `tools/great_sea_capture.py`, these documents.

Changed (hooks only): `gfx/renderer.h` (`Backend::scene_complete`, bloom factor), `gfx/renderer.cpp`,
`gfx/metal_backend.mm`, `gfx/vulkan/backend_table.cpp`, `gx2/gx2_core.cpp` (dispatch of the camera, layout and
sky ops), `aspect.cpp` (emit the first-layout op while active), `interp.cpp` and `framegen.cpp` (emit the
camera while active; the stage name), `cloud_proto.cpp` (take the sky snapshot while active),
`gfx/metal_draw.mm` and `gfx/vulkan/draw.cpp` (bloom factor), the three settings files, `CMakeLists.txt`.

## Material recognition (milestone 4, first part: done on Metal)

1. **Survey** (done): `WWHD_DUMP_DRAWS=<frame>:all` saves the scene after every draw, named by pixel program
   and target; `tools/great_sea_shader_map.py` turns that into a map of which program drew which pixel.
   Outset beach, village and cliff path (frames of slots 2-4): Link's body parts, NPCs and props share one
   program structure; terrain, grass, houses and cliffs another; the sea bands a third. The rule that
   separates them is in the translation's own metadata (texture units, whether the first is the shadow
   array, uniform blocks vs registers): `great_sea::classify`. Only the rule is in the repository.
2. **Tags** (done, Metal): each recognised pixel program gets a variant that writes its material into the
   scene's alpha (unused by the game on 3D pixels: measured empty at the pass). Variants are used only
   while Great Sea runs, only for unblended draws (a blend reads the shader's alpha) into the scene target; never waited for (no stall), never
   recorded in the pipeline cache. The pass reads the tags and writes the alpha back to 0.
3. **First uses** (done): a rim of light inside character silhouettes ("Characters"
   slider), less haze on characters, the sea response only on water. Debug › Classification shows the tags.

## Recommended next steps

1. Vulkan tags (done: `gfx/vulkan/great_sea_tags.h` patches the compiled SPIR-V; the pipeline variant writes
   alpha); the character lighting too (`add_character_lighting_glsl`, the strength baked per variant).
2. Verify the rule on more scenes (Windfall, a dungeon, the open sea, interiors) with the shader map; add
   rules for foliage and effects.
3. Lighting inside the recognised character programs (toon ramp, light-side rim from the sun direction),
   through the same variant mechanism.

## Other follow-ups

- Scene tuning with real captures of night, interiors, dungeons, storms and the open sea (needs save states
  of those scenes; the capture script already takes any slot).
- A Settings-page (item menu) entry for the mode, like the other graphics options.
- Vulkan per-pass GPU timestamps (the Metal path has them).
- HDR output: the pass keeps its output at or below the game's white, so HDR's highlight expansion still
  applies after it; check on an HDR display.
