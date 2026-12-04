# Great Sea Renderer: testing

## Automated (CTest)

| Test | What it proves |
|---|---|
| `great_sea` (`runtime/tools/great_sea_test.cpp`) | sRGB round trip and curve; the highlight shoulder (identity without headroom, C1 knee, monotonic, white at H); every profile keeps the game's [0, 1] colours in [0, 1], keeps black black and deep shadows ≥ 85%; grade intensity 0 is the identity; skin protection; mid tones move < 20%; profile blending, normalisation and NaN safety; storm calibration; frame-rate-independent smoothing and the loading snap; presets deterministic and recognised, Custom detection, settings clamping (a hand-edited file); mode / profile parsing; stage classification; uniform packing (ultrawide tanX, the height reconstruction meets the sea where geometry says, no atmosphere without depth or camera, the linear-input flag) |
| `great_sea_metal` (`great_sea_metal_test.mm`, macOS) | The MSL built from the shared body compiles, and on the GPU the grade of eight reference colours matches the host reference within 2/1000 for every profile (backend parity of the art logic) |
| `great_sea_shader` (`great_sea_shader_test.cpp`) | The GLSL built from the same body compiles to SPIR-V with the project's own glslang, as the Vulkan renderer builds it |
| The rest of the suite | Unchanged behaviour of everything else (774 tests, all passing on this branch) |

```sh
cmake -S . -B build/cmake && make -C build/cmake -j10
ctest --test-dir build/cmake -R great_sea --output-on-failure
ctest --test-dir build/cmake -j 8
```

## Vanilla is unchanged

With the mode at Vanilla (the default and what a missing setting means) `great_sea::scene_pass_active()` is
false, and every new hook is gated on it: no `OP_FRAMEGEN_LAYOUT` / `OP_FRAMEGEN_CAMERA` is emitted (unless
60 fps (generated) emits them, as before), the sky snapshot hook keeps its old gate, the backends'
`scene_complete` returns at once, and the bloom factor is 1. The GX2 command streams are the ones without the
feature. The Vanilla captures below are drawn by the same build.

## In-game captures (reproducible)

`tools/great_sea_capture.py` starts the game on a portable save state, writes TV frames and quits. It works
on copies: a scratch user folder, a copy of the save folder, copies of the states. Nothing is edited after the
renderer drew it; the before/after split is the pass's own debug view (one frame, left as the game drew it,
right treated), so run-to-run differences (clouds, idle animation) do not enter the comparison.

```sh
G="<your extracted game folder>"; D="<your Wind Waker HD release>/data"
python3 tools/great_sea_capture.py --game "$G" --states "$D/user/states" --save-from "$D/save" --quest-log 3 \
    --slot 2 --scene beach2 --label split --mode greatsea --debug 1 --frames 1900 --out captures
```

`--quest-log N` presses A on the title, moves to Quest Log N on file select and starts it (a portable state
loads only into a Quest Log being played); `--slot` is the state; `--mode`, `--preset`, `--profile`,
`--debug`, `--renderer metal|vulkan`, `--res-scale`, `--time` (pass GPU time in the log).
`--compare a.png b.png` places two files side by side, nothing else.

### Scenes

| Scene | State | Covers |
|---|---|---|
| `beach2` | slot 2: Outset beach, open sea and far islands | atmosphere at distance, sea band response, horizon |
| `day3` | slot 3: Outset village, characters, houses | character readability, near haze, warm / cool split |
| `sea4` | slot 4: Outset cliff path | grass, stone, shade |
| Sunset / night / storm | `--profile` frozen on `beach2` | profile previews (not the game's own sunset / night / weather) |

Night, dusk, sailing, rain, dungeons and a no-sky interior come from GameCube saves converted with
`tools/savegame/gc2hd.py` (status.md "Scene tuning (ninth session)" lists the saves): `--save-from
<converted folder> --quest-log 1`, a `--states` folder without that slot, and `--load-at` past the last frame.
Not covered yet: a lit house interior with characters, day sailing, combat, effects.

### Manual checks (Settings window, F1 / Cmd+,)

1. Graphics › Great Sea Renderer › **Great Sea**. The picture changes at once; the HUD and this window do not.
2. **Vanilla**: the picture is back to the original immediately; restart: it stays Vanilla.
3. Presets: Performance (no sea response), Balanced, Cinematic; move a slider: **Custom** is selected; restart:
   Custom and the slider values are kept.
4. Developer tools › Debug view › *Before / after split*; *Classification*: the sea near the horizon is
   bluish green, the sky sky blue, the HUD in its own colours.
5. Resolution 1×, 2×, 3× (Graphics › Internal resolution) and an ultrawide window: the haze does not depend
   on resolution or aspect (distance is reconstructed per pixel).
6. Frame rate 60 fps (interpolation) and 60 fps (generated, Vulkan): no flicker of the treatment; generated
   frames are made from the treated scene.
7. Save state load and a door / loading screen: no flash (the profile snaps after a loading gap).
8. Renderer › Vulkan, restart: the same look (the same shader body; compare the split views).

## Shader map (material work)

```sh
python3 tools/great_sea_capture.py ... --slot 3 --frames 1900 --keep --env WWHD_DUMP_DRAWS=1900:all
python3 tools/great_sea_shader_map.py <the kept folder> --out map --masks 16
```

`map.png` colours each pixel by the pixel program that last changed it; `shaders.tsv` lists the programs
(hash, draws, pixels). `WWHD_GREAT_SEA_SHADER_LOG=1` logs each translated pixel program's texture units and
uniform use, the inputs of `great_sea::classify`. The dumps are of your game: keep them outside the
repository. `WWHD_GREAT_SEA_TAGS=0` runs Great Sea without tags, for comparisons.

## Performance

`--time` (`WWHD_GREAT_SEA_TIME=1`) commits the pass in a command buffer of its own and logs its GPU time every
300 passes (Metal). Results are in [status.md](status.md#performance).
