# Great Sea Renderer: specification

An optional renderer mode that gives Wind Waker HD more depth, atmosphere and art-directed colour while keeping
its illustrated look. This page describes what the port's architecture allows, what this first release does,
and what it does not. Status and measurements: [status.md](status.md). Look: [visual-style.md](visual-style.md).
How to check it: [testing.md](testing.md). Next steps: [plan.md](plan.md).

## 1. The port's rendering architecture (as found)

| Area | Where | What matters here |
|---|---|---|
| Backends | `runtime/src/gfx/renderer.h` (`render::Backend` table); Metal `gfx/metal_*.mm` (macOS default), Vulkan `gfx/vulkan/*` (Windows, Linux, Android, macOS via MoltenVK); a platform backend slot (`renderer_ext.h`) | Every renderer feature is a table hook both backends fill |
| GX2 translation | `runtime/src/gx2/` (register state, `gx2_core.cpp` command stream), Cemu's Latte shader decompiler (`libcemu_latte`, `gx2/decompiler_glue.cpp`): MSL for Metal, GLSL→SPIR-V for Vulkan | The game's own shaders are translated per draw; there is no material system above them |
| Command stream | `gx2_cmd.h` ops executed on the render thread in submission order; host-only ops (`OP_CLOUDS_BEGIN`, `OP_FRAMEGEN_CAMERA`, `OP_FRAMEGEN_LAYOUT`, …) carry port data in order with the frame | New per-frame data reaches the renderer in order, without extra synchronisation |
| Targets | Surfaces keyed by guest address (`R.surfaces`), allocated at the internal resolution, aspect and dynamic-resolution factors (`target_size.h`, `dynres.h`) | A pass can find the TV scene and its depth by address |
| Existing effects | The game's own bloom chain (`shader_identity.h` `BloomChain`, intensity via `render::scale_bloom_uniforms`), the game's ambient occlusion with the port's centre / noise fixes (`ao_mode`), full-size point lights, sun shadows (`SunShadowMask`), FXAA at presentation (`vulkan/present.cpp`, `metal_main.mm`), anisotropic filtering, cloud shadows and toon clouds (`metal_clouds.mm`, `vulkan/clouds.cpp`), horizon haze (`sky_frame.h`), HDR output (Vulkan, `hdr.h`) | Great Sea extends these instead of duplicating them |
| Frame rates | Frame interpolation (`interp.cpp`, game thread draws in-between frames), 60 fps (generated) (`framegen.cpp`, `vulkan/reproj.cpp`) | The pass runs per drawn frame; generated frames are made from the treated scene |
| Settings | Shared atomics (`renderer.cpp`), Settings window (`overlay/overlay.cpp`, ImGui, both hosts), persistence in `gfx/menu.mm` (AppKit, `graphics.plist` / user defaults) and `gfx/vulkan/overlay_sdl.cpp` (SDL hosts); a `WWHD_*` variable wins for one start and is not saved | New settings follow the same three places |
| Mods | Content mods replace files; code mods (`docs/mod-sdk-v3.md`) run guest code; neither reaches the renderer's passes | Renderer features are host features; mods are not needed and not affected |
| Tests | ~770 CTest unit tests (`runtime/tools/*_test.cpp`), shader compile tests through the project's glslang, test switches for deterministic runs (`WWHD_STATE_LOAD_AT`, `WWHD_PRESS`, `WWHD_DUMP_FRAMES`, `WWHD_EXIT_AT_FRAME`, `WWHD_HIDDEN_WINDOWS`) | Captures are reproducible from a portable save state |

### What the host renderer can and cannot know

The renderer sees translated GX2 draws: registers, shader programs, textures. It does **not** see materials,
normals, light vectors or object kinds. Consequences:

- **Possible in the host alone** (no game knowledge): full-screen passes on finished targets, depth-based
  reconstruction (the camera's near/far/FOV and basis come from the game's camera, already captured for
  60 fps (generated)), colour processing, dithering, scaling the game's own bloom.
- **Needs game-specific recognition**: per-material behaviour (skin, cloth, wood, water, foliage, effects),
  stylized lighting ramps, rim light. The port recognises some programs by hash (`shader_identity.h`), but a
  lighting model change means rewriting the translated pixel shaders of the game's materials: their lighting
  is computed inside each translated shader from TEV-style stages, with no separate light buffer to restyle.
- **Needs code hooks**: the time of day, weather and fog colour (read from the game's environment by
  `cloud_proto.cpp`), the stage name (`dStage_startStage_c`), the camera (`camera_draw`).

## 2. What this release implements

### Modes

| Mode | Effect | GX2 command stream |
|---|---|---|
| **Vanilla** (default) | Nothing changes: the pass is off, no new commands are emitted, the cloud snapshot hook stays inactive unless another feature uses it | Identical to the port without this feature |
| **Enhanced** | Choosing it sets the port's existing enhancements to recommended values (16x AF, occlusion centre + noise fix, full-size torchlight); no change of art direction | Identical to Vanilla |
| **Great Sea** | Enhanced plus the scene pass below | Adds the camera and first-layout ops (as 60 fps (generated) already does) and the sky snapshot |

Switching modes is immediate and reversible at runtime; no game file is involved.

### The scene pass

At the first HUD layout drawn on the TV picture (`aspect.cpp`, `OP_FRAMEGEN_LAYOUT`), the 3D scene and the
game's own post effects are finished and the HUD is not drawn yet. The backend's `scene_complete` hook
(`metal_great_sea.mm`, `vulkan/great_sea.cpp`) copies the scene target aside and draws one full-screen
triangle that writes the treated picture back into it. The HUD, menus, text, map and settings overlay are
drawn afterwards and never pass through it. Frames without a 3D camera (title screen, menus) get no
treatment.

The pass is one shader built from composable stages in one source (`great_sea.h`, `shader_common()`), compiled
as GLSL for Vulkan and as MSL for Metal (the same body, no backend-specific art logic):

1. **Colour input**: the scene target holds linear light when the TV scan buffer is sRGB (the port's normal
   case, `set_tv_format`), else display-encoded values; the stage works in linear light either way.
2. **Atmosphere**: view distance and world height reconstructed from depth and the game's camera; haze
   `1 - exp(-(d - start) * density)`, thinned with height above the sea, capped by a per-profile maximum
   opacity so islands keep their silhouettes. Colour: the profile's haze mixed with the game's own fog colour
   outdoors. The sky (depth 1) is left to the game's own sky and the existing Horizon haze option.
3. **Ocean**: the band at sea level (height within ~25–60 units of 0) at distance gets a stylized Fresnel lift
   towards the horizon colour at grazing angles. No geometry, simulation or new assets.
4. **Grade**: authored exposure, split toning (cool shade / warm light), contrast around mid grey with a
   protected toe (no crushed blacks), saturation with skin-hue protection, then the highlight shoulder.
5. **Highlight shoulder (tone mapping)**: the grade can lift a channel above white by at most H (exposure ×
   warm tint × contrast gain × saturation); a C1 quadratic maps [2 − H, H] onto [2 − H, 1] on the largest
   channel, scaling the others (hue-preserving). Anything the game drew at or below white stays at or below
   white: character colours do not clip. Proven on the host (`great_sea_test`) and checked on the GPU
   against the host (`great_sea_metal_test`).
6. **Dither**: triangular noise of one 8-bit display step against banding in the treated gradients.

### Scene profiles

Day, Sunset, Night, Interior, Dungeon, Storm (`great_sea.h` `profile()`), one table holding every artistic
constant. Outdoors (the game drew its sky this frame) the weights come from the game's own daylight and
warmth (`sky_frame.h`, the same values the toon clouds use) and its cloud strength for storms; without a sky
the stage name picks Dungeon (a centralised prefix table) or Interior. Weights move with an exponential time
constant of 1.2 s (frame-rate independent) and snap after a loading gap. Exposure is authored per profile:
there is no automatic exposure, so nothing pumps.

### Bloom

The game's own bloom stays the bloom (one chain, console-sized, already resolution-independent). Great Sea
scales its intensity per profile (less veil in daylight, more glow at night) on top of the existing Bloom
strength slider, through the existing uniform hook (`scale_bloom_uniforms`).

### Settings

Settings window › Graphics › **Great Sea Renderer**: Mode; Preset (Performance, Balanced, Cinematic,
Custom, the last shown after a slider moves); Atmosphere, Ocean, Colour grading, Profile bloom; the active
scene profile; **Developer tools** (debug view, profile freeze; never saved). Saved as `greatSeaMode`,
`greatSeaPreset`, `greatSeaAtmosphere`, `greatSeaOcean`, `greatSeaGrade`, `greatSeaBloom` beside the other
graphics options; missing keys mean Vanilla, so older settings files are unchanged. Environment
(one start, not saved): `WWHD_GREAT_SEA`, `WWHD_GREAT_SEA_PRESET`, `WWHD_GREAT_SEA_DEBUG`,
`WWHD_GREAT_SEA_PROFILE`, `WWHD_GREAT_SEA_LOG`, `WWHD_GREAT_SEA_TIME`.

### Debug views

Before/after split (same frame), distance, atmosphere amount, classification (sky, sea band, near, middle,
far; Okabe–Ito colours), highlight shoulder, exposure check (clipped / crushed), grade only. Profile freeze.
Per-pass GPU time (`WWHD_GREAT_SEA_TIME=1`, Metal). The Settings window shows the active profile blend.

## 3. What this release does not do, and why

| Requested | Status | Why / what unlocks it |
|---|---|---|
| Toon light ramps, rim light, per-category lighting (characters, foliage, water, effects) | Not implemented | Lighting is computed inside each translated game shader; the renderer has no normals or light buffer. Needs recognition of the game's material programs (extend `shader_identity.h` from program hashes to material classes) and an injection point in the translated pixel shaders (`gx2/decompiler_glue.cpp`). The post pass's grade would then be reduced, not removed. |
| Material classification with false colours | Partial: the pass classifies by depth and height only (sky, sea band, distance) | Per-material classes need the same shader recognition. The debug view and its palette are ready for more classes. |
| Shadow map resolution, cascades, contact shadows, peter-panning | Not changed | The game's sun shadow is its own pass (`SunShadowMask`); its resolution follows the internal resolution already. Contact shadows need per-object information or a screen-space pass with normals. |
| Ambient depth | Existing AO kept (with the port's fixes); Enhanced selects the fixed mode | A second occlusion pass would duplicate the game's. |
| Edge / outline treatment | Not changed | Wind Waker HD draws no outline pass: its edges are texture-painted and silhouette shading in the game's shaders. Nothing to stabilise in the host; no Sobel filter was added (by design). |
| Effects (soft particles, premultiplied alpha) | Not changed | Needs effect-program recognition (as above). Fire and magic already reach the game's bloom, whose per-profile scale applies. |
| LUTs | Not used | The mathematically defined grade covers the profiles; a LUT would add a texture and a sampling step per backend for no gain in this release. |
| Film grain | Omitted | Does not suit the art. |
| Cloud shadows | Existing option (Graphics › Cloud shadows) | Already in the port. |

## 4. Safety

- No game data, textures, shaders or recompiled code is added to the repository. Profiles are numbers; the
  stage table holds stage *names* used as identifiers, as the port's other stage logic does.
- Vanilla emits exactly the commands it emitted before; save data, randomizer logic and game timing are never
  touched (the pass only reads the game's camera and environment, on the threads that already read them).
- A shader or pipeline failure turns the pass off for the session and logs why; the game keeps running.
- Resources: one scene-sized copy texture per backend, remade on a size or format change, released with the
  device; pipelines cached per target format (Vulkan: the shared pipeline cache).
